#pragma once
#include "eiem_author_bone_animation.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

// Pure camera animation math, hard-cut sampling, native VMD 6-channel cubic Bezier
// curve evaluation, and stage/actor world pose composition. No Unity, IL2CPP, or window dependencies.
namespace EiemCameraAnimation {

using Vec3 = std::array<float, 3>;
using Quat = std::array<float, 4>;  // x, y, z, w
using TransformSample = EiemAuthorBoneAnimation::TransformSample;

enum class HeightScaleMode : uint8_t {
  Uniform = 0,  // Scale local X/Y/Z (or polar target XYZ & distance) uniformly
  YOnly = 1,    // Scale only vertical Y elevation (preserves multi-actor horizontal framing!)
};

struct UserAdjust {
  float distanceScale = 1.f;  // polar orbit distance multiplier (1.0 = native VMD distance)
  float heightOffset = 0.f;   // vertical target/camera offset in meters (0.0 = native)
};

struct Pose {
  Vec3 position{0.f, 0.f, 0.f};
  Quat rotation{0.f, 0.f, 0.f, 1.f};
  float fov = 60.f;
  float nearClip = 0.f;
  bool hasNear = false;
  bool cut = false;
  uint32_t segmentIndex = 0;  // active keyframe/sample segment for cut-transition detection
};

// Native VMD polar-orbit + 6-channel cubic Bezier camera keyframe (bit-exact to MikuMikuDance).
struct CurveKeyframe {
  float frame = 0.f;                // VMD keyframe index (at CurveData::fps, normally 30fps)
  Vec3 target{0.f, 0.f, 0.f};       // MMD target position (x, y, z) in MMD units
  Vec3 rot{0.f, 0.f, 0.f};          // MMD Euler radians (rx, ry, rz)
  float distance = -45.f;           // MMD camera distance along look axis (typically negative)
  float fov = 30.f;                 // Vertical FOV in degrees [1..179]
  std::array<uint8_t, 24> bezier{}; // 6 channels (X,Y,Z,Rot,Dist,Fov) x [x1,x2,y1,y2] in [0..127]
  uint8_t flags = 0;                // bit 0: ortho, bit 1: hard_cut_to_next
  bool operator==(const CurveKeyframe& o) const noexcept {
    return frame == o.frame && target == o.target && rot == o.rot &&
           distance == o.distance && fov == o.fov && bezier == o.bezier && flags == o.flags;
  }
};

struct CurveData {
  float fps = 30.f;
  float scale = 0.08f;      // MMD units -> meters
  float startFrame = 0.f;
  float endFrame = 0.f;
  std::vector<CurveKeyframe> keys;
  bool operator==(const CurveData& o) const noexcept {
    return fps == o.fps && scale == o.scale && startFrame == o.startFrame &&
           endFrame == o.endFrame && keys == o.keys;
  }
  bool operator!=(const CurveData& o) const noexcept { return !(*this == o); }
};

struct Track {
  size_t transformChannel = SIZE_MAX;
  size_t fovChannel = SIZE_MAX;
  size_t nearChannel = SIZE_MAX;
  bool isCurve = false;
  std::string space = "stage";  // "stage" (latched anchor at start) or "actor" (follow live)
  float heightRef = 0.f;        // > 0 enables height-ratio scaling of local position/target
  HeightScaleMode heightScaleMode = HeightScaleMode::Uniform;
  std::vector<uint32_t> cutFrames;  // sorted 0-based sample indices where [i -> i+1] is a hard cut
  std::vector<TransformSample> transforms;
  std::vector<float> fovs;
  std::vector<float> nears;
  std::optional<CurveData> curve;

