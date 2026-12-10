#pragma once
#include <optional>
#include "eiem_model_pool_discard.h"
#include "eiem_offline_resource_package.h"
// Resource reload transaction: offline manifest -> prepared isolated inputs ->
// root-scoped native Bundle graph -> prefab/owner preflight -> game-owned rebuild.
// No Renderer Mesh setters or private native/job memory writes are used.
namespace EffectDebug { void OwnerReleasing(void*) noexcept; void* RouteReplacement(const std::string&,void*) noexcept; bool IsReplacementPrefab(void*) noexcept; }
namespace FullResourceReload {
using RuntimeShapes::Ref;
using Plan=EiemResourceReloadPlan::Plan;
using namespace EiemNativeInput;
struct Lease {Ref pathHash,handle,source;bool done=false,disposed=false,shared=false,verified=false;};
struct SharedBundle {Ref object;int id=0;bool unloadCalled=false;};
struct Bundle {Ref path,request,object,bytes;std::shared_ptr<NativeBundle::FileHold> file;int id=0;bool done=false,owned=false,unloadCalled=false;std::shared_ptr<SharedBundle> shared;};
// Only verified, completed containers enter this weak index. The owning
// generations hold the lease; the index never extends native lifetime.
std::map<std::pair<std::string,std::string>,std::weak_ptr<SharedBundle>> bundleCache;
struct Asset {Ref label,request,prefab;bool done=false;};
struct Route {Ref source,candidate;int sourceId=0,candidateId=0;std::string path;};
using Routes=std::vector<Route>;
struct UIModelRequest {Ref loader,callback,closure,proxy,root,instantiateProxy,candidatePrefab;std::string path,error;uint64_t pathHash=0;void* completionInfo=nullptr;int id=0;bool submitted=false,completed=false,cancelled=false,delivered=false;};
struct PrefabDependency {std::string path;Ref rawAsset;};
struct Owner {Ref entity,component,root,pathHash;std::string path;int oldRootId=0;std::map<std::string,std::pair<unsigned,int>> originalMeshes;bool viewPart=false;Ref config;
 Ref animation,animationData,weapons,audio,performManager;
 std::vector<PrefabDependency> prefabDependencies;
 bool directAsset=false;Ref rawAsset;
 bool uiModel=false;Ref uiParent,uiCallback,uiPage;mutable Ref uiLoadedRoot;std::shared_ptr<UIModelRequest> uiRequest;};
struct PrefabProxyRetainedError:std::runtime_error {using std::runtime_error::runtime_error;};
// Unity serializes asset paths with a different case than the offline
// manifest (for example `Assets/Beyond/...` versus `assets/beyond/...`).
// Paths are identity keys here, so compare their normalized form while still
// passing the manifest spelling to ResourceManager/StringPathHash.
inline std::string NormalizeAssetPath(std::string value) {
 std::replace(value.begin(),value.end(),'\\','/');
 while(value.size()>1&&value.front()=='/')value.erase(value.begin());
 std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return char(std::tolower(c));});
 return value;
}
inline bool SameAssetPath(const std::string& a,const std::string& b) {
 return NormalizeAssetPath(a)==NormalizeAssetPath(b);
}
void RememberPrefabProxy(uint64_t hash,void* proxy,void* source=nullptr);
size_t InvalidatePrefabProxyCache(uint64_t hash,const std::string& path);
size_t InvalidatePrefabProxyCache(uint64_t hash,const std::string& path,bool requireObserved);
size_t InvalidatePrefabProxyCache(uint64_t hash,const std::string& path,bool requireObserved,bool logAttempt);
size_t InvalidatePrefabProxyCache(const Owner& owner);
inline const EiemResourceReloadPlan::Root* FindRoot(const Plan& plan,const std::string& path) {
 for(const auto& root:plan.roots)if(SameAssetPath(root.path,path))return &root;
 return nullptr;
}
struct Prepared {
 std::shared_ptr<const Plan> plan;RuntimeControls::State controls;EiemEntrySettings::Snapshot config;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 std::shared_ptr<const DemandLoadingProbe::InstalledGeneration> demandGeneration;
#endif
 std::map<size_t,std::shared_ptr<NativeBundle::FileHold>> files;
 std::shared_ptr<EiemPrefabRules::Context> rules;std::map<size_t,std::shared_ptr<const Bytes>> ruleInputs;
 std::map<size_t,std::shared_ptr<const EiemInputSpanView::View>> ruleViews;
 EiemOfflinePackage::Pointer pointer;
 std::shared_ptr<const std::vector<Package>> graph;
 std::map<std::filesystem::path,EiemNativeInput::InputFileStamp> authorFiles;
 std::map<uint64_t,size_t> rootHashes;
 unsigned base=0;bool testAuthor=false;
};
enum class Phase {Leases,Bundles,Assets,Verify,Ready,Owners,Rebuild,Passed,Reject,Drained,AwaitRequest,UIWait};
struct VerifyWalk;
struct Attempt {
 std::shared_ptr<Prepared> prepared;std::vector<Lease> leases;std::map<size_t,Bundle> bundles;std::vector<Asset> assets;
 std::vector<Owner> owners;Phase phase=Phase::AwaitRequest;size_t cursor=0,mutated=0;unsigned cloneCount=0;bool exposed=false;
 std::string error;ULONGLONG started=0;
 std::shared_ptr<VerifyWalk> verifier;
 uint64_t requestClock=0;std::map<int,double> costs;bool quarantined=false;
 ULONGLONG nativeStarted=0;
 std::set<size_t> selectedRoots;
 std::vector<size_t> neededBundles;size_t bundleRootCount=SIZE_MAX;
 uint64_t selectionRevision=0;
 std::shared_ptr<const Routes> previousRoutes,nextRoutes;bool uiStaged=false;
};
struct NativeEnum {uint64_t bits=0;size_t width=0;void* Data(){return &bits;}};
struct ObjectField {void* field=nullptr;bool isStatic=false;};
struct Api {
 void *pathClass=nullptr,*handleClass=nullptr,*toPath=nullptr,*load=nullptr,*done=nullptr,*error=nullptr,*get=nullptr,*dispose=nullptr,*handlePath=nullptr,*assetSync=nullptr;
 NativeEnum rootCategory,priority;
 void *prefabType=nullptr,*rendererType=nullptr;
 void *components=nullptr,*materials=nullptr,*texture=nullptr,*textureIds=nullptr,*textureById=nullptr,*shader=nullptr,*width=nullptr,*height=nullptr,*mips=nullptr;
 void *shaderSupported=nullptr,*materialPassCount=nullptr,*materialKeywords=nullptr;
 void *getModel=nullptr,*getPath=nullptr,*modelCom=nullptr,*modelEntity=nullptr,*delegateTarget=nullptr,*released=nullptr;
 void *instance=nullptr,*discard=nullptr,*remove=nullptr,*loadModel=nullptr,*follow=nullptr;
 bool discardHasUnloadImmediately=false;
 ObjectField modelManager,effectManager,world,performManager;
 void* performExit=nullptr;
 void *animationCom=nullptr,*animationData=nullptr,*animationChange=nullptr,*animationAnimator=nullptr,*animationValid=nullptr;
 void *animationIdlePreload=nullptr,*animationDashPreload=nullptr;
 void *weaponCom=nullptr,*weaponUnload=nullptr,*weaponReload=nullptr,*weaponMounts=nullptr,*weaponValid=nullptr,*componentLookup=nullptr,*audioInvalidate=nullptr;
 void *instanceId=nullptr,*parent=nullptr,*isChild=nullptr,*goTransform=nullptr;
 void *helperInited=nullptr;
 void *cloneDone=nullptr,*cloneResults=nullptr;
 void *childCount=nullptr,*getChild=nullptr,*componentGo=nullptr,*directComponents=nullptr;
 void *partRelease=nullptr,*partLoad=nullptr,*partSetup=nullptr;
 void *uiLoad=nullptr,*uiAsyncLoad=nullptr,*uiUnload=nullptr,*uiDictionaryContains=nullptr,*uiCallbackInvoke=nullptr,*uiUntrackedGet=nullptr,*uiActiveHierarchy=nullptr;
 void *uiLuaInstance=nullptr,*uiLuaDo=nullptr,*uiLuaCall=nullptr,*uiArraySet=nullptr,*uiObjectClass=nullptr;
 void *uiLuaKey=nullptr,*uiLuaEncode=nullptr,*uiLuaDecode=nullptr,*uiLuaCodeEquals=nullptr;
 void *uiLuaExceptionMessage=nullptr;
 void *proxyAsset=nullptr,*proxyHash=nullptr,*proxyGet=nullptr,*proxyPath=nullptr,*proxyInfoClass=nullptr,*proxyInfo=nullptr,*proxyAssetPath=nullptr,*proxyTryUnloadImmediately=nullptr,*proxyUnloaded=nullptr,*proxyGameObject=nullptr,*proxyWaitingUnload=nullptr,*pathHashField=nullptr;
 void *handleUntrackedField=nullptr,*handleUntrackedClass=nullptr,*untrackedAssetGet=nullptr;
 void *rawAssetUnloaded=nullptr,*rawAssetRefCount=nullptr;
 void *gameObjectClass=nullptr;
} api;
const RuntimeControls::Spec* PrimaryRendererPart(void* owner,void* mesh,const std::string& meshName,
    uint64_t* materialScope,void** outgoingRenderer) {
 if(!mesh||!api.goTransform||!api.childCount||!api.getChild)return nullptr;
 using RuntimeShapes::Call;
 using RuntimeShapes::Scalar;
 auto transform=Ref::Make(Call(api.goTransform,owner),false);
 if(!RuntimeShapes::Alive(transform.Get()))return nullptr;
 const auto count=Scalar<int>(api.childCount,transform.Get());
 const auto prefix=EiemDirectory::RendererPartTag("", "");
 const RuntimeControls::Spec* result=nullptr;
 std::string matchMarker;
 std::map<std::string,Ref> outgoing;
 uint64_t scope=0;
 for(int i=0;i<count;++i){
  void* args[]={&i};
  auto child=Call(api.getChild,transform.Get(),args);
  if(!RuntimeShapes::Alive(child))continue;
  const auto name=String(Call(RuntimeShapes::api.name,child));
  if(name.compare(0,prefix.size(),prefix)!=0)continue;
  const auto marker=name.substr(prefix.size());
  if(EiemMaterialSwitch::OutgoingMarker(marker)){
   if(outgoingRenderer)outgoing.emplace(marker.substr(0,marker.size()-EiemMaterialSwitch::outgoingSuffix.size()),Ref::Make(child,false));
   continue;
  }
  auto part=RuntimeControls::FindPartSpec(marker);
  if(!part||part->additive||part->animationAnchor||part->target.asset!=meshName)continue;
  // Visibility-only Parts can leave geometry metadata unloaded. The exact
  // anchor identifies the Part, so validate the vertex count when it is known.
  if(part->vertices&&(!RuntimeShapes::api.vertexCount||
     int(part->vertices)!=Scalar<int>(RuntimeShapes::api.vertexCount,mesh)))continue;
  if(result)return nullptr;
  result=part;
  if(outgoingRenderer&&part->materialSwitch)matchMarker=marker;
  size_t baseSize=0;
  scope=EiemMaterialSwitch::MarkerScope(marker,baseSize);
 }
 if(materialScope)*materialScope=scope;
 if(outgoingRenderer&&!matchMarker.empty()){
  auto candidate=outgoing.find(matchMarker);
  if(candidate!=outgoing.end()){
   auto& shapes=RuntimeShapes::api;
   void* args[]={shapes.rendererType};
   auto extra=Call(shapes.getComponent,candidate->second.Get(),args);
   if(RuntimeShapes::Alive(extra)&&RuntimeShapes::SourceMesh(extra)==mesh)*outgoingRenderer=extra;
  }
 }
 return result;
}
std::map<uint64_t,std::vector<Ref>> prefabProxiesByPath;
std::map<uint64_t,std::vector<Ref>> prefabProxySourcesByPath;
struct RawPrefab {Ref proxy,source;};
// These are observations, not resource leases. A direct view part owns its
// FAssetProxyHandle; keeping a weak managed reference must not retain that handle.
std::map<std::string,std::vector<RawPrefab>> rawPrefabsByPath;
std::atomic<bool> configured{false},enabled{false},busy{false};std::mutex mutex;
std::atomic<bool> testAuthorCommitted{false};
std::shared_ptr<Prepared> pending;std::shared_ptr<Attempt> attempt,activeNative;
struct Ticket {EiemOfflinePackage::Pointer pointer;uint64_t clock=0;RuntimeControls::State controls;EiemEntrySettings::Snapshot config;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 std::shared_ptr<const DemandLoadingProbe::InstalledGeneration> demandGeneration;
#endif
};
std::shared_ptr<const Ticket> requested;
std::shared_ptr<const EiemOfflinePackage::Pointer> latest;
std::shared_ptr<const std::string> failedKey;
EiemOfflinePackage::Pointer lastPrepared; // Disk worker only.
std::shared_ptr<Prepared> diskPrepared;
// One game ResourceManager lease per source path protects external shared
// dependencies. Generations unload their own Bundle containers with false;
// Unity retains objects referenced by live Renderers/capture consumers.
std::map<std::string,Lease> sourceLeases;
std::vector<std::shared_ptr<Attempt>> retained;
std::map<std::string,Ref> observedPrefabs;
uint64_t ownerRevision=0;
using ResourceGetFn=void*(*)(void*,void*);
ResourceGetFn originalResourceGet=nullptr;
#if defined(EIEM_DIAGNOSTICS)
struct AnimationLinkProbe {
 void *monoField=nullptr,*objectField=nullptr,*ownerField=nullptr,*animationField=nullptr;
 void *parentMethod=nullptr;Ref objectType;
 bool ready=false;
} animationLinkProbe;
struct SkinStateProbe {
 void *active=nullptr,*forceOff=nullptr,*bounds=nullptr;bool ready=false;
} skinStateProbe;
struct PerformProbe {
 void *requestField=nullptr,*requestClass=nullptr,*handleField=nullptr,*requestSourceField=nullptr,*mainHandleField=nullptr,*subHandlesField=nullptr,*objectsField=nullptr;
 void *handleEntity=nullptr,*handleValid=nullptr,*handlePlaying=nullptr,*handlePath=nullptr;
 void *pathField=nullptr,*goField=nullptr,*followField=nullptr,*renderersField=nullptr,*objectAnimator=nullptr,*objectActive=nullptr,*animatorEnabled=nullptr,*animatorController=nullptr;
 int requestSize=0;bool ready=false;
 struct Resource {Ref asset;std::string path,name;int id=0;};
 struct Watch {Owner owner;std::vector<Ref> handles,objects;std::vector<Resource> resources;ULONGLONG started=0,last=0;size_t sample=0;std::string signature;};
 std::map<void*,Watch> watches;
} performProbe;
void BindPerformanceProbe(void** assemblies,size_t count);
#endif
thread_local bool readingSource=false;
void* ResourceGet(void* self,void* info);
thread_local bool proxyContext=false;thread_local uint64_t proxyPathHash=0;
thread_local void* proxySource=nullptr;
thread_local void* proxyOriginalSource=nullptr;
thread_local std::string proxyLogicalPath;
thread_local Ref proxyUIOverride;
Ref CandidateUIProxy(void* proxy,uint64_t hash);
void* Call(void*,void*,void**);
void* ProxyPathGetter(void* proxy){
 if(api.proxyPath)return api.proxyPath;
 for(auto klass=proxy?il2cpp_object_get_class(proxy):nullptr;klass;klass=il2cpp_class_get_parent(klass))
  if(auto getter=Exact(klass,"get_pathOrName",{},"System.String",false))return getter;
 return nullptr;
}
std::string ProxyLogicalPath(void* proxy){
 if(auto getter=ProxyPathGetter(proxy))return String(Call(getter,proxy,nullptr));
 if(!api.proxyInfo||!api.proxyAssetPath||!api.proxyInfoClass)return {};
 auto boxed=Ref::Make(Call(api.proxyInfo,proxy,nullptr),false);
 if(!boxed.Get()||il2cpp_object_get_class(boxed.Get())!=api.proxyInfoClass)return {};
 return String(Call(api.proxyAssetPath,il2cpp_object_unbox(boxed.Get()),nullptr));
}
using ProxyPreloadFn=void(*)(void*,bool,void*);ProxyPreloadFn originalProxyPreload=nullptr;
void ProxyPreload(void* self,bool asynchronous,void* info);
void* RouteProxySource(void* source);
using ProxyGetFn=void*(*)(void*);ProxyGetFn originalProxyGet=nullptr;
void* ProxyGet(void* self){auto source=originalProxyGet(self);if(readingSource||!enabled||!source)return source;
 if(api.gameObjectClass&&il2cpp_object_get_class(source)!=api.gameObjectClass)return source;
 if(!RuntimeShapes::Main())return source;
 if(!api.proxyPath&&(!api.proxyInfo||!api.proxyAssetPath||!api.proxyInfoClass))return source;
 try{auto path=ProxyLogicalPath(self);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  DemandLoadingProbe::ObserveNativeMeshSource(source,path);
#endif
  return EffectDebug::RouteReplacement(path,source);}
 catch(const std::exception& e){Log("[EFFECT-PREFAB-ROUTE-GAP] phase=asset-proxy-get reason=%s gameResourcePreserved=1",e.what());return source;}catch(...){return source;}}
std::shared_ptr<const Routes> routes=std::make_shared<Routes>();
std::atomic<bool> hasRoutes{false};
void StoreRoutes(std::shared_ptr<const Routes> next){
 const bool nonEmpty=next&&!next->empty();
 std::atomic_store(&routes,std::move(next));
 hasRoutes.store(nonEmpty,std::memory_order_release);
}
using CloneFn=void*(*)(void*);using CloneParentFn=void*(*)(void*,void*,bool);
CloneFn originalClone=nullptr;CloneParentFn originalCloneParent=nullptr;
using InstantiateFn=void*(*)(void*,void*,void*);using InstantiateParentFn=void*(*)(void*,void*,void*,void*);
using InstantiateAsyncFn=void*(*)(void*,int,void*,void*,void*);
InstantiateFn originalInstantiate=nullptr;InstantiateParentFn originalInstantiateParent=nullptr;
CloneParentFn originalInstantiateImmediate=nullptr;InstantiateAsyncFn originalInstantiateAsync=nullptr;
thread_local Attempt* rebuilding=nullptr;
void* Routed(void* source,const char* entry="clone") noexcept {
#if defined(EIEM_MESH_TARGET_PROBE)
 MeshTargetProbe::BeforeClone(source,entry);
#endif
#if defined(EIEM_MESH_NATIVE_ACCEPTANCE)
 if(auto replacement=MeshNativeAcceptance::Route(source,entry);replacement!=source)return replacement;
#endif
 if(!source)return source;
 const bool activeRoutes=hasRoutes.load(std::memory_order_acquire);
 if(!proxyContext&&!proxyOriginalSource&&!activeRoutes)return source;
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::InstantiationRoute);
 try{
  if(proxyOriginalSource&&source==proxyOriginalSource&&EffectDebug::IsReplacementPrefab(proxySource)&&RuntimeShapes::Alive(proxySource)){
   performance.hit=true;
   return proxySource;
  }
  if(proxyContext&&source==proxySource&&RuntimeShapes::Alive(proxyUIOverride.Get())){
   performance.hit=true;
   if(rebuilding)++rebuilding->cloneCount;
   Log("[FULL-RELOAD-UI-ROUTE] entry=%s sourceId=%d candidateId=%d exactRequestProxy=1",entry,RuntimeShapes::Scalar<int>(api.instanceId,source),RuntimeShapes::Scalar<int>(api.instanceId,proxyUIOverride.Get()));return proxyUIOverride.Get();
  }
  if(activeRoutes){
   auto current=std::atomic_load(&routes);for(const auto& r:*current){
    if(rebuilding&&r.candidate.Get()==source&&RuntimeShapes::Alive(source)&&RuntimeShapes::Scalar<int>(api.instanceId,source)==r.candidateId){++rebuilding->cloneCount;return source;}
    if(r.source.Get()!=source)continue;performance.hit=true;
    if(!RuntimeShapes::Alive(source)||RuntimeShapes::Scalar<int>(api.instanceId,source)!=r.sourceId||
       !RuntimeShapes::Alive(r.candidate.Get())||RuntimeShapes::Scalar<int>(api.instanceId,r.candidate.Get())!=r.candidateId)return source;
    if(rebuilding){++rebuilding->cloneCount;Log("[FULL-RELOAD-ROUTE] entry=%s sourceId=%d candidateId=%d",entry,r.sourceId,r.candidateId);}return r.candidate.Get();
   }
  }
  if(proxyContext){auto routed=RouteProxySource(source);if(routed!=source)performance.hit=true;return routed;}
 }catch(const std::exception& e){if(proxyContext)Log("[FULL-RELOAD-PROXY-GAP] reason=%s gameSourcePreserved=1",e.what());}catch(...){}return source;
}
// Asset callbacks expose only inputs actually requested by the game. Discover
// provenance on that exact Prefab, without filtering the shared template.
// Weak sources never retain a Bundle or introduce a resource load.
std::map<void*,Ref> controlledPrefabSources,pendingControlledClones;
std::map<void*,std::string> controlledPrefabPaths,pendingControlledClonePaths;
struct ControlledCloneOwner {Ref root;std::string path;};
std::map<void*,ControlledCloneOwner> liveControlledClones;
std::map<void*,ControlledCloneOwner> liveMaterialClones;
std::set<void*> pendingMaterialClones;
uint64_t materialCloneRevision=0;
bool Inherits(void* object,const char* ns,const char* name);
void ObservePrefabSource(void* source,const std::string& path={}) noexcept {
 try{
  if(!RuntimeShapes::enabled||!RuntimeShapes::Main()||!RuntimeShapes::Alive(source)||!Inherits(source,"UnityEngine","GameObject"))return;
  for(auto it=controlledPrefabSources.begin();it!=controlledPrefabSources.end();)if(!it->second.Get()){controlledPrefabPaths.erase(it->first);it=controlledPrefabSources.erase(it);}else ++it;
  if(!path.empty())controlledPrefabPaths[source]=path;
  auto known=controlledPrefabSources.find(source);if(known!=controlledPrefabSources.end()&&known->second.Get()==source)return;
  unsigned char inactive=1;void* args[]={RuntimeShapes::api.rendererType,&inactive};
  auto objects=Ref::Make(RuntimeShapes::Call(RuntimeShapes::api.modelRenderers,source,args),false);size_t count=0;
  Require(ArrayLength(objects.Get(),&count),"requested Prefab Renderer array absent");
  for(size_t i=0;i<count;++i){void* renderer=nullptr;Require(CopyRaw((char*)objects.Get()+32+i*sizeof(void*),&renderer,sizeof(renderer)),"requested Prefab Renderer element");
   if(!RuntimeShapes::Alive(renderer)||!RuntimeShapes::RendererKind(renderer))continue;
    auto mesh=RuntimeShapes::SourceMesh(renderer);bool controlled=RuntimeShapes::Match(renderer,mesh)!=nullptr;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    controlled|=!DemandLoadingProbe::ProvenNativeMeshIdentities(mesh).empty();
#endif
    if(controlled){controlledPrefabSources[source]=Ref::Make(source,true);return;}
  }
 }catch(const std::exception& e){Log("[CONTROL-RUNTIME-GAP] prefabProvenance=%s",e.what());}catch(...){}
}
bool ControlledCloneSource(void* source) noexcept {
 try{if(!RuntimeShapes::enabled||controlledPrefabSources.empty()||!RuntimeShapes::Main())return false;
  auto found=controlledPrefabSources.find(source);return found!=controlledPrefabSources.end()&&found->second.Get()==source&&RuntimeShapes::Alive(source);
 }catch(...){return false;}
}
std::string ControlledSourcePath(void* source){if(!RuntimeShapes::enabled||controlledPrefabSources.empty()||!RuntimeShapes::Main())return {};auto known=controlledPrefabSources.find(source);if(known==controlledPrefabSources.end()||known->second.Get()!=source)return {};auto found=controlledPrefabPaths.find(source);return found==controlledPrefabPaths.end()?std::string():found->second;}
void ForgetControlledClone(void* root){
 if(liveControlledClones.erase(root))++ownerRevision;
 if(liveMaterialClones.erase(root))++materialCloneRevision;
 controlledPrefabSources.erase(root);controlledPrefabPaths.erase(root);
}
std::string MaterialClonePath(void* source){
 try{
  if(!proxyContext||(source!=proxySource&&source!=proxyOriginalSource))return {};
  if(!RuntimeShapes::enabled||!RuntimeShapes::Main()||
      (RuntimeControls::renderRules.surfaces.empty()&&
       RuntimeControls::globalCloths.empty()&&
       RuntimeControls::globalBonePoses.empty()&&
       RuntimeControls::globalFaceRules.empty()))return {};
  const auto path=NormalizeAssetPath(proxyLogicalPath);
  if(path.empty())return {};
  // Character paths establish the global-rule owner for unmodded clones.
  if(!EiemCharacterMods::Character(path).empty())return path;
 }catch(const std::exception& error){Log("[MATERIAL-CLONE-GAP] prefab=%s",error.what());}
 return {};
}
void* CompleteControlledClone(void* instance,bool controlled,const std::string& path={}) noexcept {
 if(controlled||!path.empty())try{
  if(RuntimeShapes::Alive(instance)&&Inherits(instance,"UnityEngine","GameObject")){
   if(!controlled){liveMaterialClones[instance]={Ref::Make(instance,true),path};++materialCloneRevision;return instance;}
   auto previous=liveControlledClones.find(instance);bool added=previous==liveControlledClones.end()||previous->second.root.Get()!=instance;
   liveControlledClones[instance]={Ref::Make(instance,true),path};if(added)++ownerRevision;
   controlledPrefabSources[instance]=Ref::Make(instance,true);if(!path.empty())controlledPrefabPaths[instance]=path;
   auto ready=RuntimeShapes::RegisterModel(instance);
   Log("[CONTROL-RUNTIME-CLONE] instance=%p ready=%zu sharedModState=1 sceneDiscovery=0",instance,ready);
  }
 }catch(const std::exception& e){Log("[CONTROL-RUNTIME-GAP] cloneCompletion=%s",e.what());}catch(...){}
 return instance;
}
void PollControlledClones() noexcept {
 if(liveMaterialClones.empty()&&pendingControlledClones.empty())return;
 try{if(!RuntimeShapes::Main()||RuntimeShapes::registrationPaused)return;}catch(...){return;}
 if(!liveMaterialClones.empty()){
   static ULONGLONG nextPrune=0;
   const auto now=GetTickCount64();
   if(now>=nextPrune){
     nextPrune=now+1000;
     for(auto it=liveMaterialClones.begin();it!=liveMaterialClones.end();){
       if(RuntimeShapes::Alive(it->second.root.Get())){++it;continue;}
       it=liveMaterialClones.erase(it);++materialCloneRevision;
     }
   }
 }
 for(auto it=pendingControlledClones.begin();it!=pendingControlledClones.end();){auto current=it++;auto key=current->first;try{
   auto operation=current->second.Get();if(!operation){pendingControlledClones.erase(key);pendingControlledClonePaths.erase(key);pendingMaterialClones.erase(key);continue;}
   if(!RuntimeShapes::Scalar<unsigned char>(api.cloneDone,operation))continue;
   auto results=Ref::Make(RuntimeShapes::Call(api.cloneResults,operation),false);pendingControlledClones.erase(key);
   auto path=pendingControlledClonePaths[key];pendingControlledClonePaths.erase(key);
   const bool controlled=!pendingMaterialClones.erase(key);
   if(!results.Get())continue;size_t count=0;Require(ArrayLength(results.Get(),&count),"completed clone result array absent");
   for(size_t i=0;i<count;++i){void* instance=nullptr;Require(CopyRaw((char*)results.Get()+32+i*sizeof(void*),&instance,sizeof(instance)),"completed clone result element");CompleteControlledClone(instance,controlled,path);}
  }catch(const std::exception& e){pendingControlledClones.erase(key);pendingControlledClonePaths.erase(key);pendingMaterialClones.erase(key);Log("[CONTROL-RUNTIME-GAP] asyncCloneCompletion=%s",e.what());}
  catch(...){pendingControlledClones.erase(key);pendingControlledClonePaths.erase(key);pendingMaterialClones.erase(key);}
 }
}
void* Clone(void* source){auto routed=Routed(source);auto controlled=ControlledCloneSource(routed);auto path=controlled?ControlledSourcePath(routed):MaterialClonePath(source);return CompleteControlledClone(originalClone(routed),controlled,path);}
void* CloneParent(void* source,void* parent,bool world){auto routed=Routed(source);auto controlled=ControlledCloneSource(routed);auto path=controlled?ControlledSourcePath(routed):MaterialClonePath(source);return CompleteControlledClone(originalCloneParent(routed,parent,world),controlled,path);}
void* Instantiate(void* source,void* position,void* rotation){auto routed=Routed(source,"position");auto controlled=ControlledCloneSource(routed);auto path=controlled?ControlledSourcePath(routed):MaterialClonePath(source);return CompleteControlledClone(originalInstantiate(routed,position,rotation),controlled,path);}
void* InstantiateParent(void* source,void* parent,void* position,void* rotation){auto routed=Routed(source,"parent-position");
#if defined(EIEM_PREFAB_ROUTE_PROBE)
 if(proxyContext&&(routed!=source||proxyLogicalPath.find("chr_0028_wulfa_postmodel.prefab")!=std::string::npos)){
  static std::atomic<unsigned> probeCount{0};if(probeCount.fetch_add(1,std::memory_order_relaxed)<32){
   auto current=std::atomic_load(&activeNative);bool rootMatched=false;void* candidate=nullptr;
   if(current&&current->prepared){auto root=current->prepared->rootHashes.find(proxyPathHash);if(root!=current->prepared->rootHashes.end()&&root->second<current->assets.size()){rootMatched=true;candidate=current->assets[root->second].prefab.Get();}}
   Log("[DIAG-PREFAB-ROUTE] path=%s hash=%016llX source=%p routed=%p proxySource=%p originalSource=%p rootMatched=%d candidate=%p changed=%d",
    proxyLogicalPath.c_str(),(unsigned long long)proxyPathHash,source,routed,proxySource,proxyOriginalSource,int(rootMatched),candidate,int(source!=routed));
  }
 }
#endif
 auto controlled=ControlledCloneSource(routed);auto path=controlled?ControlledSourcePath(routed):MaterialClonePath(source);return CompleteControlledClone(originalInstantiateParent(routed,parent,position,rotation),controlled,path);}
