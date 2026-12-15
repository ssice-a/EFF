#pragma once
#include "eiem_contact_ik.h"
#include "eiem_pointer_interact.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

// Pure C++ Generic Procedural Bone-Chain Solver (`do=solve chain_pose`).
//
// Strictly game-agnostic and anatomy-agnostic math primitives driven 100% by INI declarations
// ([Collider*], [ChainDriver*], and [Rule*] fields):
//   - Solves arbitrary bone chains B_0 -> B_1 -> ... -> B_k (including branching trees) in pure
//     C++ forward kinematics from INI-declared landmark transforms.
//   - Composes four orthogonal, INI-configurable kinematic primitives:
//       1) Bind-tilt-preserving World-Gravity / Plumb-Line Drape along B_0..B_k
//          (exact zero distortion at standing rest; smooth drape when tilted; singularity-free).
//       2) Generic Multi-Driver Directional Follow (0..4 INI-declared [ChainDriver*] definitions)
//          using singularity-free 3D elevation projection, optional smoothstep lead-in, optional
//          root clearance shift, optional progressive seam split, and optional 360-deg ring coupling.
//       3) Generic Analytical Tapered-Capsule & Ground-Plane Pre-Clearance over arbitrary
//          INI-declared [Collider*] capsules with automatic bind-pose self-penetration calibration.
//       4) Frame-rate-independent Pre-Collision Temporal Smoothing (softens motion without ever
//          lag-clipping into fast-moving colliders).
//
// Zero Unity/Windows dependencies, zero hardcoded bone names, zero hardcoded body-part dimensions;
// deterministic, allocation-free on hot path, microsecond-fast.
namespace EiemChainPose {
using EiemContactIk::Add;
using EiemContactIk::Cross;
using EiemContactIk::Dot;
using EiemContactIk::Length;
using EiemContactIk::LengthSq;
using EiemContactIk::NormalizeVec;
using EiemContactIk::Orthogonal;
using EiemContactIk::Quat;
using EiemContactIk::QuatAxisAngle;
using EiemContactIk::QuatConj;
using EiemContactIk::QuatFromTo;
using EiemContactIk::QuatMul;
using EiemContactIk::QuatNormalize;
using EiemContactIk::QuatRotate;
using EiemContactIk::QuatSlerp;
using EiemContactIk::Scale;
using EiemContactIk::Sub;
using EiemContactIk::Vec3;
using EiemContactIk::kPi;

inline constexpr size_t kMaxCapsules = 32;
inline constexpr size_t kMaxDrivers = 4;

// INI-declared tapered capsule specification between two arbitrary skeleton bones A -> B.
struct CapsuleSpec {
  float extendA = 0.f;       // offset along normalize(B - A) applied to endpoint A (meters * effScale)
  float extendB = 0.f;       // offset along normalize(B - A) applied to endpoint B (meters * effScale)
  float radiusA = 0.06f;     // capsule radius at A (meters * effScale)
  float radiusB = 0.06f;     // capsule radius at B (meters * effScale)
  float scaleBias = 0.f;     // effScale = scaleBias + (1 - scaleBias) * bodyScale (0 => linear bodyScale)
  float leverSlope = 0.65f;  // reachable lever-arm bound when a link's root enters the capsule
  float outwardGuard = 0.f;  // >0 biases push direction toward outward + outwardGuard * max(0, frontness) * frameUp
};

// Runtime world/root-space tapered capsule built from two landmark positions + CapsuleSpec.
struct TaperedCapsule {
  Vec3 a{0.f, 0.f, 0.f};
  Vec3 b{0.f, 0.f, 0.f};
  Vec3 mid{0.f, 0.f, 0.f};
  float boundR = 0.f;
  float rA = 0.f;
  float rB = 0.f;
  float leverSlope = 0.65f;
  float outwardGuard = 0.f;
  bool valid = false;
};

struct CapsuleSet {
  std::array<TaperedCapsule, kMaxCapsules> caps{};
  size_t count = 0;
  float groundY = 0.f;
  bool hasGround = false;
};

// INI-declared kinematic behavior parameters for one [ChainDriver*].
struct DriverConfig {
  float gainScale = 1.f;
  float maxAngleRatio = 1.f;
  float secondaryWeight = 0.f;
  bool secondaryBackOnly = false;
  float leadInRampDeg = 16.f;
  float shiftStartDeg = 45.f;
  float shiftFullDeg = 90.f;
  float shiftUpRatio = 0.45f;
  // Optional progressive root/child split & high-seam lock (rootShare=1.0 puts 100% on B_0).
  float rootShare = 1.f;
  float seamHeightLow = 0.f;
  float seamHeightHigh = 0.f;
  float seamBridgeMin = 0.f;
  float seamBridgeHeightMin = 0.f;
  float seamChild1Share = 1.f;
  float seamChild2Share = 0.f;
  // Directional strength weights & ring coupling flags.
  bool useDirectionalLift = true;
  bool ringCoupled = false;
  float sideBias = 1.0f;
  float sideSlope = 1.6f;
  // Optional bind-time eligibility bounds relative to driver midline (in bodyScale units).
  float eligibleRootMin = -1e6f;
  float eligibleRootMax = 1e6f;
  float eligibleTipMax = 1e6f;
  float eligibleSpanBelow = 0.f;
  float eligibleSpanAbove = 0.f;
};

// Per-frame driver state in driver-frame local space (evaluated ONCE per character per frame).
struct DriverFrame {
  bool active = false;
  Vec3 frameUp{0.f, 1.f, 0.f};
  Vec3 bindDirL{0.f, -1.f, 0.f};
  Vec3 bindDirR{0.f, -1.f, 0.f};
  Vec3 curDirL{0.f, -1.f, 0.f};
  Vec3 curDirR{0.f, -1.f, 0.f};
  bool hasSecondary = false;
  Vec3 bindSecL{0.f, -1.f, 0.f};
  Vec3 bindSecR{0.f, -1.f, 0.f};
  Vec3 curSecL{0.f, -1.f, 0.f};
  Vec3 curSecR{0.f, -1.f, 0.f};
  DriverConfig cfg;
};

// All INI-controllable solver parameters (evaluated from rule expressions per frame).
struct ChainParams {
  bool groundEnabled = false;
  float gravity = 0.55f;
  float gravityRoot = 0.15f;
  float gravityTip = 0.85f;
  float gravityMaxAngleDeg = 85.f;
  float preserveRestTilt = 1.0f;
  float driverWeight = 0.85f;
  float frontLift = 1.0f;
  float backLift = 1.0f;
  float sideLift = 0.85f;
  float leadInDeg = 6.0f;
  float clearanceShift = 0.f;
  float colliderScale = 0.95f;
  float colliderMargin = 0.018f;
  float groundOffset = 0.025f;
  float ringCoupling = 0.f;
  float maxAngleDeg = 88.f;
  float childMaxAngleDeg = 65.f;
  float smoothing = 0.16f;
  float postSmoothing = 0.f;
  float maxAngularSpeedDeg = 0.f;
  int colliderDepth = -1;
  bool postClothClamp = false;
};

// Static bind-time description of one link B_i inside a bone chain.
struct LinkSpec {
  int parentLink = -1;
  int depth = 0;
  float depthRatio = 0.f;
  Vec3 restLocalPos{0.f, 0.f, 0.f};
  Quat restLocalRot{0.f, 0.f, 0.f, 1.f};
  Vec3 restLocalScale{1.f, 1.f, 1.f};
  Vec3 restDirLocal{0.f, -1.f, 0.f};
  Vec3 outwardLocal{0.f, 0.f, 1.f};
  float segLen = 0.10f;
  float restTiltFromDownRad = 0.f;
  std::array<float, kMaxCapsules> bindPt1Dist{};
  std::array<float, kMaxCapsules> bindPt2Dist{};
  std::array<float, kMaxCapsules> bindTipDist{};
  float bindTipHeightAboveGround = 10.f;