  bool Valid() const noexcept {
    return isCurve || transformChannel != SIZE_MAX || !transforms.empty();
  }
  bool HasNear() const noexcept {
    return nearChannel != SIZE_MAX || !nears.empty();
  }
};

inline bool Finite(float value) noexcept {
  return std::isfinite(value);
}

inline bool FiniteVec3(const Vec3& v) noexcept {
  return Finite(v[0]) && Finite(v[1]) && Finite(v[2]);
}

inline bool ValidQuat(const Quat& q) noexcept {
  if (!Finite(q[0]) || !Finite(q[1]) || !Finite(q[2]) || !Finite(q[3])) return false;
  const double len2 = double(q[0]) * q[0] + double(q[1]) * q[1] +
                      double(q[2]) * q[2] + double(q[3]) * q[3];
  return std::isfinite(len2) && len2 > 1e-6;
}

inline Quat NormalizeQuat(const Quat& q) {
  if (!ValidQuat(q)) throw std::runtime_error("camera rotation quaternion is degenerate");
  const double inv = 1.0 / std::sqrt(double(q[0]) * q[0] + double(q[1]) * q[1] +
                                     double(q[2]) * q[2] + double(q[3]) * q[3]);
  return {float(q[0] * inv), float(q[1] * inv), float(q[2] * inv), float(q[3] * inv)};
}

inline Quat MultiplyQuat(const Quat& a, const Quat& b) noexcept {
  return {
      a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
      a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
      a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
      a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2],
  };
}

inline Vec3 RotateVec3(const Quat& q, const Vec3& v) noexcept {
  const float tx = 2.f * (q[1] * v[2] - q[2] * v[1]);
  const float ty = 2.f * (q[2] * v[0] - q[0] * v[2]);
  const float tz = 2.f * (q[0] * v[1] - q[1] * v[0]);
  return {
      v[0] + q[3] * tx + (q[1] * tz - q[2] * ty),
      v[1] + q[3] * ty + (q[2] * tx - q[0] * tz),
      v[2] + q[3] * tz + (q[0] * ty - q[1] * tx),
  };
}

inline bool ValidPose(const Pose& pose) noexcept {
  return FiniteVec3(pose.position) && ValidQuat(pose.rotation) &&
         Finite(pose.fov) && pose.fov >= 1.f && pose.fov <= 179.f &&
         (!pose.hasNear || (Finite(pose.nearClip) && pose.nearClip > 0.f));
}

inline double SolveBezier(uint8_t x1b, uint8_t y1b, uint8_t x2b, uint8_t y2b, double phase) noexcept {
  if (phase <= 0.0) return 0.0;
  if (phase >= 1.0) return 1.0;
  if (x1b == y1b && x2b == y2b) return phase;
  const double x1 = double(x1b) / 127.0;
  const double y1 = double(y1b) / 127.0;
  const double x2 = double(x2b) / 127.0;
  const double y2 = double(y2b) / 127.0;
  double lo = 0.0, hi = 1.0;
  for (int i = 0; i < 20; ++i) {
    const double t = 0.5 * (lo + hi);
    const double u = 1.0 - t;
    const double bx = 3.0 * t * u * (u * x1 + t * x2) + t * t * t;
    if (bx < phase) lo = t;
    else hi = t;
  }
  const double t = 0.5 * (lo + hi);
  const double u = 1.0 - t;
  return 3.0 * t * u * (u * y1 + t * y2) + t * t * t;
}

inline void ValidateCurve(const CurveData& curve) {
  if (!Finite(curve.fps) || curve.fps < 1.f || curve.fps > 1000.f)
    throw std::runtime_error("camera curve fps invalid");
  if (!Finite(curve.scale) || curve.scale <= 0.f || curve.scale > 10.f)
    throw std::runtime_error("camera curve scale invalid");
  if (!Finite(curve.startFrame) || !Finite(curve.endFrame) || curve.endFrame < curve.startFrame)
    throw std::runtime_error("camera curve frame range invalid");
  if (curve.keys.empty() || curve.keys.size() > 1000000)
    throw std::runtime_error("camera curve keyframe count invalid");
  for (size_t i = 0; i < curve.keys.size(); ++i) {
    const auto& k = curve.keys[i];
    if (!Finite(k.frame) || !FiniteVec3(k.target) || !FiniteVec3(k.rot) ||
        !Finite(k.distance) || !Finite(k.fov) || k.fov < 1.f || k.fov > 179.f)
      throw std::runtime_error("camera curve keyframe contains invalid values");
    if (i > 0 && k.frame <= curve.keys[i - 1].frame)
      throw std::runtime_error("camera curve keyframes must be strictly increasing");
    for (uint8_t b : k.bezier) {
      if (b > 127) throw std::runtime_error("camera curve bezier control point exceeds 127");
    }
  }
}

