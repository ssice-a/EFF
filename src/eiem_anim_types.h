#pragma once
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

// Pure C++17 typed animation/stage keys, runtime session descriptors,
// and typed IPC command payloads (zero IL2CPP dependencies).
namespace EiemAnim {

struct AnimSessionId {
  uint64_t value = 0;  // 0 = invalid/none; >= 1 monotonically assigned
  explicit operator bool() const noexcept { return value != 0; }
  bool operator==(const AnimSessionId& o) const noexcept { return value == o.value; }
  bool operator!=(const AnimSessionId& o) const noexcept { return value != o.value; }
  bool operator<(const AnimSessionId& o) const noexcept { return value < o.value; }
  std::string ToWireString() const { return value ? ("s" + std::to_string(value)) : std::string{}; }
};

struct StageKey {
  std::string package;
  std::string stageId;
  bool Empty() const noexcept { return package.empty() || stageId.empty(); }
  bool operator==(const StageKey& o) const noexcept { return package == o.package && stageId == o.stageId; }
  bool operator!=(const StageKey& o) const noexcept { return !(*this == o); }
  bool operator<(const StageKey& o) const noexcept {
    return std::tie(package, stageId) < std::tie(o.package, o.stageId);
  }
  std::string ToWireString() const { return package + ":" + stageId; }
};

struct BaseSlotKey {
  std::string package;
  std::string slotId;
  bool operator==(const BaseSlotKey& o) const noexcept { return package == o.package && slotId == o.slotId; }
  bool operator!=(const BaseSlotKey& o) const noexcept { return !(*this == o); }
  bool operator<(const BaseSlotKey& o) const noexcept {
    return std::tie(package, slotId) < std::tie(o.package, o.slotId);
  }
};

struct StageDraftSlotKey {
  std::string package;
  std::string stageId;
  std::string slotId;
  bool operator==(const StageDraftSlotKey& o) const noexcept {
    return std::tie(package, stageId, slotId) == std::tie(o.package, o.stageId, o.slotId);
  }
  bool operator!=(const StageDraftSlotKey& o) const noexcept { return !(*this == o); }
  bool operator<(const StageDraftSlotKey& o) const noexcept {
    return std::tie(package, stageId, slotId) < std::tie(o.package, o.stageId, o.slotId);
  }
  std::string ToWireString() const { return stageId + "." + slotId; }
};

struct StageGroupId {
  AnimSessionId session{};
  std::string package;
  std::string stageId;
  bool operator==(const StageGroupId& o) const noexcept { return session == o.session; }
  bool operator!=(const StageGroupId& o) const noexcept { return session != o.session; }
  bool operator<(const StageGroupId& o) const noexcept { return session < o.session; }
  std::string ToWireString() const { return stageId + "#" + std::to_string(session.value); }
};

struct StageSlotKey {
  AnimSessionId session{};
  std::string slotId;
  bool operator==(const StageSlotKey& o) const noexcept {
    return session == o.session && slotId == o.slotId;
  }
  bool operator!=(const StageSlotKey& o) const noexcept { return !(*this == o); }
  bool operator<(const StageSlotKey& o) const noexcept {
    return std::tie(session, slotId) < std::tie(o.session, o.slotId);
  }
  std::string ToWireString() const { return session.ToWireString() + "@" + slotId; }
};

enum class SessionKind : uint8_t {
  StandaloneClip = 0,
  SharedTimeline = 1,
  StageGroup = 2,
};

enum class StageMode : uint8_t {
  Replace = 0,
  Free = 1,
};

enum class StageTransformOp : uint8_t {
  SetDx = 0,
  SetDy = 1,
  SetDz = 2,
  SetYaw = 3,
  NudgeForward = 4,
  NudgeRight = 5,
  SnapGround = 6,
  SnapFront = 7,
  Reset = 8,
};

struct StageActorChoice {
  std::string id, label;
  bool operator==(const StageActorChoice& other) const noexcept {
    return id == other.id && label == other.label;
  }
  bool operator!=(const StageActorChoice& other) const noexcept { return !(*this == other); }
};

struct StageGroupTransform {
  float dx = 0.f, dy = 0.f, dz = 0.f;
  float yawDeg = 0.f;
  bool IsZero() const noexcept {
    return std::fabs(dx) < 1e-4f && std::fabs(dy) < 1e-4f &&
           std::fabs(dz) < 1e-4f && std::fabs(yawDeg) < 1e-3f;
  }
  bool operator==(const StageGroupTransform& o) const noexcept {
    return dx == o.dx && dy == o.dy && dz == o.dz && yawDeg == o.yawDeg;
  }
  bool operator!=(const StageGroupTransform& o) const noexcept { return !(*this == o); }
};

struct AnimClock {
  double time = 0.0;
  double duration = 0.0;
  double speed = 1.0;
  bool hasCustomSpeed = false;
  bool paused = false;
  bool loop = true;
  bool audioSynced = false;
  bool seekPending = false;
  uint64_t resetGeneration = 1;
};

struct StageSlotRuntimeState {
  std::string source;
  std::string rigProfile;
  bool visible = true;
  bool hasVisibilityOverride = false;
};

struct StageSessionState {
  std::string stageId;
  uint32_t displayIndex = 1;
  StageMode mode = StageMode::Replace;
  bool followMainActor = true;
  bool pendingPlacement = false;
  bool waitingForLead = false;
  StageGroupTransform transform{};
  std::map<std::string, StageSlotRuntimeState> slots;  // key = base slotId
  uint64_t visibilityRev = 0;
};

struct AnimSession {
  AnimSessionId id{};
  SessionKind kind = SessionKind::StageGroup;
  std::string package;
  std::string timelineId;
  std::string clipId;
  std::optional<AnimSessionId> syncMaster;
  AnimClock clock{};
  bool audioEnabled = true;
  double audioVolume = 1.0;
  uint64_t activationOrder = 0;
  uint64_t controlsRev = ~uint64_t(0);
  std::optional<StageSessionState> stage;
};

struct StagePackagePrefs {
  bool cameraEnabled = true;
  bool hasCameraOverride = false;
  bool followMainActor = true;
  StageMode nextGroupMode = StageMode::Replace;
  bool hasModeOverride = false;
  bool modeFromUser = false;
  bool audioEnabled = true;
  double audioVolume = 1.0;
  std::string selectedTimeline;
};

struct StageGlobalSettings {
  bool defaultCameraEnabled = true;
  float cameraDistanceScale = 1.f; // 0.5..2.0 polar orbit framing distance multiplier
  float cameraHeightOffset = 0.f;  // -0.5..+0.5 vertical target elevation offset (meters)
  StageMode defaultStageMode = StageMode::Replace;
  int audioMixMode = 1;           // 0=mix all, 1=3D distance attenuation, 2=solo latest
  double audioMaxDist = 20.0;     // meters for 3D falloff
  bool audioUiOverride = false;
  bool standInClothEnabled = true;
  std::optional<AnimSessionId> gizmoTarget;
  std::optional<AnimSessionId> cameraSessionOverride;
};

struct StageDraftSlot {
  std::string source;
  std::optional<bool> visible;
  bool Empty() const noexcept { return source.empty() && !visible.has_value(); }
  bool operator==(const StageDraftSlot& o) const noexcept {
    return source == o.source && visible == o.visible;
  }
};

struct StageDraftState {
  std::map<StageDraftSlotKey, StageDraftSlot> slots;
  std::map<StageKey, StageGroupTransform> defaultTransforms;
};

struct StageSlotChoiceCache {
  std::shared_ptr<const std::vector<StageActorChoice>> squadChoices;
  std::shared_ptr<const std::vector<StageActorChoice>> gameChoices;
  std::map<BaseSlotKey, std::vector<StageActorChoice>> perSlotOverrides;
};

// Lightweight clock snapshot published at high frequency (without copying full Snapshot).
struct SessionClockSnapshot {
  std::string timelineId;
  double seconds = 0.0;
  double duration = 0.0;
  double speed = 1.0;
  bool paused = false;
};

// ── Typed Stage/Session IPC Command Payloads ──
struct CmdStageSlotAssign     { StageSlotKey slot; std::string source; };
struct CmdStageSlotVisible    { StageSlotKey slot; bool visible = true; };
struct CmdStageDraftAssign    { StageDraftSlotKey slot; std::string source; };
struct CmdStageDraftVisible   { StageDraftSlotKey slot; bool visible = true; };
struct CmdStageDraftAutoFill  { StageKey stage; bool forceRefill = false; };
struct CmdStageSessionAutoFill{ AnimSessionId session; };
struct CmdStageSessionCreate  { StageKey stage; std::string timelineId; bool syncToActive = false; };
struct CmdStageSessionRemove  { AnimSessionId session; };
struct CmdStageSessionSwitch  { AnimSessionId session; StageKey targetStage; std::string targetTimelineId; };
struct CmdStageTimelineSelect { AnimSessionId session; std::string timelineId; /* empty = sync to active master */ };
struct CmdStageSessionSeek    { AnimSessionId session; double timeSec = 0.0; };
struct CmdStageSessionSpeed   { AnimSessionId session; double speed = 1.0; };
struct CmdStageSessionToggle  { AnimSessionId session; bool flag = false; };
struct CmdStageSessionVolume  { AnimSessionId session; double volume = 1.0; };
struct CmdStageTransform      { AnimSessionId session; StageTransformOp op = StageTransformOp::Reset; double value = 0.0; };
struct CmdStageModeSet        { StageMode mode = StageMode::Replace; };
struct CmdCameraSessionLock   { std::optional<AnimSessionId> session; };

using CommandPayload = std::variant<
    std::monostate,
    CmdStageSlotAssign, CmdStageSlotVisible,
    CmdStageDraftAssign, CmdStageDraftVisible,
    CmdStageDraftAutoFill, CmdStageSessionAutoFill,
    CmdStageSessionCreate, CmdStageSessionRemove, CmdStageSessionSwitch,
    CmdStageTimelineSelect, CmdStageSessionSeek, CmdStageSessionSpeed,
    CmdStageSessionToggle, CmdStageSessionVolume,
    CmdStageTransform, CmdStageModeSet, CmdCameraSessionLock>;

}  // namespace EiemAnim
