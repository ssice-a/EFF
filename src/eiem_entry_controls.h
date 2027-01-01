#pragma once
#include "eiem_shortcut_view.h"
#include "eiem_entry_preferences.h"
#include "eiem_shape_snapshot.h"
#include "eiem_control_panel.h"
#include "eiem_mod_key_settings.h"
#include "eiem_material_switch_plan.h"
#include <chrono>
namespace Entry {
#if !defined(EIEM_SPLIT_TU_BUILD)
namespace RuntimeAudio {
void TriggerAudio(const std::string& pkgId, const std::string& targetId,
                  float volMult = 1.f, float pitchMult = 1.f,
                  const std::array<float, 3>* worldPos = nullptr) noexcept;
void StopAudioTarget(const std::string& pkgId, const std::string& targetId,
                     float fadeOutSec = -1.f) noexcept;
void StopAudioChannel(const std::string& channel, float fadeOutSec = 0.f) noexcept;
}
namespace RuntimePointer {
#if !defined(EIEM_RUNTIME_POINTER_TYPES_DEFINED)
struct FiredEvent {
  std::string packageId;
  std::string handleId;
  std::string handleName;
  bool isGlobal = false;
  EiemPointerInteract::InteractEventKind kind = EiemPointerInteract::InteractEventKind::Press;
  EiemControlProgram::InteractEventPayload payload{};
};
#define EIEM_RUNTIME_POINTER_TYPES_DEFINED 1
#endif
void Frame(bool focused, double elapsed, int frame, std::vector<FiredEvent>& outEvents) noexcept;
void OwnerReleasing(void* rootGo) noexcept;
void ClearForHide() noexcept;
uint64_t Revision() noexcept;
uint64_t MouseRevision() noexcept;
uint64_t InteractRevision() noexcept;
bool ActiveThisFrame() noexcept;
bool AnyInteractActive() noexcept;
bool CursorVisibleAndOverViewport() noexcept;
bool IsRayForUiCamera() noexcept;
void* ActiveInteractRoot() noexcept;
double ReadMouseField(EiemPointerInteract::MouseField field) noexcept;
double ReadInteractField(const std::string& handleName, EiemPointerInteract::InteractField field) noexcept;
double ReadToken(const std::string& token) noexcept;
double LookupCallback(void* user, const std::string& token) noexcept;
}
#endif
namespace RuntimeStage {
bool ApplyTransformCommand(EiemAnim::AnimSessionId sessionId,EiemAnim::StageTransformOp op,double value) noexcept;
bool TransferStageAnchor(EiemAnim::AnimSessionId oldSession,EiemAnim::AnimSessionId newSession,
                         const std::string& newTlId) noexcept;
void ResetModeBindings(const std::string& pkgId) noexcept;
bool HasActiveUIModel() noexcept;
void CollectVisibleSceneLeadChoices(std::vector<std::string>& outSources) noexcept;
void CollectActiveSquadShortCodes(std::array<std::string, 4>& out) noexcept;
std::string ResolveWorldNpcCode(void* rootGo) noexcept;
}
// Numeric author state has no dependency on Unity Meshes or capture lifetime.
namespace RuntimeControls {
#ifndef EIEM_RUNTIME_CONTROLS_TYPES_DEFINED
struct Spec {
  std::string package, part, marker, meshResource;
  unsigned vertices = 0;
  std::vector<std::string> channels;
  std::map<std::string,std::string> controls;
  std::shared_ptr<EiemExpression> visible;
  std::string material, skeleton;
  bool afterimage = true;
  std::string gameSkeleton;
  std::map<std::string,std::string> sourceShapes;
  bool additive = false;
  bool scopedMaterial = false;
  Identity target;
  bool animationAnchor = false;
  std::shared_ptr<const EiemMaterialSwitch::Group> materialSwitch;
};
#endif

std::map<std::string,Spec> specs;
const Spec* FindPartSpec(const std::string& marker) {
  if(auto found=specs.find(marker);found!=specs.end())return &found->second;
  size_t baseSize=0;
  if(EiemMaterialSwitch::MarkerScope(marker,baseSize)){
    const auto* found=FindPartSpec(marker.substr(0,baseSize));
    return found&&found->materialSwitch?found:nullptr;
  }
  uint64_t lazyScope=0;
  if(EiemMaterialSwitch::HasLazyMarker(marker,baseSize,lazyScope)){
    return FindPartSpec(marker.substr(0,baseSize));
  }
  constexpr std::string_view shape="__EFF_SHAPE_",part="__EFF_PART_";
  constexpr size_t digestLength=64;
  if(marker.size()<digestLength+part.size())return nullptr;
  const auto token=marker.size()-digestLength;
  // Request assembly knows the Mesh layout. The installed Catalog can leave
  // it lazy. Both spellings carry the same full Part and target digest.
  for(const auto& [from,to]:{std::pair{shape,part},std::pair{part,shape}}) {
    if(token<from.size()||marker.compare(token-from.size(),from.size(),from)!=0)continue;
    auto alias=marker;
    alias.replace(token-from.size(),from.size(),to);
    auto found=specs.find(alias);
    return found==specs.end()?nullptr:&found->second;
  }
  return nullptr;
}
std::set<std::string> primaryMeshNames;
std::map<std::string,EiemVariables> variables;
std::map<std::string,std::vector<Binding>> keys;
std::map<std::string,EiemShapeAnimation::Player> animations;
std::shared_ptr<const std::vector<Package>> controlGraph;
EiemEntryPreferences preferences;
EiemModKeySettings keySettings{&preferences};
std::map<std::string,bool> held;
EiemControlPanel::Store panel;
#ifndef EIEM_RUNTIME_CONTROLS_TYPES_DEFINED
struct AnimationKey {size_t package=0;EiemKeyChord chord;std::vector<std::string> groups;bool held=false;};
#endif
std::vector<AnimationKey> animationKeys;
std::vector<size_t> animationPackages;
bool storyOwnsAnimation=false;
bool storyAnimationContract=true;
bool videoCgActive=false;
bool nativeSceneLoading=false;
std::atomic<uint64_t> nativeSceneEventRevision{0};
std::atomic<uint64_t> nativeSquadEventRevision{0};
bool ProtectNativeAnimation() noexcept {return storyOwnsAnimation||videoCgActive||!storyAnimationContract;}
bool ProtectNativeCamera() noexcept {return storyOwnsAnimation||videoCgActive||!storyAnimationContract;}
bool SuspendForVideoCg() noexcept {return videoCgActive||!storyAnimationContract;}
std::string selectedCharacter,uiHold;
std::string uiHoldPackage;
std::shared_ptr<const EiemCharacterMods::Groups> characterGroups;
std::set<std::pair<std::string,std::string>> boundAnimations;
std::map<std::string,bool> keySwitchEnabled;
bool (*shortcutModelRendered)(const std::string&) = nullptr;
std::set<std::string> (*collectLiveCharacters)() = nullptr;
std::map<std::string,std::string> liveDisplayNames;
bool liveDisplayNamesDirty=true;
std::shared_ptr<const std::map<std::string,std::string>> liveDisplayNamesSnapshot;
const std::shared_ptr<const std::map<std::string,std::string>>& SharedDisplayNames() {
  if(!liveDisplayNamesSnapshot||liveDisplayNamesDirty){
    liveDisplayNamesSnapshot=std::make_shared<const std::map<std::string,std::string>>(liveDisplayNames);
    liveDisplayNamesDirty=false;
  }
  return liveDisplayNamesSnapshot;
}
bool wasPanelOpen=false;
bool panelClosedThisFrame=false;
std::map<std::string,bool> customGuiEnabled;
EiemAnim::AnimTimelineEngine stageEngine;
const EiemControlProgram::Program::Stage* FindStageDef(const std::string& package,const std::string& stageId) noexcept;
bool CameraEnabled(const std::string& package) noexcept { return stageEngine.CameraEnabled(package); }
int StageMode(const std::string& package) noexcept { return int(stageEngine.PackageStageMode(package)); }
bool StageIsReplaceMode(const std::string& package) noexcept { return stageEngine.PackageIsReplaceMode(package); }
bool StageAllowTransform(const std::string& package,const std::string& stageId,EiemAnim::StageMode mode) noexcept {
  const bool isReplace=(mode==EiemAnim::StageMode::Replace);
  if(const auto* st=FindStageDef(package,stageId))return st->EffectiveAllowTransform(isReplace);
  return !isReplace;
}
bool StageAllowTransform(const EiemAnim::AnimSession& session) noexcept {
  if(!session.stage)return false;
  return StageAllowTransform(session.package,session.stage->stageId,session.stage->mode);
}
bool StageYieldsInStory(const EiemAnim::AnimSession& session) noexcept {
  if(!session.stage)return false;
  const bool isReplace=(session.stage->mode==EiemAnim::StageMode::Replace);
  if(const auto* st=FindStageDef(session.package,session.stage->stageId))
    return st->EffectiveInStory(isReplace)==EiemControlProgram::Program::Stage::StoryPolicy::Yield;
  return !isReplace;
}
bool FollowMainActor(const std::string& package) noexcept { return stageEngine.PackageFollowMainActor(package); }
bool FollowMainActorForSession(const EiemAnim::AnimSession& session) noexcept {
  return stageEngine.SessionFollowMainActor(session);
}
bool AudioEnabled(const std::string& package) noexcept { return stageEngine.AudioEnabled(package); }
double AudioVolume(const std::string& package) noexcept { return stageEngine.AudioVolume(package); }
uint64_t revision=0, scopeRevision=0;
uint64_t valueRevision=0;
uint64_t shapeValueRevision=0;
std::map<std::string,EiemVariables> effectiveValues;
std::map<std::string,std::set<std::string>> continuousChannels;
std::map<std::string,std::string> programErrors;
std::map<std::string,std::string> effectiveErrors;
std::map<std::string,std::string> animationErrors;
std::map<std::string,std::string> faceRuleErrors;
std::map<std::string,uint64_t> stateRevisions,effectiveRevisions,shapeStateRevisions;
std::unordered_set<std::string> materialOnlyAnimPackages;
std::map<std::string,const Package*> controlOwners;
bool panelSnapshotDirty=false;
ULONGLONG lastPanelPublish=0;
struct FastKeySlot {
  const std::string* packageId = nullptr;
  const Package* owner = nullptr;
  const EiemDirectory::Binding* key = nullptr;
  const bool* enabled = nullptr;
  double* varPtr = nullptr;
  bool* heldPtr = nullptr;
  bool isHold = false;
};
struct FastEventSlot {
  const Package* owner = nullptr;
  const EiemControlProgram::Event* event = nullptr;
  const bool* enabled = nullptr;
  bool* heldPtr = nullptr;
  uint8_t triggerKind = 0; // 0=press, 1=release, 2=hold
  bool allowWhilePanelOpen = false;
};
std::vector<FastKeySlot> fastPollKeys;
std::vector<FastEventSlot> fastPollEvents;
std::set<std::string> disabledAppearanceMods;
uint64_t fastPollRevision = ~uint64_t(0);
void RebuildFastPollIndex() {
  fastPollKeys.clear();
  fastPollEvents.clear();
  std::array<uint32_t, 8> watchedVks{};
  const auto cfg = settings.Get();
  EiemShortcutInput::AddWatchedVk(watchedVks, cfg.gui.vk);
  EiemShortcutInput::AddWatchedVk(watchedVks, cfg.reload.vk);
  EiemShortcutInput::AddWatchedVk(watchedVks, cfg.toggleMods.vk);
  std::string keyBuf;
  for (const auto& package : keys) {
    if (disabledAppearanceMods.count(package.first)) continue;
    auto entry = controlOwners.find(package.first);
    if (entry == controlOwners.end()) continue;
    auto enIt = keySwitchEnabled.find(package.first);
    auto varIt = variables.find(package.first);
    if (enIt == keySwitchEnabled.end() || varIt == variables.end()) continue;
    for (const auto& key : package.second) {
      auto vp = varIt->second.find(key.variable);
      if (vp == varIt->second.end()) continue;
      keyBuf.assign(package.first); keyBuf.push_back('/'); keyBuf.append(key.id);
      fastPollKeys.push_back({&package.first, entry->second, &key, &enIt->second,
                              &vp->second, &held[keyBuf], key.type == "hold"});
      EiemShortcutInput::AddWatchedVk(watchedVks, key.key.vk);
    }
  }
  for (const auto& ak : animationKeys) EiemShortcutInput::AddWatchedVk(watchedVks, ak.chord.vk);
  if (controlGraph) {
    for (const auto& p : *controlGraph) {
      if (p.customGui.key.vk) EiemShortcutInput::AddWatchedVk(watchedVks, p.customGui.key.vk);
      if (disabledAppearanceMods.count(p.id)) continue;
      if (!p.program || p.program->events.empty()) continue;
      auto enIt = keySwitchEnabled.find(p.id);
      if (enIt == keySwitchEnabled.end()) continue;
      for (const auto& ev : p.program->events) {
        keyBuf.assign(p.id); keyBuf.push_back('/'); keyBuf.append(ev.id);
        const uint8_t kind = ev.trigger == "hold" ? 2u : (ev.trigger == "release" ? 1u : 0u);
        bool allowInPanel = false;
        if (auto actIt = p.program->actions.find(ev.action);
            actIt != p.program->actions.end() && !actIt->second.code.empty()) {
          using Op = EiemControlProgram::Instruction::Op;
          allowInPanel = std::all_of(actIt->second.code.begin(), actIt->second.code.end(),
            [](const EiemControlProgram::Instruction& n) {
              return n.target == "active" &&
                     (n.op == Op::Gizmo || n.op == Op::ConfirmPlacement || n.op == Op::SnapGround ||
                      n.op == Op::TogglePlay || n.op == Op::NextAction || n.op == Op::PrevAction);
            });
        }
        fastPollEvents.push_back({&p, &ev, &enIt->second, &held[keyBuf], kind, allowInPanel});
        EiemShortcutInput::AddWatchedVk(watchedVks, ev.key.vk);
      }
    }
  }
  EiemShortcutInput::SetWatchedVkMask(watchedVks);
  fastPollRevision = revision;
}
uint64_t StateRevision(const std::string& package) {
  const auto found=stateRevisions.find(package);
  return found==stateRevisions.end()?valueRevision:found->second;
}
#ifndef EIEM_RUNTIME_CONTROLS_TYPES_DEFINED
using EiemControlRenderRules::DissolveProfiles;
using EiemControlRenderRules::EventSource;
using EiemControlRenderRules::SourceBit;
struct SurfaceRoute {
  const Package* owner;
  const EiemControlRenderRules::CharacterSurface* rule;
};
struct RendererRuleRoute {
  const Package* owner;
  const EiemControlRenderRules::RendererRule* rule;
};
struct DissolveRoute {
  const Package* owner;
  const EiemControlRenderRules::DissolveRule* rule;
};
struct ClothRoute {
  const Package* owner;
  const EiemControlProgram::GlobalCloth* rule;
};
struct FaceRuleRoute {
  const Package* owner;
  const EiemControlProgram::FaceRule* rule;
};
struct GlobalBonePoseRoute {
  const Package* owner = nullptr;
  const EiemControlProgram::GlobalBonePoseRule* rule = nullptr;
  std::vector<std::string> scopedShortChars;
  bool MatchesCharacter(const std::string& character) const noexcept {
    if (!rule) return false;
    if (!rule->global) {
      if (scopedShortChars.empty()) return false;
      const auto norm = EiemControlProgram::FaceRule::ShortCharacter(
          EiemControlProgram::FaceRule::NormalizeCharacter(character));
      if (norm.empty() ||
          std::find(scopedShortChars.begin(), scopedShortChars.end(), norm) == scopedShortChars.end()) {
        return false;
      }
    }
    if (!rule->characters.empty()) return rule->MatchesCharacter(character);
    return true;
  }
};
#endif
std::vector<ClothRoute> globalCloths;
std::set<std::string> globalClothOwners;
uint64_t globalClothRevision=0;
std::vector<GlobalBonePoseRoute> globalBonePoses;
std::vector<GlobalBonePoseRoute> globalBonePosesAllChars;
std::unordered_map<std::string,std::vector<GlobalBonePoseRoute>> globalBonePosesByShortChar;
std::unordered_set<std::string> globalBonePoseNonCustomShortChars;
bool anyGlobalBonePoseRunsOutsideCustomAnim=false;
bool anyGlobalBonePoseAllCharsRunsOutsideCustomAnim=false;
std::set<std::string> globalBonePoseOwners;
uint64_t globalBonePoseRevision=0;
uint64_t globalBonePoseNonCustomRevision=0;

inline bool GlobalBonePoseRuleRunsOutsideCustomAnim(
    const GlobalBonePoseRoute& route,const EiemVariables& values) noexcept {
  if(!route.rule)return false;
  const auto& rule=*route.rule;
  if(rule.requiresCustomAnimation)return false;
  // pull and interact-targeted look_at are strictly on-demand via RuntimePointer::AnyInteractActive()
  // + ActiveInteractRoot() — NEVER force global polling or pre-binding of idle characters!
  if(rule.pullPose)return false;
  if(rule.lookAtPose&&!rule.lookAtPose->targetMouse)return false;
  if(!rule.condition||rule.conditionUsesSource)return true;
  for(const auto& p:rule.parameters){
    if(EiemPointerInteract::IsPointerOrInteractToken(p))return true;
  }
  try{
    std::vector<double> inputs(rule.InputCount()+rule.parameters.size(),0.0);
    size_t stageSlot=SIZE_MAX,authoredSlot=SIZE_MAX,storySlot=SIZE_MAX,clothSlot=SIZE_MAX,slotCursor=0;
    for(size_t bit=0;bit<EiemControlProgram::GlobalBoneInputs.size();++bit){
      if(!(rule.reads&(1u<<bit)))continue;
      if(bit==8)stageSlot=slotCursor;
      else if(bit==10)authoredSlot=slotCursor;
      else if(bit==11)storySlot=slotCursor;
      else if(bit==12)clothSlot=slotCursor;
      ++slotCursor;
    }
    const size_t paramOffset=rule.InputCount();
    for(size_t i=0;i<rule.parameters.size();++i){
      if(auto it=values.find(rule.parameters[i]);it!=values.end())inputs[paramOffset+i]=it->second;
    }
    const int stMax=(stageSlot!=SIZE_MAX)?1:0;
    const int aMax=(authoredSlot!=SIZE_MAX)?1:0;
    const int sMax=(storySlot!=SIZE_MAX)?1:0;
    const int cMax=(clothSlot!=SIZE_MAX)?1:0;
    for(int st=0;st<=stMax;++st){
      if(stageSlot!=SIZE_MAX)inputs[stageSlot]=double(st);
      for(int a=0;a<=aMax;++a){
        if(authoredSlot!=SIZE_MAX)inputs[authoredSlot]=double(a);
        for(int s=0;s<=sMax;++s){
          if(storySlot!=SIZE_MAX)inputs[storySlot]=double(s);
          for(int c=0;c<=cMax;++c){
            if(clothSlot!=SIZE_MAX)inputs[clothSlot]=double(c);
            if(rule.condition->EvaluateSlots(inputs)!=0)return true;
          }
        }
      }
    }
    return false;
  }catch(...){
    return true;
  }
}
inline void ComputeGlobalBonePoseNonCustomFlags(
    const std::vector<GlobalBonePoseRoute>& routes,
    const std::function<const EiemVariables*(const std::string&)>& lookupValues,
    bool& outAny,bool& outAllChars,std::unordered_set<std::string>& outShortChars) noexcept {
  outAny=false;
  outAllChars=false;
  outShortChars.clear();
  for(const auto& route:routes){
    if(!route.rule||!route.owner)continue;
    const auto* vals=lookupValues(route.owner->id);
    if(!vals||!GlobalBonePoseRuleRunsOutsideCustomAnim(route,*vals))continue;
    if(!route.rule->global){
      bool anyMatched=false;
      for(const auto& sc:route.scopedShortChars){
        if(route.rule->characters.empty()||route.rule->MatchesCharacter(sc)){
          outShortChars.insert(sc);
          anyMatched=true;
        }
      }
      if(anyMatched)outAny=true;
    }else if(!route.rule->characters.empty()){
      bool anyMatched=false;
      for(const auto& ch:route.rule->characters){
        const auto shortKey=EiemControlProgram::FaceRule::ShortCharacter(
            EiemControlProgram::FaceRule::NormalizeCharacter(ch));
        if(!shortKey.empty()){
          outShortChars.insert(shortKey);
          anyMatched=true;
        }
      }
      if(anyMatched)outAny=true;
    }else{
      outAny=true;
      outAllChars=true;
    }
  }
}
inline void RefreshGlobalBonePoseNonCustomFlags() noexcept;
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
const std::vector<GlobalBonePoseRoute>& GlobalBonePoseRoutesForCharacter(const std::string& character) noexcept {
  if(!globalBonePosesByShortChar.empty()&&!character.empty()){
    const auto shortName=EiemControlProgram::FaceRule::ShortCharacter(
        EiemControlProgram::FaceRule::NormalizeCharacter(character));
    if(auto it=globalBonePosesByShortChar.find(shortName);it!=globalBonePosesByShortChar.end())return it->second;
  }
  return globalBonePosesAllChars;
}
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
bool CharacterHasNonCustomGlobalBonePose(const std::string& character) noexcept {
  if(!anyGlobalBonePoseRunsOutsideCustomAnim)return false;
  if(anyGlobalBonePoseAllCharsRunsOutsideCustomAnim)return true;
  if(character.empty()||globalBonePoseNonCustomShortChars.empty())return false;
  const auto shortName=EiemControlProgram::FaceRule::ShortCharacter(
      EiemControlProgram::FaceRule::NormalizeCharacter(character));
  return globalBonePoseNonCustomShortChars.count(shortName)!=0;
}
std::vector<FaceRuleRoute> globalFaceRules;
std::map<std::string,std::vector<const EiemControlProgram::FaceRule*>> modFaceRules;
std::set<std::string> faceRuleOwners;
bool hasFaceRules=false;
bool hasMouseFaceRules=false;
bool hasInteractFaceRules=false;
uint64_t faceRuleRevision=0;
bool anyPointerConsumer=false;
bool anyPointerUsesWheel=false;
bool anyPointerUsesOverUi=false;
bool anySpringConsumer=false;
bool anyLookAtMouseConsumer=false;
uint64_t lastMouseRevision=0;
uint64_t lastInteractRevision=0;
std::map<std::string,std::map<std::string,std::pair<double,double>>> springStates;
#ifndef EIEM_RUNTIME_CONTROLS_TYPES_DEFINED
struct RenderRules {
  std::vector<SurfaceRoute> surfaces;
  std::set<std::string> surfaceOwners;
  std::vector<RendererRuleRoute> rendererRules;
  std::set<std::string> rendererRuleOwners;
  bool hasDynamicRendererRules=false;
  bool hasGameStateRendererRules=false;
  bool hasPointerRendererRules=false;
  bool hasMouseRendererRules=false;
  bool hasInteractRendererRules=false;
  bool hasGlobalRendererRules=false;
  bool hasModLocalRendererRules=false;
  std::unordered_set<std::string> dirtyRuleValuePackages;
  uint64_t dirtyRuleValuePkgRevision=0;
  std::vector<DissolveRoute> dissolves;
  std::set<std::string> conditionalDissolveOwners;
  std::array<std::shared_ptr<const DissolveProfiles>,static_cast<size_t>(EventSource::Count)> dissolveProfiles;
  std::shared_ptr<const DissolveProfiles> activeDissolves;
};
#endif
RenderRules renderRules;
bool dissolveRulesDirty=true;
uint64_t dissolveRulesRevision=0;
uint64_t rendererRulesRevision=0;
uint64_t rendererRuleValuesRevision=0;
std::atomic<uint32_t> characterSurface{0};
bool surfaceDirty=true;
struct MaterialTween {
  double start,target,seconds,elapsed=0;
  double Value()const{return start+(target-start)*std::min(elapsed/seconds,1.0);}
};
std::map<std::string,std::map<std::string,MaterialTween>> materialTweens;
std::optional<double> MaterialTweenValue(const std::string& package,const std::string& variable){
  if(materialTweens.empty())return {};
  auto owner=materialTweens.find(package);
  if(owner==materialTweens.end()||panel.modsHidden)return {};
  auto tween=owner->second.find(variable);
  if(tween==owner->second.end())return {};
  return tween->second.Value();
}
void AdvanceMaterialTweens(double elapsed){
  if(materialTweens.empty())return;
  if(panel.modsHidden||panel.stopping){materialTweens.clear();return;}
  for(auto owner=materialTweens.begin();owner!=materialTweens.end();){
    for(auto row=owner->second.begin();row!=owner->second.end();){
      auto& tween=row->second;
      if(tween.elapsed>=tween.seconds)row=owner->second.erase(row);
      else{tween.elapsed=std::min(tween.seconds,tween.elapsed+elapsed);++row;}
    }
    if(owner->second.empty())owner=materialTweens.erase(owner);else ++owner;
  }
}
uint32_t EnvironmentBits(const EiemControlRenderRules::SurfaceValues& value){
  const auto pack=[](const auto& channel)->uint32_t{
    return channel?0x100u+uint32_t(std::lround(*channel*255)):0;
  };
  return pack(value.wetness)|(pack(value.snow)<<9);
}
struct PartTransition {bool visible;std::shared_ptr<const DissolveProfiles> profiles;};
std::map<std::pair<std::string,std::string>,PartTransition> partTransitions;
#if defined(EIEM_PANEL_TEST)
std::map<std::string,size_t> effectiveEvaluations;
#endif
std::mutex publishedVisibilityMutex;
std::shared_ptr<const std::vector<Package>> publishedVisibilityGraph;
std::shared_ptr<const std::map<std::string,EiemVariables>> publishedVisibilityEffective;
void PublishVisibilitySnapshot() noexcept {
  try {
    auto effCopy=std::make_shared<const std::map<std::string,EiemVariables>>(effectiveValues);
    std::lock_guard<std::mutex> lock(publishedVisibilityMutex);
    publishedVisibilityGraph=controlGraph;
    publishedVisibilityEffective=std::move(effCopy);
  } catch (...) {}
}
bool IsPartInitiallyVisible(const Package& composedPkg,const std::string& composedPartId) noexcept {
  try {
    const auto owner=composedPkg.partOwners.find(composedPartId);
    const std::string& modId=owner==composedPkg.partOwners.end()?composedPkg.id:owner->second.first;
    const std::string& origPartId=owner==composedPkg.partOwners.end()?composedPartId:owner->second.second;
    std::shared_ptr<const std::vector<Package>> graph;
    std::shared_ptr<const std::map<std::string,EiemVariables>> eff;
    {
      std::lock_guard<std::mutex> lock(publishedVisibilityMutex);
      graph=publishedVisibilityGraph;
      eff=publishedVisibilityEffective;
    }
    if(graph&&eff){
      if(const auto effIt=eff->find(modId);effIt!=eff->end()){
        for(const auto& pkg:*graph){
          if(pkg.id!=modId)continue;
          const auto partIt=pkg.parts.find(origPartId);
          if(partIt==pkg.parts.end())break;
          if(!partIt->second.visible)return true;
          return partIt->second.visible->Evaluate(effIt->second)!=0;
        }
      }
    }
    const auto partIt=composedPkg.parts.find(composedPartId);
    if(partIt==composedPkg.parts.end()||!partIt->second.visible)return true;
    return partIt->second.visible->Evaluate(composedPkg.defaults)!=0;
  } catch (...) {
    return true;
  }
}
const EiemVariables& EffectiveValues(const std::string& package){
  auto owner=controlOwners.find(package);
  if(owner==controlOwners.end())return variables.at(package);
  const auto& p=*owner->second;auto current=stateRevisions.at(package);
  auto cached=effectiveRevisions.find(package);
  if(cached==effectiveRevisions.end()||cached->second!=current){
    try{
#if defined(EIEM_PANEL_TEST)
      ++effectiveEvaluations[p.id];
#endif
      auto values=variables.at(p.id);auto player=animations.find(p.id);
      if(player!=animations.end()){
        for(const auto& v:player->second.output)values[v.first]=v.second;
        stageEngine.OverlayStageScalars(p,player->second,values);
      }
      if(p.program)values=EiemControlProgram::Evaluate(*p.program,std::move(values),RuntimePointer::LookupCallback,nullptr);effectiveValues[p.id]=std::move(values);effectiveErrors.erase(p.id);
    }catch(const std::exception& e){if(!effectiveValues.count(p.id))effectiveValues[p.id]=variables.at(p.id);if(effectiveErrors[p.id]!=e.what())Log("[CONTROL-PROGRAM-GAP] mod=%s reason=%s",p.id.c_str(),e.what());effectiveErrors[p.id]=e.what();}
    effectiveRevisions[package]=current;
  }
  auto found=effectiveValues.find(package);return found==effectiveValues.end()?variables.at(package):found->second;
}
std::optional<double> AnimationScalarSample(const std::string& package,const std::string& variable){
  const auto player=animations.find(package);
  if(player==animations.end())return std::nullopt;
  if(!stageEngine.sessions.empty()&&controlOwners.count(package)){
    (void)EffectiveValues(package);
    const auto active=stageEngine.stageScalarSamples.find(package);
    if(active!=stageEngine.stageScalarSamples.end()){
      const auto sample=active->second.find(variable);
      if(sample!=active->second.end())return sample->second;
    }
  }
  const auto sample=player->second.output.find(variable);
  if(sample!=player->second.output.end())return sample->second;
  return std::nullopt;
}
#ifndef EIEM_RUNTIME_CONTROLS_TYPES_DEFINED
struct State {
  RenderRules renderRules;
  std::vector<ClothRoute> globalCloths;
  std::set<std::string> globalClothOwners;
  std::vector<GlobalBonePoseRoute> globalBonePoses;
  std::vector<GlobalBonePoseRoute> globalBonePosesAllChars;
  std::unordered_map<std::string,std::vector<GlobalBonePoseRoute>> globalBonePosesByShortChar;
  std::unordered_set<std::string> globalBonePoseNonCustomShortChars;
  bool anyGlobalBonePoseRunsOutsideCustomAnim=false;
  bool anyGlobalBonePoseAllCharsRunsOutsideCustomAnim=false;
  std::set<std::string> globalBonePoseOwners;
  std::vector<FaceRuleRoute> globalFaceRules;
  std::map<std::string,std::vector<const EiemControlProgram::FaceRule*>> modFaceRules;
  std::set<std::string> faceRuleOwners;
  bool hasFaceRules=false;
  bool hasMouseFaceRules=false;
  bool hasInteractFaceRules=false;
  bool anyPointerConsumer=false;
  bool anyPointerUsesWheel=false;
  bool anyPointerUsesOverUi=false;
  bool anySpringConsumer=false;
  bool anyLookAtMouseConsumer=false;
  std::string character;
  std::map<std::string,Spec> specs;
  std::set<std::string> primaryMeshNames;
  std::map<std::string,EiemVariables> variables;
  std::map<std::string,std::vector<Binding>> keys;
  std::map<std::string,EiemShapeAnimation::Player> animations;
  std::map<std::string,bool> held;
  std::shared_ptr<const std::vector<Package>> graph;
  std::set<std::string> disabledAppearanceMods;
  std::map<std::string,bool> keySwitchEnabled;
  std::map<std::string,bool> customGuiEnabled;
  EiemAnim::AnimTimelineEngine stageEngine{};
  std::shared_ptr<EiemControlPanel::Snapshot> panelSnapshot;
  std::vector<AnimationKey> animationKeys;
  std::vector<size_t> animationPackages;
  std::map<std::string,std::set<std::string>> continuousChannels;
  std::map<std::string,EiemVariables> effective;
  std::map<std::string,std::string> effectiveErrors;
  std::map<std::string,uint64_t> stateRevisions,effectiveRevisions,shapeStateRevisions;
  std::unordered_set<std::string> materialOnlyAnimPackages;
  std::map<std::string,const Package*> owners;
  std::map<std::string,EiemEntryPreferences::FileData> prefSeeds;
};
#endif
bool AnimationKeyDown(const EiemKeyChord& key,bool (*sample)(const EiemKeyChord&));
bool Down(const EiemKeyChord& key);
void CopyPanelPlayback(EiemControlPanel::Snapshot::Playback& row,const Package& pkg,
                       const EiemShapeAnimation::Player& player){
  row.clips=player.clips;
  auto timeline=[&](const std::string& id){
    const auto [time,duration]=player.TimelinePosition(id);
    const auto* leader=player.TimelineLeaderClip(pkg,id);
    return EiemControlPanel::Snapshot::Timeline{id,time,duration,player.TimelinePaused(id),
                                               leader?leader->speedVariable:std::string{}};
  };
  player.ForEachActiveTimeline([&](const std::string& id){row.timelines.emplace(id,timeline(id));});
  if(const auto* id=player.TimelineOf(player.selectedGroup)){
    const auto found=row.timelines.find(*id);
    row.selectedTimeline=found!=row.timelines.end()?found->second:timeline(*id);
  }
}
void AnimationSnapshot(EiemControlPanel::Snapshot& view,const std::map<std::string,EiemShapeAnimation::Player>& source){
  if(view.graph)for(const auto& pkg:*view.graph){
    const auto& player=source.at(pkg.id);
    CopyPanelPlayback(view.playback[pkg.id],pkg,player);
    view.animationSelection[pkg.id]=player.selectedGroup;
    if(!player.activeProfile.empty())view.activeProfiles[pkg.id]=player.activeProfile;
  }
}
std::set<size_t> dirtyPanelPlayback;
bool dirtyPanelStageClocks=false;
ULONGLONG lastPanelPlayback=0;
void PreparePanel(State& state) {
  // Runs before property writes, preserving no-throw graph publication.
  state.panelSnapshot=std::make_shared<EiemControlPanel::Snapshot>();
  state.panelSnapshot->graph=state.graph;
  if(auto previous=panel.Read();previous&&previous->graph==state.graph)
    state.panelSnapshot->characters=previous->characters;
  if(!state.panelSnapshot->characters)state.panelSnapshot->characters=
    std::make_shared<const EiemCharacterMods::Groups>(EiemCharacterMods::Build(*state.graph));
  state.animationKeys.clear();state.animationPackages.clear();
  state.renderRules={};
  state.globalCloths.clear();
  state.globalClothOwners.clear();
  state.globalBonePoses.clear();
  state.globalBonePosesAllChars.clear();
  state.globalBonePosesByShortChar.clear();
  state.globalBonePoseNonCustomShortChars.clear();
  state.anyGlobalBonePoseRunsOutsideCustomAnim=false;
  state.anyGlobalBonePoseAllCharsRunsOutsideCustomAnim=false;
  state.globalBonePoseOwners.clear();
  state.globalFaceRules.clear();
  state.modFaceRules.clear();
  state.faceRuleOwners.clear();
  state.hasFaceRules=false;
  state.hasMouseFaceRules=false;
  state.hasInteractFaceRules=false;
  state.anyPointerConsumer=false;
  state.anyPointerUsesWheel=false;
  state.anyPointerUsesOverUi=false;
  state.anySpringConsumer=false;
  state.anyLookAtMouseConsumer=false;
  state.continuousChannels.clear();
  state.stateRevisions.clear();state.effectiveRevisions.clear();state.owners.clear();
  for(size_t i=0;i<state.graph->size();++i){const auto& p=state.graph->at(i);
    const bool appearanceDisabled=state.disabledAppearanceMods.count(p.id)!=0;
    if(!appearanceDisabled&&!p.shapeAnimations.empty())state.animationPackages.push_back(i);
    if(!appearanceDisabled&&p.program){
      if(p.program->usesPointer)state.anyPointerConsumer=true;
      if(p.program->usesLookAtMouse)state.anyLookAtMouseConsumer=true;
      if(p.program->hasMouseFaceRules)state.hasMouseFaceRules=true;
      if(p.program->hasInteractFaceRules)state.hasInteractFaceRules=true;
      if(p.program->pointerInputs.count("mouse.wheel"))state.anyPointerUsesWheel=true;
      if(p.program->pointerInputs.count("mouse.over_ui"))state.anyPointerUsesOverUi=true;
      for(const auto& [_iid,idef]:p.program->interacts){
        if(idef.usesMouseWheel)state.anyPointerUsesWheel=true;
      }
      if(!p.program->springs.empty())state.anySpringConsumer=true;
      for(const auto& rule:p.program->surfaces){
        state.renderRules.surfaces.push_back({&p,&rule});
        state.renderRules.surfaceOwners.insert(p.id);
      }
      for(const auto& rule:p.program->rendererRules){
        state.renderRules.rendererRules.push_back({&p,&rule});
        state.renderRules.rendererRuleOwners.insert(p.id);
        if(rule.UsesDynamic())state.renderRules.hasDynamicRendererRules=true;
        if(rule.UsesGameState())state.renderRules.hasGameStateRendererRules=true;
        if(rule.UsesPointer()){
          state.renderRules.hasPointerRendererRules=true;
          if(rule.UsesMouse())state.renderRules.hasMouseRendererRules=true;
          if(rule.UsesInteract())state.renderRules.hasInteractRendererRules=true;
          state.anyPointerConsumer=true;
          if(rule.UsesMouseWheel())state.anyPointerUsesWheel=true;
          if(rule.UsesMouseOverUi())state.anyPointerUsesOverUi=true;
        }
        if(rule.global)state.renderRules.hasGlobalRendererRules=true;
        else state.renderRules.hasModLocalRendererRules=true;
      }
      for(const auto& rule:p.program->dissolves){
        state.renderRules.dissolves.push_back({&p,&rule});
        if(rule.enabled)state.renderRules.conditionalDissolveOwners.insert(p.id);
      }
      for(const auto& rule:p.program->globalCloths)state.globalCloths.push_back({&p,&rule});
      if(!p.program->globalCloths.empty())state.globalClothOwners.insert(p.id);
      if(!p.program->globalBonePoses.empty()){
        std::vector<std::string> pkgShortChars;
        std::unordered_set<std::string> seenShortChars;
        for(const auto& [ident,_part]:p.targetIndex){
          const auto ch=EiemCharacterMods::Character(ident.path);
          if(!ch.empty()){
            const auto sc=EiemControlProgram::FaceRule::ShortCharacter(
                EiemControlProgram::FaceRule::NormalizeCharacter(ch));
            if(!sc.empty()&&seenShortChars.insert(sc).second)pkgShortChars.push_back(sc);
          }
        }
        bool addedAnyBonePose=false;
        for(const auto& rule:p.program->globalBonePoses){
          if(!rule.global&&pkgShortChars.empty())continue;
          state.globalBonePoses.push_back({&p,&rule,rule.global?std::vector<std::string>{}:pkgShortChars});
          addedAnyBonePose=true;
        }
        if(addedAnyBonePose)state.globalBonePoseOwners.insert(p.id);
      }
      for(const auto& rule:p.program->faceRules){
        if(rule.global)state.globalFaceRules.push_back({&p,&rule});
        else state.modFaceRules[p.id].push_back(&rule);
        state.faceRuleOwners.insert(p.id);
        state.hasFaceRules=true;
      }
    }
    state.owners.emplace(p.id,&p);state.stateRevisions.emplace(p.id,0);state.effectiveRevisions.emplace(p.id,0);
    if(p.program)for(const auto& row:p.program->parameters)state.continuousChannels[p.id].insert(row.first);
    if(!appearanceDisabled){
      std::map<std::pair<UINT,UINT>,size_t> shortcuts;
      for(const auto& row:p.shapeAnimations){
        const auto& chord=row.second.key;
        if(!chord.vk)continue;
        auto [entry,inserted]=shortcuts.emplace(std::make_pair(chord.vk,chord.modifiers),state.animationKeys.size());
        if(inserted)state.animationKeys.push_back({i,chord,{},AnimationKeyDown(chord,Down)});
        state.animationKeys[entry->second].groups.push_back(row.first);
      }
    }
  }
  const auto byPriority=[](const auto& a,const auto& b){return a.rule->priority>b.rule->priority;};
  std::stable_sort(state.renderRules.surfaces.begin(),state.renderRules.surfaces.end(),byPriority);
  std::stable_sort(state.renderRules.rendererRules.begin(),state.renderRules.rendererRules.end(),byPriority);
  std::stable_sort(state.globalCloths.begin(),state.globalCloths.end(),byPriority);
  const auto byBonePosePriority=[](const GlobalBonePoseRoute& a,const GlobalBonePoseRoute& b){
    if(a.rule->priority!=b.rule->priority)return a.rule->priority>b.rule->priority;
    if(a.rule->global!=b.rule->global)return !a.rule->global;
    const bool aChar=!a.rule->characters.empty()||!a.scopedShortChars.empty();
    const bool bChar=!b.rule->characters.empty()||!b.scopedShortChars.empty();
    if(aChar!=bChar)return aChar>bChar;
    return a.rule->exactTarget>b.rule->exactTarget;
  };
  std::stable_sort(state.globalBonePoses.begin(),state.globalBonePoses.end(),byBonePosePriority);
  std::unordered_set<std::string> specificCharKeys;
  for(const auto& route:state.globalBonePoses){
    if(!route.rule)continue;
    if(!route.rule->global){
      for(const auto& sc:route.scopedShortChars){
        if(route.rule->characters.empty()||route.rule->MatchesCharacter(sc))specificCharKeys.insert(sc);
      }
    }else if(!route.rule->characters.empty()){
      for(const auto& ch:route.rule->characters){
        const auto shortKey=EiemControlProgram::FaceRule::ShortCharacter(
            EiemControlProgram::FaceRule::NormalizeCharacter(ch));
        if(shortKey.empty())continue;
        specificCharKeys.insert(shortKey);
      }
    }else{
      state.globalBonePosesAllChars.push_back(route);
    }
  }
  for(const auto& shortKey:specificCharKeys){
    auto& bucket=state.globalBonePosesByShortChar[shortKey];
    for(const auto& route:state.globalBonePoses){
      if(route.rule&&route.MatchesCharacter(shortKey))bucket.push_back(route);
    }
  }
  std::stable_sort(state.globalFaceRules.begin(),state.globalFaceRules.end(),byPriority);
  std::stable_sort(state.renderRules.dissolves.begin(),state.renderRules.dissolves.end(),byPriority);
  const auto& groups=*state.panelSnapshot->characters;
  state.character.clear();
  if(groups.count(selectedCharacter)&&controlGraph&&!controlGraph->empty())state.character=selectedCharacter;
  else state.character=EiemCharacterMods::DefaultGroup(groups);
  state.panelSnapshot->character=state.character;
  state.panelSnapshot->displayNames=SharedDisplayNames();
  if(collectLiveCharacters)state.panelSnapshot->liveCharacters=collectLiveCharacters();
  state.panelSnapshot->keySwitchEnabled=state.keySwitchEnabled;
  state.panelSnapshot->customGuiEnabled=state.customGuiEnabled;
  state.panelSnapshot->values=state.variables;
  state.effectiveErrors.clear();
  for(const auto& p:*state.graph){
    auto& row=state.panelSnapshot->playback[p.id];
    auto values=state.variables.at(p.id);
    for(const auto& v:state.animations.at(p.id).output)values[v.first]=v.second;
    state.stageEngine.OverlayStageScalars(p,state.animations.at(p.id),values);
    if(p.program)try{
      values=EiemControlProgram::Evaluate(*p.program,std::move(values),RuntimePointer::LookupCallback,nullptr);
    }catch(const std::exception& e){
      Log("[CONTROL-PROGRAM-GAP] mod=%s phase=prepare reason=%s",p.id.c_str(),e.what());
      state.effectiveErrors[p.id]=e.what();
      row.error=e.what();
      values=state.variables.at(p.id);
    }
    row.effective=values;
    state.effective[p.id]=std::move(values);
  }
  ComputeGlobalBonePoseNonCustomFlags(
      state.globalBonePoses,
      [&](const std::string& id)->const EiemVariables*{
        auto it=state.effective.find(id);
        return it!=state.effective.end()?&it->second:nullptr;
      },
      state.anyGlobalBonePoseRunsOutsideCustomAnim,
      state.anyGlobalBonePoseAllCharsRunsOutsideCustomAnim,
      state.globalBonePoseNonCustomShortChars);
  state.panelSnapshot->stageGlobal=state.stageEngine.global;
  state.panelSnapshot->stagePrefs=state.stageEngine.packagePrefs;
  state.panelSnapshot->stageDraft=state.stageEngine.draft;
  state.panelSnapshot->stageChoices=state.stageEngine.choices;
  state.panelSnapshot->stageSessions=state.stageEngine.sessions;
  AnimationSnapshot(*state.panelSnapshot,state.animations);
}
void CopyPanelEffective(EiemControlPanel::Snapshot::Playback& row,const std::string& id){
  row.effective=EffectiveValues(id);
  for(const auto* errors:{&animationErrors,&effectiveErrors,&programErrors}){
    if(auto it=errors->find(id);it!=errors->end()){row.error=it->second;break;}
  }
}
void ResetPanelPlayback() noexcept {
  dirtyPanelPlayback.clear();
  dirtyPanelStageClocks=false;
  lastPanelPlayback=GetTickCount64();
}
void PublishPanelPlayback(bool immediate=false,bool stageClocksChanged=false){
  dirtyPanelStageClocks|=stageClocksChanged;
  if(dirtyPanelPlayback.empty()&&!dirtyPanelStageClocks)return;
  const auto now=GetTickCount64();
  if(!immediate&&(!panel.Visible()||now-lastPanelPlayback<50))return;
  auto view=panel.Read();
  if(!view||view->graph!=controlGraph)return;
  auto previous=panel.ReadPlayback(view);
  auto update=previous?std::make_shared<EiemControlPanel::PlaybackUpdate>(*previous):
                       std::make_shared<EiemControlPanel::PlaybackUpdate>();
  update->base=std::move(view);
  for(auto index:dirtyPanelPlayback){
    const auto& pkg=controlGraph->at(index);
    auto row=std::make_shared<EiemControlPanel::Snapshot::Playback>();
    CopyPanelEffective(*row,pkg.id);
    CopyPanelPlayback(*row,pkg,animations.at(pkg.id));
    update->rows.insert_or_assign(pkg.id,std::move(row));
  }
  if(dirtyPanelStageClocks){
    auto clocks=std::make_shared<EiemControlPanel::Snapshot::StageSessionClocks>();
    stageEngine.FillClockSnapshot(*clocks);
    update->stageSessionClocks=std::move(clocks);
  }
  panel.PublishPlayback(std::move(update));
  ResetPanelPlayback();
}
#ifndef EIEM_RUNTIME_CONTROLS_TYPES_DEFINED
void PublishPanel(bool immediate=true) {
#else
void PublishPanel(bool immediate) {
#endif
  const auto now=GetTickCount64();
  if(!immediate){
    if(!panel.Visible()){panelSnapshotDirty=true;return;}
    if(now-lastPanelPublish<33){panelSnapshotDirty=true;return;}
  }
  panelSnapshotDirty=false;
  lastPanelPublish=now;
  auto view=std::make_shared<EiemControlPanel::Snapshot>();
  view->revision=revision;view->scope=scopeRevision;view->character=selectedCharacter;
  view->keySwitchEnabled=keySwitchEnabled;view->graph=controlGraph;view->values=variables;
  view->characters=characterGroups;view->boundAnimations=boundAnimations;
  view->customGuiEnabled=customGuiEnabled;
  view->stageGlobal=stageEngine.global;
  view->stagePrefs=stageEngine.packagePrefs;
  view->stageDraft=stageEngine.draft;
  view->stageChoices=stageEngine.choices;
  view->stageSessions=stageEngine.sessions;
  view->displayNames=SharedDisplayNames();
  if(collectLiveCharacters)view->liveCharacters=collectLiveCharacters();
  if(controlGraph)for(const auto& p:*controlGraph)CopyPanelEffective(view->playback[p.id],p.id);
  AnimationSnapshot(*view,animations);
  panel.Publish(std::move(view));
  ResetPanelPlayback();
}
bool Down(const EiemKeyChord& key) {
  return EiemShortcutInput::Down(key.vk) &&
    (!key.modifiers||(EiemShortcutInput::Modifiers(key)&key.modifiers)==key.modifiers);
}
bool ShortcutDown(const EiemKeyChord& key) {
  return EiemShortcutInput::Down(key.vk)&&EiemKeyChordMatches(key,EiemShortcutInput::Modifiers(key));
}
bool AnimationKeyDown(const EiemKeyChord& key,bool (*sample)(const EiemKeyChord&)){
  return sample==Down?ShortcutDown(key):sample(key);
}
bool IsValidStageSlotSource(const EiemControlProgram::Program::ActorSlot& slot,
                            const std::string& rawSource,std::string& normalized) {
  return EiemAnim::AnimTimelineEngine::IsValidStageSlotSource(slot,rawSource,normalized);
}
EiemEntryPreferences::StageState BuildStagePreferences(const Package& p) {
  EiemEntryPreferences::StageState st;
  if(!EiemEntryPreferences::HasStageFeatures(p))return st;
  bool hasCam=false,hasAud=false;
  for(const auto& [id,clip]:p.shapeAnimations){
    if(clip.HasCamera())hasCam=true;
    if(clip.HasAudio())hasAud=true;
  }
  const bool hasStages=p.program&&std::any_of(p.program->stages.begin(),p.program->stages.end(),
      [](const auto& kv){return !kv.second.global;});
  if(hasCam)st.camera=stageEngine.CameraEnabled(p.id);
  if(hasStages){
    st.mode=stageEngine.PackageIsReplaceMode(p.id)?"replace":"free";
    auto pIt=stageEngine.packagePrefs.find(p.id);
    st.follow=(pIt!=stageEngine.packagePrefs.end())?pIt->second.followMainActor:true;
    if(pIt!=stageEngine.packagePrefs.end()&&!pIt->second.selectedTimeline.empty())
      st.timeline=pIt->second.selectedTimeline;
  }
  if(hasAud){
    st.audio=stageEngine.AudioEnabled(p.id);
    st.audioVolume=stageEngine.AudioVolume(p.id);
  }
  if(p.program){
    for(const auto& [stageId,stage]:p.program->stages){
      if(stage.global)continue;
      for(const auto& slotId:stage.slots){
        const EiemAnim::StageDraftSlotKey dk{p.id,stageId,slotId};
        if(auto it=stageEngine.draft.slots.find(dk);it!=stageEngine.draft.slots.end()){
          if(!it->second.source.empty())st.draftSlots[{stageId,slotId}]=it->second.source;
          if(it->second.visible.has_value())st.draftVisible[{stageId,slotId}]=*it->second.visible;
        }
      }
      if(auto it=stageEngine.draft.defaultTransforms.find({p.id,stageId});
         it!=stageEngine.draft.defaultTransforms.end()&&!it->second.IsZero()){
        st.transforms[stageId]=it->second;
      }
    }
  }
  return st;
}
void CaptureStage(const std::string& packageId) {
  auto owner=controlOwners.find(packageId);
  if(owner==controlOwners.end()||!owner->second)return;
  const auto& p=*owner->second;
  if(!EiemEntryPreferences::HasStageFeatures(p))return;
  auto vIt=variables.find(packageId);
  if(vIt==variables.end())return;
  try{preferences.CaptureStage(p,vIt->second,BuildStagePreferences(p));}
  catch(const std::exception& e){Log("[CONTROL-STATE-GAP] stageCapture=%s reason=%s",packageId.c_str(),e.what());}
}
const EiemControlProgram::Program::Stage* FindStageDef(const std::string& package,const std::string& stageId) noexcept {
  if(stageId.empty())return nullptr;
  auto oIt=controlOwners.find(package);
  if(oIt==controlOwners.end()||!oIt->second||!oIt->second->program)return nullptr;
  if(auto it=oIt->second->program->stages.find(stageId);it!=oIt->second->program->stages.end())return &it->second;
  return nullptr;
}
void PreviewPreferences(State& state,const std::shared_ptr<const std::vector<Package>>& liveOverride=nullptr) {
  auto live=liveOverride?liveOverride:controlGraph;
  std::map<std::filesystem::path,std::string> liveRootToId;
  if(live)for(const auto& old:*live)liveRootToId.emplace(old.root,old.id);
  for(const auto& p:*state.graph) {
    bool changedOwner=false;
    if(auto it=liveRootToId.find(p.root);it!=liveRootToId.end()&&it->second!=p.id) changedOwner=true;
    try {
      auto full=preferences.PreviewFull(p,changedOwner);
      state.prefSeeds[p.id]=full;
      state.variables.at(p.id)=std::move(full.values);
      const auto& st=full.stage;
      auto& prefs=state.stageEngine.packagePrefs[p.id];
      if(st.mode){
        prefs.nextGroupMode=(*st.mode=="free")?EiemAnim::StageMode::Free:EiemAnim::StageMode::Replace;
        prefs.hasModeOverride=true;
        prefs.modeFromUser=true;
      }
      if(st.camera){
        prefs.cameraEnabled=*st.camera;
        prefs.hasCameraOverride=true;
      }
      if(st.follow&&(!st.mode||*st.mode!="free"||*st.follow))prefs.followMainActor=*st.follow;
      if(st.audio)prefs.audioEnabled=*st.audio;
      if(st.audioVolume)prefs.audioVolume=std::clamp(*st.audioVolume,0.0,2.0);
      if(p.program){
        if(st.timeline&&p.program->timelines.count(*st.timeline))prefs.selectedTimeline=*st.timeline;
        for(const auto& [k,src]:st.draftSlots){
          const auto& stageId=k.first;
          const auto& slotId=k.second;
          auto slotIt=p.program->actorSlots.find(slotId);
          if(slotIt==p.program->actorSlots.end())continue;
          std::string normalized;
          if(!IsValidStageSlotSource(slotIt->second,src,normalized))continue;
          if(stageId.empty()){
            // One-way migration from legacy bare slot.<slotId> entry: fill stages that contain this slot if absent.
            for(const auto& [stId,stage]:p.program->stages){
              if(stage.global)continue;
              if(std::find(stage.slots.begin(),stage.slots.end(),slotId)==stage.slots.end())continue;
              auto& slotEntry=state.stageEngine.draft.slots[{p.id,stId,slotId}];
              if(slotEntry.source.empty())slotEntry.source=normalized;
            }
          }else if(p.program->stages.count(stageId)){
            state.stageEngine.draft.slots[{p.id,stageId,slotId}].source=std::move(normalized);
          }
        }
        for(const auto& [k,vis]:st.draftVisible){
          if(!p.program->stages.count(k.first)||!p.program->actorSlots.count(k.second))continue;
          state.stageEngine.draft.slots[{p.id,k.first,k.second}].visible=vis;
        }
        for(const auto& [stageId,tf]:st.transforms){
          if(!p.program->stages.count(stageId)||tf.IsZero())continue;
          state.stageEngine.draft.defaultTransforms[{p.id,stageId}]=tf;
        }
      }
    }
    catch(const std::exception& e) {Log("[CONTROL-STATE-GAP] load=%s reason=%s usingDefaults=1",p.id.c_str(),e.what());}
  }
}
void PrepareAnimations(State& state,const Package& package) {
  auto& player=state.animations[package.id];player.Prepare(package);
  if(!player.trackOwners.empty()){
    auto exprTouchesTrack=[&](const EiemExpression* expr)->bool{
      if(!expr)return false;
      bool hit=false;
      expr->VisitNodes([&](const EiemExpression& n){
        if(!hit&&n.op==EiemExpression::Variable&&player.trackOwners.count(n.variable))hit=true;
      });
      return hit;
    };
    auto formulaTouchesTrack=[&](const EiemControlProgram::Formula& f)->bool{
      for(const auto& inp:f.inputs)if(player.trackOwners.count(inp))return true;
      return exprTouchesTrack(f.expression.get());
    };
    auto queryTouchesTrack=[&](const std::shared_ptr<const EiemRendererQuery::Expr>& expr)->bool{
      if(!expr)return false;
      for(const auto& p:expr->params)if(player.trackOwners.count(p))return true;
      return false;
    };
    bool touchesNonMaterial=false;
    for(const auto& [pid,part]:package.parts){
      if(exprTouchesTrack(part.visible.get())){touchesNonMaterial=true;break;}
      for(const auto& [ch,var]:part.shapes)if(player.trackOwners.count(var)){touchesNonMaterial=true;break;}
      if(touchesNonMaterial)break;
      for(const auto& [ch,var]:part.sourceShapes)if(player.trackOwners.count(var)){touchesNonMaterial=true;break;}
      if(touchesNonMaterial)break;
    }
    if(!touchesNonMaterial){
      for(const auto& [eid,eff]:package.effects){
        if(!eff.variable.empty()&&player.trackOwners.count(eff.variable)){touchesNonMaterial=true;break;}
      }
    }
    if(!touchesNonMaterial&&package.program){
      const auto& prog=*package.program;
      for(const auto& [var,param]:prog.parameters){
        if(param.computed&&formulaTouchesTrack(param.computed)){touchesNonMaterial=true;break;}
      }
      if(!touchesNonMaterial)for(const auto& [var,evs]:prog.parameterEvents){
        if(player.trackOwners.count(var)&&!evs.empty()){touchesNonMaterial=true;break;}
      }
      if(!touchesNonMaterial)for(const auto& [pid,vis]:prog.partVisible){
        if(exprTouchesTrack(vis.get())){touchesNonMaterial=true;break;}
      }
      if(!touchesNonMaterial)for(const auto& b:prog.bindings){
        if(b.property.empty()&&formulaTouchesTrack(b.value)){touchesNonMaterial=true;break;}
      }
      if(!touchesNonMaterial)for(const auto& rr:prog.rendererRules){
        if(queryTouchesTrack(rr.whereExpr)||queryTouchesTrack(rr.whenExpr)||queryTouchesTrack(rr.valueExpr)){touchesNonMaterial=true;break;}
        for(const auto& act:rr.actions)if(queryTouchesTrack(act.valueExpr)){touchesNonMaterial=true;break;}
        if(touchesNonMaterial)break;
      }
      if(!touchesNonMaterial)for(const auto& sr:prog.surfaces){
        if(exprTouchesTrack(sr.enabled.get())||exprTouchesTrack(sr.value.get())){touchesNonMaterial=true;break;}
      }
      if(!touchesNonMaterial)for(const auto& dr:prog.dissolves){
        if(exprTouchesTrack(dr.enabled.get())){touchesNonMaterial=true;break;}
      }
      if(!touchesNonMaterial)for(const auto& gc:prog.globalCloths){
        if(exprTouchesTrack(gc.enabled.get())||exprTouchesTrack(gc.blend.get())){touchesNonMaterial=true;break;}
      }
      if(!touchesNonMaterial)for(const auto& fr:prog.faceRules){
        if(exprTouchesTrack(fr.enabled.get())||formulaTouchesTrack(fr.value)){touchesNonMaterial=true;break;}
      }
      if(!touchesNonMaterial)for(const auto& bp:prog.bonePoses){
        for(const auto& pn:bp.parameters)if(player.trackOwners.count(pn)){touchesNonMaterial=true;break;}
        if(touchesNonMaterial)break;
      }
      if(!touchesNonMaterial)for(const auto& gb:prog.globalBonePoses){
        for(const auto& pn:gb.parameters)if(player.trackOwners.count(pn)){touchesNonMaterial=true;break;}
        if(touchesNonMaterial)break;
      }
      if(!touchesNonMaterial)for(const auto& [apid,ap]:prog.actorPrefabs){
        if(exprTouchesTrack(ap.visible.get())){touchesNonMaterial=true;break;}
      }
      if(!touchesNonMaterial)for(const auto& [asid,as]:prog.actorSlots){
        if(exprTouchesTrack(as.visible.get())){touchesNonMaterial=true;break;}
      }
    }
    if(!touchesNonMaterial)state.materialOnlyAnimPackages.insert(package.id);
  }
}
void InitPackageStageDefaults(State& state,const Package& package) {
  auto& prefs=state.stageEngine.packagePrefs[package.id];
  prefs={};
  // Thread-safe defaults during worker-thread Prepare(); main-thread MergeLive applies live stageEngine.global defaults.
  prefs.cameraEnabled=true;
  prefs.hasCameraOverride=false;
  prefs.nextGroupMode=EiemAnim::StageMode::Replace;
  prefs.hasModeOverride=false;
  prefs.modeFromUser=false;
  prefs.followMainActor=true;
  prefs.audioEnabled=true;
  prefs.audioVolume=1.0;
  if(package.program){
    for(const auto& [stageId,stage]:package.program->stages){
      if(!stage.global){
        prefs.nextGroupMode=(stage.mode==EiemControlProgram::Program::Stage::Mode::Free)
            ?EiemAnim::StageMode::Free:EiemAnim::StageMode::Replace;
        prefs.hasModeOverride=true;
        prefs.modeFromUser=false;
        break;
      }
    }
    if(!package.program->timelines.empty())
      prefs.selectedTimeline=package.program->timelines.begin()->first;
  }
}
State Prepare(const std::shared_ptr<const std::vector<Package>>& graph,const EiemGlobalConfig& config,
              bool buildPanel=true,const std::shared_ptr<const std::vector<Package>>& liveOverride=nullptr,
              const std::set<std::string>& disabledAppearance={}) {
  Require(bool(graph),"runtime control graph unavailable");
  State state;state.graph=graph;state.disabledAppearanceMods=disabledAppearance;
  for (const auto& package:*graph) {
    auto validateKey=[&](const EiemKeyChord& key){Require(!EiemShortcutOverlapsGlobal(key,config.reload)&&!EiemShortcutOverlapsGlobal(key,config.gui),"Mod shortcut overlaps a global shortcut: "+package.id);};
    for(const auto& key:package.bindings)validateKey(key.key);
    for(const auto& clip:package.shapeAnimations)validateKey(clip.second.key);
    if(package.program)
      for(const auto& event:package.program->events){validateKey(event.key);state.held[package.id+"/"+event.id]=false;}
    InitPackageStageDefaults(state,package);
    state.variables[package.id]=package.defaults;state.keys[package.id]=package.bindings;
    state.keySwitchEnabled[package.id]=keySettings.Preview(package);
    if(!package.customGui.script.empty())state.customGuiEnabled[package.id]=keySettings.Preview(package,true);
    PrepareAnimations(state,package);
    for(const auto& rule:package.rules) if(!rule.second.skip)
      for(const auto& target:rule.second.targets) {
        for(const auto& partId:rule.second.parts) {
        const auto& part=package.parts.at(partId);
        if(part.mesh.empty()){
          auto marker=RuntimePartName(package,partId,target.second);
          Spec spec{package.id,partId,marker};
          spec.gameSkeleton=part.gameSkeleton;
          spec.sourceShapes=part.sourceShapes;
          spec.target=target.second;
          spec.animationAnchor=true;
          Require(state.specs.emplace(marker,std::move(spec)).second,"animation binding provenance collision");
          continue;
        }
        const auto& mesh=package.meshes.at(part.mesh);
        if(!part.additive)state.primaryMeshNames.insert(target.second.asset);
        for(const auto& marker:{RuntimePartName(package,partId,target.second),LegacyRuntimePartName(package,partId,target.second)}) {
          Spec spec{package.id,partId,marker,mesh.resource,mesh.vertices,mesh.shapes,part.shapes,part.visible};
          spec.material=part.material;spec.skeleton=mesh.skeleton;
          spec.afterimage=part.afterimage;
          spec.gameSkeleton=part.gameSkeleton;
          spec.sourceShapes=part.sourceShapes;
          spec.additive=part.additive;
          spec.target=target.second;
          spec.scopedMaterial=part.materialScope==MaterialScope::Visible||part.materialScope==MaterialScope::Shadows;
          Require(state.specs.emplace(marker,std::move(spec)).second,"runtime part provenance collision");
        }
        }
        if(auto group=EiemMaterialSwitch::Plan(package,rule.second,target.second)){
          auto marker=RuntimePartName(package,group->primary,target.second);
          auto spec=state.specs.at(marker);
          spec.marker=EiemMaterialSwitch::Marker(marker);
          spec.materialSwitch=std::make_shared<const EiemMaterialSwitch::Group>(std::move(*group));
          auto switchMarker=spec.marker;
          Require(state.specs.emplace(std::move(switchMarker),std::move(spec)).second,"material switch provenance collision");
        }
      }
  }
  if(!state.stageEngine.global.audioUiOverride){
    state.stageEngine.global.audioMixMode=std::clamp(config.stageAudioMixMode,0,2);
    state.stageEngine.global.audioMaxDist=std::clamp(config.stageAudioMaxDist,5.0,60.0);
  }
  PreviewPreferences(state,liveOverride);if(buildPanel)PreparePanel(state);return state;
}
void ResolveGlobalStageTemplates(std::vector<Package>& packages) {
  std::vector<EiemRigProfile::Rule> globalRigProfiles;
  std::map<std::string,EiemControlProgram::Program::ActorPrefab> globalActorPrefabs;
  std::map<std::string,EiemControlProgram::Program::ActorSlot> globalActorSlots;
  std::map<std::string,EiemControlProgram::Program::Stage> globalStages;
  std::map<std::string,EiemControlProgram::Program::AnchorDef> globalAnchors;
  // Sort provider pointers deterministically by (DeclaredId, relative folder name) so global template
  // precedence never depends on filesystem directory enumeration order or absolute-path SHA256.
  std::vector<const Package*> ordered;
  ordered.reserve(packages.size());
  for(const auto& pkg:packages)if(pkg.program)ordered.push_back(&pkg);
  auto providerSortKey=[](const Package* p){
    return std::make_tuple(EiemDirectory::DeclaredId(*p), EiemFileIo::LowerInvariantUtf8Path(p->root.filename()), p->id);
  };
  std::sort(ordered.begin(),ordered.end(),[&](const Package* a,const Package* b){return providerSortKey(a)<providerSortKey(b);});
  // Validate optional [Mod] requires=... declarations against installed author IDs.
  std::set<std::string> installedDeclaredIds;
  for(const auto& pkg:packages)installedDeclaredIds.insert(EiemDirectory::DeclaredId(pkg));
  for(const auto& pkg:packages){
    for(const auto& reqId:pkg.requiresMods){
      if(!installedDeclaredIds.count(reqId)){
        Log("[MOD-REQUIRES-MISSING] mod=%s requires=%s hint=install or enable required Mod",
            EiemDirectory::DeclaredId(pkg).c_str(), reqId.c_str());
      }
    }
  }
  std::map<std::string,std::string> stageProvider,slotProvider,prefabProvider,anchorProvider;
  for(const Package* pkgPtr:ordered){
    const auto& pkg=*pkgPtr;
    for(const auto& rp:pkg.program->rigProfiles)if(rp.global)globalRigProfiles.push_back(rp);
    for(const auto& [id,ap]:pkg.program->actorPrefabs)if(ap.global){
      auto copy=ap;copy.sourcePackage=pkg.id;
      if(!globalActorPrefabs.try_emplace(id,std::move(copy)).second)
        Log("[STAGE-TEMPLATE-COLLISION] kind=ActorPrefab id=%s kept=%s ignored=%s",id.c_str(),prefabProvider[id].c_str(),pkg.id.c_str());
      else prefabProvider[id]=pkg.id;
    }
    for(const auto& [id,sl]:pkg.program->actorSlots)if(sl.global){
      if(!globalActorSlots.try_emplace(id,sl).second)
        Log("[STAGE-TEMPLATE-COLLISION] kind=ActorSlot id=%s kept=%s ignored=%s",id.c_str(),slotProvider[id].c_str(),pkg.id.c_str());
      else slotProvider[id]=pkg.id;
    }
    for(const auto& [id,st]:pkg.program->stages)if(st.global){
      if(!globalStages.try_emplace(id,st).second)
        Log("[STAGE-TEMPLATE-COLLISION] kind=Stage id=%s kept=%s ignored=%s",id.c_str(),stageProvider[id].c_str(),pkg.id.c_str());
      else stageProvider[id]=pkg.id;
    }
    for(const auto& [id,an]:pkg.program->anchors)if(an.global){
      if(!globalAnchors.try_emplace(id,an).second)
        Log("[STAGE-TEMPLATE-COLLISION] kind=Anchor id=%s kept=%s ignored=%s",id.c_str(),anchorProvider[id].c_str(),pkg.id.c_str());
      else anchorProvider[id]=pkg.id;
    }
  }
  const bool hasAnyGlobal=!globalRigProfiles.empty()||!globalActorPrefabs.empty()||!globalActorSlots.empty()||!globalStages.empty()||!globalAnchors.empty();
  const bool hasAnyExternal=std::any_of(packages.begin(),packages.end(),[](const Package& p){
    return p.program&&(!p.program->externalStages.empty()||!p.program->externalActorSlots.empty()||!p.program->externalActorPrefabs.empty());
  });
  if(!hasAnyGlobal&&!hasAnyExternal)return;
  std::stable_sort(globalRigProfiles.begin(),globalRigProfiles.end(),[](const auto& a,const auto& b){
    return std::tie(b.priority,a.order)<std::tie(a.priority,b.order);
  });
  for(auto& pkg:packages){
    if(!pkg.program)continue;
    const auto& src=*pkg.program;
    const bool wantsProfiles=src.usesGlobalRigProfiles||(src.rigProfiles.empty()&&(!src.variants.empty()||!src.stages.empty()||!src.externalStages.empty()));
    const bool wantsStages=!src.externalStages.empty()||!src.externalActorSlots.empty();
    const bool wantsPrefabs=!globalActorPrefabs.empty()&&(wantsStages||!src.externalActorPrefabs.empty()||!src.stages.empty()||!src.actorSlots.empty());
    const bool wantsAnchors=!globalAnchors.empty()&&!src.contacts.empty();
    const bool hasMissingExternal=!src.externalStages.empty()||!src.externalActorSlots.empty()||!src.externalActorPrefabs.empty();
    if(!wantsProfiles&&!wantsStages&&!wantsPrefabs&&!wantsAnchors&&!hasMissingExternal)continue;
    // Skip copying global templates onto the global provider itself when it has no local timelines/variants.
    const bool isPureGlobalProvider=src.timelines.empty()&&src.variants.empty()&&src.externalStages.empty()&&
      src.externalActorSlots.empty()&&
      std::all_of(src.stages.begin(),src.stages.end(),[](const auto& kv){return kv.second.global;})&&
      std::all_of(src.actorSlots.begin(),src.actorSlots.end(),[](const auto& kv){return kv.second.global;});
    if(isPureGlobalProvider)continue;

    auto cloned=std::make_shared<EiemControlProgram::Program>(src);
    bool modified=false;
    if(wantsProfiles&&!globalRigProfiles.empty()){
      std::set<std::string> localKeys;
      for(const auto& rp:cloned->rigProfiles)localKeys.insert(EiemRigProfile::NormalizeKey(rp.name));
      for(auto rp:globalRigProfiles){
        const auto k=EiemRigProfile::NormalizeKey(rp.name);
        if(localKeys.insert(k).second){
          rp.global=false;
          rp.order=cloned->rigProfiles.size();
          cloned->rigProfiles.push_back(std::move(rp));
          modified=true;
        }
      }
      if(modified){
        std::stable_sort(cloned->rigProfiles.begin(),cloned->rigProfiles.end(),[](const auto& a,const auto& b){
          return std::tie(b.priority,a.order)<std::tie(a.priority,b.order);
        });
      }
    }
    if(wantsPrefabs){
      for(const auto& [id,ap]:globalActorPrefabs){
        if(!cloned->actorPrefabs.count(id)){
          auto copy=ap;copy.global=false;
          cloned->actorPrefabs.emplace(id,std::move(copy));
          modified=true;
        }
      }
    }
    for(const auto& prefabId:cloned->externalActorPrefabs){
      if(!cloned->actorPrefabs.count(prefabId)){
        Log("[STAGE-GLOBAL-MISSING] mod=%s prefab=%s hint=enable a global stage template logic Mod",
            EiemDirectory::DeclaredId(pkg).c_str(), prefabId.c_str());
      }
    }
    if(wantsAnchors){
      for(const auto& [id,an]:globalAnchors){
        if(!cloned->anchors.count(id)){
          auto copy=an;copy.global=false;
          cloned->anchors.emplace(id,std::move(copy));
          modified=true;
        }
      }
    }
    std::set<std::string> neededSlots=cloned->externalActorSlots;
    for(const auto& stageId:cloned->externalStages){
      if(cloned->stages.count(stageId))continue;
      if(auto it=globalStages.find(stageId);it!=globalStages.end()){
        auto copy=it->second;copy.global=false;
        for(const auto& sId:copy.slots)neededSlots.insert(sId);
        if(copy.anchor.rfind("ActorSlot",0)==0)neededSlots.insert(copy.anchor);
        cloned->stages.emplace(stageId,std::move(copy));
        modified=true;
      }else{
        Log("[STAGE-GLOBAL-MISSING] mod=%s stage=%s hint=enable a global stage template logic Mod",pkg.id.c_str(),stageId.c_str());
      }
    }
    for(const auto& slotId:neededSlots){
      if(cloned->actorSlots.count(slotId))continue;
      if(auto it=globalActorSlots.find(slotId);it!=globalActorSlots.end()){
        auto copy=it->second;copy.global=false;
        cloned->actorSlots.emplace(slotId,std::move(copy));
        modified=true;
      }else{
        Log("[STAGE-GLOBAL-MISSING] mod=%s slot=%s hint=enable a global stage template logic Mod",pkg.id.c_str(),slotId.c_str());
      }
    }
    if(modified){
      // Fill default labels on UI actor_picker nodes that referenced inherited ActorSlots.
      for(auto& [uiId,ui]:cloned->ui){
        if(ui.type=="actor_picker"&&ui.label==ui.id&&cloned->actorSlots.count(ui.slot))
          ui.label=cloned->actorSlots.at(ui.slot).label;
      }
      pkg.program=std::move(cloned);
    }
  }
}
std::shared_ptr<const std::vector<Package>> InstalledGraph(
    const std::shared_ptr<const std::vector<Package>>& models,
    const std::shared_ptr<const std::vector<Package>>& standalone) {
  Require(bool(models),"runtime model control graph unavailable");
  auto graph=std::make_shared<std::vector<Package>>(*models);
  if(standalone)graph->insert(graph->end(),standalone->begin(),standalone->end());
  std::set<std::string> ids;
  for(const auto& package:*graph)Require(ids.insert(package.id).second,"runtime installed Mod id collision: "+package.id);
  ResolveGlobalStageTemplates(*graph);
  return graph;
}
#ifndef EIEM_RUNTIME_CONTROLS_TYPES_DEFINED
State PrepareInstalled(const std::shared_ptr<const std::vector<Package>>& models,
    const std::shared_ptr<const std::vector<Package>>& standalone,const EiemGlobalConfig& config,
    bool buildPanel=true,const std::shared_ptr<const std::vector<Package>>& liveOverride=nullptr,
    const std::set<std::string>& disabledAppearance={}) {
#else
State PrepareInstalled(const std::shared_ptr<const std::vector<Package>>& models,
    const std::shared_ptr<const std::vector<Package>>& standalone,const EiemGlobalConfig& config,
    bool buildPanel,const std::shared_ptr<const std::vector<Package>>& liveOverride,
    const std::set<std::string>& disabledAppearance) {
#endif
  return Prepare(InstalledGraph(models,standalone),config,buildPanel,liveOverride,disabledAppearance);
}
void Swap(State& state) noexcept {
  specs.swap(state.specs);variables.swap(state.variables);keys.swap(state.keys);animations.swap(state.animations);
  primaryMeshNames.swap(state.primaryMeshNames);
  held.swap(state.held);controlGraph.swap(state.graph);
  if(controlGraph&&!state.prefSeeds.empty()){
    for(const auto& p:*controlGraph){
      if(auto it=state.prefSeeds.find(p.id);it!=state.prefSeeds.end()){
        try{preferences.SeedEntry(p,it->second);}catch(...){}
      }
    }
  }
  disabledAppearanceMods.swap(state.disabledAppearanceMods);
  animationKeys.swap(state.animationKeys);animationPackages.swap(state.animationPackages);
  unsigned inputFeatures=0;
  if(controlGraph)for(const auto& package:*controlGraph) {
    inputFeatures|=EiemShortcutInput::FeatureFor(package.customGui.key.vk);
    for(const auto& key:package.bindings) inputFeatures|=EiemShortcutInput::FeatureFor(key.key.vk);
    for(const auto& clip:package.shapeAnimations) inputFeatures|=EiemShortcutInput::FeatureFor(clip.second.key.vk);
    if(package.program)for(const auto& event:package.program->events)
      inputFeatures|=EiemShortcutInput::FeatureFor(event.key.vk);
  }
  anyPointerConsumer=state.anyPointerConsumer;
  anyPointerUsesWheel=state.anyPointerUsesWheel;
  anyPointerUsesOverUi=state.anyPointerUsesOverUi;
  anySpringConsumer=state.anySpringConsumer;
  anyLookAtMouseConsumer=state.anyLookAtMouseConsumer;
  if(anyPointerUsesWheel)inputFeatures|=EiemShortcutInput::MouseWheel;
  EiemShortcutInput::modFeatures.store(inputFeatures,std::memory_order_relaxed);
  std::set<std::string> restoredSpringPkgs;
  {
    std::map<std::string,std::map<std::string,std::pair<double,double>>> nextSprings;
    if(controlGraph)for(const auto& p:*controlGraph){
      if(disabledAppearanceMods.count(p.id)||!p.program||p.program->springs.empty())continue;
      auto& pkgDst=nextSprings[p.id];
      auto prevPkg=springStates.find(p.id);
      for(const auto& sp:p.program->springs){
        if(prevPkg!=springStates.end()){
          if(auto prevVar=prevPkg->second.find(sp.variable);prevVar!=prevPkg->second.end()){
            const double clamped=std::clamp(prevVar->second.first,sp.minimum,sp.maximum);
            pkgDst[sp.variable]={clamped,prevVar->second.second};
            if(auto vIt=variables.find(p.id);vIt!=variables.end()){
              if(vIt->second[sp.variable]!=clamped){
                vIt->second[sp.variable]=clamped;
                restoredSpringPkgs.insert(p.id);
              }
            }
            continue;
          }
        }
        pkgDst[sp.variable]={sp.initial,0.0};
        if(auto vIt=variables.find(p.id);vIt!=variables.end()){
          if(vIt->second[sp.variable]!=sp.initial){
            vIt->second[sp.variable]=sp.initial;
            restoredSpringPkgs.insert(p.id);
          }
        }
      }
    }
    springStates.swap(nextSprings);
  }
  std::swap(renderRules,state.renderRules);
  globalCloths.swap(state.globalCloths);
  globalClothOwners.swap(state.globalClothOwners);
  globalBonePoses.swap(state.globalBonePoses);
  globalBonePosesAllChars.swap(state.globalBonePosesAllChars);
  globalBonePosesByShortChar.swap(state.globalBonePosesByShortChar);
  globalBonePoseNonCustomShortChars.swap(state.globalBonePoseNonCustomShortChars);
  anyGlobalBonePoseRunsOutsideCustomAnim=state.anyGlobalBonePoseRunsOutsideCustomAnim;
  anyGlobalBonePoseAllCharsRunsOutsideCustomAnim=state.anyGlobalBonePoseAllCharsRunsOutsideCustomAnim;
  globalBonePoseOwners.swap(state.globalBonePoseOwners);
  ++globalBonePoseRevision;
  ++globalBonePoseNonCustomRevision;
  globalFaceRules.swap(state.globalFaceRules);
  modFaceRules.swap(state.modFaceRules);
  faceRuleOwners.swap(state.faceRuleOwners);
  hasFaceRules=state.hasFaceRules;
  hasMouseFaceRules=state.hasMouseFaceRules;
  hasInteractFaceRules=state.hasInteractFaceRules;
  ++faceRuleRevision;
  characterSurface=0;
  surfaceDirty=true;
  ++rendererRulesRevision;
  ++rendererRuleValuesRevision;
  dissolveRulesDirty=true;
  partTransitions.clear();
  materialTweens.clear();
  continuousChannels.swap(state.continuousChannels);
  selectedCharacter.swap(state.character);
  keySwitchEnabled.swap(state.keySwitchEnabled);customGuiEnabled.swap(state.customGuiEnabled);
  const bool preserveUiAudio=stageEngine.global.audioUiOverride;
  const int savedMix=stageEngine.global.audioMixMode;
  const double savedDist=stageEngine.global.audioMaxDist;
  const bool savedStandInCloth=stageEngine.global.standInClothEnabled;
  const bool savedDefCam=stageEngine.global.defaultCameraEnabled;
  const auto savedDefMode=stageEngine.global.defaultStageMode;
  std::swap(stageEngine,state.stageEngine);
  if(preserveUiAudio){
    stageEngine.global.audioUiOverride=true;
    stageEngine.global.audioMixMode=savedMix;
    stageEngine.global.audioMaxDist=savedDist;
  }
  stageEngine.global.standInClothEnabled=savedStandInCloth;
  stageEngine.global.defaultCameraEnabled=savedDefCam;
  stageEngine.global.defaultStageMode=savedDefMode;
  uiHold.clear();uiHoldPackage.clear();boundAnimations.clear();
  fastPollKeys.clear();fastPollEvents.clear();fastPollRevision=~uint64_t(0);
  ++revision;++scopeRevision;++valueRevision;++shapeValueRevision;
  // Reload invalidates every installed owner's output even when its saved
  // variables equal those of the old graph.
  state.shapeStateRevisions.clear();
  for(auto& [id,version]:state.stateRevisions){version=valueRevision;state.shapeStateRevisions[id]=shapeValueRevision;}
  for(auto& [id,version]:state.effectiveRevisions)version=restoredSpringPkgs.count(id)?0:valueRevision;
  effectiveValues.swap(state.effective);stateRevisions.swap(state.stateRevisions);effectiveRevisions.swap(state.effectiveRevisions);shapeStateRevisions.swap(state.shapeStateRevisions);materialOnlyAnimPackages.swap(state.materialOnlyAnimPackages);controlOwners.swap(state.owners);programErrors.clear();effectiveErrors.swap(state.effectiveErrors);animationErrors.clear();faceRuleErrors.clear();panelSnapshotDirty=false;
  PublishVisibilitySnapshot();
  if(state.panelSnapshot){
    state.panelSnapshot->stageGlobal=stageEngine.global;
    state.panelSnapshot->stageSessions=stageEngine.sessions;
  }
#if defined(EIEM_PANEL_TEST)
  effectiveEvaluations.clear();
#endif
  if(state.panelSnapshot) {
    characterGroups=state.panelSnapshot->characters;
    state.panelSnapshot->revision=revision;state.panelSnapshot->scope=scopeRevision;
    panel.Publish(std::move(state.panelSnapshot));
    ResetPanelPlayback();
  }
}
void LoadControls(const std::shared_ptr<const std::vector<Package>>& graph) {
  const auto curGen=DemandLoadingProbe::CurrentInstalledGeneration();
  auto next=PrepareInstalled(graph,DemandLoadingProbe::StandalonePackages(curGen),settings.Get(),true,nullptr,
                             DemandLoadingProbe::DisabledAppearanceMods(curGen));
  Swap(next);
}
#ifndef EIEM_RUNTIME_CONTROLS_TYPES_DEFINED
void MergeLive(State& next,bool (*sample)(const EiemKeyChord&)=Down,bool buildPanel=true) {
#else
void MergeLive(State& next,bool (*sample)(const EiemKeyChord&),bool buildPanel) {
#endif
  Require(bool(next.graph) && sample,"reload controls candidate missing");
  std::unordered_map<std::string,const Package*> prevById;
  if(controlGraph){
    prevById.reserve(controlGraph->size());
    for(const auto& old:*controlGraph)prevById.emplace(old.id,&old);
  }
  for(const auto& p:*next.graph) {
    next.keySwitchEnabled[p.id]=keySettings.Preview(p);
    if(!p.customGui.script.empty())next.customGuiEnabled[p.id]=keySettings.Preview(p,true);
    const Package* previous=nullptr;
    if(auto prevIt=prevById.find(p.id);prevIt!=prevById.end()&&prevIt->second->root==p.root) previous=prevIt->second;
    auto oldValues=variables.find(p.id);
    // Retain actual runtime edits, not an untouched default from the previous
    // author generation. This applies to every retained variable, including
    // animation speed, without giving a channel its own reload policy.
    auto retained=[&](const std::string& name,double value){
      auto before=previous->defaults.find(name);
      return before!=previous->defaults.end()&&value==before->second?p.defaults.at(name):value;
    };
    for(const auto& name:p.persistent) if(previous && previous->persistent.count(name) && oldValues!=variables.end() && oldValues->second.count(name)) {
      if(p.program&&p.program->parameters.count(name))continue;
      double value=retained(name,oldValues->second.at(name));
      try {EiemEntryPreferences::Validate(p,{{name,value}});next.variables.at(p.id).at(name)=value;}
      catch(const std::exception&) {next.variables.at(p.id).at(name)=p.defaults.at(name);Log("[ENTRY-RELOAD-VALUE] package=%s variable=%s invalidOldDomain=1 defaultUsed=1",p.id.c_str(),name.c_str());}
    }
    // A variable is the stable state identity. Section IDs and display labels
    // may change without resetting compatible values; readonly/type/range and
    // explicit reload=reset remain authoritative.
    if(p.program&&previous&&previous->program&&oldValues!=variables.end())for(const auto& row:p.program->parameters){const auto& d=row.second;auto old=previous->program->parameters.find(row.first);
      if(d.IsReadOnly())continue;
      next.variables.at(p.id).at(row.first)=p.defaults.at(row.first);
      if(!d.retain||old==previous->program->parameters.end()||old->second.IsReadOnly()||old->second.type!=d.type||!oldValues->second.count(row.first))continue;
      try{auto value=retained(row.first,oldValues->second.at(row.first));d.Validate(value);next.variables.at(p.id).at(row.first)=value;}catch(const std::exception&){}
    }
    for(const auto& key:p.bindings) next.held[p.id+"/"+key.id]=sample(key.key);
    if(previous&&animations.count(p.id)&&!next.disabledAppearanceMods.count(p.id))
      next.animations.at(p.id).RetainCompatible(p,*previous,animations.at(p.id));
    if(p.program){
      for(const auto& event:p.program->events)next.held[p.id+"/"+event.id]=sample(event.key);
    }
  }
  // Retain live Stage sessions, preferences, drafts, and global settings cleanly via AnimTimelineEngine::MergeLive.
  {
    EiemAnim::AnimTimelineEngine merged=stageEngine;
    std::map<std::string,const Package*> prevMap;
    for(const auto& kv:prevById)prevMap.emplace(kv.first,kv.second);
    // Preserve freshly previewed defaults/prefs for brand-new packages not in live stageEngine.
    for(const auto& p:*next.graph){
      const bool hadPrev=prevById.count(p.id)&&prevById.at(p.id)->root==p.root;
      if(!hadPrev||!merged.packagePrefs.count(p.id)){
        if(auto it=next.stageEngine.packagePrefs.find(p.id);it!=next.stageEngine.packagePrefs.end()){
          auto pref=it->second;
          if(!pref.hasCameraOverride)pref.cameraEnabled=merged.global.defaultCameraEnabled;
          if(!pref.hasModeOverride)pref.nextGroupMode=merged.global.defaultStageMode;
          merged.packagePrefs[p.id]=std::move(pref);
        }
      }
      if(!hadPrev){
        for(const auto& [dk,dv]:next.stageEngine.draft.slots)
          if(dk.package==p.id)merged.draft.slots[dk]=dv;
        for(const auto& [sk,tf]:next.stageEngine.draft.defaultTransforms)
          if(sk.package==p.id)merged.draft.defaultTransforms[sk]=tf;
      }
    }
    merged.MergeLive(*next.graph,prevMap);
    next.stageEngine=std::move(merged);
  }
  if(buildPanel)PreparePanel(next);
  for(auto& binding:next.animationKeys)binding.held=AnimationKeyDown(binding.chord,sample);
}
double Advance(const Binding& key,double value,double elapsed) {
  if(key.type=="hold") return EiemShapeSnapshot::Advance(value,key.values.front(),key.speed,elapsed);
  if(key.type=="press") return key.values.front();
  auto it=std::find(key.values.begin(),key.values.end(),value);
  return it==key.values.end() || ++it==key.values.end()?key.values.front():*it;
}
void Capture(const std::set<std::string>& changed) {
  if(controlGraph) for(const auto& p:*controlGraph) if(changed.count(p.id)) {
    if(EiemEntryPreferences::HasStageFeatures(p))
      preferences.CaptureStage(p,variables.at(p.id),BuildStagePreferences(p));
    else
      preferences.Capture(p,variables.at(p.id));
    if(variables.count(p.id))EffectiveValues(p.id);
  }
  if(!changed.empty())PublishVisibilitySnapshot();
}
inline void RefreshGlobalBonePoseNonCustomFlags() noexcept {
  bool nextAny=false,nextAll=false;
  std::unordered_set<std::string> nextShort;
  ComputeGlobalBonePoseNonCustomFlags(
      globalBonePoses,
      [](const std::string& id)->const EiemVariables*{
        if(!variables.count(id))return nullptr;
        return &EffectiveValues(id);
      },
      nextAny,nextAll,nextShort);
  if(nextAny!=anyGlobalBonePoseRunsOutsideCustomAnim||
     nextAll!=anyGlobalBonePoseAllCharsRunsOutsideCustomAnim||
     nextShort!=globalBonePoseNonCustomShortChars){
    anyGlobalBonePoseRunsOutsideCustomAnim=nextAny;
    anyGlobalBonePoseAllCharsRunsOutsideCustomAnim=nextAll;
    globalBonePoseNonCustomShortChars.swap(nextShort);
    ++globalBonePoseNonCustomRevision;
  }
}
void ChangedMaterialAnimation(const std::string& package){
  stateRevisions[package]=++valueRevision;
}
void MarkDirtyRendererRulePackage(const std::string& package) noexcept {
  if(renderRules.rendererRuleOwners.count(package)){
    renderRules.dirtyRuleValuePackages.insert(package);
    ++renderRules.dirtyRuleValuePkgRevision;
  }
}
void ChangedFromSpring(const std::string& package){
  stateRevisions[package]=++valueRevision;
  shapeStateRevisions[package]=++shapeValueRevision;
  if(globalClothOwners.count(package))++globalClothRevision;
  if(globalBonePoseOwners.count(package)){
    ++globalBonePoseRevision;
    RefreshGlobalBonePoseNonCustomFlags();
  }
  if(faceRuleOwners.count(package))++faceRuleRevision;
  if(!surfaceDirty&&renderRules.surfaceOwners.count(package))surfaceDirty=true;
  MarkDirtyRendererRulePackage(package);
  if(!dissolveRulesDirty&&renderRules.conditionalDissolveOwners.count(package))dissolveRulesDirty=true;
}
void Changed(const std::string& package){
  stateRevisions[package]=++valueRevision;
  shapeStateRevisions[package]=++shapeValueRevision;
  if(globalClothOwners.count(package))++globalClothRevision;
  if(globalBonePoseOwners.count(package)){
    ++globalBonePoseRevision;
    RefreshGlobalBonePoseNonCustomFlags();
  }
  if(faceRuleOwners.count(package))++faceRuleRevision;
  if(!surfaceDirty&&(renderRules.surfaceOwners.count(package)||renderRules.rendererRuleOwners.count(package)))surfaceDirty=true;
  if(renderRules.rendererRuleOwners.count(package))++rendererRuleValuesRevision;
  if(!dissolveRulesDirty&&renderRules.conditionalDissolveOwners.count(package))dissolveRulesDirty=true;
}
using PlaybackCommand=std::pair<EiemControlProgram::Instruction::Op,std::string>;
struct QueuedParameterEvent {
  const EiemControlProgram::ParameterEvent* subscription;
  EiemControlProgram::ParameterChange change;
};
using ParameterEvents=std::vector<QueuedParameterEvent>;
template<class Update> bool ObservePartVisibility(const Package&,const std::string&,EventSource,Update);
bool ExecuteActiveStageCommand(EiemControlProgram::Instruction::Op op,std::set<std::string>& changed);
bool ConfirmStagePlacement(EiemAnim::AnimSessionId sessionId);
EiemAnim::AnimSessionId CreateStageSessionForTimeline(const Package& pkg,const std::string& stageId,
                                                      const std::string& timelineId,bool syncToActive,
                                                      bool forcePlacementPreview=false);
// Every input submits a delta. Validate it before touching either base values
// or animation ownership; only a fully prepared candidate can become live.
bool CommitValues(const Package& p,const EiemVariables& updates,const std::vector<PlaybackCommand>& commands,
                  std::set<std::string>& changed,ParameterEvents* events,EventSource source){
  for(const auto& value:updates)if(p.program){auto d=p.program->parameters.find(value.first);
    Require(d==p.program->parameters.end()||!d->second.IsReadOnly(),"read-only parameter cannot be written: "+value.first);}
  EiemEntryPreferences::Validate(p,updates);
  auto& live=variables.at(p.id);bool different=false;
  for(const auto& value:updates)different|=live.at(value.first)!=value.second;
  auto& player=animations.at(p.id);bool playback=!commands.empty();
  for(const auto& value:updates){auto owners=player.trackOwners.find(value.first);if(owners!=player.trackOwners.end())
    for(const auto& id:owners->second)playback|=player.clips.at(id).playing;}
  std::unique_ptr<EiemShapeAnimation::Player> nextPlayer;
  std::vector<PlaybackCommand> stageSideEffects;
  struct AudioSideEffect {
    EiemControlProgram::Instruction::Op op = EiemControlProgram::Instruction::Play;
    std::string target;
    float volMult = 1.f;
    float pitchMult = 1.f;
    float fadeOut = -1.f;
  };
  std::vector<AudioSideEffect> audioSideEffects;
  auto parseAudioTarget = [](const std::string& raw, std::string& base, float& vol, float& pitch, float& fade) {
    vol = 1.f; pitch = 1.f; fade = -1.f;
    const auto q = raw.find('?');
    if (q == raw.npos) { base = raw; return; }
    base = raw.substr(0, q);
    size_t pos = q + 1;
    while (pos < raw.size()) {
      const auto amp = raw.find('&', pos);
      const auto tok = raw.substr(pos, amp == raw.npos ? raw.size() - pos : amp - pos);
      const auto eq = tok.find('=');
      if (eq != tok.npos && eq > 0 && eq + 1 < tok.size()) {
        const auto k = tok.substr(0, eq);
        const float v = std::strtof(tok.substr(eq + 1).c_str(), nullptr);
        if (std::isfinite(v)) {
          if (k == "volume") vol = std::clamp(v, 0.f, 2.f);
          else if (k == "pitch") pitch = std::clamp(v, 0.25f, 4.f);
          else if (k == "fade") fade = std::clamp(v, 0.f, 30.f);
        }
      }
      if (amp == raw.npos) break;
      pos = amp + 1;
    }
  };
  auto isStageTimeline=[&](const std::string& tlId)->bool{
    if(!p.program)return false;
    auto it=p.program->timelines.find(tlId);
    return it!=p.program->timelines.end()&&!it->second.stage.empty()&&p.program->stages.count(it->second.stage)!=0;
  };
  if(playback){nextPlayer=std::make_unique<EiemShapeAnimation::Player>(player);
    for(const auto& value:updates)nextPlayer->Manual(p,value.first);
    for(const auto& command:commands){
      using Instruction=EiemControlProgram::Instruction;
      if(command.first==Instruction::StopChannel){
        std::string ch; float v=1.f,pi=1.f,fd=-1.f;
        parseAudioTarget(command.second,ch,v,pi,fd);
        audioSideEffects.push_back({Instruction::StopChannel,std::move(ch),1.f,1.f,fd>=0.f?fd:0.f});
        continue;
      }
      if(command.first==Instruction::Gizmo||command.first==Instruction::ConfirmPlacement||
         command.first==Instruction::SnapGround||command.first==Instruction::Place||
         command.first==Instruction::TogglePlay||command.first==Instruction::NextAction||
         command.first==Instruction::PrevAction){
        if(command.second=="active"&&command.first!=Instruction::Place){
          stageSideEffects.push_back(command);
        }else if(command.first==Instruction::Place){
          Require(isStageTimeline(command.second),"place requires a Stage Timeline target: "+command.second);
          stageSideEffects.push_back(command);
        }else if(command.first==Instruction::ConfirmPlacement){
          Require(p.program&&p.program->stages.count(command.second),"confirm_placement requires a Stage target: "+command.second);
          stageSideEffects.push_back(command);
        }else if(command.first==Instruction::TogglePlay){
          if(isStageTimeline(command.second)||(p.program&&p.program->stages.count(command.second))){
            stageSideEffects.push_back(command);
          }else if(p.program&&p.program->timelines.count(command.second)){
            if(nextPlayer->TimelinePlaying(command.second)){
              if(nextPlayer->TimelinePaused(command.second))nextPlayer->PlayTimeline(p,command.second);
              else nextPlayer->PauseTimeline(p,command.second);
            }else{
              nextPlayer->PlayTimeline(p,command.second);
            }
          }else{
            Require(false,"toggle_play requires active, Timeline or Stage target: "+command.second);
          }
        }else{
          Require(p.program&&p.program->stages.count(command.second),"stage command requires a Stage target: "+command.second);
          stageSideEffects.push_back(command);
        }
        continue;
      }
      if(p.program&&p.program->timelines.count(command.second)){
        if(isStageTimeline(command.second)){
          Require(command.first==Instruction::Play||command.first==Instruction::Pause||command.first==Instruction::Stop,
                  "invalid playback command");
          stageSideEffects.push_back(command);
          continue;
        }
        if(command.first==Instruction::Play)nextPlayer->PlayTimeline(p,command.second);
        else if(command.first==Instruction::Pause)nextPlayer->PauseTimeline(p,command.second);
        else{
          Require(command.first==Instruction::Stop,"invalid playback command");
          nextPlayer->StopTimeline(p,command.second);
        }
        continue;
      }
      if(p.program&&p.program->stages.count(command.second)){
        Require(command.first==Instruction::Pause||command.first==Instruction::Stop,
                "Stage only supports pause or stop commands");
        stageSideEffects.push_back(command);
        continue;
      }
      if(p.program&&p.program->variants.count(command.second)){
        if(command.first==Instruction::Play)nextPlayer->PlayVariant(p,command.second);
        else if(command.first==Instruction::Pause)nextPlayer->PauseVariant(p,command.second);
        else{
          Require(command.first==Instruction::Stop,"invalid playback command");
          nextPlayer->StopVariant(p,command.second);
        }
        continue;
      }
      // Generic standalone AudioBank or OneShot/Single Audio clip (or inline audio args)
      {
        std::string baseTarget; float v=1.f, pi=1.f, fd=-1.f;
        parseAudioTarget(command.second, baseTarget, v, pi, fd);
        const bool isBank = p.program && p.program->audioBanks.count(baseTarget) != 0;
        const auto animIt = p.shapeAnimations.find(baseTarget);
        const bool isAudioClip = animIt != p.shapeAnimations.end() && animIt->second.HasAudio();
        const bool isStandaloneAudio =
            isBank ||
            (isAudioClip &&
             (animIt->second.audio->playMode != ShapeAnimation::AudioTrack::PlayMode::Sustain ||
              command.second.find('?') != std::string::npos ||
              (!nextPlayer->TimelineOf(baseTarget) && animIt->second.duration <= 0.0)));
        if (isStandaloneAudio && (command.first == Instruction::Play || command.first == Instruction::Stop)) {
          audioSideEffects.push_back({command.first, std::move(baseTarget), v, pi, fd});
          continue;
        }
      }
      const auto& clip=p.shapeAnimations.at(command.second);
      const auto* group=nextPlayer->TimelineOf(clip.id);
      if(group&&command.first==Instruction::Pause){
        nextPlayer->PauseTimeline(p,*group);
        continue;
      }
      if(group&&command.first==Instruction::Play&&nextPlayer->clips.at(clip.id).paused){
        nextPlayer->PlayTimeline(p,*group);
        continue;
      }
      if(command.first==EiemControlProgram::Instruction::Play)nextPlayer->Play(clip);
      else if(command.first==EiemControlProgram::Instruction::Pause)nextPlayer->Pause(clip);
      else{Require(command.first==EiemControlProgram::Instruction::Stop,"invalid playback command");nextPlayer->Stop(clip);}}
    nextPlayer->ResolveBoneOutputs(p);
  }
  if(different&&events&&p.program&&!p.program->parameterEvents.empty()){
    const auto firstNew=events->size();
    try{
      for(const auto& [name,value]:updates){
        if(live.at(name)==value)continue;
        auto subscribed=p.program->parameterEvents.find(name);
        if(subscribed==p.program->parameterEvents.end())continue;
        for(const auto& event:subscribed->second){
          if((event.sources&SourceBit(source))&&std::none_of(events->begin(),events->end(),[&](const auto& queued){return queued.subscription==&event;}))
            events->push_back({&event,{live.at(name),value}});
        }
      }
      std::sort(events->begin()+firstNew,events->end(),[](const auto& a,const auto& b){
        return a.subscription->action<b.subscription->action;
      });
      changed.insert(p.id);
    }catch(...){events->resize(firstNew);throw;}
  }else if(different)changed.insert(p.id);
  if(different){
    for(const auto& [name,value]:updates)live.at(name)=value;
  }
  if(nextPlayer)std::swap(player,*nextPlayer);
  for(const auto& ae:audioSideEffects){
    using Instruction=EiemControlProgram::Instruction;
    if(ae.op==Instruction::Play)RuntimeAudio::TriggerAudio(p.id,ae.target,ae.volMult,ae.pitchMult);
    else if(ae.op==Instruction::Stop)RuntimeAudio::StopAudioTarget(p.id,ae.target,ae.fadeOut);
    else if(ae.op==Instruction::StopChannel)RuntimeAudio::StopAudioChannel(ae.target,ae.fadeOut>=0.f?ae.fadeOut:0.f);
  }
  for(const auto& effect:stageSideEffects){
    using Instruction=EiemControlProgram::Instruction;
    if(effect.second=="active"&&effect.first!=Instruction::Place){
      ExecuteActiveStageCommand(effect.first,changed);
      continue;
    }
    if(isStageTimeline(effect.second)){
      const auto& tl=p.program->timelines.at(effect.second);
      const auto& stId=tl.stage;
      if(effect.first==Instruction::Play){
        const auto existing=stageEngine.FindActiveMasterForStage(p.id,stId);
        if(existing){
          const auto* s=stageEngine.FindSession(existing);
          if(s&&s->timelineId==effect.second){
            if(s->stage&&s->stage->pendingPlacement)ConfirmStagePlacement(existing);
            else stageEngine.SetPaused(existing,false);
          }else{
            stageEngine.SelectTimeline(existing,p,effect.second,&player);
          }
          stageEngine.TouchActivation(existing);
        }else{
          CreateStageSessionForTimeline(p,stId,effect.second,false,false);
        }
        CaptureStage(p.id);
      }else if(effect.first==Instruction::Place){
        CreateStageSessionForTimeline(p,stId,effect.second,false,true);
        CaptureStage(p.id);
      }else if(effect.first==Instruction::Pause){
        for(auto& [sid,s]:stageEngine.sessions){
          if(s.kind==EiemAnim::SessionKind::StageGroup&&s.package==p.id&&
             !s.syncMaster.has_value()&&s.timelineId==effect.second){
            stageEngine.SetPaused(sid,true);
          }
        }
      }else if(effect.first==Instruction::Stop){
        stageEngine.RemoveSessionsForTimeline(p.id,effect.second);
      }else if(effect.first==Instruction::TogglePlay){
        const auto existing=stageEngine.FindActiveMasterForStage(p.id,stId);
        if(existing&&stageEngine.FindSession(existing)&&stageEngine.FindSession(existing)->timelineId==effect.second){
          stageEngine.TogglePause(existing);
        }else{
          CreateStageSessionForTimeline(p,stId,effect.second,false,false);
        }
      }
      continue;
    }
    if(p.program&&p.program->stages.count(effect.second)){
      const auto& stId=effect.second;
      if(effect.first==Instruction::Stop){
        stageEngine.RemoveSessionsForStage(p.id,stId);
      }else if(effect.first==Instruction::Pause){
        for(auto& [sid,s]:stageEngine.sessions){
          if(s.kind==EiemAnim::SessionKind::StageGroup&&s.stage&&s.package==p.id&&
             s.stage->stageId==stId&&!s.syncMaster.has_value()){
            stageEngine.SetPaused(sid,true);
          }
        }
      }else if(effect.first==Instruction::TogglePlay){
        if(const auto sid=stageEngine.FindActiveMasterForStage(p.id,stId))stageEngine.TogglePause(sid);
      }else if(effect.first==Instruction::ConfirmPlacement){
        for(const auto& [sid,s]:stageEngine.sessions){
          if(s.kind==EiemAnim::SessionKind::StageGroup&&s.stage&&s.package==p.id&&
             s.stage->stageId==stId&&s.stage->pendingPlacement){
            ConfirmStagePlacement(sid);
            break;
          }
        }
      }else if(effect.first==Instruction::Gizmo){
        if(const auto sid=stageEngine.FindActiveMasterForStage(p.id,stId)){
          const auto* s=stageEngine.FindSession(sid);
          const auto& st=p.program->stages.at(stId);
          if(s&&StageAllowTransform(*s)&&st.gizmo){
            if(stageEngine.global.gizmoTarget&&*stageEngine.global.gizmoTarget==sid){
              if(s->stage&&s->stage->pendingPlacement)ConfirmStagePlacement(sid);
              else stageEngine.global.gizmoTarget.reset();
            }else if(!RuntimeStage::HasActiveUIModel()){
              stageEngine.global.gizmoTarget=sid;
            }
          }
        }
      }else if(effect.first==Instruction::SnapGround){
        if(const auto sid=stageEngine.FindActiveMasterForStage(p.id,stId)){
          RuntimeStage::ApplyTransformCommand(sid,EiemAnim::StageTransformOp::SnapGround,0.0);
          CaptureStage(p.id);
        }
      }
    }
  }
  if(different||playback)Changed(p.id);
  return different||playback;
}
bool ControlError(const Package& p,const std::string& input,const std::exception& e){
  bool different=programErrors[p.id]!=e.what();
  if(different)Log("[CONTROL-ACTION-GAP] mod=%s input=%s reason=%s",p.id.c_str(),input.c_str(),e.what());
  programErrors[p.id]=e.what();return different;
}
bool DispatchParameterEvents(const Package& p,ParameterEvents& events,std::set<std::string>& changed,EventSource source){
  bool publish=false;
  for(size_t index=0;index<events.size();++index){
    const auto [event,change]=events[index];
    try{
      const auto& base=variables.at(p.id);
      const auto& effective=EffectiveValues(p.id);
      auto result=EiemControlProgram::Execute(*p.program,event->action,base,0,&effective,&change,RuntimePointer::LookupCallback,nullptr);
      publish=CommitValues(p,result.updates,result.commands,changed,&events,source)||publish;
    }catch(const std::exception& e){publish=ControlError(p,event->action,e)||publish;}
  }
  return publish;
}
bool SubmitValues(const Package& p,const EiemVariables& updates,const std::vector<PlaybackCommand>& commands,
                  std::set<std::string>& changed,const std::string& input,EventSource source=EventSource::Panel){
  try{
    return ObservePartVisibility(p,input,source,[&]{
      ParameterEvents events;
      bool publish=CommitValues(p,updates,commands,changed,&events,source);
      publish=programErrors.erase(p.id)!=0||publish;
      return DispatchParameterEvents(p,events,changed,source)||publish;
    });
  }
  catch(const std::exception& e){return ControlError(p,input,e);}
}
bool ConfirmStagePlacement(EiemAnim::AnimSessionId sessionId){
  const auto* s=stageEngine.FindSession(sessionId);
  if(!s||!s->stage)return false;
  const std::string pkgId=s->package;
  const std::string stageId=s->stage->stageId;
  const bool isReplace=(s->stage->mode==EiemAnim::StageMode::Replace);
  if(!stageEngine.ConfirmPlacement(sessionId))return false;
  if(isReplace){
    if(const auto* after=stageEngine.FindSession(sessionId);after&&after->stage){
      if(after->stage->transform.IsZero())stageEngine.draft.defaultTransforms.erase({pkgId,stageId});
      else stageEngine.draft.defaultTransforms[{pkgId,stageId}]=after->stage->transform;
    }
    CaptureStage(pkgId);
  }
  return true;
}
struct OrderedStageAction {
  const Package* pkg=nullptr;
  std::string stageId;
  std::string tlId;
  std::string collection;
};
std::vector<OrderedStageAction> CollectOrderedStageActions(){
  std::vector<OrderedStageAction> out;
  if(!controlGraph)return out;
  for(const auto& pkg:*controlGraph){
    if(!pkg.program||pkg.program->timelines.empty()||pkg.program->stages.empty())continue;
    for(const auto& [tlId,def]:pkg.program->timelines){
      if(def.stage.empty()||!pkg.program->stages.count(def.stage))continue;
      const auto& st=pkg.program->stages.at(def.stage);
      if(st.global)continue;
      const std::string& col=!def.collection.empty()?def.collection:st.collection;
      out.push_back({&pkg,def.stage,tlId,col});
    }
  }
  return out;
}
// Pure INI-driven candidate ordering: merges local and global [ActorPool*] rules and generically
// deprioritizes any character code declared as a non-actor attachment/prop default source.
void CollectAutoFillCandidates(const Package& pkg,std::vector<std::string>& outPrimary,std::vector<std::string>& outFallback){
  outPrimary.clear();
  outFallback.clear();
  std::vector<const EiemControlProgram::Program::ActorPool*> pools;
  if(pkg.program){
    for(const auto& ap:pkg.program->actorPools)if(!ap.global)pools.push_back(&ap);
  }
  std::vector<const EiemControlProgram::Program::ActorPool*> globalPools;
  std::set<std::string> excludeTokens;
  auto recordAttachDefault=[&](const EiemControlProgram::Program::ActorSlot& sl){
    if(sl.IsHumanActor()||sl.defaultSource.rfind("game:",0)!=0)return;
    const auto key=EiemRigProfile::NormalizeKey(sl.defaultSource.substr(5));
    const auto sc=EiemRigProfile::ShortCharacter(key);
    if(!key.empty())excludeTokens.insert(key);
    if(!sc.empty())excludeTokens.insert(sc);
  };
  if(pkg.program){
    for(const auto& [sid,sl]:pkg.program->actorSlots)recordAttachDefault(sl);
  }
  if(controlGraph){
    for(const auto& op:*controlGraph){
      if(!op.program)continue;
      for(const auto& ap:op.program->actorPools)if(ap.global)globalPools.push_back(&ap);
      for(const auto& [sid,sl]:op.program->actorSlots)recordAttachDefault(sl);
    }
  }
  std::stable_sort(globalPools.begin(),globalPools.end(),[](const auto* a,const auto* b){
    return std::tie(b->priority,a->order)<std::tie(a->priority,b->order);
  });
  pools.insert(pools.end(),globalPools.begin(),globalPools.end());
  for(const auto* ap:pools){
    for(const auto& tok:ap->exclude){
      if(!tok.empty())excludeTokens.insert(tok);
    }
  }
  auto isExcluded=[&](const std::string& rawCode)->bool{
    if(excludeTokens.empty())return false;
    const auto key=EiemRigProfile::NormalizeKey(rawCode);
    const auto sc=EiemRigProfile::ShortCharacter(key);
    for(const auto& tok:excludeTokens){
      if(sc==tok||key==tok||key.find(tok)!=std::string::npos)return true;
    }
    return false;
  };
  std::set<std::string> seenShort;
  auto pushCand=[&](const std::string& src){
    if(src.rfind("game:",0)!=0)return;
    const auto code=src.substr(5);
    const auto sc=EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(code));
    if(sc.empty()||!seenShort.insert(sc).second)return;
    if(isExcluded(code))outFallback.push_back(src);
    else outPrimary.push_back(src);
  };
  std::vector<std::string> live;
  RuntimeStage::CollectVisibleSceneLeadChoices(live);
  for(const auto& c:live)pushCand(c);
  if(stageEngine.choices.gameChoices){
    for(const auto& ch:*stageEngine.choices.gameChoices)pushCand(ch.id);
  }
  for(const auto* ap:pools){
    for(const auto& pref:ap->prefer)pushCand(pref);
  }
}
bool AutoFillDraftForStage(const Package& pkg,const std::string& stageId,bool forceRefill){
  if(!pkg.program)return false;
  auto stIt=pkg.program->stages.find(stageId);
  if(stIt==pkg.program->stages.end())return false;
  std::vector<std::string> primaryCands,fallbackCands;
  CollectAutoFillCandidates(pkg,primaryCands,fallbackCands);
  std::array<std::string,4> squadShorts{};
  RuntimeStage::CollectActiveSquadShortCodes(squadShorts);
  std::set<std::string> activeShort,draftShort;
  auto recordShort=[&](std::set<std::string>& dst,const std::string& src){
    const auto sc=EiemAnim::AnimTimelineEngine::ResolveSourceShortCode(src,&squadShorts);
    if(!sc.empty())dst.insert(sc);
  };
  for(const auto& [sid,s]:stageEngine.sessions){
    if(s.kind!=EiemAnim::SessionKind::StageGroup||!s.stage)continue;
    auto oIt=controlOwners.find(s.package);
    const Package* owner=(oIt!=controlOwners.end())?oIt->second:nullptr;
    for(const auto& [slotId,slState]:s.stage->slots){
      if(owner&&owner->program){
        auto dIt=owner->program->actorSlots.find(slotId);
        if(dIt!=owner->program->actorSlots.end()&&!dIt->second.IsHumanActor())continue;
      }
      recordShort(activeShort,slState.source);
    }
  }
  bool anyUpdated=false;
  for(size_t i=0;i<stIt->second.slots.size();++i){
    const auto& baseId=stIt->second.slots[i];
    auto defIt=pkg.program->actorSlots.find(baseId);
    if(defIt==pkg.program->actorSlots.end()||!defIt->second.IsHumanActor())continue;
    const EiemAnim::StageDraftSlotKey dk{pkg.id,stageId,baseId};
    if(!forceRefill){
      if(auto dIt=stageEngine.draft.slots.find(dk);
         dIt!=stageEngine.draft.slots.end()&&!dIt->second.source.empty()){
        if(dIt->second.source!="none"&&dIt->second.source!="hidden")recordShort(draftShort,dIt->second.source);
        continue;
      }
      // Inherit remembered draft for the exact same slot ID across stages in this package.
      bool inherited=false;
      for(const auto& [otherStageId,_otherSt]:pkg.program->stages){
        if(otherStageId==stageId)continue;
        auto oIt=stageEngine.draft.slots.find({pkg.id,otherStageId,baseId});
        if(oIt==stageEngine.draft.slots.end()||oIt->second.source.empty()||
           oIt->second.source=="none"||oIt->second.source=="hidden")continue;
        const auto sc=oIt->second.source.rfind("game:",0)==0
            ?EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(oIt->second.source.substr(5))):std::string{};
        if(!sc.empty()&&draftShort.count(sc))continue;
        std::string norm;
        if(IsValidStageSlotSource(defIt->second,oIt->second.source,norm)){
          stageEngine.draft.slots[dk].source=norm;
          recordShort(draftShort,norm);
          anyUpdated=true;
          inherited=true;
          break;
        }
      }
      if(inherited)continue;
    }
    auto tryPick=[&](const std::vector<std::string>& pool,bool avoidActive)->bool{
      for(const auto& cand:pool){
        const auto sc=cand.rfind("game:",0)==0?EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(cand.substr(5))):std::string{};
        if(!sc.empty()&&(draftShort.count(sc)||(avoidActive&&activeShort.count(sc))))continue;
        std::string norm;
        if(IsValidStageSlotSource(defIt->second,cand,norm)){
          if(stageEngine.draft.slots[dk].source!=norm){stageEngine.draft.slots[dk].source=norm;anyUpdated=true;}
          recordShort(draftShort,norm);
          return true;
        }
      }
      return false;
    };
    if(!tryPick(primaryCands,true))
      if(!tryPick(primaryCands,false))
        if(!tryPick(fallbackCands,true))
          if(!tryPick(fallbackCands,false)&&forceRefill){
            auto dIt=stageEngine.draft.slots.find(dk);
            if(dIt!=stageEngine.draft.slots.end()&&!dIt->second.source.empty()){
              dIt->second.source.clear();
              if(dIt->second.Empty())stageEngine.draft.slots.erase(dIt);
              anyUpdated=true;
            }
          }
  }
  return anyUpdated;
}
EiemAnim::AnimSessionId CreateStageSessionForTimeline(const Package& pkg,const std::string& stageId,
                                                      const std::string& timelineId,bool syncToActive,
                                                      bool forcePlacementPreview){
  if(!pkg.program)return {};
  auto stIt=pkg.program->stages.find(stageId);
  if(stIt==pkg.program->stages.end())return {};
  AutoFillDraftForStage(pkg,stageId,false);
  std::vector<std::string> primaryCands,fallbackCands;
  CollectAutoFillCandidates(pkg,primaryCands,fallbackCands);
  const auto mode=stageEngine.PackageStageMode(pkg.id);
  const bool isReplace=(mode==EiemAnim::StageMode::Replace);
  const bool allowTf=stIt->second.EffectiveAllowTransform(isReplace);
  const bool wantAutoGizmo=!RuntimeStage::HasActiveUIModel()&&
      (forcePlacementPreview?(allowTf&&stIt->second.gizmo):stIt->second.EffectiveAutoGizmo(isReplace));
  const bool wantPending=wantAutoGizmo&&
      (forcePlacementPreview||stIt->second.EffectivePlacementPreview(isReplace));
  EiemAnim::AnimTimelineEngine::CreateStageOptions opts;
  opts.timelineId=timelineId;
  opts.syncToActive=syncToActive;
  opts.mode=mode;
  opts.followMainActor=stageEngine.PackageFollowMainActor(pkg.id);
  opts.pendingPlacement=wantPending;
  opts.autoGizmo=wantAutoGizmo;
  opts.controlsRev=revision;
  std::array<std::string,4> squadShorts{};
  RuntimeStage::CollectActiveSquadShortCodes(squadShorts);
  auto plIt=animations.find(pkg.id);
  const auto newId=stageEngine.CreateStageSession(
      pkg,stageId,opts,plIt!=animations.end()?&plIt->second:nullptr,primaryCands,fallbackCands,&squadShorts);
  if(newId){
    AutoFillDraftForStage(pkg,stageId,false);
    Changed(pkg.id);
  }
  return newId;
}
bool SwitchStageSessionAction(EiemAnim::AnimSessionId curId,
                              const Package& targetPkg,const std::string& targetStageId,const std::string& targetTlId,
                              std::set<std::string>& changed){
  const auto* cur=stageEngine.FindSession(curId);
  if(!cur||cur->kind!=EiemAnim::SessionKind::StageGroup||!cur->stage||!targetPkg.program)return false;
  auto oIt=controlOwners.find(cur->package);
  if(oIt==controlOwners.end()||!oIt->second||!oIt->second->program)return false;
  const Package& owner=*oIt->second;
  const std::string curStageId=cur->stage->stageId;
  if(!owner.program->stages.count(curStageId)||!targetPkg.program->stages.count(targetStageId))return false;
  if(!targetPkg.program->timelines.count(targetTlId)||targetPkg.program->timelines.at(targetTlId).stage!=targetStageId)
    return false;

  // Same package & same stage: clean in-place timeline switch!
  if(owner.id==targetPkg.id&&curStageId==targetStageId){
    auto plIt=animations.find(owner.id);
    if(stageEngine.SelectTimeline(curId,owner,targetTlId,plIt!=animations.end()?&plIt->second:nullptr)){
      Changed(owner.id);
      changed.insert(owner.id);
      CaptureStage(owner.id);
      return true;
    }
    return false;
  }

  // Cross-stage / cross-package switch: snapshot cast, attachment visibility, mode, transform, gizmo & pending flags.
  const auto& tgtStageDef=targetPkg.program->stages.at(targetStageId);
  if(tgtStageDef.maxGroups>0&&stageEngine.CountSessionsForStage(targetPkg.id,targetStageId)>=size_t(tgtStageDef.maxGroups))
    return false;

  const auto savedTf=cur->stage->transform;
  const auto savedMode=cur->stage->mode;
  const bool savedFollow=cur->stage->followMainActor;
  const bool wasGizmo=(stageEngine.global.gizmoTarget&&*stageEngine.global.gizmoTarget==curId);
  const bool wasPending=cur->stage->pendingPlacement;
  std::vector<std::string> savedActors;
  std::map<std::string,bool> savedAttachVisBySlot;
  std::map<std::string,bool> savedAttachVisBySource;
  const auto& curStageDef=owner.program->stages.at(curStageId);
  for(const auto& sId:curStageDef.slots){
    auto dIt=owner.program->actorSlots.find(sId);
    if(dIt==owner.program->actorSlots.end())continue;
    auto slIt=cur->stage->slots.find(sId);
    if(!dIt->second.IsHumanActor()){
      if(dIt->second.IsAttachment()&&slIt!=cur->stage->slots.end()&&slIt->second.hasVisibilityOverride){
        savedAttachVisBySlot[sId]=slIt->second.visible;
        if(!dIt->second.defaultSource.empty())
          savedAttachVisBySource[dIt->second.defaultSource]=slIt->second.visible;
      }
      continue;
    }
    const std::string src=(slIt!=cur->stage->slots.end()&&!slIt->second.source.empty())
        ?slIt->second.source:dIt->second.defaultSource;
    if(!src.empty()&&src!="none"&&src!="hidden")savedActors.push_back(src);
  }

  const bool targetIsReplace=(savedMode==EiemAnim::StageMode::Replace);
  const bool allowTf=tgtStageDef.EffectiveAllowTransform(targetIsReplace)&&tgtStageDef.gizmo;
  const bool keepPending=wasPending&&allowTf;
  const bool keepGizmo=wasGizmo&&allowTf;

  EiemAnim::AnimTimelineEngine::CreateStageOptions opts;
  opts.timelineId=targetTlId;
  opts.syncToActive=false;
  opts.mode=savedMode;
  opts.followMainActor=savedFollow;
  opts.pendingPlacement=keepPending;
  opts.autoGizmo=keepGizmo;
  opts.hasExplicitTransform=true;
  opts.explicitTransform=savedTf;
  opts.controlsRev=revision;

  std::vector<std::string> primaryCands,fallbackCands;
  CollectAutoFillCandidates(targetPkg,primaryCands,fallbackCands);
  std::array<std::string,4> squadShorts{};
  RuntimeStage::CollectActiveSquadShortCodes(squadShorts);
  auto tgtPlIt=animations.find(targetPkg.id);
  const auto newId=stageEngine.CreateStageSession(
      targetPkg,targetStageId,opts,tgtPlIt!=animations.end()?&tgtPlIt->second:nullptr,primaryCands,fallbackCands,&squadShorts);
  if(!newId)return false;

  // Transfer actors & attachment visibility onto the newly created session.
  if(auto* nextS=stageEngine.FindSession(newId);nextS&&nextS->stage){
    std::set<std::string> usedShort;
    auto recordShort=[&](const std::string& src){
      if(src.rfind("game:",0)==0){
        const auto sc=EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(src.substr(5)));
        if(!sc.empty())usedShort.insert(sc);
      }
    };
    size_t actorIdx=0;
    for(const auto& sId:tgtStageDef.slots){
      auto dIt=targetPkg.program->actorSlots.find(sId);
      if(dIt==targetPkg.program->actorSlots.end())continue;
      auto& slotState=nextS->stage->slots[sId];
      if(!dIt->second.IsHumanActor()){
        slotState.source=dIt->second.defaultSource;
        slotState.hasVisibilityOverride=false;
        if(dIt->second.IsAttachment()){
          if(auto vs=savedAttachVisBySlot.find(sId);vs!=savedAttachVisBySlot.end()){
            slotState.visible=vs->second;slotState.hasVisibilityOverride=true;
          }else if(!dIt->second.defaultSource.empty()){
            if(auto vd=savedAttachVisBySource.find(dIt->second.defaultSource);vd!=savedAttachVisBySource.end()){
              slotState.visible=vd->second;slotState.hasVisibilityOverride=true;
            }
          }
        }
        continue;
      }
      slotState.hasVisibilityOverride=false;
      bool assigned=false;
      if(actorIdx<savedActors.size()){
        std::string norm;
        if(IsValidStageSlotSource(dIt->second,savedActors[actorIdx],norm)){
          slotState.source=norm;
          recordShort(norm);
          assigned=true;
        }
      }
      ++actorIdx;
      if(!assigned&&dIt->second.allowGame&&dIt->second.defaultSource.rfind("author:",0)!=0){
        auto tryPool=[&](const std::vector<std::string>& pool)->bool{
          for(const auto& cand:pool){
            const auto sc=cand.rfind("game:",0)==0?EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(cand.substr(5))):std::string{};
            if(!sc.empty()&&usedShort.count(sc))continue;
            std::string norm;
            if(IsValidStageSlotSource(dIt->second,cand,norm)){
              slotState.source=norm;
              recordShort(norm);
              return true;
            }
          }
          return false;
        };
        if(!tryPool(primaryCands))tryPool(fallbackCands);
      }
    }
    nextS->stage->visibilityRev=++stageEngine.visibilityRevision;
  }