inline Pose SampleCurve(const CurveData& curve, double timeSec,
                        float heightScale = 1.f,
                        HeightScaleMode heightMode = HeightScaleMode::Uniform,
                        UserAdjust adjust = {}) {
  if (curve.keys.empty() || !std::isfinite(timeSec) || !Finite(heightScale) || heightScale <= 0.f)
    throw std::runtime_error("camera curve sample input invalid");
  const double vmdFrame = double(curve.startFrame) + std::max(0.0, timeSec) * double(curve.fps);
  const auto& keys = curve.keys;
  Vec3 target{};
  Vec3 rot{};
  double dist = 0.0;
  double fov = 30.0;
  bool cut = false;
  uint32_t segIdx = 0;

  if (vmdFrame <= double(keys.front().frame) || keys.size() == 1) {
    const auto& k = keys.front();
    target = k.target;
    rot = k.rot;
    dist = k.distance;
    fov = k.fov;
    segIdx = 0;
  } else if (vmdFrame >= double(keys.back().frame)) {
    const auto& k = keys.back();
    target = k.target;
    rot = k.rot;
    dist = k.distance;
    fov = k.fov;
    segIdx = uint32_t(keys.size() - 1);
    if (keys.size() >= 2 && (keys[keys.size() - 2].flags & 2u) != 0) cut = true;
  } else {
    auto it = std::upper_bound(
        keys.begin(), keys.end(), vmdFrame,
        [](double f, const CurveKeyframe& k) { return f < double(k.frame); });
    const size_t right = size_t(it - keys.begin());
    const size_t left = right - 1;
    const auto& k0 = keys[left];
    const auto& k1 = keys[right];
    const bool hardCut = (k0.flags & 2u) != 0;
    segIdx = uint32_t(left);
    // Mark `cut` on the post-cut landing segment (`left` immediately following a hard-cut interval)
    // so TailLateTick resets projection/view matrices on the exact first frame of the new shot.
    cut = (left > 0 && (keys[left - 1].flags & 2u) != 0);
    if (hardCut || vmdFrame <= double(k0.frame)) {
      target = k0.target;
      rot = k0.rot;
      dist = k0.distance;
      fov = k0.fov;
    } else {
      const double phase = std::clamp((vmdFrame - double(k0.frame)) / (double(k1.frame) - double(k0.frame)), 0.0, 1.0);
      const auto& bz = k1.bezier;  // VMD camera layout: 6 channels x [x1, x2, y1, y2]
      const double tx = SolveBezier(bz[0], bz[2], bz[1], bz[3], phase);
      const double ty = SolveBezier(bz[4], bz[6], bz[5], bz[7], phase);
      const double tz = SolveBezier(bz[8], bz[10], bz[9], bz[11], phase);
      const double tr = SolveBezier(bz[12], bz[14], bz[13], bz[15], phase);
      const double td = SolveBezier(bz[16], bz[18], bz[17], bz[19], phase);
      const double tf = SolveBezier(bz[20], bz[22], bz[21], bz[23], phase);
      target = {
          float(double(k0.target[0]) + (double(k1.target[0]) - double(k0.target[0])) * tx),
          float(double(k0.target[1]) + (double(k1.target[1]) - double(k0.target[1])) * ty),
          float(double(k0.target[2]) + (double(k1.target[2]) - double(k0.target[2])) * tz),
      };
      rot = {
          float(double(k0.rot[0]) + (double(k1.rot[0]) - double(k0.rot[0])) * tr),
          float(double(k0.rot[1]) + (double(k1.rot[1]) - double(k0.rot[1])) * tr),
          float(double(k0.rot[2]) + (double(k1.rot[2]) - double(k0.rot[2])) * tr),
      };
      dist = double(k0.distance) + (double(k1.distance) - double(k0.distance)) * td;
      fov = double(k0.fov) + (double(k1.fov) - double(k0.fov)) * tf;
    }
  }

  // Exact algebraic MMD polar -> Unity LH stage-local transform:
  //   R_u   = Ry(pi - ry) * Rx(-rx) * Rz(-rz)
  //   eye_u = (-px*sx, +py*sy, -pz*sz)*s + R_u * (0, 0, +d*sd*s)
  constexpr double kPi = 3.14159265358979323846;
  const double hy = 0.5 * (kPi - double(rot[1]));
  const double hx = 0.5 * (-double(rot[0]));
  const double hz = 0.5 * (-double(rot[2]));
  const Quat qy{0.f, float(std::sin(hy)), 0.f, float(std::cos(hy))};
  const Quat qx{float(std::sin(hx)), 0.f, 0.f, float(std::cos(hx))};
  const Quat qz{0.f, 0.f, float(std::sin(hz)), float(std::cos(hz))};
  const Quat qU = NormalizeQuat(MultiplyQuat(MultiplyQuat(qy, qx), qz));

  const double s = double(curve.scale);
  const double sx = (heightMode == HeightScaleMode::Uniform) ? double(heightScale) : 1.0;
  const double sy = double(heightScale);
  const double sz = (heightMode == HeightScaleMode::Uniform) ? double(heightScale) : 1.0;
  // Scale polar framing distance proportionally to character height in BOTH Uniform and YOnly modes
  // so tall/short actors preserve exact head-to-foot framing without disturbing multi-actor X/Z layout.
  const double sd = double(heightScale);
  const double distAdj = (Finite(adjust.distanceScale) && adjust.distanceScale > 0.f)
                             ? std::clamp(double(adjust.distanceScale), 0.25, 4.0)
                             : 1.0;
  const double heightOff = Finite(adjust.heightOffset)
                               ? std::clamp(double(adjust.heightOffset), -2.0, 2.0)
                               : 0.0;
  const Vec3 tgtU{float(-double(target[0]) * s * sx),
                  float(double(target[1]) * s * sy + heightOff),
                  float(-double(target[2]) * s * sz)};
  const Vec3 offsetU = RotateVec3(qU, {0.f, 0.f, float(dist * s * sd * distAdj)});

  Pose result;
  result.position = {tgtU[0] + offsetU[0], tgtU[1] + offsetU[1], tgtU[2] + offsetU[2]};
  result.rotation = qU;
  result.fov = float(std::clamp(fov, 1.0, 179.0));
  result.cut = cut;
  result.segmentIndex = segIdx;
  return result;
}

