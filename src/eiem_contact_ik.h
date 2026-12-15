#pragma once
#include "eiem_math_3d.h"
#include "eiem_rig_profile.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Pure C++ Stage 3/4/5 core primitives:
//   - Local bone overlay composition (Override & Additive)
//   - Analytic 2-Bone IK solver for cross-body-type contact constraints
//   - Multi-slot StageCondition expression evaluator (e.g. SlotA.profile == "Male" && SlotB.height < 1.38)
// Zero Unity/Windows dependencies; deterministic and microsecond-fast.
namespace EiemContactIk {

using EiemMath3D::Add;
using EiemMath3D::Cross;
using EiemMath3D::Dot;
using EiemMath3D::kPi;
using EiemMath3D::Length;
using EiemMath3D::LengthSq;
using EiemMath3D::NormalizeVec;
using EiemMath3D::Orthogonal;
using EiemMath3D::Quat;
using EiemMath3D::QuatAxisAngle;
using EiemMath3D::QuatConj;
using EiemMath3D::QuatFromTo;
using EiemMath3D::QuatMul;
using EiemMath3D::QuatNormalize;
using EiemMath3D::QuatRotate;
using EiemMath3D::QuatSlerp;
using EiemMath3D::Scale;
using EiemMath3D::Sub;
using EiemMath3D::Trs;
using EiemMath3D::Vec3;
using EiemMath3D::YawQuat;

enum class BlendMode { Override, Additive };

// Compose a lightweight local bone overlay on top of a base TRS pose.
// - Override: smoothly blends base -> overlay by weight in [0, 1].
// - Additive: applies delta relative to neutral (or optional reference rest pose)
//   scaled by weight on top of base.
inline Trs ComposeOverlay(const Trs& base, const Trs& overlay, BlendMode mode, float weight,
                          const Trs* referenceRest = nullptr) noexcept {
  weight = std::clamp(weight, 0.f, 1.f);
  if (weight <= 0.f) return base;
  const Quat baseRot = QuatNormalize({base[3], base[4], base[5], base[6]});
  const Quat ovRot = QuatNormalize({overlay[3], overlay[4], overlay[5], overlay[6]});
  Trs out = base;
  if (mode == BlendMode::Override) {
    if (weight >= 1.f) return overlay;
    for (size_t i = 0; i < 3; ++i) out[i] = base[i] + (overlay[i] - base[i]) * weight;
    const Quat blended = QuatSlerp(baseRot, ovRot, weight);
    for (size_t i = 0; i < 4; ++i) out[3 + i] = blended[i];
    for (size_t i = 0; i < 3; ++i) out[7 + i] = base[7 + i] + (overlay[7 + i] - base[7 + i]) * weight;
    return out;
  }
  // Additive mode: compute delta relative to referenceRest (or identity TRS).
  const Vec3 refPos = referenceRest ? Vec3{(*referenceRest)[0], (*referenceRest)[1], (*referenceRest)[2]} : Vec3{0.f, 0.f, 0.f};
  const Quat refRot = referenceRest ? QuatNormalize({(*referenceRest)[3], (*referenceRest)[4], (*referenceRest)[5], (*referenceRest)[6]})
                                    : Quat{0.f, 0.f, 0.f, 1.f};
  const Vec3 refScale = referenceRest ? Vec3{(*referenceRest)[7], (*referenceRest)[8], (*referenceRest)[9]} : Vec3{1.f, 1.f, 1.f};

  for (size_t i = 0; i < 3; ++i) out[i] = base[i] + (overlay[i] - refPos[i]) * weight;
  const Quat deltaRot = QuatMul(QuatConj(refRot), ovRot);
  const Quat weightedDelta = QuatSlerp({0.f, 0.f, 0.f, 1.f}, deltaRot, weight);
  const Quat finalRot = QuatMul(baseRot, weightedDelta);
  for (size_t i = 0; i < 4; ++i) out[3 + i] = finalRot[i];
  for (size_t i = 0; i < 3; ++i) {
    const float denom = std::fabs(refScale[i]) > 1e-6f ? refScale[i] : 1.f;
    const float ratio = overlay[7 + i] / denom;
    out[7 + i] = base[7 + i] * (1.f + (ratio - 1.f) * weight);
  }
  return out;
}

struct TwoBoneIkResult {
  Quat rootWorldRot{0.f, 0.f, 0.f, 1.f};
  Quat midWorldRot{0.f, 0.f, 0.f, 1.f};
  Quat endWorldRot{0.f, 0.f, 0.f, 1.f};
  Vec3 solvedMidPos{0.f, 0.f, 0.f};
  Vec3 solvedEndPos{0.f, 0.f, 0.f};
  bool valid = false;
};

// Analytic 2-Bone IK solver in world space (UpperArm->Forearm->Hand or Thigh->Calf->Foot).
// Preserves the current FK bend plane unless an explicit polePosWorld hint is provided,
// prevents hyperextension/flipping, and smoothly slerps from FK to IK via weight in [0, 1].
inline TwoBoneIkResult SolveTwoBoneIK(
    const Vec3& rootPos, const Vec3& midPos, const Vec3& endPos,
    const Quat& rootRotIn, const Quat& midRotIn, const Quat& endRotIn,
    const Vec3& targetPos, float weight,
    const Vec3* polePosWorld = nullptr,
    bool matchEndRotation = false,
    const Quat& targetEndRot = {0.f, 0.f, 0.f, 1.f}) noexcept {
  TwoBoneIkResult res;
  const Quat rootRot = QuatNormalize(rootRotIn);
  const Quat midRot = QuatNormalize(midRotIn);
  const Quat endRot = QuatNormalize(endRotIn);
  res.rootWorldRot = rootRot;
  res.midWorldRot = midRot;
  res.endWorldRot = endRot;
  res.solvedMidPos = midPos;
  res.solvedEndPos = endPos;

  weight = std::clamp(weight, 0.f, 1.f);
  if (!(weight > 1e-5f)) {
    res.valid = true;
    return res;
  }

  const Vec3 upperVec = Sub(midPos, rootPos);
  const Vec3 lowerVec = Sub(endPos, midPos);
  const float len1 = Length(upperVec);
  const float len2 = Length(lowerVec);
  if (!(len1 > 1e-5f) || !(len2 > 1e-5f) || !std::isfinite(len1) || !std::isfinite(len2)) return res;

  // Interpolate target position smoothly from current FK endPos for clean entry/exit.
  const Vec3 blendedTarget = Add(endPos, Scale(Sub(targetPos, endPos), weight));
  Vec3 toTarget = Sub(blendedTarget, rootPos);
  float dist = Length(toTarget);
  if (!(dist > 1e-5f)) {
    toTarget = Sub(endPos, rootPos);
    dist = Length(toTarget);
    if (!(dist > 1e-5f)) return res;
  }
  const float maxDist = (len1 + len2) * 0.9995f;
  const float minDist = (std::min)(std::fabs(len1 - len2) + 1e-4f, maxDist);
  const float clampedDist = std::clamp(dist, minDist, maxDist);
  const Vec3 dir = NormalizeVec(toTarget);

  // Determine the bend direction perpendicular to `dir`.
  Vec3 bendDir{0.f, 0.f, 0.f};
  if (polePosWorld) {
    const Vec3 toPole = Sub(*polePosWorld, rootPos);
    const Vec3 proj = Sub(toPole, Scale(dir, Dot(toPole, dir)));
    if (LengthSq(proj) > 1e-8f) bendDir = NormalizeVec(proj);
  }
  if (LengthSq(bendDir) <= 1e-8f) {
    // Derive natural bend direction from the FK triangle plane normal FIRST:
    // Cross(dir, Cross(upperVec, lowerVec)) matches fkProj on the regular side AND remains
    // C-infinity continuous right across dir == upperVec (zero 180-deg elbow/knee pole flip!).
    const Vec3 planeNormal = Cross(upperVec, lowerVec);
    if (LengthSq(planeNormal) > 1e-8f) {
      const Vec3 planeBend = Cross(dir, planeNormal);
      if (LengthSq(planeBend) > 1e-8f) bendDir = NormalizeVec(planeBend);
    }
    if (LengthSq(bendDir) <= 1e-8f) {
      const Vec3 fkProj = Sub(upperVec, Scale(dir, Dot(upperVec, dir)));
      if (LengthSq(fkProj) > 1e-7f) {
        bendDir = NormalizeVec(fkProj);
      } else {
        bendDir = Orthogonal(dir);
      }
    }
  }

  // Law of cosines for exact mid-joint position on the solve plane.
  const float along = (clampedDist * clampedDist + len1 * len1 - len2 * len2) / (2.f * clampedDist);
  const float heightSq = (std::max)(0.f, len1 * len1 - along * along);
  const float height = std::sqrt(heightSq);

  const Vec3 solvedMid = Add(rootPos, Add(Scale(dir, along), Scale(bendDir, height)));
  const Vec3 solvedEnd = Add(rootPos, Scale(dir, clampedDist));

  const Quat rootDelta = QuatFromTo(upperVec, Sub(solvedMid, rootPos));
  const Quat solvedRootRot = QuatMul(rootDelta, rootRot);
  // After rotating the root joint, the lower segment rotates with it first.
  const Vec3 rotatedLower = QuatRotate(rootDelta, lowerVec);
  const Quat midDelta = QuatFromTo(rotatedLower, Sub(solvedEnd, solvedMid));
  const Quat solvedMidRot = QuatMul(midDelta, QuatMul(rootDelta, midRot));
  const Quat inheritedEndRot = QuatMul(midDelta, QuatMul(rootDelta, endRot));

  res.rootWorldRot = solvedRootRot;
  res.midWorldRot = solvedMidRot;
  res.endWorldRot = matchEndRotation ? QuatSlerp(inheritedEndRot, QuatNormalize(targetEndRot), weight) : inheritedEndRot;
  res.solvedMidPos = solvedMid;
  res.solvedEndPos = solvedEnd;
  res.valid = true;
  return res;
}

inline Quat QuatClampAngle(Quat q, float maxRadians) noexcept {
  q = QuatNormalize(q);
  if (q[3] < 0.f) q = {-q[0], -q[1], -q[2], -q[3]};
  const float sinHalf = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
  if (!(sinHalf > 1e-6f)) return {0.f, 0.f, 0.f, 1.f};
  const float angle = 2.f * std::atan2(sinHalf, std::clamp(q[3], -1.f, 1.f));
  if (angle <= maxRadians) return q;
  const float half = maxRadians * 0.5f;
  const float s = std::sin(half) / sinHalf;
  return QuatNormalize({q[0] * s, q[1] * s, q[2] * s, std::cos(half)});
}

struct AnchorFrame {
  Vec3 pos{0.f, 0.f, 0.f};
  Vec3 right{1.f, 0.f, 0.f};
  Vec3 up{0.f, 1.f, 0.f};
  Vec3 forward{0.f, 0.f, 1.f};
  bool valid = false;
};

inline Vec3 ApplyAnchorOffset(const AnchorFrame& f, const Vec3& offset) noexcept {
  return Add(f.pos, Add(Scale(f.right, offset[0]), Add(Scale(f.up, offset[1]), Scale(f.forward, offset[2]))));
}

// Anatomical pelvic contact frame computed from live L_Thigh, R_Thigh, Spine and optional
// approach position (automatically scales by hip width across Loli / Girl / Lady / Male skeletons
// and smoothly adapts between ventral/front entry and dorsal/rear entry!).
inline AnchorFrame ComputePelvicAnchor(const Vec3& leftThigh, const Vec3& rightThigh,
                                       const Vec3& spine, const Vec3& bodyForward,
                                       const Vec3* approachWorldPos = nullptr) noexcept {
  AnchorFrame f;
  const Vec3 acrossRaw = Sub(rightThigh, leftThigh);
  const float width = Length(acrossRaw);
  if (!(width > 1e-4f) || !std::isfinite(width)) return f;
  const Vec3 hips = Scale(Add(leftThigh, rightThigh), 0.5f);
  const Vec3 across = Scale(acrossRaw, 1.f / width);
  Vec3 upRaw = Sub(spine, hips);
  upRaw = Sub(upRaw, Scale(across, Dot(upRaw, across)));
  const float upLen = Length(upRaw);
  if (!(upLen > 1e-4f) || !std::isfinite(upLen)) return f;
  const Vec3 up = Scale(upRaw, 1.f / upLen);
  // In Unity's left-handed coordinate system (Endfield: L_Thigh.x < 0, R_Thigh.x > 0, Spine above hips):
  // Cross(R_Thigh - L_Thigh, Spine - hips) ALWAYS points true anatomical forward (+Z at rest),
  // remaining 100% invariant whether the actor is standing, bent over, or lying flat on their back!
  (void)bodyForward;
  const Vec3 fwd = NormalizeVec(Cross(across, up), {0.f, 0.f, 1.f});
  const Vec3 right = NormalizeVec(Cross(up, fwd), across);
  // Adapt entry anchor between front/ventral approach (+0.27*fwd - 0.24*up, e.g. Grind/Cowgirl/Missionary)
  // and rear/dorsal gluteal approach (-0.14*fwd - 0.16*up, e.g. Anal/Doggy) smoothly!
  float fwdCoeff = 0.27f;
  float upCoeff = -0.24f;
  if (approachWorldPos) {
    const Vec3 toApproach = Sub(*approachWorldPos, hips);
    const float appLen = Length(toApproach);
    if (appLen > 0.02f) {
      const float frontDot = Dot(Scale(toApproach, 1.f / appLen), fwd);
      // frontDot >= +0.15 -> 1.0 (front/ventral), frontDot <= -0.15 -> 0.0 (rear/dorsal)
      const float u = std::clamp((frontDot + 0.15f) / 0.30f, 0.f, 1.f);
      const float frontBlend = u * u * (3.f - 2.f * u);
      fwdCoeff = -0.14f + (0.27f - (-0.14f)) * frontBlend;
      upCoeff = -0.16f + (-0.24f - (-0.16f)) * frontBlend;
    }
  }
  const Vec3 anchor = Add(hips, Scale(Add(Scale(fwd, fwdCoeff), Scale(up, upCoeff)), width));
  f = {anchor, right, up, fwd, true};
  return f;
}

inline AnchorFrame ComputePalmAnchor(const Vec3& wrist, const Vec3& middle,
                                     const Vec3& index, const Vec3& little, bool isLeft, bool hasFingers) noexcept {
  AnchorFrame f;
  const Vec3 upRaw = Sub(middle, wrist);
  if (!(Length(upRaw) > 1e-4f)) return f;
  const Vec3 up = NormalizeVec(upRaw);
  Vec3 fwd = Orthogonal(up);
  if (hasFingers) {
    const Vec3 sideRaw = Sub(little, index);
    if (Length(sideRaw) > 1e-4f) {
      fwd = NormalizeVec(Cross(NormalizeVec(sideRaw), up), fwd);
      if (!isLeft) fwd = Scale(fwd, -1.f);
    }
  }
  const Vec3 right = NormalizeVec(Cross(up, fwd), Orthogonal(up));
  f = {Add(wrist, Scale(Sub(middle, wrist), 0.55f)), right, up, fwd, true};
  return f;
}

inline AnchorFrame ComputeMouthAnchor(const Vec3& head, const Vec3& neck, const Vec3& bodyForward,
                                      bool hasLips, const Vec3& lipUp, const Vec3& lipDown) noexcept {
  AnchorFrame f;
  const Vec3 upRaw = Sub(head, neck);
  if (!(Length(upRaw) > 1e-4f)) return f;
  const Vec3 up = NormalizeVec(upRaw);
  const Vec3 lipMid = hasLips ? Scale(Add(lipUp, lipDown), 0.5f) : Vec3{};
  Vec3 fwdHint = hasLips ? Sub(lipMid, head) : bodyForward;
  Vec3 outRaw = Sub(fwdHint, Scale(up, Dot(fwdHint, up)));
  if (!(Length(outRaw) > 1e-4f)) outRaw = Sub(bodyForward, Scale(up, Dot(bodyForward, up)));
  const Vec3 out = Length(outRaw) > 1e-4f ? NormalizeVec(outRaw) : Orthogonal(up);
  const Vec3 right = NormalizeVec(Cross(up, out), Orthogonal(up));
  const Vec3 pos = hasLips ? lipMid
                           : Add(head, Sub(Scale(out, 0.075f), Scale(up, 0.013f)));
  f = {pos, right, up, out, true};
  return f;
}

// Anatomical anterior-chest (sternum) contact frame computed from L/R upper-arms and Spine2
// (scales automatically by shoulder width across Loli / Girl / Lady / Male skeletons and stays
// orientation-invariant whether standing, kneeling, or supine).
inline AnchorFrame ComputeChestAnchor(const Vec3& leftShoulder, const Vec3& rightShoulder,
                                      const Vec3& spine2) noexcept {
  AnchorFrame f;
  const Vec3 acrossRaw = Sub(rightShoulder, leftShoulder);
  const float width = Length(acrossRaw);
  if (!(width > 1e-4f) || !std::isfinite(width)) return f;
  const Vec3 across = Scale(acrossRaw, 1.f / width);
  const Vec3 shMid = Scale(Add(leftShoulder, rightShoulder), 0.5f);
  Vec3 upRaw = Sub(shMid, spine2);
  upRaw = Sub(upRaw, Scale(across, Dot(upRaw, across)));
  const float upLen = Length(upRaw);
  if (!(upLen > 1e-4f) || !std::isfinite(upLen)) return f;
  const Vec3 up = Scale(upRaw, 1.f / upLen);
  // Unity left-handed (L.x < 0, R.x > 0, shoulders above Spine2): Cross(across, up) points forward out of chest.
  const Vec3 fwd = NormalizeVec(Cross(across, up), {0.f, 0.f, 1.f});
  const Vec3 right = NormalizeVec(Cross(up, fwd), across);
  const Vec3 base = Add(spine2, Scale(Sub(shMid, spine2), 0.35f));
  const Vec3 anchor = Add(base, Scale(fwd, 0.34f * width));
  f = {anchor, right, up, fwd, true};
  return f;
}

}  // namespace EiemContactIk

