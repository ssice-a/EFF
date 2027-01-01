// SPDX-License-Identifier: MIT
#pragma once
// Pure C++17 codec & evaluator for EFFCL01\0 custom-skeleton native cloth/hair layers.
// Zero Unity/IL2CPP dependencies; mathematically identical to tools/Blender/eiem_cloth_layers.py.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace EiemClothLayers {

inline constexpr char kMagic[8] = {'E','F','F','C','L','0','1','\0'};
inline constexpr uint32_t kVersion = 1;
inline constexpr uint32_t kDriverVersion = 2;
inline constexpr uint32_t kMaxPoseSlotId = 12;
inline constexpr uint32_t kMaxDriverPoseSlotId = 254;
inline constexpr uint32_t kMinLoopGaitId = 1;
inline constexpr uint32_t kMaxLoopGaitId = 5;

enum PoseSlotId : uint8_t {
  L2_OpenClose = 0,
  L2_LeanOpenClose = 1,
  L7_TiltFB1 = 2,
  L7_TiltFB2 = 3,
  L7_HairYawD = 4,
  L7_HairYawM = 5,
  L7_HairYawU = 6,
  L7_TailD = 7,
  L7_TailU = 8,
  L8_TiltRL = 9,
  L8_HairRoll = 10,
  L9_IK_L = 11,
  L9_IK_R = 12,
};

enum LoopGaitId : uint8_t {
  L10_Off = 0,
  L10_Idle = 1,
  L10_Walk = 2,
  L10_Run = 3,
  L10_Sprint = 4,
  L10_Wind = 5,
};

enum class WeightPolicyMode : uint8_t {
  KeepAuthored = 0,
  FollowWithFloor = 1,
  FollowVanilla = 2,
};

using TRS10 = std::array<float, 10>; // tx,ty,tz, qx,qy,qz,qw, sx,sy,sz
using Quat4 = std::array<float, 4>;

struct BoneTrack {
  std::string path;
  uint8_t mask = 2; // bit0=T, bit1=R, bit2=S
  std::vector<TRS10> samples;
};

struct PoseSlot {
  uint8_t slotId = 0;
  uint8_t flags = 0; // bit0: ignore DisableClothOverride
  uint16_t sampleCount = 0;
  std::vector<BoneTrack> tracks;
};

struct LoopSlot {
  uint8_t gaitId = 0;
  uint8_t flags = 1; // bit0: cyclic
  uint16_t sampleCount = 0;
  float duration = 1.f;
  std::vector<BoneTrack> tracks;
};

struct InheritLink {
  std::string target;
  std::string source;
  float weight = 1.f;
  uint8_t mask = 2;
  uint8_t flags = 0; // bit0: only when DisableClothOverride > 0 (weighted by DisableClothOverride)
};

struct WeightPolicy {
  std::string groupKey; // author identity hex or suffix; empty = package default
  WeightPolicyMode mode = WeightPolicyMode::KeepAuthored;
  float floorWeight = 0.35f;
};

struct DriverRoute {
  uint8_t kind = 0; // 0 = pose, 1 = loop
  uint8_t slot = 0;
  uint16_t group = 0;
  uint32_t state = 0; // loop Animator fullPathHash, including its high bit
  std::string layer, parent, sample, weight;
};

struct DriverValue {
  // Effective weights already include the Animator layer and parent/child weights.
  float u = 0.f, weight = 0.f, nextU = 0.f, nextWeight = 0.f;
};

using DriverGroups = std::vector<std::vector<size_t>>;

struct Document {
  uint32_t version = kVersion;
  uint32_t flags = 0;
  std::string skeletonId;
  std::vector<PoseSlot> poseSlots;
  std::vector<LoopSlot> loopSlots;
  std::vector<InheritLink> inheritLinks;
  std::vector<WeightPolicy> weightPolicies;
  std::vector<DriverRoute> routes;
  DriverGroups driverGroups; // Derived indices for immutable decoded documents, not serialized.

  bool Empty() const noexcept {
    return poseSlots.empty() && loopSlots.empty() && inheritLinks.empty() && weightPolicies.empty();
  }
};