  LinkSpec() noexcept {
    bindPt1Dist.fill(1e6f);
    bindPt2Dist.fill(1e6f);
    bindTipDist.fill(1e6f);
  }
};

// Static bind-time geometric relation between a chain root B_0 and ONE INI-declared [ChainDriver*].
struct ChainDriverBinding {
  Vec3 outwardFrame{0.f, 0.f, 1.f};
  Vec3 hingeParentLocal{-1.f, 0.f, 0.f};
  Vec3 outwardParentLocal{0.f, 0.f, 1.f};
  Vec3 upParentLocal{0.f, 1.f, 0.f};
  float frontness = 1.f;
  float rightness = 0.f;
  float wL = 0.f;
  float wR = 0.f;
  float heightAboveMid = 0.f;
  float parentAboveRoot = 0.f;
  bool eligible = false;
};

// Static bind-time description of a chain root B_0 and its bound drivers.
struct ChainRootSpec {
  Vec3 outwardParentLocal{0.f, 0.f, 1.f};
  Vec3 upParentLocal{0.f, 1.f, 0.f};
  float frontness = 1.f;
  float bodyScale = 1.f;
  float parentPosUnitScale = 1.f;
  size_t driverCount = 0;
  std::array<ChainDriverBinding, kMaxDrivers> drivers{};
};

struct SolvedLink {
  Vec3 localPos{0.f, 0.f, 0.f};
  Quat localRot{0.f, 0.f, 0.f, 1.f};
  Vec3 worldPos{0.f, 0.f, 0.f};
  Quat worldRot{0.f, 0.f, 0.f, 1.f};
  Vec3 worldScale{1.f, 1.f, 1.f};
  bool moved = false;
};

// --- Generic helper math ---

inline float SoftKneeClamp(float raw, float maxVal) noexcept {
  if (!(maxVal > 1e-5f)) return 0.f;
  if (raw <= 0.f) return 0.f;
  const float softStart = maxVal * 0.86f;
  if (raw <= softStart) return raw;
  const float excess = raw - softStart;
  const float head = maxVal - softStart;
  return (std::min)(maxVal, softStart + head * (excess / (excess + head)));
}

inline float QuatAngleRad(const Quat& a, const Quat& b) noexcept {
  const float d = std::clamp(std::fabs(a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]), 0.f, 1.f);
  return 2.f * std::acos(d);
}

inline Quat ClampQuatDeviation(const Quat& q, const Quat& rest, float maxRad) noexcept {
  if (!(maxRad > 1e-4f)) return rest;
  const float ang = QuatAngleRad(q, rest);
  if (ang <= maxRad) return q;
  const float t = std::clamp(maxRad / ang, 0.f, 1.f);
  return QuatSlerp(rest, q, t);
}

inline Quat QuatNlerpShortest(const Quat& a, Quat b, float t) noexcept {
  t = std::clamp(t, 0.f, 1.f);
  if (a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0.f) {
    b = {-b[0], -b[1], -b[2], -b[3]};
  }
  return QuatNormalize({
      a[0] + (b[0] - a[0]) * t,
      a[1] + (b[1] - a[1]) * t,
      a[2] + (b[2] - a[2]) * t,
      a[3] + (b[3] - a[3]) * t,
  });
}

inline Quat QuatClampStep(const Quat& prev, const Quat& target, float maxStepRad) noexcept {
  if (!(maxStepRad > 1e-4f)) return target;
  const float ang = QuatAngleRad(prev, target);
  if (ang <= maxStepRad) return target;
  return QuatSlerp(prev, target, std::clamp(maxStepRad / ang, 0.f, 1.f));
}

inline float SmoothStep(float edge0, float edge1, float x) noexcept {
  if (std::fabs(edge1 - edge0) <= 1e-6f) return x >= edge1 ? 1.f : 0.f;
  const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}

inline float ClosestPointOnSegmentSq(const Vec3& p, const Vec3& a, const Vec3& b,
                                     Vec3& outClosest, float& outT) noexcept {
  const Vec3 ab = Sub(b, a);
  const float abSq = LengthSq(ab);
  if (abSq <= 1e-8f) {
    outClosest = a;
    outT = 0.f;
    return LengthSq(Sub(p, a));
  }
  outT = std::clamp(Dot(Sub(p, a), ab) / abSq, 0.f, 1.f);
  outClosest = Add(a, Scale(ab, outT));
  return LengthSq(Sub(p, outClosest));
}

inline float ClosestPointOnSegment(const Vec3& p, const Vec3& a, const Vec3& b,
                                   Vec3& outClosest, float& outT) noexcept {
  return std::sqrt(ClosestPointOnSegmentSq(p, a, b, outClosest, outT));
}

// Analytical closest points between segment P(s) = p0 + s*(p1-p0) and Q(t) = q0 + t*(q1-q0),
// s,t in [0,1]. Catches mid-segment thigh/knee/calf crossings between discrete link samples.
inline float ClosestPointsBetweenSegmentsSq(const Vec3& p0, const Vec3& p1,
                                            const Vec3& q0, const Vec3& q1,
                                            float& outS, float& outT,
                                            Vec3& outPtP, Vec3& outPtQ) noexcept {
  const Vec3 d1 = Sub(p1, p0);
  const Vec3 d2 = Sub(q1, q0);
  const Vec3 r = Sub(p0, q0);
  const float a = Dot(d1, d1);
  const float e = Dot(d2, d2);
  const float f = Dot(d2, r);
  float s = 0.f, t = 0.f;
  if (a <= 1e-8f && e <= 1e-8f) {
    s = 0.f;
    t = 0.f;
  } else if (a <= 1e-8f) {
    s = 0.f;
    t = std::clamp(f / e, 0.f, 1.f);
  } else {
    const float c = Dot(d1, r);
    if (e <= 1e-8f) {
      t = 0.f;
      s = std::clamp(-c / a, 0.f, 1.f);
    } else {
      const float b = Dot(d1, d2);
      const float denom = a * e - b * b;
      s = (denom > 1e-8f) ? std::clamp((b * f - c * e) / denom, 0.f, 1.f) : 0.f;
      t = (b * s + f) / e;
      if (t < 0.f) {
        t = 0.f;
        s = std::clamp(-c / a, 0.f, 1.f);
      } else if (t > 1.f) {
        t = 1.f;
        s = std::clamp((b - c) / a, 0.f, 1.f);
      }
    }
  }
  outS = s;
  outT = t;
  outPtP = Add(p0, Scale(d1, s));
  outPtQ = Add(q0, Scale(d2, t));
  return LengthSq(Sub(outPtP, outPtQ));
}

// Singularity-free, C-infinity-smooth 3D limb elevation projection toward outwardFrame:
//   horiz = d - down * dot(d, down), elevToward(d) = acos(dot(d, down)) * max(0, dot(horiz/|horiz|, outward))^0.65.
// Sub-linear azimuth lobe (^0.65) preserves full front/side skirt lift during wide abducted squats.
// Guaranteed 0.0 at bind rest, exact monotonic elevation across [0, pi], and ZERO blowup near theta -> pi.
inline float SingularityFreeLiftRad(const Vec3& curDir, const Vec3& bindDir,
                                    const Vec3& outwardFrame, const Vec3& frameDown) noexcept {
  auto elevToward = [&](const Vec3& d) noexcept -> float {
    const float down = std::clamp(Dot(d, frameDown), -1.f, 1.f);
    const float theta = std::acos(down);
    const Vec3 horiz = Sub(d, Scale(frameDown, down));
    const float hLen = Length(horiz);
    if (hLen <= 1e-4f) return 0.f;
    const float cosAz = Dot(Scale(horiz, 1.f / hLen), outwardFrame);
    if (cosAz <= 0.f) return 0.f;
    return theta * std::pow(cosAz, 0.65f);
  };
  return (std::max)(0.f, elevToward(curDir) - elevToward(bindDir));
}

// Builds ONE generic analytical tapered capsule from two world/root points + INI CapsuleSpec.
inline TaperedCapsule BuildCapsuleFromPoints(const Vec3& pA, const Vec3& pB,
                                             const CapsuleSpec& spec, float bodyScale) noexcept {
  TaperedCapsule out;
  const float s = std::clamp(bodyScale, 0.25f, 3.0f);
  const float bias = std::clamp(spec.scaleBias, 0.f, 1.f);
  const float effS = bias + (1.f - bias) * s;
  const Vec3 diff = Sub(pB, pA);
  const Vec3 dir = (LengthSq(diff) > 1e-8f) ? NormalizeVec(diff, {0.f, 1.f, 0.f}) : Vec3{0.f, 1.f, 0.f};
  out.a = Add(pA, Scale(dir, spec.extendA * effS));
  out.b = Add(pB, Scale(dir, spec.extendB * effS));
  out.rA = (std::max)(0.f, spec.radiusA * effS);
  out.rB = (std::max)(0.f, spec.radiusB * effS);
  out.mid = Scale(Add(out.a, out.b), 0.5f);
  out.boundR = 0.5f * Length(Sub(out.b, out.a)) + (std::max)(out.rA, out.rB);
  out.leverSlope = std::clamp(spec.leverSlope, 0.05f, 2.0f);
  out.outwardGuard = std::clamp(spec.outwardGuard, 0.f, 2.0f);
  out.valid = (out.rA > 1e-4f || out.rB > 1e-4f);
  return out;
}