// Multi-slot condition AST for Stage 4 [StageRule...] and [Contact...] `when=`.
// Supports <SlotId>.profile / .code / .author_id / .height / .hip_height /
// .shoulder_width / .leg_length / .active combined with arithmetic, comparisons,
// &&, ||, !, and parentheses.
namespace EiemStageCondition {

struct SlotSnapshot {
  std::string profile;
  EiemRigProfile::Metrics metrics;
  bool active = false;
};

using StageState = std::map<std::string, SlotSnapshot>;

struct Condition {
  enum class Op {
    BoolLit,
    NumLit,
    StrLit,
    SlotProfile,
    SlotCode,
    SlotAuthorId,
    SlotHeight,
    SlotHipHeight,
    SlotShoulderWidth,
    SlotLegLength,
    SlotActive,
    Not,
    Neg,
    Abs,
    Add,
    Sub,
    Mul,
    Div,
    EqNum,
    NeNum,
    LtNum,
    LeNum,
    GtNum,
    GeNum,
    EqStr,
    NeStr,
    And,
    Or,
  } op = Op::BoolLit;

  bool boolVal = false;
  double numVal = 0.0;
  std::string strVal;  // literal text or slot ID
  std::shared_ptr<const Condition> left;
  std::shared_ptr<const Condition> right;

