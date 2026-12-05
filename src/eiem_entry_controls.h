#pragma once
#include "eiem_entry_preferences.h"
#include "eiem_shape_snapshot.h"
#include "eiem_control_panel.h"
#include "eiem_mod_key_settings.h"
#include <chrono>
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
};

std::map<std::string,Spec> specs;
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
std::map<std::string,bool> customGuiEnabled;
uint64_t revision=0, scopeRevision=0;
uint64_t valueRevision=0;
std::map<std::string,EiemVariables> effectiveValues;
std::map<std::string,std::set<std::string>> continuousChannels;
std::map<std::string,std::string> programErrors;
std::map<std::string,std::string> effectiveErrors;
std::map<std::string,std::string> animationErrors;
std::map<std::string,uint64_t> stateRevisions,effectiveRevisions;
std::map<std::string,const Package*> controlOwners;
using EiemControlRenderRules::DissolveProfiles;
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
std::vector<ClothRoute> globalCloths;
std::set<std::string> globalClothOwners;
uint64_t globalClothRevision=0;
struct RenderRules {
  std::vector<SurfaceRoute> surfaces;
  std::set<std::string> surfaceOwners;
  std::vector<DissolveRoute> dissolves;
  std::set<std::string> conditionalDissolveOwners;
  std::shared_ptr<const DissolveProfiles> keyboardDissolves,uiDissolves;
};
RenderRules renderRules;
bool dissolveRulesDirty=true;
uint64_t dissolveRulesRevision=0;
std::atomic<uint32_t> characterSurface{0};
bool surfaceDirty=true;
std::vector<EiemControlRenderRules::MaterialOverride> materialOverrides;
uint64_t materialOverrideRevision=0;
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
  std::shared_ptr<EiemControlPanel::Snapshot> panelSnapshot;
  std::vector<AnimationKey> animationKeys;
  std::vector<size_t> animationPackages;
  std::map<std::string,std::set<std::string>> continuousChannels;
  std::map<std::string,EiemVariables> effective;
  std::map<std::string,uint64_t> stateRevisions,effectiveRevisions;
  std::map<std::string,const Package*> owners;
};
bool AnimationKeyDown(const EiemKeyChord& key,bool (*sample)(const EiemKeyChord&));
bool Down(const EiemKeyChord& key);
void AnimationSnapshot(EiemControlPanel::Snapshot& view,const std::map<std::string,EiemShapeAnimation::Player>& source){
  for(const auto& p:source){
    view.animations[p.first]=p.second.clips;
    view.animationSelection[p.first]=p.second.selectedGroup;
  }
}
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
  std::stable_sort(state.renderRules.surfaces.begin(),state.renderRules.surfaces.end(),
    [](const auto& a,const auto& b){return a.rule->priority>b.rule->priority;});
  std::stable_sort(state.globalCloths.begin(),state.globalCloths.end(),
    [](const auto& a,const auto& b){return a.rule->priority>b.rule->priority;});
  std::stable_sort(state.renderRules.dissolves.begin(),state.renderRules.dissolves.end(),
    [](const auto& a,const auto& b){return a.rule->priority>b.rule->priority;});
  const auto& groups=*state.panelSnapshot->characters;
  state.character.clear();
  if(groups.count(selectedCharacter)&&controlGraph&&!controlGraph->empty())state.character=selectedCharacter;
  else if(auto first=groups.upper_bound(EiemCharacterMods::GlobalRules);first!=groups.end())state.character=first->first;
  else if(groups.count(EiemCharacterMods::GlobalRules))state.character=EiemCharacterMods::GlobalRules;
  state.panelSnapshot->character=state.character;
  state.panelSnapshot->keySwitchEnabled=state.keySwitchEnabled;
  state.panelSnapshot->customGuiEnabled=state.customGuiEnabled;
  state.panelSnapshot->values=state.variables;
  for(const auto& p:*state.graph){auto values=state.variables.at(p.id);for(const auto& v:state.animations.at(p.id).output)values[v.first]=v.second;if(p.program)values=EiemControlProgram::Evaluate(*p.program,std::move(values));state.panelSnapshot->effective[p.id]=std::move(values);}
  state.effective=state.panelSnapshot->effective;
  AnimationSnapshot(*state.panelSnapshot,state.animations);
}
void PublishPanel() {
  auto view=std::make_shared<EiemControlPanel::Snapshot>();
  view->revision=revision;view->scope=scopeRevision;view->character=selectedCharacter;
  view->keySwitchEnabled=keySwitchEnabled;view->graph=controlGraph;view->values=variables;
  view->characters=characterGroups;view->boundAnimations=boundAnimations;
  view->customGuiEnabled=customGuiEnabled;
  if(controlGraph)for(const auto& p:*controlGraph)view->effective[p.id]=EffectiveValues(p.id);view->errors=programErrors;for(const auto& error:effectiveErrors)view->errors[error.first]=error.second;for(const auto& error:animationErrors)view->errors[error.first]=error.second;
  AnimationSnapshot(*view,animations);
  panel.Publish(std::move(view));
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
void PreviewPreferences(State& state) {
  auto live=controlGraph;
  for(const auto& p:*state.graph) {
    bool changedOwner=false;
    if(live) for(const auto& old:*live) if(old.root==p.root&&old.id!=p.id) changedOwner=true;
    try {state.variables.at(p.id)=preferences.Preview(p,changedOwner);}
    catch(const std::exception& e) {Log("[CONTROL-STATE-GAP] load=%s reason=%s usingDefaults=1",p.id.c_str(),e.what());}
  }
}
void PrepareAnimations(State& state,const Package& package) {
  auto& player=state.animations[package.id];player.Prepare(package);
}
State Prepare(const std::shared_ptr<const std::vector<Package>>& graph,const EiemGlobalConfig& config) {
  Require(bool(graph),"runtime control graph unavailable");
  State state;state.graph=graph;
  for (const auto& package:*graph) {
    auto validateKey=[&](const EiemKeyChord& key){Require(!key.vk||(key.vk!=config.reload.vk&&key.vk!=config.gui.vk),"Mod shortcut overlaps a global shortcut: "+package.id);};
    for(const auto& key:package.bindings)validateKey(key.key);
    for(const auto& clip:package.shapeAnimations)validateKey(clip.second.key);
    if(package.program)for(const auto& event:package.program->events){validateKey(event.key);state.held[package.id+"/"+event.id]=Down(event.key);}
    state.variables[package.id]=package.defaults;state.keys[package.id]=package.bindings;
    state.keySwitchEnabled[package.id]=keySettings.Preview(package);
    if(!package.customGui.script.empty())state.customGuiEnabled[package.id]=keySettings.Preview(package,true);
    PrepareAnimations(state,package);
    for(const auto& rule:package.rules) if(!rule.second.skip)
      for(const auto& target:rule.second.targets) for(const auto& partId:rule.second.parts) {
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
  }
  PreviewPreferences(state);PreparePanel(state);return state;
}
std::shared_ptr<const std::vector<Package>> InstalledGraph(
    const std::shared_ptr<const std::vector<Package>>& models,
    const std::shared_ptr<const std::vector<Package>>& standalone) {
  Require(bool(models),"runtime model control graph unavailable");
  auto graph=std::make_shared<std::vector<Package>>(*models);
  if(standalone)graph->insert(graph->end(),standalone->begin(),standalone->end());
  std::set<std::string> ids;
  for(const auto& package:*graph)Require(ids.insert(package.id).second,"runtime installed Mod id collision: "+package.id);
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
  characterSurface=0;
  surfaceDirty=true;
  dissolveRulesDirty=true;
  partTransitions.clear();
  materialTweens.clear();materialOverrides.clear();++materialOverrideRevision;
  continuousChannels.swap(state.continuousChannels);
  selectedCharacter.swap(state.character);
  keySwitchEnabled.swap(state.keySwitchEnabled);customGuiEnabled.swap(state.customGuiEnabled);
  uiHold.clear();uiHoldPackage.clear();boundAnimations.clear();
  ++revision;++scopeRevision;++valueRevision;
  effectiveValues.swap(state.effective);stateRevisions.swap(state.stateRevisions);effectiveRevisions.swap(state.effectiveRevisions);controlOwners.swap(state.owners);programErrors.clear();effectiveErrors.clear();animationErrors.clear();
#if defined(EIEM_PANEL_TEST)
  effectiveEvaluations.clear();
#endif
  if(state.panelSnapshot) {
    characterGroups=state.panelSnapshot->characters;
    state.panelSnapshot->revision=revision;state.panelSnapshot->scope=scopeRevision;
    panel.Publish(std::move(state.panelSnapshot));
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
    if(p.program)for(const auto& event:p.program->events)next.held[p.id+"/"+event.id]=sample(event.key);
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
  if(controlGraph) for(const auto& p:*controlGraph) if(changed.count(p.id)) preferences.Capture(p,variables.at(p.id));
}
void Changed(const std::string& package){
  ++stateRevisions[package];
  ++valueRevision;
  if(globalClothOwners.count(package))++globalClothRevision;
  if(!surfaceDirty&&renderRules.surfaceOwners.count(package))surfaceDirty=true;
  if(!dissolveRulesDirty&&renderRules.conditionalDissolveOwners.count(package))dissolveRulesDirty=true;
}
using PlaybackCommand=std::pair<EiemControlProgram::Instruction::Op,std::string>;
struct QueuedParameterEvent {
  const EiemControlProgram::ParameterEvent* subscription;
  EiemControlProgram::ParameterChange change;
};
using ParameterEvents=std::vector<QueuedParameterEvent>;
// Every input submits a delta. Validate it before touching either base values
// or animation ownership; only a fully prepared candidate can become live.
bool CommitValues(const Package& p,const EiemVariables& updates,const std::vector<PlaybackCommand>& commands,
                  std::set<std::string>& changed,ParameterEvents* events=nullptr,bool keyboard=false){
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
    for(const auto& command:commands){const auto& clip=p.shapeAnimations.at(command.second);
      if(command.first==EiemControlProgram::Instruction::Play)nextPlayer->Play(clip);
      else if(command.first==EiemControlProgram::Instruction::Pause)nextPlayer->Pause(clip);
      else{Require(command.first==EiemControlProgram::Instruction::Stop,"invalid playback command");nextPlayer->Stop(clip);}}
  }
  if(different&&events&&p.program&&!p.program->parameterEvents.empty()){
    const auto firstNew=events->size();
    try{
      for(const auto& [name,value]:updates){
        if(live.at(name)==value)continue;
        auto subscribed=p.program->parameterEvents.find(name);
        if(subscribed==p.program->parameterEvents.end())continue;
        for(const auto& event:subscribed->second){
          if((!event.keyboardOnly||keyboard)&&std::none_of(events->begin(),events->end(),[&](const auto& queued){return queued.subscription==&event;}))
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
bool DispatchParameterEvents(const Package& p,ParameterEvents& events,std::set<std::string>& changed,bool keyboard){
  bool publish=false;
  for(size_t index=0;index<events.size();++index){
    const auto [event,change]=events[index];
    try{
      const auto& base=variables.at(p.id);
      const auto& effective=EffectiveValues(p.id);
      auto result=EiemControlProgram::Execute(*p.program,event->action,base,0,&effective,&change);
      publish=CommitValues(p,result.updates,result.commands,changed,&events,keyboard)||publish;
    }catch(const std::exception& e){publish=ControlError(p,event->action,e)||publish;}
  }
  return publish;
}
bool SubmitValues(const Package& p,const EiemVariables& updates,const std::vector<PlaybackCommand>& commands,
                  std::set<std::string>& changed,const std::string& input,bool keyboard=false){
  try{
    ParameterEvents events;
    bool publish=CommitValues(p,updates,commands,changed,&events,keyboard);
    publish=programErrors.erase(p.id)!=0||publish;
    return DispatchParameterEvents(p,events,changed,keyboard)||publish;
  }
  catch(const std::exception& e){return ControlError(p,input,e);}
}
bool SwitchAnimationGroup(const Package& p,const ShapeAnimation& clip,std::set<std::string>& changed){
  using Instruction=EiemControlProgram::Instruction;
  std::vector<PlaybackCommand> commands;
  for(const auto& row:animations.at(p.id).clips)
    if(row.second.playing)commands.emplace_back(Instruction::Stop,row.first);
  commands.emplace_back(Instruction::Play,clip.id);
  return SubmitValues(p,{},commands,changed,clip.id);
}
bool SeekAnimation(const Package& p,const ShapeAnimation& clip,double seconds){
  auto& player=animations.at(p.id);
  if(clip.gameClock||!std::isfinite(seconds)||
     (player.selectedGroup!=clip.id&&!(player.selectedGroup.empty()&&p.shapeAnimations.size()==1)))return false;
  try{
    auto next=player;
    next.Seek(clip,seconds);
    std::swap(player,next);
    Changed(p.id);
    programErrors.erase(p.id);
    return true;
  }catch(const std::exception& error){return ControlError(p,clip.id,error);}
}
bool RunAction(const Package& p,const std::string& id,double elapsed,std::set<std::string>& changed,bool keyboard=false){
  if(!p.program)return false;
  try{
    const auto& effective=EffectiveValues(p.id);
    auto result=EiemControlProgram::Execute(*p.program,id,variables.at(p.id),elapsed,&effective);
    return SubmitValues(p,result.updates,result.commands,changed,id,keyboard);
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
            binding->value->Evaluate(EiemControlProgram::Evaluate(*p.program,effective)):prior->second.Value();
          Require(std::isfinite(start)&&std::abs(start)<=FLT_MAX,"invalid material tween start");
          Require(prior!=tweens->end()||tweens->size()<64,"too many active material tweens");
          tweens->insert_or_assign(binding->variable,MaterialTween{start,request.value,request.seconds});
        }
      }
      else if(request.operation==Op::Invoke) {
        Require(p.program&&p.program->actions.count(request.name),"GUI action absent: "+request.name);
        auto result=EiemControlProgram::Execute(*p.program,request.name,values,0,&effective);
        for(const auto& [name,value]:result.updates)stage(name,value);
        playback.insert(playback.end(),result.commands.begin(),result.commands.end());
      } else if(request.operation==Op::Trigger) {
        auto binding=std::find_if(p.bindings.begin(),p.bindings.end(),[&](const Binding& b){return b.id==request.name;});
        Require(binding!=p.bindings.end()&&binding->type!="hold","GUI requires a cycle/press binding: "+request.name);
        stage(binding->variable,Advance(*binding,values.at(binding->variable),0));
      } else {
        Require(p.shapeAnimations.count(request.name),"GUI clip absent: "+request.name);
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
    ParameterEvents events;
    bool publish=CommitValues(p,updates,playback,changed,&events);
    if(!newOwner.empty())materialTweens.merge(newOwner);
    else if(tweens&&tweenOwner!=materialTweens.end()){
      if(tweens->empty())materialTweens.erase(tweenOwner);
      else tweenOwner->second.swap(*tweens);
    }
    if(committed)*committed=true;
    publish=programErrors.erase(p.id)!=0||publish;
    return DispatchParameterEvents(p,events,changed,false)||publish;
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
  DissolveProfiles keyboard,ui;
  for(const auto& [owner,rule]:renderRules.dissolves){
    if(rule->enabled)try{
      if(!rule->enabled->Evaluate(EffectiveValues(owner->id)))continue;
    }catch(const std::exception& error){
      Log("[CONTROL-DISSOLVE-GAP] mod=%s rule=%s reason=%s",owner->id.c_str(),rule->id.c_str(),error.what());
      continue;
    }
    keyboard.insert(keyboard.end(),rule->profiles.begin(),rule->profiles.end());
    if(!rule->keyboardOnly)ui.insert(ui.end(),rule->profiles.begin(),rule->profiles.end());
  }
  const auto snapshot=[](const std::shared_ptr<const DissolveProfiles>& current,DissolveProfiles profiles)
      ->std::shared_ptr<const DissolveProfiles>{
    if(current&&*current==profiles)return current;
    if(profiles.empty())return {};
    return std::make_shared<const DissolveProfiles>(std::move(profiles));
  };
  auto nextKeyboard=snapshot(renderRules.keyboardDissolves,std::move(keyboard));
  auto nextUi=snapshot(renderRules.uiDissolves,std::move(ui));
  if(nextKeyboard!=renderRules.keyboardDissolves)++dissolveRulesRevision;
  renderRules.keyboardDissolves=std::move(nextKeyboard);
  renderRules.uiDissolves=std::move(nextUi);
  dissolveRulesDirty=false;
}
bool DissolveProfileActive(const std::shared_ptr<const EiemControlRenderRules::Dissolve>& profile){
  const auto& profiles=renderRules.keyboardDissolves;
  return profiles&&std::find(profiles->begin(),profiles->end(),profile)!=profiles->end();
}
template<class Submit> bool SwitchShortcut(const Package& package,const std::string& input,bool keyboard,Submit submit){
  if(package.parts.empty()||panel.modsHidden)return submit();
  RefreshDissolveRules();
  const auto profiles=keyboard?renderRules.keyboardDissolves:renderRules.uiDissolves;
  if(!profiles)return submit();
  const auto before=EffectiveValues(package.id);
  const auto previousRevision=stateRevisions.at(package.id);
  bool publish=submit();
  if(previousRevision==stateRevisions.at(package.id))return publish;
  const auto& after=EffectiveValues(package.id);
  for(const auto& [partId,part]:package.parts)if(part.visible){
    try{
      const bool oldVisible=part.visible->Evaluate(before)!=0;
      const bool newVisible=part.visible->Evaluate(after)!=0;
      if(oldVisible!=newVisible)partTransitions[{package.id,partId}]={newVisible,profiles};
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
    if(!focused || !controlGraph || command.revision!=revision ||
       (external&&panel.modsHidden) ||
       (!scripted&&!external&&!panel.open) ||
       (!scripted&&!external&&command.action!=Action::Keyboard&&command.action!=Action::GuiEnabled&&command.scope!=scopeRevision)) continue;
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
      if(owner->program&&a!=owner->program->actions.end()&&a->second.exposed)publish=SwitchShortcut(*owner,command.name,false,[&]{return RunAction(*owner,command.name,0,changed);})||publish;continue;}
    auto& values=variables.at(owner->id);
    auto animation=owner->shapeAnimations.find(command.name);
    if(command.action==Action::AnimationSeek){
      if(animation!=owner->shapeAnimations.end())
        publish=SeekAnimation(*owner,animation->second,command.value)||publish;
      continue;
    }
    if(command.action==Action::AnimationSelect||command.action==Action::AnimationPlay||command.action==Action::AnimationPause||command.action==Action::AnimationStop||command.action==Action::AnimationSpeed||command.action==Action::AnimationReset){
      if(animation==owner->shapeAnimations.end())continue;const auto& clip=animation->second;auto& player=animations.at(owner->id);auto& playback=player.clips.at(clip.id);
      if(command.action==Action::AnimationSelect){
        if(player.selectedGroup!=clip.id||!playback.playing)
          publish=SwitchAnimationGroup(*owner,clip,changed)||publish;
      }else if(command.action==Action::AnimationSpeed||command.action==Action::AnimationReset){
        if(owner->program){auto d=owner->program->parameters.find(clip.speedVariable);if(d!=owner->program->parameters.end()&&(!d->second.exposed||d->second.computed))continue;}
        double speed=command.action==Action::AnimationReset?clip.speed:command.value;
        publish=SubmitValues(*owner,{{clip.speedVariable,speed}},{},changed,clip.id)||publish;
      }else if(command.action!=Action::AnimationPause||playback.playing){
        auto op=command.action==Action::AnimationPlay?EiemControlProgram::Instruction::Play:
          command.action==Action::AnimationStop?EiemControlProgram::Instruction::Stop:EiemControlProgram::Instruction::Pause;
        publish=SubmitValues(*owner,{},{{op,clip.id}},changed,clip.id)||publish;
      }continue;
    }
    if(command.action==Action::Value||command.action==Action::ExternalValue) {
      auto control=owner->controls.find(command.name);const EiemControlProgram::Parameter* parameter=nullptr;
      if(owner->program){auto d=owner->program->parameters.find(command.name);if(d!=owner->program->parameters.end())parameter=&d->second;}
      if(parameter){if(!parameter->exposed||parameter->computed)continue;try{parameter->Validate(command.value);}catch(const std::exception&){continue;}}
      else if(control==owner->controls.end() || !std::isfinite(command.value) ||command.value<control->second.minimum || command.value>control->second.maximum) continue;
      publish=SubmitValues(*owner,{{command.name,command.value}},{},changed,command.name)||publish;
    } else {
      auto binding=std::find_if(owner->bindings.begin(),owner->bindings.end(),[&](const Binding& b){return b.id==command.name;});
      if(binding==owner->bindings.end()) continue;
      if(command.action==Action::Hold && binding->type=="hold" && (command.value==0 || command.value==1)) {
        if(command.value==1){uiHold=binding->id;uiHoldPackage=owner->id;}
        else if(uiHoldPackage==owner->id&&uiHold==binding->id){uiHold.clear();uiHoldPackage.clear();}
      }
      else if((command.action==Action::Invoke ||
              (command.action==Action::ExternalInvoke&&keySwitchEnabled.at(owner->id))) && binding->type!="hold") {
        publish=SwitchShortcut(*owner,binding->id,false,[&]{
            return SubmitValues(*owner,{{binding->variable,Advance(*binding,values.at(binding->variable),0)}},{},changed,binding->id);
          })||publish;
      }
    }
  }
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
  for (const auto& package:keys){
    auto entry=controlOwners.find(package.first);
    if(entry==controlOwners.end())continue;
    const Package* owner=entry->second;
    for (const auto& key:package.second) {
    auto id=package.first+"/"+key.id;
    // Observe physical edges even while unfocused; returning to the game with
    // an already-held cycle key must not manufacture a new press.
    bool physical=!reserved(key.key)&&sample(key.key),previous=held[id];held[id]=physical;
    bool down=focused && keySwitchEnabled.at(package.first) && !panelVisible && physical;
    bool uiDown=focused && panel.open && package.first==uiHoldPackage && key.type=="hold" && key.id==uiHold;
    double before=variables.at(package.first).at(key.variable);
    if (uiDown || (down && (key.type=="hold" || EiemInputCode::Press(key.key.vk,previous)) && rendered(*owner)))
      publish=SwitchShortcut(*owner,key.id,!uiDown,[&]{
        return SubmitValues(*owner,{{key.variable,Advance(key,before,elapsed)}},{},changed,key.id,!uiDown);
      })||publish;
    double value=variables.at(package.first).at(key.variable);
    if (physical!=previous || before!=value && key.type!="hold")
      Log("[CONTROL-RUNTIME-KEY] package=%s binding=%s vk=%u down=%d focused=%d enabled=%d panel=%d value=%.6g",package.first.c_str(),key.id.c_str(),key.key.vk,int(physical),int(focused),int(keySwitchEnabled.at(package.first)),int(panel.open.load()),value);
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
      const auto& clip=p.shapeAnimations.at(id);
      if(player.clips.at(id).playing)
        publish=SubmitValues(p,{},{{EiemControlProgram::Instruction::Stop,id}},changed,id)||publish;
      else if(clip.DrivesGameRig())
        publish=SwitchAnimationGroup(p,clip,changed)||publish;
      else publish=SubmitValues(p,{},{{EiemControlProgram::Instruction::Play,id}},changed,id)||publish;
    }else{
      auto current=std::find(binding.groups.begin(),binding.groups.end(),player.selectedGroup);
      auto next=current==binding.groups.end()?binding.groups.begin():std::next(current);
      if(next==binding.groups.end())next=binding.groups.begin();
      publish=SwitchAnimationGroup(p,p.shapeAnimations.at(*next),changed)||publish;
    }
  }
  if(controlGraph)for(const auto& p:*controlGraph)if(p.program)for(const auto& event:p.program->events){
    auto& old=held[p.id+"/"+event.id];
    const bool physical=!reserved(event.key)&&sample(event.key),before=old;
    old=physical;
    const bool fire=event.trigger=="hold"?physical:event.trigger=="release"?before&&!physical:
      physical&&EiemInputCode::Press(event.key.vk,before);
    if(focused&&!panelVisible&&keySwitchEnabled.at(p.id)&&fire&&rendered(p)){
      const double dt=event.trigger=="hold"?elapsed:0;
      publish=SwitchShortcut(p,event.id,true,[&]{return RunAction(p,event.action,dt,changed,true);})||publish;
    }
  }
  Capture(changed);if(publish||!changed.empty()) PublishPanel();
}
void AdvanceAnimations(double elapsed){
  bool publish=false,advanced=false;
  if(controlGraph)for(auto index:animationPackages){const auto& p=controlGraph->at(index);
    try{auto& player=animations.at(p.id);bool changed=player.Advance(p,variables.at(p.id),elapsed);publish|=changed;publish|=animationErrors.erase(p.id)!=0;
      if(changed||player.LastVisited()!=0){Changed(p.id);advanced=true;}
    }catch(const std::exception& e){bool different=animationErrors[p.id]!=e.what();
      if(different)Log("[CONTROL-ANIMATION-GAP] mod=%s reason=%s",p.id.c_str(),e.what());
      animationErrors[p.id]=e.what();publish|=different;
    }
  }
  if(publish||(advanced&&panel.Visible()))PublishPanel();
}
double ShapeValue(const std::string& package,const std::string& variable){return EffectiveValues(package).at(variable);}
} // namespace RuntimeControls
