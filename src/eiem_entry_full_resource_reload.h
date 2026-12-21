#pragma once
#include <optional>
#include "eiem_model_pool_discard.h"
#include "eiem_render_assembly_description.h"
namespace Entry {
// Live game owner lifecycle registry and native reload primitives.
// No Renderer Mesh setters or private native/job memory writes are used.
namespace EffectDebug { bool HasReplacements() noexcept; void OwnerReleasing(void*) noexcept; void* RouteReplacement(const std::string&,void*) noexcept; bool IsReplacementPrefab(void*) noexcept; }
namespace RuntimeGlobalBonePoses { void OwnerReleasing(void*) noexcept; void RestoreAll() noexcept; }
namespace FullResourceReload {
using RuntimeShapes::Ref;
using namespace EiemNativeInput;
#ifndef EIEM_FULL_RELOAD_API_DEFINED
struct Lease {Ref pathHash,handle,source;bool done=false,disposed=false,shared=false,verified=false;};
#endif
struct UIModelRequest {Ref loader,callback,closure,proxy,root;std::string path,error;uint64_t pathHash=0;void* completionInfo=nullptr;int id=0;bool submitted=false,completed=false,cancelled=false,delivered=false,loaderDisposed=false;};
struct PrefabDependency {std::string path;Ref rawAsset;};
struct Owner {Ref entity,component,root,pathHash;std::string path;int oldRootId=0;bool viewPart=false;Ref config;
 Ref animation,animationData,weapons,audio,performManager;
 std::vector<PrefabDependency> prefabDependencies;
 bool directAsset=false;Ref rawAsset;
 bool uiModel=false;Ref uiParent,uiCallback,uiPage;mutable Ref uiLoadedRoot;std::shared_ptr<UIModelRequest> uiRequest;
 bool npcCrowd=false,npcSpaceShipProxy=false;std::string npcId;std::vector<uint8_t> npcMaxPotentialNullable;};
struct PrefabProxyRetainedError:std::runtime_error {using std::runtime_error::runtime_error;};
// Unity serializes asset paths with a different case than the offline
// manifest (for example `Assets/Beyond/...` versus `assets/beyond/...`).
// Paths are identity keys here, so compare their normalized form while still
// passing the manifest spelling to ResourceManager/StringPathHash.
#ifndef EIEM_FULL_RELOAD_API_DEFINED
inline std::string NormalizeAssetPath(std::string value) {
 std::replace(value.begin(),value.end(),'\\','/');
 while(value.size()>1&&value.front()=='/')value.erase(value.begin());
 std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return char(std::tolower(c));});
 return value;
}
inline bool SameAssetPath(const std::string& a,const std::string& b) {
 return NormalizeAssetPath(a)==NormalizeAssetPath(b);
}
#endif
void RememberPrefabProxy(uint64_t hash,void* proxy,void* source=nullptr);
size_t InvalidatePrefabProxyCache(uint64_t hash,const std::string& path);
size_t InvalidatePrefabProxyCache(uint64_t hash,const std::string& path,bool requireObserved);
size_t InvalidatePrefabProxyCache(uint64_t hash,const std::string& path,bool requireObserved,bool logAttempt);
size_t InvalidatePrefabProxyCache(const Owner& owner);
#ifndef EIEM_FULL_RELOAD_API_DEFINED
struct NativeEnum {uint64_t bits=0;size_t width=0;void* Data(){return &bits;}};
struct ObjectField {void* field=nullptr;bool isStatic=false;};
struct Api {
 void *pathClass=nullptr,*handleClass=nullptr,*toPath=nullptr,*load=nullptr,*done=nullptr,*error=nullptr,*get=nullptr,*dispose=nullptr,*handlePath=nullptr,*assetSync=nullptr;
 NativeEnum rootCategory,priority;
 void *prefabType=nullptr,*rendererType=nullptr;
 void *components=nullptr,*materials=nullptr,*texture=nullptr,*textureIds=nullptr,*textureById=nullptr,*shader=nullptr,*width=nullptr,*height=nullptr,*mips=nullptr;
 void *shaderSupported=nullptr,*materialPassCount=nullptr,*materialKeywords=nullptr;
 void *getModel=nullptr,*getPath=nullptr,*modelCom=nullptr,*modelEntity=nullptr,*delegateTarget=nullptr,*released=nullptr,*entityIsHide=nullptr;
 void *compIsPaused=nullptr,*compIsHidden=nullptr;
 void *entityNpcCrowd=nullptr,*npcCrowdId=nullptr,*npcCrowdAvatarField=nullptr;
 void *npcCrowdOnRelease=nullptr,*npcCrowdOnPreInit=nullptr,*npcCrowdInitSelf=nullptr;
 void *npcAvatarGetModel=nullptr,*npcAvatarStart=nullptr;
 void *gameInstancePlayer=nullptr;
 ObjectField npcProxyMgr,npcProxyPoolMgr;
 void *npcProxyGetByNpcId=nullptr,*npcProxySpaceShipActive=nullptr,*npcProxySpaceShipDeactive=nullptr;
 void *npcProxyIsSpaceShip=nullptr,*npcProxyGetEntity=nullptr,*npcProxyMaxPotField=nullptr;
 size_t npcNullableBoolSize=0;
 void *npcProxyPoolRemove=nullptr;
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
 void *uiLoad=nullptr,*uiAsyncLoad=nullptr,*uiUnload=nullptr,*uiCancel=nullptr,*uiDictionaryContains=nullptr,*uiCallbackInvoke=nullptr,*uiUntrackedGet=nullptr,*uiActiveHierarchy=nullptr;
 void *uiLuaInstance=nullptr,*uiLuaDo=nullptr,*uiLuaCall=nullptr,*uiArraySet=nullptr,*uiObjectClass=nullptr;
 void *uiLuaKey=nullptr,*uiLuaEncode=nullptr,*uiLuaDecode=nullptr,*uiLuaCodeEquals=nullptr;
 void *uiLuaExceptionMessage=nullptr;
 void *proxyAsset=nullptr,*proxyHash=nullptr,*proxyGet=nullptr,*proxyPath=nullptr,*proxyInfoClass=nullptr,*proxyInfo=nullptr,*proxyAssetPath=nullptr,*proxyTryUnloadImmediately=nullptr,*proxyUnloaded=nullptr,*proxyGameObject=nullptr,*proxyWaitingUnload=nullptr,*pathHashField=nullptr;
 void *handleUntrackedField=nullptr,*handleUntrackedClass=nullptr,*untrackedAssetGet=nullptr;
 void *rawAssetUnloaded=nullptr,*rawAssetRefCount=nullptr;
 void *gameObjectClass=nullptr;
 void *componentParent=nullptr,*objectMonoEntityField=nullptr;
};
#endif
Api api;
const RuntimeControls::Spec* PrimaryRendererPart(void* owner,void* mesh,const std::string& meshName,
    uint64_t* materialScope,void** outgoingRenderer,bool* isLazyMaterial) {
 if(isLazyMaterial)*isLazyMaterial=false;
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
 bool lazy=false;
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
  uint64_t lazyScope=0;
  if(EiemMaterialSwitch::HasLazyMarker(marker,baseSize,lazyScope)){
   scope=lazyScope;
   lazy=true;
  }else{
   scope=EiemMaterialSwitch::MarkerScope(marker,baseSize);
   lazy=false;
  }
 }
 if(materialScope)*materialScope=scope;
 if(isLazyMaterial)*isLazyMaterial=lazy;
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
#ifndef EIEM_FULL_RELOAD_API_DEFINED
using PrefabOwnerRegistry::RawPrefab;
using PrefabOwnerRegistry::ControlledCloneOwner;
using PrefabOwnerRegistry::LivePart;
using PrefabOwnerRegistry::LiveHelperModel;
using PrefabOwnerRegistry::UIRequestKey;
using PrefabOwnerRegistry::LiveUIModel;
inline auto& prefabProxiesByPath = PrefabOwnerRegistry::prefabProxiesByPath;
inline auto& prefabProxySourcesByPath = PrefabOwnerRegistry::prefabProxySourcesByPath;
inline auto& rawPrefabsByPath = PrefabOwnerRegistry::rawPrefabsByPath;
inline auto& ownerRevision = PrefabOwnerRegistry::ownerRevision;
#endif
std::atomic<bool> configured{false},enabled{false},busy{false};std::mutex mutex;
using ResourceGetFn=void*(*)(void*,void*);
ResourceGetFn originalResourceGet=nullptr;
using AnimationSetupFn=bool(*)(void*,void*);
AnimationSetupFn originalAnimationSetup=nullptr;
struct PendingPerformPreload {Ref animation;std::string path;};
std::unordered_map<void*,PendingPerformPreload> pendingPerformPreloads;
thread_local void* activeChangeConfigAnim=nullptr;
thread_local bool animationSetupRanDuringChangeConfig=false;
thread_local bool reloadingPerformPreload=false;
bool CharacterAnimationSetupHook(void* self,void* info){
 const bool ok=originalAnimationSetup(self,info);
 if(!self)return ok;
 if(self==activeChangeConfigAnim){
  if(ok)animationSetupRanDuringChangeConfig=true;
  return ok;
 }
 if(!ok||pendingPerformPreloads.empty()||reloadingPerformPreload)return ok;
 auto found=pendingPerformPreloads.find(self);
 if(found==pendingPerformPreloads.end())return ok;
 PendingPerformPreload pending=std::move(found->second);
 pendingPerformPreloads.erase(found);
 if(pending.animation.Get()!=self||!RuntimeShapes::Main())return ok;
 if(!api.animationIdlePreload||!api.animationDashPreload)return ok;
 struct PreloadGuard{bool prev=reloadingPerformPreload;PreloadGuard(){reloadingPerformPreload=true;}~PreloadGuard(){reloadingPerformPreload=prev;}} guard;
 try{
  auto started=std::chrono::steady_clock::now();
  RuntimeShapes::Call(api.animationIdlePreload,self);
  RuntimeShapes::Call(api.animationDashPreload,self);
  Log("[FULL-RELOAD-PERFORM-PRELOAD-RESUMED] path=%s comp=%p nativeConfiguredLists=1 elapsedMs=%.3f",
      pending.path.c_str(),self,
      std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count());
 }catch(const std::exception& e){
  Log("[FULL-RELOAD-PERFORM-PRELOAD-GAP] path=%s comp=%p reason=%s",pending.path.c_str(),self,e.what());
 }catch(...){
  Log("[FULL-RELOAD-PERFORM-PRELOAD-GAP] path=%s comp=%p reason=unknown",pending.path.c_str(),self);
 }
 return ok;
}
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
#ifndef EIEM_FULL_RELOAD_API_DEFINED
void* Call(void*,void*,void**);
#endif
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
bool IsTrackedModelPrefabPathUtf16(void* il2cppStr) noexcept {
 __try{
  if(!il2cppStr)return false;
  const int32_t len=*reinterpret_cast<const int32_t*>(static_cast<const char*>(il2cppStr)+16);
  if(len<4)return false;
  const auto* chars=reinterpret_cast<const wchar_t*>(static_cast<const char*>(il2cppStr)+20);
  auto contains=[&](const wchar_t* needle,int32_t nlen) noexcept -> bool {
   if(len<nlen)return false;
   for(int32_t i=0;i<=len-nlen;++i){
    bool ok=true;
    for(int32_t j=0;j<nlen;++j){
     wchar_t c=chars[i+j];
     if(c==L'\\')c=L'/';
     else if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
     if(c!=needle[j]){ok=false;break;}
    }
    if(ok)return true;
   }
   return false;
  };
  // Never intercept vanilla skill/ability VFX prefabs whose paths contain chr_ (e.g.
  // assets/beyond/arts/effects/battle/character/chr_0017_yvonne/... or p_fxbat_*)!
  if(contains(L"/effects/",9)||contains(L"/abilityentities/",17)||
     contains(L"abilityentity_",14)||contains(L"/fx/",4)||contains(L"p_fx",4))return false;
  return contains(L"/characters/",12)||contains(L"/postmodels/",12)||
         contains(L"/uimodels/",10)||contains(L"/npc/",5)||contains(L"/npcs/",6)||
         contains(L"/cutscene/",10)||contains(L"/memoryshells/",14)||
         contains(L"/actors/",8)||contains(L"/actor/",7)||contains(L"/weapons/",9)||
         contains(L"/weapon/",8)||contains(L"wpn_",4)||
         contains(L"/enemies/",9)||contains(L"/enemy/",7)||
         contains(L"eny_",4)||contains(L"enemy_",6)||
         contains(L"/avatar/",8)||contains(L"chr_",4)||
         contains(L"/timeline/",10)||contains(L"/story/",7);
 }__except(EXCEPTION_EXECUTE_HANDLER){return true;}
}
void* ProxyGet(void* self){auto source=originalProxyGet(self);if(readingSource||!enabled||!source)return source;
 if(api.gameObjectClass&&il2cpp_object_get_class(source)!=api.gameObjectClass)return source;
 const bool needRepl=EffectDebug::HasReplacements();
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 const bool needObs=DemandLoadingProbe::HasObservedMeshTargets();
#else
 const bool needObs=false;
#endif
 if(!needRepl&&!needObs)return source;
 if(!RuntimeShapes::Main())return source;
 if(!api.proxyPath&&(!api.proxyInfo||!api.proxyAssetPath||!api.proxyInfoClass))return source;
 try{
  const uint64_t pathHash=api.proxyHash?RuntimeShapes::Scalar<uint64_t>(api.proxyHash,self):0;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  const bool needObsNow=needObs&&!(pathHash&&DemandLoadingProbe::IsProvenanceMissHash(pathHash));
#else
  const bool needObsNow=false;
#endif
  if(!needRepl&&!needObsNow)return source;
  auto path=ProxyLogicalPath(self);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  if(needObsNow)DemandLoadingProbe::ObserveNativeMeshSource(source,path,pathHash);
#endif
  return needRepl?EffectDebug::RouteReplacement(path,source):source;}
 catch(const std::exception& e){Log("[EFFECT-PREFAB-ROUTE-GAP] phase=asset-proxy-get reason=%s gameResourcePreserved=1",e.what());return source;}catch(...){return source;}}