  bool IsString() const noexcept {
    return op == Op::StrLit || op == Op::SlotProfile || op == Op::SlotCode || op == Op::SlotAuthorId;
  }
  bool IsNumeric() const noexcept {
    switch (op) {
      case Op::NumLit:
      case Op::SlotHeight:
      case Op::SlotHipHeight:
      case Op::SlotShoulderWidth:
      case Op::SlotLegLength:
      case Op::Neg:
      case Op::Abs:
      case Op::Add:
      case Op::Sub:
      case Op::Mul:
      case Op::Div:
        return true;
      default:
        return false;
    }
  }
  bool IsBoolean() const noexcept { return !IsString() && !IsNumeric(); }

  static const SlotSnapshot& Lookup(const StageState& state, const std::string& slotId) noexcept {
    static const SlotSnapshot empty;
    auto it = state.find(slotId);
    return it == state.end() ? empty : it->second;
  }

  bool EvalNumber(const StageState& state, double& out) const noexcept {
    double a = 0.0, b = 0.0;
    switch (op) {
      case Op::NumLit: out = numVal; return std::isfinite(out);
      case Op::SlotHeight: out = Lookup(state, strVal).metrics.height; return std::isfinite(out);
      case Op::SlotHipHeight: out = Lookup(state, strVal).metrics.hipHeight; return std::isfinite(out);
      case Op::SlotShoulderWidth: out = Lookup(state, strVal).metrics.shoulderWidth; return std::isfinite(out);
      case Op::SlotLegLength: out = Lookup(state, strVal).metrics.legLength; return std::isfinite(out);
      case Op::Neg:
        if (!left || !left->EvalNumber(state, a)) return false;
        out = -a;
        return std::isfinite(out);
      case Op::Abs:
        if (!left || !left->EvalNumber(state, a)) return false;
        out = std::abs(a);
        return std::isfinite(out);
      case Op::Add:
        if (!left || !right || !left->EvalNumber(state, a) || !right->EvalNumber(state, b)) return false;
        out = a + b;
        return std::isfinite(out);
      case Op::Sub:
        if (!left || !right || !left->EvalNumber(state, a) || !right->EvalNumber(state, b)) return false;
        out = a - b;
        return std::isfinite(out);
      case Op::Mul:
        if (!left || !right || !left->EvalNumber(state, a) || !right->EvalNumber(state, b)) return false;
        out = a * b;
        return std::isfinite(out);
      case Op::Div:
        if (!left || !right || !left->EvalNumber(state, a) || !right->EvalNumber(state, b) || b == 0.0) return false;
        out = a / b;
        return std::isfinite(out);
      default:
        return false;
    }
  }

