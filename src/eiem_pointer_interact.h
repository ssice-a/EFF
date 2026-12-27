#pragma once
#include "eiem_expression.h"
#include "eiem_math_3d.h"
#include "eiem_string_util.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Pure C++ Pointer, 3D Character Interaction Handle ([Interact*]), and 2nd-Order
// Spring ([Spring*]) definitions & analytical math primitives.
// Zero Unity / Windows dependencies; shared by eff.dll, eff_author_assets, and smoke tests.
namespace EiemPointerInteract {

using EiemMath3D::Add;
using EiemMath3D::Cross;
using EiemMath3D::Dot;
using EiemMath3D::Length;
using EiemMath3D::LengthSq;
using EiemMath3D::NormalizeVec;
using EiemMath3D::Scale;
using EiemMath3D::Sub;
using EiemMath3D::Vec3;

// Portable modifier mask matching Windows MOD_* semantics without <windows.h>.
inline constexpr uint32_t kModAlt = 0x0001u;
inline constexpr uint32_t kModCtrl = 0x0002u;
inline constexpr uint32_t kModShift = 0x0004u;
inline constexpr uint32_t kModWin = 0x0008u;

// Portable Win32 mouse virtual-key codes (matches VK_* without pulling <windows.h>).
inline constexpr uint32_t kVkLButton = 0x01u;
inline constexpr uint32_t kVkRButton = 0x02u;
inline constexpr uint32_t kVkMButton = 0x04u;
inline constexpr uint32_t kVkXButton1 = 0x05u;
inline constexpr uint32_t kVkXButton2 = 0x06u;

inline constexpr bool IsMouseVk(uint32_t vk) noexcept {
  return vk == kVkLButton || vk == kVkRButton || vk == kVkMButton ||
         vk == kVkXButton1 || vk == kVkXButton2;
}

inline constexpr uint8_t MouseBitForVk(uint32_t vk) noexcept {
  switch (vk) {
    case kVkLButton: return 1u;
    case kVkRButton: return 2u;
    case kVkMButton: return 4u;
    case kVkXButton1: return 8u;
    case kVkXButton2: return 16u;
    default: return 0u;
  }
}

inline constexpr uint32_t SelfModifierForVk(uint32_t vk) noexcept {
  switch (vk) {
    case 0x10u:  // VK_SHIFT
    case 0xA0u:  // VK_LSHIFT
    case 0xA1u:  // VK_RSHIFT
      return kModShift;
    case 0x11u:  // VK_CONTROL
    case 0xA2u:  // VK_LCONTROL
    case 0xA3u:  // VK_RCONTROL
      return kModCtrl;
    case 0x12u:  // VK_MENU
    case 0xA4u:  // VK_LMENU
    case 0xA5u:  // VK_RMENU
      return kModAlt;
    case 0x5Bu:  // VK_LWIN
    case 0x5Cu:  // VK_RWIN
      return kModWin;
    default:
      return 0u;
  }
}

inline constexpr std::array<const char*, 9> kInteractGameStateTokens{
    "game.in_world",
    "game.in_ui",
    "game.in_combat",
    "game.in_boss_fight",
    "game.in_cutscene",
    "game.weather.raining",
    "game.weather.rain_intensity",
    "game.weather.snowing",
    "game.weather.snow_intensity",
};

inline bool IsInteractGameStateToken(std::string_view token) noexcept {
  for (const char* name : kInteractGameStateTokens) {
    if (token == name) return true;
  }
  return false;
}

enum class MouseField : uint8_t {
  U = 0,
  V,
  X,
  Y,
  Dx,
  Dy,
  Wheel,
  Lmb,
  Rmb,
  Mmb,
  Xmb1,
  Xmb2,
  CursorVisible,
  OverViewport,
  OverUi,
  Count
};

inline constexpr std::array<const char*, static_cast<size_t>(MouseField::Count)> kMouseFieldNames{
    "mouse.u",
    "mouse.v",
    "mouse.x",
    "mouse.y",
    "mouse.dx",
    "mouse.dy",
    "mouse.wheel",
    "mouse.lmb",
    "mouse.rmb",
    "mouse.mmb",
    "mouse.xmb1",
    "mouse.xmb2",
    "mouse.cursor_visible",
    "mouse.over_viewport",
    "mouse.over_ui",
};

struct MouseState {
  double u = 0.0;
  double v = 0.0;
  double x = 0.0;
  double y = 0.0;
  double dx = 0.0;
  double dy = 0.0;
  double wheel = 0.0;
  bool lmb = false;
  bool rmb = false;
  bool mmb = false;
  bool xmb1 = false;
  bool xmb2 = false;
  bool cursorVisible = false;
  bool overViewport = false;
  bool overUi = false;
  bool focused = false;
  int viewportW = 0;
  int viewportH = 0;
  // Optional 3D camera ray for the current cursor/crosshair position (valid when hasRay==true).
  Vec3 rayOrigin{0.f, 0.f, 0.f};
  Vec3 rayDir{0.f, 0.f, 1.f};
  Vec3 camPos{0.f, 0.f, 0.f};
  Vec3 camForward{0.f, 0.f, 1.f};
  Vec3 camRight{1.f, 0.f, 0.f};
  Vec3 camUp{0.f, 1.f, 0.f};
  bool hasRay = false;
};

inline bool ParseMouseField(std::string_view token, MouseField& out) noexcept {
  for (size_t i = 0; i < kMouseFieldNames.size(); ++i) {
    if (token == kMouseFieldNames[i]) {
      out = static_cast<MouseField>(i);
      return true;
    }
  }
  return false;
}

inline double ReadMouseField(const MouseState& s, MouseField f) noexcept {
  switch (f) {
    case MouseField::U: return s.u;
    case MouseField::V: return s.v;
    case MouseField::X: return s.x;
    case MouseField::Y: return s.y;
    case MouseField::Dx: return s.dx;
    case MouseField::Dy: return s.dy;
    case MouseField::Wheel: return s.wheel;
    case MouseField::Lmb: return s.lmb ? 1.0 : 0.0;
    case MouseField::Rmb: return s.rmb ? 1.0 : 0.0;
    case MouseField::Mmb: return s.mmb ? 1.0 : 0.0;
    case MouseField::Xmb1: return s.xmb1 ? 1.0 : 0.0;
    case MouseField::Xmb2: return s.xmb2 ? 1.0 : 0.0;
    case MouseField::CursorVisible: return s.cursorVisible ? 1.0 : 0.0;
    case MouseField::OverViewport: return s.overViewport ? 1.0 : 0.0;
    case MouseField::OverUi: return s.overUi ? 1.0 : 0.0;
    default: return 0.0;
  }
}

enum class InteractField : uint8_t {
  Hovered = 0,
  Dragging,
  X,
  Y,
  Z,
  RawX,
  RawY,
  RawZ,
  VelX,
  VelY,
  VelZ,
  Distance,
  Ratio,
  Speed,
  Stroke,
  HitT,
  WorldX,
  WorldY,
  WorldZ,
  Count
};

inline constexpr std::array<const char*, static_cast<size_t>(InteractField::Count)> kInteractFieldSuffixes{
    "hovered",
    "dragging",
    "x",
    "y",
    "z",
    "raw_x",
    "raw_y",
    "raw_z",
    "vel_x",
    "vel_y",
    "vel_z",
    "distance",
    "ratio",
    "speed",
    "stroke",
    "hit_t",
    "world_x",
    "world_y",
    "world_z",
};

inline bool ParseInteractField(std::string_view suffix, InteractField& out) noexcept {
  for (size_t i = 0; i < kInteractFieldSuffixes.size(); ++i) {
    if (suffix == kInteractFieldSuffixes[i]) {
      out = static_cast<InteractField>(i);
      return true;
    }
  }
  return false;
}

// Splits "interact.<Name>.<field>" into (Name, field).
inline bool SplitInteractToken(std::string_view token, std::string& outName, InteractField& outField) {
  constexpr std::string_view prefix = "interact.";
  if (token.size() <= prefix.size() || token.substr(0, prefix.size()) != prefix) return false;
  const auto rest = token.substr(prefix.size());
  const auto dot = rest.find('.');
  if (dot == std::string_view::npos || dot == 0 || dot + 1 >= rest.size()) return false;
  if (rest.find('.', dot + 1) != std::string_view::npos) return false;
  if (!ParseInteractField(rest.substr(dot + 1), outField)) return false;
  outName.assign(rest.substr(0, dot));
  return true;
}

inline bool IsPointerOrInteractToken(std::string_view token) noexcept {
  MouseField mf{};
  if (ParseMouseField(token, mf)) return true;
  constexpr std::string_view prefix = "interact.";
  if (token.size() <= prefix.size() || token.substr(0, prefix.size()) != prefix) return false;
  const auto rest = token.substr(prefix.size());
  const auto dot = rest.find('.');
  if (dot == std::string_view::npos || dot == 0 || dot + 1 >= rest.size()) return false;
  if (rest.find('.', dot + 1) != std::string_view::npos) return false;
  InteractField inf{};
  return ParseInteractField(rest.substr(dot + 1), inf);
}

enum class InteractButton : uint8_t { Left = 0, Right = 1, Middle = 2, X1 = 3, X2 = 4, Key = 5 };
enum class CursorMode : uint8_t { Cursor = 0, Crosshair = 1, Any = 2 };
enum class ModifierMatch : uint8_t { Auto = 0, Exact = 1, Loose = 2 };
enum class BlockOverUi : uint8_t { False = 0, True = 1, Auto = 2 };
enum class CaptureMode : uint8_t { None = 0, Hover = 1, Drag = 2 };
enum class DragSpace : uint8_t { Actor = 0, Bone = 1, Camera = 2, Screen = 3 };
enum class InteractEventKind : uint8_t { Press = 0, Release = 1, Drag = 2, HoverEnter = 3, HoverExit = 4 };

inline constexpr uint8_t kSceneWorld = 0x01u;
inline constexpr uint8_t kSceneUi = 0x02u;
inline constexpr uint8_t kSceneStory = 0x04u;
inline constexpr uint8_t kSceneAll = kSceneWorld | kSceneUi | kSceneStory;

inline constexpr InteractButton ButtonForVk(uint32_t vk) noexcept {
  switch (vk) {
    case kVkLButton: return InteractButton::Left;
    case kVkRButton: return InteractButton::Right;
    case kVkMButton: return InteractButton::Middle;
    case kVkXButton1: return InteractButton::X1;
    case kVkXButton2: return InteractButton::X2;
    default: return InteractButton::Key;
  }
}

struct InteractDef {
  std::string id;    // Full INI section name (e.g. "InteractHeadPat")
  std::string name;  // Short name without "Interact" prefix (e.g. "HeadPat")
  bool global = false;
  std::vector<std::string> characters;
  std::string boneA;  // Required lowercase bone selector (wildcard/suffix/exact)
  std::string boneB;  // Optional second bone for capsule
  Vec3 offsetA{0.f, 0.f, 0.f};
  Vec3 offsetB{0.f, 0.f, 0.f};
  float radius = 0.14f;
  float radiusB = 0.14f;
  InteractButton button = InteractButton::Left;
  uint32_t triggerVk = kVkLButton;
  uint32_t modifiers = 0;
  bool requireCursor = true;
  CursorMode cursorMode = CursorMode::Cursor;
  ModifierMatch modifierMatch = ModifierMatch::Auto;
  uint8_t allowScenes = kSceneWorld | kSceneUi;
  BlockOverUi blockOverUi = BlockOverUi::False;
  CaptureMode capture = CaptureMode::Drag;
  DragSpace dragSpace = DragSpace::Actor;
  float maxDistance = 0.30f;
  float maxHitDistance = 12.0f;
  float dragSensitivity = 1.0f;
  float springStiffness = 140.f;
  float springDamping = 16.f;
  float strokeDecay = 1.0f;
  int priority = 0;
  std::shared_ptr<EiemExpression> enabled;
  std::shared_ptr<EiemExpression> when;
  bool usesOverUi = false;
  bool usesMouseWheel = false;
  bool condUsesVars = false;