void* InstantiateImmediate(void* source,void* parent,bool world){auto routed=Routed(source,"immediate-parent");auto controlled=ControlledCloneSource(routed);auto path=controlled?ControlledSourcePath(routed):MaterialClonePath(source);return CompleteControlledClone(originalInstantiateImmediate(routed,parent,world),controlled,path);}
void* InstantiateAsync(void* source,int count,void* parent,void* position,void* rotation){
 auto routed=Routed(source,"async-parent");auto controlled=ControlledCloneSource(routed);auto operation=originalInstantiateAsync(routed,count,parent,position,rotation);
 auto path=controlled?ControlledSourcePath(routed):MaterialClonePath(source);
 if(operation&&(controlled||!path.empty()))try{
   if(!controlled)pendingMaterialClones.insert(operation);
   pendingControlledClonePaths[operation]=std::move(path);
   pendingControlledClones[operation]=Ref::Make(operation,true);
 }catch(const std::exception& e){pendingControlledClonePaths.erase(operation);pendingMaterialClones.erase(operation);Log("[CONTROL-RUNTIME-GAP] asyncCloneTrack=%s",e.what());}
 return operation;
}
void* Call(void* m,void* self=nullptr,void** args=nullptr){return RuntimeShapes::Call(m,self,args);}
void RememberPrefabProxy(uint64_t hash,void* proxy,void* source){
 Require(hash&&proxy,"prefab cache identity is absent");auto& proxies=prefabProxiesByPath[hash];bool seen=false;
 for(auto it=proxies.begin();it!=proxies.end();){auto value=it->Get();if(!value){it=proxies.erase(it);continue;}seen=seen||value==proxy;++it;}
 if(!seen)proxies.push_back(Ref::Make(proxy,true));
 if(source){auto& sources=prefabProxySourcesByPath[hash];bool known=false;
  for(auto it=sources.begin();it!=sources.end();){auto value=it->Get();if(!value){it=sources.erase(it);continue;}known=known||value==source;++it;}
  if(!known)sources.push_back(Ref::Make(source,true));}
}
bool CurrentPrefabProxy(void* proxy,uint64_t hash){
 if(!proxy||RuntimeShapes::Scalar<unsigned char>(api.proxyUnloaded,proxy))return false;
 auto asset=Ref::Make(Call(api.proxyAsset,proxy),false);
 if(!Inherits(asset.Get(),"","AssetProxy"))return true;
 const auto current=RuntimeShapes::Scalar<uint64_t>(api.proxyHash,asset.Get());
 // The game pools proxy objects. Its current asset can differ from the
 // logical path recorded before that proxy was returned to the pool.
 return !current||current==hash;
}
bool HasUnownedPrefabProxy(uint64_t hash,const std::set<void*>& releasingRoots){
 auto found=prefabProxiesByPath.find(hash);if(found==prefabProxiesByPath.end())return false;
 for(const auto& observation:found->second){
  auto proxy=observation.Get();if(!CurrentPrefabProxy(proxy,hash))continue;
  if(RuntimeShapes::Scalar<unsigned char>(api.proxyWaitingUnload,proxy))continue;
  if(!releasingRoots.count(Call(api.proxyGameObject,proxy)))return true;
 }
 return false;
}
size_t InvalidatePrefabProxyCache(uint64_t hash,const std::string& path,bool requireObserved,bool logAttempt){
 Require(api.proxyTryUnloadImmediately&&api.proxyUnloaded,"game prefab proxy unload/state API unavailable");auto found=prefabProxiesByPath.find(hash);
 if(found==prefabProxiesByPath.end()){
  Require(!requireObserved,"affected prefab proxy was not observed before reload: "+path);
  if(logAttempt)Log("[FULL-RELOAD-PREFAB-CACHE] path=%s hash=%016llX proxies=0 unloaded=0 remaining=0 noCachedProxyObserved=1",
    path.c_str(),(unsigned long long)hash);prefabProxySourcesByPath.erase(hash);return 0;
 }
 size_t live=0,unloaded=0,alreadyUnloaded=0;auto& proxies=found->second;
 for(auto it=proxies.begin();it!=proxies.end();){auto proxy=it->Get();if(!proxy){it=proxies.erase(it);continue;}++live;
  // TryUnloadImmediately only succeeds for a proxy still in the game's
  // waiting-unload queue. Clear removes it from that queue before managed GC,
  // so false does not mean that a historical weak observation still owns it.
  if(!CurrentPrefabProxy(proxy,hash)){
   ++alreadyUnloaded;it=proxies.erase(it);continue;
  }
  void* args[]={proxy};
  if(RuntimeShapes::Scalar<unsigned char>(api.proxyTryUnloadImmediately,nullptr,args)){++unloaded;it=proxies.erase(it);}else ++it;}
 if(logAttempt)Log("[FULL-RELOAD-PREFAB-CACHE] path=%s hash=%016llX proxies=%zu unloaded=%zu alreadyUnloaded=%zu remaining=%zu",
   path.c_str(),(unsigned long long)hash,live,unloaded,alreadyUnloaded,proxies.size());
 if(proxies.empty()){prefabProxiesByPath.erase(found);prefabProxySourcesByPath.erase(hash);return unloaded;}
 throw PrefabProxyRetainedError("game retained an affected prefab proxy; refusing stale-resource reload: "+path);
}
size_t InvalidatePrefabProxyCache(uint64_t hash,const std::string& path,bool requireObserved){return InvalidatePrefabProxyCache(hash,path,requireObserved,true);}
size_t InvalidatePrefabProxyCache(uint64_t hash,const std::string& path){return InvalidatePrefabProxyCache(hash,path,true,true);}
size_t InvalidatePrefabProxyCache(const Owner& owner){
 Require(owner.pathHash.Get()&&api.pathHashField,"affected prefab path hash unavailable: "+owner.path);
 uint64_t hash=0;il2cpp_field_get_value(owner.pathHash.Get(),api.pathHashField,&hash);
 return InvalidatePrefabProxyCache(hash,owner.path);
}
void* Method(void* klass,const char* name,std::initializer_list<const char*> parameters,const char* result,bool isStatic){
 auto method=Exact(klass,name,parameters,result,isStatic);if(method)return method;
 std::string identity="<missing class>";if(klass){auto text=il2cpp_type_get_name(il2cpp_class_get_type(klass));if(text){identity=text;il2cpp_free((void*)text);}}
 std::string signature=identity+"::"+name+"(";for(auto parameter:parameters){if(signature.back()!='(')signature+=",";signature+=parameter;}
 throw std::runtime_error("reload exact managed signature absent: "+signature+")->"+result+" static="+std::to_string(int(isStatic)));
}
void BindRawAssetApi(void* contract,void* assetProxy){
 // This is an interface dispatch contract, not a native hook target. IL2CPP
 // abstract slots have no methodPointer, so Exact/Method deliberately reject
 // them. Retain the exact virtual slot here; ReleasePath resolves the concrete
 // implementation on the observed AssetProxy before invoking it.
 Require(contract,"reload raw AssetProxy interface absent");
 void* unloaded=nullptr;void* iterator=nullptr;
 while(auto method=il2cpp_class_get_methods(contract,&iterator)){
  auto name=il2cpp_method_get_name(method);
  if(!name||strcmp(name,"get_isUnloaded")||il2cpp_method_get_param_count(method))continue;
  uint32_t impl=0,flags=il2cpp_method_get_flags(method,&impl);
  if((flags&0x10)||!(flags&0x40))continue;
  auto type=il2cpp_method_get_return_type(method);auto text=type?il2cpp_type_get_name(type):nullptr;
  bool matches=text&&!strcmp(text,"System.Boolean");if(text)il2cpp_free((void*)text);
  if(!matches)continue;
  Require(!unloaded,"reload raw AssetProxy unload-state interface signature ambiguous");unloaded=method;
 }
 Require(unloaded,"reload raw AssetProxy unload-state virtual interface signature absent");
 auto refCount=Method(assetProxy,"RefCount",{},"System.Int32",false);
 api.rawAssetUnloaded=unloaded;api.rawAssetRefCount=refCount;
}
void BindMaterialTextureProperties(void* material){
 // IL2CPP can strip the allocating names overload while retaining the public
 // ID API. IDs enumerate every property without constructing a managed List
 // or guessing texture names from the current author declarations.
 api.textureIds=Method(material,"GetTexturePropertyNameIDs",{},"System.Int32[]",false);
 api.textureById=Method(material,"GetTexture",{"System.Int32"},"UnityEngine.Texture",false);
}
int Id(void* p){Require(RuntimeShapes::Alive(p),"reload native object retired");return RuntimeShapes::Scalar<int>(api.instanceId,p);}
void* Self(const Ref& value,void* expected){auto p=value.Get();Require(p&&il2cpp_object_get_class(p)==expected,"reload boxed value type differs");return il2cpp_object_unbox(p);}
void DiscardPool(void* manager,const Ref& path){EiemModelPoolDiscard::Discard({api.discard,api.discardHasUnloadImmediately},manager,Self(path,api.pathClass),[](void* method,void* receiver,void** args){Call(method,receiver,args);});}
Ref Path(const std::string& path){auto text=Ref::Make(il2cpp_string_new(path.c_str()),false);void* args[]={text.Get()};return Ref::Make(Call(api.toPath,nullptr,args),false);}
Ref Type(void* klass){Require(klass,"reload type absent");return Ref::Make(il2cpp_type_get_object(il2cpp_class_get_type(klass)),false);}
Ref prefabType,rendererType,characterAudioType;
using PartFinishedFn=void(*)(void*,void*);
PartFinishedFn originalPartFinished=nullptr;
PartFinishedFn originalBasePartFinished=nullptr,originalPartReleased=nullptr,originalComplexPartReleased=nullptr;
using PartLoadingFn=void(*)(void*,void*,void*,void*);
PartLoadingFn originalPartLoading=nullptr;
// BaseModelComponent._LoadMainModelInternal performs the same release/configure/load
// sequence as BaseModelViewPart.LoadModel, but the current game inlines that path
// for several synchronous and model-change entries. Keep the ownership scope across
// that internal call so ReleaseModel cannot erase the authoritative part record.
using MainModelInternalFn=void(*)(void*,bool,void*,void*);
MainModelInternalFn originalMainModelInternal=nullptr;
struct PartLoadScope {
 void* part;PartLoadScope* previous;
 static thread_local PartLoadScope* current;
 explicit PartLoadScope(void* value):part(value),previous(current){current=this;}
 ~PartLoadScope(){current=previous;}
 static bool Contains(void* value){for(auto scope=current;scope;scope=scope->previous)if(scope->part==value)return true;return false;}
};
inline thread_local PartLoadScope* PartLoadScope::current=nullptr;
using PartConfiguredFn=void(*)(void*,void*,void*);
PartConfiguredFn originalPartConfigured=nullptr;
using PartAddedFn=void(*)(void*,void*,void*);
PartAddedFn originalPartAdded=nullptr;
struct LivePart {Ref part,root;std::string path;bool persistent=false;Ref model;std::string ownershipError;bool ownerRecorded=false;};
std::map<void*,LivePart> liveParts;
// Some NPC models complete through EntityRenderHelper, without a view-part or
// UIModelLoader callback. Keep that real owner event in the common registry.
struct LiveHelperModel {Ref helper,root;};
std::map<void*,LiveHelperModel> liveHelperModels;
PartFinishedFn originalHelperRelease=nullptr;
void ForgetHelperModels(void* root);
void ReleaseHelperRoot(void* root);
void HelperReady(void* helper){
 if(!enabled||!api.componentGo||!RuntimeShapes::Main())return;
 auto root=Ref::Make(Call(api.componentGo,helper),true);Require(RuntimeShapes::Alive(root.Get()),"helper completed without a live model root");
 auto old=liveHelperModels.find(helper);
 Ref retired;if(old!=liveHelperModels.end()&&old->second.root.Get()!=root.Get())retired=old->second.root;
 bool changed=old==liveHelperModels.end()||old->second.root.Get()!=root.Get();
 liveHelperModels[helper]={Ref::Make(helper,true),root};if(changed)++ownerRevision;
 RuntimeAttachments::QueueOwnerReady(root.Get());
 if(retired.handle)ReleaseHelperRoot(retired.Get());
 // Frame resolves this helper against completed part/UI owners after the
 // native completion stack has returned. Do not create duplicate bindings
 // while the surrounding model has not registered its root yet.
}
void HelperReleased(void* helper,void* info){
 try{if(RuntimeShapes::Main()){auto it=liveHelperModels.find(helper);if(it!=liveHelperModels.end()){auto root=it->second.root.Get();
   // A part/UI lifecycle will own its own release. A helper-only NPC must
   // detach before the game clears/reuses its hierarchy.
   liveHelperModels.erase(it);++ownerRevision;ReleaseHelperRoot(root);}}
 }catch(const std::exception& e){Log("[FULL-RELOAD-HELPER-GAP] release=%s",e.what());}
 originalHelperRelease(helper,info);
}
std::vector<void*> ReferenceArray(void* array,size_t expected=SIZE_MAX) {
 size_t count=0;Require(ArrayLength(array,&count)&&(expected==SIZE_MAX||count==expected),"reload native reference array coverage/limit");
 std::vector<void*> values(count);Require(!count||CopyRaw((char*)array+32,values.data(),count*sizeof(void*)),"reload native reference array read");return values;
}
void* Field(void* klass,const char* name,const char* expected,bool isStatic=false){
 for(unsigned d=0;klass&&d<32;++d,klass=il2cpp_class_get_parent(klass)){void* it=nullptr;while(auto f=il2cpp_class_get_fields(klass,&it)){
  auto n=il2cpp_field_get_name(f);if(!n||strcmp(n,name))continue;auto t=il2cpp_type_get_name(il2cpp_field_get_type(f));
  auto flags=il2cpp_field_get_flags(f);std::string actual=t?t:"<missing type>";if(t)il2cpp_free((void*)t);
  Require((!expected||actual==expected)&&!!(flags&0x10)==isStatic,"reload field type/static contract differs: "+std::string(name)+
          " expected="+(expected?expected:"<structural check>")+" static="+std::to_string(int(isStatic))+" actual="+actual+" flags="+std::to_string(flags));return f;
 }}throw std::runtime_error("reload typed field absent: "+std::string(name));
}
void* ReadObject(void* obj,const char* name,const char* type){Require(obj,"reload owner object absent");void* value=nullptr;il2cpp_field_get_value(obj,Field(il2cpp_object_get_class(obj),name,type),&value);return value;}
// GameInstance manager storage is described by IL2CPP, not by the fact that
// get_instance returns an object. Keep the exact declared reference type;
// select the matching public getter from the field's actual static flag.
ObjectField BindObjectField(void* klass,const char* name,const char* expected){
 for(unsigned d=0;klass&&d<32;++d,klass=il2cpp_class_get_parent(klass)){void* it=nullptr;while(auto f=il2cpp_class_get_fields(klass,&it)){
  auto n=il2cpp_field_get_name(f);if(!n||strcmp(n,name))continue;auto flags=il2cpp_field_get_flags(f);bool isStatic=!!(flags&0x10);
  auto field=Field(klass,name,expected,isStatic);Require(!(flags&0x40),"reload manager field unexpectedly literal: "+std::string(name));
  Log("[FULL-RELOAD-FIELD] name=%s type=%s flags=%X static=%d getter=%s",name,expected,flags,int(isStatic),isStatic?"il2cpp_field_static_get_value":"il2cpp_field_get_value");
  return {field,isStatic};
 }}throw std::runtime_error("reload typed manager field absent: "+std::string(name));
}
void* ReadBoundObject(const ObjectField& field,void* receiver){
 Require(field.field,"reload manager field not bound");void* value=nullptr;
 if(field.isStatic)il2cpp_field_static_get_value(field.field,&value);
 else{Require(receiver,"reload manager field receiver unavailable");il2cpp_field_get_value(receiver,field.field,&value);}
 return value;
}
void* ReadManager(const ObjectField& field){return ReadBoundObject(field,field.isStatic?nullptr:Call(api.instance));}
Ref PartConfig(void* part){
 auto f=Field(il2cpp_object_get_class(part),"m_cfg","Beyond.Gameplay.View.BaseModelViewPartData");
 auto c=il2cpp_class_from_type(il2cpp_field_get_type(f));uint32_t alignment=0;auto size=il2cpp_class_value_size(c,&alignment);
 Require(size>0,"model part config size differs");Bytes bytes(size);il2cpp_field_get_value(part,f,bytes.data());
 return Ref::Make(il2cpp_value_box(c,bytes.data()),false);
}
bool InheritsClass(void* klass,const char* ns,const char* name){
 for(;klass;klass=il2cpp_class_get_parent(klass)){
  auto n=il2cpp_class_get_name(klass),space=il2cpp_class_get_namespace(klass);if(n&&space&&!strcmp(n,name)&&!strcmp(space,ns))return true;
 }return false;
}
bool Inherits(void* object,const char* ns,const char* name){return InheritsClass(object?il2cpp_object_get_class(object):nullptr,ns,name);}
Ref RawAssetFromHandle(void* handle){
 auto boxed=Ref::Make(il2cpp_value_box(api.handleClass,handle),false);uint32_t alignment=0;
 auto size=il2cpp_class_value_size(api.handleUntrackedClass,&alignment);Require(size>0,"untracked resource handle size differs");
 Bytes untracked(size);il2cpp_field_get_value(boxed.Get(),api.handleUntrackedField,untracked.data());
 auto proxy=Call(api.untrackedAssetGet,untracked.data());
 return Inherits(proxy,"","AssetProxy")?Ref::Make(proxy,false):Ref{};
}
Ref PartRawAsset(void* part){
 auto field=Field(il2cpp_object_get_class(part),"m_assetHandle","Beyond.Resource.FAssetProxyHandle");uint32_t alignment=0;
 auto size=il2cpp_class_value_size(api.handleClass,&alignment);Require(size>0,"model part asset handle size differs");
 Bytes handle(size);il2cpp_field_get_value(part,field,handle.data());return RawAssetFromHandle(handle.data());
}
void RememberRawPrefab(const std::string& path,void* proxy,void* source){
 if(!proxy)return;auto& entries=rawPrefabsByPath[NormalizeAssetPath(path)];
 for(auto it=entries.begin();it!=entries.end();){
  auto value=it->proxy.Get();if(!value){it=entries.erase(it);continue;}
  if(value==proxy){if(source)it->source=Ref::Make(source,true);return;}++it;
 }
 entries.push_back({Ref::Make(proxy,true),Ref::Make(source,true)});
}
struct MainModelLoadScope {
 void* model;MainModelLoadScope* previous;
 static thread_local MainModelLoadScope* current;
 explicit MainModelLoadScope(void* value):model(value),previous(current){current=this;}
 ~MainModelLoadScope(){current=previous;}
 static void* Owner(void* part){
  // A new main part can be allocated after method entry. Check the actual
  // component attachment at release time, without scanning models or Renderers.
  for(auto scope=current;scope;scope=scope->previous)
   if(ReadObject(scope->model,"m_mainPart","Beyond.Gameplay.View.ComplexModelViewPart")==part)return scope->model;
  return nullptr;
 }
};
inline thread_local MainModelLoadScope* MainModelLoadScope::current=nullptr;
void RecordMainPartOwner(void* model,void* part){
 Require(Inherits(model,"Beyond.Gameplay.View","BaseModelComponent")&&
         ReadObject(model,"m_mainPart","Beyond.Gameplay.View.ComplexModelViewPart")==part,
         "reload main-part attachment differs");
 auto& live=liveParts[part];live.part=Ref::Make(part,true);live.model=Ref::Make(model,true);
 live.ownerRecorded=true;live.ownershipError.clear();
}
std::string PartCallbackType(void* basePart){
 auto type=il2cpp_field_get_type(Field(basePart,"m_loadFinishCb",nullptr));auto klass=il2cpp_class_from_type(type);
 Require(InheritsClass(klass,"System","Delegate"),"reload model load callback is not a delegate");
 Method(klass,"Invoke",{"System.Boolean","Beyond.Gameplay.View.BaseModelViewPart"},"System.Void",false);
 auto text=il2cpp_type_get_name(type);Require(text,"reload model callback type absent");std::string name=text;il2cpp_free((void*)text);return name;
}
void RecordPartLoad(void* self,void* callback){
 // OnLoadFinish clears m_loadFinishCb before the component's completion
 // chain calls PostDealLoadedModel. Capture the public delegate Target at
 // LoadModel entry, while it still identifies the actual game owner.
 try{if(RuntimeShapes::Main()){
  LivePart live;live.part=Ref::Make(self,true);live.ownerRecorded=true;
  auto previous=liveParts.find(self);
  if(previous!=liveParts.end()&&previous->second.model.handle){auto model=previous->second.model.Get();
   // CreateMainPart adds the main part before SetupData; SyncInit then calls
   // StartSyncLoad without a delegate. Keep that authoritative attachment.
   // A retired owner stays fail-closed instead of becoming a display part.
   if(!model||ReadObject(model,"m_mainPart","Beyond.Gameplay.View.ComplexModelViewPart")==self)live.model=previous->second.model;
  }
  liveParts[self]=std::move(live);
  if(callback){Require(Inherits(callback,"System","Delegate"),"reload model callback object differs");
   auto target=Ref::Make(Call(api.delegateTarget,callback),false);
   if(Inherits(target.Get(),"Beyond.Gameplay.View","BaseModelComponent"))liveParts.at(self).model=Ref::Make(target.Get(),true);
  }
 }}catch(const std::exception& e){liveParts[self].ownershipError=e.what();Log("[FULL-RELOAD-PART-GAP] reason=%s",e.what());}
}
void PartAdded(void* self,void* part,void* info){
 originalPartAdded(self,part,info);
 try{if(!RuntimeShapes::Main()||ReadObject(self,"m_mainPart","Beyond.Gameplay.View.ComplexModelViewPart")!=part)return;
  RecordMainPartOwner(self,part);
 }catch(const std::exception& e){liveParts[part].ownershipError=e.what();Log("[FULL-RELOAD-PART-GAP] reason=%s",e.what());}
}
void PartLoading(void* self,void* data,void* callback,void* info){
 PartLoadScope loading(self);RecordPartLoad(self,callback);originalPartLoading(self,data,callback,info);
}
void PartConfigured(void* self,void* data,void* info){
 // Display callers also use SetupData -> StartSyncLoad directly, without
 // LoadModel's callback. Record this real game entry before completion.
 RecordPartLoad(self,nullptr);originalPartConfigured(self,data,info);
}
void MainModelInternal(void* self,bool isSyncLoadSlow,void* callback,void* info){
 // The internal method owns the main part and writes its fields directly. It
 // does not enter BaseModelViewPart.LoadModel, so the ordinary PartLoadScope
 // would otherwise be absent when its virtual ReleaseModel runs.
 MainModelLoadScope loading(self);
 try{if(RuntimeShapes::Main()){
  auto part=ReadObject(self,"m_mainPart","Beyond.Gameplay.View.ComplexModelViewPart");
  if(part){
   RecordPartLoad(part,nullptr);
   RecordMainPartOwner(self,part);
  }
 }}catch(const std::exception& e){
  Log("[FULL-RELOAD-PART-GAP] internalMainModelLoad=%s",e.what());
 }
 // This callback is System.Action, not LoadModel's Action<bool, part> owner.
 // Forward its MethodInfo and let the original run exactly once, even on error.
 originalMainModelInternal(self,isSyncLoadSlow,callback,info);
}
#if defined(EIEM_DIAGNOSTICS)
void ProbeModelMaterials(void* root,const char* phase);
#endif
void RecordPartFinished(void* self){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::WorldRegister);
 try{if(!RuntimeShapes::Main())return;auto root=ReadObject(self,"m_model","UnityEngine.GameObject");if(!RuntimeShapes::Alive(root)){liveParts.erase(self);return;}
  auto cfg=PartConfig(self);auto path=String(ReadObject(cfg.Get(),"modelPath","System.String"));
  unsigned char persistent=0;il2cpp_field_get_value(cfg.Get(),Field(il2cpp_object_get_class(cfg.Get()),"usePersistentPool","System.Boolean"),&persistent);
  auto& live=liveParts[self];live.part=Ref::Make(self,true);live.root=Ref::Make(root,true);live.path=path;live.persistent=persistent!=0;
  ++ownerRevision;
  RuntimeShapes::RegisterModel(root);
#if defined(EIEM_DIAGNOSTICS)
  ProbeModelMaterials(root,"world-complete");
#endif
 }catch(const std::exception& e){Log("[FULL-RELOAD-PART-GAP] reason=%s",e.what());}
}
void PartFinished(void* self,void* info){
 originalPartFinished(self,info);
 RecordPartFinished(self);
}
void BasePartFinished(void* self,void* info){
 originalBasePartFinished(self,info);
 // Complex parts are recorded after their own post-processing completes.
 // Other game view parts also use the base completion lifecycle.
 if(!Inherits(self,"Beyond.Gameplay.View","ComplexModelViewPart"))RecordPartFinished(self);
}
std::vector<Ref> Components(void* root);
thread_local unsigned partReleaseDepth=0;
void ObservePartReleased(void* self,void* info,PartFinishedFn original){
 if(!RuntimeShapes::Main()){original(self,info);return;}
 bool outer=partReleaseDepth++==0;
 struct ReleaseDepthScope{~ReleaseDepthScope(){--partReleaseDepth;}} releaseDepth;
 if(!outer){original(self,info);return;}
 RuntimeMaterials::ReleaseScope materialRelease;
 std::vector<Ref> renderers;
 bool incoming=PartLoadScope::Contains(self);
 try{if(RuntimeShapes::Main())if(auto model=MainModelLoadScope::Owner(self)){
  RecordMainPartOwner(model,self);incoming=true;
 }}catch(const std::exception& e){Log("[FULL-RELOAD-PART-GAP] internalMainPartRelease=%s",e.what());}
 void* releasedRoot=nullptr;
 try{
  releasedRoot=ReadObject(self,"m_model","UnityEngine.GameObject");
  if(RuntimeShapes::Alive(releasedRoot)&&!RuntimeShapes::bound.empty())renderers=Components(releasedRoot);
 }catch(const std::exception& e){Log("[FULL-RELOAD-PART-GAP] releaseControlRegistration=%s",e.what());}
 try{if(releasedRoot)EffectDebug::OwnerReleasing(releasedRoot);}
 catch(const std::exception& e){Log("[EFFECT-NATIVE-CLEANUP-GAP] partRelease=%s",e.what());}
 if(releasedRoot){RuntimeStage::OwnerReleasing(releasedRoot);RuntimeAttachments::OwnerReleasing(releasedRoot);ForgetHelperModels(releasedRoot);}
 original(self,info);
 // ReleaseModel can return a still-alive root to the game's path pool.
 // It is no longer a live owner; native captures retain their own snapshots.
 for(const auto& renderer:renderers)RuntimeShapes::RetireRenderer(renderer.Get());
 auto live=liveParts.find(self);
 if(incoming&&live!=liveParts.end()){
  // LoadModel releases the old root before starting its replacement. Keep
  // the incoming load's owner, but retire every reference to the old root.
  live->second.root={};live->second.path.clear();live->second.persistent=false;
 }else liveParts.erase(self);
 ++ownerRevision;
}
void PartReleased(void* self,void* info){ObservePartReleased(self,info,originalPartReleased);}
void ComplexPartReleased(void* self,void* info){ObservePartReleased(self,info,originalComplexPartReleased);}
std::vector<Ref> Components(void* root);
#include "eiem_entry_ui_models.h"
#include "eiem_entry_ui_weapon_dependencies.h"
bool RootContains(void* parentRoot,void* childRoot){
 if(parentRoot==childRoot)return true;if(!RuntimeShapes::Alive(parentRoot)||!RuntimeShapes::Alive(childRoot))return false;
 auto parent=Ref::Make(Call(api.goTransform,parentRoot),false),child=Ref::Make(Call(api.goTransform,childRoot),false);
 void* args[]={parent.Get()};return RuntimeShapes::Scalar<unsigned char>(api.isChild,child.Get(),args)!=0;
}
void ForgetHelperModels(void* root){
 if(!root||liveHelperModels.empty())return;
 for(auto it=liveHelperModels.begin();it!=liveHelperModels.end();)if(!RuntimeShapes::Alive(it->second.root.Get())||RootContains(root,it->second.root.Get()))it=liveHelperModels.erase(it);else ++it;
}
void ReleaseHelperRoot(void* root){
 for(const auto& p:liveParts)if(p.second.root.Get()&&RootContains(p.second.root.Get(),root))return;
 for(const auto& p:liveUIModels)if(RootContains(p.second.root.Get(),root))return;
 for(const auto& p:liveHelperModels)if(p.second.root.Get()==root)return;
 RuntimeStage::OwnerReleasing(root);EffectDebug::OwnerReleasing(root);RuntimeAttachments::OwnerReleasing(root);
 if(RuntimeShapes::Alive(root)&&!RuntimeShapes::bound.empty())for(const auto& r:Components(root))RuntimeShapes::RetireRenderer(r.Get());
}
void* CurrentRoot(const Owner& owner){return owner.uiModel?owner.uiLoadedRoot.Get():owner.viewPart?ReadObject(owner.component.Get(),"m_model","UnityEngine.GameObject"):Call(api.getModel,owner.component.Get());}
void RemoveOwner(const Owner& owner){if(owner.uiModel){auto root=CurrentRoot(owner);if(root&&UIOwns(owner.component.Get(),root)){void* args[]={root};Call(api.uiUnload,owner.component.Get(),args);}owner.uiLoadedRoot={};return;}
 auto component=owner.component.Get();auto method=owner.viewPart?il2cpp_object_get_virtual_method(component,api.partRelease):api.remove;
 Require(method,"reload actual model part release override unavailable");Call(method,component);}
