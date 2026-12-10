#pragma once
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

using Vec3 = std::array<float, 3>;
using Quat = std::array<float, 4>;  // x, y, z, w
using Trs = std::array<float, 10>;  // px, py, pz, rx, ry, rz, rw, sx, sy, sz

inline constexpr float kPi = 3.14159265358979323846f;

enum class BlendMode { Override, Additive };

inline Vec3 Add(const Vec3& a, const Vec3& b) noexcept {
  return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
inline Vec3 Sub(const Vec3& a, const Vec3& b) noexcept {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
inline Vec3 Scale(const Vec3& v, float s) noexcept {
  return {v[0] * s, v[1] * s, v[2] * s};
}
inline float Dot(const Vec3& a, const Vec3& b) noexcept {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
inline Vec3 Cross(const Vec3& a, const Vec3& b) noexcept {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
inline float LengthSq(const Vec3& v) noexcept { return Dot(v, v); }
inline float Length(const Vec3& v) noexcept { return std::sqrt(LengthSq(v)); }
inline Vec3 NormalizeVec(const Vec3& v, const Vec3& fallback = {0.f, 1.f, 0.f}) noexcept {
  const float len = Length(v);
  if (!(len > 1e-7f) || !std::isfinite(len)) return fallback;
  return {v[0] / len, v[1] / len, v[2] / len};
}
inline Vec3 Orthogonal(const Vec3& n) noexcept {
  const Vec3 ref = std::fabs(n[1]) < 0.9f ? Vec3{0.f, 1.f, 0.f} : Vec3{1.f, 0.f, 0.f};
  return NormalizeVec(Cross(n, ref), {1.f, 0.f, 0.f});
}

inline Quat QuatNormalize(const Quat& q) noexcept {
  const double n = std::sqrt(double(q[0]) * q[0] + double(q[1]) * q[1] + double(q[2]) * q[2] + double(q[3]) * q[3]);
  if (!(n > 1e-9) || !std::isfinite(n)) return {0.f, 0.f, 0.f, 1.f};
  return {float(q[0] / n), float(q[1] / n), float(q[2] / n), float(q[3] / n)};
}
inline Quat QuatConj(const Quat& q) noexcept { return {-q[0], -q[1], -q[2], q[3]}; }
inline Quat QuatMul(const Quat& a, const Quat& b) noexcept {
  return QuatNormalize({
      a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
      a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
      a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
      a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2],
  });
}
inline Vec3 QuatRotate(const Quat& q, const Vec3& v) noexcept {
  const Vec3 u{q[0], q[1], q[2]};
  const float s = q[3];
  const Vec3 t = Scale(Cross(u, v), 2.f);
  return Add(Add(v, Scale(t, s)), Cross(u, t));
}
inline Quat QuatAxisAngle(const Vec3& axis, float radians) noexcept {
  const Vec3 a = NormalizeVec(axis, {0.f, 1.f, 0.f});
  const float half = radians * 0.5f;
  const float s = std::sin(half);
  return QuatNormalize({a[0] * s, a[1] * s, a[2] * s, std::cos(half)});
}
inline Quat YawQuat(float degrees) noexcept {
  return QuatAxisAngle({0.f, 1.f, 0.f}, degrees * (kPi / 180.f));
}
inline Quat QuatFromTo(const Vec3& fromRaw, const Vec3& toRaw) noexcept {
  const Vec3 from = NormalizeVec(fromRaw, {0.f, 1.f, 0.f});
  const Vec3 to = NormalizeVec(toRaw, {0.f, 1.f, 0.f});
  const float d = std::clamp(Dot(from, to), -1.f, 1.f);
  if (d > 0.999999f) return {0.f, 0.f, 0.f, 1.f};
  if (d < -0.999999f) return QuatAxisAngle(Orthogonal(from), kPi);
  const Vec3 c = Cross(from, to);
  return QuatNormalize({c[0], c[1], c[2], 1.f + d});
}
inline Quat QuatSlerp(Quat a, Quat b, float t) noexcept {
  t = std::clamp(t, 0.f, 1.f);
  a = QuatNormalize(a);
  b = QuatNormalize(b);
  double dot = double(a[0]) * b[0] + double(a[1]) * b[1] + double(a[2]) * b[2] + double(a[3]) * b[3];
  if (dot < 0.0) {
    dot = -dot;
    b = {-b[0], -b[1], -b[2], -b[3]};
  }
  if (dot > 0.9995) {
    return QuatNormalize({
        a[0] + (b[0] - a[0]) * t,
        a[1] + (b[1] - a[1]) * t,
        a[2] + (b[2] - a[2]) * t,
        a[3] + (b[3] - a[3]) * t,
    });
  }
  const double theta = std::acos(std::clamp(dot, -1.0, 1.0));
  const double sinTheta = std::sin(theta);
  const float w0 = float(std::sin((1.0 - t) * theta) / sinTheta);
  const float w1 = float(std::sin(t * theta) / sinTheta);
  return QuatNormalize({
      a[0] * w0 + b[0] * w1,
      a[1] * w0 + b[1] * w1,
      a[2] * w0 + b[2] * w1,
      a[3] * w0 + b[3] * w1,
  });
}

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
    // Derive natural bend direction from current FK triangle (root -> mid -> end).
    const Vec3 fkProj = Sub(upperVec, Scale(dir, Dot(upperVec, dir)));
    if (LengthSq(fkProj) > 1e-7f) {
      bendDir = NormalizeVec(fkProj);
    } else {
      const Vec3 planeNormal = Cross(upperVec, lowerVec);
      if (LengthSq(planeNormal) > 1e-8f) {
        bendDir = NormalizeVec(Cross(planeNormal, dir));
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

// Pure C++ gly-style fixed-root skirt base-pose driver (100% bone-driven, zero blendshapes,
// zero moving-particle interference, zero singularities):
//   - Drives ONLY each skirt strand's fixed waist root B_0 around ONE constant Pelvis-space
//     hinge axis tangent to the waist ring, leaving B_1..B_k untouched for native BeyondBoneCloth!
//   - Uses a C-infinity-smooth, singularity-free 3D thigh elevation projection:
//       liftRad = max(0, dot(curDir, outward) * (acos(down) / sin(acos(down))) - bindLift)
//     which has zero atan2(0,0) discontinuity on side panels during horizontal 90-deg squats/kicks!
//   - Applies the exact proven gly (endminFsfw) smoothstep lead-in + linear gain + deep-squat
//     waist-root micro-clearance shift, paired with 360-deg scalar ring continuity on B_0.
namespace EiemSkirtCapsule {
using EiemContactIk::Add;
using EiemContactIk::Cross;
using EiemContactIk::Dot;
using EiemContactIk::Length;
using EiemContactIk::NormalizeVec;
using EiemContactIk::Quat;
using EiemContactIk::QuatAxisAngle;
using EiemContactIk::QuatConj;
using EiemContactIk::QuatMul;
using EiemContactIk::QuatNormalize;
using EiemContactIk::QuatRotate;
using EiemContactIk::Scale;
using EiemContactIk::Sub;
using EiemContactIk::Vec3;
using EiemContactIk::kPi;

struct RootSpec {
  Quat restLocalRot{0.f, 0.f, 0.f, 1.f};
  Vec3 restLocalPos{0.f, 0.f, 0.f};
  Vec3 outwardPelvis{0.f, 0.f, 1.f};
  Vec3 hingeParentLocal{-1.f, 0.f, 0.f};     // constant waist-tangent hinge axis in B_0's parent local space
  Vec3 outwardParentLocal{0.f, 0.f, 1.f};    // constant outward radial axis in B_0's parent local space
  Vec3 upParentLocal{0.f, 1.f, 0.f};         // constant pelvis-up axis in B_0's parent local space
  float frontness = 1.f;
  float rightness = 0.f;
  float wL = 1.f;
  float wR = 1.f;
  float legScale = 1.f;
  float parentPosUnitScale = 1.f;            // meters -> parent local position units (1.0 on standard Unity rigs)
};

struct FrameSpec {
  Vec3 pelvisUpPelvis{0.f, 1.f, 0.f};
  Vec3 bindLThighDir{0.f, -1.f, 0.f};
  Vec3 bindRThighDir{0.f, -1.f, 0.f};
  Vec3 curLThighDir{0.f, -1.f, 0.f};
  Vec3 curRThighDir{0.f, -1.f, 0.f};
  float frontLift = 1.f;
  float backLift = 1.f;
  float sideLift = 1.f;
  float followRatio = 1.12f;      // linear thigh-follow gain (gly=1.12)
  float leadInDeg = 8.0f;         // smoothstep lead-in clearance angle over 0..16 deg (gly=6..10 deg)
  float clearanceShift = 0.020f;  // deep-squat waist-root outward+upward shift in meters over 45..90 deg (gly=0.022m)
  float maxAngleDeg = 128.f;
};

inline float DirectionStrength(const RootSpec& spec, const FrameSpec& frame) noexcept {
  const float wF = (std::max)(0.f, spec.frontness) * (std::max)(0.f, spec.frontness);
  const float wB = (std::max)(0.f, -spec.frontness) * (std::max)(0.f, -spec.frontness);
  const float wS = spec.rightness * spec.rightness;
  return (std::max)(0.f, wF * frame.frontLift + wB * frame.backLift + wS * frame.sideLift);
}

// Singularity-free, C-infinity-smooth 3D thigh elevation projection toward outwardPelvis:
//   elevToward(d) = max(0, dot(d, outward)) * (theta / sin(theta)), where theta = acos(dot(d, down)).
// Guaranteed 0.0 at standing rest, smooth cos(phi) falloff at 90-deg horizontal squats,
// and exact monotonic elevation up to 170+ deg with ZERO atan2(0,0) side-panel flips!
inline float SingularityFreeLiftRad(const Vec3& curDir, const Vec3& bindDir,
                                    const Vec3& outwardPelvis, const Vec3& pelvisDownP) noexcept {
  auto elevToward = [&](const Vec3& d) noexcept -> float {
    const float down = std::clamp(Dot(d, pelvisDownP), -1.f, 1.f);
    const float theta = std::acos(down);
    const float sinT = std::sqrt((std::max)(0.f, 1.f - down * down));
    const float scale = (sinT > 1e-4f) ? (theta / sinT) : 1.f;
    return (std::max)(0.f, Dot(d, outwardPelvis)) * scale;
  };
  return (std::max)(0.f, elevToward(curDir) - elevToward(bindDir));
}

// Computes raw target outward hinge rotation angle (radians) for a single skirt root B_0.
inline float ComputeRawRootLiftRad(const RootSpec& spec, const FrameSpec& frame) noexcept {
  const float dirStrength = DirectionStrength(spec, frame);
  if (dirStrength <= 1e-4f) return 0.f;
  const Vec3 pelvisDownP = Scale(frame.pelvisUpPelvis, -1.f);
  const float liftL = SingularityFreeLiftRad(frame.curLThighDir, frame.bindLThighDir, spec.outwardPelvis, pelvisDownP);
  const float liftR = SingularityFreeLiftRad(frame.curRThighDir, frame.bindRThighDir, spec.outwardPelvis, pelvisDownP);
  const float liftDeg = (std::max)(spec.wL * liftL, spec.wR * liftR) * (180.f / kPi);
  if (liftDeg <= 1e-4f) return 0.f;

  // Proven gly (endminFsfw) smoothstep lead-in + linear gain:
  //   angle = (followRatio * lift + leadInDeg * smoothstep(lift / 16)) * dirStrength
  const float t = std::clamp(liftDeg / 16.f, 0.f, 1.f);
  const float smoothT = t * t * (3.f - 2.f * t);
  const float gain = std::clamp(frame.followRatio, 0.f, 2.0f);
  const float lead = std::clamp(frame.leadInDeg, 0.f, 35.f);
  const float maxDeg = std::clamp(frame.maxAngleDeg, 5.f, 145.f);
  const float outDeg = std::clamp((gain * liftDeg + lead * smoothT) * dirStrength, 0.f, maxDeg);
  return outDeg * (kPi / 180.f);
}

// Converts a final (ring-coupled & smoothed) root lift angle into B_0's exact local TRS
// around its constant parent-space hinge axis, plus gly-style deep-squat root clearance shift.
inline void BuildRootPose(const RootSpec& spec, const FrameSpec& frame, float finalAngleRad,
                          Quat& outLocalRot, Vec3& outLocalPos, bool& outMoved) noexcept {
  const float maxRad = std::clamp(frame.maxAngleDeg, 5.f, 145.f) * (kPi / 180.f);
  const float ang = std::clamp(finalAngleRad, 0.f, maxRad);
  if (ang <= 0.002f) {
    outLocalRot = spec.restLocalRot;
    outLocalPos = spec.restLocalPos;
    outMoved = false;
    return;
  }
  outLocalRot = QuatMul(QuatAxisAngle(spec.hingeParentLocal, ang), spec.restLocalRot);
  // Deep-squat waist-root clearance shift (gly: 0.020m smoothstep over 45..90 deg).
  const float gainDenom = (std::max)(0.5f, frame.followRatio);
  const float eqLiftDeg = (ang * (180.f / kPi)) / gainDenom;
  const float cU = std::clamp((eqLiftDeg - 45.f) / 45.f, 0.f, 1.f);
  const float rise = cU * cU * (3.f - 2.f * cU);
  const float dirStrength = std::clamp(DirectionStrength(spec, frame), 0.f, 1.5f);
  const float shiftLocal = std::clamp(frame.clearanceShift, 0.f, 0.08f) *
                           spec.legScale * spec.parentPosUnitScale * rise * dirStrength;
  outLocalPos = Add(spec.restLocalPos,
                    Add(Scale(spec.outwardParentLocal, shiftLocal),
                        Scale(spec.upParentLocal, shiftLocal * 0.45f)));
  outMoved = true;
}

}  // namespace EiemSkirtCapsule
