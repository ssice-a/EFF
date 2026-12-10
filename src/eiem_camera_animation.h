#pragma once
#include "eiem_author_bone_animation.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

// Pure camera animation math, hard-cut sampling, and stage/actor world pose
// composition. No Unity, IL2CPP, or window dependencies.
namespace EiemCameraAnimation {

using Vec3 = std::array<float, 3>;
using Quat = std::array<float, 4>;  // x, y, z, w
using TransformSample = EiemAuthorBoneAnimation::TransformSample;

struct Pose {
  Vec3 position{0.f, 0.f, 0.f};
  Quat rotation{0.f, 0.f, 0.f, 1.f};
  float fov = 60.f;
  float nearClip = 0.f;
  bool hasNear = false;
  bool cut = false;
};

struct Track {
  size_t transformChannel = SIZE_MAX;
  size_t fovChannel = SIZE_MAX;
  size_t nearChannel = SIZE_MAX;
  std::string space = "stage";  // "stage" (latched anchor at start) or "actor" (follow live)
  float heightRef = 0.f;        // > 0 enables height-ratio scaling of local position
  std::vector<uint32_t> cutFrames;  // sorted 0-based sample indices where [i -> i+1] is a hard cut
  std::vector<TransformSample> transforms;
  std::vector<float> fovs;
  std::vector<float> nears;

  bool Valid() const noexcept {
    return transformChannel != SIZE_MAX || !transforms.empty();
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

  const double position = std::clamp(phase, 0.0, 1.0) * double(transforms.size() - 1);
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
  result.cut = hardCut;
  return result;
}

inline Pose ComposeWorldPose(const Pose& local, const Vec3& anchorPos, const Quat& anchorRot,
                             float heightScale = 1.f) {
  if (!ValidPose(local) || !FiniteVec3(anchorPos) || !ValidQuat(anchorRot) ||
      !Finite(heightScale) || heightScale <= 0.f)
    throw std::runtime_error("camera world pose composition received invalid inputs");
  const Quat normAnchor = NormalizeQuat(anchorRot);
  const Vec3 scaled{local.position[0] * heightScale,
                    local.position[1] * heightScale,
                    local.position[2] * heightScale};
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
