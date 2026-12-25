#pragma once
#include "eiem_expression.h"
#include "eiem_pointer_interact.h"
#include "eiem_string_util.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Shared by eff.dll and eff_author_assets (INI validator).
// Compiles unified structural (`where=`), dynamic (`when=`), and value (`do=`)
// expressions with typed string/numeric queries over Renderers, Materials,
// Entities, Mod Parts, and Game State — zero Unity dependencies here.
namespace EiemRendererQuery {

inline char LowerChar(char c) noexcept {
  return EiemStringUtil::LowerChar(c);
}

inline bool EqualsIgnoreCase(std::string_view a, std::string_view b) noexcept {
  return EiemStringUtil::EqualsIgnoreCase(a, b);
}

// Non-recursive case-insensitive wildcard match supporting '*' and '?'.
inline bool WildcardMatch(std::string_view pattern, std::string_view text) noexcept {
  return EiemStringUtil::WildcardMatch(pattern, text, true);
}

enum class VisKind : int { Effective = 0, Native = 1, Author = 2, IsVisible = 3 };
enum class MatKind : int { Float = 0, Color = 1, Vector = 2 };
enum class PerDrawKind : int { Wetness = 0, Snow = 1, Rain = 2, WetLocal = 3 };
enum class EntityMeshKind : int { Visible = 0, Exists = 1 };
enum class GameStateKind : int {
  InCombat = 0,
  InBossFight = 1,
  InUi = 2,
  InCutscene = 3,
  WeatherRaining = 4,
  WeatherRainIntensity = 5,
  WeatherSnowing = 6,
  WeatherSnowIntensity = 7,
  Frame = 8,
  DeltaTime = 9,
  InWorld = 10,
};

struct EvalContext {
  const EiemVariables* vars = nullptr;
  void* user = nullptr;

  // Target structural metadata (pre-cached per Renderer; never allocates during eval)
  const std::string* name = nullptr;
  const std::string* path = nullptr;
  const std::string* shader = nullptr;
  const std::string* source = nullptr;
  const std::string* entityType = nullptr;
  const std::string* entityCode = nullptr;
  const std::string* renderHelperType = nullptr;
  int layer = 0;
  int materialCount = 0;
  bool isStageSpawn = false;

  // Optional runtime callbacks (null callbacks safely return false / 0 / "")
  bool (*hasProperty)(void* user, const std::string& prop) = nullptr;
  bool (*allHasProperty)(void* user, const std::string& prop) = nullptr;
  bool (*hasShader)(void* user, const std::string& pattern) = nullptr;
  bool (*hasKeyword)(void* user, const std::string& keyword) = nullptr;
  std::string (*slotShader)(void* user, int index) = nullptr;
  bool (*targetVisible)(void* user, VisKind kind) = nullptr;
  double (*readTargetMaterial)(void* user, MatKind kind, const std::string& prop, int comp) = nullptr;
  double (*readTargetPerDraw)(void* user, PerDrawKind channel) = nullptr;
  bool (*entityMeshQuery)(void* user, EntityMeshKind kind, const std::string& pattern) = nullptr;
  double (*entityMaterialQuery)(void* user, MatKind kind, const std::string& pattern, const std::string& prop, int comp) = nullptr;
  bool (*partVisible)(void* user, const std::string& partId, VisKind kind) = nullptr;
  double (*readPartMaterial)(void* user, const std::string& refId, bool isPart, MatKind kind, const std::string& prop, int comp) = nullptr;
  double (*readGameState)(void* user, GameStateKind kind) = nullptr;
  double (*readMouse)(void* user, EiemPointerInteract::MouseField field) = nullptr;
  double (*readInteract)(void* user, const std::string& handleName, EiemPointerInteract::InteractField field) = nullptr;
};

struct Expr {
  enum class Op {
    NumLit,
    StrLit,
    Param,
    Not,
    Neg,
    Abs,
    Sqrt,
    Add,
    Sub,
    Mul,
    Div,
    Mod,
    Min,
    Max,
    Clamp,
    Lerp,
    Smoothstep,
    EqNum,
    NeNum,
    Lt,
    Le,
    Gt,
    Ge,
    EqStr,
    NeStr,
    MatchStr,
    And,
    Or,
    // Target structural
    TargetName,
    TargetPath,
    TargetShader,
    TargetSource,
    TargetEntityType,
    TargetEntityCode,
    TargetRenderHelperType,
    TargetLayer,
    TargetMaterialCount,
    TargetIsStageSpawn,
    TargetHasProperty,
    TargetAllHasProperty,
    TargetHasShader,
    TargetHasKeyword,
    TargetSlotShader,
    // Target live
    TargetVisible,
    TargetMatRead,
    TargetPerDrawRead,
    // Entity cross-renderer
    EntityMeshQuery,
    EntityMatRead,
    // Mod-local Part / Material cross-query
    PartVisible,
    PartMatRead,
    // Global game state & pointer/interaction queries
    GameState,
    MouseRead,
    InteractRead,
  } op = Op::NumLit;