struct LiveAnimatorParams {
  float cClothCloseOpen = 0.5f;
  float cClothLean = 0.f;
  float cClothLeanRev = 1.f;
  float cClothTiltFB = 0.5f;
  float cClothTiltFBStraight = 1.f;
  float cClothTiltFBBevel = 0.f;
  float cClothTiltLR = 0.5f;
  float cClothIKLegL = 0.f;
  float cClothIKLegR = 0.f;
  float cClothIKDirection = 0.5f;
  float cClothTPoseWeight = 1.f;
  float cHairYaw = 0.5f;
  float cHairRoll = 0.5f;
  float cHairU = 0.f;
  float cHairM = 1.f;
  float cHairD = 0.f;
  float cTailYaw = 0.5f;
  float cTailU = 0.f;
  float cTailD = 1.f;
  float disableClothOverride = 0.f;
  float loopClothLayerWeight = 0.f;
  int gaitA = 0;
  float phaseA = 0.f;
  float weightA = 1.f;
  int gaitB = 0;
  float phaseB = 0.f;
  float weightB = 0.f;
  float windStrength = 0.f;
  uint32_t unavailablePoseMask = 0; // Only applies to legacy fixed-parameter slots.
  std::vector<DriverValue> drivers; // Same order as Document::routes.
};

inline float ResolvePhysicsWeight(WeightPolicyMode mode, float serializedWeight,
                                  float incomingGameWeight, float floorWeight) noexcept {
  const float safeSer = std::isfinite(serializedWeight) ? std::clamp(serializedWeight, 0.f, 1.f) : 1.f;
  if (mode == WeightPolicyMode::KeepAuthored) return safeSer;
  const float safeGame = std::isfinite(incomingGameWeight) ? std::clamp(incomingGameWeight, 0.f, 1.f) : 1.f;
  const float scaled = safeGame * safeSer;
  if (mode == WeightPolicyMode::FollowWithFloor) {
    const float safeFloor = std::isfinite(floorWeight) ? std::clamp(floorWeight, 0.f, 1.f) : 0.35f;
    return std::max(safeFloor, scaled);
  }
  return scaled;
}

inline Quat4 QUnit(Quat4 q) noexcept {
  const double n = std::sqrt(double(q[0])*q[0] + double(q[1])*q[1] + double(q[2])*q[2] + double(q[3])*q[3]);
  if (!std::isfinite(n) || n < 1e-12) return {0.f, 0.f, 0.f, 1.f};
  const float inv = float(1.0 / n);
  return {q[0]*inv, q[1]*inv, q[2]*inv, q[3]*inv};
}

inline Quat4 QInv(const Quat4& q) noexcept { return {-q[0], -q[1], -q[2], q[3]}; }

inline Quat4 QMul(const Quat4& a, const Quat4& b) noexcept {
  return {
    a[3]*b[0] + a[0]*b[3] + a[1]*b[2] - a[2]*b[1],
    a[3]*b[1] - a[0]*b[2] + a[1]*b[3] + a[2]*b[0],
    a[3]*b[2] + a[0]*b[1] - a[1]*b[0] + a[2]*b[3],
    a[3]*b[3] - a[0]*b[0] - a[1]*b[1] - a[2]*b[2]
  };
}

inline Quat4 QSlerp(Quat4 a, Quat4 b, float w) noexcept {
  float d = a[0]*b[0] + a[1]*b[1] + a[2]*b[2] + a[3]*b[3];
  if (d < 0.f) {
    d = -d;
    for (float& x : b) x = -x;
  }
  if (d > 0.9995f) {
    return QUnit({a[0] + w*(b[0]-a[0]), a[1] + w*(b[1]-a[1]),
                  a[2] + w*(b[2]-a[2]), a[3] + w*(b[3]-a[3])});
  }
  const float theta = std::acos(std::clamp(d, -1.f, 1.f));
  const float sinT = std::sin(theta);
  const float la = std::sin((1.f - w) * theta) / sinT;
  const float rb = std::sin(w * theta) / sinT;
  return QUnit({a[0]*la + b[0]*rb, a[1]*la + b[1]*rb,
                a[2]*la + b[2]*rb, a[3]*la + b[3]*rb});
}

inline TRS10 IdentityDelta() noexcept {
  return {0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f};
}