using CloneFn=void*(*)(void*);using CloneParentFn=void*(*)(void*,void*,bool);
CloneFn originalClone=nullptr;CloneParentFn originalCloneParent=nullptr;
using InstantiateFn=void*(*)(void*,void*,void*);using InstantiateParentFn=void*(*)(void*,void*,void*,void*);
using InstantiateAsyncFn=void*(*)(void*,int,void*,void*,void*);
InstantiateFn originalInstantiate=nullptr;InstantiateParentFn originalInstantiateParent=nullptr;
CloneParentFn originalInstantiateImmediate=nullptr;InstantiateAsyncFn originalInstantiateAsync=nullptr;
void* Routed(void* source,const char* entry="clone") noexcept {
#if defined(EIEM_MESH_TARGET_PROBE)
 MeshTargetProbe::BeforeClone(source,entry);
#endif
#if defined(EIEM_MESH_NATIVE_ACCEPTANCE)
 if(auto replacement=MeshNativeAcceptance::Route(source,entry);replacement!=source)return replacement;
#endif
 (void)entry;
 if(!source)return source;
 if(!proxyContext&&!proxyOriginalSource)return source;
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::InstantiationRoute);
 try{
  if(proxyOriginalSource&&source==proxyOriginalSource&&EffectDebug::IsReplacementPrefab(proxySource)&&RuntimeShapes::Alive(proxySource)){
   performance.hit=true;
   return proxySource;
  }
  if(proxyContext){auto routed=RouteProxySource(source);if(routed!=source)performance.hit=true;return routed;}
 }catch(const std::exception& e){if(proxyContext)Log("[FULL-RELOAD-PROXY-GAP] reason=%s gameSourcePreserved=1",e.what());}catch(...){}return source;
}
// Asset callbacks expose only inputs actually requested by the game. Discover
// provenance on that exact Prefab, without filtering the shared template.
// Weak sources never retain a Bundle or introduce a resource load.
#ifndef EIEM_FULL_RELOAD_API_DEFINED
inline auto& controlledPrefabSources = PrefabOwnerRegistry::controlledPrefabSources;
inline auto& pendingControlledClones = PrefabOwnerRegistry::pendingControlledClones;
inline auto& controlledPrefabPaths = PrefabOwnerRegistry::controlledPrefabPaths;
inline auto& pendingControlledClonePaths = PrefabOwnerRegistry::pendingControlledClonePaths;
inline auto& liveControlledClones = PrefabOwnerRegistry::liveControlledClones;
inline auto& liveMaterialClones = PrefabOwnerRegistry::liveMaterialClones;
inline auto& pendingMaterialClones = PrefabOwnerRegistry::pendingMaterialClones;
inline auto& materialCloneRevision = PrefabOwnerRegistry::materialCloneRevision;
#endif
bool Inherits(void* object,const char* ns,const char* name);
#ifndef EIEM_FULL_RELOAD_API_DEFINED
void ObservePrefabSource(void* source,const std::string& path={}) noexcept {
#else
void ObservePrefabSource(void* source,const std::string& path) noexcept {
#endif
 try{
  if(!RuntimeShapes::enabled||!RuntimeShapes::Main()||!RuntimeShapes::Alive(source)||!Inherits(source,"UnityEngine","GameObject"))return;
  for(auto it=controlledPrefabSources.begin();it!=controlledPrefabSources.end();)if(!it->second.Get()){controlledPrefabPaths.erase(it->first);it=controlledPrefabSources.erase(it);}else ++it;
  auto known=controlledPrefabSources.find(source);
  if(known!=controlledPrefabSources.end()&&known->second.Get()==source){
    if(!path.empty())controlledPrefabPaths[source]=path;
    return;
  }
  unsigned char inactive=1;void* args[]={RuntimeShapes::api.rendererType,&inactive};
  auto objects=Ref::Make(RuntimeShapes::Call(RuntimeShapes::api.modelRenderers,source,args),false);size_t count=0;
  Require(ArrayLength(objects.Get(),&count),"requested Prefab Renderer array absent");
  for(size_t i=0;i<count;++i){void* renderer=nullptr;Require(CopyRaw((char*)objects.Get()+32+i*sizeof(void*),&renderer,sizeof(renderer)),"requested Prefab Renderer element");
   if(!RuntimeShapes::Alive(renderer)||!RuntimeShapes::RendererKind(renderer))continue;
    auto mesh=RuntimeShapes::SourceMesh(renderer);bool controlled=RuntimeShapes::Match(renderer,mesh)!=nullptr;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    controlled|=!DemandLoadingProbe::ProvenNativeMeshIdentities(mesh).empty();
#endif
    if(controlled){
      controlledPrefabSources[source]=Ref::Make(source,true);
      if(!path.empty())controlledPrefabPaths[source]=path;
      return;
    }
  }
 }catch(const std::exception& e){Log("[CONTROL-RUNTIME-GAP] prefabProvenance=%s",e.what());}catch(...){}
}
bool ControlledCloneSource(void* source) noexcept {
 try{if(!RuntimeShapes::enabled||controlledPrefabSources.empty()||!RuntimeShapes::Main())return false;
  auto found=controlledPrefabSources.find(source);return found!=controlledPrefabSources.end()&&found->second.Get()==source&&RuntimeShapes::Alive(source);
 }catch(...){return false;}
}
std::string ControlledSourcePath(void* source){if(!RuntimeShapes::enabled||controlledPrefabSources.empty()||!RuntimeShapes::Main())return {};auto known=controlledPrefabSources.find(source);if(known==controlledPrefabSources.end()||known->second.Get()!=source)return {};auto found=controlledPrefabPaths.find(source);return found==controlledPrefabPaths.end()?std::string():found->second;}
#ifndef EIEM_FULL_RELOAD_API_DEFINED
using PrefabOwnerRegistry::ForgetControlledClone;
using PrefabOwnerRegistry::PruneExpiredCaches;
#endif
std::string MaterialClonePath(void* source){
 try{
  if(!proxyContext||(source!=proxySource&&source!=proxyOriginalSource))return {};
  if(!RuntimeShapes::enabled||!RuntimeShapes::Main())return {};
  const auto path=NormalizeAssetPath(proxyLogicalPath);
  if(path.empty())return {};
  if(path.find("/effects/")!=std::string::npos||
     path.find("/abilityentities/")!=std::string::npos||
     path.find("abilityentity_")!=std::string::npos||
     path.find("/fx/")!=std::string::npos||
     path.find("p_fx")!=std::string::npos)return {};
  // Always retain character/NPC/postmodel/UI clone paths even while modsHidden=1
  // so F11 unhide knows the exact logical prefab path of native NPCs and clones.
  if(!EiemCharacterMods::Character(path).empty()||
     path.find("/npc/")!=std::string::npos||
     path.find("/cutscene/")!=std::string::npos||
     path.find("/postmodels/")!=std::string::npos||
     path.find("/uimodels/")!=std::string::npos||
     path.find("/memoryshells/")!=std::string::npos)return path;
 }catch(const std::exception& error){Log("[MATERIAL-CLONE-GAP] prefab=%s",error.what());}
 return {};
}
void* CompleteControlledClone(void* instance,bool controlled,const std::string& path={}) noexcept {
 if(controlled||!path.empty())try{
  if(RuntimeShapes::Alive(instance)&&Inherits(instance,"UnityEngine","GameObject")){
   if(RuntimeStage::IsSpawningStandIn()){
    if(controlled){
     auto ready=RuntimeShapes::RegisterModel(instance);
     if(settings.DetailedDiagnostics())Log("[CONTROL-RUNTIME-CLONE] instance=%p ready=%zu stageStandIn=1",instance,ready);
    }
    return instance;
   }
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
 if(pendingControlledClones.empty())return;
 try{if(!RuntimeShapes::Main()||RuntimeShapes::registrationPaused)return;}catch(...){return;}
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
std::string ResolveClonePath(void* source,void* routed,bool controlled){
 auto path=controlled?ControlledSourcePath(routed):MaterialClonePath(source);
 if(controlled&&path.empty())path=MaterialClonePath(source);
 return path;
}
inline bool NeedsCloneIntercept() noexcept {
 return proxyContext||proxyOriginalSource!=nullptr||!controlledPrefabSources.empty();
}
void* Clone(void* source){if(!NeedsCloneIntercept())return originalClone(source);auto routed=Routed(source);auto controlled=ControlledCloneSource(routed);auto path=ResolveClonePath(source,routed,controlled);return CompleteControlledClone(originalClone(routed),controlled,path);}
void* CloneParent(void* source,void* parent,bool world){if(!NeedsCloneIntercept())return originalCloneParent(source,parent,world);auto routed=Routed(source);auto controlled=ControlledCloneSource(routed);auto path=ResolveClonePath(source,routed,controlled);return CompleteControlledClone(originalCloneParent(routed,parent,world),controlled,path);}
void* Instantiate(void* source,void* position,void* rotation){if(!NeedsCloneIntercept())return originalInstantiate(source,position,rotation);auto routed=Routed(source,"position");auto controlled=ControlledCloneSource(routed);auto path=ResolveClonePath(source,routed,controlled);return CompleteControlledClone(originalInstantiate(routed,position,rotation),controlled,path);}
void* InstantiateParent(void* source,void* parent,void* position,void* rotation){if(!NeedsCloneIntercept())return originalInstantiateParent(source,parent,position,rotation);auto routed=Routed(source,"parent-position");
#if defined(EIEM_PREFAB_ROUTE_PROBE)
 if(proxyContext&&(routed!=source||proxyLogicalPath.find("chr_0028_wulfa_postmodel.prefab")!=std::string::npos)){
  static std::atomic<unsigned> probeCount{0};if(probeCount.fetch_add(1,std::memory_order_relaxed)<32){
   Log("[DIAG-PREFAB-ROUTE] path=%s hash=%016llX source=%p routed=%p proxySource=%p originalSource=%p changed=%d",
    proxyLogicalPath.c_str(),(unsigned long long)proxyPathHash,source,routed,proxySource,proxyOriginalSource,int(source!=routed));
  }
 }
#endif
 auto controlled=ControlledCloneSource(routed);auto path=ResolveClonePath(source,routed,controlled);return CompleteControlledClone(originalInstantiateParent(routed,parent,position,rotation),controlled,path);}
void* InstantiateImmediate(void* source,void* parent,bool world){if(!NeedsCloneIntercept())return originalInstantiateImmediate(source,parent,world);auto routed=Routed(source,"immediate-parent");auto controlled=ControlledCloneSource(routed);auto path=ResolveClonePath(source,routed,controlled);return CompleteControlledClone(originalInstantiateImmediate(routed,parent,world),controlled,path);}
void* InstantiateAsync(void* source,int count,void* parent,void* position,void* rotation){
 if(!NeedsCloneIntercept())return originalInstantiateAsync(source,count,parent,position,rotation);
 auto routed=Routed(source,"async-parent");auto controlled=ControlledCloneSource(routed);auto operation=originalInstantiateAsync(routed,count,parent,position,rotation);
 auto path=ResolveClonePath(source,routed,controlled);
 if(operation&&(controlled||!path.empty()))try{
   if(!controlled)pendingMaterialClones.insert(operation);
   pendingControlledClonePaths[operation]=std::move(path);
   pendingControlledClones[operation]=Ref::Make(operation,true);
 }catch(const std::exception& e){pendingControlledClonePaths.erase(operation);pendingMaterialClones.erase(operation);Log("[CONTROL-RUNTIME-GAP] asyncCloneTrack=%s",e.what());}
 return operation;
}
#ifndef EIEM_FULL_RELOAD_API_DEFINED
void* Call(void* m,void* self=nullptr,void** args=nullptr){return RuntimeShapes::Call(m,self,args);}
#else
void* Call(void* m,void* self,void** args){return RuntimeShapes::Call(m,self,args);}
#endif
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
bool RootContains(void* parentRoot,void* childRoot);
bool HasUnownedPrefabProxy(uint64_t hash,const std::set<void*>& releasingRoots){
 auto found=prefabProxiesByPath.find(hash);if(found==prefabProxiesByPath.end())return false;
 for(const auto& observation:found->second){
  auto proxy=observation.Get();if(!CurrentPrefabProxy(proxy,hash))continue;
  if(RuntimeShapes::Scalar<unsigned char>(api.proxyWaitingUnload,proxy))continue;
  auto proxyGo=Call(api.proxyGameObject,proxy);
  if(releasingRoots.count(proxyGo))continue;
  bool contained=false;
  if(RuntimeShapes::Alive(proxyGo)){
   for(void* root:releasingRoots)if(RootContains(root,proxyGo)){contained=true;break;}
  }
  if(!contained)return true;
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
Ref prefabType,rendererType,characterAudioType,objectMonoType;
void* EntityFromComponentParent(void* comp) noexcept {
 if(!comp||!api.componentParent||!api.objectMonoEntityField||!objectMonoType.Get()||!RuntimeShapes::Alive(comp))return nullptr;
 try{
  void* args[]={objectMonoType.Get()};
  auto parentObj=Ref::Make(Call(api.componentParent,comp,args),false);
  if(!RuntimeShapes::Alive(parentObj.Get()))return nullptr;
  void* ent=nullptr;
  il2cpp_field_get_value(parentObj.Get(),api.objectMonoEntityField,&ent);
  return ent;
 }catch(...){return nullptr;}
}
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
#ifndef EIEM_FULL_RELOAD_API_DEFINED
inline auto& liveParts = PrefabOwnerRegistry::liveParts;
// Some NPC models complete through EntityRenderHelper, without a view-part or
// UIModelLoader callback. Keep that real owner event in the common registry.
inline auto& liveHelperModels = PrefabOwnerRegistry::liveHelperModels;
#endif
PartFinishedFn originalHelperRelease=nullptr;
void ForgetHelperModels(void* root);
void ReleaseHelperRoot(void* root);
void HelperReady(void* helper,bool hasModRenderers){
 if(!enabled||!api.componentGo||!RuntimeShapes::Main())return;
 auto root=Ref::Make(Call(api.componentGo,helper),true);Require(RuntimeShapes::Alive(root.Get()),"helper completed without a live model root");
 auto old=liveHelperModels.find(helper);
 Ref retired;if(old!=liveHelperModels.end()&&old->second.root.Get()!=root.Get())retired=old->second.root;
 const bool rootChanged=(old==liveHelperModels.end()||old->second.root.Get()!=root.Get());
 const bool oldRelevant=(old!=liveHelperModels.end())&&old->second.IsOwnerRelevant();
 LiveHelperModel entry{Ref::Make(helper,true),root};
 entry.hasModRenderers=hasModRenderers||(!rootChanged&&old!=liveHelperModels.end()&&old->second.hasModRenderers);
 // Always re-classify on InitAll (ReFindRenderersInChildren calls ResetAll + InitAll and
 // m_entity can bind between passes) so a Character/Npc/Enemy helper is never locked at stale state.
 if(PrefabOwnerRegistry::classifyHelperFn){
  if(PrefabOwnerRegistry::classifyHelperFn(helper,entry.cachedRenderType,entry.cachedEntityType))
   entry.classified=true;
 }
 const bool newRelevant=entry.IsOwnerRelevant();
 liveHelperModels[helper]=std::move(entry);
 if((rootChanged&&(oldRelevant||newRelevant))||(!rootChanged&&oldRelevant!=newRelevant))++ownerRevision;
 const bool needAttachCheck=newRelevant||RuntimeAttachments::NeedsAllHelpers();
 if((rootChanged||(!oldRelevant&&newRelevant))&&needAttachCheck&&!RuntimeControls::panel.modsHidden)
  RuntimeAttachments::QueueOwnerReady(root.Get());
 if(retired.handle)ReleaseHelperRoot(retired.Get());
 // Frame resolves this helper against completed part/UI owners after the
 // native completion stack has returned. Do not create duplicate bindings
 // while the surrounding model has not registered its root yet.
}
void HelperReleased(void* helper,void* info){
 RuntimeMaterials::ReleaseScope materialRelease;
 try{if(RuntimeShapes::Main()){auto it=liveHelperModels.find(helper);if(it!=liveHelperModels.end()){auto root=it->second.root.Get();
   const bool relevant=it->second.IsOwnerRelevant();
   // A part/UI lifecycle will own its own release. A helper-only NPC must
   // detach before the game clears/reuses its hierarchy.
   liveHelperModels.erase(it);if(relevant)++ownerRevision;ReleaseHelperRoot(root);}}
 }catch(const std::exception& e){Log("[FULL-RELOAD-HELPER-GAP] release=%s",e.what());}
 originalHelperRelease(helper,info);
}
#ifndef EIEM_FULL_RELOAD_API_DEFINED
std::vector<void*> ReferenceArray(void* array,size_t expected=SIZE_MAX) {
#else
std::vector<void*> ReferenceArray(void* array,size_t expected) {
#endif
 size_t count=0;Require(ArrayLength(array,&count)&&(expected==SIZE_MAX||count==expected),"reload native reference array coverage/limit");
 std::vector<void*> values(count);Require(!count||CopyRaw((char*)array+32,values.data(),count*sizeof(void*)),"reload native reference array read");return values;
}
struct FieldLookupKey {
 void* klass;std::string name;std::string expected;bool isStatic;
};
struct FieldLookupView {
 void* klass;std::string_view name;std::string_view expected;bool isStatic;
};
struct FieldLookupLess {
 using is_transparent=void;
 static auto Tie(const FieldLookupKey& k) noexcept {
  return std::tuple<void*,bool,std::string_view,std::string_view>(k.klass,k.isStatic,k.name,k.expected);
 }
 static auto Tie(const FieldLookupView& k) noexcept {
  return std::tuple<void*,bool,std::string_view,std::string_view>(k.klass,k.isStatic,k.name,k.expected);
 }
 template<class A,class B> bool operator()(const A& a,const B& b) const noexcept {return Tie(a)<Tie(b);}
};
#ifndef EIEM_FULL_RELOAD_API_DEFINED
void* Field(void* klass,const char* name,const char* expected,bool isStatic=false){
#else
void* Field(void* klass,const char* name,const char* expected,bool isStatic){
#endif
 static thread_local std::map<FieldLookupKey,void*,FieldLookupLess> fieldCache;
 const FieldLookupView view{klass,name?std::string_view(name):std::string_view{},expected?std::string_view(expected):std::string_view{},isStatic};
 if(auto it=fieldCache.find(view);it!=fieldCache.end())return it->second;
 void* startClass=klass;
 for(unsigned d=0;klass&&d<32;++d,klass=il2cpp_class_get_parent(klass)){void* it=nullptr;while(auto f=il2cpp_class_get_fields(klass,&it)){
  auto n=il2cpp_field_get_name(f);if(!n||strcmp(n,name))continue;auto t=il2cpp_type_get_name(il2cpp_field_get_type(f));
  auto flags=il2cpp_field_get_flags(f);std::string actual=t?t:"<missing type>";if(t)il2cpp_free((void*)t);
  Require((!expected||actual==expected)&&!!(flags&0x10)==isStatic,"reload field type/static contract differs: "+std::string(name)+
          " expected="+(expected?expected:"<structural check>")+" static="+std::to_string(int(isStatic))+" actual="+actual+" flags="+std::to_string(flags));
  if(startClass)fieldCache.emplace(FieldLookupKey{startClass,std::string(view.name),std::string(view.expected),isStatic},f);
  return f;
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
bool Inherits(void* object,const char* ns,const char* name){
 if(!object)return false;
 void* klass=il2cpp_object_get_class(object);
 if(api.gameObjectClass&&klass==api.gameObjectClass&&name&&ns&&!strcmp(name,"GameObject")&&!strcmp(ns,"UnityEngine"))return true;
 return InheritsClass(klass,ns,name);
}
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
void ReadPartConfigSummary(void* part,std::string& outPath,bool& outPersistent){
 static void* cachedCfgClass=nullptr;
 static int32_t cachedCfgSize=0;
 static size_t cachedPathOff=SIZE_MAX,cachedPersistOff=SIZE_MAX;
 auto f=Field(il2cpp_object_get_class(part),"m_cfg","Beyond.Gameplay.View.BaseModelViewPartData");
 auto c=il2cpp_class_from_type(il2cpp_field_get_type(f));
 if(c!=cachedCfgClass){
  uint32_t alignment=0;const int32_t sz=il2cpp_class_value_size(c,&alignment);
  Require(sz>0,"model part config size differs");
  auto pf=Field(c,"modelPath","System.String");
  auto bf=Field(c,"usePersistentPool","System.Boolean");
  const size_t pOff=il2cpp_field_get_offset(pf),bOff=il2cpp_field_get_offset(bf);
  constexpr size_t hdr=2*sizeof(void*);
  Require(pOff>=hdr&&(pOff-hdr)+sizeof(void*)<=size_t(sz)&&bOff>=hdr&&(bOff-hdr)+1<=size_t(sz),"model part config layout differs");
  cachedCfgSize=sz;cachedPathOff=pOff-hdr;cachedPersistOff=bOff-hdr;cachedCfgClass=c;
 }
 unsigned char stackBuf[256];
 Bytes heapBuf;
 unsigned char* dst=size_t(cachedCfgSize)<=sizeof(stackBuf)?stackBuf:(heapBuf.resize(size_t(cachedCfgSize)),heapBuf.data());
 il2cpp_field_get_value(part,f,dst);
 void* pathObj=nullptr;std::memcpy(&pathObj,dst+cachedPathOff,sizeof(pathObj));
 outPath=pathObj?String(pathObj):std::string{};
 outPersistent=dst[cachedPersistOff]!=0;
}
void RecordPartFinished(void* self){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::WorldRegister);
 try{if(!RuntimeShapes::Main())return;auto root=ReadObject(self,"m_model","UnityEngine.GameObject");if(!RuntimeShapes::Alive(root)){liveParts.erase(self);return;}
  std::string path;bool persistent=false;
  ReadPartConfigSummary(self,path,persistent);
  auto& live=liveParts[self];live.part=Ref::Make(self,true);live.root=Ref::Make(root,true);live.path=path;live.persistent=persistent;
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
#ifndef EIEM_FULL_RELOAD_API_DEFINED
template<class Fn> void ForEachRenderer(void* root,const Fn& fn){
 if(!RuntimeShapes::Alive(root)||!api.components||!rendererType.Get())return;
 unsigned char inactive=1;void* args[]={rendererType.Get(),&inactive};
 auto array=Ref::Make(Call(api.components,root,args),false);
 for(auto item:ReferenceArray(array.Get()))if(RuntimeShapes::Alive(item))fn(item);
}
#endif
thread_local std::set<void*> releasingParts;
void ObservePartReleased(void* self,void* info,PartFinishedFn original){
 if(!RuntimeShapes::Main()||!self){original(self,info);return;}
 if(!releasingParts.insert(self).second){original(self,info);return;}
 struct ReleasePartScope{void* key;~ReleasePartScope(){releasingParts.erase(key);}} releasePart{self};
 RuntimeMaterials::ReleaseScope materialRelease;
 bool incoming=PartLoadScope::Contains(self);
 try{if(RuntimeShapes::Main())if(auto model=MainModelLoadScope::Owner(self)){
  RecordMainPartOwner(model,self);incoming=true;
 }}catch(const std::exception& e){Log("[FULL-RELOAD-PART-GAP] internalMainPartRelease=%s",e.what());}
 void* releasedRoot=nullptr;
 try{
  releasedRoot=ReadObject(self,"m_model","UnityEngine.GameObject");
 }catch(const std::exception& e){Log("[FULL-RELOAD-PART-GAP] releaseControlRegistration=%s",e.what());}
 // Unified 7-step owner teardown BEFORE original(self, info) so child props detach,
 // effects/bones/cloth/surface clear, and MaterialSwitch/LazyMaterial slots restore
 // cleanly before the game returns the model root to its pool.
 if(releasedRoot)Entry::NotifyOwnerReleasing(releasedRoot,Entry::ReleaseKind::PartRelease);
 original(self,info);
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
} } // namespace Entry::FullResourceReload
#include "eiem_entry_ui_models.h"
namespace Entry { namespace FullResourceReload {
} } // namespace Entry::FullResourceReload
#include "eiem_entry_ui_weapon_dependencies.h"
namespace Entry { namespace FullResourceReload {
bool RootContains(void* parentRoot,void* childRoot){
 if(parentRoot==childRoot)return true;
 if(!parentRoot||!childRoot)return false;
 if(UnityApi::IsDeadReleasingKey(parentRoot)||UnityApi::IsDeadReleasingKey(childRoot))return false;
 if(!RuntimeShapes::Alive(parentRoot)||!RuntimeShapes::Alive(childRoot))return false;
 auto toTransform=[&](void* obj)->void*{
  void* klass=il2cpp_object_get_class?il2cpp_object_get_class(obj):nullptr;
  if(!klass)return nullptr;
  if(klass==UnityApi::gameObjectClass)return Call(api.goTransform,obj);
  if(UnityApi::transformClass&&InheritsClass(klass,"UnityEngine","Transform"))return obj;
  if(UnityApi::componentClass&&UnityApi::componentTransform&&InheritsClass(klass,"UnityEngine","Component"))
   return Call(UnityApi::componentTransform,obj);
  return nullptr;
 };
 auto parent=Ref::Make(toTransform(parentRoot),false),child=Ref::Make(toTransform(childRoot),false);
 if(!RuntimeShapes::Alive(parent.Get())||!RuntimeShapes::Alive(child.Get()))return false;
 if(parent.Get()==child.Get())return true;
 void* args[]={parent.Get()};return RuntimeShapes::Scalar<unsigned char>(api.isChild,child.Get(),args)!=0;
}
void ForgetHelperModels(void* root){
 if(!root||liveHelperModels.empty())return;
 const bool deadKey=UnityApi::IsDeadReleasingKey(root);
 for(auto it=liveHelperModels.begin();it!=liveHelperModels.end();){
  void* hr=it->second.root.Get();
  if(!RuntimeShapes::Alive(hr)||hr==root||(!deadKey&&RootContains(root,hr)))it=liveHelperModels.erase(it);
  else ++it;
 }
}
void ReleaseHelperRoot(void* root){
 if(!UnityApi::IsEngagedRoot(root))return;
 const bool alive=RuntimeShapes::Alive(root);
 for(const auto& p:liveParts)if(void* pr=p.second.root.Get();pr&&(pr==root||(alive&&RootContains(pr,root))))return;
 for(const auto& p:liveUIModels)if(void* ur=p.second.root.Get();ur&&(ur==root||(alive&&RootContains(ur,root))))return;
 for(const auto& p:liveHelperModels)if(p.second.root.Get()==root)return;
 for(const auto& p:liveControlledClones)if(void* cr=p.second.root.Get();cr&&(cr==root||(alive&&RootContains(cr,root))))return;
 for(const auto& p:liveMaterialClones)if(void* mr=p.second.root.Get();mr&&(mr==root||(alive&&RootContains(mr,root))))return;
 Entry::NotifyOwnerReleasing(root,alive?Entry::ReleaseKind::HelperRelease:Entry::ReleaseKind::DeadKeyPrune);
}
void* NpcCrowdRoot(void* npcCrowd) noexcept {
 if(!npcCrowd||!api.npcCrowdAvatarField||!api.npcAvatarGetModel)return nullptr;
 try{
  void* avatar=nullptr;il2cpp_field_get_value(npcCrowd,api.npcCrowdAvatarField,&avatar);
  if(!avatar)return nullptr;
  return Call(api.npcAvatarGetModel,avatar);
 }catch(...){return nullptr;}
}
void* NpcProxyManager() noexcept {
 if(!api.world.field||!api.npcProxyMgr.field)return nullptr;
 try{auto world=Ref::Make(ReadManager(api.world),false);return world.Get()?ReadBoundObject(api.npcProxyMgr,world.Get()):nullptr;}catch(...){return nullptr;}
}
void DiscardNpcProxyPool(const std::string& npcId) noexcept {
 if(npcId.empty()||!api.gameInstancePlayer||!api.npcProxyPoolMgr.field||!api.npcProxyPoolRemove)return;
 try{
  auto player=Ref::Make(Call(api.gameInstancePlayer),false);if(!player.Get())return;
  auto pool=Ref::Make(ReadBoundObject(api.npcProxyPoolMgr,player.Get()),false);if(!pool.Get())return;
  auto idStr=Ref::Make(il2cpp_string_new(npcId.c_str()),false);void* args[]={idStr.Get()};
  Call(api.npcProxyPoolRemove,pool.Get(),args);
 }catch(const std::exception& e){Log("[FULL-RELOAD-NPC-POOL-GAP] npcId=%s reason=%s",npcId.c_str(),e.what());}catch(...){}
}
void* CurrentRoot(const Owner& owner){
 if(owner.npcCrowd){
  if(owner.npcSpaceShipProxy&&!owner.npcId.empty()&&api.npcProxyGetByNpcId&&api.npcProxyGetEntity&&api.entityNpcCrowd){
   if(auto mgr=Ref::Make(NpcProxyManager(),false);mgr.Get()){
    auto idStr=Ref::Make(il2cpp_string_new(owner.npcId.c_str()),false);void* args[]={idStr.Get()};
    auto proxy=Ref::Make(Call(api.npcProxyGetByNpcId,mgr.Get(),args),false);
    if(proxy.Get()){
     auto ent=Ref::Make(Call(api.npcProxyGetEntity,proxy.Get()),false);
     if(ent.Get()){
      auto crowd=Ref::Make(Call(api.entityNpcCrowd,ent.Get()),false);
      if(crowd.Get())return NpcCrowdRoot(crowd.Get());
     }
    }
   }
   return nullptr;
  }
  return NpcCrowdRoot(owner.component.Get());
 }
 return owner.uiModel?owner.uiLoadedRoot.Get():owner.viewPart?ReadObject(owner.component.Get(),"m_model","UnityEngine.GameObject"):Call(api.getModel,owner.component.Get());
}
bool CanReloadNpcOwner(const Owner& owner) noexcept {
 if(!owner.npcCrowd)return true;
 if(owner.npcSpaceShipProxy){
  return !owner.npcId.empty()&&api.npcProxySpaceShipDeactive&&api.npcProxySpaceShipActive&&
         api.npcNullableBoolSize>0&&NpcProxyManager()!=nullptr;
 }
 return owner.component.Get()!=nullptr&&api.npcCrowdOnRelease&&api.npcCrowdOnPreInit&&api.npcCrowdInitSelf;
}
void RemoveOwner(const Owner& owner){
 if(owner.npcCrowd){
  Require(CanReloadNpcOwner(owner),"reload NPC lifecycle unavailable before release");
  if(auto oldRoot=owner.root.Get();RuntimeShapes::Alive(oldRoot))
   Entry::NotifyOwnerReleasing(oldRoot,Entry::ReleaseKind::HelperRelease);
  if(owner.npcSpaceShipProxy&&!owner.npcId.empty()&&api.npcProxySpaceShipDeactive){
   auto mgr=Ref::Make(NpcProxyManager(),false);Require(mgr.Get(),"reload NpcProxyMgr unavailable");
   auto idStr=Ref::Make(il2cpp_string_new(owner.npcId.c_str()),false);void* args[]={idStr.Get()};
   Call(api.npcProxySpaceShipDeactive,mgr.Get(),args);
   DiscardNpcProxyPool(owner.npcId);
   return;
  }
  Require(api.npcCrowdOnRelease&&owner.component.Get(),"reload NPCCrowdEntityComponent.OnRelease unavailable");
  Call(api.npcCrowdOnRelease,owner.component.Get());
  DiscardNpcProxyPool(owner.npcId);
  return;
 }
 if(owner.uiModel){auto root=CurrentRoot(owner);if(root&&UIOwns(owner.component.Get(),root)){void* args[]={root};Call(api.uiUnload,owner.component.Get(),args);}owner.uiLoadedRoot={};return;}
 auto component=owner.component.Get();auto method=owner.viewPart?il2cpp_object_get_virtual_method(component,api.partRelease):api.remove;
 Require(method,"reload actual model part release override unavailable");Call(method,component);
}
void LoadOwner(const Owner& owner){
 if(owner.npcCrowd){
  if(owner.npcSpaceShipProxy&&!owner.npcId.empty()&&api.npcProxySpaceShipActive){
   auto mgr=Ref::Make(NpcProxyManager(),false);Require(mgr.Get(),"reload NpcProxyMgr unavailable");
   Require(api.npcNullableBoolSize>0,"reload Nullable<Boolean> ABI unavailable");
   auto idStr=Ref::Make(il2cpp_string_new(owner.npcId.c_str()),false);
   Bytes maxPot(api.npcNullableBoolSize,0);
   if(owner.npcMaxPotentialNullable.size()==api.npcNullableBoolSize)
    std::memcpy(maxPot.data(),owner.npcMaxPotentialNullable.data(),api.npcNullableBoolSize);
   void* args[]={idStr.Get(),maxPot.data()};
   Call(api.npcProxySpaceShipActive,mgr.Get(),args);
   return;
  }
  Require(api.npcCrowdOnPreInit&&api.npcCrowdInitSelf&&owner.component.Get(),"reload NPCCrowdEntityComponent lifecycle unavailable");
  Call(api.npcCrowdOnPreInit,owner.component.Get());
  unsigned char isAsync=0;void* initArgs[]={&isAsync};
  Call(api.npcCrowdInitSelf,owner.component.Get(),initArgs);
  if(api.npcCrowdAvatarField&&api.npcAvatarStart){
   void* avatar=nullptr;il2cpp_field_get_value(owner.component.Get(),api.npcCrowdAvatarField,&avatar);
   if(avatar){void* startArgs[]={owner.component.Get()};Call(api.npcAvatarStart,avatar,startArgs);}
  }
  return;
 }
 if(owner.uiModel){FinishUIModel(owner);}else if(owner.viewPart){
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
bool EnterSourceReadScope() noexcept {
 bool prev=readingSource;
 readingSource=true;
 return prev;
}
void LeaveSourceReadScope(bool previous) noexcept {
 readingSource=previous;
}
#ifndef EIEM_FULL_RELOAD_API_DEFINED
struct SourceReadScope {bool previous=readingSource;SourceReadScope(){readingSource=true;}~SourceReadScope(){readingSource=previous;}};
#endif
void* RouteProxySource(void* source){
 if(source==proxyOriginalSource&&EffectDebug::IsReplacementPrefab(proxySource)&&RuntimeShapes::Alive(proxySource))return proxySource;
 return source;
}
void ProxyPreload(void* self,bool asynchronous,void* info){
 // The game's prefab proxy reads its AssetProxy directly; IL2CPP may inline
 // FAssetProxyHandle.Get. Scope the actual sync/async instantiate entry too.
 struct Scope {bool prior=proxyContext;uint64_t hash=proxyPathHash;void* source=proxySource,*original=proxyOriginalSource;std::string path=proxyLogicalPath;Ref held,originalHeld;~Scope(){proxyContext=prior;proxyPathHash=hash;proxySource=source;proxyOriginalSource=original;proxyLogicalPath=std::move(path);}}scope;
 proxyContext=false;proxyLogicalPath.clear();proxyOriginalSource=nullptr;
 try{auto asset=Call(api.proxyAsset,self);if(Inherits(asset,"","AssetProxy")){// Read the game's unmodified source here. Calling the hooked method returns
   // the replacement and loses the original identity needed by this proxy's
   // create-before-initialize route.
   auto source=originalProxyGet?originalProxyGet(asset):Call(api.proxyGet,asset);
   const bool isGo=source&&(api.gameObjectClass?(il2cpp_object_get_class(source)==api.gameObjectClass):Inherits(source,"UnityEngine","GameObject"));
   if(isGo&&RuntimeShapes::Alive(source)){
    const bool needRepl=EffectDebug::HasReplacements();
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    const bool needObs=DemandLoadingProbe::HasObservedMeshTargets();
#else
    const bool needObs=false;
#endif
    const bool controlled=ControlledCloneSource(source);
    const uint64_t pathHash=api.proxyHash?RuntimeShapes::Scalar<uint64_t>(api.proxyHash,asset):0;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    const bool needObsNow=needObs&&!(pathHash&&DemandLoadingProbe::IsProvenanceMissHash(pathHash));
#else
    const bool needObsNow=false;
#endif
    void* rawPathStr=nullptr;
    if(auto getter=ProxyPathGetter(asset))rawPathStr=Call(getter,asset,nullptr);
    if(!needRepl&&!needObsNow&&!controlled&&rawPathStr&&!IsTrackedModelPrefabPathUtf16(rawPathStr)){
     // Unmatched non-model prefab (props, terrain, UI icons, decals, VFX):
     // skip UTF-8 conversion, weak GCHandles, RememberPrefabProxy, and Clone interception!
    }else{
     auto path=rawPathStr?String(rawPathStr):ProxyLogicalPath(asset);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
     if(needObsNow)DemandLoadingProbe::ObserveNativeMeshSource(source,path,pathHash);
#endif
     if(needRepl&&!path.empty()){
      auto before=source;source=EffectDebug::RouteReplacement(path,source);proxyOriginalSource=before;if(before!=source)scope.originalHeld=Ref::Make(before,false);
     }
     scope.held=Ref::Make(source,false);proxySource=source;proxyLogicalPath=path;proxyPathHash=pathHash;
     RememberPrefabProxy(proxyPathHash,self,source);
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
     PrefabAdaptationProbe::ObserveProxy(source,proxyPathHash,asset);
#endif
#if defined(EIEM_MESH_TARGET_PROBE)
     MeshTargetProbe::ObserveProxy(source,proxyPathHash,asset);
#endif
     proxyContext=true;
    }
   }}}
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
 if(api.gameObjectClass?(il2cpp_object_get_class(source)!=api.gameObjectClass):!Inherits(source,"UnityEngine","GameObject"))return source;
 const bool controlled=ControlledCloneSource(source);
 const bool needRepl=EffectDebug::HasReplacements();
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 const bool needObs=DemandLoadingProbe::HasObservedMeshTargets();
#else
 const bool needObs=false;
#endif
 if(!controlled&&!needRepl&&!needObs)return source;
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::Prefab);
 try{
  auto path=NormalizeAssetPath(String(Call(api.handlePath,self)));
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  if(needObs)DemandLoadingProbe::ObserveNativeMeshSource(source,path,0);
#endif
  if(controlled){
    Ref raw=RawAssetFromHandle(self);
    if(raw.Get())RememberRawPrefab(path,raw.Get(),source);
  }
  return needRepl?EffectDebug::RouteReplacement(path,source):source;
 }catch(const std::exception& e){Log("[FULL-RELOAD-RESOURCE-GAP] reason=%s gameResourcePreserved=1",e.what());return source;}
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
  try{
   if(auto objMono=FindClass("Beyond.Gameplay.Core","ObjectMono",assemblies,count)){
    auto parentM=Exact(component,"GetComponentInParent",{"System.Type"},"UnityEngine.Component",false);
    auto entF=Field(objMono,"<entity>k__BackingField","Beyond.Gameplay.Core.Entity");
    if(parentM&&entF){api.componentParent=parentM;api.objectMonoEntityField=entF;objectMonoType=Type(objMono);}
   }
  }catch(...){}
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
  auto baseComp=FindClass("Beyond.Gameplay.Core","BaseComponent",assemblies,count);
  api.modelCom=Method(entity,"get_modelCom",{},"Beyond.Gameplay.View.ModelComponent",false);api.released=Method(entity,"get_markReleased",{},"System.Boolean",false);
  api.entityIsHide=Exact(entity,"get_isHide",{},"System.Boolean",false);
  api.compIsPaused=Exact(baseComp,"get_isPaused",{},"System.Boolean",false);
  api.compIsHidden=Exact(baseComp,"get_isHidden",{},"System.Boolean",false);
  api.modelEntity=Method(baseComp,"get_entity",{},"Beyond.Gameplay.Core.Entity",false);
  try{
   api.entityNpcCrowd=Exact(entity,"get_npcCrowd",{},"Beyond.NPC.NPCCrowdEntityComponent",false);
   if(auto crowdCls=FindClass("Beyond.NPC","NPCCrowdEntityComponent",assemblies,count)){
    api.npcCrowdId=Exact(crowdCls,"get_npcId",{},"System.String",false);
    api.npcCrowdAvatarField=Field(crowdCls,"avatar","Beyond.NPC.Avatar.NPCAvatar");
    api.npcCrowdOnRelease=Exact(crowdCls,"OnRelease",{},"System.Void",false);
    api.npcCrowdOnPreInit=Exact(crowdCls,"OnPreInit",{},"System.Void",false);
    api.npcCrowdInitSelf=Exact(crowdCls,"InitSelf",{"System.Boolean"},"System.Boolean",false);
    if(!api.npcCrowdInitSelf)api.npcCrowdInitSelf=Exact(crowdCls,"InitSelf",{"System.Boolean"},"System.Void",false);
   }
  }catch(const std::exception& e){Log("[FULL-RELOAD-NPC-BIND-GAP] group=crowd reason=%s",e.what());}catch(...){}
  try{
   if(auto avatarCls=FindClass("Beyond.NPC.Avatar","NPCAvatar",assemblies,count)){
    api.npcAvatarGetModel=Exact(avatarCls,"GetModelGo",{},"UnityEngine.GameObject",false);
    api.npcAvatarStart=Exact(avatarCls,"StartNPC",{"Beyond.NPC.NPCCrowdEntityComponent"},"System.Void",false);
   }
  }catch(const std::exception& e){Log("[FULL-RELOAD-NPC-BIND-GAP] group=avatar reason=%s",e.what());}catch(...){}
  try{
   if(auto proxyMgrCls=FindClass("Beyond.Gameplay.Core","NpcProxyMgr",assemblies,count)){
    api.npcProxyGetByNpcId=Exact(proxyMgrCls,"GetNpcProxyByNpcId",{"System.String"},"Beyond.Gameplay.Core.NpcProxy",false);
    api.npcProxySpaceShipActive=Exact(proxyMgrCls,"OnSpaceShipProxyActive",{"System.String","System.Nullable<System.Boolean>"},"System.Void",false);
    if(api.npcProxySpaceShipActive){
     auto nbCls=il2cpp_class_from_type(il2cpp_method_get_param(api.npcProxySpaceShipActive,1));
     uint32_t nbAlign=0;
     if(nbCls){int sz=il2cpp_class_value_size(nbCls,&nbAlign);if(sz>0&&sz<=16)api.npcNullableBoolSize=size_t(sz);}
    }
    api.npcProxySpaceShipDeactive=Exact(proxyMgrCls,"OnSpaceShipProxyDeactive",{"System.String"},"System.Void",false);
   }
  }catch(const std::exception& e){Log("[FULL-RELOAD-NPC-BIND-GAP] group=proxyMgr reason=%s",e.what());}catch(...){}
  try{
   if(auto proxyCls=FindClass("Beyond.Gameplay.Core","NpcProxy",assemblies,count)){
    api.npcProxyIsSpaceShip=Exact(proxyCls,"IsSpaceShipProxy",{},"System.Boolean",false);
    api.npcProxyGetEntity=Exact(proxyCls,"GetEntity",{},"Beyond.Gameplay.Core.Entity",false);
    api.npcProxyMaxPotField=Field(proxyCls,"m_enableMaxPotentialOnCreate","System.Nullable<System.Boolean>");
    if(api.npcProxyMaxPotField&&!api.npcNullableBoolSize){
     auto nbCls=il2cpp_class_from_type(il2cpp_field_get_type(api.npcProxyMaxPotField));
     uint32_t nbAlign=0;
     if(nbCls){int sz=il2cpp_class_value_size(nbCls,&nbAlign);if(sz>0&&sz<=16)api.npcNullableBoolSize=size_t(sz);}
    }
   }
  }catch(const std::exception& e){Log("[FULL-RELOAD-NPC-BIND-GAP] group=proxy reason=%s",e.what());}catch(...){}
  try{
   if(auto poolCls=FindClass("Beyond.Gameplay.Core","NpcProxyPoolMgr",assemblies,count)){
    api.npcProxyPoolRemove=Exact(poolCls,"RemoveProxyRes",{"System.String"},"System.Void",false);
   }
  }catch(const std::exception& e){Log("[FULL-RELOAD-NPC-BIND-GAP] group=pool reason=%s",e.what());}catch(...){}
  Log("[FULL-RELOAD-NPC-API] crowd=%d spaceship=%d pool=%d nullableBytes=%zu",
      int(api.npcCrowdOnRelease&&api.npcCrowdOnPreInit&&api.npcCrowdInitSelf),
      int(api.npcProxyGetByNpcId&&api.npcProxyIsSpaceShip&&api.npcProxySpaceShipDeactive&&api.npcProxySpaceShipActive&&api.npcNullableBoolSize>0),
      int(api.npcProxyPoolRemove!=nullptr),api.npcNullableBoolSize);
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
  const bool animSetupHooked=Entry::Install(characterAnimation,"OnAnimationSetup",{},"System.Boolean",false,(void*)CharacterAnimationSetupHook,(void**)&originalAnimationSetup);
  Log("[FULL-RELOAD-ANIM-SETUP-HOOK] installed=%d",int(animSetupHooked));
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
  api.gameInstancePlayer=Exact(instance,"get_player",{},"Beyond.Gameplay.GamePlayer",true);
  try{if(auto playerCls=FindClass("Beyond.Gameplay","GamePlayer",assemblies,count))api.npcProxyPoolMgr=BindObjectField(playerCls,"npcProxyPoolMgr","Beyond.Gameplay.Core.NpcProxyPoolMgr");}catch(...){}
  api.modelManager=BindObjectField(instance,"modelManager","Beyond.Gameplay.View.ModelManager");
  api.effectManager=BindObjectField(instance,"effectManager","Beyond.Gameplay.EffectManager");
  api.world=BindObjectField(instance,"m_world","Beyond.Gameplay.Core.GameWorld");
  auto world=FindClass("Beyond.Gameplay.Core","GameWorld",assemblies,count);
  try{api.npcProxyMgr=BindObjectField(world,"npcProxyMgr","Beyond.Gameplay.Core.NpcProxyMgr");}catch(...){}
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
void VerifyAnimation(const Owner& owner,void* root){
 if(!owner.animation.Get())return;
 const bool valid=RuntimeShapes::Scalar<unsigned char>(api.animationValid,owner.animation.Get())!=0;
 auto animator=Ref::Make(Call(api.animationAnimator,owner.animation.Get()),false);
 if(RuntimeShapes::Alive(animator.Get())){
  auto transform=Ref::Make(Call(RuntimeShapes::api.transform,animator.Get()),false),rootTransform=Ref::Make(Call(api.goTransform,root),false);void* args[]={rootTransform.Get()};
  Require(transform.Get()==rootTransform.Get()||RuntimeShapes::Scalar<unsigned char>(api.isChild,transform.Get(),args),"reload Animator still bound outside the current model root");
  if(!valid){
   Log("[FULL-RELOAD-ANIM-DEFERRED] path=%s rootActive=%d hasAnimator=1 reason=animator-bound-valid-deferred",
     owner.path.c_str(),int(RuntimeShapes::ActiveInHierarchy(root)));
  }
  return;
 }
 // Off-field / reserve squad characters (e.g. inactive squadmates in the Hub/Spaceship)
 // have BaseComponent.isPaused==true or Entity.isHide==true or an inactive root after
 // LoadMainModelSync + ChangeAnimationConfig; ComplexAnimatorComponent.IsValid() returns
 // false whenever get_isPaused() is true. Do not abort Follow/weapons/audio/RegisterModel!
 const bool entityHidden=owner.entity.Get()&&api.entityIsHide&&RuntimeShapes::Scalar<unsigned char>(api.entityIsHide,owner.entity.Get())!=0;
 const bool animPaused=api.compIsPaused&&RuntimeShapes::Scalar<unsigned char>(api.compIsPaused,owner.animation.Get())!=0;
 const bool animHidden=api.compIsHidden&&RuntimeShapes::Scalar<unsigned char>(api.compIsHidden,owner.animation.Get())!=0;
 const bool rootInactive=!RuntimeShapes::ActiveInHierarchy(root);
 if(entityHidden||animPaused||animHidden||rootInactive){
  Log("[FULL-RELOAD-ANIM-DEFERRED] path=%s valid=%d hasAnimator=0 entityHide=%d animPaused=%d animHidden=%d rootActive=%d",
    owner.path.c_str(),int(valid),int(entityHidden),int(animPaused),int(animHidden),int(!rootInactive));
  return;
 }
 Require(valid,"reload animation component is not valid");
 Require(RuntimeShapes::Alive(animator.Get()),"reload Animator absent");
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
#include "probes/eiem_entry_perform_probe.h"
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
 if(owner.animation.Get()){
  owner.animationData=Ref::Make(Call(api.animationData,owner.animation.Get()),false);
  if(!owner.animationData.Get())owner.animation={};
 }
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
 bool setupRanNow=!originalAnimationSetup;
 if(owner.animation.Get()&&owner.animationData.Get()){
  struct ChangeConfigScope{
   void* prevAnim=activeChangeConfigAnim;
   bool prevRan=animationSetupRanDuringChangeConfig;
   explicit ChangeConfigScope(void* anim){activeChangeConfigAnim=anim;animationSetupRanDuringChangeConfig=false;}
   ~ChangeConfigScope(){activeChangeConfigAnim=prevAnim;animationSetupRanDuringChangeConfig=prevRan;}
  } changeScope(owner.animation.Get());
  unsigned char resume=1;void* args[]={owner.animationData.Get(),&resume};
  Require(RuntimeShapes::Scalar<unsigned char>(api.animationChange,owner.animation.Get(),args),"game animation rebind failed");
  if(originalAnimationSetup)setupRanNow=animationSetupRanDuringChangeConfig;
  VerifyAnimation(owner,root);
 }
 // ChangeAnimationConfig invokes CharacterAnimationComponent.ReleaseInternal,
 // which clears born/custom perform preloads and nulls CharacterAnimExtraData
 // even when resuming animation. For paused/off-field squad members,
 // ChangeAnimationConfig skips _SetupAnimation/OnAnimationSetup until OnResume,
 // so _PreloadSpIdlePerform/_PreloadSpDashPerform would early-return as no-ops
 // until OnAnimationSetup rebuilds CharacterAnimExtraData. Defer restoration to
 // CharacterAnimationSetupHook when OnAnimationSetup did not run synchronously.
 if(!owner.viewPart&&Inherits(owner.animation.Get(),"Beyond.Gameplay.View","CharacterAnimationComponent")){
  void* anim=owner.animation.Get();
  if(setupRanNow){
   pendingPerformPreloads.erase(anim);
   auto started=std::chrono::steady_clock::now();
   Call(api.animationIdlePreload,anim);Call(api.animationDashPreload,anim);
   Log("[FULL-RELOAD-PERFORM-PRELOAD] path=%s nativeConfiguredLists=1 elapsedMs=%.3f",owner.path.c_str(),std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count());
  }else{
   for(auto it=pendingPerformPreloads.begin();it!=pendingPerformPreloads.end();){
    if(!it->second.animation.Get())it=pendingPerformPreloads.erase(it);
    else ++it;
   }
   pendingPerformPreloads[anim]={Ref::Make(anim,true),owner.path};
   Log("[FULL-RELOAD-PERFORM-PRELOAD-DEFERRED] path=%s comp=%p reason=paused-awaiting-OnAnimationSetup",owner.path.c_str(),anim);
  }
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
} // namespace FullResourceReload
} // namespace Entry
