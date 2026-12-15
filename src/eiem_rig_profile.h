#pragma once
#include "eiem_string_util.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Pure C++ generic rig profile rule compiler/evaluator and humanoid bone metric
// extractor. Zero hardcoding of body-type names or character identities.
namespace EiemRigProfile {

struct Metrics {
  double height = 0.0;         // Pose-invariant anatomical head-to-sole height in meters
  double hipHeight = 0.0;      // Pose-invariant pelvis/hip height in meters
  double shoulderWidth = 0.0;  // Distance between left/right upper arms in meters
  double legLength = 0.0;      // Thigh->calf + calf->foot segment length in meters
  std::string code;            // Normalized character code (e.g. "endminf" or "chr_0003_endminf")
  std::string bodyType;        // Logical-path body type (e.g. "girl", "lady", "loli", "tallmale", "boy", "panda")
  std::string authorId;        // Standalone author prefab ID (empty for game characters)
  bool valid = false;

  bool operator==(const Metrics& other) const noexcept {
    return valid == other.valid && code == other.code && bodyType == other.bodyType &&
           authorId == other.authorId &&
           std::fabs(height - other.height) <= 1e-4 &&
           std::fabs(hipHeight - other.hipHeight) <= 1e-4 &&
           std::fabs(shoulderWidth - other.shoulderWidth) <= 1e-4 &&
           std::fabs(legLength - other.legLength) <= 1e-4;
  }
  bool operator!=(const Metrics& other) const noexcept { return !(*this == other); }
};

inline std::string NormalizeKey(std::string value) {
  return EiemStringUtil::LowerAscii(value);
}

inline std::string ShortCharacter(const std::string& value) {
  return EiemStringUtil::ShortCharacterCode(value);
}

inline bool CharacterCodeEquals(const std::string& actual, const std::string& expected) {
  return EiemStringUtil::CharacterCodeEquals(actual, expected);
}

struct Condition {
  enum class Op {
    BoolLit,
    NumLit,
    StrLit,
    FieldHeight,
    FieldHipHeight,
    FieldShoulderWidth,
    FieldLegLength,
    FieldCode,
    FieldBodyType,
    FieldAuthorId,
    Not,
    Neg,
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
  std::string strVal;
  std::shared_ptr<const Condition> left;
  std::shared_ptr<const Condition> right;