  const std::string& EvalString(const StageState& state) const noexcept {
    static const std::string empty;
    switch (op) {
      case Op::StrLit: return strVal;
      case Op::SlotProfile: return Lookup(state, strVal).profile;
      case Op::SlotCode: return Lookup(state, strVal).metrics.code;
      case Op::SlotAuthorId: return Lookup(state, strVal).metrics.authorId;
      default: return empty;
    }
  }

  bool Evaluate(const StageState& state) const noexcept {
    double a = 0.0, b = 0.0;
    switch (op) {
      case Op::BoolLit: return boolVal;
      case Op::SlotActive: return Lookup(state, strVal).active;
      case Op::Not: return left && !left->Evaluate(state);
      case Op::And: return left && right && left->Evaluate(state) && right->Evaluate(state);
      case Op::Or: return (left && left->Evaluate(state)) || (right && right->Evaluate(state));
      case Op::EqNum: return left && right && left->EvalNumber(state, a) && right->EvalNumber(state, b) && a == b;
      case Op::NeNum: return left && right && left->EvalNumber(state, a) && right->EvalNumber(state, b) && a != b;
      case Op::LtNum: return left && right && left->EvalNumber(state, a) && right->EvalNumber(state, b) && a < b;
      case Op::LeNum: return left && right && left->EvalNumber(state, a) && right->EvalNumber(state, b) && a <= b;
      case Op::GtNum: return left && right && left->EvalNumber(state, a) && right->EvalNumber(state, b) && a > b;
      case Op::GeNum: return left && right && left->EvalNumber(state, a) && right->EvalNumber(state, b) && a >= b;
      case Op::EqStr: {
        if (!left || !right) return false;
        const auto& sa = left->EvalString(state);
        const auto& sb = right->EvalString(state);
        if (left->op == Op::SlotCode || right->op == Op::SlotCode)
          return EiemRigProfile::CharacterCodeEquals(sa, sb);
        if (left->op == Op::SlotProfile || right->op == Op::SlotProfile)
          return EiemRigProfile::NormalizeKey(sa) == EiemRigProfile::NormalizeKey(sb);
        return sa == sb;
      }
      case Op::NeStr: {
        if (!left || !right) return false;
        const auto& sa = left->EvalString(state);
        const auto& sb = right->EvalString(state);
        if (left->op == Op::SlotCode || right->op == Op::SlotCode)
          return !EiemRigProfile::CharacterCodeEquals(sa, sb);
        if (left->op == Op::SlotProfile || right->op == Op::SlotProfile)
          return EiemRigProfile::NormalizeKey(sa) != EiemRigProfile::NormalizeKey(sb);
        return sa != sb;
      }
      default:
        return false;
    }
  }
};

namespace Detail {
class Parser {
  const std::string& text_;
  const std::set<std::string>& declaredSlots_;
  size_t pos_ = 0;
  size_t depth_ = 0;

