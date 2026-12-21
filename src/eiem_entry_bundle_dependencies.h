#pragma once
namespace Entry {

// The game loads and retains the bundles. This hook adds only the new CAB
// edges already proven by the author compiler; it never opens a resource.
namespace StartupDependencies {
using RuntimeShapes::Ref;using RuntimeShapes::Call;
using EiemBundleDependencies::Names;using EiemBundleDependencies::Keys;
using Query=bool(*)(void*,uint64_t,void*,void*);
using InitFn=void(*)(void*,uint64_t,void*,void*);
using ClearFn=void(*)(void*,void*);
Query originalAll=nullptr,originalDirect=nullptr;InitFn originalInit=nullptr;ClearFn originalClear=nullptr;
struct Api {
 void *bundleName=nullptr,*listClass=nullptr,*listCtor=nullptr,*listHeapCtor=nullptr,*listHeapCapacityCtor=nullptr,*listAdd=nullptr,*allInfo=nullptr,*directInfo=nullptr;
 void *managerManifest=nullptr,*proxyManagerField=nullptr,*listItems=nullptr,*listSize=nullptr;
 void *scalarClass=nullptr,*poolField=nullptr,*poolClass=nullptr,*poolAllocate=nullptr,*listDispose=nullptr;
 void *proxyAssetBundle=nullptr,*proxyIsLoading=nullptr,*proxyIsUnloading=nullptr,*proxyIsUnloaded=nullptr,*proxyIsUnloadLocked=nullptr;
 void *proxyLoadingOperationField=nullptr,*proxyHashField=nullptr;
 void *proxyGetRefCount=nullptr,*proxyUnloadSync=nullptr,*proxyUnloadAllLoadedObjects=nullptr;
 void *manifestData=nullptr,*bundles=nullptr,*mappedBase=nullptr,*mappedLength=nullptr,*mappedData=nullptr,*bundleClass=nullptr;
 size_t arraySize=0,arrayCount=0,arrayHead=0,bundleSize=0,bundleNameOffset=0,bundleKeyOffset=0;
 bool capacityCtor=false,boxedAdd=false;
} api;
struct Snapshot {Ref proxy,manifest;uint64_t hash=0;std::shared_ptr<const Names> graph;};
struct BundleProxyLease {Ref proxy,manifest;uint64_t hash=0;};
struct Index {Ref manifest,data;uintptr_t address=0;int64_t length=0;bool ready=false;std::weak_ptr<const Names> graph;Keys keys;std::set<std::pair<uint64_t,bool>> logged;};
std::mutex mutex;std::map<void*,Snapshot> snapshots;std::map<std::pair<void*,const Names*>,std::shared_ptr<Index>> indexes;
std::map<std::pair<void*,uint64_t>,void*> snapshotKeys;
struct ManagerBinding {Ref manifest,manager;};
std::map<void*,ManagerBinding> manifestManagers;
Ref latestManager;
std::atomic<void*> lastSeenManager{nullptr};
std::atomic<void*> lastSeenManifest{nullptr};
struct PoolBinding {Ref manifest,pool;};
std::mutex poolMutex;std::map<void*,PoolBinding> manifestPools;
std::atomic<void*> capturedPoolManifest{nullptr};
std::atomic<unsigned> poolCaptureGaps{0};
std::atomic<bool> enabled{false};
std::atomic<bool> hasNonEmptyGraph{false};
std::string TypeName(const void* type){auto value=il2cpp_type_get_name((void*)type);Require(value,"dependency API type name absent");std::string name=value;il2cpp_free((void*)value);return name;}
void* Field(void* klass,const char* name){
 for(;klass;klass=il2cpp_class_get_parent(klass)){void* iterator=nullptr;while(auto field=il2cpp_class_get_fields(klass,&iterator)){auto label=il2cpp_field_get_name(field);if(label&&!strcmp(label,name))return field;}}
 throw std::runtime_error(std::string("dependency lifecycle field absent: ")+name);
}
void* Inherited(void* klass,const char* name,std::initializer_list<const char*> args,const char* result){
 for(;klass;klass=il2cpp_class_get_parent(klass))if(auto method=Exact(klass,name,args,result,false))return method;return nullptr;
}
size_t ValueSize(void* klass){uint32_t alignment=0;auto size=il2cpp_class_value_size(klass,&alignment);Require(size>0,"manifest value structure absent");return size_t(size);}
size_t ValueOffset(void* klass,const char* name,size_t width){
 auto field=Field(klass,name);auto offset=il2cpp_field_get_offset(field),size=ValueSize(klass);
 Require(offset>=2*sizeof(void*)&&offset-2*sizeof(void*)<=size&&width<=size-(offset-2*sizeof(void*)),"manifest value field range differs");return offset-2*sizeof(void*);
}
void BindManifestFields(void* manifest){
 api.manifestData=Field(manifest,"m_manifestData");auto data=il2cpp_class_from_type(il2cpp_field_get_type(api.manifestData));
 api.bundles=Field(data,"bundles");api.mappedBase=Field(data,"m_address");api.mappedLength=Field(data,"m_length");api.mappedData=Field(data,"m_dataAddress");
 Require(TypeName(il2cpp_field_get_type(api.mappedLength))=="System.Int64","manifest mapped length type differs");
 auto array=il2cpp_class_from_type(il2cpp_field_get_type(api.bundles));api.arraySize=ValueSize(array);
 auto countType=TypeName(il2cpp_field_get_type(Field(array,"length")));Require(countType=="System.Int32"||countType=="System.UInt32","manifest array count type differs");
 api.arrayCount=ValueOffset(array,"length",sizeof(int32_t));api.arrayHead=ValueOffset(array,"m_head",sizeof(void*));
 // Resolve the value type from the game's own out parameter. Offsets and
 // stride come from IL2CPP metadata, never from the diagnostic file layout.
 void* bundle=nullptr,*iterator=nullptr;
 while(auto method=il2cpp_class_get_methods(data,&iterator)){
  if(strcmp(il2cpp_method_get_name(method),"TryGetBundleByIndex")||il2cpp_method_get_param_count(method)!=2)continue;
  Require(TypeName(il2cpp_method_get_param(method,0))=="System.Int32"&&!bundle,"manifest Bundle lookup shape differs");bundle=il2cpp_class_from_type(il2cpp_method_get_param(method,1));
 }
 Require(bundle,"manifest Bundle value type absent");api.bundleClass=bundle;api.bundleSize=ValueSize(bundle);
 auto keyType=TypeName(il2cpp_field_get_type(Field(bundle,"hashName")));Require(keyType=="System.Int64"||keyType=="System.UInt64","manifest Bundle key type differs");
 api.bundleKeyOffset=ValueOffset(bundle,"hashName",sizeof(uint64_t));
 auto name=il2cpp_class_from_type(il2cpp_field_get_type(Field(bundle,"name")));Require(ValueSize(name)==sizeof(int32_t),"manifest name reference shape differs");
 api.bundleNameOffset=ValueOffset(bundle,"name",sizeof(int32_t))+ValueOffset(name,"offset",sizeof(int32_t));
}
struct ManifestState {void* data=nullptr;uintptr_t address=0;int64_t length=0;};
ManifestState State(void* manifest){
 ManifestState state;il2cpp_field_get_value(manifest,api.manifestData,&state.data);
 if(state.data){il2cpp_field_get_value(state.data,api.mappedBase,&state.address);il2cpp_field_get_value(state.data,api.mappedLength,&state.length);}return state;
}
std::map<std::string,uint64_t> ManifestKeys(void* manifest,const ManifestState& state,const Names& graph,bool requireAll=true){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::DependencyIndex);
 auto start=std::chrono::steady_clock::now();
 Require(state.data&&state.address&&state.length>0&&uint64_t(state.length)<=UINTPTR_MAX-state.address,"manifest mapped range absent");
 auto range=[&](uintptr_t p,size_t size){return p>=state.address&&p-state.address<=uint64_t(state.length)&&size<=uint64_t(state.length)-(p-state.address);};
 Bytes array(api.arraySize);il2cpp_field_get_value(state.data,api.bundles,array.data());int32_t count=0;uintptr_t head=0,data=0;
 memcpy(&count,array.data()+api.arrayCount,sizeof(count));memcpy(&head,array.data()+api.arrayHead,sizeof(head));il2cpp_field_get_value(state.data,api.mappedData,&data);
 Require(count>=0&&size_t(count)<=SIZE_MAX/api.bundleSize&&range(head,size_t(count)*api.bundleSize)&&range(data,sizeof(int32_t)),"manifest Bundle array range differs");
 std::map<std::wstring,std::string> wanted;
 auto want=[&](const std::string& name){auto length=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.c_str(),int(name.size()),nullptr,0);Require(length>0,"compiled Bundle label encoding differs");std::wstring wide(length,L'\0');Require(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.c_str(),int(name.size()),wide.data(),length)==length,"compiled Bundle label decode failed");wanted.emplace(std::move(wide),name);};
 for(const auto& row:graph){want(row.first);for(const auto& name:row.second)want(name);}
 std::map<std::string,uint64_t> result;Bytes records(size_t(count)*api.bundleSize);Require(CopyRaw((void*)head,records.data(),records.size()),"manifest Bundle records unreadable");
 std::wstring label;
 for(int32_t i=0;i<count;++i){
  const auto* row=records.data()+size_t(i)*api.bundleSize;int32_t offset=0,length=0;memcpy(&offset,row+api.bundleNameOffset,sizeof(offset));
  Require(offset>=0&&uintptr_t(offset)<=UINTPTR_MAX-data,"manifest Bundle name offset differs");auto at=data+uintptr_t(offset);
  Require(range(at,sizeof(length))&&CopyRaw((void*)at,&length,sizeof(length))&&length>=0&&length%sizeof(wchar_t)==0,"manifest Bundle name length differs");at+=sizeof(length);
  Require(range(at,size_t(length)),"manifest Bundle name escapes mapped data");label.resize(size_t(length)/sizeof(wchar_t));Require(CopyRaw((void*)at,label.data(),size_t(length)),"manifest Bundle name unreadable");
  auto found=wanted.find(label);if(found==wanted.end())continue;uint64_t key=0;memcpy(&key,row+api.bundleKeyOffset,sizeof(key));
  auto inserted=result.emplace(found->second,key);Require(inserted.second||inserted.first->second==key,"ambiguous manifest Bundle name");
 }
 Require(!requireAll||result.size()==wanted.size(),"compiled Bundle absent from game manifest (matched="+std::to_string(result.size())+" required="+std::to_string(wanted.size())+")");
 for(const auto& row:result){auto value=row.second;void* args[]={&value};Require(String(Call(api.bundleName,manifest,args))==row.first,"manifest Bundle key/name round trip differs: "+row.first);}
 Log("[STARTUP-DEPENDENCY-KEYS] manifestBundles=%d selectedNames=%zu nativeStoredKeys=1 indexMs=%.3f",count,result.size(),std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
 return result;
}
std::vector<uint64_t> ReadList(void* list){
 void* array=nullptr;int size=0;size_t capacity=0;
  il2cpp_field_get_value(list,api.listItems,&array);il2cpp_field_get_value(list,api.listSize,&size);
  Require(size>=0&&ArrayLength(array,&capacity)&&size_t(size)<=capacity,"game dependency list range differs");SkinningObservation::ArrayElementSize(array,sizeof(uint64_t));
 std::vector<uint64_t> result(size);Require(!size||CopyRaw((char*)array+32,result.data(),size_t(size)*sizeof(uint64_t)),"game dependency list data unreadable");return result;
}
void BindListMethods(void* klass,const std::string& scalar){
 api.capacityCtor=api.boxedAdd=false;
 api.listCtor=nullptr;
 api.listHeapCtor=Exact(klass,".ctor",{},"System.Void",false);
 api.listHeapCapacityCtor=Exact(klass,".ctor",{"System.Int32"},"System.Void",false);
 if(!api.poolAllocate){api.listCtor=Exact(klass,".ctor",{},"System.Void",false);
  if(!api.listCtor){api.listCtor=Exact(klass,".ctor",{"System.Int32"},"System.Void",false);api.capacityCtor=true;}}
 api.listAdd=Inherited(klass,"Add",{scalar.c_str()},"System.Void");
 // The native manifest inlines List<T>.Add. An AOT build may retain only
 // the IList bridge; use its own implementation, including resize/version
 // handling, rather than writing List fields or assuming an uncompiled API.
 if(!api.listAdd){api.listAdd=Inherited(klass,"System.Collections.IList.Add",{"System.Object"},"System.Int32");api.boxedAdd=true;}
 if((!api.poolAllocate&&!api.listCtor)||!api.listAdd){
  void* iterator=nullptr;while(auto method=il2cpp_class_get_methods(klass,&iterator)){
   auto name=il2cpp_method_get_name(method);if(!name||(strcmp(name,".ctor")&&strcmp(name,"Add")&&strcmp(name,"System.Collections.IList.Add")))continue;
   std::string arguments;for(uint32_t i=0;i<il2cpp_method_get_param_count(method);++i){if(i)arguments+=",";arguments+=TypeName(il2cpp_method_get_param(method,i));}
   Log("[STARTUP-DEPENDENCY-LIST-API] method=%s(%s)->%s compiled=%d",name,arguments.c_str(),TypeName(il2cpp_method_get_return_type(method)).c_str(),int(((MInfo*)method)->mp!=nullptr));
  }
 }
 Require(api.poolAllocate||api.listCtor,"game dependency list constructor absent (default/capacity/pool)");
 Require(api.listAdd,"game dependency list append absent (typed/IList)");
}
struct Scratch {
 Ref list;bool pooled=false;
 Scratch(Ref value,bool recycle):list(std::move(value)),pooled(recycle){}
 Scratch(const Scratch&)=delete;Scratch(Scratch&& other)noexcept:list(std::move(other.list)),pooled(other.pooled){other.pooled=false;}
 void* Get()const{return list.Get();}
 ~Scratch(){if(pooled&&list.Get())try{Call(api.listDispose,list.Get());}catch(const std::exception& e){Log("[STARTUP-DEPENDENCY-GAP] lifecycle=scratch-dispose reason=%s",e.what());}}
};
Scratch NewList(void* prototype=nullptr){
 if(api.poolAllocate){void* pool=nullptr;Require(prototype,"pooled dependency list prototype absent");il2cpp_field_get_value(prototype,api.poolField,&pool);
  Require(pool&&il2cpp_object_get_class(pool)==api.poolClass,"dependency list pool type differs");auto value=Ref::Make(Call(api.poolAllocate,pool),false);
  Require(value.Get()&&value.Get()!=prototype&&il2cpp_object_get_class(value.Get())==api.listClass,"native dependency pool returned a different list type");return Scratch(std::move(value),true);
 }
 auto list=Ref::Make(il2cpp_object_new(api.listClass),false);Require(list.Get(),"dependency scratch list allocation failed");
 int capacity=0;void* args[]={&capacity};Call(api.listCtor,list.Get(),api.capacityCtor?args:nullptr);return Scratch(std::move(list),false);
}
void RememberListPool(void* manifest,void* prototype) noexcept {
 if(!api.poolAllocate||!manifest||!prototype)return;
 if(capturedPoolManifest.load(std::memory_order_acquire)==manifest)return;
 try{
  {std::lock_guard<std::mutex> lock(poolMutex);auto found=manifestPools.find(manifest);
   if(found!=manifestPools.end()&&found->second.manifest.Get()==manifest&&found->second.pool.Get()){
    capturedPoolManifest.store(manifest,std::memory_order_release);return;
   }
   if(found!=manifestPools.end())manifestPools.erase(found);}
  void* pool=nullptr;il2cpp_field_get_value(prototype,api.poolField,&pool);
  Require(pool&&il2cpp_object_get_class(pool)==api.poolClass,"game dependency list pool type differs");
  PoolBinding binding{Ref::Make(manifest,true),Ref::Make(pool,false)};
  {std::lock_guard<std::mutex> lock(poolMutex);auto found=manifestPools.find(manifest);
   if(found!=manifestPools.end()&&found->second.manifest.Get()==manifest&&found->second.pool.Get()){
    capturedPoolManifest.store(manifest,std::memory_order_release);return;
   }
   for(auto it=manifestPools.begin();it!=manifestPools.end();)if(!it->second.manifest.Get())it=manifestPools.erase(it);else ++it;
   manifestPools.insert_or_assign(manifest,std::move(binding));
   capturedPoolManifest.store(manifest,std::memory_order_release);}
  Log("[STARTUP-DEPENDENCY-POOL-CAPTURED] manifest=%p pool=%p source=game-query-list",manifest,pool);
 }catch(const std::exception& e){auto count=++poolCaptureGaps;if(count<=8)Log("[STARTUP-DEPENDENCY-GAP] lifecycle=capture-pool reason=%s",e.what());}
  catch(...){auto count=++poolCaptureGaps;if(count<=8)Log("[STARTUP-DEPENDENCY-GAP] lifecycle=capture-pool reason=unknown");}
}
Scratch NewListForManifest(void* manifest){
 if(!api.poolAllocate)return NewList();
 Ref pool;
 {std::lock_guard<std::mutex> lock(poolMutex);auto found=manifestPools.find(manifest);
  if(found!=manifestPools.end()&&found->second.manifest.Get()==manifest)pool=found->second.pool;
  else if(found!=manifestPools.end())manifestPools.erase(found);}
 Require(pool.Get(),"game dependency list pool has not been observed for this manifest");
 auto value=Ref::Make(Call(api.poolAllocate,pool.Get()),false);
 Require(value.Get()&&il2cpp_object_get_class(value.Get())==api.listClass,"native dependency pool returned a different list type");
 return Scratch(std::move(value),true);
}
bool CanNewHeapList() noexcept {
 return api.listHeapCtor||api.listHeapCapacityCtor;
}
Scratch NewHeapList(){
 Require(api.listHeapCtor||api.listHeapCapacityCtor,"dependency query scratch-list constructor absent");
 auto list=Ref::Make(il2cpp_object_new(api.listClass),false);Require(list.Get(),"dependency query scratch-list allocation failed");
 if(api.listHeapCtor)Call(api.listHeapCtor,list.Get());
 else{int capacity=0;void* args[]={&capacity};Call(api.listHeapCapacityCtor,list.Get(),args);}
 return Scratch(std::move(list),false);
}
void Append(void* list,uint64_t value){
 if(api.boxedAdd){auto boxed=Ref::Make(il2cpp_value_box(api.scalarClass,&value),false);Require(boxed.Get(),"dependency key boxing failed");void* args[]={boxed.Get()};Call(api.listAdd,list,args);}
 else{void* args[]={&value};Call(api.listAdd,list,args);}
}
void VerifyListApi(void* prototype=nullptr){
 auto list=NewList(prototype);Require(ReadList(list.Get()).empty(),"new dependency list is not empty");
 const std::vector<uint64_t> values{0,0x1122334455667788ULL,0xFEDCBA9876543210ULL};
 for(auto value:values)Append(list.Get(),value);
 Require(ReadList(list.Get())==values,"game dependency list key round trip differs");
}
std::atomic<bool> listVerified{false};
std::shared_ptr<const Names> CurrentGraph(){return {};}
void ForgetSnapshotKey(void* proxy,const Snapshot& snapshot){
 auto key=snapshotKeys.find({snapshot.manifest.Get(),snapshot.hash});
 if(key!=snapshotKeys.end()&&key->second==proxy)snapshotKeys.erase(key);
}
void PruneProxySnapshots(){
 std::lock_guard<std::mutex> lock(mutex);
 for(auto it=snapshots.begin();it!=snapshots.end();)
  if(it->second.proxy.Get()!=it->first||!it->second.manifest.Get())it=snapshots.erase(it);else ++it;
 for(auto it=snapshotKeys.begin();it!=snapshotKeys.end();){
  auto snapshot=snapshots.find(it->second);
  if(snapshot==snapshots.end()||snapshot->second.hash!=it->first.second||
     snapshot->second.manifest.Get()!=it->first.first)it=snapshotKeys.erase(it);else ++it;
 }
}
void RecordInit(void* proxy,uint64_t hash,void* manager){
 auto manifest=Call(api.managerManifest,manager);Require(manifest,"game dependency manifest absent");
 auto graph=CurrentGraph();
 if(graph&&!graph->empty())hasNonEmptyGraph.store(true,std::memory_order_release);
 Snapshot snapshot{Ref::Make(proxy,true),Ref::Make(manifest,true),hash,std::move(graph)};
 std::lock_guard<std::mutex> lock(mutex);auto old=snapshots.find(proxy);if(old!=snapshots.end())ForgetSnapshotKey(proxy,old->second);snapshotKeys[{manifest,hash}]=proxy;snapshots[proxy]=std::move(snapshot);
}
void RecordManifestManagerPair(void* manager,void* manifest) {
 if(!manager||!manifest)return;
 if(lastSeenManager.load(std::memory_order_acquire)==manager&&
    lastSeenManifest.load(std::memory_order_acquire)==manifest)return;
 {
  std::lock_guard<std::mutex> lock(mutex);
  for(auto it=manifestManagers.begin();it!=manifestManagers.end();){
   void* mObj=it->second.manifest.Get();
   void* mgrObj=it->second.manager.Get();
   if(!mObj||!mgrObj||(mgrObj==manager&&it->first!=manifest))it=manifestManagers.erase(it);
   else ++it;
  }
  manifestManagers[manifest]={Ref::Make(manifest,true),Ref::Make(manager,true)};
  latestManager=Ref::Make(manager,true);
 }
 lastSeenManager.store(manager,std::memory_order_release);
 lastSeenManifest.store(manifest,std::memory_order_release);
}
void RecordManifestManager(void* manager) {
 if(!manager||lastSeenManager.load(std::memory_order_acquire)==manager)return;
 auto manifest=Call(api.managerManifest,manager);if(!manifest)return;
 RecordManifestManagerPair(manager,manifest);
}
Ref ManagerForManifest(void* targetManifest) noexcept {
 if(!targetManifest)return {};
 std::vector<Ref> candidates;
 {
  std::lock_guard<std::mutex> lock(mutex);
  if(auto it=manifestManagers.find(targetManifest);it!=manifestManagers.end()&&it->second.manifest.Get()==targetManifest){
   if(void* mgr=it->second.manager.Get())return Ref::Make(mgr,false);
  }
  for(const auto& row:snapshots){
   if(row.second.manifest.Get()!=targetManifest||!row.second.proxy.Get())continue;
   void* value=nullptr;
   il2cpp_field_get_value(row.second.proxy.Get(),api.proxyManagerField,&value);
   if(value)return Ref::Make(value,false);
  }
  std::set<void*> seen;
  if(void* mgr=latestManager.Get();mgr&&seen.insert(mgr).second)candidates.push_back(Ref::Make(mgr,false));
  for(const auto& row:manifestManagers){
   if(void* mgr=row.second.manager.Get();mgr&&seen.insert(mgr).second)candidates.push_back(Ref::Make(mgr,false));
  }
 }
 // Singleton BundleManager can transition from startup manifest to post-login manifest
 // on the same manager pointer. Resolve live manifest outside lock once on cache miss.
 if(api.managerManifest){
  for(const auto& cand:candidates){
   void* mgr=cand.Get();
   if(!mgr)continue;
   try{
    if(Call(api.managerManifest,mgr)==targetManifest){
     RecordManifestManagerPair(mgr,targetManifest);
     return Ref::Make(mgr,false);
    }
   }catch(...){}
  }
 }
 return {};
}
bool ProxyMatchesHash(void* proxy,uint64_t hash) noexcept {
 if(!proxy)return false;
 if(api.proxyHashField){
  uint64_t actual=0;
  il2cpp_field_get_value(proxy,api.proxyHashField,&actual);
  if(actual!=hash)return false;
  try{return !api.proxyIsUnloaded||!RuntimeShapes::Scalar<uint8_t>(api.proxyIsUnloaded,proxy);}catch(...){return false;}
 }
 std::lock_guard<std::mutex> lock(mutex);
 auto it=snapshots.find(proxy);
 return it!=snapshots.end()&&it->second.proxy.Get()==proxy&&it->second.hash==hash;
}
std::vector<BundleProxyLease> ProxiesForBundle(uint64_t hash){
 std::vector<BundleProxyLease> result;std::lock_guard<std::mutex> lock(mutex);
 for(const auto& row:snapshots)if(row.second.hash==hash){auto proxy=row.second.proxy.Get(),manifest=row.second.manifest.Get();
  if(proxy&&manifest)result.push_back({Ref::Make(proxy,false),Ref::Make(manifest,false),hash});}
 return result;
}
struct BundleRetainedError:std::runtime_error {using std::runtime_error::runtime_error;};
bool IsProxyIdle(void* proxy) noexcept {
 try{
  if(!proxy||RuntimeShapes::Scalar<uint8_t>(api.proxyIsUnloaded,proxy))return false;
  if(api.proxyLoadingOperationField){
   int32_t opId=0;
   il2cpp_field_get_value(proxy,api.proxyLoadingOperationField,&opId);
   if(opId!=0)return false;
  }
  if(RuntimeShapes::Scalar<uint8_t>(api.proxyIsLoading,proxy)||
     RuntimeShapes::Scalar<uint8_t>(api.proxyIsUnloading,proxy)||
     RuntimeShapes::Scalar<uint8_t>(api.proxyIsUnloadLocked,proxy)||
     RuntimeShapes::Scalar<int>(api.proxyGetRefCount,proxy)!=0)return false;
  return true;
 }catch(...){return false;}
}
#if defined(EIEM_SPLIT_TU_BUILD)
bool RetireIdleProxy(void* proxy,bool unloadAllLoadedObjects) {
#else
bool RetireIdleProxy(void* proxy,bool unloadAllLoadedObjects=false) {
#endif
 if(!IsProxyIdle(proxy))return false;
 unsigned char previous=0,desired=unloadAllLoadedObjects?1:0;
 il2cpp_field_get_value(proxy,api.proxyUnloadAllLoadedObjects,&previous);
 il2cpp_field_set_value(proxy,api.proxyUnloadAllLoadedObjects,&desired);
 try{Call(api.proxyUnloadSync,proxy);}catch(...){
   il2cpp_field_set_value(proxy,api.proxyUnloadAllLoadedObjects,&previous);throw;}
 il2cpp_field_set_value(proxy,api.proxyUnloadAllLoadedObjects,&previous);
 return RuntimeShapes::Scalar<uint8_t>(api.proxyIsUnloaded,proxy)!=0;
}
void Init(void* self,uint64_t hash,void* manager,void* info){
#if defined(EIEM_DEMAND_LOADING_PROBE)
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 const bool sharedMode=DemandLoadingProbe::sharedInputsEnabled.load(std::memory_order_acquire);
#else
 const bool sharedMode=false;
#endif
 if(enabled&&!sharedMode)try{auto manifest=Call(api.managerManifest,manager);if(manifest)DemandLoadingProbe::BundleRequest(manifest,hash,"proxy-init-enter");}catch(const std::exception& e){Log("[DEMAND-PROBE-GAP] phase=proxy-init reason=%s",e.what());}
#endif
 originalInit(self,hash,manager,info);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 DemandLoadingProbe::ForgetNativeDependencySelection(self);
#endif
 if(!enabled)return;
 try{
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  if(DemandLoadingProbe::sharedInputsEnabled.load(std::memory_order_acquire)){
   // Format 3 shared-input mode: capture (manifest -> manager) once instead of
   // allocating 2 weak GCHandles & map nodes for every unmatched game BundleProxy!
   RecordManifestManager(manager);
   return;
  }
#endif
  RecordInit(self,hash,manager);
 }catch(const std::exception& e){Log("[STARTUP-DEPENDENCY-GAP] lifecycle=init reason=%s",e.what());}
}
void Clear(void* self,void* info){
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 uint64_t preHash=0;void* preManager=nullptr;
 const bool sharedMode=DemandLoadingProbe::sharedInputsEnabled.load(std::memory_order_acquire);
 if(sharedMode&&self&&api.proxyHashField&&api.proxyManagerField){
  il2cpp_field_get_value(self,api.proxyHashField,&preHash);
  il2cpp_field_get_value(self,api.proxyManagerField,&preManager);
 }
#endif
 // The game's ClearAll may release its dependencies. Keep the snapshot until
 // that release completes, then permit the pooled proxy's next Init to bind
 // the current Mod graph.
 originalClear(self,info);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 DemandLoadingProbe::ForgetNativeDependencySelection(self);
 if(sharedMode){
  if(preHash&&preManager&&DemandLoadingProbe::MayBeTrackedClearKey(preHash)){
   try{
    if(auto manifest=Call(api.managerManifest,preManager))
     DemandLoadingProbe::Retire(manifest,preHash);
   }catch(const std::exception& e){Log("[DEMAND-PROBE-GAP] phase=proxy-clear reason=%s",e.what());}
  }
  return;
 }
#endif
#if defined(EIEM_MESH_TARGET_PROBE) || defined(EIEM_DEMAND_LOADING_PROBE)
 // Publish the lifecycle observation outside the snapshot registry lock.
 Ref clearedManifest;uint64_t clearedHash=0;
 {std::lock_guard<std::mutex> lock(mutex);auto old=snapshots.find(self);if(old!=snapshots.end()){clearedManifest=old->second.manifest;clearedHash=old->second.hash;}}
#if defined(EIEM_MESH_TARGET_PROBE)
 if(clearedManifest.Get())MeshTargetProbe::BundleCleared(clearedManifest.Get(),clearedHash);
#else
 if(clearedManifest.Get())DemandLoadingProbe::Retire(clearedManifest.Get(),clearedHash);
#endif
#endif
 std::lock_guard<std::mutex> lock(mutex);auto old=snapshots.find(self);if(old!=snapshots.end()){ForgetSnapshotKey(self,old->second);snapshots.erase(old);}
}
std::shared_ptr<const Names> GraphFor(void* manifest,uint64_t hash){
 std::lock_guard<std::mutex> lock(mutex);
 auto key=snapshotKeys.find({manifest,hash});if(key!=snapshotKeys.end()){auto found=snapshots.find(key->second);if(found!=snapshots.end()&&found->second.proxy.Get()==found->first&&found->second.manifest.Get()==manifest&&found->second.hash==hash)return found->second.graph;
  snapshotKeys.erase(key);}
 return CurrentGraph();
}
std::shared_ptr<Index> GetIndex(void* manifest,const std::shared_ptr<const Names>& graph){
 if(!graph||graph->empty())return {};
 auto key=std::make_pair(manifest,graph.get());
 auto state=State(manifest);std::lock_guard<std::mutex> lock(mutex);
 auto found=indexes.find(key);if(found!=indexes.end()&&found->second->manifest.Get()==manifest&&found->second->data.Get()==state.data&&found->second->address==state.address&&found->second->length==state.length&&!found->second->graph.expired())return found->second->ready?found->second:nullptr;
 auto result=std::make_shared<Index>();result->manifest=Ref::Make(manifest,true);result->data=Ref::Make(state.data,true);result->address=state.address;result->length=state.length;result->graph=graph;
 // A failed graph must not be rebuilt/logged on every native queue poll.
 // Reconsider it when the mapped manifest or author graph actually changes.
 for(auto it=indexes.begin();it!=indexes.end();)if(!it->second->manifest.Get()||it->second->graph.expired())it=indexes.erase(it);else ++it;indexes[key]=result;
 try{
  auto hashes=ManifestKeys(manifest,state,*graph);
  for(const auto& row:*graph){auto from=hashes.at(row.first);auto& edges=result->keys[from];for(const auto& name:row.second){auto to=hashes.at(name);Require(to!=from,"compiled dependency aliases its source Bundle");edges.push_back(to);}}
  result->ready=true;Log("[STARTUP-DEPENDENCIES] compiledSources=%zu namesVerified=%zu gameOwnsLoadsAndReferences=1",result->keys.size(),hashes.size());return result;
 }catch(const std::exception& e){Log("[STARTUP-DEPENDENCY-GAP] phase=manifest-index reason=%s originalPreserved=1 retryOnManifestOrModChange=1",e.what());return {};}
}
bool Augment(void* manifest,uint64_t hash,void* list,bool direct,bool originalResult){
 if(!enabled)return originalResult;
 if(!listVerified){VerifyListApi(list);listVerified=true;Log("[STARTUP-DEPENDENCY-LIST-READY] pooled=%d inheritedAppend=1 keyRoundTrip=1",int(api.poolAllocate!=nullptr));}
 if(!hasNonEmptyGraph.load(std::memory_order_acquire)){
  auto cg=CurrentGraph();
  if(!cg||cg->empty())return originalResult;
 }
 EiemLoadPerformance::Scope performance(direct?EiemLoadPerformance::DependencyDirect:EiemLoadPerformance::DependencyAll);
 auto graph=GraphFor(manifest,hash);if(!graph||graph->empty())return originalResult;
 auto index=GetIndex(manifest,graph);if(!index||(direct&&!index->keys.count(hash)))return originalResult;auto before=ReadList(list);
 auto edges=[&](uint64_t key){auto own=GraphFor(manifest,key);auto resolved=own==graph?index:GetIndex(manifest,own);if(!resolved)return std::vector<uint64_t>{};auto found=resolved->keys.find(key);return found==resolved->keys.end()?std::vector<uint64_t>{}:found->second;};
 auto native=[&](uint64_t key){auto scratch=NewList(list);originalAll(manifest,key,scratch.Get(),api.allInfo);return ReadList(scratch.Get());};
 auto added=EiemBundleDependencies::Added(hash,before,direct,edges,native);
 performance.hit=!added.empty();
 for(auto value:added)Append(list,value);
 bool report=false;if(!added.empty()){std::lock_guard<std::mutex> lock(mutex);report=index->logged.insert({hash,direct}).second;}
 if(report)Log("[STARTUP-DEPENDENCY-APPEND] bundleHash=%016llX direct=%d added=%zu nativeCount=%zu gameQueued=1",(unsigned long long)hash,int(direct),added.size(),before.size());
 return originalResult||!added.empty();
}
#if defined(EIEM_CATALOG_SURVEY)
#include "probes/eiem_entry_catalog_survey.h"
#endif
bool All(void* self,uint64_t hash,void* list,void* info){
#if defined(EIEM_DEMAND_LOADING_PROBE)
 RememberListPool(self,list);
#endif
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 bool sharedResult=false;if(DemandLoadingProbe::SharedDependencies(self,hash,list,false,sharedResult))return sharedResult;
#endif
 auto result=originalAll(self,hash,list,info);
#if defined(EIEM_DEMAND_LOADING_PROBE)
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 result=DemandLoadingProbe::DependenciesAndAppendShared(self,hash,list,result,false,result);
#else
 DemandLoadingProbe::Dependencies(self,hash,list,result,false);
#endif
#endif
#if defined(EIEM_MESH_TARGET_PROBE)
 MeshTargetProbe::Dependencies(self,hash,list,true);
#endif
#if defined(EIEM_CATALOG_SURVEY)
 CatalogSurvey::Observe(self,list);
#endif
 if(!hasNonEmptyGraph.load(std::memory_order_acquire))return result;
 try{return Augment(self,hash,list,false,result);}catch(const std::exception& e){Log("[STARTUP-DEPENDENCY-GAP] query=all reason=%s originalPreserved=1",e.what());return result;}
}
bool Direct(void* self,uint64_t hash,void* list,void* info){
#if defined(EIEM_DEMAND_LOADING_PROBE)
 RememberListPool(self,list);
#endif
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 bool sharedResult=false;if(DemandLoadingProbe::SharedDependencies(self,hash,list,true,sharedResult))return sharedResult;
#endif
 auto result=originalDirect(self,hash,list,info);
#if defined(EIEM_DEMAND_LOADING_PROBE)
 DemandLoadingProbe::Dependencies(self,hash,list,false,true);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 result=DemandLoadingProbe::AppendSharedDependencies(self,hash,list,true,result);
#endif
#endif
#if defined(EIEM_MESH_TARGET_PROBE)
 MeshTargetProbe::Dependencies(self,hash,list,false);
#endif
#if defined(EIEM_CATALOG_SURVEY)
 CatalogSurvey::Observe(self,list);
#endif
 if(!hasNonEmptyGraph.load(std::memory_order_acquire))return result;
 try{return Augment(self,hash,list,true,result);}catch(const std::exception& e){Log("[STARTUP-DEPENDENCY-GAP] query=direct reason=%s originalPreserved=1",e.what());return result;}
}
void Install(void** assemblies,size_t count){
 try{
  auto manifest=FindClass("Beyond.ManifestBinary","RuntimeManifestBinary",assemblies,count);Require(manifest,"game dependency manifest class absent");
  std::string scalar,listName;void* queryInfo=nullptr,*iterator=nullptr;
  while(auto method=il2cpp_class_get_methods(manifest,&iterator)){
   auto name=il2cpp_method_get_name(method);uint32_t impl=0;if(!name||strcmp(name,"TryGetBundleDeps")||il2cpp_method_get_param_count(method)!=2||(il2cpp_method_get_flags(method,&impl)&0x10))continue;
   auto first=TypeName(il2cpp_method_get_param(method,0));if(first!="System.UInt64"&&first!="System.Int64")continue;
   Require(!queryInfo,"ambiguous game dependency query");queryInfo=method;scalar=first;listName=TypeName(il2cpp_method_get_param(method,1));api.listClass=il2cpp_class_from_type(il2cpp_method_get_param(method,1));
  }
  Require(queryInfo&&api.listClass,"game dependency query shape absent");
  api.allInfo=queryInfo;api.scalarClass=il2cpp_class_from_type(il2cpp_method_get_param(queryInfo,0));
  api.listItems=Field(api.listClass,"_items");api.listSize=Field(api.listClass,"_size");
  Require(TypeName(il2cpp_field_get_type(api.listItems))==scalar+"[]"&&TypeName(il2cpp_field_get_type(api.listSize))=="System.Int32","game dependency list element types differ");
  // The concrete argument may be the game's PooledList<T>. Its List<T>
  // methods are inherited, while scratch lists must come from the same pool.
  try{api.poolField=Field(api.listClass,"m_objectPool");}catch(const std::exception&){api.poolField=nullptr;}
  if(api.poolField){api.poolClass=il2cpp_class_from_type(il2cpp_field_get_type(api.poolField));
   api.poolAllocate=Exact(api.poolClass,"Allocate",{},listName.c_str(),false);api.listDispose=Inherited(api.listClass,"Dispose",{},"System.Void");
   Require(api.poolAllocate&&api.listDispose,"native dependency pool allocate/dispose API absent");
  }
  BindListMethods(api.listClass,scalar);if(!api.poolAllocate){VerifyListApi();listVerified=true;}
  Log("[STARTUP-DEPENDENCY-LIST-BOUND] pooled=%d capacityCtor=%d boxedAdd=%d",int(api.poolAllocate!=nullptr),int(api.capacityCtor),int(api.boxedAdd));
  api.bundleName=Exact(manifest,"GetBundleNameString",{scalar.c_str()},"System.String",false);
  Require(api.bundleName,"game dependency identity API absent");BindManifestFields(manifest);
  auto proxy=FindClass("","BundleProxy",assemblies,count);Require(proxy,"game Bundle proxy class absent");api.proxyManagerField=Field(proxy,"m_manager");auto manager=il2cpp_class_from_type(il2cpp_field_get_type(api.proxyManagerField));
  api.managerManifest=Exact(manager,"get_getRuntimeManifest",{},"Beyond.ManifestBinary.RuntimeManifestBinary",false);Require(api.managerManifest,"game Bundle manager manifest getter absent");
  api.proxyAssetBundle=Exact(proxy,"get_assetBundle",{},"UnityEngine.AssetBundle",false);
  api.proxyIsLoading=Exact(proxy,"get_isLoading",{},"System.Boolean",false);
  api.proxyIsUnloading=Exact(proxy,"get_isUnloading",{},"System.Boolean",false);
  api.proxyIsUnloaded=Exact(proxy,"get_isUnloaded",{},"System.Boolean",false);
  api.proxyIsUnloadLocked=Exact(proxy,"get_isUnloadLocked",{},"System.Boolean",false);
  api.proxyGetRefCount=Exact(proxy,"GetBundleRefCount",{},"System.Int32",false);
  api.proxyUnloadSync=Exact(proxy,"UnloadSync",{},"System.Void",false);
  api.proxyUnloadAllLoadedObjects=Field(proxy,"m_unloadAllLoadedObjects");
  try { api.proxyLoadingOperationField=Field(proxy,"<loadingOperationID>k__BackingField"); } catch(...) { api.proxyLoadingOperationField=nullptr; }
  try { api.proxyHashField=Field(proxy,"<hashName>k__BackingField"); } catch(...) { api.proxyHashField=nullptr; }
  Require(api.proxyAssetBundle&&api.proxyIsLoading&&api.proxyIsUnloading&&api.proxyIsUnloaded&&
    api.proxyIsUnloadLocked&&api.proxyGetRefCount&&api.proxyUnloadSync&&api.proxyUnloadAllLoadedObjects,
    "game BundleProxy reload lifecycle API absent");
  Require(TypeName(il2cpp_field_get_type(api.proxyUnloadAllLoadedObjects))=="System.Boolean",
    "game BundleProxy unload object policy is not Boolean");
  Log("[STARTUP-BUNDLE-RELOAD-API] methods=UnloadSync,GetBundleRefCount,isLoading,isUnloading,isUnloaded,isUnloadLocked preserveLoadedObjects=1");
  auto managerName=TypeName(il2cpp_field_get_type(api.proxyManagerField));
  Require(Entry::Install(proxy,"Init",{scalar.c_str(),managerName.c_str()},"System.Void",false,(void*)Init,(void**)&originalInit),"game Bundle Init observation absent");
  Require(Entry::Install(proxy,"ClearAll",{},"System.Void",false,(void*)Clear,(void**)&originalClear),"game Bundle ClearAll observation absent");
  Require(Entry::Install(manifest,"TryGetBundleDeps",{scalar.c_str(),listName.c_str()},"System.Boolean",false,(void*)All,(void**)&originalAll),"game dependency query hook absent");
  api.directInfo=Exact(manifest,"TryGetBundleDirectDeps",{scalar.c_str(),listName.c_str()},"System.Boolean",false);
  Require(api.directInfo&&Entry::Install(manifest,"TryGetBundleDirectDeps",{scalar.c_str(),listName.c_str()},"System.Boolean",false,(void*)Direct,(void**)&originalDirect),"game direct dependency query hook absent");
  enabled=true;Log("[STARTUP-DEPENDENCIES-READY] nativeQueue=1 resourceLoadsByPlugin=0 compiledEdgesOnly=1");
 }catch(const std::exception& e){Log("[STARTUP-DEPENDENCY-GAP] phase=bind reason=%s",e.what());}
}
} // namespace StartupDependencies
} // namespace Entry