// Calibrates bind-pose distances at 35%, 68%, and 100% along the segment (matching
// ResolveLinkCollisions) and ground clearance for exact 0-degree T-pose invariance.
inline void CalibrateLinkCapsules(LinkSpec& link, const Vec3& bindPos, const Vec3& bindTip,
                                  const CapsuleSet& bindCaps) noexcept {
  const Vec3 seg = Sub(bindTip, bindPos);
  const Vec3 bindPt1 = Add(bindPos, Scale(seg, 0.35f));
  const Vec3 bindPt2 = Add(bindPos, Scale(seg, 0.68f));
  const size_t n = (std::min)(bindCaps.count, kMaxCapsules);
  for (size_t c = 0; c < kMaxCapsules; ++c) {
    if (c >= n || !bindCaps.caps[c].valid) {
      link.bindPt1Dist[c] = 1e6f;
      link.bindPt2Dist[c] = 1e6f;
      link.bindTipDist[c] = 1e6f;
      continue;
    }
    Vec3 q{};
    float t = 0.f;
    link.bindPt1Dist[c] = ClosestPointOnSegment(bindPt1, bindCaps.caps[c].a, bindCaps.caps[c].b, q, t);
    link.bindPt2Dist[c] = ClosestPointOnSegment(bindPt2, bindCaps.caps[c].a, bindCaps.caps[c].b, q, t);
    link.bindTipDist[c] = ClosestPointOnSegment(bindTip, bindCaps.caps[c].a, bindCaps.caps[c].b, q, t);
  }
  link.bindTipHeightAboveGround = bindCaps.hasGround ? (bindTip[1] - bindCaps.groundY) : 10.f;
}

// Computes singularity-free directional lift angle (radians) for ONE generic [ChainDriver*].
inline float ComputeDriverLiftRad(const ChainDriverBinding& bind, const DriverFrame& drv,
                                  const ChainParams& p) noexcept {
  if (!drv.active || !bind.eligible) return 0.f;
  const float gain = std::clamp(p.driverWeight, 0.f, 2.0f) * std::clamp(drv.cfg.gainScale, 0.f, 3.0f);
  if (gain <= 1e-4f) return 0.f;
  const float maxDeg = std::clamp(p.maxAngleDeg, 5.f, 145.f) * std::clamp(drv.cfg.maxAngleRatio, 0.05f, 1.5f);

  float dirStrength = 1.f;
  if (drv.cfg.useDirectionalLift) {
    const float wF = (std::max)(0.f, bind.frontness) * (std::max)(0.f, bind.frontness);
    const float wB = (std::max)(0.f, -bind.frontness) * (std::max)(0.f, -bind.frontness);
    const float wS = bind.rightness * bind.rightness;
    dirStrength = (std::max)(0.f, wF * p.frontLift + wB * p.backLift + wS * p.sideLift);
    if (dirStrength <= 1e-4f) return 0.f;
  }

  const Vec3 frameDown = Scale(drv.frameUp, -1.f);
  float liftL = SingularityFreeLiftRad(drv.curDirL, drv.bindDirL, bind.outwardFrame, frameDown);
  float liftR = SingularityFreeLiftRad(drv.curDirR, drv.bindDirR, bind.outwardFrame, frameDown);
  if (drv.hasSecondary && drv.cfg.secondaryWeight > 1e-4f &&
      (!drv.cfg.secondaryBackOnly || bind.frontness < -0.15f)) {
    const float secL = SingularityFreeLiftRad(drv.curSecL, drv.bindSecL, bind.outwardFrame, frameDown);
    const float secR = SingularityFreeLiftRad(drv.curSecR, drv.bindSecR, bind.outwardFrame, frameDown);
    const float sw = std::clamp(drv.cfg.secondaryWeight, 0.f, 2.f);
    liftL = (std::max)(liftL, secL * sw);
    liftR = (std::max)(liftR, secR * sw);
  }
  const float liftDeg = (std::max)(bind.wL * liftL, bind.wR * liftR) * (180.f / kPi);
  if (liftDeg <= 1e-4f) return 0.f;

  float leadTerm = 0.f;
  if (drv.cfg.useDirectionalLift && p.leadInDeg > 1e-4f && drv.cfg.leadInRampDeg > 1e-3f) {
    const float t = std::clamp(liftDeg / drv.cfg.leadInRampDeg, 0.f, 1.f);
    const float smoothT = t * t * (3.f - 2.f * t);
    leadTerm = std::clamp(p.leadInDeg, 0.f, 35.f) * smoothT;
  }
  const float rawDeg = (gain * liftDeg + leadTerm) * dirStrength;
  return SoftKneeClamp(rawDeg, maxDeg) * (kPi / 180.f);
}

// Bind-tilt-preserving world gravity alignment:
//   - Returns exact curDirW when upright within bind rest tilt.
//   - Smoothly attenuates bind flare as parent tilts away from upright.
//   - Singularity-free even when completely inverted (uses fallbackAxisW).
inline Vec3 ComputeGravityAlignedDir(const Vec3& curDirW, float restTiltRad, float weight,
                                     float preserveRestTilt, float maxAngleDeg,
                                     const Vec3& fallbackAxisW,
                                     float parentUpright = 1.f) noexcept {
  if (weight <= 1e-4f) return curDirW;
  const Vec3 g{0.f, -1.f, 0.f};
  const float cosCur = std::clamp(Dot(curDirW, g), -1.f, 1.f);
  const float thetaCur = std::acos(cosCur);
  const float uprightAtten = std::clamp(parentUpright, 0.f, 1.f);
  const float effRestTilt = std::clamp(restTiltRad, 0.f, kPi) * std::clamp(preserveRestTilt, 0.f, 1.f) * uprightAtten;
  const float excess = thetaCur - effRestTilt;
  if (excess <= 1e-4f) return curDirW;

  const float maxRad = std::clamp(maxAngleDeg, 5.f, 165.f) * (kPi / 180.f);
  float pull = SoftKneeClamp(excess * std::clamp(weight, 0.f, 1.f), maxRad);
  // Smoothly attenuate pull in angle space near the upside-down zenith (thetaCur -> pi)
  // so inverted poses never spin 180 deg or avalanche along B_0..B_k as Cross(curDirW, g) crosses zero.
  pull *= SmoothStep(kPi, kPi - 1.25f, thetaCur);
  pull = (std::min)(pull, thetaCur);
  if (pull <= 1e-4f) return curDirW;

  Vec3 axis = Cross(curDirW, g);
  const float axisLen = Length(axis);
  if (axisLen > 1e-5f) {
    axis = Scale(axis, 1.f / axisLen);
  } else {
    Vec3 ortho = Sub(fallbackAxisW, Scale(curDirW, Dot(fallbackAxisW, curDirW)));
    axis = LengthSq(ortho) > 1e-6f ? NormalizeVec(ortho) : Orthogonal(curDirW);
  }
  return NormalizeVec(QuatRotate(QuatAxisAngle(axis, pull), curDirW), curDirW);
}

