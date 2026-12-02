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
using LogicRoute=std::pair<size_t,size_t>;
struct LogicKey {size_t package,script,key;};
std::vector<LogicKey> logicKeys;
std::vector<LogicRoute> globalLogicScripts,environmentScripts;
struct LogicBudget {
  using Clock=std::chrono::steady_clock;
  int instructions,calls;
  Clock::duration spent{};
  bool Available(const char* queue)const{
    // Reserve enough for one callback so a shared cutoff never interrupts
    // Lua after it has already mutated its own state.
    if(instructions>=100&&calls>0&&spent<std::chrono::milliseconds(2))return true;
    auto now=GetTickCount64();static ULONGLONG logged=0;
    if(!logged||now-logged>=5000){Log("[LUA-LOGIC-BUDGET] queue=%s instructions=%d callbacks=%d spent_us=%lld",queue,instructions,calls,
      static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(spent).count()));logged=now;}
    return false;
  }
  struct Charge {
    LogicBudget& budget;
    Clock::time_point start=Clock::now();
    ~Charge(){budget.spent+=Clock::now()-start;}
  };
};
LogicBudget observerBudget{500,128},actionBudget{500,128};
size_t nextGlobalObserver=0;
size_t nextLogicKey=0;
std::optional<std::vector<EiemLuaLogic::Shortcut>> shortcutSnapshot;
std::map<std::pair<std::string,std::string>,std::unique_ptr<EiemLuaLogic::Script>> logicScripts;
struct EnvironmentCache {uint64_t revision;EiemLuaLogic::Environment output;};
std::map<LogicRoute,EnvironmentCache> environmentCache;
std::atomic<uint32_t> characterSurface{0};
std::optional<uint64_t> environmentRevision;
std::vector<EiemLuaLogic::MaterialOverride> materialOverrides;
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
uint32_t EnvironmentBits(const EiemLuaLogic::Environment& value){
  const auto pack=[](const auto& channel)->uint32_t{
    return channel?0x100u+uint32_t(std::lround(*channel*255)):0;
  };
  return pack(value.wetness)|(pack(value.snow)<<9);
}
using DissolveProfiles=std::vector<std::shared_ptr<const EiemLuaLogic::Dissolve>>;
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
  std::vector<LogicKey> logicKeys;
  std::vector<LogicRoute> globalLogicScripts,environmentScripts;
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
  state.logicKeys.clear();state.globalLogicScripts.clear();state.environmentScripts.clear();
  state.continuousChannels.clear();
  state.stateRevisions.clear();state.effectiveRevisions.clear();state.owners.clear();
  for(size_t i=0;i<state.graph->size();++i){const auto& p=state.graph->at(i);if(!p.shapeAnimations.empty())state.animationPackages.push_back(i);
    if(p.loadError.empty())for(size_t script=0;script<p.luaScripts.size();++script){
      const auto& entry=p.luaScripts[script];
      if(!entry.enabled||entry.path.empty())continue;
      for(size_t key=0;key<entry.keys.size();++key)state.logicKeys.push_back({i,script,key});
      if(entry.environment)state.environmentScripts.emplace_back(i,script);
      else if(entry.global)state.globalLogicScripts.emplace_back(i,script);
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
  const auto order=[&](LogicRoute a,LogicRoute b){
    const auto& left=state.graph->at(a.first);const auto& right=state.graph->at(b.first);
    const auto& ls=left.luaScripts[a.second];const auto& rs=right.luaScripts[b.second];
    if(ls.priority!=rs.priority)return ls.priority>rs.priority;
    return std::tie(left.id,ls.id)<std::tie(right.id,rs.id);
  };
  std::sort(state.globalLogicScripts.begin(),state.globalLogicScripts.end(),order);
  std::sort(state.environmentScripts.begin(),state.environmentScripts.end(),order);
  const auto& groups=*state.panelSnapshot->characters;
  state.character.clear();
  if(groups.count(selectedCharacter)&&controlGraph&&!controlGraph->empty())state.character=selectedCharacter;
  else if(auto first=groups.upper_bound(EiemCharacterMods::Functions);first!=groups.end())state.character=first->first;
  else if(groups.count(EiemCharacterMods::Functions))state.character=EiemCharacterMods::Functions;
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
  return key.vk && (GetAsyncKeyState(key.vk)&0x8000) &&
    (!(key.modifiers&MOD_SHIFT) || (GetAsyncKeyState(VK_SHIFT)&0x8000)) &&
    (!(key.modifiers&MOD_CONTROL) || (GetAsyncKeyState(VK_CONTROL)&0x8000)) &&
    (!(key.modifiers&MOD_ALT) || (GetAsyncKeyState(VK_MENU)&0x8000));
}
bool ShortcutDown(const EiemKeyChord& key) {
  if(!key.vk || !(GetAsyncKeyState(key.vk)&0x8000))return false;
  UINT modifiers=0;
  if(GetAsyncKeyState(VK_CONTROL)&0x8000)modifiers|=MOD_CONTROL;
  if(GetAsyncKeyState(VK_SHIFT)&0x8000)modifiers|=MOD_SHIFT;
  if(GetAsyncKeyState(VK_MENU)&0x8000)modifiers|=MOD_ALT;
  return EiemKeyChordMatches(key,modifiers);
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
    for(const auto& script:package.luaScripts)for(const auto& key:script.keys)
      state.held[package.id+"/"+key.id]=ShortcutDown(key.chord);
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
  logicKeys.swap(state.logicKeys);globalLogicScripts.swap(state.globalLogicScripts);environmentScripts.swap(state.environmentScripts);
  logicScripts.clear();environmentCache.clear();environmentRevision.reset();characterSurface=0;partTransitions.clear();shortcutSnapshot.reset();
  materialTweens.clear();materialOverrides.clear();++materialOverrideRevision;
  nextGlobalObserver=0;
  nextLogicKey=0;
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
    for(const auto& script:p.luaScripts)for(const auto& key:script.keys)
      next.held[p.id+"/"+key.id]=AnimationKeyDown(key.chord,sample);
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
void Changed(const std::string& package){++stateRevisions[package];++valueRevision;}
using PlaybackCommand=std::pair<EiemControlProgram::Instruction::Op,std::string>;
// Every input submits a delta. Validate it before touching either base values
// or animation ownership; only a fully prepared candidate can become live.
bool CommitValues(const Package& p,const EiemVariables& updates,const std::vector<PlaybackCommand>& commands,
                  std::set<std::string>& changed){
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
  EiemVariables nextValues;
  if(different){nextValues=live;for(const auto& value:updates)nextValues.at(value.first)=value.second;changed.insert(p.id);}
  if(different)live.swap(nextValues);
  if(nextPlayer)std::swap(player,*nextPlayer);
  if(different||playback)Changed(p.id);
  return different||playback;
}
bool ControlError(const Package& p,const std::string& input,const std::exception& e){
  bool different=programErrors[p.id]!=e.what();
  if(different)Log("[CONTROL-ACTION-GAP] mod=%s input=%s reason=%s",p.id.c_str(),input.c_str(),e.what());
  programErrors[p.id]=e.what();return different;
}
bool SubmitValues(const Package& p,const EiemVariables& updates,const std::vector<PlaybackCommand>& commands,
                  std::set<std::string>& changed,const std::string& input){
  try{bool publish=CommitValues(p,updates,commands,changed);return programErrors.erase(p.id)!=0||publish;}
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
bool RunAction(const Package& p,const std::string& id,double elapsed,std::set<std::string>& changed){
  if(!p.program)return false;
  try{
    const auto& effective=EffectiveValues(p.id);
    auto result=EiemControlProgram::Execute(*p.program,id,variables.at(p.id),elapsed,&effective);
    EiemVariables updates;for(const auto& name:result.written)updates.emplace(name,result.values.at(name));
    return SubmitValues(p,updates,result.commands,changed,id);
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
        for(const auto& name:result.written)stage(name,result.values.at(name));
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
    bool publish=CommitValues(p,updates,playback,changed);
    if(!newOwner.empty())materialTweens.merge(newOwner);
    else if(tweens&&tweenOwner!=materialTweens.end()){
      if(tweens->empty())materialTweens.erase(tweenOwner);
      else tweenOwner->second.swap(*tweens);
    }
    if(committed)*committed=true;
    return programErrors.erase(p.id)!=0||publish;
  } catch(const std::exception& e) {return ControlError(p,source,e);}
}
EiemLuaLogic::Shortcut Shortcut(const Package& p,const std::string& id,const char* kind,EiemKeyChord key) {
  return {p.id,DeclaredId(p),id,kind,EiemFormatKeyChord(key),p.loadError.empty()&&
      keySwitchEnabled.at(p.id)&&!(key==settings.Get().toggleMods)};
}
const std::vector<EiemLuaLogic::Shortcut>& LuaShortcuts(){
  if(shortcutSnapshot)return *shortcutSnapshot;
  auto& result=shortcutSnapshot.emplace();
  if(!controlGraph)return result;
  for(const auto& p:*controlGraph){
    for(const auto& key:p.bindings)result.push_back(Shortcut(p,key.id,"key",key.key));
    if(p.program)for(const auto& event:p.program->events)
      result.push_back(Shortcut(p,event.id,"event",event.key));
    for(const auto& script:p.luaScripts)for(const auto& key:script.keys){
      auto entry=Shortcut(p,key.id,"lua",key.chord);
      const auto config=settings.Get();
      entry.enabled&=script.enabled&&bool(script.source)&&key.chord.vk!=config.reload.vk&&key.chord.vk!=config.gui.vk;
      result.push_back(std::move(entry));
    }
    for(const auto& clip:p.shapeAnimations)if(clip.second.key.vk)
      result.push_back(Shortcut(p,clip.first,"animation",clip.second.key));
    if(p.customGui.key.vk){
      auto entry=Shortcut(p,"gui","panel",p.customGui.key);
      entry.enabled&=customGuiEnabled.at(p.id)&&p.customGui.error.empty();
      result.push_back(std::move(entry));
    }
  }
  return result;
}
EiemLuaLogic::Script* LogicScript(const Package& p,const EiemLuaLogic::Declaration& script,LogicBudget& budget){
  auto [row,inserted]=logicScripts.try_emplace(std::make_pair(p.id,script.id));
  if(inserted){
    if(script.source){
      LogicBudget::Charge charge{budget};
      --budget.calls;
      auto vm=std::make_unique<EiemLuaLogic::Script>();
      if(vm->Load(*script.source,"@"+script.path,&budget.instructions))row->second=std::move(vm);
      else Log("[LUA-LOGIC-GAP] mod=%s script=%s reason=%s",p.id.c_str(),script.path.c_str(),vm->error.c_str());
    }else if(!script.error.empty())
      Log("[LUA-LOGIC-GAP] mod=%s script=%s reason=%s",p.id.c_str(),script.path.c_str(),script.error.c_str());
  }
  return row->second.get();
}
std::optional<EiemLuaLogic::Result> RunLogic(const Package& p,EiemLuaLogic::Script& script,
    const EiemLuaLogic::Event& event,LogicBudget& budget,const std::string* action=nullptr,
    bool environment=false) {
  if(!script.error.empty())return {};
  LogicBudget::Charge charge{budget};
  --budget.calls;
  static const EiemLuaLogic::ListShortcuts list=LuaShortcuts;
  const EiemLuaLogic::ShapeVariable findShape=[&](const std::string& id,const std::string& name)->const std::string*{
    auto part=p.parts.find(id);
    if(part==p.parts.end())return nullptr;
    auto shape=part->second.shapes.find(name);
    if(shape!=part->second.shapes.end())return &shape->second;
    auto source=part->second.sourceShapes.find(name);
    return source==part->second.sourceShapes.end()?nullptr:&source->second;
  };
  auto result=script.Run({EffectiveValues(p.id),p.defaults,animations.at(p.id).clips,list,
      &budget.instructions,&findShape,environment,p.program.get()},event,action);
  if(!result&&!script.error.empty())
    Log("[LUA-LOGIC-GAP] mod=%s input=%s reason=%s",p.id.c_str(),
        environment?"on_environment":event.shortcut.id.c_str(),script.error.c_str());
  return result;
}
void RefreshEnvironment(){
  if(environmentScripts.empty())return;
  if(panel.modsHidden||panel.stopping){
    if(environmentRevision||characterSurface.load(std::memory_order_relaxed)||!materialOverrides.empty()){
      environmentRevision.reset();characterSurface=0;
      if(!materialOverrides.empty()){materialOverrides.clear();++materialOverrideRevision;}
    }
    return;
  }
  if(environmentRevision==valueRevision)return;
  LogicBudget budget{500,128};
  EiemLuaLogic::Environment combined;
  bool settled=true;
  for(const auto& route:environmentScripts){
    const auto& p=controlGraph->at(route.first);
    const auto& entry=p.luaScripts[route.second];
    const auto current=stateRevisions.at(p.id);
    auto cached=environmentCache.find(route);
    if(cached==environmentCache.end()||cached->second.revision!=current){
      if(budget.Available("environment")){
        const auto script=LogicScript(p,entry,budget);
        EiemLuaLogic::Environment output;
        const bool runs=script&&script->SetsEnvironment()&&script->error.empty();
        if(!runs||budget.Available("environment")){
          if(runs)if(auto result=RunLogic(p,*script,{},budget,nullptr,true))output=result->environment;
          cached=environmentCache.insert_or_assign(route,EnvironmentCache{current,output}).first;
        }
      }
      if(cached==environmentCache.end()||cached->second.revision!=current)settled=false;
    }
    if(cached==environmentCache.end())continue;
    const auto& value=cached->second.output;
    if(!combined.snow)combined.snow=value.snow;
    if(!combined.wetness)combined.wetness=value.wetness;
    const auto available=std::min<size_t>(128-combined.materials.size(),value.materials.size());
    combined.materials.insert(combined.materials.end(),value.materials.begin(),value.materials.begin()+available);
  }
  if(settled)environmentRevision=valueRevision;
  characterSurface.store(EnvironmentBits(combined),std::memory_order_relaxed);
  const auto same=[](const auto& a,const auto& b){
    return std::tie(a.shader,a.mesh,a.path,a.property,a.kind,a.values)==std::tie(b.shader,b.mesh,b.path,b.property,b.kind,b.values);
  };
  if(!std::equal(materialOverrides.begin(),materialOverrides.end(),combined.materials.begin(),combined.materials.end(),same)){
    materialOverrides.swap(combined.materials);++materialOverrideRevision;
  }
}
void BeginLogicFrame(){partTransitions.clear();shortcutSnapshot.reset();observerBudget={500,128};actionBudget={500,128};}
template<class Submit> bool SwitchShortcut(const Package& p,const std::string& id,const char* kind,
    EiemKeyChord chord,double elapsed,std::set<std::string>& changed,Submit submit){
  const auto observes=[](const auto& script){return script.enabled&&!script.path.empty()&&!script.environment;};
  const bool local=p.loadError.empty()&&std::any_of(p.luaScripts.begin(),p.luaScripts.end(),observes);
  if((!local&&globalLogicScripts.empty())||p.parts.empty()||panel.modsHidden)return submit();
  const auto before=EffectiveValues(p.id);
  const auto stateBefore=stateRevisions.at(p.id);
  bool publish=submit();
  if(stateBefore==stateRevisions.at(p.id))return publish;
  EiemLuaLogic::Event event{Shortcut(p,id,kind,chord),{},elapsed};
  if(strcmp(kind,"panel")==0||strcmp(kind,"external")==0){event.source=kind;event.shortcut.kind="key";}
  const auto& after=EffectiveValues(p.id);
  for(const auto& [partId,part]:p.parts)if(part.visible){
    try{
      const bool oldVisible=part.visible->Evaluate(before)!=0;
      const bool newVisible=part.visible->Evaluate(after)!=0;
      if(oldVisible!=newVisible)event.parts.push_back({partId,newVisible});
    }catch(const std::exception& error){publish=ControlError(p,id,error)||publish;}
  }
  if(event.parts.empty())return publish;
  auto profiles=std::make_shared<DissolveProfiles>();
  const auto notify=[&](const Package& owner,const EiemLuaLogic::Declaration& entry,DissolveProfiles& candidates){
    auto existing=logicScripts.find({owner.id,entry.id});
    if(existing!=logicScripts.end()&&(!existing->second||!existing->second->Observes()||!existing->second->error.empty()))return true;
    if(!observerBudget.Available("observer"))return false;
    auto script=LogicScript(owner,entry,observerBudget);
    if(!script||!script->Observes())return true;
    if(!observerBudget.Available("observer"))return false;
    auto result=RunLogic(owner,*script,event,observerBudget);
    if(!result)return true;
    bool committed=result->requests.empty();
    if(!committed){
      LogicBudget::Charge charge{observerBudget};
      publish=RunGuiRequests(owner,result->requests,changed,"Lua on_switch",&committed)||publish;
      if(!committed)script->Disable(programErrors.at(owner.id));
    }
    if(committed)for(auto& profile:result->dissolves)candidates.push_back(std::move(profile));
    return true;
  };
  bool budgetAvailable=true;
  if(local){
    std::vector<const EiemLuaLogic::Declaration*> ordered;
    for(const auto& entry:p.luaScripts)if(observes(entry))ordered.push_back(&entry);
    std::sort(ordered.begin(),ordered.end(),[](auto a,auto b){return a->priority!=b->priority?a->priority>b->priority:a->id<b->id;});
    for(const auto* entry:ordered)if(!notify(p,*entry,*profiles)){budgetAvailable=false;break;}
  }
  const auto observers=globalLogicScripts.size();
  if(budgetAvailable&&observers){
    std::map<size_t,DissolveProfiles> globalCandidates;
    for(size_t visited=0;visited<observers;++visited){
      const auto slot=(nextGlobalObserver+visited)%observers;
      const auto [package,script]=globalLogicScripts[slot];
      const auto& owner=controlGraph->at(package);
      if(owner.id==p.id)continue;
      DissolveProfiles candidates;
      if(!notify(owner,owner.luaScripts[script],candidates)){
        nextGlobalObserver=slot;
        break;
      }
      if(!candidates.empty())globalCandidates.emplace(slot,std::move(candidates));
    }
    for(auto& [slot,candidates]:globalCandidates)
      for(auto& profile:candidates)profiles->push_back(std::move(profile));
  }
  for(const auto& part:event.parts)
    partTransitions[{p.id,part.id}]={part.visible,profiles};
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
        enabled->second=command.value!=0;shortcutSnapshot.reset();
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
        keySwitchEnabled.at(owner->id)=enabled;shortcutSnapshot.reset();keySettings.Capture(*owner,enabled);publish=true;
        for(const auto& key:owner->bindings)held[owner->id+"/"+key.id]=sample(key.key);
        for(auto& binding:animationKeys)if(controlGraph->at(binding.package).id==owner->id)
          binding.held=AnimationKeyDown(binding.chord,sample);
         if(owner->program)for(const auto& event:owner->program->events)held[owner->id+"/"+event.id]=sample(event.key);
        for(const auto& script:owner->luaScripts)for(const auto& key:script.keys)
          held[owner->id+"/"+key.id]=AnimationKeyDown(key.chord,sample);
      }continue;
    }
    if(command.action==Action::InvokeAction){auto a=owner->program?owner->program->actions.find(command.name):std::map<std::string,EiemControlProgram::Action>::const_iterator{};
      if(owner->program&&a!=owner->program->actions.end()&&a->second.exposed)publish=RunAction(*owner,command.name,0,changed)||publish;continue;}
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
        publish=SwitchShortcut(*owner,binding->id,command.action==Action::ExternalInvoke?"external":"panel",
          binding->key,0,changed,[&]{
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
    if (uiDown || down && (key.type=="hold" || !previous))
      publish=SwitchShortcut(*owner,key.id,uiDown?"panel":"key",key.key,elapsed,changed,[&]{
        return SubmitValues(*owner,{{key.variable,Advance(key,before,elapsed)}},{},changed,key.id);
      })||publish;
    double value=variables.at(package.first).at(key.variable);
    if (physical!=previous || before!=value && key.type!="hold")
      Log("[CONTROL-RUNTIME-KEY] package=%s binding=%s vk=%u down=%d focused=%d enabled=%d panel=%d value=%.6g",package.first.c_str(),key.id.c_str(),key.key.vk,int(physical),int(focused),int(keySwitchEnabled.at(package.first)),int(panel.open.load()),value);
  }}
  if(controlGraph)for(auto& binding:animationKeys){
    const auto& p=controlGraph->at(binding.package);
    const bool physical=!reserved(binding.chord)&&AnimationKeyDown(binding.chord,sample),pressed=physical&&!binding.held;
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
  if(controlGraph)for(const auto& p:*controlGraph)if(p.program)for(const auto& event:p.program->events){auto& old=held[p.id+"/"+event.id];bool physical=!reserved(event.key)&&sample(event.key),before=old;old=physical;if(reserved(event.key))continue;
    bool fire=event.trigger=="hold"?physical:event.trigger=="release"?before&&!physical:!before&&physical;
    if(focused&&!panelVisible&&keySwitchEnabled.at(p.id)&&fire){
      const double dt=event.trigger=="hold"?elapsed:0;
      publish=SwitchShortcut(p,event.id,"event",event.key,dt,changed,[&]{return RunAction(p,event.action,dt,changed);})||publish;
    }
  }
  const auto logicCount=logicKeys.size();
  const auto firstLogic=nextLogicKey;
  bool deferred=false;
  if(controlGraph)for(size_t visited=0;visited<logicCount;++visited){
    const auto slot=(firstLogic+visited)%logicCount;
    const auto& binding=logicKeys[slot];
    const auto& p=controlGraph->at(binding.package);
    const auto& entry=p.luaScripts[binding.script];
    const auto& key=entry.keys[binding.key];
    if(key.chord.vk==config.reload.vk||key.chord.vk==config.gui.vk)continue;
    auto& previous=held[p.id+"/"+key.id];
    const bool physical=!reserved(key.chord)&&AnimationKeyDown(key.chord,sample);
    const bool fire=key.trigger=="hold"?physical:key.trigger=="release"?previous&&!physical:!previous&&physical;
    previous=physical;
    if(!fire||!focused||panelVisible||panel.modsHidden||!keySwitchEnabled.at(p.id))continue;
    auto existing=logicScripts.find({p.id,entry.id});
    if(existing!=logicScripts.end()&&(!existing->second||!existing->second->error.empty()))continue;
    if(deferred||!actionBudget.Available("action")){
      if(!deferred)nextLogicKey=slot;
      deferred=true;continue;
    }
    auto script=LogicScript(p,entry,actionBudget);if(!script)continue;
    if(!actionBudget.Available("action")){nextLogicKey=slot;deferred=true;continue;}
    const double dt=key.trigger=="hold"?elapsed:0;
    EiemLuaLogic::Event event{Shortcut(p,key.id,"lua",key.chord),{},dt};
    auto result=RunLogic(p,*script,event,actionBudget,&key.action);
    if(result&&!result->requests.empty()){
      publish=SwitchShortcut(p,key.id,"lua",key.chord,dt,changed,[&]{
        LogicBudget::Charge charge{actionBudget};
        bool committed=false;
        const auto updated=RunGuiRequests(p,result->requests,changed,"Lua action",&committed);
        if(!committed)script->Disable(programErrors.at(p.id));
        return updated;
      })||publish;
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