  bool IsMouseTrigger() const noexcept { return IsMouseVk(triggerVk); }
  uint8_t MouseCaptureBit() const noexcept { return MouseBitForVk(triggerVk); }
  bool AllowsHiddenCursor() const noexcept { return cursorMode != CursorMode::Cursor; }

  bool AllowsCursorState(bool cursorVisible) const noexcept {
    switch (cursorMode) {
      case CursorMode::Cursor: return cursorVisible;
      case CursorMode::Crosshair: return !cursorVisible;
      case CursorMode::Any: return true;
    }
    return cursorVisible;
  }

  // Open-world locked crosshair mode (no visible pointer) must never silently hijack
  // unmodified primary attack/dodge mouse buttons (LMB/RMB) when the character crosses
  // screen center (e.g. during jumps or combat). Side buttons, keyboard triggers, and
  // modifier chords remain eligible; unmodified LMB/RMB still works with a visible cursor
  // (UI Preview or Alt-revealed cursor in open world).
  bool AllowsOpenWorldCrosshairTrigger() const noexcept {
    const bool unmodifiedPrimaryMouse =
        (triggerVk == kVkLButton || triggerVk == kVkRButton) && modifiers == 0u;
    return !unmodifiedPrimaryMouse;
  }

  // Only UI Preview (Character Overview) is permitted to intercept/swallow game window
  // mouse/keyboard messages (so dragging a UI model handle does not spin the preview).
  // Open world and story scenes MUST NEVER swallow game inputs.
  bool AllowsGameInputCapture(bool inUi, bool inStory) const noexcept {
    return inUi && !inStory && capture != CaptureMode::None;
  }