void LoadOwner(const Owner& owner){if(owner.uiModel){FinishUIModel(owner);}else if(owner.viewPart){
 Require(owner.config.Get(),"display part config snapshot absent");void* args[]={il2cpp_object_unbox(owner.config.Get())};Call(api.partSetup,owner.component.Get(),args);
 Require(RuntimeShapes::Scalar<unsigned char>(api.partLoad,owner.component.Get())!=0,"display part synchronous load failed");
 }else Call(api.loadModel,owner.component.Get());}
NativeEnum Enum(void* klass,const char* name){
 Require(klass,"reload enum class absent");std::string underlying,enumType;void* literal=nullptr;
 auto enumName=il2cpp_type_get_name(il2cpp_class_get_type(klass));if(enumName){enumType=enumName;il2cpp_free((void*)enumName);}
 Require(!enumType.empty(),"reload enum identity absent");
 void* it=nullptr;while(auto f=il2cpp_class_get_fields(klass,&it)){auto n=il2cpp_field_get_name(f);if(!n)continue;
  if(!strcmp(n,"value__")){Require(!(il2cpp_field_get_flags(f)&0x10),"reload enum underlying field unexpectedly static");auto t=il2cpp_type_get_name(il2cpp_field_get_type(f));if(t){underlying=t;il2cpp_free((void*)t);}}
  if(!strcmp(n,name)){Require((il2cpp_field_get_flags(f)&0x50)==0x50,"reload enum member is not literal/static");
   auto t=il2cpp_type_get_name(il2cpp_field_get_type(f));bool correct=t&&enumType==t;if(t)il2cpp_free((void*)t);
   Require(correct&&!literal,"reload enum literal type/identity differs");literal=f;}
 }
 const std::map<std::string,size_t> widths={{"System.Byte",1},{"System.SByte",1},{"System.Int16",2},{"System.UInt16",2},{"System.Int32",4},{"System.UInt32",4},{"System.Int64",8},{"System.UInt64",8}};
 auto expected=widths.find(underlying);Require(expected!=widths.end(),"reload enum unsupported underlying type: "+enumType+"/"+underlying);
 uint32_t alignment=0;auto width=il2cpp_class_value_size(klass,&alignment);
 Require(width==int(expected->second),"reload enum metadata/value width differs: "+enumType+"/"+underlying+"/"+std::to_string(width));
 Require(literal,"reload enum literal absent: "+enumType+"/"+name);
 NativeEnum result;result.width=expected->second;il2cpp_field_static_get_value(literal,result.Data());
 Log("[FULL-RELOAD-ENUM] type=%s underlying=%s bytes=%zu literal=%s bits=%016llX",enumType.c_str(),underlying.c_str(),result.width,name,(unsigned long long)result.bits);return result;
}
std::vector<Ref> Components(void* root){unsigned char inactive=1;void* args[]={rendererType.Get(),&inactive};auto array=Ref::Make(Call(api.components,root,args),false);size_t count=0;
 Require(ArrayLength(array.Get(),&count),"reload Renderer discovery coverage/limit");std::vector<Ref> values;values.reserve(count);
 for(auto value:ReferenceArray(array.Get(),count))values.push_back(Ref::Make(value,false));return values;}