  RuntimeStage::TransferStageAnchor(curId,newId,targetTlId);
  stageEngine.RemoveStageSession(curId);
  if(keepGizmo)stageEngine.global.gizmoTarget=newId;
  Changed(owner.id);
  Changed(targetPkg.id);
  changed.insert(owner.id);
  changed.insert(targetPkg.id);
  CaptureStage(targetPkg.id);
  return true;
}
EiemAnim::AnimSessionId ResolveActiveStageSession(bool preferTransformable){
  return stageEngine.ResolveActiveStageSession(preferTransformable,[&](const EiemAnim::AnimSession& s){
    if(!s.stage)return false;
    const auto* st=FindStageDef(s.package,s.stage->stageId);
    return st&&st->gizmo&&StageAllowTransform(s);
  });
}
bool ExecuteActiveStageCommand(EiemControlProgram::Instruction::Op op,std::set<std::string>& changed){
  using Op=EiemControlProgram::Instruction::Op;
  if(op==Op::ConfirmPlacement){
    if(stageEngine.global.gizmoTarget){
      const auto sid=*stageEngine.global.gizmoTarget;
      const auto* s=stageEngine.FindSession(sid);
      const std::string pkgId=s?s->package:std::string{};
      if(ConfirmStagePlacement(sid)){if(!pkgId.empty())Changed(pkgId);return true;}
      return false;
    }
    // Confirm highest-activation pending session if any.
    EiemAnim::AnimSessionId bestPending{};
    uint64_t bestAct=0;
    for(const auto& [sid,s]:stageEngine.sessions){
      if(s.stage&&s.stage->pendingPlacement&&(!bestPending||s.activationOrder>=bestAct)){
        bestPending=sid;bestAct=s.activationOrder;
      }
    }
    if(bestPending){
      const std::string pkgId=stageEngine.sessions.at(bestPending).package;
      if(ConfirmStagePlacement(bestPending)){Changed(pkgId);return true;}
      return false;
    }
    if(!RuntimeStage::HasActiveUIModel()){
      if(const auto sid=ResolveActiveStageSession(true)){
        stageEngine.global.gizmoTarget=sid;
        stageEngine.TouchActivation(sid);
        Changed(stageEngine.sessions.at(sid).package);
        return true;
      }
    }
    return false;
  }
  if(op==Op::Gizmo){
    if(stageEngine.global.gizmoTarget){
      const auto sid=*stageEngine.global.gizmoTarget;
      const auto* s=stageEngine.FindSession(sid);
      const std::string pkgId=s?s->package:std::string{};
      if(s&&s->stage&&s->stage->pendingPlacement)ConfirmStagePlacement(sid);
      else stageEngine.global.gizmoTarget.reset();
      if(!pkgId.empty())Changed(pkgId);
      return true;
    }
    if(!RuntimeStage::HasActiveUIModel()){
      if(const auto sid=ResolveActiveStageSession(true)){
        stageEngine.global.gizmoTarget=sid;
        stageEngine.TouchActivation(sid);
        Changed(stageEngine.sessions.at(sid).package);
        return true;
      }
    }
    return false;
  }
  if(op==Op::SnapGround){
    if(const auto sid=ResolveActiveStageSession(false)){
      const auto* s=stageEngine.FindSession(sid);
      if(!s||!s->stage)return false;
      const std::string pkgId=s->package;
      RuntimeStage::ApplyTransformCommand(sid,EiemAnim::StageTransformOp::SnapGround,0.0);
      if(s->stage->mode==EiemAnim::StageMode::Replace){
        stageEngine.draft.defaultTransforms[{pkgId,s->stage->stageId}]=s->stage->transform;
        CaptureStage(pkgId);
      }
      Changed(pkgId);
      return true;
    }
    return false;
  }
  if(op==Op::TogglePlay){
    if(const auto sid=ResolveActiveStageSession(false)){
      const auto* s=stageEngine.FindSession(sid);
      if(!s)return false;
      const std::string pkgId=s->package;
      if(stageEngine.TogglePause(sid)){Changed(pkgId);return true;}
    }
    return false;
  }
  if(op==Op::NextAction||op==Op::PrevAction){
    const auto allActions=CollectOrderedStageActions();
    if(allActions.size()<2)return false;
    auto cycleScope=[&](const std::string& col)->std::vector<OrderedStageAction>{
      if(col.empty())return allActions;
      std::vector<OrderedStageAction> scoped;
      for(const auto& a:allActions)if(a.collection==col)scoped.push_back(a);
      return scoped.size()>=2?scoped:allActions;
    };
    if(const auto sid=ResolveActiveStageSession(false)){
      const auto* s=stageEngine.FindSession(sid);
      if(!s||!s->stage)return false;
      const std::string curTl=stageEngine.EffectiveTimelineId(*s);
      std::string curCol;
      for(const auto& a:allActions){
        if(a.pkg->id==s->package&&a.stageId==s->stage->stageId&&a.tlId==curTl){curCol=a.collection;break;}
      }
      const auto actions=cycleScope(curCol);
      const size_t n=actions.size();
      size_t curIdx=0;
      for(size_t i=0;i<n;++i){
        if(actions[i].pkg->id==s->package&&actions[i].stageId==s->stage->stageId&&actions[i].tlId==curTl){
          curIdx=i;break;
        }
      }
      const size_t nextIdx=(op==Op::NextAction)?((curIdx+1)%n):((curIdx+n-1)%n);
      const auto& tgt=actions[nextIdx];
      return SwitchStageSessionAction(sid,*tgt.pkg,tgt.stageId,tgt.tlId,changed);
    }
    const size_t n=allActions.size();
    size_t curIdx=0;
    for(size_t i=0;i<n;++i){
      if(stageEngine.SelectedTimeline(allActions[i].pkg->id)==allActions[i].tlId){curIdx=i;break;}
    }
    const size_t nextIdx=(op==Op::NextAction)?((curIdx+1)%n):((curIdx+n-1)%n);
    stageEngine.packagePrefs[allActions[nextIdx].pkg->id].selectedTimeline=allActions[nextIdx].tlId;
    Changed(allActions[nextIdx].pkg->id);
    return true;
  }
  return false;
}
bool SwitchAnimationGroup(const Package& p,const ShapeAnimation& clip,std::set<std::string>& changed,
                          const std::vector<std::string>* cycle=nullptr,EventSource source=EventSource::Panel){
  using Instruction=EiemControlProgram::Instruction;
  std::vector<PlaybackCommand> commands;
  const auto& states=animations.at(p.id).clips;
  if(cycle){
    for(const auto& id:*cycle)if(states.at(id).playing)commands.emplace_back(Instruction::Stop,id);
  }else if(states.at(clip.id).playing){
    commands.emplace_back(Instruction::Stop,clip.id);
  }
  commands.emplace_back(Instruction::Play,clip.id);
  return SubmitValues(p,{},commands,changed,clip.id,source);
}
bool SeekAnimation(const Package& p,const ShapeAnimation& clip,double seconds){
  auto& player=animations.at(p.id);
  if(clip.gameClock||!std::isfinite(seconds)||
     (player.selectedGroup!=clip.id&&!(player.selectedGroup.empty()&&p.shapeAnimations.size()==1)))return false;
  try{
    auto next=player;
    if(const auto* group=next.TimelineOf(clip.id))next.SeekTimeline(p,*group,seconds);
    else next.Seek(clip,seconds);
    next.ResolveBoneOutputs(p);
    return ObservePartVisibility(p,clip.id,EventSource::Panel,[&]{
      std::swap(player,next);
      Changed(p.id);
      programErrors.erase(p.id);
      return true;
    });
  }catch(const std::exception& error){return ControlError(p,clip.id,error);}
}
bool RunAction(const Package& p,const std::string& id,double elapsed,std::set<std::string>& changed,
               EventSource source=EventSource::Panel){
  if(!p.program)return false;
  try{
    const auto& effective=EffectiveValues(p.id);
    auto result=EiemControlProgram::Execute(*p.program,id,variables.at(p.id),elapsed,&effective,nullptr,RuntimePointer::LookupCallback,nullptr);
    return SubmitValues(p,result.updates,result.commands,changed,id,source);
  }catch(const std::exception& e){return ControlError(p,id,e);}
}
bool RunGuiRequests(const Package& p,const EiemCustomGui::Requests& requests,std::set<std::string>& changed,
                    const char* source="custom GUI",bool* committed=nullptr) {
  using Op=EiemCustomGui::Operation;
  using Instruction=EiemControlProgram::Instruction;
  try {
    Require(requests.size()<=64,"too many GUI requests");
    auto values=variables.at(p.id);
    auto effective=EffectiveValues(p.id);
    EiemVariables updates;
    std::vector<PlaybackCommand> playback;
    auto tweenOwner=materialTweens.find(p.id);
    std::optional<std::map<std::string,MaterialTween>> tweens;
    auto stage=[&](const std::string& name,double value){
      if(p.program) {
        auto parameter=p.program->parameters.find(name);
        Require(parameter==p.program->parameters.end()||!parameter->second.IsReadOnly(),"read-only parameter cannot be written: "+name);
      }
      EiemEntryPreferences::Validate(p,{{name,value}});
      values.at(name)=effective.at(name)=updates[name]=value;
    };
    for(const auto& request:requests) {
      if(request.operation==Op::Set)stage(request.name,request.value);
      else if(request.operation==Op::SetMaterial||request.operation==Op::TweenMaterial||request.operation==Op::ClearMaterial){
        const auto binding=EiemControlProgram::MaterialBinding(p.program.get(),request.name.c_str());
        Require(binding,"undeclared material binding: "+request.name);
        Require(std::isfinite(request.value)&&std::abs(request.value)<=FLT_MAX,"invalid Shader float");
        if(!tweens){
          tweens.emplace();
          if(tweenOwner!=materialTweens.end())*tweens=tweenOwner->second;
        }
        if(request.operation==Op::SetMaterial){
          const auto variable=EiemControlProgram::WritableMaterialVariable(*binding);
          Require(variable&&p.program->parameters.count(*variable),"material binding requires a writable parameter: "+request.name);
          stage(*variable,request.value);
          tweens->erase(binding->variable);
        }else if(request.operation==Op::ClearMaterial)tweens->erase(binding->variable);
        else{
          Require(std::isfinite(request.seconds)&&request.seconds>0&&request.seconds<=60,"invalid material tween duration");
          const auto prior=tweens->find(binding->variable);
          const auto start=prior==tweens->end()?
            EiemControlProgram::Evaluate(*p.program,effective,RuntimePointer::LookupCallback,nullptr).at(binding->variable):prior->second.Value();
          Require(std::isfinite(start)&&std::abs(start)<=FLT_MAX,"invalid material tween start");
          Require(prior!=tweens->end()||tweens->size()<64,"too many active material tweens");
          tweens->insert_or_assign(binding->variable,MaterialTween{start,request.value,request.seconds});
        }
      }
      else if(request.operation==Op::Invoke) {
        Require(p.program&&EiemDirectory::Begins(request.name,"Action")&&p.program->actions.count(request.name),"GUI action absent: "+request.name);
        auto result=EiemControlProgram::Execute(*p.program,request.name,values,0,&effective,nullptr,RuntimePointer::LookupCallback,nullptr);
        for(const auto& [name,value]:result.updates)stage(name,value);
        playback.insert(playback.end(),result.commands.begin(),result.commands.end());
      } else if(request.operation==Op::Trigger) {
        auto binding=std::find_if(p.bindings.begin(),p.bindings.end(),[&](const Binding& b){return b.id==request.name;});
        Require(binding!=p.bindings.end()&&binding->type!="hold","GUI requires a cycle/press binding: "+request.name);
        stage(binding->variable,Advance(*binding,values.at(binding->variable),0));
      } else if(request.operation==Op::PlayAudio) {
        const bool valid=(p.shapeAnimations.count(request.name)&&p.shapeAnimations.at(request.name).HasAudio())||
                         (p.program&&p.program->audioBanks.count(request.name));
        Require(valid,"GUI audio target absent: "+request.name);
        RuntimeAudio::TriggerAudio(p.id,request.name,float(std::clamp(request.value,0.0,2.0)),
                                   float(std::clamp(request.seconds,0.25,4.0)));
      } else if(request.operation==Op::StopAudio) {
        const bool valid=(p.shapeAnimations.count(request.name)&&p.shapeAnimations.at(request.name).HasAudio())||
                         (p.program&&p.program->audioBanks.count(request.name));
        Require(valid,"GUI audio target absent: "+request.name);
        RuntimeAudio::StopAudioTarget(p.id,request.name,float(request.seconds));
      } else if(request.operation==Op::StopChannel) {
        Require(request.name=="sfx"||request.name=="bgm"||request.name=="voice"||
                request.name=="timeline"||request.name=="all","GUI audio channel invalid: "+request.name);
        RuntimeAudio::StopAudioChannel(request.name,float((std::max)(0.0,request.seconds)));
      } else {
        Require(p.shapeAnimations.count(request.name)||(p.program&&(p.program->timelines.count(request.name)||p.program->variants.count(request.name)||p.program->stages.count(request.name)||p.program->audioBanks.count(request.name))),"GUI clip absent: "+request.name);
        Require(request.operation==Op::Play||request.operation==Op::Pause||request.operation==Op::Stop,"invalid GUI operation");
        auto op=request.operation==Op::Play?Instruction::Play:request.operation==Op::Pause?Instruction::Pause:Instruction::Stop;
        playback.emplace_back(op,request.name);
      }
      Require(playback.size()<=256,"too many GUI playback operations");
    }
    // Allocate a new owner before publishing the numeric state. Operations
    // after CommitValues can then only swap or erase.
    std::map<std::string,std::map<std::string,MaterialTween>> newOwner;
    if(tweens&&tweenOwner==materialTweens.end()&&!tweens->empty())newOwner.emplace(p.id,std::move(*tweens));
    return ObservePartVisibility(p,source,EventSource::Panel,[&]{
      ParameterEvents events;
      bool publish=CommitValues(p,updates,playback,changed,&events,EventSource::Panel);
      if(!newOwner.empty())materialTweens.merge(newOwner);
      else if(tweens&&tweenOwner!=materialTweens.end()){
        if(tweens->empty())materialTweens.erase(tweenOwner);
        else tweenOwner->second.swap(*tweens);
      }
      if(committed)*committed=true;
      publish=programErrors.erase(p.id)!=0||publish;
      return DispatchParameterEvents(p,events,changed,EventSource::Panel)||publish;
    });
  } catch(const std::exception& e) {return ControlError(p,source,e);}
}
void RefreshCharacterSurface(){
  if(renderRules.surfaces.empty()&&renderRules.rendererRules.empty())return;
  if(panel.modsHidden||panel.stopping){
    characterSurface.store(0,std::memory_order_relaxed);
    surfaceDirty=true;
    return;
  }
  if(!surfaceDirty)return;
  surfaceDirty=false;
  EiemControlRenderRules::SurfaceValues result;
  for(const auto& [owner,rule]:renderRules.surfaces){
    auto& output=rule->channel==EiemControlRenderRules::CharacterSurface::Snow?result.snow:result.wetness;
    if(output)continue;
    try{
      const auto& values=EffectiveValues(owner->id);
      if(!rule->enabled->Evaluate(values))continue;
      const auto value=rule->value->Evaluate(values);
      if(!std::isfinite(value)||value<0||value>1)
        throw std::runtime_error("character surface intensity must be 0 to 1");
      output=float(value);
    }catch(const std::exception& error){
      Log("[CONTROL-SURFACE-GAP] mod=%s reason=%s",owner->id.c_str(),error.what());
    }
  }
  if(renderRules.surfaces.empty()){
    using AK=EiemControlRenderRules::RendererRule::ActionKind;
    for(const auto& [owner,rule]:renderRules.rendererRules){
      if(!rule||!rule->global)continue;
      if(rule->whenExpr&&(rule->whenExpr->usesTarget||rule->whenExpr->usesDynamic))continue;
      const auto& acts=rule->actions;
      const size_t nActs=acts.empty()?1u:acts.size();
      for(size_t ai=0;ai<nActs;++ai){
        const auto kind=acts.empty()?rule->action:acts[ai].kind;
        const auto& vExpr=acts.empty()?rule->valueExpr:acts[ai].valueExpr;
        if(kind!=AK::PerDrawWetness&&kind!=AK::PerDrawSnow)continue;
        if(vExpr&&(vExpr->usesTarget||vExpr->usesDynamic))continue;
        auto& output=kind==AK::PerDrawSnow?result.snow:result.wetness;
        if(output)continue;
        try{
          const auto& values=EffectiveValues(owner->id);
          EiemRendererQuery::EvalContext ctx;
          ctx.vars=&values;
          if(rule->whenExpr&&!rule->whenExpr->EvalBool(ctx))break;
          const auto value=vExpr?vExpr->EvalNumber(ctx):0.0;
          if(!std::isfinite(value)||value<0||value>1)
            throw std::runtime_error("character surface intensity must be 0 to 1");
          output=float(value);
        }catch(const std::exception& error){
          Log("[CONTROL-SURFACE-GAP] mod=%s reason=%s",owner->id.c_str(),error.what());
        }
      }
    }
  }
  characterSurface.store(EnvironmentBits(result),std::memory_order_relaxed);
}
void RefreshDissolveRules(){
  if(!dissolveRulesDirty)return;
  decltype(renderRules.dissolveProfiles) next;
  std::array<DissolveProfiles,static_cast<size_t>(EventSource::Count)> bySource;
  DissolveProfiles active;
  for(const auto& [owner,rule]:renderRules.dissolves){
    if(rule->enabled)try{
      if(!rule->enabled->Evaluate(EffectiveValues(owner->id)))continue;
    }catch(const std::exception& error){
      Log("[CONTROL-DISSOLVE-GAP] mod=%s rule=%s reason=%s",owner->id.c_str(),rule->id.c_str(),error.what());
      continue;
    }
    active.insert(active.end(),rule->profiles.begin(),rule->profiles.end());
    for(size_t i=0;i<bySource.size();++i)if(rule->sources&SourceBit(static_cast<EventSource>(i)))
      bySource[i].insert(bySource[i].end(),rule->profiles.begin(),rule->profiles.end());
  }
  const auto snapshot=[](const std::shared_ptr<const DissolveProfiles>& current,DissolveProfiles profiles)
      ->std::shared_ptr<const DissolveProfiles>{
    if(current&&*current==profiles)return current;
    if(profiles.empty())return {};
    return std::make_shared<const DissolveProfiles>(std::move(profiles));
  };
  auto nextActive=snapshot(renderRules.activeDissolves,std::move(active));
  for(size_t i=0;i<next.size();++i)
    next[i]=snapshot(renderRules.dissolveProfiles[i],std::move(bySource[i]));
  if(nextActive!=renderRules.activeDissolves)++dissolveRulesRevision;
  renderRules.activeDissolves=std::move(nextActive);
  renderRules.dissolveProfiles=std::move(next);
  dissolveRulesDirty=false;
}
const std::shared_ptr<const DissolveProfiles>& DissolvesFor(EventSource source){
  return renderRules.dissolveProfiles[static_cast<size_t>(source)];
}
bool DissolveProfileActive(const std::shared_ptr<const EiemControlRenderRules::Dissolve>& profile){
  const auto& profiles=renderRules.activeDissolves;
  return profiles&&std::find(profiles->begin(),profiles->end(),profile)!=profiles->end();
}
template<class Update> bool ObservePartVisibility(const Package& package,const std::string& input,EventSource source,Update update){
  const bool hasPartEvents=package.program&&!package.program->partVisibilityEvents.empty();
  if(package.parts.empty()||panel.modsHidden||(renderRules.dissolves.empty()&&!hasPartEvents))return update();
  RefreshDissolveRules();
  const auto profiles=DissolvesFor(source);
  if(!profiles&&!hasPartEvents){
    if(partTransitions.empty())return update();
    const auto pending=partTransitions.lower_bound({package.id,{}});
    if(pending==partTransitions.end()||pending->first.first!=package.id)return update();
  }
  std::vector<std::pair<const std::string*,bool>> before;
  const auto& values=EffectiveValues(package.id);
  bool publish=false;
  for(const auto& [partId,part]:package.parts)if(part.visible)try{
    before.emplace_back(&partId,part.visible->Evaluate(values)!=0);
  }catch(const std::exception& error){publish=ControlError(package,input,error)||publish;}
  const auto previousRevision=stateRevisions.at(package.id);
  publish=update()||publish;
  if(before.empty()||previousRevision==stateRevisions.at(package.id))return publish;
  const auto& after=EffectiveValues(package.id);
  static thread_local unsigned partEventDepth=0;
  std::vector<std::pair<std::string,bool>> partEventTriggers;
  for(const auto& [partId,oldVisible]:before){
    try{
      const bool newVisible=package.parts.at(*partId).visible->Evaluate(after)!=0;
      if(oldVisible==newVisible)continue;
      const auto key=std::make_pair(package.id,*partId);
      if(profiles)partTransitions[key]={newVisible,profiles};
      else partTransitions.erase(key);
      if(hasPartEvents&&partEventDepth<4&&package.program->partVisibilityEvents.count(*partId))
        partEventTriggers.emplace_back(*partId,newVisible);
    }catch(const std::exception& error){publish=ControlError(package,input,error)||publish;}
  }
  if(!partEventTriggers.empty()){
    ++partEventDepth;
    struct DepthGuard{unsigned& d;~DepthGuard(){--d;}} guard{partEventDepth};
    std::set<std::string> dummyChanged;
    for(const auto& [partId,newVisible]:partEventTriggers){
      auto evIt=package.program->partVisibilityEvents.find(partId);
      if(evIt==package.program->partVisibilityEvents.end())continue;
      for(const auto& sub:evIt->second){
        if(!(sub.sources&SourceBit(source)))continue;
        try{
          const auto& eff=EffectiveValues(package.id);
          const EiemControlProgram::ParameterChange change{newVisible?0.0:1.0,newVisible?1.0:0.0};
          auto result=EiemControlProgram::Execute(*package.program,sub.action,variables.at(package.id),0,&eff,&change,RuntimePointer::LookupCallback,nullptr);
          if(!result.updates.empty()||!result.commands.empty()){
            ParameterEvents nested;
            publish=CommitValues(package,result.updates,result.commands,dummyChanged,&nested,source)||publish;
            publish=DispatchParameterEvents(package,nested,dummyChanged,source)||publish;
          }
        }catch(const std::exception& error){publish=ControlError(package,sub.action,error)||publish;}
      }
    }
  }
  return publish;
}
bool QueueExternalControl(EiemControlPanel::Action action,const char* mod,const char* name,const char* root,double value) {
  if(!mod||!*mod||!name||!*name||!std::isfinite(value))return false;
  if(strnlen_s(mod,256)==256||strnlen_s(name,256)==256||strnlen_s(root,32768)==32768)return false;
  auto view=panel.Read();
  if(!view||!view->graph||panel.stopping||panel.modsHidden)return false;
  const auto normalize=[](const std::filesystem::path& path){
    std::error_code error;
    auto canonical=std::filesystem::weakly_canonical(path,error);
    if(error)throw std::filesystem::filesystem_error("normalize Mod root",path,error);
    return canonical.make_preferred().native();
  };
  std::wstring requestedRoot;
  if(root&&*root)requestedRoot=normalize(std::filesystem::u8path(root));
  const Package* owner=nullptr;
  for(const auto& package:*view->graph){
    if(package.id!=mod&&DeclaredId(package)!=mod)continue;
    if(!requestedRoot.empty()){
      const auto candidate=normalize(package.root);
      if(CompareStringOrdinal(candidate.c_str(),-1,requestedRoot.c_str(),-1,TRUE)!=CSTR_EQUAL)continue;
    }
    if(owner)return false;
    owner=&package;
  }
  return owner&&panel.Submit({view->revision,0,action,owner->id,name,value});
}
void PanelCommands(bool focused,bool (*sample)(const EiemKeyChord&)=Down) {
  bool publish=false;std::set<std::string> changed;
  for(const auto& command:panel.Drain()) {
    using EiemControlPanel::Action;
    if(command.action==Action::PerfAbStart||command.action==Action::PerfAbCancel||
       command.action==Action::PerfCaptureBaseline||command.action==Action::PerfClearBaseline||
       command.action==Action::PerfClearHitches||command.action==Action::PerfExportReport||
       command.action==Action::PerfResetCounters||command.action==Action::TriggerReload||
       command.action==Action::TriggerToggleMods){
      RuntimePerf::HandleCommand(command.action);
      continue;
    }
    const bool scripted=command.action==Action::GuiRequests;
    const bool external=command.action==Action::ExternalInvoke||command.action==Action::ExternalValue;
    const bool uiInit=command.isInit;
    if(!uiInit&&(!focused || !controlGraph || command.revision!=revision ||
       (external&&panel.modsHidden) ||
       (!scripted&&!external&&!panel.open) ||
       (!scripted&&!external&&command.action!=Action::Keyboard&&command.action!=Action::GuiEnabled&&command.scope!=scopeRevision))) continue;
    if(command.action==Action::BrowseCharacter){
      if(characterGroups&&characterGroups->count(command.name)&&command.name!=selectedCharacter){
        selectedCharacter=command.name;
        ++scopeRevision;uiHold.clear();uiHoldPackage.clear();publish=true;
      }
      continue;
    }
    if(command.action==Action::Appearance){
      if(characterGroups&&panel.requestAppearance&&!panel.modsHidden&&
          (command.value==0||command.value==1)){
        if(EiemCharacterMods::Available(*characterGroups,*controlGraph,command.name,command.package))
          panel.requestAppearance(command.name,command.package,command.value==1);
      }
      continue;
    }
    if(command.action==Action::AppearanceAllCharacters){
      if(characterGroups&&panel.requestAllCharactersAppearance&&!panel.modsHidden&&
          (command.value==0||command.value==1)){
        panel.requestAllCharactersAppearance(command.value==0);
      }
      continue;
    }
    if(command.action==Action::AudioMixMode){
      const int nextMode=std::clamp(int(std::lround(command.value)),0,2);
      stageEngine.global.audioUiOverride=true;
      if(stageEngine.global.audioMixMode!=nextMode){stageEngine.global.audioMixMode=nextMode;publish=true;}
      continue;
    }
    if(command.action==Action::AudioMaxDist){
      if(std::isfinite(command.value)){
        const double nextDist=std::clamp(command.value,5.0,60.0);
        stageEngine.global.audioUiOverride=true;
        if(std::fabs(stageEngine.global.audioMaxDist-nextDist)>1e-4){stageEngine.global.audioMaxDist=nextDist;publish=true;}
      }
      continue;
    }
    if(command.action==Action::StageStandInClothToggle){
      if(command.value==0||command.value==1){
        const bool nextOn=command.value!=0;
        if(stageEngine.global.standInClothEnabled!=nextOn){stageEngine.global.standInClothEnabled=nextOn;publish=true;}
      }
      continue;
    }
    if(command.action==Action::CameraSessionLock){
      if(const auto* lock=std::get_if<EiemAnim::CmdCameraSessionLock>(&command.payload)){
        auto next=lock->session;
        if(next&&!stageEngine.FindSession(*next))next.reset();
        if(stageEngine.global.cameraSessionOverride!=next){
          stageEngine.global.cameraSessionOverride=next;
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::CameraDistanceScale){
      if(std::isfinite(command.value)){
        const float next=float(std::clamp(command.value,0.5,2.0));
        if(std::abs(stageEngine.global.cameraDistanceScale-next)>1e-4f){
          stageEngine.global.cameraDistanceScale=next;
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::CameraHeightOffset){
      if(std::isfinite(command.value)){
        const float next=float(std::clamp(command.value,-0.5,0.5));
        if(std::abs(stageEngine.global.cameraHeightOffset-next)>1e-4f){
          stageEngine.global.cameraHeightOffset=next;
          publish=true;
        }
      }
      continue;
    }
    // ── Session-addressed typed Stage commands (resolved directly via AnimSessionId!) ──
    if(command.action==Action::StageSessionCreate){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionCreate>(&command.payload)){
        if(auto oIt=controlOwners.find(req->stage.package);oIt!=controlOwners.end()&&oIt->second){
          if(CreateStageSessionForTimeline(*oIt->second,req->stage.stageId,req->timelineId,req->syncToActive,false)){
            CaptureStage(oIt->second->id);
            publish=true;
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageSessionRemove){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionRemove>(&command.payload)){
        const auto* s=stageEngine.FindSession(req->session);
        const std::string pkgId=s?s->package:std::string{};
        if(stageEngine.RemoveStageSession(req->session)){
          if(!pkgId.empty())Changed(pkgId);
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageSessionSwitchAction){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionSwitch>(&command.payload)){
        if(auto tIt=controlOwners.find(req->targetStage.package);tIt!=controlOwners.end()&&tIt->second){
          if(SwitchStageSessionAction(req->session,*tIt->second,req->targetStage.stageId,req->targetTimelineId,changed))
            publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageSessionTimelineSelect){
      if(const auto* req=std::get_if<EiemAnim::CmdStageTimelineSelect>(&command.payload)){
        if(const auto* s=stageEngine.FindSession(req->session)){
          if(auto oIt=controlOwners.find(s->package);oIt!=controlOwners.end()&&oIt->second){
            auto plIt=animations.find(s->package);
            if(stageEngine.SelectTimeline(req->session,*oIt->second,req->timelineId,
                                          plIt!=animations.end()?&plIt->second:nullptr)){
              Changed(s->package);
              publish=true;
            }
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageSessionPauseToggle){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionToggle>(&command.payload)){
        if(const auto* s=stageEngine.FindSession(req->session)){
          const std::string pkgId=s->package;
          if(stageEngine.TogglePause(req->session)){Changed(pkgId);publish=true;}
        }
      }
      continue;
    }
    if(command.action==Action::StageSessionSeek){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionSeek>(&command.payload)){
        if(const auto* s=stageEngine.FindSession(req->session)){
          const std::string pkgId=s->package;
          if(stageEngine.Seek(req->session,req->timeSec)){Changed(pkgId);publish=true;}
        }
      }
      continue;
    }
    if(command.action==Action::StageSessionSpeed){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionSpeed>(&command.payload)){
        if(stageEngine.SetSpeed(req->session,req->speed))publish=true;
      }
      continue;
    }
    if(command.action==Action::StageSessionAudioToggle){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionToggle>(&command.payload)){
        if(auto* s=stageEngine.FindSession(req->session);s&&s->audioEnabled!=req->flag){
          s->audioEnabled=req->flag;
          if(req->flag){stageEngine.TouchActivation(req->session);Changed(s->package);}
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageSessionAudioVolume){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionVolume>(&command.payload);
         req&&std::isfinite(req->volume)){
        if(auto* s=stageEngine.FindSession(req->session)){
          const double nextVol=std::clamp(req->volume,0.0,2.0);
          if(std::fabs(s->audioVolume-nextVol)>1e-4){s->audioVolume=nextVol;publish=true;}
        }
      }
      continue;
    }
    if(command.action==Action::StageSessionTransformSet){
      if(const auto* req=std::get_if<EiemAnim::CmdStageTransform>(&command.payload)){
        if(RuntimeStage::ApplyTransformCommand(req->session,req->op,req->value)){
          if(const auto* s=stageEngine.FindSession(req->session);
             s&&s->stage&&s->stage->mode==EiemAnim::StageMode::Replace){
            if(s->stage->transform.IsZero())stageEngine.draft.defaultTransforms.erase({s->package,s->stage->stageId});
            else stageEngine.draft.defaultTransforms[{s->package,s->stage->stageId}]=s->stage->transform;
            CaptureStage(s->package);
          }
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageFreeMoveToggle){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionToggle>(&command.payload)){
        const auto* s=stageEngine.FindSession(req->session);
        if(!req->flag&&s&&s->stage&&s->stage->pendingPlacement){
          if(ConfirmStagePlacement(req->session)){Changed(s->package);publish=true;}
          continue;
        }
        const std::optional<EiemAnim::AnimSessionId> nextTarget=
            (req->flag&&s&&StageAllowTransform(*s))?std::optional<EiemAnim::AnimSessionId>{req->session}:std::nullopt;
        if(stageEngine.global.gizmoTarget!=nextTarget){
          stageEngine.global.gizmoTarget=nextTarget;
          if(nextTarget){stageEngine.TouchActivation(*nextTarget);Changed(s->package);}
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StagePlacementConfirm){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionToggle>(&command.payload)){
        if(ConfirmStagePlacement(req->session)){Changed(stageEngine.sessions.at(req->session).package);publish=true;}
      }
      continue;
    }
    if(command.action==Action::StageSlotAssign){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSlotAssign>(&command.payload)){
        if(auto* s=stageEngine.FindSession(req->slot.session);s&&s->stage){
          if(auto oIt=controlOwners.find(s->package);oIt!=controlOwners.end()&&oIt->second&&oIt->second->program){
            auto slotIt=oIt->second->program->actorSlots.find(req->slot.slotId);
            if(slotIt!=oIt->second->program->actorSlots.end()){
              std::string normalized;
              if(IsValidStageSlotSource(slotIt->second,req->source,normalized)){
                auto& slotState=s->stage->slots[req->slot.slotId];
                if(slotState.source!=normalized){
                  slotState.source=normalized;
                  publish=true;
                }
              }
            }
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageSlotVisible){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSlotVisible>(&command.payload)){
        if(auto* s=stageEngine.FindSession(req->slot.session);s&&s->stage){
          auto& slotState=s->stage->slots[req->slot.slotId];
          if(!slotState.hasVisibilityOverride||slotState.visible!=req->visible){
            slotState.visible=req->visible;
            slotState.hasVisibilityOverride=true;
            s->stage->visibilityRev=++stageEngine.visibilityRevision;
            publish=true;
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageDraftSlotAssign){
      if(const auto* req=std::get_if<EiemAnim::CmdStageDraftAssign>(&command.payload)){
        if(auto oIt=controlOwners.find(req->slot.package);oIt!=controlOwners.end()&&oIt->second&&oIt->second->program){
          const auto& prog=*oIt->second->program;
          auto slotIt=prog.actorSlots.find(req->slot.slotId);
          if(prog.stages.count(req->slot.stageId)&&slotIt!=prog.actorSlots.end()){
            if(req->source.empty()){
              auto dIt=stageEngine.draft.slots.find(req->slot);
              if(dIt!=stageEngine.draft.slots.end()&&!dIt->second.source.empty()){
                dIt->second.source.clear();
                if(dIt->second.Empty())stageEngine.draft.slots.erase(dIt);
                CaptureStage(req->slot.package);
                publish=true;
              }
            }else{
              std::string normalized;
              if(IsValidStageSlotSource(slotIt->second,req->source,normalized)&&
                 stageEngine.draft.slots[req->slot].source!=normalized){
                stageEngine.draft.slots[req->slot].source=std::move(normalized);
                CaptureStage(req->slot.package);
                publish=true;
              }
            }
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageDraftSlotVisible){
      if(const auto* req=std::get_if<EiemAnim::CmdStageDraftVisible>(&command.payload)){
        if(auto oIt=controlOwners.find(req->slot.package);oIt!=controlOwners.end()&&oIt->second&&oIt->second->program){
          const auto& prog=*oIt->second->program;
          if(prog.stages.count(req->slot.stageId)&&prog.actorSlots.count(req->slot.slotId)){
            auto& entry=stageEngine.draft.slots[req->slot];
            if(!entry.visible.has_value()||*entry.visible!=req->visible){
              entry.visible=req->visible;
              CaptureStage(req->slot.package);
              publish=true;
            }
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageDraftAutoFill){
      if(const auto* req=std::get_if<EiemAnim::CmdStageDraftAutoFill>(&command.payload)){
        if(auto oIt=controlOwners.find(req->stage.package);oIt!=controlOwners.end()&&oIt->second&&oIt->second->program){
          if(AutoFillDraftForStage(*oIt->second,req->stage.stageId,req->forceRefill)){
            if(req->forceRefill)CaptureStage(req->stage.package);
            publish=true;
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageSessionAutoFill){
      if(const auto* req=std::get_if<EiemAnim::CmdStageSessionAutoFill>(&command.payload)){
        if(auto* s=stageEngine.FindSession(req->session);s&&s->stage){
          if(auto oIt=controlOwners.find(s->package);oIt!=controlOwners.end()&&oIt->second&&oIt->second->program){
            const auto& ownerPkg=*oIt->second;
            auto stIt=ownerPkg.program->stages.find(s->stage->stageId);
            if(stIt!=ownerPkg.program->stages.end()){
              std::vector<std::string> primaryCands,fallbackCands;
              CollectAutoFillCandidates(ownerPkg,primaryCands,fallbackCands);
              std::array<std::string,4> squadShorts{};
              RuntimeStage::CollectActiveSquadShortCodes(squadShorts);
              std::set<std::string> usedShort,otherGroupShorts;
              auto recordShort=[&](std::set<std::string>& dst,const std::string& src){
                const auto sc=EiemAnim::AnimTimelineEngine::ResolveSourceShortCode(src,&squadShorts);
                if(!sc.empty())dst.insert(sc);
              };
              for(const auto& [otherSid,otherS]:stageEngine.sessions){
                if(otherSid==req->session||otherS.kind!=EiemAnim::SessionKind::StageGroup||!otherS.stage)continue;
                for(const auto& [otherSlotId,otherSl]:otherS.stage->slots){
                  if(otherSl.source.empty()||otherSl.source=="none"||otherSl.source=="hidden")continue;
                  recordShort(otherGroupShorts,otherSl.source);
                }
              }
              bool anyUpdated=false;
              for(size_t i=0;i<stIt->second.slots.size();++i){
                const auto& baseId=stIt->second.slots[i];
                auto defIt=ownerPkg.program->actorSlots.find(baseId);
                if(defIt==ownerPkg.program->actorSlots.end()||!defIt->second.IsHumanActor())continue;
                auto& slotState=s->stage->slots[baseId];
                if(i==0){
                  const std::string cur=slotState.source.empty()?defIt->second.defaultSource:slotState.source;
                  const std::string curSc=EiemAnim::AnimTimelineEngine::ResolveSourceShortCode(cur,&squadShorts);
                  if(!cur.empty()&&cur!="none"&&cur!="hidden"&&(curSc.empty()||!otherGroupShorts.count(curSc))){
                    recordShort(usedShort,cur);
                    continue;
                  }
                }
                auto tryPool=[&](const std::vector<std::string>& pool,bool avoidOtherGroups)->bool{
                  for(const auto& cand:pool){
                    const auto sc=EiemAnim::AnimTimelineEngine::ResolveSourceShortCode(cand,&squadShorts);
                    if(!sc.empty()&&(usedShort.count(sc)||(avoidOtherGroups&&otherGroupShorts.count(sc))))continue;
                    std::string norm;
                    if(IsValidStageSlotSource(defIt->second,cand,norm)){
                      if(slotState.source!=norm){slotState.source=norm;anyUpdated=true;}
                      recordShort(usedShort,norm);
                      return true;
                    }
                  }
                  return false;
                };
                if(!tryPool(primaryCands,true))
                  if(!tryPool(fallbackCands,true))
                    if(!tryPool(primaryCands,false))
                      tryPool(fallbackCands,false);
              }
              if(anyUpdated)publish=true;
            }
          }
        }
      }
      continue;
    }
    auto entry=controlOwners.find(command.package);
    const Package* owner=entry==controlOwners.end()?nullptr:entry->second;
    if(!owner) continue;
    if(command.action==Action::GuiEnabled) {
      auto enabled=customGuiEnabled.find(owner->id);
      if(enabled==customGuiEnabled.end()||(command.value!=0&&command.value!=1))continue;
      if(enabled->second!=(command.value!=0)) {
        enabled->second=command.value!=0;
        if(!enabled->second)panel.CloseGui(owner->id);
        keySettings.Capture(*owner,enabled->second,true);publish=true;
      }
      continue;
    }
    if(scripted) {
      auto enabled=customGuiEnabled.find(owner->id);
      if(enabled!=customGuiEnabled.end()&&enabled->second&&command.scope&&panel.GuiSession(owner->id)==command.scope)
        publish=RunGuiRequests(*owner,command.requests,changed)||publish;
      continue;
    }
    if(command.action==Action::Keyboard){
      if(!EiemControlPanel::HasKeys(*owner)||(command.value!=0&&command.value!=1))continue;
      bool enabled=command.value!=0;if(keySwitchEnabled.at(owner->id)!=enabled){
        keySwitchEnabled.at(owner->id)=enabled;keySettings.Capture(*owner,enabled);publish=true;
        for(const auto& key:owner->bindings)held[owner->id+"/"+key.id]=sample(key.key);
        for(auto& binding:animationKeys)if(controlGraph->at(binding.package).id==owner->id)
          binding.held=AnimationKeyDown(binding.chord,sample);
         if(owner->program)for(const auto& event:owner->program->events)held[owner->id+"/"+event.id]=sample(event.key);
      }continue;
    }
    if(command.action==Action::InvokeAction){auto a=owner->program?owner->program->actions.find(command.name):std::map<std::string,EiemControlProgram::Action>::const_iterator{};
      if(owner->program&&a!=owner->program->actions.end()&&a->second.exposed)
        publish=RunAction(*owner,command.name,0,changed,EventSource::PanelShortcut)||publish;
      continue;}
    if(command.action==Action::CameraToggle){
      if(command.value==0||command.value==1){
        const bool nextOn=command.value!=0;
        if(stageEngine.CameraEnabled(owner->id)!=nextOn||stageEngine.global.defaultCameraEnabled!=nextOn){
          stageEngine.global.defaultCameraEnabled=nextOn;
          auto& op=stageEngine.packagePrefs[owner->id];
          op.cameraEnabled=nextOn;op.hasCameraOverride=true;
          if(controlGraph){
            for(const auto& pkg:*controlGraph){
              auto& pp=stageEngine.packagePrefs[pkg.id];
              if(stageEngine.CameraEnabled(pkg.id)!=nextOn||pkg.id==owner->id){
                pp.cameraEnabled=nextOn;pp.hasCameraOverride=true;
                if(EiemEntryPreferences::HasStageFeatures(pkg))CaptureStage(pkg.id);
              }
            }
          }else{
            CaptureStage(owner->id);
          }
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageFollowToggle){
      if(command.value==0||command.value==1){
        const bool nextOn=command.value!=0;
        auto& pp=stageEngine.packagePrefs[owner->id];
        if(pp.followMainActor!=nextOn){
          pp.followMainActor=nextOn;
          CaptureStage(owner->id);
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageModeSet){
      EiemAnim::StageMode nextMode=EiemAnim::StageMode::Replace;
      bool valid=false;
      if(const auto* req=std::get_if<EiemAnim::CmdStageModeSet>(&command.payload)){
        nextMode=req->mode;valid=true;
      }else if(command.value==0||command.value==1){
        nextMode=(command.value!=0)?EiemAnim::StageMode::Free:EiemAnim::StageMode::Replace;valid=true;
      }
      if(valid&&(stageEngine.PackageStageMode(owner->id)!=nextMode||stageEngine.global.defaultStageMode!=nextMode)){
        stageEngine.global.defaultStageMode=nextMode;
        auto syncPkgMode=[&](const Package& pkg){
          auto& pp=stageEngine.packagePrefs[pkg.id];
          pp.nextGroupMode=nextMode;pp.hasModeOverride=true;pp.modeFromUser=true;
          if(!stageEngine.HasSessionsForPackage(pkg.id))RuntimeStage::ResetModeBindings(pkg.id);
          if(EiemEntryPreferences::HasStageFeatures(pkg))CaptureStage(pkg.id);
        };
        if(controlGraph){
          for(const auto& pkg:*controlGraph){
            if(pkg.id==owner->id||EiemEntryPreferences::HasStageFeatures(pkg))syncPkgMode(pkg);
          }
        }else{
          syncPkgMode(*owner);
        }
        publish=true;
      }
      continue;
    }
    if(command.action==Action::AudioToggle){
      if(command.value==0||command.value==1){
        const bool nextOn=command.value!=0;
        if(stageEngine.AudioEnabled(owner->id)!=nextOn){
          stageEngine.packagePrefs[owner->id].audioEnabled=nextOn;
          CaptureStage(owner->id);
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::AudioVolume){
      if(std::isfinite(command.value)){
        const double nextVol=std::clamp(command.value,0.0,2.0);
        if(std::fabs(stageEngine.AudioVolume(owner->id)-nextVol)>1e-4){
          stageEngine.packagePrefs[owner->id].audioVolume=nextVol;
          CaptureStage(owner->id);
          publish=true;
        }
      }
      continue;
    }
    auto& values=variables.at(owner->id);
    auto animation=owner->shapeAnimations.find(command.name);
    if(owner->program){
      if(owner->program->stages.count(command.name)&&
         (command.action==Action::AnimationStop||command.action==Action::AnimationPause)){
        using Instruction=EiemControlProgram::Instruction;
        const auto op=command.action==Action::AnimationPause?Instruction::Pause:Instruction::Stop;
        publish=SubmitValues(*owner,{},{{op,command.name}},changed,command.name)||publish;
        continue;
      }
      const auto timeline=owner->program->timelines.find(command.name);
      if(timeline!=owner->program->timelines.end()&&
         (command.action==Action::AnimationSelect||command.action==Action::AnimationPlay||
          command.action==Action::AnimationPause||command.action==Action::AnimationStop||
          command.action==Action::AnimationSeek||command.action==Action::AnimationSpeed||
          command.action==Action::AnimationReset)){
        using Instruction=EiemControlProgram::Instruction;
        const bool isStageTl=!timeline->second.stage.empty()&&owner->program->stages.count(timeline->second.stage)!=0;
        if(command.action==Action::AnimationStop){
          publish=SubmitValues(*owner,{},{{Instruction::Stop,command.name}},changed,command.name)||publish;
        }else if(command.action==Action::AnimationPlay){
          stageEngine.packagePrefs[owner->id].selectedTimeline=command.name;
          publish=SubmitValues(*owner,{},{{Instruction::Play,command.name}},changed,command.name)||publish;
        }else if(command.action==Action::AnimationPause){
          if(isStageTl||animations.at(owner->id).TimelinePlaying(command.name))
            publish=SubmitValues(*owner,{},{{Instruction::Pause,command.name}},changed,command.name)||publish;
        }else if(command.action==Action::AnimationSeek){
          if(std::isfinite(command.value)){
            if(isStageTl){
              if(const auto sid=stageEngine.FindActiveMasterForStage(owner->id,timeline->second.stage)){
                if(stageEngine.Seek(sid,command.value)){Changed(owner->id);publish=true;}
              }
            }else try{
              auto& player=animations.at(owner->id);
              auto next=player;
              if(!next.TimelinePlaying(command.name))next.PlayTimeline(*owner,command.name);
              if(next.TimelinePlaying(command.name)){
                next.SeekTimeline(*owner,command.name,command.value);
                next.ResolveBoneOutputs(*owner);
                publish=ObservePartVisibility(*owner,command.name,EventSource::Panel,[&]{
                  std::swap(player,next);
                  Changed(owner->id);
                  programErrors.erase(owner->id);
                  return true;
                })||publish;
              }
            }catch(const std::exception& error){publish=ControlError(*owner,command.name,error)||publish;}
          }
        }else if(command.action==Action::AnimationSpeed||command.action==Action::AnimationReset){
          auto& player=animations.at(owner->id);
          const auto* leader=player.TimelineLeaderClip(*owner,command.name);
          if(leader&&!leader->speedVariable.empty()){
            bool allowed=true;
            auto d=owner->program->parameters.find(leader->speedVariable);
            if(d!=owner->program->parameters.end()&&(!d->second.exposed||d->second.IsReadOnly()))allowed=false;
            if(allowed){
              const double speed=command.action==Action::AnimationReset?leader->speed:command.value;
              if(std::isfinite(speed)&&speed>0)
                publish=SubmitValues(*owner,{{leader->speedVariable,speed}},{},changed,command.name)||publish;
            }
          }
        }else{
          // AnimationSelect on a Timeline ONLY selects the draft action for the NEXT playback group
          // and auto-populates its draft cast — NEVER stops or hijacks running groups!
          auto& prefs=stageEngine.packagePrefs[owner->id];
          const bool changedSel=prefs.selectedTimeline!=command.name;
          prefs.selectedTimeline=command.name;
          bool filled=false;
          if(isStageTl)filled=AutoFillDraftForStage(*owner,timeline->second.stage,false);
          if(changedSel||filled)publish=true;
        }
        continue;
      }
    }
    if(command.action==Action::AnimationSeek){
      if(animation!=owner->shapeAnimations.end())
        publish=SeekAnimation(*owner,animation->second,command.value)||publish;
      continue;
    }
    if(command.action==Action::AnimationSelect||command.action==Action::AnimationPlay||command.action==Action::AnimationPause||command.action==Action::AnimationStop||command.action==Action::AnimationSpeed||command.action==Action::AnimationReset){
      if(animation==owner->shapeAnimations.end())continue;const auto& clip=animation->second;auto& player=animations.at(owner->id);auto& playback=player.clips.at(clip.id);
      if(command.action==Action::AnimationSelect){
        if(!playback.playing)
          publish=SwitchAnimationGroup(*owner,clip,changed)||publish;
        else if(player.selectedGroup!=clip.id){player.selectedGroup=clip.id;publish=true;}
      }else if(command.action==Action::AnimationSpeed||command.action==Action::AnimationReset){
        const auto* group=player.TimelineOf(clip.id);
        const ShapeAnimation* leader=group?player.TimelineLeaderClip(*owner,*group):&clip;
        if(!leader||leader->speedVariable.empty())continue;
        if(owner->program){auto d=owner->program->parameters.find(leader->speedVariable);if(d!=owner->program->parameters.end()&&(!d->second.exposed||d->second.IsReadOnly()))continue;}
        double speed=command.action==Action::AnimationReset?leader->speed:command.value;
        publish=SubmitValues(*owner,{{leader->speedVariable,speed}},{},changed,clip.id)||publish;
      }else if(command.action!=Action::AnimationPause||playback.playing){
        auto op=command.action==Action::AnimationPlay?EiemControlProgram::Instruction::Play:
          command.action==Action::AnimationStop?EiemControlProgram::Instruction::Stop:EiemControlProgram::Instruction::Pause;
        const auto* group=command.action==Action::AnimationStop?player.TimelineOf(clip.id):nullptr;
        const std::string target=group?*group:clip.id;
        publish=SubmitValues(*owner,{},{{op,target}},changed,target)||publish;
      }continue;
    }
    if(command.action==Action::Value||command.action==Action::ExternalValue) {
      auto control=owner->controls.find(command.name);const EiemControlProgram::Parameter* parameter=nullptr;
      if(owner->program){auto d=owner->program->parameters.find(command.name);if(d!=owner->program->parameters.end())parameter=&d->second;}
      if(parameter){if(!parameter->exposed||parameter->IsReadOnly())continue;try{parameter->Validate(command.value);}catch(const std::exception&){continue;}}
      else if(control==owner->controls.end() || !std::isfinite(command.value) ||command.value<control->second.minimum || command.value>control->second.maximum) continue;
      const auto source=command.action==Action::ExternalValue?EventSource::External:EventSource::Panel;
      publish=SubmitValues(*owner,{{command.name,command.value}},{},changed,command.name,source)||publish;
    } else {
      auto binding=std::find_if(owner->bindings.begin(),owner->bindings.end(),[&](const Binding& b){return b.id==command.name;});
      if(binding==owner->bindings.end()) {
        if((command.action==Action::Invoke ||
            (command.action==Action::ExternalInvoke&&keySwitchEnabled.at(owner->id))) &&
           owner->program) {
          auto act=owner->program->actions.find(command.name);
          if(act!=owner->program->actions.end()&&act->second.exposed) {
            const auto source=command.action==Action::ExternalInvoke?EventSource::ExternalShortcut:EventSource::PanelShortcut;
            publish=RunAction(*owner,command.name,0,changed,source)||publish;
          }
        }
        continue;
      }
      if(command.action==Action::Hold && binding->type=="hold" && (command.value==0 || command.value==1)) {
        if(command.value==1){uiHold=binding->id;uiHoldPackage=owner->id;}
        else if(uiHoldPackage==owner->id&&uiHold==binding->id){uiHold.clear();uiHoldPackage.clear();}
      }
      else if((command.action==Action::Invoke ||
              (command.action==Action::ExternalInvoke&&keySwitchEnabled.at(owner->id))) && binding->type!="hold") {
        const auto source=command.action==Action::ExternalInvoke?EventSource::ExternalShortcut:EventSource::PanelShortcut;
        publish=SubmitValues(*owner,{{binding->variable,Advance(*binding,values.at(binding->variable),0)}},{},changed,binding->id,source)||publish;
      }
    }
  }
  const bool nowPanelOpen=panel.open.load();
  const bool justOpened=(nowPanelOpen&&!wasPanelOpen);
  if(justOpened&&(collectLiveCharacters||panelSnapshotDirty))publish=true;
  else if(nowPanelOpen&&panelSnapshotDirty&&GetTickCount64()-lastPanelPublish>=33)publish=true;
  panelClosedThisFrame=(!nowPanelOpen&&wasPanelOpen);
  wasPanelOpen=nowPanelOpen;
  if(!focused || !panel.open){uiHold.clear();uiHoldPackage.clear();}
  Capture(changed);if(publish || !changed.empty()) PublishPanel(true);
}
void PollControls(bool focused,double elapsed,bool (*sample)(const EiemKeyChord&)=Down) {
  Require(std::isfinite(elapsed) && elapsed>=0 && sample,"runtime input sample");
  if(fastPollRevision!=revision)RebuildFastPollIndex();
  std::set<std::string> changed;bool publish=false;
  const bool editingText=panel.editingText;
  const bool panelVisible=panel.open||editingText;
  const bool cgBlocked=videoCgActive;
  const auto toggleChord=settings.ToggleModsChord();
  const auto reserved=[&](const EiemKeyChord& chord){return chord==toggleChord;};
  const auto rendered=[](const Package& package){
    const bool hasMeshPart=std::any_of(package.parts.begin(),package.parts.end(),
      [](const auto& row){return !row.second.mesh.empty();});
    return !hasMeshPart||(shortcutModelRendered&&shortcutModelRendered(package.id));
  };
  // Deduplicate real Win32 Down() calls per unique (vk, modifiers) within a frame;
  // custom test sample callbacks remain uncached so call-count tests stay exact.
  const bool dedupChords=(sample==Down);
  std::pair<uint64_t,bool> chordCache[64];
  size_t chordCacheCount=0;
  auto sampleFast=[&](const EiemKeyChord& chord)->bool{
    if(!dedupChords)return sample(chord);
    const uint64_t packed=(uint64_t(chord.modifiers)<<32)|uint64_t(chord.vk);
    for(size_t i=0;i<chordCacheCount;++i)if(chordCache[i].first==packed)return chordCache[i].second;
    const bool v=sample(chord);
    if(chordCacheCount<64)chordCache[chordCacheCount++]={packed,v};
    return v;
  };
  const bool hasUiHold=focused&&panel.open&&!uiHoldPackage.empty();
  for (const auto& slot : fastPollKeys) {
    const auto& key = *slot.key;
    // Observe physical edges even while unfocused; returning to the game with
    // an already-held cycle key must not manufacture a new press.
    const bool physical = !reserved(key.key) && sampleFast(key.key);
    const bool previous = *slot.heldPtr;
    *slot.heldPtr = physical;
    if (dedupChords) EiemShortcutInput::vkFrame.NotePhysical(key.key.vk, physical, previous);
    const bool latchedTap = dedupChords && !slot.isHold && !reserved(key.key) && !panelClosedThisFrame &&
                            !physical && !previous && EiemShortcutInput::vkFrame.LatchedChord(key.key, false);
    const bool pkgKeyEnabled = *slot.enabled;
    const bool down = focused && !cgBlocked && pkgKeyEnabled && !panelVisible && (physical || latchedTap);
    const bool uiDown = hasUiHold && !cgBlocked && slot.isHold && (*slot.packageId == uiHoldPackage) && (key.id == uiHold);
    if (!uiDown && !down && physical == previous) continue;
    const double before = *slot.varPtr;
    if (uiDown || (down && (slot.isHold || latchedTap || EiemInputCode::Press(key.key.vk, previous)) && rendered(*slot.owner)))
      publish = SubmitValues(*slot.owner, {{key.variable, Advance(key, before, elapsed)}}, {}, changed, key.id,
                             uiDown ? EventSource::PanelShortcut : EventSource::Keyboard) || publish;
    const double value = *slot.varPtr;
    if (physical != previous || latchedTap || (before != value && !slot.isHold))
      Log("[CONTROL-RUNTIME-KEY] package=%s binding=%s vk=%u down=%d focused=%d enabled=%d panel=%d value=%.6g",
          slot.packageId->c_str(), key.id.c_str(), key.key.vk, int(physical || latchedTap), int(focused), int(pkgKeyEnabled), int(panel.open.load()), value);
  }
  if(controlGraph)for(auto& binding:animationKeys){
    const auto& p=controlGraph->at(binding.package);
    const bool physical=!reserved(binding.chord)&&AnimationKeyDown(binding.chord,sample);
    if(dedupChords)EiemShortcutInput::vkFrame.NotePhysical(binding.chord.vk,physical,binding.held);
    const bool latchedTap=dedupChords&&!reserved(binding.chord)&&!physical&&!binding.held&&
                          EiemShortcutInput::vkFrame.LatchedChord(binding.chord,true);
    const bool pressed=latchedTap||(physical&&EiemInputCode::Press(binding.chord.vk,binding.held));
    binding.held=physical;
    if(!pressed)continue;
    const bool enabled=keySwitchEnabled.at(p.id);
    const bool isRendered=rendered(p);
    Log("[CONTROL-ANIMATION-KEY] mod=%s vk=%u focused=%d enabled=%d rendered=%d editing=%d story=%d cg=%d",
      p.id.c_str(),binding.chord.vk,int(focused),int(enabled),int(isRendered),int(editingText),int(storyOwnsAnimation),int(cgBlocked));
    if(!focused||editingText||cgBlocked||!enabled||!isRendered)continue;
    const auto& player=animations.at(p.id);
    if(binding.groups.size()==1){
      const auto& id=binding.groups.front();
      if(player.clips.at(id).playing)
        publish=SubmitValues(p,{},{{EiemControlProgram::Instruction::Stop,id}},changed,id,EventSource::Keyboard)||publish;
      else publish=SubmitValues(p,{},{{EiemControlProgram::Instruction::Play,id}},changed,id,EventSource::Keyboard)||publish;
    }else{
      auto current=std::find(binding.groups.begin(),binding.groups.end(),player.selectedGroup);
      if(current==binding.groups.end()){
        uint64_t latest=0;
        for(auto group=binding.groups.begin();group!=binding.groups.end();++group){
          const auto& state=player.clips.at(*group);
          if(state.playing&&(current==binding.groups.end()||state.activation>latest)){
            current=group;
            latest=state.activation;
          }
        }
      }
      auto next=current==binding.groups.end()?binding.groups.begin():std::next(current);
      if(next==binding.groups.end())next=binding.groups.begin();
      const auto& clip=p.shapeAnimations.at(*next);
      publish=SwitchAnimationGroup(p,clip,changed,&binding.groups,EventSource::Keyboard)||publish;
    }
  }
  for (const auto& slot : fastPollEvents) {
    const auto& event = *slot.event;
    const bool physical = !reserved(event.key) && sampleFast(event.key);
    const bool before = *slot.heldPtr;
    *slot.heldPtr = physical;
    if (dedupChords) EiemShortcutInput::vkFrame.NotePhysical(event.key.vk, physical, before);
    const bool latchedTap = dedupChords && slot.triggerKind == 0u && !reserved(event.key) &&
                            (slot.allowWhilePanelOpen || !panelClosedThisFrame) &&
                            !physical && !before && EiemShortcutInput::vkFrame.LatchedChord(event.key, false);
    const bool fire = slot.triggerKind == 2u ? physical
                    : slot.triggerKind == 1u ? (before && !physical)
                                             : (latchedTap || (physical && EiemInputCode::Press(event.key.vk, before)));
    const bool uiBlocked = slot.allowWhilePanelOpen ? editingText : panelVisible;
    if (fire && focused && !cgBlocked && !uiBlocked && *slot.enabled && rendered(*slot.owner)) {
      const double dt = slot.triggerKind == 2u ? elapsed : 0;
      publish = RunAction(*slot.owner, event.action, dt, changed, EventSource::Keyboard) || publish;
    }
  }
  Capture(changed);if(publish||!changed.empty()) PublishPanel(false);
}
bool SyncAudioTimeline(size_t index,const std::string& timeline,double time){
  const auto& package=controlGraph->at(index);
  auto& player=animations.at(package.id);
  const bool mayScalar=player.MayChangeScalarOutputs();
  if(!player.SyncTimelineTime(package,timeline,time))return false;
  if(mayScalar)Changed(package.id);
  dirtyPanelPlayback.insert(index);
  return !player.TimelinePlaying(timeline);
}
void AdvanceAnimations(double elapsed,bool loadingNow=false){
  if(!active.load(std::memory_order_relaxed)||panel.modsHidden||panel.stopping)return;
  bool immediate=false;
  if(controlGraph)for(auto index:animationPackages){const auto& p=controlGraph->at(index);
    try{
      auto& player=animations.at(p.id);
      if(player.IsIdle()&&!animationErrors.count(p.id))
        continue;
      const double pkgElapsed=(loadingNow||SuspendForVideoCg()||stageEngine.IsPackageWaitingForLead(p.id))?0.0:elapsed;
      const bool mayScalar=player.MayChangeScalarOutputs();
      const bool materialOnly=mayScalar&&materialOnlyAnimPackages.count(p.id)!=0;
      const auto clocks=player.AdvancingClockCount();
      const auto advance=[&]{
        const bool changed=player.Advance(p,variables.at(p.id),pkgElapsed);
        if(changed||player.LastVisited()!=0){
          if(materialOnly)ChangedMaterialAnimation(p.id);
          else if(mayScalar)Changed(p.id);
          dirtyPanelPlayback.insert(index);
        }
        return animationErrors.erase(p.id)!=0||clocks!=player.AdvancingClockCount();
      };
      const bool status=(mayScalar&&!materialOnly)?ObservePartVisibility(p,"animation",EventSource::Animation,advance):advance();
      if(status){dirtyPanelPlayback.insert(index);immediate=true;}
    }catch(const std::exception& e){bool different=animationErrors[p.id]!=e.what();
      if(different)Log("[CONTROL-ANIMATION-GAP] mod=%s reason=%s",p.id.c_str(),e.what());
      animationErrors[p.id]=e.what();
      if(different){dirtyPanelPlayback.insert(index);immediate=true;}
    }
  }
  bool stageTicked=false,stageFinished=false;
  std::set<std::string> stageScalarPkgs;
  if(controlGraph&&!panel.modsHidden&&!panel.stopping&&!SuspendForVideoCg()&&stageEngine.HasAnyStageSessions()){
    stageEngine.AdvanceStageSessions(elapsed,controlOwners,animations,effectiveValues,revision,
                                     ProtectNativeAnimation(),loadingNow,stageTicked,stageFinished,stageScalarPkgs);
    for(const auto& pkgId:stageScalarPkgs){
      auto pIt=animations.find(pkgId);
      if(pIt!=animations.end()&&!pIt->second.trackOwners.empty()){
        if(auto oIt=controlOwners.find(pkgId);oIt!=controlOwners.end()&&oIt->second){
          ObservePartVisibility(*oIt->second,"animation",EventSource::Animation,[&]{
            Changed(pkgId);
            return true;
          });
        }else{
          Changed(pkgId);
        }
      }
    }
  }
  if(stageFinished)PublishPanel(true);
  else PublishPanelPlayback(immediate,stageTicked);
}
#ifndef EIEM_RUNTIME_CONTROLS_TYPES_DEFINED
struct FaceDirective {
  const EiemControlProgram::FaceRule* rule=nullptr;
  double weight=0;
};
#endif
void DispatchInteractEvents(const std::vector<RuntimePointer::FiredEvent>& events,double elapsed) noexcept {
  if(events.empty()||!controlGraph||panel.modsHidden||panel.stopping||SuspendForVideoCg())return;
  std::set<std::string> changed;
  bool publish=false;
  for(const auto& ev:events){
    for(const auto& p:*controlGraph){
      if(disabledAppearanceMods.count(p.id)||!p.program||p.program->interactEvents.empty())continue;
      if(!ev.isGlobal&&p.id!=ev.packageId)continue;
      for(const auto& sub:p.program->interactEvents){
        if(sub.kind!=ev.kind)continue;
        if(sub.handleName!=ev.handleName&&sub.handleId!=ev.handleId)continue;
        try{
          const auto& eff=EffectiveValues(p.id);
          auto result=EiemControlProgram::Execute(*p.program,sub.action,variables.at(p.id),elapsed,
                                                  &eff,nullptr,RuntimePointer::LookupCallback,nullptr,&ev.payload);
          publish=SubmitValues(p,result.updates,result.commands,changed,sub.action,EventSource::Panel)||publish;
        }catch(const std::exception& e){
          publish=ControlError(p,sub.action,e)||publish;
        }
      }
    }
  }
  if(!changed.empty())Capture(changed);
  if(publish)PublishPanel(false);
}
void StepPointerAndSprings(double elapsed) noexcept {
  if((!anyPointerConsumer&&!anySpringConsumer)||!controlGraph||panel.modsHidden||panel.stopping||SuspendForVideoCg())return;
  const uint64_t curMouseRev=RuntimePointer::MouseRevision();
  const uint64_t curInteractRev=RuntimePointer::InteractRevision();
  const bool mouseChanged=(curMouseRev!=lastMouseRevision);
  const bool interactChanged=(curInteractRev!=lastInteractRevision);
  lastMouseRevision=curMouseRev;
  lastInteractRevision=curInteractRev;
  // Direct mouse.*/interact.* FaceRules bypass EffectiveValues(), so explicitly invalidate
  // RuntimeGameBones::negCoreFaceCache whenever their pointer class transitions!
  if((mouseChanged&&hasMouseFaceRules)||(interactChanged&&hasInteractFaceRules))++faceRuleRevision;
  const double dt=std::clamp(elapsed,0.0,0.05);
  const bool panelVis=panel.Visible();
  for(size_t idx=0;idx<controlGraph->size();++idx){
    const auto& p=controlGraph->at(idx);
    if(disabledAppearanceMods.count(p.id)||!p.program)continue;
    const auto& prog=*p.program;
    const bool hasPtrInputs=!prog.pointerInputs.empty();
    const bool hasSprings=!prog.springs.empty();
    if(!hasPtrInputs&&!hasSprings)continue;
    const bool relevantPtrChanged=hasPtrInputs&&((prog.usesMouseTokens&&mouseChanged)||(prog.usesInteractTokens&&interactChanged));
    bool pkgDirty=false;
    if(relevantPtrChanged){
      // Re-evaluate derived values and check if ANY scalar actually changed before invalidating
      // downstream shape / renderer consumers (prevents full-scene re-evaluation on idle mouse move!).
      const auto prevIt=effectiveValues.find(p.id);
      const bool hadPrev=(prevIt!=effectiveValues.end());
      EiemVariables prevCopy;
      if(hadPrev)prevCopy=prevIt->second;
      stateRevisions[p.id]=++valueRevision;
      const auto& nextEff=EffectiveValues(p.id);
      bool scalarChanged=!hadPrev||prevCopy.size()!=nextEff.size();
      if(!scalarChanged){
        for(const auto& [k,nv]:nextEff){
          auto pit=prevCopy.find(k);
          if(pit==prevCopy.end()||std::abs(pit->second-nv)>1e-6){scalarChanged=true;break;}
        }
      }
      if(scalarChanged){
        shapeStateRevisions[p.id]=++shapeValueRevision;
        if(faceRuleOwners.count(p.id))++faceRuleRevision;
        if(globalClothOwners.count(p.id))++globalClothRevision;
        if(globalBonePoseOwners.count(p.id)){
          ++globalBonePoseRevision;
          RefreshGlobalBonePoseNonCustomFlags();
        }
        if(renderRules.surfaceOwners.count(p.id))surfaceDirty=true;
        // Targeted per-package dirty invalidation: ONLY re-evaluate renderers matching rules owned by p.id
        // instead of scanning all 1,000+ scene renderers every frame on mouse/interact/spring motion!
        if(renderRules.rendererRuleOwners.count(p.id)){
          bool nonPtrRuleNeedsRefresh=false;
          for(const auto& rr:prog.rendererRules){
            if(!rr.UsesPointer()){nonPtrRuleNeedsRefresh=true;break;}
          }
          if(nonPtrRuleNeedsRefresh)MarkDirtyRendererRulePackage(p.id);
        }
        pkgDirty=true;
      }
    }
    if(hasSprings&&dt>0.0){
      auto& pkgSprings=springStates[p.id];
      auto& liveVars=variables.at(p.id);
      bool springMoved=false;
      for(const auto& sp:prog.springs){
        if(!sp.input)continue;
        try{
          const auto& eff=EffectiveValues(p.id);
          const double rawTarget=sp.input->EvaluateWith([&](const EiemExpression& node)->double{
            const auto& tok=node.variable;
            if(auto it=eff.find(tok);it!=eff.end())return it->second;
            if(EiemPointerInteract::IsPointerOrInteractToken(tok))return RuntimePointer::ReadToken(tok);
            throw std::runtime_error("missing spring variable: "+tok);
          });
          if(!std::isfinite(rawTarget))continue;
          const double target=std::clamp(rawTarget,sp.minimum,sp.maximum);
          auto& sv=pkgSprings[sp.variable];
          if(std::abs(sv.first-target)>1e-6||std::abs(sv.second)>1e-6){
            EiemPointerInteract::StepSpring1D(sv.first,sv.second,target,double(sp.stiffness),double(sp.damping),
                                              dt,sp.minimum,sp.maximum);
            if(std::abs(sv.first-liveVars[sp.variable])>1e-6){
              liveVars[sp.variable]=sv.first;
              springMoved=true;
            }
          }
        }catch(const std::exception& e){
          ControlError(p,sp.id,e);
        }
      }
      if(springMoved){
        ChangedFromSpring(p.id);
        pkgDirty=true;
      }
    }
    if(pkgDirty&&panelVis)dirtyPanelPlayback.insert(idx);
  }
}
void EvaluateFaceRule(const std::string& packageId,const EiemControlProgram::FaceRule& rule,
                      std::vector<FaceDirective>& out) noexcept {
  try {
    const auto& values=EffectiveValues(packageId);
    if(rule.enabled){
      const double en=rule.enabled->EvaluateWith([&](const EiemExpression& node)->double{
        const auto& tok=node.variable;
        if(auto it=values.find(tok);it!=values.end())return it->second;
        if(EiemPointerInteract::IsPointerOrInteractToken(tok))return RuntimePointer::ReadToken(tok);
        throw std::runtime_error("missing variable: "+tok);
      });
      if(!en)return;
    }
    double weight=1.0;
    if(rule.value)weight=rule.value.EvaluateWithPointer(values,RuntimePointer::LookupCallback,nullptr);
    if(!std::isfinite(weight))return;
    out.push_back({&rule,std::clamp(weight,0.0,1.0)});
  }catch(const std::exception& error){
    const auto key=packageId+"/"+rule.id;
    if(faceRuleErrors[key]!=error.what()){
      faceRuleErrors[key]=error.what();
      Log("[CONTROL-FACE-GAP] mod=%s rule=%s reason=%s",packageId.c_str(),rule.id.c_str(),error.what());
    }
  }
}
std::vector<FaceDirective> CollectFaceDirectives(const std::string& character,
                                                 const std::vector<std::string>& modPackages) noexcept {
  std::vector<FaceDirective> out;
  if(panel.modsHidden||panel.stopping||!hasFaceRules)return out;
  for(const auto& id:modPackages){
    if(disabledAppearanceMods.count(id))continue;
    auto found=modFaceRules.find(id);
    if(found==modFaceRules.end())continue;
    for(const auto* rule:found->second)EvaluateFaceRule(id,*rule,out);
  }
  for(auto it=globalFaceRules.rbegin();it!=globalFaceRules.rend();++it){
    if(it->rule->MatchesCharacter(character))EvaluateFaceRule(it->owner->id,*it->rule,out);
  }
  return out;
}
double ShapeValue(const std::string& package,const std::string& variable){return EffectiveValues(package).at(variable);}
} // namespace RuntimeControls
} // namespace Entry