  double numVal = 0.0;
  std::string strA;
  std::string strB;
  int subKind = 0;
  int comp = 0;
  bool flag = false;
  std::shared_ptr<const Expr> left, right, third;

  // Static analysis flags populated at compile time
  bool usesDynamic = false;
  bool usesLiveTarget = false;
  bool usesTarget = false;
  bool usesLayer = false;
  bool usesGameState = false;
  bool usesPointer = false;
  bool usesMouse = false;
  bool usesMouseWheel = false;
  bool usesMouseOverUi = false;
  bool usesInteract = false;
  uint16_t gameStateMask = 0;
  std::set<std::string> params;

  bool IsString() const noexcept {
    switch (op) {
      case Op::StrLit:
      case Op::TargetName:
      case Op::TargetPath:
      case Op::TargetShader:
      case Op::TargetSource:
      case Op::TargetEntityType:
      case Op::TargetEntityCode:
      case Op::TargetRenderHelperType:
      case Op::TargetSlotShader:
        return true;
      default:
        return false;
    }
  }

  std::string_view EvalStringView(const EvalContext& ctx, std::string& scratch) const {
    switch (op) {
      case Op::StrLit: return strA;
      case Op::TargetName: return ctx.name ? std::string_view(*ctx.name) : std::string_view{};
      case Op::TargetPath: return ctx.path ? std::string_view(*ctx.path) : std::string_view{};
      case Op::TargetShader: return ctx.shader ? std::string_view(*ctx.shader) : std::string_view{};
      case Op::TargetSource: return ctx.source ? std::string_view(*ctx.source) : std::string_view{};
      case Op::TargetEntityType: return ctx.entityType ? std::string_view(*ctx.entityType) : std::string_view{};
      case Op::TargetEntityCode: return ctx.entityCode ? std::string_view(*ctx.entityCode) : std::string_view{};
      case Op::TargetRenderHelperType: return ctx.renderHelperType ? std::string_view(*ctx.renderHelperType) : std::string_view{};
      case Op::TargetSlotShader: {
        if (!ctx.slotShader || !left) return {};
        const int idx = int(std::lround(left->EvalNumber(ctx)));
        scratch = ctx.slotShader(ctx.user, idx);
        return scratch;
      }
      default: return {};
    }
  }

  std::string EvalString(const EvalContext& ctx) const {
    std::string scratch;
    auto sv = EvalStringView(ctx, scratch);
    return scratch.empty() ? std::string(sv) : scratch;
  }