struct ShaderState {std::string name;int supported=-1,passes=-1;bool valid=false;};
ShaderState MaterialShader(void* material,const char* phase=nullptr){
 auto shader=Ref::Make(Call(api.shader,material),false);ShaderState result;
 result.valid=RuntimeShapes::Alive(shader.Get());
 if(result.valid){result.name=String(Call(RuntimeShapes::api.name,shader.Get()));
  if(api.shaderSupported)result.supported=RuntimeShapes::Scalar<unsigned char>(api.shaderSupported,shader.Get())?1:0;
  if(api.materialPassCount)result.passes=RuntimeShapes::Scalar<int>(api.materialPassCount,material);
  result.valid=result.name!="Hidden/InternalErrorShader"&&result.supported!=0&&result.passes!=0;
 }
#if defined(EIEM_DIAGNOSTICS)
 if(phase){std::string keywords;
  if(api.materialKeywords){auto array=Ref::Make(Call(api.materialKeywords,material),false);for(auto keyword:ReferenceArray(array.Get())){if(!keywords.empty())keywords+=',';keywords+=String(keyword);}}
  Log("[DEBUG-material-shader] phase=%s material=%s materialId=%d shader=%s shaderId=%d supported=%d passes=%d keywords=%s",phase,String(Call(RuntimeShapes::api.name,material)).c_str(),Id(material),result.name.c_str(),shader.Get()?Id(shader.Get()):0,result.supported,result.passes,keywords.c_str());
 }
#else
 (void)phase;
#endif
 return result;
}
#if defined(EIEM_DIAGNOSTICS)
void ProbeModelMaterials(void* root,const char* phase){
 if(!api.shaderSupported||!api.materials||RuntimeControls::specs.empty())return;
 std::set<int> seen;std::set<std::string> missing;
 for(const auto& value:Components(root)){auto renderer=value.Get(),mesh=RuntimeShapes::SourceMesh(renderer);
  if(!RuntimeShapes::Alive(mesh)||!RuntimeControls::specs.count(String(Call(RuntimeShapes::api.name,mesh))))continue;
  auto array=Ref::Make(Call(api.materials,renderer),false);
  auto materials=ReferenceArray(array.Get());bool absent=materials.empty();for(auto material:materials){if(!RuntimeShapes::Alive(material)){absent=true;continue;}if(seen.insert(Id(material)).second)MaterialShader(material,phase);}
  if(absent){auto marker=String(Call(RuntimeShapes::api.name,mesh));if(missing.insert(marker).second)Log("[DEBUG-material-shader] phase=%s marker=%s materialNull=1 slots=%zu",phase,marker.c_str(),materials.size());}
 }
}
#endif
std::map<std::string,std::pair<unsigned,int>> MeshProfile(void* root) {
 std::map<std::string,std::pair<unsigned,int>> profile,authored;
 size_t ordinal=0;
 for(const auto& rendererRef:Components(root)){auto renderer=rendererRef.Get();auto meshRef=Ref::Make(RuntimeShapes::SourceMesh(renderer),false);auto mesh=meshRef.Get();
  // Public traversal order and native instance IDs also cover vanilla owners.
  // Names cannot establish identity when adding the first or removing a Mod.
  profile.emplace("renderer/"+std::to_string(ordinal++),std::make_pair(1u,RuntimeShapes::Alive(mesh)?Id(mesh):0));
  if(RuntimeShapes::Alive(mesh)){auto marker=String(Call(RuntimeShapes::api.name,mesh));if(RuntimeControls::specs.count(marker)){
   auto& value=authored[marker];++value.first;auto id=Id(mesh);Require(!value.second||value.second==id,"reload source Mesh marker aliases two native Meshes");value.second=id;
  }}
 }
 // Authored provenance scopes rollback to the model assets already controlled
 // by EFF, excluding mounted game attachments. A vanilla owner has no such
 // provenance and uses its full public Mesh profile after consumers rebind.
 return authored.empty()?profile:authored;
}
struct BoneHierarchy {
 Ref root;std::map<void*,Ref> nodes;std::map<void*,void*> parents;std::map<void*,std::string> names;
 explicit BoneHierarchy(void* gameObject):root(Ref::Make(Call(api.goTransform,gameObject),false)){
  Require(RuntimeShapes::Alive(root.Get()),"reload prefab root Transform absent");Hold(root.Get());
 }
 void Hold(void* node){if(nodes.count(node))return;
  Require(RuntimeShapes::Alive(node),"reload bone hierarchy Transform retired");nodes.emplace(node,Ref::Make(node,false));}
 void* Parent(void* node){Hold(node);auto found=parents.find(node);if(found!=parents.end())return found->second;
  auto parent=Call(api.parent,node);if(parent)Hold(parent);parents.emplace(node,parent);return parent;}
 const std::string& Name(void* node){Hold(node);auto found=names.find(node);if(found==names.end()){
   auto name=String(Call(RuntimeShapes::api.name,node));Require(!name.empty()&&name.find('/')==std::string::npos,"reload ambiguous bone path component");found=names.emplace(node,std::move(name)).first;
  }return found->second;}
 std::vector<void*> Chain(void* node){std::vector<void*> chain;std::set<void*> seen;
  for(auto current=node;current;current=Parent(current)){Hold(current);Require(seen.insert(current).second,"reload native bone hierarchy cycle/depth");
   chain.push_back(current);if(current==root.Get())return chain;}
  throw std::runtime_error("reload bone/Renderer Transform outside owning prefab root");
 }
 std::string Relative(const std::vector<void*>& chain,void* anchor){auto at=std::find(chain.begin(),chain.end(),anchor);
  Require(at!=chain.end(),"reload bone is outside candidate skeleton anchor");std::string path;
  while(at!=chain.begin()){--at;if(!path.empty())path+='/';path+=Name(*at);}return path;
 }
 void Verify(void* renderer,const std::vector<void*>& bones,void* rootBone,const EiemResourceReloadPlan::Part& part){
  Require(bones.size()==part.bones.size()&&!bones.empty(),"reload native bone slot coverage differs");
  Require(std::set<void*>(bones.begin(),bones.end()).size()==bones.size(),"reload duplicate bone slot differs: "+part.id);
  auto owner=Ref::Make(Call(RuntimeShapes::api.transform,renderer),false);auto ownerChain=Chain(owner.Get()),rootChain=Chain(rootBone);
  std::vector<std::vector<void*>> chains;for(auto bone:bones)chains.push_back(Chain(bone));
  size_t matches=0;std::string mismatch;
  for(auto anchor:rootChain){if(std::find(ownerChain.begin(),ownerChain.end(),anchor)==ownerChain.end())continue;
   bool correct=true;for(size_t i=0;i<chains.size();++i){
    if(std::find(chains[i].begin(),chains[i].end(),anchor)==chains[i].end()){correct=false;break;}
    auto actual=Relative(chains[i],anchor);if(actual!=part.bones[i]){correct=false;
     if(mismatch.empty())mismatch=" slot="+std::to_string(i)+" expected="+part.bones[i]+" actual="+actual;break;}
   }if(correct)++matches;
  }
  Require(matches==1,"reload per-Mesh bone paths require one unique owning hierarchy anchor: "+part.id+mismatch);
 }
};
// The offline descriptor is an address map, not just a list of marker names.
// Verify those addresses against the GameObject created by Unity before any
// live owner is touched. This also checks 0/1/N Renderer expansion and the
// exact per-Mesh bone slot order in the candidate prefab.
struct AssemblyTree {
 Ref root;std::map<std::string,Ref> nodes;std::set<void*> seen;
 explicit AssemblyTree(void* gameObject):root(Ref::Make(Call(api.goTransform,gameObject),false)){
  Require(RuntimeShapes::Alive(root.Get()),"reload assembly root Transform absent");Index(root.Get(),"",0);
 }
 void Index(void* node,const std::string& path,unsigned depth){
  Require(seen.insert(node).second,"reload assembly hierarchy cycle/limit");
  Require(nodes.emplace(path,Ref::Make(node,false)).second,"reload assembly duplicate address");
  int count=RuntimeShapes::Scalar<int>(api.childCount,node);Require(count>=0,"reload assembly child extent");
  std::map<std::string,unsigned> ordinals;
  for(int i=0;i<count;++i){void* args[]={&i};auto child=Call(api.getChild,node,args);
   Require(RuntimeShapes::Alive(child),"reload assembly child retired");
   auto name=String(Call(RuntimeShapes::api.name,child));
   Index(child,path+EiemRenderAssemblyDescription::Segment(name,ordinals[name]++),depth+1);
  }
 }
 void* At(const std::string& path)const{auto it=nodes.find(path);Require(it!=nodes.end(),"reload assembly address absent: "+path);return it->second.Get();}
 void* Renderer(const EiemRenderAssemblyDescription::Address& address)const{
  auto go=Call(api.componentGo,At(address.path));void* args[]={rendererType.Get()};
  auto list=Ref::Make(Call(api.directComponents,go,args),false);auto values=ReferenceArray(list.Get());
  values.erase(std::remove_if(values.begin(),values.end(),[](void* r){return !RuntimeShapes::RendererKind(r);}),values.end());
  std::stable_partition(values.begin(),values.end(),[](void* r){return RuntimeShapes::RendererKind(r)==137;});
  Require(address.component<values.size(),"reload assembly Renderer component ordinal absent: "+address.path);
  return values[address.component];
 }
};
void VerifyAssemblyPrefab(void* gameObject,const EiemResourceReloadPlan::Root& expected){
 AssemblyTree tree(gameObject);size_t checked=0;
 for(const auto& source:expected.Assembly().sources){
  Require(RuntimeShapes::Alive(tree.Renderer(source.renderer)),"reload assembly native Renderer anchor absent");
  for(const auto& target:source.targets){auto renderer=tree.Renderer(target.renderer);
   Require(RuntimeShapes::Alive(renderer),"reload assembly target Renderer absent");
   auto mesh=RuntimeShapes::SourceMesh(renderer);
   if(!target.marker.empty())Require(RuntimeShapes::Alive(mesh)&&String(Call(RuntimeShapes::api.name,mesh))==target.marker,"reload assembly target Mesh marker differs: "+target.marker);
   if(RuntimeShapes::RendererKind(renderer)==23){Require(target.Bones().empty()&&!target.hasRoot&&!target.hasSkin,"reload static assembly contains skinning bindings");}
   else {auto actual=Ref::Make(Call(RuntimeShapes::api.bones,renderer),false);
   auto bones=ReferenceArray(actual.Get(),target.Bones().size());
   for(size_t i=0;i<bones.size();++i)Require(bones[i]==tree.At(target.Bones()[i]),"reload assembly bone slot address differs: "+target.marker+"/"+std::to_string(i));
   auto check=[&](void* method,const std::string& path,bool present,const char* name){auto value=Call(method,renderer);
    Require(value==(present?tree.At(path):nullptr),std::string("reload assembly ")+name+" address differs: "+target.marker);
   };
   check(RuntimeShapes::api.rootBone,target.root,target.hasRoot,"rootBone");
   if(RuntimeShapes::api.skinningRoot)check(RuntimeShapes::api.skinningRoot,target.skin,target.hasSkin,"skinningRoot");
   }
   ++checked;
  }
 }
 Log("[FULL-RELOAD-ASSEMBLY] prefabId=%d nativeSources=%zu targetRenderers=%zu addressAndBoneSlotsVerified=1",Id(gameObject),expected.Assembly().sources.size(),checked);
}
struct VerifyWalk {
 Ref root;const Plan& plan;const EiemResourceReloadPlan::Root& expectedRoot;bool live;
 std::map<std::string,unsigned> found;std::set<int> materialChecks;std::vector<Ref> renderers;BoneHierarchy hierarchy;size_t cursor=0,checked=0,textureChecks=0;
 VerifyWalk(void* value,const Plan& p,const EiemResourceReloadPlan::Root& expected,bool isLive=false):root(Ref::Make(value,false)),plan(p),expectedRoot(expected),live(isLive),renderers(Components(value)),hierarchy(value){}
 bool Step(){
 if(cursor==renderers.size()){
  Require((checked>0 || plan.composed&&expectedRoot.markers.empty())&&found==expectedRoot.markers,"reload native prefab Renderer coverage differs from serialized root");
  if(!expectedRoot.Assembly().sources.empty())VerifyAssemblyPrefab(root.Get(),expectedRoot);
  else Log("[FULL-RELOAD-ASSEMBLY] markerCoverageVerified=1 perMeshBonesVerified=1 serializedAddressMapAvailable=0");
  Log("[FULL-RELOAD-PREFAB] prefab=%p nativeId=%d renderers=%zu authored=%zu textureProperties=%zu perMeshBonesVerified=1 nativeShapesPreserved=1",root.Get(),Id(root.Get()),renderers.size(),checked,textureChecks);return true;
 }
 auto renderer=renderers.at(cursor++).Get();auto meshRef=Ref::Make(RuntimeShapes::SourceMesh(renderer),false);auto mesh=meshRef.Get();if(!RuntimeShapes::Alive(mesh))return false;
  auto marker=String(Call(RuntimeShapes::api.name,mesh));auto spec=plan.parts.find(marker);if(spec==plan.parts.end())return false;
  const auto& p=spec->second;++found[marker];++checked;
  Require(RuntimeShapes::Scalar<int>(RuntimeShapes::api.vertexCount,mesh)==int(p.vertices),"reload native vertex count differs: "+p.id);
  Require(RuntimeShapes::Scalar<int>(RuntimeShapes::api.shapeCount,mesh)==int(p.shapes.size()),"reload native shape count differs: "+p.id);
  for(size_t i=0;i<p.shapes.size();++i){int index=int(i);void* args[]={&index};Require(String(Call(RuntimeShapes::api.shapeName,mesh,args))==p.shapes[i],"reload shape channel order differs");}
  if(RuntimeShapes::RendererKind(renderer)==23){
    Require(p.bones.empty()&&p.shapes.empty(),"reload static part contains skinning/shape bindings");
    auto bindposes=Ref::Make(Call(RuntimeShapes::api.bindPoses,mesh),false);size_t count=0;
    Require(ArrayLength(bindposes.Get(),&count)&&count==0,"reload static Mesh contains bindposes");
  }else {auto array=Ref::Make(Call(RuntimeShapes::api.bones,renderer),false);auto bones=ReferenceArray(array.Get(),p.bones.size());
  auto bindposes=Call(RuntimeShapes::api.bindPoses,mesh);size_t count=0;Require(ArrayLength(bindposes,&count)&&count==bones.size(),"reload bone/bindpose counts differ");
  auto rootBone=Ref::Make(Call(RuntimeShapes::api.rootBone,renderer),false);Require(RuntimeShapes::Alive(rootBone.Get()),"reload root bone absent");
  // New artifacts describe the actual prefab binding resolved offline from
  // its native Mesh hashes. Author paths can differ in other consumers of
  // that Mesh. VerifyAssemblyPrefab checks the exact Transform in every slot.
  if(expectedRoot.Assembly().sources.empty())hierarchy.Verify(renderer,bones,rootBone.Get(),p);
  else Require(std::set<void*>(bones.begin(),bones.end()).size()==bones.size(),"reload duplicate bone slot differs: "+p.id);
  }
  auto mats=Ref::Make(Call(api.materials,renderer),false);auto material=ReferenceArray(mats.Get(),1).front();const auto& expected=plan.materials.at(p.material);
  auto materialName=RuntimeShapes::Alive(material)?String(Call(RuntimeShapes::api.name,material)):"";
  Require(RuntimeShapes::Alive(material)&&(materialName==expected.name||(live&&materialName==expected.name+" (Instance)")),"reload Material absent or wrong");
  if(materialChecks.insert(Id(material)).second){auto shader=MaterialShader(material,api.shaderSupported?"candidate":nullptr);Require(shader.valid,"reload Material Shader unavailable/unsupported: "+p.id+" shader="+shader.name+" supported="+std::to_string(shader.supported)+" passes="+std::to_string(shader.passes));}
  for(const auto& slot:expected.slots){auto property=Ref::Make(il2cpp_string_new(slot.property.c_str()),false);void* args[]={property.Get()};auto tex=Call(api.texture,material,args);
   if(!slot.nonnull){Require(!RuntimeShapes::Alive(tex),"reload null Texture override differs");continue;}
   Require(RuntimeShapes::Alive(tex),"reload shared/custom Texture missing: "+p.id+"/"+slot.property);
   if(slot.local){Require(String(Call(RuntimeShapes::api.name,tex))==slot.texture.name,"reload original/custom Texture selection differs: "+p.id+"/"+slot.property);
    Require(RuntimeShapes::Scalar<int>(api.width,tex)==slot.texture.width&&RuntimeShapes::Scalar<int>(api.height,tex)==slot.texture.height&&RuntimeShapes::Scalar<int>(api.mips,tex)==slot.texture.mips,"reload native Texture dimensions/mips differ");}
   ++textureChecks;
  }
 return false;
 }
};
void VerifyPrefab(void* root,const Plan& plan,const EiemResourceReloadPlan::Root& expectedRoot,bool live=false){
 VerifyWalk walk(root,plan,expectedRoot,live);while(!walk.Step()){}
}
struct SourceReadScope {bool previous=readingSource;SourceReadScope(){readingSource=true;}~SourceReadScope(){readingSource=previous;}};
Lease LeaseObserved(const std::string& path,void* source){
 auto it=sourceLeases.find(path);if(it!=sourceLeases.end()&&RuntimeShapes::Alive(it->second.source.Get()))return it->second;
 // This is a lease of the prefab the game has just returned, not a request
 // for unvisited roots. Its existing ResourceManager cache owns dependencies.
 SourceReadScope scope;Lease l;l.pathHash=Path(path);void* args[]={Self(l.pathHash,api.pathClass),prefabType.Get(),api.rootCategory.Data(),api.priority.Data()};
 l.handle=Ref::Make(Call(api.load,nullptr,args),false);Require(l.handle.Get(),"observed prefab dependency lease null");
 l.done=RuntimeShapes::Scalar<unsigned char>(api.done,Self(l.handle,api.handleClass))!=0;l.source=Ref::Make(source,false);l.shared=true;sourceLeases[path]=l;return l;
}
void PruneRoutes(Routes& next){
 next.erase(std::remove_if(next.begin(),next.end(),[](const auto& r){return !RuntimeShapes::Alive(r.source.Get())||Id(r.source.Get())!=r.sourceId;}),next.end());
}
void RetargetRoutes(Routes& next,const std::string& assetPath,void* source,const Ref& candidate){
 auto path=NormalizeAssetPath(assetPath);auto candidateId=Id(candidate.Get());std::map<void*,Ref> cached;
 for(auto& route:next)if(route.path==path){
  // A game cache can retain either an original AssetProxy or a prefab we
  // returned in an earlier generation. Both must follow this exact root.
  if(route.candidate.Get()!=candidate.Get()&&RuntimeShapes::Alive(route.candidate.Get())&&Id(route.candidate.Get())==route.candidateId)cached.emplace(route.candidate.Get(),route.candidate);
  route.candidate=candidate;route.candidateId=candidateId;
 }
 auto add=[&](void* object){
  if(object==candidate.Get())return;
  auto id=Id(object);auto found=std::find_if(next.begin(),next.end(),[&](const auto& r){return r.source.Get()==object;});
  Require(found==next.end()||found->path==path,"one prefab source is registered for different resource paths");
  // Historical sources are weak: routing must not keep every old Mesh and
  // Texture alive. The game/source leases own sources; this generation owns
  // only the current candidate.
  Route route{Ref::Make(object,true),candidate,id,candidateId,path};
  if(found==next.end())next.push_back(std::move(route));else *found=std::move(route);
 };
 add(source);for(const auto& old:cached)add(old.first);
}
void RouteObserved(Attempt& a,size_t index,void* source){
 auto& asset=a.assets.at(index);Require(RuntimeShapes::Alive(source)&&RuntimeShapes::Alive(asset.prefab.Get()),"observed prefab source/candidate retired");
 if(source==asset.prefab.Get())return;
 auto current=std::atomic_load(&routes);auto found=std::find_if(current->begin(),current->end(),[&](const auto& r){return r.source.Get()==source;});
 if(found!=current->end()&&found->sourceId==Id(source)&&found->candidate.Get()==asset.prefab.Get()&&found->candidateId==Id(asset.prefab.Get()))return;
 auto next=std::make_shared<Routes>(*current);PruneRoutes(*next);RetargetRoutes(*next,a.prepared->plan->roots.at(index).path,source,asset.prefab);
 StoreRoutes(std::shared_ptr<const Routes>(next));++ownerRevision;
}
void EnsureObservedBundles(Attempt& a,size_t root);
void* CandidateForObserved(Attempt& a,size_t index,void* source){
 const auto& expected=a.prepared->plan->roots.at(index);auto& asset=a.assets.at(index);
 if(!RuntimeShapes::Alive(asset.prefab.Get())){
  auto lease=LeaseObserved(expected.path,source);a.leases.at(index)=lease;
  EnsureObservedBundles(a,index);
  auto label=Ref::Make(il2cpp_string_new(expected.path.c_str()),false);void* args[]={label.Get(),prefabType.Get()};
  auto candidate=Ref::Make(Call(api.assetSync,a.bundles.at(expected.input).object.Get(),args),false);
  Require(RuntimeShapes::Alive(candidate.Get()),"observed candidate prefab absent");VerifyPrefab(candidate.Get(),*a.prepared->plan,expected);
  asset.prefab=std::move(candidate);asset.done=true;
  Log("[FULL-RELOAD-LAZY-PREFAB] path=%s existingGameRequest=1 offlineTarget=1",expected.path.c_str());
 }
 RouteObserved(a,index,source);return asset.prefab.Get();
}
void* RouteProxySource(void* source){
 if(source==proxyOriginalSource&&EffectDebug::IsReplacementPrefab(proxySource)&&RuntimeShapes::Alive(proxySource))return proxySource;
 if(source!=proxySource)return source;
 if(EffectDebug::IsReplacementPrefab(source))return source;
 auto current=std::atomic_load(&activeNative);if(!current||current->phase!=Phase::Passed)return source;
 auto root=current->prepared->rootHashes.find(proxyPathHash);if(root==current->prepared->rootHashes.end())return source;
 return CandidateForObserved(*current,root->second,source);
}
void ProxyPreload(void* self,bool asynchronous,void* info){
 // The game's prefab proxy reads its AssetProxy directly; IL2CPP may inline
 // FAssetProxyHandle.Get. Scope the actual sync/async instantiate entry too.
 struct Scope {bool prior=proxyContext;uint64_t hash=proxyPathHash;void* source=proxySource,*original=proxyOriginalSource;std::string path=proxyLogicalPath;Ref held,originalHeld,uiCandidate=proxyUIOverride;~Scope(){proxyContext=prior;proxyPathHash=hash;proxySource=source;proxyOriginalSource=original;proxyLogicalPath=std::move(path);proxyUIOverride=uiCandidate;}}scope;
 proxyContext=false;proxyUIOverride={};proxyLogicalPath.clear();proxyOriginalSource=nullptr;
 try{auto asset=Call(api.proxyAsset,self);if(Inherits(asset,"","AssetProxy")){// Read the game's unmodified source here. Calling the hooked method returns
   // the replacement and loses the original identity needed by this proxy's
   // create-before-initialize route.
   auto source=originalProxyGet?originalProxyGet(asset):Call(api.proxyGet,asset);
   if(Inherits(source,"UnityEngine","GameObject")&&RuntimeShapes::Alive(source)){auto path=ProxyLogicalPath(asset);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
      DemandLoadingProbe::ObserveNativeMeshSource(source,path);
#endif
     if(!path.empty()){
     auto before=source;source=EffectDebug::RouteReplacement(path,source);proxyOriginalSource=before;if(before!=source)scope.originalHeld=Ref::Make(before,false);
     }
     scope.held=Ref::Make(source,false);proxySource=source;proxyLogicalPath=path;proxyPathHash=RuntimeShapes::Scalar<uint64_t>(api.proxyHash,asset);
     RememberPrefabProxy(proxyPathHash,self,source);
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
    PrefabAdaptationProbe::ObserveProxy(source,proxyPathHash,asset);
#endif
#if defined(EIEM_MESH_TARGET_PROBE)
    MeshTargetProbe::ObserveProxy(source,proxyPathHash,asset);
#endif
    proxyContext=true;proxyUIOverride=CandidateUIProxy(self,proxyPathHash);}}}
 catch(const std::exception& e){proxyContext=false;Log("[FULL-RELOAD-PROXY-GAP] reason=%s gameFlowPreserved=1",e.what());}
 originalProxyPreload(self,asynchronous,info);
}
void* ResourceGet(void* self,void* info){
 auto source=originalResourceGet(self,info);if(readingSource||!enabled||!RuntimeShapes::Main()||!source)return source;
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
 PrefabAdaptationProbe::ObserveHandle(self,source);
#endif
#if defined(EIEM_MESH_TARGET_PROBE)
 MeshTargetProbe::ObserveHandle(self,source);
#endif
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::Prefab);
 try{
  // Exact resource path comes from the game's existing handle. Check GameObject type FIRST so
  // Texture/Audio/Material/Config fetches pay zero IL2CPP handlePath calls or string allocations.
  if(!Inherits(source,"UnityEngine","GameObject"))return source;
  auto path=NormalizeAssetPath(String(Call(api.handlePath,self)));
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
   DemandLoadingProbe::ObserveNativeMeshSource(source,path);
#endif
  auto current=std::atomic_load(&activeNative);
  auto rules=std::atomic_load(&resourceRules);const Plan* plan=current?current->prepared->plan.get():rules?rules->plan.get():nullptr;
  const bool planned=plan&&FindRoot(*plan,path);
  Ref raw;if(planned||ControlledCloneSource(source)){
    raw=RawAssetFromHandle(self);if(raw.Get())RememberRawPrefab(path,raw.Get(),source);
  }
  source=EffectDebug::RouteReplacement(path,source);
  if(!planned)return source;
  performance.hit=true;
  // The same handle also returns already-instantiated GameObjects. Route
  // raw AssetProxy prefabs only; an instance handle must keep its instance.
  if(!raw.Get())return source;
  auto observed=observedPrefabs.find(path);if(observed==observedPrefabs.end()||observed->second.Get()!=source){observedPrefabs[path]=Ref::Make(source,true);++ownerRevision;}
  if(rebuilding)return Routed(source,"resource-handle");
  if(!current||current->phase!=Phase::Passed)return source;
  auto expected=FindRoot(*current->prepared->plan,path);return CandidateForObserved(*current,size_t(expected-current->prepared->plan->roots.data()),source);
 }catch(const std::exception& e){Log("[FULL-RELOAD-RESOURCE-GAP] reason=%s gameResourcePreserved=1",e.what());return source;}
}
// Disk worker: prepares and validates candidates without any Unity calls.
bool AuthorMatches(const Package& package){
 if(!std::filesystem::is_regular_file(package.root/"mod.ini"))return false;
 auto ini=EiemDirectory::Read(package.root/"mod.ini");
 if(Sha(ini.data(),ini.size())!=package.iniHash)return false;
 for(const auto& resource:package.resources){auto path=package.root/std::filesystem::u8path(resource.first);if(!std::filesystem::is_regular_file(path))return false;auto bytes=EiemDirectory::Read(path);
  if(bytes.size()!=resource.second->bytes.size()||EiemResourceReloadPlan::Hash(bytes)!=EiemResourceReloadPlan::Hash(resource.second->bytes))return false;
 }return true;
}
bool AuthorMatches(const std::vector<Package>& packages){
 if(!InstalledAuthorsMatch(packages))return false;
 for(const auto& p:packages)if(!AuthorMatches(p))return false;return true;
}
std::map<std::filesystem::path,InputFileStamp> AuthorFiles(const Package& package){
 std::map<std::filesystem::path,InputFileStamp> files;files.emplace(package.root/"mod.ini",FileStamp(package.root/"mod.ini"));
 for(const auto& resource:package.resources){auto path=package.root/std::filesystem::u8path(resource.first);files.emplace(path,FileStamp(path));}return files;
}
std::map<std::filesystem::path,InputFileStamp> AuthorFiles(const std::vector<Package>& packages){
 std::map<std::filesystem::path,InputFileStamp> result;for(const auto& p:packages){auto files=AuthorFiles(p);result.merge(files);}return result;
}
bool AuthorFilesUnchanged(const std::map<std::filesystem::path,InputFileStamp>& files){for(const auto& file:files)if(!std::filesystem::is_regular_file(file.first)||!SameStamp(FileStamp(file.first),file.second))return false;return true;}
bool AuthorFilesUnchanged(const Prepared& p){return (!p.graph||InstalledAuthorsMatch(*p.graph))&&AuthorFilesUnchanged(p.authorFiles);}
RuntimeControls::State CompiledControls(const std::shared_ptr<const std::vector<Package>>& graph,const Plan& plan,const EiemGlobalConfig& config){
 Require(bool(graph),"offline control graph unavailable");RuntimeControls::State state;state.graph=graph;
 std::map<std::string,std::pair<const Package*,std::string>> owners;
 for(const auto& package:*graph){
  auto validateKey=[&](const EiemKeyChord& key){Require(!key.vk||(key.vk!=config.reload.vk&&key.vk!=config.gui.vk),"Mod shortcut overlaps a global shortcut: "+package.id);};for(const auto& key:package.bindings)validateKey(key.key);for(const auto& clip:package.shapeAnimations)validateKey(clip.second.key);if(package.program)for(const auto& event:package.program->events){validateKey(event.key);state.held[package.id+"/"+event.id]=RuntimeControls::Down(event.key);}
  state.variables[package.id]=package.defaults;state.keys[package.id]=package.bindings;
  RuntimeControls::InitPackageStageDefaults(state,package);
  state.keySwitchEnabled[package.id]=RuntimeControls::keySettings.Preview(package);
  if(!package.customGui.script.empty())state.customGuiEnabled[package.id]=RuntimeControls::keySettings.Preview(package,true);
  RuntimeControls::PrepareAnimations(state,package);
  for(const auto& part:package.parts)Require(owners.emplace(plan.composed?EiemComposedPackage::Name(package.id,part.first):part.first,std::make_pair(&package,part.first)).second,"compiled part owner collision");
 }
 // Provenance markers were already computed by the compiler. Do not hash the
 // same Mesh payload again for each LOD on every F10 control preparation.
 for(const auto& row:plan.parts){const auto& expected=row.second;auto owner=owners.at(expected.id);const auto& package=*owner.first;const auto& part=package.parts.at(owner.second);const auto& mesh=package.meshes.at(part.mesh);
  Require(expected.marker==row.first&&expected.vertices==mesh.vertices&&expected.bones==mesh.bones&&expected.shapes==mesh.shapes&&(plan.composed||expected.material==part.material),"offline controls/part descriptor differs");
  RuntimeControls::Spec spec{package.id,owner.second,expected.marker,mesh.resource,mesh.vertices,mesh.shapes,part.shapes,part.visible};
  spec.material=part.material;spec.skeleton=mesh.skeleton;
  Require(state.specs.emplace(spec.marker,std::move(spec)).second,"offline control provenance collision");
 }RuntimeControls::PreviewPreferences(state);RuntimeControls::PreparePanel(state);return state;
}
RuntimeControls::State CompiledRuntimeControls(const std::shared_ptr<const std::vector<Package>>& graph,
    const Plan& plan,const EiemGlobalConfig& config,
    const std::shared_ptr<const DemandLoadingProbe::InstalledGeneration>& demandGeneration){
 return CompiledControls(RuntimeControls::InstalledGraph(graph,DemandLoadingProbe::StandalonePackages(demandGeneration)),plan,config);
}
struct PackagePayload {
 std::map<const Resource*,uint64_t> resources;
 uint64_t effectArchiveViews=0;
};
PackagePayload Payload(const std::vector<Package>& graph){
 PackagePayload result;
 for(const auto& package:graph){
  for(const auto& row:package.resources)result.resources.emplace(row.second.get(),uint64_t(row.second->bytes.size()));
  for(const auto& row:package.effects)if(row.second.native)for(const auto& bundle:row.second.native->bundles)result.effectArchiveViews+=bundle.Size();
 }
 return result;
}
uint64_t PayloadBytes(const PackagePayload& payload){uint64_t total=0;for(const auto& row:payload.resources)total+=row.second;return total;}
uint64_t SharedPayloadBytes(const PackagePayload& a,const PackagePayload& b){uint64_t total=0;for(const auto& row:a.resources)if(b.resources.count(row.first))total+=row.second;return total;}
bool SameAuthorSnapshot(const Prepared& prepared,const EiemCompiledModSet::Set& set){
 if(prepared.authorFiles.size()!=set.files.size())return false;
 for(const auto& file:set.files){auto old=prepared.authorFiles.find(file.first);if(old==prepared.authorFiles.end()||!SameStamp(old->second,file.second))return false;}return true;
}
void PollCompiled(bool trigger){
 if(!enabled||!active)return;
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::ResourcePrepare);performance.hit=trigger;
 static std::string lastError,failedStamp;
 auto clock=trigger&&reloadClock.load()?reloadClock.load():NativeBundle::Clock();
 try{
  auto stamp=EiemCompiledModSet::DirectoryStamp(gameDirectory/"plugin/mods");if(!trigger&&!failedStamp.empty()&&stamp==failedStamp)return;
  if(!preparedCompiledSet||!EiemCompiledModSet::Unchanged(*preparedCompiledSet,gameDirectory/"plugin/mods"))preparedCompiledSet=EiemCompiledModSet::Read(gameDirectory,preparedCompiledSet);
  if(!preparedCompiledSet)return;auto pointer=preparedCompiledSet->pointer;auto failed=std::atomic_load(&failedKey);bool retry=trigger&&failed&&*failed==pointer.key;
  if(pointer!=lastPrepared||retry||!diskPrepared||!SameAuthorSnapshot(*diskPrepared,*preparedCompiledSet)){
   bool refresh=diskPrepared&&pointer==diskPrepared->pointer&&!retry;
   auto p=std::make_shared<Prepared>();p->pointer=pointer;p->base=generation.load();p->graph=std::make_shared<const std::vector<Package>>(preparedCompiledSet->manifest.packages);p->authorFiles=preparedCompiledSet->files;p->plan=std::make_shared<const Plan>(preparedCompiledSet->manifest.plan);
   if(refresh)p->rules=diskPrepared->rules;else p->rules=EiemCompiledModSet::Context(preparedCompiledSet);p->ruleInputs=std::move(preparedCompiledSet->isolated);p->ruleViews=preparedCompiledSet->views;
   if(retry)for(auto index:p->plan->closure)if(!p->ruleInputs.count(index)&&!p->ruleViews.count(index))p->ruleInputs.emplace(index,std::make_shared<const Bytes>(p->rules->Materialize(index,true)));
   auto config=EiemEntrySettings::Read(gameDirectory);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
   p->demandGeneration=DemandLoadingProbe::PrepareInstalledGeneration(p->graph);
#endif
   p->controls=CompiledRuntimeControls(p->graph,*p->plan,config,p->demandGeneration);p->config=EiemEntrySettings::Prepare(config);Require(AuthorFilesUnchanged(*p),"Mod changed during compiled rule validation");
   {std::lock_guard<std::mutex> lock(mutex);pending=p;}lastPrepared=pointer;diskPrepared=p;
   auto publishedGraph=std::atomic_load(&published);auto oldPayload=publishedGraph?Payload(*publishedGraph):PackagePayload{};auto nextPayload=Payload(*p->graph);
   auto oldBytes=PayloadBytes(oldPayload),nextBytes=PayloadBytes(nextPayload),sharedBytes=SharedPayloadBytes(oldPayload,nextPayload);
   Log("[FULL-RELOAD-MEMORY] stage=prepared packageResourceBytes=%llu candidateResourceBytes=%llu sharedResourceBytes=%llu addedResourceBytes=%llu resources=%zu effectArchiveViewBytes=%llu cpuPayloadOnly=1",
       (unsigned long long)oldBytes,(unsigned long long)nextBytes,(unsigned long long)sharedBytes,(unsigned long long)(nextBytes-sharedBytes),nextPayload.resources.size(),(unsigned long long)nextPayload.effectArchiveViews);
   Log("[FULL-RELOAD-PREPARED] key=%s workerMs=%.6f compiledPerMod=1 authorCompilation=0 nativeSubmission=pendingUnityFrame",pointer.key.c_str(),NativeBundle::Ms(clock));
  }
  std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(pointer));
  if(trigger){auto ticket=std::make_shared<Ticket>();ticket->pointer=pointer;ticket->clock=clock;auto config=EiemEntrySettings::Read(gameDirectory);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
   ticket->demandGeneration=diskPrepared->demandGeneration;
#endif
   ticket->controls=CompiledRuntimeControls(diskPrepared->graph,*diskPrepared->plan,config,
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
     diskPrepared->demandGeneration
#else
     {}
#endif
   );ticket->config=EiemEntrySettings::Prepare(config);std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));Log("[FULL-RELOAD-REQUEST] key=%s compiledPerMod=1 authorCompilation=0",pointer.key.c_str());}
  lastError.clear();failedStamp.clear();
 }catch(const std::exception& e){try{failedStamp=EiemCompiledModSet::DirectoryStamp(gameDirectory/"plugin/mods");}catch(...){failedStamp.clear();}std::atomic_store(&latest,std::shared_ptr<const EiemOfflinePackage::Pointer>{});std::atomic_store(&requested,std::shared_ptr<const Ticket>{});if(trigger||lastError!=e.what()){lastError=e.what();Log("[FULL-RELOAD-REJECT] phase=compiled-mod reason=%s previousGenerationRetained=%u",e.what(),generation.load());}}
}
void PollOffline(bool trigger=false,bool allowBuild=true){
 (void)allowBuild;PollCompiled(trigger);
}