  bool IsString() const noexcept {
    return op == Op::StrLit || op == Op::FieldCode || op == Op::FieldBodyType || op == Op::FieldAuthorId;
  }
  bool IsNumeric() const noexcept {
    switch (op) {
      case Op::NumLit:
      case Op::FieldHeight:
      case Op::FieldHipHeight:
      case Op::FieldShoulderWidth:
      case Op::FieldLegLength:
      case Op::Neg:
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

  bool EvalNumber(const Metrics& m, double& out) const noexcept {
    double a = 0.0, b = 0.0;
    switch (op) {
      case Op::NumLit: out = numVal; return std::isfinite(out);
      case Op::FieldHeight: out = m.height; return std::isfinite(out);
      case Op::FieldHipHeight: out = m.hipHeight; return std::isfinite(out);
      case Op::FieldShoulderWidth: out = m.shoulderWidth; return std::isfinite(out);
      case Op::FieldLegLength: out = m.legLength; return std::isfinite(out);
      case Op::Neg:
        if (!left || !left->EvalNumber(m, a)) return false;
        out = -a;
        return std::isfinite(out);
      case Op::Add:
        if (!left || !right || !left->EvalNumber(m, a) || !right->EvalNumber(m, b)) return false;
        out = a + b;
        return std::isfinite(out);
      case Op::Sub:
        if (!left || !right || !left->EvalNumber(m, a) || !right->EvalNumber(m, b)) return false;
        out = a - b;
        return std::isfinite(out);
      case Op::Mul:
        if (!left || !right || !left->EvalNumber(m, a) || !right->EvalNumber(m, b)) return false;
        out = a * b;
        return std::isfinite(out);
      case Op::Div:
        if (!left || !right || !left->EvalNumber(m, a) || !right->EvalNumber(m, b) || b == 0.0) return false;
        out = a / b;
        return std::isfinite(out);
      default:
        return false;
    }
  }

  const std::string& EvalString(const Metrics& m) const noexcept {
    static const std::string empty;
    switch (op) {
      case Op::StrLit: return strVal;
      case Op::FieldCode: return m.code;
      case Op::FieldBodyType: return m.bodyType;
      case Op::FieldAuthorId: return m.authorId;
      default: return empty;
    }
  }

  bool Evaluate(const Metrics& m) const noexcept {
    double a = 0.0, b = 0.0;
    switch (op) {
      case Op::BoolLit: return boolVal;
      case Op::Not: return left && !left->Evaluate(m);
      case Op::And: return left && right && left->Evaluate(m) && right->Evaluate(m);
      case Op::Or: return (left && left->Evaluate(m)) || (right && right->Evaluate(m));
      case Op::EqNum: return left && right && left->EvalNumber(m, a) && right->EvalNumber(m, b) && a == b;
      case Op::NeNum: return left && right && left->EvalNumber(m, a) && right->EvalNumber(m, b) && a != b;
      case Op::LtNum: return left && right && left->EvalNumber(m, a) && right->EvalNumber(m, b) && a < b;
      case Op::LeNum: return left && right && left->EvalNumber(m, a) && right->EvalNumber(m, b) && a <= b;
      case Op::GtNum: return left && right && left->EvalNumber(m, a) && right->EvalNumber(m, b) && a > b;
      case Op::GeNum: return left && right && left->EvalNumber(m, a) && right->EvalNumber(m, b) && a >= b;
      case Op::EqStr: {
        if (!left || !right) return false;
        const auto& sa = left->EvalString(m);
        const auto& sb = right->EvalString(m);
        if (left->op == Op::FieldCode || right->op == Op::FieldCode) return CharacterCodeEquals(sa, sb);
        if (left->op == Op::FieldBodyType || right->op == Op::FieldBodyType)
          return NormalizeKey(sa) == NormalizeKey(sb);
        return sa == sb;
      }
      case Op::NeStr: {
        if (!left || !right) return false;
        const auto& sa = left->EvalString(m);
        const auto& sb = right->EvalString(m);
        if (left->op == Op::FieldCode || right->op == Op::FieldCode) return !CharacterCodeEquals(sa, sb);
        if (left->op == Op::FieldBodyType || right->op == Op::FieldBodyType)
          return NormalizeKey(sa) != NormalizeKey(sb);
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
  bool PeekChar(char c) {
    SkipWs();
    return pos_ < text_.size() && text_[pos_] == c;
  }
  static std::shared_ptr<Condition> Make(Condition::Op op) {
    auto n = std::make_shared<Condition>();
    n->op = op;
    return n;
  }

  std::shared_ptr<const Condition> ParseOr() {
    auto lhs = ParseAnd();
    while (Match("||")) {
      if (!lhs->IsBoolean()) throw std::runtime_error("RigProfile || requires boolean operands");
      auto rhs = ParseAnd();
      if (!rhs->IsBoolean()) throw std::runtime_error("RigProfile || requires boolean operands");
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
      if (!lhs->IsBoolean()) throw std::runtime_error("RigProfile && requires boolean operands");
      auto rhs = ParseComparison();
      if (!rhs->IsBoolean()) throw std::runtime_error("RigProfile && requires boolean operands");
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
        throw std::runtime_error("RigProfile cannot compare string with non-string");
      if (cmp != Cmp::Eq && cmp != Cmp::Ne)
        throw std::runtime_error("RigProfile strings only support == and !=");
      auto node = Make(cmp == Cmp::Eq ? Condition::Op::EqStr : Condition::Op::NeStr);
      node->left = std::move(lhs);
      node->right = std::move(rhs);
      return node;
    }
    if (!lhs->IsNumeric() || !rhs->IsNumeric())
      throw std::runtime_error("RigProfile comparison requires numeric or string operands");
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
      if (!lhs->IsNumeric()) throw std::runtime_error("RigProfile arithmetic requires numeric operands");
      auto rhs = ParseMultiplicative();
      if (!rhs->IsNumeric()) throw std::runtime_error("RigProfile arithmetic requires numeric operands");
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
      if (!lhs->IsNumeric()) throw std::runtime_error("RigProfile arithmetic requires numeric operands");
      auto rhs = ParseUnary();
      if (!rhs->IsNumeric()) throw std::runtime_error("RigProfile arithmetic requires numeric operands");
      auto node = Make(op);
      node->left = std::move(lhs);
      node->right = std::move(rhs);
      lhs = std::move(node);
    }
    return lhs;
  }

  std::shared_ptr<const Condition> ParseUnary() {
    if (++depth_ > 64) throw std::runtime_error("RigProfile condition nesting exceeds 64 levels");
    struct Guard { size_t& d; ~Guard() { --d; } } guard{depth_};
    SkipWs();
    if (pos_ < text_.size() && text_[pos_] == '!' &&
        (pos_ + 1 >= text_.size() || text_[pos_ + 1] != '=')) {
      ++pos_;
      auto operand = ParseUnary();
      if (!operand->IsBoolean()) throw std::runtime_error("RigProfile ! requires a boolean operand");
      auto node = Make(Condition::Op::Not);
      node->left = std::move(operand);
      return node;
    }
    if (Match("-")) {
      auto operand = ParseUnary();
      if (!operand->IsNumeric()) throw std::runtime_error("RigProfile unary - requires a numeric operand");
      auto node = Make(Condition::Op::Neg);
      node->left = std::move(operand);
      return node;
    }
    return ParsePrimary();
  }

  std::shared_ptr<const Condition> ParsePrimary() {
    SkipWs();
    if (pos_ >= text_.size()) throw std::runtime_error("unexpected end of RigProfile condition");
    if (text_[pos_] == '(') {
      ++pos_;
      auto inner = ParseOr();
      if (!Match(")")) throw std::runtime_error("RigProfile condition missing ')'");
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
        throw std::runtime_error("unterminated string literal in RigProfile condition");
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
        throw std::runtime_error("invalid number in RigProfile condition");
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
      if (token == "actor.height") return Make(Condition::Op::FieldHeight);
      if (token == "actor.hip_height") return Make(Condition::Op::FieldHipHeight);
      if (token == "actor.shoulder_width") return Make(Condition::Op::FieldShoulderWidth);
      if (token == "actor.leg_length") return Make(Condition::Op::FieldLegLength);
      if (token == "actor.code") return Make(Condition::Op::FieldCode);
      if (token == "actor.body_type" || token == "body_type") return Make(Condition::Op::FieldBodyType);
      if (token == "actor.author_id") return Make(Condition::Op::FieldAuthorId);
      throw std::runtime_error("unknown RigProfile identifier: " + token);
    }
    throw std::runtime_error(std::string("unexpected token in RigProfile condition: ") + text_[pos_]);
  }

public:
  explicit Parser(const std::string& text) : text_(text) {}

  std::shared_ptr<const Condition> Parse() {
    auto root = ParseOr();
    SkipWs();
    if (pos_ != text_.size())
      throw std::runtime_error("unexpected trailing characters in RigProfile condition: " + text_.substr(pos_));
    if (!root->IsBoolean())
      throw std::runtime_error("RigProfile when condition must evaluate to a boolean");
    return root;
  }
};

inline std::string LeafLower(std::string_view path) {
  const auto slash = path.find_last_of('/');
  auto leaf = slash == std::string_view::npos ? path : path.substr(slash + 1);
  std::string out(leaf);
  return NormalizeKey(std::move(out));
}

inline double Dist3(const std::array<float, 3>& a, const std::array<float, 3>& b) noexcept {
  const double dx = double(a[0]) - double(b[0]);
  const double dy = double(a[1]) - double(b[1]);
  const double dz = double(a[2]) - double(b[2]);
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

enum class Landmark {
  None,
  Head,
  Pelvis,
  UpperArmL,
  UpperArmR,
  ThighL,
  ThighR,
  CalfL,
  CalfR,
  FootL,
  FootR,
};

inline Landmark ClassifyBoneName(std::string_view name) noexcept {
  const auto leaf = LeafLower(name);
  if (leaf.empty()) return Landmark::None;
  // Exact canonical matches across Endfield Bip001, Unity Humanoid, VRM J_Bip, and Mixamo rigs.
  if (leaf == "bip001_head" || leaf == "bip001 head" || leaf == "head" ||
      leaf == "j_bip_c_head" || leaf == "mixamorig:head") return Landmark::Head;
  if (leaf == "bip001_pelvis" || leaf == "bip001 pelvis" || leaf == "pelvis" ||
      leaf == "hips" || leaf == "j_bip_c_hips" || leaf == "mixamorig:hips") return Landmark::Pelvis;
  if (leaf == "bip001_l_upperarm" || leaf == "bip001 l upperarm" || leaf == "l_upperarm" ||
      leaf == "upperarm_l" || leaf == "leftupperarm" || leaf == "j_bip_l_upperarm" ||
      leaf == "mixamorig:leftarm" || leaf == "leftarm") return Landmark::UpperArmL;
  if (leaf == "bip001_r_upperarm" || leaf == "bip001 r upperarm" || leaf == "r_upperarm" ||
      leaf == "upperarm_r" || leaf == "rightupperarm" || leaf == "j_bip_r_upperarm" ||
      leaf == "mixamorig:rightarm" || leaf == "rightarm") return Landmark::UpperArmR;
  if (leaf == "bip001_l_thigh" || leaf == "bip001 l thigh" || leaf == "l_thigh" ||
      leaf == "thigh_l" || leaf == "leftupleg" || leaf == "j_bip_l_upperleg" ||
      leaf == "mixamorig:leftupleg") return Landmark::ThighL;
  if (leaf == "bip001_r_thigh" || leaf == "bip001 r thigh" || leaf == "r_thigh" ||
      leaf == "thigh_r" || leaf == "rightupleg" || leaf == "j_bip_r_upperleg" ||
      leaf == "mixamorig:rightupleg") return Landmark::ThighR;
  if (leaf == "bip001_l_calf" || leaf == "bip001 l calf" || leaf == "l_calf" ||
      leaf == "calf_l" || leaf == "leftleg" || leaf == "j_bip_l_lowerleg" ||
      leaf == "mixamorig:leftleg" || leaf == "shin_l") return Landmark::CalfL;
  if (leaf == "bip001_r_calf" || leaf == "bip001 r calf" || leaf == "r_calf" ||
      leaf == "calf_r" || leaf == "rightleg" || leaf == "j_bip_r_lowerleg" ||
      leaf == "mixamorig:rightleg" || leaf == "shin_r") return Landmark::CalfR;
  if (leaf == "bip001_l_foot" || leaf == "bip001 l foot" || leaf == "l_foot" ||
      leaf == "foot_l" || leaf == "leftfoot" || leaf == "j_bip_l_foot" ||
      leaf == "mixamorig:leftfoot") return Landmark::FootL;
  if (leaf == "bip001_r_foot" || leaf == "bip001 r foot" || leaf == "r_foot" ||
      leaf == "foot_r" || leaf == "rightfoot" || leaf == "j_bip_r_foot" ||
      leaf == "mixamorig:rightfoot") return Landmark::FootR;
  return Landmark::None;
}
}  // namespace Detail

inline std::shared_ptr<const Condition> Parse(const std::string& text) {
  if (text.empty()) throw std::runtime_error("RigProfile when condition cannot be empty");
  return Detail::Parser(text).Parse();
}

struct Rule {
  std::string id;
  std::string name;
  std::string whenText;
  int priority = 0;
  size_t order = 0;
  std::shared_ptr<const Condition> condition;
  bool global = false;
};

inline std::string Evaluate(const std::vector<Rule>& rules, const Metrics& metrics) noexcept {
  for (const auto& rule : rules) {
    if (rule.condition && rule.condition->Evaluate(metrics)) return rule.name;
  }
  return {};
}

inline bool IsLandmarkBoneName(std::string_view name) noexcept {
  return Detail::ClassifyBoneName(name) != Detail::Landmark::None;
}

inline Metrics ComputeMetricsFromBones(
    const std::array<float, 3>& rootPos,
    const std::vector<std::pair<std::string, std::array<float, 3>>>& bones,
    const std::string& code = {},
    const std::string& authorId = {}) noexcept {
  Metrics m;
  m.code = code;
  m.authorId = authorId;
  std::array<bool, 11> has{};
  std::array<std::array<float, 3>, 11> pos{};
  for (const auto& [name, p] : bones) {
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) continue;
    const auto lm = Detail::ClassifyBoneName(name);
    if (lm == Detail::Landmark::None) continue;
    const auto idx = static_cast<size_t>(lm);
    if (!has[idx]) {
      has[idx] = true;
      pos[idx] = p;
    }
  }
  const auto idx = [](Detail::Landmark lm) { return static_cast<size_t>(lm); };
  const auto hasLm = [&](Detail::Landmark lm) { return has[idx(lm)]; };
  const auto& posLm = [&](Detail::Landmark lm) -> const std::array<float, 3>& { return pos[idx(lm)]; };

  // Pose-invariant leg length (average of available sides).
  double legSum = 0.0;
  int legCount = 0;
  auto addLeg = [&](Detail::Landmark thigh, Detail::Landmark calf, Detail::Landmark foot) {
    if (hasLm(thigh) && hasLm(calf) && hasLm(foot)) {
      const double len = Detail::Dist3(posLm(thigh), posLm(calf)) + Detail::Dist3(posLm(calf), posLm(foot));
      if (len > 0.05 && len < 3.0) { legSum += len; ++legCount; }
    } else if (hasLm(thigh) && hasLm(foot)) {
      const double len = Detail::Dist3(posLm(thigh), posLm(foot));
      if (len > 0.05 && len < 3.0) { legSum += len; ++legCount; }
    }
  };
  addLeg(Detail::Landmark::ThighL, Detail::Landmark::CalfL, Detail::Landmark::FootL);
  addLeg(Detail::Landmark::ThighR, Detail::Landmark::CalfR, Detail::Landmark::FootR);
  if (legCount > 0) m.legLength = legSum / double(legCount);

  if (hasLm(Detail::Landmark::UpperArmL) && hasLm(Detail::Landmark::UpperArmR)) {
    const double sw = Detail::Dist3(posLm(Detail::Landmark::UpperArmL), posLm(Detail::Landmark::UpperArmR));
    if (sw > 0.05 && sw < 2.0) m.shoulderWidth = sw;
  }

  // Determine whether the character is currently standing grounded and upright vs jumping/crouching/sitting.
  // Standing uses exact pelvis/head elevation (millimeter-accurate); mid-action poses fall back to
  // pose-invariant 3D segment length (legLength + pelvis->thigh offset + Dist3(Pelvis, Head) + ankle)
  // so jumping or crouching mid-combat never skews height or flips RigProfile!
  double minFootY = 1e9;
  if (hasLm(Detail::Landmark::FootL)) minFootY = (std::min)(minFootY, double(posLm(Detail::Landmark::FootL)[1]) - double(rootPos[1]));
  if (hasLm(Detail::Landmark::FootR)) minFootY = (std::min)(minFootY, double(posLm(Detail::Landmark::FootR)[1]) - double(rootPos[1]));
  const bool feetGrounded = (minFootY >= 0.02 && minFootY <= 0.16);
  const double footAnkleH = feetGrounded ? minFootY : 0.075;

  bool legsStraight = false;
  if (m.legLength > 0.0) {
    double maxLegDrop = 0.0;
    if (hasLm(Detail::Landmark::ThighL) && hasLm(Detail::Landmark::FootL))
      maxLegDrop = (std::max)(maxLegDrop, double(posLm(Detail::Landmark::ThighL)[1]) - double(posLm(Detail::Landmark::FootL)[1]));
    if (hasLm(Detail::Landmark::ThighR) && hasLm(Detail::Landmark::FootR))
      maxLegDrop = (std::max)(maxLegDrop, double(posLm(Detail::Landmark::ThighR)[1]) - double(posLm(Detail::Landmark::FootR)[1]));
    legsStraight = (maxLegDrop >= 0.90 * m.legLength);
  }
  bool torsoUpright = true;
  double torsoLen = 0.0;
  if (hasLm(Detail::Landmark::Pelvis) && hasLm(Detail::Landmark::Head)) {
    torsoLen = Detail::Dist3(posLm(Detail::Landmark::Pelvis), posLm(Detail::Landmark::Head));
    const double torsoY = double(posLm(Detail::Landmark::Head)[1]) - double(posLm(Detail::Landmark::Pelvis)[1]);
    torsoUpright = (torsoLen <= 1e-4) || (torsoY >= 0.88 * torsoLen);
  }
  const bool standingPose = feetGrounded && legsStraight && torsoUpright;

  if (standingPose && hasLm(Detail::Landmark::Pelvis)) {
    const double hy = double(posLm(Detail::Landmark::Pelvis)[1]) - double(rootPos[1]);
    if (hy > 0.1 && hy < 3.0) m.hipHeight = hy;
  } else if (m.legLength > 0.0) {
    m.hipHeight = m.legLength + 0.04 + footAnkleH;
  } else if (hasLm(Detail::Landmark::Pelvis)) {
    const double hy = double(posLm(Detail::Landmark::Pelvis)[1]) - double(rootPos[1]);
    if (hy > 0.1 && hy < 3.0) m.hipHeight = hy;
  }

  if (standingPose && hasLm(Detail::Landmark::Head)) {
    const double h = double(posLm(Detail::Landmark::Head)[1]) - double(rootPos[1]);
    if (h > 0.2 && h < 4.0) m.height = h;
  } else if (m.legLength > 0.0 && torsoLen > 0.0) {
    const double h = m.legLength + 0.04 + torsoLen + footAnkleH;
    if (h > 0.2 && h < 4.0) m.height = h;
  } else if (hasLm(Detail::Landmark::Head)) {
    const double h = double(posLm(Detail::Landmark::Head)[1]) - double(rootPos[1]);
    if (h > 0.2 && h < 4.0) m.height = h;
  }

  m.valid = m.height > 0.0 || m.hipHeight > 0.0 || m.shoulderWidth > 0.0 || m.legLength > 0.0;
  return m;
}

}  // namespace EiemRigProfile
