#pragma once
namespace Entry { namespace DemandLoadingProbe {

// Included inside DemandLoadingProbe. The game's AssetProxy cache precedes
// its BundleProxy lookup. Only the cache key changes for a refreshed Prefab;
// AssetInfoPack still contains the real path, type and source Bundle.
using PrefabLookupFn=void(*)(void*,void*,void*,void**,void*);
using PrefabKeyFn=uint64_t(*)(uint64_t,void*,void*);
using PrefabInstanceKeyFn=uint64_t(*)(void*,void*);
using PrefabFreeFn=void(*)(void*,void*,void*);
PrefabLookupFn originalPrefabLookup=nullptr;
PrefabKeyFn originalPrefabKey=nullptr;
PrefabInstanceKeyFn originalPrefabInstanceKey=nullptr;
PrefabFreeFn originalPrefabFree=nullptr;
void *prefabPackManifest=nullptr,*prefabPools=nullptr,*prefabPoolLookup=nullptr;
std::atomic<bool> prefabCacheReady{false},prefabCacheHasRoutes{false},prefabCacheHasProxies{false},prefabContainerCaptured{false};
std::atomic<unsigned> prefabCacheDiagnostics{0};
std::mutex prefabCacheMutex;
std::map<uint64_t,uint64_t> refreshedPrefabPaths;
Ref prefabContainerRef;

struct PrefabCacheIdentity {
  uint64_t logical=0,isolated=0,path=0;
  bool operator==(const PrefabCacheIdentity& other) const {
    return logical==other.logical&&isolated==other.isolated&&path==other.path;
  }
};
struct PrefabCacheEntry {Ref proxy;PrefabCacheIdentity key;};
std::map<void*,PrefabCacheEntry> versionedPrefabProxies;
struct ProxyPtrBloom {
  static constexpr size_t kWords=1024;
  std::array<std::atomic<uint64_t>,kWords> bits{};
  static uint64_t Mix(uint64_t x) noexcept {
    x^=x>>30;x*=0xbf58476d1ce4e5b9ULL;x^=x>>27;x*=0x94d049bb133111ebULL;x^=x>>31;return x;
  }
  void Add(const void* p) noexcept {
    const uint64_t k=reinterpret_cast<uintptr_t>(p);
    const uint64_t h1=Mix(k),h2=Mix(k^0x9e3779b97f4a7c15ULL);
    bits[(h1>>6)&(kWords-1)].fetch_or(1ULL<<(h1&63),std::memory_order_release);
    bits[(h2>>6)&(kWords-1)].fetch_or(1ULL<<(h2&63),std::memory_order_release);
  }
  bool MayContain(const void* p) const noexcept {
    const uint64_t k=reinterpret_cast<uintptr_t>(p);
    const uint64_t h1=Mix(k);
    if(!(bits[(h1>>6)&(kWords-1)].load(std::memory_order_acquire)&(1ULL<<(h1&63))))return false;
    const uint64_t h2=Mix(k^0x9e3779b97f4a7c15ULL);
    return (bits[(h2>>6)&(kWords-1)].load(std::memory_order_acquire)&(1ULL<<(h2&63)))!=0;
  }
} versionedProxyFilter;

struct PrefabCacheLookupScope {
  static thread_local PrefabCacheLookupScope* current;
  PrefabCacheLookupScope* prior=current;
  PrefabCacheIdentity key;
  bool used=false;
  PrefabCacheLookupScope(){current=this;}
  ~PrefabCacheLookupScope(){current=prior;}
};
thread_local PrefabCacheLookupScope* PrefabCacheLookupScope::current=nullptr;

void RefreshPrefabCachePaths(uint64_t generation,const std::vector<uint64_t>& hashes) {
  if(!prefabCacheReady||hashes.empty())return;
  std::lock_guard<std::mutex> lock(prefabCacheMutex);
  for(auto hash:hashes)if(hash)refreshedPrefabPaths[hash]=generation;
  prefabCacheHasRoutes=!refreshedPrefabPaths.empty();
}
void PruneDeadVersionedProxies() noexcept {
  if(!prefabCacheReady||!prefabCacheHasProxies)return;
  std::lock_guard<std::mutex> lock(prefabCacheMutex);
  for(auto it=versionedPrefabProxies.begin();it!=versionedPrefabProxies.end();){
    if(it->second.proxy.Get()!=it->first)it=versionedPrefabProxies.erase(it);
    else ++it;
  }
  prefabCacheHasProxies=!versionedPrefabProxies.empty();
}
bool IsLogicalPrefabSlotOccupied(uint64_t pathHash) noexcept {
  if(!pathHash||!prefabPools||!prefabPoolLookup||!originalPrefabKey||!FullResourceReload::prefabType.Get())
    return true;
  void* container=nullptr;
  {
    std::lock_guard<std::mutex> lock(prefabCacheMutex);
    container=prefabContainerRef.Get();
  }
  if(!container){
    prefabContainerCaptured.store(false,std::memory_order_release);
    return true;
  }
  try{
    auto pools=Ref::Make(Call(prefabPools,container),false);
    if(!pools.Get())return true;
    uint64_t logKey=originalPrefabKey(pathHash,FullResourceReload::prefabType.Get(),nullptr);
    void* existing=nullptr;
    void* args[]={&logKey,&existing};
    return RuntimeShapes::Scalar<unsigned char>(prefabPoolLookup,pools.Get(),args)!=0&&existing!=nullptr;
  }catch(...){
    return true;
  }
}
void PruneRefreshedPrefabCachePaths(uint64_t currentGeneration,
                                    const std::unordered_set<uint64_t>* keepHashes) noexcept {
  if(!prefabCacheReady)return;
  std::vector<uint64_t> candidates;
  {
    std::lock_guard<std::mutex> lock(prefabCacheMutex);
    for(const auto& [hash,epoch]:refreshedPrefabPaths){
      if(epoch<=currentGeneration&&(!keepHashes||!keepHashes->count(hash)))
        candidates.push_back(hash);
    }
  }
  // Never erase a refreshed route while a stale AssetProxy still occupies the native
  // key.logical slot in BundleProxyContainer.assetPools (e.g. startup-preloaded character
  // prefabs that have no live world/UI instance yet and are later spawned in Free Mode).
  // Query IL2CPP strictly outside prefabCacheMutex to avoid lock inversion.
  std::vector<uint64_t> unoccupied;
  unoccupied.reserve(candidates.size());
  for(uint64_t hash:candidates){
    if(!IsLogicalPrefabSlotOccupied(hash))unoccupied.push_back(hash);
  }
  std::lock_guard<std::mutex> lock(prefabCacheMutex);
  for(uint64_t hash:unoccupied){
    auto it=refreshedPrefabPaths.find(hash);
    if(it!=refreshedPrefabPaths.end()&&it->second<=currentGeneration&&(!keepHashes||!keepHashes->count(hash)))
      refreshedPrefabPaths.erase(it);
  }
  prefabCacheHasRoutes=!refreshedPrefabPaths.empty();
  for(auto it=versionedPrefabProxies.begin();it!=versionedPrefabProxies.end();){
    if(it->second.proxy.Get()!=it->first)it=versionedPrefabProxies.erase(it);
    else ++it;
  }
  prefabCacheHasProxies=!versionedPrefabProxies.empty();
}
PrefabCacheIdentity KeyForPrefabProxy(void* proxy) {
  if(!proxy||!prefabCacheHasProxies.load(std::memory_order_acquire)||!versionedProxyFilter.MayContain(proxy))return {};
  std::lock_guard<std::mutex> lock(prefabCacheMutex);
  auto found=versionedPrefabProxies.find(proxy);
  if(found!=versionedPrefabProxies.end()&&found->second.proxy.Get()==proxy)return found->second.key;
  return {};
}
void SetPrefabProxyKey(void* proxy,PrefabCacheIdentity key) {
  if(!proxy||(!key.isolated&&!prefabCacheHasProxies.load(std::memory_order_acquire)))return;
  std::lock_guard<std::mutex> lock(prefabCacheMutex);
  if(key.isolated){versionedProxyFilter.Add(proxy);versionedPrefabProxies.insert_or_assign(proxy,PrefabCacheEntry{Ref::Make(proxy,true),key});}
  else versionedPrefabProxies.erase(proxy);
  prefabCacheHasProxies.store(!versionedPrefabProxies.empty(),std::memory_order_release);
}
uint64_t PrefabCacheKey(uint64_t path,void* type,void* info) {
  auto key=originalPrefabKey(path,type,info);
  auto scope=PrefabCacheLookupScope::current;
  if(!scope||!scope->key.isolated||scope->key.path!=path||scope->key.logical!=key)return key;
  scope->used=true;
  return scope->key.isolated;
}
uint64_t PrefabCacheInstanceKey(void* proxy,void* info) {
  auto key=KeyForPrefabProxy(proxy);
  return key.isolated?key.isolated:originalPrefabInstanceKey(proxy,info);
}
void FreePrefabCacheProxy(void* container,void* proxy,void* info) {
  if(!prefabCacheHasProxies.load(std::memory_order_acquire)||!versionedProxyFilter.MayContain(proxy)){
    originalPrefabFree(container,proxy,info);return;
  }
  // Native Free recomputes its key from the path and type. FreeByKey callers
  // instead obtain the key through the instance getter above.
  PrefabCacheLookupScope scope;
  scope.key=KeyForPrefabProxy(proxy);
  originalPrefabFree(container,proxy,info);
  if(scope.key.isolated){
    bool stillInPool=false;
    if(container&&prefabPools&&prefabPoolLookup){
      try{
        auto pools=Ref::Make(Call(prefabPools,container),false);
        if(pools.Get()){
          void* cached=nullptr;
          uint64_t isoKey=scope.key.isolated;
          void* args[]={&isoKey,&cached};
          if(RuntimeShapes::Scalar<unsigned char>(prefabPoolLookup,pools.Get(),args)&&cached==proxy)
            stillInPool=true;
        }
      }catch(...){}
    }
    if(!stillInPool)SetPrefabProxyKey(proxy,{});
  }
}
PrefabCacheIdentity SelectPrefabCacheKey(void* container,void* pack,void* type) {
  if(!prefabCacheHasRoutes||!pack||type!=FullResourceReload::prefabType.Get())return {};
  uint64_t path=0,epoch=0;
  memcpy(&path,static_cast<const char*>(pack)+api.assetOffset,sizeof(path));
  {
    std::lock_guard<std::mutex> lock(prefabCacheMutex);
    auto found=refreshedPrefabPaths.find(path);
    if(found==refreshedPrefabPaths.end())return {};
    epoch=found->second;
  }
  auto manifest=Ref::Make(Call(prefabPackManifest,pack),false);
  if(!manifest.Get())return {};
  auto state=Current(manifest.Get());
  uint64_t bundle=0;
  memcpy(&bundle,static_cast<const char*>(pack)+api.bundleOffset,sizeof(bundle));
  if(!bundle)return {};
  auto pools=Ref::Make(Call(prefabPools,container),false);
  Require(pools.Get(),"game AssetProxy cache is absent");
  PrefabCacheIdentity key{originalPrefabKey(path,type,nullptr),0,path};
  // Prepare a real game request for a path selected by the F10/F11 reload plan.
  // When transitioning back to vanilla (F11 Hide or mod removal), there is no mod
  // PublishedRootAlias; still isolate if a stale modded proxy remains at key.logical!
  uint64_t bundleAlias=0;
  auto shared=ExistingShared(manifest.Get());
  bool hasAlias=(shared&&PublishedRootAlias(*shared,bundle,bundleAlias));
  if(!hasAlias){
    if(PrepareDependencyGroup(state,bundle,nullptr)){
      shared=ExistingShared(manifest.Get());
      hasAlias=(shared&&PublishedRootAlias(*shared,bundle,bundleAlias));
      Require(hasAlias,"refreshed Prefab has no prepared Bundle alias");
    }else{
      void* existingLogical=nullptr;
      uint64_t logKey=key.logical;
      void* logArgs[]={&logKey,&existingLogical};
      const bool logicalOccupied=RuntimeShapes::Scalar<unsigned char>(prefabPoolLookup,pools.Get(),logArgs)!=0&&existingLogical!=nullptr;
      if(!logicalOccupied)return {};
    }
  }
  // The game reduces path hashes to 32 bits before composing its cache key.
  // Derive a private 64-bit key from the complete path and generation instead.
  for(uint64_t probe=0;probe!=8;++probe){
    const uint64_t seed[]={path,bundle,epoch,probe};
    const auto digest=Sha(reinterpret_cast<const unsigned char*>(seed),sizeof(seed));
    memcpy(&key.isolated,digest.data(),sizeof(key.isolated));
    if(!key.isolated||key.isolated==key.logical)continue;
    void* cached=nullptr;
    void* args[]={&key.isolated,&cached};
    if(!RuntimeShapes::Scalar<unsigned char>(prefabPoolLookup,pools.Get(),args)||KeyForPrefabProxy(cached)==key)return key;
  }
  throw std::runtime_error("no unoccupied game AssetProxy cache key for refreshed Prefab");
}
void GetPrefabCacheProxy(void* container,void* pack,void* type,void** proxy,void* info,PrefabCacheIdentity key) {
  if(!key.isolated&&(!prefabCacheHasProxies.load(std::memory_order_acquire)||type!=FullResourceReload::prefabType.Get())){
    originalPrefabLookup(container,pack,type,proxy,info);
    return;
  }
  PrefabCacheLookupScope scope;
  scope.key=key;
  originalPrefabLookup(container,pack,type,proxy,info);
  if(!proxy||!*proxy)return;
  const auto prior=KeyForPrefabProxy(*proxy);
  if(scope.used&&!(prior==scope.key)){
    SetPrefabProxyKey(*proxy,scope.key);
    Log("[DEMAND-F10-PREFAB-CACHE-KEY] pathHash=%016llX proxy=%p nativeKey=%016llX newKey=%016llX",
      (unsigned long long)scope.key.path,*proxy,
      (unsigned long long)scope.key.logical,(unsigned long long)scope.key.isolated);
  }else if(!scope.used&&scope.key.isolated){
    if(++prefabCacheDiagnostics<=32)LogGap("prefab-cache-key","game lookup did not use the bound key overload");
  }else if(!scope.used&&prior.isolated)SetPrefabProxyKey(*proxy,{});
}
void LookupPrefabCacheProxy(void* container,void* pack,void* type,void** proxy,void* info) {
  if(container&&!prefabContainerCaptured.load(std::memory_order_acquire)){
    std::lock_guard<std::mutex> lock(prefabCacheMutex);
    if(!prefabContainerRef.Get())prefabContainerRef=Ref::Make(container,true);
    prefabContainerCaptured.store(prefabContainerRef.Get()!=nullptr,std::memory_order_release);
  }
  if(!prefabCacheReady.load(std::memory_order_acquire)||
     (!prefabCacheHasRoutes.load(std::memory_order_acquire)&&!prefabCacheHasProxies.load(std::memory_order_acquire))){
    originalPrefabLookup(container,pack,type,proxy,info);
    return;
  }
  PrefabCacheIdentity key;
  if(prefabCacheHasRoutes.load(std::memory_order_acquire)&&type==FullResourceReload::prefabType.Get())
    try{key=SelectPrefabCacheKey(container,pack,type);}
    catch(const std::exception& error){++gaps;LogGap("prefab-cache-key",error.what());}
  GetPrefabCacheProxy(container,pack,type,proxy,info,key);
}
void InstallPrefabCache(void** assemblies,size_t count) {
  try{
    auto container=FindClass("","BundleProxyContainer",assemblies,count);
    auto proxy=FindClass("","AssetProxy",assemblies,count);
    const auto pack=StartupDependencies::TypeName(il2cpp_class_get_type(api.packClass));
    const auto packByRef=pack+"&";
    const auto proxyName=StartupDependencies::TypeName(il2cpp_class_get_type(proxy));
    const auto outProxy=proxyName+"&";
    prefabPackManifest=Exact(api.packClass,"get_manifest",{},"Beyond.ManifestBinary.RuntimeManifestBinary",false);
    Require(prefabPackManifest,"game AssetInfoPack manifest getter absent");
    auto lookup=Exact(container,"GetOrCreateAssetProxy",{packByRef.c_str(),"System.Type",outProxy.c_str()},"System.Void",false);
    // A large by-value pack is also passed indirectly on Windows x64.
    if(!lookup&&api.packSize>sizeof(uint64_t))
      lookup=Exact(container,"GetOrCreateAssetProxy",{pack.c_str(),"System.Type",outProxy.c_str()},"System.Void",false);
    Require(lookup&&il2cpp_class_from_type(il2cpp_method_get_param(lookup,0))==api.packClass,
      "game GetOrCreateAssetProxy pack or out-parameter signature differs");
    auto free=Exact(container,"Free",{proxyName.c_str()},"System.Void",false);
    Require(free,"game AssetProxy retirement signature differs");
    auto poolField=StartupDependencies::Field(container,"<assetPools>k__BackingField");
    auto poolType=il2cpp_field_get_type(poolField);
    auto poolClass=il2cpp_class_from_type(poolType);
    const auto poolName=StartupDependencies::TypeName(poolType);
    prefabPools=Exact(container,"get_assetPools",{},poolName.c_str(),false);
    Require(prefabPools,"game AssetProxy cache getter absent");
    for(const char* integer:{"System.Int64","System.UInt64"}){
      auto getKey=Exact(proxy,"GetHashKey",{integer,"System.Type"},integer,true);
      auto instanceKey=Exact(proxy,"GetHashKey",{},integer,false);
      auto poolLookup=Exact(poolClass,"TryGetValue",{integer,outProxy.c_str()},"System.Boolean",false);
      if(!getKey||!instanceKey||!poolLookup)continue;
      prefabPoolLookup=poolLookup;
      // Arm lookup last. Partial hook installation leaves the native key
      // unchanged, as no refreshed paths have been published.
      Require(Entry::InstallAddress(Entry::Address(getKey),"AssetProxy.GetHashKey(static)",
        (void*)PrefabCacheKey,(void**)&originalPrefabKey),"game static AssetProxy key hook absent");
      Require(Entry::InstallAddress(Entry::Address(instanceKey),"AssetProxy.GetHashKey(instance)",
        (void*)PrefabCacheInstanceKey,(void**)&originalPrefabInstanceKey),"game instance AssetProxy key hook absent");
      Require(Entry::InstallAddress(Entry::Address(free),"BundleProxyContainer.Free(AssetProxy)",
        (void*)FreePrefabCacheProxy,(void**)&originalPrefabFree),"game AssetProxy retirement hook absent");
      Require(Entry::InstallAddress(Entry::Address(lookup),"BundleProxyContainer.GetOrCreateAssetProxy",
        (void*)LookupPrefabCacheProxy,(void**)&originalPrefabLookup),"game AssetProxy lookup hook absent");
      prefabCacheReady=true;
      Log("[DEMAND-F10-PREFAB-CACHE-API] packByRef=%d nativePathPreserved=1 nativeFreeKeyPreserved=1",
        int(il2cpp_type_is_byref(il2cpp_method_get_param(lookup,0))));
      return;
    }
    throw std::runtime_error("game AssetProxy cache key type differs");
  }catch(const std::exception& error){LogGap("prefab-cache-bind",error.what());}
}
} } // namespace Entry::DemandLoadingProbe