inline void ValidateSamples(const std::vector<TransformSample>& transforms,
                            const std::vector<float>& fovs,
                            const std::vector<float>* nears,
                            const std::vector<uint32_t>& cutFrames) {
  if (transforms.size() < 2)
    throw std::runtime_error("camera transform track requires at least two samples");
  if (fovs.size() != transforms.size())
    throw std::runtime_error("camera FOV sample count differs from transform track");
  if (nears && nears->size() != transforms.size())
    throw std::runtime_error("camera near-clip sample count differs from transform track");
  for (const auto& sample : transforms) EiemAuthorBoneAnimation::ValidateSample(sample);
  for (float fov : fovs) {
    if (!Finite(fov) || fov < 1.f || fov > 179.f)
      throw std::runtime_error("camera FOV sample outside [1, 179]");
  }
  if (nears) {
    for (float nearClip : *nears) {
      if (!Finite(nearClip) || nearClip <= 0.f)
        throw std::runtime_error("camera near-clip sample must be positive");
    }
  }
  for (size_t i = 0; i < cutFrames.size(); ++i) {
    if (cutFrames[i] >= transforms.size() - 1)
      throw std::runtime_error("camera cut frame index exceeds segment count");
    if (i > 0 && cutFrames[i] <= cutFrames[i - 1])
      throw std::runtime_error("camera cut frames must be strictly increasing");
  }
}