  void SkipWs() {
    while (pos_ < text_.size() &&
           (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\r' || text_[pos_] == '\n')) {
      ++pos_;
    }
  }
  bool Match(const char* lit) {
    SkipWs();
    const size_t n = std::char_traits<char>::length(lit);
    if (pos_ + n > text_.size() || text_.compare(pos_, n, lit) != 0) return false;
    pos_ += n;
    return true;
  }
  static std::shared_ptr<Condition> Make(Condition::Op op) {
    auto n = std::make_shared<Condition>();
    n->op = op;
    return n;
  }

  std::shared_ptr<const Condition> ParseOr() {
    auto lhs = ParseAnd();
    while (Match("||")) {
      if (!lhs->IsBoolean()) throw std::runtime_error("Stage condition || requires boolean operands");
      auto rhs = ParseAnd();
      if (!rhs->IsBoolean()) throw std::runtime_error("Stage condition || requires boolean operands");
      auto node = Make(Condition::Op::Or);
      node->left = std::move(lhs);
      node->right = std::move(rhs);
      lhs = std::move(node);
    }
    return lhs;
  }

  std::shared_ptr<const Condition> ParseAnd() {
    auto lhs = ParseComparison();
    while (Match("&&")) {
      if (!lhs->IsBoolean()) throw std::runtime_error("Stage condition && requires boolean operands");
      auto rhs = ParseComparison();
      if (!rhs->IsBoolean()) throw std::runtime_error("Stage condition && requires boolean operands");
      auto node = Make(Condition::Op::And);
      node->left = std::move(lhs);
      node->right = std::move(rhs);
      lhs = std::move(node);
    }
    return lhs;
  }

  std::shared_ptr<const Condition> ParseComparison() {
    auto lhs = ParseAdditive();
    enum class Cmp { None, Eq, Ne, Le, Ge, Lt, Gt } cmp = Cmp::None;
    if (Match("==")) cmp = Cmp::Eq;
    else if (Match("!=")) cmp = Cmp::Ne;
    else if (Match("<=")) cmp = Cmp::Le;
    else if (Match(">=")) cmp = Cmp::Ge;
    else if (Match("<")) cmp = Cmp::Lt;
    else if (Match(">")) cmp = Cmp::Gt;
    if (cmp == Cmp::None) return lhs;

    auto rhs = ParseAdditive();
    if (lhs->IsString() || rhs->IsString()) {
      if (!lhs->IsString() || !rhs->IsString())
        throw std::runtime_error("Stage condition cannot compare string with non-string");
      if (cmp != Cmp::Eq && cmp != Cmp::Ne)
        throw std::runtime_error("Stage condition strings only support == and !=");
      auto node = Make(cmp == Cmp::Eq ? Condition::Op::EqStr : Condition::Op::NeStr);
      node->left = std::move(lhs);
      node->right = std::move(rhs);
      return node;
    }
    if (!lhs->IsNumeric() || !rhs->IsNumeric())
      throw std::runtime_error("Stage condition comparison requires numeric or string operands");
    Condition::Op op = Condition::Op::EqNum;
    switch (cmp) {
      case Cmp::Eq: op = Condition::Op::EqNum; break;
      case Cmp::Ne: op = Condition::Op::NeNum; break;
      case Cmp::Lt: op = Condition::Op::LtNum; break;
      case Cmp::Le: op = Condition::Op::LeNum; break;
      case Cmp::Gt: op = Condition::Op::GtNum; break;
      case Cmp::Ge: op = Condition::Op::GeNum; break;
      default: break;
    }
    auto node = Make(op);
    node->left = std::move(lhs);
    node->right = std::move(rhs);
    return node;
  }

  std::shared_ptr<const Condition> ParseAdditive() {
    auto lhs = ParseMultiplicative();
    for (;;) {
      Condition::Op op;
      if (Match("+")) op = Condition::Op::Add;
      else if (Match("-")) op = Condition::Op::Sub;
      else break;
      if (!lhs->IsNumeric()) throw std::runtime_error("Stage condition arithmetic requires numeric operands");
      auto rhs = ParseMultiplicative();
      if (!rhs->IsNumeric()) throw std::runtime_error("Stage condition arithmetic requires numeric operands");
      auto node = Make(op);
      node->left = std::move(lhs);
      node->right = std::move(rhs);
      lhs = std::move(node);
    }
    return lhs;
  }

  std::shared_ptr<const Condition> ParseMultiplicative() {
    auto lhs = ParseUnary();
    for (;;) {
      Condition::Op op;
      if (Match("*")) op = Condition::Op::Mul;
      else if (Match("/")) op = Condition::Op::Div;
      else break;
      if (!lhs->IsNumeric()) throw std::runtime_error("Stage condition arithmetic requires numeric operands");
      auto rhs = ParseUnary();
      if (!rhs->IsNumeric()) throw std::runtime_error("Stage condition arithmetic requires numeric operands");
      auto node = Make(op);
      node->left = std::move(lhs);
      node->right = std::move(rhs);
      lhs = std::move(node);
    }
    return lhs;
  }

  std::shared_ptr<const Condition> ParseUnary() {
    if (++depth_ > 64) throw std::runtime_error("Stage condition nesting exceeds 64 levels");
    struct Guard { size_t& d; ~Guard() { --d; } } guard{depth_};
    SkipWs();
    if (pos_ < text_.size() && text_[pos_] == '!' &&
        (pos_ + 1 >= text_.size() || text_[pos_ + 1] != '=')) {
      ++pos_;
      auto operand = ParseUnary();
      if (!operand->IsBoolean()) throw std::runtime_error("Stage condition ! requires a boolean operand");
      auto node = Make(Condition::Op::Not);
      node->left = std::move(operand);
      return node;
    }
    if (Match("-")) {
      auto operand = ParseUnary();
      if (!operand->IsNumeric()) throw std::runtime_error("Stage condition unary - requires a numeric operand");
      auto node = Make(Condition::Op::Neg);
      node->left = std::move(operand);
      return node;
    }
    return ParsePrimary();
  }

  std::shared_ptr<const Condition> ParsePrimary() {
    SkipWs();
    if (pos_ >= text_.size()) throw std::runtime_error("unexpected end of Stage condition");
    if (text_[pos_] == '(') {
      ++pos_;
      auto inner = ParseOr();
      if (!Match(")")) throw std::runtime_error("Stage condition missing ')'");
      return inner;
    }
    if (text_[pos_] == '"') {
      ++pos_;
      std::string value;
      while (pos_ < text_.size() && text_[pos_] != '"') {
        if (text_[pos_] == '\\' && pos_ + 1 < text_.size()) {
          ++pos_;
          value.push_back(text_[pos_++]);
        } else {
          value.push_back(text_[pos_++]);
        }
      }
      if (pos_ >= text_.size() || text_[pos_] != '"')
        throw std::runtime_error("unterminated string literal in Stage condition");
      ++pos_;
      auto node = Make(Condition::Op::StrLit);
      node->strVal = std::move(value);
      return node;
    }
    if ((text_[pos_] >= '0' && text_[pos_] <= '9') || text_[pos_] == '.') {
      const char* start = text_.c_str() + pos_;
      char* end = nullptr;
      const double value = std::strtod(start, &end);
      if (!end || end == start || !std::isfinite(value))
        throw std::runtime_error("invalid number in Stage condition");
      pos_ = static_cast<size_t>(end - text_.c_str());
      auto node = Make(Condition::Op::NumLit);
      node->numVal = value;
      return node;
    }
    if ((text_[pos_] >= 'a' && text_[pos_] <= 'z') || (text_[pos_] >= 'A' && text_[pos_] <= 'Z') ||
        text_[pos_] == '_') {
      const size_t start = pos_;
      while (pos_ < text_.size() &&
             ((text_[pos_] >= 'a' && text_[pos_] <= 'z') || (text_[pos_] >= 'A' && text_[pos_] <= 'Z') ||
              (text_[pos_] >= '0' && text_[pos_] <= '9') || text_[pos_] == '_' || text_[pos_] == '.')) {
        ++pos_;
      }
      const auto token = text_.substr(start, pos_ - start);
      if (token == "true") { auto n = Make(Condition::Op::BoolLit); n->boolVal = true; return n; }
      if (token == "false") { auto n = Make(Condition::Op::BoolLit); n->boolVal = false; return n; }
      if (token == "abs") {
        if (!Match("(")) throw std::runtime_error("Stage condition abs() missing '('");
        auto inner = ParseOr();
        if (!inner->IsNumeric()) throw std::runtime_error("Stage condition abs() requires numeric argument");
        if (!Match(")")) throw std::runtime_error("Stage condition abs() missing ')'");
        auto n = Make(Condition::Op::Abs);
        n->left = std::move(inner);
        return n;
      }
      const auto dot = token.find('.');
      if (dot == token.npos || dot == 0 || dot + 1 >= token.size())
        throw std::runtime_error("unknown Stage condition identifier: " + token);
      const auto slotId = token.substr(0, dot);
      const auto prop = token.substr(dot + 1);
      if (!declaredSlots_.count(slotId))
        throw std::runtime_error("Stage condition references undeclared ActorSlot: " + slotId);
      std::shared_ptr<Condition> node;
      if (prop == "profile") node = Make(Condition::Op::SlotProfile);
      else if (prop == "code") node = Make(Condition::Op::SlotCode);
      else if (prop == "author_id") node = Make(Condition::Op::SlotAuthorId);
      else if (prop == "height") node = Make(Condition::Op::SlotHeight);
      else if (prop == "hip_height") node = Make(Condition::Op::SlotHipHeight);
      else if (prop == "shoulder_width") node = Make(Condition::Op::SlotShoulderWidth);
      else if (prop == "leg_length") node = Make(Condition::Op::SlotLegLength);
      else if (prop == "active") node = Make(Condition::Op::SlotActive);
      else throw std::runtime_error("unknown ActorSlot property: " + token);
      node->strVal = slotId;
      return node;
    }
    throw std::runtime_error(std::string("unexpected token in Stage condition: ") + text_[pos_]);
  }

public:
  Parser(const std::string& text, const std::set<std::string>& declaredSlots)
      : text_(text), declaredSlots_(declaredSlots) {}

  std::shared_ptr<const Condition> Parse() {
    auto root = ParseOr();
    SkipWs();
    if (pos_ != text_.size())
      throw std::runtime_error("unexpected trailing characters in Stage condition: " + text_.substr(pos_));
    if (!root->IsBoolean())
      throw std::runtime_error("Stage condition must evaluate to a boolean");
    return root;
  }
};
}  // namespace Detail

inline std::shared_ptr<const Condition> Parse(const std::string& text, const std::set<std::string>& declaredSlots) {
  if (text.empty()) throw std::runtime_error("Stage condition cannot be empty");
  return Detail::Parser(text, declaredSlots).Parse();
}

}  // namespace EiemStageCondition