  double EvalNumber(const EvalContext& ctx) const {
    switch (op) {
      case Op::NumLit: return numVal;
      case Op::Param: {
        if (!ctx.vars) return 0.0;
        auto it = ctx.vars->find(strA);
        return (it != ctx.vars->end() && std::isfinite(it->second)) ? it->second : 0.0;
      }
      case Op::Not: return left ? double(left->EvalNumber(ctx) == 0.0) : 1.0;
      case Op::Neg: return left ? -left->EvalNumber(ctx) : 0.0;
      case Op::Abs: return left ? std::abs(left->EvalNumber(ctx)) : 0.0;
      case Op::Sqrt: {
        const double v = left ? left->EvalNumber(ctx) : 0.0;
        return v > 0.0 ? std::sqrt(v) : 0.0;
      }
      case Op::Add: return left->EvalNumber(ctx) + right->EvalNumber(ctx);
      case Op::Sub: return left->EvalNumber(ctx) - right->EvalNumber(ctx);
      case Op::Mul: return left->EvalNumber(ctx) * right->EvalNumber(ctx);
      case Op::Div: {
        const double d = right->EvalNumber(ctx);
        if (d == 0.0) return 0.0;
        const double r = left->EvalNumber(ctx) / d;
        return std::isfinite(r) ? r : 0.0;
      }
      case Op::Mod: {
        const double d = right->EvalNumber(ctx);
        if (d == 0.0) return 0.0;
        const double r = std::fmod(left->EvalNumber(ctx), d);
        return std::isfinite(r) ? r : 0.0;
      }
      case Op::Min: return (std::min)(left->EvalNumber(ctx), right->EvalNumber(ctx));
      case Op::Max: return (std::max)(left->EvalNumber(ctx), right->EvalNumber(ctx));
      case Op::Clamp: {
        const double v = left->EvalNumber(ctx);
        const double lo = right->EvalNumber(ctx);
        const double hi = third->EvalNumber(ctx);
        return lo <= hi ? std::clamp(v, lo, hi) : lo;
      }
      case Op::Lerp: {
        const double a = left->EvalNumber(ctx);
        const double b = right->EvalNumber(ctx);
        const double t = third->EvalNumber(ctx);
        return a + (b - a) * t;
      }
      case Op::Smoothstep: {
        const double e0 = left->EvalNumber(ctx);
        const double e1 = right->EvalNumber(ctx);
        const double x = third->EvalNumber(ctx);
        if (e0 == e1) return x >= e1 ? 1.0 : 0.0;
        const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
      }
      case Op::EqNum: return double(left->EvalNumber(ctx) == right->EvalNumber(ctx));
      case Op::NeNum: return double(left->EvalNumber(ctx) != right->EvalNumber(ctx));
      case Op::Lt: return double(left->EvalNumber(ctx) < right->EvalNumber(ctx));
      case Op::Le: return double(left->EvalNumber(ctx) <= right->EvalNumber(ctx));
      case Op::Gt: return double(left->EvalNumber(ctx) > right->EvalNumber(ctx));
      case Op::Ge: return double(left->EvalNumber(ctx) >= right->EvalNumber(ctx));
      case Op::EqStr: {
        std::string sL, sR;
        return double(EqualsIgnoreCase(left->EvalStringView(ctx, sL), right->EvalStringView(ctx, sR)));
      }
      case Op::NeStr: {
        std::string sL, sR;
        return double(!EqualsIgnoreCase(left->EvalStringView(ctx, sL), right->EvalStringView(ctx, sR)));
      }
      case Op::MatchStr: {
        std::string sL, sR;
        return double(WildcardMatch(right->EvalStringView(ctx, sR), left->EvalStringView(ctx, sL)));
      }
      case Op::And:
        return (left->EvalNumber(ctx) != 0.0 && right->EvalNumber(ctx) != 0.0) ? 1.0 : 0.0;
      case Op::Or:
        return (left->EvalNumber(ctx) != 0.0 || right->EvalNumber(ctx) != 0.0) ? 1.0 : 0.0;
      case Op::TargetLayer: return double(ctx.layer);
      case Op::TargetMaterialCount: return double(ctx.materialCount);
      case Op::TargetIsStageSpawn: return ctx.isStageSpawn ? 1.0 : 0.0;
      case Op::TargetHasProperty:
        return (ctx.hasProperty && ctx.hasProperty(ctx.user, strA)) ? 1.0 : 0.0;
      case Op::TargetAllHasProperty:
        return (ctx.allHasProperty && ctx.allHasProperty(ctx.user, strA)) ? 1.0 : 0.0;
      case Op::TargetHasShader:
        return (ctx.hasShader && ctx.hasShader(ctx.user, strA)) ? 1.0 : 0.0;
      case Op::TargetHasKeyword:
        return (ctx.hasKeyword && ctx.hasKeyword(ctx.user, strA)) ? 1.0 : 0.0;
      case Op::TargetVisible:
        return (ctx.targetVisible && ctx.targetVisible(ctx.user, static_cast<VisKind>(subKind))) ? 1.0 : 0.0;
      case Op::TargetMatRead:
        return ctx.readTargetMaterial
                   ? ctx.readTargetMaterial(ctx.user, static_cast<MatKind>(subKind), strA, comp)
                   : 0.0;
      case Op::TargetPerDrawRead:
        return ctx.readTargetPerDraw
                   ? ctx.readTargetPerDraw(ctx.user, static_cast<PerDrawKind>(subKind))
                   : 0.0;
      case Op::EntityMeshQuery:
        return (ctx.entityMeshQuery && ctx.entityMeshQuery(ctx.user, static_cast<EntityMeshKind>(subKind), strA))
                   ? 1.0
                   : 0.0;
      case Op::EntityMatRead:
        return ctx.entityMaterialQuery
                   ? ctx.entityMaterialQuery(ctx.user, static_cast<MatKind>(subKind), strA, strB, comp)
                   : 0.0;
      case Op::PartVisible:
        return (ctx.partVisible && ctx.partVisible(ctx.user, strA, static_cast<VisKind>(subKind))) ? 1.0 : 0.0;
      case Op::PartMatRead:
        return ctx.readPartMaterial
                   ? ctx.readPartMaterial(ctx.user, strA, flag, static_cast<MatKind>(subKind), strB, comp)
                   : 0.0;
      case Op::GameState:
        return ctx.readGameState ? ctx.readGameState(ctx.user, static_cast<GameStateKind>(subKind)) : 0.0;
      case Op::MouseRead:
        return ctx.readMouse ? ctx.readMouse(ctx.user, static_cast<EiemPointerInteract::MouseField>(subKind)) : 0.0;
      case Op::InteractRead:
        return ctx.readInteract
                   ? ctx.readInteract(ctx.user, strA, static_cast<EiemPointerInteract::InteractField>(subKind))
                   : 0.0;
      default:
        return 0.0;
    }
  }

