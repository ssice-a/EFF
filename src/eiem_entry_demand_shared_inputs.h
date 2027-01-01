#pragma once
#include "eiem_demand_dependency_scope.h"
#include "eiem_demand_material_build.h"
#include "eiem_demand_texture_build.h"
namespace Entry { namespace DemandLoadingProbe {
namespace EiemNativeGenerationIdentity=::EiemNativeGenerationIdentity;
// Included inside DemandLoadingProbe after the current-manifest resolver.
// Only real load-tree entry points permit preparation; proxy/catalog creation
// and unrelated dependency queries cannot open author or game payloads.
thread_local unsigned sharedRequestDepth=0;
bool PrepareDependencyGroup(const std::shared_ptr<Manifest>& manifest,uint64_t hash,void* prototype);
struct SharedRequestScope {
  bool active;
  explicit SharedRequestScope(EiemDemandDependencyScope::Boundary boundary):active(EiemDemandDependencyScope::OpensRequestScope(boundary)){if(active)++sharedRequestDepth;}
  ~SharedRequestScope(){if(active)--sharedRequestDepth;}
};
struct LogicalDependencyBinding {NativeReference reference;uint64_t bundle=0;unsigned classId=0;};
struct SharedDependencySelection {
  // The same source can be retained both in its original form and through
  // a generation proxy by different branches of the same native tree.
  std::map<uint64_t,std::vector<uint64_t>> keys;
  std::map<uint64_t,uint64_t> directBySource;
  std::vector<uint64_t> direct,all;
  bool remapped=false;
  void Record(uint64_t source,uint64_t selected){
    remapped|=source!=selected;
    auto& values=keys[source];
    if(std::find(values.begin(),values.end(),selected)==values.end())values.push_back(selected);
  }
};
// Native intermediaries can outlive the installed Mod generation. Key these
// bindings by the actual game proxy, not by the current manifest generation.
struct NativeDependencyBinding {
  Ref parent;
  uint64_t key=0;
  std::shared_ptr<const SharedDependencySelection> selection;
  bool released=false;
};
std::mutex nativeDependencyBindingsMutex;
std::map<void*,NativeDependencyBinding> nativeDependencyBindings;
std::atomic<bool> hasNativeDependencyBindings{false};
std::shared_ptr<const SharedDependencySelection> NativeDependencySelection(void* proxy,uint64_t key,bool beginTree=false){
  if(!proxy||!hasNativeDependencyBindings.load(std::memory_order_acquire)||
     !nativeDependencyProxyFilter.MayContainPtr(proxy))return {};
  std::lock_guard<std::mutex> lock(nativeDependencyBindingsMutex);
  auto found=nativeDependencyBindings.find(proxy);
  if(found==nativeDependencyBindings.end())return {};
  if(found->second.key!=key||found->second.parent.Get()!=proxy||(beginTree&&found->second.released)){
    nativeDependencyBindings.erase(found);hasNativeDependencyBindings.store(!nativeDependencyBindings.empty(),std::memory_order_release);return {};
  }
  return found->second.selection;
}
void ForgetNativeDependencySelection(void* proxy) noexcept {
  if(!proxy||!hasNativeDependencyBindings.load(std::memory_order_acquire)||
     !nativeDependencyProxyFilter.MayContainPtr(proxy))return;
  std::lock_guard<std::mutex> lock(nativeDependencyBindingsMutex);
  nativeDependencyBindings.erase(proxy);
  hasNativeDependencyBindings.store(!nativeDependencyBindings.empty(),std::memory_order_release);
}
bool ClaimNativeDependencyRelease(void* proxy,const std::shared_ptr<const SharedDependencySelection>& selection){
  std::lock_guard<std::mutex> lock(nativeDependencyBindingsMutex);
  auto found=nativeDependencyBindings.find(proxy);
  if(found==nativeDependencyBindings.end()||found->second.selection!=selection||found->second.released)return false;
  found->second.released=true;
  found->second.selection.reset();
  return true;
}
void PruneNativeDependencyBindings(){
  if(!hasNativeDependencyBindings.load(std::memory_order_acquire))return;
  std::lock_guard<std::mutex> lock(nativeDependencyBindingsMutex);
  for(auto it=nativeDependencyBindings.begin();it!=nativeDependencyBindings.end();)
    if(it->second.parent.Get()!=it->first)it=nativeDependencyBindings.erase(it);else ++it;
  hasNativeDependencyBindings=!nativeDependencyBindings.empty();
}
struct NativeDependencyQueryScope {
  static thread_local NativeDependencyQueryScope* current;
  NativeDependencyQueryScope* previous=current;
  void* manifest;
  uint64_t key;
  const SharedDependencySelection& selection;
  NativeDependencyQueryScope(void* manifest,uint64_t key,const SharedDependencySelection& selection)
    :manifest(manifest),key(key),selection(selection){current=this;}
  ~NativeDependencyQueryScope(){current=previous;}
};
thread_local NativeDependencyQueryScope* NativeDependencyQueryScope::current=nullptr;
struct SharedScope {
  struct RootUsage {
    std::set<std::string> mods,materials;
    std::set<Identity> logicalDependencies;
    std::map<std::string,std::shared_ptr<EiemAnimationSamples::Owner>> animationOwners;
    std::vector<std::shared_ptr<const EiemDemandAuthorResources::Texture>> usedTextures;
  };
  uint64_t serial=0;
  std::shared_ptr<Manifest> manifest;
  EiemDemandSharedGraph::Graph graph;
  EiemDemandSharedGraph::DependencyExpansionCache dependencyExpansions;
  std::mutex preparation;
  std::mutex lifetimeMutex;
  std::mutex usageMutex;
  std::mutex vfsRouteMutex;
  std::mutex fastIndexMutex;
  EiemDemandGenerationRoutes::GenerationNamespace bundleNamespace;
  std::map<uint64_t,uint64_t> preparedGroups;
  std::unordered_map<uint64_t,uint64_t> fastPreparedGroups;
  std::unordered_set<uint64_t> fastMisses;
  std::atomic<uint32_t> activeRetires{0};
  std::map<uint64_t,RootUsage> rootUsage;
  std::map<uint64_t,size_t> effectRoots;
  std::set<uint64_t> activeAuthorProxies,pendingRetires;
  struct RetainedDependency {Ref proxy;uint64_t key=0;};
  std::map<uint64_t,std::vector<RetainedDependency>> retainedDependencies;
  std::map<uint64_t,std::shared_ptr<const SharedDependencySelection>> dependencySelections;
  std::map<uint64_t,std::chrono::steady_clock::time_point> dependencyWaits;
  // Heavy per-generation planning/discovery caches detached into an evictable
  // sub-object so superseded generations pinned by a lingering native BundleProxy
  // immediately release discovery/VFS maps in PruneSharedLocked().
  struct CachedVfsEntry { std::string name; std::string physical; uint64_t offset=0,length=0; };
  struct ActiveScopePlanner {
    static constexpr size_t kMaxCacheEntries = 65536;
    std::map<std::string,uint64_t> cabKeys;
    std::set<uint64_t> inspectedBundleDirectories;
    std::unordered_map<uint64_t,CachedVfsEntry> vfsEntries;
    std::set<uint64_t> targetDiscoveryChecked;
    std::set<uint64_t> targetDiscoveryBudgetFailures;
    // A present proof records the root's actual Mesh pointers, or is empty for
    // a terminal root. A miss without proof is retried on any new logical binding.
    std::map<uint64_t,std::optional<std::set<NativeReference>>> targetDiscoveryMisses;
    // Intrinsic serialized links only: no Reader, decoded payload or Mod
    // decision survives the request. Shared by replacement and attach proof.
    std::map<uint64_t,std::set<std::string>> meshSourceLinks;
    std::map<uint64_t,std::exception_ptr> preparationFailures;
    std::map<size_t,std::vector<Binding>> discoveredTargets;
    std::map<Identity,NativeMeshRoutes::Addresses> discoveredRestorations;
    std::set<std::pair<uint64_t,Identity>> meshCandidateMisses;
    EiemDemandMeshProvenance::Meshes observedMeshes;
    std::set<uint64_t> observationChecked;
  };
  std::unique_ptr<ActiveScopePlanner> planner=std::make_unique<ActiveScopePlanner>();
  ActiveScopePlanner& Planner(){if(!planner)planner=std::make_unique<ActiveScopePlanner>();return *planner;}
  void FastSetPrepared(uint64_t hash,uint64_t token){std::lock_guard<std::mutex> lock(fastIndexMutex);fastPreparedGroups[hash]=token;fastMisses.erase(hash);}
  void FastErasePrepared(uint64_t hash){std::lock_guard<std::mutex> lock(fastIndexMutex);fastPreparedGroups.erase(hash);}
  void FastEraseMiss(uint64_t hash){std::lock_guard<std::mutex> lock(fastIndexMutex);fastMisses.erase(hash);}
  void FastAddMiss(uint64_t hash){std::lock_guard<std::mutex> lock(fastIndexMutex);if(fastMisses.size()<ActiveScopePlanner::kMaxCacheEntries*2)fastMisses.insert(hash);}
  void FastAddUnresolvedFreeMiss(uint64_t hash,const Manifest& m){std::lock_guard<std::mutex> lock(fastIndexMutex);if(!m.HasUnresolvedTargets()&&fastMisses.size()<ActiveScopePlanner::kMaxCacheEntries*2)fastMisses.insert(hash);}
  void FastClearMisses(){std::lock_guard<std::mutex> lock(fastIndexMutex);fastMisses.clear();}
  void ReleasePlanner() noexcept {
    planner.reset();dependencyExpansions.Clear();
    std::lock_guard<std::mutex> lock(fastIndexMutex);fastMisses.clear();
  }
  EiemNativeGenerationIdentity::Names generationNames;
  std::map<uint64_t,uint64_t> vfsRoutes;
  std::map<Identity,LogicalDependencyBinding> logicalDependencies;
  std::map<std::string,EiemNativeStandaloneInput::Input> materialVariants;
  std::atomic<unsigned> activePreparations{0},waitingPreparations{0};
  std::atomic<uint64_t> activeRoot{0},activeKey{0};
  std::atomic<const char*> activePhase{nullptr};
  std::atomic<ULONGLONG> preparationStarted{0},watchdogReported{0};
  explicit SharedScope(std::shared_ptr<Manifest> value):serial(value->serial),manifest(std::move(value)),bundleNamespace(serial){
    if(manifest&&manifest->meshRoutes){
      std::lock_guard<std::mutex> lock(manifest->meshRoutes->mutex);
      auto& p=Planner();
      for(const auto& [bkey,cabs]:manifest->meshRoutes->bundleCabs){
        p.inspectedBundleDirectories.insert(bkey);
        for(const auto& cab:cabs)p.cabKeys.emplace(cab,bkey);
      }
    }
  }
};
struct SharedLoadRouteContext {
  void* manifest=nullptr;
  std::shared_ptr<SharedScope> shared;
  const EiemDemandSharedGraph::Input& input;
  void* proxy=nullptr;
  SharedLoadRouteContext* previous=nullptr;
};
struct SharedTreeMetadataContext {
  void* manifest=nullptr;
  void* proxy=nullptr;
  uint64_t alias=0,source=0;
  std::shared_ptr<SharedScope> shared;
  EiemDemandSharedGraph::Input input;
  SharedTreeMetadataContext* previous=nullptr;
};
// Inspection outcomes belong to the shared manifest, not a particular root
// request: several character/UI roots may reach the same native input.
template<class Inspect>bool InspectTargetInput(SharedScope& shared,uint64_t key,Inspect&& inspect){
 auto& p=shared.Planner();
 if(p.targetDiscoveryChecked.count(key)||p.targetDiscoveryBudgetFailures.count(key)||p.preparationFailures.count(key))return false;
 try{inspect();if(p.targetDiscoveryChecked.size()<SharedScope::ActiveScopePlanner::kMaxCacheEntries)p.targetDiscoveryChecked.insert(key);return true;}
 catch(const R::InspectionBudgetExceeded& error){
  p.targetDiscoveryBudgetFailures.insert(key);
  Log("[DEMAND-TARGET-DISCOVERY-GAP] bundle=%016llX reason=%s originalInputPreserved=1 failureCachedForManifest=1",key,error.what());
 }
 catch(const std::exception& error){Log("[DEMAND-TARGET-DISCOVERY-GAP] bundle=%016llX reason=%s originalInputPreserved=1",key,error.what());}
 return false;
}
void InvalidateTargetDiscoveryMisses(SharedScope& shared,const NativeMeshAddress& address){
 auto& p=shared.Planner();
 const auto mesh=CanonicalSerializedAssetReference({address.cab,address.object});
 std::vector<uint64_t> invalidated;
 for(auto it=p.targetDiscoveryMisses.begin();it!=p.targetDiscoveryMisses.end();){
  if(!it->second||it->second->count(mesh)){
    if(!p.preparationFailures.count(it->first))invalidated.push_back(it->first);
    it=p.targetDiscoveryMisses.erase(it);
  }
  else ++it;
 }
 if(!invalidated.empty()){
  std::lock_guard<std::mutex> lock(shared.fastIndexMutex);
  for(auto key:invalidated)shared.fastMisses.erase(key);
 }
}
// Only deterministic inspection failures are retained. Transient VFS/dependency
// failures remain retryable, and a new manifest/F10 owns a fresh outcome map.
bool RememberPreparationFailure(SharedScope& shared,uint64_t key,std::exception_ptr failure){
 try{std::rethrow_exception(failure);}
 catch(const R::InspectionBudgetExceeded&){}
 catch(const EiemNativeViewWriter::UnsupportedStorageFlags&){}
 catch(...){return false;}
 shared.Planner().preparationFailures.emplace(key,failure);shared.FastAddMiss(key);return true;
}
thread_local SharedLoadRouteContext* activeSharedLoadRoute=nullptr;
thread_local SharedTreeMetadataContext* activeSharedTreeMetadata=nullptr;
struct SharedLoadRouteScope {
  SharedLoadRouteContext value;
  SharedLoadRouteScope(void* manifest,std::shared_ptr<SharedScope> shared,const EiemDemandSharedGraph::Input& input,void* proxy=nullptr)
    :value{manifest,std::move(shared),input,proxy,activeSharedLoadRoute}{activeSharedLoadRoute=&value;}
  ~SharedLoadRouteScope(){activeSharedLoadRoute=value.previous;}
};
std::map<uint64_t,std::shared_ptr<SharedScope>> sharedScopes;
// An idle Unity frame must finish deferred clears even when no subsequent
// resource request reaches this scope. False keeps that frame path constant.
std::atomic<bool> sharedRetirementsPending{false};
struct SharedVfsRoute {std::weak_ptr<SharedScope> owner;uint64_t key=0;};
std::mutex sharedVfsRouteIndexMutex;
std::map<uint64_t,SharedVfsRoute> sharedVfsRouteIndex;
void PruneSharedLocked(){
  for(auto it=sharedScopes.begin();it!=sharedScopes.end();){
    // Own the scope until both lock guards have released its mutexes. Erasing
    // the map's last shared_ptr while merely referring to it destroys locked
    // mutexes and leaves their guards pointing at freed memory.
    const auto shared=it->second;auto current=manifests.find(shared->manifest->object.Get());
    const bool selected=current!=manifests.end()&&current->second==shared->manifest;
    if(selected||shared->activePreparations.load()||shared->waitingPreparations.load()){++it;continue;}
    std::unique_lock<std::mutex> preparation(shared->preparation,std::try_to_lock);
    if(!preparation.owns_lock()){++it;continue;}
    std::lock_guard<std::mutex> lifetime(shared->lifetimeMutex);
    bool nativeLease=false;for(const auto& row:requests)nativeLease|=row.second.generation==shared->manifest&&row.second.weak.Get();
    for(const auto& row:bundles)nativeLease|=row.second.generation==shared->manifest&&row.second.weak.Get();
    if(nativeLease||!shared->activeAuthorProxies.empty()||!shared->effectRoots.empty()){
      // Superseded scope pinned only by a lingering native lease: immediately
      // release heavy discovery/VFS planning caches while keeping active Views intact.
      if(shared->planner)shared->ReleasePlanner();
      ++it;continue;
    }
    {std::lock_guard<std::mutex> routes(sharedVfsRouteIndexMutex);
      for(auto route=sharedVfsRouteIndex.begin();route!=sharedVfsRouteIndex.end();){
        auto owner=route->second.owner.lock();
        if(!owner||owner==shared)route=sharedVfsRouteIndex.erase(route);else ++route;
      }}
    registry.RetireScope(shared->serial);it=sharedScopes.erase(it);
  }
}
uint64_t SharedVfsHash(const std::string& name);
std::shared_ptr<SharedScope> SharedFor(const std::shared_ptr<Manifest>& state){
  std::lock_guard<std::mutex> lock(mutex);
  auto& value=sharedScopes[state->serial];if(!value)value=std::make_shared<SharedScope>(state);return value;
}
std::shared_ptr<SharedScope> ExistingShared(void* manifest){
  std::lock_guard<std::mutex> lock(mutex);auto state=manifests.find(manifest);if(state==manifests.end()||state->second->object.Get()!=manifest)return {};
  auto found=sharedScopes.find(state->second->serial);return found==sharedScopes.end()?nullptr:found->second;
}
// Synthetic keys contain the manifest serial. Route old in-flight requests to
// their own graph after F10, rather than looking only in the newest graph.
std::shared_ptr<SharedScope> ExistingShared(void* manifest,uint64_t key){
  std::shared_ptr<SharedScope> current;
  std::vector<std::shared_ptr<SharedScope>> candidates;
  {std::lock_guard<std::mutex> lock(mutex);auto state=manifests.find(manifest);
    if(state!=manifests.end()&&state->second->object.Get()==manifest){
      auto found=sharedScopes.find(state->second->serial);
      if(found!=sharedScopes.end())current=found->second;
    }
    if(sharedScopes.size()<=size_t(bool(current)))return current;
    for(const auto& row:sharedScopes)if(row.second!=current&&row.second->manifest->object.Get()==manifest)
      candidates.push_back(row.second);}
  if(current&&current->graph.Contains(key))return current;
  for(const auto& candidate:candidates)if(candidate->graph.Contains(key))return candidate;
  return current||candidates.empty()?current:candidates.front();
}
std::shared_ptr<Manifest> ManifestForScope(uint64_t serial){
  std::lock_guard<std::mutex> lock(mutex);auto found=scopes.find(serial);return found==scopes.end()?nullptr:found->second.lock();
}
std::shared_ptr<Manifest> FallbackManifestForMaterialSwitch(const std::string& mod,const std::string& material){
  auto hasMaterial=[&](const std::shared_ptr<Manifest>& candidate){
    if(!candidate||!candidate->object.Get()||!candidate->catalog)return false;
    auto author=candidate->catalog->authors.find(mod);
    return author!=candidate->catalog->authors.end()&&author->second&&author->second->catalog&&
           author->second->catalog->HasResource(material);
  };
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  auto latest=std::atomic_load(&installedGeneration);
#endif
  void* refreshTarget=nullptr;
  uint64_t refreshSerial=0;
  std::shared_ptr<Manifest> bestLatest;
  uint64_t bestLatestSerial=0;
  std::shared_ptr<Manifest> fallback;
  uint64_t bestFallbackSerial=0;
  {
    std::lock_guard<std::mutex> lock(mutex);
    for(const auto& row:manifests){
      auto& candidate=row.second;
      if(!candidate||!candidate->object.Get())continue;
      if(!refreshTarget||candidate->serial>=refreshSerial){
        refreshTarget=candidate->object.Get();
        refreshSerial=candidate->serial;
      }
      if(hasMaterial(candidate)){
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
        if(!latest||candidate->catalog==latest){
          if(!bestLatest||candidate->serial>=bestLatestSerial){
            bestLatest=candidate;
            bestLatestSerial=candidate->serial;
          }
        }else if(!fallback||candidate->serial>=bestFallbackSerial){
          fallback=candidate;
          bestFallbackSerial=candidate->serial;
        }
#else
        if(!bestLatest||candidate->serial>=bestLatestSerial){
          bestLatest=candidate;
          bestLatestSerial=candidate->serial;
        }
#endif
      }
    }
  }
  if(bestLatest)return bestLatest;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  if(refreshTarget&&latest){
    try {
      auto refreshed=Current(refreshTarget);
      if(hasMaterial(refreshed))return refreshed;
    }catch(...){}
  }
#endif
  return fallback;
}
bool SharedInputByVfsHash(uint64_t hash,std::shared_ptr<SharedScope>& owner,EiemDemandSharedGraph::Input& input){
  uint64_t key=0;{std::lock_guard<std::mutex> lock(sharedVfsRouteIndexMutex);auto found=sharedVfsRouteIndex.find(hash);
    if(found==sharedVfsRouteIndex.end())return false;owner=found->second.owner.lock();key=found->second.key;
    if(!owner){sharedVfsRouteIndex.erase(found);return false;}}
  return owner->graph.Find(key,input);
}
bool SharedInputByName(const std::string& name,std::shared_ptr<SharedScope>& owner,EiemDemandSharedGraph::Input& input){
  if(name.rfind("eff/",0)!=0)return false;const auto hash=SharedVfsHash(name);
  return SharedInputByVfsHash(hash,owner,input)&&EiemDemandGenerationRoutes::NameEquals(input.name,name);
}
bool SharedSyntheticPath(void* path)noexcept{
  static constexpr wchar_t fullPrefix[]=L"data/bundles/windows/eff/";
  static constexpr wchar_t barePrefix[]=L"eff/";
  __try{
    if(!path)return false;auto length=*reinterpret_cast<const int32_t*>(static_cast<const char*>(path)+16);
    constexpr size_t fullCount=sizeof(fullPrefix)/sizeof(fullPrefix[0])-1;
    constexpr size_t bareCount=sizeof(barePrefix)/sizeof(barePrefix[0])-1;
    if(length<int32_t(bareCount))return false;
    auto chars=reinterpret_cast<const wchar_t*>(static_cast<const char*>(path)+20);
    auto fold=[](wchar_t v) noexcept -> wchar_t {return (v>=L'A'&&v<=L'Z')?wchar_t(v+(L'a'-L'A')):v;};
    if(fold(chars[0])==L'e'&&fold(chars[1])==L'f'&&fold(chars[2])==L'f'&&chars[3]==L'/')return true;
    if(length<int32_t(fullCount))return false;
    // Reject standard game "Data/Bundles/Windows/<hash>" on char 21 before comparing chars 0..20!
    if(fold(chars[21])!=L'e'||fold(chars[22])!=L'f'||fold(chars[23])!=L'f'||chars[24]!=L'/')return false;
    for(size_t i=0;i<21;++i){if(fold(chars[i])!=fullPrefix[i])return false;}
    return true;
  }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
struct SharedApi {
  void *vfsInstance=nullptr,*vfsQuery=nullptr,*vfsPhysical=nullptr,*vfsEncrypted=nullptr;
  size_t infoSize=0,offset=0,length=0,offsetWidth=0,lengthWidth=0;
  void *unsafeFromString=nullptr,*categoryInfo=nullptr,*proxyHashField=nullptr;
  void *proxyAssetBundleField=nullptr,*proxyLoadRequestField=nullptr;
  void *proxyLoadingOperationField=nullptr,*proxyLoadingGroupField=nullptr;
  void *operationBundleProxyField=nullptr;
  size_t operationBundleHashNameOffset=0,operationBundleProxyOffset=0;
  void *proxyBundleFlag=nullptr,*proxyIsLoading=nullptr,*proxyIsSuccessToLoad=nullptr;
  void *proxyIsFailedToLoad=nullptr,*proxyHasErrorOrUnloaded=nullptr;
  void *proxyFinishWithBundle=nullptr;
  void *managerTryGetBundleProxy=nullptr,*proxyRetainBundleRef=nullptr,*proxyReleaseBundleRef=nullptr,*reverseInfo=nullptr;
  void *proxyLookupInfo=nullptr,*treeSyncInfo=nullptr;
  void *materialTree=nullptr,*operationGroup=nullptr,*dependenciesReady=nullptr;
  Ref switchMaterialType;
} sharedApi;
bool IsBundleKeyFieldType(const std::string& type){
  return type=="System.Int64"||type=="System.UInt64";
}
std::atomic<unsigned> sharedTreeMetadataRoutes{0};
struct SharedTreeMetadataScope {
  SharedTreeMetadataContext value;
  uint64_t previousKey=0;
  bool active=false;
  SharedTreeMetadataScope(void* manifest,void* proxy,const std::shared_ptr<SharedScope>& shared,
      const EiemDemandSharedGraph::Input& input){
    const auto nativeKey=input.NativeMetadataKey();
    if(!manifest||!proxy||!shared||!input.key||!nativeKey||input.key==nativeKey||
        !sharedApi.proxyHashField||!il2cpp_field_get_value||!il2cpp_field_set_value)return;
    il2cpp_field_get_value(proxy,sharedApi.proxyHashField,&previousKey);
    if(previousKey!=input.key)return;
    // The native tree builder resolves Bundle metadata from BundleProxy.hashName.
    // Present this request's current game key only while that synchronous tree
    // is assembled; keep the EFF generation alias for proxy state and async IO.
    value={manifest,proxy,input.key,nativeKey,shared,input,activeSharedTreeMetadata};
    auto source=nativeKey;
    il2cpp_field_set_value(proxy,sharedApi.proxyHashField,&source);
    activeSharedTreeMetadata=&value;active=true;
    auto sequence=++sharedTreeMetadataRoutes;
    if(sequence<=128)Log("[DEMAND-SHARED-METADATA-ROUTE] alias=%016llX source=%016llX name=%s manifest=%p proxy=%p",
      input.key,nativeKey,input.name.c_str(),manifest,proxy);
  }
  ~SharedTreeMetadataScope(){
    if(!active)return;
    il2cpp_field_set_value(value.proxy,sharedApi.proxyHashField,&previousKey);
    activeSharedTreeMetadata=value.previous;
  }
};
struct SharedOperationBundleKeyScope {
  void* operation=nullptr;
  size_t offset=0;
  uint64_t previous=0;
  bool active=false;
  SharedOperationBundleKeyScope(void* value,size_t fieldOffset,uint64_t source,uint64_t alias)
      :operation(value),offset(fieldOffset),previous(source),active(value&&source!=alias){
    if(active)memcpy(static_cast<uint8_t*>(operation)+offset,&alias,sizeof(alias));
  }
  ~SharedOperationBundleKeyScope(){
    if(active)memcpy(static_cast<uint8_t*>(operation)+offset,&previous,sizeof(previous));
  }
};
using SharedNameFn=void*(*)(void*,uint64_t,void*);
using SharedIntFn=int32_t(*)(void*,uint64_t,void*);
using SharedCategoryFn=uint8_t(*)(void*,uint64_t,void*);
using SharedLoadFn=void*(*)(void*,void*);
using SharedVfsQueryFn=uint8_t(*)(void*,void*,void*,void*);
SharedNameFn originalSharedName=nullptr,originalSharedUnsafe=nullptr;
SharedIntFn originalSharedFlags=nullptr;
SharedCategoryFn originalSharedCategory=nullptr;
StartupDependencies::Query originalSharedReverse=nullptr;
SharedLoadFn originalSharedLoad=nullptr,originalSharedLoadAsync=nullptr;
SharedVfsQueryFn originalSharedVfsQuery=nullptr;
using SharedProxyLookupFn=void*(*)(void*,uint64_t,bool,void*);
using SharedDependencyReadyFn=bool(*)(void*,void*);
using SharedPriorityAssetBundleFn=void(*)(void*,void*,int64_t,void*);
SharedProxyLookupFn originalSharedProxyLookup=nullptr;
SharedDependencyReadyFn originalSharedDependencyReady=nullptr;
SharedPriorityAssetBundleFn originalSharedPriorityAssetBundle=nullptr;
using SharedUnloadDependenciesFn=void(*)(void*,void*,void*);
SharedUnloadDependenciesFn originalSharedUnloadDependencies=nullptr;
using RetainBundleRefFn=void(*)(void*,void*,void*);
RetainBundleRefFn originalRetainBundleRef=nullptr;
// IL2CPP instance-method trampolines carry a trailing MethodInfo*; forward it unchanged.
using ProxyLoadFn=uint8_t(*)(void*,void*);
using ProxyImmediateFn=void(*)(void*,void*);
ProxyLoadFn originalSharedProxyLoadSync=nullptr,originalSharedProxyLoadAsync=nullptr;
ProxyImmediateFn originalSharedProxyLoadImmediate=nullptr,originalSharedProxyUpdateLoading=nullptr;
std::atomic<unsigned> sharedProxyObservations{0},sharedDependencyWaitObservations{0};
std::atomic<uint64_t> sharedDependencyQueries{0},sharedQueueCalls{0},sharedQueueAppends{0},sharedQueueRelevant{0};
std::atomic<uint64_t> sharedQueueCacheHits{0},sharedQueueCacheMisses{0},sharedQueueExpandCalls{0};
std::atomic<uint64_t> sharedNativeCacheHits{0},sharedNativeCacheMisses{0},sharedReadyCalls{0};
std::atomic<uint64_t> sharedReadyTrueCalls{0},sharedReadyFalseCalls{0};
std::atomic<uint64_t> sharedAssetTreeCalls{0},sharedLoadAttempts{0},sharedLoadMatches{0};
std::atomic<uint64_t> sharedLoadSubmits{0},sharedLoadCompletions{0},sharedLoadFailures{0},sharedPendingLoads{0};
std::atomic<uint64_t> sharedProxyFallbackLoads{0};
std::atomic<uint64_t> sharedVfsRouteMatches{0};
std::atomic<uint64_t> sharedVfsInfoAliases{0};
struct TextureMemoryApi {
  void* active=nullptr;
  void* budget=nullptr;
  void* current=nullptr;
  void* desired=nullptr;
  void* target=nullptr;
  void* nonStreaming=nullptr;
  void* texture2dClass=nullptr;
  void* streaming=nullptr;
  void* loadedMip=nullptr;
  void* desiredMip=nullptr;
} textureMemoryApi;
std::atomic<uint64_t> sharedVfsInfoObservations{0};
std::atomic<unsigned> sharedVfsInfoNameMisses{0};
std::atomic<uint64_t> sharedLoadTreeMatches{0},sharedFlagQueries{0},sharedCategoryQueries{0};
std::atomic<uint64_t> sharedQueueFastRejects{0},sharedProxyLoadObservations{0};
std::atomic<uint64_t> sharedProxyPumpObservations{0},sharedProxyRetireObservations{0};
std::atomic<unsigned> sharedAssetTreeObservations{0};
std::atomic<unsigned> sharedPrefabPreflightObservations{0};
std::atomic<unsigned> sharedPriorityObservations{0};
std::mutex sharedQueryLogMutex;
std::set<std::pair<uint64_t,bool>> sharedDependencyLogged,sharedQueueLogged;
using TreeSyncFn=void(*)(void*,void*,void*,int32_t,void*);
using TreeFn=void(*)(void*,void*,void*,int32_t,int32_t,bool,int32_t,void*);
using AssetTreeFn=void*(*)(void*,void*,int32_t,bool,int32_t,void*);
TreeSyncFn originalTreeSync=nullptr;TreeFn originalTree=nullptr;AssetTreeFn originalAssetTree=nullptr;
using OperationUpdateFn=void(*)(void*,void*,void*);
OperationUpdateFn originalSharedOperationUpdate=nullptr;
std::atomic<uint64_t> sharedOperationUpdateCalls{0};
std::atomic<unsigned> sharedTreeRawObservations{0},sharedTreeScopeMisses{0},sharedPathMissEvents{0};
std::atomic<bool> sharedTreeRawArmed{false};
std::atomic<unsigned> sharedIdentityEvents{0};
std::atomic<bool> sharedInputsEnabled{false};
void MarkSharedProxyActive(const std::shared_ptr<SharedScope>&,uint64_t);
void QueueSharedRetire(const std::shared_ptr<SharedScope>&,uint64_t);
bool PublishedRootAlias(const SharedScope& shared,uint64_t source,uint64_t& alias){
  uint64_t candidate=0;
  if(!shared.bundleNamespace.Alias(source,candidate)||!shared.graph.Contains(candidate))return false;
  alias=candidate;return true;
}
bool SharedInput(void* manifest,uint64_t hash,EiemDemandSharedGraph::Input& input){
  if(!sharedInputsEnabled.load(std::memory_order_acquire))return false;
  auto* route=activeSharedTreeMetadata;
  if(route&&route->manifest==manifest&&route->source==hash&&route->shared&&
      route->shared->manifest->object.Get()==manifest&&route->shared->graph.Find(route->alias,input)&&
      input.NativeMetadataKey()==route->source)return true;
  if(!sharedKeyFilter.MayContain(hash))return false;
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandLookup);
  auto shared=ExistingShared(manifest,hash);return performance.hit=shared&&shared->graph.Find(hash,input);
}
void* SharedName(void* manifest,uint64_t hash,void* info){
  try{
    EiemDemandSharedGraph::Input input;
    if(!SharedInput(manifest,hash,input))return originalSharedName(manifest,hash,info);
    if(++sharedIdentityEvents<=64)Log("[DEMAND-SHARED-IDENTITY] key=%016llX name=%s boundary=string",hash,input.name.c_str());
    return il2cpp_string_new(input.name.c_str());
  }catch(const std::exception& e){
    Log("[DEMAND-SHARED-GAP] phase=name key=%016llX reason=%s",hash,e.what());
    return originalSharedName(manifest,hash,info);
  }catch(...){
    return originalSharedName(manifest,hash,info);
  }
}
void* SharedUnsafe(void* manifest,uint64_t hash,void* info){
  try{
    EiemDemandSharedGraph::Input input;
    if(!SharedInput(manifest,hash,input))return originalSharedUnsafe(manifest,hash,info);
    if(++sharedIdentityEvents<=64)Log("[DEMAND-SHARED-IDENTITY] key=%016llX name=%s boundary=unsafe-string",hash,input.name.c_str());
    auto label=Ref::Make(il2cpp_string_new(input.name.c_str()),false);void* args[]={label.Get()};return Call(sharedApi.unsafeFromString,nullptr,args);
  }catch(const std::exception& e){
    Log("[DEMAND-SHARED-GAP] phase=unsafe-name key=%016llX reason=%s",hash,e.what());
    return originalSharedUnsafe(manifest,hash,info);
  }catch(...){
    return originalSharedUnsafe(manifest,hash,info);
  }
}
int32_t SharedFlags(void* manifest,uint64_t hash,void* info){
  try{
    EiemDemandSharedGraph::Input input;
    if(!SharedInput(manifest,hash,input))return originalSharedFlags(manifest,hash,info);
    ++sharedFlagQueries;auto sequence=sharedFlagQueries.load();if(sequence<=16){auto sourceFlags=originalSharedFlags(manifest,input.categorySource,info);
      Log("[DEMAND-SHARED-METADATA] key=%016llX name=%s flags=0 source=%016llX sourceFlags=%d",hash,input.name.c_str(),input.categorySource,sourceFlags);}
    return 0;
  }catch(const std::exception& e){
    Log("[DEMAND-SHARED-GAP] phase=flags key=%016llX reason=%s",hash,e.what());
    return originalSharedFlags(manifest,hash,info);
  }catch(...){
    return originalSharedFlags(manifest,hash,info);
  }
}
uint8_t SharedCategory(void* manifest,uint64_t hash,void* info){
  try{
    EiemDemandSharedGraph::Input input;
    if(!SharedInput(manifest,hash,input))return originalSharedCategory(manifest,hash,info);
    ++sharedCategoryQueries;return originalSharedCategory(manifest,input.categorySource,info);
  }catch(const std::exception& e){
    Log("[DEMAND-SHARED-GAP] phase=category key=%016llX reason=%s",hash,e.what());
    return originalSharedCategory(manifest,hash,info);
  }catch(...){
    return originalSharedCategory(manifest,hash,info);
  }
}
std::vector<uint64_t> NativeDependencies(void* manifest,uint64_t hash,void* prototype,bool& complete,bool useHeapList=false){
  auto list=(useHeapList&&StartupDependencies::CanNewHeapList())
      ?StartupDependencies::NewHeapList()
      :(prototype?StartupDependencies::NewList(prototype):StartupDependencies::NewListForManifest(manifest));
  complete=StartupDependencies::originalAll(manifest,hash,list.Get(),StartupDependencies::api.allInfo);
  auto result=StartupDependencies::ReadList(list.Get());result.erase(std::remove(result.begin(),result.end(),hash),result.end());return result;
}
std::vector<uint64_t> SharedAdded(const std::shared_ptr<SharedScope>& shared,void* manifest,uint64_t hash,const std::vector<uint64_t>& before,bool direct,void* prototype,
    const SharedDependencySelection* selection=nullptr){
  auto project=[&](std::vector<uint64_t> keys,bool retainedOnly=false){
    if(!selection)return keys;
    std::vector<uint64_t> actual;actual.reserve(keys.size());
    for(auto key:keys){
      uint64_t source=key;shared->bundleNamespace.Source(key,source);
      auto found=selection->keys.find(source);
      if(found==selection->keys.end()){
        if(!retainedOnly)actual.push_back(key);
      }
      else actual.insert(actual.end(),found->second.begin(),found->second.end());
    }
    return actual;
  };
  auto edges=[&](uint64_t key){
    // A retained original proxy has no EFF-only children. A later prepare
    // may publish graph edges under its source key for a different proxy.
    if(selection&&key!=hash&&selection->keys.count(key)&&!shared->graph.Contains(key))return std::vector<uint64_t>{};
    return project(shared->graph.Edges(key),true);
  };
  auto native=[&](uint64_t key){std::vector<uint64_t> cached;if(shared->graph.Native(key,cached)){++sharedNativeCacheHits;return project(std::move(cached));}
    EiemDemandSharedGraph::Input input;if(shared->graph.Find(key,input))return std::vector<uint64_t>{};
    ++sharedNativeCacheMisses;bool complete=false;auto resolved=NativeDependencies(manifest,key,prototype,complete);
    if(complete)shared->graph.CacheNative(key,resolved);return project(std::move(resolved));};
  // A synthetic Bundle is absent from the game's manifest. Its native
  // dependency list must be supplied here, including generation aliases.
  std::vector<uint64_t> inherited,seed=before,added;EiemDemandSharedGraph::Input input;
  if(shared->graph.Find(hash,input)&&input.versionedRoot){
    auto aliasIfAllowed=[&](uint64_t& key){
      if(input.generationIsolated&&!input.isolatedNativeSources.count(key))return;
      uint64_t alias=0;if(PublishedRootAlias(*shared,key,alias))key=alias;
    };
    if(direct){
      auto list=prototype?StartupDependencies::NewList(prototype):StartupDependencies::NewListForManifest(manifest);
      StartupDependencies::originalDirect(manifest,input.categorySource,list.Get(),StartupDependencies::api.directInfo);
      inherited=StartupDependencies::ReadList(list.Get());
      for(auto& key:inherited)aliasIfAllowed(key);
    }else{
      shared->graph.Native(hash,inherited);
      if(!selection)for(auto& key:inherited)aliasIfAllowed(key);
    }
  }
  inherited=project(std::move(inherited));
  std::set<uint64_t> seen(before.begin(),before.end());seen.insert(hash);
  for(auto key:inherited)if(seen.insert(key).second){seed.push_back(key);added.push_back(key);}
  auto expanded=EiemBundleDependencies::Added(hash,seed,direct,edges,native);
  added.insert(added.end(),expanded.begin(),expanded.end());return added;
}
uint64_t SharedVfsPathHash(const std::string& value){
  auto path=FullResourceReload::Path(value);uint64_t hash=0;
  il2cpp_field_get_value(path.Get(),FullResourceReload::api.pathHashField,&hash);
  Require(hash,"shared native VFS path hash is zero: "+value);return hash;
}
uint64_t SharedVfsHash(const std::string& name){
  return SharedVfsPathHash("Data/Bundles/Windows/"+name);
}
} } // namespace Entry::DemandLoadingProbe
#include "eiem_entry_demand_bundle_handoff.h"
namespace Entry { namespace DemandLoadingProbe {
const std::string& SharedInputFileIdentity(const EiemDemandSharedGraph::Input& input){
  return input.generationIsolated?input.name:input.cab;
}
bool DeliverSharedRequest(void* proxy,uint64_t hash,void* request,void* bundle);
NativeBundle::Handoff SharedHandoff(const EiemDemandSharedGraph::Input& input){
  const auto* route=activeSharedLoadRoute;
  if(!route||!route->proxy||route->input.key!=input.key)return {};
  try{
    return [target=Ref::Make(route->proxy,true),key=input.key](void* completedRequest,void* completedBundle){
      return DeliverSharedRequest(target.Get(),key,completedRequest,completedBundle);
    };
  }catch(const std::exception& e){Log("[DEMAND-SHARED-HANDOFF-GAP] phase=watch key=%016llX reason=%s",input.key,e.what());}
  return {};
}
// Report the actual post-limit DDS range. This is encoded payload size,
// not an estimate of the driver's allocations or the game's total VRAM.
bool WarnLargeSingleMip(uint64_t key,const EiemDdsTexture::Layout& layout) noexcept {
  if(layout.mips!=1||layout.bytes<32u*1024u*1024u)return false;
  // Bound both memory use and output across reloads. A repeated load of
  // the same shared texture should not flood the ordinary diagnostics.
  static std::array<uint64_t,64> seen{};
  static size_t used=0;
  try{
    std::lock_guard<std::mutex> lock(sharedQueryLogMutex);
    if(used==seen.size()||std::find(seen.begin(),seen.begin()+used,key)!=seen.begin()+used)return false;
    seen[used++]=key;
    return true;
  }catch(...){return false;}
}
void* SubmitSharedInput(const EiemDemandSharedGraph::Input& input,uint32_t crc,bool asynchronous,const char* boundary){
  auto started=std::chrono::steady_clock::now();if(asynchronous)++sharedPendingLoads;
#if defined(EIEM_SCRIPT_BINDING_PROBE)
  EiemScriptBindingProbe::Input(0,input.key,input.cab.c_str(),false,input.versionedRoot);
#endif
  try{const auto retired=RetirePreviousSharedInput(input);RememberNativeCabAliases(input);
    // A cached root can outlive its previous observation token.
    const auto record=input.observationScope?registry.Find(input.observationScope,input.categorySource):Q::Record{};
    const auto token=record.name==input.cab?record.token:0;
    auto completed=[key=input.key,cab=input.cab,token,started,asynchronous,boundary=std::string(boundary)](void* bundle){
      Submitted(token,bundle,false);
      if(asynchronous)--sharedPendingLoads;++sharedLoadCompletions;if(!bundle)++sharedLoadFailures;
#if defined(EIEM_SCRIPT_BINDING_PROBE)
      EiemScriptBindingProbe::Input(2,key,cab.c_str(),bundle!=nullptr);
#endif
      Log(bundle ? "[DEMAND-SHARED-COMPLETE] route=%s key=%016llX cab=%s async=%d bundle=%p elapsedMs=%.3f" :
                   "[DEMAND-SHARED-COMPLETE-FAIL] route=%s key=%016llX cab=%s async=%d bundle=%p elapsedMs=%.3f",
        boundary.c_str(),key,cab.c_str(),int(asynchronous),bundle,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count());
    };
    auto result=NativeBundle::LoadView(input.view,crc,asynchronous,asynchronous?std::move(completed):std::function<void(void*)>{},
      SharedInputFileIdentity(input),asynchronous?SharedHandoff(input):NativeBundle::Handoff{});
    if(!result){if(asynchronous)--sharedPendingLoads;++sharedLoadFailures;}
    else{
      ++sharedLoadSubmits;
      if(asynchronous)Submitted(token,result,true);
      else completed(result);
    }
#if defined(EIEM_SCRIPT_BINDING_PROBE)
    EiemScriptBindingProbe::Input(1,input.key,input.cab.c_str(),result!=nullptr);
#endif
    Log(result ? "[DEMAND-SHARED-SUBMIT] route=%s key=%016llX cab=%s async=%d crc=%u result=%p inputBytes=%zu priorGenerationBundlesRetired=%zu gameProxyOwnsRequest=1" :
                 "[DEMAND-SHARED-SUBMIT-FAIL] route=%s key=%016llX cab=%s async=%d crc=%u result=%p inputBytes=%zu priorGenerationBundlesRetired=%zu gameProxyOwnsRequest=1",
      boundary,input.key,input.cab.c_str(),int(asynchronous),crc,result,input.view?input.view->Size():0,retired);
    if(result&&input.texture){
      const auto& texture=*input.texture;
      const auto& layout=texture.replacement;
      if(WarnLargeSingleMip(input.key,layout))
        Log("[MOD-DDS-WARNING] key=%016llX texture=%s width=%u height=%u encodedBytes=%zu mips=1 streamingLayout=0 reason=largeSingleMip",
          input.key,texture.declaration.id.c_str(),layout.width,layout.height,layout.bytes);
      if(settings.Get().detailedDiagnostics)Log("[MOD-DDS-NATIVE] key=%016llX texture=%s width=%u height=%u mips=%u encodedBytes=%zu streamingLayout=%d",
        input.key,texture.declaration.id.c_str(),layout.width,layout.height,layout.mips,layout.bytes,int(texture.nativeMipStreaming));
    }
    return result;
  }catch(const std::exception& e){if(asynchronous)--sharedPendingLoads;++sharedLoadFailures;++gaps;
    Log("[DEMAND-SHARED-GAP] phase=submit route=%s key=%016llX reason=%s",boundary,input.key,e.what());return nullptr;}
}
bool SharedVfsLoad(uint64_t vfsHash,uint32_t crc,bool asynchronous,void*& result)noexcept{
  result=nullptr;if(!sharedInputsEnabled.load(std::memory_order_acquire))return false;
  if(!activeSharedLoadRoute&&!vfsHashFilter.MayContain(vfsHash)&&!nativeCabAliasesPresent.load(std::memory_order_relaxed))return false;
  try{std::shared_ptr<SharedScope> shared;EiemDemandSharedGraph::Input input;
    if(activeSharedLoadRoute&&activeSharedLoadRoute->shared&&activeSharedLoadRoute->input.key){
      uint64_t route=0;{std::lock_guard<std::mutex> lock(activeSharedLoadRoute->shared->vfsRouteMutex);
        auto found=activeSharedLoadRoute->shared->vfsRoutes.find(vfsHash);
        if(found!=activeSharedLoadRoute->shared->vfsRoutes.end())route=found->second;}
      if(route==activeSharedLoadRoute->input.key){shared=activeSharedLoadRoute->shared;input=activeSharedLoadRoute->input;}
    }
    if(!shared&&!SharedInputByVfsHash(vfsHash,shared,input)){RetireSyntheticForNativeVfs(vfsHash);return false;}
    if(!input.view){RetireSyntheticForNativeVfs(vfsHash);return false;}
    ++sharedVfsRouteMatches;auto sequence=sharedVfsRouteMatches.load();if(sequence<=64)
      Log("[DEMAND-SHARED-VFS-ROUTE] hash=%016llX key=%016llX name=%s async=%d crc=%u inputBytes=%zu gameBundleProxy=1",
        vfsHash,input.key,input.name.c_str(),int(asynchronous),crc,input.view->Size());
    // A matched failure stays a failed game load. Falling through here would
    // silently load the original bytes into an already selected Mod graph.
    ++sharedLoadAttempts;++sharedLoadMatches;result=SubmitSharedInput(input,crc,asynchronous,"vfs-load");return true;
  }catch(const std::exception& e){++gaps;Log("[DEMAND-SHARED-GAP] phase=vfs-route hash=%016llX reason=%s originalFallbackBlocked=1",vfsHash,e.what());return true;}
   catch(...){++gaps;Log("[DEMAND-SHARED-GAP] phase=vfs-route hash=%016llX reason=unknown originalFallbackBlocked=1",vfsHash);return true;}
}
uint8_t SharedVfsGetFileInfo(void* self,void* path,void* info,void* methodInfo){
  auto found=originalSharedVfsQuery(self,path,info,methodInfo);
  if(!sharedInputsEnabled.load(std::memory_order_acquire)||!path||!info||!vfsHashFilter.HasAny()||
     (found&&!settings.DetailedDiagnostics()))return found;
  if(!SharedSyntheticPath(path))return found;
  try{auto name=Q::Name(String(path));const std::string prefix="data/bundles/windows/";auto at=name.find(prefix);
    if(at!=std::string::npos)name.erase(0,at+prefix.size());
    if(name.rfind("eff/",0)!=0)return found;
    std::shared_ptr<SharedScope> owner;EiemDemandSharedGraph::Input input;
    if(!SharedInputByName(name,owner,input)){auto sequence=++sharedVfsInfoNameMisses;if(sequence<=32)
        Log("[DEMAND-SHARED-VFS-INFO-MISS] path=%s originalFound=%d",name.c_str(),int(found));return found;}
    const auto vfsHash=SharedVfsHash(input.name);
    {std::lock_guard<std::mutex> lock(owner->vfsRouteMutex);auto route=owner->vfsRoutes.find(vfsHash);
      if(route==owner->vfsRoutes.end()||route->second!=input.key)return found;}
    if(found){auto sequence=++sharedVfsInfoObservations;if(sequence<=32)
        Log("[DEMAND-SHARED-VFS-INFO-PRESENT] name=%s key=%016llX originalFound=1",name.c_str(),input.key);
      return found;}
    auto manifest=ManifestForScope(owner->serial);if(!manifest){
      Log("[DEMAND-SHARED-GAP] phase=vfs-info-alias name=%s key=%016llX reason=manifest-scope-expired",name.c_str(),input.key);return found;}
    auto sourceKey=input.categorySource;void* args[]={&sourceKey};
    auto sourceName=String(RuntimeShapes::Call(StartupDependencies::api.bundleName,manifest->object.Get(),args));
    auto sourcePath=Ref::Make(il2cpp_string_new(("Data/Bundles/Windows/"+sourceName).c_str()),false);
    Bytes sourceInfo(sharedApi.infoSize);auto sourceFound=originalSharedVfsQuery(self,sourcePath.Get(),sourceInfo.data(),methodInfo);
    if(!sourceFound){Log("[DEMAND-SHARED-GAP] phase=vfs-info-alias name=%s source=%s reason=native-root-file-info-missing",name.c_str(),sourceName.c_str());return found;}
    uint64_t sourceOffset=0,sourceLength=0;
    memcpy(&sourceOffset,sourceInfo.data()+sharedApi.offset,sharedApi.offsetWidth);
    memcpy(&sourceLength,sourceInfo.data()+sharedApi.length,sharedApi.lengthWidth);
    memcpy(info,sourceInfo.data(),sharedApi.infoSize);auto sequence=++sharedVfsInfoAliases;
    if(sequence<=64)Log("[DEMAND-SHARED-VFS-INFO-ALIAS] name=%s root=%s key=%016llX offset=%llu length=%llu queryOnly=1 resourceBytesRead=0",
      name.c_str(),sourceName.c_str(),input.key,(unsigned long long)sourceOffset,(unsigned long long)sourceLength);
    return 1;
  }catch(const std::exception& e){++gaps;Log("[DEMAND-SHARED-GAP] phase=vfs-info-alias reason=%s",e.what());return found;}
}
struct SharedDependencyRetainScope {
  static thread_local SharedDependencyRetainScope* current;
  SharedDependencyRetainScope* previous=current;
  void* parent;
  const std::shared_ptr<SharedScope>& owner;
  uint64_t key;
  struct Child {void* proxy;uint64_t key,source;};
  std::map<void*,std::vector<Child>> observed;
  std::map<uint64_t,uint64_t> routedSources;
  std::shared_ptr<const SharedDependencySelection> bound;
  void* manager=nullptr;
  void* manifest=nullptr;
  bool track=false;
  bool restrictAliases=false;
  std::set<uint64_t> allowedAliases;
  void* EnsureManifest() noexcept {
    if(!manifest&&manager&&StartupDependencies::api.managerManifest){
      try{manifest=Call(StartupDependencies::api.managerManifest,manager);}catch(...){}
    }
    return manifest;
  }
  SharedDependencyRetainScope(void* proxy,const std::shared_ptr<SharedScope>& state,uint64_t hash,void* manifestVal=nullptr,void* managerVal=nullptr)
    :parent(proxy),owner(state),key(hash),manager(managerVal),manifest(owner?owner->manifest->object.Get():manifestVal){
    if(!parent||!key)return;
    if(!owner){
      if(!sharedInputsEnabled.load(std::memory_order_acquire))return;
      const bool mayBindOrAlias=manifest!=nullptr||
          aliasSourceFilter.HasAny()||
          hasNativeDependencyBindings.load(std::memory_order_acquire);
      if(!mayBindOrAlias)return;
    }
    bound=owner?Read(owner,key):NativeDependencySelection(parent,key,true);
    if(owner){
      EiemDemandSharedGraph::Input ownInput;
      if(owner->graph.Find(key,ownInput)&&ownInput.generationIsolated){
        restrictAliases=true;
        allowedAliases=ownInput.isolatedNativeSources;
      }
    }
    track=owner||bound||(previous&&previous->track&&(!this->manifest||!previous->manifest||previous->manifest==this->manifest));
    current=this;
  }
  ~SharedDependencyRetainScope(){current=previous;}
  static std::shared_ptr<const SharedDependencySelection> Read(const std::shared_ptr<SharedScope>& owner,uint64_t key){
    if(!owner)return {};
    std::lock_guard<std::mutex> lock(owner->lifetimeMutex);
    auto found=owner->dependencySelections.find(key);
    return found==owner->dependencySelections.end()?nullptr:found->second;
  }
  bool Select(uint64_t source,uint64_t& selected)const{
    if(!bound)return false;
    auto direct=bound->directBySource.find(source);
    if(direct!=bound->directBySource.end()){selected=direct->second;return true;}
    auto found=bound->keys.find(source);
    if(found==bound->keys.end()||found->second.size()!=1)return false;
    selected=found->second.front();return true;
  }
  void Publish() noexcept {
    if(bound||!observed.count(parent))return;
    try{
      void* liveManifest=EnsureManifest();
      if(!owner&&!liveManifest)return;
      auto selection=std::make_shared<SharedDependencySelection>();
      std::set<void*> visited{parent};
      std::set<uint64_t> directKeys;
      std::vector<void*> pending{parent};
      for(size_t i=0;i<pending.size();++i){
        auto found=observed.find(pending[i]);if(found==observed.end())continue;
        for(const auto& child:found->second){
          auto source=child.source;
          if(owner&&source==child.key)owner->bundleNamespace.Source(child.key,source);
          selection->Record(source,child.key);
          if(i==0&&directKeys.insert(child.key).second){
            selection->direct.push_back(child.key);
            selection->directBySource.try_emplace(source,child.key);
          }
          auto prior=NativeDependencySelection(child.proxy,child.key);
          if(!prior&&owner)prior=Read(owner,child.key);
          if(!prior&&source!=child.key)prior=Read(ExistingShared(manifest,child.key),child.key);
          if(prior){
            for(const auto& [raw,keys]:prior->keys)for(auto selected:keys)selection->Record(raw,selected);
          }
          if(visited.insert(child.proxy).second)pending.push_back(child.proxy);
        }
      }
      if(!owner&&!selection->remapped)return;
      if(owner)selection->all=SharedAdded(owner,manifest,key,{},false,nullptr,selection.get());
      else try{
        // The first alias can be discovered after some original siblings
        // were retained. Keep those original releases as well.
        auto list=StartupDependencies::NewListForManifest(manifest);
        StartupDependencies::originalDirect(manifest,key,list.Get(),StartupDependencies::api.directInfo);
        for(auto source:StartupDependencies::ReadList(list.Get())){
          auto actual=selection->directBySource.find(source);
          auto selected=actual==selection->directBySource.end()?source:actual->second;
          if(directKeys.insert(selected).second)selection->direct.push_back(selected);
        }
        bool complete=false;
        for(auto source:NativeDependencies(manifest,key,nullptr,complete)){
          auto actual=selection->keys.find(source);
          if(actual==selection->keys.end())selection->all.push_back(source);
          else selection->all.insert(selection->all.end(),actual->second.begin(),actual->second.end());
        }
      }catch(const std::exception& e){Log("[DEMAND-LIFETIME-GAP] phase=native-dependency-closure parent=%016llX reason=%s",key,e.what());}
      // Retains are the native tree's actual edges, including any paths the
      // manifest query omits. Supplement the ordered manifest closure.
      std::set<uint64_t> present(selection->all.begin(),selection->all.end());present.insert(key);
      for(const auto& [raw,keys]:selection->keys)for(auto selected:keys)
        if(present.insert(selected).second)selection->all.push_back(selected);
      if(owner){
        std::lock_guard<std::mutex> lock(owner->lifetimeMutex);
        owner->dependencySelections.try_emplace(key,std::move(selection));
      }else{
        NativeDependencyBinding binding{Ref::Make(parent,true),key,std::move(selection)};
        std::lock_guard<std::mutex> lock(nativeDependencyBindingsMutex);
        nativeDependencyProxyFilter.AddPtr(parent);
        nativeDependencyBindings.try_emplace(parent,std::move(binding));
        hasNativeDependencyBindings.store(true,std::memory_order_release);
      }
    }catch(const std::exception& e){Log("[DEMAND-LIFETIME-GAP] phase=bind-dependencies parent=%016llX reason=%s",key,e.what());}
  }
};
thread_local SharedDependencyRetainScope* SharedDependencyRetainScope::current=nullptr;
void SharedRetainBundleRef(void* dependency,void* parent,void* info){
  originalRetainBundleRef(dependency,parent,info);
  auto* top=SharedDependencyRetainScope::current;if(!top||!dependency)return;
  const bool mayNativeDep=hasNativeDependencyBindings.load(std::memory_order_acquire)&&
      nativeDependencyProxyFilter.MayContainPtr(dependency);
  if(!top->track&&!mayNativeDep)return;
  try{
    uint64_t key=0;il2cpp_field_get_value(dependency,sharedApi.proxyHashField,&key);
    for(auto* route=activeSharedTreeMetadata;route;route=route->previous){
      if(route->proxy==dependency&&route->source==key){key=route->alias;break;}
    }
    // A cached native child can already own a remapped descendant. It may
    // return from its tree call without selecting or retaining any child again.
    void* topManifest=top->EnsureManifest();
    if(key&&!top->track&&mayNativeDep&&NativeDependencySelection(dependency,key))
      for(auto scope=top;scope&&scope->EnsureManifest()==topManifest;scope=scope->previous)scope->track=true;
    for(auto scope=top;scope&&scope->EnsureManifest()==topManifest;scope=scope->previous){
      if(scope->track&&!scope->bound&&key){
        auto routed=scope->routedSources.find(key);
        scope->observed[parent].push_back({dependency,key,routed==scope->routedSources.end()?key:routed->second});
      }
      if(scope->parent!=parent)continue;
      if(!scope->owner)break;
      std::lock_guard<std::mutex> lock(scope->owner->lifetimeMutex);
      auto& list=scope->owner->retainedDependencies[scope->key];
      const bool alreadyRetained=std::any_of(list.begin(),list.end(),[&](const auto& item){
        return item.key==key&&item.proxy.Get()==dependency;
      });
      if(!alreadyRetained)list.push_back(SharedScope::RetainedDependency{Ref::Make(dependency,true),key});
      break;
    }
  }catch(const std::exception& e){Log("[DEMAND-LIFETIME-GAP] phase=retain-dependency reason=%s",e.what());}
}
void SharedUnloadDependencies(void* manager,void* proxy,void* info){
  if(!sharedInputsEnabled.load(std::memory_order_acquire)||!proxy){originalSharedUnloadDependencies(manager,proxy,info);return;}
  uint64_t hash=0;
  il2cpp_field_get_value(proxy,sharedApi.proxyHashField,&hash);
  const bool mayShared=sharedKeyFilter.MayContain(hash);
  const bool mayNativeDep=hasNativeDependencyBindings.load(std::memory_order_acquire)&&
      nativeDependencyProxyFilter.MayContainPtr(proxy);
  if(!mayShared&&!mayNativeDep){
    originalSharedUnloadDependencies(manager,proxy,info);return;
  }
  EiemDemandSharedGraph::Input input;
  std::shared_ptr<SharedScope> shared;
  if(mayShared){
    auto manifest=Call(StartupDependencies::api.managerManifest,manager);
    shared=ExistingShared(manifest,hash);
  }
  if(!shared||!shared->graph.Find(hash,input)){
    if(mayNativeDep){
      if(auto binding=NativeDependencySelection(proxy,hash)){
        if(!RuntimeShapes::Scalar<uint8_t>(StartupDependencies::api.proxyIsUnloaded,proxy))return;
        if(!ClaimNativeDependencyRelease(proxy,binding))return;
        EiemFrameTrace::Span trace(EiemFrameTrace::Kind::DependencyRelease,hash);
        // Native builds may inline the manifest lookup in the unload loop.
        // Resolve the retained keys and use the same release API as that loop.
        for(auto key:binding->direct)try{
          void* lookupArgs[]={&key};auto child=Call(sharedApi.managerTryGetBundleProxy,manager,lookupArgs);
          if(!child)continue;
          void* releaseArgs[]={proxy};Call(sharedApi.proxyReleaseBundleRef,child,releaseArgs);
        }catch(const std::exception& e){Log("[DEMAND-LIFETIME-GAP] phase=release-native-dependency parent=%016llX child=%016llX reason=%s",hash,key,e.what());}
        return;
      }
      if(hasNativeDependencyBindings.load(std::memory_order_acquire)){
        std::lock_guard<std::mutex> lock(nativeDependencyBindingsMutex);
        if(nativeDependencyBindings.count(proxy))return;
      }
    }
    originalSharedUnloadDependencies(manager,proxy,info);return;
  }
  // The native manager inlines its direct-dependency manifest lookup here.
  // Synthetic keys never enter that table, so the query hook cannot release
  // their references. Preserve the same unloaded guard and native release API.
  if(!RuntimeShapes::Scalar<uint8_t>(StartupDependencies::api.proxyIsUnloaded,proxy))return;
  EiemFrameTrace::Span trace(EiemFrameTrace::Kind::DependencyRelease,hash);
  const auto graphKey=input.key;
  std::vector<SharedScope::RetainedDependency> dependencies;
  {
    std::lock_guard<std::mutex> lock(shared->lifetimeMutex);
    shared->dependencySelections.erase(graphKey);
    shared->dependencyWaits.erase(graphKey);
    auto retained=shared->retainedDependencies.extract(graphKey);
    if(retained)dependencies=std::move(retained.mapped());
  }
  size_t released=0;
  for(const auto& dependency:dependencies)try{
    auto child=dependency.proxy.Get();uint64_t childKey=0;
    if(child)il2cpp_field_get_value(child,sharedApi.proxyHashField,&childKey);
    Require(child&&childKey==dependency.key,"retained dependency proxy was recycled");
    void* args[]={proxy};Call(sharedApi.proxyReleaseBundleRef,child,args);++released;
  }catch(const std::exception& e){Log("[DEMAND-LIFETIME-GAP] phase=release-dependency parent=%016llX child=%016llX reason=%s",graphKey,dependency.key,e.what());}
  // The game's recycle path can finish unloading without going through the
  // separately hooked ClearAll body. Reclaim only after its unload callback.
  QueueSharedRetire(shared,graphKey);
  Log("[DEMAND-SHARED-DEPENDENCIES-RELEASED] key=%016llX direct=%zu released=%zu gameProxyOwnsReferences=1 extraLoads=0",
    graphKey,dependencies.size(),released);
}
bool SharedDependencies(void* manifest,uint64_t hash,void* list,bool direct,bool& result) noexcept {
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandDependencies);
  if(auto* native=NativeDependencyQueryScope::current;native&&!direct&&native->manifest==manifest&&native->key==hash){
    try{
      auto before=StartupDependencies::ReadList(list);std::set<uint64_t> seen(before.begin(),before.end());
      for(auto key:native->selection.all)if(seen.insert(key).second)StartupDependencies::Append(list,key);
      result=true;
    }catch(const std::exception& e){result=false;Log("[DEMAND-LIFETIME-GAP] phase=native-dependencies reason=%s",e.what());}
    return true;
  }
  // Already-published synthetic inputs remain queryable by UpdateLoading and
  // IsAllDependenciesLoaded after the load-tree stack has unwound. Querying
  // their graph does not prepare inputs or submit loads. Unmatched/native keys
  // still use the load-tree guard in AppendSharedDependencies below.
  EiemDemandSharedGraph::Input input;if(!SharedInput(manifest,hash,input))return false;performance.hit=true;
  try{const auto graphKey=input.key;auto shared=ExistingShared(manifest,graphKey);auto before=StartupDependencies::ReadList(list);
    std::vector<uint64_t> added;
    if(auto bound=SharedDependencyRetainScope::Read(shared,graphKey)){
      const auto& actual=direct?bound->direct:bound->all;
      if(before.empty())added=actual;
      else{
        std::set<uint64_t> seen(before.begin(),before.end());
        for(auto key:actual)if(seen.insert(key).second)added.push_back(key);
      }
    }else added=SharedAdded(shared,manifest,graphKey,before,direct,list);
    for(auto key:added)StartupDependencies::Append(list,key);result=true;++sharedDependencyQueries;
    bool report=false;{std::lock_guard<std::mutex> lock(sharedQueryLogMutex);report=sharedDependencyLogged.emplace(graphKey,direct).second;}
    if(report)Log("[DEMAND-SHARED-DEPENDENCY-QUERY] key=%016llX name=%s direct=%d declared=%zu nativeBefore=%zu added=%zu",
      graphKey,input.name.c_str(),int(direct),shared->graph.Edges(graphKey).size(),before.size(),added.size());}
  catch(const std::exception& e){result=false;++gaps;Log("[DEMAND-SHARED-GAP] phase=synthetic-dependencies reason=%s",e.what());}
  return true;
}
bool AppendSharedDependencies(void* manifest,uint64_t hash,void* list,bool direct,bool result) noexcept {
  if(!EiemDemandDependencyScope::MayAugment(sharedInputsEnabled,sharedRequestDepth)||!edgeSourceFilter.HasAny())return result;
  if(direct&&!edgeSourceFilter.MayContain(hash)){++sharedQueueFastRejects;return result;}
  if(!direct&&!edgeSourceFilter.MayContain(hash)&&
     !ScanListInPlace(list,[](uint64_t dep){return edgeSourceFilter.MayContain(dep);})){
    ++sharedQueueFastRejects;return result;
  }
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandDependencies);
  ++sharedQueueCalls;
  try{auto shared=ExistingShared(manifest,hash);if(!shared||!shared->graph.HasAnyEdges())return result;
    if(direct&&!shared->graph.HasRootExpansion(hash)){++sharedQueueFastRejects;return result;}
    auto before=StartupDependencies::ReadList(list);std::vector<uint64_t> added;
    auto revision=shared->graph.Revision();
    if(shared->dependencyExpansions.Read(revision,hash,direct,before,added))++sharedQueueCacheHits;
    else {
      ++sharedQueueCacheMisses;
      if(!shared->graph.HasExpansion(hash,before,direct))return result;
      ++sharedQueueRelevant;++sharedQueueExpandCalls;performance.hit=true;
      added=SharedAdded(shared,manifest,hash,before,direct,list);
      auto afterRevision=shared->graph.Revision();
      if(afterRevision==revision)shared->dependencyExpansions.Store(revision,hash,direct,before,added);
    }
    for(auto key:added)StartupDependencies::Append(list,key);
    if(!added.empty()){++sharedQueueAppends;bool report=false;{std::lock_guard<std::mutex> lock(sharedQueryLogMutex);report=sharedQueueLogged.emplace(hash,direct).second;}
      if(report)Log("[DEMAND-SHARED-QUEUE] bundle=%016llX direct=%d nativeBefore=%zu added=%zu listCount=%zu requestDepth=%u",
        hash,int(direct),before.size(),added.size(),StartupDependencies::ReadList(list).size(),sharedRequestDepth);}
    return result||!added.empty();
  }catch(const std::exception& e){++gaps;Log("[DEMAND-SHARED-GAP] phase=append reason=%s",e.what());return result;}
}
bool DependenciesAndAppendShared(void* manifest,uint64_t hash,void* list,bool complete,bool direct,bool result) noexcept {
  const bool wantDep=enabled&&hasActiveTargetsFlag.load(std::memory_order_acquire);
  const bool wantAug=EiemDemandDependencyScope::MayAugment(sharedInputsEnabled,sharedRequestDepth)&&edgeSourceFilter.HasAny();
  if(!wantDep&&!wantAug)return result;
  const bool canFastDep=wantDep&&CanFastRejectDependencies(manifest);
  bool needDep=wantDep&&(!canFastDep||candidateOrTargetFilter.MayContain(hash));
  bool needAug=wantAug&&edgeSourceFilter.MayContain(hash);
  const bool scanDep=wantDep&&canFastDep&&!needDep;
  const bool scanAug=wantAug&&!direct&&!needAug;
  if(scanDep||scanAug){
    ScanListInPlace(list,[&](uint64_t dep){
      if(scanDep&&!needDep&&candidateOrTargetFilter.MayContain(dep))needDep=true;
      if(scanAug&&!needAug&&edgeSourceFilter.MayContain(dep))needAug=true;
      return (!scanDep||needDep)&&(!scanAug||needAug);
    });
  }
  if(needDep){
    DependenciesSlow(manifest,hash,list,complete,direct);
    // DependenciesSlow may have prepared a new group & populated edgeSourceFilter.
    if(!needAug&&EiemDemandDependencyScope::MayAugment(sharedInputsEnabled,sharedRequestDepth)&&edgeSourceFilter.HasAny())
      return AppendSharedDependencies(manifest,hash,list,direct,result);
  }
  if(needAug)return AppendSharedDependencies(manifest,hash,list,direct,result);
  if(wantAug)++sharedQueueFastRejects;
  return result;
}
bool SharedReverse(void* manifest,uint64_t hash,void* list,void* info){
  EiemDemandSharedGraph::Input input;bool own=SharedInput(manifest,hash,input);const auto graphKey=own?input.key:hash;
  auto result=own?true:originalSharedReverse(manifest,hash,list,info);
  if(!reverseTargetFilter.MayContain(graphKey))return result;
  try{auto shared=ExistingShared(manifest,graphKey);if(!shared||!shared->graph.HasAnyReverse())return result;
    auto added=shared->graph.Reverse(graphKey);if(added.empty())return result;
    auto before=StartupDependencies::ReadList(list);std::set<uint64_t> present(before.begin(),before.end());
    for(auto key:added)if(present.insert(key).second)StartupDependencies::Append(list,key);
    return result||!added.empty();
  }catch(const std::exception& e){++gaps;Log("[DEMAND-SHARED-GAP] phase=reverse reason=%s",e.what());return result;}
}
void* LoadSharedInput(void* path,void* info,bool asynchronous){
  if(!sharedInputsEnabled.load(std::memory_order_acquire)||
     (!SharedSyntheticPath(path)&&!nativeCabAliasesPresent.load(std::memory_order_relaxed))){
    return (asynchronous?originalSharedLoadAsync:originalSharedLoad)(path,info);
  }
  ++sharedLoadAttempts;
  auto name=Q::Name(String(path));const std::string prefix="data/bundles/windows/";
  auto at=name.find(prefix);if(at!=std::string::npos)name.erase(0,at+prefix.size());
  EiemDemandSharedGraph::Input input;std::shared_ptr<SharedScope> owner;bool matched=false;
  if(sharedInputsEnabled&&activeSharedLoadRoute&&activeSharedLoadRoute->input.name==name){input=activeSharedLoadRoute->input;matched=true;}
  if(sharedInputsEnabled&&!matched)matched=SharedInputByName(name,owner,input);
  if(!matched){if(name.find("eff/")!=std::string::npos){++sharedPathMissEvents;if(sharedPathMissEvents<=64)
      Log("[DEMAND-SHARED-PATH-MISS] path=%s async=%d graphNameLookup=0",name.c_str(),int(asynchronous));}
    if(sharedInputsEnabled&&nativeCabAliasesPresent.load(std::memory_order_relaxed)&&name.rfind("eff/",0)!=0)try{RetireSyntheticForNativeVfs(SharedVfsHash(name));}
      catch(const std::exception& error){++gaps;Log("[DEMAND-SHARED-GAP] phase=native-return name=%s reason=%s originalFallbackBlocked=1",name.c_str(),error.what());return nullptr;}
    return (asynchronous?originalSharedLoadAsync:originalSharedLoad)(path,info);}
  ++sharedLoadMatches;
  if(!input.view)return (asynchronous?originalSharedLoadAsync:originalSharedLoad)(path,info);
  // The original BundleProxy receives an actual Unity request. Its own status,
  // cancellation, retry, reference counts and unload path remain authoritative.
  return SubmitSharedInput(input,0,asynchronous,"proxy-file");
}
void* SharedLoad(void* path,void* info){return LoadSharedInput(path,info,false);}
void* SharedLoadAsync(void* path,void* info){return LoadSharedInput(path,info,true);}
bool SharedTreeInput(void* manager,void* proxy,uint64_t& key,EiemDemandSharedGraph::Input& input,
    std::shared_ptr<SharedScope>* owner=nullptr,void** manifestOut=nullptr)noexcept{
  try{if(!proxy)return false;il2cpp_field_get_value(proxy,sharedApi.proxyHashField,&key);
    if(!activeSharedTreeMetadata&&!sharedKeyFilter.MayContain(key))return false;
    auto manifest=Call(StartupDependencies::api.managerManifest,manager);
    auto* route=activeSharedTreeMetadata;
    if(route&&route->manifest==manifest&&route->proxy==proxy&&route->source==key&&route->shared&&
        route->shared->graph.Find(route->alias,input)&&input.NativeMetadataKey()==route->source){
      key=route->alias;if(owner)*owner=route->shared;if(manifestOut)*manifestOut=manifest;return true;}
    auto own=sharedInputsEnabled?ExistingShared(manifest,key):nullptr;
    if(own&&own->graph.Find(key,input)){if(owner)*owner=std::move(own);if(manifestOut)*manifestOut=manifest;return true;}
    // Native intermediaries loaded inside an active modded tree still need *manifestOut
    // so SharedDependencyRetainScope records NativeDependencyBinding; outside modded trees,
    // Bloom false positives leave *manifestOut null so unrelated trees stay untouched.
    if(manifestOut&&activeSharedTreeMetadata)*manifestOut=manifest;
    if(settings.DetailedDiagnostics()){
      std::vector<std::shared_ptr<SharedScope>> active;{std::lock_guard<std::mutex> lock(mutex);for(const auto& row:sharedScopes)active.push_back(row.second);}
      for(const auto& scope:active)if(scope->graph.Find(key,input)){auto sequence=++sharedTreeScopeMisses;
        if(sequence<=64)Log("[DEMAND-SHARED-TREE-SCOPE-MISS] key=%016llX name=%s managerManifest=%p graphScopeMismatch=1",
          key,input.name.c_str(),manifest);return false;}
    }
    return false;
  }catch(...){return false;}
}
void ObserveTreeEntry(const char* method,void* manager,void* main)noexcept{
  if(!settings.DetailedDiagnostics()||!sharedTreeRawArmed||!sharedKeyFilter.HasAny()||
     sharedTreeRawObservations.load(std::memory_order_relaxed)>=96)return;
  unsigned sequence=0;
  try{const char* ns="?";const char* type="?";uint64_t key=0;bool proxyType=false,matched=false;void* manifest=nullptr;
    if(main){auto klass=il2cpp_object_get_class(main);if(klass){ns=il2cpp_class_get_namespace(klass);type=il2cpp_class_get_name(klass);
      proxyType=type&&!strcmp(type,"BundleProxy");if(proxyType)il2cpp_field_get_value(main,sharedApi.proxyHashField,&key);}}
    if(!proxyType||(!activeSharedTreeMetadata&&!sharedKeyFilter.MayContain(key)))return;
    manifest=Call(StartupDependencies::api.managerManifest,manager);EiemDemandSharedGraph::Input input;
    matched=SharedInput(manifest,key,input);bool knownElsewhere=matched;
    if(!knownElsewhere){std::vector<std::shared_ptr<SharedScope>> active;
      {std::lock_guard<std::mutex> lock(mutex);for(const auto& row:sharedScopes)active.push_back(row.second);}
      for(const auto& scope:active)if(scope->graph.Find(key,input)){knownElsewhere=true;break;}}
    if(!knownElsewhere)return;sequence=++sharedTreeRawObservations;if(sequence>96)return;
    Log("[DEMAND-SHARED-TREE-RAW] method=%s call=%u main=%p type=%s.%s key=%016llX manifest=%p shared=%d graphKnown=%d name=%s",
      method,sequence,main,ns?ns:"?",type?type:"?",key,manifest,int(matched),int(knownElsewhere),input.name.c_str());
  }catch(const std::exception& e){Log("[DEMAND-SHARED-TREE-RAW-GAP] method=%s call=%u reason=%s",method,sequence,e.what());}
   catch(...){Log("[DEMAND-SHARED-TREE-RAW-GAP] method=%s call=%u reason=unknown",method,sequence);}
}
struct SharedLookupRoute {
  const SharedDependencyRetainScope* ownerScope=nullptr;
  bool pinned=false;
  void Capture(void* manifest,uint64_t source,uint64_t& selected){
    auto* tree=SharedDependencyRetainScope::current;
    if(!tree||tree->EnsureManifest()!=manifest)return;
    // Reusing an already retained proxy must also reuse its release key.
    pinned=tree->Select(source,selected);
    for(auto* scope=tree;scope&&scope->EnsureManifest()==manifest;scope=scope->previous){
      if(scope->owner){ownerScope=scope;break;}
    }
  }
  bool Allows(uint64_t source)const{
    return !ownerScope||!ownerScope->restrictAliases||ownerScope->allowedAliases.count(source);
  }
  bool Select(const std::shared_ptr<SharedScope>& shared,uint64_t source,uint64_t& selected,const char* phase)const{
    if(pinned)return selected!=source;
    uint64_t alias=0;
    if(!shared||!shared->bundleNamespace.Alias(source,alias))return false;
    // Before Tree/TreeSync there is no owner. A naked source lookup must
    // keep the native CAB, just like a lookup in an unmodified native tree.
    if(!Allows(source)||!shared->graph.CanRouteAlias(alias,ownerScope!=nullptr)){
      static std::atomic<unsigned> observations{0};
      if(observations.load(std::memory_order_relaxed)<64&&shared->graph.Contains(alias)&&++observations<=64)
        Log("[DEMAND-SHARED-NATIVE-KEPT] phase=%s generation=%llu owner=%016llX source=%016llX skippedAlias=%016llX",
          phase,(unsigned long long)shared->serial,ownerScope?ownerScope->key:uint64_t(0),source,alias);
      return false;
    }
    selected=alias;return true;
  }
};
void* SharedGetOrCreate(void* manager,uint64_t hash,bool cancelRecycle,void* info){
  if(!sharedInputsEnabled.load(std::memory_order_acquire))return originalSharedProxyLookup(manager,hash,cancelRecycle,info);
  const uint64_t safeDepGen=fastSafeDependenciesGen.load(std::memory_order_acquire);
  const bool mayHaveUnresolved=(safeDepGen==0||safeDepGen!=publishedGenerationSerial.load(std::memory_order_acquire));
  if(!(SharedDependencyRetainScope::current&&SharedDependencyRetainScope::current->bound)&&!aliasSourceFilter.MayContain(hash)&&
     !sharedKeyFilter.MayContain(hash)&&(!sharedRequestDepth||(!mayHaveUnresolved&&!candidateOrTargetFilter.MayContain(hash)))){
    return originalSharedProxyLookup(manager,hash,cancelRecycle,info);
  }
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandProxySelect);
  void* manifest=nullptr;uint64_t selected=hash;SharedLookupRoute route;
  std::shared_ptr<SharedScope> current,treeOwner;
  try{manifest=Call(StartupDependencies::api.managerManifest,manager);
    if(manifest)StartupDependencies::RecordManifestManagerPair(manager,manifest);
    route.Capture(manifest,hash,selected);
    if(route.ownerScope){treeOwner=route.ownerScope->owner;current=ExistingShared(manifest);}
    EiemDemandSharedGraph::Input published;
    if(!route.pinned&&route.Allows(hash)&&(!treeOwner||treeOwner==current)&&sharedRequestDepth&&manifest&&
       (mayHaveUnresolved||candidateOrTargetFilter.MayContain(hash))&&!SharedInput(manifest,hash,published)){auto state=Current(manifest);
      auto verdict=CachedCandidate(state,hash);
      if(state->bundles.count(hash)||verdict==Q::Candidate::Yes||verdict==Q::Candidate::Target||state->HasUnresolvedTargets()){
        PrepareDependencyGroup(state,hash,nullptr);
      }
    }
  }catch(const std::exception& e){auto sequence=++sharedProxyObservations;if(sequence<=32)
    Log("[DEMAND-SHARED-PROXY-GAP] phase=prepare key=%016llX reason=%s nativeLookupStillRequired=1",hash,e.what());}
   catch(...){auto sequence=++sharedProxyObservations;if(sequence<=32)
    Log("[DEMAND-SHARED-PROXY-GAP] phase=prepare key=%016llX reason=unknown nativeLookupStillRequired=1",hash);}
  // Preparation is optional input work; it must never replace the game's
  // GetOrCreate result with an uninitialised nullptr. Resolve a previously
  // committed generation alias even if another preparation attempt failed.
  bool aliased=false;
  try{
    if(route.pinned||aliasSourceFilter.MayContain(hash)){
      if(!route.pinned)current=treeOwner?treeOwner:ExistingShared(manifest);
      aliased=route.Select(current,hash,selected,"lookup");
    }
  }
  catch(const std::exception& e){auto sequence=++sharedProxyObservations;if(sequence<=32)
    Log("[DEMAND-SHARED-PROXY-GAP] phase=select key=%016llX reason=%s",hash,e.what());}
  // Call exactly once, outside EFF's exception handlers. Native failures
  // retain the game's own semantics rather than masquerading as EFF success.
  performance.Pause();auto result=originalSharedProxyLookup(manager,selected,cancelRecycle,info);performance.Resume();
  performance.hit=aliased;
  if(!aliased&&!sharedKeyFilter.MayContain(hash))return result;
  try{EiemDemandSharedGraph::Input input;
    if(aliased){
      if(result){
        if(auto* tree=SharedDependencyRetainScope::current;tree&&tree->EnsureManifest()==manifest)
          for(auto scope=tree;scope&&scope->EnsureManifest()==manifest;scope=scope->previous){
            scope->track=true;
            if(!scope->bound)scope->routedSources.try_emplace(selected,hash);
          }
        if(cancelRecycle)MarkSharedProxyActive(ExistingShared(manifest,selected),selected);
      }
      auto sequence=++sharedProxyObservations;if(sequence<=128)
        Log("[DEMAND-SHARED-ROOT-ALIAS] generation=%llu source=%016llX alias=%016llX proxy=%p independentBundleProxy=1",
          (unsigned long long)(current?current->serial:0),hash,selected,result);
      return result;
    }
    auto owner=ExistingShared(manifest,hash);
    if(owner&&owner->graph.Find(hash,input)){performance.hit=true;
      if(result&&cancelRecycle)MarkSharedProxyActive(owner,input.key);
      auto sequence=++sharedProxyObservations;if(sequence<=128)
        Log("[DEMAND-SHARED-PROXY] key=%016llX name=%s proxy=%p createdByGame=1 ordinal=%u",
          hash,input.name.c_str(),result,sequence);
      return result;
    }
    if(settings.DetailedDiagnostics()&&sharedProxyObservations.load(std::memory_order_relaxed)<128){
      bool knownElsewhere=false;std::vector<std::shared_ptr<SharedScope>> active;
      {std::lock_guard<std::mutex> lock(mutex);for(const auto& row:sharedScopes)active.push_back(row.second);}
      for(const auto& scope:active)if(scope->graph.Find(hash,input)){knownElsewhere=true;break;}
      if(knownElsewhere){auto sequence=++sharedProxyObservations;if(sequence<=128)
        Log("[DEMAND-SHARED-PROXY-GAP] key=%016llX name=%s proxy=%p reason=manifest-scope-mismatch",hash,input.name.c_str(),result);}
    }
  }catch(const std::exception& e){auto sequence=++sharedProxyObservations;if(sequence<=32)
    Log("[DEMAND-SHARED-PROXY-GAP] key=%016llX proxy=%p reason=%s",hash,result,e.what());}
  return result;
}
void ReportSharedDependencyWait(const std::shared_ptr<SharedScope>& shared,void* manager,void* manifest,
    const EiemDemandSharedGraph::Input& input,bool ready,bool changed){
  using Clock=std::chrono::steady_clock;
  if(!settings.DetailedDiagnostics()||(ready&&!changed))return;
  {
    std::lock_guard<std::mutex> lock(shared->lifetimeMutex);
    if(ready){shared->dependencyWaits.erase(input.key);return;}
    const auto now=Clock::now();
    auto [wait,started]=shared->dependencyWaits.try_emplace(input.key,now);
    if(started||wait->second==Clock::time_point::max()||now-wait->second<std::chrono::seconds(2))return;
    wait->second=Clock::time_point::max();
  }

  const auto retained=SharedDependencyRetainScope::Read(shared,input.key);
  auto scratch=StartupDependencies::NewListForManifest(manifest);
  bool resolved=false;
  SharedDependencies(manifest,input.key,scratch.Get(),false,resolved);
  const auto keys=StartupDependencies::ReadList(scratch.Get());
  size_t blocked=0;
  for(auto key:keys){
    void* args[]={&key};
    auto dependency=Call(sharedApi.managerTryGetBundleProxy,manager,args);
    using RuntimeShapes::Scalar;
    if(dependency&&Scalar<uint8_t>(sharedApi.proxyIsSuccessToLoad,dependency))continue;
    if(++blocked>12)continue;
    int32_t operation=0;
    if(dependency)il2cpp_field_get_value(dependency,sharedApi.proxyLoadingOperationField,&operation);
    const bool loading=dependency&&Scalar<uint8_t>(sharedApi.proxyIsLoading,dependency);
    const bool failed=dependency&&Scalar<uint8_t>(sharedApi.proxyIsFailedToLoad,dependency);
    const bool invalid=dependency&&Scalar<uint8_t>(sharedApi.proxyHasErrorOrUnloaded,dependency);
    EiemDemandSharedGraph::Input child;
    const bool authored=SharedInput(manifest,key,child);
    bool observedRetain=false;
    if(retained)for(const auto& row:retained->keys){
      if(std::find(row.second.begin(),row.second.end(),key)==row.second.end())continue;
      observedRetain=true;break;
    }
    Log("[DEMAND-SHARED-WAIT-DEPENDENCY] parent=%016llX key=%016llX source=%016llX name=%s proxy=%p loading=%d failed=%d errorOrUnloaded=%d operation=%d observedRetain=%d",
      input.key,key,authored?child.categorySource:key,authored?child.name.c_str():"native",dependency,int(loading),int(failed),int(invalid),operation,int(observedRetain));
  }
  Log("[DEMAND-SHARED-WAIT] key=%016llX name=%s resolved=%d checked=%zu blocked=%zu retainedDirect=%zu",
    input.key,input.name.c_str(),int(resolved),keys.size(),blocked,retained?retained->direct.size():0);
}
bool SharedDependenciesReady(void* proxy,void* info){
  std::shared_ptr<const SharedDependencySelection> nativeBinding;
  void* nativeManifest=nullptr;uint64_t nativeKey=0;
  bool haveHash=false;
  const bool sharedEnabled=sharedInputsEnabled.load(std::memory_order_acquire);
  if(sharedEnabled&&proxy&&hasNativeDependencyBindings.load(std::memory_order_acquire)&&
     nativeDependencyProxyFilter.MayContainPtr(proxy))try{
    il2cpp_field_get_value(proxy,sharedApi.proxyHashField,&nativeKey);
    haveHash=true;
    if(auto binding=NativeDependencySelection(proxy,nativeKey)){
      void* manager=nullptr;il2cpp_field_get_value(proxy,StartupDependencies::api.proxyManagerField,&manager);
      nativeManifest=Call(StartupDependencies::api.managerManifest,manager);nativeBinding=std::move(binding);
    }
  }catch(const std::exception& e){Log("[DEMAND-LIFETIME-GAP] phase=native-readiness reason=%s",e.what());}
  if(nativeBinding){
    NativeDependencyQueryScope query(nativeManifest,nativeKey,*nativeBinding);
    return originalSharedDependencyReady(proxy,info);
  }
  auto result=originalSharedDependencyReady(proxy,info);
  if(!sharedEnabled||!proxy||(!activeSharedTreeMetadata&&!sharedKeyFilter.HasAny()))return result;
  uint64_t hash=nativeKey;
  if(!haveHash)il2cpp_field_get_value(proxy,sharedApi.proxyHashField,&hash);
  if(!activeSharedTreeMetadata&&!sharedKeyFilter.MayContain(hash))return result;
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandReady);
  try{void* manager=nullptr;
    il2cpp_field_get_value(proxy,StartupDependencies::api.proxyManagerField,&manager);
    auto manifest=Call(StartupDependencies::api.managerManifest,manager);
    EiemDemandSharedGraph::Input input;if(!SharedInput(manifest,hash,input))return result;hash=input.key;
    auto shared=ExistingShared(manifest,hash);bool changed=false;
    if(!shared||!shared->graph.FindAndObserveReadiness(hash,result,input,changed))return result;performance.hit=true;
    ++sharedReadyCalls;if(result)++sharedReadyTrueCalls;else ++sharedReadyFalseCalls;
    auto sequence=changed?++sharedDependencyWaitObservations:sharedDependencyWaitObservations.load();
#if defined(EIEM_SCRIPT_BINDING_PROBE)
    if(changed)EiemScriptBindingProbe::Input(3,hash,input.cab.c_str(),result);
#endif
    if(changed&&sequence<=128)Log("[DEMAND-SHARED-DEPENDENCIES] key=%016llX name=%s ready=%d transition=%u",
      hash,input.name.c_str(),int(result),sequence);
    ReportSharedDependencyWait(shared,manager,manifest,input,result,changed);
  }catch(const std::exception& e){auto sequence=++sharedDependencyWaitObservations;if(sequence<=16)
    Log("[DEMAND-SHARED-DEPENDENCIES-GAP] reason=%s",e.what());}
  return result;
}
bool SharedProxyInput(void* proxy,uint64_t& hash,EiemDemandSharedGraph::Input& input,std::shared_ptr<SharedScope>* owner=nullptr,void** manifestOut=nullptr)noexcept{
  if(!sharedInputsEnabled.load(std::memory_order_acquire)||!proxy||(!activeSharedTreeMetadata&&!sharedKeyFilter.HasAny()))return false;
  il2cpp_field_get_value(proxy,sharedApi.proxyHashField,&hash);
  if(!activeSharedTreeMetadata&&!sharedKeyFilter.MayContain(hash))return false;
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandProxyIdentity);
  try{void* manager=nullptr;il2cpp_field_get_value(proxy,StartupDependencies::api.proxyManagerField,&manager);
    if(!manager)return false;
    auto manifest=Call(StartupDependencies::api.managerManifest,manager);auto* route=activeSharedTreeMetadata;
    if(route&&route->manifest==manifest&&route->proxy==proxy&&route->source==hash&&route->shared&&
        route->shared->graph.Find(route->alias,input)&&input.NativeMetadataKey()==route->source){
      hash=route->alias;if(owner)*owner=route->shared;if(manifestOut)*manifestOut=manifest;performance.hit=true;return true;}
    auto shared=ExistingShared(manifest,hash);if(!shared||!shared->graph.Find(hash,input))return false;
    if(manifestOut)*manifestOut=manifest;
    if(owner)*owner=std::move(shared);performance.hit=true;return true;
  }catch(const std::exception& e){Log("[DEMAND-PROXY-LOAD-GAP] phase=identity reason=%s",e.what());return false;}
   catch(...){Log("[DEMAND-PROXY-LOAD-GAP] phase=identity reason=unknown");return false;}
}
void LogSharedProxyState(const char* method,const char* phase,uint64_t hash,const EiemDemandSharedGraph::Input& input,void* proxy)noexcept{
  if (runtimeLogging.load(std::memory_order_relaxed) && !settings.DetailedDiagnostics()) return;
  try{void* bundle=nullptr,*request=nullptr;il2cpp_field_get_value(proxy,sharedApi.proxyAssetBundleField,&bundle);
    il2cpp_field_get_value(proxy,sharedApi.proxyLoadRequestField,&request);
    int32_t operation=0,group=0;il2cpp_field_get_value(proxy,sharedApi.proxyLoadingOperationField,&operation);
    il2cpp_field_get_value(proxy,sharedApi.proxyLoadingGroupField,&group);
    auto flag=RuntimeShapes::Scalar<int>(sharedApi.proxyBundleFlag,proxy);
    auto loading=RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyIsLoading,proxy);
    auto succeeded=RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyIsSuccessToLoad,proxy);
    auto failed=RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyIsFailedToLoad,proxy);
    auto invalid=RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyHasErrorOrUnloaded,proxy);
    Log("[DEMAND-PROXY-LOAD] method=%s phase=%s key=%016llX name=%s flag=%d loading=%d succeeded=%d failed=%d errorOrUnloaded=%d operation=%d group=%d request=%p bundle=%p",
      method,phase,hash,input.name.c_str(),flag,int(loading),int(succeeded),int(failed),int(invalid),operation,group,request,bundle);
  }catch(const std::exception& e){Log("[DEMAND-PROXY-LOAD-GAP] method=%s phase=%s reason=%s",method,phase,e.what());}
   catch(...){Log("[DEMAND-PROXY-LOAD-GAP] method=%s phase=%s reason=unknown",method,phase);}
}
void SharedOperationUpdate(void* manager,void* operation,void* info){
  if(!sharedInputsEnabled.load(std::memory_order_acquire)||!operation||(!activeSharedTreeMetadata&&!sharedKeyFilter.HasAny())){
    originalSharedOperationUpdate(manager,operation,info);return;
  }
  uint64_t hash=0,operationHash=0;void* proxy=nullptr,*manifest=nullptr;
  memcpy(&proxy,static_cast<const uint8_t*>(operation)+sharedApi.operationBundleProxyOffset,sizeof(proxy));
  if(!proxy){originalSharedOperationUpdate(manager,operation,info);return;}
  il2cpp_field_get_value(proxy,sharedApi.proxyHashField,&hash);
  if(!activeSharedTreeMetadata&&!sharedKeyFilter.MayContain(hash)){
    originalSharedOperationUpdate(manager,operation,info);return;
  }
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandOperation);
  EiemDemandSharedGraph::Input input;
  std::shared_ptr<SharedScope> owner;bool authored=false;
  try{
    manifest=Call(StartupDependencies::api.managerManifest,manager);
    memcpy(&operationHash,static_cast<const uint8_t*>(operation)+sharedApi.operationBundleHashNameOffset,sizeof(operationHash));
    authored=SharedInput(manifest,hash,input)&&
      (operationHash==input.NativeMetadataKey()||operationHash==input.categorySource||operationHash==input.key);
    if(authored)owner=ExistingShared(manifest,input.key);
  }
  catch(const std::exception& e){Log("[DEMAND-SHARED-OPERATION-GAP] phase=identify reason=%s",e.what());}
  if(authored){auto sequence=++sharedOperationUpdateCalls;if(sequence<=96){
      Log("[DEMAND-SHARED-OPERATION] phase=before sequence=%llu operation=%p proxy=%p bundleHashName=%016llX proxyKey=%016llX name=%s",
        (unsigned long long)sequence,operation,proxy,operationHash,hash,input.name.c_str());
      LogSharedProxyState("operation-update","before",hash,input,proxy);}}
  performance.hit=authored;performance.Pause();
  {
    // The scheduler looks up its BundleProxy with bundleHashName. Keep that
    // queue key in the same namespace as the generation-scoped proxy while
    // the native update runs, then restore the game's original key.
    SharedOperationBundleKeyScope bundleKey(authored?operation:nullptr,
      sharedApi.operationBundleHashNameOffset,operationHash,hash);
    std::optional<SharedLoadRouteScope> route;
    if(authored)route.emplace(manifest,owner,input,proxy);
    originalSharedOperationUpdate(manager,operation,info);
  }
  performance.Resume();
  if(authored&&sharedOperationUpdateCalls.load()<=96){
    LogSharedProxyState("operation-update","after",hash,input,proxy);
    Log("[DEMAND-SHARED-OPERATION] phase=after operation=%p proxy=%p bundleHashName=%016llX proxyKey=%016llX name=%s",
      operation,proxy,operationHash,hash,input.name.c_str());}
}
void SharedForcePriorityAssetBundle(void* manager,void* assetProxy,int64_t bundleHashName,void* info){
  uint64_t selected=uint64_t(bundleHashName);bool aliased=false;
  if(sharedInputsEnabled.load(std::memory_order_acquire)&&aliasSourceFilter.MayContain(uint64_t(bundleHashName))){
    try{auto manifest=Call(StartupDependencies::api.managerManifest,manager);
      SharedLookupRoute route;route.Capture(manifest,uint64_t(bundleHashName),selected);
      auto shared=route.ownerScope?route.ownerScope->owner:ExistingShared(manifest);
      aliased=route.Select(shared,uint64_t(bundleHashName),selected,"priority");
    }catch(const std::exception& error){auto sequence=++sharedPriorityObservations;if(sequence<=16)
        Log("[DEMAND-SHARED-PRIORITY-GAP] phase=resolve key=%016llX reason=%s",uint64_t(bundleHashName),error.what());
    }catch(...){auto sequence=++sharedPriorityObservations;if(sequence<=16)
        Log("[DEMAND-SHARED-PRIORITY-GAP] phase=resolve key=%016llX reason=unknown",uint64_t(bundleHashName));}
  }
  if(aliased){auto sequence=++sharedPriorityObservations;if(sequence<=128)
      Log("[DEMAND-SHARED-PRIORITY-ALIAS] source=%016llX alias=%016llX assetProxy=%p",
        uint64_t(bundleHashName),selected,assetProxy);}
  int64_t selectedKey=0;memcpy(&selectedKey,&selected,sizeof(selectedKey));
  originalSharedPriorityAssetBundle(manager,assetProxy,selectedKey,info);
}
bool CompleteSharedProxyImmediate(void* proxy,const EiemDemandSharedGraph::Input& input){
  if(!input.view||!sharedApi.proxyFinishWithBundle)return false;
  // LoadSync and the manager's fast path may call _LoadImmediate without ever
  // reaching the file/VFS detours. Submit only this already-matched input.
  // Existing requests still belong to the game's ForceFinishAsyncRequest path;
  // successful, failed and unloaded proxies retain the game's terminal rules.
  if(RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyIsSuccessToLoad,proxy))return true;
  if(RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyHasErrorOrUnloaded,proxy))return false;
  void* request=nullptr,*bundle=nullptr;
  il2cpp_field_get_value(proxy,sharedApi.proxyLoadRequestField,&request);
  il2cpp_field_get_value(proxy,sharedApi.proxyAssetBundleField,&bundle);
  if(request||bundle)return false;
  bundle=SubmitSharedInput(input,0,false,"proxy-sync-lifecycle");
  // This is the game's own completion method, including its null-Bundle error
  // path, request cleanup and operation reset. Never synthesize status values.
  void* args[]={bundle};RuntimeShapes::Call(sharedApi.proxyFinishWithBundle,proxy,args);
  auto sequence=++sharedProxyFallbackLoads;
  if(sequence<=64)Log("[DEMAND-PROXY-SYNC-COMPLETE] key=%016llX name=%s bundle=%p gameFinishWithBundle=1",
    input.key,input.name.c_str(),bundle);
  return true;
}
uint8_t SharedProxyLoadSync(void* proxy,void* info){
  uint64_t hash=0;EiemDemandSharedGraph::Input input;std::shared_ptr<SharedScope> owner;void* manifest=nullptr;
  if(!SharedProxyInput(proxy,hash,input,&owner,&manifest))return originalSharedProxyLoadSync(proxy,info);
  SharedLoadRouteScope route(manifest,owner,input,proxy);
  auto sequence=++sharedProxyLoadObservations;const bool report=sequence<=96;
  if(report)LogSharedProxyState("LoadSync","before",hash,input,proxy);
  try{CompleteSharedProxyImmediate(proxy,input);}catch(const std::exception& e){
    Log("[DEMAND-PROXY-LOAD-GAP] phase=LoadSync-immediate key=%016llX reason=%s",hash,e.what());
  }catch(...){}
  auto result=originalSharedProxyLoadSync(proxy,info);
  MarkSharedProxyActive(owner,hash);
  if(report)LogSharedProxyState("LoadSync","after",hash,input,proxy);
  return result;
}
bool DeliverSharedRequest(void* proxy,uint64_t hash,void* request,void* bundle){
  if(!sharedInputsEnabled||!proxy||!request)return true;
  uint64_t proxyKey=0;
  int32_t operation=0;
  void* currentRequest=nullptr,*currentBundle=nullptr;
  il2cpp_field_get_value(proxy,sharedApi.proxyHashField,&proxyKey);
  il2cpp_field_get_value(proxy,sharedApi.proxyLoadingOperationField,&operation);
  il2cpp_field_get_value(proxy,sharedApi.proxyLoadRequestField,&currentRequest);
  il2cpp_field_get_value(proxy,sharedApi.proxyAssetBundleField,&currentBundle);
  if(proxyKey!=hash||(currentRequest&&currentRequest!=request)||currentBundle)return true;

  using RuntimeShapes::Scalar;
  if(!Scalar<uint8_t>(sharedApi.proxyIsLoading,proxy)||
      Scalar<uint8_t>(sharedApi.proxyIsSuccessToLoad,proxy)||
      Scalar<uint8_t>(sharedApi.proxyIsFailedToLoad,proxy)||
      Scalar<uint8_t>(sharedApi.proxyHasErrorOrUnloaded,proxy))return true;
  if(operation||!currentRequest)return false;
  // The game can drop its operation on either side of Unity completion.
  // Only hand the result to the proxy that still owns this exact request.
  void* args[]={RuntimeShapes::Alive(bundle)?bundle:nullptr};
  Call(sharedApi.proxyFinishWithBundle,proxy,args);
  Log("[DEMAND-PROXY-ASYNC-HANDOFF] key=%016llX request=%p bundle=%p gameFinishWithBundle=1",hash,request,args[0]);
  return true;
}
uint8_t SharedProxyLoadAsync(void* proxy,void* info){
  uint64_t hash=0;EiemDemandSharedGraph::Input input;std::shared_ptr<SharedScope> owner;void* manifest=nullptr;
  if(!SharedProxyInput(proxy,hash,input,&owner,&manifest))return originalSharedProxyLoadAsync(proxy,info);
  SharedLoadRouteScope route(manifest,owner,input,proxy);
  auto sequence=++sharedProxyLoadObservations;const bool report=sequence<=96;
  if(report)LogSharedProxyState("LoadAsync","before",hash,input,proxy);
  auto result=originalSharedProxyLoadAsync(proxy,info);
  if(!result){
    try{
      void* request=nullptr,*bundle=nullptr;il2cpp_field_get_value(proxy,sharedApi.proxyLoadRequestField,&request);
      il2cpp_field_get_value(proxy,sharedApi.proxyAssetBundleField,&bundle);
      auto loading=RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyIsLoading,proxy);
      auto succeeded=RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyIsSuccessToLoad,proxy);
      auto failed=RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyIsFailedToLoad,proxy);
      auto invalid=RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyHasErrorOrUnloaded,proxy);
      if(input.view&&loading&&!succeeded&&!failed&&!invalid&&!request&&!bundle){
        request=SubmitSharedInput(input,0,true,"proxy-lifecycle-fallback");
        if(request){
          il2cpp_field_set_value_object(proxy,sharedApi.proxyLoadRequestField,request);
          void* retained=nullptr;il2cpp_field_get_value(proxy,sharedApi.proxyLoadRequestField,&retained);
          if(retained==request){
            result=1;auto fallback=++sharedProxyFallbackLoads;
            if(fallback<=64)Log("[DEMAND-PROXY-LOAD-FALLBACK] key=%016llX name=%s request=%p gameUpdateLoading=1",
              hash,input.name.c_str(),request);
          }else Log("[DEMAND-PROXY-LOAD-GAP] phase=request-bind key=%016llX request=%p retained=%p",
            hash,request,retained);
        }else if(sharedApi.proxyFinishWithBundle){
          // A null native submission cannot be pumped: there is no request for
          // UpdateLoading to finish. Use the game's terminal failure path rather
          // than leaving every dependent Prefab waiting on an empty operation.
          void* args[]={nullptr};RuntimeShapes::Call(sharedApi.proxyFinishWithBundle,proxy,args);
          Log("[DEMAND-PROXY-LOAD-FAILED] key=%016llX name=%s gameFinishWithBundle=1 emptyRequestWait=0",
            hash,input.name.c_str());
        }
      }
    }catch(const std::exception& e){
      Log("[DEMAND-PROXY-LOAD-GAP] phase=LoadAsync-fallback key=%016llX reason=%s",hash,e.what());
    }catch(...){}
  }
  MarkSharedProxyActive(owner,hash);
  if(report){LogSharedProxyState("LoadAsync","after",hash,input,proxy);
    Log("[DEMAND-PROXY-LOAD-RETURN] method=LoadAsync key=%016llX result=%d",hash,int(result));}
  return result;
}
void SharedProxyUpdateLoading(void* proxy,void* info){
  uint64_t hash=0;EiemDemandSharedGraph::Input input;std::shared_ptr<SharedScope> owner;void* manifest=nullptr;
  if(!SharedProxyInput(proxy,hash,input,&owner,&manifest)){originalSharedProxyUpdateLoading(proxy,info);return;}
  SharedLoadRouteScope route(manifest,owner,input,proxy);
  auto sequence=++sharedProxyPumpObservations;const bool report=sequence<=96;
  if(report)LogSharedProxyState("UpdateLoading","before",hash,input,proxy);
  originalSharedProxyUpdateLoading(proxy,info);
  if(report)LogSharedProxyState("UpdateLoading","after",hash,input,proxy);
}
void SharedProxyLoadImmediate(void* proxy,void* info){
  uint64_t hash=0;EiemDemandSharedGraph::Input input;std::shared_ptr<SharedScope> owner;void* manifest=nullptr;
  if(!SharedProxyInput(proxy,hash,input,&owner,&manifest)){originalSharedProxyLoadImmediate(proxy,info);return;}
  SharedLoadRouteScope route(manifest,owner,input,proxy);
  auto sequence=++sharedProxyLoadObservations;const bool report=sequence<=96;
  if(report)LogSharedProxyState("_LoadImmediate","before",hash,input,proxy);
  bool completed=false;
  try{completed=CompleteSharedProxyImmediate(proxy,input);}catch(const std::exception& e){
    Log("[DEMAND-PROXY-LOAD-GAP] phase=LoadImmediate key=%016llX reason=%s",hash,e.what());
  }catch(...){}
  if(!completed)originalSharedProxyLoadImmediate(proxy,info);
  MarkSharedProxyActive(owner,hash);
  if(report)LogSharedProxyState("_LoadImmediate","after",hash,input,proxy);
}
// Sync _LoadBundleProxySync queries TryGetBundleDirectDeps (hooked by SharedDependencies),
// which already supplies synthetic edges and calls TreeSync + RetainBundleRef exactly once.
// Do NOT pre-queue synthetic edges here (doing so caused 2x retain / 2x release on shared
// vanilla shader bundles such as vfxbasev2.shader!).
void TreeSync(void* self,void* pack,void* main,int32_t depth,void* info){SharedRequestScope scope(EiemDemandDependencyScope::Boundary::BundleTree);ObserveTreeEntry("sync",self,main);uint64_t key=0;void* manifest=nullptr;std::shared_ptr<SharedScope> owner;EiemDemandSharedGraph::Input input;
  bool shared=SharedTreeInput(self,main,key,input,&owner,&manifest);auto ordinal=shared?++sharedLoadTreeMatches:0;if(shared&&ordinal<=128)
    Log("[DEMAND-SHARED-TREE-BEGIN] key=%016llX name=%s async=0 depth=%d",key,input.name.c_str(),depth);
  SharedDependencyRetainScope retains(main,owner,key,manifest,self);
  SharedTreeMetadataScope metadata(manifest,main,owner,input);
  originalTreeSync(self,pack,main,depth,info);
  retains.Publish();
  if(shared&&ordinal<=128)Log("[DEMAND-SHARED-TREE-END] key=%016llX name=%s async=0",key,input.name.c_str());}