// Singularity-free, C-infinity unit-length outward normal perpendicular to `capAxis`:
//   align    = Dot(capAxis, outwardFallbackW)
//   outPerp  = outwardFallbackW - capAxis * align
//   signedUp = (frameUpW - capAxis * Dot(frameUpW, capAxis)) * align
// - At standing (capAxis = -frameUpW): align = 0 -> returns exact outwardFallbackW.
// - Side strands as leg lifts forward (0..180 deg): align = 0 -> outPerp stays constant +outward
//   with ZERO 180-deg inward flip when capAxis passes horizontal!
// - Front strands kicking forward (0..150 deg): blends smoothly from +outward to +frameUpW (top of thigh).
// - Back strands while seated (leg forward, align < 0): blends smoothly toward -frameUpW (downward, never up through thigh).
inline Vec3 ComputePreferredOutward(const Vec3& capAxis, const Vec3& outwardFallbackW,
                                    const Vec3& frameUpW, float frontness = 1.f) noexcept {
  const float align = Dot(capAxis, outwardFallbackW);
  const Vec3 outPerp = Sub(outwardFallbackW, Scale(capAxis, align));
  const Vec3 upPerp = Sub(frameUpW, Scale(capAxis, Dot(frameUpW, capAxis)));
  // Guard against downward flip when a front/side skirt strand hits a backward-folded calf
  // in deep squat (capAxis points backward -> align < 0 while frontness > -0.25): neutralize
  // downward signedUp so front/side hems always push forward/outward instead of tucking under!
  float signedAlign = align;
  float backwardCalfGuardW = 0.f;
  if (align < 0.f && frontness > -0.25f) {
    const float frontW = SmoothStep(-0.25f, 0.15f, frontness);
    const float backDownW = SmoothStep(0.35f, -0.10f, Dot(capAxis, frameUpW));
    backwardCalfGuardW = frontW * backDownW;
    signedAlign = align * (1.f - backwardCalfGuardW);
  }
  const Vec3 signedUp = Scale(upPerp, signedAlign);
  // Attenuate outPerp smoothly only after it turns opposite to signedUp (limb lifted past 90 deg).
  const float outW = SmoothStep(-0.35f, 0.10f, Dot(outPerp, signedUp));
  Vec3 combined = Add(Scale(outPerp, outW), signedUp);
  if (backwardCalfGuardW > 1e-4f) {
    // On a backward-folded calf, outPerp itself tilts strongly downward (-Y). Blend smoothly
    // toward raw outwardFallbackW so front/side hems push cleanly forward instead of tucking under!
    const Vec3 outUnit = NormalizeVec(outwardFallbackW, {0.f, 0.f, 1.f});
    const Vec3 curUnit = (LengthSq(combined) > 1e-6f) ? NormalizeVec(combined, outUnit) : outUnit;
    combined = Add(Scale(curUnit, 1.f - backwardCalfGuardW), Scale(outUnit, backwardCalfGuardW));
  }
  if (LengthSq(combined) > 1e-6f) return NormalizeVec(combined, outwardFallbackW);
  if (LengthSq(upPerp) > 1e-6f) return NormalizeVec(upPerp, frameUpW);
  if (LengthSq(outPerp) > 1e-6f) return NormalizeVec(outPerp, outwardFallbackW);
  return NormalizeVec(outwardFallbackW, {0.f, 0.f, 1.f});
}