inline TRS10 SampleTrack(const BoneTrack& track, float u, bool cyclic) noexcept {
  const size_t n = track.samples.size();
  if (n == 0) return IdentityDelta();
  if (n == 1) return track.samples[0];
  size_t i0 = 0, i1 = 0;
  float frac = 0.f;
  if (cyclic) {
    const float wrapped = u - std::floor(u);
    const float pos = wrapped * float(n);
    const int base = int(std::floor(pos));
    i0 = size_t(((base % int(n)) + int(n)) % int(n));
    i1 = (i0 + 1) % n;
    frac = pos - std::floor(pos);
  } else {
    const float clamped = std::clamp(u, 0.f, 1.f);
    const float pos = clamped * float(n - 1);
    i0 = std::min(n - 1, size_t(std::floor(pos)));
    i1 = std::min(n - 1, i0 + 1);
    frac = pos - float(i0);
  }
  if (i0 == i1 || frac <= 1e-7f) return track.samples[i0];
  const TRS10& a = track.samples[i0];
  const TRS10& b = track.samples[i1];
  TRS10 out{};
  for (int k = 0; k < 3; ++k) out[k] = a[k] + frac * (b[k] - a[k]);
  Quat4 dq = QSlerp({a[3], a[4], a[5], a[6]}, {b[3], b[4], b[5], b[6]}, frac);
  if (dq[3] < 0.f) for (float& x : dq) x = -x;
  for (int k = 0; k < 4; ++k) out[3 + k] = dq[k];
  for (int k = 0; k < 3; ++k) out[7 + k] = a[7 + k] + frac * (b[7 + k] - a[7 + k]);
  return out;
}

inline void ApplyAdditiveDelta(TRS10& pose, const TRS10& delta, uint8_t mask, float weight) noexcept {
  if (weight <= 1e-6f || mask == 0) return;
  if (mask & 1u) {
    for (int k = 0; k < 3; ++k) pose[k] += weight * delta[k];
  }
  if (mask & 2u) {
    Quat4 dq{delta[3], delta[4], delta[5], delta[6]};
    if (dq[3] < 0.f) for (float& x : dq) x = -x;
    const Quat4 dqS = QSlerp({0.f, 0.f, 0.f, 1.f}, dq, weight);
    const Quat4 q = QUnit(QMul({pose[3], pose[4], pose[5], pose[6]}, dqS));
    for (int k = 0; k < 4; ++k) pose[3 + k] = q[k];
  }
  if (mask & 4u) {
    for (int k = 0; k < 3; ++k) pose[7 + k] *= (1.f + weight * (delta[7 + k] - 1.f));
  }
}

