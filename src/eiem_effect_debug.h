#pragma once
namespace Entry {

// Included inside Entry, after native Bundle and model owner bindings.
// Native lifecycle is shared by Mod attachments. Only the debug build starts
// the local author pipe; ordinary production does not expose that interface.
namespace RuntimeAttachments {void Reload(const std::string&,const EffectAttachment&);}
namespace EffectDebug {
using RuntimeShapes::Ref;
using Manifest=EiemEffectNative::Manifest;
using FullResourceReload::Call;
#if defined(EIEM_EFFECTS_DEBUG)
enum class Op {Owners,Nodes,Prepare,Play,Stop,Clear,ReloadAttachment};
struct Command {uint64_t id=0,clock=0;Op op=Op::Owners;std::shared_ptr<const Manifest> manifest;int owner=0;std::string path,package;std::shared_ptr<const EffectAttachment> attachment;};
struct Mailbox {
 std::mutex mutex;std::deque<Command> commands;std::map<uint64_t,std::string> results;
 std::atomic<bool> waiting{false};uint64_t sequence=0;std::string status="phase=disabled\n";
 uint64_t Submit(Command c){std::lock_guard<std::mutex> lock(mutex);Require(commands.size()<128,"effect command queue busy");c.id=++sequence;auto id=c.id;commands.push_back(std::move(c));waiting=true;return id;}
 std::deque<Command> Drain(){std::lock_guard<std::mutex> lock(mutex);std::deque<Command> out;out.swap(commands);waiting=false;return out;}
 void Finish(uint64_t id,std::string result){if(!id)return;std::lock_guard<std::mutex> lock(mutex);results[id]=std::move(result);while(results.size()>128)results.erase(results.begin());}
 std::string Result(uint64_t id){std::lock_guard<std::mutex> lock(mutex);auto it=results.find(id);return it==results.end()?"PENDING\n":it->second;}
 void Publish(std::string text){std::lock_guard<std::mutex> lock(mutex);status=std::move(text);}
 std::string Status(){std::lock_guard<std::mutex> lock(mutex);return status;}
} mailbox;
std::string Esc(std::string s){std::string out;for(char c:s){if(c=='\t')out+="\\t";else if(c=='\n'||c=='\r')out+=' ';else out+=c;}return out;}
#endif
struct Api {
 void *add=nullptr,*remove=nullptr,*active=nullptr,*activeSelf=nullptr,*activeHierarchy=nullptr,*setParent=nullptr;
 void *play=nullptr,*stop=nullptr,*clear=nullptr,*playOnAwake=nullptr,*allBundles=nullptr;
 void *position=nullptr,*rotation=nullptr,*scale=nullptr,*layer=nullptr,*setLayer=nullptr;
 void *getComponent=nullptr,*renderInUI=nullptr;
 unsigned char (*activeSelfIcall)(void*)=nullptr;
 int (*layerIcall)(void*)=nullptr;
 Ref particleType,particleRendererType,bundleType;
 std::map<std::string,Ref> gameTypes;
} api;
void* SetParentMethod() noexcept { return api.setParent; }
bool ActiveSelf(void* go){
 return api.activeSelfIcall?api.activeSelfIcall(go)!=0:RuntimeShapes::Scalar<unsigned char>(api.activeSelf,go)!=0;
}
int Layer(void* go){
 return api.layerIcall?api.layerIcall(go):RuntimeShapes::Scalar<int>(api.layer,go);
}
std::atomic<bool> enabled{false};
struct Bundle {Ref request,object;bool done=false,owned=false,unloadCalled=false;int id=0;};
enum class Phase {Lease,Bundles,Asset,Ready,Rejected};
struct Generation {
 std::shared_ptr<const Manifest> manifest;Phase phase=Phase::Lease;uint64_t ticket=0,clock=0;
 std::string contextPath;
 FullResourceReload::Lease lease;std::vector<Bundle> bundles;Ref assetRequest,prefab;
 std::vector<FullResourceReload::Lease> gameLeases;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 DemandLoadingProbe::EffectLease resources;
#endif
 std::set<int> priorBundleIds;bool assetDone=false,quarantined=false,finished=false;
 size_t externalPins=0;bool retryRequested=false;std::string failure;
};
struct Instance {
 std::shared_ptr<void> anchorOwner;
 std::shared_ptr<Generation> generation;Ref object,owner,parent,manager;int ownerId=0;
 std::vector<Ref> particles,layerObjects;int layer=-1;
 uint64_t observationClock=0;unsigned observationStep=0;
 bool registrationAttempted=false,removed=false,destroyAttempted=false,quarantined=false;
};
#if defined(EIEM_EFFECTS_DEBUG)
#include "probes/eiem_effect_observation.h"
std::shared_ptr<Generation> candidate,ready;
std::shared_ptr<Instance> playing;
bool firstFramePending=false;uint64_t firstFrameClock=0;
#else
namespace Observation {
inline void Install(void*,void*,void**,size_t) noexcept {}
inline void Capture(Instance&,const char*) noexcept {}
inline void Tick(Instance&) noexcept {}
}
#endif
std::vector<std::shared_ptr<Generation>> generations;
std::vector<std::shared_ptr<Instance>> retiredInstances;
bool nativeWork=false;
std::shared_ptr<const EiemInputSpanView::View> SourceInput(const Manifest& manifest,size_t index){
 const auto& source=manifest.bundles.at(index);std::shared_ptr<const EiemInputSpanView::View> view;
 if(source.open)view=source.open();
 else {Require(source.Data()&&source.Size()&&source.Owner(),"effect native bytes absent");auto owner=source.Owner();auto data=source.Data();auto size=source.Size();
  view=std::make_shared<const EiemInputSpanView::View>(std::vector<EiemInputSpanView::Span>{{0,0,size,{}}},std::vector<size_t>{size},
   [owner,data,size](size_t id,size_t at,unsigned char* out,size_t n){Require(!id&&at<=size&&n<=size-at,"effect source range differs");std::memcpy(out,data+at,n);});}
 Require(view&&view->Size()==source.Size(),"effect native view extent differs");
 return view;
}
std::shared_ptr<const EiemInputSpanView::View> RuntimeInput(const Manifest& manifest,size_t index){
 auto view=SourceInput(manifest,index);
 return EiemEffectRelocation::Bind(view,index,manifest.gameResources,[](const auto& resource)->EiemEffectRelocation::Reference{
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  return DemandLoadingProbe::ResolveEffectLogicalResource(resource);
#else
  throw std::runtime_error("effect logical resource resolution requires the production game manifest");
#endif
 });
}
struct ReplacementDefinition {std::string package,effect,target;std::shared_ptr<const Manifest> manifest;};
struct LoadedReplacement {std::shared_ptr<const Manifest> manifest;std::vector<Ref> bundles;Ref prefab;std::vector<FullResourceReload::Lease> gameLeases;ULONGLONG lastUsedAt=0;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 DemandLoadingProbe::EffectLease resources;
#endif
};
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
DemandLoadingProbe::EffectLease PrepareAuthorResources(const Manifest& manifest,const std::string& contextPath={}){
 std::vector<std::shared_ptr<const EiemInputSpanView::View>> inputs;
 for(size_t i=0;i<manifest.bundles.size();++i)inputs.push_back(SourceInput(manifest,i));
 return DemandLoadingProbe::PrepareEffectResources(manifest,inputs,contextPath);
}
#endif
std::map<std::string,ReplacementDefinition> replacementDefinitions;
std::set<std::string> replacementConflicts;
std::atomic<bool> hasReplacementDefinitions{false};
bool HasReplacements() noexcept {return hasReplacementDefinitions.load(std::memory_order_acquire);}
std::map<std::string,LoadedReplacement> loadedReplacements;
std::vector<LoadedReplacement> retiredReplacements;
std::vector<Ref> Particles(void* root);
bool GameLeases(const Manifest& manifest,std::vector<FullResourceReload::Lease>& leases){
 const auto& native=FullResourceReload::api;if(leases.empty())leases.resize(manifest.gameResources.size());
 Require(leases.size()==manifest.gameResources.size(),"effect game dependency count differs");
 for(size_t i=0;i<leases.size();++i){auto& lease=leases[i];const auto& resource=manifest.gameResources[i];if(lease.verified)continue;
  // Game Material/Texture paths in an AssetBundle are not all public
  // ResourceManager entries. Loading their source Prefab pins the game's own
  // dependency closure, which supplies the PPtrs before our Prefab is loaded.
  // The source is never cloned, activated, or registered as a playing effect.
  bool fromPrefab=!resource.sourcePrefab.empty();
  if(fromPrefab)for(size_t j=0;j<i;++j)if(manifest.gameResources[j].sourcePrefab==resource.sourcePrefab){
    const auto& previous=manifest.gameResources[j].sourceRoot;
    Require(previous.empty()||resource.sourceRoot.empty()||previous==resource.sourceRoot,"effect game source Prefab identity differs");
    if(!leases[j].verified)return false;
    if(!resource.sourceRoot.empty())Require(String(Call(RuntimeShapes::api.name,leases[j].source.Get()))==resource.sourceRoot,"effect game source Prefab name differs");
    lease=leases[j];lease.shared=true;break;
  }
  if(lease.verified)continue;
  const auto& path=fromPrefab?resource.sourcePrefab:resource.path;
  if(!lease.handle.Get()){auto type=api.gameTypes.find(resource.type);Require(type!=api.gameTypes.end(),"unsupported effect game resource type: "+resource.type);FullResourceReload::SourceReadScope scope;lease.pathHash=FullResourceReload::Path(path);void* args[]={FullResourceReload::Self(lease.pathHash,native.pathClass),fromPrefab?FullResourceReload::prefabType.Get():type->second.Get(),FullResourceReload::api.rootCategory.Data(),FullResourceReload::api.priority.Data()};lease.handle=Ref::Make(Call(native.load,nullptr,args),false);Require(lease.handle.Get(),"effect game resource request returned null: "+path);}
  auto self=FullResourceReload::Self(lease.handle,native.handleClass);if(!RuntimeShapes::Scalar<unsigned char>(native.done,self))return false;lease.done=true;
  Require(!RuntimeShapes::Scalar<unsigned char>(native.error,self),"effect game resource load failed: "+path);FullResourceReload::SourceReadScope scope;lease.source=Ref::Make(Call(native.get,self),false);Require(RuntimeShapes::Alive(lease.source.Get()),"effect game resource missing: "+path);
  auto expectedName=fromPrefab?resource.sourceRoot:resource.asset;
  if(!expectedName.empty())Require(String(Call(RuntimeShapes::api.name,lease.source.Get()))==expectedName,"effect game resource asset name differs: "+path);
  lease.verified=true;
  Log("[EFFECT-GAME-RESOURCE] path=%s type=%s asset=%s sourcePrefab=%s owner=game payloadCopied=0 sourceInstantiated=0",resource.path.c_str(),resource.type.c_str(),resource.asset.c_str(),resource.sourcePrefab.c_str());
 }return true;
}
bool DrainGameLeases(std::vector<FullResourceReload::Lease>& leases){
 const auto& native=FullResourceReload::api;for(auto& lease:leases){if(lease.handle.Get()&&!lease.done){if(!RuntimeShapes::Scalar<unsigned char>(native.done,FullResourceReload::Self(lease.handle,native.handleClass)))return false;lease.done=true;}}
 for(auto& lease:leases)FullResourceReload::Dispose(lease);return true;
}
bool ReleaseReplacement(LoadedReplacement& loaded) noexcept{
 try{
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  if(loaded.resources){loaded.prefab={};loaded.bundles.clear();loaded.resources->Release();loaded.resources.reset();}
  else
#endif
  for(const auto& bundle:loaded.bundles)if(RuntimeShapes::Alive(bundle.Get())){unsigned char destroy=0;void* args[]={&destroy};Call(NativeBundle::api.unload,bundle.Get(),args);}}
 catch(const std::exception& e){Log("[EFFECT-PREFAB-RELEASE-GAP] reason=%s loadedObjectRetained=0",e.what());}
 try{if(!DrainGameLeases(loaded.gameLeases))return false;}catch(const std::exception& e){Log("[EFFECT-GAME-RESOURCE-RELEASE-GAP] reason=%s",e.what());return false;}
 loaded.gameLeases.clear();loaded.prefab={};loaded.bundles.clear();loaded.manifest.reset();return true;
}
void PublishReplacements(const std::vector<const Package*>& packages){
 std::map<std::string,ReplacementDefinition> next;std::set<std::string> conflicts;
 for(const auto* package:packages)if(package)for(const auto& row:package->effects){const auto& effect=row.second;if(!IsGamePrefabReplacement(effect))continue;
  auto path=FullResourceReload::NormalizeAssetPath(effect.targetPrefab);auto found=next.find(path);
  if(found==next.end())next.emplace(path,ReplacementDefinition{package->id,effect.id,effect.targetPrefab,effect.native});
  else if(!found->second.manifest||!effect.native||found->second.manifest->key!=effect.native->key||found->second.manifest->prefab!=effect.native->prefab||found->second.manifest->rootName!=effect.native->rootName)conflicts.insert(path);
 }
 for(auto it=loadedReplacements.begin();it!=loadedReplacements.end();){auto desired=next.find(it->first);
  if(conflicts.count(it->first)||desired==next.end()||!desired->second.manifest||!it->second.manifest||desired->second.manifest->key!=it->second.manifest->key){if(!ReleaseReplacement(it->second)){retiredReplacements.push_back(std::move(it->second));nativeWork=true;}it=loadedReplacements.erase(it);}else ++it;
 }
 replacementDefinitions=std::move(next);replacementConflicts=std::move(conflicts);
 hasReplacementDefinitions.store(!replacementDefinitions.empty(),std::memory_order_release);
 for(const auto& path:replacementConflicts)Log("[EFFECT-PREFAB-CONFLICT] path=%s mode=replace_game_prefab mods=multiple gameResourcePreserved=1",path.c_str());
 Log("[EFFECT-PREFAB-ROUTES] targets=%zu conflicts=%zu matching=logical-path-only resourcesLoaded=0",replacementDefinitions.size(),replacementConflicts.size());
}
void* LoadReplacement(const ReplacementDefinition& definition){
 EiemFrameTrace::Span trace(EiemFrameTrace::Kind::EffectPrefab);
 Require(RuntimeShapes::Main()&&NativeBundle::enabled&&enabled,"game Prefab replacement requires Unity main thread/native loader");
 const auto& manifest=definition.manifest;Require(manifest&&manifest->root<manifest->bundles.size()&&!manifest->bundles.empty(),"replacement native manifest incomplete");
 // A managed reference does not keep the native prefab alive. The game may
 // retire it while its Bundle containers remain loaded. Keep ownership in the
 // path cache so recovery never submits the same live container a second time.
 auto path=FullResourceReload::NormalizeAssetPath(definition.target);
 auto& loaded=loadedReplacements[path];
 Require(!loaded.manifest||loaded.manifest->key==manifest->key,"replacement generation changed without retirement");
 if(!loaded.manifest){loaded.manifest=manifest;loaded.bundles.resize(manifest->bundles.size());}
 loaded.lastUsedAt=GetTickCount64();
 Require(loaded.bundles.size()==manifest->bundles.size(),"replacement cached Bundle count differs");
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 if((manifest->unifiedResources||!manifest->authorResources.empty())&&!loaded.resources)loaded.resources=PrepareAuthorResources(*manifest,definition.target);
 if(loaded.resources)for(size_t i=0;i<loaded.bundles.size();++i)loaded.bundles[i]=Ref::Make(DemandLoadingProbe::EffectResourceBundle(loaded.resources,i),false);
 else
#else
 Require(!manifest->unifiedResources&&manifest->authorResources.empty(),"effect author Resources require the production shared graph");
#endif
 Require(GameLeases(*manifest,loaded.gameLeases),"effect game resources still loading; original prefab retained until ready");
 loaded.prefab={}; // Only a newly validated asset may enter the fast-path cache.
 auto clock=NativeBundle::Clock();size_t reused=0,submitted=0;
 {
  std::set<int> prior;
  void* bundleArgs[]={api.bundleType.Get()};auto all=Ref::Make(Call(api.allBundles,nullptr,bundleArgs),false);
  for(auto object:FullResourceReload::ReferenceArray(all.Get()))if(RuntimeShapes::Alive(object))prior.insert(FullResourceReload::Id(object));
  std::set<int> created;
  for(size_t i=0;i<manifest->bundles.size();++i){
   if(RuntimeShapes::Alive(loaded.bundles[i].Get())){++reused;continue;}
   const auto& source=manifest->bundles[i];Ref bundle;
   if(source.open||std::any_of(manifest->gameResources.begin(),manifest->gameResources.end(),[](const auto& r){return !r.patches.empty();})){auto view=RuntimeInput(*manifest,i);bundle=Ref::Make(NativeBundle::LoadView(view,0,false),false);}
   else{Require(source.Data()&&source.Size()&&source.Owner(),"replacement effect native bytes absent");bundle=Ref::Make(NativeBundle::LoadBytes(source.Data(),source.Size(),source.Owner(),0,false),false);}
   Require(RuntimeShapes::Alive(bundle.Get()),"replacement effect Bundle load returned null: bundle="+std::to_string(i));auto id=FullResourceReload::Id(bundle.Get());
   Require(!prior.count(id)&&created.insert(id).second,"replacement effect Bundle aliases a live container");loaded.bundles[i]=std::move(bundle);++submitted;
  }
  auto label=Ref::Make(il2cpp_string_new(manifest->prefab.c_str()),false);void* assetArgs[]={label.Get(),FullResourceReload::prefabType.Get()};
  auto candidatePrefab=Ref::Make(Call(FullResourceReload::api.assetSync,loaded.bundles.at(manifest->root).Get(),assetArgs),false);
  Require(RuntimeShapes::Alive(candidatePrefab.Get())&&FullResourceReload::Inherits(candidatePrefab.Get(),"UnityEngine","GameObject"),"replacement effect Prefab asset missing");
  Require(String(Call(RuntimeShapes::api.name,candidatePrefab.Get()))==manifest->rootName,"replacement effect Prefab root identity differs");
  Require(Particles(candidatePrefab.Get()).size()==manifest->particles,"replacement effect ParticleSystem hierarchy differs");
  loaded.prefab=std::move(candidatePrefab);loaded.lastUsedAt=GetTickCount64();auto prefab=loaded.prefab.Get();
  Log("[EFFECT-PREFAB-CACHE-RECOVER] path=%s reusedBundles=%zu submittedBundles=%zu",definition.target.c_str(),reused,submitted);
  Log("[EFFECT-PREFAB-READY] package=%s effect=%s path=%s matching=logical-path-only bundles=%zu loadMs=%.3f firstHitSync=1",definition.package.c_str(),definition.effect.c_str(),definition.target.c_str(),manifest->bundles.size(),NativeBundle::Ms(clock));return prefab;
 }
 // On failure retain every acquired container for the next request. Only
 // publication retirement owns unloading; local cleanup could lose surviving
 // containers after an exception and recreate the same collision on retry.
}
void* RouteReplacement(const std::string& logicalPath,void* source) noexcept{
 if(!HasReplacements()||!enabled||!RuntimeShapes::Main()||!RuntimeShapes::Alive(source)||!FullResourceReload::Inherits(source,"UnityEngine","GameObject"))return source;
 try{auto path=FullResourceReload::NormalizeAssetPath(logicalPath);if(path.empty()||path.rfind("assets/",0)!=0)return source;
  auto definition=replacementDefinitions.find(path);
  if(replacementConflicts.count(path)||definition==replacementDefinitions.end())return source;
  auto loaded=loadedReplacements.find(path);void* replacement=loaded!=loadedReplacements.end()&&RuntimeShapes::Alive(loaded->second.prefab.Get())?(loaded->second.lastUsedAt=GetTickCount64(),loaded->second.prefab.Get()):LoadReplacement(definition->second);
  // Game prefab replacement follows the source prefab's activation contract.
  // EFF-authored attachment prefabs stay inactive until EFF registers them.
  Require(api.active&&api.activeSelf,"game prefab activation API unavailable");
  auto sourceActive=RuntimeShapes::Scalar<unsigned char>(api.activeSelf,source);
  auto replacementBefore=RuntimeShapes::Scalar<unsigned char>(api.activeSelf,replacement);
  if(sourceActive!=replacementBefore){unsigned char active=sourceActive;void* args[]={&active};Call(api.active,replacement,args);}
  auto replacementAfter=RuntimeShapes::Scalar<unsigned char>(api.activeSelf,replacement);
  Require(replacementAfter==sourceActive,"replacement Prefab root activation differs from game source");
  Log("[EFFECT-PREFAB-ACTIVATION] path=%s sourceActiveSelf=%d replacementBefore=%d replacementAfter=%d",logicalPath.c_str(),int(sourceActive),int(replacementBefore),int(replacementAfter));
  return replacement;
 }catch(const std::exception& e){Log("[EFFECT-PREFAB-ROUTE-GAP] path=%s matching=logical-path-only gameResourcePreserved=1 reason=%s",logicalPath.c_str(),e.what());return source;}catch(...){return source;}
}
bool IsReplacementPrefab(void* object) noexcept{
 try{for(const auto& row:loadedReplacements)if(row.second.prefab.Get()==object&&RuntimeShapes::Alive(object))return true;}catch(...){}return false;
}

#if defined(EIEM_EFFECTS_DEBUG)
void Status(){
 std::ostringstream out;out<<"OK\tphase="<<(candidate?"preparing":playing?"playing":ready?"ready":"idle")
  <<"\tprepared="<<(ready?ready->manifest->key:"")<<"\tplaying="<<(playing?playing->generation->manifest->key:"")
  <<"\towner="<<(playing?playing->ownerId:0)<<"\tretiring="<<retiredInstances.size()<<"\n";mailbox.Publish(out.str());
}
#else
inline void Status() noexcept {}
#endif
std::map<int,Ref> Owners(){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::EffectOwners);
 std::map<int,Ref> roots;
 for(const auto& p:FullResourceReload::liveParts){auto root=p.second.root.Get(),part=p.second.part.Get();
  if(part&&RuntimeShapes::Alive(root)&&FullResourceReload::ReadObject(part,"m_model","UnityEngine.GameObject")==root)roots.emplace(FullResourceReload::Id(root),p.second.root);
 }
 for(const auto& p:FullResourceReload::liveUIModels){auto root=p.second.root.Get(),loader=p.second.loader.Get();
  if(loader&&RuntimeShapes::Alive(root)&&FullResourceReload::UIOwns(loader,root))roots.emplace(FullResourceReload::Id(root),p.second.root);
 }
 std::map<int,Ref> helperRoots;
 for(auto it=FullResourceReload::liveHelperModels.begin();it!=FullResourceReload::liveHelperModels.end();){auto helper=it->second.helper.Get(),root=it->second.root.Get();
  if(!RuntimeShapes::Alive(helper)||!RuntimeShapes::Alive(root)||(FullResourceReload::api.helperInited&&!RuntimeShapes::Scalar<unsigned char>(FullResourceReload::api.helperInited,helper))){it=FullResourceReload::liveHelperModels.erase(it);++FullResourceReload::ownerRevision;continue;}
  helperRoots.emplace(FullResourceReload::Id(root),it->second.root);++it;
 }
 for(const auto& candidate:helperRoots){bool covered=false;
  for(const auto& known:roots)if(FullResourceReload::RootContains(known.second.Get(),candidate.second.Get())){covered=true;break;}
  if(!covered)for(const auto& known:helperRoots)if(known.first!=candidate.first&&FullResourceReload::RootContains(known.second.Get(),candidate.second.Get())){covered=true;break;}
  if(!covered)roots.emplace(candidate);
 }
 // These instances came through a verified native clone completion. Sources
 // remain templates; only completed live clones enter the owner directory.
 std::map<int,Ref> cloneRoots;
 for(auto it=FullResourceReload::liveControlledClones.begin();it!=FullResourceReload::liveControlledClones.end();){
  auto root=it->second.root.Get();if(!RuntimeShapes::Alive(root)){
   auto retired=it++->first;FullResourceReload::ForgetControlledClone(retired);++FullResourceReload::ownerRevision;continue;
  }
  cloneRoots.emplace(FullResourceReload::Id(root),it->second.root);++it;
 }
 for(const auto& candidate:cloneRoots){bool covered=false;
  for(const auto& known:roots)if(FullResourceReload::RootContains(known.second.Get(),candidate.second.Get())){covered=true;break;}
  if(!covered)for(const auto& known:cloneRoots)if(known.first!=candidate.first&&FullResourceReload::RootContains(known.second.Get(),candidate.second.Get())){covered=true;break;}
  if(!covered)roots.emplace(candidate);
 }return roots;
}
#if defined(EIEM_EFFECTS_DEBUG)
Ref Owner(int id){auto owners=Owners();auto it=owners.find(id);Require(it!=owners.end(),"effect target model instance is no longer owned by the game");return it->second;}
#endif
std::vector<Ref> Particles(void* root){unsigned char inactive=1;void* args[]={api.particleType.Get(),&inactive};
 auto array=Ref::Make(Call(FullResourceReload::api.components,root,args),false);std::vector<Ref> out;
 for(auto p:FullResourceReload::ReferenceArray(array.Get())){Require(RuntimeShapes::Alive(p),"effect ParticleSystem retired");out.push_back(Ref::Make(p,false));}return out;
}
void Active(void* root,bool value){unsigned char v=value;void* args[]={&v};Call(api.active,root,args);}
void Retire(const std::shared_ptr<Instance>& instance){
 if(!instance)return;EiemLoadPerformance::Scope performance(EiemLoadPerformance::EffectRetire);performance.hit=true;EiemLoadPerformance::Add(EiemLoadPerformance::Operation::EffectRetire);retiredInstances.push_back(instance);nativeWork=true;
 // Keep generation resources until deferred Destroy really retires the native
 // object. All cleanup steps are attempted, even after a managed failure.
 auto attempt=[&](auto action){try{action();}catch(const std::exception& e){instance->quarantined=true;Log("[EFFECT-NATIVE-CLEANUP-GAP] reason=%s generationRetained=1",e.what());}};
 attempt([&]{for(const auto& p:instance->particles)if(RuntimeShapes::Alive(p.Get())){unsigned char children=0;void* args[]={&children};Call(api.stop,p.Get(),args);Call(api.clear,p.Get(),args);}});
 attempt([&]{if(RuntimeShapes::Alive(instance->object.Get()))Active(instance->object.Get(),false);});
 attempt([&]{if(instance->registrationAttempted&&!instance->removed){instance->removed=true;void* args[]={instance->object.Get()};Call(api.remove,instance->manager.Get(),args);}});
 attempt([&]{if(RuntimeShapes::Alive(instance->object.Get())){auto transform=Ref::Make(Call(FullResourceReload::api.goTransform,instance->object.Get()),false);unsigned char world=0;void* args[]={nullptr,&world};Call(api.setParent,transform.Get(),args);}});
 attempt([&]{if(!instance->quarantined&&!instance->destroyAttempted&&RuntimeShapes::Alive(instance->object.Get())){instance->destroyAttempted=true;void* args[]={instance->object.Get()};Call(RuntimeShapes::api.destroy,nullptr,args);}});
}
#if defined(EIEM_EFFECTS_DEBUG)
void Stop(){auto old=std::move(playing);Retire(old);firstFramePending=false;}
void OwnerReleasing(void* root) noexcept {
 if(!enabled||!root||!playing)return;
 try{if(!RuntimeShapes::Main())return;if(playing->owner.Get()==root){Stop();Status();Log("[EFFECT-NATIVE-OWNER-RELEASE] detachedBeforeGamePool=1");}}
 catch(const std::exception& e){Log("[EFFECT-NATIVE-CLEANUP-GAP] ownerRelease=%s",e.what());}
}
void Prepare(const Command& command){
 // Exact immutable native inputs share a resident generation. Repeating a
 // command never tries to load a second copy of the same CAB namespace.
 std::shared_ptr<Generation> reuse;
 for(auto& g:generations)if(!g->finished&&g->manifest->key==command.manifest->key){
  Require(!g->quarantined&&g->phase==Phase::Ready,"effect namespace still loading/retiring; await its result or clear first");
  bool equal=g->manifest->prefab==command.manifest->prefab&&g->manifest->rootName==command.manifest->rootName&&g->manifest->root==command.manifest->root&&g->manifest->particles==command.manifest->particles&&g->manifest->bundles.size()==command.manifest->bundles.size();
  for(size_t i=0;equal&&i<g->manifest->bundles.size();++i)equal=g->manifest->bundles[i].hash==command.manifest->bundles[i].hash&&g->manifest->bundles[i].dependencies==command.manifest->bundles[i].dependencies;
  Require(equal,"effect namespace key reused for different native inputs");reuse=g;break;
 }
 if(candidate){mailbox.Finish(candidate->ticket,"ERR\tsuperseded by a newer PREPARE\n");candidate->phase=Phase::Rejected;candidate.reset();}
 if(reuse){ready=reuse;mailbox.Finish(command.id,"OK\tready\treused=1\n");Status();return;}
 auto g=std::make_shared<Generation>();g->manifest=command.manifest;g->ticket=command.id;g->clock=command.clock;g->bundles.resize(g->manifest->bundles.size());
 generations.push_back(g);candidate=g;Status();
}
#else
void OwnerReleasing(void*) noexcept {}
#endif
bool Step(Generation& g){
 EiemFrameTrace::Span trace(EiemFrameTrace::Kind::EffectStep);
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::EffectLoad);performance.hit=true;
 const auto& native=FullResourceReload::api;
 if(g.phase==Phase::Lease){
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  if((g.manifest->unifiedResources||!g.manifest->authorResources.empty())&&!g.resources)g.resources=PrepareAuthorResources(*g.manifest,g.contextPath);
  if(g.resources){for(size_t i=0;i<g.bundles.size();++i){auto& b=g.bundles[i];b.object=Ref::Make(DemandLoadingProbe::EffectResourceBundle(g.resources,i),false);b.id=FullResourceReload::Id(b.object.Get());b.done=true;}
    g.phase=Phase::Asset;return true;}
#else
  Require(!g.manifest->unifiedResources&&g.manifest->authorResources.empty(),"effect author Resources require the production shared graph");
#endif
  if(!g.lease.handle.Get()){
   g.lease.pathHash=FullResourceReload::Path(g.manifest->prefab);void* args[]={FullResourceReload::Self(g.lease.pathHash,native.pathClass),FullResourceReload::prefabType.Get(),FullResourceReload::api.rootCategory.Data(),FullResourceReload::api.priority.Data()};
   g.lease.handle=Ref::Make(Call(native.load,nullptr,args),false);Require(g.lease.handle.Get(),"effect source lease returned null");return true;
  }
  auto self=FullResourceReload::Self(g.lease.handle,native.handleClass);if(!RuntimeShapes::Scalar<unsigned char>(native.done,self))return false;g.lease.done=true;
  Require(!RuntimeShapes::Scalar<unsigned char>(native.error,self),"effect original source lease failed");
  struct SourceRead {bool old=FullResourceReload::readingSource;SourceRead(){FullResourceReload::readingSource=true;}~SourceRead(){FullResourceReload::readingSource=old;}} sourceRead;
  g.lease.source=Ref::Make(Call(native.get,self),false);Require(RuntimeShapes::Alive(g.lease.source.Get()),"effect original prefab unavailable");
  if(!GameLeases(*g.manifest,g.gameLeases))return false;
  // Public type-limited Bundle inventory once per preparation, no scene query.
  void* args[]={api.bundleType.Get()};auto array=Ref::Make(Call(api.allBundles,nullptr,args),false);
  for(auto bundle:FullResourceReload::ReferenceArray(array.Get()))if(RuntimeShapes::Alive(bundle))g.priorBundleIds.insert(FullResourceReload::Id(bundle));
  g.phase=Phase::Bundles;return true;
 }
 if(g.phase==Phase::Bundles){
  for(size_t i=0;i<g.bundles.size();++i){auto& b=g.bundles[i];if(b.done)continue;
   if(!b.request.Get()){const auto& source=g.manifest->bundles[i];
    if(source.open||std::any_of(g.manifest->gameResources.begin(),g.manifest->gameResources.end(),[](const auto& r){return !r.patches.empty();})){auto view=RuntimeInput(*g.manifest,i);b.request=Ref::Make(NativeBundle::LoadView(view,0,true),false);}
    else{Require(EiemEffectNative::Archive(source.Data(),source.Size()),"effect requires the game native archive envelope; rebuild with the updated AnimeStudio");b.request=Ref::Make(NativeBundle::LoadBytes(source.Data(),source.Size(),source.Owner(),0,true),false);}
    Require(b.request.Get(),"effect async Bundle submission returned null");return true;}
   if(!RuntimeShapes::Scalar<unsigned char>(NativeBundle::api.done,b.request.Get()))continue;
   b.object=Ref::Make(Call(NativeBundle::api.bundle,b.request.Get()),false);b.done=true;
   Require(RuntimeShapes::Alive(b.object.Get()),"effect native Bundle load returned null: bundle="+std::to_string(i)+" file="+g.manifest->bundles[i].file);b.id=FullResourceReload::Id(b.object.Get());
   Require(!g.priorBundleIds.count(b.id),"effect native Bundle aliases a pre-existing container");
   for(const auto& other:g.bundles)if(&other!=&b&&other.done&&other.object.Get())Require(other.id!=b.id,"effect two inputs alias a native Bundle");
   b.owned=true;return true;
  }
  if(std::all_of(g.bundles.begin(),g.bundles.end(),[](const auto& b){return b.done;})){g.phase=Phase::Asset;return true;}return false;
 }
 if(g.phase==Phase::Asset){
  if(!g.assetRequest.Get()){auto label=Ref::Make(il2cpp_string_new(g.manifest->prefab.c_str()),false);void* args[]={label.Get(),FullResourceReload::prefabType.Get()};g.assetRequest=Ref::Make(Call(NativeBundle::api.assetLoad,g.bundles.at(g.manifest->root).object.Get(),args),false);Require(g.assetRequest.Get(),"effect async asset request returned null");return true;}
  if(!RuntimeShapes::Scalar<unsigned char>(NativeBundle::api.done,g.assetRequest.Get()))return false;
  g.prefab=Ref::Make(Call(NativeBundle::api.result,g.assetRequest.Get()),false);g.assetDone=true;
  Require(RuntimeShapes::Alive(g.prefab.Get())&&g.prefab.Get()!=g.lease.source.Get(),"effect prefab missing or aliases original");
  Require(String(Call(RuntimeShapes::api.name,g.prefab.Get()))==g.manifest->rootName,"effect prefab root name differs");
  Require(!RuntimeShapes::Scalar<unsigned char>(api.activeSelf,g.prefab.Get()),"effect debug prefab must have offline inactive root");
  Require(Particles(g.prefab.Get()).size()==g.manifest->particles,"effect prefab particle hierarchy differs");g.phase=Phase::Ready;return true;
 }return false;
}
void FollowLayer(Instance& instance,void* source){
 Require(RuntimeShapes::Alive(source),"effect render-layer owner retired");int layer=Layer(source);
 Require(layer>=0&&layer<32,"effect owner render-layer outside Unity domain");if(instance.layer==layer)return;
 for(const auto& object:instance.layerObjects){Require(RuntimeShapes::Alive(object.Get()),"effect render-layer child retired");void* args[]={&layer};Call(api.setLayer,object.Get(),args);}
 instance.layer=layer;
}
// 3D UIModel cameras (e.g. CharUI layer 13) reject RenderNodes tagged with
// HGUIParticleComponent (set when ParticleSystemRenderer.m_RenderInUI == 1,
// reserved for 2D UGUI Canvas overlay particles). Preserve the authored flag
// and follow the live owner GameObject layer instead.
void ObserveUIRenderers(const Instance& instance) noexcept {
 if(!api.getComponent||!api.renderInUI||!api.particleRendererType.Get())return;
 try{
  size_t enabled=0;
  for(const auto& particle:instance.particles){
   void* lookup[]={api.particleRendererType.Get()};
   auto renderer=Ref::Make(Call(api.getComponent,particle.Get(),lookup),false);
   if(RuntimeShapes::Alive(renderer.Get())&&RuntimeShapes::Scalar<unsigned char>(api.renderInUI,renderer.Get()))++enabled;
  }
  Log("[EFFECT-UI-RENDER] owner=%p particles=%zu renderInUI=%zu layer=%d",
      instance.owner.Get(),instance.particles.size(),enabled,instance.layer);
 }catch(const std::exception& error){Log("[EFFECT-UI-RENDER-GAP] reason=%s",error.what());}
}
std::shared_ptr<Instance> CreateInstance(const std::shared_ptr<Generation>& generation,void* owner,void* parent,const EffectAttachment* attachment=nullptr,void* layerSource=nullptr,bool uiOwner=false){
 EiemFrameTrace::Span trace(EiemFrameTrace::Kind::EffectCreate);
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::EffectCreate);performance.hit=true;EiemLoadPerformance::Add(EiemLoadPerformance::Operation::EffectCreate);
 Require(generation&&generation->phase==Phase::Ready,"effect has no prepared native prefab");auto instance=std::make_shared<Instance>();instance->generation=generation;instance->owner=Ref::Make(owner,false);instance->ownerId=FullResourceReload::Id(owner);instance->parent=Ref::Make(parent,false);
 UnityApi::MarkEngagedObject(owner);
 if(layerSource&&layerSource!=owner)UnityApi::MarkEngagedObject(layerSource);
 try{
  // Root is inactive in the offline bytes: Awake/OnEnable/playOnAwake cannot
  // start an effect at the wrong position before its native registration.
  instance->object=Ref::Make(FullResourceReload::originalCloneParent(generation->prefab.Get(),instance->parent.Get(),false),false);
  Require(RuntimeShapes::Alive(instance->object.Get()),"effect clone failed");Require(!RuntimeShapes::Scalar<unsigned char>(api.activeSelf,instance->object.Get()),"effect clone unexpectedly active");
  if(attachment){auto transform=Ref::Make(Call(FullResourceReload::api.goTransform,instance->object.Get()),false);void* position[]={const_cast<float*>(attachment->position.data())};Call(api.position,transform.Get(),position);void* rotation[]={const_cast<float*>(attachment->rotation.data())};Call(api.rotation,transform.Get(),rotation);void* scale[]={const_cast<float*>(attachment->scale.data())};Call(api.scale,transform.Get(),scale);}
  // Parenting does not inherit GameObject.layer. UI cameras select different
  // layers from world cameras, including changes after loader completion.
  // Cache only this clone's descendants once; never scan the scene per frame.
  FullResourceReload::AssemblyTree tree(instance->object.Get());for(const auto& node:tree.nodes)instance->layerObjects.push_back(Ref::Make(Call(FullResourceReload::api.componentGo,node.second.Get()),false));
  FollowLayer(*instance,layerSource?layerSource:owner);
  instance->particles=Particles(instance->object.Get());Require(instance->particles.size()==generation->manifest->particles,"effect cloned particle hierarchy differs");
  instance->manager=Ref::Make(FullResourceReload::ReadManager(FullResourceReload::api.effectManager),false);Require(instance->manager.Get(),"effect manager unavailable");
  instance->registrationAttempted=true;void* args[]={instance->object.Get()};Call(api.add,instance->manager.Get(),args);Active(instance->object.Get(),true);
  if(uiOwner)ObserveUIRenderers(*instance);
  // Respect disabled children and sub-emitters whose playOnAwake is false.
  for(const auto& p:instance->particles){auto go=Ref::Make(Call(FullResourceReload::api.componentGo,p.Get()),false);
   if(RuntimeShapes::Scalar<unsigned char>(api.activeHierarchy,go.Get())&&RuntimeShapes::Scalar<unsigned char>(api.playOnAwake,p.Get())){unsigned char children=0;void* play[]={&children};Call(api.play,p.Get(),play);}}
    instance->observationClock=NativeBundle::Clock();Observation::Capture(*instance,"after-play");
    return instance;
 }catch(...){Retire(instance);instance.reset();throw;}
}
#if defined(EIEM_EFFECTS_DEBUG)
void Play(const Command& c){
 auto owner=Owner(c.owner);FullResourceReload::AssemblyTree tree(owner.Get());auto instance=CreateInstance(ready,owner.Get(),tree.At(c.path),nullptr,nullptr,FullResourceReload::liveUIModels.count(owner.Get())!=0);
 auto old=std::move(playing);playing=instance;Retire(old);firstFrameClock=c.clock;firstFramePending=true;
  Log("[EFFECT-NATIVE-PLAY] key=%s ownerId=%d particles=%zu commandToPlayMs=%.6f coldPrepareExcluded=1 gpuVisibilityVerified=0",ready->manifest->key.c_str(),c.owner,instance->particles.size(),NativeBundle::Ms(c.clock));
  mailbox.Finish(c.id,"OK\tplaying\n");Status();
}
#endif
bool Drain(Generation& g){
 auto& native=FullResourceReload::api;
 if(g.lease.handle.Get()&&!g.lease.done){if(!RuntimeShapes::Scalar<unsigned char>(native.done,FullResourceReload::Self(g.lease.handle,native.handleClass)))return false;g.lease.done=true;}
 for(auto& b:g.bundles)if(b.request.Get()&&!b.done){if(!RuntimeShapes::Scalar<unsigned char>(NativeBundle::api.done,b.request.Get()))return false;b.object=Ref::Make(Call(NativeBundle::api.bundle,b.request.Get()),false);b.done=true;
  if(RuntimeShapes::Alive(b.object.Get())){b.id=FullResourceReload::Id(b.object.Get());b.owned=!g.priorBundleIds.count(b.id);for(const auto& other:g.bundles)if(&other!=&b&&other.done&&other.object.Get()&&other.id==b.id)b.owned=false;}}
 if(g.assetRequest.Get()&&!g.assetDone){if(!RuntimeShapes::Scalar<unsigned char>(NativeBundle::api.done,g.assetRequest.Get()))return false;g.assetDone=true;}
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 if(g.resources){g.prefab={};g.assetRequest={};g.bundles.clear();g.resources->Release();g.resources.reset();}
#endif
 for(auto& b:g.bundles)if(b.object.Get()&&!b.owned){g.quarantined=true;Log("[EFFECT-NATIVE-QUARANTINE] ownershipUnproven=1 sourceLeaseRetained=1");return false;}
 // Non-unified legacy effect bundles keep Unload(false) so any shared shader/material
 // referenced outside the Generation stays valid; Format 3 unified effects reclaim via g.resources.
 for(auto& b:g.bundles)if(b.owned&&!b.unloadCalled){b.unloadCalled=true;if(RuntimeShapes::Alive(b.object.Get())){unsigned char destroy=0;void* args[]={&destroy};Call(NativeBundle::api.unload,b.object.Get(),args);}}
 if(!DrainGameLeases(g.gameLeases))return false;
 FullResourceReload::Dispose(g.lease);g.finished=true;return true;
}
void Collect(){
 for(auto it=retiredReplacements.begin();it!=retiredReplacements.end();)if(ReleaseReplacement(*it))it=retiredReplacements.erase(it);else ++it;
 // Reclaim replacement cache entries whose Unity prefab has already been retired/unloaded and sat idle >60s.
 if(!loadedReplacements.empty()){
  const ULONGLONG now=GetTickCount64();
  for(auto it=loadedReplacements.begin();it!=loadedReplacements.end();){
   if(!RuntimeShapes::Alive(it->second.prefab.Get())&&it->second.lastUsedAt&&(now-it->second.lastUsedAt>=60000)){
    if(!ReleaseReplacement(it->second)){retiredReplacements.push_back(std::move(it->second));nativeWork=true;}
    it=loadedReplacements.erase(it);
   }else ++it;
  }
 }
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::EffectCollect);performance.hit=!retiredInstances.empty();
 for(auto it=retiredInstances.begin();it!=retiredInstances.end();){auto& i=**it;if(!i.quarantined&&!RuntimeShapes::Alive(i.object.Get()))it=retiredInstances.erase(it);else ++it;}
 for(auto it=generations.begin();it!=generations.end();){auto& g=**it;bool used=g.externalPins!=0;
#if defined(EIEM_EFFECTS_DEBUG)
  used=used||candidate.get()==&g||ready.get()==&g||(playing&&playing->generation.get()==&g);
#endif
  for(const auto& i:retiredInstances)used=used||i->generation.get()==&g;
  if(used||g.quarantined){++it;continue;}try{if(Drain(g)){it=generations.erase(it);continue;}}catch(const std::exception& e){g.quarantined=true;Log("[EFFECT-NATIVE-QUARANTINE] retire=%s repeatedUnloadRefused=1",e.what());}++it;
 }
}
#if defined(EIEM_EFFECTS_DEBUG)
void Execute(const Command& c){
 switch(c.op){
 case Op::ReloadAttachment:RuntimeAttachments::Reload(c.package,*c.attachment);mailbox.Finish(c.id,"OK\tattachment queued; old instance retained until native ready\n");return;
 case Op::Prepare:Prepare(c);return;
 case Op::Play:Play(c);return;
 case Op::Stop:Stop();mailbox.Finish(c.id,"OK\tstopped\n");Status();return;
 case Op::Clear:Stop();ready.reset();if(candidate){mailbox.Finish(candidate->ticket,"ERR\tcleared\n");candidate->phase=Phase::Rejected;candidate.reset();}mailbox.Finish(c.id,"OK\tcleared\n");Status();return;
 case Op::Owners:{std::ostringstream out;out<<"OK\towners\n";for(auto& owner:Owners())out<<owner.first<<'\t'<<Esc(String(Call(RuntimeShapes::api.name,owner.second.Get())))<<'\n';mailbox.Finish(c.id,out.str());return;}
 case Op::Nodes:{auto root=Owner(c.owner);FullResourceReload::AssemblyTree tree(root.Get());std::ostringstream out;out<<"OK\tnodes\t"<<c.owner<<'\n';for(const auto& node:tree.nodes)out<<(node.first.empty()?"-":node.first)<<'\t'<<Esc(String(Call(RuntimeShapes::api.name,node.second.Get())))<<'\n';mailbox.Finish(c.id,out.str());return;}
 }
}
#endif
void Frame(){
 static ULONGLONG lastReplacementSweep=0;
 const bool replacementSweepDue=!loadedReplacements.empty()&&(GetTickCount64()-lastReplacementSweep>=5000);
#if defined(EIEM_EFFECTS_DEBUG)
 if(!enabled||(!mailbox.waiting.load(std::memory_order_relaxed)&&!nativeWork&&!replacementSweepDue))return;
#else
 if(!enabled||(!nativeWork&&!replacementSweepDue))return;
#endif
 if(replacementSweepDue)lastReplacementSweep=GetTickCount64();
 if(!RuntimeShapes::Main())return;auto clock=NativeBundle::Clock();
#if defined(EIEM_EFFECTS_DEBUG)
 if(firstFramePending){firstFramePending=false;Log("[EFFECT-NATIVE-FIRST-FRAME] commandToNextUnityFrameMs=%.6f gpuVisibilityVerified=0",NativeBundle::Ms(firstFrameClock));}
 auto commands=mailbox.Drain();for(const auto& c:commands)try{Execute(c);}catch(const std::exception& e){mailbox.Finish(c.id,"ERR\t"+Esc(e.what())+"\n");Log("[EFFECT-NATIVE-REJECT] command=%llu reason=%s previousEffectRetained=%d",c.id,e.what(),int(bool(playing)));}
 if(candidate){try{auto g=candidate;while(NativeBundle::Ms(clock)<1.&&Step(*g))if(g->phase==Phase::Ready){ready=g;candidate.reset();mailbox.Finish(g->ticket,"OK\tready\treused=0\n");Log("[EFFECT-NATIVE-READY-NATIVE] key=%s prepareMs=%.6f bundles=%zu oldEffectRetained=%d",g->manifest->key.c_str(),NativeBundle::Ms(g->clock),g->bundles.size(),int(bool(playing)));Status();break;}}
  catch(const std::exception& e){mailbox.Finish(candidate->ticket,"ERR\t"+Esc(e.what())+"\n");Log("[EFFECT-NATIVE-REJECT] prepare=%s oldEffectRetained=%d",e.what(),int(bool(playing)));candidate->phase=Phase::Rejected;candidate->failure=e.what();candidate.reset();Status();}}
 if(playing)Observation::Tick(*playing);
#endif
 Collect();
#if defined(EIEM_EFFECTS_DEBUG)
 nativeWork=bool(candidate)||firstFramePending||!retiredReplacements.empty();
#else
 nativeWork=!retiredReplacements.empty();
#endif
 for(const auto& i:retiredInstances)nativeWork=nativeWork||!i->quarantined;
 for(const auto& g:generations){bool used=g->externalPins!=0;
#if defined(EIEM_EFFECTS_DEBUG)
  used=used||g==ready||(playing&&playing->generation==g);
#endif
  for(const auto& i:retiredInstances)used=used||i->generation==g;nativeWork=nativeWork||(!used&&!g->quarantined);}
 auto ms=NativeBundle::Ms(clock);if(ms>2.)Log("[EFFECT-NATIVE-FRAME] mainMs=%.6f softBudgetMs=1 nativeCallNotPreemptible=1",ms);
}

