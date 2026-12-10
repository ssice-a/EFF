#pragma once
#include "eiem_entry_preferences.h"
#include "eiem_shape_snapshot.h"
#include "eiem_control_panel.h"
#include "eiem_mod_key_settings.h"
#include "eiem_material_switch_plan.h"
#include <chrono>
namespace RuntimeStage {
bool ApplyTransformCommand(const std::string& pkgId,const std::string& vStageKey,
                           const std::string& field,double value) noexcept;
bool ToggleExtraGroupPause(const std::string& pkgId,const std::string& vStageKey) noexcept;
bool SeekExtraGroup(const std::string& pkgId,const std::string& vStageKey,double seconds) noexcept;
void FillExtraGroupClockSnapshot(std::map<std::pair<std::string,std::string>,EiemControlPanel::Snapshot::Timeline>& out) noexcept;
void ResetModeBindings(const std::string& pkgId) noexcept;
bool IsPackageWaitingForLead(const std::string& pkgId) noexcept;
void CollectVisibleSceneLeadChoices(std::vector<std::string>& outSources) noexcept;
}
// Numeric author state has no dependency on Unity Meshes or capture lifetime.
namespace RuntimeControls {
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

std::map<std::string,Spec> specs;
const Spec* FindPartSpec(const std::string& marker) {
  if(auto found=specs.find(marker);found!=specs.end())return &found->second;
  size_t baseSize=0;
  if(EiemMaterialSwitch::MarkerScope(marker,baseSize)){
    auto found=specs.find(marker.substr(0,baseSize));
    return found!=specs.end()&&found->second.materialSwitch?&found->second:nullptr;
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
EiemModKeySettings keySettings;
std::map<std::string,bool> held;
EiemControlPanel::Store panel;
struct AnimationKey {size_t package=0;EiemKeyChord chord;std::vector<std::string> groups;bool held=false;};
std::vector<AnimationKey> animationKeys;
std::vector<size_t> animationPackages;
bool storyOwnsAnimation=false;
bool storyAnimationContract=true;
bool ProtectNativeAnimation() noexcept {return storyOwnsAnimation||!storyAnimationContract;}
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
std::map<std::string,bool> customGuiEnabled;
std::map<std::string,bool> cameraEnabled;
std::map<std::string,bool> followMainActor;
std::map<std::string,int> stageMode; // 0=Replace (default), 1=Free
std::map<std::string,bool> audioEnabled;
std::map<std::string,double> audioVolume;
int stageAudioMixMode=1;
double stageAudioMaxDist=20.0;
bool stageAudioUiOverride=false;
bool stageStandInClothEnabled=true;
std::shared_ptr<const std::vector<EiemControlPanel::StageActorChoice>> globalStageSquadChoices;
std::shared_ptr<const std::vector<EiemControlPanel::StageActorChoice>> globalStageGameChoices;
std::map<std::string,std::string> timelineSelection;
bool CameraEnabled(const std::string& package) noexcept {
  auto it=cameraEnabled.find(package);
  return it==cameraEnabled.end()||it->second;
}
int StageMode(const std::string& package) noexcept {
  auto it=stageMode.find(package);
  return it==stageMode.end()?0:(it->second==1?1:0);
}
bool StageIsReplaceMode(const std::string& package) noexcept {
  return StageMode(package)==0;
}
const EiemControlProgram::Program::Stage* FindStageDef(const std::string& package,const std::string& vStageKey) noexcept {
  if(!controlGraph||vStageKey.empty())return nullptr;
  const auto hashPos=vStageKey.find('#');
  const auto baseStage=hashPos==std::string::npos?vStageKey:vStageKey.substr(0,hashPos);
  for(const auto& p:*controlGraph){
    if(p.id!=package||!p.program)continue;
    if(auto it=p.program->stages.find(baseStage);it!=p.program->stages.end())return &it->second;
  }
  return nullptr;
}
bool StageAllowTransform(const std::string& package,const std::string& vStageKey) noexcept {
  const bool isReplace=StageIsReplaceMode(package);
  if(const auto* st=FindStageDef(package,vStageKey))return st->EffectiveAllowTransform(isReplace);
  return !isReplace;
}
bool StageYieldsInStory(const std::string& package,const std::string& vStageKey) noexcept {
  const bool isReplace=StageIsReplaceMode(package);
  if(const auto* st=FindStageDef(package,vStageKey))
    return st->EffectiveInStory(isReplace)==EiemControlProgram::Program::Stage::StoryPolicy::Yield;
  return !isReplace;
}
bool FollowMainActor(const std::string& package) noexcept {
  if(!StageIsReplaceMode(package))return false; // Free mode never follows the main character.
  auto it=followMainActor.find(package);
  return it==followMainActor.end()||it->second;
}
bool AudioEnabled(const std::string& package) noexcept {
  auto it=audioEnabled.find(package);
  return it==audioEnabled.end()||it->second;
}
double AudioVolume(const std::string& package) noexcept {
  auto it=audioVolume.find(package);
  return it==audioVolume.end()?1.0:std::clamp(it->second,0.0,2.0);
}
uint64_t revision=0, scopeRevision=0;
uint64_t valueRevision=0;
std::map<std::string,EiemVariables> effectiveValues;
std::map<std::string,std::set<std::string>> continuousChannels;
std::map<std::string,std::string> programErrors;
std::map<std::string,std::string> effectiveErrors;
std::map<std::string,std::string> animationErrors;
std::map<std::string,uint64_t> stateRevisions,effectiveRevisions;
std::map<std::string,const Package*> controlOwners;
std::map<std::pair<std::string,std::string>,std::vector<EiemControlPanel::StageActorChoice>> stageSlotChoices;
std::map<std::pair<std::string,std::string>,std::string> stageSlotSelection;
std::map<std::pair<std::string,std::string>,std::string> stageDraftSlotSelection;
std::map<std::pair<std::string,std::string>,std::vector<int>> stageExtraGroups;
std::map<std::pair<std::string,std::string>,std::string> stageExtraSlotProfiles;
std::map<std::pair<std::string,std::string>,std::string> stageGroupTimeline;
std::map<std::pair<std::string,std::string>,bool> stageGroupAudioEnabled;
std::map<std::pair<std::string,std::string>,double> stageGroupAudioVolume;
std::map<std::pair<std::string,std::string>,uint64_t> stageGroupActivation;
uint64_t nextStageGroupActivation=0;
std::map<std::pair<std::string,std::string>,EiemControlPanel::StageGroupTransform> stageGroupTransforms;
std::map<std::pair<std::string,std::string>,bool> stageWaitingForLead;
std::pair<std::string,std::string> stageFreeMoveTarget;
EiemControlPanel::StageGroupTransform GetStageGroupTransform(const std::string& pkgId,const std::string& vStageKey) noexcept {
  auto it=stageGroupTransforms.find({pkgId,vStageKey});
  return it==stageGroupTransforms.end()?EiemControlPanel::StageGroupTransform{}:it->second;
}
std::string StageGroupTimelineId(const std::string& pkgId,const std::string& vStageKey) noexcept {
  auto it=stageGroupTimeline.find({pkgId,vStageKey});
  return it==stageGroupTimeline.end()?std::string{}:it->second;
}
bool StageGroupAudioEnabled(const std::string& pkgId,const std::string& vStageKey) noexcept {
  if(vStageKey.empty())return true;
  auto it=stageGroupAudioEnabled.find({pkgId,vStageKey});
  return it==stageGroupAudioEnabled.end()||it->second;
}
double StageGroupAudioVolume(const std::string& pkgId,const std::string& vStageKey) noexcept {
  if(vStageKey.empty())return 1.0;
  auto it=stageGroupAudioVolume.find({pkgId,vStageKey});
  return it==stageGroupAudioVolume.end()?1.0:std::clamp(it->second,0.0,2.0);
}
uint64_t StageGroupActivation(const std::string& pkgId,const std::string& vStageKey) noexcept {
  if(vStageKey.empty())return 0;
  auto it=stageGroupActivation.find({pkgId,vStageKey});
  return it==stageGroupActivation.end()?0:it->second;
}
void TouchStageGroupActivation(const std::string& pkgId,const std::string& vStageKey) noexcept {
  if(!pkgId.empty()&&!vStageKey.empty())stageGroupActivation[{pkgId,vStageKey}]=++nextStageGroupActivation;
}
bool RemoveExtraStageGroup(const Package& pkg,const std::string& stageId,int g) noexcept {
  if(!pkg.program||g<1)return false;
  auto stIt=pkg.program->stages.find(stageId);
  auto gIt=stageExtraGroups.find({pkg.id,stageId});
  if(stIt==pkg.program->stages.end()||gIt==stageExtraGroups.end())return false;
  auto& groups=gIt->second;
  auto pos=std::find(groups.begin(),groups.end(),g);
  if(pos==groups.end())return false;
  groups.erase(pos);
  if(groups.empty())stageExtraGroups.erase(gIt);
  for(const auto& sId:stIt->second.slots){
    const std::pair<std::string,std::string> vk{pkg.id,sId+"#g"+std::to_string(g)};
    stageSlotSelection.erase(vk);
    stageSlotChoices.erase(vk);
    stageExtraSlotProfiles.erase(vk);
  }
  const std::pair<std::string,std::string> vsk{pkg.id,stageId+"#g"+std::to_string(g)};
  stageGroupTimeline.erase(vsk);
  stageGroupAudioEnabled.erase(vsk);
  stageGroupAudioVolume.erase(vsk);
  stageGroupActivation.erase(vsk);
  stageGroupTransforms.erase(vsk);
  stageWaitingForLead.erase(vsk);
  if(stageFreeMoveTarget==vsk)stageFreeMoveTarget={};
  return true;
}
uint64_t StateRevision(const std::string& package) {
  const auto found=stateRevisions.find(package);
  return found==stateRevisions.end()?valueRevision:found->second;
}
using EiemControlRenderRules::DissolveProfiles;
using EiemControlRenderRules::EventSource;
using EiemControlRenderRules::SourceBit;
struct SurfaceRoute {
  const Package* owner;
  const EiemControlRenderRules::CharacterSurface* rule;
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
  const Package* owner;
  const EiemControlProgram::GlobalBonePoseRule* rule;
};
std::vector<ClothRoute> globalCloths;
std::set<std::string> globalClothOwners;
uint64_t globalClothRevision=0;
std::vector<GlobalBonePoseRoute> globalBonePoses;
std::set<std::string> globalBonePoseOwners;
uint64_t globalBonePoseRevision=0;
std::vector<FaceRuleRoute> globalFaceRules;
std::map<std::string,std::vector<const EiemControlProgram::FaceRule*>> modFaceRules;
std::set<std::string> faceRuleOwners;
bool hasFaceRules=false;
uint64_t faceRuleRevision=0;
struct RenderRules {
  std::vector<SurfaceRoute> surfaces;
  std::set<std::string> surfaceOwners;
  std::vector<DissolveRoute> dissolves;
  std::set<std::string> conditionalDissolveOwners;
  std::array<std::shared_ptr<const DissolveProfiles>,static_cast<size_t>(EventSource::Count)> dissolveProfiles;
  std::shared_ptr<const DissolveProfiles> activeDissolves;
};
RenderRules renderRules;
bool dissolveRulesDirty=true;
uint64_t dissolveRulesRevision=0;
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
      auto values=variables.at(p.id);auto player=animations.find(p.id);if(player!=animations.end())for(const auto& v:player->second.output)values[v.first]=v.second;
      if(p.program)values=EiemControlProgram::Evaluate(*p.program,std::move(values));effectiveValues[p.id]=std::move(values);effectiveErrors.erase(p.id);
    }catch(const std::exception& e){if(!effectiveValues.count(p.id))effectiveValues[p.id]=variables.at(p.id);if(effectiveErrors[p.id]!=e.what())Log("[CONTROL-PROGRAM-GAP] mod=%s reason=%s",p.id.c_str(),e.what());effectiveErrors[p.id]=e.what();}
    effectiveRevisions[package]=current;
  }
  auto found=effectiveValues.find(package);return found==effectiveValues.end()?variables.at(package):found->second;
}
struct State {
  RenderRules renderRules;
  std::vector<ClothRoute> globalCloths;
  std::set<std::string> globalClothOwners;
  std::vector<GlobalBonePoseRoute> globalBonePoses;
  std::set<std::string> globalBonePoseOwners;
  std::vector<FaceRuleRoute> globalFaceRules;
  std::map<std::string,std::vector<const EiemControlProgram::FaceRule*>> modFaceRules;
  std::set<std::string> faceRuleOwners;
  bool hasFaceRules=false;
  std::string character;
  std::map<std::string,Spec> specs;
  std::set<std::string> primaryMeshNames;
  std::map<std::string,EiemVariables> variables;
  std::map<std::string,std::vector<Binding>> keys;
  std::map<std::string,EiemShapeAnimation::Player> animations;
  std::map<std::string,bool> held;
  std::shared_ptr<const std::vector<Package>> graph;
  std::map<std::string,bool> keySwitchEnabled;
  std::map<std::string,bool> customGuiEnabled;
  std::map<std::string,bool> cameraEnabled;
  std::map<std::string,bool> followMainActor;
  std::map<std::string,int> stageMode;
  std::map<std::string,bool> audioEnabled;
  std::map<std::string,double> audioVolume;
  std::map<std::string,std::string> timelineSelection;
  std::shared_ptr<EiemControlPanel::Snapshot> panelSnapshot;
  std::vector<AnimationKey> animationKeys;
  std::vector<size_t> animationPackages;
  std::map<std::string,std::set<std::string>> continuousChannels;
  std::map<std::string,EiemVariables> effective;
  std::map<std::string,std::string> effectiveErrors;
  std::map<std::string,uint64_t> stateRevisions,effectiveRevisions;
  std::map<std::string,const Package*> owners;
  std::map<std::pair<std::string,std::string>,std::vector<EiemControlPanel::StageActorChoice>> stageSlotChoices;
  std::map<std::pair<std::string,std::string>,std::string> stageSlotSelection;
  std::map<std::pair<std::string,std::string>,std::string> stageDraftSlotSelection;
  std::map<std::pair<std::string,std::string>,std::vector<int>> stageExtraGroups;
  std::map<std::pair<std::string,std::string>,std::string> stageExtraSlotProfiles;
  std::map<std::pair<std::string,std::string>,std::string> stageGroupTimeline;
  std::map<std::pair<std::string,std::string>,bool> stageGroupAudioEnabled;
  std::map<std::pair<std::string,std::string>,double> stageGroupAudioVolume;
  std::map<std::pair<std::string,std::string>,uint64_t> stageGroupActivation;
  std::map<std::pair<std::string,std::string>,EiemControlPanel::StageGroupTransform> stageGroupTransforms;
  int stageAudioMixMode=1;
  double stageAudioMaxDist=20.0;
};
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
    for(const auto& [slotId,prof]:player.slotProfiles)
      if(!prof.empty())view.stageSlotProfiles[{pkg.id,slotId}]=prof;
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
  state.globalBonePoseOwners.clear();
  state.globalFaceRules.clear();
  state.modFaceRules.clear();
  state.faceRuleOwners.clear();
  state.hasFaceRules=false;
  state.continuousChannels.clear();
  state.stateRevisions.clear();state.effectiveRevisions.clear();state.owners.clear();
  for(size_t i=0;i<state.graph->size();++i){const auto& p=state.graph->at(i);if(!p.shapeAnimations.empty())state.animationPackages.push_back(i);
    if(p.program){
      for(const auto& rule:p.program->surfaces){
        state.renderRules.surfaces.push_back({&p,&rule});
        state.renderRules.surfaceOwners.insert(p.id);
      }
      for(const auto& rule:p.program->dissolves){
        state.renderRules.dissolves.push_back({&p,&rule});
        if(rule.enabled)state.renderRules.conditionalDissolveOwners.insert(p.id);
      }
      for(const auto& rule:p.program->globalCloths)state.globalCloths.push_back({&p,&rule});
      if(!p.program->globalCloths.empty())state.globalClothOwners.insert(p.id);
      for(const auto& rule:p.program->globalBonePoses)state.globalBonePoses.push_back({&p,&rule});
      if(!p.program->globalBonePoses.empty())state.globalBonePoseOwners.insert(p.id);
      for(const auto& rule:p.program->faceRules){
        if(rule.global)state.globalFaceRules.push_back({&p,&rule});
        else state.modFaceRules[p.id].push_back(&rule);
        state.faceRuleOwners.insert(p.id);
        state.hasFaceRules=true;
      }
    }
    state.owners.emplace(p.id,&p);state.stateRevisions.emplace(p.id,0);state.effectiveRevisions.emplace(p.id,0);
    if(p.program)for(const auto& row:p.program->parameters)state.continuousChannels[p.id].insert(row.first);
    std::map<std::pair<UINT,UINT>,size_t> shortcuts;
    for(const auto& row:p.shapeAnimations){
      const auto& chord=row.second.key;
      if(!chord.vk)continue;
      auto [entry,inserted]=shortcuts.emplace(std::make_pair(chord.vk,chord.modifiers),state.animationKeys.size());
      if(inserted)state.animationKeys.push_back({i,chord,{},AnimationKeyDown(chord,Down)});
      state.animationKeys[entry->second].groups.push_back(row.first);
    }
  }
  const auto byPriority=[](const auto& a,const auto& b){return a.rule->priority>b.rule->priority;};
  std::stable_sort(state.renderRules.surfaces.begin(),state.renderRules.surfaces.end(),byPriority);
  std::stable_sort(state.globalCloths.begin(),state.globalCloths.end(),byPriority);
  std::stable_sort(state.globalBonePoses.begin(),state.globalBonePoses.end(),byPriority);
  std::stable_sort(state.globalFaceRules.begin(),state.globalFaceRules.end(),byPriority);
  std::stable_sort(state.renderRules.dissolves.begin(),state.renderRules.dissolves.end(),byPriority);
  const auto& groups=*state.panelSnapshot->characters;
  state.character.clear();
  if(groups.count(selectedCharacter)&&controlGraph&&!controlGraph->empty())state.character=selectedCharacter;
  else state.character=EiemCharacterMods::DefaultGroup(groups);
  state.panelSnapshot->character=state.character;
  state.panelSnapshot->displayNames=SharedDisplayNames();
  state.panelSnapshot->globalStageSquadChoices=globalStageSquadChoices;
  state.panelSnapshot->globalStageGameChoices=globalStageGameChoices;
  state.panelSnapshot->stageStandInClothEnabled=stageStandInClothEnabled;
  if(collectLiveCharacters)state.panelSnapshot->liveCharacters=collectLiveCharacters();
  state.panelSnapshot->keySwitchEnabled=state.keySwitchEnabled;
  state.panelSnapshot->customGuiEnabled=state.customGuiEnabled;
  state.panelSnapshot->values=state.variables;
  state.effectiveErrors.clear();
  for(const auto& p:*state.graph){
    auto& row=state.panelSnapshot->playback[p.id];
    auto values=state.variables.at(p.id);
    for(const auto& v:state.animations.at(p.id).output)values[v.first]=v.second;
    if(p.program)try{
      values=EiemControlProgram::Evaluate(*p.program,std::move(values));
    }catch(const std::exception& e){
      Log("[CONTROL-PROGRAM-GAP] mod=%s phase=prepare reason=%s",p.id.c_str(),e.what());
      state.effectiveErrors[p.id]=e.what();
      row.error=e.what();
      values=state.variables.at(p.id);
    }
    row.effective=values;
    state.effective[p.id]=std::move(values);
  }
  state.panelSnapshot->stageSlotChoices=state.stageSlotChoices;
  state.panelSnapshot->stageSlotSelection=state.stageSlotSelection;
  state.panelSnapshot->stageDraftSlotSelection=state.stageDraftSlotSelection;
  state.panelSnapshot->stageExtraGroups=state.stageExtraGroups;
  state.panelSnapshot->stageGroupTimeline=state.stageGroupTimeline;
  state.panelSnapshot->stageGroupAudioEnabled=state.stageGroupAudioEnabled;
  state.panelSnapshot->stageGroupAudioVolume=state.stageGroupAudioVolume;
  state.panelSnapshot->stageGroupTransforms=state.stageGroupTransforms;
  state.panelSnapshot->stageWaitingForLead=stageWaitingForLead;
  state.panelSnapshot->stageFreeMoveTarget=stageFreeMoveTarget;
  state.panelSnapshot->cameraEnabled=state.cameraEnabled;
  state.panelSnapshot->followMainActor=state.followMainActor;
  state.panelSnapshot->stageMode=state.stageMode;
  state.panelSnapshot->audioEnabled=state.audioEnabled;
  state.panelSnapshot->audioVolume=state.audioVolume;
  state.panelSnapshot->stageAudioMixMode=stageAudioMixMode;
  state.panelSnapshot->stageAudioMaxDist=stageAudioMaxDist;
  state.panelSnapshot->timelineSelection=state.timelineSelection;
  AnimationSnapshot(*state.panelSnapshot,state.animations);
  for(const auto& [k,prof]:state.stageExtraSlotProfiles)
    if(!prof.empty())state.panelSnapshot->stageSlotProfiles[k]=prof;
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
    auto groups=std::make_shared<EiemControlPanel::Snapshot::StageClocks>();
    RuntimeStage::FillExtraGroupClockSnapshot(*groups);
    update->groups=std::move(groups);
  }
  panel.PublishPlayback(std::move(update));
  ResetPanelPlayback();
}
void PublishPanel() {
  auto view=std::make_shared<EiemControlPanel::Snapshot>();
  view->revision=revision;view->scope=scopeRevision;view->character=selectedCharacter;
  view->keySwitchEnabled=keySwitchEnabled;view->graph=controlGraph;view->values=variables;
  view->characters=characterGroups;view->boundAnimations=boundAnimations;
  view->customGuiEnabled=customGuiEnabled;
  view->cameraEnabled=cameraEnabled;
  view->followMainActor=followMainActor;
  view->stageMode=stageMode;
  view->audioEnabled=audioEnabled;
  view->audioVolume=audioVolume;
  view->stageAudioMixMode=stageAudioMixMode;
  view->stageAudioMaxDist=stageAudioMaxDist;
  view->stageStandInClothEnabled=stageStandInClothEnabled;
  view->globalStageSquadChoices=globalStageSquadChoices;
  view->globalStageGameChoices=globalStageGameChoices;
  view->timelineSelection=timelineSelection;
  view->stageSlotChoices=stageSlotChoices;
  view->stageSlotSelection=stageSlotSelection;
  view->stageDraftSlotSelection=stageDraftSlotSelection;
  view->stageExtraGroups=stageExtraGroups;
  view->stageGroupTimeline=stageGroupTimeline;
  view->stageGroupAudioEnabled=stageGroupAudioEnabled;
  view->stageGroupAudioVolume=stageGroupAudioVolume;
  RuntimeStage::FillExtraGroupClockSnapshot(view->stageGroupClocks);
  view->stageGroupTransforms=stageGroupTransforms;
  view->stageWaitingForLead=stageWaitingForLead;
  view->stageFreeMoveTarget=stageFreeMoveTarget;
  view->displayNames=SharedDisplayNames();
  if(collectLiveCharacters)view->liveCharacters=collectLiveCharacters();
  if(controlGraph)for(const auto& p:*controlGraph)CopyPanelEffective(view->playback[p.id],p.id);
  AnimationSnapshot(*view,animations);
  for(const auto& [k,prof]:stageExtraSlotProfiles)
    if(!prof.empty())view->stageSlotProfiles[k]=prof;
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
  normalized=rawSource;
  if(rawSource.rfind("author:",0)==0){
    const auto ref=rawSource.substr(7);
    if(std::find(slot.allowAuthor.begin(),slot.allowAuthor.end(),ref)==slot.allowAuthor.end()){
      const auto full="ActorPrefab"+ref;
      if(std::find(slot.allowAuthor.begin(),slot.allowAuthor.end(),full)!=slot.allowAuthor.end())
        normalized="author:"+full;
    }
  }
  return normalized.empty()||normalized=="none"||normalized=="hidden"||
    (slot.allowSquad&&(normalized=="squad:0"||normalized=="squad:1"||normalized=="squad:2"||normalized=="squad:3"))||
    (normalized.rfind("author:",0)==0&&std::find(slot.allowAuthor.begin(),slot.allowAuthor.end(),normalized.substr(7))!=slot.allowAuthor.end())||
    (slot.allowGame&&normalized.rfind("game:",0)==0&&normalized.size()>5&&normalized.size()<=260&&
     normalized.find('\\')==std::string::npos&&normalized.find("..")==std::string::npos);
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
  if(hasCam)st.camera=CameraEnabled(p.id);
  if(hasStages){
    st.mode=StageIsReplaceMode(p.id)?"replace":"free";
    auto fIt=followMainActor.find(p.id);
    st.follow=(fIt!=followMainActor.end())?fIt->second:StageIsReplaceMode(p.id);
  }
  if(hasAud){
    st.audio=AudioEnabled(p.id);
    st.audioVolume=AudioVolume(p.id);
  }
  if(p.program){
    for(const auto& [slotId,slot]:p.program->actorSlots){
      if(auto it=stageSlotSelection.find({p.id,slotId});it!=stageSlotSelection.end())
        st.slots[slotId]=it->second;
    }
    for(const auto& [stageId,stage]:p.program->stages){
      if(auto it=stageGroupTransforms.find({p.id,stageId});it!=stageGroupTransforms.end()){
        EiemEntryPreferences::StageTransform tf{it->second.dx,it->second.dy,it->second.dz,it->second.yawDeg};
        if(!tf.IsZero())st.transforms[stageId]=tf;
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
void PreviewPreferences(State& state) {
  auto live=controlGraph;
  for(const auto& p:*state.graph) {
    bool changedOwner=false;
    if(live) for(const auto& old:*live) if(old.root==p.root&&old.id!=p.id) changedOwner=true;
    try {
      auto full=preferences.PreviewFull(p,changedOwner);
      state.variables.at(p.id)=std::move(full.values);
      const auto& st=full.stage;
      if(st.mode){
        const int parsedMode=(*st.mode=="free")?1:0;
        state.stageMode[p.id]=parsedMode;
        if(!st.follow)state.followMainActor[p.id]=(parsedMode==0);
      }
      if(st.camera)state.cameraEnabled[p.id]=*st.camera;
      if(st.follow)state.followMainActor[p.id]=*st.follow;
      if(st.audio)state.audioEnabled[p.id]=*st.audio;
      if(st.audioVolume)state.audioVolume[p.id]=std::clamp(*st.audioVolume,0.0,2.0);
      if(p.program){
        for(const auto& [slotId,src]:st.slots){
          auto slotIt=p.program->actorSlots.find(slotId);
          if(slotIt==p.program->actorSlots.end())continue;
          std::string normalized;
          if(IsValidStageSlotSource(slotIt->second,src,normalized))
            state.stageSlotSelection[{p.id,slotId}]=std::move(normalized);
        }
        for(const auto& [stageId,tf]:st.transforms){
          if(!p.program->stages.count(stageId)||tf.IsZero())continue;
          state.stageGroupTransforms[{p.id,stageId}]={tf.dx,tf.dy,tf.dz,tf.yawDeg};
        }
      }
    }
    catch(const std::exception& e) {Log("[CONTROL-STATE-GAP] load=%s reason=%s usingDefaults=1",p.id.c_str(),e.what());}
  }
}
void PrepareAnimations(State& state,const Package& package) {
  auto& player=state.animations[package.id];player.Prepare(package);
}
void InitPackageStageDefaults(State& state,const Package& package) {
  int defaultMode=0; // Replace mode by default
  if(package.program){
    for(const auto& [stageId,stage]:package.program->stages){
      if(!stage.global){
        defaultMode=(stage.mode==EiemControlProgram::Program::Stage::Mode::Free)?1:0;
        break;
      }
    }
    for(const auto& [slotId,slot]:package.program->actorSlots)
      if(!slot.global)state.stageSlotSelection[{package.id,slotId}]=slot.defaultSource;
    if(!package.program->timelines.empty())
      state.timelineSelection[package.id]=package.program->timelines.begin()->first;
  }
  state.stageMode[package.id]=defaultMode;
  state.cameraEnabled[package.id]=true;
  state.followMainActor[package.id]=(defaultMode==0);
  state.audioEnabled[package.id]=true;
  state.audioVolume[package.id]=1.0;
}
State Prepare(const std::shared_ptr<const std::vector<Package>>& graph,const EiemGlobalConfig& config) {
  Require(bool(graph),"runtime control graph unavailable");
  State state;state.graph=graph;
  for (const auto& package:*graph) {
    auto validateKey=[&](const EiemKeyChord& key){Require(!key.vk||(key.vk!=config.reload.vk&&key.vk!=config.gui.vk),"Mod shortcut overlaps a global shortcut: "+package.id);};
    for(const auto& key:package.bindings)validateKey(key.key);
    for(const auto& clip:package.shapeAnimations)validateKey(clip.second.key);
    if(package.program)
      for(const auto& event:package.program->events){validateKey(event.key);state.held[package.id+"/"+event.id]=Down(event.key);}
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
  state.stageAudioMixMode=std::clamp(config.stageAudioMixMode,0,2);
  state.stageAudioMaxDist=std::clamp(config.stageAudioMaxDist,5.0,60.0);
  PreviewPreferences(state);PreparePanel(state);return state;
}
void ResolveGlobalStageTemplates(std::vector<Package>& packages) {
  std::vector<EiemRigProfile::Rule> globalRigProfiles;
  std::map<std::string,EiemControlProgram::Program::ActorPrefab> globalActorPrefabs;
  std::map<std::string,EiemControlProgram::Program::ActorSlot> globalActorSlots;
  std::map<std::string,EiemControlProgram::Program::Stage> globalStages;
  for(const auto& pkg:packages){
    if(!pkg.program)continue;
    for(const auto& rp:pkg.program->rigProfiles)if(rp.global)globalRigProfiles.push_back(rp);
    for(const auto& [id,ap]:pkg.program->actorPrefabs)if(ap.global){
      auto copy=ap;copy.sourcePackage=pkg.id;
      globalActorPrefabs.try_emplace(id,std::move(copy));
    }
    for(const auto& [id,sl]:pkg.program->actorSlots)if(sl.global)globalActorSlots.try_emplace(id,sl);
    for(const auto& [id,st]:pkg.program->stages)if(st.global)globalStages.try_emplace(id,st);
  }
  if(globalRigProfiles.empty()&&globalActorPrefabs.empty()&&globalActorSlots.empty()&&globalStages.empty())return;
  std::stable_sort(globalRigProfiles.begin(),globalRigProfiles.end(),[](const auto& a,const auto& b){
    return std::tie(b.priority,a.order)<std::tie(a.priority,b.order);
  });
  for(auto& pkg:packages){
    if(!pkg.program)continue;
    const auto& src=*pkg.program;
    const bool wantsProfiles=src.usesGlobalRigProfiles||(src.rigProfiles.empty()&&(!src.variants.empty()||!src.stages.empty()||!src.externalStages.empty()));
    const bool wantsStages=!src.externalStages.empty()||!src.externalActorSlots.empty();
    const bool wantsPrefabs=!globalActorPrefabs.empty()&&(wantsStages||!src.stages.empty()||!src.actorSlots.empty());
    if(!wantsProfiles&&!wantsStages&&!wantsPrefabs)continue;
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
State PrepareInstalled(const std::shared_ptr<const std::vector<Package>>& models,
    const std::shared_ptr<const std::vector<Package>>& standalone,const EiemGlobalConfig& config) {
  return Prepare(InstalledGraph(models,standalone),config);
}
void Swap(State& state) noexcept {
  specs.swap(state.specs);variables.swap(state.variables);keys.swap(state.keys);animations.swap(state.animations);
  primaryMeshNames.swap(state.primaryMeshNames);
  held.swap(state.held);controlGraph.swap(state.graph);
  animationKeys.swap(state.animationKeys);animationPackages.swap(state.animationPackages);
  unsigned inputFeatures=0;
  if(controlGraph)for(const auto& package:*controlGraph) {
    inputFeatures|=EiemShortcutInput::FeatureFor(package.customGui.key.vk);
    for(const auto& key:package.bindings) inputFeatures|=EiemShortcutInput::FeatureFor(key.key.vk);
    for(const auto& clip:package.shapeAnimations) inputFeatures|=EiemShortcutInput::FeatureFor(clip.second.key.vk);
    if(package.program)for(const auto& event:package.program->events)
      inputFeatures|=EiemShortcutInput::FeatureFor(event.key.vk);
  }
  EiemShortcutInput::modFeatures.store(inputFeatures,std::memory_order_relaxed);
  std::swap(renderRules,state.renderRules);
  globalCloths.swap(state.globalCloths);
  globalClothOwners.swap(state.globalClothOwners);
  globalBonePoses.swap(state.globalBonePoses);
  globalBonePoseOwners.swap(state.globalBonePoseOwners);
  ++globalBonePoseRevision;
  globalFaceRules.swap(state.globalFaceRules);
  modFaceRules.swap(state.modFaceRules);
  faceRuleOwners.swap(state.faceRuleOwners);
  hasFaceRules=state.hasFaceRules;
  ++faceRuleRevision;
  characterSurface=0;
  surfaceDirty=true;
  dissolveRulesDirty=true;
  partTransitions.clear();
  materialTweens.clear();
  continuousChannels.swap(state.continuousChannels);
  selectedCharacter.swap(state.character);
  keySwitchEnabled.swap(state.keySwitchEnabled);customGuiEnabled.swap(state.customGuiEnabled);
  cameraEnabled.swap(state.cameraEnabled);followMainActor.swap(state.followMainActor);
  stageMode.swap(state.stageMode);
  audioEnabled.swap(state.audioEnabled);audioVolume.swap(state.audioVolume);
  if(!stageAudioUiOverride){
    stageAudioMixMode=state.stageAudioMixMode;
    stageAudioMaxDist=state.stageAudioMaxDist;
  }
  timelineSelection.swap(state.timelineSelection);
  uiHold.clear();uiHoldPackage.clear();boundAnimations.clear();
  ++revision;++scopeRevision;++valueRevision;
  // Reload invalidates every installed owner's output even when its saved
  // variables equal those of the old graph.
  for(auto& [id,version]:state.stateRevisions)version=valueRevision;
  for(auto& [id,version]:state.effectiveRevisions)version=valueRevision;
  effectiveValues.swap(state.effective);stateRevisions.swap(state.stateRevisions);effectiveRevisions.swap(state.effectiveRevisions);controlOwners.swap(state.owners);programErrors.clear();effectiveErrors.swap(state.effectiveErrors);animationErrors.clear();
  stageSlotChoices.swap(state.stageSlotChoices);
  stageSlotSelection.swap(state.stageSlotSelection);
  stageDraftSlotSelection.swap(state.stageDraftSlotSelection);
  stageExtraGroups.swap(state.stageExtraGroups);
  stageExtraSlotProfiles.swap(state.stageExtraSlotProfiles);
  stageGroupTimeline.swap(state.stageGroupTimeline);
  stageGroupAudioEnabled.swap(state.stageGroupAudioEnabled);
  stageGroupAudioVolume.swap(state.stageGroupAudioVolume);
  stageGroupActivation.swap(state.stageGroupActivation);
  stageGroupTransforms.swap(state.stageGroupTransforms);
  stageWaitingForLead.clear();
  if(!stageFreeMoveTarget.first.empty()){
    bool validTarget=false;
    if(auto oIt=controlOwners.find(stageFreeMoveTarget.first);oIt!=controlOwners.end()&&oIt->second&&oIt->second->program){
      const auto& prog=*oIt->second->program;
      const auto hashPos=stageFreeMoveTarget.second.find("#g");
      const auto baseStage=hashPos==std::string::npos?stageFreeMoveTarget.second:stageFreeMoveTarget.second.substr(0,hashPos);
      if(prog.stages.count(baseStage)){
        if(hashPos==std::string::npos){
          validTarget=true;
        }else{
          const int g=std::atoi(stageFreeMoveTarget.second.c_str()+hashPos+2);
          if(auto gIt=stageExtraGroups.find({stageFreeMoveTarget.first,baseStage});
             gIt!=stageExtraGroups.end()&&std::find(gIt->second.begin(),gIt->second.end(),g)!=gIt->second.end())
            validTarget=true;
        }
      }
    }
    if(!validTarget){
      stageFreeMoveTarget={};
      if(state.panelSnapshot)state.panelSnapshot->stageFreeMoveTarget={};
    }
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
  auto next=PrepareInstalled(graph,DemandLoadingProbe::StandalonePackages(DemandLoadingProbe::CurrentInstalledGeneration()),settings.Get());
  Swap(next);
}
void MergeLive(State& next,bool (*sample)(const EiemKeyChord&)=Down) {
  Require(bool(next.graph) && sample,"reload controls candidate missing");
  for(const auto& p:*next.graph) {
    next.keySwitchEnabled[p.id]=keySettings.Preview(p);
    if(!p.customGui.script.empty())next.customGuiEnabled[p.id]=keySettings.Preview(p,true);
    const Package* previous=nullptr;
    if(controlGraph) for(const auto& old:*controlGraph) if(old.id==p.id && old.root==p.root) previous=&old;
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
      if(d.computed)continue;
      next.variables.at(p.id).at(row.first)=p.defaults.at(row.first);
      if(!d.retain||old==previous->program->parameters.end()||old->second.computed||old->second.type!=d.type||!oldValues->second.count(row.first))continue;
      try{auto value=retained(row.first,oldValues->second.at(row.first));d.Validate(value);next.variables.at(p.id).at(row.first)=value;}catch(const std::exception&){}
    }
    for(const auto& key:p.bindings) next.held[p.id+"/"+key.id]=sample(key.key);
    if(previous&&animations.count(p.id))next.animations.at(p.id).RetainCompatible(p,*previous,animations.at(p.id));
    if(previous&&cameraEnabled.count(p.id))next.cameraEnabled[p.id]=cameraEnabled.at(p.id);
    if(previous&&stageMode.count(p.id))next.stageMode[p.id]=stageMode.at(p.id);
    if(previous&&followMainActor.count(p.id))next.followMainActor[p.id]=followMainActor.at(p.id);
    if(previous&&audioEnabled.count(p.id))next.audioEnabled[p.id]=audioEnabled.at(p.id);
    if(previous&&audioVolume.count(p.id))next.audioVolume[p.id]=audioVolume.at(p.id);
    if(p.program){
      if(previous&&timelineSelection.count(p.id)&&p.program->timelines.count(timelineSelection.at(p.id)))
        next.timelineSelection[p.id]=timelineSelection.at(p.id);
      for(const auto& event:p.program->events)next.held[p.id+"/"+event.id]=sample(event.key);
      for(const auto& [slotId,slot]:p.program->actorSlots){
        const std::pair<std::string,std::string> key{p.id,slotId};
        if(previous&&stageSlotSelection.count(key)){
          std::string normalized;
          if(IsValidStageSlotSource(slot,stageSlotSelection.at(key),normalized))
            next.stageSlotSelection[key]=std::move(normalized);
        }
        if(previous&&stageSlotChoices.count(key))next.stageSlotChoices[key]=stageSlotChoices.at(key);
      }
      if(previous){
        for(const auto& [stageId,stage]:p.program->stages){
          const std::pair<std::string,std::string> sk{p.id,stageId};
          if(stageGroupTransforms.count(sk))next.stageGroupTransforms[sk]=stageGroupTransforms.at(sk);
          if(stageGroupAudioEnabled.count(sk))next.stageGroupAudioEnabled[sk]=stageGroupAudioEnabled.at(sk);
          if(stageGroupAudioVolume.count(sk))next.stageGroupAudioVolume[sk]=stageGroupAudioVolume.at(sk);
          if(stageGroupActivation.count(sk))next.stageGroupActivation[sk]=stageGroupActivation.at(sk);
          for(const auto& slotId:stage.slots){
            const std::pair<std::string,std::string> dk{p.id,stageId+"|"+slotId};
            auto slotIt=p.program->actorSlots.find(slotId);
            if(slotIt!=p.program->actorSlots.end()&&stageDraftSlotSelection.count(dk)){
              std::string normalized;
              if(IsValidStageSlotSource(slotIt->second,stageDraftSlotSelection.at(dk),normalized))
                next.stageDraftSlotSelection[dk]=std::move(normalized);
            }
          }
          auto gIt=stageExtraGroups.find(sk);
          if(gIt==stageExtraGroups.end()||gIt->second.empty())continue;
          next.stageExtraGroups[sk]=gIt->second;
          for(int g:gIt->second){
            const std::pair<std::string,std::string> vsk{p.id,stageId+"#g"+std::to_string(g)};
            if(auto tIt=stageGroupTimeline.find(vsk);tIt!=stageGroupTimeline.end()&&
               (tIt->second.empty()||p.program->timelines.count(tIt->second)))
              next.stageGroupTimeline[vsk]=tIt->second;
            if(stageGroupAudioEnabled.count(vsk))next.stageGroupAudioEnabled[vsk]=stageGroupAudioEnabled.at(vsk);
            if(stageGroupAudioVolume.count(vsk))next.stageGroupAudioVolume[vsk]=stageGroupAudioVolume.at(vsk);
            if(stageGroupActivation.count(vsk))next.stageGroupActivation[vsk]=stageGroupActivation.at(vsk);
            if(stageGroupTransforms.count(vsk))next.stageGroupTransforms[vsk]=stageGroupTransforms.at(vsk);
            for(const auto& slotId:stage.slots){
              const std::pair<std::string,std::string> vk{p.id,slotId+"#g"+std::to_string(g)};
              auto slotIt=p.program->actorSlots.find(slotId);
              if(slotIt!=p.program->actorSlots.end()&&stageSlotSelection.count(vk)){
                std::string normalized;
                if(IsValidStageSlotSource(slotIt->second,stageSlotSelection.at(vk),normalized))
                  next.stageSlotSelection[vk]=std::move(normalized);
              }
              if(stageSlotChoices.count(vk))next.stageSlotChoices[vk]=stageSlotChoices.at(vk);
              if(stageExtraSlotProfiles.count(vk))next.stageExtraSlotProfiles[vk]=stageExtraSlotProfiles.at(vk);
            }
          }
        }
      }
    }
  }
  PreparePanel(next);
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
  }
}
void Changed(const std::string& package){
  stateRevisions[package]=++valueRevision;
  if(globalClothOwners.count(package))++globalClothRevision;
  if(globalBonePoseOwners.count(package))++globalBonePoseRevision;
  if(faceRuleOwners.count(package))++faceRuleRevision;
  if(!surfaceDirty&&renderRules.surfaceOwners.count(package))surfaceDirty=true;
  if(!dissolveRulesDirty&&renderRules.conditionalDissolveOwners.count(package))dissolveRulesDirty=true;
}
using PlaybackCommand=std::pair<EiemControlProgram::Instruction::Op,std::string>;
struct QueuedParameterEvent {
  const EiemControlProgram::ParameterEvent* subscription;
  EiemControlProgram::ParameterChange change;
};
using ParameterEvents=std::vector<QueuedParameterEvent>;
template<class Update> bool ObservePartVisibility(const Package&,const std::string&,EventSource,Update);
// Every input submits a delta. Validate it before touching either base values
// or animation ownership; only a fully prepared candidate can become live.
bool CommitValues(const Package& p,const EiemVariables& updates,const std::vector<PlaybackCommand>& commands,
                  std::set<std::string>& changed,ParameterEvents* events,EventSource source){
  for(const auto& value:updates)if(p.program){auto d=p.program->parameters.find(value.first);
    Require(d==p.program->parameters.end()||!d->second.computed,"computed parameter is read only: "+value.first);}
  EiemEntryPreferences::Validate(p,updates);
  auto& live=variables.at(p.id);bool different=false;
  for(const auto& value:updates)different|=live.at(value.first)!=value.second;
  auto& player=animations.at(p.id);bool playback=!commands.empty();
  for(const auto& value:updates){auto owners=player.trackOwners.find(value.first);if(owners!=player.trackOwners.end())
    for(const auto& id:owners->second)playback|=player.clips.at(id).playing;}
  std::unique_ptr<EiemShapeAnimation::Player> nextPlayer;
  if(playback){nextPlayer=std::make_unique<EiemShapeAnimation::Player>(player);
    for(const auto& value:updates)nextPlayer->Manual(p,value.first);
    for(const auto& command:commands){
      using Instruction=EiemControlProgram::Instruction;
      if(p.program&&p.program->timelines.count(command.second)){
        if(command.first==Instruction::Play)nextPlayer->PlayTimeline(p,command.second);
        else if(command.first==Instruction::Pause)nextPlayer->PauseTimeline(p,command.second);
        else{
          Require(command.first==Instruction::Stop,"invalid playback command");
          nextPlayer->StopTimeline(p,command.second);
        }
        continue;
      }
      if(p.program&&p.program->stages.count(command.second)){
        if(command.first==Instruction::Pause)nextPlayer->PauseStage(p,command.second);
        else{
          Require(command.first==Instruction::Stop,"Stage only supports pause or stop commands");
          nextPlayer->StopStage(p,command.second);
        }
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
      auto result=EiemControlProgram::Execute(*p.program,event->action,base,0,&effective,&change);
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
    auto result=EiemControlProgram::Execute(*p.program,id,variables.at(p.id),elapsed,&effective);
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
        Require(parameter==p.program->parameters.end()||!parameter->second.computed,"computed parameter is read only: "+name);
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
            EiemControlProgram::Evaluate(*p.program,effective).at(binding->variable):prior->second.Value();
          Require(std::isfinite(start)&&std::abs(start)<=FLT_MAX,"invalid material tween start");
          Require(prior!=tweens->end()||tweens->size()<64,"too many active material tweens");
          tweens->insert_or_assign(binding->variable,MaterialTween{start,request.value,request.seconds});
        }
      }
      else if(request.operation==Op::Invoke) {
        Require(p.program&&EiemDirectory::Begins(request.name,"Action")&&p.program->actions.count(request.name),"GUI action absent: "+request.name);
        auto result=EiemControlProgram::Execute(*p.program,request.name,values,0,&effective);
        for(const auto& [name,value]:result.updates)stage(name,value);
        playback.insert(playback.end(),result.commands.begin(),result.commands.end());
      } else if(request.operation==Op::Trigger) {
        auto binding=std::find_if(p.bindings.begin(),p.bindings.end(),[&](const Binding& b){return b.id==request.name;});
        Require(binding!=p.bindings.end()&&binding->type!="hold","GUI requires a cycle/press binding: "+request.name);
        stage(binding->variable,Advance(*binding,values.at(binding->variable),0));
      } else {
        Require(p.shapeAnimations.count(request.name)||(p.program&&(p.program->timelines.count(request.name)||p.program->variants.count(request.name)||p.program->stages.count(request.name))),"GUI clip absent: "+request.name);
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
  if(renderRules.surfaces.empty())return;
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
  if(package.parts.empty()||panel.modsHidden||renderRules.dissolves.empty())return update();
  RefreshDissolveRules();
  const auto profiles=DissolvesFor(source);
  if(!profiles){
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
  for(const auto& [partId,oldVisible]:before){
    try{
      const bool newVisible=package.parts.at(*partId).visible->Evaluate(after)!=0;
      if(oldVisible==newVisible)continue;
      const auto key=std::make_pair(package.id,*partId);
      if(profiles)partTransitions[key]={newVisible,profiles};
      else partTransitions.erase(key);
    }catch(const std::exception& error){publish=ControlError(package,input,error)||publish;}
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
    const bool scripted=command.action==Action::GuiRequests;
    const bool external=command.action==Action::ExternalInvoke||command.action==Action::ExternalValue;
    const bool uiInit=(command.action==Action::AudioMixMode||command.action==Action::AudioMaxDist||
                       command.action==Action::StageStandInClothToggle)&&command.name=="init";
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
    if(command.action==Action::AudioMixMode){
      const int nextMode=std::clamp(int(std::lround(command.value)),0,2);
      stageAudioUiOverride=true;
      if(stageAudioMixMode!=nextMode){stageAudioMixMode=nextMode;publish=true;}
      continue;
    }
    if(command.action==Action::AudioMaxDist){
      if(std::isfinite(command.value)){
        const double nextDist=std::clamp(command.value,5.0,60.0);
        stageAudioUiOverride=true;
        if(std::fabs(stageAudioMaxDist-nextDist)>1e-4){stageAudioMaxDist=nextDist;publish=true;}
      }
      continue;
    }
    if(command.action==Action::StageStandInClothToggle){
      if(command.value==0||command.value==1){
        const bool nextOn=command.value!=0;
        if(stageStandInClothEnabled!=nextOn){stageStandInClothEnabled=nextOn;publish=true;}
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
        if(cameraEnabled[owner->id]!=nextOn){
          cameraEnabled[owner->id]=nextOn;
          CaptureStage(owner->id);
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageFollowToggle){
      if(command.value==0||command.value==1){
        const bool nextOn=command.value!=0;
        if(followMainActor[owner->id]!=nextOn){
          followMainActor[owner->id]=nextOn;
          CaptureStage(owner->id);
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageModeSet){
      if(command.value==0||command.value==1){
        const int nextMode=command.value!=0?1:0;
        if(StageMode(owner->id)!=nextMode){
          // Cleanly stop all active timelines & clear extra playback groups before switching
          // between Replace Mode and Free Mode so no zombie actors, audio, or clocks survive.
          if(owner->program){
            auto playerIt=animations.find(owner->id);
            for(const auto& [stageId,stage]:owner->program->stages){
              if(stage.global)continue;
              if(playerIt!=animations.end()){
                const auto activeTl=playerIt->second.ActiveStageTimeline(*owner,stageId);
                if(!activeTl.empty()){
                  using Instruction=EiemControlProgram::Instruction;
                  publish=SubmitValues(*owner,{},{{Instruction::Stop,activeTl}},changed,activeTl)||publish;
                }
              }
              auto gIt=stageExtraGroups.find({owner->id,stageId});
              if(gIt!=stageExtraGroups.end()){
                for(int g:gIt->second){
                  for(const auto& sId:stage.slots){
                    const std::pair<std::string,std::string> vk{owner->id,sId+"#g"+std::to_string(g)};
                    stageSlotSelection.erase(vk);
                    stageSlotChoices.erase(vk);
                    stageExtraSlotProfiles.erase(vk);
                  }
                  const std::pair<std::string,std::string> vsk{owner->id,stageId+"#g"+std::to_string(g)};
                  stageGroupTimeline.erase(vsk);
                  stageGroupAudioEnabled.erase(vsk);
                  stageGroupAudioVolume.erase(vsk);
                  stageGroupActivation.erase(vsk);
                  stageGroupTransforms.erase(vsk);
                }
                stageExtraGroups.erase(gIt);
              }
              for(const auto& sId:stage.slots)
                stageDraftSlotSelection.erase({owner->id,stageId+"|"+sId});
            }
          }
          if(stageFreeMoveTarget.first==owner->id)stageFreeMoveTarget={};
          stageMode[owner->id]=nextMode;
          followMainActor[owner->id]=(nextMode==0);
          RuntimeStage::ResetModeBindings(owner->id);
          CaptureStage(owner->id);
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::AudioToggle){
      if(command.value==0||command.value==1){
        const bool nextOn=command.value!=0;
        if(audioEnabled[owner->id]!=nextOn){
          audioEnabled[owner->id]=nextOn;
          CaptureStage(owner->id);
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::AudioVolume){
      if(std::isfinite(command.value)){
        const double nextVol=std::clamp(command.value,0.0,2.0);
        if(std::fabs(AudioVolume(owner->id)-nextVol)>1e-4){
          audioVolume[owner->id]=nextVol;
          CaptureStage(owner->id);
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageGroupAudioToggle){
      if((command.value==0||command.value==1)&&!command.name.empty()){
        const bool nextOn=command.value!=0;
        if(StageGroupAudioEnabled(owner->id,command.name)!=nextOn){
          stageGroupAudioEnabled[{owner->id,command.name}]=nextOn;
          if(nextOn)TouchStageGroupActivation(owner->id,command.name);
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageGroupAudioVolume){
      if(std::isfinite(command.value)&&!command.name.empty()){
        const double nextVol=std::clamp(command.value,0.0,2.0);
        if(std::fabs(StageGroupAudioVolume(owner->id,command.name)-nextVol)>1e-4){
          stageGroupAudioVolume[{owner->id,command.name}]=nextVol;
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageGroupTimelineSelect){
      if(owner->program){
        const auto sep=command.name.find('|');
        if(sep!=std::string::npos){
          const auto vStageKey=command.name.substr(0,sep);
          const auto tlId=command.name.substr(sep+1);
          const auto hp=vStageKey.find('#');
          const auto baseStage=hp==std::string::npos?vStageKey:vStageKey.substr(0,hp);
          auto tlIt=tlId.empty()?owner->program->timelines.end():owner->program->timelines.find(tlId);
          const bool tlValid=tlId.empty()||(tlIt!=owner->program->timelines.end()&&tlIt->second.stage==baseStage);
          if(tlValid){
            const std::pair<std::string,std::string> k{owner->id,vStageKey};
            if(tlId.empty()){
              if(stageGroupTimeline.erase(k))publish=true;
            }else if(stageGroupTimeline[k]!=tlId){
              stageGroupTimeline[k]=tlId;
              TouchStageGroupActivation(owner->id,vStageKey);
              publish=true;
            }
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageGroupTransformSet){
      const auto sep=command.name.find('|');
      if(sep!=std::string::npos){
        const auto vStageKey=command.name.substr(0,sep);
        const auto field=command.name.substr(sep+1);
        if(RuntimeStage::ApplyTransformCommand(owner->id,vStageKey,field,command.value)){
          if(vStageKey.find('#')==std::string::npos)CaptureStage(owner->id);
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageFreeMoveToggle){
      if(command.value==0||command.value==1){
        const bool allowFreeMove=StageAllowTransform(owner->id,command.name);
        const std::pair<std::string,std::string> nextTarget=
            (command.value!=0&&allowFreeMove)?std::make_pair(owner->id,command.name):std::make_pair(std::string{},std::string{});
        if(stageFreeMoveTarget!=nextTarget){
          stageFreeMoveTarget=nextTarget;
          publish=true;
        }
      }
      continue;
    }
    if(command.action==Action::StageSlotAssign){
      if(owner->program){
        const auto sep=command.name.find('|');
        if(sep!=std::string::npos){
          const auto slotId=command.name.substr(0,sep);
          const auto source=command.name.substr(sep+1);
          const auto hashPos=slotId.find('#');
          const auto baseSlotId=hashPos==std::string::npos?slotId:slotId.substr(0,hashPos);
          auto slotIt=owner->program->actorSlots.find(baseSlotId);
          if(slotIt!=owner->program->actorSlots.end()){
            std::string normalized;
            if(IsValidStageSlotSource(slotIt->second,source,normalized)){
              const std::pair<std::string,std::string> key{owner->id,slotId};
              if(stageSlotSelection[key]!=normalized){
                stageSlotSelection[key]=normalized;
                if(hashPos==std::string::npos)CaptureStage(owner->id);
                publish=true;
              }
            }
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageDraftSlotAssign){
      if(owner->program){
        const auto sep1=command.name.find('|');
        const auto sep2=sep1==std::string::npos?std::string::npos:command.name.find('|',sep1+1);
        if(sep1!=std::string::npos&&sep2!=std::string::npos){
          const auto stageId=command.name.substr(0,sep1);
          const auto slotId=command.name.substr(sep1+1,sep2-sep1-1);
          const auto source=command.name.substr(sep2+1);
          auto stIt=owner->program->stages.find(stageId);
          auto slotIt=owner->program->actorSlots.find(slotId);
          if(stIt!=owner->program->stages.end()&&slotIt!=owner->program->actorSlots.end()){
            const std::pair<std::string,std::string> key{owner->id,stageId+"|"+slotId};
            if(source.empty()){
              if(stageDraftSlotSelection.erase(key))publish=true;
            }else{
              std::string normalized;
              if(IsValidStageSlotSource(slotIt->second,source,normalized)&&stageDraftSlotSelection[key]!=normalized){
                stageDraftSlotSelection[key]=normalized;
                publish=true;
              }
            }
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageDraftAutoFill){
      if(owner->program){
        const auto& stageId=command.name;
        if(auto stIt=owner->program->stages.find(stageId);stIt!=owner->program->stages.end()){
          std::vector<std::string> candidates;
          RuntimeStage::CollectVisibleSceneLeadChoices(candidates);
          if(globalStageGameChoices){
            for(const auto& ch:*globalStageGameChoices)
              if(ch.id.rfind("game:",0)==0)candidates.push_back(ch.id);
          }
          std::set<std::string> activeShort,draftShort;
          auto recordShort=[&](std::set<std::string>& dst,const std::string& src){
            if(src.rfind("game:",0)==0){
              const auto sc=EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(src.substr(5)));
              if(!sc.empty())dst.insert(sc);
            }
          };
          for(const auto& baseId:stIt->second.slots){
            if(auto sIt=stageSlotSelection.find({owner->id,baseId});sIt!=stageSlotSelection.end())
              recordShort(activeShort,sIt->second);
            if(auto gIt=stageExtraGroups.find({owner->id,stageId});gIt!=stageExtraGroups.end()){
              for(int g:gIt->second){
                if(auto sIt=stageSlotSelection.find({owner->id,baseId+"#g"+std::to_string(g)});
                   sIt!=stageSlotSelection.end())
                  recordShort(activeShort,sIt->second);
              }
            }
          }
          bool anyUpdated=false;
          for(size_t i=0;i<stIt->second.slots.size();++i){
            const auto& baseId=stIt->second.slots[i];
            auto defIt=owner->program->actorSlots.find(baseId);
            if(defIt==owner->program->actorSlots.end())continue;
            const std::pair<std::string,std::string> dk{owner->id,stageId+"|"+baseId};
            if(i==0){
              if(auto dIt=stageDraftSlotSelection.find(dk);
                 dIt!=stageDraftSlotSelection.end()&&!dIt->second.empty()&&dIt->second!="none"&&dIt->second!="hidden"){
                recordShort(draftShort,dIt->second);
                continue;
              }
            }
            auto tryPick=[&](bool avoidActive)->bool{
              for(const auto& cand:candidates){
                const auto sc=cand.rfind("game:",0)==0?EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(cand.substr(5))):std::string{};
                if(!sc.empty()&&(draftShort.count(sc)||(avoidActive&&activeShort.count(sc))))continue;
                std::string norm;
                if(IsValidStageSlotSource(defIt->second,cand,norm)){
                  if(stageDraftSlotSelection[dk]!=norm){stageDraftSlotSelection[dk]=norm;anyUpdated=true;}
                  recordShort(draftShort,norm);
                  return true;
                }
              }
              return false;
            };
            if(!tryPick(true))tryPick(false);
          }
          if(anyUpdated)publish=true;
        }
      }
      continue;
    }
    auto addExtraStageGroup=[&](const Package& pkg,const std::string& stageId,const std::string& optionalTlId)->bool{
      if(!pkg.program)return false;
      auto stIt=pkg.program->stages.find(stageId);
      if(stIt==pkg.program->stages.end())return false;
      auto& groups=stageExtraGroups[{pkg.id,stageId}];
      if(stIt->second.maxGroups>0){
        const size_t maxExtra=stIt->second.maxGroups>1?size_t(stIt->second.maxGroups-1):0;
        if(groups.size()>=maxExtra)return false;
      }
      int nextG=1;
      while(std::find(groups.begin(),groups.end(),nextG)!=groups.end())++nextG;
      std::set<std::string> usedLeadSources,usedLeadShortCodes,usedAllSources;
      auto recordLead=[&](const std::string& src){
        if(src.empty())return;
        usedLeadSources.insert(src);
        if(src.rfind("game:",0)==0){
          const auto sc=EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(src.substr(5)));
          if(!sc.empty())usedLeadShortCodes.insert(sc);
        }
      };
      for(size_t sIdx=0;sIdx<stIt->second.slots.size();++sIdx){
        const auto& sId=stIt->second.slots[sIdx];
        if(auto sIt=stageSlotSelection.find({pkg.id,sId});sIt!=stageSlotSelection.end()){
          usedAllSources.insert(sIt->second);
          if(sIdx==0)recordLead(sIt->second);
        }else if(sIdx==0){
          if(auto defIt=pkg.program->actorSlots.find(sId);defIt!=pkg.program->actorSlots.end())
            recordLead(defIt->second.defaultSource);
        }
        for(int g:groups){
          if(auto sIt=stageSlotSelection.find({pkg.id,sId+"#g"+std::to_string(g)});sIt!=stageSlotSelection.end()){
            usedAllSources.insert(sIt->second);
            if(sIdx==0)recordLead(sIt->second);
          }
        }
      }
      // Honor any user pre-selected draft slots first so auto-picked companions never collide with them.
      std::vector<std::optional<std::string>> drafted(stIt->second.slots.size());
      for(size_t sIdx=0;sIdx<stIt->second.slots.size();++sIdx){
        const auto& sId=stIt->second.slots[sIdx];
        auto defIt=pkg.program->actorSlots.find(sId);
        if(defIt==pkg.program->actorSlots.end())continue;
        const std::pair<std::string,std::string> dk{pkg.id,stageId+"|"+sId};
        if(auto dIt=stageDraftSlotSelection.find(dk);dIt!=stageDraftSlotSelection.end()&&!dIt->second.empty()){
          std::string norm;
          if(IsValidStageSlotSource(defIt->second,dIt->second,norm)){
            drafted[sIdx]=norm;
            usedAllSources.insert(norm);
            if(sIdx==0)recordLead(norm);
          }
        }
      }
      std::vector<std::string> visibleSceneLeads;
      RuntimeStage::CollectVisibleSceneLeadChoices(visibleSceneLeads);
      groups.push_back(nextG);
      for(size_t sIdx=0;sIdx<stIt->second.slots.size();++sIdx){
        const auto& sId=stIt->second.slots[sIdx];
        auto defIt=pkg.program->actorSlots.find(sId);
        if(defIt==pkg.program->actorSlots.end())continue;
        std::string picked=defIt->second.defaultSource;
        if(drafted[sIdx].has_value()){
          picked=*drafted[sIdx];
        }else if(sIdx==0){
          // Lead slot: prefer an unused visibly present teammate / NPC in the current scene!
          bool foundLive=false;
          for(const auto& liveSrc:visibleSceneLeads){
            if(usedLeadSources.count(liveSrc))continue;
            if(liveSrc.rfind("game:",0)==0){
              const auto sc=EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(liveSrc.substr(5)));
              if(!sc.empty()&&usedLeadShortCodes.count(sc))continue;
            }
            std::string normalized;
            if(IsValidStageSlotSource(defIt->second,liveSrc,normalized)){
              picked=normalized;
              foundLive=true;
              break;
            }
          }
          if(!foundLive){
            auto pickUnusedFrom=[&](const std::vector<EiemControlPanel::StageActorChoice>& list)->bool{
              for(const auto& ch:list){
                if(ch.id.rfind("game:",0)!=0||usedLeadSources.count(ch.id))continue;
                const auto sc=EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(ch.id.substr(5)));
                if(!sc.empty()&&usedLeadShortCodes.count(sc))continue;
                picked=ch.id;
                return true;
              }
              return false;
            };
            bool ok=false;
            if(auto cIt=stageSlotChoices.find({pkg.id,sId});cIt!=stageSlotChoices.end())ok=pickUnusedFrom(cIt->second);
            if(!ok&&globalStageGameChoices)pickUnusedFrom(*globalStageGameChoices);
          }
          recordLead(picked);
          usedAllSources.insert(picked);
        }else{
          auto pickCompFrom=[&](const std::vector<EiemControlPanel::StageActorChoice>& list)->bool{
            for(const auto& ch:list){
              if(ch.id.rfind("game:",0)==0&&!usedAllSources.count(ch.id)){picked=ch.id;return true;}
            }
            return false;
          };
          bool ok=false;
          if(auto cIt=stageSlotChoices.find({pkg.id,sId});cIt!=stageSlotChoices.end())ok=pickCompFrom(cIt->second);
          if(!ok&&globalStageGameChoices)pickCompFrom(*globalStageGameChoices);
          usedAllSources.insert(picked);
        }
        stageSlotSelection[{pkg.id,sId+"#g"+std::to_string(nextG)}]=picked;
        stageDraftSlotSelection.erase({pkg.id,stageId+"|"+sId});
      }
      const std::pair<std::string,std::string> vsk{pkg.id,stageId+"#g"+std::to_string(nextG)};
      if(!optionalTlId.empty()){
        stageGroupTimeline[vsk]=optionalTlId;
        bool sameTimelineAudible=false;
        if(auto plIt=animations.find(pkg.id);plIt!=animations.end()&&plIt->second.TimelinePlaying(optionalTlId)&&
           StageGroupAudioEnabled(pkg.id,stageId)){
          sameTimelineAudible=true;
        }
        if(!sameTimelineAudible){
          for(int otherG:groups){
            if(otherG==nextG)continue;
            const std::string otherVsk=stageId+"#g"+std::to_string(otherG);
            if(StageGroupTimelineId(pkg.id,otherVsk)==optionalTlId&&StageGroupAudioEnabled(pkg.id,otherVsk)){
              sameTimelineAudible=true;
              break;
            }
          }
        }
        stageGroupAudioEnabled[vsk]=!sameTimelineAudible;
        stageGroupAudioVolume.erase(vsk);
        TouchStageGroupActivation(pkg.id,vsk.second);
      }
      return true;
    };
    auto removeExtraStageGroup=[&](const Package& pkg,const std::string& stageId,int g)->bool{
      return RemoveExtraStageGroup(pkg,stageId,g);
    };
    if(command.action==Action::StagePlaybackGroupCreate){
      if(owner->program){
        const auto sep=command.name.find('|');
        const auto stageId=sep==std::string::npos?command.name:command.name.substr(0,sep);
        std::string tlId=sep==std::string::npos?std::string{}:command.name.substr(sep+1);
        if(auto stIt=owner->program->stages.find(stageId);stIt!=owner->program->stages.end()){
          if(tlId.empty()||!owner->program->timelines.count(tlId)){
            for(const auto& [tid,tdef]:owner->program->timelines){
              if(tdef.stage==stageId){tlId=tid;break;}
            }
          }
          if(!tlId.empty()&&owner->program->timelines.count(tlId)){
            auto& player=animations.at(owner->id);
            const bool primaryActive=!player.ActiveStageTimeline(*owner,stageId).empty();
            size_t extraCount=0;
            if(auto gIt=stageExtraGroups.find({owner->id,stageId});gIt!=stageExtraGroups.end())
              extraCount=gIt->second.size();
            const size_t activeCount=(primaryActive?1u:0u)+extraCount;
            if(stIt->second.maxGroups>0&&activeCount>=size_t(stIt->second.maxGroups))continue;
            if(!primaryActive){
              using Instruction=EiemControlProgram::Instruction;
              timelineSelection[owner->id]=tlId;
              bool sameTimelineAudible=false;
              if(auto gIt=stageExtraGroups.find({owner->id,stageId});gIt!=stageExtraGroups.end()){
                for(int otherG:gIt->second){
                  const std::string otherVsk=stageId+"#g"+std::to_string(otherG);
                  if(StageGroupTimelineId(owner->id,otherVsk)==tlId&&StageGroupAudioEnabled(owner->id,otherVsk)){
                    sameTimelineAudible=true;
                    break;
                  }
                }
              }
              stageGroupAudioEnabled[{owner->id,stageId}]=!sameTimelineAudible;
              TouchStageGroupActivation(owner->id,stageId);
              publish=SubmitValues(*owner,{},{{Instruction::Play,tlId}},changed,tlId)||publish;
              CaptureStage(owner->id);
            }else if(addExtraStageGroup(*owner,stageId,tlId)){
              publish=true;
            }
          }
        }
      }
      continue;
    }
    if(command.action==Action::StagePlaybackGroupRemove){
      if(owner->program){
        const auto sep=command.name.find('|');
        if(sep!=std::string::npos){
          const auto stageId=command.name.substr(0,sep);
          const int g=std::atoi(command.name.substr(sep+1).c_str());
          if(owner->program->stages.count(stageId)){
            if(g<=0){
              // Stop primary group ONLY without killing independent extra playback groups (#g1..#gN)!
              auto& player=animations.at(owner->id);
              const auto activeTl=player.ActiveStageTimeline(*owner,stageId);
              if(!activeTl.empty()){
                using Instruction=EiemControlProgram::Instruction;
                publish=SubmitValues(*owner,{},{{Instruction::Stop,activeTl}},changed,activeTl)||publish;
              }
              if(stageFreeMoveTarget==std::make_pair(owner->id,stageId)){
                stageFreeMoveTarget={};
                publish=true;
              }
            }else if(removeExtraStageGroup(*owner,stageId,g)){
              publish=true;
            }
          }
        }
      }
      continue;
    }
    if(command.action==Action::StageGroupPauseToggle){
      if(RuntimeStage::ToggleExtraGroupPause(owner->id,command.name))publish=true;
      continue;
    }
    if(command.action==Action::StageGroupSeek){
      if(RuntimeStage::SeekExtraGroup(owner->id,command.name,command.value))publish=true;
      continue;
    }
    if(command.action==Action::StageGroupAdd){
      if(addExtraStageGroup(*owner,command.name,{}))publish=true;
      continue;
    }
    if(command.action==Action::StageGroupRemove){
      const auto sep=command.name.find('|');
      if(sep!=std::string::npos){
        const auto stageId=command.name.substr(0,sep);
        const int g=std::atoi(command.name.substr(sep+1).c_str());
        if(removeExtraStageGroup(*owner,stageId,g))publish=true;
      }
      continue;
    }
    if(command.action==Action::StageGroupAutoFill){
      if(owner->program){
        const auto sep=command.name.find('|');
        const auto stageId=sep==std::string::npos?command.name:command.name.substr(0,sep);
        const int g=sep==std::string::npos?0:std::atoi(command.name.substr(sep+1).c_str());
        if(auto stIt=owner->program->stages.find(stageId);stIt!=owner->program->stages.end()){
          std::vector<std::string> candidates;
          RuntimeStage::CollectVisibleSceneLeadChoices(candidates);
          if(globalStageGameChoices){
            for(const auto& ch:*globalStageGameChoices){
              if(ch.id.rfind("game:",0)==0)candidates.push_back(ch.id);
            }
          }
          std::set<std::string> usedShort;
          auto recordShort=[&](const std::string& src){
            if(src.rfind("game:",0)==0){
              const auto sc=EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(src.substr(5)));
              if(!sc.empty())usedShort.insert(sc);
            }
          };
          bool anyUpdated=false;
          for(size_t i=0;i<stIt->second.slots.size();++i){
            const auto& baseId=stIt->second.slots[i];
            const std::string vId=g<=0?baseId:(baseId+"#g"+std::to_string(g));
            const std::pair<std::string,std::string> k{owner->id,vId};
            auto defIt=owner->program->actorSlots.find(baseId);
            if(defIt==owner->program->actorSlots.end())continue;
            // Preserve lead slot (i == 0) if already assigned to a valid active actor!
            if(i==0){
              std::string cur=defIt->second.defaultSource;
              if(auto sIt=stageSlotSelection.find(k);sIt!=stageSlotSelection.end())cur=sIt->second;
              if(!cur.empty()&&cur!="none"&&cur!="hidden"){
                recordShort(cur);
                continue;
              }
            }
            for(const auto& cand:candidates){
              const auto sc=cand.rfind("game:",0)==0?EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(cand.substr(5))):std::string{};
              if(!sc.empty()&&usedShort.count(sc))continue;
              std::string norm;
              if(IsValidStageSlotSource(defIt->second,cand,norm)){
                if(stageSlotSelection[k]!=norm){
                  stageSlotSelection[k]=norm;
                  anyUpdated=true;
                }
                recordShort(norm);
                break;
              }
            }
          }
          if(anyUpdated){
            if(g<=0)CaptureStage(owner->id);
            publish=true;
          }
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
        if(command.action==Action::AnimationStop){
          // Also cleanly remove any extra groups belonging to this stage and clear free-move target.
          if(auto gIt=stageExtraGroups.find({owner->id,command.name});gIt!=stageExtraGroups.end()){
            const auto extraIds=gIt->second;
            for(int g:extraIds)publish=RemoveExtraStageGroup(*owner,command.name,g)||publish;
          }
          if(stageGroupTimeline.erase({owner->id,command.name}))publish=true;
          if(stageFreeMoveTarget.first==owner->id&&(stageFreeMoveTarget.second==command.name||
             stageFreeMoveTarget.second.rfind(command.name+"#g",0)==0)){
            stageFreeMoveTarget={};
            publish=true;
          }
        }
        continue;
      }
      const auto timeline=owner->program->timelines.find(command.name);
      if(timeline!=owner->program->timelines.end()&&
         (command.action==Action::AnimationSelect||command.action==Action::AnimationPlay||
          command.action==Action::AnimationPause||command.action==Action::AnimationStop||
          command.action==Action::AnimationSeek||command.action==Action::AnimationSpeed||
          command.action==Action::AnimationReset)){
        using Instruction=EiemControlProgram::Instruction;
        auto& player=animations.at(owner->id);
        if(command.action==Action::AnimationStop){
          publish=SubmitValues(*owner,{},{{Instruction::Stop,command.name}},changed,command.name)||publish;
          if(!timeline->second.stage.empty()){
            const auto& stId=timeline->second.stage;
            if(auto gIt=stageExtraGroups.find({owner->id,stId});gIt!=stageExtraGroups.end()){
              std::vector<int> matching;
              for(int g:gIt->second){
                if(StageGroupTimelineId(owner->id,stId+"#g"+std::to_string(g))==command.name)
                  matching.push_back(g);
              }
              for(int g:matching)publish=RemoveExtraStageGroup(*owner,stId,g)||publish;
            }
            if(auto tIt=stageGroupTimeline.find({owner->id,stId});
               tIt!=stageGroupTimeline.end()&&tIt->second==command.name){
              stageGroupTimeline.erase(tIt);
              publish=true;
            }
            if(stageFreeMoveTarget==std::make_pair(owner->id,stId)){
              stageFreeMoveTarget={};
              publish=true;
            }
          }
        }else if(command.action==Action::AnimationPlay){
          timelineSelection[owner->id]=command.name;
          if(!timeline->second.stage.empty())TouchStageGroupActivation(owner->id,timeline->second.stage);
          publish=SubmitValues(*owner,{},{{Instruction::Play,command.name}},changed,command.name)||publish;
          if(!timeline->second.stage.empty())CaptureStage(owner->id);
        }else if(command.action==Action::AnimationPause){
          if(player.TimelinePlaying(command.name))
            publish=SubmitValues(*owner,{},{{Instruction::Pause,command.name}},changed,command.name)||publish;
        }else if(command.action==Action::AnimationSeek){
          if(std::isfinite(command.value))try{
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
        }else if(command.action==Action::AnimationSpeed||command.action==Action::AnimationReset){
          const auto* leader=player.TimelineLeaderClip(*owner,command.name);
          if(leader&&!leader->speedVariable.empty()){
            bool allowed=true;
            auto d=owner->program->parameters.find(leader->speedVariable);
            if(d!=owner->program->parameters.end()&&(!d->second.exposed||d->second.computed))allowed=false;
            if(allowed){
              const double speed=command.action==Action::AnimationReset?leader->speed:command.value;
              if(std::isfinite(speed)&&speed>0)
                publish=SubmitValues(*owner,{{leader->speedVariable,speed}},{},changed,command.name)||publish;
            }
          }
        }else{
          // AnimationSelect on a Timeline: remember selected action group; if another
          // action group on the SAME stage was already playing, switch live to the newly chosen one
          // without stopping timelines on independent stages!
          const bool changedSel=timelineSelection[owner->id]!=command.name;
          timelineSelection[owner->id]=command.name;
          const auto& targetStage=timeline->second.stage;
          std::set<std::string> running;
          player.CopyActiveTimelines(running);
          std::vector<std::string> sameStageActive;
          for(const auto& activeTl:running){
            auto aIt=owner->program->timelines.find(activeTl);
            if(aIt!=owner->program->timelines.end()&&aIt->second.stage==targetStage)
              sameStageActive.push_back(activeTl);
          }
          if(!sameStageActive.empty()&&!player.TimelinePlaying(command.name)){
            std::vector<PlaybackCommand> cmds;
            for(const auto& activeTl:sameStageActive)cmds.emplace_back(Instruction::Stop,activeTl);
            cmds.emplace_back(Instruction::Play,command.name);
            publish=SubmitValues(*owner,{},cmds,changed,command.name)||publish;
          }else if(player.TimelinePlaying(command.name)){
            for(const auto& member:player.TimelineResolvedClips(command.name)){
              const auto* group=player.TimelineOf(member);
              if(group&&*group==command.name){player.selectedGroup=member;publish=true;break;}
            }
          }else if(changedSel){
            publish=true;
          }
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
        if(owner->program){auto d=owner->program->parameters.find(leader->speedVariable);if(d!=owner->program->parameters.end()&&(!d->second.exposed||d->second.computed))continue;}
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
      if(parameter){if(!parameter->exposed||parameter->computed)continue;try{parameter->Validate(command.value);}catch(const std::exception&){continue;}}
      else if(control==owner->controls.end() || !std::isfinite(command.value) ||command.value<control->second.minimum || command.value>control->second.maximum) continue;
      const auto source=command.action==Action::ExternalValue?EventSource::External:EventSource::Panel;
      publish=SubmitValues(*owner,{{command.name,command.value}},{},changed,command.name,source)||publish;
    } else {
      auto binding=std::find_if(owner->bindings.begin(),owner->bindings.end(),[&](const Binding& b){return b.id==command.name;});
      if(binding==owner->bindings.end()) continue;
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
  if(nowPanelOpen&&!wasPanelOpen&&collectLiveCharacters)publish=true;
  wasPanelOpen=nowPanelOpen;
  if(!focused || !panel.open){uiHold.clear();uiHoldPackage.clear();}
  Capture(changed);if(publish || !changed.empty()) PublishPanel();
}
void PollControls(bool focused,double elapsed,bool (*sample)(const EiemKeyChord&)=Down) {
  Require(std::isfinite(elapsed) && elapsed>=0 && sample,"runtime input sample");
  std::set<std::string> changed;bool publish=false;
  const bool editingText=panel.editingText;
  const bool panelVisible=panel.open||editingText;
  const auto config=settings.Get();
  const auto reserved=[&](const EiemKeyChord& chord){return chord==config.toggleMods;};
  const auto rendered=[](const Package& package){
    return package.parts.empty()||!shortcutModelRendered||shortcutModelRendered(package.id);
  };
  // Reusable buffer avoids per-frame std::string heap allocations for every mod key/event!
  static std::string keyBuf;
  for (const auto& package:keys){
    auto entry=controlOwners.find(package.first);
    if(entry==controlOwners.end())continue;
    const Package* owner=entry->second;
    const bool pkgKeyEnabled=keySwitchEnabled.at(package.first);
    auto& pkgVars=variables.at(package.first);
    const bool pkgIsUiHold=(focused && panel.open && package.first==uiHoldPackage);
    for (const auto& key:package.second) {
    keyBuf.assign(package.first);keyBuf.push_back('/');keyBuf.append(key.id);
    // Observe physical edges even while unfocused; returning to the game with
    // an already-held cycle key must not manufacture a new press.
    bool physical=!reserved(key.key)&&sample(key.key),previous=held[keyBuf];held[keyBuf]=physical;
    bool down=focused && pkgKeyEnabled && !panelVisible && physical;
    bool uiDown=pkgIsUiHold && key.type=="hold" && key.id==uiHold;
    if (!uiDown && !down && physical==previous) continue;
    double before=pkgVars.at(key.variable);
    if (uiDown || (down && (key.type=="hold" || EiemInputCode::Press(key.key.vk,previous)) && rendered(*owner)))
      publish=SubmitValues(*owner,{{key.variable,Advance(key,before,elapsed)}},{},changed,key.id,
                           uiDown?EventSource::PanelShortcut:EventSource::Keyboard)||publish;
    double value=pkgVars.at(key.variable);
    if (physical!=previous || (before!=value && key.type!="hold"))
      Log("[CONTROL-RUNTIME-KEY] package=%s binding=%s vk=%u down=%d focused=%d enabled=%d panel=%d value=%.6g",package.first.c_str(),key.id.c_str(),key.key.vk,int(physical),int(focused),int(pkgKeyEnabled),int(panel.open.load()),value);
  }}
  if(controlGraph)for(auto& binding:animationKeys){
    const auto& p=controlGraph->at(binding.package);
    const bool physical=!reserved(binding.chord)&&AnimationKeyDown(binding.chord,sample),pressed=physical&&EiemInputCode::Press(binding.chord.vk,binding.held);
    binding.held=physical;
    if(!pressed)continue;
    const bool enabled=keySwitchEnabled.at(p.id);
    Log("[CONTROL-ANIMATION-KEY] mod=%s vk=%u focused=%d enabled=%d editing=%d story=%d",
      p.id.c_str(),binding.chord.vk,int(focused),int(enabled),int(editingText),int(storyOwnsAnimation));
    if(!focused||editingText||!enabled)continue;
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
  if(controlGraph)for(const auto& p:*controlGraph)if(p.program&&!p.program->events.empty())for(const auto& event:p.program->events){
    keyBuf.assign(p.id);keyBuf.push_back('/');keyBuf.append(event.id);
    auto& old=held[keyBuf];
    const bool physical=!reserved(event.key)&&sample(event.key),before=old;
    old=physical;
    const bool fire=event.trigger=="hold"?physical:event.trigger=="release"?before&&!physical:
      physical&&EiemInputCode::Press(event.key.vk,before);
    if(focused&&!panelVisible&&keySwitchEnabled.at(p.id)&&fire&&rendered(p)){
      const double dt=event.trigger=="hold"?elapsed:0;
      publish=RunAction(p,event.action,dt,changed,EventSource::Keyboard)||publish;
    }
  }
  Capture(changed);if(publish||!changed.empty()) PublishPanel();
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
void AdvanceAnimations(double elapsed){
  bool immediate=false;
  if(controlGraph)for(auto index:animationPackages){const auto& p=controlGraph->at(index);
    try{
      auto& player=animations.at(p.id);
      if(player.IsIdle()&&!animationErrors.count(p.id))
        continue;
      const double pkgElapsed=RuntimeStage::IsPackageWaitingForLead(p.id)?0.0:elapsed;
      const bool mayScalar=player.MayChangeScalarOutputs();
      const auto clocks=player.AdvancingClockCount();
      const auto advance=[&]{
        const bool changed=player.Advance(p,variables.at(p.id),pkgElapsed);
        if(changed||player.LastVisited()!=0){if(mayScalar)Changed(p.id);dirtyPanelPlayback.insert(index);}
        return animationErrors.erase(p.id)!=0||clocks!=player.AdvancingClockCount();
      };
      const bool status=mayScalar?ObservePartVisibility(p,"animation",EventSource::Animation,advance):advance();
      if(status){dirtyPanelPlayback.insert(index);immediate=true;}
    }catch(const std::exception& e){bool different=animationErrors[p.id]!=e.what();
      if(different)Log("[CONTROL-ANIMATION-GAP] mod=%s reason=%s",p.id.c_str(),e.what());
      animationErrors[p.id]=e.what();
      if(different){dirtyPanelPlayback.insert(index);immediate=true;}
    }
  }
  PublishPanelPlayback(immediate);
}
struct FaceDirective {
  const EiemControlProgram::FaceRule* rule=nullptr;
  double weight=0;
};
void EvaluateFaceRule(const std::string& packageId,const EiemControlProgram::FaceRule& rule,
                      std::vector<FaceDirective>& out) noexcept {
  try {
    const auto& values=EffectiveValues(packageId);
    if(rule.enabled&&!rule.enabled->Evaluate(values))return;
    double weight=1.0;
    if(rule.value)weight=rule.value.Evaluate(values);
    if(!std::isfinite(weight))return;
    out.push_back({&rule,std::clamp(weight,0.0,1.0)});
  }catch(const std::exception& error){
    static std::map<std::string,std::string> lastErrors;
    const auto key=packageId+"/"+rule.id;
    if(lastErrors[key]!=error.what()){
      lastErrors[key]=error.what();
      Log("[CONTROL-FACE-GAP] mod=%s rule=%s reason=%s",packageId.c_str(),rule.id.c_str(),error.what());
    }
  }
}
std::vector<FaceDirective> CollectFaceDirectives(const std::string& character,
                                                 const std::vector<std::string>& modPackages) noexcept {
  std::vector<FaceDirective> out;
  if(panel.modsHidden||panel.stopping||!hasFaceRules)return out;
  for(const auto& id:modPackages){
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