void Prepare(){
 std::atomic_store(&latest,std::shared_ptr<const EiemOfflinePackage::Pointer>{});std::atomic_store(&requested,std::shared_ptr<const Ticket>{});
 try{PollOffline(true,true);}
 catch(const std::exception& e){Log("[FULL-RELOAD-REJECT] phase=static-compile reason=%s previousGenerationRetained=1",e.what());}
}
void Install(void** assemblies,size_t count){
 configured=true;
 try{Require(RuntimeShapes::enabled&&NativeBundle::enabled&&il2cpp_value_box,"reload public runtime/boxing API absent");
  auto path=FindClass("Beyond.Resource","StringPathHash",assemblies,count),handle=FindClass("Beyond.Resource","FAssetProxyHandle",assemblies,count);
  Require(path&&handle,"reload resource lease classes absent");
  api.pathClass=path;api.handleClass=handle;uint32_t alignment=0;Require(il2cpp_class_value_size(path,&alignment)>0&&il2cpp_class_value_size(handle,&alignment)>0,"reload resource lease value types absent");
  api.gameObjectClass=FindClass("UnityEngine","GameObject",assemblies,count);
  auto manager=FindClass("Beyond.Resource","ResourceManager",assemblies,count);
  api.toPath=Method(path,"op_Implicit",{"System.String"},"Beyond.Resource.StringPathHash",true);
  api.load=Method(manager,"LoadAsync",{"Beyond.Resource.StringPathHash","System.Type","Beyond.Resource.RootCategory","Beyond.Resource.EResourceRequestPriority"},"Beyond.Resource.FAssetProxyHandle",true);
  api.done=Method(handle,"get_isDone",{},"System.Boolean",false);api.error=Method(handle,"get_hasError",{},"System.Boolean",false);api.get=Method(handle,"Get",{},"UnityEngine.Object",false);api.dispose=Method(handle,"Dispose",{},"System.Void",false);
  api.handlePath=Method(handle,"get_pathOrName",{},"System.String",false);
  api.handleUntrackedField=Field(handle,"m_untrackedHandle","Beyond.Resource.FAssetProxyUntrackedHandle");api.handleUntrackedClass=il2cpp_class_from_type(il2cpp_field_get_type(api.handleUntrackedField));
  api.untrackedAssetGet=Method(api.handleUntrackedClass,"get_assetProxy",{},"Beyond.Resource.IAssetProxy",false);
  api.assetSync=Method(FindClass("UnityEngine","AssetBundle",assemblies,count),"LoadAsset",{"System.String","System.Type"},"UnityEngine.Object",false);
  Require(Entry::Install(handle,"Get",{},"UnityEngine.Object",false,(void*)ResourceGet,(void**)&originalResourceGet),"game prefab resource observation hook unavailable");
  api.pathHashField=Field(path,"hash",nullptr);auto hashType=il2cpp_type_get_name(il2cpp_field_get_type(api.pathHashField));
  bool hash64=hashType&&(!strcmp(hashType,"System.Int64")||!strcmp(hashType,"System.UInt64"));if(hashType)il2cpp_free((void*)hashType);Require(hash64,"game prefab path hash is not a 64-bit scalar");
  auto proxy=FindClass("Beyond.Resource.Runtime","PrefabInstantiateProxy",assemblies,count),assetProxy=FindClass("","AssetProxy",assemblies,count);
  api.proxyAsset=Method(proxy,"get_assetHandles",{},"Beyond.Resource.IAssetProxy",false);api.proxyGet=Method(assetProxy,"Get",{},"UnityEngine.Object",false);
  // BundleAssetProxy implements IAssetProxy's unloaded state. Loadable has a
  // different, nonvirtual property with the same name; dispatch the interface
  // rather than accidentally observing that base implementation.
  BindRawAssetApi(FindClass("Beyond.Resource","IAssetProxy",assemblies,count),assetProxy);
  api.proxyPath=StartupDependencies::Inherited(assetProxy,"get_pathOrName",{},"System.String");
  auto manifest=FindClass("Beyond.ManifestBinary","RuntimeManifestBinary",assemblies,count);void* infoIterator=nullptr;
  while(manifest)if(auto method=il2cpp_class_get_methods(manifest,&infoIterator)){
   if(strcmp(il2cpp_method_get_name(method),"TryGetAssetInfoFromPath")||il2cpp_method_get_param_count(method)!=2)continue;
   auto hashTypeName=il2cpp_type_get_name(il2cpp_method_get_param(method,0));bool hashArgument=hashTypeName&&(!strcmp(hashTypeName,"System.UInt64")||!strcmp(hashTypeName,"System.Int64"));if(hashTypeName)il2cpp_free((void*)hashTypeName);
   auto returnTypeName=il2cpp_type_get_name(il2cpp_method_get_return_type(method));bool boolResult=returnTypeName&&!strcmp(returnTypeName,"System.Boolean");if(returnTypeName)il2cpp_free((void*)returnTypeName);
   if(!hashArgument||!boolResult||!il2cpp_type_is_byref(il2cpp_method_get_param(method,1)))continue;
   auto foundClass=il2cpp_class_from_type(il2cpp_method_get_param(method,1));if(!foundClass)continue;
   if(api.proxyInfoClass&&api.proxyInfoClass!=foundClass){api.proxyInfoClass=nullptr;break;}api.proxyInfoClass=foundClass;
  }else break;
  if(api.proxyInfoClass){auto infoTypeName=il2cpp_type_get_name(il2cpp_class_get_type(api.proxyInfoClass));
   if(infoTypeName){api.proxyInfo=StartupDependencies::Inherited(assetProxy,"GetAssetInfo",{},infoTypeName);il2cpp_free((void*)infoTypeName);}
   api.proxyAssetPath=StartupDependencies::Inherited(api.proxyInfoClass,"get_assetPath",{},"System.String");
  }
  bool proxyGetHook=Entry::Install(assetProxy,"Get",{},"UnityEngine.Object",false,(void*)ProxyGet,(void**)&originalProxyGet);
  Log("[EFFECT-PREFAB-ROUTE-API] identity=AssetInfoPack.get_assetPath exactLogicalPath=1 assetProxyPathGetter=%d assetInfoType=%d assetInfoGetter=%d assetInfoPath=%d assetInfoPathFallback=%d globalGetHook=%d preloadFallback=1",int(api.proxyPath!=nullptr),int(api.proxyInfoClass!=nullptr),int(api.proxyInfo!=nullptr),int(api.proxyAssetPath!=nullptr),int(api.proxyInfo&&api.proxyAssetPath&&api.proxyInfoClass),int(proxyGetHook));
  api.proxyHash=Exact(assetProxy,"get_pathOrNameHash",{},"System.Int64",false);if(!api.proxyHash)api.proxyHash=Method(assetProxy,"get_pathOrNameHash",{},"System.UInt64",false);
  auto proxyManager=FindClass("Beyond.Resource.Runtime","PrefabInstantiateProxyManager",assemblies,count);
  void* unloadIterator=nullptr;while(auto method=il2cpp_class_get_methods(proxyManager,&unloadIterator)){
   if(strcmp(il2cpp_method_get_name(method),"TryUnloadImmediately")||il2cpp_method_get_param_count(method)!=1)continue;
   auto param=il2cpp_type_get_name(il2cpp_method_get_param(method,0));bool expected=param&&!strcmp(param,"Beyond.Resource.Runtime.PrefabInstantiateProxy");if(param)il2cpp_free((void*)param);
   uint32_t impl=0;auto flags=il2cpp_method_get_flags(method,&impl);Require(expected&&(flags&0x10),"game TryUnloadImmediately signature/static contract differs");
   Require(!api.proxyTryUnloadImmediately,"game TryUnloadImmediately overload is ambiguous");api.proxyTryUnloadImmediately=method;
  }
  Require(api.proxyTryUnloadImmediately,"game PrefabInstantiateProxyManager.TryUnloadImmediately API absent");
  auto resultType=il2cpp_type_get_name(il2cpp_method_get_return_type(api.proxyTryUnloadImmediately));
  bool returnsBoolean=resultType&&!strcmp(resultType,"System.Boolean");if(resultType)il2cpp_free((void*)resultType);
  Require(returnsBoolean,"game TryUnloadImmediately return type differs from Boolean");
  api.proxyUnloaded=Method(proxy,"get_isUnloaded",{},"System.Boolean",false);
  api.proxyGameObject=Method(proxy,"get_gameObject",{},"UnityEngine.GameObject",false);
  api.proxyWaitingUnload=Method(proxy,"get_isWaitUnload",{},"System.Boolean",false);
  Log("[FULL-RELOAD-PREFAB-CACHE-API] method=PrefabInstantiateProxyManager.TryUnloadImmediately static=1 parameter=PrefabInstantiateProxy return=Boolean state=PrefabInstantiateProxy.get_isUnloaded");
  Require(Entry::Install(proxy,"_PreloadPrefab",{"System.Boolean"},"System.Void",false,(void*)ProxyPreload,(void**)&originalProxyPreload),"game prefab instantiate lifecycle hook unavailable");
  api.rootCategory=Enum(FindClass("Beyond.Resource","RootCategory",assemblies,count),"Main");api.priority=Enum(FindClass("Beyond.Resource","EResourceRequestPriority",assemblies,count),"Default");
  auto go=FindClass("UnityEngine","GameObject",assemblies,count),renderer=FindClass("UnityEngine","Renderer",assemblies,count);
  prefabType=Type(go);rendererType=Type(renderer);
  api.components=Method(go,"GetComponentsInChildren",{"System.Type","System.Boolean"},"UnityEngine.Component[]",false);api.goTransform=Method(go,"get_transform",{},"UnityEngine.Transform",false);
  auto component=FindClass("UnityEngine","Component",assemblies,count);
  api.componentGo=Method(component,"get_gameObject",{},"UnityEngine.GameObject",false);
  auto material=FindClass("UnityEngine","Material",assemblies,count);
  api.materials=Method(renderer,"get_sharedMaterials",{},"UnityEngine.Material[]",false);api.texture=Method(material,"GetTexture",{"System.String"},"UnityEngine.Texture",false);api.shader=Method(material,"get_shader",{},"UnityEngine.Shader",false);
  api.shaderSupported=Exact(FindClass("UnityEngine","Shader",assemblies,count),"get_isSupported",{},"System.Boolean",false);
  api.materialPassCount=Exact(material,"get_passCount",{},"System.Int32",false);
#if defined(EIEM_DIAGNOSTICS)
  api.materialKeywords=Exact(material,"get_shaderKeywords",{},"System.String[]",false);
#endif
  BindMaterialTextureProperties(material);
  auto texture=FindClass("UnityEngine","Texture",assemblies,count);
  api.width=Method(texture,"get_width",{},"System.Int32",false);api.height=Method(texture,"get_height",{},"System.Int32",false);api.mips=Method(texture,"get_mipmapCount",{},"System.Int32",false);
  auto entity=FindClass("Beyond.Gameplay.Core","Entity",assemblies,count),model=FindClass("Beyond.Gameplay.View","BaseModelComponent",assemblies,count);
  api.modelCom=Method(entity,"get_modelCom",{},"Beyond.Gameplay.View.ModelComponent",false);api.released=Method(entity,"get_markReleased",{},"System.Boolean",false);
  api.modelEntity=Method(FindClass("Beyond.Gameplay.Core","BaseComponent",assemblies,count),"get_entity",{},"Beyond.Gameplay.Core.Entity",false);
  api.delegateTarget=Method(FindClass("System","Delegate",assemblies,count),"get_Target",{},"System.Object",false);
  api.getModel=Method(model,"GetModelGo",{},"UnityEngine.GameObject",false);api.getPath=Method(model,"get_modelPath",{},"System.String",false);
  api.remove=Method(model,"RemoveMainPart",{},"System.Void",false);api.loadModel=Method(model,"LoadMainModelSync",{},"System.Void",false);
  auto animation=FindClass("Beyond.Gameplay.View","ComplexAnimatorComponent",assemblies,count);
  api.animationCom=Method(entity,"get_animatorCom",{},"Beyond.Gameplay.View.ComplexAnimatorComponent",false);
  api.animationData=Method(animation,"get_data",{},"Beyond.Gameplay.View.ComplexAnimatorComponentData",false);
  api.animationChange=Method(animation,"ChangeAnimationConfig",{"Beyond.Gameplay.View.ComplexAnimatorComponentData","System.Boolean"},"System.Boolean",false);
  api.animationAnimator=Method(animation,"get_animator",{},"UnityEngine.Animator",false);api.animationValid=Method(animation,"IsValid",{},"System.Boolean",false);
  auto characterAnimation=FindClass("Beyond.Gameplay.View","CharacterAnimationComponent",assemblies,count);
  api.animationIdlePreload=Method(characterAnimation,"_PreloadSpIdlePerform",{},"System.Void",false);
  api.animationDashPreload=Method(characterAnimation,"_PreloadSpDashPerform",{},"System.Void",false);
#if defined(EIEM_DIAGNOSTICS)
  // Read cached and actual parent ownership at the transaction boundary;
  // animation event detours may not observe the game's patched handlers.
  try{
   auto mono=FindClass("Beyond.Gameplay.View.Animation","AnimatorMono",assemblies,count),object=FindClass("Beyond.Gameplay.Core","ObjectMono",assemblies,count);
   animationLinkProbe.monoField=Field(animation,"m_mono","Beyond.Gameplay.View.Animation.AnimatorMono");
   animationLinkProbe.objectField=Field(mono,"m_objectMono","Beyond.Gameplay.Core.ObjectMono");
   animationLinkProbe.animationField=Field(mono,"m_complexAnimatorComponent","Beyond.Gameplay.View.ComplexAnimatorComponent");
   animationLinkProbe.ownerField=Field(object,"<entity>k__BackingField","Beyond.Gameplay.Core.Entity");
   animationLinkProbe.parentMethod=Method(component,"GetComponentInParent",{"System.Type"},"UnityEngine.Component",false);animationLinkProbe.objectType=Type(object);
   animationLinkProbe.ready=true;Log("[DEBUG-model-links-API] ready=1 cachedAndParentOwners=1 eventHooks=0");
  }catch(const std::exception& e){Log("[DEBUG-model-links-GAP] phase=bind reason=%s reloadUnaffected=1",e.what());}
#endif
  auto weapon=FindClass("Beyond.Gameplay.View","WeaponComponent",assemblies,count);
  api.weaponCom=Method(entity,"get_weaponCom",{},"Beyond.Gameplay.View.WeaponComponent",false);
  api.weaponUnload=Method(weapon,"UnloadWeapons",{"System.Boolean"},"System.Void",false);
  api.weaponReload=Method(weapon,"ReloadWeapon",{"System.Boolean"},"System.Void",false);api.weaponMounts=Method(weapon,"UpdateAllWeaponMountPoint",{},"System.Void",false);
#if defined(EIEM_DIAGNOSTICS)
  api.weaponValid=Exact(weapon,"get_isValid",{},"System.Boolean",false);
#endif
  auto audio=FindClass("Beyond.Gameplay.Core","CharacterAudioComponent",assemblies,count);
  api.componentLookup=Method(entity,"TryGetComponent",{"System.Type","Beyond.Gameplay.Core.BaseComponent&","System.Boolean"},"System.Boolean",false);
  characterAudioType=Type(audio);api.audioInvalidate=Method(audio,"InvalidateTransformReference",{},"System.Void",false);
  auto instance=FindClass("Beyond.Gameplay","GameInstance",assemblies,count);api.instance=Method(instance,"get_instance",{},"Beyond.Gameplay.GameInstance",true);
  api.modelManager=BindObjectField(instance,"modelManager","Beyond.Gameplay.View.ModelManager");
  api.effectManager=BindObjectField(instance,"effectManager","Beyond.Gameplay.EffectManager");
  api.world=BindObjectField(instance,"m_world","Beyond.Gameplay.Core.GameWorld");
  auto world=FindClass("Beyond.Gameplay.Core","GameWorld",assemblies,count);
  api.performManager=BindObjectField(world,"charInteractPerformManager","Beyond.Gameplay.Core.CharInteractPerform.CharInteractPerformManager");
  auto perform=FindClass("Beyond.Gameplay.Core.CharInteractPerform","CharInteractPerformManager",assemblies,count);
  api.performExit=Method(perform,"ForceExitAllPerformOnEntity",{"Beyond.Gameplay.Core.Entity","System.String"},"System.Void",false);
  auto modelManager=FindClass("Beyond.Gameplay.View","ModelManager",assemblies,count);
  auto discard=EiemModelPoolDiscard::Bind([&](bool extra){return extra?Exact(modelManager,"DiscardPooledObjects",{"Beyond.Resource.StringPathHash","System.Boolean"},"System.Void",false):Exact(modelManager,"DiscardPooledObjects",{"Beyond.Resource.StringPathHash"},"System.Void",false);});
  Require(discard.method,"reload exact ModelManager.DiscardPooledObjects signature absent (path[, unloadImmediately])");api.discard=discard.method;api.discardHasUnloadImmediately=discard.unloadArgument;
  Log("[FULL-RELOAD-POOL-API] unloadImmediatelyArgument=%d forcedAssetUnload=0",int(discard.unloadArgument));
  auto basePart=FindClass("Beyond.Gameplay.View","BaseModelViewPart",assemblies,count),complexPart=FindClass("Beyond.Gameplay.View","ComplexModelViewPart",assemblies,count);
  Require(il2cpp_object_get_virtual_method,"reload public virtual dispatch unavailable");
  api.partRelease=Method(basePart,"ReleaseModel",{},"System.Void",false);api.partLoad=Method(basePart,"StartSyncLoad",{},"System.Boolean",false);
  api.partSetup=Method(basePart,"SetupData",{"Beyond.Gameplay.View.BaseModelViewPartData"},"System.Void",false);
  Require(Entry::Install(model,"AddPart",{"Beyond.Gameplay.View.BaseModelViewPart"},"System.Void",false,(void*)PartAdded,(void**)&originalPartAdded),"model main-part attachment lifecycle hook unavailable");
  Require(Entry::Install(basePart,"SetupData",{"Beyond.Gameplay.View.BaseModelViewPartData"},"System.Void",false,(void*)PartConfigured,(void**)&originalPartConfigured),"model part configuration lifecycle hook unavailable");
  Require(Entry::Install(basePart,"PostDealLoadedModel",{},"System.Void",false,(void*)BasePartFinished,(void**)&originalBasePartFinished),"base view part completion lifecycle hook unavailable");
  Require(Entry::Install(basePart,"ReleaseModel",{},"System.Void",false,(void*)PartReleased,(void**)&originalPartReleased),"model part release lifecycle hook unavailable");
  auto complexRelease=Entry::Exact(complexPart,"ReleaseModel",{},"System.Void",false);
  Require(complexRelease,"complex model part ReleaseModel override unavailable");
  if(Entry::Address(complexRelease)==Entry::Address(api.partRelease)){
   originalComplexPartReleased=originalPartReleased;
   Log("[ENTRY-HOOK] ComplexModelViewPart.ReleaseModel shares base native entry");
  }else Require(Entry::Install(complexPart,"ReleaseModel",{},"System.Void",false,(void*)ComplexPartReleased,(void**)&originalComplexPartReleased),"complex model part release lifecycle hook unavailable");
  auto callbackType=PartCallbackType(basePart);
  Require(Entry::Install(basePart,"LoadModel",{"Beyond.Gameplay.View.BaseModelViewPartData",callbackType.c_str()},"System.Void",false,(void*)PartLoading,(void**)&originalPartLoading),"model part owner lifecycle hook unavailable");
  Require(Entry::Install(model,"_LoadMainModelInternal",{"System.Boolean","System.Action"},"System.Void",false,(void*)MainModelInternal,(void**)&originalMainModelInternal),"internal main-model lifecycle hook unavailable");
  Require(Method(complexPart,"PostDealLoadedModel",{},"System.Void",false),"model part completion method absent");
  Require(Entry::Install(complexPart,"PostDealLoadedModel",{},"System.Void",false,(void*)PartFinished,(void**)&originalPartFinished),"model part lifecycle hook unavailable");
  auto effect=FindClass("Beyond.Gameplay","EffectManager",assemblies,count);api.follow=Method(effect,"ChangeEntityFollowEffect",{"Beyond.Gameplay.Core.Entity"},"System.Void",false);
  auto object=FindClass("UnityEngine","Object",assemblies,count);api.instanceId=Method(object,"GetInstanceID",{},"System.Int32",false);
  api.cloneDone=Method(FindClass("UnityEngine","AsyncOperation",assemblies,count),"get_isDone",{},"System.Boolean",false);
  api.cloneResults=Method(FindClass("UnityEngine","AsyncInstantiateOperation",assemblies,count),"get_Result",{},"UnityEngine.Object[]",false);
  auto transform=FindClass("UnityEngine","Transform",assemblies,count);api.isChild=Method(transform,"IsChildOf",{"UnityEngine.Transform"},"System.Boolean",false);api.parent=Method(transform,"get_parent",{},"UnityEngine.Transform",false);
#if defined(EIEM_DIAGNOSTICS)
  try{
   skinStateProbe.active=Method(go,"get_activeInHierarchy",{},"System.Boolean",false);
   skinStateProbe.forceOff=Method(renderer,"get_forceRenderingOff",{},"System.Boolean",false);
   skinStateProbe.bounds=Method(renderer,"get_bounds",{},"UnityEngine.Bounds",false);
   Require(RuntimeShapes::api.getEnabled&&RuntimeShapes::api.localToWorld&&RuntimeShapes::api.worldToLocal,"skin diagnostic public getters absent");
   skinStateProbe.ready=true;Log("[DEBUG-skin-state-API] ready=1 currentModelOnly=1 fieldsWritten=0");
  }catch(const std::exception& e){Log("[DEBUG-skin-state-GAP] phase=bind reason=%s reloadUnaffected=1",e.what());}
  BindPerformanceProbe(assemblies,count);
#endif
  api.childCount=Method(transform,"get_childCount",{},"System.Int32",false);api.getChild=Method(transform,"GetChild",{"System.Int32"},"UnityEngine.Transform",false);
  api.directComponents=Method(go,"GetComponents",{"System.Type"},"UnityEngine.Component[]",false);
  BindUIWeaponDependencies(FindClass("Beyond.Gameplay.View","CharUIModelMono",assemblies,count));
  for(auto m:{api.toPath,api.load,api.done,api.error,api.get,api.dispose,api.components,api.goTransform,api.materials,api.texture,api.shader,api.width,api.height,api.mips,api.modelCom,api.released,api.getModel,api.getPath,api.remove,api.loadModel,api.instance,api.discard,api.follow,api.instanceId,api.isChild,api.parent,api.childCount,api.getChild,api.componentGo,api.directComponents})Require(m,"reload exact managed signature missing");
  Require(Method(object,"Internal_CloneSingle",{"UnityEngine.Object"},"UnityEngine.Object",true)&&Method(object,"Internal_CloneSingleWithParent",{"UnityEngine.Object","UnityEngine.Transform","System.Boolean"},"UnityEngine.Object",true),"reload prefab clone signatures absent");
  Require(LoadingObservation::Hook("UnityEngine.Object::Internal_CloneSingle(UnityEngine.Object)",(void*)Clone,(void**)&originalClone)&&LoadingObservation::Hook("UnityEngine.Object::Internal_CloneSingleWithParent(UnityEngine.Object,UnityEngine.Transform,System.Boolean)",(void*)CloneParent,(void**)&originalCloneParent),"reload registered prefab clone bindings absent");
  Method(object,"Internal_InstantiateSingle_Injected",{"UnityEngine.Object","UnityEngine.Vector3&","UnityEngine.Quaternion&"},"UnityEngine.Object",true);
  Method(object,"Internal_InstantiateSingleWithParent_Injected",{"UnityEngine.Object","UnityEngine.Transform","UnityEngine.Vector3&","UnityEngine.Quaternion&"},"UnityEngine.Object",true);
  Method(object,"Internal_InstantiateAsyncImmediatelyWithParent",{"UnityEngine.Object","UnityEngine.Transform","System.Boolean"},"UnityEngine.Object",true);
  Method(object,"Internal_InstantiateAsyncWithParent",{"UnityEngine.Object","System.Int32","UnityEngine.Transform","System.IntPtr","System.IntPtr"},"UnityEngine.AsyncInstantiateOperation",true);
  Require(LoadingObservation::Hook("UnityEngine.Object::Internal_InstantiateSingle_Injected(UnityEngine.Object,UnityEngine.Vector3&,UnityEngine.Quaternion&)",(void*)Instantiate,(void**)&originalInstantiate)&&
          LoadingObservation::Hook("UnityEngine.Object::Internal_InstantiateSingleWithParent_Injected(UnityEngine.Object,UnityEngine.Transform,UnityEngine.Vector3&,UnityEngine.Quaternion&)",(void*)InstantiateParent,(void**)&originalInstantiateParent)&&
          LoadingObservation::Hook("UnityEngine.Object::Internal_InstantiateAsyncImmediatelyWithParent(UnityEngine.Object,UnityEngine.Transform,System.Boolean)",(void*)InstantiateImmediate,(void**)&originalInstantiateImmediate)&&
          LoadingObservation::Hook("UnityEngine.Object::Internal_InstantiateAsyncWithParent(UnityEngine.Object,System.Int32,UnityEngine.Transform,System.IntPtr,System.IntPtr)",(void*)InstantiateAsync,(void**)&originalInstantiateAsync),"reload registered prefab Instantiate bindings absent");
  InstallUIModels(assemblies,count);
  auto helper=FindClass("Beyond.Gameplay.View","EntityRenderHelper",assemblies,count);
  api.helperInited=Method(helper,"get_inited",{},"System.Boolean",false);
  Require(Entry::Install(helper,"OnRelease",{},"System.Void",false,(void*)HelperReleased,(void**)&originalHelperRelease),"render helper release lifecycle hook unavailable");
  enabled=true;Log("[FULL-RELOAD-READY] shortcut=reloadCurrentMod nativePrepareBeforeShortcut=1 unusedRootsLazy=1 nativeMainPartOwners=1 resources=Mesh-Material-Texture-Prefab privateNativeWrites=0");
 }catch(const std::exception& e){Log("[FULL-RELOAD-REJECT] phase=install reason=%s configurationFallbackRefused=1",e.what());}
}
void Dispose(Lease& lease){if(lease.shared||lease.disposed||!lease.handle.Get())return;Require(lease.done,"reload lease disposed before completion");
 auto self=Self(lease.handle,api.handleClass);lease.disposed=true;Call(api.dispose,self);}