// Projects a single link's world segment (posW -> posW + dirW * segLen) outside all INI-declared
// analytical tapered capsules and optional ground plane using simultaneous weighted (Jacobi)
// clearance so overlapping symmetric capsules push smoothly along their bisector with ZERO ping-pong.
inline void ResolveLinkCollisions(const LinkSpec& link, const Vec3& posW,
                                  const CapsuleSet& caps, const ChainParams& p,
                                  const Vec3& outwardFallbackW,
                                  Quat& ioRotW, Vec3& ioDirW,
                                  float frontness = 1.f,
                                  const Vec3& frameUpW = {0.f, 1.f, 0.f},
                                  float worldScale = 1.f,
                                  bool hasActiveDriver = false,
                                  const Quat* restWorldRot = nullptr,
                                  float maxSwingRad = 0.f,
                                  float bindRelaxT = 0.f) noexcept {
  const float ws = std::clamp(worldScale, 0.1f, 10.f);
  const float segLen = (std::max)(0.01f * ws, link.segLen * ws);
  const float capScale = std::clamp(p.colliderScale, 0.25f, 1.8f);
  const float margin = std::clamp(p.colliderMargin, 0.f, 0.12f) * ws;
  const size_t nCaps = (std::min)(caps.count, kMaxCapsules);

  if (nCaps > 0) {
    std::array<float, kMaxCapsules> cachedRootDist{};
    std::array<uint8_t, kMaxCapsules> capActive{};
    std::array<Vec3, kMaxCapsules> capPref{};
    for (size_t c = 0; c < nCaps; ++c) {
      const auto& cap = caps.caps[c];
      if (!cap.valid) continue;
      if (link.bindTipDist[c] < 0.015f) continue;
      // Fast bounding-sphere early reject before computing segment distance or sqrt!
      const float maxReach = segLen + cap.boundR * (std::max)(1.f, capScale) + margin + 0.02f * ws;
      if (LengthSq(Sub(posW, cap.mid)) > maxReach * maxReach) continue;
      Vec3 rootClosest{};
      float rootT = 0.f;
      cachedRootDist[c] = ClosestPointOnSegment(posW, cap.a, cap.b, rootClosest, rootT);
      if (cap.outwardGuard > 1e-4f && hasActiveDriver) {
        const Vec3 capAxis = NormalizeVec(Sub(cap.b, cap.a), {0.f, -1.f, 0.f});
        capPref[c] = ComputePreferredOutward(capAxis, outwardFallbackW, frameUpW, frontness);
      }
      capActive[c] = 1;
    }

    // Up to 4 Jacobi passes (early-exits on pass 0 if hitCount == 0 -> zero cost when clear):
    // evaluates all capsules against the same current direction simultaneously, combines
    // penetration-weighted deltas cleanly along the bisector, and reliably escapes deep squat overlaps.
    struct CapHit {
      Vec3 delta{0.f, 0.f, 0.f};
      float dLen = 0.f;
    };
    std::array<CapHit, kMaxCapsules> hits{};

    for (int pass = 0; pass < 4; ++pass) {
      Vec3 sumVec{0.f, 0.f, 0.f};
      float sumW = 0.f;
      size_t hitCount = 0;
      const Vec3 curDir = ioDirW;
      const Vec3 tipW = Add(posW, Scale(curDir, segLen));

      for (size_t c = 0; c < nCaps; ++c) {
        if (!capActive[c]) continue;
        const auto& cap = caps.caps[c];
        const float rootDist = cachedRootDist[c];
        const bool useGuard = (cap.outwardGuard > 1e-4f && hasActiveDriver);

        // Smooth urgency-squared blending across discrete samples (0.35, 0.68, 1.0) plus
        // exact continuous segment-to-segment closest point eliminates inter-sample knee pokes.
        Vec3 ptDeltaSum{0.f, 0.f, 0.f};
        float ptWSum = 0.f;
        float maxPtLen = 0.f;
        float maxPtPen = 0.f;
        float bestREff = 0.01f;

        auto evalPoint = [&](float frac, float bindDistRaw) {
          const float ptLen = segLen * frac;
          if (ptLen < 0.008f * ws) return;
          const float bindDistLimit = (bindDistRaw < 10.f) ? (bindDistRaw * ws) : bindDistRaw;
          const Vec3 ptW = Add(posW, Scale(curDir, ptLen));
          Vec3 closest{};
          float t = 0.f;
          const float distSq = ClosestPointOnSegmentSq(ptW, cap.a, cap.b, closest, t);
          const float rawR = (cap.rA + (cap.rB - cap.rA) * t) * capScale + margin;
          // At standing rest (bindRelaxT=0), clamp capsule radius to standing clearance so
          // tight skirts never pop outward. As limbs flex (squat/kick/sit, bindRelaxT -> 1),
          // smoothly relax toward full rawR so thighs cannot pierce the skirt!
          float rEff = rawR;
          if (bindDistLimit < 10.f) {
            const float restClamped = (std::min)(rawR, (std::max)(0.f, bindDistLimit - 0.002f * ws));
            rEff = restClamped + (rawR - restClamped) * std::clamp(bindRelaxT, 0.f, 1.f);
          }
          if (rootDist < rEff) {
            const float effSlope = cap.leverSlope + (0.95f - cap.leverSlope) * std::clamp(bindRelaxT, 0.f, 1.f) * 0.5f;
            rEff = (std::min)(rEff, rootDist + effSlope * ptLen);
          }
          if (rEff <= 1e-4f || distSq >= rEff * rEff) return;
          const float dist = std::sqrt(distSq);
          const float pen = rEff - dist;
          if (pen <= 1e-5f) return;

          const float urg = pen / (std::max)(0.02f * ws, ptLen);

          Vec3 pushDir{};
          if (dist > 1e-4f) {
            pushDir = Scale(Sub(ptW, closest), 1.f / dist);
          } else {
            pushDir = useGuard ? capPref[c] : NormalizeVec(outwardFallbackW, Orthogonal(curDir));
          }
          const float centerW = 1.f - SmoothStep(0.08f * rEff, 0.45f * rEff, dist);
          float wrongHemiW = 0.f;
          if (useGuard) {
            const Vec3& pref = capPref[c];
            // Zero-crossing-free orthogonal hemisphere steering:
            // - Safe outside contact (dPref >= 0.25) is 100% untouched.
            // - Centerline pass (dist -> 0) smoothly yields to `pref` (0 deg left-right flip).
            // - Wrong-hemisphere contact (dPref < 0.25) smoothly lifts the `pref` component to
            //   a strictly positive floor `minOut` proportional to outwardGuard (NEVER crosses zero!).
            const float guard = std::clamp(cap.outwardGuard, 0.f, 1.f);
            const float dPref = Dot(pushDir, pref);
            const Vec3 tVec = Sub(pushDir, Scale(pref, dPref));
            const float wrongT = SmoothStep(0.25f, -0.30f, dPref);
            wrongHemiW = SmoothStep(0.10f, -0.25f, dPref);
            const float minOut = 0.25f + 0.65f * guard;
            const float liftedDp = dPref + (minOut - dPref) * wrongT;
            const float effDp = (std::max)(liftedDp, centerW * minOut);
            pushDir = NormalizeVec(Add(Scale(tVec, 1.f - centerW), Scale(pref, effDp)), pref);
          } else if (centerW > 1e-4f) {
            // Even for torso/pelvis capsules with outwardGuard=0, smoothly yield to outwardFallbackW
            // perpendicular to the capsule axis near the centerline so links never flip 180 deg left/right!
            const Vec3 capAxis = NormalizeVec(Sub(cap.b, cap.a), {0.f, 1.f, 0.f});
            const Vec3 outPerp = Sub(outwardFallbackW, Scale(capAxis, Dot(outwardFallbackW, capAxis)));
            const Vec3 fbDir = LengthSq(outPerp) > 1e-6f
                                   ? NormalizeVec(outPerp, outwardFallbackW)
                                   : NormalizeVec(outwardFallbackW, Orthogonal(curDir));
            const Vec3 blendedPush = Add(Scale(pushDir, 1.f - centerW), Scale(fbDir, centerW));
            pushDir = LengthSq(blendedPush) > 1e-6f ? NormalizeVec(blendedPush, fbDir) : fbDir;
          }
          // C1-continuous ray-exit displacement: exact 0.0 at pen -> 0. On safe-side grazes keeps
          // gentle ramp (0.85*rEff) and lever cap (0.90*ptLen); when trapped on the wrong/underside
          // hemisphere of a flexed thigh/calf (wrongHemiW -> 1), smoothly unlocks full ray-exit
          // clearance so links escape completely instead of getting stuck inside the thigh!
          const float bDot = Dot(Sub(ptW, closest), pushDir);
          const float disc = (std::max)(0.f, bDot * bDot + (rEff * rEff - dist * dist));
          const float rawRayExit = (std::max)(pen, -bDot + std::sqrt(disc));
          const float leverCapMul = 0.90f + 0.75f * wrongHemiW;
          const float rayExit = (std::min)(rawRayExit, pen + ptLen * leverCapMul);
          const float baseRamp = SmoothStep(0.f, 0.85f * rEff, pen);
          const float exitRamp = baseRamp + (1.f - baseRamp) * wrongHemiW;
          const float pushDist = pen + (rayExit - pen) * exitRamp;
          const Vec3 clearedPt = Add(ptW, Scale(pushDir, pushDist));
          const Vec3 toCleared = Sub(clearedPt, posW);
          if (LengthSq(toCleared) <= 1e-7f) return;
          const Vec3 candDir = NormalizeVec(toCleared, curDir);
          const Vec3 delta = Sub(candDir, curDir);
          const float dLen = Length(delta);
          if (dLen <= 1e-6f) return;
          const float pw = urg * urg;
          ptDeltaSum = Add(ptDeltaSum, Scale(delta, pw));
          ptWSum += pw;
          if (dLen > maxPtLen) maxPtLen = dLen;
          if (pen > maxPtPen) { maxPtPen = pen; bestREff = rEff; }
        };

        // Evaluate all 3 sample points even on short 4.5-6.5cm skirt links (evalPoint guards ptLen >= 8mm).
        if (link.bindPt1Dist[c] >= 0.015f) {
          evalPoint(0.35f, link.bindPt1Dist[c]);
        }
        if (link.bindPt2Dist[c] >= 0.015f) {
          evalPoint(0.68f, link.bindPt2Dist[c]);
        }
        evalPoint(1.0f, link.bindTipDist[c]);

        // Continuous segment-to-segment closest point test catches knees/calves poking through
        // the middle of a skirt bone between the discrete 35%/68%/100% samples.
        {
          float segS = 0.f, capT = 0.f;
          Vec3 segPt{}, capPt{};
          const float segDistSq = ClosestPointsBetweenSegmentsSq(posW, tipW, cap.a, cap.b, segS, capT, segPt, capPt);
          const float capMaxR = (std::max)(cap.rA, cap.rB) * capScale + margin;
          if (segS > 0.14f && segS < 0.96f && segDistSq < capMaxR * capMaxR) {
            float interpBind = link.bindTipDist[c];
            if (segS <= 0.35f) {
              interpBind = link.bindPt1Dist[c];
            } else if (segS <= 0.68f) {
              const float u = (segS - 0.35f) / 0.33f;
              interpBind = link.bindPt1Dist[c] + (link.bindPt2Dist[c] - link.bindPt1Dist[c]) * u;
            } else {
              const float u = (segS - 0.68f) / 0.32f;
              interpBind = link.bindPt2Dist[c] + (link.bindTipDist[c] - link.bindPt2Dist[c]) * u;
            }
            if (interpBind >= 0.015f) {
              evalPoint(segS, interpBind);
            }
          }
        }

        if (ptWSum > 1e-10f) {
          Vec3 bestDelta = Scale(ptDeltaSum, 1.f / ptWSum);
          float dLen = Length(bestDelta);
          if (dLen > 1e-5f) {
            if (maxPtLen > dLen) {
              bestDelta = Scale(bestDelta, maxPtLen / dLen);
              dLen = maxPtLen;
            }
            const float w = maxPtPen / (std::max)(0.01f * ws, bestREff);
            sumVec = Add(sumVec, Scale(bestDelta, w));
            sumW += w;
            hits[hitCount++] = {bestDelta, dLen};
          }
        }
      }

      if (hitCount == 0 || sumW <= 1e-8f) break;
      const Vec3 avgDir = Scale(sumVec, 1.f / sumW);
      const float avgLen = Length(avgDir);
      if (avgLen <= 1e-6f) break;

      const Vec3 u = Scale(avgDir, 1.f / avgLen);
      float reqLen = avgLen;
      float maxSingle = 0.f;
      for (size_t hi = 0; hi < hitCount; ++hi) {
        const float dLen = hits[hi].dLen;
        maxSingle = (std::max)(maxSingle, dLen);
        const float ratio = Dot(hits[hi].delta, u) / (std::max)(1e-6f, dLen);
        const float alignW = SmoothStep(0.15f, 0.55f, ratio);
        if (alignW > 1e-4f) {
          const float needed = dLen / (std::max)(0.45f, ratio);
          const float boosted = dLen + ((std::min)(needed, dLen * 1.45f) - dLen) * alignW;
          reqLen = (std::max)(reqLen, boosted);
        }
      }
      reqLen = (std::min)(reqLen, maxSingle * 1.45f);
      const Vec3 newDirW = NormalizeVec(Add(curDir, Scale(u, reqLen)), curDir);
      // Bound per-pass step so (maxSwingRad + maxPassRad) <= 170 deg < 180 deg, mathematically
      // preventing rotW from ever crossing the 180-deg antipodal cut of ClampQuatDeviation!
      const float maxPassRad = (restWorldRot && maxSwingRad > 1e-4f)
                                   ? std::clamp((kPi - 0.18f) - maxSwingRad, 0.35f, 1.05f)
                                   : 1.05f;
      const Quat identQ{0.f, 0.f, 0.f, 1.f};
      const Quat deltaQ = QuatClampStep(identQ, QuatFromTo(curDir, newDirW), maxPassRad);
      ioRotW = QuatMul(deltaQ, ioRotW);
      if (restWorldRot && maxSwingRad > 1e-4f) {
        ioRotW = ClampQuatDeviation(ioRotW, *restWorldRot, maxSwingRad);
      }
      ioDirW = NormalizeVec(QuatRotate(ioRotW, link.restDirLocal), newDirW);
    }
  }

  // Optional ground plane pooling while respecting bindTipHeightAboveGround for 0-pop rest.
  // Singularity-free horizontal azimuth blending + smooth upper-lift cap (eliminates both
  // 180-deg vertical flips and 71-deg threshold cliffs when sitting/kneeling/lying near floorY).
  if (p.groundEnabled && caps.hasGround) {
    const float reqOffset = std::clamp(p.groundOffset, 0.f, 0.25f) * ws;
    const float bindFloorH = link.bindTipHeightAboveGround * ws;
    const float effOffset = (bindFloorH < reqOffset)
                                ? (std::max)(0.f, bindFloorH - 0.002f * ws)
                                : reqOffset;
    const float floorY = caps.groundY + effOffset;
    const Vec3 tipW = Add(posW, Scale(ioDirW, segLen));
    if (tipW[1] < floorY) {
      // C-infinity, globally non-singular outward azimuth projection:
      // Hyperbolic smooth-ReLU on the outward component guarantees strictly positive outward
      // projection everywhere on S^2 (zero 180-deg antipodal flip when rawHoriz points inward!).
      const Vec3 rawHoriz{ioDirW[0], 0.f, ioDirW[2]};
      const Vec3 outHoriz = NormalizeVec({outwardFallbackW[0], 0.f, outwardFallbackW[2]}, {0.f, 0.f, 1.f});
      const Vec3 sideHoriz{outHoriz[2], 0.f, -outHoriz[0]};
      const float f = Dot(rawHoriz, outHoriz);
      const float s = Dot(rawHoriz, sideHoriz);
      constexpr float kSmoothEps = 0.06f;
      const float fOut = 0.5f * (f + std::sqrt(f * f + kSmoothEps * kSmoothEps));
      const Vec3 horiz = NormalizeVec(Add(Scale(outHoriz, fOut), Scale(sideHoriz, s)), outHoriz);
      // Smoothly cap upward floor slope at +0.12*segLen (~+7 deg) so links whose roots sit below
      // floorY pool flat along the floor with ZERO 71-deg cliff or upward inversion!
      const float dy = std::clamp(floorY - posW[1], -segLen * 0.98f, segLen * 0.12f);
      const float horizLen = std::sqrt((std::max)(0.f, segLen * segLen - dy * dy));
      const Vec3 newDirW = NormalizeVec({horiz[0] * horizLen, dy, horiz[2] * horizLen}, ioDirW);
      const Quat deltaQ = QuatFromTo(ioDirW, newDirW);
      ioRotW = QuatMul(deltaQ, ioRotW);
      if (restWorldRot && maxSwingRad > 1e-4f) {
        ioRotW = ClampQuatDeviation(ioRotW, *restWorldRot, maxSwingRad);
      }
      ioDirW = NormalizeVec(QuatRotate(ioRotW, link.restDirLocal), newDirW);
    }
  }
}