inline Pose Sample(const std::vector<TransformSample>& transforms,
                   const std::vector<float>& fovs,
                   const std::vector<float>* nears,
                   const std::vector<uint32_t>& cutFrames,
                   double phase) {
  if (transforms.size() < 2 || fovs.size() != transforms.size() || !std::isfinite(phase))
    throw std::runtime_error("camera sample input differs");
  if (nears && nears->size() != transforms.size())
    throw std::runtime_error("camera near-clip sample count differs");

  const double clampedPhase = std::clamp(phase, 0.0, 1.0);
  if (clampedPhase >= 1.0 - 1e-9) {
    const size_t last = transforms.size() - 1;
    const auto& trs = transforms[last];
    Pose result;
    result.position = {trs[0], trs[1], trs[2]};
    result.rotation = NormalizeQuat({trs[3], trs[4], trs[5], trs[6]});
    result.fov = float(std::clamp(double(fovs[last]), 1.0, 179.0));
    if (nears) {
      result.nearClip = float(std::max(0.005, double((*nears)[last])));
      result.hasNear = true;
    }
    result.cut = std::binary_search(cutFrames.begin(), cutFrames.end(), uint32_t(last - 1));
    result.segmentIndex = uint32_t(last);
    return result;
  }

  const double position = clampedPhase * double(transforms.size() - 1);
  const size_t left = std::min(size_t(position), transforms.size() - 2);
  const bool hardCut = std::binary_search(cutFrames.begin(), cutFrames.end(), uint32_t(left));
  const double amount = hardCut ? 0.0 : (position - double(left));

  const auto trs = amount == 0.0
                       ? transforms[left]
                       : EiemAuthorBoneAnimation::Interpolate(transforms[left], transforms[left + 1], amount);
  Pose result;
  result.position = {trs[0], trs[1], trs[2]};
  result.rotation = NormalizeQuat({trs[3], trs[4], trs[5], trs[6]});
  const double fov = double(fovs[left]) + (double(fovs[left + 1]) - double(fovs[left])) * amount;
  result.fov = float(std::clamp(fov, 1.0, 179.0));
  if (nears) {
    const double nearVal = double((*nears)[left]) + (double((*nears)[left + 1]) - double((*nears)[left])) * amount;
    result.nearClip = float(std::max(0.005, nearVal));
    result.hasNear = true;
  }
  result.cut = left > 0 && std::binary_search(cutFrames.begin(), cutFrames.end(), uint32_t(left - 1));
  result.segmentIndex = uint32_t(left);
  return result;
}

inline Pose ComposeWorldPose(const Pose& local, const Vec3& anchorPos, const Quat& anchorRot,
                             float heightScale = 1.f,
                             HeightScaleMode heightMode = HeightScaleMode::Uniform,
                             UserAdjust adjust = {}) {
  if (!ValidPose(local) || !FiniteVec3(anchorPos) || !ValidQuat(anchorRot) ||
      !Finite(heightScale) || heightScale <= 0.f)
    throw std::runtime_error("camera world pose composition received invalid inputs");
  const Quat normAnchor = NormalizeQuat(anchorRot);
  const float sx = (heightMode == HeightScaleMode::Uniform) ? heightScale : 1.f;
  const float sy = heightScale;
  const float sz = (heightMode == HeightScaleMode::Uniform) ? heightScale : 1.f;
  const float heightOff = Finite(adjust.heightOffset)
                              ? std::clamp(adjust.heightOffset, -2.f, 2.f)
                              : 0.f;
  const Vec3 scaled{local.position[0] * sx,
                    local.position[1] * sy + heightOff,
                    local.position[2] * sz};
  const Vec3 rotated = RotateVec3(normAnchor, scaled);
  Pose world;
  world.position = {anchorPos[0] + rotated[0],
                    anchorPos[1] + rotated[1],
                    anchorPos[2] + rotated[2]};
  world.rotation = NormalizeQuat(MultiplyQuat(normAnchor, local.rotation));
  world.fov = local.fov;
  world.nearClip = local.nearClip;
  world.hasNear = local.hasNear;
  world.cut = local.cut;
  world.segmentIndex = local.segmentIndex;
  if (!ValidPose(world))
    throw std::runtime_error("composed world camera pose overflowed");
  return world;
}

inline float FocalLengthFromVerticalFov(float fovDegrees, float sensorHeightMm) noexcept {
  if (!Finite(fovDegrees) || fovDegrees < 1.f || fovDegrees > 179.f ||
      !Finite(sensorHeightMm) || sensorHeightMm <= 0.f)
    return 0.f;
  constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
  const double denom = 2.0 * std::tan(0.5 * double(fovDegrees) * kDegToRad);
  if (!(denom > 1e-6)) return 0.f;
  const double focal = double(sensorHeightMm) / denom;
  return std::isfinite(focal) && focal > 0.f ? float(focal) : 0.f;
}

}  // namespace EiemCameraAnimation