void UnloadBundle(Bundle& bundle){
 if(bundle.unloadCalled)return;
 if(bundle.shared&&bundle.shared.use_count()>1){
  // Retire this generation's lease without unloading the container another
  // candidate/committed generation still needs, including its lazy assets.
  bundle.shared.reset();bundle.object={};bundle.unloadCalled=true;return;
 }
 if(bundle.shared&&bundle.shared->unloadCalled){bundle.unloadCalled=true;return;}
 if(!RuntimeShapes::Alive(bundle.object.Get()))return;
 bundle.unloadCalled=true;if(bundle.shared)bundle.shared->unloadCalled=true;
 unsigned char destroyObjects=0;void* args[]={&destroyObjects};Call(NativeBundle::api.unload,bundle.object.Get(),args);
}
void Drain(Attempt& a){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::ReloadDrain);
 if(a.prepared)a.prepared->ruleInputs.clear(); // Loaded streams retain their backing; unsent worker bytes have no native consumer.
 for(const auto& owner:a.owners)if(owner.uiRequest&&owner.uiRequest->submitted&&!owner.uiRequest->completed)return;
 // Never drop requests/file locks while native work can still use them.
 for(auto& l:a.leases)if(l.handle.Get()&&!l.done){if(!RuntimeShapes::Scalar<unsigned char>(api.done,Self(l.handle,api.handleClass)))return;l.done=true;}
 for(auto& b:a.bundles){auto& v=b.second;if(!v.done){if(!v.request.Get()){v.done=true;continue;}if(!RuntimeShapes::Scalar<unsigned char>(NativeBundle::api.done,v.request.Get()))return;
   v.bytes={};v.object=Ref::Make(Call(NativeBundle::api.bundle,v.request.Get()),false);v.done=true;
   // Without a successful ownership audit this Bundle is quarantined.
  }}
 for(auto& v:a.assets)if(v.request.Get()&&!v.done){if(!RuntimeShapes::Scalar<unsigned char>(NativeBundle::api.done,v.request.Get()))return;v.done=true;}
 if(a.exposed){a.quarantined=true;a.phase=Phase::Drained;Log("[FULL-RELOAD-QUARANTINE] candidateWasExposed=1 nativeRequestsDrained=1 bundlesAndLeasesRetained=1");return;}
 bool owned=true;for(const auto& b:a.bundles)owned=owned&&(!b.second.object.Get()||b.second.owned);
 if(!owned){a.quarantined=true;a.phase=Phase::Drained;Log("[FULL-RELOAD-QUARANTINE] ownershipUnverified=1 nativeRequestsDrained=1 bundlesAndLeasesRetained=1");return;}
 for(auto& b:a.bundles)if(!b.second.unloadCalled&&RuntimeShapes::Alive(b.second.object.Get())){
  try{UnloadBundle(b.second);}catch(...){a.quarantined=true;a.phase=Phase::Drained;Log("[FULL-RELOAD-QUARANTINE] unloadCallFailed=1 leasesRetained=1 repeatedUnloadRefused=1");throw;}
 }
 for(auto& l:a.leases)try{Dispose(l);}catch(...){a.quarantined=true;a.phase=Phase::Drained;Log("[FULL-RELOAD-QUARANTINE] leaseDisposeCallFailed=1 remainingLeasesRetained=1 repeatedDisposeRefused=1");throw;}
 a.phase=Phase::Drained;
 Log("[FULL-RELOAD-DRAINED] ownedBundleUnloadFalse=1 leasesDisposedOnce=1 oldGenerationRetained=1");
}
void RetireGeneration(Attempt& a){
 // Unload(false) is Unity's container retirement API, not a claim that all
 // skinning jobs finished. Never destroy Mesh/Material/Texture/capture objects.
 for(const auto& b:a.bundles)Require(b.second.done&&b.second.owned,"retirement requires completed owned Bundles");
 for(auto& b:a.bundles)if(!b.second.unloadCalled&&RuntimeShapes::Alive(b.second.object.Get())){
  UnloadBundle(b.second);
 }
 for(auto& l:a.leases)Dispose(l);
 a.assets.clear();a.bundles.clear();a.leases.clear();a.owners.clear();a.verifier.reset();a.prepared.reset();
 for(auto it=bundleCache.begin();it!=bundleCache.end();)if(it->second.expired())it=bundleCache.erase(it);else ++it;
 Log("[FULL-RELOAD-RETIRED] bundleContainersUnloadedFalse=1 strongGenerationRefsReleased=1 sharedSourceLeases=%zu captureObjectsOwnedByNativeRelease=1",sourceLeases.size());
}
void RetireSuperseded(){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::ReloadRetire);performance.hit=!retained.empty();
 auto currentRoutes=std::atomic_load(&routes);
 for(auto it=retained.begin();it!=retained.end();){auto& old=**it;
  bool used=std::atomic_load(&activeNative).get()==&old;for(const auto& asset:old.assets)for(const auto& route:*currentRoutes)used=used||(asset.prefab.Get()&&route.candidate.Get()==asset.prefab.Get());
  if(used||old.quarantined){++it;continue;}
  try{RetireGeneration(old);it=retained.erase(it);}catch(const std::exception& e){old.quarantined=true;Log("[FULL-RELOAD-RETIRE-GAP] reason=%s retryUnloadRefused=1",e.what());++it;}
 }
}
void VerifyAnimation(const Owner& owner,void* root){
 if(!owner.animation.Get())return;
 Require(RuntimeShapes::Scalar<unsigned char>(api.animationValid,owner.animation.Get()),"reload animation component is not valid");
 auto animator=Ref::Make(Call(api.animationAnimator,owner.animation.Get()),false);Require(RuntimeShapes::Alive(animator.Get()),"reload Animator absent");
 auto transform=Ref::Make(Call(RuntimeShapes::api.transform,animator.Get()),false),rootTransform=Ref::Make(Call(api.goTransform,root),false);void* args[]={rootTransform.Get()};
 Require(transform.Get()==rootTransform.Get()||RuntimeShapes::Scalar<unsigned char>(api.isChild,transform.Get(),args),"reload Animator still bound outside the current model root");
}
#if defined(EIEM_DIAGNOSTICS)
struct AnimationLinks {Ref mono,object,entity,animation,parentObject,parentEntity;};
AnimationLinks ReadAnimationLinks(void* animation){
 auto read=[](void* object,void* field){void* value=nullptr;if(object)il2cpp_field_get_value(object,field,&value);return Ref::Make(value,false);};
 AnimationLinks links;links.mono=read(animation,animationLinkProbe.monoField);if(!links.mono.Get())return links;
 links.object=read(links.mono.Get(),animationLinkProbe.objectField);links.entity=read(links.object.Get(),animationLinkProbe.ownerField);
 links.animation=read(links.mono.Get(),animationLinkProbe.animationField);void* args[]={animationLinkProbe.objectType.Get()};
 links.parentObject=Ref::Make(Call(animationLinkProbe.parentMethod,links.mono.Get(),args),false);links.parentEntity=read(links.parentObject.Get(),animationLinkProbe.ownerField);return links;
}
void TraceAnimationLinks(const Owner& owner,void* root,const char* phase){
 if(!animationLinkProbe.ready||!owner.animation.Get())return;
 try{auto links=ReadAnimationLinks(owner.animation.Get());
  Log("[DEBUG-model-links] phase=%s path=%s rootId=%d entity=%p mono=%p cachedObject=%p cachedOwner=%p parentObject=%p parentOwner=%p boundAnimation=%p expectedAnimation=%p cachedOwnerMatches=%d parentOwnerMatches=%d animatorBindingMatches=%d",phase,owner.path.c_str(),Id(root),owner.entity.Get(),links.mono.Get(),links.object.Get(),links.entity.Get(),links.parentObject.Get(),links.parentEntity.Get(),links.animation.Get(),owner.animation.Get(),int(links.entity.Get()==owner.entity.Get()),int(links.parentEntity.Get()==owner.entity.Get()),int(links.animation.Get()==owner.animation.Get()));
 }catch(const std::exception& e){Log("[DEBUG-model-links-GAP] phase=%s reason=%s reloadUnaffected=1",phase,e.what());}
}
struct SkinState {
 struct Bounds {float center[3],extents[3];} bounds{};
 size_t slots=0,missing=0,outside=0;int rootInside=-1,skinInside=-1;
 bool enabled=false,active=false,forceOff=false;float span[3]{};std::string detail;
};
SkinState ReadSkinState(void* renderer,void* rootTransform){
 SkinState state;auto owner=Ref::Make(Call(api.componentGo,renderer),false);
 state.enabled=RuntimeShapes::ActualEnabled(renderer);
 state.active=RuntimeShapes::Scalar<unsigned char>(skinStateProbe.active,owner.Get())!=0;
 state.forceOff=RuntimeShapes::Scalar<unsigned char>(skinStateProbe.forceOff,renderer)!=0;
 state.bounds=RuntimeShapes::Scalar<SkinState::Bounds>(skinStateProbe.bounds,renderer);
 auto inside=[&](void* node){if(!RuntimeShapes::Alive(node))return false;void* args[]={rootTransform};return node==rootTransform||RuntimeShapes::Scalar<unsigned char>(api.isChild,node,args)!=0;};
 auto rootBone=Ref::Make(Call(RuntimeShapes::api.rootBone,renderer),false);if(rootBone.Get())state.rootInside=int(inside(rootBone.Get()));
 if(RuntimeShapes::api.skinningRoot){auto skin=Ref::Make(Call(RuntimeShapes::api.skinningRoot,renderer),false);if(skin.Get())state.skinInside=int(inside(skin.Get()));}
 auto array=Ref::Make(Call(RuntimeShapes::api.bones,renderer),false);auto bones=ReferenceArray(array.Get());state.slots=bones.size();
 auto inverse=RuntimeShapes::Scalar<Matrix4x4>(RuntimeShapes::api.worldToLocal,rootTransform);
 float minimum[3]={INFINITY,INFINITY,INFINITY},maximum[3]={-INFINITY,-INFINITY,-INFINITY};size_t live=0;
 for(size_t i=0;i<bones.size();++i){auto bone=bones[i];if(!RuntimeShapes::Alive(bone)){++state.missing;continue;}++live;if(!inside(bone))++state.outside;
  auto matrix=RuntimeShapes::Scalar<Matrix4x4>(RuntimeShapes::api.localToWorld,bone);float local[3];
  for(size_t axis=0;axis<3;++axis){local[axis]=inverse.m[axis]*matrix.m[12]+inverse.m[axis+4]*matrix.m[13]+inverse.m[axis+8]*matrix.m[14]+inverse.m[axis+12];minimum[axis]=std::min(minimum[axis],local[axis]);maximum[axis]=std::max(maximum[axis],local[axis]);}
  // Extra per-slot text for small palettes is a logging choice, not a resource limit.
  if(bones.size()<=4){char position[128];snprintf(position,sizeof(position),"@%d:%.5g,%.5g,%.5g",Id(bone),local[0],local[1],local[2]);if(!state.detail.empty())state.detail+=';';state.detail+=String(Call(RuntimeShapes::api.name,bone))+position;}
 }
 if(live)for(size_t axis=0;axis<3;++axis)state.span[axis]=maximum[axis]-minimum[axis];return state;
}
void TraceSkinStates(void* root,const std::string& path,const std::vector<Ref>& renderers,const char* phase,ULONGLONG elapsed){
 if(!skinStateProbe.ready)return;
 try{if(!RuntimeShapes::Alive(root))return;auto transform=Ref::Make(Call(api.goTransform,root),false);
  for(const auto& value:renderers){auto renderer=value.Get();if(!RuntimeShapes::Alive(renderer))continue;
   auto mesh=Ref::Make(RuntimeShapes::SourceMesh(renderer),false);auto name=RuntimeShapes::Alive(mesh.Get())?String(Call(RuntimeShapes::api.name,mesh.Get())):"<null>";
   auto state=ReadSkinState(renderer,transform.Get());
   Log("[DEBUG-skin-state] phase=%s elapsedMs=%llu path=%s rootId=%d rendererId=%d mesh=%s enabled=%d active=%d forceOff=%d slots=%zu missing=%zu outside=%zu rootInside=%d skinInside=%d boneSpan=%.5g,%.5g,%.5g boundsCenter=%.5g,%.5g,%.5g boundsExtents=%.5g,%.5g,%.5g bones=%s",phase,(unsigned long long)elapsed,path.c_str(),Id(root),Id(renderer),name.c_str(),int(state.enabled),int(state.active),int(state.forceOff),state.slots,state.missing,state.outside,state.rootInside,state.skinInside,state.span[0],state.span[1],state.span[2],state.bounds.center[0],state.bounds.center[1],state.bounds.center[2],state.bounds.extents[0],state.bounds.extents[1],state.bounds.extents[2],state.detail.c_str());
  }
 }catch(const std::exception& e){Log("[DEBUG-skin-state-GAP] phase=%s reason=%s reloadUnaffected=1",phase,e.what());}
}
#include "eiem_entry_perform_probe.h"
#endif
void CaptureConsumers(Owner& owner){
 if(owner.viewPart)return;
 auto world=Ref::Make(ReadManager(api.world),false);
 owner.performManager=Ref::Make(ReadBoundObject(api.performManager,world.Get()),false);
 Require(owner.performManager.Get(),"reload character performance manager unavailable");
 owner.animation=Ref::Make(Call(api.animationCom,owner.entity.Get()),false);
 // The component can temporarily report invalid while its current model is
 // transitioning. Keep its data and validate the binding after the game has
 // applied ChangeAnimationConfig to the replacement root.
 if(owner.animation.Get()){owner.animationData=Ref::Make(Call(api.animationData,owner.animation.Get()),false);Require(owner.animationData.Get(),"reload animation data unavailable");}
 if(Inherits(owner.animation.Get(),"Beyond.Gameplay.View","CharacterAnimationComponent"))
  Require(api.animationIdlePreload&&api.animationDashPreload,"reload native character performance preloads unavailable");
#if defined(EIEM_DIAGNOSTICS)
 TraceAnimationLinks(owner,owner.root.Get(),"before-release");
 TracePerformance(owner,"before-release",true);
#endif
 owner.weapons=Ref::Make(Call(api.weaponCom,owner.entity.Get()),false);
 // Entity.audioCom is the separate generic AudioComponent. The game's mode
 // change queries CharacterAudioComponent through its component registry.
 void* audio=nullptr;unsigned char quiet=0;void* args[]={characterAudioType.Get(),&audio,&quiet};
 if(RuntimeShapes::Scalar<unsigned char>(api.componentLookup,owner.entity.Get(),args)){
  Require(audio&&Inherits(audio,"Beyond.Gameplay.Core","CharacterAudioComponent"),"reload typed character audio query returned another component");owner.audio=Ref::Make(audio,false);
 }
}
void ReleaseConsumers(const Owner& owner){
 // A standby/interaction handle owns temporary objects and cached mount nodes
 // separately from ModelComponent. End it while the old skeleton/Animator is
 // still alive, as the game's character retirement does. The native method
 // selects this entity's main, sub and follow handles; other entities and
 // display-only model parts are unaffected. A null squad-switch reason forces
 // ordinary cleanup rather than inheriting a handle across a squad operation.
 if(owner.performManager.Get()){void* args[]={owner.entity.Get(),nullptr};Call(api.performExit,owner.performManager.Get(),args);Log("[FULL-RELOAD-PERFORM] path=%s gameEntityCleanup=1 beforeModelRelease=1",owner.path.c_str());}
#if defined(EIEM_DIAGNOSTICS)
 TracePerformance(owner,"after-perform-exit");
#endif
 if(owner.weapons.Get()){unsigned char all=1;void* args[]={&all};Call(api.weaponUnload,owner.weapons.Get(),args);}
}
#if defined(EIEM_DIAGNOSTICS)
void ProbeWeaponState(const Owner& owner,const char* phase){
 if(!api.weaponValid||!owner.weapons.Get())return;
 try{
  auto weapon=owner.weapons.Get(),klass=il2cpp_object_get_class(weapon);unsigned char loaded=0,none=0;
  il2cpp_field_get_value(weapon,Field(klass,"m_weaponLoaded","System.Boolean"),&loaded);
  il2cpp_field_get_value(weapon,Field(klass,"m_noWeapons","System.Boolean"),&none);
  Log("[DEBUG-weapon-reload] phase=%s path=%s valid=%d nativeLoaded=%d noWeapons=%d",phase,owner.path.c_str(),int(RuntimeShapes::Scalar<unsigned char>(api.weaponValid,weapon)),int(loaded),int(none));
 }catch(const std::exception& e){Log("[DEBUG-weapon-reload] phase=%s stateReadFailed=%s",phase,e.what());}
}
#endif
void ReloadConsumers(const Owner& owner,void* root){
 // Rebind animation through ChangeAnimationConfig with resume enabled, then
 // follow AbilitySystem::_ApplyModeChange's audio and weapon ordering.
 // Reuse the game's lifecycle;
 // no Animator state, controller pointers, bones or jobs are edited here.
 if(owner.animation.Get()){unsigned char resume=1;void* args[]={owner.animationData.Get(),&resume};
  Require(RuntimeShapes::Scalar<unsigned char>(api.animationChange,owner.animation.Get(),args),"game animation rebind failed");VerifyAnimation(owner,root);}
 // ChangeAnimationConfig invokes CharacterAnimationComponent.ReleaseInternal,
 // which clears born/custom perform preloads even when resuming animation.
 // SetupAnimation does not repeat OnStart. Restore the two configured native
 // preload lists from OnStart before gameplay can inherit its next temporary
 // object; their resource handles must outlive the outgoing perform's loader.
 // Do not replay all of OnStart (event subscriptions), pin assets ourselves,
 // or suppress Bundle unload. The game selects paths and owns these handles.
 if(!owner.viewPart&&Inherits(owner.animation.Get(),"Beyond.Gameplay.View","CharacterAnimationComponent")){
  auto started=std::chrono::steady_clock::now();
  Call(api.animationIdlePreload,owner.animation.Get());Call(api.animationDashPreload,owner.animation.Get());
  Log("[FULL-RELOAD-PERFORM-PRELOAD] path=%s nativeConfiguredLists=1 elapsedMs=%.3f",owner.path.c_str(),std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count());
 }
#if defined(EIEM_DIAGNOSTICS)
 TraceAnimationLinks(owner,root,"after-rebind");
 TracePerformance(owner,"after-rebind");
#endif
 if(owner.audio.Get())Call(api.audioInvalidate,owner.audio.Get());
 // The game refreshes mount nodes before ReloadWeapon starts asynchronous
 // model requests. Reversing them lets those requests retain retired nodes.
 if(owner.weapons.Get()){
#if defined(EIEM_DIAGNOSTICS)
  ProbeWeaponState(owner,"before-remount");
#endif
  Call(api.weaponMounts,owner.weapons.Get());unsigned char all=1;void* args[]={&all};Call(api.weaponReload,owner.weapons.Get(),args);
#if defined(EIEM_DIAGNOSTICS)
  ProbeWeaponState(owner,"after-reload-request");
#endif
 }
 if(!owner.viewPart)Log("[FULL-RELOAD-CONSUMERS] path=%s animation=%d nativeConfigRebind=%d weapons=%d audio=%d",owner.path.c_str(),int(bool(owner.animation.Get())),int(bool(owner.animation.Get())),int(bool(owner.weapons.Get())),int(bool(owner.audio.Get())));
}
using AssetIdentity=std::map<std::string,std::pair<int,std::map<std::string,int>>>;
AssetIdentity PrefabAssetIdentity(void* root,const Plan& plan){
 AssetIdentity identity;size_t ordinal=0;
 std::map<std::pair<void*,std::string>,std::map<std::string,int>> materialTextures;
 for(const auto& r:Components(root)){auto renderer=r.Get();auto key="renderer/"+std::to_string(ordinal++);auto mesh=Ref::Make(RuntimeShapes::SourceMesh(renderer),false);
  if(!RuntimeShapes::Alive(mesh.Get())){identity.emplace(key,std::make_pair(0,std::map<std::string,int>{}));continue;}
  auto marker=String(Call(RuntimeShapes::api.name,mesh.Get()));auto part=plan.parts.find(marker);
  if(part==plan.parts.end()){
   // Renderers outside the candidate's authored part table still need complete
   // Material/Texture identity checks. Enumerate their public properties.
   std::map<std::string,int> textures;auto materials=Ref::Make(Call(api.materials,renderer),false);size_t slot=0;
   for(auto material:ReferenceArray(materials.Get())){auto prefix="material/"+std::to_string(slot++)+"/";
    if(!RuntimeShapes::Alive(material)){textures.emplace(prefix+"null",0);continue;}
    auto key=std::make_pair(material,std::string{});auto cached=materialTextures.find(key);
    if(cached==materialTextures.end()){std::map<std::string,int> values;
     auto shader=Call(api.shader,material);values.emplace("shader",RuntimeShapes::Alive(shader)?Id(shader):0);
     auto ids=Ref::Make(Call(api.textureIds,material),false);size_t count=0;
     Require(ArrayLength(ids.Get(),&count),"reload public Texture property ID array absent");
     for(auto property:RuntimeShapes::Array<int32_t>(ids.Get(),count)){void* args[]={&property};auto texture=Call(api.textureById,material,args);
      Require(values.emplace("textureId/"+std::to_string(property),RuntimeShapes::Alive(texture)?Id(texture):0).second,"reload duplicate public Texture property ID");}
     cached=materialTextures.emplace(std::move(key),std::move(values)).first;
    }
    for(const auto& value:cached->second)textures.emplace(prefix+value.first,value.second);
   }identity.emplace(key,std::make_pair(Id(mesh.Get()),std::move(textures)));continue;
  }
  auto materials=Ref::Make(Call(api.materials,renderer),false);auto material=ReferenceArray(materials.Get(),1).front();std::map<std::string,int> textures;
  auto materialKey=std::make_pair(material,part->second.material);auto cached=materialTextures.find(materialKey);
  if(cached==materialTextures.end()){std::map<std::string,int> values;
   for(const auto& slot:plan.materials.at(part->second.material).slots){if(!slot.local)continue;auto property=Ref::Make(il2cpp_string_new(slot.property.c_str()),false);void* args[]={property.Get()};values.emplace(slot.property,slot.nonnull?Id(Call(api.texture,material,args)):0);}
   cached=materialTextures.emplace(std::move(materialKey),std::move(values)).first;
  }textures=cached->second;
  identity.emplace(key,std::make_pair(Id(mesh.Get()),std::move(textures)));
 }return identity;
}
std::string RendererOwnershipError(const RuntimeShapes::Bound& binding,const Attempt& a){
 // Report only the rejected binding and its existing ownership records. This
 // must not discover scene Renderers or turn an unknown consumer into an owner.
 auto renderer=binding.renderer.Get();
 std::string reason="live Renderer has no recorded game model-part lifecycle; rendererId="+std::to_string(Id(renderer));
 reason+=" name="+String(Call(RuntimeShapes::api.name,renderer))+" marker="+binding.marker;
 reason+=" modelReady="+std::to_string(binding.modelReady)+" capturedOwners="+std::to_string(a.owners.size());
 std::set<void*> ancestors;
 for(auto transform=Call(RuntimeShapes::api.transform,renderer);RuntimeShapes::Alive(transform);transform=Call(api.parent,transform)){
  if(!ancestors.insert(transform).second){reason+=" ancestorCycle=1";break;}
  auto object=Call(api.componentGo,transform);
  reason+=" ancestor="+String(Call(RuntimeShapes::api.name,transform))+"#"+std::to_string(Id(object));
 }
 auto under=[&](void* root){return RuntimeShapes::Alive(root)&&ancestors.count(Call(api.goTransform,root));};
 for(const auto& part:liveParts)if(under(part.second.root.Get()))reason+=" recordedPart="+part.second.path;
 for(const auto& ui:liveUIModels)if(under(ui.second.root.Get()))reason+=" recordedUI="+ui.second.path;
 for(const auto& lease:sourceLeases)if(under(lease.second.source.Get()))reason+=" sourcePrefabAsset="+lease.first;
 auto assets=[&](const Attempt& value,const char* kind){for(size_t i=0;i<value.assets.size();++i)if(under(value.assets[i].prefab.Get()))
  reason+=std::string(" ")+kind+"="+value.prepared->plan->roots.at(i).path;};
 assets(a,"preparedPrefabAsset");auto activeAttempt=std::atomic_load(&activeNative);if(activeAttempt&&activeAttempt.get()!=&a)assets(*activeAttempt,"activePrefabAsset");
 return reason;
}
void DiscoverOwners(Attempt& a){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::ReloadOwners);performance.hit=true;
 std::set<void*> seen,coveredRoots;
 auto world=[&](void* model,void* entity,void* expectedRoot=nullptr,void* expectedPart=nullptr){
  Require(model&&entity&&Call(api.modelEntity,model)==entity&&Call(api.modelCom,entity)==model,"reload component/entity owner differs");
  if(!seen.insert(model).second)return;
  auto path=String(Call(api.getPath,model));auto root=Call(api.getModel,model);if(!RuntimeShapes::Alive(root))return;
  if(!FindRoot(*a.prepared->plan,path)){Log("[FULL-RELOAD-OWNER-SKIP] modelPath=%s exactPrefabRootAbsent=1",path.c_str());return;}
  Require(!RuntimeShapes::Scalar<unsigned char>(api.released,entity),"reload entity already released");
  auto part=ReadObject(model,"m_mainPart","Beyond.Gameplay.View.ComplexModelViewPart");Require(part,"reload main model part missing");
  Require((!expectedRoot||expectedRoot==root)&&(!expectedPart||expectedPart==part),"reload recorded model part/root owner differs");
  Require(ReadObject(part,"m_model","UnityEngine.GameObject")==root,"reload main part/model root differs");
  auto cfg=PartConfig(part);unsigned char persistent=0;il2cpp_field_get_value(cfg.Get(),Field(il2cpp_object_get_class(cfg.Get()),"usePersistentPool","System.Boolean"),&persistent);
  Require(!persistent,"persistent model pool requires a separate verified invalidation entry");
  Owner owner;owner.entity=Ref::Make(entity,false);owner.component=Ref::Make(model,false);owner.root=Ref::Make(root,false);owner.path=path;owner.pathHash=Path(path);owner.oldRootId=Id(root);owner.originalMeshes=MeshProfile(root);CaptureConsumers(owner);a.owners.push_back(std::move(owner));coveredRoots.insert(root);
 };
 // Game load callbacks record vanilla and authored instances alike, before
 // any Mod is added. Enumerate those model parts, never scene Renderers or
 // helper links from unrelated weapon/effect/capture consumers.
 for(auto it=liveParts.begin();it!=liveParts.end();){auto part=it->second.part.Get(),root=it->second.root.Get();
  // An asynchronous creation may already be using the previous prefab.
  // Keep the weak record, but never commit over an affected unfinished load;
  // otherwise its old root could appear after the new generation publishes.
  // Other paths are independent and do not block this transaction.
  if(part&&!it->second.root.handle){auto cfg=PartConfig(part);auto path=String(ReadObject(cfg.Get(),"modelPath","System.String"));
   Require(!FindRoot(*a.prepared->plan,path),"reload matching model part is still loading; retry F10 after it finishes");++it;continue;
  }
  if(!part||!RuntimeShapes::Alive(root)||ReadObject(part,"m_model","UnityEngine.GameObject")!=root){it=liveParts.erase(it);continue;}
  auto& live=it++->second;if(coveredRoots.count(root)||!FindRoot(*a.prepared->plan,live.path))continue;
  Require(live.ownerRecorded,"reload model part load ownership was not recorded; path="+live.path+
          " partType="+std::string(il2cpp_class_get_name(il2cpp_object_get_class(part)))+
          " rootId="+std::to_string(Id(root)));
  Require(live.ownershipError.empty(),"reload model part ownership unavailable: "+live.ownershipError);
  if(live.model.handle){auto model=live.model.Get();Require(model,"reload recorded model owner retired");
   world(model,Call(api.modelEntity,model),root,part);continue;
  }
  Require(!live.persistent,"display persistent pool invalidation unavailable");
  Owner owner;owner.viewPart=true;owner.component=Ref::Make(part,false);owner.root=Ref::Make(root,false);owner.path=live.path;owner.pathHash=Path(live.path);owner.oldRootId=Id(root);owner.originalMeshes=MeshProfile(root);owner.config=PartConfig(part);a.owners.push_back(std::move(owner));coveredRoots.insert(root);
 }
 // Every completed authored Renderer must belong to a captured game
 // lifecycle owner. No direct GameObject replacement behind a UI controller.
 for(const auto& request:pendingUIModels)Require(!FindRoot(*a.prepared->plan,request.second),"reload matching UI model is still loading; retry F10 after it finishes");
 for(auto it=liveUIModels.begin();it!=liveUIModels.end();){auto root=it->second.root.Get(),loader=it->second.loader.Get();
  if(!loader||!RuntimeShapes::Alive(root)||!UIOwns(loader,root)){it=liveUIModels.erase(it);continue;}
  const auto& live=it++->second;if(!FindRoot(*a.prepared->plan,live.path)||coveredRoots.count(root))continue;
  Require(!live.parent.handle||RuntimeShapes::Alive(live.parent.Get()),"UI model parent retired");
  Owner owner;owner.uiModel=true;owner.viewPart=true;owner.component=Ref::Make(loader,false);owner.root=Ref::Make(root,false);owner.uiLoadedRoot=owner.root;
  owner.uiParent=live.parent;owner.uiCallback=live.callback;owner.path=live.path;owner.pathHash=Path(live.path);owner.oldRootId=Id(root);owner.originalMeshes=MeshProfile(root);
  owner.uiPage=CaptureUIPage(loader,root);Require(BindUIPage(owner.uiPage),"UI page does not own its recorded model");
  a.owners.push_back(std::move(owner));coveredRoots.insert(root);
 }
 for(const auto& binding:RuntimeShapes::bound){
  // Material initialization also registers prepared/pool instances. Only
  // model completion activates their controls; they are not live owners.
  // Matching in-flight model parts and UI requests are guarded above.
  if(!binding.second.modelReady)continue;
  auto renderer=binding.second.renderer.Get();if(!RuntimeShapes::Alive(renderer))continue;auto transform=Call(RuntimeShapes::api.transform,renderer);bool covered=false;
  for(auto root:coveredRoots){auto rt=Call(api.goTransform,root);void* args[]={rt};covered=covered||transform==rt||RuntimeShapes::Scalar<unsigned char>(api.isChild,transform,args);}
  if(!covered){auto reason=std::string("live Renderer has no recorded game model-part lifecycle");
   try{reason=RendererOwnershipError(binding.second,a);}catch(const std::exception& e){reason+="; ownershipDescriptionUnavailable="+std::string(e.what());}
   throw std::runtime_error(reason);
  }
 }
 auto worlds=std::count_if(a.owners.begin(),a.owners.end(),[](const auto& owner){return !owner.viewPart;});
 Log("[FULL-RELOAD-OWNERS] currentWorldOwners=%zu liveDisplayOwners=%zu recordedPartOwners=1 sceneRendererDiscovery=0 typedOwnerAndParentVerified=1",size_t(worlds),a.owners.size()-size_t(worlds));
}
void* ModelManager(){return ReadManager(api.modelManager);}
void Follow(const Owner& owner){if(owner.viewPart)return;auto effects=Ref::Make(ReadManager(api.effectManager),false);Require(effects.Get(),"reload EffectManager unavailable");void* args[]={owner.entity.Get()};Call(api.follow,effects.Get(),args);}
void DiscardPool(void* manager,uint64_t hash){
 Require(manager&&api.discard&&api.pathHashField,"model pool hash invalidation API unavailable");
 uint32_t alignment=0;auto size=il2cpp_class_value_size(api.pathClass,&alignment);
 auto fieldOffset=il2cpp_field_get_offset(api.pathHashField);Require(size>0&&fieldOffset>=2*sizeof(void*),"StringPathHash value layout unavailable");
 auto offset=size_t(fieldOffset-2*sizeof(void*));Require(offset+sizeof(hash)<=size,"StringPathHash hash field outside value layout");
  Bytes pathValue(size);memcpy(pathValue.data()+offset,&hash,sizeof(hash));
  EiemModelPoolDiscard::Discard({api.discard,api.discardHasUnloadImmediately},manager,pathValue.data(),
   [&](void* method,void* receiver,void** callArgs){Call(method,receiver,callArgs);});
}
void AbortUIStaging(Attempt& a){
 if(!a.uiStaged)return;
 // During the asynchronous wait public routes already belong to the old
 // generation. Preserve any additional game sources observed in that time.
 if(a.previousRoutes&&std::atomic_load(&routes)==a.nextRoutes)StoreRoutes(a.previousRoutes);
 CancelUIModels(a);a.uiStaged=false;
}
void CheckUIOwners(const Attempt& a){
 auto covered=[&](void* root){return std::any_of(a.owners.begin(),a.owners.end(),[&](const auto& owner){return owner.root.Get()==root;});};
 for(const auto& owner:a.owners){Require(RuntimeShapes::Alive(owner.root.Get())&&CurrentRoot(owner)==owner.root.Get(),"reload owner changed while UI creation was pending");
  if(owner.uiModel)Require(UIOwns(owner.component.Get(),owner.root.Get())&&BindUIPage(owner.uiPage)&&(!owner.uiParent.handle||RuntimeShapes::Alive(owner.uiParent.Get())),"UI page released its displayed model while reload was pending");}
 for(const auto& live:liveParts){auto part=live.second.part.Get(),root=live.second.root.Get();if(!part)continue;
  if(!live.second.root.handle){auto cfg=PartConfig(part);Require(!FindRoot(*a.prepared->plan,String(ReadObject(cfg.Get(),"modelPath","System.String"))),"matching model began loading while UI reload was pending");}
  else if(RuntimeShapes::Alive(root)&&FindRoot(*a.prepared->plan,live.second.path))Require(covered(root),"matching model appeared while UI reload was pending");
 }
 for(const auto& live:liveUIModels)if(RuntimeShapes::Alive(live.second.root.Get())&&FindRoot(*a.prepared->plan,live.second.path))Require(covered(live.second.root.Get()),"matching UI model appeared while reload was pending");
 for(const auto& request:pendingUIModels)if(!uiReloadRequests.count(request.first))Require(!FindRoot(*a.prepared->plan,request.second),"matching UI page began loading while reload was pending");
}
void Rebuild(Attempt& a){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::ReloadRebuild);performance.hit=true;
 auto rebuildStarted=NativeBundle::Clock();double ownerReleaseMs=0,discardPoolsMs=0,ownerLoadMs=0,publicationMs=0;
 if(a.uiStaged)try{
  CheckUIOwners(a);bool waiting=false;
  for(const auto& owner:a.owners)if(owner.uiModel){Require(owner.uiRequest&&!owner.uiRequest->cancelled,"game cancelled the UI reload request");Require(owner.uiRequest->error.empty(),owner.uiRequest->error);waiting=waiting||!owner.uiRequest->completed;}
  if(waiting){a.phase=Phase::UIWait;Log("[FULL-RELOAD-REBUILD-COST] stage=ui-wait owners=%zu totalMs=%.6f",a.owners.size(),NativeBundle::Ms(rebuildStarted));return;}
 }catch(...){AbortUIStaging(a);throw;}
 Require(a.prepared->base==generation.load(),"reload publication generation is stale");
 // Only directory membership/file metadata is inspected here; native input
 // parsing and hashing remain on the disk worker. Never publish a set whose
 // authors were added/removed after F10's offline preflight.
 Require(AuthorFilesUnchanged(*a.prepared),"reload author set/files changed after preflight");
 auto previous=std::atomic_load(&routes);auto next=std::make_shared<Routes>(*previous);PruneRoutes(*next);
 for(const auto& route:*next)if(auto expected=FindRoot(*a.prepared->plan,route.path)){
  auto index=size_t(expected-a.prepared->plan->roots.data());
  Require(RuntimeShapes::Alive(a.assets.at(index).prefab.Get()),"matching cached prefab appeared after native preparation");
 }
 for(size_t i=0;i<a.assets.size();++i){auto source=a.leases[i].source.Get(),candidate=a.assets[i].prefab.Get();if(!candidate)continue;Require(Id(source)!=Id(candidate),"reload native prefab aliases original");
  RetargetRoutes(*next,a.prepared->plan->roots.at(i).path,source,a.assets[i].prefab);
 }
 // Preallocate everything used after publication, and preserve live controls.
 RuntimeControls::MergeLive(a.prepared->controls);auto manager=Ref::Make(ModelManager(),false);Require(manager.Get(),"reload ModelManager unavailable");
 auto effectManager=Ref::Make(ReadManager(api.effectManager),false);
 Require(effectManager.Get(),"reload EffectManager unavailable");
 std::vector<Ref> poolPaths;for(const auto& root:a.prepared->plan->roots)poolPaths.push_back(Path(root.path));
 for(const auto& owner:a.owners){Require(CurrentRoot(owner)==owner.root.Get()&&Id(owner.root.Get())==owner.oldRootId&&(owner.viewPart||!RuntimeShapes::Scalar<unsigned char>(api.released,owner.entity.Get())),"reload owner changed after preflight");}
 a.previousRoutes=previous;a.nextRoutes=next;
 if(!a.uiStaged){
  a.uiStaged=true;
  // Source leases are already complete. Submit UI instantiation through the
  // candidate route, then restore public routes while Unity finishes its job.
  // The old UI instance and page callback are untouched during this wait.
  auto before=rebuilding;rebuilding=&a;StoreRoutes(a.nextRoutes);
  try{for(auto& owner:a.owners)if(owner.uiModel){auto expected=FindRoot(*a.prepared->plan,owner.path);Require(expected,"UI request has no prepared prefab root");auto index=size_t(expected-a.prepared->plan->roots.data());owner.uiRequest=LoadUIModel(owner.component.Get(),owner.path,owner.uiParent.Get(),nullptr,a.assets.at(index).prefab);}}
  catch(...){rebuilding=before;AbortUIStaging(a);throw;}
  rebuilding=before;StoreRoutes(previous);
 }
 try{
  CheckUIOwners(a);
  bool pendingUI=false;
  for(const auto& owner:a.owners)if(owner.uiModel){
   const auto& request=owner.uiRequest;Require(request&&!request->cancelled,"game cancelled the UI reload request");
   Require(request->error.empty(),request->error);pendingUI=pendingUI||!request->completed;
  }
  if(pendingUI){a.phase=Phase::UIWait;Log("[FULL-RELOAD-UI-WAIT] oldModelsRetained=1 frameCanContinue=1");return;}
  // Verify all new UI models before releasing any world or UI instance and
  // before allowing a panel callback to change its model reference.
  for(const auto& owner:a.owners)if(owner.uiModel){
   auto root=owner.uiRequest->root.Get();Require(RuntimeShapes::Alive(root)&&Id(root)!=owner.oldRootId,"UI reload returned the displayed root");
   const auto* expected=FindRoot(*a.prepared->plan,owner.path);Require(expected,"UI reload root disappeared");
   VerifyPrefab(root,*a.prepared->plan,*expected,true);
   auto index=size_t(expected-&a.prepared->plan->roots.front());
   Require(PrefabAssetIdentity(root,*a.prepared->plan)==PrefabAssetIdentity(a.assets.at(index).prefab.Get(),*a.prepared->plan),"UI reload references old Mesh/Texture resources");
  }
 }catch(...){AbortUIStaging(a);throw;}
 a.exposed=true;StoreRoutes(a.nextRoutes);
 struct Scope {bool paused=RuntimeShapes::registrationPaused;Scope(Attempt* a){rebuilding=a;RuntimeShapes::registrationPaused=true;}
  void Resume(){rebuilding=nullptr;RuntimeShapes::registrationPaused=paused;}~Scope(){Resume();}}scope(&a);
 try{
  // Release every live owner before invalidating any shared path pool. Also
  // discard matched idle-only paths, so opening the UI later cannot reuse an
  // old pooled root that escaped the currently visible owner enumeration.
  auto stage=NativeBundle::Clock();for(size_t i=0;i<a.owners.size();++i){const auto& owner=a.owners[i];if(owner.uiModel)continue;a.mutated=i+1;ReleaseConsumers(owner);RemoveOwner(owner);}ownerReleaseMs=NativeBundle::Ms(stage);
  stage=NativeBundle::Clock();for(const auto& path:poolPaths)DiscardPool(manager.Get(),path);discardPoolsMs=NativeBundle::Ms(stage);
  stage=NativeBundle::Clock();
  for(auto& owner:a.owners){
   if(owner.uiModel)continue;
   // This pair and follow-effect refresh are the audited game's own same-ID
   // lifecycle, excluding SetModelId's same-ID early return. No field edits.
   auto before=a.cloneCount;LoadOwner(owner);
   auto root=CurrentRoot(owner);Require(RuntimeShapes::Alive(root)&&Id(root)!=owner.oldRootId,"reload model pool returned old root");
   Require(a.cloneCount>before,"game-owned rebuild did not instantiate routed prefab");
   const auto* expected=FindRoot(*a.prepared->plan,owner.path);Require(expected,"reload owner root disappeared after preflight");
   VerifyPrefab(root,*a.prepared->plan,*expected,true);
   auto index=size_t(expected-&a.prepared->plan->roots.front());
   Require(PrefabAssetIdentity(root,*a.prepared->plan)==PrefabAssetIdentity(a.assets.at(index).prefab.Get(),*a.prepared->plan),"reload model references old Mesh/Texture resources");
   ReloadConsumers(owner,root);Follow(owner);
   Log("[FULL-RELOAD-MIGRATED] path=%s oldRootId=%d newRootId=%d candidateCloneObserved=1 gameOwnsInstance=1",owner.path.c_str(),owner.oldRootId,Id(root));
  }
  for(const auto& owner:a.owners)if(owner.uiModel){
   LoadOwner(owner);
   Log("[FULL-RELOAD-MIGRATED] path=%s oldRootId=%d newRootId=%d verifiedAsyncCandidate=1 gameOwnsInstance=1",owner.path.c_str(),owner.oldRootId,Id(CurrentRoot(owner)));
  }
  ownerLoadMs=NativeBundle::Ms(stage);
 }catch(...){
  StoreRoutes(previous);bool restored=true;
  CancelUIModels(a);a.uiStaged=false;
  for(auto& owner:a.owners)if(owner.uiModel&&CurrentRoot(owner)!=owner.root.Get())try{
   Require(UIOwns(owner.component.Get(),owner.root.Get())&&BindUIPage(owner.uiPage,owner.root.Get()),"reload rollback UI page did not retain its original instance");
   RemoveOwner(owner);owner.uiLoadedRoot=owner.root;
   RecordUIModel(owner.component.Get(),owner.root.Get(),owner.path,owner.uiParent.Get(),owner.uiCallback.Get());
  }catch(const std::exception& e){restored=false;Log("[FULL-RELOAD-ROLLBACK-GAP] uiPage=%s rootsAndLeasesRetained=1",e.what());}
  for(size_t i=0;i<a.mutated;++i)try{
   auto& owner=a.owners[i];if(owner.uiModel)continue;ReleaseConsumers(owner);RemoveOwner(owner);DiscardPool(manager.Get(),owner.pathHash);LoadOwner(owner);
   auto restoredRoot=CurrentRoot(owner);Require(RuntimeShapes::Alive(restoredRoot),"reload rollback original root missing");ReloadConsumers(owner,restoredRoot);Follow(owner);
   Require(MeshProfile(restoredRoot)==owner.originalMeshes,"reload rollback original native Mesh identity/coverage differs");
  }catch(const std::exception& e){restored=false;Log("[FULL-RELOAD-ROLLBACK-GAP] reason=%s rootsAndLeasesRetained=1",e.what());}
  scope.Resume();
  for(const auto& owner:a.owners)if(owner.uiModel)try{RuntimeShapes::RegisterModel(CurrentRoot(owner));}catch(const std::exception& e){restored=false;Log("[FULL-RELOAD-ROLLBACK-GAP] uiControlRegistration=%s",e.what());}
  for(size_t i=0;i<a.mutated;++i)try{RuntimeShapes::RegisterModel(CurrentRoot(a.owners[i]));}catch(const std::exception& e){restored=false;Log("[FULL-RELOAD-ROLLBACK-GAP] controlRegistration=%s",e.what());}
  Log("[FULL-RELOAD-ROLLBACK] previousRoutesRestored=1 previousControlsRetained=1 ownersRestored=%d",int(restored));throw;
 }
 auto stage=NativeBundle::Clock();auto graph=a.prepared->controls.graph;RuntimeControls::Swap(a.prepared->controls);std::atomic_store(&published,graph);settings.PublishPrepared(a.prepared->config);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 RuntimeAttachments::CommitResourceGeneration(a.prepared->demandGeneration);