// Solves an entire bone chain (B_0 -> B_1 -> ... -> B_k, topological parent-before-child order)
// driven by arbitrary INI-declared drivers and analytical capsules.
inline void SolveChain(const ChainRootSpec& rootSpec,
                       const std::vector<LinkSpec>& links,
                       const Vec3& chainParentWorldPos,
                       const Quat& chainParentWorldRot,
                       const Vec3& chainParentWorldScale,
                       const std::array<float, kMaxDrivers>& driverLifts,
                       const std::array<DriverConfig, kMaxDrivers>& driverCfgs,
                       size_t driverCount,
                       const CapsuleSet& caps,
                       const ChainParams& p,
                       std::vector<Quat>* ioPrevSmoothed,
                       std::vector<SolvedLink>& outLinks,
                       float dt = 1.f / 60.f,
                       float worldScale = 1.f,
                       const EiemPointerInteract::ChainAttractor* attractors = nullptr,
                       size_t attractorCount = 0,
                       float globalFlexRad = 0.f) noexcept {
  const size_t n = links.size();
  outLinks.resize(n);
  if (n == 0) return;

  const float maxRootRad = std::clamp(p.maxAngleDeg, 5.f, 145.f) * (kPi / 180.f);
  const float maxChildRad = std::clamp(p.childMaxAngleDeg, 5.f, 145.f) * (kPi / 180.f);
  const float gravStrength = std::clamp(p.gravity, 0.f, 1.f);
  const float gravRoot = std::clamp(p.gravityRoot, 0.f, 1.f);
  const float gravTip = std::clamp(p.gravityTip, 0.f, 1.f);
  const float smoothing = std::clamp(p.smoothing, 0.f, 0.85f);
  const float postSmoothing = std::clamp(p.postSmoothing, 0.f, 0.85f);
  const bool freezeHistory = (dt <= 1e-6f);
  const float clampedDt = freezeHistory ? (1.f / 60.f) : std::clamp(dt, 1.f / 240.f, 0.1f);
  const float alpha = (!freezeHistory && smoothing > 0.001f) ? (1.f - std::pow(smoothing, clampedDt * 60.f)) : 1.f;
  const float postAlpha = (!freezeHistory && postSmoothing > 0.001f) ? (1.f - std::pow(postSmoothing, clampedDt * 60.f)) : 1.f;
  const float maxStepRad = (!freezeHistory && p.maxAngularSpeedDeg > 1e-2f)
                               ? (std::clamp(p.maxAngularSpeedDeg, 30.f, 3600.f) * (kPi / 180.f) * clampedDt)
                               : 0.f;

  // Decoupled temporal state inside ioPrevSmoothed (size = 2*n + 1):
  //   [0 .. n-1]  = prevFinal   (post-collision output history, NEVER fed back into pre-collision!)
  //   [n .. 2n-1] = prevPreCol  (pure driver+gravity+attractor pre-collision history)
  //   [2n]        = prevShift   (smoothed root clearanceShift offset)
  // Keeping pre-collision and post-collision histories strictly decoupled eliminates
  // nonlinear feedback limit-cycle oscillations (which previously shook even static poses!).
  const size_t stateSize = 2 * n + 1;
  bool hasPrevSmoothed = false;
  if (ioPrevSmoothed) {
    if (ioPrevSmoothed->size() == stateSize) {
      hasPrevSmoothed = true;
    } else {
      ioPrevSmoothed->resize(stateSize);
      for (size_t i = 0; i < n; ++i) {
        (*ioPrevSmoothed)[i] = links[i].restLocalRot;
        (*ioPrevSmoothed)[n + i] = links[i].restLocalRot;
      }
      (*ioPrevSmoothed)[2 * n] = {0.f, 0.f, 0.f, 1.f};
      hasPrevSmoothed = true;
    }
  }

  const bool hasChildAtDepth1 = (n >= 2);
  const bool hasChildAtDepth2 = (n >= 3);
  const float effScale = (std::max)(0.55f, rootSpec.bodyScale);
  const size_t nDrv = (std::min)({driverCount, rootSpec.driverCount, kMaxDrivers});

  // Precompute per-driver root/child lift splits and high-seam lock strictly from INI DriverConfig.
  struct PreparedDriver {
    float rootAng = 0.f;
    float child1Ang = 0.f;
    float child2Ang = 0.f;
    float totalAng = 0.f;
    float seamT = 0.f;
    Vec3 hingeWorld{-1.f, 0.f, 0.f};
    bool lockSeam = false;
  };
  std::array<PreparedDriver, kMaxDrivers> prepDrv{};
  bool anyLockSeamRoot = false;
  bool anyDriverConfigured = false;
  for (size_t d = 0; d < nDrv; ++d) {
    const auto& db = rootSpec.drivers[d];
    const auto& dc = driverCfgs[d];
    if (!db.eligible) continue;
    anyDriverConfigured = true;
    auto& pd = prepDrv[d];
    const float drvMaxRad = maxRootRad * std::clamp(dc.maxAngleRatio, 0.05f, 1.5f);
    pd.totalAng = std::clamp(driverLifts[d], 0.f, drvMaxRad);
    pd.hingeWorld = NormalizeVec(QuatRotate(chainParentWorldRot, db.hingeParentLocal), {-1.f, 0.f, 0.f});

    float seamT = 0.f;
    if (hasChildAtDepth1 && (dc.seamBridgeMin > 1e-4f || dc.seamHeightHigh > dc.seamHeightLow + 1e-4f)) {
      const float normH = db.heightAboveMid / effScale;
      const float normBridge = db.parentAboveRoot / effScale;
      if (dc.seamBridgeMin > 1e-4f && normBridge > dc.seamBridgeMin && normH > dc.seamBridgeHeightMin) {
        seamT = 1.f;
      } else if (dc.seamHeightHigh > dc.seamHeightLow + 1e-4f) {
        seamT = std::clamp((normH - dc.seamHeightLow) / (dc.seamHeightHigh - dc.seamHeightLow), 0.f, 1.f);
      }
    }
    pd.seamT = seamT;
    pd.lockSeam = (seamT >= 0.99f);
    if (pd.lockSeam) anyLockSeamRoot = true;

    const float baseShare = hasChildAtDepth1 ? std::clamp(dc.rootShare, 0.f, 1.f) : 1.f;
    const float rootShare = baseShare * (1.f - seamT);
    pd.rootAng = pd.totalAng * rootShare;
    const float rem = (std::max)(0.f, pd.totalAng - pd.rootAng);
    if (pd.lockSeam && hasChildAtDepth2 && (dc.seamChild1Share + dc.seamChild2Share > 1e-4f)) {
      const float sumS = dc.seamChild1Share + dc.seamChild2Share;
      pd.child1Ang = rem * (dc.seamChild1Share / sumS);
      pd.child2Ang = rem * (dc.seamChild2Share / sumS);
    } else {
      pd.child1Ang = rem;
      pd.child2Ang = 0.f;
    }
  }

  const Vec3 rootOutwardW = NormalizeVec(QuatRotate(chainParentWorldRot, rootSpec.outwardParentLocal), {0.f, 0.f, 1.f});
  const Vec3 parentUpW = NormalizeVec(QuatRotate(chainParentWorldRot, rootSpec.upParentLocal), {0.f, 1.f, 0.f});
  const float parentUpright = std::clamp(parentUpW[1], 0.f, 1.f);
  float maxDrvLiftRad = 0.f;
  for (size_t d = 0; d < nDrv; ++d) {
    if (rootSpec.drivers[d].eligible) maxDrvLiftRad = (std::max)(maxDrvLiftRad, prepDrv[d].totalAng);
  }
  // Combine per-strand lift with global limb flexion so side/back/high-seam strands also relax
  // capsule radii from tight standing clearance to full thigh/calf protection during deep squats!
  const float effectiveFlexRad = (std::max)(maxDrvLiftRad, globalFlexRad);
  const float bindRelaxT = SmoothStep(0.12f, 0.48f, effectiveFlexRad);

  for (size_t i = 0; i < n; ++i) {
    const auto& link = links[i];
    const bool isRoot = (link.parentLink < 0 || size_t(link.parentLink) >= i);
    const Vec3 pPosW = isRoot ? chainParentWorldPos : outLinks[size_t(link.parentLink)].worldPos;
    const Quat pRotW = isRoot ? chainParentWorldRot : outLinks[size_t(link.parentLink)].worldRot;
    const Vec3 pScaleW = isRoot ? chainParentWorldScale : outLinks[size_t(link.parentLink)].worldScale;

    Vec3 localPos = link.restLocalPos;
    Quat localRotBase = link.restLocalRot;

    float activeLiftHere = 0.f;
    if (isRoot) {
      for (size_t d = 0; d < nDrv; ++d) {
        const auto& db = rootSpec.drivers[d];
        const auto& dc = driverCfgs[d];
        const auto& pd = prepDrv[d];
        if (!db.eligible || pd.rootAng <= 0.002f) continue;
        localRotBase = QuatMul(QuatAxisAngle(db.hingeParentLocal, pd.rootAng), localRotBase);
        activeLiftHere = (std::max)(activeLiftHere, pd.rootAng);
        const float shiftWeight = 1.f - pd.seamT;
        if (dc.useDirectionalLift && p.clearanceShift > 1e-4f && shiftWeight > 0.01f &&
            dc.shiftFullDeg > dc.shiftStartDeg + 1e-3f) {
          const float gainDenom = (std::max)(0.5f, p.driverWeight * (std::max)(0.1f, dc.gainScale));
          const float eqLiftDeg = (pd.totalAng * (180.f / kPi)) / gainDenom;
          const float cU = std::clamp((eqLiftDeg - dc.shiftStartDeg) / (dc.shiftFullDeg - dc.shiftStartDeg), 0.f, 1.f);
          const float rise = cU * cU * (3.f - 2.f * cU);
          const float shiftLocal = std::clamp(p.clearanceShift, 0.f, 0.08f) * shiftWeight *
                                   rootSpec.bodyScale * rootSpec.parentPosUnitScale * rise;
          localPos = Add(localPos,
                         Add(Scale(db.outwardParentLocal, shiftLocal),
                             Scale(db.upParentLocal, shiftLocal * dc.shiftUpRatio)));
        }
      }
      if (hasPrevSmoothed && !freezeHistory) {
        const Vec3 targetShift = Sub(localPos, link.restLocalPos);
        auto& prevShiftQ = (*ioPrevSmoothed)[2 * n];
        auto isFin3 = [](const Vec3& v) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); };
        if (smoothing > 0.01f) {
          const Vec3 prevShift = isFin3({prevShiftQ[0], prevShiftQ[1], prevShiftQ[2]})
                                     ? Vec3{prevShiftQ[0], prevShiftQ[1], prevShiftQ[2]}
                                     : Vec3{0.f, 0.f, 0.f};
          const Vec3 smShift = isFin3(targetShift) ? Add(prevShift, Scale(Sub(targetShift, prevShift), alpha)) : prevShift;
          if (isFin3(smShift)) {
            localPos = Add(link.restLocalPos, smShift);
            prevShiftQ = {smShift[0], smShift[1], smShift[2], 1.f};
          }
        } else if (isFin3(targetShift)) {
          prevShiftQ = {targetShift[0], targetShift[1], targetShift[2], 1.f};
        }
      }
    }

    const Vec3 scaledLocalPos{localPos[0] * pScaleW[0], localPos[1] * pScaleW[1], localPos[2] * pScaleW[2]};
    const Vec3 posW = Add(pPosW, QuatRotate(pRotW, scaledLocalPos));
    Quat rotW = QuatMul(pRotW, localRotBase);

    const float linkMaxSwing = (isRoot || (anyLockSeamRoot && link.depth == 1)) ? maxRootRad : maxChildRad;
    if (!isRoot && (link.depth == 1 || link.depth == 2)) {
      for (size_t d = 0; d < nDrv; ++d) {
        if (!rootSpec.drivers[d].eligible) continue;
        const auto& pd = prepDrv[d];
        const float cLift = (link.depth == 1) ? pd.child1Ang : pd.child2Ang;
        if (cLift > 0.002f) {
          const float applied = (std::min)(cLift, linkMaxSwing * 0.95f);
          rotW = QuatMul(QuatAxisAngle(pd.hingeWorld, applied), rotW);
          activeLiftHere = (std::max)(activeLiftHere, applied);
        }
      }
    }
    Vec3 dirW = NormalizeVec(QuatRotate(rotW, link.restDirLocal), {0.f, -1.f, 0.f});
    const Vec3 outwardW = rootOutwardW;

    // 2. Bind-tilt-preserving World-Gravity drape along B_0..B_k.
    //    Attenuate strongly on upper/mid links (depth <= 1) during active leg flexion so gravity
    //    cannot sag B_1 back into thighs, while allowing lower hem links (depth >= 2) past the knees
    //    to drape naturally (deep-squat anti-clip on depth >= 2 is guaranteed by post-gravity
    //    ResolveLinkCollisions + enforceHardCollision with colliderDepth = -1).
    const bool lockSeamRoot = (isRoot && anyLockSeamRoot);
    if (!lockSeamRoot && gravStrength > 1e-4f) {
      const float strandFlexAtten =
          (link.depth <= 1) ? (std::max)(activeLiftHere, effectiveFlexRad * 0.85f) : activeLiftHere;
      const float liftAtten = (strandFlexAtten > 0.01f)
                                  ? std::clamp(1.f - strandFlexAtten / 0.72f, 0.f, 1.f)
                                  : 1.f;
      const float wLink = gravStrength * liftAtten * (gravRoot + (gravTip - gravRoot) * link.depthRatio);
      if (wLink > 1e-4f) {
        const Vec3 gravFallback =
            (isRoot && nDrv > 0 && rootSpec.drivers[0].eligible)
                ? NormalizeVec(QuatRotate(pRotW, rootSpec.drivers[0].hingeParentLocal), Orthogonal(dirW))
                : NormalizeVec(Cross(outwardW, dirW), Orthogonal(dirW));
        const Vec3 dirG = ComputeGravityAlignedDir(
            dirW, link.restTiltFromDownRad, wLink, p.preserveRestTilt, p.gravityMaxAngleDeg,
            gravFallback, parentUpright);
        const Quat qG = QuatFromTo(dirW, dirG);
        rotW = QuatMul(qG, rotW);
        dirW = NormalizeVec(QuatRotate(rotW, link.restDirLocal), dirG);
      }
    }

    // 2b. Optional dynamic mouse-drag / interaction attractors (`chain.interact=...`).
    if (attractors && attractorCount > 0) {
      const float segLenW = (std::max)(0.05f, link.segLen * worldScale);
      const Vec3 midW = Add(posW, Scale(dirW, 0.5f * segLenW));
      Vec3 pullW{0.f, 0.f, 0.f};
      for (size_t ai = 0; ai < attractorCount; ++ai) {
        const auto& att = attractors[ai];
        if (!att.active || !(att.radius > 1e-4f) || !(att.strength > 1e-4f)) continue;
        if (LengthSq(att.worldOffset) < 1e-10f) continue;
        const float dist = Length(Sub(midW, att.anchorPos));
        if (dist >= att.radius) continue;
        const float u = std::clamp(1.f - dist / att.radius, 0.f, 1.f);
        const float falloff = u * u * (3.f - 2.f * u) * att.strength;
        pullW = Add(pullW, Scale(att.worldOffset, falloff));
      }
      if (LengthSq(pullW) > 1e-10f) {
        const Vec3 targetTip = Add(Scale(dirW, segLenW), pullW);
        if (LengthSq(targetTip) > 1e-8f) {
          const Vec3 desiredDir = NormalizeVec(targetTip, dirW);
          const Quat qPull = QuatFromTo(dirW, desiredDir);
          rotW = QuatMul(qPull, rotW);
          dirW = NormalizeVec(QuatRotate(rotW, link.restDirLocal), desiredDir);
        }
      }
    }

    // 3. Pre-collision temporal smoothing & angular slew limiting against DECOUPLED prevPreCol
    //    (NEVER feeds post-collision output back into pre-collision -> 0.000 deg static oscillation!).
    auto finite3 = [](const Vec3& v) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); };
    auto finite4 = [](const Quat& q) {
      return std::isfinite(q[0]) && std::isfinite(q[1]) && std::isfinite(q[2]) && std::isfinite(q[3]);
    };
    Quat preColLocal = ClampQuatDeviation(QuatNormalize(QuatMul(QuatConj(pRotW), rotW)), link.restLocalRot, linkMaxSwing);
    if (!finite4(preColLocal)) preColLocal = link.restLocalRot;
    const Quat prevPreLocal = (hasPrevSmoothed && !freezeHistory && finite4((*ioPrevSmoothed)[n + i]))
                                  ? (*ioPrevSmoothed)[n + i]
                                  : preColLocal;
    if (hasPrevSmoothed && !freezeHistory) {
      if (smoothing > 0.01f || maxStepRad > 1e-4f) {
        if (smoothing > 0.01f) {
          preColLocal = QuatNlerpShortest(prevPreLocal, preColLocal, alpha);
        }
        if (maxStepRad > 1e-4f) {
          preColLocal = QuatClampStep(prevPreLocal, preColLocal, maxStepRad);
        }
        if (!finite4(preColLocal)) preColLocal = link.restLocalRot;
        rotW = QuatMul(pRotW, preColLocal);
        dirW = NormalizeVec(QuatRotate(rotW, link.restDirLocal), dirW);
      }
      (*ioPrevSmoothed)[n + i] = preColLocal;
    }

    // 4. Analytical multi-capsule & ground-plane pre-clearance (respecting optional INI collider_depth).
    //    Note: lockSeamRoot only attenuates preventive lift/gravity, NEVER hard penetration clearance!
    const bool allowCapsuleHere = (p.colliderDepth < 0 || link.depth <= p.colliderDepth);
    const Quat restWorldRot = QuatMul(pRotW, link.restLocalRot);
    if ((allowCapsuleHere && caps.count > 0) || p.groundEnabled) {
      if (allowCapsuleHere) {
        ResolveLinkCollisions(link, posW, caps, p, outwardW, rotW, dirW,
                              rootSpec.frontness, parentUpW, worldScale, anyDriverConfigured,
                              &restWorldRot, linkMaxSwing, bindRelaxT);
      } else {
        CapsuleSet groundOnly;
        groundOnly.groundY = caps.groundY;
        groundOnly.hasGround = caps.hasGround;
        ResolveLinkCollisions(link, posW, groundOnly, p, outwardW, rotW, dirW,
                              rootSpec.frontness, parentUpW, worldScale, anyDriverConfigured,
                              &restWorldRot, linkMaxSwing, bindRelaxT);
      }
    }

    // 5. Convert back to parent local rotation, apply optional post_smoothing / damping and slew
    //    guard against prevFinal, then enforce hard capsule/ground clearance so temporal damping
    //    or angular speed caps can NEVER pull a skirt link back inside flexed thighs/calves!
    Quat finalLocalRot = QuatNormalize(QuatMul(QuatConj(pRotW), rotW));
    if (hasPrevSmoothed && !freezeHistory) {
      const Quat& prevFinal = (*ioPrevSmoothed)[i];
      auto enforceHardCollision = [&](Quat& ioLocal) {
        if (!((allowCapsuleHere && caps.count > 0) || p.groundEnabled)) return;
        Quat checkRotW = QuatMul(pRotW, ioLocal);
        Vec3 checkDirW = NormalizeVec(QuatRotate(checkRotW, link.restDirLocal), dirW);
        if (allowCapsuleHere) {
          ResolveLinkCollisions(link, posW, caps, p, outwardW, checkRotW, checkDirW,
                                rootSpec.frontness, parentUpW, worldScale, anyDriverConfigured,
                                &restWorldRot, linkMaxSwing, bindRelaxT);
        } else {
          CapsuleSet groundOnly;
          groundOnly.groundY = caps.groundY;
          groundOnly.hasGround = caps.hasGround;
          ResolveLinkCollisions(link, posW, groundOnly, p, outwardW, checkRotW, checkDirW,
                                rootSpec.frontness, parentUpW, worldScale, anyDriverConfigured,
                                &restWorldRot, linkMaxSwing, bindRelaxT);
        }
        ioLocal = QuatNormalize(QuatMul(QuatConj(pRotW), checkRotW));
      };
      bool temporallyModified = false;
      if (postSmoothing > 0.001f) {
        finalLocalRot = QuatNlerpShortest(prevFinal, finalLocalRot, postAlpha);
        temporallyModified = true;
      } else if (smoothing > 0.01f) {
        // Asymmetric collision-only temporal damping when postSmoothing is not explicitly set:
        // - Uncollided frames (curColAng & prevColAng ~ 0) are untouched (already smoothed in Step 3).
        // - Active outward collision pushes stay responsive (alpha) to prevent leg clipping.
        // - Inward release / grazing tangential chatter uses damped settling to kill 30Hz sawtooth jitter!
        const float curColAng = QuatAngleRad(finalLocalRot, preColLocal);
        const float prevColAng = QuatAngleRad(prevFinal, prevPreLocal);
        if (curColAng > 0.005f || prevColAng > 0.005f) {
          const float pushAlpha = std::clamp(alpha, 0.45f, 0.85f);
          const float settleAlpha = std::clamp(alpha * 0.45f, 0.18f, 0.45f);
          const float colAlpha = (curColAng > prevColAng + 0.015f) ? pushAlpha : settleAlpha;
          finalLocalRot = QuatNlerpShortest(prevFinal, finalLocalRot, colAlpha);
          temporallyModified = true;
        }
      }
      if (maxStepRad > 1e-4f) {
        finalLocalRot = QuatClampStep(prevFinal, finalLocalRot, maxStepRad);
        temporallyModified = true;
      }
      if (temporallyModified) {
        // Non-penetrating frames (e.g. gravity drape) exit pass 0 untouched so smoothing &
        // maxAngularSpeedDeg remain exact; penetrating frames always escape hard capsules!
        enforceHardCollision(finalLocalRot);
      }
    }
    finalLocalRot = ClampQuatDeviation(finalLocalRot, link.restLocalRot, linkMaxSwing);
    if (!finite3(localPos)) localPos = link.restLocalPos;
    if (!finite4(finalLocalRot)) finalLocalRot = link.restLocalRot;
    if (ioPrevSmoothed && !freezeHistory) {
      (*ioPrevSmoothed)[i] = finalLocalRot;
    }

    const bool posChanged = LengthSq(Sub(localPos, link.restLocalPos)) > 1e-8f;
    const bool rotChanged = QuatAngleRad(finalLocalRot, link.restLocalRot) > 0.002f;

    outLinks[i].localPos = localPos;
    outLinks[i].localRot = finalLocalRot;
    outLinks[i].worldPos = posW;
    outLinks[i].worldRot = QuatMul(pRotW, finalLocalRot);
    outLinks[i].worldScale = {pScaleW[0] * link.restLocalScale[0],
                              pScaleW[1] * link.restLocalScale[1],
                              pScaleW[2] * link.restLocalScale[2]};
    outLinks[i].moved = posChanged || rotChanged;
  }
}

}  // namespace EiemChainPose