namespace detail {
using Applied = std::unordered_map<std::string, uint8_t>;

inline void MarkApplied(Applied* applied, const std::string& path, uint8_t mask) {
  if (applied && (mask & 7u)) (*applied)[path] |= static_cast<uint8_t>(mask & 7u);
}

struct SlotRef {
  const std::vector<BoneTrack>* tracks = nullptr;
  bool cyclic = false;
  float u = 0.5f;
  float weight = 0.f;
  bool Active() const noexcept {
    return tracks && !tracks->empty() && std::isfinite(u) && std::isfinite(weight) && weight > 1e-6f;
  }
};

inline void ComposeBlendTree(const SlotRef* items, size_t count, float layerWeight,
                             std::unordered_map<std::string, TRS10>& poses, Applied* applied = nullptr) {
  if (!std::isfinite(layerWeight) || layerWeight <= 1e-6f) return;
  size_t active = 0, lastIdx = 0;
  float sumW = 0.f;
  for (size_t k = 0; k < count; ++k) {
    if (items[k].Active()) {
      ++active;
      lastIdx = k;
      sumW += items[k].weight;
    }
  }
  if (active == 0) return;
  if (active == 1) {
    const auto& it = items[lastIdx];
    const float effW = std::clamp(it.weight, 0.f, 1.f) * layerWeight;
    if (effW <= 1e-6f) return;
    for (const auto& tr : *it.tracks) {
      if (tr.samples.empty() || !(tr.mask & 7u)) continue;
      auto found = poses.find(tr.path);
      if (found == poses.end()) continue;
      ApplyAdditiveDelta(found->second, SampleTrack(tr, it.u, it.cyclic), tr.mask, effW);
      MarkApplied(applied, tr.path, tr.mask);
    }
    return;
  }

  struct Accum {
    float dt[3]{};
    float qSum[4]{};
    float dsOff[3]{};
    float wR = 0.f;
    uint8_t mask = 0;
    uint8_t appliedMask = 0;
  };
  std::unordered_map<std::string, Accum> accum;
  const float invNorm = sumW > 1.f ? (1.f / sumW) : 1.f;
  for (size_t k = 0; k < count; ++k) {
    const auto& it = items[k];
    if (!it.Active()) continue;
    const bool contributes = it.weight * invNorm * layerWeight > 1e-6f;
    for (const auto& tr : *it.tracks) {
      if (tr.samples.empty() || !(tr.mask & 7u)) continue;
      if (poses.find(tr.path) == poses.end()) continue;
      const TRS10 d = SampleTrack(tr, it.u, it.cyclic);
      auto& acc = accum[tr.path];
      acc.mask |= tr.mask;
      if (contributes) acc.appliedMask |= tr.mask;
      if (tr.mask & 1u) {
        for (int c = 0; c < 3; ++c) acc.dt[c] += it.weight * d[c];
      }
      if (tr.mask & 2u) {
        Quat4 dq{d[3], d[4], d[5], d[6]};
        if (dq[3] < 0.f) for (float& x : dq) x = -x;
        for (int c = 0; c < 4; ++c) acc.qSum[c] += it.weight * dq[c];
        acc.wR += it.weight;
      }
      if (tr.mask & 4u) {
        for (int c = 0; c < 3; ++c) acc.dsOff[c] += it.weight * (d[7 + c] - 1.f);
      }
    }
  }
  for (const auto& [bp, acc] : accum) {
    const float wId = std::max(0.f, 1.f - acc.wR * invNorm);
    const Quat4 dq = QUnit({acc.qSum[0]*invNorm, acc.qSum[1]*invNorm,
                            acc.qSum[2]*invNorm, acc.qSum[3]*invNorm + wId});
    const TRS10 blended = {
      acc.dt[0]*invNorm, acc.dt[1]*invNorm, acc.dt[2]*invNorm,
      dq[0], dq[1], dq[2], dq[3],
      1.f + acc.dsOff[0]*invNorm, 1.f + acc.dsOff[1]*invNorm, 1.f + acc.dsOff[2]*invNorm
    };
    ApplyAdditiveDelta(poses[bp], blended, acc.mask, layerWeight);
    MarkApplied(applied, bp, acc.appliedMask);
  }
}

inline DriverGroups GroupDrivers(const std::vector<DriverRoute>& routes) {
  // Rotation composition is order dependent. Preserve first group appearance
  // even when its children are interleaved with other trees in the file.
  DriverGroups groups;
  std::map<std::tuple<uint8_t, std::string_view, uint16_t>, size_t> index;
  for (size_t i = 0; i < routes.size(); ++i) {
    const auto& r = routes[i];
    auto [entry, first] = index.try_emplace({r.kind, r.layer, r.group}, groups.size());
    if (first) groups.emplace_back();
    groups[entry->second].push_back(i);
  }
  return groups;
}

inline void ComposeDrivers(const Document& doc, const LiveAnimatorParams& p, float poseGate,
                           std::unordered_map<std::string, TRS10>& poses, Applied* applied) {
  if (doc.routes.empty() || p.drivers.empty()) return;
  const PoseSlot* pose[kMaxDriverPoseSlotId + 1]{};
  const LoopSlot* loop[kMaxLoopGaitId + 1]{};
  for (const auto& s : doc.poseSlots)
    if (s.slotId <= kMaxDriverPoseSlotId) pose[s.slotId] = &s;
  for (const auto& s : doc.loopSlots)
    if (s.gaitId >= kMinLoopGaitId && s.gaitId <= kMaxLoopGaitId) loop[s.gaitId] = &s;

  DriverGroups local;
  if (doc.driverGroups.empty()) local = GroupDrivers(doc.routes); // Documents built in memory.
  const auto& groups = doc.driverGroups.empty() ? local : doc.driverGroups;
  std::vector<SlotRef> items;
  for (const auto& indices : groups) {
    items.clear();
    float maxGate = 0.f;
    for (size_t i : indices) {
      if (i >= doc.routes.size()) continue;
      const auto& r = doc.routes[i];
      const std::vector<BoneTrack>* tracks = nullptr;
      bool cyclic = false;
      float gate = 1.f;
      if (r.kind == 0 && r.slot <= kMaxDriverPoseSlotId && pose[r.slot]) {
        tracks = &pose[r.slot]->tracks;
        if (!(pose[r.slot]->flags & 1u)) gate = poseGate;
      } else if (r.kind == 1 && r.slot <= kMaxLoopGaitId && loop[r.slot]) {
        tracks = &loop[r.slot]->tracks;
        cyclic = (loop[r.slot]->flags & 1u) != 0;
      } else continue;
      maxGate = std::max(maxGate, gate);
      if (i >= p.drivers.size() || gate <= 0.f) continue;
      const auto& v = p.drivers[i];
      auto push = [&](float u, float weight) {
        if (std::isfinite(u) && std::isfinite(weight) && weight > 0.f)
          items.push_back({tracks, cyclic, u, std::min(weight, 1.f) * gate});
      };
      push(v.u, v.weight);
      push(v.nextU, v.nextWeight);
    }
    // Same gate placement as the legacy pose trees, including mixed ignore flags.
    if (items.empty() || maxGate <= 1e-4f) continue;
    for (auto& it : items) it.weight /= maxGate;
    ComposeBlendTree(items.data(), items.size(), maxGate, poses, applied);
  }
}

inline bool ValidUtf8(std::string_view s) noexcept {
  size_t i = 0;
  while (i < s.size()) {
    const auto c = static_cast<unsigned char>(s[i++]);
    if (c < 0x80) continue;
    if (c < 0xc2 || c > 0xf4) return false;
    const size_t left = c < 0xe0 ? 1u : c < 0xf0 ? 2u : 3u;
    if (s.size() - i < left) return false;
    // Reject overlong encodings, UTF-16 surrogates and values above U+10FFFF.
    const auto first = static_cast<unsigned char>(s[i]);
    if ((c == 0xe0 && first < 0xa0) || (c == 0xed && first >= 0xa0) ||
        (c == 0xf0 && first < 0x90) || (c == 0xf4 && first >= 0x90)) return false;
    for (size_t j = 0; j < left; ++j)
      if ((static_cast<unsigned char>(s[i++]) & 0xc0u) != 0x80u) return false;
  }
  return true;
}
} // namespace detail

