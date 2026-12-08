#pragma once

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
  bool scoped=false,submitted=false,skipped=false;
  std::atomic<bool> prepared{false};
};
using SwitchKey=std::tuple<uint64_t,std::string,std::string,bool>;
std::map<SwitchKey,std::shared_ptr<SwitchLoad>> switchLoads;
std::vector<EffectLease> retiringSwitchLeases;
std::mutex switchJobsMutex;
std::vector<std::shared_ptr<SwitchLoad>> switchJobs;
std::atomic<bool> materialSwitchEnabled{false};

bool CanSwitchMaterials() {return materialSwitchEnabled.load(std::memory_order_acquire);}
std::shared_ptr<RuntimeShapes::SwitchMaterial> RequestMaterialSwitch(const RuntimeShapes::MaterialSwitchOwner&,const std::string&,const std::string&,bool);
void BindMaterialSwitch(bool materialSetterReady) {
  if(!materialSetterReady||!RuntimeShapes::enabled||!sharedInputsEnabled||
     !sharedApi.operationGroup||!sharedApi.materialTree||!sharedApi.dependenciesReady||
     !sharedApi.switchMaterialType.Get())return;
  RuntimeShapes::requestSwitchMaterial=RequestMaterialSwitch;
  RuntimeShapes::materialSwitchOwner=ManifestForScope;
  materialSwitchEnabled.store(true,std::memory_order_release);
}

Ref ManifestManager(const Manifest& manifest) {
  std::lock_guard<std::mutex> lock(StartupDependencies::mutex);
  for(const auto& row:StartupDependencies::snapshots){
    if(row.second.manifest.Get()!=manifest.object.Get()||!row.second.proxy.Get())continue;
    void* value=nullptr;
    il2cpp_field_get_value(row.second.proxy.Get(),StartupDependencies::api.proxyManagerField,&value);
    if(value)return Ref::Make(value,false);
  }
  return {};
}

std::shared_ptr<RuntimeShapes::SwitchMaterial> RequestMaterialSwitch(
    const RuntimeShapes::MaterialSwitchOwner& manifest,const std::string& mod,const std::string& material,bool scoped) {
  Require(CanSwitchMaterials(),"native material switching is unavailable");
  auto resolved=(manifest&&manifest->object.Get())?manifest:FallbackManifestForMaterialSwitch(mod,material);
  Require(resolved&&resolved->object.Get(),"material switch has no owning game manifest");
  const SwitchKey key{resolved->serial,mod,material,scoped};
  if(const auto found=switchLoads.find(key);found!=switchLoads.end()){
    if(found->second->value->status!=RuntimeShapes::SwitchMaterial::Failed)
      return found->second->value;
    if(found->second->lease&&!found->second->lease->released)
      retiringSwitchLeases.push_back(std::move(found->second->lease));
  }
  auto load=std::make_shared<SwitchLoad>();
  load->manifest=resolved;
  load->manager=ManifestManager(*resolved);
  Require(load->manager.Get(),"material switch has no active Bundle manager");
  load->mod=mod;
  load->material=material;
  load->scoped=scoped;
  load->value=std::make_shared<RuntimeShapes::SwitchMaterial>();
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
  return load->value;
}

void PrepareSwitchLoad(SwitchLoad& load) {
  auto manifest=load.manifest;
  auto shared=SharedFor(manifest);
  SharedPreparation transaction(shared);
  auto prototype=StartupDependencies::NewListForManifest(manifest->object.Get());
  DependencyGroup group;
  group.manifest=manifest;
  group.shared=shared;
  group.prototype=prototype.Get();
  const auto& author=*manifest->catalog->authors.at(load.mod);
  M::Use use{{1,load.material},load.material,{},load.scoped};
  auto built=M::PrepareShared(author,{use},
    [&](const auto& material,const auto&){return group.MaterialInput(material,{},load.scoped);},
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
    CommitDependencyInputs(group);
    std::lock_guard<std::mutex> lock(shared->usageMutex);
    auto& stored=shared->rootUsage[key];
    stored.materials.merge(usage.materials);
    stored.logicalDependencies.merge(usage.logicalDependencies);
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
      // The Unity map and disk queue own SwitchLoad. Only the actual owner
      // bindings hold additional copies of the value.
      if(load->value.use_count()>1){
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
      Require(Scalar<unsigned char>(sharedApi.proxyIsLoading,proxy)||GetTickCount64()-load.submittedAt<1000,
        "material switch Bundle load was not scheduled");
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
    if(load.value.use_count()==1){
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
  load.value->object=Ref::Make(Call(NativeBundle::api.result,load.request.Get()),false);
  load.request={};
  Require(RuntimeShapes::Alive(load.value->object.Get()),"material switch asset is absent");
  load.value->status=RuntimeShapes::SwitchMaterial::Ready;
  if(settings.Get().detailedDiagnostics)
    Log("[MATERIAL-SWITCH-READY] mod=%s material=%s bundle=%016llX",load.mod.c_str(),load.material.c_str(),load.root);
}

void DrainRetiringSwitchLeases() noexcept {
  for(auto it=retiringSwitchLeases.begin();it!=retiringSwitchLeases.end();){
    try {
      if(!*it||(*it)->Release(false)){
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

void MaterialSwitchFrame() noexcept {
  if(!retiringSwitchLeases.empty())DrainRetiringSwitchLeases();
  if(switchLoads.empty())return;
  using Status=RuntimeShapes::SwitchMaterial;
  for(auto it=switchLoads.begin();it!=switchLoads.end();){
    auto& load=*it->second;
    if(!load.prepared.load(std::memory_order_acquire)||
       (load.value->status==Status::Ready&&load.value.use_count()>1)){++it;continue;}
    try {
      if(load.value->status==Status::Waiting){
        if(!load.error.empty())throw std::runtime_error(load.error);
        if(load.value.use_count()>1&&!load.submitted){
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
            ++it;
            continue;
          }
          Require(bool(load.lease),"material switch preparation was cancelled");
          SubmitSwitchLoad(load);
        }
        if(load.submitted)AdvanceSwitchLoad(load);
      }
      if(load.value->status==Status::Failed||(load.value.use_count()==1&&(!load.submitted||load.value->status!=Status::Waiting))){
        load.value->object={};
        load.value->status=Status::Failed;
        if(load.lease&&!load.lease->Release(false))
          retiringSwitchLeases.push_back(std::move(load.lease));
        it=switchLoads.erase(it);
        continue;
      }
    }catch(const std::exception& error){
      Log("[MATERIAL-SWITCH-GAP] mod=%s material=%s reason=%s",load.mod.c_str(),load.material.c_str(),error.what());
      load.value->status=Status::Failed;
    }
    ++it;
  }
}
