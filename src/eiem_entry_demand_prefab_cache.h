#pragma once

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
std::atomic<bool> prefabCacheReady{false},prefabCacheHasRoutes{false},prefabCacheHasProxies{false};
std::atomic<unsigned> prefabCacheDiagnostics{0};
std::mutex prefabCacheMutex;
std::map<uint64_t,uint64_t> refreshedPrefabPaths;

struct PrefabCacheIdentity {
  uint64_t logical=0,isolated=0,path=0;
  bool operator==(const PrefabCacheIdentity& other) const {
    return logical==other.logical&&isolated==other.isolated&&path==other.path;
  }
};
struct PrefabCacheEntry {Ref proxy;PrefabCacheIdentity key;};
std::map<void*,PrefabCacheEntry> versionedPrefabProxies;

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
PrefabCacheIdentity KeyForPrefabProxy(void* proxy) {
  if(!prefabCacheHasProxies)return {};
  std::lock_guard<std::mutex> lock(prefabCacheMutex);
  auto found=versionedPrefabProxies.find(proxy);
  if(found!=versionedPrefabProxies.end()&&found->second.proxy.Get()==proxy)return found->second.key;
  return {};
}
void SetPrefabProxyKey(void* proxy,PrefabCacheIdentity key) {
  if(!proxy||(!key.isolated&&!prefabCacheHasProxies))return;
  std::lock_guard<std::mutex> lock(prefabCacheMutex);
  if(key.isolated)versionedPrefabProxies.insert_or_assign(proxy,PrefabCacheEntry{Ref::Make(proxy,true),key});
  else versionedPrefabProxies.erase(proxy);
  prefabCacheHasProxies=!versionedPrefabProxies.empty();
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
  // Native Free recomputes its key from the path and type. FreeByKey callers
  // instead obtain the key through the instance getter above.
  PrefabCacheLookupScope scope;
  scope.key=KeyForPrefabProxy(proxy);
  originalPrefabFree(container,proxy,info);
  if(scope.key.isolated)SetPrefabProxyKey(proxy,{});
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
  // Prepare only a real game request for a path selected by the F10 reload
  // plan. A plain native Prefab without a changed dependency needs no alias.
  uint64_t bundleAlias=0;
  auto shared=ExistingShared(manifest.Get());
  if(!shared||!PublishedRootAlias(*shared,bundle,bundleAlias)){
    if(!PrepareDependencyGroup(state,bundle,nullptr))return {};
    shared=ExistingShared(manifest.Get());
    Require(shared&&PublishedRootAlias(*shared,bundle,bundleAlias),"refreshed Prefab has no prepared Bundle alias");
  }
  auto pools=Ref::Make(Call(prefabPools,container),false);
  Require(pools.Get(),"game AssetProxy cache is absent");
  PrefabCacheIdentity key{originalPrefabKey(path,type,nullptr),0,path};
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
  PrefabCacheIdentity key;
  if(prefabCacheReady)try{key=SelectPrefabCacheKey(container,pack,type);}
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
