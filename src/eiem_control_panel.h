#pragma once
#include "eiem_anim_types.h"
#include "eiem_force_lod.h"
#include "eiem_game_ui.h"
#include "eiem_gpu_probe.h"
#include "eiem_resource_directory.h"
#include "eiem_character_mods.h"
#include "eiem_shape_animation_player.h"
#include "eiem_perf_types.h"
#include <atomic>
#include <deque>
#include <mutex>
#include <optional>

// The panel never reads live control maps or calls Unity. Its commands are
// consumed once per Unity frame against both graph and selection revisions.
namespace EiemControlPanel {
inline std::string ModLabel(const EiemDirectory::Package& p){
 auto folder=p.root.filename().u8string();const auto& author=EiemDirectory::DeclaredId(p);
 return folder.empty()?author:folder==author?folder:folder+"  ("+author+")";
}
inline bool HasKeys(const EiemDirectory::Package& p){
  return p.customGui.key.vk||(p.program&&!p.program->events.empty())||!p.bindings.empty()||
    std::any_of(p.shapeAnimations.begin(),p.shapeAnimations.end(),[](const auto& row){return row.second.key.vk!=0;});
}
inline std::set<std::string> ShapesWithoutKeys(const EiemDirectory::Package& p){
  std::set<std::string> shapes;
  for(const auto& [id,part]:p.parts){
    for(const auto& shape:part.shapes)shapes.insert(shape.second);
    for(const auto& shape:part.sourceShapes)shapes.insert(shape.second);
  }
  if(p.program)for(const auto& binding:p.program->bindings)if(binding.target=="shape.weight"){
    shapes.insert(binding.variable);
    shapes.merge(binding.value.Dependencies());
  }
  if(shapes.empty())return shapes;
  for(const auto& binding:p.bindings)if(binding.key.vk)shapes.erase(binding.variable);
  if(!p.program)return shapes;

  using Instruction=EiemControlProgram::Instruction;
  std::vector<std::string> pending;
  std::set<std::string> seen;
  for(const auto& event:p.program->events)if(event.key.vk)pending.push_back(event.action);
  while(!pending.empty()&&!shapes.empty()){
    auto name=std::move(pending.back());
    pending.pop_back();
    if(!seen.insert(name).second)continue;
    auto action=p.program->actions.find(name);
    if(action==p.program->actions.end())continue;
    for(const auto& instruction:action->second.code){
      if(instruction.op==Instruction::Assign)shapes.erase(instruction.target);
      if(instruction.op==Instruction::Call)pending.push_back(instruction.target);
    }
  }
  return shapes;
}
using StageActorChoice = EiemAnim::StageActorChoice;
using StageGroupTransform = EiemAnim::StageGroupTransform;
struct Snapshot {
  struct Timeline {std::string id;double seconds=0,duration=0;bool paused=false;std::string speedVariable;double speed=1.0;};
  struct Playback {
    EiemVariables effective;
    std::string error;
    std::map<std::string,EiemShapeAnimation::Playback> clips;
    std::optional<Timeline> selectedTimeline;
    std::map<std::string,Timeline> timelines;
  };
  using StageSessionClocks = std::map<EiemAnim::AnimSessionId, EiemAnim::SessionClockSnapshot>;
  uint64_t revision=0, scope=0;
  std::string character;
  std::map<std::string,bool> keySwitchEnabled;
  std::map<std::string,bool> customGuiEnabled;
  // Unified typed Stage/Session state (replaces 25 scattered string-keyed stage maps).
  EiemAnim::StageGlobalSettings stageGlobal{};
  std::map<std::string, EiemAnim::StagePackagePrefs> stagePrefs;
  EiemAnim::StageDraftState stageDraft{};
  EiemAnim::StageSlotChoiceCache stageChoices{};
  std::map<EiemAnim::AnimSessionId, EiemAnim::AnimSession> stageSessions;
  std::shared_ptr<const std::vector<EiemDirectory::Package>> graph;
  std::shared_ptr<const EiemCharacterMods::Groups> characters;
  std::set<std::pair<std::string,std::string>> boundAnimations;
  std::map<std::string,EiemVariables> values;
  std::map<std::string,Playback> playback;
  std::map<std::string,std::string> animationSelection;
  std::map<std::string,std::string> activeProfiles;
  std::set<std::string> liveCharacters; // active character codes currently rendered in world/squad/UI
  std::shared_ptr<const std::map<std::string,std::string>> displayNames; // shared zero-copy localized names
};
struct PlaybackUpdate {
  std::shared_ptr<const Snapshot> base;
  std::map<std::string,std::shared_ptr<const Snapshot::Playback>> rows;
  std::shared_ptr<const Snapshot::StageSessionClocks> stageSessionClocks;
};
inline const Snapshot::Playback& PlaybackFor(const Snapshot& base,const PlaybackUpdate* update,const std::string& id) {
  if(update&&update->base.get()==&base)
    if(auto row=update->rows.find(id);row!=update->rows.end())return *row->second;
  return base.playback.at(id);
}
enum class Action {
  BrowseCharacter, Appearance, AppearanceAllCharacters, Keyboard, Invoke, Hold, Value,
  AnimationSelect, AnimationPlay, AnimationPause, AnimationStop, AnimationSpeed, AnimationReset, AnimationSeek,
  InvokeAction, GuiEnabled, GuiRequests, ExternalInvoke, ExternalValue,
  // Typed Stage & Session actions (unified: zero Group-0 vs #gN split)
  StageSlotAssign, StageSlotVisible,
  StageDraftSlotAssign, StageDraftSlotVisible, StageDraftAutoFill,
  StageSessionAutoFill, StageSessionCreate, StageSessionRemove,
  StageSessionSwitchAction, StageSessionTimelineSelect,
  StageSessionPauseToggle, StageSessionSeek, StageSessionSpeed,
  StageSessionAudioToggle, StageSessionAudioVolume, StageSessionTransformSet,
  StageFreeMoveToggle, StagePlacementConfirm,
  CameraToggle, CameraSessionLock, CameraDistanceScale, CameraHeightOffset, StageFollowToggle, StageModeSet,
  AudioToggle, AudioVolume, AudioMixMode, AudioMaxDist, StageStandInClothToggle,
  // Performance & Stutter Attribution + Quick Global Actions
  PerfAbStart, PerfStartLodTest, PerfAbCancel, PerfCaptureBaseline, PerfClearBaseline,
  PerfClearHitches, PerfExportReport, PerfResetCounters,
  TriggerReload, TriggerToggleMods
};
enum class AppearanceStatus { Ready, Pending, Failed };
struct Command {
  uint64_t revision=0, scope=0;
  Action action=Action::BrowseCharacter;
  std::string package, name;
  double value=0;
  EiemCustomGui::Requests requests;
  bool isInit=false;
  EiemAnim::CommandPayload payload{};
};
struct Shortcut {
  EiemKeyChord chord{};
  bool held=false, initialized=false;
  bool Press(EiemKeyChord next,bool physical,bool focused) noexcept {
    bool edge=initialized && next==chord && physical && EiemInputCode::Press(next.vk,held) && focused;
    chord=next;held=physical;initialized=true;return edge;
  }
};
class Store {
  static constexpr size_t maxCommands=128;
  static constexpr size_t maxOpenGuis=8;
  static constexpr size_t maxBatchesPerGui=12;
  static constexpr size_t maxGuiBatches=maxOpenGuis*maxBatchesPerGui;
  std::shared_ptr<const Snapshot> snapshot;
  std::shared_ptr<const PlaybackUpdate> playback;
  std::shared_ptr<const EiemCharacterMods::Choices> appearance;
  std::shared_ptr<const EiemPerf::PerfSnapshot> perfSnapshot;
  std::mutex mutex;
  std::atomic_bool hasCommands{false};
  std::deque<Command> commands;
  std::map<std::string,uint64_t> customOpen;
  std::atomic_bool anyCustomOpen{false};
  std::atomic<uint64_t> fullVersion{1};
  std::atomic<uint64_t> playbackVersion{0};
  std::atomic<uint64_t> perfVersion{0};
  std::atomic<ULONGLONG> lastPlaybackWakeTick{0};
  uint64_t nextOpen=0;
  HANDLE wakeEvent=nullptr;
public:
  Store() noexcept : wakeEvent(CreateEventW(nullptr,FALSE,FALSE,nullptr)) {}
  ~Store() noexcept { if(wakeEvent){CloseHandle(wakeEvent);wakeEvent=nullptr;} }
  Store(const Store&)=delete;
  Store& operator=(const Store&)=delete;
  HANDLE WakeHandle() const noexcept { return wakeEvent; }
  void WakeUi() const noexcept { if(wakeEvent)SetEvent(wakeEvent); }
  std::atomic_bool open{false}, stopping{false}, failed{false};
  std::atomic_bool editingText{false};
  std::atomic_bool modsHidden{false};
  std::atomic_bool videoCgActive{false};
  EiemGameUi::Channel gameUi;
  EiemGpuProbe::Channel gpuProbe;
  void PanelDataUpdated() noexcept {
    fullVersion.fetch_add(1,std::memory_order_release);
    WakeUi();
  }
  EiemForceLod::Channel forceLod;
  void ForceLodUpdated() noexcept { PanelDataUpdated(); }
  std::atomic_bool miniHudEnabled{false};
  // 0 = Off (zero idle cost), 1 = Mini HUD (frame/buckets/VRAM), 2 = Detailed (Perf tab + Mod ledger)
  std::atomic<uint8_t> perfSampleLevel{0};
  std::atomic<AppearanceStatus> appearanceStatus{AppearanceStatus::Ready};
  std::function<bool(const std::string&,const std::string&,bool)> requestAppearance;
  std::function<bool(bool)> requestAllCharactersAppearance;
  std::atomic<HWND> window{nullptr}, gameWindow{nullptr};
  std::filesystem::path guiSettingsPath;
  std::string logDirectory;
  // Assigned before the UI worker starts; UI diagnostics never call Unity.
  std::function<void(const std::string&)> diagnostic;
#ifdef EIEM_PANEL_TEST
  std::function<HRESULT(const char*)> graphicsFailure;
#endif
  void Report(const std::string& message) const {if(diagnostic)diagnostic(message);}
  uint64_t FullVersion() const noexcept { return fullVersion.load(std::memory_order_acquire); }
  uint64_t PlaybackVersion() const noexcept { return playbackVersion.load(std::memory_order_acquire); }
  uint64_t PerfVersion() const noexcept { return perfVersion.load(std::memory_order_acquire); }
  std::shared_ptr<const EiemPerf::PerfSnapshot> ReadPerf() const { return std::atomic_load(&perfSnapshot); }
  void PublishPerf(std::shared_ptr<const EiemPerf::PerfSnapshot> next) noexcept {
    std::atomic_store(&perfSnapshot,std::move(next));
    perfVersion.fetch_add(1,std::memory_order_release);
    WakeUi();
  }
  std::shared_ptr<const Snapshot> Read() const { return std::atomic_load(&snapshot); }
  void Publish(std::shared_ptr<const Snapshot> next) noexcept {
    std::atomic_store(&snapshot,std::move(next));
    std::atomic_store(&playback,std::shared_ptr<const PlaybackUpdate>{});
    fullVersion.fetch_add(1,std::memory_order_release);
    WakeUi();
  }
  std::shared_ptr<const PlaybackUpdate> ReadPlayback(const std::shared_ptr<const Snapshot>& base) const {
    auto value=std::atomic_load(&playback);
    return value&&value->base==base?value:nullptr;
  }
  std::pair<std::shared_ptr<const Snapshot>,std::shared_ptr<const PlaybackUpdate>> ReadFrame() const {
    for(;;){
      auto base=Read();
      auto update=ReadPlayback(base);
      if(Read()==base)return {std::move(base),std::move(update)};
    }
  }
  void PublishPlayback(std::shared_ptr<const PlaybackUpdate> next) noexcept {
    std::atomic_store(&playback,std::move(next));
    playbackVersion.fetch_add(1,std::memory_order_release);
    if(Visible()){
      const ULONGLONG now=GetTickCount64();
      ULONGLONG prev=lastPlaybackWakeTick.load(std::memory_order_relaxed);
      if(now-prev>=80ULL&&lastPlaybackWakeTick.compare_exchange_strong(prev,now,std::memory_order_relaxed)){
        WakeUi();
      }
    }
  }
  auto Appearance() const {return std::atomic_load(&appearance);}
  void PublishAppearance(std::shared_ptr<const EiemCharacterMods::Choices> choices) noexcept {
    std::atomic_store(&appearance,std::move(choices));
    fullVersion.fetch_add(1,std::memory_order_release);
    WakeUi();
  }
  bool ToggleGui(const Snapshot& view,const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex);
    auto current=Read();auto enabled=view.customGuiEnabled.find(id);
    if (!current || current->revision!=view.revision || enabled==view.customGuiEnabled.end() || !enabled->second ||
        !current->customGuiEnabled.count(id) || !current->customGuiEnabled.at(id)) return false;
    if(customOpen.erase(id)){anyCustomOpen=!customOpen.empty();fullVersion.fetch_add(1,std::memory_order_release);WakeUi();return true;}
    if(customOpen.size()>=maxOpenGuis)return false;
    customOpen.emplace(id,++nextOpen);anyCustomOpen=true;
    fullVersion.fetch_add(1,std::memory_order_release);
    WakeUi();
    return true;
  }
  void CloseGui(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex);customOpen.erase(id);anyCustomOpen=!customOpen.empty();
    fullVersion.fetch_add(1,std::memory_order_release);
    WakeUi();
  }
  uint64_t GuiSession(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex);
    auto session=customOpen.find(id);
    return session==customOpen.end()?0:session->second;
  }
  std::map<std::string,uint64_t> OpenGuis() {
    if(!anyCustomOpen)return {};
    std::lock_guard<std::mutex> lock(mutex);return customOpen;
  }
  bool HasOpenGuis() const {return anyCustomOpen;}
  bool Visible() const {return open||HasOpenGuis();}
  void Close() {
    open=false;
    fullVersion.fetch_add(1,std::memory_order_release);
    WakeUi();
    if(!anyCustomOpen)return;
    std::lock_guard<std::mutex> lock(mutex);customOpen.clear();anyCustomOpen=false;
  }
  static bool CanCoalesce(const Command& prev,const Command& next) noexcept {
    if(prev.action!=next.action||prev.revision!=next.revision||prev.scope!=next.scope||prev.isInit!=next.isInit)
      return false;
    switch(next.action){
      case Action::Value:
      case Action::ExternalValue:
      case Action::AnimationSpeed:
      case Action::AnimationSeek:
      case Action::AudioVolume:
      case Action::AudioMaxDist:
        return prev.package==next.package&&prev.name==next.name;
      case Action::StageSessionSeek: {
        const auto* a=std::get_if<EiemAnim::CmdStageSessionSeek>(&prev.payload);
        const auto* b=std::get_if<EiemAnim::CmdStageSessionSeek>(&next.payload);
        return a&&b&&a->session==b->session;
      }
      case Action::StageSessionSpeed: {
        const auto* a=std::get_if<EiemAnim::CmdStageSessionSpeed>(&prev.payload);
        const auto* b=std::get_if<EiemAnim::CmdStageSessionSpeed>(&next.payload);
        return a&&b&&a->session==b->session;
      }
      case Action::StageSessionAudioVolume: {
        const auto* a=std::get_if<EiemAnim::CmdStageSessionVolume>(&prev.payload);
        const auto* b=std::get_if<EiemAnim::CmdStageSessionVolume>(&next.payload);
        return a&&b&&a->session==b->session;
      }
      case Action::StageSessionTransformSet: {
        const auto* a=std::get_if<EiemAnim::CmdStageTransform>(&prev.payload);
        const auto* b=std::get_if<EiemAnim::CmdStageTransform>(&next.payload);
        if(!a||!b||a->session!=b->session||a->op!=b->op)return false;
        using Op=EiemAnim::StageTransformOp;
        return b->op==Op::SetDx||b->op==Op::SetDy||b->op==Op::SetDz||b->op==Op::SetYaw;
      }
      default:
        return false;
    }
  }
  bool Submit(Command command) {
    std::lock_guard<std::mutex> lock(mutex);
    // A dragged slider replaces its previous queued position, without
    // crossing a selection command or discrete nudge/one-shot action.
    if (!commands.empty()) {
      auto& last=commands.back();
      if (CanCoalesce(last,command)) {
        last.value=command.value;
        last.payload=std::move(command.payload);
        return true;
      }
      if(command.action==Action::GuiRequests&&last.action==command.action&&last.revision==command.revision&&last.scope==command.scope&&
         last.package==command.package&&command.requests.size()==1&&last.requests.size()==1&&
         (command.requests[0].operation==EiemCustomGui::Operation::Set||command.requests[0].operation==EiemCustomGui::Operation::SetMaterial)&&
         last.requests[0].operation==command.requests[0].operation&&
         last.requests[0].name==command.requests[0].name){
        last.requests[0].value=command.requests[0].value;return true;
      }
    }
    if(commands.size()>=maxCommands)return false;
    if(command.action==Action::GuiRequests&&commands.size()>=maxBatchesPerGui){
      // A stalled game thread can collect commands from several author frames.
      // Preserve FIFO order while reserving space for other panels and Ins.
      size_t guiBatches=0,sessionBatches=0;
      for(const auto& queued:commands){
        if(queued.action!=Action::GuiRequests)continue;
        if(++guiBatches>=maxGuiBatches)return false;
        if(queued.scope==command.scope&&++sessionBatches>=maxBatchesPerGui)return false;
      }
    }
    commands.push_back(std::move(command));
    hasCommands.store(true,std::memory_order_release);
    return true;
  }
  std::deque<Command> Drain() {
    std::deque<Command> result;
    if(!hasCommands.load(std::memory_order_acquire))return result;
    std::lock_guard<std::mutex> lock(mutex);
    result.swap(commands);
    hasCommands.store(false,std::memory_order_release);
    return result;
  }
};
class GuiShortcuts {
  struct Entry { std::string id; EiemKeyChord key; bool held=false; };
  std::vector<Entry> entries;
  uint64_t revision=uint64_t(-1);
public:
  void Poll(Store& store,const EiemKeyChord& ins,const EiemKeyChord& reload,bool focused,
            bool (*sample)(const EiemKeyChord&),const EiemKeyChord& toggle={}) {
    auto view=store.Read();
    if(!view||!view->graph)return;
    if(view->revision!=revision){
      revision=view->revision;entries.clear();
      for(const auto& p:*view->graph)if(p.customGui.key.vk&&p.customGui.error.empty()&&p.loadError.empty())
        entries.push_back({p.id,p.customGui.key,sample(p.customGui.key)});
    }
    for(auto& item:entries){
      bool down=sample(item.key),pressed=down&&EiemInputCode::Press(item.key.vk,item.held);item.held=down;
      auto enabled=view->keySwitchEnabled.find(item.id);
      if(pressed&&focused&&!(item.key==ins)&&!(item.key==reload)&&!(item.key==toggle)&&
         enabled!=view->keySwitchEnabled.end()&&enabled->second)store.ToggleGui(*view,item.id);
    }
  }
};
} // namespace EiemControlPanel