// Evaluate one frame onto poses (pre-seeded with rest TRS for each driven bone).
// Pass an empty applied map to collect the active T/R/S mask per target. An
// intentional sample at rest still owns its channel, a missing input does not.
inline void EvaluateFrame(const Document& doc, const LiveAnimatorParams& p,
                          std::unordered_map<std::string, TRS10>& poses,
                          const std::unordered_map<std::string, TRS10>* sourceRest = nullptr,
                          const std::unordered_map<std::string, TRS10>* sourceLive = nullptr,
                          std::unordered_map<std::string, uint8_t>* applied = nullptr) {
  if (poses.empty()) return;
  const float disable = std::clamp(p.disableClothOverride, 0.f, 1.f);
  const float poseGate = 1.f - disable;

  const PoseSlot* poseById[kMaxPoseSlotId + 1]{};
  for (const auto& s : doc.poseSlots) {
    if (s.slotId <= kMaxPoseSlotId && !(p.unavailablePoseMask & (1u << s.slotId)))
      poseById[s.slotId] = &s;
  }
  const LoopSlot* loopById[kMaxLoopGaitId + 1]{};
  for (const auto& s : doc.loopSlots) {
    if (s.gaitId >= kMinLoopGaitId && s.gaitId <= kMaxLoopGaitId) loopById[s.gaitId] = &s;
  }
  // A routed slot never falls back to an unrelated legacy parameter or gait,
  // including frames where the current Animator has no matching driver.
  for (const auto& r : doc.routes) {
    if (r.kind == 0 && r.slot <= kMaxPoseSlotId) poseById[r.slot] = nullptr;
    if (r.kind == 1 && r.slot <= kMaxLoopGaitId) loopById[r.slot] = nullptr;
  }
  auto gate = [&](const PoseSlot* s) -> float {
    if (!s) return 0.f;
    return (s->flags & 1u) ? 1.f : poseGate;
  };
  auto refOf = [](const PoseSlot* s, float u, float w) -> detail::SlotRef {
    return {s ? &s->tracks : nullptr, false, u, w};
  };

  // Layer 2: ClothBase
  {
    const PoseSlot* s0 = poseById[L2_OpenClose];
    const PoseSlot* s1 = poseById[L2_LeanOpenClose];
    const float g = std::max(gate(s0), gate(s1));
    if (g > 1e-4f) {
      detail::SlotRef items[2] = {
        refOf(s0, p.cClothCloseOpen, p.cClothLeanRev * (gate(s0) / g)),
        refOf(s1, p.cClothCloseOpen, p.cClothLean * (gate(s1) / g)),
      };
      detail::ComposeBlendTree(items, 2, g, poses, applied);
    }
  }
  // Layer 7: ClothTiltFB + HairPY + Tail
  {
    const PoseSlot* s2 = poseById[L7_TiltFB1];
    const PoseSlot* s3 = poseById[L7_TiltFB2];
    const float g = std::max(gate(s2), gate(s3));
    if (g > 1e-4f) {
      detail::SlotRef items[2] = {
        refOf(s2, p.cClothTiltFB, p.cClothTiltFBStraight * (gate(s2) / g)),
        refOf(s3, p.cClothTiltFB, p.cClothTiltFBBevel * (gate(s3) / g)),
      };
      detail::ComposeBlendTree(items, 2, g, poses, applied);
    }
  }
  {
    const PoseSlot* s4 = poseById[L7_HairYawD];
    const PoseSlot* s5 = poseById[L7_HairYawM];
    const PoseSlot* s6 = poseById[L7_HairYawU];
    const float g = std::max({gate(s4), gate(s5), gate(s6)});
    if (g > 1e-4f) {
      detail::SlotRef items[3] = {
        refOf(s4, p.cHairYaw, p.cHairD * (gate(s4) / g)),
        refOf(s5, p.cHairYaw, p.cHairM * (gate(s5) / g)),
        refOf(s6, p.cHairYaw, p.cHairU * (gate(s6) / g)),
      };
      detail::ComposeBlendTree(items, 3, g, poses, applied);
    }
  }
  {
    const PoseSlot* s7 = poseById[L7_TailD];
    const PoseSlot* s8 = poseById[L7_TailU];
    const float g = std::max(gate(s7), gate(s8));
    if (g > 1e-4f) {
      detail::SlotRef items[2] = {
        refOf(s7, p.cTailYaw, p.cTailD * (gate(s7) / g)),
        refOf(s8, p.cTailYaw, p.cTailU * (gate(s8) / g)),
      };
      detail::ComposeBlendTree(items, 2, g, poses, applied);
    }
  }
  // Layer 8: ClothTiltRL + HairRoll
  if (const PoseSlot* s9 = poseById[L8_TiltRL]; gate(s9) > 1e-4f) {
    detail::SlotRef item = refOf(s9, p.cClothTiltLR, 1.f);
    detail::ComposeBlendTree(&item, 1, gate(s9), poses, applied);
  }
  if (const PoseSlot* s10 = poseById[L8_HairRoll]; gate(s10) > 1e-4f) {
    detail::SlotRef item = refOf(s10, p.cHairRoll, 1.f);
    detail::ComposeBlendTree(&item, 1, gate(s10), poses, applied);
  }
  // Layer 9: ClothIK
  if (const PoseSlot* s11 = poseById[L9_IK_L]; p.cClothIKLegL > 1e-4f && gate(s11) > 1e-4f) {
    detail::SlotRef item = refOf(s11, p.cClothIKDirection, p.cClothIKLegL);
    detail::ComposeBlendTree(&item, 1, gate(s11), poses, applied);
  }
  if (const PoseSlot* s12 = poseById[L9_IK_R]; p.cClothIKLegR > 1e-4f && gate(s12) > 1e-4f) {
    detail::SlotRef item = refOf(s12, p.cClothIKDirection, p.cClothIKLegR);
    detail::ComposeBlendTree(&item, 1, gate(s12), poses, applied);
  }
  // Layer 10: LoopClothAddLayer (supports live Animator cross-fade between gaitA & gaitB + Wind)
  const float loopW = std::clamp(p.loopClothLayerWeight, 0.f, 1.f);
  if (loopW > 1e-4f) {
    const float wind = std::clamp(p.windStrength, 0.f, 1.f);
    const LoopSlot* wSlot = loopById[L10_Wind];
    detail::SlotRef items[3]{};
    size_t nItems = 0;
    auto pushGait = [&](int g, float phase, float gw) {
      if (g < 1 || g > 4 || gw <= 1e-4f) return;
      const LoopSlot* ls = loopById[g];
      if (!ls) return;
      const float nonWindW = (wSlot && wind > 1e-4f) ? (gw * (1.f - wind)) : gw;
      items[nItems++] = {&ls->tracks, (ls->flags & 1u) != 0, phase, nonWindW};
    };
    pushGait(p.gaitA, p.phaseA, p.weightA);
    pushGait(p.gaitB, p.phaseB, p.weightB);
    if (wSlot && wind > 1e-4f && nItems > 0) {
      items[nItems++] = {&wSlot->tracks, (wSlot->flags & 1u) != 0, p.phaseA, wind};
    }
    if (nItems > 0) detail::ComposeBlendTree(items, nItems, loopW, poses, applied);
  }
  if (!doc.routes.empty()) detail::ComposeDrivers(doc, p, poseGate, poses, applied);
  // Optional reference-bone live delta inheritance
  if (sourceRest && sourceLive && !doc.inheritLinks.empty()) {
    for (const auto& link : doc.inheritLinks) {
      auto pt = poses.find(link.target);
      if (pt == poses.end()) continue;
      auto sr = sourceRest->find(link.source);
      auto sl = sourceLive->find(link.source);
      if (sr == sourceRest->end() || sl == sourceLive->end()) continue;
      if (!std::isfinite(link.weight)) continue;
      float w = std::clamp(link.weight, 0.f, 1.f);
      if (link.flags & 1u) w *= disable;
      if (!std::isfinite(w) || w <= 1e-6f || !(link.mask & 7u)) continue;
      const auto& r = sr->second;
      const auto& l = sl->second;
      auto finite = [](float value) { return std::isfinite(value); };
      if (!std::all_of(r.begin(), r.end(), finite) || !std::all_of(l.begin(), l.end(), finite)) continue;
      Quat4 dq = QUnit(QMul(QInv({r[3], r[4], r[5], r[6]}), {l[3], l[4], l[5], l[6]}));
      if (dq[3] < 0.f) for (float& x : dq) x = -x;
      const TRS10 delta = {
        l[0] - r[0], l[1] - r[1], l[2] - r[2],
        dq[0], dq[1], dq[2], dq[3],
        std::abs(r[7]) > 1e-8f ? (l[7] / r[7]) : 1.f,
        std::abs(r[8]) > 1e-8f ? (l[8] / r[8]) : 1.f,
        std::abs(r[9]) > 1e-8f ? (l[9] / r[9]) : 1.f,
      };
      ApplyAdditiveDelta(pt->second, delta, link.mask, w);
      detail::MarkApplied(applied, link.target, link.mask);
    }
  }
}