  bool EvalBool(const EvalContext& ctx) const { return EvalNumber(ctx) != 0.0; }
};

inline bool ParseColorComponent(std::string_view s, int& out) noexcept {
  if (s == "r" || s == "x") { out = 0; return true; }
  if (s == "g" || s == "y") { out = 1; return true; }
  if (s == "b" || s == "z") { out = 2; return true; }
  if (s == "a" || s == "w") { out = 3; return true; }
  return false;
}

inline bool ValidShaderSymbol(std::string_view s) noexcept {
  if (s.empty() || s.size() > 256) return false;
  for (unsigned char c : s) {
    if (!(std::isalnum(c) || c == '_')) return false;
  }
  return true;
}

// Checks whether an expression text references any renderer/part/material/game runtime query
// (used by eiem_control_program.h to route mod-local rules that need live queries vs legacy pure-$param bindings).
inline bool ContainsRuntimeQuery(std::string_view text) noexcept {
  static constexpr std::string_view markers[] = {
      "target.", "entity.", "game.", "mouse.", "interact.",
      ".visible", ".native_visible", ".author_visible",
      ".material_slots[0].", ".float.", ".color.", ".vector.", "~=",
  };
  for (auto m : markers) {
    if (text.find(m) != std::string_view::npos) return true;
  }
  return false;
}

class Parser {
  const std::string& text_;
  size_t pos_ = 0;
  const EiemVariables& declared_;
  const std::set<std::string>* parts_ = nullptr;
  const std::set<std::string>* materials_ = nullptr;
  bool allowTarget_ = true;

