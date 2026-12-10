#pragma once
#include <optional>

namespace DemandGenerationReload {
using FullResourceReload::Owner;
using RuntimeShapes::Ref;
constexpr ULONGLONG kPrefabProxyRetryIntervalMs=250;
constexpr ULONGLONG kPrefabProxyWaitTimeoutMs=3000;
constexpr ULONGLONG kPrefabProxyDeferredRetryMs=1500;
constexpr ULONGLONG kPrefabHolderPollMs=500;
constexpr ULONGLONG kUIRequestWaitMs=30000;

struct Prepared {
  std::shared_ptr<const DemandLoadingProbe::InstalledGeneration> generation;
  EiemGlobalConfig config;
  bool modsHidden=false;
  bool reloadConfig=false;
  bool saveAppearance=false;
};
enum class OwnerPhase {AwaitExisting, Queued, Released, WaitingModel, WaitingUI, Done, Ended, Failed};
struct OwnerReload {
  Owner owner;
  OwnerPhase phase=OwnerPhase::Queued;
  ULONGLONG started=0;
  bool timeoutLogged=false;
  Ref rebuildParent;
  ULONGLONG releasedAt=0;
};
struct PathReload {
  std::string path;
  uint64_t hash=0;
  std::vector<OwnerReload> owners;
  bool poolDiscarded=false,idlePoolChecked=false,cacheInvalidated=false;
  bool prefabInvalidated=false,prefabInvalidationAttempted=false,rawCaptured=false;
  ULONGLONG prefabRetryAt=0,prefabBlockedSince=0;
  ULONGLONG prefabHolderPollAt=0;
  bool prefabRetryDeferred=false,waitingForPrefabHolder=false;
  unsigned prefabDeferredRetries=0;
  std::vector<Ref> rawAssets;
  bool failed=false;
  ULONGLONG started=0;
  std::string lastError;
};
std::mutex mutex;
std::atomic<bool> hasPendingCandidate{false};
std::shared_ptr<Prepared> pending;
bool modsHidden=false;
struct Committing {
  std::shared_ptr<const DemandLoadingProbe::InstalledGeneration> generation;
  bool modsHidden=false;
};
std::optional<Committing> committing;
struct AppearanceRequest {std::string character,mod;bool automatic=false;};
std::optional<AppearanceRequest> appearanceRequest;
bool settlingAppearance=false;
std::shared_ptr<const DemandLoadingProbe::InstalledGeneration> appearanceToSave;
struct HiddenControls {
  std::filesystem::path root;
  EiemVariables values;
  int stageMode=0;
  bool cameraEnabled=true;
  bool followMainActor=false;
  bool audioEnabled=true;
  double audioVolume=1.0;
  std::string timelineSelection;
  std::map<std::string,std::string> stageSlotSelection;
  std::map<std::string,std::string> stageDraftSlotSelection;
  std::map<std::string,std::vector<int>> stageExtraGroups;
  std::map<std::string,std::string> stageGroupTimeline;
  std::map<std::string,bool> stageGroupAudioEnabled;
  std::map<std::string,double> stageGroupAudioVolume;
  std::map<std::string,uint64_t> stageGroupActivation;
  std::map<std::string,EiemControlPanel::StageGroupTransform> stageGroupTransforms;
  std::map<std::string,std::string> stageExtraSlotProfiles;
};
std::map<std::string,HiddenControls> hiddenControls;
std::vector<PathReload> reloads;
struct PendingUIModel {std::string path;ULONGLONG started;};
std::map<FullResourceReload::UIRequestKey,PendingUIModel> pendingUIRequests;
size_t cursor=0;
size_t uncoveredHelpers=0;
bool active=false;
bool hasDeferredRetries=false;
bool staggerVisibilityRelease=false;
uint64_t committedGeneration=0;

bool RequestAppearance(const std::string& character,const std::string& mod,bool automatic) {
  if(!FullResourceReload::enabled||!DemandLoadingProbe::enabled.load()){
    RuntimeControls::panel.appearanceStatus=EiemControlPanel::AppearanceStatus::Failed;
    return false;
  }
  std::lock_guard<std::mutex> lock(mutex);
  if(RuntimeControls::panel.appearanceStatus==EiemControlPanel::AppearanceStatus::Pending)return false;
  appearanceRequest=AppearanceRequest{character,mod,automatic};
  RuntimeControls::panel.appearanceStatus=EiemControlPanel::AppearanceStatus::Pending;
  SetEvent(queueEvent);
  return true;
}
void FlushAppearance() {
  std::shared_ptr<const DemandLoadingProbe::InstalledGeneration> saved;
  {std::lock_guard<std::mutex> lock(mutex);saved.swap(appearanceToSave);}
  if(!saved)return;
  try{
    EiemEntryPreferences::WriteText(gameDirectory/"plugin"/"eff_appearance.ini",
      EiemCharacterMods::ChoiceText(saved->appearanceChoices));
    RuntimeControls::panel.appearanceStatus=EiemControlPanel::AppearanceStatus::Ready;
  }catch(const std::exception& error){
    Log("[EFF-APPEARANCE] save=%s",error.what());
    RuntimeControls::panel.appearanceStatus=EiemControlPanel::AppearanceStatus::Failed;
  }
}

void EnsureOwnerPathHash(Owner& owner) {
  if(!owner.pathHash.Get()) {
    Require(!owner.path.empty(),"affected prefab path unavailable");
    owner.pathHash=FullResourceReload::Path(owner.path);
  }
  Require(owner.pathHash.Get(),"affected prefab path hash unavailable: "+owner.path);
}

size_t RetireOwnerBindings(const Owner& owner) {
  auto root=owner.root.Get();if(!RuntimeShapes::Alive(root))return 0;
  size_t retired=0;
  for(const auto& renderer:FullResourceReload::Components(root)) {
    RuntimeShapes::RetireRenderer(renderer.Get());
    RuntimeMaterials::Suspend(renderer.Get());
    ++retired;
  }
  if(retired)Log("[DEMAND-F10-OWNER-INVALIDATE] path=%s renderers=%zu bindingsRetired=1",
    owner.path.c_str(),retired);
  return retired;
}

// Names nominate a refresh, but only the game's logical manifest proves that
// this owner can consume that target. No payload is opened during selection.
bool LogicalOwnerContains(const std::string& path,const EiemDirectory::Identity& target,
    const std::set<std::string>& hints,uint64_t pathHash=0) {
  namespace D=DemandLoadingProbe;
  if(path.empty()||!D::api.lookup||!D::api.subLookup||!StartupDependencies::originalAll)return false;
  std::vector<Ref> manifests;
  {std::lock_guard<std::mutex> lock(D::mutex);for(const auto& row:D::manifests)
    if(row.second->object.Get())manifests.push_back(row.second->object);}
  for(const auto& manifest:manifests)try {
    Bytes targetInfo;bool exact=false;
    const auto ownerBundle=D::PrefabBundle(manifest.Get(),path,pathHash);if(!ownerBundle)continue;
    std::set<uint64_t> targetBundles;
    if(D::LookupTarget(manifest.Get(),target,targetInfo,exact)){uint64_t key=0;
      memcpy(&key,targetInfo.data()+D::api.bundleOffset,8);if(key)targetBundles.insert(key);}
    if(targetBundles.empty()&&!hints.empty()){StartupDependencies::Names names;for(const auto& hint:hints)names[hint];
      auto keys=StartupDependencies::ManifestKeys(manifest.Get(),StartupDependencies::State(manifest.Get()),names,false);
      for(const auto& key:keys)targetBundles.insert(key.second);}
    if(targetBundles.count(ownerBundle))return true;
    if(targetBundles.empty())continue;
    auto dependencies=StartupDependencies::NewListForManifest(manifest.Get());
    StartupDependencies::originalAll(manifest.Get(),ownerBundle,dependencies.Get(),StartupDependencies::api.allInfo);
    for(auto key:StartupDependencies::ReadList(dependencies.Get()))if(targetBundles.count(key))return true;
  }catch(const std::exception& error){Log("[DEMAND-F10-SELECTION-GAP] path=%s target=%s#%s reason=%s nameOnlyMatchRejected=1",
    path.c_str(),target.path.c_str(),target.asset.c_str(),error.what());}
  return false;
}
std::string SourceMeshName(std::string name) {
  for(const char* suffix:{" (Instance)","(Instance)"," (Clone)","(Clone)"}) {
    const auto length=strlen(suffix);if(name.size()>length&&name.compare(name.size()-length,length,suffix)==0){
      name.erase(name.size()-length);break;}}
  return name;
}
struct SelectionContext {
  const EiemDemandGenerationDiff::Delta& delta;
  std::set<std::string> changedParts;
  using Routes=std::map<EiemDirectory::Identity,std::set<std::string>>;
  std::map<std::string,Routes> targetsByMesh;
  std::map<std::pair<std::string,EiemDirectory::Identity>,bool> logicalOwners;
  explicit SelectionContext(const DemandLoadingProbe::InstalledGeneration& next):delta(next.delta){
    for(const auto& identity:delta.targets)targetsByMesh[identity.second][{identity.first,identity.second}];
    for(const auto& target:next.targets)if(delta.packages.count(target.mod)&&!delta.controlOnlyPackages.count(target.mod)){
      changedParts.insert(target.partIds.begin(),target.partIds.end());
      auto& hints=targetsByMesh[target.source.asset][target.source];if(!target.bundle.empty())hints.insert(target.bundle);
    }
    for(auto& row:targetsByMesh)for(auto& target:row.second){
      auto hints=next.deltaRoutes.find(target.first);
      if(hints!=next.deltaRoutes.end())target.second.insert(hints->second.begin(),hints->second.end());
    }
  }
};
bool Affected(void* root,SelectionContext& selection,const std::string& path={},uint64_t pathHash=0) {
  if(!selection.delta.changed)return false;
  if(!RuntimeShapes::Alive(root))return true;
  for(const auto& renderer:FullResourceReload::Components(root)) {
    auto mesh=RuntimeShapes::SourceMesh(renderer.Get());
    auto spec=RuntimeShapes::Match(renderer.Get(),RuntimeShapes::BindingMesh(renderer.Get(),mesh));
    if(spec){
      if(selection.delta.packages.count(spec->package)&&!selection.delta.controlOnlyPackages.count(spec->package))return true;
      auto targets=selection.targetsByMesh.find(spec->target.asset);
      if(targets!=selection.targetsByMesh.end()&&targets->second.count(spec->target))return true;
    }
    if(!path.empty()&&!selection.targetsByMesh.empty()&&RuntimeShapes::Alive(mesh)){
      const auto name=SourceMeshName(String(RuntimeShapes::Call(RuntimeShapes::api.name,mesh)));
      auto targets=selection.targetsByMesh.find(name);
      if(targets!=selection.targetsByMesh.end())for(const auto& target:targets->second){
        auto [found,inserted]=selection.logicalOwners.try_emplace({path,target.first},false);
        if(inserted)found->second=LogicalOwnerContains(path,target.first,target.second,pathHash);
        if(found->second)return true;
      }
    }
    if(selection.changedParts.empty()||!RuntimeShapes::api.rendererGameObject)continue;
    auto gameObject=Ref::Make(RuntimeShapes::Call(RuntimeShapes::api.rendererGameObject,renderer.Get()),false);
    if(!RuntimeShapes::Alive(gameObject.Get()))continue;
    auto marker=EiemDirectory::RendererPartMarker(String(RuntimeShapes::Call(
      RuntimeShapes::api.name,gameObject.Get())));
    if(selection.changedParts.count(marker))return true;
  }
  return false;
}

uint64_t PathHash(const std::string& path) {
  auto value=FullResourceReload::Path(path);uint64_t hash=0;
  Require(FullResourceReload::api.pathHashField,"game resource path hash field unavailable");
  il2cpp_field_get_value(value.Get(),FullResourceReload::api.pathHashField,&hash);
  Require(hash,"affected prefab path hash is zero: "+path);return hash;
}

uint64_t OwnerPathHash(const Owner& owner) {
  Require(owner.pathHash.Get()&&FullResourceReload::api.pathHashField,"affected prefab path hash unavailable: "+owner.path);
  uint64_t hash=0;il2cpp_field_get_value(owner.pathHash.Get(),FullResourceReload::api.pathHashField,&hash);
  Require(hash,"affected prefab path hash is zero: "+owner.path);return hash;
}

PathReload& AddPath(const std::string& path,uint64_t hash) {
  auto found=std::find_if(reloads.begin(),reloads.end(),[&](const auto& row){
    return row.hash==hash||FullResourceReload::SameAssetPath(row.path,path);
  });
  if(found==reloads.end()){
    PathReload row;row.path=path;row.hash=hash;
    reloads.push_back(std::move(row));return reloads.back();
  }
  if(!found->hash)found->hash=hash;
  if(found->path.rfind("prefab-proxy:",0)==0&&path.rfind("prefab-proxy:",0)!=0)found->path=path;
  return *found;
}

std::shared_ptr<const DemandLoadingProbe::InstalledGeneration> ExcludeMods(
    const std::shared_ptr<const DemandLoadingProbe::InstalledGeneration>& source,
    const std::set<std::string>& excluded) {
  if(excluded.empty())return source;
  auto next=std::make_shared<DemandLoadingProbe::InstalledGeneration>(*source);
  for(const auto& id:excluded){next->authors.erase(id);next->snapshot.erase(id);}
  auto removeExcluded=[&](auto& targets){
    targets.erase(std::remove_if(targets.begin(),targets.end(),[&](const auto& target){
      return excluded.count(target.mod)!=0;
    }),targets.end());
  };
  removeExcluded(next->declaredTargets);
  removeExcluded(next->targets);
  auto packages=std::make_shared<std::vector<Package>>();
  for(const auto& package:*source->packages)if(!excluded.count(package.id))packages->push_back(package);
  next->packages=packages;
  auto standalone=std::make_shared<std::vector<Package>>();
  for(const auto& package:*source->standalone)if(!excluded.count(package.id))standalone->push_back(package);
  next->standalone=standalone;
  next->observedMeshTargets.clear();
  next->dissolveShaders.clear();
  for(const auto& author:next->authors){
    EiemMaterialSwitch::CollectDissolveShaders(author.second->package,next->dissolveShaders);
    for(const auto& row:author.second->package.effects){
      const auto& effect=row.second;
      if(IsGamePrefabReplacement(effect))continue;
      if(!effect.targetPath.empty()&&!effect.targetAsset.empty())next->observedMeshTargets.insert({effect.targetPath,effect.targetAsset});
      for(const auto& lod:effect.lodTargets)next->observedMeshTargets.insert({lod.path,lod.asset});
    }
  }
  auto previous=DemandLoadingProbe::CurrentInstalledGeneration();
  if(!next->appearanceChoices.empty())DemandLoadingProbe::ApplyAppearance(*next);
  DemandLoadingProbe::RefreshGenerationDelta(*next,previous.get());
  return next;
}

Owner MakePartOwner(void* part,const FullResourceReload::LivePart& live) {
  Owner owner;owner.component=Ref::Make(part,false);owner.root=live.root;
  owner.path=live.path;owner.viewPart=true;owner.oldRootId=live.root.Get()?FullResourceReload::Id(live.root.Get()):0;
  if(live.model.Get()) {
    owner.viewPart=false;owner.component=live.model;owner.entity=Ref::Make(
      FullResourceReload::Call(FullResourceReload::api.modelEntity,owner.component.Get()),false);
    owner.oldRootId=owner.root.Get()?FullResourceReload::Id(owner.root.Get()):0;
    if(owner.entity.Get())FullResourceReload::CaptureConsumers(owner);
  } else if(!owner.path.empty()) {
    owner.config=FullResourceReload::PartConfig(part);
  }
  if(owner.path.empty()) {
    auto config=FullResourceReload::PartConfig(part);
    owner.config=config;
    owner.path=String(FullResourceReload::ReadObject(
      config.Get(),"modelPath","System.String"));
  }
  auto config=owner.config.Get()?owner.config:FullResourceReload::PartConfig(part);
  unsigned char pooled=0;il2cpp_field_get_value(config.Get(),FullResourceReload::Field(
    il2cpp_object_get_class(config.Get()),"usePool","System.Boolean"),&pooled);
  owner.directAsset=!pooled;
  if(owner.directAsset){
    owner.rawAsset=FullResourceReload::PartRawAsset(part);
    Require(owner.rawAsset.Get()||!RuntimeShapes::Alive(owner.root.Get()),"direct model part has no raw AssetProxy: "+owner.path);
  }
  EnsureOwnerPathHash(owner);
  return owner;
}

Ref WeaponModelOwner(const Owner& owner) {
  if(!owner.viewPart||owner.uiModel||!FullResourceReload::Inherits(
      owner.component.Get(),"Beyond.Gameplay.View","WeaponModelViewPart"))return {};
  auto model=Ref::Make(FullResourceReload::ReadObject(owner.component.Get(),
    "m_modelComponent","Beyond.Gameplay.View.IModelComponent"),false);
  if(!model.Get())return {}; // Standalone display part, not a world weapon.
  Require(FullResourceReload::Inherits(model.Get(),"Beyond.Gameplay.View","BaseModelComponent"),
    "weapon model owner is not a reloadable BaseModelComponent: "+owner.path);
  return model;
}

void CaptureWeaponParents(std::vector<OwnerReload>& owners) {
  // WeaponModelViewPart keeps its IModelComponent even while an attack moves
  // the weapon away from the skeleton. Renderer ancestry is not ownership.
  // Recover the main part directly when its load preceded our observation.
  for(size_t i=0;i<owners.size();++i){
    if(!owners[i].rebuildParent.Get())continue;
    const auto model=owners[i].rebuildParent;
    if(std::any_of(owners.begin(),owners.end(),[&](const auto& item){
        return !item.owner.viewPart&&item.owner.component.Get()==model.Get();}))continue;
    try{
      auto part=FullResourceReload::ReadObject(model.Get(),"m_mainPart","Beyond.Gameplay.View.ComplexModelViewPart");
      Require(part,"weapon owner has no main part");
      FullResourceReload::LivePart live;live.part=Ref::Make(part,false);live.model=model;
      live.root=Ref::Make(FullResourceReload::Call(FullResourceReload::api.getModel,model.Get()),false);
      auto parent=MakePartOwner(part,live);
      Require(parent.weapons.Get(),"weapon owner has no WeaponComponent");
      const auto phase=RuntimeShapes::Alive(parent.root.Get())?OwnerPhase::Queued:OwnerPhase::AwaitExisting;
      owners.push_back({std::move(parent),phase});
    }catch(const std::exception& error){
      // Preserve the relationship: ReleasePath must not release/reanimate the
      // part independently when its authoritative owner cannot be captured.
      Log("[DEMAND-F10-OWNER-GAP] kind=weapon-parent reason=%s independentWeaponReloadRejected=1",error.what());
    }
  }
}

Owner MakeUIOwner(void* root,const FullResourceReload::LiveUIModel& live) {
  Owner owner;owner.uiModel=true;owner.viewPart=true;owner.component=live.loader;
  owner.root=live.root;owner.uiLoadedRoot=live.root;owner.uiParent=live.parent;
  owner.uiCallback=live.callback;owner.path=live.path;owner.oldRootId=FullResourceReload::Id(root);
  EnsureOwnerPathHash(owner);
  owner.uiPage=FullResourceReload::CaptureUIPage(live.loader.Get(),root);
  Require(FullResourceReload::BindUIPage(owner.uiPage),"UI page does not own its recorded model");
  owner.prefabDependencies=FullResourceReload::UIWeaponDependencies(root);
  return owner;
}

void Prepare(bool toggle=false,bool readConfig=true) {
  std::optional<AppearanceRequest> requested;
  try {
    auto candidate=std::make_shared<Prepared>();
    std::shared_ptr<const DemandLoadingProbe::InstalledGeneration> previous;
    bool useInstalledDeclarations=false;
    {std::lock_guard<std::mutex> lock(mutex);
      const bool current=committing?committing->modsHidden:modsHidden;
      requested.swap(appearanceRequest);
      candidate->modsHidden=pending?pending->modsHidden:current;
      if(toggle)candidate->modsHidden=!candidate->modsHidden;
      candidate->reloadConfig=readConfig||(pending&&pending->reloadConfig);
      candidate->saveAppearance=bool(requested)||(pending&&pending->saveAppearance);
      useInstalledDeclarations=requested&&!candidate->reloadConfig&&!candidate->modsHidden&&!pending&&!committing&&!modsHidden;
      if(!candidate->modsHidden&&pending&&pending->saveAppearance)previous=pending->generation;
      else if(committing)previous=committing->generation;
      if(toggle&&!candidate->reloadConfig&&!candidate->saveAppearance&&candidate->modsHidden==current){
        pending.reset();
        hasPendingCandidate.store(false,std::memory_order_release);
        return;
      }
    }
    candidate->config=candidate->reloadConfig?EiemEntrySettings::Read(gameDirectory):settings.Get();
    if(candidate->modsHidden&&candidate->saveAppearance){
      candidate->saveAppearance=false;requested.reset();
      RuntimeControls::panel.appearanceStatus=EiemControlPanel::AppearanceStatus::Failed;
    }
    if(!previous)previous=DemandLoadingProbe::CurrentInstalledGeneration();
    auto choices=previous?previous->appearanceChoices:EiemCharacterMods::Choices{};
    if(candidate->modsHidden)candidate->generation=DemandLoadingProbe::PrepareHiddenGeneration(std::move(choices));
    else {
      if(requested){
        if(requested->automatic)choices.erase(requested->character);
        else choices.insert_or_assign(requested->character,requested->mod);
      }
      if(useInstalledDeclarations&&previous&&DemandLoadingProbe::InstalledGenerationFilesUnchanged(*previous)){
        auto selected=std::make_shared<DemandLoadingProbe::InstalledGeneration>(*previous);
        selected->serial=++DemandLoadingProbe::installedGenerationSerial;
        selected->appearanceChoices=std::move(choices);
        DemandLoadingProbe::ApplyAppearance(*selected);
        DemandLoadingProbe::RefreshGenerationDelta(*selected,previous.get());
        candidate->generation=std::move(selected);
      }else candidate->generation=DemandLoadingProbe::BuildInstalledGeneration({},candidate->config.modTextureMaxSize,choices,candidate->config.legacyLuaPanels);
    }
    Require(bool(candidate->generation),"Format 3 F10 candidate generation is absent");
    Require(DemandLoadingProbe::InstalledGenerationFilesUnchanged(*candidate->generation),
      "Format 3 Mod files changed while F10 declarations were prepared");
    std::set<std::string> excluded;auto expected=candidate->config.reload.vk,gui=candidate->config.gui.vk;
    for(const auto& package:*candidate->generation->packages){
      try{
        for(const auto& key:package.bindings)Require(key.key.vk!=expected&&key.key.vk!=gui,
          "Mod shortcut overlaps a global shortcut: "+key.id);
        for(const auto& animation:package.shapeAnimations)Require(animation.second.key.vk!=expected&&animation.second.key.vk!=gui,
          "Mod animation shortcut overlaps a global shortcut: "+animation.first);
      }
      catch(const std::exception& error){excluded.insert(package.id);Log("[DEMAND-F10-MOD-SKIP] mod=%s reason=%s otherModsContinue=1",package.id.c_str(),error.what());}
    }
    candidate->generation=ExcludeMods(candidate->generation,excluded);
    if(requested&&!requested->automatic)Require(candidate->generation->appearance.count(requested->character),
      "requested appearance is no longer installed");
    Require(DemandLoadingProbe::InstalledGenerationFilesUnchanged(*candidate->generation),
      "Format 3 Mod files changed while F10 declarations were validated");
    {std::lock_guard<std::mutex> lock(mutex);pending=candidate;hasPendingCandidate.store(bool(pending),std::memory_order_release);}
    const auto& delta=candidate->generation->delta;
    Log("[DEMAND-F10-PREPARED] generation=%llu changed=%d mods=%zu added=%zu removed=%zu modified=%zu affectedTargets=%zu resourcePayloadBytesRead=0 compiledBinRead=0",
      (unsigned long long)candidate->generation->serial,int(delta.changed),candidate->generation->packages->size(),
      delta.addedPackages.size(),delta.removedPackages.size(),delta.modifiedPackages.size(),delta.targets.size());
  } catch(const std::exception& error) {
    if(requested)RuntimeControls::panel.appearanceStatus=EiemControlPanel::AppearanceStatus::Failed;
    Log("[DEMAND-F10-REJECT] phase=prepare reason=%s previousGenerationRetained=1 resourcePayloadBytesRead=0",error.what());
  }
}

bool HasAppearanceRequest() {
  std::lock_guard<std::mutex> lock(mutex);
  return appearanceRequest.has_value();
}

void AddAffectedOwners(const DemandLoadingProbe::InstalledGeneration& candidate) {
  auto previous=std::move(reloads);
  reloads.clear();pendingUIRequests.clear();cursor=0;uncoveredHelpers=0;hasDeferredRetries=false;
  if(!candidate.delta.changed&&std::none_of(previous.begin(),previous.end(),[](const auto& path){return path.failed;}))return;
  SelectionContext selection(candidate);
  std::vector<OwnerReload> foundOwners;std::set<std::string> affectedPaths;
  // A failed published path remains affected even when the disk delta is
  // empty. Capture holders created since that failure before merging retries.
  for(const auto& old:previous)if(old.failed)
    affectedPaths.insert(FullResourceReload::NormalizeAssetPath(old.path));
  for(auto it=FullResourceReload::rawPrefabsByPath.begin();it!=FullResourceReload::rawPrefabsByPath.end();){
    bool affected=false;
    for(auto entry=it->second.begin();entry!=it->second.end();){
      if(!entry->proxy.Get()){entry=it->second.erase(entry);continue;}
      auto source=entry->source.Get();if(!affected&&RuntimeShapes::Alive(source)&&Affected(source,selection,it->first))affected=true;++entry;
    }
    if(affected){AddPath(it->first,PathHash(it->first));affectedPaths.insert(it->first);}
    if(it->second.empty())it=FullResourceReload::rawPrefabsByPath.erase(it);else ++it;
  }
  for(auto it=FullResourceReload::prefabProxySourcesByPath.begin();it!=FullResourceReload::prefabProxySourcesByPath.end();) {
    bool affected=false;
    const auto label="prefab-proxy:"+std::to_string(it->first);
    for(auto source=it->second.begin();source!=it->second.end();) {
      auto root=source->Get();if(!RuntimeShapes::Alive(root)){source=it->second.erase(source);continue;}
      affected=affected||Affected(root,selection,label,it->first);++source;
    }
    if(affected){auto label="prefab-proxy:"+std::to_string(it->first);AddPath(label,it->first);
      Log("[DEMAND-F10-CACHED-PREFAB] hash=%016llX activeOwnerCaptured=0 invalidateBeforeNextLoad=1",
        (unsigned long long)it->first);}
    if(it->second.empty())it=FullResourceReload::prefabProxySourcesByPath.erase(it);else ++it;
  }
  for(auto it=FullResourceReload::observedPrefabs.begin();it!=FullResourceReload::observedPrefabs.end();) {
    auto root=it->second.Get();if(!RuntimeShapes::Alive(root)){
      it=FullResourceReload::observedPrefabs.erase(it);continue;
    }
    if(!Affected(root,selection,it->first)){++it;continue;}
    auto path=it->first;AddPath(path,PathHash(path));affectedPaths.insert(FullResourceReload::NormalizeAssetPath(path));
    Log("[DEMAND-F10-CACHED-PREFAB] path=%s rootId=%d activeOwnerCaptured=0 invalidateBeforeNextLoad=1",
      path.c_str(),FullResourceReload::Id(root));
    ++it;
  }
  // Stage stand-ins own native Prefab handles even without a live world/UI owner.
  // A pending stand-in has no Renderers to inspect, so require a manifest route.
  const auto stageHash=[](const RuntimeStage::SpawnedGamePrefab& spawn){
    uint64_t hash=0;
    if(spawn.lease.pathHash.Get()&&FullResourceReload::api.pathHashField)
      il2cpp_field_get_value(spawn.lease.pathHash.Get(),FullResourceReload::api.pathHashField,&hash);
    return hash;
  };
  for(const auto& [key,slot]:RuntimeStage::slots)if(slot.gameSpawn){
    const auto& spawn=*slot.gameSpawn;
    const auto hash=stageHash(spawn);
    if(!hash||spawn.logicalPath.empty()||!candidate.delta.changed)continue;
    bool affected=false;
    if(RuntimeShapes::Alive(spawn.instance.Get()))
      affected=Affected(spawn.instance.Get(),selection,spawn.logicalPath,hash);
    else for(const auto& mesh:selection.targetsByMesh){
      for(const auto& [target,hints]:mesh.second){
        auto [found,inserted]=selection.logicalOwners.try_emplace({spawn.logicalPath,target},false);
        if(inserted)found->second=LogicalOwnerContains(spawn.logicalPath,target,hints,hash);
        if(found->second){affected=true;break;}
      }
      if(affected)break;
    }
    if(affected){
      AddPath(spawn.logicalPath,hash);
      affectedPaths.insert(FullResourceReload::NormalizeAssetPath(spawn.logicalPath));
    }
  }
  for(auto it=FullResourceReload::liveParts.begin();it!=FullResourceReload::liveParts.end();) {
    auto part=it->second.part.Get();if(!part){it=FullResourceReload::liveParts.erase(it);continue;}
    auto live=it->second;++it;
    try{
      auto owner=MakePartOwner(part,live);
      auto phase=RuntimeShapes::Alive(owner.root.Get())?OwnerPhase::Queued:OwnerPhase::AwaitExisting;
      if(Affected(owner.root.Get(),selection,owner.path))affectedPaths.insert(FullResourceReload::NormalizeAssetPath(owner.path));
      OwnerReload item;item.rebuildParent=WeaponModelOwner(owner);
      item.owner=std::move(owner);item.phase=phase;foundOwners.push_back(std::move(item));
    }catch(const std::exception& error){Log("[DEMAND-F10-OWNER-GAP] kind=world-part reason=%s otherOwnersContinue=1",error.what());}
  }
  for(const auto& row:FullResourceReload::liveUIModels) {
    auto root=row.first;try{
      auto owner=MakeUIOwner(root,row.second);
      if(Affected(root,selection,owner.path))affectedPaths.insert(FullResourceReload::NormalizeAssetPath(owner.path));
      foundOwners.push_back({std::move(owner),OwnerPhase::Queued});
    }catch(const std::exception& error){Log("[DEMAND-F10-OWNER-GAP] kind=ui reason=%s otherOwnersContinue=1",error.what());}
  }
  if(candidate.delta.changed){
    const auto now=GetTickCount64();
    for(const auto& row:FullResourceReload::pendingUIModels)
      pendingUIRequests.emplace(row.first,PendingUIModel{row.second,now});
  }
  CaptureWeaponParents(foundOwners);
  // A page may own the same raw weapon as the world without that weapon's
  // Renderer being parented to the page yet. Use the native owner's dependency
  // list, not visible geometry, to close the set of holders before releasing.
  bool expanded=true;while(expanded){expanded=false;
    for(const auto& child:foundOwners)if(child.rebuildParent.Get()&&
        affectedPaths.count(FullResourceReload::NormalizeAssetPath(child.owner.path))){
      for(const auto& parent:foundOwners)if(!parent.owner.viewPart&&parent.owner.weapons.Get()&&
          parent.owner.component.Get()==child.rebuildParent.Get()){
        if(affectedPaths.insert(FullResourceReload::NormalizeAssetPath(parent.owner.path)).second){
          expanded=true;
          Log("[DEMAND-F10-OWNER-DEPENDENCY] path=%s dependency=%s kind=world-weapon nativeModelOwner=1",
            parent.owner.path.c_str(),child.owner.path.c_str());
        }
      }
    }
    for(const auto& item:foundOwners){const auto path=FullResourceReload::NormalizeAssetPath(item.owner.path);
      if(affectedPaths.count(path))continue;
      for(const auto& dependency:item.owner.prefabDependencies)if(affectedPaths.count(dependency.path)){
        affectedPaths.insert(path);expanded=true;
        Log("[DEMAND-F10-OWNER-DEPENDENCY] path=%s dependency=%s kind=ui-weapon nativeHandleObserved=%d",
          item.owner.path.c_str(),dependency.path.c_str(),int(dependency.rawAsset.Get()!=nullptr));break;
      }
    }
  }
  for(auto& item:foundOwners){
    if(!affectedPaths.count(FullResourceReload::NormalizeAssetPath(item.owner.path)))continue;
    auto& batch=AddPath(item.owner.path,OwnerPathHash(item.owner));
    Log("[DEMAND-F10-OWNER-CAPTURE] path=%s kind=%s rootId=%d directAsset=%d nativeDependencies=%zu",
      item.owner.path.c_str(),item.owner.uiModel?"ui":item.owner.viewPart?"view-part":"world",
      item.owner.oldRootId,int(item.owner.directAsset),item.owner.prefabDependencies.size());
    batch.owners.push_back(std::move(item));
  }
  // Publication precedes owner refresh. A cache-stage failure must survive a
  // subsequent unchanged disk snapshot: that F10 still has work to retry.
  for(auto& old:previous)if(old.failed){
    auto& batch=AddPath(old.path,old.hash);
    const bool empty=batch.owners.empty()&&!batch.rawCaptured;
    if(empty){batch=std::move(old);batch.failed=false;batch.started=0;batch.lastError.clear();}
    else{
      for(auto& item:old.owners)if(std::none_of(batch.owners.begin(),batch.owners.end(),[&](const auto& next){
          return next.owner.component.Get()==item.owner.component.Get();}))batch.owners.push_back(std::move(item));
      batch.rawAssets.insert(batch.rawAssets.end(),old.rawAssets.begin(),old.rawAssets.end());
    }
    // Cached sources may have appeared while the transaction was idle.
    // Revisit the pool/raw observations; retain proof of an already-unloaded
    // instantiate proxy so an absent old proxy is not required a second time.
    batch.poolDiscarded=false;batch.idlePoolChecked=false;batch.cacheInvalidated=false;batch.rawCaptured=false;
    batch.prefabInvalidationAttempted=false;batch.prefabRetryAt=0;batch.prefabBlockedSince=0;batch.prefabRetryDeferred=false;batch.prefabDeferredRetries=0;
    for(auto& item:batch.owners)if(item.phase==OwnerPhase::Released){
      auto root=FullResourceReload::CurrentRoot(item.owner);
      if(RuntimeShapes::Alive(root)){
        item.owner.root=Ref::Make(root,false);item.owner.oldRootId=FullResourceReload::Id(root);
        if(item.owner.directAsset)item.owner.rawAsset=FullResourceReload::PartRawAsset(item.owner.component.Get());
        item.phase=OwnerPhase::Queued;batch.poolDiscarded=false;batch.prefabInvalidated=false;
        batch.cacheInvalidated=false;batch.rawCaptured=false;batch.prefabInvalidationAttempted=false;
        batch.prefabRetryAt=0;batch.prefabBlockedSince=0;batch.prefabRetryDeferred=false;batch.prefabDeferredRetries=0;
      }
    }
    Log("[DEMAND-F10-PATH-RETRY] path=%s previousCacheFailure=1 diskDeltaRequired=0",batch.path.c_str());
  }
  for(const auto& row:FullResourceReload::liveHelperModels){
    auto helperRoot=row.second.root.Get();if(!RuntimeShapes::Alive(helperRoot)||!Affected(helperRoot,selection))continue;
    bool covered=false;for(const auto& batch:reloads)for(const auto& item:batch.owners){auto root=item.owner.root.Get();
      covered=covered||(RuntimeShapes::Alive(root)&&FullResourceReload::RootContains(root,helperRoot));}
    if(!covered){++uncoveredHelpers;Log("[DEMAND-F10-HELPER-GAP] rootId=%d reason=affected-helper-has-no-reloadable-model-owner otherOwnersContinue=1",FullResourceReload::Id(helperRoot));}
  }
  RuntimeStage::ReleaseSpawnedForReload(candidate,[&](const auto& spawn){
    const auto hash=stageHash(spawn);
    return std::any_of(reloads.begin(),reloads.end(),[&](const auto& batch){
      return (hash&&hash==batch.hash)||(!spawn.logicalPath.empty()&&
        FullResourceReload::SameAssetPath(spawn.logicalPath,batch.path));
    });
  });
}

void Commit(std::shared_ptr<Prepared> candidate) {
  const auto begin=std::chrono::steady_clock::now();
  Require(DemandLoadingProbe::InstalledGenerationFilesUnchanged(*candidate->generation),
    "Format 3 Mod files changed before F10 publication");
  auto installed=DemandLoadingProbe::CurrentInstalledGeneration();
  const bool reuseResources=installed&&!candidate->generation->delta.changed&&
    installed->snapshot==candidate->generation->snapshot&&
    installed->legacyLuaPanels==candidate->generation->legacyLuaPanels&&
    installed->appearanceChoices==candidate->generation->appearanceChoices;
  const auto& resources=reuseResources?installed:candidate->generation;
  RuntimeControls::State controls=RuntimeControls::PrepareInstalled(candidate->generation->packages,candidate->generation->standalone,candidate->config);
  RuntimeControls::MergeLive(controls);
  std::map<std::string,HiddenControls> capture;
  if(candidate->modsHidden&&!modsHidden&&RuntimeControls::controlGraph)
    for(const auto& package:*RuntimeControls::controlGraph){
      HiddenControls saved;
      saved.root=package.root;
      saved.values=RuntimeControls::variables.at(package.id);
      saved.stageMode=RuntimeControls::StageMode(package.id);
      saved.cameraEnabled=RuntimeControls::CameraEnabled(package.id);
      if(auto fIt=RuntimeControls::followMainActor.find(package.id);fIt!=RuntimeControls::followMainActor.end())
        saved.followMainActor=fIt->second;
      else
        saved.followMainActor=(saved.stageMode==0);
      saved.audioEnabled=RuntimeControls::AudioEnabled(package.id);
      saved.audioVolume=RuntimeControls::AudioVolume(package.id);
      if(auto it=RuntimeControls::timelineSelection.find(package.id);it!=RuntimeControls::timelineSelection.end())
        saved.timelineSelection=it->second;
      for(const auto& [k,v]:RuntimeControls::stageSlotSelection)if(k.first==package.id)saved.stageSlotSelection[k.second]=v;
      for(const auto& [k,v]:RuntimeControls::stageDraftSlotSelection)if(k.first==package.id)saved.stageDraftSlotSelection[k.second]=v;
      for(const auto& [k,v]:RuntimeControls::stageExtraGroups)if(k.first==package.id)saved.stageExtraGroups[k.second]=v;
      for(const auto& [k,v]:RuntimeControls::stageGroupTimeline)if(k.first==package.id)saved.stageGroupTimeline[k.second]=v;
      for(const auto& [k,v]:RuntimeControls::stageGroupAudioEnabled)if(k.first==package.id)saved.stageGroupAudioEnabled[k.second]=v;
      for(const auto& [k,v]:RuntimeControls::stageGroupAudioVolume)if(k.first==package.id)saved.stageGroupAudioVolume[k.second]=v;
      for(const auto& [k,v]:RuntimeControls::stageGroupActivation)if(k.first==package.id)saved.stageGroupActivation[k.second]=v;
      for(const auto& [k,v]:RuntimeControls::stageGroupTransforms)if(k.first==package.id)saved.stageGroupTransforms[k.second]=v;
      for(const auto& [k,v]:RuntimeControls::stageExtraSlotProfiles)if(k.first==package.id)saved.stageExtraSlotProfiles[k.second]=v;
      capture.emplace(package.id,std::move(saved));
    }
  if(!candidate->modsHidden&&modsHidden){
    for(const auto& package:*controls.graph){
      const auto saved=hiddenControls.find(package.id);
      if(saved==hiddenControls.end()||saved->second.root!=package.root)continue;
      for(const auto& value:saved->second.values){
        if(!package.defaults.count(value.first))continue;
        if(package.program){const auto parameter=package.program->parameters.find(value.first);
          if(parameter!=package.program->parameters.end()&&parameter->second.computed)continue;}
        try{EiemEntryPreferences::Validate(package,{{value.first,value.second}});controls.variables.at(package.id).at(value.first)=value.second;}
        catch(const std::exception&){}
      }
      controls.stageMode[package.id]=saved->second.stageMode==1?1:0;
      controls.cameraEnabled[package.id]=saved->second.cameraEnabled;
      controls.followMainActor[package.id]=saved->second.followMainActor;
      controls.audioEnabled[package.id]=saved->second.audioEnabled;
      controls.audioVolume[package.id]=std::clamp(saved->second.audioVolume,0.0,2.0);
      if(package.program){
        if(!saved->second.timelineSelection.empty()&&package.program->timelines.count(saved->second.timelineSelection))
          controls.timelineSelection[package.id]=saved->second.timelineSelection;
        for(const auto& [stageId,groups]:saved->second.stageExtraGroups)
          if(package.program->stages.count(stageId)&&!groups.empty())
            controls.stageExtraGroups[{package.id,stageId}]=groups;
        for(const auto& [vStageKey,tlId]:saved->second.stageGroupTimeline){
          const auto hp=vStageKey.find('#');
          const auto baseStage=hp==std::string::npos?vStageKey:vStageKey.substr(0,hp);
          if(package.program->stages.count(baseStage)&&(tlId.empty()||package.program->timelines.count(tlId)))
            controls.stageGroupTimeline[{package.id,vStageKey}]=tlId;
        }
        for(const auto& [vStageKey,on]:saved->second.stageGroupAudioEnabled){
          const auto hp=vStageKey.find('#');
          const auto baseStage=hp==std::string::npos?vStageKey:vStageKey.substr(0,hp);
          if(package.program->stages.count(baseStage))
            controls.stageGroupAudioEnabled[{package.id,vStageKey}]=on;
        }
        for(const auto& [vStageKey,vol]:saved->second.stageGroupAudioVolume){
          const auto hp=vStageKey.find('#');
          const auto baseStage=hp==std::string::npos?vStageKey:vStageKey.substr(0,hp);
          if(package.program->stages.count(baseStage))
            controls.stageGroupAudioVolume[{package.id,vStageKey}]=std::clamp(vol,0.0,2.0);
        }
        for(const auto& [vStageKey,act]:saved->second.stageGroupActivation){
          const auto hp=vStageKey.find('#');
          const auto baseStage=hp==std::string::npos?vStageKey:vStageKey.substr(0,hp);
          if(package.program->stages.count(baseStage))
            controls.stageGroupActivation[{package.id,vStageKey}]=act;
        }
        for(const auto& [vStageKey,tf]:saved->second.stageGroupTransforms){
          const auto hp=vStageKey.find('#');
          const auto baseStage=hp==std::string::npos?vStageKey:vStageKey.substr(0,hp);
          if(package.program->stages.count(baseStage))
            controls.stageGroupTransforms[{package.id,vStageKey}]=tf;
        }
        for(const auto& [vSlotId,src]:saved->second.stageSlotSelection){
          const auto hp=vSlotId.find('#');
          const auto baseSlot=hp==std::string::npos?vSlotId:vSlotId.substr(0,hp);
          auto sIt=package.program->actorSlots.find(baseSlot);
          if(sIt==package.program->actorSlots.end())continue;
          std::string normalized;
          if(RuntimeControls::IsValidStageSlotSource(sIt->second,src,normalized))
            controls.stageSlotSelection[{package.id,vSlotId}]=std::move(normalized);
        }
        for(const auto& [draftKey,src]:saved->second.stageDraftSlotSelection){
          const auto sep=draftKey.find('|');
          if(sep==std::string::npos)continue;
          const auto stId=draftKey.substr(0,sep);
          const auto slId=draftKey.substr(sep+1);
          auto sIt=package.program->actorSlots.find(slId);
          if(!package.program->stages.count(stId)||sIt==package.program->actorSlots.end())continue;
          std::string normalized;
          if(RuntimeControls::IsValidStageSlotSource(sIt->second,src,normalized))
            controls.stageDraftSlotSelection[{package.id,draftKey}]=std::move(normalized);
        }
        for(const auto& [vSlotId,prof]:saved->second.stageExtraSlotProfiles)
          controls.stageExtraSlotProfiles[{package.id,vSlotId}]=prof;
      }
    }
    RuntimeControls::PreparePanel(controls);
  }
  const auto preparedSettings=EiemEntrySettings::Prepare(candidate->config);
  const auto appearance=std::make_shared<const EiemCharacterMods::Choices>(resources->appearance);
  const auto selectionBegin=std::chrono::steady_clock::now();
  AddAffectedOwners(*candidate->generation);
  std::vector<uint64_t> prefabPaths;
  if(candidate->generation->delta.changed)for(const auto& batch:reloads)prefabPaths.push_back(batch.hash);
  const auto selectionEnd=std::chrono::steady_clock::now();
  auto graph=candidate->generation->packages;RuntimeControls::Swap(controls);
  std::atomic_store(&published,graph);settings.PublishPrepared(preparedSettings);
  RuntimeAttachments::CommitResourceGeneration(resources);
  DemandLoadingProbe::RefreshPrefabCachePaths(resources->serial,prefabPaths);
  settlingAppearance=candidate->saveAppearance;
  RuntimeControls::panel.PublishAppearance(appearance);
  RuntimeBones::RefreshControls(candidate->generation->delta.controlOnlyPackages);
  auto next=generation.load()+1;
  RuntimeShapes::packageGeneration=next;RuntimeShapes::checkedGeneration=next;generation.store(next);
  staggerVisibilityRelease=candidate->modsHidden!=modsHidden;
  if(staggerVisibilityRelease){
    hiddenControls.swap(capture);
    {std::lock_guard<std::mutex> lock(mutex);modsHidden=candidate->modsHidden;}
    RuntimeControls::panel.modsHidden=candidate->modsHidden;
    Log("[ENTRY-MOD-VISIBILITY] hidden=%d generation=%llu selectionMs=%.3f commitMs=%.3f staggeredRelease=1",
      int(modsHidden),(unsigned long long)resources->serial,
      std::chrono::duration<double,std::milli>(selectionEnd-selectionBegin).count(),
      std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());
  }
  committedGeneration=resources->serial;active=true;
  size_t ownerCount=0;for(const auto& batch:reloads)ownerCount+=batch.owners.size();
  Log("[DEMAND-F10-COMMIT] generation=%llu mods=%zu targets=%zu changed=%d paths=%zu owners=%zu pendingUIPaths=%zu uncoveredHelpers=%zu payloadsPreloaded=0 ownerReload=game-lifecycle generationProxyNamespace=1 nativeGenerationIdentity=1 nativeGameBundlesRetained=1 oldBundleLeaseBarrier=0 resourceGenerationReused=%d",
    (unsigned long long)committedGeneration,candidate->generation->packages->size(),
    candidate->generation->targets.size(),int(candidate->generation->delta.changed),reloads.size(),ownerCount,pendingUIRequests.size(),uncoveredHelpers,int(reuseResources));
}

void CompleteModel(OwnerReload& item,void* root) {
  auto& owner=item.owner;
  Require(RuntimeShapes::Alive(root)&&FullResourceReload::Id(root)!=owner.oldRootId,
    "Format 3 F10 model owner did not produce a new game-owned root");
  if(!owner.viewPart) {
    FullResourceReload::ReloadConsumers(owner,root);
    FullResourceReload::Follow(owner);
  }
  RuntimeShapes::RegisterModel(root);
  Log("[DEMAND-F10-OWNER-READY] path=%s oldRootId=%d newRootId=%d gameLifecycle=1 resourcePayloadsLoadedOnDemand=1",
    owner.path.c_str(),owner.oldRootId,FullResourceReload::Id(root));
  item.phase=OwnerPhase::Done;
}

void AppendOwner(Owner owner,OwnerPhase phase) {
  auto& batch=AddPath(owner.path,OwnerPathHash(owner));
  auto component=owner.component.Get();
  auto duplicate=std::find_if(batch.owners.begin(),batch.owners.end(),[&](const auto& row){
    return row.owner.component.Get()==component&&row.owner.uiModel==owner.uiModel&&
      (!owner.uiModel||row.owner.oldRootId==owner.oldRootId);
  });
  if(duplicate!=batch.owners.end())return;
  batch.owners.push_back({std::move(owner),phase});
  batch.started=0;batch.poolDiscarded=false;batch.idlePoolChecked=false;batch.cacheInvalidated=false;
  batch.prefabInvalidated=false;batch.prefabInvalidationAttempted=false;batch.rawCaptured=false;
  batch.prefabRetryAt=0;batch.prefabBlockedSince=0;batch.prefabRetryDeferred=false;batch.prefabDeferredRetries=0;
  batch.failed=false;
}

void StartLoads(PathReload& batch) {
  for(auto& item:batch.owners)if(item.phase==OwnerPhase::Released){
    auto& owner=item.owner;item.started=GetTickCount64();item.timeoutLogged=false;
    try{
      bool waitingForChild=false;
      for(const auto& dependency:owner.prefabDependencies)for(const auto& dependencyBatch:reloads)
        if(&dependencyBatch!=&batch&&FullResourceReload::SameAssetPath(dependencyBatch.path,dependency.path)){
          if(dependencyBatch.failed){batch.failed=true;
            Log("[DEMAND-F10-PARENT-DEFERRED] path=%s dependencyPath=%s retryRetainsReleasedOwner=1",
              owner.path.c_str(),dependencyBatch.path.c_str());}
          waitingForChild=waitingForChild||!dependencyBatch.cacheInvalidated;
        }
      for(const auto& childBatch:reloads)for(const auto& child:childBatch.owners)
        if(child.rebuildParent.Get()==owner.component.Get()){
          if(childBatch.failed){
            batch.failed=true;
            Log("[DEMAND-F10-PARENT-DEFERRED] path=%s weaponPath=%s retryRetainsReleasedOwner=1",
              owner.path.c_str(),childBatch.path.c_str());
          }
          waitingForChild=waitingForChild||!childBatch.cacheInvalidated;
        }
      if(waitingForChild)continue;
      if(owner.uiModel){
        if(!FullResourceReload::BindUIPage(owner.uiPage)){item.phase=OwnerPhase::Ended;continue;}
        owner.uiRequest=FullResourceReload::LoadUIModel(owner.component.Get(),owner.path,owner.uiParent.Get(),nullptr,{});
        item.phase=OwnerPhase::WaitingUI;
      }else{
        item.phase=OwnerPhase::WaitingModel;FullResourceReload::LoadOwner(owner);
        auto root=FullResourceReload::CurrentRoot(owner);
        if(owner.viewPart||(RuntimeShapes::Alive(root)&&FullResourceReload::Id(root)!=owner.oldRootId))
          CompleteModel(item,root);
      }
      Log("[DEMAND-F10-OWNER-REQUEST] path=%s oldRootId=%d gameLifecycle=1 asynchronous=%d",
        owner.path.c_str(),owner.oldRootId,int(item.phase==OwnerPhase::WaitingModel||item.phase==OwnerPhase::WaitingUI));
    }catch(const std::exception& error){
      item.phase=OwnerPhase::Failed;
      Log("[DEMAND-F10-OWNER-FAIL] path=%s reason=%s generationPublished=1 siblingOwnersContinue=1",
        owner.path.c_str(),error.what());
    }
  }
}

bool DependsOn(const PathReload& ownerPath,const PathReload& dependencyPath){
  for(const auto& item:ownerPath.owners){
    for(const auto& dependency:item.owner.prefabDependencies)
      if(FullResourceReload::SameAssetPath(dependency.path,dependencyPath.path))return true;
    for(const auto& dependency:dependencyPath.owners)
      if(dependency.rebuildParent.Get()==item.owner.component.Get()&&dependency.rebuildParent.Get())return true;
  }
  return false;
}

std::vector<PathReload*> RelatedPaths(PathReload& batch){
  std::vector<PathReload*> related{&batch};
  for(size_t i=0;i<related.size();++i)for(auto& other:reloads){
    if(std::find(related.begin(),related.end(),&other)==related.end()&&
        (DependsOn(*related[i],other)||DependsOn(other,*related[i])))related.push_back(&other);
  }
  return related;
}

PathReload* RetainedPrefabPath(PathReload& batch,bool discardIdle){
  // A retained weapon proxy can block its parent and a display page. Check
  // those paths together before retiring any live model in the group.
  for(auto* path:RelatedPaths(batch)){
    if(path->cacheInvalidated)continue;
    std::set<void*> roots;
    for(const auto& item:path->owners){
      if(item.phase!=OwnerPhase::Queued&&item.phase!=OwnerPhase::AwaitExisting)continue;
      auto root=FullResourceReload::CurrentRoot(item.owner);
      if(RuntimeShapes::Alive(root))roots.insert(root);
    }
    if(!FullResourceReload::HasUnownedPrefabProxy(path->hash,roots))continue;
    if(discardIdle&&!path->idlePoolChecked&&FullResourceReload::api.discardHasUnloadImmediately&&
       (path->owners.empty()||std::any_of(path->owners.begin(),path->owners.end(),[](const auto& item){return !item.owner.uiModel;}))){
      // This native call discards only idle entries for the path. Passing
      // false preserves native resources still held by active consumers.
      auto manager=Ref::Make(FullResourceReload::ModelManager(),false);
      if(manager.Get())FullResourceReload::DiscardPool(manager.Get(),path->hash);
      path->idlePoolChecked=true;
      if(!FullResourceReload::HasUnownedPrefabProxy(path->hash,roots))continue;
    }
    return path;
  }
  return nullptr;
}

void CheckPrefabHolders(PathReload& batch,ULONGLONG now){
  if(auto* path=RetainedPrefabPath(batch,true)){
    if(!batch.prefabBlockedSince)batch.prefabBlockedSince=now;
    batch.waitingForPrefabHolder=true;batch.prefabRetryAt=now+kPrefabProxyRetryIntervalMs;
    throw FullResourceReload::PrefabProxyRetainedError("game still owns a prefab outside the reload: "+path->path);
  }
  if(batch.waitingForPrefabHolder){batch.waitingForPrefabHolder=false;batch.prefabBlockedSince=0;}
}

void ReleasePath(PathReload& batch) {
  if(!batch.started)batch.started=GetTickCount64();
  if(!batch.rawCaptured){
    auto remember=[&](void* proxy){if(proxy&&std::none_of(batch.rawAssets.begin(),batch.rawAssets.end(),
        [&](const auto& ref){return ref.Get()==proxy;}))batch.rawAssets.push_back(Ref::Make(proxy,false));};
    for(const auto& item:batch.owners)remember(item.owner.rawAsset.Get());
    for(const auto& holderBatch:reloads)for(const auto& holder:holderBatch.owners)
      for(const auto& dependency:holder.owner.prefabDependencies)
        if(FullResourceReload::SameAssetPath(dependency.path,batch.path))remember(dependency.rawAsset.Get());
    auto found=FullResourceReload::rawPrefabsByPath.find(FullResourceReload::NormalizeAssetPath(batch.path));
    if(found!=FullResourceReload::rawPrefabsByPath.end())for(const auto& raw:found->second)remember(raw.proxy.Get());
    batch.rawCaptured=true;
  }
  for(auto& item:batch.owners){
    auto& owner=item.owner;
    if(item.rebuildParent.Get()&&(item.phase==OwnerPhase::Queued||item.phase==OwnerPhase::AwaitExisting)){
      // UnloadWeapons/ReloadWeapon owns this part's lifecycle. Never resurrect
      // the old part after the parent has removed it from the component.
      if(!RuntimeShapes::Alive(FullResourceReload::CurrentRoot(owner))){
        item.phase=OwnerPhase::Ended;
        Log("[DEMAND-F10-OWNER-COVERED] path=%s parentRecreatesWeapon=1 oldPartReloaded=0",owner.path.c_str());
      }
      continue;
    }
    if(item.phase==OwnerPhase::AwaitExisting){
      auto root=FullResourceReload::CurrentRoot(owner);
      if(!RuntimeShapes::Alive(root)){
        item.phase=OwnerPhase::Ended;
        Log("[DEMAND-F10-OWNER-ABSENT] path=%s reason=old-owner-ended futureRequestUsesCurrentGeneration=1",owner.path.c_str());
        continue;
      }
      owner.root=Ref::Make(root,false);owner.oldRootId=FullResourceReload::Id(root);
      if(!owner.viewPart)FullResourceReload::CaptureConsumers(owner);
      item.phase=OwnerPhase::Queued;
    }
    if(item.phase!=OwnerPhase::Queued)continue;
    auto root=FullResourceReload::CurrentRoot(owner);
    if(owner.uiModel){
      if(!RuntimeShapes::Alive(root)||!FullResourceReload::UIOwns(owner.component.Get(),root)||
          !FullResourceReload::BindUIPage(owner.uiPage,nullptr,true)){
        item.phase=OwnerPhase::Ended;
        Log("[DEMAND-F10-OWNER-ABSENT] path=%s reason=ui-page-ended futureRequestUsesCurrentGeneration=1",owner.path.c_str());
        continue;
      }
      RetireOwnerBindings(owner);
      void* args[]={root};
      item.releasedAt=GetTickCount64();
      FullResourceReload::Call(FullResourceReload::api.uiUnload,owner.component.Get(),args);
      owner.uiLoadedRoot={};
      item.phase=OwnerPhase::Released;
      continue;
    }
    if(!RuntimeShapes::Alive(root)){item.phase=OwnerPhase::AwaitExisting;continue;}
    if(FullResourceReload::Id(root)!=owner.oldRootId){
      owner.root=Ref::Make(root,false);owner.oldRootId=FullResourceReload::Id(root);
      if(!owner.viewPart)FullResourceReload::CaptureConsumers(owner);
    }
    RetireOwnerBindings(owner);
    if(!owner.viewPart)FullResourceReload::ReleaseConsumers(owner);
    FullResourceReload::RemoveOwner(owner);
    item.phase=OwnerPhase::Released;
  }
  if(std::any_of(batch.owners.begin(),batch.owners.end(),[](const auto& item){
       return item.phase==OwnerPhase::Queued||item.phase==OwnerPhase::AwaitExisting;
     }))return;
  if(!batch.poolDiscarded){
    auto world=std::find_if(batch.owners.begin(),batch.owners.end(),[](const auto& item){return !item.owner.uiModel;});
    if(world!=batch.owners.end()||batch.owners.empty()){
      Require(batch.hash,"affected prefab path hash unavailable: "+batch.path);
      auto manager=Ref::Make(FullResourceReload::ModelManager(),false);Require(manager.Get(),"game ModelManager unavailable during Format 3 F10");
      FullResourceReload::DiscardPool(manager.Get(),batch.hash);
    }
    batch.poolDiscarded=true;
  }
  if(!batch.cacheInvalidated){
    Require(batch.hash,"affected prefab path hash unavailable: "+batch.path);
    const auto now=GetTickCount64();if(batch.prefabRetryAt&&now<batch.prefabRetryAt)return;
    batch.prefabRetryAt=0;
    if(!batch.prefabInvalidated||FullResourceReload::prefabProxiesByPath.count(batch.hash)){
      const bool pooled=!batch.prefabInvalidated&&std::any_of(batch.owners.begin(),batch.owners.end(),[](const auto& item){
        return !item.owner.directAsset&&item.phase!=OwnerPhase::Ended;
      });
      const bool logAttempt=!batch.prefabInvalidationAttempted;batch.prefabInvalidationAttempted=true;
      try{
        FullResourceReload::InvalidatePrefabProxyCache(batch.hash,batch.path,pooled,logAttempt);
        batch.prefabInvalidated=true;
      }catch(const FullResourceReload::PrefabProxyRetainedError&){
        if(!batch.prefabBlockedSince)batch.prefabBlockedSince=now;
        batch.prefabRetryAt=now+kPrefabProxyRetryIntervalMs;throw;
      }catch(...){batch.prefabRetryAt=now+kPrefabProxyRetryIntervalMs;throw;}
    }
    for(const auto& raw:batch.rawAssets)if(auto proxy=raw.Get()){
      Require(FullResourceReload::api.rawAssetUnloaded&&FullResourceReload::api.rawAssetRefCount,
        "game raw AssetProxy lifecycle API unavailable");
      auto unloaded=il2cpp_object_get_virtual_method(proxy,FullResourceReload::api.rawAssetUnloaded);
      Require(unloaded,"game raw AssetProxy unload-state implementation unavailable");
      if(!RuntimeShapes::Scalar<unsigned char>(unloaded,proxy)){
        auto refCount=il2cpp_object_get_virtual_method(proxy,FullResourceReload::api.rawAssetRefCount);
        Require(refCount,"game raw AssetProxy refcount implementation unavailable");
        auto refs=RuntimeShapes::Scalar<int>(refCount,proxy);
        throw std::runtime_error("game raw prefab cache has not unloaded: "+batch.path+" handles="+std::to_string(refs));
      }
    }
    // Shared inputs isolate their SerializedFiles, PPtrs, streams and Bundle
    // names before publication. Native source leases may legitimately remain
    // with another world/UI owner; they are no longer a cache handoff gate.
    Log("[DEMAND-F10-ASSET-HANDOFF] path=%s nativeGameBundlesRetained=1 nativeGenerationIdentity=1",
      batch.path.c_str());
    batch.prefabBlockedSince=0;batch.prefabDeferredRetries=0;
    Log("[DEMAND-F10-ASSET-CACHE] path=%s rawProxies=%zu gameHandlesReleased=1 cacheUnloaded=1",
      batch.path.c_str(),batch.rawAssets.size());
    batch.cacheInvalidated=true;
  }
}

void Start(PathReload& batch) {
  if(batch.failed)return;
  EiemDemandGenerationRoutes::StartAfterCacheInvalidation(batch,[&](PathReload& ready){StartLoads(ready);});
}

void ReleaseScheduledPath(PathReload& batch,ULONGLONG now){
  if(batch.failed||batch.cacheInvalidated||(batch.prefabRetryAt&&now<batch.prefabRetryAt))return;
  try{
    CheckPrefabHolders(batch,now);
    ReleasePath(batch);
  }catch(const std::exception& error){
    if(batch.lastError!=error.what()){
      batch.lastError=error.what();
      Log("[DEMAND-F10-PATH-WAIT] path=%s phase=%s reason=%s otherPathsContinue=1",batch.path.c_str(),
        batch.waitingForPrefabHolder?"holder-before-release":"owner-release",error.what());
    }
  }
}

void PollUIPaths() {
  if(pendingUIRequests.empty())return;
  const auto now=GetTickCount64();
  auto installed=DemandLoadingProbe::CurrentInstalledGeneration();
  std::optional<SelectionContext> selection;
  for(auto it=pendingUIRequests.begin();it!=pendingUIRequests.end();) {
    const auto& [request,pendingUI]=*it;
    if(now-pendingUI.started>=kUIRequestWaitMs){
      Log("[DEMAND-F10-UI-REQUEST-GAP] path=%s request=%d reason=wait-timeout gameRequestPreserved=1",pendingUI.path.c_str(),request.second);
      it=pendingUIRequests.erase(it);continue;
    }
    auto found=std::find_if(FullResourceReload::liveUIModels.begin(),FullResourceReload::liveUIModels.end(),
      [&](const auto& row){return row.second.request==request.second&&row.second.loader.Get()==request.first&&
        FullResourceReload::SameAssetPath(row.second.path,pendingUI.path);});
    if(found==FullResourceReload::liveUIModels.end()){
      if(FullResourceReload::pendingUIModels.count(request)){++it;continue;}
      Log("[DEMAND-F10-UI-REQUEST-GONE] path=%s request=%d reason=request-ended futureRequestUsesCurrentGeneration=1",pendingUI.path.c_str(),request.second);
      it=pendingUIRequests.erase(it);continue;
    }
    try{
      if(installed){
        if(!selection)selection.emplace(*installed);
        if(Affected(found->first,*selection,pendingUI.path))
          AppendOwner(MakeUIOwner(found->first,found->second),OwnerPhase::Queued);
      }
    }catch(const std::exception& error){
      Log("[DEMAND-F10-UI-OWNER-GAP] path=%s request=%d reason=%s gameModelRetained=1",pendingUI.path.c_str(),request.second,error.what());
    }
    it=pendingUIRequests.erase(it);
  }
}

void PollOwner(OwnerReload& item) {
  auto& owner=item.owner;
  try{
    if(item.phase==OwnerPhase::WaitingModel){
      auto root=FullResourceReload::CurrentRoot(owner);
      if(RuntimeShapes::Alive(root)&&FullResourceReload::Id(root)!=owner.oldRootId)CompleteModel(item,root);
    }else if(item.phase==OwnerPhase::WaitingUI){
      auto request=owner.uiRequest;
      Require(bool(request),"Format 3 F10 UI request was not retained");
      if(request->cancelled){
        FullResourceReload::CancelUIModel(request);
        item.phase=OwnerPhase::Ended;
        return;
      }
      Require(request->completed||GetTickCount64()-item.started<=kUIRequestWaitMs,"game UI reload completion timed out");
      if(!request->completed)return;
      if(!FullResourceReload::BindUIPage(owner.uiPage)){
        FullResourceReload::CancelUIModel(request);
        item.phase=OwnerPhase::Ended;
        return;
      }
      Require(request->error.empty(),request->error);FullResourceReload::FinishUIModel(owner);
      item.phase=OwnerPhase::Done;
      const auto now=GetTickCount64();
      Log("[DEMAND-F10-OWNER-READY] path=%s ui=1 gameLifecycle=1 resourcePayloadsLoadedOnDemand=1 requestToBindMs=%llu releaseToBindMs=%llu",
        owner.path.c_str(),(unsigned long long)(now-item.started),(unsigned long long)(item.releasedAt?now-item.releasedAt:0));
    }
    if((item.phase==OwnerPhase::WaitingModel||item.phase==OwnerPhase::WaitingUI)&&item.started&&
       GetTickCount64()-item.started>30000&&!item.timeoutLogged){
      item.timeoutLogged=true;Log("[DEMAND-F10-OWNER-WAIT] path=%s elapsedMs=%llu gameRequestStillOwnsCompletion=1",
        owner.path.c_str(),(unsigned long long)(GetTickCount64()-item.started));
    }
  }catch(const std::exception& error){
    item.phase=OwnerPhase::Failed;
    if(owner.uiRequest)try{FullResourceReload::CancelUIModel(owner.uiRequest);}
    catch(const std::exception& cleanup){Log("[DEMAND-F10-UI-CANCEL-GAP] path=%s reason=%s",owner.path.c_str(),cleanup.what());}
    Log("[DEMAND-F10-OWNER-FAIL] path=%s reason=%s generationPublished=1 siblingOwnersContinue=1",
      owner.path.c_str(),error.what());
  }
}

void ResumeDeferredPrefabRetries() {
  if(!hasDeferredRetries||reloads.empty())return;
  const auto now=GetTickCount64();
  bool anyRemaining=false;
  for(auto& batch:reloads){
    if(!batch.failed||!batch.prefabRetryDeferred||!batch.prefabRetryAt)continue;
    bool ready=now>=batch.prefabRetryAt;
    if(!ready&&now>=batch.prefabHolderPollAt){
      batch.prefabHolderPollAt=now+kPrefabHolderPollMs;
      // Check native readiness without discarding pools or unloading assets.
      // The regular retry remains available if the native query fails.
      try{
        ready=batch.waitingForPrefabHolder?!RetainedPrefabPath(batch,false):
          !FullResourceReload::HasUnownedPrefabProxy(batch.hash,{});
      }catch(const std::exception&){}
    }
    if(!ready){anyRemaining=true;continue;}
    batch.failed=false;batch.started=now;batch.prefabBlockedSince=0;batch.prefabRetryAt=0;
    batch.prefabRetryDeferred=false;batch.lastError.clear();active=true;
    Log("[DEMAND-F10-PATH-AUTO-RETRY] path=%s previousReason=prefab-proxy-retained latestGeneration=%llu",
      batch.path.c_str(),(unsigned long long)committedGeneration);
  }
  hasDeferredRetries=anyRemaining;
}

void Frame() {
  std::shared_ptr<Prepared> candidate;
  // Leave a pending appearance/reload request queued until native story setup
  // and cleanup finish. A transaction that has released an owner must settle.
  const bool story=RuntimeControls::storyOwnsAnimation;
  if(!active&&!story&&hasPendingCandidate.load(std::memory_order_acquire)){std::lock_guard<std::mutex> lock(mutex);candidate.swap(pending);
    hasPendingCandidate.store(false,std::memory_order_release);
    if(candidate)committing=Committing{candidate->generation,candidate->modsHidden};}
  if(candidate){
    try{
      auto installed=DemandLoadingProbe::CurrentInstalledGeneration();
      if(candidate->generation->comparedWith!=(installed?installed->serial:0)){
        auto resolved=std::make_shared<DemandLoadingProbe::InstalledGeneration>(*candidate->generation);
        DemandLoadingProbe::RefreshGenerationDelta(*resolved,installed.get());
        candidate->generation=std::move(resolved);
      }
      Commit(candidate);
    }catch(const std::exception& error){
      if(candidate->saveAppearance)RuntimeControls::panel.appearanceStatus=EiemControlPanel::AppearanceStatus::Failed;
      Log("[DEMAND-F10-REJECT] phase=commit reason=%s previousGenerationRetained=1",error.what());
    }
    std::lock_guard<std::mutex> lock(mutex);committing.reset();
  }
  if(!RuntimeShapes::Main())return;
  if(!story)ResumeDeferredPrefabRetries();
  if(!active)return;
  PollUIPaths();
  const auto now=GetTickCount64();
  if(!story&&!staggerVisibilityRelease)for(auto& batch:reloads)
    if(batch.owners.empty())ReleaseScheduledPath(batch,now);
  std::vector<PathReload*> turn;
  for(size_t i=0;i<reloads.size();++i){
    if(cursor>=reloads.size())cursor=0;
    auto& batch=reloads[cursor++];
    if(batch.prefabRetryAt&&now<batch.prefabRetryAt)continue;
    auto related=RelatedPaths(batch);
    // Let an already started dependency group finish, while keeping unrelated
    // actors and idle Prefabs out of the reload until the story hands back.
    if(story&&std::none_of(related.begin(),related.end(),[](const auto* path){return path->rawCaptured;}))continue;
    turn=std::move(related);
    for(auto* path:turn)ReleaseScheduledPath(*path,now);
    break;
  }
  size_t ownerCount=0,settled=0,failed=0,failedPaths=0,settledPaths=0;
  for(auto& batch:reloads)if((!story||batch.rawCaptured)&&!batch.failed&&!batch.cacheInvalidated&&batch.prefabBlockedSince&&
      now-batch.prefabBlockedSince>=kPrefabProxyWaitTimeoutMs){
    const auto exponent=std::min(batch.prefabDeferredRetries,5u);
    const auto retryDelay=std::min<ULONGLONG>(30000,kPrefabProxyDeferredRetryMs<<exponent);
    ++batch.prefabDeferredRetries;
    batch.failed=true;batch.prefabRetryDeferred=true;batch.prefabRetryAt=now+retryDelay;batch.prefabHolderPollAt=now;
    hasDeferredRetries=true;
    Log("[DEMAND-F10-PATH-DEFERRED] path=%s elapsedMs=%llu phase=prefab-proxy-release retry=automatic retryDelayMs=%llu otherPathsContinue=1",
      batch.path.c_str(),(unsigned long long)(now-batch.prefabBlockedSince),(unsigned long long)retryDelay);
  }
  for(auto& batch:reloads)if(!batch.failed&&batch.started&&GetTickCount64()-batch.started>30000&&
      !batch.cacheInvalidated){
    batch.failed=true;
    const bool ownersReleased=std::all_of(batch.owners.begin(),batch.owners.end(),[](const auto& item){
      return item.phase==OwnerPhase::Released||item.phase==OwnerPhase::WaitingModel||item.phase==OwnerPhase::WaitingUI||
        item.phase==OwnerPhase::Done||item.phase==OwnerPhase::Ended||item.phase==OwnerPhase::Failed;
    });
    Log("[DEMAND-F10-PATH-FAIL] path=%s elapsedMs=%llu phase=owner-release oldOwnersReleased=%d cacheInvalidated=%d otherPathsContinue=1",
      batch.path.c_str(),(unsigned long long)(GetTickCount64()-batch.started),
      int(ownersReleased),int(batch.cacheInvalidated));
  }
  for(const auto& batch:reloads){
    bool pathSettled=batch.failed||batch.cacheInvalidated;
    for(const auto& item:batch.owners){
      ++ownerCount;
      const bool inFlight=item.phase==OwnerPhase::WaitingModel||item.phase==OwnerPhase::WaitingUI;
      const bool terminal=(batch.failed&&!inFlight)||item.phase==OwnerPhase::Done||item.phase==OwnerPhase::Ended||item.phase==OwnerPhase::Failed;
      if(terminal)++settled;if(item.phase==OwnerPhase::Failed)++failed;pathSettled=pathSettled&&terminal;}
    if(batch.failed)++failedPaths;
    if(pathSettled)++settledPaths;
  }
  if(pendingUIRequests.empty()&&settledPaths==reloads.size()){
    active=false;
    if(settlingAppearance){
      settlingAppearance=false;
      auto installed=DemandLoadingProbe::CurrentInstalledGeneration();
      if(failed||failedPaths||uncoveredHelpers)
        RuntimeControls::panel.appearanceStatus=EiemControlPanel::AppearanceStatus::Failed;
      else{
        {std::lock_guard<std::mutex> lock(mutex);appearanceToSave=installed;}
        SetEvent(queueEvent);
      }
    }
    size_t refreshed=0,ended=0;
    for(auto& batch:reloads){
      for(auto& item:batch.owners){
        if(item.phase==OwnerPhase::Done)++refreshed;
        if(item.phase==OwnerPhase::Ended)++ended;
        if(!batch.failed||item.phase==OwnerPhase::Done||item.phase==OwnerPhase::Ended||item.phase==OwnerPhase::Failed){
          item.owner={};item.rebuildParent={};
        }
      }
      if(!batch.failed)batch.rawAssets.clear();
    }
    Log("[DEMAND-F10-SETTLED] generation=%llu paths=%zu owners=%zu refreshed=%zu ended=%zu failed=%zu failedPaths=%zu uncoveredHelpers=%zu allModResourcesLoaded=0",
      (unsigned long long)committedGeneration,reloads.size(),ownerCount,refreshed,ended,failed+failedPaths,failedPaths,uncoveredHelpers);
    return;
  }
  // Do not expose a retired world Animator to another frame just because a
  // different prefab was selected for loading. Shared weapon and UI paths
  // release together so their native proxy counts can reach zero first.
  for(auto* path:turn)Start(*path);
  for(auto* path:turn){
    for(auto& item:path->owners)PollOwner(item);
  }
}
} // namespace DemandGenerationReload