#endif
 RuntimeShapes::RetireAllRenderers();RuntimeShapes::cached.clear();
 // Installed original-namespace substitutions stay frozen. Future instances
 // receive generation prefabs through the exact native source route.
 auto current=a.prepared->base+1;RuntimeShapes::packageGeneration=current;RuntimeShapes::checkedGeneration=current;generation.store(current);
 scope.Resume();
 // Release the old UI root only after the game's page item accepted the new
 // root and the new controls were published. The page may have released
 // it itself; ask its actual ownership dictionary before unloading.
 for(const auto& owner:a.owners)if(owner.uiModel&&UIOwns(owner.component.Get(),owner.root.Get()))try{void* args[]={owner.root.Get()};Call(api.uiUnload,owner.component.Get(),args);}catch(const std::exception& e){Log("[FULL-RELOAD-UI-GAP] oldInstanceRelease=%s",e.what());}
 a.uiStaged=false;
 a.previousRoutes.reset();a.nextRoutes.reset();
 for(const auto& owner:a.owners)try{RuntimeShapes::RegisterModel(CurrentRoot(owner));}catch(const std::exception& e){Log("[CONTROL-RUNTIME-GAP] modelCompletionRegistration=%s",e.what());}
 if(a.prepared->testAuthor)testAuthorCommitted=true;
 if(a.prepared->rules)std::atomic_store(&resourceRules,a.prepared->rules);
 if(attempt.get()==&a)std::atomic_store(&activeNative,attempt);
 publicationMs=NativeBundle::Ms(stage);
 auto loadedRoots=std::count_if(a.assets.begin(),a.assets.end(),[](const auto& asset){return bool(asset.prefab.Get());});
 a.phase=Phase::Passed;Log("[FULL-RELOAD-REBUILD-COST] stage=committed owners=%zu poolPaths=%zu ownerReleaseMs=%.6f discardPoolMs=%.6f ownerLoadVerifyMs=%.6f publicationMs=%.6f totalMs=%.6f",
  a.owners.size(),poolPaths.size(),ownerReleaseMs,discardPoolsMs,ownerLoadMs,publicationMs,NativeBundle::Ms(rebuildStarted));
 Log("[FULL-RELOAD-COMMIT] generation=%u key=%s nativeRoots=%zu offlineRoots=%zu migrated=%zu meshParts=%zu rendererParts=%zu textures=%zu originalDependenciesLeased=1 nativeShapesPreserved=1 oldCaptureConsumersRetained=%zu gfx=0",current,a.prepared->plan->key.c_str(),size_t(loadedRoots),a.assets.size(),a.owners.size(),a.prepared->plan->meshParts,a.prepared->plan->rendererParts,a.prepared->plan->textures,RuntimeShapes::groups.size());
}
bool SelectObservedRoots(Attempt& a){
 if(a.selectionRevision==ownerRevision)return false;a.selectionRevision=ownerRevision;bool added=false;const auto& plan=*a.prepared->plan;
 std::set<std::string> routedPaths;for(const auto& route:*std::atomic_load(&routes))if(RuntimeShapes::Alive(route.source.Get())&&Id(route.source.Get())==route.sourceId)routedPaths.insert(route.path);
 for(size_t i=0;i<plan.roots.size();++i){auto observed=observedPrefabs.find(NormalizeAssetPath(plan.roots[i].path));
  bool needed=routedPaths.count(NormalizeAssetPath(plan.roots[i].path))||(observed!=observedPrefabs.end()&&RuntimeShapes::Alive(observed->second.Get()));
  for(const auto& part:liveParts)needed=needed||(RuntimeShapes::Alive(part.second.root.Get())&&SameAssetPath(part.second.path,plan.roots[i].path));
  for(const auto& model:liveUIModels)needed=needed||(RuntimeShapes::Alive(model.second.root.Get())&&SameAssetPath(model.second.path,plan.roots[i].path));
  if(needed&&a.selectedRoots.insert(i).second){a.leases[i].done=false;a.assets[i].done=false;added=true;}
 }return added;
}
void Begin(std::shared_ptr<Prepared> p){
 Require(p&&p->base==generation.load(),"reload prepared graph stale");
 auto value=std::make_shared<Attempt>();value->prepared=std::move(p);value->started=GetTickCount64();value->leases.resize(value->prepared->plan->roots.size());value->assets.resize(value->leases.size());
 value->prepared->rootHashes.clear();for(size_t i=0;i<value->prepared->plan->roots.size();++i){auto path=Path(value->prepared->plan->roots[i].path);uint64_t hash=0;il2cpp_field_get_value(path.Get(),api.pathHashField,&hash);
  Require(value->prepared->rootHashes.emplace(hash,i).second,"offline prefab root path hash collision");}
 value->selectionRevision=~ownerRevision;SelectObservedRoots(*value);attempt=std::move(value);
 Log("[FULL-RELOAD-BEGIN] key=%s inputs=%zu closure=%zu directSharedCABs=%zu nativeSubmission=awaitShortcut",attempt->prepared->plan->key.c_str(),attempt->prepared->plan->inputs.size(),attempt->prepared->plan->closure.size(),attempt->prepared->plan->shared.size());
}
std::pair<std::string,std::string> BundleIdentity(const Plan& plan,size_t index){
 const auto& input=plan.inputs.at(index);auto view=plan.viewIdentities.find(index);
 // The isolated view identity includes its proven source content and all
 // relocated CAB/external names. Byte-backed inputs use the final byte hash.
 return {input.file,view==plan.viewIdentities.end()?input.hash:(view->second.empty()?std::string{}:"view:"+view->second)};
}
bool ReuseBundle(Attempt& a,size_t index,Bundle& b){
 auto identity=BundleIdentity(*a.prepared->plan,index);if(identity.first.empty()||identity.second.empty())return false;
 auto found=bundleCache.find(identity);if(found==bundleCache.end())return false;auto shared=found->second.lock();
 if(!shared||shared->unloadCalled||!RuntimeShapes::Alive(shared->object.Get())){bundleCache.erase(found);return false;}
 Require(Id(shared->object.Get())==shared->id,"shared reload Bundle native identity changed");
 b.object=shared->object;b.id=shared->id;b.shared=std::move(shared);b.done=b.owned=true;
 a.prepared->ruleInputs.erase(index);a.prepared->ruleViews.erase(index);
 Log("[FULL-RELOAD-BUNDLE-REUSE] file=%s nativeId=%d exactInputIdentity=1 newNativeLoad=0",identity.first.c_str(),b.id);return true;
}
void CheckBundle(Attempt& a,size_t index,Bundle& b){
 Require(RuntimeShapes::Alive(b.object.Get()),"reload candidate Bundle load failed: "+a.prepared->plan->inputs.at(index).file);b.id=Id(b.object.Get());
#if defined(EIEM_DIAGNOSTICS)
 {std::lock_guard<std::mutex> lock(LoadingObservation::mutex);for(const auto& original:LoadingObservation::bundles)if(original.second.weak.Get()==original.first&&RuntimeShapes::Alive(original.first))Require(Id(original.first)!=b.id,"reload candidate Bundle aliases observed original");}
#endif
 for(const auto& previous:a.bundles)if(previous.first!=index&&previous.second.done)Require(previous.second.id!=b.id,"reload two candidate inputs alias native Bundle");
 for(const auto& r:retained)for(const auto& old:r->bundles)if(old.second.done)Require(old.second.id!=b.id,"reload generation native Bundle cache collision");
 b.done=true;b.owned=true;
 auto identity=BundleIdentity(*a.prepared->plan,index);if(!identity.first.empty()&&!identity.second.empty()){
  auto& cached=bundleCache[identity];auto live=cached.lock();Require(!live||live->unloadCalled||!RuntimeShapes::Alive(live->object.Get()),"reload bypassed an identical live Bundle lease");
  b.shared=std::make_shared<SharedBundle>();b.shared->object=b.object;b.shared->id=b.id;cached=b.shared;
 }
 Log("[FULL-RELOAD-BUNDLE] file=%s nativeId=%d namespaceIsolated=1",a.prepared->plan->inputs[index].file.c_str(),b.id);
}
std::vector<size_t> RequiredBundles(const Plan& plan,const std::set<size_t>& roots){
 if(roots.empty())return {};
 Require(plan.inputDependencies.size()==plan.inputs.size(),"reload dependency index coverage differs");
 std::set<size_t> isolated(plan.closure.begin(),plan.closure.end()),selected;std::vector<size_t> pending;
 for(auto root:roots)pending.push_back(plan.roots.at(root).input);
 while(!pending.empty()){auto input=pending.back();pending.pop_back();
  // Original dependencies retain game ownership and their original reference
  // namespace. Do not traverse them into unrelated isolated candidates.
  if(!isolated.count(input)||!selected.insert(input).second)continue;
  for(auto dependency:plan.inputDependencies.at(input)){Require(dependency<plan.inputs.size(),"compiled input dependency extent differs");pending.push_back(dependency);}
 }
 return {selected.begin(),selected.end()};
}
void EnsureObservedBundles(Attempt& a,size_t root){
 for(auto input:RequiredBundles(*a.prepared->plan,{root})){auto& bundle=a.bundles[input];if(bundle.done)continue;
  Require(!bundle.request.Get(),"observed root reached an incomplete candidate Bundle");
  if(ReuseBundle(a,input,bundle))continue;
  if(a.prepared->rules){auto view=a.prepared->ruleViews.find(input);if(view!=a.prepared->ruleViews.end())bundle.object=Ref::Make(NativeBundle::LoadView(view->second,0,false),false);
   else bundle.object=Ref::Make(NativeBundle::LoadBytes(a.prepared->ruleInputs.at(input),0,false),false);
  }else {auto bytes=std::make_shared<const EiemNativeInput::Bytes>(a.prepared->files.at(input)->BytesLocked());bundle.object=Ref::Make(NativeBundle::LoadBytes(bytes,0,false),false);}
  CheckBundle(a,input,bundle);a.prepared->ruleInputs.erase(input);a.prepared->ruleViews.erase(input);
 }
}
void Step(Attempt& a){
 const auto& plan=*a.prepared->plan;Require(a.prepared->base==generation.load(),"reload active generation became stale");
 if(a.phase==Phase::Owners||a.phase==Phase::Rebuild||a.phase==Phase::UIWait){auto current=std::atomic_load(&latest);auto ticket=std::atomic_load(&requested);
  Require(current&&*current==a.prepared->pointer&&(!ticket||ticket->clock<=a.requestClock),"reload candidate/request superseded before live mutation");
 }
 const auto start=NativeBundle::Clock();auto budget=[&]{return NativeBundle::Ms(start)<2.;};
 switch(a.phase){
 case Phase::AwaitRequest:return;
 case Phase::Leases:{
  size_t completed=0;for(size_t i=0;i<a.leases.size()&&budget();++i){auto& l=a.leases[i];if(l.done){++completed;continue;}
   if(!a.selectedRoots.count(i)){l.done=true;a.assets[i].done=true;++completed;continue;}
   if(!l.handle.Get()){
    auto existing=sourceLeases.find(plan.roots[i].path);
    if(existing!=sourceLeases.end()&&existing->second.done&&RuntimeShapes::Alive(existing->second.source.Get())){l=existing->second;++completed;continue;}
    l.pathHash=Path(plan.roots[i].path);void* args[]={Self(l.pathHash,api.pathClass),prefabType.Get(),api.rootCategory.Data(),api.priority.Data()};l.handle=Ref::Make(Call(api.load,nullptr,args),false);Require(l.handle.Get(),"reload resource lease handle null");}
   if(!RuntimeShapes::Scalar<unsigned char>(api.done,Self(l.handle,api.handleClass)))continue;
   l.done=true;Require(!RuntimeShapes::Scalar<unsigned char>(api.error,Self(l.handle,api.handleClass)),"reload original prefab game resource lease failed: "+plan.roots[i].path);
   {SourceReadScope scope;l.source=Ref::Make(Call(api.get,Self(l.handle,api.handleClass)),false);}Require(RuntimeShapes::Alive(l.source.Get()),"reload source prefab missing after game lease");
   l.shared=true;sourceLeases[plan.roots[i].path]=l;
   Log("[FULL-RELOAD-LEASE] path=%s sourcePrefabId=%d gameTrackedHandle=1 retained=1",plan.roots[i].path.c_str(),Id(l.source.Get()));++completed;
  }if(completed==a.leases.size()){a.cursor=0;a.phase=Phase::Bundles;}return;
 }
 case Phase::Bundles:{
  if(a.bundleRootCount!=a.selectedRoots.size()){a.neededBundles=RequiredBundles(plan,a.selectedRoots);a.bundleRootCount=a.selectedRoots.size();}
  const auto& needed=a.neededBundles;
  // Multiple in-flight Bundle opens; Prefab asset loads begin only after the
  // entire dependency closure is registered. No two-frame floor per Bundle.
  size_t inFlight=0;for(const auto& row:a.bundles)if(row.second.request.Get()&&!row.second.done)++inFlight;
  for(auto index:needed){if(!budget())break;auto& b=a.bundles[index];if(b.done)continue;
   if(b.request.Get()&&RuntimeShapes::Scalar<unsigned char>(NativeBundle::api.done,b.request.Get())){
    b.bytes={};b.object=Ref::Make(Call(NativeBundle::api.bundle,b.request.Get()),false);CheckBundle(a,index,b);--inFlight;
   }
  }
  for(auto index:needed){if(!budget()||inFlight>=4)break;auto& b=a.bundles[index];if(b.done||b.request.Get())continue;
   if(ReuseBundle(a,index,b))continue;
   if(a.prepared->rules){auto view=a.prepared->ruleViews.find(index);if(view!=a.prepared->ruleViews.end())b.request=Ref::Make(NativeBundle::LoadView(view->second,0,true),false);else{auto bytes=a.prepared->ruleInputs.at(index);b.request=Ref::Make(NativeBundle::LoadBytes(bytes,0,true),false);}}
   else{b.file=a.prepared->files.at(index);Require(bool(b.file),"reload candidate worker file lock lost");b.path=Ref::Make(il2cpp_string_new(plan.inputs[index].path.u8string().c_str()),false);
    uint32_t crc=0;uint64_t offset=0;void* args[]={b.path.Get(),&crc,&offset};b.request=Ref::Make(Call(NativeBundle::api.load,nullptr,args),false);}
   Require(b.request.Get(),"reload native bundle request null");a.prepared->ruleInputs.erase(index);a.prepared->ruleViews.erase(index);++inFlight;
  }
  bool complete=true;for(auto index:needed)complete=complete&&a.bundles.count(index)&&a.bundles.at(index).done;
  if(complete){a.cursor=0;a.phase=Phase::Assets;}return;
 }
 case Phase::Assets:{
  size_t completed=0;for(size_t i=0;i<a.assets.size()&&budget();++i){auto& asset=a.assets[i];if(asset.done){++completed;continue;}
   if(!asset.request.Get()){asset.label=Ref::Make(il2cpp_string_new(plan.roots[i].path.c_str()),false);void* args[]={asset.label.Get(),prefabType.Get()};asset.request=Ref::Make(Call(NativeBundle::api.assetLoad,a.bundles.at(plan.roots[i].input).object.Get(),args),false);Require(asset.request.Get(),"reload candidate prefab request null");}
   if(!RuntimeShapes::Scalar<unsigned char>(NativeBundle::api.done,asset.request.Get()))continue;
   asset.prefab=Ref::Make(Call(NativeBundle::api.result,asset.request.Get()),false);asset.done=true;
   Require(RuntimeShapes::Alive(asset.prefab.Get())&&Id(asset.prefab.Get())!=Id(a.leases[i].source.Get()),"reload candidate prefab missing or original cache reused");++completed;
  }if(completed==a.assets.size()){a.cursor=0;a.phase=Phase::Verify;}return;
 }
 case Phase::Verify:{
  while(a.cursor<a.assets.size()&&budget()){
   if(!a.assets[a.cursor].prefab.Get()){++a.cursor;continue;}
   if(!a.verifier)a.verifier=std::make_shared<VerifyWalk>(a.assets[a.cursor].prefab.Get(),plan,plan.roots.at(a.cursor));
   if(a.verifier->Step()){a.verifier.reset();++a.cursor;}
  }
  if(a.cursor==a.assets.size()){a.cursor=0;a.phase=Phase::Ready;Log("[FULL-RELOAD-LOADED] key=%s nativeLoadMs=%llu oldModelVisible=1",plan.key.c_str(),(unsigned long long)(GetTickCount64()-a.nativeStarted));}
  return;
 }
 case Phase::Owners:DiscoverOwners(a);a.phase=Phase::Rebuild;return;
 case Phase::Rebuild:case Phase::UIWait:Rebuild(a);return;
 default:return;
 }
}
void Frame(){
 if(!enabled||!RuntimeShapes::Main())return;
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::Reload);
#if defined(EIEM_DIAGNOSTICS)
 TracePerformanceFrame();
 TracePerformanceReleases();