inline Document Decode(const unsigned char* data, size_t size) {
  auto req = [](bool ok, const char* msg) {
    if (!ok) throw std::runtime_error(msg);
  };
  req(data != nullptr && size >= 16 && std::memcmp(data, kMagic, 8) == 0, "EFFCL01 bad magic");
  size_t off = 8;
  auto readU8 = [&]() -> uint8_t { req(off + 1 <= size, "EFFCL01 truncated u8"); return data[off++]; };
  auto readU16 = [&]() -> uint16_t {
    req(off + 2 <= size, "EFFCL01 truncated u16");
    uint16_t v = 0; std::memcpy(&v, data + off, 2); off += 2; return v;
  };
  auto readU32 = [&]() -> uint32_t {
    req(off + 4 <= size, "EFFCL01 truncated u32");
    uint32_t v = 0; std::memcpy(&v, data + off, 4); off += 4; return v;
  };
  auto readF32 = [&]() -> float {
    req(off + 4 <= size, "EFFCL01 truncated f32");
    float v = 0; std::memcpy(&v, data + off, 4); off += 4;
    req(std::isfinite(v), "EFFCL01 nonfinite float");
    return v;
  };
  Document doc;
  doc.version = readU32();
  const bool routed = doc.version == kDriverVersion;
  req(doc.version == kVersion || routed, "EFFCL01 unsupported version");
  auto readStr16 = [&]() -> std::string {
    const uint16_t len = readU16();
    req(off + len <= size, "EFFCL01 truncated string");
    std::string s(reinterpret_cast<const char*>(data + off), len);
    off += len;
    req(s.find('\0') == std::string::npos, "EFFCL01 embedded NUL");
    req(!routed || detail::ValidUtf8(s), "EFFCL01 invalid UTF-8");
    return s;
  };

  doc.flags = readU32();
  doc.skeletonId = readStr16();

  bool hasPose[kMaxDriverPoseSlotId + 1]{}, hasLoop[kMaxLoopGaitId + 1]{};
  const uint32_t poseCount = readU32();
  req(poseCount <= (routed ? kMaxDriverPoseSlotId + 1 : 64u), "EFFCL01 excessive pose slot count");
  doc.poseSlots.reserve(poseCount);
  for (uint32_t i = 0; i < poseCount; ++i) {
    PoseSlot s;
    s.slotId = readU8();
    s.flags = readU8();
    s.sampleCount = readU16();
    const uint32_t boneCount = readU32();
    req(s.slotId <= (routed ? kMaxDriverPoseSlotId : kMaxPoseSlotId) &&
        s.sampleCount >= 2 && s.sampleCount <= 256 && boneCount <= 4096,
        "EFFCL01 invalid pose slot");
    req(!routed || !hasPose[s.slotId], "EFFCL01 duplicate pose slot");
    hasPose[s.slotId] = true;
    s.tracks.reserve(boneCount);
    for (uint32_t b = 0; b < boneCount; ++b) {
      BoneTrack tr;
      tr.path = readStr16();
      tr.mask = readU8();
      tr.samples.resize(s.sampleCount);
      for (uint16_t k = 0; k < s.sampleCount; ++k) {
        for (int c = 0; c < 10; ++c) tr.samples[k][c] = readF32();
      }
      s.tracks.push_back(std::move(tr));
    }
    doc.poseSlots.push_back(std::move(s));
  }

  const uint32_t loopCount = readU32();
  req(loopCount <= 32, "EFFCL01 excessive loop slot count");
  doc.loopSlots.reserve(loopCount);
  for (uint32_t i = 0; i < loopCount; ++i) {
    LoopSlot s;
    s.gaitId = readU8();
    s.flags = readU8();
    s.sampleCount = readU16();
    s.duration = readF32();
    const uint32_t boneCount = readU32();
    req(s.gaitId >= kMinLoopGaitId && s.gaitId <= kMaxLoopGaitId &&
        s.sampleCount >= 2 && s.sampleCount <= 1024 && s.duration > 0.f && boneCount <= 4096,
        "EFFCL01 invalid loop slot");
    req(!routed || !hasLoop[s.gaitId], "EFFCL01 duplicate loop slot");
    hasLoop[s.gaitId] = true;
    s.tracks.reserve(boneCount);
    for (uint32_t b = 0; b < boneCount; ++b) {
      BoneTrack tr;
      tr.path = readStr16();
      tr.mask = readU8();
      tr.samples.resize(s.sampleCount);
      for (uint16_t k = 0; k < s.sampleCount; ++k) {
        for (int c = 0; c < 10; ++c) tr.samples[k][c] = readF32();
      }
      s.tracks.push_back(std::move(tr));
    }
    doc.loopSlots.push_back(std::move(s));
  }

  const uint32_t linkCount = readU32();
  req(linkCount <= 4096, "EFFCL01 excessive inherit link count");
  doc.inheritLinks.reserve(linkCount);
  for (uint32_t i = 0; i < linkCount; ++i) {
    InheritLink l;
    l.target = readStr16();
    l.source = readStr16();
    l.weight = readF32();
    l.mask = readU8();
    l.flags = readU8();
    (void)readU16();
    doc.inheritLinks.push_back(std::move(l));
  }

  const uint32_t polCount = readU32();
  req(polCount <= 1024, "EFFCL01 excessive weight policy count");
  doc.weightPolicies.reserve(polCount);
  for (uint32_t i = 0; i < polCount; ++i) {
    WeightPolicy pol;
    pol.groupKey = readStr16();
    const uint8_t m = readU8();
    req(m <= 2, "EFFCL01 invalid weight policy mode");
    pol.mode = WeightPolicyMode(m);
    (void)readU8(); (void)readU8(); (void)readU8();
    pol.floorWeight = readF32();
    doc.weightPolicies.push_back(std::move(pol));
  }

  if (routed) {
    const uint32_t count = readU32();
    req(count > 0 && count <= 4096 && count <= (size - off) / 16, "EFFCL01 invalid route count");
    doc.routes.reserve(count);
    std::set<std::pair<std::string_view, uint8_t>> poseKeys;
    std::set<std::pair<std::string_view, uint32_t>> loopKeys;
    bool boundPose[kMaxDriverPoseSlotId + 1]{};
    for (uint32_t i = 0; i < count; ++i) {
      auto& r = doc.routes.emplace_back();
      r.kind = readU8();
      r.slot = readU8();
      r.group = readU16();
      r.state = readU32();
      r.layer = readStr16();
      r.parent = readStr16();
      r.sample = readStr16();
      r.weight = readStr16();
      req(!r.layer.empty() && r.kind <= 1, "EFFCL01 invalid driver kind or layer");
      if (r.kind == 0) {
        req(r.slot <= kMaxDriverPoseSlotId && hasPose[r.slot], "EFFCL01 missing routed pose slot");
        req(!r.state && !r.sample.empty(), "EFFCL01 invalid pose route");
        req(poseKeys.emplace(r.layer, r.slot).second, "EFFCL01 duplicate pose route");
        boundPose[r.slot] = true;
      } else {
        req(r.slot <= kMaxLoopGaitId && hasLoop[r.slot], "EFFCL01 missing routed loop slot");
        req(r.state && r.parent.empty() && r.sample.empty() && r.weight.empty(), "EFFCL01 invalid loop route");
        // Multiple Animator states can legitimately share one loop clip.
        req(loopKeys.emplace(r.layer, r.state).second, "EFFCL01 duplicate loop state");
      }
    }
    for (const auto& s : doc.poseSlots)
      req(s.slotId <= kMaxPoseSlotId || boundPose[s.slotId], "EFFCL01 extra pose slot without route");
    doc.driverGroups = detail::GroupDrivers(doc.routes);
  }
  req(off == size, "EFFCL01 trailing bytes");
  return doc;
}

} // namespace EiemClothLayers