  void SkipWs() noexcept {
    while (pos_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[pos_]))) ++pos_;
  }
  [[noreturn]] void Fail(const std::string& msg) const {
    throw std::runtime_error(msg + " at column " + std::to_string(pos_ + 1));
  }
  bool Match(const char* tok) noexcept {
    SkipWs();
    const size_t n = std::char_traits<char>::length(tok);
    if (pos_ + n <= text_.size() && text_.compare(pos_, n, tok) == 0) {
      pos_ += n;
      return true;
    }
    return false;
  }
  bool PeekChar(char c) noexcept {
    SkipWs();
    return pos_ < text_.size() && text_[pos_] == c;
  }
  void ExpectChar(char c) {
    if (!PeekChar(c)) Fail(std::string("expected '") + c + "'");
    ++pos_;
  }
  std::string ReadStringLiteral() {
    SkipWs();
    if (pos_ >= text_.size() || text_[pos_] != '"') Fail("expected string literal");
    ++pos_;
    std::string out;
    while (pos_ < text_.size() && text_[pos_] != '"') {
      if (text_[pos_] == '\\' && pos_ + 1 < text_.size()) {
        ++pos_;
        out.push_back(text_[pos_++]);
      } else {
        out.push_back(text_[pos_++]);
      }
    }
    if (pos_ >= text_.size() || text_[pos_] != '"') Fail("unterminated string literal");
    ++pos_;
    return out;
  }
  std::string ReadIdentifier() {
    SkipWs();
    const size_t start = pos_;
    while (pos_ < text_.size()) {
      const unsigned char c = static_cast<unsigned char>(text_[pos_]);
      if (std::isalnum(c) || c == '_' || c == '.' || c == '$' || c == '[' || c == ']') {
        ++pos_;
      } else {
        break;
      }
    }
    return text_.substr(start, pos_ - start);
  }

  static std::shared_ptr<Expr> MakeNode(Expr::Op op) {
    auto n = std::make_shared<Expr>();
    n->op = op;
    return n;
  }

  static void PropagateMeta(Expr& dst, const Expr& child) {
    dst.usesDynamic = dst.usesDynamic || child.usesDynamic;
    dst.usesLiveTarget = dst.usesLiveTarget || child.usesLiveTarget;
    dst.usesTarget = dst.usesTarget || child.usesTarget;
    dst.usesGameState = dst.usesGameState || child.usesGameState;
    dst.usesPointer = dst.usesPointer || child.usesPointer;
    dst.usesMouse = dst.usesMouse || child.usesMouse;
    dst.usesMouseWheel = dst.usesMouseWheel || child.usesMouseWheel;
    dst.usesMouseOverUi = dst.usesMouseOverUi || child.usesMouseOverUi;
    dst.usesInteract = dst.usesInteract || child.usesInteract;
    dst.usesLayer = dst.usesLayer || child.usesLayer;
    dst.gameStateMask |= child.gameStateMask;
    dst.params.insert(child.params.begin(), child.params.end());
  }

  std::shared_ptr<Expr> ParseMaterialPath(const std::string& rest, bool isTarget,
                                          const std::string& refId, bool isPart) {
    // rest starts after ".material." or ".material_slots[0]." or "target." or "MaterialX."
    std::string r = rest;
    if (r.rfind("material.", 0) == 0) r = r.substr(9);
    MatKind mk = MatKind::Float;
    std::string prop;
    int comp = 0;
    if (r.rfind("float.", 0) == 0) {
      mk = MatKind::Float;
      prop = r.substr(6);
    } else if (r.rfind("color.", 0) == 0) {
      mk = MatKind::Color;
      const auto sub = r.substr(6);
      const auto dot = sub.rfind('.');
      if (dot == std::string::npos || !ParseColorComponent(sub.substr(dot + 1), comp))
        Fail("color query requires .r/.g/.b/.a component: " + rest);
      prop = sub.substr(0, dot);
    } else if (r.rfind("vector.", 0) == 0) {
      mk = MatKind::Vector;
      const auto sub = r.substr(7);
      const auto dot = sub.rfind('.');
      if (dot == std::string::npos || !ParseColorComponent(sub.substr(dot + 1), comp))
        Fail("vector query requires .x/.y/.z/.w component: " + rest);
      prop = sub.substr(0, dot);
    } else {
      Fail("unsupported material query field: " + rest);
    }
    if (!ValidShaderSymbol(prop)) Fail("invalid shader property symbol: " + prop);
    auto n = MakeNode(isTarget ? Expr::Op::TargetMatRead : Expr::Op::PartMatRead);
    n->subKind = static_cast<int>(mk);
    n->comp = comp;
    n->usesDynamic = true;
    n->usesLiveTarget = true;
    if (isTarget) {
      n->strA = prop;
      n->usesTarget = true;
    } else {
      n->strA = refId;
      n->strB = prop;
      n->flag = isPart;
    }
    return n;
  }

  std::shared_ptr<Expr> ParsePrimary() {
    SkipWs();
    if (pos_ >= text_.size()) Fail("unexpected end of expression");
    if (text_[pos_] == '(') {
      ++pos_;
      auto inner = ParseOr();
      ExpectChar(')');
      return inner;
    }
    if (text_[pos_] == '"') {
      auto n = MakeNode(Expr::Op::StrLit);
      n->strA = ReadStringLiteral();
      return n;
    }
    if (std::isdigit(static_cast<unsigned char>(text_[pos_])) ||
        (text_[pos_] == '.' && pos_ + 1 < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_ + 1])))) {
      char* end = nullptr;
      errno = 0;
      const double v = std::strtod(text_.c_str() + pos_, &end);
      if (errno || end == text_.c_str() + pos_ || !std::isfinite(v)) Fail("invalid number");
      pos_ = size_t(end - text_.c_str());
      auto n = MakeNode(Expr::Op::NumLit);
      n->numVal = v;
      return n;
    }

    const std::string ident = ReadIdentifier();
    if (ident.empty()) Fail("expected operand");

    // Function calls
    if (PeekChar('(')) {
      ++pos_;
      if (ident == "min" || ident == "max") {
        auto a = ParseOr();
        ExpectChar(',');
        auto b = ParseOr();
        ExpectChar(')');
        if (a->IsString() || b->IsString()) Fail(ident + " requires numeric arguments");
        auto n = MakeNode(ident == "min" ? Expr::Op::Min : Expr::Op::Max);
        n->left = a;
        n->right = b;
        PropagateMeta(*n, *a);
        PropagateMeta(*n, *b);
        return n;
      }
      if (ident == "abs" || ident == "sqrt") {
        auto a = ParseOr();
        ExpectChar(')');
        if (a->IsString()) Fail(ident + " requires numeric argument");
        auto n = MakeNode(ident == "abs" ? Expr::Op::Abs : Expr::Op::Sqrt);
        n->left = a;
        PropagateMeta(*n, *a);
        return n;
      }
      if (ident == "clamp" || ident == "lerp" || ident == "smoothstep") {
        auto a = ParseOr();
        ExpectChar(',');
        auto b = ParseOr();
        ExpectChar(',');
        auto c = ParseOr();
        ExpectChar(')');
        if (a->IsString() || b->IsString() || c->IsString()) Fail(ident + " requires numeric arguments");
        const Expr::Op op = ident == "clamp" ? Expr::Op::Clamp
                            : (ident == "lerp" ? Expr::Op::Lerp : Expr::Op::Smoothstep);
        auto n = MakeNode(op);
        n->left = a;
        n->right = b;
        n->third = c;
        PropagateMeta(*n, *a);
        PropagateMeta(*n, *b);
        PropagateMeta(*n, *c);
        return n;
      }
      if (ident == "target.has_property" || ident == "target.all_has_property" ||
          ident == "target.has_shader" || ident == "target.has_keyword") {
        if (!allowTarget_) Fail(ident + " is not available in this rule");
        const auto arg = ReadStringLiteral();
        ExpectChar(')');
        if (arg.empty()) Fail(ident + " requires non-empty string");
        Expr::Op op = Expr::Op::TargetHasProperty;
        if (ident == "target.all_has_property") op = Expr::Op::TargetAllHasProperty;
        else if (ident == "target.has_shader") op = Expr::Op::TargetHasShader;
        else if (ident == "target.has_keyword") op = Expr::Op::TargetHasKeyword;
        auto n = MakeNode(op);
        n->strA = arg;
        n->usesTarget = true;
        return n;
      }
      if (ident == "target.slot_shader") {
        if (!allowTarget_) Fail("target.slot_shader is not available in this rule");
        auto idx = ParseOr();
        ExpectChar(')');
        if (idx->IsString()) Fail("target.slot_shader requires numeric index");
        auto n = MakeNode(Expr::Op::TargetSlotShader);
        n->left = idx;
        n->usesTarget = true;
        PropagateMeta(*n, *idx);
        return n;
      }
      if (ident == "entity.mesh_visible" || ident == "entity.mesh_exists") {
        if (!allowTarget_) Fail(ident + " requires a target renderer");
        const auto pat = ReadStringLiteral();
        ExpectChar(')');
        if (pat.empty()) Fail(ident + " requires non-empty mesh pattern");
        auto n = MakeNode(Expr::Op::EntityMeshQuery);
        n->strA = pat;
        n->subKind = static_cast<int>(ident == "entity.mesh_visible" ? EntityMeshKind::Visible : EntityMeshKind::Exists);
        n->usesTarget = true;
        n->usesDynamic = true;
        n->usesLiveTarget = true;
        return n;
      }
      if (ident == "entity.material_float" || ident == "entity.material_color" || ident == "entity.material_vector") {
        if (!allowTarget_) Fail(ident + " requires a target renderer");
        const auto pat = ReadStringLiteral();
        ExpectChar(',');
        const auto prop = ReadStringLiteral();
        int comp = 0;
        MatKind mk = MatKind::Float;
        if (ident == "entity.material_color" || ident == "entity.material_vector") {
          mk = ident == "entity.material_color" ? MatKind::Color : MatKind::Vector;
          ExpectChar(',');
          const auto compStr = ReadStringLiteral();
          if (!ParseColorComponent(compStr, comp)) Fail("invalid component: " + compStr);
        }
        ExpectChar(')');
        if (pat.empty() || !ValidShaderSymbol(prop)) Fail("invalid entity material query arguments");
        auto n = MakeNode(Expr::Op::EntityMatRead);
        n->strA = pat;
        n->strB = prop;
        n->subKind = static_cast<int>(mk);
        n->comp = comp;
        n->usesTarget = true;
        n->usesDynamic = true;
        n->usesLiveTarget = true;
        return n;
      }
      Fail("unknown function: " + ident);
    }

    // Boolean literals
    if (ident == "true" || ident == "false") {
      auto n = MakeNode(Expr::Op::NumLit);
      n->numVal = (ident == "true") ? 1.0 : 0.0;
      return n;
    }

    // Mod $parameter
    if (ident[0] == '$') {
      if (!EiemVariableName(ident) || !declared_.count(ident)) Fail("undeclared variable: " + ident);
      auto n = MakeNode(Expr::Op::Param);
      n->strA = ident;
      n->params.insert(ident);
      return n;
    }

    // Mouse pointer queries (mouse.u/v/x/y/dx/dy/wheel/lmb/rmb/mmb/cursor_visible/over_viewport)
    if (ident.rfind("mouse.", 0) == 0) {
      EiemPointerInteract::MouseField mf{};
      if (!EiemPointerInteract::ParseMouseField(ident, mf)) Fail("unknown mouse pointer query: " + ident);
      auto n = MakeNode(Expr::Op::MouseRead);
      n->subKind = static_cast<int>(mf);
      n->usesDynamic = true;
      n->usesPointer = true;
      n->usesMouse = true;
      if (mf == EiemPointerInteract::MouseField::Wheel) n->usesMouseWheel = true;
      if (mf == EiemPointerInteract::MouseField::OverUi) n->usesMouseOverUi = true;
      return n;
    }

    // 3D character interaction handle queries (interact.<Name>.<field>)
    if (ident.rfind("interact.", 0) == 0) {
      std::string handleName;
      EiemPointerInteract::InteractField field{};
      if (!EiemPointerInteract::SplitInteractToken(ident, handleName, field))
        Fail("invalid interact query (expected interact.<Name>.<field>): " + ident);
      auto n = MakeNode(Expr::Op::InteractRead);
      n->strA = std::move(handleName);
      n->subKind = static_cast<int>(field);
      n->usesDynamic = true;
      n->usesPointer = true;
      n->usesInteract = true;
      return n;
    }

    // Global game.* state queries
    if (ident.rfind("game.", 0) == 0) {
      auto makeGame = [](GameStateKind k) {
        auto n = MakeNode(Expr::Op::GameState);
        n->subKind = static_cast<int>(k);
        n->usesDynamic = true;
        n->usesGameState = true;
        n->gameStateMask = uint16_t(1u << static_cast<int>(k));
        return n;
      };
      if (ident == "game.in_combat") return makeGame(GameStateKind::InCombat);
      if (ident == "game.in_boss_fight") return makeGame(GameStateKind::InBossFight);
      if (ident == "game.in_ui") return makeGame(GameStateKind::InUi);
      if (ident == "game.in_world") return makeGame(GameStateKind::InWorld);
      if (ident == "game.in_cutscene") return makeGame(GameStateKind::InCutscene);
      if (ident == "game.weather.raining") return makeGame(GameStateKind::WeatherRaining);
      if (ident == "game.weather.rain_intensity") return makeGame(GameStateKind::WeatherRainIntensity);
      if (ident == "game.weather.snowing") return makeGame(GameStateKind::WeatherSnowing);
      if (ident == "game.weather.snow_intensity") return makeGame(GameStateKind::WeatherSnowIntensity);
      if (ident == "game.frame") return makeGame(GameStateKind::Frame);
      if (ident == "game.dt") return makeGame(GameStateKind::DeltaTime);
      Fail("unknown game state query: " + ident);
    }

    // Target queries
    if (ident.rfind("target.", 0) == 0) {
      if (!allowTarget_) Fail("target.* is not available in this rule: " + ident);
      const auto rest = ident.substr(7);
      auto makeT = [](Expr::Op op, bool dyn = false) {
        auto n = MakeNode(op);
        n->usesTarget = true;
        n->usesDynamic = dyn;
        n->usesLiveTarget = dyn;
        return n;
      };
      if (rest == "name") return makeT(Expr::Op::TargetName);
      if (rest == "path") return makeT(Expr::Op::TargetPath);
      if (rest == "shader") return makeT(Expr::Op::TargetShader);
      if (rest == "source") return makeT(Expr::Op::TargetSource);
      if (rest == "entity.type") return makeT(Expr::Op::TargetEntityType);
      if (rest == "entity.code") return makeT(Expr::Op::TargetEntityCode);
      if (rest == "render_helper_type") return makeT(Expr::Op::TargetRenderHelperType);
      if (rest == "layer") { auto n = makeT(Expr::Op::TargetLayer); n->usesLayer = true; return n; }
      if (rest == "material_count") return makeT(Expr::Op::TargetMaterialCount);
      if (rest == "is_stage_spawn") return makeT(Expr::Op::TargetIsStageSpawn);
      if (rest == "visible" || rest == "native_visible" || rest == "author_visible" || rest == "is_visible") {
        auto n = makeT(Expr::Op::TargetVisible, true);
        if (rest == "visible") n->subKind = static_cast<int>(VisKind::Effective);
        else if (rest == "native_visible") n->subKind = static_cast<int>(VisKind::Native);
        else if (rest == "author_visible") n->subKind = static_cast<int>(VisKind::Author);
        else n->subKind = static_cast<int>(VisKind::IsVisible);
        return n;
      }
      if (rest.rfind("per_draw.", 0) == 0) {
        const auto ch = rest.substr(9);
        auto n = makeT(Expr::Op::TargetPerDrawRead, true);
        if (ch == "character_wetness") n->subKind = static_cast<int>(PerDrawKind::Wetness);
        else if (ch == "character_snow") n->subKind = static_cast<int>(PerDrawKind::Snow);
        else if (ch == "character_rain") n->subKind = static_cast<int>(PerDrawKind::Rain);
        else if (ch == "character_wet_local") n->subKind = static_cast<int>(PerDrawKind::WetLocal);
        else Fail("unknown target.per_draw channel: " + ch);
        return n;
      }
      if (rest.rfind("material.", 0) == 0 || rest.rfind("float.", 0) == 0 ||
          rest.rfind("color.", 0) == 0 || rest.rfind("vector.", 0) == 0) {
        return ParseMaterialPath(rest, true, {}, false);
      }
      Fail("unknown target query: " + ident);
    }

    // Mod-local PartX.* or MaterialX.* cross-queries
    const auto dot = ident.find('.');
    if (dot != std::string::npos) {
      const auto head = ident.substr(0, dot);
      const auto tail = ident.substr(dot + 1);
      if (parts_ && parts_->count(head)) {
        if (tail == "visible" || tail == "native_visible" || tail == "author_visible") {
          auto n = MakeNode(Expr::Op::PartVisible);
          n->strA = head;
          n->subKind = static_cast<int>(
              tail == "visible" ? VisKind::Effective
                                : (tail == "native_visible" ? VisKind::Native : VisKind::Author));
          n->usesDynamic = true;
          n->usesLiveTarget = true;
          return n;
        }
        constexpr char slotPrefix[] = "material_slots[0].";
        if (tail.rfind(slotPrefix, 0) == 0) {
          return ParseMaterialPath(tail.substr(sizeof(slotPrefix) - 1), false, head, true);
        }
        if (tail.rfind("material.", 0) == 0 || tail.rfind("float.", 0) == 0 ||
            tail.rfind("color.", 0) == 0 || tail.rfind("vector.", 0) == 0) {
          return ParseMaterialPath(tail, false, head, true);
        }
        Fail("unknown Part query field: " + ident);
      }
      if (materials_ && materials_->count(head)) {
        return ParseMaterialPath(tail, false, head, false);
      }
    }

    Fail("unknown identifier in query expression: " + ident);
  }

  std::shared_ptr<Expr> ParseUnary() {
    if (Match("!")) {
      auto a = ParseUnary();
      if (a->IsString()) Fail("'!' requires boolean/numeric operand");
      auto n = MakeNode(Expr::Op::Not);
      n->left = a;
      PropagateMeta(*n, *a);
      return n;
    }
    if (Match("-")) {
      auto a = ParseUnary();
      if (a->IsString()) Fail("unary '-' requires numeric operand");
      auto n = MakeNode(Expr::Op::Neg);
      n->left = a;
      PropagateMeta(*n, *a);
      return n;
    }
    if (Match("+")) return ParseUnary();
    return ParsePrimary();
  }

  std::shared_ptr<Expr> ParseMul() {
    auto lhs = ParseUnary();
    for (;;) {
      Expr::Op op;
      if (Match("*")) op = Expr::Op::Mul;
      else if (Match("/")) op = Expr::Op::Div;
      else if (Match("%")) op = Expr::Op::Mod;
      else break;
      auto rhs = ParseUnary();
      if (lhs->IsString() || rhs->IsString()) Fail("arithmetic requires numeric operands");
      auto n = MakeNode(op);
      n->left = lhs;
      n->right = rhs;
      PropagateMeta(*n, *lhs);
      PropagateMeta(*n, *rhs);
      lhs = std::move(n);
    }
    return lhs;
  }

  std::shared_ptr<Expr> ParseAdd() {
    auto lhs = ParseMul();
    for (;;) {
      Expr::Op op;
      if (Match("+")) op = Expr::Op::Add;
      else if (Match("-")) op = Expr::Op::Sub;
      else break;
      auto rhs = ParseMul();
      if (lhs->IsString() || rhs->IsString()) Fail("arithmetic requires numeric operands");
      auto n = MakeNode(op);
      n->left = lhs;
      n->right = rhs;
      PropagateMeta(*n, *lhs);
      PropagateMeta(*n, *rhs);
      lhs = std::move(n);
    }
    return lhs;
  }

  std::shared_ptr<Expr> ParseRel() {
    auto lhs = ParseAdd();
    for (;;) {
      Expr::Op op;
      bool isGlob = false;
      if (Match("<=")) op = Expr::Op::Le;
      else if (Match(">=")) op = Expr::Op::Ge;
      else if (Match("<")) op = Expr::Op::Lt;
      else if (Match(">")) op = Expr::Op::Gt;
      else if (Match("~=")) { op = Expr::Op::MatchStr; isGlob = true; }
      else break;
      auto rhs = ParseAdd();
      if (isGlob) {
        if (!lhs->IsString() || !rhs->IsString()) Fail("'~=' requires string operands");
      } else if (lhs->IsString() || rhs->IsString()) {
        Fail("relational comparison requires numeric operands");
      }
      auto n = MakeNode(op);
      n->left = lhs;
      n->right = rhs;
      PropagateMeta(*n, *lhs);
      PropagateMeta(*n, *rhs);
      lhs = std::move(n);
    }
    return lhs;
  }

  std::shared_ptr<Expr> ParseEq() {
    auto lhs = ParseRel();
    for (;;) {
      bool isEq = false;
      if (Match("==")) isEq = true;
      else if (Match("!=")) isEq = false;
      else break;
      auto rhs = ParseRel();
      if (lhs->IsString() != rhs->IsString()) Fail("cannot compare string with number");
      auto n = MakeNode(lhs->IsString() ? (isEq ? Expr::Op::EqStr : Expr::Op::NeStr)
                                        : (isEq ? Expr::Op::EqNum : Expr::Op::NeNum));
      n->left = lhs;
      n->right = rhs;
      PropagateMeta(*n, *lhs);
      PropagateMeta(*n, *rhs);
      lhs = std::move(n);
    }
    return lhs;
  }

  std::shared_ptr<Expr> ParseAnd() {
    auto lhs = ParseEq();
    while (Match("&&")) {
      auto rhs = ParseEq();
      if (lhs->IsString() || rhs->IsString()) Fail("'&&' requires boolean/numeric operands");
      auto n = MakeNode(Expr::Op::And);
      n->left = lhs;
      n->right = rhs;
      PropagateMeta(*n, *lhs);
      PropagateMeta(*n, *rhs);
      lhs = std::move(n);
    }
    return lhs;
  }

  std::shared_ptr<Expr> ParseOr() {
    auto lhs = ParseAnd();
    while (Match("||")) {
      auto rhs = ParseAnd();
      if (lhs->IsString() || rhs->IsString()) Fail("'||' requires boolean/numeric operands");
      auto n = MakeNode(Expr::Op::Or);
      n->left = lhs;
      n->right = rhs;
      PropagateMeta(*n, *lhs);
      PropagateMeta(*n, *rhs);
      lhs = std::move(n);
    }
    return lhs;
  }

 public:
  Parser(const std::string& text, const EiemVariables& declared,
         const std::set<std::string>* parts = nullptr,
         const std::set<std::string>* materials = nullptr,
         bool allowTarget = true)
      : text_(text), declared_(declared), parts_(parts), materials_(materials), allowTarget_(allowTarget) {}

  std::shared_ptr<const Expr> Parse() {
    auto root = ParseOr();
    SkipWs();
    if (pos_ != text_.size()) Fail("unexpected trailing token in expression");
    if (root->IsString()) Fail("expression must evaluate to a number or boolean");
    return root;
  }
};

inline std::shared_ptr<const Expr> Parse(const std::string& text, const EiemVariables& declared,
                                         const std::set<std::string>* parts = nullptr,
                                         const std::set<std::string>* materials = nullptr,
                                         bool allowTarget = true) {
  return Parser(text, declared, parts, materials, allowTarget).Parse();
}

}  // namespace EiemRendererQuery
