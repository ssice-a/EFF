#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace EiemAuthorBoneAnimation {
using Rotation = std::array<float, 4>;
using RetargetPaths = std::map<std::string, std::string>; // target -> source

struct Node {
  std::string path;
  int32_t parent = -1;
  std::array<float, 3> position{};
  Rotation rotation{0, 0, 0, 1};
  std::array<float, 3> scale{1, 1, 1};
  bool source = true;
};

struct RotationRetarget {
  size_t ancestor;
  size_t source;
  std::string sourceRelativePath;
  Rotation before;
  Rotation after;
};

struct Skeleton {
  std::vector<Node> nodes;
  std::set<std::string> paths;
  std::map<size_t, RotationRetarget> retargets;
  std::set<size_t> poseTargets;
  // Optional INI placement. Never part of a clip path or the binary palette.
  std::string mountBone;
};

using TransformSample = std::array<float, 10>;

struct Track {
  std::string path;
  std::vector<TransformSample> samples;
};

struct Clip {
  std::string id;
  std::string skeleton;
  float duration = 0;
  uint32_t sampleRate = 0;
  bool loop = true;
  std::vector<Track> tracks;
};

class Reader {
 public:
  Reader(const unsigned char* bytes, size_t size) : bytes_(bytes), size_(size) {
    if (!bytes_ && size_) throw std::runtime_error("author animation input is null");
  }

  void Magic(const char* expected, size_t size) {
    Need(size);
    if (std::memcmp(bytes_ + position_, expected, size) != 0)
      throw std::runtime_error("author animation signature differs");
    position_ += size;
  }

  uint8_t U8() {
    Need(1);
    return bytes_[position_++];
  }

  uint32_t U32() {
    Need(4);
    uint32_t value = 0;
    for (unsigned i = 0; i != 4; ++i)
      value |= uint32_t(bytes_[position_++]) << (i * 8);
    return value;
  }

  int32_t I32() { return static_cast<int32_t>(U32()); }

  float F32() {
    uint32_t bits = U32();
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    if (!std::isfinite(value)) throw std::runtime_error("author animation contains non-finite TRS");
    return value;
  }

  std::string String16(bool allowEmpty = false) {
    Need(2);
    size_t count = size_t(bytes_[position_]) | (size_t(bytes_[position_ + 1]) << 8);
    position_ += 2;
    Need(count);
    if ((!count && !allowEmpty) || std::memchr(bytes_ + position_, 0, count))
      throw std::runtime_error("author animation string is empty or contains NUL");
    std::string value(reinterpret_cast<const char*>(bytes_ + position_), count);
    position_ += count;
    return value;
  }

  size_t Remaining() const { return size_ - position_; }
  bool Done() const { return position_ == size_; }

 private:
  void Need(size_t count) const {
    if (position_ > size_ || count > size_ - position_)
      throw std::runtime_error("author animation resource is truncated");
  }

  const unsigned char* bytes_ = nullptr;
  size_t size_ = 0;
  size_t position_ = 0;
};

inline bool ValidPath(const std::string& path) {
  if (path.empty() || path.front() == '/' || path.back() == '/' ||
      path.find('\\') != std::string::npos || path.find("//") != std::string::npos ||
      path.find('\0') != std::string::npos)
    return false;
  size_t begin = 0;
  while (begin < path.size()) {
    auto end = path.find('/', begin);
    if (end == std::string::npos) end = path.size();
    auto part = path.substr(begin, end - begin);
    if (part.empty() || part == "." || part == "..") return false;
    begin = end + 1;
  }
  return true;
}

inline Rotation Multiply(const Rotation& a, const Rotation& b) {
  const auto [x, y, z, w] = a;
  const auto [u, v, s, t] = b;
  return {w*u + x*t + y*s - z*v, w*v - x*s + y*t + z*u,
          w*s + x*v - y*u + z*t, w*t - x*u - y*v - z*s};
}

inline Rotation Conjugate(const Rotation& q) { return {-q[0], -q[1], -q[2], q[3]}; }

inline Rotation Normalize(Rotation q) {
  double length = 0;
  for (auto value : q) length += double(value) * value;
  if (!std::isfinite(length) || length <= 0)
    throw std::runtime_error("invalid live bone rotation");
  const auto inverse = 1.0 / std::sqrt(length);
  for (auto& value : q) value = float(value * inverse);
  return q;
}

