#pragma once
namespace Entry { namespace DemandLoadingProbe {

// Included in DemandLoadingProbe. Prepare only requested options on the disk
// worker. Native BundleProxy submission, application and retirement stay on
// the Unity thread.
struct SwitchLoad {
  std::shared_ptr<RuntimeShapes::SwitchMaterial> value;
  std::shared_ptr<Manifest> manifest;
  EffectLease lease;
  Ref manager,pack,request;
  std::string mod,material,path,error;
  uint64_t root=0;
  ULONGLONG submittedAt=0;
  ULONGLONG checkedAt=0;
  bool scoped=false,clampShadowQueue=false,submitted=false,skipped=false;
  std::atomic<bool> prepared{false};
};
struct RetiringSwitchLease {
  EffectLease lease;
  Ref manager;
  Ref matProxy;
  std::shared_ptr<SharedScope> shared;
  uint64_t root=0;
  std::vector<uint64_t> childKeys;
  std::set<uint64_t> authoredTextureKeys;
};
using SwitchKey=std::tuple<uint64_t,std::string,std::string,bool,bool>;
std::map<SwitchKey,std::shared_ptr<SwitchLoad>> switchLoads;
std::vector<RetiringSwitchLease> retiringSwitchLeases;
std::mutex switchJobsMutex;
std::vector<std::shared_ptr<SwitchLoad>> switchJobs;
std::atomic<bool> materialSwitchEnabled{false};
bool switchHasInFlight=false;
uint64_t lastSwitchReleaseRev=0;
uint64_t lastSwitchSceneRev=~uint64_t(0);
uint64_t lastSwitchManifestSerial=0;
uint64_t lastSwitchGenSerial=0;
bool lastSwitchPurge=false;

bool CanSwitchMaterials() {return materialSwitchEnabled.load(std::memory_order_acquire);}
RuntimeShapes::SwitchMaterialLease RequestMaterialSwitch(const RuntimeShapes::MaterialSwitchOwner&,const std::string&,const std::string&,bool,bool);
bool IsSwitchMaterialWarm(const RuntimeShapes::MaterialSwitchOwner& manifest,const std::string& mod,
                          const std::string& material,bool scoped,bool clampShadowQueue) noexcept {
  if(!manifest)return false;
  std::shared_ptr<Manifest> resolved;
  if(void* obj=manifest->object.Get()){
    try { resolved=Current(obj); } catch(...){}
  }
  const uint64_t serial=(resolved&&resolved->object.Get())?resolved->serial:manifest->serial;
  const SwitchKey key{serial,mod,material,scoped,clampShadowQueue};
  const auto it=switchLoads.find(key);
  if(it==switchLoads.end()||!it->second||!it->second->value)return false;
  return it->second->value->status==RuntimeShapes::SwitchMaterial::Ready&&
         UnityApi::Alive(it->second->value->object.Get());
}
void BindMaterialSwitch(bool materialSetterReady) {
  if(!materialSetterReady||!RuntimeShapes::enabled||!sharedInputsEnabled||
     !sharedApi.operationGroup||!sharedApi.materialTree||!sharedApi.dependenciesReady||
     !sharedApi.switchMaterialType.Get())return;
  RuntimeShapes::requestSwitchMaterial=RequestMaterialSwitch;
  RuntimeShapes::isSwitchMaterialWarm=IsSwitchMaterialWarm;
  RuntimeShapes::materialSwitchOwner=ManifestForScope;
  materialSwitchEnabled.store(true,std::memory_order_release);
}

void CollectSwitchChildKeys(const std::shared_ptr<SharedScope>& shared,uint64_t root,
                            std::vector<uint64_t>& childKeys,std::set<uint64_t>& authoredTextureKeys) {
  if(!shared)return;
  if(const auto sel=SharedDependencyRetainScope::Read(shared,root)){
    childKeys.assign(sel->all.begin(),sel->all.end());
    for(uint64_t ck:childKeys){
      EiemDemandSharedGraph::Input ci;
      if(shared->graph.Find(ck,ci)&&!ci.versionedRoot&&ci.texture)authoredTextureKeys.insert(ck);
    }
  }
}

struct CachedManifestManager {
  Ref manifestWeak;
  Ref managerWeak;
};
std::unordered_map<uint64_t, CachedManifestManager> cachedManifestManagers;

Ref ManifestManager(const Manifest& manifest) {
  void* targetManifest = manifest.object.Get();
  if(!targetManifest)return {};
  if(auto it=cachedManifestManagers.find(manifest.serial);it!=cachedManifestManagers.end()){
    if(it->second.manifestWeak.Get()==targetManifest){
      if(void* mgr=it->second.managerWeak.Get())return Ref::Make(mgr,false);
    }
    cachedManifestManagers.erase(it);
  }
  if(auto mgr=StartupDependencies::ManagerForManifest(targetManifest);mgr.Get()){
    if(cachedManifestManagers.size()>16)cachedManifestManagers.clear();
    cachedManifestManagers[manifest.serial]={Ref::Make(targetManifest,true),Ref::Make(mgr.Get(),true)};
    return mgr;
  }
  return {};
}

struct SwitchBackoffState {
  unsigned failures = 0;
  ULONGLONG retryAfter = 0;
  ULONGLONG lastLoggedAt = 0;
};
std::map<SwitchKey, SwitchBackoffState> switchFailureBackoff;
uint64_t switchBackoffGeneration = 0;

RuntimeShapes::SwitchMaterialLease RequestMaterialSwitch(
    const RuntimeShapes::MaterialSwitchOwner& manifest,const std::string& mod,const std::string& material,bool scoped,bool clampShadowQueue) {
  Require(CanSwitchMaterials(),"native material switching is unavailable");
  // Resolve the CURRENT generation's Manifest for this underlying Unity manifest object so
  // unchanged characters seamlessly track latestSerial across F10 instead of 250ms LRU eviction thrash!
  std::shared_ptr<Manifest> resolved;
  if(manifest&&manifest->object.Get()){
    resolved=Current(manifest->object.Get());
    if(!resolved||!resolved->object.Get())resolved=manifest;
  }else{
    resolved=FallbackManifestForMaterialSwitch(mod,material);
  }
  Require(resolved&&resolved->object.Get(),"material switch has no owning game manifest");
  if(switchBackoffGeneration!=resolved->serial){
    switchFailureBackoff.clear();
    switchBackoffGeneration=resolved->serial;
  }
  const SwitchKey key{resolved->serial,mod,material,scoped,clampShadowQueue};
  if(const auto found=switchLoads.find(key);found!=switchLoads.end()){
    const bool readyDead=found->second->value->status==RuntimeShapes::SwitchMaterial::Ready &&
                         !RuntimeShapes::Alive(found->second->value->object.Get());
    if(readyDead){
      found->second->value->object={};
      found->second->value->status=RuntimeShapes::SwitchMaterial::Failed;
    }
    if(found->second->value->status!=RuntimeShapes::SwitchMaterial::Failed){
      if(found->second->value->status!=RuntimeShapes::SwitchMaterial::Ready||
         !found->second->prepared.load(std::memory_order_acquire))
        switchHasInFlight=true;
      return RuntimeShapes::SwitchMaterialLease(found->second->value);
    }
    if(found->second->lease&&!found->second->lease->released){
      RetiringSwitchLease r;
      r.manager=found->second->manager;
      if(!found->second->lease->proxies.empty())r.matProxy=found->second->lease->proxies.front();
      r.shared=found->second->lease->shared;
      r.root=found->second->root;
      CollectSwitchChildKeys(r.shared,r.root,r.childKeys,r.authoredTextureKeys);
      r.lease=std::move(found->second->lease);
      retiringSwitchLeases.push_back(std::move(r));
    }
  }
  if(auto bIt=switchFailureBackoff.find(key);bIt!=switchFailureBackoff.end()&&GetTickCount64()<bIt->second.retryAfter){
    auto failedVal=std::make_shared<RuntimeShapes::SwitchMaterial>();
    failedVal->status=RuntimeShapes::SwitchMaterial::Failed;
    return RuntimeShapes::SwitchMaterialLease(failedVal);
  }
  auto load=std::make_shared<SwitchLoad>();
  load->manifest=resolved;
  load->manager=ManifestManager(*resolved);
  if(!load->manager.Get()){
    auto& bf=switchFailureBackoff[key];
    const unsigned shift=(std::min)(bf.failures,4u);
    ++bf.failures;
    bf.retryAfter=GetTickCount64()+(std::min<ULONGLONG>(30000,2000ull<<shift));
    Require(false,"material switch has no active Bundle manager");
  }
  load->mod=mod;
  load->material=material;
  load->scoped=scoped;
  load->clampShadowQueue=clampShadowQueue;
  load->value=std::make_shared<RuntimeShapes::SwitchMaterial>();
  // Acquire the caller's lease BEFORE pushing to switchJobs so the worker thread
  // always sees activeHolders > 0 with acquire-release synchronization.
  RuntimeShapes::SwitchMaterialLease callerLease(load->value);
  auto [entry,added]=switchLoads.try_emplace(key,load);
  if(!added)entry->second=load;
  try {
    std::lock_guard<std::mutex> lock(switchJobsMutex);
    switchJobs.push_back(load);
  }catch(...){
    switchLoads.erase(entry);
    throw;
  }
  SetEvent(queueEvent);
  switchHasInFlight=true;
  return callerLease;
}

void PrepareSwitchLoad(SwitchLoad& load) {
  auto manifest=load.manifest;
  Require(bool(manifest),"material switch manifest is absent");
  // Pin the underlying RuntimeManifestBinary with a local strong Ref for the duration of
  // worker-thread IL2CPP queries so login/logout manifest swaps cannot collect it mid-call.
  auto manifestObjPin=Ref::Make(manifest->object.Get(),false);
  Require(manifestObjPin.Get(),"material switch owning manifest was collected");
  const auto& author=*manifest->catalog->authors.at(load.mod);
  // Pre-warm cold 4K DDS SHA-256 digests BEFORE acquiring shared->preparation so
  // background outfit switches never stall spawning operators on the Unity main thread.
  {
    std::vector<std::shared_ptr<const EiemDemandAuthorResources::Texture>> ddsTextures;
    author.CollectUnresolvedDdsTextures(load.material,ddsTextures);
    if(ddsTextures.size()>=2)EiemDemandTextureBuild::PrewarmDigestsParallel(ddsTextures);
  }
  auto shared=SharedFor(manifest);
  SharedPreparation transaction(shared);
  const bool useHeapList=StartupDependencies::CanNewHeapList();
  auto prototype=useHeapList?StartupDependencies::NewHeapList()
                            :StartupDependencies::NewListForManifest(manifest->object.Get());
  DependencyGroup group;
  group.manifest=manifest;
  group.shared=shared;
  group.prototype=useHeapList?nullptr:prototype.Get();
  group.useHeapList=useHeapList;
  group.poolSources=true;
  M::Use use{{1,load.material},load.material,{},load.scoped};
  auto built=M::PrepareShared(author,{use},
    [&](const auto& material,const auto&){return group.MaterialInput(material,{},load.scoped,load.clampShadowQueue);},
    [&](const auto& texture){return group.TextureInput(texture);});
  const auto& input=built.inputs.begin()->second;
  Require(!group.schedulingPack.empty(),"material switch has no native scheduling context");
  memcpy(&group.root,group.schedulingPack.data()+api.bundleOffset,sizeof(group.root));
  Require(group.root,"material switch scheduling bundle is absent");
  for(const auto& source:group.sources)source.second->file->VerifyStable();
  group.AddResourceInputs(built,false);
  const auto key=group.Key(shared->bundleNamespace.ResourceName(Q::Name(input.cab)));
  auto lease=std::make_shared<EffectResourceLease>();
  lease->roots.push_back(key);
  lease->proxies.reserve(1);
  // Box the pack so managed members survive from preparation to submission.
  load.pack=Ref::Make(il2cpp_value_box(api.packClass,group.schedulingPack.data()),false);
  Require(load.pack.Get(),"material switch scheduling pack boxing failed");
  load.path=input.path;
  load.root=key;
  auto [owner,inserted]=shared->effectRoots.try_emplace(key,0);
  try {
    SharedScope::RootUsage usage;
    usage.materials=group.usedMaterials;
    usage.logicalDependencies=group.usedLogicalDependencies;
    usage.usedTextures=group.usedTextures;
    CommitDependencyInputs(group);
    std::lock_guard<std::mutex> lock(shared->usageMutex);
    auto& stored=shared->rootUsage[key];
    stored.materials.merge(usage.materials);
    stored.logicalDependencies.merge(usage.logicalDependencies);
    stored.usedTextures.insert(stored.usedTextures.end(),usage.usedTextures.begin(),usage.usedTextures.end());
  }catch(...){
    if(inserted)shared->effectRoots.erase(owner);
    if(inserted)RetireSharedLocked(shared,key,false);
    throw;
  }
  ++owner->second;
  lease->shared=shared;
  load.lease=std::move(lease);
}

void ProcessMaterialSwitchJobs() {
  ManagedAttachment attachment;
  std::vector<std::shared_ptr<SwitchLoad>> work;
  {
    std::lock_guard<std::mutex> lock(switchJobsMutex);
    work.swap(switchJobs);
  }
  if(work.empty())return;
  // Attach before processing or releasing any SwitchLoad so Ref destructors
  // always free IL2CPP GCHandles on an attached thread before Detach runs.
  attachment.Attach(il2cpp_domain_get());
  for(const auto& load:work){
    try {
      // Explicit atomic activeHolders tracks actual RuntimeShapes binding leases
      // cleanly across worker and Unity threads (no shared_ptr::use_count() race).
      if(load->value->activeHolders.load(std::memory_order_acquire)>0){
        PrepareSwitchLoad(*load);
      }else{
        load->skipped=true;
      }
    }catch(const std::exception& error){
      load->error=error.what();
    }
    load->prepared.store(true,std::memory_order_release);
  }
}

void SubmitSwitchLoad(SwitchLoad& load) {
  bool cancelRecycle=true;
  void* lookup[]={&load.root,&cancelRecycle};
  auto proxy=Ref::Make(Call(sharedApi.proxyLookupInfo,load.manager.Get(),lookup),false);
  Require(proxy.Get(),"material switch BundleProxy is absent");
  void* retain[]={proxy.Get()};
  Call(sharedApi.proxyRetainBundleRef,proxy.Get(),retain);
  load.lease->proxies.push_back(proxy);
  auto group=RuntimeShapes::Scalar<int32_t>(sharedApi.operationGroup);
  int32_t depth=0,priority=int32_t(FullResourceReload::api.priority.bits);
  bool asynchronous=true;
  void* arguments[]={il2cpp_object_unbox(load.pack.Get()),proxy.Get(),&group,&depth,&asynchronous,&priority};
  load.submitted=true;
  load.submittedAt=GetTickCount64();
  Call(sharedApi.materialTree,load.manager.Get(),arguments);
  load.pack={};
}

void AdvanceSwitchLoad(SwitchLoad& load) {
  auto proxy=load.lease->proxies.front().Get();
  if(!load.request.Get()){
    using RuntimeShapes::Scalar;
    Require(!Scalar<unsigned char>(sharedApi.proxyIsFailedToLoad,proxy)&&
       !Scalar<unsigned char>(sharedApi.proxyHasErrorOrUnloaded,proxy),"material switch Bundle failed");
    if(!Scalar<unsigned char>(sharedApi.proxyIsSuccessToLoad,proxy)){
      int32_t operation=0;
      if(sharedApi.proxyLoadingOperationField)
        il2cpp_field_get_value(proxy,sharedApi.proxyLoadingOperationField,&operation);
      const bool loading=Scalar<unsigned char>(sharedApi.proxyIsLoading,proxy)!=0;
      const ULONGLONG elapsed=GetTickCount64()-load.submittedAt;
      if(operation!=0||loading){
        Require(elapsed<30000,"material switch Bundle load timed out in queue");
      }else{
        Require(elapsed<3000,"material switch Bundle load was not scheduled");
      }
      return;
    }
    if(!Scalar<unsigned char>(sharedApi.dependenciesReady,proxy)){
      const auto now=GetTickCount64();
      if(now-load.checkedAt>=250){
        load.checkedAt=now;
        if(const auto selection=SharedDependencyRetainScope::Read(load.lease->shared,load.root)){
          for(auto key:selection->all){
            void* arguments[]={&key};
            const auto child=Call(sharedApi.managerTryGetBundleProxy,load.manager.Get(),arguments);
            Require(!child||!Scalar<unsigned char>(sharedApi.proxyIsFailedToLoad,child),
              "material switch Bundle dependency failed");
          }
        }
        Require(now-load.submittedAt<30000,"material switch Bundle dependencies did not settle");
      }
      return;
    }
    // An obsolete selection may still have a native bundle load in flight.
    // Drain that load, and skip asset creation if every owner moved on.
    if(load.value->activeHolders.load(std::memory_order_acquire)==0){
      load.value->status=RuntimeShapes::SwitchMaterial::Failed;
      return;
    }
    void* bundle=nullptr;
    il2cpp_field_get_value(proxy,sharedApi.proxyAssetBundleField,&bundle);
    Require(RuntimeShapes::Alive(bundle),"material switch Bundle retired before asset request");
    auto label=Ref::Make(il2cpp_string_new(load.path.c_str()),false);
    void* arguments[]={label.Get(),sharedApi.switchMaterialType.Get()};
    load.request=Ref::Make(Call(NativeBundle::api.assetLoad,bundle,arguments),false);
    Require(load.request.Get(),"material switch AssetBundleRequest is absent");
  }
  if(!RuntimeShapes::Scalar<unsigned char>(NativeBundle::api.done,load.request.Get()))return;
  if(load.value->activeHolders.load(std::memory_order_acquire)==0){
    load.request={};
    load.value->status=RuntimeShapes::SwitchMaterial::Failed;
    return;
  }
  load.value->object=Ref::Make(Call(NativeBundle::api.result,load.request.Get()),false);
  load.request={};
  Require(RuntimeShapes::Alive(load.value->object.Get()),"material switch asset is absent");
  load.value->status=RuntimeShapes::SwitchMaterial::Ready;
  if(load.manifest)switchFailureBackoff.erase({load.manifest->serial,load.mod,load.material,load.scoped,load.clampShadowQueue});
  if(settings.Get().detailedDiagnostics)
    Log("[MATERIAL-SWITCH-READY] mod=%s material=%s bundle=%016llX",load.mod.c_str(),load.material.c_str(),load.root);
}

void ReclaimSwitchProxyVram(void* manager,const std::shared_ptr<SharedScope>& shared,
                            uint64_t root,void* matProxy,const std::vector<uint64_t>& childKeys,
                            const std::set<uint64_t>& authoredTextureKeys) noexcept;

void DrainRetiringSwitchLeases() noexcept {
  for(auto it=retiringSwitchLeases.begin();it!=retiringSwitchLeases.end();){
    try {
      if(!it->lease||it->lease->Release(false)){
        if(it->matProxy.Get())ReclaimSwitchProxyVram(it->manager.Get(),it->shared,it->root,it->matProxy.Get(),it->childKeys,it->authoredTextureKeys);
        it=retiringSwitchLeases.erase(it);
        continue;
      }
    }catch(const std::exception& error){
      Log("[MATERIAL-SWITCH-GAP] retire=%s",error.what());
      it=retiringSwitchLeases.erase(it);
      continue;
    }
    ++it;
  }
}

void ReclaimSwitchProxyVram(void* manager,const std::shared_ptr<SharedScope>& shared,
                            uint64_t root,void* matProxy,const std::vector<uint64_t>& childKeys,
                            const std::set<uint64_t>& authoredTextureKeys) noexcept {
  if(!StartupDependencies::enabled||!matProxy)return;
  try {
    // Endfield routinely unloads Prefab BundleProxies with Unload(false) ~5-15s after
    // Instantiate while live GameObjects/Materials/pooledClones remain rendered on screen.
    // Because an authored Material or content-addressed Texture2D bundle can be shared with
    // live instantiated Prefabs or pooled Layer-1 clones even when BundleProxy refCount == 0
    // and preparedGroups no longer lists the Prefab, NEVER call AssetBundle.Unload(true) here
    // (which destroys live Materials/Texture2Ds out from under active characters and forces
    // fallback to native game textures!). Always retire with Unload(false) to free the
    // AssetBundle archive + shared->graph/VFS CPU caches immediately while keeping all live
    // Unity objects 100% intact for Unity's own safe GC/UnloadUnusedAssets reclamation.
    auto finalizeRetiredInGraph=[&](uint64_t key){
      if(!shared||key==0)return;
      SharedPreparation prep(shared,0,false);
      if(prep.lock.owns_lock())RetireSharedRootsLocked(shared,&key,1,true,false);
      else QueueSharedRetire(shared,key);
    };

    if(!StartupDependencies::ProxyMatchesHash(matProxy,root)||!StartupDependencies::IsProxyIdle(matProxy))return;
    if(StartupDependencies::RetireIdleProxy(matProxy,false)){
      finalizeRetiredInGraph(root);
      size_t retiredTex=0;
      if(manager&&shared){
        for(uint64_t childKey:childKeys){
          const bool isAuthoredTex=authoredTextureKeys.count(childKey)!=0;
          if(!isAuthoredTex){
            EiemDemandSharedGraph::Input ci;
            if(!shared->graph.Find(childKey,ci)||ci.versionedRoot)continue;
          }
          void* lookupArgs[]={&childKey};
          auto child=Call(sharedApi.managerTryGetBundleProxy,manager,lookupArgs);
          if(!child||!StartupDependencies::ProxyMatchesHash(child,childKey)||!StartupDependencies::IsProxyIdle(child))continue;
          if(StartupDependencies::RetireIdleProxy(child,false)){
            if(isAuthoredTex){
              finalizeRetiredInGraph(childKey);
              ++retiredTex;
            }
          }
        }
      }
      if(settings.Get().detailedDiagnostics&&retiredTex>0)
        Log("[MATERIAL-SWITCH-RECLAIM] root=%016llX mode=unload-archive-only retiredTex=%zu",
            root,retiredTex);
    }
  }catch(...){}
}

void MaterialSwitchFrame() noexcept {
  if(!retiringSwitchLeases.empty())DrainRetiringSwitchLeases();
  if(switchLoads.empty()){
    switchHasInFlight=false;
    return;
  }
  using Status=RuntimeShapes::SwitchMaterial;
  constexpr size_t kMaxIdleSwitchCache=12;
  constexpr size_t kMaxSubmitsPerFrame=2;
  const bool purgeIdle=RuntimeControls::panel.modsHidden||RuntimeControls::panel.stopping;
  const uint64_t curReleaseRev=RuntimeShapes::switchLeaseReleaseRevision.load(std::memory_order_acquire);
  const uint64_t curSceneRev=RuntimeStage::SceneTransitionRevision();
  const uint64_t latestSerial=serial.load(std::memory_order_acquire);
  const uint64_t curGenSerial=CurrentInstalledGenerationSerial();
  const bool sceneChanged=(lastSwitchSceneRev!=curSceneRev);
  const bool serialChanged=(lastSwitchManifestSerial!=latestSerial)||(lastSwitchGenSerial!=curGenSerial);
  const bool releaseChanged=(lastSwitchReleaseRev!=curReleaseRev);
  const bool purgeNow=(purgeIdle&&!lastSwitchPurge);
  // Pure event-driven O(1) steady-state early-out: zero timers, zero 250ms scans, zero map walks
  // when no async switch load is in flight and no lease/scene/generation/F11 event fired.
  if(!switchHasInFlight&&!sceneChanged&&!serialChanged&&!releaseChanged&&!purgeNow){
    lastSwitchPurge=purgeIdle;
    return;
  }
  EiemFrameTrace::Span trace(EiemFrameTrace::Kind::MaterialSwitch);
  lastSwitchReleaseRev=curReleaseRev;
  lastSwitchSceneRev=curSceneRev;
  lastSwitchManifestSerial=latestSerial;
  lastSwitchGenSerial=curGenSerial;
  lastSwitchPurge=purgeIdle;

  auto isStaleEntry=[&](const SwitchKey& key,const SwitchLoad& load) noexcept -> bool {
    if(latestSerial>0&&std::get<0>(key)<latestSerial)return true;
    if(curGenSerial>0&&load.manifest&&load.manifest->catalog&&load.manifest->catalog->serial<curGenSerial)return true;
    return false;
  };

  // Bounded per-manifest LRU for Ready idle switch materials: keeps recent 2 toggles instant
  // while immediately unloading older outfits' Materials and unshared Textures on lease drop,
  // scene transition, F10 generation change, or F11 hide.
  std::set<SwitchKey> evictKeys;
  const bool needEvictCheck=releaseChanged||sceneChanged||serialChanged||purgeIdle;
  if(needEvictCheck){
    std::map<uint64_t,std::vector<SwitchKey>> idleByManifest;
    for(auto& [key,ptr]:switchLoads){
      auto& load=*ptr;
      const bool ready=load.prepared.load(std::memory_order_acquire)&&load.value->status==Status::Ready;
      if(!ready)continue;
      if(sceneChanged&&!RuntimeShapes::Alive(load.value->object.Get())){
        load.value->object={};
        load.value->status=Status::Failed;
        evictKeys.insert(key);
        continue;
      }
      if(load.value->activeHolders.load(std::memory_order_acquire)==0){
        if(purgeIdle||sceneChanged||isStaleEntry(key,load)){
          evictKeys.insert(key);
        }else{
          idleByManifest[std::get<0>(key)].push_back(key);
        }
      }
    }
    for(auto& [manifestSerial,keys]:idleByManifest){
      if(keys.size()<=kMaxIdleSwitchCache)continue;
      std::sort(keys.begin(),keys.end(),[&](const SwitchKey& a,const SwitchKey& b){
        return switchLoads.at(a)->value->idleSeq.load(std::memory_order_acquire)>
               switchLoads.at(b)->value->idleSeq.load(std::memory_order_acquire);
      });
      for(size_t i=kMaxIdleSwitchCache;i<keys.size();++i)evictKeys.insert(keys[i]);
    }
  }
  if(!switchHasInFlight&&evictKeys.empty())return;

  bool stillInFlight=false;
  size_t submitsThisFrame=0;
  for(auto it=switchLoads.begin();it!=switchLoads.end();){
    auto& load=*it->second;
    const bool evictNow=evictKeys.count(it->first)!=0;
    const bool prepared=load.prepared.load(std::memory_order_acquire);
    if(!prepared){stillInFlight=true;++it;continue;}
    if(load.value->status==Status::Ready&&!evictNow){++it;continue;}
    try {
      const bool hasHolders=load.value->activeHolders.load(std::memory_order_acquire)>0;
      const bool wasWaiting=(load.value->status==Status::Waiting);
      if(wasWaiting){
        if(!load.error.empty())throw std::runtime_error(load.error);
        if(hasHolders&&!load.submitted){
          if(load.skipped){
            // The worker skipped preparation after all owners left, and a new
            // owner reused this entry before retirement. Re-queue preparation.
            load.skipped=false;
            load.prepared.store(false,std::memory_order_release);
            {
              std::lock_guard<std::mutex> lock(switchJobsMutex);
              switchJobs.push_back(it->second);
            }
            SetEvent(queueEvent);
            stillInFlight=true;
            ++it;
            continue;
          }
          if(submitsThisFrame>=kMaxSubmitsPerFrame){
            stillInFlight=true;
            ++it;
            continue;
          }
          Require(bool(load.lease),"material switch preparation was cancelled");
          SubmitSwitchLoad(load);
          ++submitsThisFrame;
        }
        if(load.submitted)AdvanceSwitchLoad(load);
      }
      const bool stillHeld=load.value->activeHolders.load(std::memory_order_acquire)>0;
      const bool lateIdleRetire=wasWaiting&&load.value->status==Status::Ready&&!stillHeld&&
                                (purgeIdle||sceneChanged||isStaleEntry(it->first,load));
      const bool shouldRetire=load.value->status==Status::Failed||evictNow||lateIdleRetire||
        (!stillHeld&&(!load.submitted||load.value->status!=Status::Waiting)&&load.value->status!=Status::Ready);
      if(shouldRetire){
        void* mgr=load.manager.Get();
        Ref matProxyRef=(load.lease&&!load.lease->proxies.empty())?load.lease->proxies.front():Ref{};
        auto sharedPtr=load.lease?load.lease->shared:std::shared_ptr<SharedScope>{};
        const uint64_t loadRoot=load.root;
        std::vector<uint64_t> childKeys;
        std::set<uint64_t> authoredTextureKeys;
        CollectSwitchChildKeys(sharedPtr,loadRoot,childKeys,authoredTextureKeys);
        load.value->object={};
        load.value->status=Status::Failed;
        const bool released=!load.lease||load.lease->Release(false);
        if(!released){
          RetiringSwitchLease r;
          r.lease=std::move(load.lease);
          r.manager=load.manager;
          r.matProxy=std::move(matProxyRef);
          r.shared=std::move(sharedPtr);
          r.root=loadRoot;
          r.childKeys=std::move(childKeys);
          r.authoredTextureKeys=std::move(authoredTextureKeys);
          retiringSwitchLeases.push_back(std::move(r));
        }else if(matProxyRef.Get())ReclaimSwitchProxyVram(mgr,sharedPtr,loadRoot,matProxyRef.Get(),childKeys,authoredTextureKeys);
        it=switchLoads.erase(it);
        continue;
      }
      if(load.value->status!=Status::Ready)stillInFlight=true;
    }catch(const std::exception& error){
      const ULONGLONG now=GetTickCount64();
      auto& bf=switchFailureBackoff[it->first];
      const unsigned shift=(std::min)(bf.failures,4u);
      ++bf.failures;
      bf.retryAfter=now+(std::min<ULONGLONG>(30000,2000ull<<shift));
      if(bf.lastLoggedAt==0||now-bf.lastLoggedAt>=5000){
        bf.lastLoggedAt=now;
        Log("[MATERIAL-SWITCH-GAP] mod=%s material=%s reason=%s retryInMs=%llu",
            load.mod.c_str(),load.material.c_str(),error.what(),(unsigned long long)(bf.retryAfter-now));
      }
      load.value->object={};
      load.value->status=Status::Failed;
      void* mgr=load.manager.Get();
      Ref matProxyRef=(load.lease&&!load.lease->proxies.empty())?load.lease->proxies.front():Ref{};
      auto sharedPtr=load.lease?load.lease->shared:std::shared_ptr<SharedScope>{};
      const uint64_t loadRoot=load.root;
      std::vector<uint64_t> childKeys;
      std::set<uint64_t> authoredTextureKeys;
      CollectSwitchChildKeys(sharedPtr,loadRoot,childKeys,authoredTextureKeys);
      const bool released=!load.lease||load.lease->Release(false);
      if(!released){
        RetiringSwitchLease r;
        r.lease=std::move(load.lease);
        r.manager=load.manager;
        r.matProxy=std::move(matProxyRef);
        r.shared=std::move(sharedPtr);
        r.root=loadRoot;
        r.childKeys=std::move(childKeys);
        r.authoredTextureKeys=std::move(authoredTextureKeys);
        retiringSwitchLeases.push_back(std::move(r));
      }else if(matProxyRef.Get())ReclaimSwitchProxyVram(mgr,sharedPtr,loadRoot,matProxyRef.Get(),childKeys,authoredTextureKeys);
      it=switchLoads.erase(it);
      continue;
    }
    ++it;
  }
  switchHasInFlight=stillInFlight;
}
} } // namespace Entry::DemandLoadingProbe