  bool AllowsScene(bool inUi, bool inStory) const noexcept {
    if (inStory) return (allowScenes & kSceneStory) != 0u;
    if (inUi) return (allowScenes & kSceneUi) != 0u;
    return (allowScenes & kSceneWorld) != 0u;
  }

  bool MatchesModifiers(uint32_t curMods, bool cursorVisible, bool allowAltCursorReveal = true) const noexcept {
    const uint32_t selfMod = SelfModifierForVk(triggerVk);
    const uint32_t req = modifiers & ~selfMod;
    const uint32_t actual = curMods & ~selfMod;
    if ((actual & req) != req) return false;
    if (modifierMatch == ModifierMatch::Loose) return true;
    if (modifierMatch == ModifierMatch::Exact) return actual == req;
    // ModifierMatch::Auto: strictly reject extraneous Ctrl/Shift/Win, while tolerating
    // extra Alt when Endfield's Alt-to-reveal-cursor mode is active.
    uint32_t allowedExtra = 0u;
    if (cursorVisible && allowAltCursorReveal && !(req & kModAlt)) {
      allowedExtra |= kModAlt;
    }
    return (actual & ~(req | allowedExtra)) == 0u;
  }

  bool MatchesCharacter(const std::string& character) const noexcept {
    if (characters.empty()) return true;
    if (character.empty()) return false;
    const auto norm = EiemStringUtil::LowerAscii(character);
    const auto shortName = EiemStringUtil::ShortCharacterCode(norm);
    for (const auto& pat : characters) {
      if (pat == norm || pat == shortName || EiemStringUtil::ShortCharacterCode(pat) == shortName) return true;
    }
    return false;
  }
};

struct InteractEventBinding {
  std::string handleId;  // Full section ID "Interact..."
  std::string handleName;
  std::string action;
  InteractEventKind kind = InteractEventKind::Press;
};

struct SpringDef {
  std::string id;
  std::string variable;
  std::string label;
  std::string description;
  std::shared_ptr<EiemExpression> input;
  std::vector<std::string> inputs;
  float stiffness = 120.f;
  float damping = 14.f;
  double initial = 0.0;
  double minimum = -1e9;
  double maximum = 1e9;
  bool exposed = false;
  bool usesPointer = false;
};

struct InteractState {
  bool hovered = false;
  bool dragging = false;
  Vec3 value{0.f, 0.f, 0.f};      // Spring-smoothed offset in dragSpace
  Vec3 raw{0.f, 0.f, 0.f};        // Raw instantaneous offset in dragSpace
  Vec3 vel{0.f, 0.f, 0.f};        // Spring velocity in dragSpace
  Vec3 worldAnchor{0.f, 0.f, 0.f};
  Vec3 worldOffset{0.f, 0.f, 0.f};  // Spring-smoothed 3D offset in world space
  Vec3 worldVel{0.f, 0.f, 0.f};
  Vec3 worldRawOffset{0.f, 0.f, 0.f};
  float distance = 0.f;
  float ratio = 0.f;
  float speed = 0.f;
  float stroke = 0.f;
  float hitT = 0.5f;
  float activeScale = 1.f;
  void* activeRoot = nullptr;  // Opaque Unity root GameObject ptr (null when idle)
  void* activeBoneA = nullptr; // Opaque Unity Transform ptr of grabbed boneA