#endif
 NativeBundle::CollectMemory();
 RetireSuperseded();
 std::shared_ptr<Prepared> next;{std::lock_guard<std::mutex> lock(mutex);next=pending;}
 if(next){
  if(attempt&&attempt->prepared->pointer==next->pointer&&attempt->phase!=Phase::Drained&&attempt->phase!=Phase::Reject){attempt->prepared->authorFiles=next->authorFiles;attempt->prepared->graph=next->graph;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
   attempt->prepared->demandGeneration=next->demandGeneration;
#endif
   next->ruleInputs.clear();std::lock_guard<std::mutex> lock(mutex);if(pending==next)pending.reset();}
  else if(attempt&&attempt->phase!=Phase::Passed&&attempt->phase!=Phase::Drained){AbortUIStaging(*attempt);attempt->phase=Phase::Reject;}
  else{if(attempt){if(attempt->exposed||attempt->quarantined)retained.push_back(std::move(attempt));else attempt.reset();}
   {std::lock_guard<std::mutex> lock(mutex);if(pending==next)pending.reset();}
   auto key=next->pointer.key;
   try{next->base=generation.load();Begin(std::move(next));}catch(const std::exception& e){std::atomic_store(&failedKey,std::make_shared<const std::string>(key));Log("[FULL-RELOAD-REJECT] phase=begin reason=%s",e.what());}
  }
 }
 if(!attempt)return;auto& a=*attempt;
 if(a.phase==Phase::Reject){try{Drain(a);}catch(const std::exception& e){Log("[FULL-RELOAD-DRAIN-GAP] reason=%s nativeRootsRetained=1",e.what());}return;}
 if(a.phase==Phase::Drained)return;
 auto ticket=std::atomic_load(&requested);auto current=std::atomic_load(&latest);
 if(a.phase==Phase::AwaitRequest&&current&&*current==a.prepared->pointer&&!std::atomic_load(&activeNative)){
  auto installed=std::atomic_load(&resourceRules);
  if(installed&&installed->plan&&!a.prepared->plan->key.empty()&&installed->plan->key==a.prepared->plan->key){
   // Startup substitutions already publish this exact compiled resource set
   // through the game's own loads, including future instances. Preparing a
   // second namespace changes no resource and needlessly duplicates Bundles.
   a.phase=Phase::Passed;a.prepared->ruleInputs.clear();a.prepared->ruleViews.clear();
   Log("[FULL-RELOAD-ALREADY-PUBLISHED] key=%s origin=startup nativeLoads=0 modelsRebuilt=0",a.prepared->pointer.key.c_str());
  }
 }
 if(a.phase!=Phase::Passed&&a.phase!=Phase::Reject&&a.phase!=Phase::Drained&&a.phase!=Phase::Owners&&a.phase!=Phase::Rebuild&&a.phase!=Phase::UIWait){
  if(SelectObservedRoots(a)&&a.phase!=Phase::AwaitRequest){a.cursor=0;a.verifier.reset();a.phase=Phase::Leases;}
 }
 if(a.phase==Phase::AwaitRequest&&(!liveParts.empty()||!liveUIModels.empty())&&current&&*current==a.prepared->pointer){
  bool complete=false;for(const auto& part:liveParts)complete=complete||RuntimeShapes::Alive(part.second.root.Get());
  for(const auto& model:liveUIModels)complete=complete||RuntimeShapes::Alive(model.second.root.Get());
  if(complete){a.nativeStarted=GetTickCount64();a.phase=Phase::Leases;
   Log("[FULL-RELOAD-PREWARM] key=%s loadedRoots=%zu offlineRoots=%zu resourcesNotPublished=1",a.prepared->pointer.key.c_str(),a.selectedRoots.size(),a.prepared->plan->roots.size());}
 }
 if(ticket&&ticket->config&&ticket->pointer==a.prepared->pointer&&current&&*current==ticket->pointer&&a.phase==Phase::AwaitRequest){
  a.requestClock=ticket->clock;a.nativeStarted=GetTickCount64();a.phase=Phase::Leases;
  Log("[FULL-RELOAD-LOAD] key=%s reloadShortcutReceived=1 stableWorldGate=0",a.prepared->pointer.key.c_str());
 }
 if(ticket&&ticket->config&&ticket->pointer==a.prepared->pointer&&current&&*current==ticket->pointer&&(a.phase==Phase::Ready||a.phase==Phase::Passed)){
  if(a.phase==Phase::Passed){
   // The complete directory snapshot is current and these exact resources
   // are already published. Recreating every model changes no asset and can
   // restart animation/physics jobs. Only author controls/config need refresh.
   if(!AuthorFilesUnchanged(*a.prepared)){
    std::shared_ptr<const Ticket> expected=ticket;std::atomic_compare_exchange_strong(&requested,&expected,std::shared_ptr<const Ticket>{});
    Log("[FULL-RELOAD-REJECT] phase=unchanged-preflight reason=Mod-files-changed previousGenerationRetained=%u",generation.load());return;
   }
   auto controls=ticket->controls;RuntimeControls::MergeLive(controls);RuntimeControls::Swap(controls);settings.PublishPrepared(ticket->config);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
   RuntimeAttachments::CommitResourceGeneration(ticket->demandGeneration);
#endif
   a.prepared->graph=RuntimeControls::controlGraph;std::atomic_store(&published,a.prepared->graph);
   std::shared_ptr<const Ticket> expected=ticket;std::atomic_compare_exchange_strong(&requested,&expected,std::shared_ptr<const Ticket>{});
   Log("[FULL-RELOAD-UNCHANGED] key=%s controlsRefreshed=1 nativeLoads=0 modelsRebuilt=0 requestMs=%.6f",ticket->pointer.key.c_str(),NativeBundle::Ms(ticket->clock));return;
  }
  a.prepared->base=generation.load();a.prepared->controls=ticket->controls;a.prepared->config=ticket->config;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  a.prepared->demandGeneration=ticket->demandGeneration;
#endif
  a.owners.clear();a.mutated=0;a.cloneCount=0;a.previousRoutes.reset();a.nextRoutes.reset();a.uiStaged=false;a.requestClock=ticket->clock;a.phase=Phase::Owners;
  std::shared_ptr<const Ticket> expected=ticket;std::atomic_compare_exchange_strong(&requested,&expected,std::shared_ptr<const Ticket>{});
 }
 if(a.phase==Phase::Ready||a.phase==Phase::Passed)return;
 auto start=NativeBundle::Clock();
 try{
  for(unsigned i=0;i<16&&NativeBundle::Ms(start)<2.;++i){auto phase=a.phase;auto operation=NativeBundle::Clock();Step(a);a.costs[int(phase)]+=NativeBundle::Ms(operation);
   if(a.phase==Phase::Ready||a.phase==Phase::Passed||a.phase==phase)break;
  }
  if(a.phase==Phase::Passed&&a.requestClock){Log("[FULL-RELOAD-LATENCY] key=%s requestToCommitMs=%.6f frameMainMs=%.6f rulesMaterializedOnWorker=%d",a.prepared->plan->key.c_str(),NativeBundle::Ms(a.requestClock),NativeBundle::Ms(start),int(bool(a.prepared->rules)));
   for(const auto& cost:a.costs)Log("[FULL-RELOAD-NATIVE-COST] phase=%d mainMs=%.6f",cost.first,cost.second);a.requestClock=0;}
 }catch(const std::exception& e){AbortUIStaging(a);a.error=e.what();
  // A subsequent F10 can fail owner preflight on an already committed graph.
  // Its routes, lazy templates and Bundle containers are still the active
  // generation. Keep them reusable; rebuilding the same CABs would collide.
  if(std::atomic_load(&activeNative).get()==&a){a.phase=Phase::Passed;a.requestClock=0;a.owners.clear();a.mutated=0;}
  else{a.phase=Phase::Reject;std::atomic_store(&failedKey,std::make_shared<const std::string>(a.prepared->pointer.key));}
  Log("[FULL-RELOAD-REJECT] phase=native reason=%s previousGenerationRetained=%u",e.what(),generation.load());}
 auto ms=NativeBundle::Ms(start);if(ms>4)Log("[FULL-RELOAD-FRAME] phase=%d mainMs=%.6f",int(a.phase),ms);
}
} // namespace FullResourceReload