// Request/response is one UTF-8 message per connection. Unity commands return
// a ticket; RESULT polls immutable replies without touching IL2CPP on this thread.
#if defined(EIEM_EFFECTS_DEBUG)
int OwnerId(const std::string& text){size_t used=0;auto value=std::stoll(text,&used);Require(used==text.size()&&value>=INT_MIN&&value<=INT_MAX&&value!=0,"invalid signed Unity instance id");return int(value);}
std::string Dispatch(const std::string& message){
 try{Require(message.find('\0')==message.npos,"effect command contains NUL");std::vector<std::string> fields;std::istringstream in(message);std::string s;while(std::getline(in,s,'\t'))fields.push_back(s);Require(!fields.empty(),"empty effect command");
  if(fields[0]=="STATUS"&&fields.size()==1)return mailbox.Status();
  if(fields[0]=="RESULT"&&fields.size()==2){size_t used=0;auto id=std::stoull(fields[1],&used);Require(used==fields[1].size(),"invalid effect ticket");return mailbox.Result(id);}
  Command c;c.clock=NativeBundle::Clock();
  if(fields[0]=="OWNERS"&&fields.size()==1)c.op=Op::Owners;
  else if(fields[0]=="NODES"&&fields.size()==2){c.op=Op::Nodes;c.owner=OwnerId(fields[1]);}
  else if(fields[0]=="PREPARE"&&fields.size()==2){c.op=Op::Prepare;c.manifest=EiemEffectDebugPacket::ReadManifest(std::filesystem::u8path(fields[1]));}
  else if(fields[0]=="PLAY"&&fields.size()==3){c.op=Op::Play;c.owner=OwnerId(fields[1]);c.path=fields[2]=="-"?"":fields[2];}
  else if(fields[0]=="RELOAD_ATTACHMENT"&&fields.size()==2){auto path=std::filesystem::u8path(fields[1]);Require(path.is_absolute(),"attachment reload requires absolute resource path");auto resource=std::make_shared<const Resource>(Decode(EiemDirectory::Read(path),10));auto decoded=DecodeEffectAttachment(*resource,resource);c.op=Op::ReloadAttachment;c.package=decoded.first;c.attachment=std::make_shared<const EffectAttachment>(std::move(decoded.second));}
  else if(fields[0]=="STOP"&&fields.size()==1)c.op=Op::Stop;
  else if(fields[0]=="CLEAR"&&fields.size()==1)c.op=Op::Clear;
  else throw std::runtime_error("unknown effect command/arity");
  Require(active.load()||c.op==Op::Clear||c.op==Op::Stop,"effect debugger disabled by plugin host");
  return "QUEUED\t"+std::to_string(mailbox.Submit(std::move(c)))+"\n";
 }catch(const std::exception& e){return "ERR\t"+Esc(e.what())+"\n";}
}
bool CompleteIO(HANDLE pipe,OVERLAPPED& op,BOOL immediate,DWORD& bytes,DWORD timeout){
 if(immediate)return true;if(GetLastError()!=ERROR_IO_PENDING)return false;
 if(WaitForSingleObject(op.hEvent,timeout)!=WAIT_OBJECT_0){CancelIoEx(pipe,&op);GetOverlappedResult(pipe,&op,&bytes,TRUE);return false;}return GetOverlappedResult(pipe,&op,&bytes,FALSE)!=0;
}
DWORD WINAPI PipeMain(void*){
 auto name=L"\\\\.\\pipe\\EFF-Effects-"+std::to_wstring(GetCurrentProcessId());
 for(;;){auto pipe=CreateNamedPipeW(name.c_str(),PIPE_ACCESS_DUPLEX|FILE_FLAG_OVERLAPPED|FILE_FLAG_FIRST_PIPE_INSTANCE,PIPE_TYPE_MESSAGE|PIPE_READMODE_MESSAGE|PIPE_WAIT|PIPE_REJECT_REMOTE_CLIENTS,1,65536,65536,0,nullptr);
  if(pipe==INVALID_HANDLE_VALUE){Log("[EFFECT-NATIVE-PIPE-GAP] createError=%lu",GetLastError());return 1;}
  OVERLAPPED op{};op.hEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);if(!op.hEvent){CloseHandle(pipe);Log("[EFFECT-NATIVE-PIPE-GAP] eventCreateFailed=1");return 1;}DWORD bytes=0;auto connected=ConnectNamedPipe(pipe,&op);auto error=GetLastError();
  bool ok=connected||error==ERROR_PIPE_CONNECTED;if(!ok&&error==ERROR_IO_PENDING){WaitForSingleObject(op.hEvent,INFINITE);ok=GetOverlappedResult(pipe,&op,&bytes,FALSE)!=0;}
  if(ok){ResetEvent(op.hEvent);char input[65536];auto read=ReadFile(pipe,input,sizeof(input),&bytes,&op);
   if(CompleteIO(pipe,op,read,bytes,5000)){auto reply=Dispatch(std::string(input,bytes));ResetEvent(op.hEvent);auto written=WriteFile(pipe,reply.data(),DWORD(reply.size()),&bytes,&op);
    if(CompleteIO(pipe,op,written,bytes,5000)){ResetEvent(op.hEvent);char ack=0;auto received=ReadFile(pipe,&ack,1,&bytes,&op);CompleteIO(pipe,op,received,bytes,5000);}}}
  CloseHandle(op.hEvent);DisconnectNamedPipe(pipe);CloseHandle(pipe);
 }return 0;
}
#endif
void Install(void** assemblies,size_t count){
 try{Require(FullResourceReload::enabled&&NativeBundle::enabled&&FullResourceReload::originalCloneParent,"effect debug requires native resource and owner lifecycle bindings");auto method=FullResourceReload::Method;
  auto manager=FindClass("Beyond.Gameplay","EffectManager",assemblies,count),go=FindClass("UnityEngine","GameObject",assemblies,count),transform=FindClass("UnityEngine","Transform",assemblies,count),component=FindClass("UnityEngine","Component",assemblies,count),ps=FindClass("UnityEngine","ParticleSystem",assemblies,count),particleRenderer=FindClass("UnityEngine","ParticleSystemRenderer",assemblies,count);
  api.add=method(manager,"AddUnmanagedEffect",{"UnityEngine.GameObject"},"System.Void",false);api.remove=method(manager,"RemoveUnmanagedEffect",{"UnityEngine.GameObject"},"System.Void",false);
  api.active=method(go,"SetActive",{"System.Boolean"},"System.Void",false);api.activeSelf=method(go,"get_activeSelf",{},"System.Boolean",false);api.activeHierarchy=method(go,"get_activeInHierarchy",{},"System.Boolean",false);
  api.layer=method(go,"get_layer",{},"System.Int32",false);api.setLayer=method(go,"set_layer",{"System.Int32"},"System.Void",false);
  api.activeSelfIcall=(unsigned char(*)(void*))il2cpp_resolve_icall("UnityEngine.GameObject::get_activeSelf()");
  api.layerIcall=(int(*)(void*))il2cpp_resolve_icall("UnityEngine.GameObject::get_layer()");
  api.setParent=method(transform,"SetParent",{"UnityEngine.Transform","System.Boolean"},"System.Void",false);
  api.position=method(transform,"set_localPosition",{"UnityEngine.Vector3"},"System.Void",false);api.rotation=method(transform,"set_localRotation",{"UnityEngine.Quaternion"},"System.Void",false);api.scale=method(transform,"set_localScale",{"UnityEngine.Vector3"},"System.Void",false);
  api.play=method(ps,"Play",{"System.Boolean"},"System.Void",false);api.stop=method(ps,"Stop",{"System.Boolean"},"System.Void",false);api.clear=method(ps,"Clear",{"System.Boolean"},"System.Void",false);api.playOnAwake=method(ps,"get_playOnAwake",{},"System.Boolean",false);
  api.getComponent=method(component,"GetComponent",{"System.Type"},"UnityEngine.Component",false);
  if(particleRenderer){
   api.renderInUI=Exact(particleRenderer,"get_renderInUI",{},"System.Boolean",false);
   api.particleRendererType=FullResourceReload::Type(particleRenderer);
  }
  api.particleType=FullResourceReload::Type(ps);api.bundleType=FullResourceReload::Type(FindClass("UnityEngine","AssetBundle",assemblies,count));
  for(const char* name:{"Material","Mesh","Texture2D","Texture3D","Texture2DArray","Cubemap","CubemapArray","Sprite","Shader","AnimationClip"}){auto klass=FindClass("UnityEngine",name,assemblies,count);if(klass)api.gameTypes.emplace(name,FullResourceReload::Type(klass));}
  api.allBundles=method(FindClass("UnityEngine","Resources",assemblies,count),"FindObjectsOfTypeAll",{"System.Type"},"UnityEngine.Object[]",true);
    Observation::Install(ps,transform,assemblies,count);
    enabled=true;Status();Log("[EFFECT-NATIVE-READY] ownerLifecycle=model-part+ui-loader renderLayerFollow=1 uiRendererReadback=%d",int(api.getComponent&&api.renderInUI));
#if defined(EIEM_EFFECTS_DEBUG)
  auto worker=CreateThread(nullptr,0,PipeMain,nullptr,0,nullptr);Require(worker,"effect debug pipe thread creation failed");CloseHandle(worker);
  Log("[EFFECT-DEBUG-READY] pipe=\\\\.\\pipe\\EFF-Effects-%lu productionBuildOptIn=1 workerUnityCalls=0",GetCurrentProcessId());
#endif
 }catch(const std::exception& e){enabled=false;Log("[EFFECT-NATIVE-REJECT] install=%s productionStartupPreserved=1",e.what());}
}
} // namespace EffectDebug
} // namespace Entry