  void Reset() noexcept {
    hovered = false;
    dragging = false;
    value = {0.f, 0.f, 0.f};
    raw = {0.f, 0.f, 0.f};
    vel = {0.f, 0.f, 0.f};
    worldOffset = {0.f, 0.f, 0.f};
    worldVel = {0.f, 0.f, 0.f};
    worldRawOffset = {0.f, 0.f, 0.f};
    distance = 0.f;
    ratio = 0.f;
    speed = 0.f;
    stroke = 0.f;
    hitT = 0.5f;
    activeScale = 1.f;
    activeRoot = nullptr;
    activeBoneA = nullptr;
  }

  bool IsSettled() const noexcept {
    return !hovered && !dragging &&
           LengthSq(value) <= 1e-10f && LengthSq(vel) <= 1e-10f &&
           LengthSq(worldOffset) <= 1e-10f && LengthSq(worldVel) <= 1e-10f &&
           stroke <= 1e-5f;
  }
};

inline double ReadInteractField(const InteractState& s, InteractField f) noexcept {
  switch (f) {
    case InteractField::Hovered: return s.hovered ? 1.0 : 0.0;
    case InteractField::Dragging: return s.dragging ? 1.0 : 0.0;
    case InteractField::X: return s.value[0];
    case InteractField::Y: return s.value[1];
    case InteractField::Z: return s.value[2];
    case InteractField::RawX: return s.raw[0];
    case InteractField::RawY: return s.raw[1];
    case InteractField::RawZ: return s.raw[2];
    case InteractField::VelX: return s.vel[0];
    case InteractField::VelY: return s.vel[1];
    case InteractField::VelZ: return s.vel[2];
    case InteractField::Distance: return s.distance;
    case InteractField::Ratio: return s.ratio;
    case InteractField::Speed: return s.speed;
    case InteractField::Stroke: return s.stroke;
    case InteractField::HitT: return s.hitT;
    case InteractField::WorldX: return double(s.worldAnchor[0]) + double(s.worldOffset[0]);
    case InteractField::WorldY: return double(s.worldAnchor[1]) + double(s.worldOffset[1]);
    case InteractField::WorldZ: return double(s.worldAnchor[2]) + double(s.worldOffset[2]);
    default: return 0.0;
  }
}

// Runtime attractor injected into EiemChainPose::SolveStrand for `chain.interact=...`.
struct ChainAttractor {
  Vec3 anchorPos{0.f, 0.f, 0.f};
  Vec3 worldOffset{0.f, 0.f, 0.f};
  float radius = 0.25f;
  float strength = 1.f;
  bool active = false;
};

// ---- Pure C++ Analytical Ray-Sphere & Ray-Tapered-Capsule Intersection ----

inline bool RaySphereIntersect(const Vec3& rayOrigin, const Vec3& rayDirUnit,
                               const Vec3& center, float radius,
                               float& outT, Vec3& outHit) noexcept {
  if (!(radius > 1e-5f)) return false;
  const Vec3 oc = Sub(rayOrigin, center);
  const float b = Dot(oc, rayDirUnit);
  const float c = Dot(oc, oc) - radius * radius;
  const float disc = b * b - c;
  if (disc < 0.f) return false;
  const float sqrtD = std::sqrt(disc);
  float t = -b - sqrtD;
  if (t < 0.01f) t = -b + sqrtD;
  if (t < 0.01f || !std::isfinite(t)) return false;
  outT = t;
  outHit = Add(rayOrigin, Scale(rayDirUnit, t));
  return true;
}

// Analytical closest-approach ray vs tapered capsule (exact for spheres when a==b).
// Returns nearest valid positive ray hit t, segment param s in [0,1], and 3D hit point.
inline bool RayCapsuleIntersect(const Vec3& rayOrigin, const Vec3& rayDirUnit,
                                const Vec3& a, const Vec3& b, float rA, float rB,
                                float& outT, float& outSegT, Vec3& outHit) noexcept {
  const Vec3 ab = Sub(b, a);
  const float abLenSq = LengthSq(ab);
  if (abLenSq < 1e-8f) {
    outSegT = 0.5f;
    return RaySphereIntersect(rayOrigin, rayDirUnit, a, (std::max)(rA, rB), outT, outHit);
  }
  // Closest point between infinite ray R(t)=O+tD and segment S(s)=A+s*AB.
  const Vec3 w0 = Sub(rayOrigin, a);
  const float bDot = Dot(rayDirUnit, ab);
  const float dDot = Dot(rayDirUnit, w0);
  const float eDot = Dot(ab, w0);
  const float denom = abLenSq - bDot * bDot;
  float tRay = 0.f;
  float sSeg = 0.f;
  if (denom > 1e-7f) {
    sSeg = std::clamp((eDot - bDot * dDot) / denom, 0.f, 1.f);
  } else {
    // Ray nearly parallel to segment: pick closer endpoint along ray.
    const float tA = -dDot;
    const float tB = Dot(Sub(b, rayOrigin), rayDirUnit);
    sSeg = (tB < tA && tB > 0.01f) ? 1.f : 0.f;
  }
  const Vec3 segPt = Add(a, Scale(ab, sSeg));
  tRay = (std::max)(0.01f, Dot(Sub(segPt, rayOrigin), rayDirUnit));
  const Vec3 rayPt = Add(rayOrigin, Scale(rayDirUnit, tRay));
  const float rAtS = rA + (rB - rA) * sSeg;
  const float distSq = LengthSq(Sub(rayPt, segPt));
  if (distSq > rAtS * rAtS) {
    // Refine once at endpoints in case tapered radius is much larger at an endpoint.
    float t0 = 0.f, t1 = 0.f;
    Vec3 h0{}, h1{};
    const bool hitA = RaySphereIntersect(rayOrigin, rayDirUnit, a, rA, t0, h0);
    const bool hitB = RaySphereIntersect(rayOrigin, rayDirUnit, b, rB, t1, h1);
    if (!hitA && !hitB) return false;
    if (hitA && (!hitB || t0 <= t1)) {
      outT = t0;
      outSegT = 0.f;
      outHit = h0;
      return true;
    }
    outT = t1;
    outSegT = 1.f;
    outHit = h1;
    return true;
  }
  // Compute entry distance along ray into sphere centered at segPt with radius rAtS.
  const float back = std::sqrt((std::max)(0.f, rAtS * rAtS - distSq));
  const float tHit = (std::max)(0.01f, tRay - back);
  outT = tHit;
  outSegT = sSeg;
  outHit = Add(rayOrigin, Scale(rayDirUnit, tHit));
  return true;
}

inline bool IntersectRayPlane(const Vec3& rayOrigin, const Vec3& rayDirUnit,
                              const Vec3& planePoint, const Vec3& planeNormalUnit,
                              Vec3& outHit) noexcept {
  const float denom = Dot(rayDirUnit, planeNormalUnit);
  if (std::fabs(denom) < 1e-4f) return false;
  const float t = Dot(Sub(planePoint, rayOrigin), planeNormalUnit) / denom;
  if (!std::isfinite(t) || t < 0.01f || t > 200.f) return false;
  outHit = Add(rayOrigin, Scale(rayDirUnit, t));
  return true;
}

// ---- Pure C++ Unconditionally Stable Sub-Stepped 2nd-Order Spring-Damper ----

inline void StepSpring1D(double& value, double& velocity, double target,
                         float stiffness, float damping, double dt,
                         double minVal, double maxVal) noexcept {
  if (!std::isfinite(dt) || dt <= 0.0) return;
  if (!std::isfinite(target)) target = std::isfinite(value) ? value : 0.0;
  dt = (std::min)(dt, 0.1);
  target = std::clamp(target, minVal, maxVal);
  if (!std::isfinite(value)) value = target;
  if (!std::isfinite(velocity)) velocity = 0.0;
  if (!(stiffness > 0.f)) {
    value = target;
    velocity = 0.0;
    return;
  }
  const int steps = std::clamp(int(std::ceil(dt / 0.004)), 1, 25);
  const double h = dt / double(steps);
  const double k = double(stiffness);
  const double c = double((std::max)(0.f, damping));
  const double denom = 1.0 + c * h + k * h * h;
  for (int i = 0; i < steps; ++i) {
    velocity = (velocity + k * (target - value) * h) / denom;
    value += velocity * h;
    if (value < minVal) {
      value = minVal;
      if (velocity < 0.0) velocity = 0.0;
    } else if (value > maxVal) {
      value = maxVal;
      if (velocity > 0.0) velocity = 0.0;
    }
  }
  if (!std::isfinite(value) || !std::isfinite(velocity)) {
    value = target;
    velocity = 0.0;
  } else if (std::fabs(value - target) < 1e-6 && std::fabs(velocity) < 1e-6) {
    value = target;
    velocity = 0.0;
  }
}

inline void StepSpring3D(Vec3& pos, Vec3& vel, const Vec3& target,
                         float stiffness, float damping, double dt,
                         float maxDist) noexcept {
  if (!std::isfinite(dt) || dt <= 0.0) return;
  dt = (std::min)(dt, 0.1);
  if (!(stiffness > 0.f)) {
    pos = target;
    vel = {0.f, 0.f, 0.f};
  } else {
    const int steps = std::clamp(int(std::ceil(dt / 0.004)), 1, 25);
    const float h = float(dt / double(steps));
    const float k = stiffness;
    const float c = (std::max)(0.f, damping);
    const float denom = 1.f + c * h + k * h * h;
    for (int i = 0; i < steps; ++i) {
      for (int a = 0; a < 3; ++a) {
        vel[a] = (vel[a] + k * (target[a] - pos[a]) * h) / denom;
        pos[a] += vel[a] * h;
      }
    }
  }
  for (int a = 0; a < 3; ++a) {
    if (!std::isfinite(pos[a]) || !std::isfinite(vel[a])) {
      pos[a] = std::isfinite(target[a]) ? target[a] : 0.f;
      vel[a] = 0.f;
    }
  }
  if (maxDist > 0.f) {
    const float lenSq = LengthSq(pos);
    if (lenSq > maxDist * maxDist) {
      const float inv = maxDist / std::sqrt(lenSq);
      for (int a = 0; a < 3; ++a) pos[a] *= inv;
      // Remove outward radial velocity when clamped against sphere limit.
      const float radialVel = Dot(vel, pos) / maxDist;
      if (radialVel > 0.f) {
        const Vec3 dir = Scale(pos, 1.f / maxDist);
        vel = Sub(vel, Scale(dir, radialVel));
      }
    }
  }
  if (LengthSq(Sub(pos, target)) < 1e-10f && LengthSq(vel) < 1e-10f) {
    pos = target;
    vel = {0.f, 0.f, 0.f};
  }
}

// Pure C++ cursor/crosshair classification for [Interact*] and mouse.*.
// Distinguishes true Unity CursorLockMode.Locked crosshair mode from unlocked
// custom software cursors (where Win32 CURSOR_SHOWING may be false while the
// pointer moves freely over the game viewport).
struct PointerCursorClassification {
  bool cursorLocked = false;
  bool cursorVisible = false;
  bool overViewport = false;
  bool crosshairActive = false;
  bool useCenterRay = false;
};

inline PointerCursorClassification ClassifyPointerCursor(
    bool win32CursorVisible,
    int unityLockState,       // -1=unavailable, 0=None, 1=Locked, 2=Confined
    int unityCursorVisible,   // -1=unavailable, 0=false, 1=true
    bool gotCursor,
    bool cursorInClientRect,
    bool windowHitGame,
    bool panelForegroundOrCaptured,
    bool inUiPreview,
    double clientX,
    double clientY,
    double dx,
    double dy,
    int cw,
    int ch,
    bool prevSoftwareCursor = false) noexcept {
  PointerCursorClassification out{};
  if (cw <= 0 || ch <= 0) return out;
  out.cursorLocked = (unityLockState >= 0) ? (unityLockState == 1) : !win32CursorVisible;
  if (out.cursorLocked) {
    out.cursorVisible = false;
    out.crosshairActive = !panelForegroundOrCaptured;
    out.overViewport = out.crosshairActive;
    out.useCenterRay = true;
    return out;
  }
  const bool pointerOffCenter =
      cursorInClientRect &&
      (std::abs(clientX - double(cw) * 0.5) > 4.0 ||
       std::abs(clientY - double(ch) * 0.5) > 4.0);
  const bool pointerMoved = std::abs(dx) > 0.5 || std::abs(dy) > 0.5;
  const bool softwareCursor =
      !win32CursorVisible &&
      (unityCursorVisible == 1 || pointerOffCenter || pointerMoved || inUiPreview ||
       (prevSoftwareCursor && cursorInClientRect));
  out.cursorVisible = win32CursorVisible || softwareCursor;
  out.overViewport = windowHitGame;
  out.crosshairActive = !out.cursorVisible && windowHitGame;
  out.useCenterRay = !gotCursor;
  return out;
}

// Exact near-plane-clipped 3D AABB vs 2D screen viewport intersection test.
// `projectWorldToScreen(worldPos, outScreen)` follows Unity Camera.WorldToScreenPoint:
// outScreen = {screenX in [0, viewportW], screenY in [0, viewportH], linear depthZ}.
template <class ProjectFn>
inline bool IsWorldAabbOnScreen(const Vec3& aabbMin, const Vec3& aabbMax,
                                int viewportW, int viewportH,
                                float maxViewDist,
                                const Vec3* camPos,
                                ProjectFn&& projectWorldToScreen) noexcept {
  if (viewportW <= 0 || viewportH <= 0) return false;
  for (int i = 0; i < 3; ++i) {
    if (!std::isfinite(aabbMin[i]) || !std::isfinite(aabbMax[i]) || aabbMin[i] > aabbMax[i]) {
      return false;
    }
  }
  constexpr float kNearZ = 0.05f;
  constexpr float kCamPad = 0.20f;
  if (camPos &&
      (*camPos)[0] >= aabbMin[0] - kCamPad && (*camPos)[0] <= aabbMax[0] + kCamPad &&
      (*camPos)[1] >= aabbMin[1] - kCamPad && (*camPos)[1] <= aabbMax[1] + kCamPad &&
      (*camPos)[2] >= aabbMin[2] - kCamPad && (*camPos)[2] <= aabbMax[2] + kCamPad) {
    return true;
  }

  Vec3 corners[8]{};
  Vec3 projected[8]{};
  bool ok[8]{};
  bool anyInFront = false;
  float minPosZ = (std::numeric_limits<float>::max)();
  float minX = (std::numeric_limits<float>::max)();
  float maxX = -(std::numeric_limits<float>::max)();
  float minY = (std::numeric_limits<float>::max)();
  float maxY = -(std::numeric_limits<float>::max)();

  auto accumPoint = [&](const Vec3& sp) noexcept {
    if (sp[2] < minPosZ) minPosZ = sp[2];
    if (sp[0] < minX) minX = sp[0];
    if (sp[0] > maxX) maxX = sp[0];
    if (sp[1] < minY) minY = sp[1];
    if (sp[1] > maxY) maxY = sp[1];
    anyInFront = true;
  };

  for (int i = 0; i < 8; ++i) {
    corners[i] = {
        (i & 1) ? aabbMax[0] : aabbMin[0],
        (i & 2) ? aabbMax[1] : aabbMin[1],
        (i & 4) ? aabbMax[2] : aabbMin[2],
    };
    ok[i] = projectWorldToScreen(corners[i], projected[i]);
    if (ok[i] && projected[i][2] > kNearZ) {
      accumPoint(projected[i]);
    }
  }

  static constexpr int kEdges[12][2] = {
      {0, 1}, {2, 3}, {4, 5}, {6, 7},
      {0, 2}, {1, 3}, {4, 6}, {5, 7},
      {0, 4}, {1, 5}, {2, 6}, {3, 7},
  };
  for (const auto& e : kEdges) {
    const int a = e[0];
    const int b = e[1];
    if (!ok[a] || !ok[b]) continue;
    const float za = projected[a][2];
    const float zb = projected[b][2];
    if ((za <= kNearZ && zb > kNearZ) || (zb <= kNearZ && za > kNearZ)) {
      const float dz = zb - za;
      if (std::fabs(dz) < 1e-6f) continue;
      const float t = std::clamp((kNearZ + 0.01f - za) / dz, 0.f, 1.f);
      const Vec3 clippedWorld = Add(corners[a], Scale(Sub(corners[b], corners[a]), t));
      Vec3 clippedSp{};
      if (projectWorldToScreen(clippedWorld, clippedSp) && clippedSp[2] > kNearZ * 0.5f) {
        accumPoint(clippedSp);
      }
    }
  }

  if (!anyInFront) return false;
  if (maxViewDist > 0.f && minPosZ > maxViewDist) return false;
  return maxX >= 0.f && minX <= float(viewportW) && maxY >= 0.f && minY <= float(viewportH);
}

}  // namespace EiemPointerInteract