void Tree(void* self,void* pack,void* main,int32_t group,int32_t depth,bool asynchronous,int32_t priority,void* info);
std::atomic<unsigned> sharedAsyncDependenciesQueued{0};
void QueueSharedAsyncDependencies(void* manager,void* pack,void* parent,int32_t group,int32_t depth,
    bool asynchronous,int32_t priority,void* manifest,const SharedScope& owner,
    const EiemDemandSharedGraph::Input& input,void* treeInfo){
  if(depth>=99)return;
  // Read the published edges, including dependencies attached to a reused
  // input by a later request group.
  const auto dependencies=owner.graph.Edges(input.key);
  if(dependencies.empty())return;
  int32_t operation=0;
  il2cpp_field_get_value(parent,sharedApi.proxyLoadingOperationField,&operation);
  if(operation||RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyIsSuccessToLoad,parent)||
      RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyIsLoading,parent)||
      RuntimeShapes::Scalar<uint8_t>(sharedApi.proxyIsFailedToLoad,parent))return;
  // The asynchronous tree reads the native manifest directly. Only the extra
  // graph edges need to be queued here. Each child still enters the same
  // native tree with the caller's group/priority and the native parent retain.
  std::set<uint64_t> original;
  if(input.versionedRoot){
    auto list=StartupDependencies::NewListForManifest(manifest);
    StartupDependencies::originalDirect(manifest,input.categorySource,list.Get(),StartupDependencies::api.directInfo);
    auto nativeDependencies=StartupDependencies::ReadList(list.Get());original.insert(nativeDependencies.begin(),nativeDependencies.end());
  }
  size_t queued=0;
  for(auto key:dependencies){
    uint64_t source=key;
    // A direct native edge already schedules its generation proxy. An
    // explicit carrier reached through a cached intermediary still needs
    // its own retain so the new PFB can resolve its current CAB.
    if(owner.bundleNamespace.Source(key,source)&&original.count(source))continue;
    if(!original.insert(key).second)continue;
    auto dependency=Ref::Make(SharedGetOrCreate(manager,key,true,sharedApi.proxyLookupInfo),false);
    Require(dependency.Get()&&dependency.Get()!=parent,"matched PFB dependency has no distinct game BundleProxy");
    Tree(manager,pack,dependency.Get(),group,depth+1,asynchronous,priority,treeInfo);
    void* args[]={parent};Call(sharedApi.proxyRetainBundleRef,dependency.Get(),args);
    ++queued;
  }
  if(queued&&++sharedAsyncDependenciesQueued<=128)
    Log("[DEMAND-SHARED-ASYNC-EDGES] key=%016llX queued=%zu gameGroup=%d depth=%d",input.key,queued,group,depth);
}
void Tree(void* self,void* pack,void* main,int32_t group,int32_t depth,bool asynchronous,int32_t priority,void* info){SharedRequestScope scope(EiemDemandDependencyScope::Boundary::BundleTree);ObserveTreeEntry("async",self,main);uint64_t key=0;void* manifest=nullptr;std::shared_ptr<SharedScope> owner;EiemDemandSharedGraph::Input input;
  bool shared=SharedTreeInput(self,main,key,input,&owner,&manifest);auto ordinal=shared?++sharedLoadTreeMatches:0;if(shared&&ordinal<=128)
    Log("[DEMAND-SHARED-TREE-BEGIN] key=%016llX name=%s async=%d group=%d depth=%d",key,input.name.c_str(),int(asynchronous),group,depth);
  SharedDependencyRetainScope retains(main,owner,key,manifest,self);
  if(shared&&owner)try{QueueSharedAsyncDependencies(self,pack,main,group,depth,asynchronous,priority,manifest,*owner,input,info);}
  catch(const std::exception& error){++gaps;Log("[DEMAND-SHARED-GAP] phase=async-tree-edges key=%016llX reason=%s",key,error.what());}
  SharedTreeMetadataScope metadata(manifest,main,owner,input);
  originalTree(self,pack,main,group,depth,asynchronous,priority,info);
  retains.Publish();
  if(shared&&ordinal<=128)Log("[DEMAND-SHARED-TREE-END] key=%016llX name=%s async=%d",key,input.name.c_str(),int(asynchronous));}
} } // namespace Entry::DemandLoadingProbe
#include "eiem_entry_demand_prefab_cache.h"
namespace Entry { namespace DemandLoadingProbe {
void* AssetTree(void* self,void* asset,int32_t group,bool asynchronous,int32_t priority,void* info){SharedRequestScope scope(EiemDemandDependencyScope::Boundary::AssetTree);
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandAssetTree);
  auto request=DemandLoadingProbe::PrefabAssetRequest(self,asset);
  performance.hit=bool(request.token);
  if(sharedInputsEnabled&&request.token){
    try{auto manifest=Call(StartupDependencies::api.managerManifest,self);auto state=Current(manifest);
      Require(state&&state->serial==request.scope,"Prefab request generation changed during preparation");
      if(PrepareDependencyGroup(state,request.bundle,nullptr)){
        uint64_t alias=0;auto prepared=ExistingShared(manifest);
        Require(prepared&&PublishedRootAlias(*prepared,request.bundle,alias),"matched Prefab has no generation proxy alias before native cache lookup");
        Log("[DEMAND-PREFAB-GENERATION-READY] scope=%llu source=%016llX alias=%016llX beforeAssetTree=1",
          (unsigned long long)request.scope,request.bundle,alias);
      }
    }catch(const std::exception& e){++gaps;Log("[DEMAND-SHARED-GAP] phase=prefab-before-cache bundle=%016llX reason=%s",request.bundle,e.what());}
  }
  ++sharedAssetTreeCalls;
  auto ordinal=++sharedAssetTreeObservations;if(ordinal<=16)Log("[DEMAND-SHARED-REQUEST] ordinal=%u group=%d async=%d nativeAssetProxy=%p",ordinal,group,int(asynchronous),asset);
  performance.Pause();return originalAssetTree(self,asset,group,asynchronous,priority,info);}
void ReportGameTextureMemory(int frame) noexcept {
  if(!textureMemoryApi.current)return;
  try{
    using RuntimeShapes::Scalar;
    auto bytes=[](void* method){return method?Scalar<uint64_t>(method):uint64_t(0);};
    const int active=textureMemoryApi.active?int(Scalar<uint8_t>(textureMemoryApi.active)!=0):-1;
    const float budget=textureMemoryApi.budget?Scalar<float>(textureMemoryApi.budget):-1.f;
    Log("[GAME-TEXTURE-MEMORY] frame=%d streamingActive=%d budgetMB=%.1f currentBytes=%llu desiredBytes=%llu targetBytes=%llu hasDesired=%d hasTarget=%d scope=allGameTextures",
      frame,active,double(budget),(unsigned long long)bytes(textureMemoryApi.current),
      (unsigned long long)bytes(textureMemoryApi.desired),(unsigned long long)bytes(textureMemoryApi.target),
      int(bool(textureMemoryApi.desired)),int(bool(textureMemoryApi.target)));
  }catch(const std::exception& error){
    textureMemoryApi.current=nullptr;
    Log("[GAME-TEXTURE-MEMORY] disabled=1 reason=%s",error.what());
  }
}
bool SampleTextureStreamingMemory(uint64_t& curBytes,uint64_t& desiredBytes,
                                  uint64_t& targetBytes,uint64_t& nonStreamBytes,
                                  bool& hasNonStream,float& budgetMb,
                                  bool& streamingActive) noexcept {
  if(!textureMemoryApi.current||!RuntimeShapes::Main())return false;
  try{
    using RuntimeShapes::Scalar;
    curBytes=Scalar<uint64_t>(textureMemoryApi.current);
    desiredBytes=textureMemoryApi.desired?Scalar<uint64_t>(textureMemoryApi.desired):0ULL;
    targetBytes=textureMemoryApi.target?Scalar<uint64_t>(textureMemoryApi.target):0ULL;
    hasNonStream=(textureMemoryApi.nonStreaming!=nullptr);
    nonStreamBytes=hasNonStream?Scalar<uint64_t>(textureMemoryApi.nonStreaming):0ULL;
    streamingActive=textureMemoryApi.active&&(Scalar<uint8_t>(textureMemoryApi.active)!=0);
    budgetMb=textureMemoryApi.budget?Scalar<float>(textureMemoryApi.budget):0.f;
    return true;
  }catch(...){
    textureMemoryApi.current=nullptr;
    return false;
  }
}
EiemPerf::AuthorTelemetryStatus CollectAuthorTelemetry(
    const std::string& modId, EiemPerf::AuthorTelemetry& out,
    std::unordered_set<std::string>* seenInstalledTexKeys
#if !defined(EIEM_SPLIT_TU_BUILD)
    = nullptr
#endif
    ,
    std::unordered_set<std::string>* seenActiveTexKeys
#if !defined(EIEM_SPLIT_TU_BUILD)
    = nullptr
#endif
) noexcept {
  try{
    auto gen=CurrentInstalledGeneration();
    if(!gen)return EiemPerf::AuthorTelemetryStatus::NotFound;
    auto it=gen->authors.find(modId);
    if(it==gen->authors.end()||!it->second||!it->second->catalog)
      return EiemPerf::AuthorTelemetryStatus::NotFound;
    const bool ok=it->second->catalog->CollectTelemetry(
        out.declaredTextures,out.loadedTextures,out.maxTextureDim,
        out.textures4K,out.textures8K,out.nonStreamTextures,
        out.loadedVramBytes,out.uniqueInstalledVramBytes,out.uniqueActiveVramBytes,
        out.loadedMeshVertices,out.loadedBlendShapes,out.uniqueMeshFiles,
        seenInstalledTexKeys,seenActiveTexKeys);
    return ok ? EiemPerf::AuthorTelemetryStatus::Ok : EiemPerf::AuthorTelemetryStatus::LockBusy;
  }catch(...){
    return EiemPerf::AuthorTelemetryStatus::NotFound;
  }
}
void ReportBoundTextureMips(int frame) noexcept {
  if(!textureMemoryApi.streaming||
     !FullResourceReload::api.textureIds||!FullResourceReload::api.textureById||
     RuntimeShapes::bound.empty())return;
  try {
    // Inspect one existing binding per sample using portable unordered_map traversal.
    static void* previous=nullptr;
    auto it=previous?RuntimeShapes::bound.find(previous):RuntimeShapes::bound.end();
    if(it!=RuntimeShapes::bound.end())++it;
    if(it==RuntimeShapes::bound.end())it=RuntimeShapes::bound.begin();
    previous=it->first;
    const auto& binding=it->second;
    auto renderer=binding.renderer.Get();
    if(!RuntimeShapes::Alive(renderer))return;
    auto material=Ref::Make(RendererCompositor::UnwrappedBaseMaterial(renderer),false);
    if(!RuntimeShapes::Alive(material.Get()))return;
    auto ids=Ref::Make(Call(FullResourceReload::api.textureIds,material.Get()),false);
    size_t count=0;
    if(!ArrayLength(ids.Get(),&count)||count>128)return;
    using RuntimeShapes::Scalar;
    std::set<void*> seen;
    for(auto id:RuntimeShapes::Array<int32_t>(ids.Get(),count)){
      void* args[]={&id};
      auto texture=Ref::Make(Call(FullResourceReload::api.textureById,material.Get(),args),false);
      auto object=texture.Get();
      if(!RuntimeShapes::Alive(object)||il2cpp_object_get_class(object)!=textureMemoryApi.texture2dClass||
         !seen.insert(object).second)continue;
      const bool stream=Scalar<uint8_t>(textureMemoryApi.streaming,object)!=0;
      const auto loaded=stream&&textureMemoryApi.loadedMip?Scalar<int>(textureMemoryApi.loadedMip,object):-1;
      const auto desired=stream&&textureMemoryApi.desiredMip?Scalar<int>(textureMemoryApi.desiredMip,object):-1;
      Log("[BOUND-TEXTURE-MIPS] frame=%d part=%s texture=%s streaming=%d loadedMip=%d desiredMip=%d",
        frame,binding.marker.c_str(),String(Call(RuntimeShapes::api.name,object)).c_str(),int(stream),loaded,desired);
    }
  }catch(const std::exception& error){
    textureMemoryApi.streaming=nullptr;
    Log("[BOUND-TEXTURE-MIPS] disabled=1 reason=%s",error.what());
  }
}
void ReportShared(int frame){
  if(frame%300)return;size_t graphInputs=0;std::vector<std::shared_ptr<SharedScope>> active;
  {std::lock_guard<std::mutex> lock(mutex);for(const auto& row:sharedScopes)active.push_back(row.second);}
  for(const auto& scope:active)graphInputs+=scope->graph.Size();
  Log("[DEMAND-SHARED-STATS] frame=%d graphInputs=%zu proxyMatches=%u dependencyQueries=%llu queueCalls=%llu queueFastRejects=%llu queueRelevant=%llu queueExpansions=%llu queueAppends=%llu queueCacheHits=%llu queueCacheMisses=%llu nativeCacheHits=%llu nativeCacheMisses=%llu readinessCalls=%llu readinessTrue=%llu readinessFalse=%llu readinessTransitions=%u treeMatches=%llu assetTreeCalls=%llu proxyLoadObservations=%llu proxyPumpObservations=%llu operationUpdates=%llu proxyRetireObservations=%llu flagQueries=%llu categoryQueries=%llu vfsRouteMatches=%llu loadAttempts=%llu loadMatches=%llu loadSubmits=%llu loadCompletions=%llu loadFailures=%llu pendingLoads=%llu",
    frame,graphInputs,sharedProxyObservations.load(),sharedDependencyQueries.load(),sharedQueueCalls.load(),sharedQueueFastRejects.load(),sharedQueueRelevant.load(),sharedQueueExpandCalls.load(),sharedQueueAppends.load(),sharedQueueCacheHits.load(),sharedQueueCacheMisses.load(),
    sharedNativeCacheHits.load(),sharedNativeCacheMisses.load(),sharedReadyCalls.load(),sharedReadyTrueCalls.load(),sharedReadyFalseCalls.load(),sharedDependencyWaitObservations.load(),
     sharedLoadTreeMatches.load(),sharedAssetTreeCalls.load(),sharedProxyLoadObservations.load(),sharedProxyPumpObservations.load(),sharedOperationUpdateCalls.load(),sharedProxyRetireObservations.load(),sharedFlagQueries.load(),sharedCategoryQueries.load(),sharedVfsRouteMatches.load(),sharedLoadAttempts.load(),sharedLoadMatches.load(),sharedLoadSubmits.load(),
    sharedLoadCompletions.load(),sharedLoadFailures.load(),sharedPendingLoads.load());
  if(settings.Get().detailedDiagnostics){
    ReportGameTextureMemory(frame);
    ReportBoundTextureMips(frame);
  }
}
void RetireSharedRootsLocked(const std::shared_ptr<SharedScope>& shared,const uint64_t* hashes,size_t count,
    bool proxyRetired,bool queued) {
  // Empty drains are common on preparation exits. A batch key identifies its first request.
  if(!count)return;
  EiemFrameTrace::Span trace(EiemFrameTrace::Kind::Reclaim,hashes[0]);
  struct RetireGuard {
    std::shared_ptr<SharedScope> s;
    explicit RetireGuard(const std::shared_ptr<SharedScope>& v):s(v){s->activeRetires.fetch_add(1,std::memory_order_acq_rel);}
    ~RetireGuard(){s->activeRetires.fetch_sub(1,std::memory_order_acq_rel);}
  } retireGuard(shared);
  size_t retired=0,prepared=0,active=0,authored=0;
  uint64_t first=0;
  for(size_t i=0;i<count;++i){
    const auto hash=hashes[i];
    uint64_t rootHash=hash,alias=0;
    shared->bundleNamespace.Source(hash,rootHash);
    const bool originalOfPublishedRoot=rootHash==hash&&PublishedRootAlias(*shared,hash,alias);
    bool wasActive=false;
    {
      std::lock_guard<std::mutex> lock(shared->lifetimeMutex);
      if(queued&&!shared->pendingRetires.erase(hash))continue; // A new load cancelled this clear.
      if(originalOfPublishedRoot)continue;
      wasActive=shared->activeAuthorProxies.count(hash)!=0;
      if(proxyRetired){
        shared->activeAuthorProxies.erase(hash);
        shared->pendingRetires.erase(hash);
        shared->dependencySelections.erase(hash);
        shared->dependencyWaits.erase(hash);
      }
    }
    const bool wasPrepared=shared->preparedGroups.erase(rootHash)!=0;
    if(wasPrepared)shared->FastErasePrepared(rootHash);
    const bool wasAuthored=shared->graph.Contains(hash);
    {std::lock_guard<std::mutex> lock(shared->usageMutex);
      if(!shared->effectRoots.count(rootHash)&&(proxyRetired||!wasActive))shared->rootUsage.erase(rootHash);}
    if(!wasPrepared&&!wasActive&&!wasAuthored)continue;
    if(!retired)first=hash;
    ++retired;prepared+=wasPrepared;active+=wasActive;authored+=wasAuthored;
  }
  if(!retired)return;
  const auto before=shared->graph.Size();
  std::vector<uint64_t> roots;roots.reserve(shared->preparedGroups.size());
  for(const auto& row:shared->preparedGroups)roots.push_back(row.first);
  for(const auto& row:shared->effectRoots)roots.push_back(row.first);
  {std::lock_guard<std::mutex> lock(shared->lifetimeMutex);roots.insert(roots.end(),shared->activeAuthorProxies.begin(),shared->activeAuthorProxies.end());}
  // Prepared groups are keyed by native source, while the game caches their
  // generation aliases. Reusing a loaded proxy need not emit another load
  // callback. Keep both identities reachable until their real owner retires.
  const auto nativeRoots=roots.size();
  for(size_t i=0;i<nativeRoots;++i){uint64_t alias=0;if(shared->bundleNamespace.Alias(roots[i],alias))roots.push_back(alias);}
  auto evicted=shared->graph.RetireUnreachable(roots);
  EiemFrameTrace::Reclaimed(evicted.inputs,evicted.viewBytes);
  shared->generationNames=std::move(evicted.liveGenerationNames);
  // Reusing a prepared carrier skips assembly. Its target and Part records
  // are still required when another Prefab is built against that carrier.
  auto liveMods=std::move(evicted.liveAssemblyMods);
  std::set<std::string> liveMaterials;
  {
    std::lock_guard<std::mutex> lock(mutex);
    for(auto source:evicted.versionedSources){
      auto record=registry.Find(shared->serial,source);
      if(!record.token)continue;
      registry.Retire(shared->serial,source);
      auto pending=preparedInputs.find(record.token);
      if(pending!=preparedInputs.end()){
        pending->second->blocked=true;pending->second->ready=true;
        preparedInputs.erase(pending);preparedReady.notify_all();
      }
    }
  }
  std::vector<std::pair<uint64_t,uint64_t>> retiredRoutes;
  {std::lock_guard<std::mutex> lock(shared->vfsRouteMutex);for(auto it=shared->vfsRoutes.begin();it!=shared->vfsRoutes.end();){
      EiemDemandSharedGraph::Input input;if(!shared->graph.Find(it->second,input)){
        retiredRoutes.emplace_back(it->first,it->second);it=shared->vfsRoutes.erase(it);
      }else ++it;}}
  if(!retiredRoutes.empty()){std::lock_guard<std::mutex> lock(sharedVfsRouteIndexMutex);
    for(const auto& route:retiredRoutes){auto found=sharedVfsRouteIndex.find(route.first);
      if(found!=sharedVfsRouteIndex.end()&&found->second.owner.lock()==shared&&found->second.key==route.second)
        sharedVfsRouteIndex.erase(found);}}
  std::set<Identity> liveLogicalDependencies;
  {std::lock_guard<std::mutex> lock(shared->usageMutex);for(const auto& row:shared->rootUsage){liveMods.insert(row.second.mods.begin(),row.second.mods.end());
    liveMaterials.insert(row.second.materials.begin(),row.second.materials.end());
    liveLogicalDependencies.insert(row.second.logicalDependencies.begin(),row.second.logicalDependencies.end());}}
  size_t materialCacheEvictions=0,logicalCacheEvictions=0;
  for(auto it=shared->materialVariants.begin();it!=shared->materialVariants.end();)if(!liveMaterials.count(it->first)){
    it=shared->materialVariants.erase(it);++materialCacheEvictions;}else ++it;
  for(auto it=shared->logicalDependencies.begin();it!=shared->logicalDependencies.end();)if(!liveLogicalDependencies.count(it->first)){
    it=shared->logicalDependencies.erase(it);++logicalCacheEvictions;}else ++it;
  if(roots.empty()&&shared->planner){shared->planner->cabKeys.clear();shared->planner->inspectedBundleDirectories.clear();}
  std::vector<std::shared_ptr<EiemDemandAuthorResources::Catalog>> catalogs;
  // The generation's Catalogs are shared by all native scopes. Trim only
  // unleased assets even when another target of the same Mod remains alive.
  if(shared->manifest->catalog)for(const auto& row:shared->manifest->catalog->authors)
    if(row.second->catalog)catalogs.push_back(row.second->catalog);
  size_t removedMods=0;
  {
    std::lock_guard<std::mutex> lock(mutex);auto found=authors.find(shared->serial);
    if(found!=authors.end()){
      std::set<std::string> removed;
      for(auto it=found->second.begin();it!=found->second.end();)if(!liveMods.count(it->first)){
        if(it->second.author&&it->second.author->catalog&&std::find(catalogs.begin(),catalogs.end(),it->second.author->catalog)==catalogs.end())catalogs.push_back(it->second.author->catalog);
        removed.insert(it->first);it=found->second.erase(it);++removedMods;
      }else ++it;
      if(found->second.empty())authors.erase(found);
      if(!removed.empty()){
        auto parts=scopeParts.find(shared->serial);if(parts!=scopeParts.end())parts->second.erase(
          std::remove_if(parts->second.begin(),parts->second.end(),[&](const auto& part){
            for(const auto& mod:removed){const auto prefix=EiemComposedPackage::Prefix(mod);if(part.part.rfind(prefix,0)==0)return true;}
            return false;
          }),parts->second.end());
        if(parts!=scopeParts.end()&&parts->second.empty())scopeParts.erase(parts);
      }
    }
    if(liveMods.empty())scopeParts.erase(shared->serial);
  }
  EiemDemandAuthorResources::Catalog::CacheCounts cached;
  for(const auto& catalog:catalogs){auto counts=catalog->TrimUnusedAssetCaches();cached.meshes+=counts.meshes;cached.textures+=counts.textures;
    cached.materials+=counts.materials;cached.physics+=counts.physics;}
  const auto sequence=sharedProxyRetireObservations.fetch_add(retired,std::memory_order_relaxed);
  if(sequence<256)Log("[DEMAND-LIFETIME-RECLAIM] scope=%llu key=%016llX retired=%zu authoredInput=%zu preparedRoot=%zu activeProxy=%zu liveRoots=%zu graphInputs=%zu->%zu evictedViews=%zu evictedViewBytes=%zu evictedDependencyNodes=%zu releasedMods=%zu catalogMeshes=%zu catalogTextures=%zu catalogMaterials=%zu catalogPhysics=%zu materialVariants=%zu logicalDependencies=%zu",
    shared->serial,first,retired,authored,prepared,active,roots.size(),before,shared->graph.Size(),evicted.inputs,evicted.viewBytes,evicted.dependencyNodes,
    removedMods,cached.meshes,cached.textures,cached.materials,cached.physics,materialCacheEvictions,logicalCacheEvictions);
}
void RetireSharedLocked(const std::shared_ptr<SharedScope>& shared,uint64_t hash,bool proxyRetired=true){
  RetireSharedRootsLocked(shared,&hash,1,proxyRetired,false);
}
void DrainPendingSharedRetiresLocked(const std::shared_ptr<SharedScope>& shared,uint64_t requestedSource=0) noexcept {
  try{
    uint64_t requestedAlias=0;
    if(requestedSource)shared->bundleNamespace.Alias(requestedSource,requestedAlias);
    std::vector<uint64_t> pending;
    {std::lock_guard<std::mutex> lock(shared->lifetimeMutex);
      pending.reserve(shared->pendingRetires.size());
      for(auto hash:shared->pendingRetires)if(hash!=requestedSource&&hash!=requestedAlias)pending.push_back(hash);}
    RetireSharedRootsLocked(shared,pending.data(),pending.size(),true,true);
  }catch(const std::exception& e){Log("[DEMAND-LIFETIME-GAP] phase=deferred-retire reason=%s",e.what());}
   catch(...){Log("[DEMAND-LIFETIME-GAP] phase=deferred-retire reason=unknown");}
}
// Every preparation exit, including negative hits and exceptions, has the
// same retirement boundary. An explicit unlock must drain before releasing
// the lock; the frame pump covers a clear arriving during the final unlock.
struct SharedPreparation {
  std::shared_ptr<SharedScope> shared;
  std::unique_lock<std::mutex> lock;
  uint64_t requestedSource;
  explicit SharedPreparation(std::shared_ptr<SharedScope> value,uint64_t source=0,bool wait=true)
    :shared(std::move(value)),lock(shared->preparation,std::defer_lock),requestedSource(source){
    if(wait) {
      EiemFrameTrace::Span waitSpan(EiemFrameTrace::Kind::PrepareWait,source);
      lock.lock();
    } else (void)lock.try_lock();
  }
  ~SharedPreparation(){if(lock.owns_lock())DrainPendingSharedRetiresLocked(shared,requestedSource);}
  void unlock(){DrainPendingSharedRetiresLocked(shared,requestedSource);lock.unlock();}
};
std::atomic<unsigned> totalActivePreparations{0};
void PumpSharedRetirements() noexcept {
  if(!sharedRetirementsPending.load(std::memory_order_relaxed))return;
  if(!sharedRetirementsPending.exchange(false,std::memory_order_acq_rel))return;
  try{
    if(!RuntimeShapes::Main()){sharedRetirementsPending.store(true,std::memory_order_release);return;}
    std::vector<std::shared_ptr<SharedScope>> pending;
    {std::lock_guard<std::mutex> lock(mutex);for(const auto& row:sharedScopes)pending.push_back(row.second);}
    for(const auto& shared:pending){
      {std::lock_guard<std::mutex> lifetime(shared->lifetimeMutex);if(shared->pendingRetires.empty())continue;}
      // Never wait for a worker or run RetireSharedLocked under the registry
      // mutex: retirement itself uses that mutex to release author caches.
      std::unique_lock<std::mutex> preparation(shared->preparation,std::try_to_lock);
      if(preparation.owns_lock())DrainPendingSharedRetiresLocked(shared);
      else sharedRetirementsPending.store(true,std::memory_order_release);
    }
  }catch(const std::exception& e){sharedRetirementsPending.store(true,std::memory_order_release);Log("[DEMAND-LIFETIME-GAP] phase=frame-retire reason=%s",e.what());}
   catch(...){sharedRetirementsPending.store(true,std::memory_order_release);Log("[DEMAND-LIFETIME-GAP] phase=frame-retire reason=unknown");}
}
void MarkSharedProxyActive(const std::shared_ptr<SharedScope>& shared,uint64_t hash) {
  if(!shared)return;std::lock_guard<std::mutex> lock(shared->lifetimeMutex);shared->pendingRetires.erase(hash);shared->activeAuthorProxies.insert(hash);
}
void QueueSharedRetire(const std::shared_ptr<SharedScope>& shared,uint64_t hash){
  std::lock_guard<std::mutex> lock(shared->lifetimeMutex);shared->pendingRetires.insert(hash);
  sharedRetirementsPending.store(true,std::memory_order_release);
}
void ObserveSharedRetire(void* manifest,uint64_t hash) noexcept {
  if(!sharedInputsEnabled.load(std::memory_order_acquire)||!MayBeTrackedClearKey(hash))return;
  try{
    auto shared=ExistingShared(manifest,hash);
    if(!shared)return;
    bool tracked=shared->graph.Contains(hash);
    if(!tracked){
      uint64_t alias=0;
      if(PublishedRootAlias(*shared,hash,alias))tracked=true;
    }
    if(!tracked){
      std::lock_guard<std::mutex> lock(shared->lifetimeMutex);
      tracked=shared->activeAuthorProxies.count(hash)!=0;
    }
    if(tracked)QueueSharedRetire(shared,hash);
  }catch(const std::exception& e){Log("[DEMAND-LIFETIME-GAP] phase=retire-observation reason=%s",e.what());}
   catch(...){Log("[DEMAND-LIFETIME-GAP] phase=retire-observation reason=unknown");}
}
void Watchdog() noexcept {
  if(!totalActivePreparations.load(std::memory_order_relaxed))return;
  try {
    std::vector<std::pair<uint64_t,std::shared_ptr<SharedScope>>> active;
    {std::lock_guard<std::mutex> lock(mutex);for(const auto& row:sharedScopes)active.push_back(row);}
    const auto now=GetTickCount64();
    for(const auto& row:active){const auto& scope=row.second;
      if(!scope->activePreparations.load(std::memory_order_relaxed))continue;
      const auto started=scope->preparationStarted.load(std::memory_order_relaxed);
      if(!started||now-started<1000)continue;
      auto reported=scope->watchdogReported.load(std::memory_order_relaxed);
      if(now-reported<2000||!scope->watchdogReported.compare_exchange_strong(reported,now,std::memory_order_relaxed))continue;
      const auto phase=scope->activePhase.load(std::memory_order_relaxed);
      Log("[DEMAND-SHARED-WATCHDOG] scope=%llu root=%016llX stageKey=%016llX phase=%s elapsedMs=%llu waitingPreparations=%u mainThreadMayBeInsidePreparation=1",
        row.first,scope->activeRoot.load(std::memory_order_relaxed),scope->activeKey.load(std::memory_order_relaxed),phase?phase:"unknown",
        now-started,scope->waitingPreparations.load(std::memory_order_relaxed));
    }
  }catch(const std::exception& e){Log("[DEMAND-SHARED-WATCHDOG-GAP] reason=%s",e.what());}
   catch(...){Log("[DEMAND-SHARED-WATCHDOG-GAP] reason=unknown");}
}
struct DependencyGroup {
  std::shared_ptr<Manifest> manifest;std::shared_ptr<SharedScope> shared;void* prototype=nullptr;uint64_t root=0,consumer=0;
  bool poolSources=false;
  std::vector<std::pair<uint64_t,std::string>> pendingCabHints;
  ~DependencyGroup() noexcept {
    // Release cabs first so GroupSource refcounts drop to 1 before returning to pooledSources!
    cabs.clear();
    if(!pendingCabHints.empty()){
      try{ GlobalCabHintStore().RememberPairs(pendingCabHints); }catch(...){}
    }
    if(poolSources&&manifest&&manifest->meshRoutes){
      const bool unwinding=std::uncaught_exceptions()>0;
      try{
        auto& routes=*manifest->meshRoutes;
        for(auto& [k,src]:sources){
          if(unwinding&&k==openingKey)continue;
          if(src&&src.use_count()==1)routes.ReturnSource(std::move(src));
        }
      }catch(...){}
    }
  }
  const char* phase="group-initialization";
  uint64_t openingKey=0;std::string openingName;
  std::unique_lock<std::mutex>* scopeTransaction=nullptr;
  std::vector<uint64_t> keys;
  std::map<uint64_t,std::shared_ptr<GroupSource>> sources;
  EiemDemandTargetLookup::Inspection targetInspection;
  PreparationComposition composition;
  EiemBundleDependencies::Keys native,edges;
  std::set<uint64_t> incompleteNative;
  EiemBundleDependencies::Keys directNative;
  std::map<std::string,std::pair<std::shared_ptr<GroupSource>,size_t>> cabs;
  std::map<std::pair<uint64_t,NativeReference>,std::string> materialSlotNames;
  std::map<std::tuple<uint64_t,NativeReference,std::string>,bool> materialSlotPaths;
  Bytes schedulingPack;
  // Private native logic can bind different shared resources while retaining
  // byte-identical source archives. Its own members need a resource identity
  // before the common installed-generation isolation is applied.
  EiemNativeGenerationIdentity::Names privateMembers;
  std::vector<EiemDemandSharedGraph::Input> inputs;
  EiemDemandSharedGraph::PreparedRootViews prepared;
  std::set<uint64_t> pendingTokens;
  std::set<std::string> usedMods,usedMaterials;
  std::vector<std::shared_ptr<const EiemDemandAuthorResources::Texture>> usedTextures;
  std::map<std::string,EiemNativeStandaloneInput::Input> newMaterialVariants;
  std::map<std::string,uint64_t> materialSourceBundles;
  std::set<Identity> usedLogicalDependencies;
  size_t headerReads=0,materials=0;
  double headerReadMs=0.0,materialBuildMs=0.0,texturePrepMs=0.0;
  std::optional<uint64_t> metadataLeaf;
  bool useHeapList=false;
  void Stage(const char* value,uint64_t key=0){phase=value;if(shared){shared->activePhase.store(value,std::memory_order_relaxed);if(key)shared->activeKey.store(key,std::memory_order_relaxed);}}
  const std::vector<uint64_t>& Native(uint64_t key){
    auto found=native.find(key);if(found!=native.end())return found->second;
    std::vector<uint64_t> dependencies;
    if(!shared->graph.Native(key,dependencies)){
      bool complete=false;dependencies=NativeDependencies(manifest->object.Get(),key,prototype,complete,useHeapList);
      if(!complete)incompleteNative.insert(key);
    }
    return native.emplace(key,std::move(dependencies)).first->second;
  }
  const std::vector<uint64_t>& DirectNative(uint64_t key){
    static const std::vector<uint64_t> empty;
    if(!key||!StartupDependencies::originalDirect)return empty;
    auto found=directNative.find(key);if(found!=directNative.end())return found->second;
    auto list=(useHeapList&&StartupDependencies::CanNewHeapList())
        ?StartupDependencies::NewHeapList()
        :(prototype?StartupDependencies::NewList(prototype):StartupDependencies::NewListForManifest(manifest->object.Get()));
    if(!StartupDependencies::originalDirect(manifest->object.Get(),key,list.Get(),StartupDependencies::api.directInfo))return empty;
    return directNative.emplace(key,StartupDependencies::ReadList(list.Get())).first->second;
  }
  uint64_t MetadataLeaf(){
    if(metadataLeaf)return *metadataLeaf;
    metadataLeaf=0;
    // The native tree inlines its manifest lookup. A standalone input owns
    // only its published graph edges, so borrow a real entry proven to have
    // no native children for that lookup. Its proxy and operation keep their
    // distinct generation key outside the native tree call.
    const auto isLeaf=[&](uint64_t key){
      DirectNative(key);
      auto direct=directNative.find(key);
      return direct!=directNative.end()&&direct->second.empty();
    };
    auto found=std::find_if(keys.begin(),keys.end(),isLeaf);
    if(found!=keys.end())metadataLeaf=*found;
    else if(root){
      if(isLeaf(root))metadataLeaf=root;
      else{
        const auto& closure=Native(root);
        auto leaf=std::find_if(closure.begin(),closure.end(),isLeaf);
        if(leaf!=closure.end())metadataLeaf=*leaf;
      }
    }
    return *metadataLeaf;
  }
  std::shared_ptr<GroupSource> Open(uint64_t key){auto prior=sources.find(key);if(prior!=sources.end())return prior->second;
    EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandOpen);
    auto& planner=shared->Planner();
    openingKey=key;openingName.clear();auto failure=planner.preparationFailures.find(key);if(failure!=planner.preparationFailures.end())std::rethrow_exception(failure->second);
    if(auto pooled=manifest&&manifest->meshRoutes?manifest->meshRoutes->AcquireSource(key):nullptr){
      openingName=pooled->name;
      for(size_t i=0;i<pooled->reader->directory.members.size();++i){
        const auto& member=pooled->reader->directory.members[i];
        if(member.flags&4){
          cabs.emplace(member.name,std::make_pair(pooled,i));
          planner.cabKeys.emplace(member.name,key);
        }
      }
      planner.inspectedBundleDirectories.insert(key);
      sources.emplace(key,pooled);return pooled;
    }
    const auto openBegin=std::chrono::steady_clock::now();
    auto source=std::make_shared<GroupSource>();source->key=key;
    NativeMeshRoutes::CachedVfsEntry sharedVfs{};
    if(auto vfsIt=planner.vfsEntries.find(key);vfsIt!=planner.vfsEntries.end()){
      source->name=vfsIt->second.name;openingName=source->name;
      source->physical=vfsIt->second.physical;
      source->offset=vfsIt->second.offset;
      source->length=vfsIt->second.length;
    }else if(manifest->meshRoutes&&manifest->meshRoutes->ReadVfs(key,sharedVfs)){
      source->name=sharedVfs.name;openingName=source->name;
      source->physical=sharedVfs.physical;
      source->offset=sharedVfs.offset;
      source->length=sharedVfs.length;
      if(planner.vfsEntries.size()<SharedScope::ActiveScopePlanner::kMaxCacheEntries)
        planner.vfsEntries.emplace(key,SharedScope::CachedVfsEntry{source->name,source->physical,source->offset,source->length});
    }else{
      Stage("open-bundle-name",key);void* args[]={&key};source->name=String(Call(StartupDependencies::api.bundleName,manifest->object.Get(),args));openingName=source->name;
      Stage("open-vfs-singleton");auto vfs=Call(sharedApi.vfsInstance);Require(vfs,"shared native VFS singleton absent");
      auto label=Ref::Make(il2cpp_string_new(("Data/Bundles/Windows/"+source->name).c_str()),false);Bytes info(sharedApi.infoSize);void* query[]={label.Get(),info.data()};
      Stage("query-vfs-entry");Require(RuntimeShapes::Scalar<unsigned char>(sharedApi.vfsQuery,vfs,query),"requested native dependency has no VFS entry: "+source->name);
      Stage("read-vfs-range");
      memcpy(&source->offset,info.data()+sharedApi.offset,sharedApi.offsetWidth);memcpy(&source->length,info.data()+sharedApi.length,sharedApi.lengthWidth);
      Require(source->length&&source->length<=SIZE_MAX&&source->offset<=INT64_MAX,"requested native dependency VFS range differs");
      using StringGetter=void*(*)(void*,void*);using BoolGetter=unsigned char(*)(void*,void*);
      Stage("check-vfs-encryption");Require(!((BoolGetter)((MInfo*)sharedApi.vfsEncrypted)->mp)(info.data(),sharedApi.vfsEncrypted),"encrypted VFS dependency requires the game's decoded input boundary");
      Stage("resolve-vfs-physical-path");
      source->physical=String(((StringGetter)((MInfo*)sharedApi.vfsPhysical)->mp)(info.data(),sharedApi.vfsPhysical));
      if(planner.vfsEntries.size()<SharedScope::ActiveScopePlanner::kMaxCacheEntries)
        planner.vfsEntries.emplace(key,SharedScope::CachedVfsEntry{source->name,source->physical,source->offset,source->length});
      if(manifest->meshRoutes)
        manifest->meshRoutes->RememberVfs(key,NativeMeshRoutes::CachedVfsEntry{source->name,source->physical,source->offset,source->length});
    }
    Stage("open-vfs-file");source->file=std::make_shared<R::File>(std::filesystem::u8path(source->physical),source->offset);Require(source->length<=source->file->Size(),"native dependency exceeds VFS backing file");
    Stage("parse-native-directory");R::Limits limits;limits.blockBytes=8*1024*1024;limits.metadataBytes=8*1024*1024;limits.fieldBytes=4*1024*1024;limits.cacheBytes=1024*1024;limits.readBytes=32*1024*1024;
    auto file=source->file;
    try{
      source->reader=std::make_unique<R::Reader>(size_t(source->length),[file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);},limits);
    }catch(const EiemNativeViewWriter::UnsupportedStorageFlags& error){
      file->VerifyStable();
      RememberPreparationFailure(*shared,key,std::current_exception());
      Log("[DEMAND-NATIVE-FORMAT-GAP] bundle=%016llX name=%s reason=%s originalInputPreserved=1 failureCachedForManifest=1",
        key,source->name.c_str(),error.what());
      throw;
    }
    const bool firstInspection=!planner.inspectedBundleDirectories.count(key);
    if(firstInspection)source->file->VerifyStable();
    // Validate the entire directory before publishing a candidate's CABs.
    Stage("index-native-cabs");
    for(const auto& member:source->reader->directory.members)if(member.flags&4){
      auto local=cabs.find(member.name);
      Require(local==cabs.end()||local->second.first->key==key,"native CAB belongs to multiple requested bundles");
      auto prior=planner.cabKeys.find(member.name);
      Require(prior==planner.cabKeys.end()||prior->second==key,"native CAB changed requested bundle within one manifest generation");
    }
    Stage("register-native-cabs");
    for(size_t i=0;i<source->reader->directory.members.size();++i){const auto& member=source->reader->directory.members[i];if(!(member.flags&4))continue;
      cabs.emplace(member.name,std::make_pair(source,i));planner.cabKeys.emplace(member.name,key);}
    if(firstInspection&&manifest->meshRoutes){
      std::vector<std::string> memberCabs;
      for(const auto& member:source->reader->directory.members)if(member.flags&4)memberCabs.push_back(member.name);
      manifest->meshRoutes->RememberBundleCabs(key,memberCabs,&pendingCabHints);
    }
    planner.inspectedBundleDirectories.insert(key);
    Stage("cache-vfs-input");sources.emplace(key,source);++headerReads;
    headerReadMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-openBegin).count();
    return source;
  }
  std::pair<std::shared_ptr<GroupSource>,size_t> DependencySource(const std::string& cab,uint64_t sourceBundle=0){Stage("resolve-native-dependency-source");
    auto local=cabs.find(cab);if(local!=cabs.end()){Native(local->second.first->key);return local->second;}
    auto candidates=EiemDemandDependencySource::CandidateKeys(keys,native);
    if(incompleteNative.count(root)||incompleteNative.count(sourceBundle)){
      const auto& direct=DirectNative(sourceBundle);
      for(auto key:direct)if(std::find(candidates.begin(),candidates.end(),key)==candidates.end())candidates.push_back(key);
    }
    // A previous Mod generation can nominate the same game bundle without
    // rewalking the closure. Opening it must still prove the CAB is there.
    uint64_t hint=0;
    {
      std::lock_guard<std::mutex> lock(manifest->meshRoutes->mutex);
      auto known=manifest->meshRoutes->cabHints.find(cab);
      if(known!=manifest->meshRoutes->cabHints.end())hint=known->second;
    }
    if(!hint)hint=GlobalCabHintStore().Lookup(cab);
    auto& planner=shared->Planner();
    auto found=EiemDemandDependencySource::Resolve(cab,candidates,cabs,planner.cabKeys,planner.inspectedBundleDirectories,
      [&]()->const auto&{return DirectNative(sourceBundle);},[&](uint64_t key){
      Stage("open-dependency-source-candidate",key);Open(key);Stage("lookup-dependency-source-cab",key);},hint);
    if(found!=cabs.end()){Native(found->second.first->key);Stage("native-dependency-source-ready");return found->second;}
    Stage("native-dependency-source-not-found");throw std::runtime_error("referenced CAB absent from requested native dependency group: "+cab);
  }
  uint64_t DependencyKey(const std::string& cab,uint64_t sourceBundle=0){
    auto local=cabs.find(cab);
    if(local!=cabs.end()){auto key=local->second.first->key;Native(key);return key;}
    auto& planner=shared->Planner();
    auto known=planner.cabKeys.find(cab);
    if(known!=planner.cabKeys.end()){
      const auto key=known->second;
      auto contains=[key](const auto& values){return std::find(values.begin(),values.end(),key)!=values.end();};
      if(contains(keys)||std::any_of(native.begin(),native.end(),[&](const auto& row){return contains(row.second);})){
        Native(key);return key;
      }
    }
    return DependencySource(cab,sourceBundle).first->key;
  }
  template<class Keys>std::vector<uint64_t> MeshDiscoverySeeds(const Keys& routed)const{
    std::vector<uint64_t> result{root};for(auto key:keys)if(key!=root&&routed.count(key))result.push_back(key);return result;
  }
  void RememberMeshSources(uint64_t key,EiemDemandTargetLookup::Inspection& inspection){
    auto& planner=shared->Planner();
    if(planner.meshSourceLinks.count(key))return;
    auto source=Open(key);auto links=inspection.MeshSources(*source->reader);source->file->VerifyStable();
    planner.meshSourceLinks.emplace(key,std::move(links));
  }
  NativeMeshRoutes::Addresses FindTarget(EiemDemandTargetLookup::Inspection& inspection,uint64_t key,const Identity& identity){
    auto source=Open(key);std::set<uint64_t> carriers{key};
    auto resolve=[&](const NativeReference& reference,const Identity& requested,Asset& asset){
      auto location=DependencySource(reference.first,key);
      carriers.insert(location.first->key);
      return inspection.ReferencedMesh(*location.first->reader,reference,requested,asset);
    };
    const auto assets=inspection.Find(*source->reader,identity,resolve);
    if(!assets.empty())for(auto carrier:carriers)sources.at(carrier)->file->VerifyStable();
    NativeMeshRoutes::Addresses result;result.reserve(assets.size());
    for(const auto& asset:assets)result.push_back({cabs.at(asset.cab).first->key,asset.cab,asset.pathId});
    return result;
  }
  NativeMeshRoutes::Addresses ConfirmTarget(EiemDemandTargetLookup::Inspection& inspection,uint64_t candidate,const Identity& identity){
    auto addresses=manifest->meshRoutes->Read(identity,candidate);
    if(!addresses.empty()||!candidate||std::find(keys.begin(),keys.end(),candidate)==keys.end())return addresses;
    auto& planner=shared->Planner();
    if(planner.meshCandidateMisses.count({candidate,identity})||planner.targetDiscoveryBudgetFailures.count(candidate)||
       planner.preparationFailures.count(candidate))return {};
    try{
      addresses=FindTarget(inspection,candidate,identity);
      if(!addresses.empty())manifest->meshRoutes->Remember(identity,candidate,addresses);
      else if(planner.meshCandidateMisses.size()<SharedScope::ActiveScopePlanner::kMaxCacheEntries)planner.meshCandidateMisses.emplace(candidate,identity);
      return addresses;
    }catch(const R::InspectionBudgetExceeded& error){
      planner.targetDiscoveryBudgetFailures.insert(candidate);
      Log("[DEMAND-TARGET-DISCOVERY-GAP] bundle=%016llX reason=%s originalInputPreserved=1 failureCachedForManifest=1",candidate,error.what());
    }catch(const std::exception& error){
      Log("[DEMAND-TARGET-CANDIDATE-GAP] bundle=%016llX reason=%s retryable=1",candidate,error.what());
    }
    return {};
  }
  template<class Visit>bool WalkMeshSources(std::vector<uint64_t> pending,Visit&& visit){
    bool complete=true;std::set<uint64_t> visited;
    auto& planner=shared->Planner();
    for(size_t i=0;i<pending.size();++i){const auto key=pending[i];if(!visited.insert(key).second)continue;
      if(!visit(key))complete=false;
      auto links=planner.meshSourceLinks.find(key);
      if(links==planner.meshSourceLinks.end()){complete=false;continue;}
      for(const auto& cab:links->second)try{
        auto dependency=DependencyKey(cab,key);
        if(std::find(keys.begin(),keys.end(),dependency)==keys.end())keys.push_back(dependency);
        pending.push_back(dependency);
      }catch(const std::exception& error){complete=false;
        Log("[DEMAND-MESH-SOURCE-GAP] scope=%llu root=%016llX bundle=%016llX cab=%s reason=%s retryable=1",
          manifest->serial,root,key,cab.c_str(),error.what());}
    }return complete;
  }
  LogicalDependencyBinding ResolveLogicalDependency(const EiemRuntimeAuthorDirectory::NativeDependency& declaration,const std::string& sourcePrefab={},bool openCachedSource=true){
    Stage("resolve-declared-game-dependency");
    Require(!declaration.logical.path.empty()&&declaration.classId,
      "native Material game dependency has no logical identity");
    usedLogicalDependencies.insert(declaration.logical);
    auto prior=shared->logicalDependencies.find(declaration.logical);
    auto cached=[&](){
      Require(prior->second.classId==declaration.classId,"logical game dependency class differs");
      const auto bundle=prior->second.bundle;
      if(openCachedSource)Open(bundle);
      else if(std::find(keys.begin(),keys.end(),bundle)==keys.end())keys.push_back(bundle);
      Native(bundle);return prior->second;
    };
    if(prior!=shared->logicalDependencies.end()&&(!schedulingPack.empty()||!openCachedSource))return cached();
    Bytes info(api.packSize);const auto& identity=declaration.logical;
    std::string lookupPath=identity.path;
    auto byPath=[&](){std::fill(info.begin(),info.end(),static_cast<unsigned char>(0));auto path=FullResourceReload::Path(lookupPath);uint64_t hash=0;
      il2cpp_field_get_value(path.Get(),FullResourceReload::api.pathHashField,&hash);void* args[]={&hash,info.data()};
      return RuntimeShapes::Scalar<unsigned char>(api.lookup,manifest->object.Get(),args)!=0;};
    auto byPathAndAsset=[&](){std::fill(info.begin(),info.end(),static_cast<unsigned char>(0));
      auto path=Ref::Make(il2cpp_string_new(identity.path.c_str()),false),name=Ref::Make(il2cpp_string_new(identity.asset.c_str()),false);
      void* args[]={path.Get(),info.data(),name.Get()};return RuntimeShapes::Scalar<unsigned char>(api.subLookup,manifest->object.Get(),args)!=0;};
    bool found=EiemLogicalAssetLookup::Find(identity.path,identity.asset,byPath,byPathAndAsset);
    if(!found&&!sourcePrefab.empty()){lookupPath=sourcePrefab;found=byPath();}
    Require(found,"declared game dependency logical path is absent: "+identity.path);
    if(schedulingPack.empty())schedulingPack=info;
    if(prior!=shared->logicalDependencies.end())return cached();
    uint64_t bundle=0,asset=0;memcpy(&bundle,info.data()+api.bundleOffset,8);memcpy(&asset,info.data()+api.assetOffset,8);
    auto source=Open(bundle);if(std::find(keys.begin(),keys.end(),bundle)==keys.end())keys.push_back(bundle);Native(bundle);NativeReference resolved;size_t matches=0;
    for(const auto& member:source->reader->directory.members){if(!(member.flags&4))continue;
      const auto& layout=targetInspection.Layout(*source->reader,member);std::vector<NativeReference> candidates;
      for(const auto& row:targetInspection.ContainerRows(*source->reader,member,identity.path)){
        const auto& candidate=row.asset;
        if(candidate.classId!=int(declaration.classId))continue;
        if(!identity.asset.empty()){
          const auto& schema=layout.types.at(layout.objects.at(candidate.pathId).type);
          if(std::none_of(schema.nodes.at(0).children.begin(),schema.nodes.at(0).children.end(),
             [&](size_t node){return schema.nodes.at(node).name=="m_Name";}))continue;
          const auto fields=source->reader->Fields(member,layout,candidate.pathId,{"m_Name"});
          const auto& name=fields.at("m_Name");
          if(Text(name.raw.data(),name.raw.size())!=identity.asset)continue;
        }
        candidates.emplace_back(candidate.cab,candidate.pathId);
      }
      if(candidates.empty())continue;
      if(candidates.size()>1){auto hashes=source->reader->HashAssets(member,layout);auto selected=hashes.find(asset);
        if(selected!=hashes.end()&&selected->second.classId==int(declaration.classId)){
          auto exact=std::find_if(candidates.begin(),candidates.end(),[&](const auto& candidate){return candidate.second==selected->second.pathId;});
          if(exact!=candidates.end()){resolved=*exact;++matches;continue;}
        }
      }
      resolved=candidates.back();matches+=candidates.size();
    }
    bool embedded=false;
    if(!matches){
      // The public manifest can address a prefab while the requested Material
      // is embedded in its preload interval rather than a standalone asset.
      // Never search all named objects in a Bundle or unrelated prefabs.
      std::set<NativeReference> candidates,selected;
      for(const auto& member:source->reader->directory.members)if(member.flags&4){
        auto refs=targetInspection.ContainerPreloads(*source->reader,member,lookupPath);candidates.merge(refs);}
      std::map<std::string,std::pair<std::shared_ptr<GroupSource>,size_t>> locations;
      uint64_t selectedBundle=0;
      for(const auto& reference:candidates){
        if(!EiemDemandTargetLookup::Inspection::GameBundleSource(reference.first))continue;
        auto found=locations.find(reference.first);
        if(found==locations.end())found=locations.emplace(reference.first,DependencySource(reference.first,source->key)).first;
        const auto& location=found->second;auto& reader=*location.first->reader;const auto& member=reader.directory.members.at(location.second);
        const auto& nativeLayout=targetInspection.Layout(reader,member);auto object=nativeLayout.objects.find(reference.second);
        Require(object!=nativeLayout.objects.end(),"native container preload object absent from its declared CAB");
        const auto& type=nativeLayout.types.at(object->second.type);if(type.classId!=int(declaration.classId))continue;
        auto fields=reader.Fields(member,nativeLayout,reference.second,{"m_Name"});
        auto name=fields.find("m_Name");if(name==fields.end()||(!identity.asset.empty()&&Text(name->second.raw.data(),name->second.raw.size())!=identity.asset))continue;
        auto canonical=CanonicalSerializedAssetReference(reference);if(selected.insert(canonical).second){resolved=reference;selectedBundle=location.first->key;}
      }
      matches=selected.size();if(matches==1){bundle=selectedBundle;embedded=true;}
    }
    Require(matches==1,"declared game dependency has no unique current native identity: "+identity.path+"#"+identity.asset+
      " class="+std::to_string(declaration.classId)+" matches="+std::to_string(matches));
    shared->logicalDependencies.emplace(identity,LogicalDependencyBinding{resolved,bundle,declaration.classId});
    Log("[DEMAND-SHARED-LOGICAL-DEPENDENCY] path=%s asset=%s bundle=%016llX class=%u nativeAddressChanged=%d containerPreload=%d consumerPfbSearch=0",
      identity.path.c_str(),identity.asset.c_str(),bundle,declaration.classId,int(resolved!=NativeReference{declaration.cab,declaration.pathId}),int(embedded));
    return shared->logicalDependencies.at(identity);
  }
  LogicalDependencyBinding TextureSource(const EiemDemandAuthorResources::Texture& texture,bool openCachedSource=true){
    EiemRuntimeAuthorDirectory::NativeDependency logical;logical.logical=texture.source;logical.classId=28;
    auto binding=ResolveLogicalDependency(logical,{},openCachedSource);
    if(texture.GameOwned()&&texture.id)Require(binding.reference==NativeReference{texture.cab,texture.id},
      "cached game Texture identity differs from the current manifest");
    return binding;
  }
  std::shared_ptr<const EiemDemandAuthorResources::Texture> TextureInput(const EiemDemandAuthorResources::Texture& texture){
    auto binding=TextureSource(texture);auto source=cabs.find(binding.reference.first);
    Require(source!=cabs.end(),"current logical Texture CAB was not opened");
    if(texture.GameOwned()){
      auto result=std::make_shared<EiemDemandAuthorResources::Texture>(texture);
      result->cab=binding.reference.first;result->id=binding.reference.second;return result;
    }
    auto& reader=*source->second.first->reader;const auto& layout=targetInspection.Layout(reader,reader.directory.members.at(source->second.second));
    auto file=source->second.first->file;auto extent=size_t(source->second.first->length);
    auto lease=[file,extent](size_t at,unsigned char* output,size_t size){Require(at<=extent&&size<=extent-at,"current Texture source range exceeds Bundle");file->ReadAt(at,output,size);};
    auto built=EiemDemandTextureBuild::Build(texture,reader,source->second.second,layout,binding.reference.second,std::move(lease));
    if(built&&built->input&&!built->contentHash.empty()){
      EiemDemandSharedGraph::Input prior;
      const auto sharedName=shared->bundleNamespace.ResourceName(Q::Name(built->cab));
      if(shared->graph.Find(Key(sharedName),prior)&&prior.texture&&prior.texture->input&&
         prior.texture->cab==built->cab&&prior.texture->id==built->id&&
         prior.texture->contentHash==built->contentHash&&
         prior.texture->input->Size()==built->input->Size()){
        // Reuse the already-published canonical View across characters/slots/Mods,
        // closing this consumer's duplicate DDS snapshot handle while keeping its
        // own logical `source` metadata intact for dependency retention.
        auto sharedTex=std::make_shared<EiemDemandAuthorResources::Texture>(texture);
        sharedTex->cab=prior.texture->cab;
        sharedTex->id=prior.texture->id;
        sharedTex->name=built->name;
        sharedTex->input=prior.texture->input;
        sharedTex->contentHash=prior.texture->contentHash;
        sharedTex->nativeMipStreaming=prior.texture->nativeMipStreaming;
        sharedTex->borrowedInput=true;
        sharedTex->borrowedScopeSerial=shared->serial;
        sharedTex->metadataReadBytes=built->metadataReadBytes;
        sharedTex->dds.reset();
        return sharedTex;
      }
    }
    return built;
  }
  bool MatchMaterialSlot(const NativeReference& slot,const std::set<Identity>& allowed){
    if(!EiemDemandTargetLookup::Inspection::GameBundleSource(slot.first))return false;
    auto name=materialSlotNames.find({consumer,slot});
    auto [source,index]=DependencySource(slot.first,consumer);
    if(name==materialSlotNames.end()){
      auto& reader=*source->reader;const auto& member=reader.directory.members.at(index);
      const auto& layout=targetInspection.Layout(reader,member);
      auto object=layout.objects.find(slot.second);
      if(object==layout.objects.end()||layout.types.at(object->second.type).classId!=21)return false;
      auto fields=reader.Fields(member,layout,slot.second,{"m_Name"});
      auto& field=fields.at("m_Name");
      name=materialSlotNames.emplace(std::make_pair(consumer,slot),Text(field.raw.data(),field.raw.size())).first;
    }
    for(const auto& identity:allowed)if(identity.asset==name->second){
      auto key=std::make_tuple(consumer,slot,identity.path);
      auto cached=materialSlotPaths.find(key);
      if(cached==materialSlotPaths.end()){
        auto publishes=[&](uint64_t bundle){
          auto current=sources.at(bundle);auto& reader=*current->reader;
          for(const auto& member:reader.directory.members)if((member.flags&4)&&
              targetInspection.Publishes(reader,member,identity.path,slot))return true;
          return false;
        };
        // A Material may be published directly or as a subasset in the
        // requested PFB's own preload interval.
        const bool match=publishes(source->key)||(consumer!=source->key&&publishes(consumer))||
          (root!=consumer&&root!=source->key&&publishes(root));
        cached=materialSlotPaths.emplace(std::move(key),match).first;
      }
      if(cached->second)return true;
    }
    return false;
  }
  bool NeedsMaterialSwitchOutgoing(const N::Author& author,const EiemMaterialSwitch::Assembly& group) {
    const auto& dissolveShaders=manifest->catalog->dissolveShaders;
    if(dissolveShaders.empty())return false;
    // The EFFMAT variant retains the current game's Shader pointer. Resolve
    // that exact pointer without opening the author's Material or textures.
    std::set<std::pair<Identity,std::string>> inspected;
    for(const auto& id:group.parts)try {
      const auto& [catalog,material]=author.materialSources.at(author.package.parts.at(id).material);
      const auto [logical,sourcePrefab]=catalog->MaterialSource(material);
      if(!inspected.emplace(logical,sourcePrefab).second)continue;
      EiemRuntimeAuthorDirectory::NativeDependency declaration;
      declaration.logical=logical;declaration.classId=21;
      const auto current=ResolveLogicalDependency(declaration,sourcePrefab,false);
      std::string cachedMatShader;
      if(manifest->meshRoutes&&manifest->meshRoutes->ReadMaterialShaderName(current.bundle,current.reference.second,cachedMatShader)){
        if(cachedMatShader.empty()||dissolveShaders.count(cachedMatShader))return true;
        continue;
      }
      auto [source,index]=DependencySource(current.reference.first,current.bundle);
      const auto& member=source->reader->directory.members.at(index);
      const auto& layout=targetInspection.Layout(*source->reader,member);
      const auto& type=layout.types.at(layout.objects.at(current.reference.second).type);
      auto fields=source->reader->Fields(member,layout,current.reference.second,{"m_Shader"});
      const auto ref=NullableReference(type,fields.at("m_Shader"),layout,member.name);
      if(!ref.second)return true;
      if(!EiemDemandTargetLookup::Inspection::GameBundleSource(ref.first))continue;
      auto [shader,shaderIndex]=DependencySource(ref.first,source->key);
      std::string name;
      if(!manifest->meshRoutes||!manifest->meshRoutes->ReadShaderName(shader->key,ref.second,name)){
        const auto& shaderMember=shader->reader->directory.members.at(shaderIndex);
        const auto& shaderLayout=targetInspection.Layout(*shader->reader,shaderMember);
        const auto& shaderObject=shaderLayout.objects.at(ref.second);
        const auto& shaderType=shaderLayout.types.at(shaderObject.type);
        if(shaderType.classId!=48)return true;
        auto& reader=*shader->reader;
        const auto start=AddSize(shaderMember.offset,shaderObject.offset);
        R::Reader::Cursor cursor{reader,start,AddSize(start,shaderObject.size),start};
        auto readName=[&]{
          auto size=cursor.Count();auto offset=cursor.position;cursor.Skip(size);
          auto bytes=reader.ReadAt(offset,size,4096);
          name.assign(bytes.begin(),bytes.end());
        };
        for(auto field:shaderType.nodes.front().children){
          const auto& node=shaderType.nodes.at(field);
          if(node.name=="m_ParsedForm"){
            name.clear();
            for(auto child:node.children){
              if(shaderType.nodes.at(child).name=="m_Name"){readName();break;}
              R::Reader::Skip(shaderType,child,cursor);
            }
            break;
          }
          if(node.name=="m_Name"){
            readName();cursor.Skip((size_t(0)-(cursor.position-start))&3);
          }else R::Reader::Skip(shaderType,field,cursor);
        }
        if(manifest->meshRoutes&&!name.empty())manifest->meshRoutes->RememberShaderName(shader->key,ref.second,name);
      }
      if(manifest->meshRoutes&&!name.empty())manifest->meshRoutes->RememberMaterialShaderName(current.bundle,current.reference.second,name);
      if(name.empty()||dissolveShaders.count(name))return true;
    }catch(const std::exception&){return true;}
    return false;
  }
  EiemNativeStandaloneInput::Input MaterialInput(const EiemDemandAuthorResources::Material& material,
      const NativeReference& shadowSlot={},bool scoped=false,bool clampShadowQueue=false){
    // Resolve the declared source Material in the current game's manifest,
    // then edit that serialized object before the game's normal creation.
    EiemRuntimeAuthorDirectory::NativeDependency logical;logical.logical=material.declaration.source;logical.classId=21;
    // An effect without a consumer can still need the native AssetInfoPack
    // for scheduling. Prefab groups already have their native consumer root.
    const bool needsSchedulingPack=!root&&schedulingPack.empty();
    auto binding=ResolveLogicalDependency(logical,material.sourcePrefab,needsSchedulingPack);
    // Catalog descriptors are shared across consumers. A cache hit can skip
    // TextureInput, but this dependency group still owns each declared logical
    // source and must retain it through the game's proxy lifecycle.
    for(const auto& texture:material.textureAssets)if(!texture.second->source.path.empty())TextureSource(*texture.second,false);
    auto cacheKey=material.ownerRoot.u8string()+"\n"+logical.logical.path+"\n"+logical.logical.asset+
      "\n"+binding.reference.first+"/"+std::to_string(binding.reference.second)+"\n"+material.declaration.hash;
    for(const auto& texture:material.textures)cacheKey+="\n"+texture.first+"="+texture.second.first+"/"+std::to_string(texture.second.second);
    std::optional<int32_t> shadowQueue;
    const auto queued=material.authored.edits.queue.value_or(-1);
    if(scoped)cacheKey+="\nmaterial.scoped";
    if(shadowSlot.second&&(queued<0||queued>M::geometryLastQueue)&&EiemDemandTargetLookup::Inspection::GameBundleSource(shadowSlot.first)){
      // A different shader may represent a deliberate VFX/flame material. Use
      // the directional-shadow queue clamp only for the same native shader family.
      Open(binding.bundle);
      auto [donor,index]=DependencySource(binding.reference.first,binding.bundle);
      auto [original,originalIndex]=DependencySource(shadowSlot.first,consumer);
      auto inspect=[&](const std::shared_ptr<GroupSource>& bundle,size_t index,const NativeReference& reference){
        auto& reader=*bundle->reader;const auto& member=reader.directory.members.at(index);
        const auto& layout=targetInspection.Layout(reader,member);
        const auto& type=layout.types.at(layout.objects.at(reference.second).type);
        auto fields=reader.Fields(member,layout,reference.second,{"m_Shader","m_CustomRenderQueue"});
        return std::make_pair(CanonicalSerializedAssetReference(NullableReference(type,fields.at("m_Shader"),layout,member.name)),
          int32_t(Integer(fields.at("m_CustomRenderQueue"))));
      };
      const auto donorInfo=inspect(donor,index,binding.reference);
      const auto slotInfo=inspect(original,originalIndex,shadowSlot);
      if(donorInfo.first.second&&donorInfo.first==slotInfo.first)
        shadowQueue=M::LegacyShadowQueue(queued,donorInfo.second,slotInfo.second);
      if(shadowQueue)cacheKey+="\nshadow.queue="+std::to_string(*shadowQueue);
    }else if(clampShadowQueue&&(queued<0||queued>M::geometryLastQueue)){
      Open(binding.bundle);
      auto [donor,index]=DependencySource(binding.reference.first,binding.bundle);
      auto& reader=*donor->reader;const auto& member=reader.directory.members.at(index);
      const auto& layout=targetInspection.Layout(reader,member);
      auto fields=reader.Fields(member,layout,binding.reference.second,{"m_CustomRenderQueue"});
      const int32_t donorQueue=int32_t(Integer(fields.at("m_CustomRenderQueue")));
      shadowQueue=M::LegacyShadowQueue(queued,donorQueue,-1);
      if(shadowQueue)cacheKey+="\nshadow.queue="+std::to_string(*shadowQueue);
    }
    usedMaterials.insert(cacheKey);
    for(const auto* variants:{&shared->materialVariants,&newMaterialVariants}){
      auto prior=variants->find(cacheKey);
      if(prior!=variants->end()){
        materialSourceBundles.emplace(prior->second.cab,binding.bundle);return prior->second;
      }
    }
    Open(binding.bundle);
    auto source=cabs.find(binding.reference.first);Require(source!=cabs.end(),"current logical Material CAB was not opened");
    auto& reader=*source->second.first->reader;const auto& layout=targetInspection.Layout(reader,reader.directory.members.at(source->second.second));
    auto file=source->second.first->file;auto extent=size_t(source->second.first->length);
    auto lease=[file,extent](size_t at,unsigned char* output,size_t size){Require(at<=extent&&size<=extent-at,"current Material source range exceeds Bundle");file->ReadAt(at,output,size);};
    auto input=EiemDemandMaterialBuild::Build(*source->second.first->reader,source->second.second,layout,
      binding.reference.second,logical.logical,material.authored,material.textures,std::move(lease),shadowQueue,
      scoped?M::scopedMaterialTag:nullptr);
    input.origin=binding.reference;
    materialSourceBundles.emplace(input.cab,binding.bundle);
    newMaterialVariants.emplace(std::move(cacheKey),input);return input;
  }
  uint64_t Key(const std::string& name){Bytes identity(name.begin(),name.end());auto digest=Sha(identity.data(),identity.size());uint64_t key=0;memcpy(&key,digest.data(),8);
    Require(key&&std::find(keys.begin(),keys.end(),key)==keys.end(),"shared native bundle key collides with requested game bundle");return key;}
  EiemDemandSharedGraph::Input Input(const std::string& cab,const std::shared_ptr<const EiemInputSpanView::View>& view){
    EiemDemandSharedGraph::Input input;input.name=shared->bundleNamespace.ResourceName(Q::Name(cab));input.key=Key(input.name);input.cab=cab;input.view=view;input.categorySource=root;
    return input;
  }
  EiemDemandSharedGraph::Input TextureDependency(const std::shared_ptr<const EiemDemandAuthorResources::Texture>& texture){
    auto input=Input(texture->cab,texture->input);
    input.texture=texture;
    if(texture&&texture->input)usedTextures.push_back(texture);
    return input;
  }
  EiemDemandSharedGraph::Input VersionedRoot(uint64_t source,const Q::Record& record){
    EiemDemandSharedGraph::Input input;input.name=shared->bundleNamespace.RootName(source);
    input.key=Key(input.name);keys.push_back(input.key);input.cab=Q::Name(record.name);
    input.view=EiemDemandSharedGraph::RequirePreparedRootView(prepared,record.token);
    input.categorySource=source;input.versionedRoot=true;input.observationScope=record.scope;
    auto edgesForRoot=edges.find(source);if(edgesForRoot!=edges.end())input.dependencies=edgesForRoot->second;
    // Cache hits skip PrepareMaterials, so this group's edge map does not
    // repeat the authored dependencies already encoded in the prepared view.
    // Reuse the whole published declaration, not just its payload pointer.
    EiemDemandSharedGraph::Input prior;
    if(shared->graph.Find(input.key,prior)){
      const auto priorSrc=prior.SourceView();
      Require(prior.versionedRoot&&prior.name==input.name&&prior.cab==input.cab&&prior.observationScope==input.observationScope&&
        (priorSrc==input.view||prior.view==input.view),
        "cached native root declaration differs from its published view");
      Require(edgesForRoot==edges.end()||input.dependencies==prior.dependencies,
        "cached native root authored dependencies changed within one manifest generation");
      return prior;
    }
    {std::lock_guard<std::mutex> lock(mutex);auto staged=preparedInputs.find(record.token);
      if(staged!=preparedInputs.end())input.assemblyMods=staged->second->usedMods;}
    return input;
  }
  void AddResourceInputs(const M::Shared& result,bool attachToConsumer=true){
    Stage("build-authored-material-inputs");
    std::map<std::string,EiemDemandSharedGraph::Input> authored;
    for(const auto& row:result.textures.inputs)authored.emplace(row.first,TextureDependency(row.second));
    for(const auto& row:result.inputs)authored.emplace(row.first,Input(row.first,row.second.view));
    for(const auto& row:result.inputs){Stage("build-native-material-dependency-edges");auto& output=authored.at(row.first);
      EiemDemandSharedGraph::Input published;
      if(shared->graph.Find(output.key,published)&&published.sourceViewWeak.lock()==row.second.view){
        output.dependencies=published.dependencies;
        for(auto key:output.dependencies){EiemDemandSharedGraph::Input dependency;if(!shared->graph.Find(key,dependency))Native(key);}
        continue;
      }
      std::set<uint64_t> dependencies;
      auto origin=materialSourceBundles.find(row.first);
      for(const auto& ref:row.second.dependencies){
        if(!EiemDemandTargetLookup::Inspection::GameBundleSource(ref.first))continue;
        auto own=authored.find(ref.first);
        dependencies.insert(own==authored.end()?DependencyKey(ref.first,origin==materialSourceBundles.end()?0:origin->second):own->second.key);}
      output.dependencies.assign(dependencies.begin(),dependencies.end());}
    if(attachToConsumer){
      Stage("publish-native-material-dependency-edges");auto& required=edges[consumer];
      for(const auto& row:result.inputs)required.push_back(authored.at(row.first).key);
    }
    for(const auto& row:authored)inputs.push_back(row.second);
    materials+=result.variants;
  }
  M::Shared PrepareMaterials(const N::Author& author,const std::vector<M::Use>& uses){
    EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandMaterials);
    Stage("open-authored-material-edits");
    {
      std::set<std::string> uniqueMaterials;
      std::vector<std::shared_ptr<const EiemDemandAuthorResources::Texture>> ddsTextures;
      for(const auto& use:uses)if(uniqueMaterials.insert(use.material).second)
        author.CollectUnresolvedDdsTextures(use.material,ddsTextures);
      if(ddsTextures.size()>=2){
        const auto preT0=std::chrono::steady_clock::now();
        EiemDemandTextureBuild::PrewarmDigestsParallel(ddsTextures);
        texturePrepMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-preT0).count();
      }
    }
    auto result=M::PrepareShared(author,uses,
      [&](const auto& material,const auto& use){
        const double hdrBefore=headerReadMs;
        const auto mT0=std::chrono::steady_clock::now();
        auto out=MaterialInput(material,use.legacyShadowSlot,use.scoped);
        const double mDt=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-mT0).count();
        materialBuildMs+=std::max(0.0,mDt-(headerReadMs-hdrBefore));
        return out;
      },
      [&](const auto& texture){
        const double hdrBefore=headerReadMs;
        const auto tT0=std::chrono::steady_clock::now();
        auto out=TextureInput(texture);
        const double tDt=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-tT0).count();
        texturePrepMs+=std::max(0.0,tDt-(headerReadMs-hdrBefore));
        return out;
      });
    Stage("prepare-materials-for-matched-prefab");AddResourceInputs(result);return result;
  }
  bool ReusePrepared(const Q::Record& record,Q::Candidate verdict){
    if(!record.token)return false;
    // The carrier can be revisited before this group's views are published.
    if(pendingTokens.count(record.token))return true;
    std::shared_ptr<const EiemInputSpanView::View> reusableView;
    {
      std::lock_guard<std::mutex> lock(mutex);auto found=preparedInputs.find(record.token);
      if(found==preparedInputs.end()||!found->second->ready)return false;
      if(found->second->blocked&&found->second->failure)std::rethrow_exception(found->second->failure);
      Require(!found->second->blocked,"requested native dependency has a failed preparation");
      if(verdict==Q::Candidate::Target||verdict==Q::Candidate::Yes){
        reusableView=found->second->view?found->second->view:found->second->weakView.lock();
        if(!reusableView){
          uint64_t alias=0;EiemDemandSharedGraph::Input committed;
          if(shared->bundleNamespace.Alias(record.bundle,alias)&&shared->graph.Find(alias,committed))
            reusableView=committed.SourceView();
        }
        if(!reusableView)return false;
      }
      usedMods.insert(found->second->usedMods.begin(),found->second->usedMods.end());
      usedMaterials.insert(found->second->usedMaterials.begin(),found->second->usedMaterials.end());
      usedLogicalDependencies.insert(found->second->usedLogicalDependencies.begin(),found->second->usedLogicalDependencies.end());
    }
    if(verdict==Q::Candidate::Target||verdict==Q::Candidate::Yes)
      EiemDemandSharedGraph::ReusePreparedRootView(prepared,record.token,true,false,reusableView);
    return true;
  }
  Q::Record Prepare(uint64_t key,Q::Candidate verdict){
    auto previous=registry.Find(manifest->serial,key);
    if(ReusePrepared(previous,verdict)){
      auto record=CandidateRoute(manifest,key,previous.name,verdict);
      Require(record.token==previous.token,"prepared native dependency route changed during reuse");
      return record;
    }
    auto source=Open(key);Stage("route-native-input",key);
    auto record=CandidateRoute(manifest,key,source->name,verdict);
    Require(record.token,"native dependency route budget exhausted");
    {std::lock_guard<std::mutex> lock(mutex);
      preparedInputs.emplace(record.token,std::make_shared<PreparedInput>());}
    pendingTokens.insert(record.token);
    registry.BindFile(record.token,source->physical,source->offset);consumer=key;
    MaterialPrepare material=[&](const N::Author& author,const std::vector<M::Use>& uses){return PrepareMaterials(author,uses);};
    PreparedPublisher publish=[&](uint64_t token,std::shared_ptr<const EiemInputSpanView::View> view,bool blocked){Require(!blocked,"group preparation unexpectedly blocked");prepared.emplace(token,std::move(view));};
    Stage("rewrite-native-input",key);
    auto phaseChanged=[](void* context,const char* value){static_cast<DependencyGroup*>(context)->Stage(value);};
    auto matchMaterial=[&](const NativeReference& slot,const std::set<Identity>& allowed){return MatchMaterialSlot(slot,allowed);};
    std::set<std::string> inputMods;
    std::map<std::string,bool> switchOutgoing;
    auto needsOutgoing=[&](const N::Author& author,const EiemMaterialSwitch::Assembly& switches){
      auto [found,first]=switchOutgoing.try_emplace(switches.primary,false);
      if(first)found->second=NeedsMaterialSwitchOutgoing(author,switches);
      return found->second;
    };
    PrepareReplacement(record.token,record.scope,*source->reader,source->file,manifest,&material,&publish,scopeTransaction,&phase,phaseChanged,this,&inputMods,&targetInspection,matchMaterial,&composition,needsOutgoing);
    usedMods.insert(inputMods.begin(),inputMods.end());
    {std::lock_guard<std::mutex> lock(mutex);auto& input=*preparedInputs.at(record.token);
      input.usedMods=std::move(inputMods);input.usedMaterials=usedMaterials;input.usedLogicalDependencies=usedLogicalDependencies;}
    source->reader->DiscardDecodedCache();return record;
  }
};
void CommitDependencyInputs(DependencyGroup& group){
  EiemFrameTrace::Span isolateTrace(EiemFrameTrace::Kind::PrepIsolate,group.root);
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandIsolate);
  auto shared=group.shared;auto manifest=group.manifest;
    group.Stage("isolate-native-generation-identities");
    std::vector<EiemNativeGenerationIdentity::View> versionedRoots;
    std::vector<EiemDemandSharedGraph::Input*> unpublished;
    auto generationNames=shared->generationNames;
    for(auto& input:group.inputs){
      auto source=input.SourceView();
      if(input.versionedRoot)versionedRoots.push_back(source);
      EiemDemandSharedGraph::Input prior;
      if(shared->graph.Find(input.key,prior)){
        auto previous=prior.SourceView();
        const bool sameContentAddressedTexture=input.texture&&prior.texture&&
          !input.texture->contentHash.empty()&&
          input.texture->cab==prior.texture->cab&&input.texture->id==prior.texture->id&&
          input.texture->contentHash==prior.texture->contentHash&&
          source->Size()==previous->Size();
        Require((source==previous||input.view==prior.view||sameContentAddressedTexture||
                 EiemInputSpanView::SameBytes(*source,*previous))&&
          input.dependencies==prior.dependencies,"cached native generation input changed");
        const bool promoteConsumer=prior.carrierOnly&&!input.carrierOnly;
        input=std::move(prior);
        if(promoteConsumer)input.carrierOnly=false;
      }else{
        const auto ownNames=EiemNativeGenerationIdentity::Collect(shared->serial,{source});
        input.memberNames.clear();
        for(const auto& row:ownNames){
          if(group.privateMembers.count(row.first))continue;
          auto inserted=generationNames.emplace(row);
          Require(inserted.second||inserted.first->second==row.second,"native generation member mapping changed");
          input.memberNames.emplace(row);
        }
        unpublished.push_back(&input);
      }
    }
    std::map<uint64_t,const EiemDemandSharedGraph::Input*> groupByKey;
    for(const auto& input:group.inputs)groupByKey.emplace(input.key,&input);
    const auto scriptPreloads=unpublished.empty()?EiemNativeGenerationIdentity::ScriptPreloads{}:
      EiemNativeGenerationIdentity::CollectScriptPreloads(versionedRoots);
    struct IsolateJob {
      EiemDemandSharedGraph::Input* input=nullptr;
      EiemNativeGenerationIdentity::View unisolated;
      EiemNativeGenerationIdentity::Names localNames;
      std::set<uint64_t> isolatedSources;
      EiemNativeGenerationIdentity::View result;
      std::exception_ptr error;
    };
    std::vector<IsolateJob> isolateJobs;
    isolateJobs.reserve(unpublished.size());
    for(auto* pending:unpublished){
      auto& input=*pending;
      if(!input.versionedRoot){
        input.metadataLeaf=group.MetadataLeaf();
        Require(input.metadataLeaf,"no native metadata leaf for standalone Bundle: "+input.name);
      }
      // Only rewrite externals whose target Bundle actually belongs to this
      // input's reachable graph dependencies. Unmatched native Bundles (such as
      // a shared FBX carrying unmodified LOD0 eyes for a UIModel while a
      // postmodel modifies its LOD1-3 meshes) must keep their original CAB.
      IsolateJob job;job.input=pending;
      std::set<uint64_t> visited;
      std::vector<uint64_t> work{input.key};
      for(size_t wi=0;wi<work.size();++wi){
        const auto curKey=work[wi];
        if(!visited.insert(curKey).second)continue;
        EiemDemandSharedGraph::Input liveNode;
        const EiemDemandSharedGraph::Input* node=nullptr;
        if(auto found=groupByKey.find(curKey);found!=groupByKey.end())node=found->second;
        else if(shared->graph.Find(curKey,liveNode))node=&liveNode;
        if(node){
          for(const auto& row:node->memberNames){
            auto inserted=job.localNames.emplace(row);
            Require(inserted.second||inserted.first->second==row.second,"local native generation member mapping changed");
          }
          if(input.versionedRoot&&node->versionedRoot&&node->key!=input.key&&node->categorySource)
            job.isolatedSources.insert(node->categorySource);
          work.insert(work.end(),node->dependencies.begin(),node->dependencies.end());
        }
        if(auto edgeIt=group.edges.find(curKey);edgeIt!=group.edges.end())
          work.insert(work.end(),edgeIt->second.begin(),edgeIt->second.end());
        auto graphEdges=shared->graph.Edges(curKey);
        work.insert(work.end(),graphEdges.begin(),graphEdges.end());
      }
      for(const auto& row:group.privateMembers)job.localNames.insert_or_assign(row.first,row.second);
      job.unisolated=std::move(input.view);
      isolateJobs.push_back(std::move(job));
    }
    auto runIsolate=[&](size_t idx){
      auto& job=isolateJobs[idx];
      try{
        const EiemNativeGenerationIdentity::PathNames isolatedPaths(job.localNames);
        job.result=EiemNativeGenerationIdentity::Isolate(job.unisolated,isolatedPaths,job.input->name,scriptPreloads);
      }catch(...){job.error=std::current_exception();}
    };
    if(isolateJobs.size()>=2){
      const size_t workers=(std::min)(size_t(4),isolateJobs.size());
      std::atomic<size_t> nextIdx{0};
      struct ThreadJoinGuard {
        std::vector<std::thread> threads;
        ~ThreadJoinGuard(){for(auto& th:threads)if(th.joinable())th.join();}
      } pool;
      pool.threads.reserve(workers-1);
      auto workerFn=[&]{for(;;){const size_t i=nextIdx.fetch_add(1,std::memory_order_relaxed);if(i>=isolateJobs.size())break;runIsolate(i);}};
      for(size_t w=1;w<workers;++w){
        try{pool.threads.emplace_back(workerFn);}catch(const std::system_error&){break;}
      }
      workerFn();
    }else if(isolateJobs.size()==1){
      runIsolate(0);
    }
    for(auto& job:isolateJobs){
      if(job.error){
        // Restore moved views before rethrowing so failure recovery stays clean.
        for(auto& j:isolateJobs)if(!j.input->view&&j.unisolated)j.input->view=std::move(j.unisolated);
        std::rethrow_exception(job.error);
      }
      job.input->sourceViewWeak=job.unisolated;
      job.input->view=std::move(job.result);
      job.input->generationIsolated=true;
      job.input->isolatedNativeSources=std::move(job.isolatedSources);
    }
    group.Stage("commit-shared-graph");
    std::map<uint64_t,uint64_t> stagedVfsRoutes;
    for(const auto* pending:unpublished){
      const auto& input=*pending;
      for(auto vfsHash:{SharedVfsHash(input.name),SharedVfsPathHash(input.name)}){
      Require(!manifest->bundles.count(vfsHash),"author VFS path hash collides with a native Bundle");
      auto staged=stagedVfsRoutes.emplace(vfsHash,input.key);
      Require(staged.second||staged.first->second==input.key,"author VFS path hash collision within dependency group");
      }
    }
    std::map<uint64_t,SharedVfsRoute> stagedRouteIndex;
    for(const auto& row:stagedVfsRoutes)stagedRouteIndex.emplace(row.first,SharedVfsRoute{shared,row.second});
    std::unique_lock<std::mutex> routeLock(shared->vfsRouteMutex);
    for(const auto& row:stagedVfsRoutes){auto prior=shared->vfsRoutes.find(row.first);
      Require(prior==shared->vfsRoutes.end()||prior->second==row.second,"author VFS path hash collision within manifest");}
    std::unique_lock<std::mutex> routeIndexLock(sharedVfsRouteIndexMutex);
    for(const auto& row:stagedRouteIndex){auto prior=sharedVfsRouteIndex.find(row.first);
      if(prior!=sharedVfsRouteIndex.end())Require(prior->second.owner.lock()==shared&&prior->second.key==row.second.key,
        "author VFS path hash collision across manifests");}
    // Register lock-free Bloom filters BEFORE publishing into shared->graph / sharedVfsRouteIndex
    // so concurrent hooks can never miss a published synthetic/edge/VFS key.
    for(const auto& input:group.inputs){
      sharedKeyFilter.Add(input.key);
      if(!input.dependencies.empty()){
        edgeSourceFilter.Add(input.key);
        for(auto dep:input.dependencies)reverseTargetFilter.Add(dep);
      }
    }
    for(const auto& row:group.edges){
      if(!row.second.empty()){
        edgeSourceFilter.Add(row.first);
        for(auto dep:row.second)reverseTargetFilter.Add(dep);
      }
    }
    for(const auto& row:stagedVfsRoutes)vfsHashFilter.Add(row.first);
    if(group.incompleteNative.empty())shared->graph.Commit(group.inputs,group.edges,group.native);
    else{
      // Keep a synthetic input's inherited edges, but never reuse a failed
      // native lookup as a complete dependency list for another request.
      auto verified=group.native;
      for(auto key:group.incompleteNative)verified.erase(key);
      shared->graph.Commit(group.inputs,group.edges,verified);
    }
    shared->generationNames.swap(generationNames);
    shared->materialVariants.merge(group.newMaterialVariants);
    shared->vfsRoutes.merge(stagedVfsRoutes);routeLock.unlock();
    sharedVfsRouteIndex.merge(stagedRouteIndex);routeIndexLock.unlock();
    if(!group.inputs.empty())sharedTreeRawArmed=true;
}
std::shared_ptr<Manifest> CurrentEffectManifest(){
 Require(RuntimeShapes::Main(),"effect resource resolution requires the game main thread");
 std::shared_ptr<Manifest> state;
 {std::lock_guard<std::mutex> lock(mutex);auto installed=std::atomic_load(&installedGeneration);
  for(const auto& row:manifests)if(row.second->catalog==installed&&row.second->object.Get()&&(!state||state->serial<row.second->serial))state=row.second;}
 Require(bool(state),"effect resource has no current game manifest");return state;
}
unsigned EffectResourceClass(const std::string& type){
 static const std::map<std::string,unsigned> classes{{"Material",21},{"Mesh",43},{"Shader",48},{"Texture2D",28},{"Texture",28},
   {"Cubemap",89},{"Texture3D",117},{"Texture2DArray",187},{"CubemapArray",188},{"Sprite",213},{"AnimationClip",74}};
 auto kind=classes.find(type);Require(kind!=classes.end(),"unsupported logical effect resource class: "+type);return kind->second;
}
NativeReference ResolveEffectLogicalResource(const EiemEffectNative::GameResource& resource){
 auto state=CurrentEffectManifest();
 auto shared=SharedFor(state);SharedPreparation transaction(shared);
 auto prototype=StartupDependencies::NewListForManifest(state->object.Get());
 DependencyGroup group;group.manifest=state;group.shared=shared;group.prototype=prototype.Get();
 EiemRuntimeAuthorDirectory::NativeDependency declaration;declaration.logical={resource.path,resource.asset};declaration.classId=EffectResourceClass(resource.type);
 auto resolved=group.ResolveLogicalDependency(declaration,resource.sourcePrefab);for(const auto& source:group.sources)source.second->file->VerifyStable();
 return resolved.reference;
}
// SharedGraph owns immutable input declarations; the game's BundleProxy owns
// native loads and recycling. A live effect pins its own root proxies through
// the same RetainBundleRef/ReleaseBundleRef API used by native dependencies.
struct EffectResourceLease {
 std::shared_ptr<SharedScope> shared;std::vector<uint64_t> roots;std::vector<Ref> proxies;
 bool released=false;
 bool Release(bool wait=true){
  if(released)return true;Require(RuntimeShapes::Main(),"effect resource retirement requires game main thread");
  EiemFrameTrace::Span trace(EiemFrameTrace::Kind::DependencyRelease,roots.empty()?0:roots.back());
  for(auto& proxy:proxies)if(proxy.Get()){void* args[]={proxy.Get()};Call(sharedApi.proxyReleaseBundleRef,proxy.Get(),args);proxy={};}
  if(shared){
   SharedPreparation preparation(shared,0,wait);
   if(!preparation.lock.owns_lock())return false;
   while(!roots.empty()){const auto root=roots.back();auto found=shared->effectRoots.find(root);
    Require(found!=shared->effectRoots.end()&&found->second,"effect shared root lease differs");
    if(--found->second==0)shared->effectRoots.erase(found);
    roots.pop_back();RetireSharedLocked(shared,root,false);}
  }
  proxies.clear();shared.reset();released=true;return true;
 }
};
using EffectLease=std::shared_ptr<EffectResourceLease>;
} } // namespace Entry::DemandLoadingProbe
#include "eiem_entry_demand_material_switch.h"
namespace Entry { namespace DemandLoadingProbe {
EffectLease PrepareEffectResources(const EiemEffectNative::Manifest& effect,
    const std::vector<std::shared_ptr<const EiemInputSpanView::View>>& sourceViews,const std::string& contextPath={}){
 Require((effect.unifiedResources||!effect.authorResources.empty())&&sourceViews.size()==effect.bundles.size(),"effect author resource preparation is incomplete");
 EiemFrameTrace::Span trace(EiemFrameTrace::Kind::Prepare,0);
 auto state=CurrentEffectManifest();auto shared=SharedFor(state);SharedPreparation transaction(shared);
 auto author=std::find_if(state->catalog->authors.begin(),state->catalog->authors.end(),[&](const auto& row){return row.second->catalog->Root().u8string()==effect.authorRoot;});
 Require(author!=state->catalog->authors.end(),"effect author Catalog does not belong to the installed generation");
 auto prototype=StartupDependencies::NewListForManifest(state->object.Get());DependencyGroup group;
 group.manifest=state;group.shared=shared;group.prototype=prototype.Get();group.poolSources=true;group.usedMods.insert(author->first);
 const auto bundlePrefix="effect/"+effect.key+"/";
 auto privateIdentity=effect.authorRoot+"\n"+effect.key;auto privateHash=Sha(reinterpret_cast<const unsigned char*>(privateIdentity.data()),privateIdentity.size());uint64_t privateScope=0;
 memcpy(&privateScope,privateHash.data(),8);if(!privateScope)privateScope=1;
 for(const auto& row:EiemNativeGenerationIdentity::Collect(privateScope,sourceViews))
  group.privateMembers.emplace(row.first,EiemNativeGenerationIdentity::Scoped(shared->serial,row.second));
 // Scheduling belongs to the real consumer. The original template Prefab is
 // author provenance and need not exist in the current game at all.
 Bytes pack(api.packSize);
 if(!contextPath.empty()){
  auto path=FullResourceReload::Path(contextPath);uint64_t pathHash=0;
  il2cpp_field_get_value(path.Get(),FullResourceReload::api.pathHashField,&pathHash);void* lookupArgs[]={&pathHash,pack.data()};
  if(RuntimeShapes::Scalar<unsigned char>(api.lookup,state->object.Get(),lookupArgs))memcpy(&group.root,pack.data()+api.bundleOffset,8);
 }
 if(group.root){group.schedulingPack=pack;group.keys.push_back(group.root);group.Native(group.root);}
 auto lease=std::make_shared<EffectResourceLease>();
 std::vector<uint64_t> bundleKeys;for(size_t i=0;i<effect.bundles.size();++i){auto name=shared->bundleNamespace.ResourceName(bundlePrefix+std::to_string(i));bundleKeys.push_back(group.Key(name));}
 group.consumer=bundleKeys.at(effect.root);
 std::map<std::string,NativeReference> resources;
 M::Shared materials;
 for(const auto& declaration:effect.authorResources){auto previous=resources.find(declaration.resource);if(previous!=resources.end())continue;
  NativeReference reference;
  if(declaration.type=="Material"){
   auto material=author->second->catalog->GetMaterial(declaration.resource,[&](const auto& texture){return group.TextureInput(texture);});
   auto input=group.MaterialInput(*material);reference=input.asset;
   auto inserted=materials.inputs.emplace(input.cab,input);Require(inserted.second||M::SameInput(inserted.first->second,input),"effect author Material CAB collision");
   for(const auto& texture:material->textureAssets)if(texture.second->input)materials.textures.inputs.emplace(texture.second->cab,texture.second);
  }else if(declaration.type=="Mesh"){
   auto mesh=author->second->catalog->GetMeshResource(declaration.resource);
   // ParticleSystemRenderer consumes Unity Mesh geometry directly. A Mesh
   // carrying unused skinning fields is still a valid native Mesh resource.
   reference=mesh->native;
   auto input=group.Input(reference.first,mesh->input);group.edges[group.consumer].push_back(input.key);group.inputs.push_back(std::move(input));
  }else if(declaration.type=="Texture2D"||declaration.type=="Texture"){
   auto texture=author->second->catalog->GetTexture(declaration.resource,[&](const auto& value){return group.TextureInput(value);});reference={texture->cab,texture->id};
   if(!texture->source.path.empty())group.TextureSource(*texture);
   if(texture->input){auto input=group.TextureDependency(texture);group.edges[group.consumer].push_back(input.key);group.inputs.push_back(std::move(input));}
   else group.edges[group.consumer].push_back(group.DependencyKey(reference.first));
  }else throw std::runtime_error("unsupported effect author Resource type: "+declaration.type);
  resources.emplace(declaration.resource,std::move(reference));
 }
 materials.variants=materials.inputs.size();group.AddResourceInputs(materials);
 std::map<const EiemEffectNative::GameResource*,NativeReference> gameResources;
 for(const auto& resource:effect.gameResources){EiemRuntimeAuthorDirectory::NativeDependency logical;
  logical.logical={resource.path,resource.asset};logical.classId=EffectResourceClass(resource.type);
  auto binding=group.ResolveLogicalDependency(logical,resource.sourcePrefab);gameResources.emplace(&resource,binding.reference);
  group.edges[group.consumer].push_back(binding.bundle);
 }
 // Pin the original native effect Prefab bundle (and its transitive VFX Shader/Material bundles)
 // whenever effect.prefab exists in the current manifest so unrelocated native VFX PPtrs never turn pink!
 if(!effect.prefab.empty()){
  Bytes prefabPack(api.packSize);
  auto prefabPath=FullResourceReload::Path(effect.prefab);uint64_t prefabHash=0;
  il2cpp_field_get_value(prefabPath.Get(),FullResourceReload::api.pathHashField,&prefabHash);
  void* pLookupArgs[]={&prefabHash,prefabPack.data()};
  if(RuntimeShapes::Scalar<unsigned char>(api.lookup,state->object.Get(),pLookupArgs)){
   uint64_t prefabBundle=0;
   memcpy(&prefabBundle,prefabPack.data()+api.bundleOffset,8);
   if(prefabBundle){
    group.edges[group.consumer].push_back(prefabBundle);
    if(!group.root){pack=std::move(prefabPack);group.schedulingPack=pack;group.root=prefabBundle;}
   }
  }
 }
 if(!group.root&&!group.schedulingPack.empty()){pack=group.schedulingPack;memcpy(&group.root,pack.data()+api.bundleOffset,8);}
 Require(group.root,"effect has neither a current consumer nor a logical game resource scheduling context");
 for(auto& input:group.inputs)input.categorySource=group.root;
 auto dependencies=group.edges[group.consumer];
 for(size_t i=0;i<sourceViews.size();++i){
  auto view=EiemEffectRelocation::Bind(sourceViews[i],i,effect.gameResources,[&](const auto& resource){return gameResources.at(&resource);},
    effect.authorResources,[&](const auto& resource){return resources.at(resource.resource);});
  auto input=group.Input(bundlePrefix+std::to_string(i),view);input.key=bundleKeys[i];
  R::Reader nativeView(view->Size(),[view](size_t at,unsigned char* out,size_t n){Require(view->ReadAt(at,out,n)==n,"effect native source truncated");});
  auto member=std::find_if(nativeView.directory.members.begin(),nativeView.directory.members.end(),[](const auto& row){return row.flags&4;});
  Require(member!=nativeView.directory.members.end(),"effect native Bundle has no SerializedFile");input.cab=member->name;
  // Each effect Bundle can directly reference shared assets. Native dependency
  // ordering is declared once and remains under the game's loader.
  input.dependencies=dependencies;for(auto edge:effect.bundles[i].dependencies)input.dependencies.push_back(bundleKeys.at(edge));
  std::sort(input.dependencies.begin(),input.dependencies.end());input.dependencies.erase(std::unique(input.dependencies.begin(),input.dependencies.end()),input.dependencies.end());
  group.inputs.push_back(std::move(input));
 }
 group.edges.clear();for(const auto& source:group.sources)source.second->file->VerifyStable();
 // Find the already observed game manager for this exact manifest. No scene
 // traversal and no duplicate Material/Texture native loading is necessary.
 Ref manager=StartupDependencies::ManagerForManifest(state->object.Get());
 Require(manager.Get()&&sharedApi.proxyLookupInfo&&sharedApi.treeSyncInfo&&sharedApi.proxyRetainBundleRef&&sharedApi.proxyReleaseBundleRef,
  "effect shared game Bundle manager is unavailable");
 // Allocate owner bookkeeping before graph publication. A failed preparation
 // must not strand a published graph behind a partially created root lease.
 std::map<uint64_t,size_t> stagedOwners;
 std::map<uint64_t,SharedScope::RootUsage> stagedUsage;
 {std::lock_guard<std::mutex> usageLock(shared->usageMutex);for(auto root:bundleKeys){
   auto owner=shared->effectRoots.find(root);stagedOwners.emplace(root,owner==shared->effectRoots.end()?1:owner->second+1);
   auto prior=shared->rootUsage.find(root);auto& usage=stagedUsage[root];if(prior!=shared->rootUsage.end())usage=prior->second;
   usage.mods.insert(group.usedMods.begin(),group.usedMods.end());usage.materials.insert(group.usedMaterials.begin(),group.usedMaterials.end());
   usage.logicalDependencies.insert(group.usedLogicalDependencies.begin(),group.usedLogicalDependencies.end());
   usage.usedTextures.insert(usage.usedTextures.end(),group.usedTextures.begin(),group.usedTextures.end());}}
 lease->roots=bundleKeys;lease->proxies.reserve(bundleKeys.size());
 CommitDependencyInputs(group);
 {std::lock_guard<std::mutex> usageLock(shared->usageMutex);
  for(const auto& row:stagedOwners){auto prior=shared->effectRoots.find(row.first);if(prior!=shared->effectRoots.end())prior->second=row.second;}
  shared->effectRoots.merge(stagedOwners);
  for(auto& row:stagedUsage){auto prior=shared->rootUsage.find(row.first);if(prior!=shared->rootUsage.end())std::swap(prior->second,row.second);}
  shared->rootUsage.merge(stagedUsage);}
 lease->shared=shared;
 transaction.unlock();
 try{
  for(auto key:bundleKeys){bool cancel=true;void* args[]={&key,&cancel};auto proxy=Ref::Make(Call(sharedApi.proxyLookupInfo,manager.Get(),args),false);
   Require(proxy.Get(),"effect shared BundleProxy is missing");void* retainArgs[]={proxy.Get()};Call(sharedApi.proxyRetainBundleRef,proxy.Get(),retainArgs);lease->proxies.push_back(proxy);
   int32_t depth=0;void* loadArgs[]={pack.data(),proxy.Get(),&depth};Call(sharedApi.treeSyncInfo,manager.Get(),loadArgs);
   Require(RuntimeShapes::Scalar<unsigned char>(sharedApi.proxyIsSuccessToLoad,proxy.Get()),"effect shared BundleProxy could not load its dependency tree");
  }
  Log("[EFFECT-SHARED-RESOURCES] mod=%s authorResources=%zu effectBundles=%zu materials=%zu gameProxyOwner=1 duplicateNativeLoads=0",author->first.c_str(),resources.size(),bundleKeys.size(),materials.variants);
  return lease;
 }catch(...){lease->Release();throw;}
}
void* EffectResourceBundle(const EffectLease& lease,size_t index){
 Require(lease&&!lease->released&&index<lease->proxies.size(),"effect shared resource lease is incomplete");
 void* result=nullptr;il2cpp_field_get_value(lease->proxies[index].Get(),sharedApi.proxyAssetBundleField,&result);Require(RuntimeShapes::Alive(result),"effect shared native Bundle has retired");return result;
}
} } // namespace Entry::DemandLoadingProbe
#include "eiem_entry_native_mesh_provenance.h"
namespace Entry { namespace DemandLoadingProbe {
bool PrepareDependencyGroup(const std::shared_ptr<Manifest>& manifest,uint64_t hash,void* prototype){
  // Includes lock acquisition and already-prepared lookups, which prepareMs
  // deliberately excludes. Native proxy/tree bodies are measured separately.
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandPrepare);
  if(!sharedInputsEnabled)return false;
  // Published synthetic keys (including still-live older generations) already
  // have an authoritative graph. They are not native discovery candidates:
  // their query-only VFS alias points at a source file, not their own payload.
  EiemDemandSharedGraph::Input published;
  if(SharedInput(manifest->object.Get(),hash,published))return false;
  EiemLoadPerformance::DemandSample sample(manifest->serial,hash);
  // Lock-free/short-lock fast path before serializing on shared->preparation so
  // already-prepared roots, cached misses, and unrelated bundles on busy scenes
  // (e.g., Dijiang with 15+ operators) never stall behind in-flight preparations
  // or background lazy MaterialSwitch loads.
  auto shared=SharedFor(manifest);
  {
    uint64_t fastToken=0;
    bool fastMiss=false;
    {
      std::lock_guard<std::mutex> lock(shared->fastIndexMutex);
      if(auto it=shared->fastPreparedGroups.find(hash);it!=shared->fastPreparedGroups.end())fastToken=it->second;
      else fastMiss=shared->fastMisses.count(hash)!=0;
    }
    // Check published alias BEFORE fastMiss (matching slow-path precedence so a
    // carrier bundle published via its consumer PFB never gets stuck in fastMisses),
    // and verify neither active retirement nor queued pendingRetires can evict it
    // concurrently from a background MaterialSwitch worker.
    uint64_t fastAlias=0;
    const bool hasPublishedAlias=PublishedRootAlias(*shared,hash,fastAlias);
    if(fastToken!=0&&hasPublishedAlias&&registry.Get(fastToken).token&&
       shared->activeRetires.load(std::memory_order_acquire)==0&&
       (!shared->graph.Find(fastAlias,published)||!published.carrierOnly)){
      std::lock_guard<std::mutex> lock(shared->lifetimeMutex);
      if(shared->activeRetires.load(std::memory_order_acquire)==0&&
         !shared->pendingRetires.count(hash)&&!shared->pendingRetires.count(fastAlias)){
        return true;
      }
    }
    if(!hasPublishedAlias&&fastMiss)return false;
  }
  bool hasPrefetchedNative=false;
  bool prefetchedComplete=false;
  std::vector<uint64_t> prefetchedNative;
  if(!manifest->HasUnresolvedTargets()){
    try{
      if(shared->graph.Native(hash,prefetchedNative)){
        hasPrefetchedNative=true;prefetchedComplete=true;
      }else{
        prefetchedNative=NativeDependencies(manifest->object.Get(),hash,prototype,prefetchedComplete,false);
        hasPrefetchedNative=true;
      }
      if(prefetchedComplete){
        bool overlaps=manifest->bundles.count(hash)!=0;
        if(!overlaps)for(auto dep:prefetchedNative)if(manifest->bundles.count(dep)){overlaps=true;break;}
        if(!overlaps&&!manifest->HasUnresolvedTargets()){
          shared->FastAddUnresolvedFreeMiss(hash,*manifest);
          sample.Outcome("unrelated");
          return false;
        }
      }
    }catch(...){hasPrefetchedNative=false;prefetchedComplete=false;prefetchedNative.clear();}
  }
  // Skip hot cache hits and unrelated requests, but include contention with other preparations.
  EiemFrameTrace::Span trace(EiemFrameTrace::Kind::Prepare,hash);
  EiemLoadPerformance::Scope sharedWait(EiemLoadPerformance::DemandSharedWait);
  // This request may be reusing a proxy before the frame pump has processed
  // its previous unload. Let the actual game lookup confirm reuse.
  ++shared->waitingPreparations;SharedPreparation serial(shared,hash);--shared->waitingPreparations;
  sharedWait.Pause();
  shared->activeRoot=hash;shared->activeKey=hash;shared->activePhase="read-native-dependencies";shared->preparationStarted=GetTickCount64();shared->watchdogReported=0;shared->activePreparations=1;
  totalActivePreparations.fetch_add(1,std::memory_order_relaxed);
  struct Activity {std::shared_ptr<SharedScope> scope;~Activity(){scope->activePreparations=0;scope->activePhase=nullptr;scope->activeRoot=0;scope->activeKey=0;scope->preparationStarted=0;totalActivePreparations.fetch_sub(1,std::memory_order_relaxed);}} activity{shared};
  auto prior=shared->preparedGroups.find(hash);if(prior!=shared->preparedGroups.end()&&registry.Get(prior->second).token)return true;
  uint64_t alias=0;
  if(shared->bundleNamespace.Alias(hash,alias)&&shared->graph.Find(alias,published)&&
     !published.carrierOnly&&prior!=shared->preparedGroups.end())return true;
  auto& planner=shared->Planner();
  if(planner.targetDiscoveryMisses.count(hash)||planner.preparationFailures.count(hash))return false;
  auto begin=std::chrono::steady_clock::now();DependencyGroup group;group.manifest=manifest;group.shared=shared;group.prototype=prototype;group.root=hash;
  if(hasPrefetchedNative){
    if(!prefetchedComplete)group.incompleteNative.insert(hash);
    group.native.emplace(hash,std::move(prefetchedNative));
  }
  sample.Outcome("failed");
  EiemFrameTrace::Span discoveryTrace(EiemFrameTrace::Kind::PrepDiscovery,hash);
  EiemLoadPerformance::Scope discovery(EiemLoadPerformance::DemandDiscovery);
  const bool canDiscover=manifest->HasUnresolvedTargets();
  std::vector<uint64_t> native;
  try{group.Stage("read-native-dependencies",hash);native=group.Native(hash);}
  catch(const std::exception& e){Log("[DEMAND-SHARED-GAP] phase=group bundle=%016llX stage=%s reason=%s",hash,group.phase,e.what());throw;}
  group.keys=native;group.keys.push_back(hash);
  auto& targetInspection=group.targetInspection;
  bool discoveryComplete=true;
  if(canDiscover){
    const auto unresolvedTargets=manifest->SnapshotUnresolvedTargets();
    auto rememberTarget=[&](size_t index,const NativeMeshAddress& address){
      const auto& target=manifest->catalog->targets.at(index);
      auto& discovered=planner.discoveredTargets[index];
      auto duplicate=std::find_if(discovered.begin(),discovered.end(),[&](const auto& row){
        return row.bundle==address.bundle&&row.cab==address.cab&&row.object==address.object;});
      if(duplicate!=discovered.end())return;
      discovered.push_back({index,address.bundle,0,address.cab,address.object});
      InvalidateTargetDiscoveryMisses(*shared,address);
      Log("[DEMAND-TARGET-DISCOVERED] mod=%s path=%s asset=%s bundle=%016llX requestLocal=1",target.mod.c_str(),
        target.source.path.c_str(),target.source.asset.c_str(),address.bundle);
    };
    auto rememberRestoration=[&](const Identity& identity,const NativeMeshAddress& address){
      auto& addresses=planner.discoveredRestorations[identity];
      if(std::none_of(addresses.begin(),addresses.end(),[&](const auto& known){
          return known.bundle==address.bundle&&known.cab==address.cab&&known.object==address.object;})){
        addresses.push_back(address);
        InvalidateTargetDiscoveryMisses(*shared,address);
        Log("[DEMAND-BASELINE-DISCOVERED] scope=%llu path=%s asset=%s bundle=%016llX requestLocal=1 authorBindings=0",
          manifest->serial,identity.path.c_str(),identity.asset.c_str(),address.bundle);
      }
    };
    std::vector<size_t> remainingTargets;
    std::vector<const Identity*> remainingRestorations;
    const bool nativeComplete=!group.incompleteNative.count(hash);
    auto includeCarriers=[&](uint64_t candidate,const NativeMeshRoutes::Addresses& addresses){
      if(std::find(group.keys.begin(),group.keys.end(),candidate)==group.keys.end())return;
      for(const auto& address:addresses)
        if(std::find(group.keys.begin(),group.keys.end(),address.bundle)==group.keys.end())group.keys.push_back(address.bundle);
    };
    for(auto index:unresolvedTargets){
      const auto& identity=manifest->catalog->targets.at(index).source;
      auto route=std::lower_bound(manifest->bindings.begin(),manifest->bindings.end(),index,
        [](const Binding& binding,size_t target){return binding.target<target;});
      const auto candidate=route!=manifest->bindings.end()&&route->target==index?route->bundle:0;
      const auto addresses=group.ConfirmTarget(targetInspection,candidate,identity);
      for(const auto& address:addresses)rememberTarget(index,address);
      includeCarriers(candidate,addresses);
      if(addresses.empty()||!nativeComplete)remainingTargets.push_back(index);
    }
    for(const auto& identity:manifest->unresolvedRestorations){
      auto route=manifest->restorationCandidates.find(identity);
      const auto candidate=route==manifest->restorationCandidates.end()?0:route->second;
      const auto addresses=group.ConfirmTarget(targetInspection,candidate,identity);
      for(const auto& address:addresses)rememberRestoration(identity,address);
      includeCarriers(candidate,addresses);
      if(addresses.empty()||!nativeComplete)remainingRestorations.push_back(&identity);
    }
    if(!remainingTargets.empty()||!remainingRestorations.empty()){
      if(nativeComplete)try{
        group.Stage("preflight-root-mesh-routes",hash);
        auto source=group.Open(hash);
        const auto matchesPath=[&](const std::string& path){
          return std::any_of(remainingTargets.begin(),remainingTargets.end(),[&](size_t index){
            return manifest->catalog->targets.at(index).source.path==path;
          })||std::any_of(remainingRestorations.begin(),remainingRestorations.end(),[&](const Identity* identity){
            return identity->path==path;
          });
        };
        if(!targetInspection.NeedsRootMeshDiscovery(*source->reader,matchesPath)){
          source->file->VerifyStable();
          // This only rules out preparation for the root request. A PFB can
          // still reach this input through its own structural references.
          if(planner.targetDiscoveryMisses.size()<SharedScope::ActiveScopePlanner::kMaxCacheEntries){
            planner.targetDiscoveryMisses.try_emplace(hash,std::set<NativeReference>{});
            shared->FastAddMiss(hash);
          }
          sample.Outcome("no-mesh-route");return false;
        }
      }catch(const std::runtime_error&){
        // The normal discovery walk owns retries and inspection failure reporting.
      }
      auto seeds=group.MeshDiscoverySeeds(manifest->bundles);
      discoveryComplete=group.WalkMeshSources(std::move(seeds),[&](uint64_t key){
        InspectTargetInput(*shared,key,[&]{
          for(auto index:remainingTargets)
            for(const auto& address:group.FindTarget(targetInspection,key,manifest->catalog->targets.at(index).source))
              rememberTarget(index,address);
          for(auto identity:remainingRestorations)
            for(const auto& address:group.FindTarget(targetInspection,key,*identity))rememberRestoration(*identity,address);
          group.RememberMeshSources(key,targetInspection);
          group.sources.at(key)->reader->DiscardDecodedCache();
        });return planner.targetDiscoveryChecked.count(key)!=0;
      });
    }
  }
  // A dependency closure is only a routing hint. Inspect the serialized Mesh
  // references in the current input before preparing any author payloads.
  std::set<uint64_t> requestBundles(group.keys.begin(),group.keys.end());
  std::map<NativeReference,std::set<uint64_t>> carriers;
  std::map<uint64_t,std::vector<Binding>> bindings;
  auto rememberBinding=[&](size_t index,const NativeMeshAddress& address){
    requestBundles.insert(address.bundle);
    auto& rows=bindings[address.bundle];
    if(std::none_of(rows.begin(),rows.end(),[&](const auto& row){
        return row.target==index&&row.cab==address.cab&&row.object==address.object;}))
      rows.push_back({index,address.bundle,0,address.cab,address.object});
    carriers[CanonicalSerializedAssetReference({address.cab,address.object})].insert(address.bundle);
  };
  for(const auto& binding:manifest->bindings){
    if(!requestBundles.count(binding.bundle))continue;
    const auto& identity=manifest->catalog->targets.at(binding.target).source;
    const auto confirmed=group.ConfirmTarget(targetInspection,binding.bundle,identity);
    if(!confirmed.empty()){
      for(const auto& address:confirmed)rememberBinding(binding.target,address);
    }else if(!binding.asset&&planner.meshCandidateMisses.count({binding.bundle,identity})){
      if(manifest->PromoteUnresolvedTarget(binding.target)){
        fastSafeDependenciesGen.store(0,std::memory_order_release);
        shared->FastClearMisses();
        Log("[DEMAND-TARGET-HINT-STALE] scope=%llu target=%s#%s bundle=%016llX",
          manifest->serial,identity.path.c_str(),identity.asset.c_str(),binding.bundle);
      }
      discoveryComplete=false;
    }
  }
  for(const auto& row:planner.discoveredTargets)for(const auto& binding:row.second)
    if(requestBundles.count(binding.bundle))
      rememberBinding(row.first,{binding.bundle,binding.cab,binding.object});
  auto rememberRestoration=[&](const NativeMeshAddress& address){
    auto reference=CanonicalSerializedAssetReference({address.cab,address.object});
    carriers[std::move(reference)].insert(address.bundle);
  };
  for(const auto& row:manifest->restorationCandidates){
    if(!requestBundles.count(row.second))continue;
    for(const auto& address:group.ConfirmTarget(targetInspection,row.second,row.first))rememberRestoration(address);
  }
  for(const auto& row:planner.discoveredRestorations)for(const auto& address:row.second)
    if(requestBundles.count(address.bundle))rememberRestoration(address);
  std::set<NativeReference> candidates;
  for(const auto& row:carriers)candidates.insert(row.first);
  discoveryComplete=discoveryComplete&&!group.incompleteNative.count(hash);
  std::optional<std::set<NativeReference>> meshReferences;
  std::set<uint64_t> matchedCarriers;
  size_t matchedRenderers=0;
  auto inspectRenderers=[&]{
    group.Stage("match-requested-prefab-renderers",hash);
    auto source=group.Open(hash);auto& reader=*source->reader;
    auto* observed=canDiscover&&discoveryComplete?&meshReferences.emplace():nullptr;
    for(const auto& member:reader.directory.members){if(!(member.flags&4))continue;
      const auto& layout=targetInspection.Layout(reader,member);
      for(const auto& match:ProjectedMeshConsumers(layout,member.name,candidates,
          [&](int64_t id,const std::set<std::string>& fields){return reader.Project(member,layout,id,fields);},
          SerializedAssetCabKey,observed)){
        const auto reference=CanonicalSerializedAssetReference(match.mesh);
        const auto& owners=carriers.at(reference);
        matchedCarriers.insert(owners.begin(),owners.end());++matchedRenderers;
      }
    }
    if(!matchedRenderers&&observed)source->file->VerifyStable();
  };
  if(!candidates.empty())inspectRenderers();
  else if(canDiscover&&discoveryComplete&&group.sources.count(hash)){
    // A different request may later establish the logical identity of a
    // Mesh used here. Record the actual references before caching the miss.
    try{inspectRenderers();}
    catch(const std::runtime_error&){discoveryComplete=false;}
  }
  if(!matchedRenderers){
    if(discoveryComplete&&planner.targetDiscoveryMisses.size()<SharedScope::ActiveScopePlanner::kMaxCacheEntries){
      planner.targetDiscoveryMisses.try_emplace(hash,std::move(meshReferences));
      shared->FastAddMiss(hash);
    }
    sample.Outcome("unrelated");return false;
  }
  group.poolSources=true;
  auto routing=std::make_shared<Manifest>();routing->object=manifest->object;routing->serial=manifest->serial;
  routing->catalog=manifest->catalog;routing->meshRoutes=manifest->meshRoutes;
  for(auto key:matchedCarriers){
    routing->bundles.insert(key);
    auto found=bindings.find(key);
    if(found!=bindings.end())routing->bindings.insert(routing->bindings.end(),found->second.begin(),found->second.end());
    if(std::find(group.keys.begin(),group.keys.end(),key)==group.keys.end())group.keys.push_back(key);
  }
  group.manifest=routing;
  if(++sharedPrefabPreflightObservations<=128)
    Log("[DEMAND-PREFAB-HIT-PREFLIGHT] bundle=%016llX candidateMeshes=%zu matchedCarriers=%zu matchedRenderers=%zu authorPayloadsBeforeMatch=0",
      hash,candidates.size(),matchedCarriers.size(),matchedRenderers);
  discovery.Pause();
  discoveryTrace.Stop();
  EiemFrameTrace::Span scopeWaitTrace(EiemFrameTrace::Kind::PrepareWait,hash);
  EiemLoadPerformance::Scope scopeWait(EiemLoadPerformance::DemandScopeWait);
  performance.hit=true;auto scopeMutex=ScopePreparationLock(manifest->serial);std::unique_lock<std::mutex> scopeTransaction(*scopeMutex);group.scopeTransaction=&scopeTransaction;
  scopeWait.Pause();
  scopeWaitTrace.Stop();
  struct ScopeSnapshot {bool hadAuthors=false,hadParts=false;ScopeAuthors authors;std::vector<BuiltMeshPart> parts;} snapshot;
  {std::lock_guard<std::mutex> lock(mutex);auto priorAuthors=authors.find(manifest->serial);if(priorAuthors!=authors.end()){snapshot.hadAuthors=true;snapshot.authors=priorAuthors->second;}
    auto priorParts=scopeParts.find(manifest->serial);if(priorParts!=scopeParts.end()){snapshot.hadParts=true;snapshot.parts=priorParts->second;}}
  std::vector<std::pair<uint64_t,std::pair<std::string,uint64_t>>> inspections;
  bool hadPreparedGroup=false;uint64_t previousPreparedGroup=0;bool insertedPreparedGroup=false;
  bool hadRootUsage=false;SharedScope::RootUsage previousRootUsage;
  try{
    const auto initialKeys=group.keys;
    group.Stage("prepare-carrier-inputs");
    for(auto key:initialKeys)if(routing->bundles.count(key))group.Prepare(key,Q::Candidate::Target);
    Q::Record root;std::map<uint64_t,Q::Record> versionedRoots;
    group.Stage("prepare-target-consumers");
    std::set<uint64_t> requestKeys{hash};requestKeys.insert(matchedCarriers.begin(),matchedCarriers.end());
    for(auto key:initialKeys){if(!requestKeys.count(key))continue;auto verdict=routing->bundles.count(key)?Q::Candidate::Target:Q::Candidate::Yes;
      auto record=group.Prepare(key,verdict);
      if(verdict==Q::Candidate::Target||verdict==Q::Candidate::Yes)versionedRoots.insert_or_assign(key,record);
      if(key==hash)root=record;}
    std::vector<std::pair<uint64_t,uint64_t>> rootAliases;
    {EiemLoadPerformance::Scope rootsPerformance(EiemLoadPerformance::DemandRoots);
    group.Stage("stage-versioned-root-inputs");
    for(const auto& row:versionedRoots){auto input=group.VersionedRoot(row.first,row.second);
      input.carrierOnly=(row.first!=hash);
      rootAliases.emplace_back(row.first,input.key);
      // Cache the manifest's immutable keys. Resolve generation aliases when
      // the native tree actually selects its proxies.
      auto dependencies=group.Native(row.first);
      if(group.incompleteNative.count(row.first))group.incompleteNative.insert(input.key);
      group.native.emplace(input.key,std::move(dependencies));
      group.inputs.push_back(std::move(input));}
    }
    // A matched PFB references the current carrier's scoped CAB directly.
    // Keep that carrier in its own load tree even when the game's transitive
    // path reuses a native intermediary with an older dependency binding.
    auto prefabAlias=std::find_if(rootAliases.begin(),rootAliases.end(),[hash](const auto& row){return row.first==hash;});
    if(prefabAlias!=rootAliases.end())for(const auto& row:rootAliases){
      if(row.first!=hash&&matchedCarriers.count(row.first))group.edges[prefabAlias->second].push_back(row.second);
    }
    // Validate all inherited native edges before publishing any consumer view.
    group.Stage("validate-shared-dependencies");
    for(const auto& input:group.inputs)for(auto key:input.dependencies){EiemDemandSharedGraph::Input existing;
      if(std::find(group.keys.begin(),group.keys.end(),key)!=group.keys.end())group.Native(key);}
    for(const auto& row:group.prepared){if(!group.pendingTokens.count(row.first))continue;
      auto record=registry.Get(row.first);auto source=group.sources.at(record.bundle);
      inspections.push_back({row.first,{Q::Name(source->physical),source->offset}});}
    if(root.token){auto prior=shared->preparedGroups.find(hash);if(prior==shared->preparedGroups.end()){
        insertedPreparedGroup=shared->preparedGroups.emplace(hash,root.token).second;
      }else{hadPreparedGroup=true;previousPreparedGroup=prior->second;prior->second=root.token;}
      std::lock_guard<std::mutex> lock(shared->usageMutex);auto oldUsage=shared->rootUsage.find(hash);
      if(oldUsage!=shared->rootUsage.end()){hadRootUsage=true;previousRootUsage=oldUsage->second;}
      SharedScope::RootUsage usage{group.usedMods,group.usedMaterials,group.usedLogicalDependencies};
      usage.usedTextures=group.usedTextures;
      for(const auto& mod:group.usedMods){auto author=manifest->catalog->authors.find(mod);
        if(author!=manifest->catalog->authors.end())usage.animationOwners.emplace(mod,author->second->catalog->AcquireAnimationOwner());}
      shared->rootUsage.insert_or_assign(hash,std::move(usage));}
    {std::lock_guard<std::mutex> lock(mutex);for(const auto& inspection:inspections)inspected.insert(inspection);}
    CommitDependencyInputs(group);
    EiemLoadPerformance::Scope publishPerformance(EiemLoadPerformance::DemandPublish);
    for(const auto& row:rootAliases){aliasSourceFilter.Add(row.first);shared->bundleNamespace.BindRoot(row.first,row.second);}
    group.Stage("publish-prepared-inputs");
    for(auto& row:group.prepared)if(group.pendingTokens.count(row.first))PublishPreparedShared(row.first,row.second);
    for(const auto& row:rootAliases){
      if(row.first==hash){
        if(auto vr=versionedRoots.find(row.first);vr!=versionedRoots.end()&&vr->second.token)
          shared->FastSetPrepared(row.first,vr->second.token);
        else
          shared->FastEraseMiss(row.first);
      }else{
        // Carrier-only aliases must NOT enter fastPreparedGroups so a direct root
        // request for this bundle still promotes carrierOnly -> false and registers
        // preparedGroups ownership.
        shared->FastEraseMiss(row.first);
      }
    }
    if(root.token)shared->FastSetPrepared(hash,root.token);
    const double prepMs = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
    Log("[DEMAND-SHARED-GROUP] scope=%llu bundle=%016llX nativeDependencies=%zu openedHeaders=%zu preparedInputs=%zu sharedInputs=%zu completeMaterials=%zu prepareMs=%.3f wholeGameScan=0 nativeObjectsCreatedByEff=0",
      manifest->serial,hash,native.size(),group.headerReads,group.prepared.size(),shared->graph.Size(),group.materials,prepMs);
    {
      std::string modsSummary;
      for(const auto& m:group.usedMods){if(!modsSummary.empty())modsSummary+=", ";modsSummary+=m;}
      RuntimePerf::RecordDemandLoad(hash,modsSummary,prepMs,group.headerReads,group.prepared.size(),group.materials,
                                    group.headerReadMs,group.materialBuildMs,group.texturePrepMs);
    }
    sample.Outcome("prepared");
    return true;
  }catch(...){
    auto failure=std::current_exception();bool deterministic=RememberPreparationFailure(*shared,hash,failure);
    try{throw;}catch(const std::exception& e){Log("[DEMAND-SHARED-GAP] phase=group bundle=%016llX stage=%s openKey=%016llX openName=%s reason=%s",hash,group.phase,group.openingKey,group.openingName.c_str(),e.what());}
      catch(...){Log("[DEMAND-SHARED-GAP] phase=group bundle=%016llX stage=%s reason=non-standard-exception",hash,group.phase);}
    {std::lock_guard<std::mutex> lock(mutex);if(snapshot.hadAuthors)authors[manifest->serial]=std::move(snapshot.authors);else authors.erase(manifest->serial);
      if(snapshot.hadParts)scopeParts[manifest->serial]=std::move(snapshot.parts);else scopeParts.erase(manifest->serial);
      for(const auto& inspection:inspections)inspected.erase(inspection);}
    if(insertedPreparedGroup){shared->preparedGroups.erase(hash);shared->FastErasePrepared(hash);}
    else if(hadPreparedGroup){shared->preparedGroups[hash]=previousPreparedGroup;if(!deterministic)shared->FastSetPrepared(hash,previousPreparedGroup);}
    if(deterministic)shared->FastAddMiss(hash);
    {std::lock_guard<std::mutex> lock(shared->usageMutex);if(hadRootUsage)shared->rootUsage.insert_or_assign(hash,std::move(previousRootUsage));else shared->rootUsage.erase(hash);}
    for(auto token:group.pendingTokens)PublishPrepared(token,{},true,failure);
    if(!deterministic){std::lock_guard<std::mutex> lock(mutex);for(auto token:group.pendingTokens)preparedInputs.erase(token);}
    throw;
  }
}
void InstallSharedInputs(void** assemblies,size_t count){
  if(auto texture=FindClass("UnityEngine","Texture",assemblies,count)){
    textureMemoryApi.current=Exact(texture,"get_currentTextureMemory",{},"System.UInt64",true);
    textureMemoryApi.desired=Exact(texture,"get_desiredTextureMemory",{},"System.UInt64",true);
    textureMemoryApi.target=Exact(texture,"get_targetTextureMemory",{},"System.UInt64",true);
    textureMemoryApi.nonStreaming=Exact(texture,"get_nonStreamingTextureMemory",{},"System.UInt64",true);
  }
  if(auto quality=FindClass("UnityEngine","QualitySettings",assemblies,count)){
    textureMemoryApi.active=Exact(quality,"get_streamingMipmapsActive",{},"System.Boolean",true);
    textureMemoryApi.budget=Exact(quality,"get_streamingMipmapsMemoryBudget",{},"System.Single",true);
  }
  if(auto texture=FindClass("UnityEngine","Texture2D",assemblies,count)){
    textureMemoryApi.texture2dClass=texture;
    textureMemoryApi.streaming=Exact(texture,"get_streamingMipmaps",{},"System.Boolean",false);
    textureMemoryApi.loadedMip=Exact(texture,"get_loadedMipmapLevel",{},"System.Int32",false);
    textureMemoryApi.desiredMip=Exact(texture,"get_desiredMipmapLevel",{},"System.Int32",false);
  }
  auto vfs=FindClass("Beyond.VFS","VirtualFileSystem",assemblies,count);Require(vfs,"shared native VFS class absent");
  sharedApi.vfsInstance=Exact(vfs,"get_instance",{},"Beyond.VFS.VirtualFileSystem",true);
  void *iterator=nullptr,*infoClass=nullptr;
  while(auto method=il2cpp_class_get_methods(vfs,&iterator))if(!strcmp(il2cpp_method_get_name(method),"GetFileInfo")&&il2cpp_method_get_param_count(method)==2&&
      StartupDependencies::TypeName(il2cpp_method_get_param(method,0))=="System.String"){
    Require(!sharedApi.vfsQuery,"shared native VFS query ambiguous");sharedApi.vfsQuery=method;infoClass=il2cpp_class_from_type(il2cpp_method_get_param(method,1));}
  Require(sharedApi.vfsInstance&&infoClass,"shared native VFS lookup absent");sharedApi.infoSize=StartupDependencies::ValueSize(infoClass);
  auto infoType=il2cpp_method_get_param(sharedApi.vfsQuery,1);
  Require(il2cpp_type_is_byref(infoType)&&StartupDependencies::TypeName(il2cpp_method_get_return_type(sharedApi.vfsQuery))=="System.Boolean",
    "shared native VFS query must be Boolean GetFileInfo(String, ref FileInfo)");
  auto infoTypeName=StartupDependencies::TypeName(infoType);
  auto width=[&](const char* name){auto type=StartupDependencies::TypeName(il2cpp_field_get_type(StartupDependencies::Field(infoClass,name)));
    Require(type=="System.Int64"||type=="System.UInt64"||type=="System.Int32"||type=="System.UInt32","shared native VFS field ABI differs");return type=="System.Int64"||type=="System.UInt64"?size_t(8):size_t(4);};
  sharedApi.offsetWidth=width("offset");sharedApi.lengthWidth=width("len");sharedApi.offset=StartupDependencies::ValueOffset(infoClass,"offset",sharedApi.offsetWidth);sharedApi.length=StartupDependencies::ValueOffset(infoClass,"len",sharedApi.lengthWidth);
  sharedApi.vfsPhysical=Exact(infoClass,"GetChunkFileRedirectedLoaderPath",{},"System.String",false);sharedApi.vfsEncrypted=Exact(infoClass,"get_bUseEncrypt",{},"System.Boolean",false);
  Require(sharedApi.vfsPhysical&&sharedApi.vfsEncrypted,"shared native VFS path accessors absent");
  auto manifest=FindClass("Beyond.ManifestBinary","RuntimeManifestBinary",assemblies,count);auto scalar=StartupDependencies::TypeName(il2cpp_method_get_param(StartupDependencies::api.bundleName,0));
  auto proxy=FindClass("","BundleProxy",assemblies,count);auto manager=il2cpp_class_from_type(il2cpp_field_get_type(StartupDependencies::api.proxyManagerField));
  sharedApi.proxyHashField=StartupDependencies::Field(proxy,"<hashName>k__BackingField");
  sharedApi.proxyAssetBundleField=StartupDependencies::Field(proxy,"<assetBundle>k__BackingField");
  sharedApi.proxyLoadRequestField=StartupDependencies::Field(proxy,"m_loadRequest");
  Require(il2cpp_field_set_value_object,"shared BundleProxy object-reference setter API absent");
  Require(StartupDependencies::TypeName(il2cpp_field_get_type(sharedApi.proxyLoadRequestField))=="UnityEngine.AssetBundleCreateRequest",
    "shared BundleProxy load request field ABI differs");
  sharedApi.proxyLoadingOperationField=StartupDependencies::Field(proxy,"<loadingOperationID>k__BackingField");
  sharedApi.proxyLoadingGroupField=StartupDependencies::Field(proxy,"<loadingGroupID>k__BackingField");
  Require(StartupDependencies::TypeName(il2cpp_field_get_type(sharedApi.proxyLoadingOperationField))=="System.Int32"&&
    StartupDependencies::TypeName(il2cpp_field_get_type(sharedApi.proxyLoadingGroupField))=="System.Int32",
    "shared BundleProxy operation/group field ABI differs");
  sharedApi.proxyBundleFlag=Exact(proxy,"get_bundleFlag",{},"System.Int32",false);
  sharedApi.proxyIsLoading=Exact(proxy,"get_isLoading",{},"System.Boolean",false);
  sharedApi.proxyIsSuccessToLoad=Exact(proxy,"get_isSuccessToLoad",{},"System.Boolean",false);
  sharedApi.proxyIsFailedToLoad=Exact(proxy,"get_isFailedToLoad",{},"System.Boolean",false);
  sharedApi.proxyHasErrorOrUnloaded=Exact(proxy,"get_hasErrorOrUnloaded",{},"System.Boolean",false);
  sharedApi.proxyFinishWithBundle=Exact(proxy,"_FinishWithBundle",{"UnityEngine.AssetBundle"},"System.Void",false);
  Require(sharedApi.proxyHashField&&sharedApi.proxyAssetBundleField&&sharedApi.proxyLoadRequestField&&sharedApi.proxyBundleFlag&&
    sharedApi.proxyIsLoading&&sharedApi.proxyIsSuccessToLoad&&sharedApi.proxyIsFailedToLoad&&sharedApi.proxyHasErrorOrUnloaded&&sharedApi.proxyFinishWithBundle,
    "shared BundleProxy state accessors absent");
  auto unique=[&](void* klass,const char* name,uint32_t parameters){void *result=nullptr,*it=nullptr;while(auto method=il2cpp_class_get_methods(klass,&it))
      if(!strcmp(il2cpp_method_get_name(method),name)&&il2cpp_method_get_param_count(method)==parameters){Require(!result,std::string("ambiguous shared native API: ")+name);result=method;}
    Require(result&&((MInfo*)result)->mp,std::string("shared native API absent: ")+name);return result;};
  auto category=unique(manifest,"GetBundleCategory",1);sharedApi.categoryInfo=category;
  auto categoryType=il2cpp_method_get_return_type(category);auto categoryClass=il2cpp_class_from_type(categoryType);
  auto categoryName=StartupDependencies::TypeName(categoryType);std::string categoryUnderlying;void* categoryFields=nullptr;
  while(auto field=il2cpp_class_get_fields(categoryClass,&categoryFields))if(!strcmp(il2cpp_field_get_name(field),"value__")){
    Require(!(il2cpp_field_get_flags(field)&0x10),"shared bundle category enum value__ must be an instance field");
    categoryUnderlying=StartupDependencies::TypeName(il2cpp_field_get_type(field));break;
  }
  auto categoryWidth=StartupDependencies::ValueSize(categoryClass);
  Require(categoryUnderlying=="System.Byte"&&categoryWidth==sizeof(uint8_t),"shared bundle category ABI differs: "+categoryName+"/"+categoryUnderlying+"/"+std::to_string(categoryWidth));
  Log("[DEMAND-SHARED-CATEGORY-ABI] return=%s underlying=%s bytes=%zu",categoryName.c_str(),categoryUnderlying.c_str(),categoryWidth);
  auto unsafe=FindClass("Beyond","UnSafeString",assemblies,count);
  Require(unsafe&&il2cpp_type_get_type(il2cpp_class_get_type(unsafe))==0x12,"shared bundle unsafe name must be a managed reference");
  sharedApi.unsafeFromString=Exact(unsafe,"op_Implicit",{"System.String"},"Beyond.UnSafeString",true);Require(sharedApi.unsafeFromString,"shared bundle unsafe string conversion absent");
  auto hook=[&](void* klass,const char* name,std::initializer_list<const char*> args,const char* result,bool isStatic,void* detour,void** original){
    Require(Entry::Install(klass,name,args,result,isStatic,detour,original),std::string("shared native hook absent: ")+name);};
  auto treeSync=unique(manager,"_LoadBundleProxySync",3),tree=unique(manager,"_LoadBundleProxy",6),assetTree=unique(manager,"_LoadAssetProxy",4);
  auto proxyLookup=unique(manager,"GetOrCreateBundleProxy",2);auto proxyType=StartupDependencies::TypeName(il2cpp_method_get_return_type(proxyLookup));
  sharedApi.proxyLookupInfo=proxyLookup;sharedApi.treeSyncInfo=treeSync;
  sharedApi.materialTree=tree;
  sharedApi.operationGroup=Exact(manager,"GenOperationGroupID",{},"System.Int32",true);
  sharedApi.dependenciesReady=Exact(proxy,"IsAllDependenciesLoaded",{},"System.Boolean",false);
  if(auto material=FindClass("UnityEngine","Material",assemblies,count))
    sharedApi.switchMaterialType=FullResourceReload::Type(material);
  auto operationUpdate=unique(manager,"_UpdateOperationLoadBundle",1);
  auto operationParam=il2cpp_method_get_param(operationUpdate,0);
  auto operationType=StartupDependencies::TypeName(operationParam);
  Require(il2cpp_type_is_byref(operationParam),"shared load operation parameter must be by-reference");
  auto operationClass=il2cpp_class_from_type(operationParam);
  Require(operationClass,"shared load operation value type absent");
  auto operationSize=StartupDependencies::ValueSize(operationClass);
  Require(operationSize>=sizeof(void*),"shared load operation value type is smaller than BundleProxy reference");
  auto operationBundleHashNameField=StartupDependencies::Field(operationClass,"bundleHashName");
  const auto operationBundleHashNameType=StartupDependencies::TypeName(il2cpp_field_get_type(operationBundleHashNameField));
  Require(IsBundleKeyFieldType(operationBundleHashNameType),
    "shared load operation bundleHashName must be a 64-bit integer");
  sharedApi.operationBundleHashNameOffset=StartupDependencies::ValueOffset(operationClass,"bundleHashName",sizeof(uint64_t));
  Require(sharedApi.operationBundleHashNameOffset<=operationSize-sizeof(uint64_t),
    "shared load operation bundleHashName offset exceeds value type");
  sharedApi.operationBundleProxyField=StartupDependencies::Field(operationClass,"bundleProxy");
  auto operationProxyType=il2cpp_field_get_type(sharedApi.operationBundleProxyField);
  Require(!il2cpp_type_is_byref(operationProxyType)&&il2cpp_type_get_type(operationProxyType)==0x12&&
    StartupDependencies::TypeName(operationProxyType).find("BundleProxy")!=std::string::npos,
    "shared load operation BundleProxy field must be an object reference");
  sharedApi.operationBundleProxyOffset=StartupDependencies::ValueOffset(operationClass,"bundleProxy",sizeof(void*));
  Require(sharedApi.operationBundleProxyOffset<=operationSize-sizeof(void*),"shared load operation BundleProxy offset exceeds value type");
  Log("[DEMAND-SHARED-OPERATION-ABI] manager=%s parameterByRef=1 valueBytes=%zu bundleHashNameType=%s bundleHashNameOffset=%zu bundleProxyOffset=%zu fieldRead=value-memory",
    operationType.c_str(),operationSize,operationBundleHashNameType.c_str(),sharedApi.operationBundleHashNameOffset,sharedApi.operationBundleProxyOffset);
  hook(manager,"GetOrCreateBundleProxy",{scalar.c_str(),"System.Boolean"},proxyType.c_str(),false,(void*)SharedGetOrCreate,(void**)&originalSharedProxyLookup);
  hook(proxy,"IsAllDependenciesLoaded",{},"System.Boolean",false,(void*)SharedDependenciesReady,(void**)&originalSharedDependencyReady);
  auto pack=StartupDependencies::TypeName(il2cpp_method_get_param(tree,0));auto proxyName=StartupDependencies::TypeName(il2cpp_method_get_param(tree,1));
  sharedApi.managerTryGetBundleProxy=Exact(manager,"TryGetBundleProxy",{scalar.c_str()},proxyName.c_str(),false);
  sharedApi.proxyReleaseBundleRef=Exact(proxy,"ReleaseBundleRef",{proxyName.c_str()},"System.Void",false);
  sharedApi.proxyRetainBundleRef=Exact(proxy,"RetainBundleRef",{proxyName.c_str()},"System.Void",false);
  Require(sharedApi.managerTryGetBundleProxy&&sharedApi.proxyReleaseBundleRef&&sharedApi.proxyRetainBundleRef,"shared native dependency reference API absent");
  hook(proxy,"RetainBundleRef",{proxyName.c_str()},"System.Void",false,(void*)SharedRetainBundleRef,(void**)&originalRetainBundleRef);
  Require(StartupDependencies::TypeName(il2cpp_method_get_param(treeSync,0))==pack&&StartupDependencies::TypeName(il2cpp_method_get_param(treeSync,1))==proxyName,
    "shared native load-tree argument ABI differs");
  auto packSize=StartupDependencies::ValueSize(il2cpp_class_from_type(il2cpp_method_get_param(tree,0)));Require(packSize>8&&packSize<=4096,"shared native AssetPackInfo indirect ABI differs");
  auto asset=StartupDependencies::TypeName(il2cpp_method_get_param(assetTree,0));auto priority=StartupDependencies::TypeName(il2cpp_method_get_param(assetTree,3));
  Require(StartupDependencies::ValueSize(il2cpp_class_from_type(il2cpp_method_get_param(assetTree,3)))==4,"shared native asset priority ABI differs");
  hook(manager,"_LoadBundleProxySync",{pack.c_str(),proxyName.c_str(),"System.Int32"},"System.Void",false,(void*)TreeSync,(void**)&originalTreeSync);
  hook(manager,"_LoadBundleProxy",{pack.c_str(),proxyName.c_str(),"System.Int32","System.Int32","System.Boolean","System.Int32"},"System.Void",false,(void*)Tree,(void**)&originalTree);
  hook(manager,"_UpdateOperationLoadBundle",{operationType.c_str()},"System.Void",false,(void*)SharedOperationUpdate,(void**)&originalSharedOperationUpdate);
  hook(manager,"UnloadBundleProxyDeps",{proxyName.c_str()},"System.Void",false,(void*)SharedUnloadDependencies,(void**)&originalSharedUnloadDependencies);
  hook(manager,"_LoadAssetProxy",{asset.c_str(),"System.Int32","System.Boolean",priority.c_str()},asset.c_str(),false,(void*)AssetTree,(void**)&originalAssetTree);
  const char* priorityKeyType=nullptr;
  if(Exact(manager,"_ForcePriorityAssetBundleOperation",{asset.c_str(),"System.Int64"},"System.Void",false))priorityKeyType="System.Int64";
  else if(Exact(manager,"_ForcePriorityAssetBundleOperation",{asset.c_str(),"System.UInt64"},"System.Void",false))priorityKeyType="System.UInt64";
  if(priorityKeyType){
    hook(manager,"_ForcePriorityAssetBundleOperation",{asset.c_str(),priorityKeyType},"System.Void",false,
      (void*)SharedForcePriorityAssetBundle,(void**)&originalSharedPriorityAssetBundle);
    Log("[DEMAND-SHARED-PRIORITY-ABI] manager=%s assetProxy=%s bundleHashName=%s enabled=1",
      StartupDependencies::TypeName(il2cpp_class_get_type(manager)).c_str(),asset.c_str(),priorityKeyType);
  }else Log("[DEMAND-SHARED-PRIORITY-ABI] manager=%s assetProxy=%s enabled=0",
      StartupDependencies::TypeName(il2cpp_class_get_type(manager)).c_str(),asset.c_str());
  hook(proxy,"LoadSync",{},"System.Boolean",false,(void*)SharedProxyLoadSync,(void**)&originalSharedProxyLoadSync);
  hook(proxy,"LoadAsync",{},"System.Boolean",false,(void*)SharedProxyLoadAsync,(void**)&originalSharedProxyLoadAsync);
  hook(proxy,"UpdateLoading",{},"System.Void",false,(void*)SharedProxyUpdateLoading,(void**)&originalSharedProxyUpdateLoading);
  hook(proxy,"_LoadImmediate",{},"System.Void",false,(void*)SharedProxyLoadImmediate,(void**)&originalSharedProxyLoadImmediate);
  hook(manifest,"GetBundleFlags",{scalar.c_str()},"System.Int32",false,(void*)SharedFlags,(void**)&originalSharedFlags);
  hook(manifest,"GetBundleCategory",{scalar.c_str()},categoryName.c_str(),false,(void*)SharedCategory,(void**)&originalSharedCategory);
  hook(manifest,"GetBundleNameString",{scalar.c_str()},"System.String",false,(void*)SharedName,(void**)&originalSharedName);
  hook(manifest,"GetBundleNameUnSafeString",{scalar.c_str()},"Beyond.UnSafeString",false,(void*)SharedUnsafe,(void**)&originalSharedUnsafe);
  auto listName=StartupDependencies::TypeName(il2cpp_method_get_param(StartupDependencies::api.allInfo,1));
  sharedApi.reverseInfo=Exact(manifest,"TryGetBundleReverseDeps",{scalar.c_str(),listName.c_str()},"System.Boolean",false);
  Require(sharedApi.reverseInfo,"shared native reverse dependency method info absent");
  hook(manifest,"TryGetBundleReverseDeps",{scalar.c_str(),listName.c_str()},"System.Boolean",false,(void*)SharedReverse,(void**)&originalSharedReverse);
  hook(vfs,"GetFileInfo",{"System.String",infoTypeName.c_str()},"System.Boolean",false,(void*)SharedVfsGetFileInfo,(void**)&originalSharedVfsQuery);
  hook(proxy,"_LoadAssetBundle",{"System.String"},"UnityEngine.AssetBundle",true,(void*)SharedLoad,(void**)&originalSharedLoad);
  hook(proxy,"_LoadAssetBundleAsync",{"System.String"},"UnityEngine.AssetBundleCreateRequest",true,(void*)SharedLoadAsync,(void**)&originalSharedLoadAsync);
  InstallPrefabCache(assemblies,count);
  sharedInputsEnabled=true;Log("[DEMAND-SHARED-READY] gameDependencyQueue=1 gameProxyLifecycle=1 vfsNativeLoadRouting=1 vfsFileInfoAlias=1 asyncRequestPreserved=1 temporaryTreeProxyKeyRoute=1 operationBundleKeyAlias=1 proxyHashRestored=1 wholeGameScan=0 proxyLoadStateProbe=1 requestScope=load-tree");
}
} } // namespace Entry::DemandLoadingProbe