using Axis = std::array<float,3>;
inline float Dot(const Axis& a,const Axis& b) {
  return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
inline Axis Cross(const Axis& a,const Axis& b) {
  return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
inline double SignedTwistDegrees(const Rotation& current,const Rotation& rest,const Axis& axis) {
  constexpr double degrees=180.0/3.14159265358979323846;
  const auto delta=Normalize(Multiply(current,Conjugate(rest)));
  const double along=double(delta[0])*axis[0]+double(delta[1])*axis[1]+double(delta[2])*axis[2];
  const double scalar=delta[3];
  if(std::abs(along)+std::abs(scalar)<1e-8)return 0;
  return std::remainder(2*std::atan2(along,scalar)*degrees,360.0);
}

inline Rotation ParentRotationOffset(const Rotation& rest,const Axis& axis,double angle) {
  constexpr double halfRadians=3.14159265358979323846/360.0;
  const auto sine=float(std::sin(angle*halfRadians));
  return Normalize(Multiply({axis[0]*sine,axis[1]*sine,axis[2]*sine,float(std::cos(angle*halfRadians))},rest));
}

struct PlaneTrack {
  Axis axis, direction, point;
  float offset=0;
  std::array<std::pair<double,double>,3> rotationLimits;

  Rotation Hinge(const Rotation& rest,const Axis& normal,size_t index,double push) const {
    constexpr double pi=3.14159265358979323846;
    constexpr std::array<Axis,3> localAxes{{{1,0,0},{0,0,1},{0,-1,0}}};
    const auto& hinge=localAxes[index];
    auto radial=point;
    const auto along=Dot(hinge,point);
    for(size_t i=0;i<3;++i)radial[i]-=hinge[i]*along;
    const double a=Dot(normal,radial),b=Dot(normal,Cross(hinge,radial));
    const double radius=std::hypot(a,b);
    if(radius<1e-8)return rest;

    // The point travels on an arc. Its signed distance gain is
    // a*(cos(angle)-1) + b*sin(angle). Solve on each allowed side of rest.
    struct Candidate {double angle=0,gain=0;};
    const auto solve=[&](double extent,double tangent) -> Candidate {
      if(extent==0)return {};
      const double phase=std::atan2(tangent,a);
      const double peak=phase>=0?std::min(phase,extent):extent;
      const double gain=a*(std::cos(peak)-1)+tangent*std::sin(peak);
      if(gain<=0)return {};
      if(gain<=push)return {peak,gain};
      const double crossing=(phase>=0?phase:phase+2*pi)-std::acos(std::clamp((a+push)/radius,-1.,1.));
      return {std::clamp(crossing,0.,peak),push};
    };
    const auto [low,high]=rotationLimits[index];
    const auto forward=solve(high*pi/180,b),backward=solve(-low*pi/180,-b);
    const bool useBack=backward.gain>forward.gain||
      (backward.gain==forward.gain&&backward.angle<forward.angle);
    const double angle=useBack?-backward.angle:forward.angle;
    if(angle==0)return rest;
    const auto sine=float(std::sin(angle*.5));
    return Normalize(Multiply(rest,{hinge[0]*sine,hinge[1]*sine,hinge[2]*sine,float(std::cos(angle*.5))}));
  }

  // The limits are authored in Blender's local XYZ order. Rotations use the
  // same reflected basis as the rest-pose transforms in the exported Skeleton.
  Rotation Limit(const Rotation& q) const {
    if(std::all_of(rotationLimits.begin(),rotationLimits.end(),[](const auto& row){
      return row.first==-180&&row.second==180;
    }))return q;
    const auto [x,y,z,w]=std::array<double,4>{q[0],q[2],-q[1],q[3]};
    constexpr double radians=3.14159265358979323846/180.0;
    std::array<double,3> angles{
      std::atan2(2*(w*x+y*z),1-2*(x*x+y*y)),
      std::asin(std::clamp(2*(w*y-z*x),-1.0,1.0)),
      std::atan2(2*(w*z+x*y),1-2*(y*y+z*z))};
    std::array<double,3> alternate{
      std::remainder(angles[0]+180*radians,360*radians),
      std::remainder(180*radians-angles[1],360*radians),
      std::remainder(angles[2]+180*radians,360*radians)};
    auto clampBranch=[&](std::array<double,3> a,bool& clampedOut){
      clampedOut=false;
      for(size_t i=0;i<3;++i){
        const auto [low,high]=rotationLimits[i];
        const double c=std::clamp(a[i],low*radians,high*radians);
        if(c!=a[i]){a[i]=c;clampedOut=true;}
      }
      return a;
    };
    bool clampedA=false,clampedB=false;
    const auto candA=clampBranch(angles,clampedA);
    const auto candB=clampBranch(alternate,clampedB);
    // If either equivalent Euler branch is already strictly inside limits, q needs zero clamping!
    if(!clampedA||!clampedB)return q;
    const auto axisRotation=[](size_t i,double rad) {
      Rotation result{0,0,0,float(std::cos(rad*.5))};
      result[i]=float(std::sin(rad*.5));return result;
    };
    const auto buildQuat=[&](const std::array<double,3>& a){
      return Multiply(Multiply(axisRotation(1,-a[2]),axisRotation(2,a[1])),axisRotation(0,a[0]));
    };
    const auto qA=buildQuat(candA),qB=buildQuat(candB);
    const double dotA=std::abs(double(q[0])*qA[0]+double(q[1])*qA[1]+double(q[2])*qA[2]+double(q[3])*qA[3]);
    const double dotB=std::abs(double(q[0])*qB[0]+double(q[1])*qB[1]+double(q[2])*qB[2]+double(q[3])*qB[3]);
    return dotB>dotA?qB:qA;
  }

  Rotation Apply(const Rotation& source,const Axis& sourcePosition,const Rotation& rest,
                 const Axis& pivot,double weight) const {
    if(weight<=0)return rest;
    const auto rotate=[](const Rotation& q,const Axis& v)->Axis {
      const auto p=Multiply(Multiply(q,{v[0],v[1],v[2],0}),Conjugate(q));
      return {p[0],p[1],p[2]};
    };
    // Locked track followed by a one-sided Floor projection in parent space.
    auto normal=Cross(axis,rotate(source,direction));
    const auto length=std::sqrt(Dot(normal,normal));
    if(length<1e-5f)return rest;
    for(auto& value:normal)value/=length;
    const auto original=rotate(rest,point);
    Axis relative;
    for(size_t i=0;i<3;++i)relative[i]=pivot[i]+original[i]-sourcePosition[i];
    const auto push=(offset-Dot(normal,relative))*float(std::min(1.0,weight));
    if(push<=1e-6f)return rest;

    const auto localNormal=rotate(Conjugate(rest),normal);
    const auto locked=[&](size_t i){return rotationLimits[i].first==0&&rotationLimits[i].second==0;};
    if(locked(1)&&locked(2))return Hinge(rest,localNormal,0,push);
    if(locked(0)&&locked(2))return Hinge(rest,localNormal,1,push);
    if(locked(0)&&locked(1))return Hinge(rest,localNormal,2,push);

    // Damped Track: rotate the bind direction by its shortest arc to the new point.
    Axis projected;
    for(size_t i=0;i<3;++i)projected[i]=point[i]+localNormal[i]*push;
    const double lengths=std::sqrt(double(Dot(point,point))*Dot(projected,projected));
    const double scalar=lengths+Dot(point,projected);
    if(!(scalar>1e-6*lengths))return rest;
    const auto swing=Cross(point,projected);
    return Normalize(Multiply(rest,Limit(Normalize({swing[0],swing[1],swing[2],float(scalar)}))));
  }
};

inline void SetRetargets(Skeleton& skeleton, const RetargetPaths& paths) {
  if (paths.empty()) return;
  const Rotation identity{0, 0, 0, 1};
  std::map<std::string, size_t> indices;
  std::vector<Rotation> worldRest;
  worldRest.reserve(skeleton.nodes.size());
  const auto parentRest = [&](const Node& node) {
    return node.parent < 0 ? identity : worldRest[size_t(node.parent)];
  };
  for (const auto& node : skeleton.nodes) {
    indices.emplace(node.path, worldRest.size());
    worldRest.push_back(Normalize(Multiply(parentRest(node), node.rotation)));
  }
  for (const auto& [targetPath, sourcePath] : paths) {
    const auto sourceIndex = indices.find(sourcePath), targetIndex = indices.find(targetPath);
    if (sourceIndex == indices.end() || targetIndex == indices.end())
      throw std::runtime_error("retarget path is absent from Skeleton: " + sourcePath + " -> " + targetPath);
    const auto& source = skeleton.nodes[sourceIndex->second];
    const auto& target = skeleton.nodes[targetIndex->second];
    if (!source.source || target.source)
      throw std::runtime_error("retarget needs a native source and an authored target: " + sourcePath + " -> " + targetPath);

    // The shared native ancestor lets the runtime resolve both paths on one
    // character instance, even when the source is outside the mesh palette.
    std::set<size_t> sourceAncestors;
    for (int32_t at = int32_t(sourceIndex->second); at >= 0; at = skeleton.nodes[size_t(at)].parent) {
      if (!skeleton.nodes[size_t(at)].source)
        throw std::runtime_error("retarget source hierarchy is not native: " + sourcePath);
      sourceAncestors.insert(size_t(at));
    }
    auto ancestor = target.parent;
    while (ancestor >= 0 && !sourceAncestors.count(size_t(ancestor)))
      ancestor = skeleton.nodes[size_t(ancestor)].parent;
    if (ancestor < 0)
      throw std::runtime_error("retarget bones have no shared native ancestor: " + targetPath);
    const auto& ancestorPath = skeleton.nodes[size_t(ancestor)].path;
    auto relative = sourcePath == ancestorPath ? std::string() :
        sourcePath.substr(ancestorPath.empty() ? 0 : ancestorPath.size() + 1);

    // Change the source's parent-space rotational delta into the target's
    // parent bind basis. Only the source's current local rotation is sampled.
    const auto before = Multiply(Conjugate(parentRest(target)), parentRest(source));
    const auto after = Multiply(Multiply(Conjugate(source.rotation), Conjugate(before)), target.rotation);
    skeleton.retargets.emplace(targetIndex->second,
        RotationRetarget{size_t(ancestor), sourceIndex->second, std::move(relative), before, after});
  }
}

// Carries local Transform addresses inside the assembled prefab. It contains
// no game bone names, native pointers, or cross-instance object identifiers.
using LocalBoneRoute = std::vector<int>;
using RetargetRoutes = std::map<size_t, LocalBoneRoute>;
inline std::string RetargetRoutePrefix(const std::string& skeletonId) {
  return "__EFF_RETARGET_ROUTES_1_" + skeletonId + ":";
}
inline std::string EncodeRetargetRoutes(const std::string& prefix, const RetargetRoutes& routes) {
  std::string encoded = prefix;
  for (const auto& [target, route] : routes) {
    encoded += std::to_string(target) + '=';
    for (auto step : route) encoded += std::to_string(step) + ',';
    encoded += ';';
  }
  return encoded;
}
inline RetargetRoutes DecodeRetargetRoutes(std::string_view rows, const Skeleton& skeleton) {
  const auto readIndex = [&rows](auto& value, char end) {
    const auto at = rows.find(end);
    if (at == rows.npos || !at) throw std::runtime_error("invalid prefab retarget route field");
    const auto last = rows.data() + at;
    const auto number = std::from_chars(rows.data(), last, value);
    if (number.ec != std::errc() || number.ptr != last)
      throw std::runtime_error("invalid prefab retarget route index");
    rows.remove_prefix(at + 1);
  };
  RetargetRoutes result;
  while (!rows.empty()) {
    size_t target = 0;
    readIndex(target, '=');
    const auto mapping = skeleton.retargets.find(target);
    if (mapping == skeleton.retargets.end())
      throw std::runtime_error("prefab retarget route has no authored target");
    const auto& path = skeleton.nodes.at(mapping->second.source).path;
    const auto depth = path.empty() ? 0 : size_t(std::count(path.begin(), path.end(), '/')) + 1;
    LocalBoneRoute route;
    route.reserve(depth);
    for (size_t i = 0; i < depth; ++i) {
      int child = 0;
      readIndex(child, ',');
      if (child < 0) throw std::runtime_error("negative prefab retarget child ordinal");
      route.push_back(child);
    }
    if (rows.empty() || rows.front() != ';' || !result.emplace(target, std::move(route)).second)
      throw std::runtime_error("invalid or duplicate prefab retarget route");
    rows.remove_prefix(1);
  }
  return result;
}

inline Rotation RetargetRotation(const RotationRetarget& retarget, const Rotation& current) {
  return Normalize(Multiply(Multiply(retarget.before, current), retarget.after));
}

inline void ValidateSample(const TransformSample& sample) {
  double length = 0;
  for (size_t i = 0; i < sample.size(); ++i) {
    if (!std::isfinite(sample[i])) throw std::runtime_error("author animation sample is non-finite");
    if (i >= 3 && i < 7) length += double(sample[i]) * sample[i];
  }
  if (std::abs(length - 1.0) > .001)
    throw std::runtime_error("author animation rotation is not normalized");
}

inline Skeleton DecodeSkeleton(const unsigned char* bytes, size_t size) {
  Reader reader(bytes, size);
  reader.Magic("EFFSKA1\0", 8);
  const auto version = reader.U32();
  if (version != 1 && version != 2) throw std::runtime_error("unsupported author Skeleton version");
  const auto count = reader.U32();
  if (!count || count > 16384) throw std::runtime_error("invalid author Skeleton node count");
  if (reader.String16() != "unity-y-up-left-handed")
    throw std::runtime_error("unsupported author Skeleton coordinate space");

  Skeleton result;
  result.nodes.reserve(count);
  for (uint32_t i = 0; i < count; ++i) {
    Node node;
    node.path = reader.String16(i == 0);
    node.parent = reader.I32();
    for (auto& value : node.position) value = reader.F32();
    for (auto& value : node.rotation) value = reader.F32();
    for (auto& value : node.scale) value = reader.F32();
    if (version == 2) {
      const auto source = reader.U8();
      if (source > 1) throw std::runtime_error("invalid author Skeleton source flag");
      node.source = source != 0;
    }

    if ((!ValidPath(node.path) && !(i == 0 && node.path.empty())) ||
        !result.paths.insert(node.path).second)
      throw std::runtime_error("invalid or duplicate author Skeleton path: " + node.path);
    if (i == 0) {
      if (node.parent != -1 || node.path.find('/') != std::string::npos ||
          (!node.source && node.path.empty()))
        throw std::runtime_error("author Skeleton root must be a path root");
    } else {
      if (node.parent < 0 || uint32_t(node.parent) >= i)
        throw std::runtime_error("author Skeleton parent must precede child");
      const auto slash = node.path.find_last_of('/');
      const auto parentPath = slash == std::string::npos ? std::string() : node.path.substr(0, slash);
      if (parentPath != result.nodes[size_t(node.parent)].path)
        throw std::runtime_error("author Skeleton path and parent differ: " + node.path);
    }
    double rotationLength = 0;
    for (float value : node.rotation) rotationLength += double(value) * value;
    if (std::abs(rotationLength - 1.0) > .001)
      throw std::runtime_error("author Skeleton rotation is not normalized: " + node.path);
    for (float value : node.scale)
      if (value == 0) throw std::runtime_error("author Skeleton bind transform is singular: " + node.path);
    result.nodes.push_back(std::move(node));
  }
  if (!reader.Done()) throw std::runtime_error("author Skeleton has trailing bytes");
  return result;
}

// The palette includes weighted bones only. Their unweighted author parents
// still need to exist and participate in animation.
inline std::vector<bool> AuthorBoneClosure(const Skeleton& skeleton, const std::set<std::string>& palette) {
  std::vector<bool> used(skeleton.nodes.size());
  for (size_t index = used.size(); index-- > 0;) {
    const auto& node = skeleton.nodes[index];
    used[index] = !node.source && (used[index] || palette.count(node.path));
    if (used[index] && node.parent >= 0) used[size_t(node.parent)] = true;
  }
  return used;
}

inline Clip DecodeClip(const unsigned char* bytes, size_t size,
                       const Skeleton& skeleton, const std::string& expectedSkeleton) {
  Reader reader(bytes, size);
  reader.Magic("EFFBAN1\0", 8);
  if (reader.U32() != 1) throw std::runtime_error("unsupported BoneAnimation version");
  Clip result;
  result.id = reader.String16();
  result.skeleton = reader.String16();
  if (result.id.empty() || result.skeleton != expectedSkeleton)
    throw std::runtime_error("BoneAnimation identity or Skeleton reference differs");
  result.duration = reader.F32();
  result.sampleRate = reader.U32();
  const auto loop = reader.U8();
  const auto count = reader.U32();
  if (result.duration <= 0 || !result.sampleRate || loop > 1 || !count || count > 16384)
    throw std::runtime_error("invalid BoneAnimation timing or track count");
  result.loop = loop != 0;
  result.tracks.reserve(count);
  std::set<std::string> trackPaths;
  for (uint32_t i = 0; i < count; ++i) {
    Track track;
    track.path = reader.String16();
    const auto samples = reader.U32();
    if (!ValidPath(track.path) || !skeleton.paths.count(track.path) ||
        !trackPaths.insert(track.path).second)
      throw std::runtime_error("BoneAnimation track references an invalid or duplicate bone: " + track.path);
    if (samples < 2 || samples > 1000000 || size_t(samples) > reader.Remaining() / 40)
      throw std::runtime_error("invalid BoneAnimation sample extent: " + track.path);
    track.samples.resize(samples);
    for (auto& sample : track.samples) {
      for (auto& value : sample) value = reader.F32();
      ValidateSample(sample);
    }
    result.tracks.push_back(std::move(track));
  }
  if (!reader.Done()) throw std::runtime_error("BoneAnimation has trailing bytes");
  return result;
}

inline TransformSample Interpolate(const TransformSample& a,const TransformSample& b,double amount) {
  TransformSample output{};
  for (size_t i = 0; i < 3; ++i)
    output[i] = float(double(a[i]) + (double(b[i]) - a[i]) * amount);
  double dot = 0;
  for (size_t i = 0; i < 4; ++i) dot += double(a[i + 3]) * b[i + 3];
  const double sign = dot < 0 ? -1.0 : 1.0;
  const double absDot = std::clamp(std::abs(dot), 0.0, 1.0);
  double wA = 1.0 - amount, wB = sign * amount;
  if (absDot < 0.9995) {
    const double theta = std::acos(absDot);
    const double sinTheta = std::sin(theta);
    if (sinTheta > 1e-8) {
      wA = std::sin((1.0 - amount) * theta) / sinTheta;
      wB = sign * std::sin(amount * theta) / sinTheta;
    }
  }
  double length = 0;
  for (size_t i = 0; i < 4; ++i) {
    output[i + 3] = float(wA * double(a[i + 3]) + wB * double(b[i + 3]));
    length += double(output[i + 3]) * output[i + 3];
  }
  if (!(length > 0) || !std::isfinite(length))
    throw std::runtime_error("BoneAnimation quaternion interpolation collapsed");
  const double inverseLength = 1.0 / std::sqrt(length);
  for (size_t i = 0; i < 4; ++i) output[i + 3] = float(output[i + 3] * inverseLength);
  for (size_t i = 7; i < 10; ++i)
    output[i] = float(double(a[i]) + (double(b[i]) - a[i]) * amount);
  return output;
}
inline TransformSample Sample(const std::vector<TransformSample>& samples, double phase) {
  if (samples.size() < 2 || !std::isfinite(phase))
    throw std::runtime_error("BoneAnimation sample input differs");
  const double position = std::clamp(phase, 0.0, 1.0) * double(samples.size() - 1);
  const size_t left = std::min(size_t(position), samples.size() - 2);
  return Interpolate(samples[left],samples[left+1],position-double(left));
}
inline TransformSample SampleClamped(const std::vector<TransformSample>& samples, double phase,
                                     size_t minIdx, size_t maxIdx) {
  if (samples.size() < 2 || !std::isfinite(phase))
    throw std::runtime_error("BoneAnimation sample input differs");
  const size_t lastIdx = samples.size() - 1;
  minIdx = std::min(minIdx, lastIdx);
  maxIdx = std::clamp(maxIdx, minIdx, lastIdx);
  if (minIdx == maxIdx) return samples[minIdx];
  const double position = std::clamp(
      std::clamp(phase, 0.0, 1.0) * double(lastIdx), double(minIdx), double(maxIdx));
  const size_t left = std::min(size_t(position), maxIdx - 1);
  return Interpolate(samples[left], samples[left + 1], position - double(left));
}
inline TransformSample Sample(const Track& track, double phase) {
  return Sample(track.samples, phase);
}
}  // namespace EiemAuthorBoneAnimation
