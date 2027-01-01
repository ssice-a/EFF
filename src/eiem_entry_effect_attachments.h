#pragma once
namespace Entry {
#if !defined(EIEM_SPLIT_TU_BUILD)
namespace RuntimeStage { bool IsInLoadingOrTransition() noexcept; }
namespace RuntimeAudio {
void TriggerAudio(const std::string& pkgId, const std::string& targetId,
                  float volMult, float pitchMult,
                  const std::array<float, 3>* worldPos) noexcept;
void StartEffectLoop(uint64_t effectKey, const std::string& pkgId, const std::string& targetId,
                     const std::array<float, 3>* worldPos = nullptr) noexcept;
void UpdateEffectLoopPos(uint64_t effectKey, const std::array<float, 3>& worldPos) noexcept;
void StopEffectLoop(uint64_t effectKey) noexcept;
}
#endif
namespace RuntimeGameBones::DisplayPose {
void* ActiveTarget(void* source) noexcept;
void* EnsureBoneForSource(void* source) noexcept;
uint64_t TopologyRevision() noexcept;
void* InstalledNativeBones(void* renderer) noexcept;
void* InstalledNativeRootBone(void* renderer) noexcept;
}
namespace RuntimeAttachments {
using RuntimeShapes::Ref;using FullResourceReload::Call;namespace Native=EffectDebug;
struct AnchorPin {std::shared_ptr<RuntimeAuthorTransforms::Basis> basis;std::shared_ptr<RuntimeAuthorTransforms::Tree> mount;};
struct Binding {std::shared_ptr<AnchorPin> anchor;std::shared_ptr<RuntimeAuthorTransforms::Tree> mount;std::string package,id,variable,contextPath;Ref owner,parent,activeParent;std::vector<Ref> renderers;std::vector<Ref> rendererGos;EffectAttachment attachment;std::shared_ptr<Native::Generation> generation;std::shared_ptr<Native::Instance> instance;uint64_t displayTopologyRev=~uint64_t(0);uint64_t audioLoopKey=0;ULONGLONG hiddenAt=0;ULONGLONG instanceBornAt=0;ULONGLONG recoverCooldownUntil=0;unsigned recoverCount=0;bool failed=false,changed=false;};
inline uint64_t nextEffectAudioKey = 1;
inline bool TryGetEffectWorldPos(const Binding& b, std::array<float, 3>& outPos) noexcept {
 if(!RuntimeShapes::managedAlive||!FullResourceReload::api.goTransform)return false;
 static void* getWorldPos=nullptr;
 static bool worldPosLookedUp=false;
 if(!worldPosLookedUp){
  worldPosLookedUp=true;
  if(RuntimeShapes::api.transformClass)
   getWorldPos=Exact(RuntimeShapes::api.transformClass,"get_position",{},"UnityEngine.Vector3",false);
 }
 if(!getWorldPos)return false;
 void* tr=nullptr;
 if(b.instance&&RuntimeShapes::Alive(b.instance->object.Get())){
  try{tr=Call(FullResourceReload::api.goTransform,b.instance->object.Get());}catch(...){}
 }
 if(!RuntimeShapes::Alive(tr)&&RuntimeShapes::Alive(b.parent.Get()))tr=b.parent.Get();
 if(!RuntimeShapes::Alive(tr))return false;
 try{outPos=RuntimeShapes::Scalar<std::array<float,3>>(getWorldPos,tr);return true;}
 catch(...){return false;}
}
void CacheRendererGos(Binding& b) noexcept {
 b.rendererGos.clear();
 b.rendererGos.reserve(b.renderers.size());
 for(const auto& r:b.renderers){
  void* go=nullptr;
  if(RuntimeShapes::Alive(r.Get())&&FullResourceReload::api.componentGo){
   try{go=Call(FullResourceReload::api.componentGo,r.Get());}catch(...){}
  }
  b.rendererGos.push_back(RuntimeShapes::Alive(go)?Ref::Make(go,true):Ref{});
 }
}
bool RendererCandidateMatches(bool sourceProof,const std::string& expectedPath,const std::string& actualPath,bool emptyPathIsWildcard){
 return sourceProof&&((expectedPath.empty()&&emptyPathIsWildcard)||expectedPath==actualPath);
}
bool DeclaredRendererMatches(const EffectAttachment& e,const std::string& actual,const std::set<Identity>& identities,bool provenPart){
 if(RendererCandidateMatches(provenPart||identities.count({e.targetPath,e.targetAsset})!=0,e.rendererPath,actual,true))return true;
 for(const auto& t:e.lodTargets)if(t.renderer==actual&&(provenPart||identities.count({t.path,t.asset})!=0))return true;return false;
}
// LOD renderers sharing a bone use one instance; separate skeleton copies
// under the same model root need their own instance and visibility state.
using BindingKey=std::tuple<std::string,std::string,uintptr_t,uintptr_t>;
BindingKey KeyFor(const std::string& package,const std::string& effect,void* owner,void* parent){
 return {package,effect,reinterpret_cast<uintptr_t>(owner),reinterpret_cast<uintptr_t>(parent)};
}
std::map<BindingKey,Binding> bindings;
uint64_t revision=0;
bool needed=false,needsAllHelpers=false;unsigned cleanupTick=0;
std::map<std::pair<std::string,std::string>,EffectAttachment> overrides;
// Presence of a package is authoritative, including an intentionally empty map.
std::map<std::string,std::map<std::string,EffectAttachment>> diskEffects;
const std::map<std::string,EffectAttachment>& Effects(const Package& p){auto found=diskEffects.find(p.id);return found==diskEffects.end()?p.effects:found->second;}
bool DeclaresMount(const Package& package,const std::string& id){
 const auto& effects=Effects(package);auto found=effects.find(id);
 return found!=effects.end()&&!IsGamePrefabReplacement(found->second);
}
std::shared_ptr<const std::vector<Package>> standalone=std::make_shared<const std::vector<Package>>();
bool IsStandalonePackage(const Package& package){return standalone&&std::any_of(standalone->begin(),standalone->end(),[&](const Package& row){return row.id==package.id&&row.root==package.root;});}
std::vector<const Package*> RuntimePackages(){std::vector<const Package*> result;auto graph=RuntimeControls::controlGraph;
 if(graph)for(const auto& package:*graph)if(!IsStandalonePackage(package)&&!RuntimeControls::disabledAppearanceMods.count(package.id))result.push_back(&package);
 if(standalone)for(const auto& package:*standalone)if(!RuntimeControls::disabledAppearanceMods.count(package.id))result.push_back(&package);return result;}
std::shared_ptr<const std::vector<Package>> pendingStandalone;
std::map<std::string,std::map<std::string,EffectAttachment>> pendingEffects;
struct AttachmentStamp {std::string hierarchy,node,part,bone,variable,nativeKey,targetPrefab,rendererPath,targetPath,targetAsset,lodIdentity,audioSpawn,audioLoop,audioStop;bool autoplay=true;std::array<float,3> position{0,0,0},scale{1,1,1};std::array<float,4> rotation{0,0,0,1};std::vector<std::string> targetBones;
 bool operator==(const AttachmentStamp& other)const{return hierarchy==other.hierarchy&&node==other.node&&part==other.part&&bone==other.bone&&variable==other.variable&&nativeKey==other.nativeKey&&targetPrefab==other.targetPrefab&&rendererPath==other.rendererPath&&targetPath==other.targetPath&&targetAsset==other.targetAsset&&autoplay==other.autoplay&&position==other.position&&scale==other.scale&&rotation==other.rotation&&targetBones==other.targetBones&&lodIdentity==other.lodIdentity&&audioSpawn==other.audioSpawn&&audioLoop==other.audioLoop&&audioStop==other.audioStop;}
 bool operator!=(const AttachmentStamp& other)const{return !(*this==other);}
};
using AttachmentStamps=std::map<std::tuple<unsigned,std::string,std::string>,AttachmentStamp>;
AttachmentStamps activeStamps;bool stampsInitialized=false,pendingForceReload=false;
std::mutex reloadMutex;std::atomic<bool> reloadPending{false};uint64_t reconcileClock=0;
std::map<void*,Ref> pendingOwners;
std::map<void*,Ref> retryOwners;
void QueueOwnerReady(void* root){if(!needed||!root)return;if(!pendingOwners.count(root))pendingOwners.emplace(root,Ref::Make(root,true));}
bool NeedsAllHelpers() noexcept {return needed&&needsAllHelpers;}
std::map<int,Ref> ReconcileOwners(){
 // The game lifecycle directory collapses descendants under model roots.
 // Attachment addresses belong to the exact root that completed its callback,
 // e.g. a weapon helper below a character. Keep those proven live contexts
 // when refreshing definitions; matching only the ancestor changes every
 // relative Renderer path and leaves its child's old instance untouched.
 auto owners=Native::Owners();
 auto include=[&](const Ref& owner){auto root=owner.Get();if(RuntimeShapes::Alive(root))owners.emplace(FullResourceReload::Id(root),owner);};
 for(const auto& row:bindings)include(row.second.owner);
 for(const auto& row:pendingOwners)include(row.second);
 for(const auto& row:retryOwners)include(row.second);
 return owners;
}
std::string OwnerPath(void* root){for(const auto& row:FullResourceReload::liveParts)if(row.second.root.Get()==root)return row.second.path;auto ui=FullResourceReload::liveUIModels.find(root);if(ui!=FullResourceReload::liveUIModels.end())return ui->second.path;auto clone=FullResourceReload::liveControlledClones.find(root);if(clone!=FullResourceReload::liveControlledClones.end()&&clone->second.root.Get()==root)return clone->second.path;for(const auto& row:FullResourceReload::liveHelperModels)if(row.second.root.Get()==root)return "render-helper";return {};}
void AddStamps(AttachmentStamps& result,unsigned source,const Package& package,const std::map<std::string,EffectAttachment>& effects,bool applyOverrides){for(const auto& row:effects){const EffectAttachment* effect=&row.second;if(applyOverrides){auto replacement=overrides.find({package.id,row.first});if(replacement!=overrides.end())effect=&replacement->second;}if(IsGamePrefabReplacement(*effect))continue;AttachmentStamp stamp;stamp.hierarchy=effect->hierarchy?RuntimeAuthorTransforms::Signature(package,*effect->hierarchy):std::string();stamp.node=effect->node;stamp.part=effect->part;stamp.bone=effect->bone;stamp.variable=effect->variable;stamp.nativeKey=effect->native?effect->native->key:std::string();stamp.targetPrefab=effect->targetPrefab;stamp.rendererPath=effect->rendererPath;stamp.targetPath=effect->targetPath;stamp.targetAsset=effect->targetAsset;stamp.targetBones=effect->targetBones;stamp.lodIdentity=EffectLodIdentity(*effect);stamp.audioSpawn=effect->audioSpawn;stamp.audioLoop=effect->audioLoop;stamp.audioStop=effect->audioStop;stamp.autoplay=effect->autoplay;stamp.position=effect->position;stamp.rotation=effect->rotation;stamp.scale=effect->scale;result.emplace(std::make_tuple(source,package.id,row.first),std::move(stamp));}}
AttachmentStamps CaptureStamps(){AttachmentStamps result;auto graph=RuntimeControls::controlGraph;if(graph)for(const auto& p:*graph)if(!IsStandalonePackage(p)&&!RuntimeControls::disabledAppearanceMods.count(p.id)){AddStamps(result,0,p,p.effects,false);AddStamps(result,1,p,Effects(p),true);}if(standalone)for(const auto& p:*standalone)if(!RuntimeControls::disabledAppearanceMods.count(p.id))AddStamps(result,2,p,Effects(p),true);return result;}
bool HasMountEffects(const std::map<std::string,EffectAttachment>& effects){return std::any_of(effects.begin(),effects.end(),[](const auto& row){return !IsGamePrefabReplacement(row.second);});}
bool HasNonSurfaceMountTargets(const std::map<std::string,EffectAttachment>& effects){
 for(const auto& row:effects){
  const auto& e=row.second;
  if(IsGamePrefabReplacement(e))continue;
  if(!e.part.empty())continue; // part-mounted effects attach to controlled mod renderers (hasModRenderers=true)
  if(e.targetPath.empty())return true;
  auto lo=FullResourceReload::NormalizeAssetPath(e.targetPath);
  const bool isCharNpcEnemy=lo.find("/characters/")!=std::string::npos||lo.find("chr_")!=std::string::npos||
      lo.find("/npc/")!=std::string::npos||lo.find("/npcs/")!=std::string::npos||
      lo.find("/actor/")!=std::string::npos||lo.find("/actors/")!=std::string::npos||
      lo.find("/enemies/")!=std::string::npos||lo.find("/enemy/")!=std::string::npos||
      lo.find("eny_")!=std::string::npos||lo.find("enemy_")!=std::string::npos;
  if(!isCharNpcEnemy)return true;
 }
 return false;
}
void PublishPrefabReplacements(){auto packages=RuntimePackages();EffectDebug::PublishReplacements(packages);}
void PrepareDiskReload(bool force=true){try{
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::EffectDisk);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
 // New-format declarations already own lazy native inputs. Do not read old
 // effect containers or search the enabled Mods for alternate resource graphs.
 auto generation=DemandLoadingProbe::CurrentInstalledGeneration();
 auto own=DemandLoadingProbe::StandalonePackages(generation);
 if(!own)own=std::make_shared<const std::vector<Package>>();
 std::map<std::string,std::map<std::string,EffectAttachment>> attached;
 auto graph=std::atomic_load(&published);if(graph)for(const auto& p:*graph)attached[p.id]=p.effects;
#else
 StandaloneEffects::PublishReadLock publication(gameDirectory/"plugin/mods");
 auto own=std::make_shared<const std::vector<Package>>(StandaloneEffects::ReadAll(gameDirectory));std::map<std::string,std::map<std::string,EffectAttachment>> attached;auto config=settings.Get();
 for(const auto& p:*own)for(const auto& key:p.bindings)Require(!EiemShortcutOverlapsGlobal(key.key,config.reload)&&!EiemShortcutOverlapsGlobal(key.key,config.gui),"effect Mod key overlaps global shortcut");
 auto graph=std::atomic_load(&published);if(graph)for(const auto& p:*graph)attached[p.id]=StandaloneEffects::ReadAttached(p);
#endif
 std::lock_guard<std::mutex> lock(reloadMutex);pendingStandalone=std::move(own);pendingEffects=std::move(attached);pendingForceReload=pendingForceReload||force;reloadPending=true;
 performance.hit=true;Log("[EFFECT-RELOAD] prepared=1 modelRebuilds=0");
 }catch(const std::exception& e){{std::lock_guard<std::mutex> lock(reloadMutex);pendingStandalone.reset();pendingEffects.clear();pendingForceReload=false;reloadPending=false;}Log("[EFFECT-RELOAD-REJECT] reason=%s oldEffectsRetained=1",e.what());}}
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
void CommitResourceGeneration(const std::shared_ptr<const DemandLoadingProbe::InstalledGeneration>& next) noexcept {
 if(!next)return;DemandLoadingProbe::PublishInstalledGeneration(next);
 standalone=next->standalone;
 diskEffects.clear();overrides.clear();needed=false;
 for(const auto& package:*standalone)if(!RuntimeControls::disabledAppearanceMods.count(package.id))needed|=HasMountEffects(package.effects);
 auto graph=RuntimeControls::controlGraph;if(graph)for(const auto& package:*graph)if(!IsStandalonePackage(package)&&!RuntimeControls::disabledAppearanceMods.count(package.id))needed|=HasMountEffects(package.effects);
 PublishPrefabReplacements();
 {std::lock_guard<std::mutex> lock(reloadMutex);pendingStandalone.reset();pendingEffects.clear();pendingForceReload=false;reloadPending=false;}
}
#endif
void DetachAnchorPin(Binding& b) noexcept {
 if(!RuntimeShapes::managedAlive||!RuntimeShapes::Main()||!Native::api.setParent||!FullResourceReload::api.goTransform)return;
 auto detachGo=[](void* go) noexcept {
  if(!RuntimeShapes::Alive(go))return;
  try{
   auto tr=Call(FullResourceReload::api.goTransform,go);
   if(!RuntimeShapes::Alive(tr))return;
   unsigned char keepWorld=0;
   void* args[]={nullptr,&keepWorld};
   Call(Native::api.setParent,tr,args);
  }catch(...){}
 };
 if(b.anchor&&b.anchor->basis)detachGo(b.anchor->basis->root.Get());
 if(b.mount)detachGo(b.mount->root.Get());
}
void Stop(Binding& b,bool playStopAudio=false){
 const bool wasRunning=bool(b.instance)||b.audioLoopKey!=0;
 if(b.audioLoopKey){
  RuntimeAudio::StopEffectLoop(b.audioLoopKey);
  b.audioLoopKey=0;
 }
 if(playStopAudio&&wasRunning&&!b.attachment.audioStop.empty()){
  std::array<float,3> pos{};
  const bool hasPos=TryGetEffectWorldPos(b,pos);
  RuntimeAudio::TriggerAudio(b.package,b.attachment.audioStop,1.f,1.f,hasPos?&pos:nullptr);
 }
 if(b.instance){--b.instance->generation->externalPins;Native::Retire(b.instance);b.instance.reset();}
 b.instanceBornAt=0;
 if(!b.mount&&!(b.anchor&&b.anchor->basis))b.activeParent={};
 b.displayTopologyRev=~uint64_t(0);
}
void Release(Binding& b,bool detachAnchors=false){
 Stop(b,false);
 if(detachAnchors)DetachAnchorPin(b);
 b.activeParent={};b.displayTopologyRev=~uint64_t(0);
 if(b.generation){--b.generation->externalPins;b.generation.reset();Native::nativeWork=true;}
}
void* TopOwnedGameObject(const Binding& b) noexcept {
 if(b.anchor&&b.anchor->basis&&RuntimeShapes::Alive(b.anchor->basis->root.Get()))return b.anchor->basis->root.Get();
 if(b.mount&&RuntimeShapes::Alive(b.mount->root.Get()))return b.mount->root.Get();
 if(b.instance&&RuntimeShapes::Alive(b.instance->object.Get()))return b.instance->object.Get();
 return nullptr;
}
void* EffectiveBoneParent(const Binding& b) noexcept {
 auto base=b.parent.Get();
 if(!RuntimeShapes::Alive(base))return nullptr;
 if(!b.attachment.bone.empty()){
  if(auto disp=RuntimeGameBones::DisplayPose::ActiveTarget(base);RuntimeShapes::Alive(disp))return disp;
  if(auto disp=RuntimeGameBones::DisplayPose::EnsureBoneForSource(base);RuntimeShapes::Alive(disp))return disp;
 }
 return base;
}
void SyncBindingDisplayParent(Binding& b) noexcept {
 if(!RuntimeShapes::managedAlive||!RuntimeShapes::Main()||!Native::api.setParent||!FullResourceReload::api.goTransform)return;
 if(b.attachment.bone.empty())return;
 const uint64_t topoRev=RuntimeGameBones::DisplayPose::TopologyRevision();
 if(b.displayTopologyRev==topoRev&&b.activeParent.handle&&RuntimeShapes::Alive(b.activeParent.Get()))return;
 auto targetParent=EffectiveBoneParent(b);
 if(!RuntimeShapes::Alive(targetParent))return;
 auto topGo=TopOwnedGameObject(b);
 if(!RuntimeShapes::Alive(topGo)){b.activeParent={};b.displayTopologyRev=~uint64_t(0);return;}
 auto reparentGo=[&](void* go) -> bool {
  if(!RuntimeShapes::Alive(go))return false;
  auto tr=Call(FullResourceReload::api.goTransform,go);
  if(!RuntimeShapes::Alive(tr))return false;
  if(FullResourceReload::api.parent&&Call(FullResourceReload::api.parent,tr)==targetParent)return false;
  unsigned char keepWorld=0;
  void* args[]={targetParent,&keepWorld};
  Call(Native::api.setParent,tr,args);
  return true;
 };
 try{
  bool moved=false;
  if(b.activeParent.Get()!=targetParent)moved|=reparentGo(topGo);
  // During async F10 reload, b.instance may still hold a previous AnchorPin (basis/mount)
  // distinct from b.anchor; reparent it too so DisplayPose DestroyImmediate cannot kill it!
  if(b.instance){
   void* oldGo=nullptr;
   if(b.instance->anchorOwner&&b.instance->anchorOwner.get()!=b.anchor.get()){
    auto oldPin=std::static_pointer_cast<AnchorPin>(b.instance->anchorOwner);
    if(oldPin->basis&&RuntimeShapes::Alive(oldPin->basis->root.Get()))
     oldGo=oldPin->basis->root.Get();
    else if(oldPin->mount&&RuntimeShapes::Alive(oldPin->mount->root.Get()))
     oldGo=oldPin->mount->root.Get();
   }else if(!b.instance->anchorOwner&&RuntimeShapes::Alive(b.instance->object.Get())&&b.instance->object.Get()!=topGo){
    oldGo=b.instance->object.Get();
   }
   if(oldGo&&oldGo!=topGo)moved|=reparentGo(oldGo);
  }
  b.activeParent=Ref::Make(targetParent,true);
  b.displayTopologyRev=topoRev;
  if(moved){
   Log("[EFFECT-ATTACHMENT-DISPLAY] package=%s effect=%s owner=%p mode=%s",
       b.package.c_str(),b.id.c_str(),b.owner.Get(),
       targetParent==b.parent.Get()?"native":"display");
  }
 }catch(const std::exception& error){Log("[EFFECT-ATTACHMENT-GAP] displayReparent=%s",error.what());}
}
void SyncDisplayParents() noexcept {
 if(!RuntimeShapes::managedAlive||!RuntimeShapes::Main()||bindings.empty())return;
 for(auto& row:bindings)SyncBindingDisplayParent(row.second);
}
void CollectEffectBones(void* animatorRoot,std::vector<void*>& out) noexcept {
 if(!RuntimeShapes::Alive(animatorRoot)||bindings.empty())return;
 for(const auto& row:bindings){
  if(row.second.attachment.bone.empty())continue;
  auto p=row.second.parent.Get();
  if(RuntimeShapes::Alive(p)&&p!=animatorRoot)out.push_back(p);
 }
}
std::shared_ptr<Native::Generation> Acquire(const std::shared_ptr<const EiemEffectNative::Manifest>& manifest,const std::string& contextPath){
 for(const auto& g:Native::generations)if(!g->finished&&g->manifest->key==manifest->key){
  bool same=g->manifest->prefab==manifest->prefab&&g->manifest->rootName==manifest->rootName&&g->manifest->root==manifest->root&&g->manifest->particles==manifest->particles&&g->manifest->bundles.size()==manifest->bundles.size();
  for(size_t i=0;same&&i<manifest->bundles.size();++i)same=g->manifest->bundles[i].hash==manifest->bundles[i].hash&&g->manifest->bundles[i].dependencies==manifest->bundles[i].dependencies;
  Require(same,"effect native namespace reused with incompatible content");Require(!g->quarantined,"effect native namespace awaits safe cleanup: "+g->failure);if(g->contextPath.empty())g->contextPath=contextPath;++g->externalPins;return g;
 }
 auto g=std::make_shared<Native::Generation>();g->manifest=manifest;g->contextPath=contextPath;g->clock=NativeBundle::Clock();g->bundles.resize(manifest->bundles.size());g->externalPins=1;Native::generations.push_back(g);Native::nativeWork=true;return g;
}
void* Parent(void* root,void* renderer,const Package& p,const EffectAttachment& effect){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::EffectMount);
 if(effect.bone.empty()){Require(RuntimeShapes::RendererKind(renderer)!=0,"renderer-mounted effect owner Renderer absent");auto gameObject=FullResourceReload::Call(FullResourceReload::api.componentGo,renderer);Require(RuntimeShapes::Alive(gameObject),"renderer-mounted effect owner GameObject absent");auto transform=FullResourceReload::Call(FullResourceReload::api.goTransform,gameObject);Require(RuntimeShapes::Alive(transform),"renderer-mounted effect owner Transform absent");return transform;}
 Require(RuntimeShapes::RendererKind(renderer)==137,"bone effect requires a skinned owner mesh");auto expected=effect.part.empty()?effect.targetBones:p.meshes.at(p.parts.at(effect.part).mesh).bones;
 if(effect.part.empty())if(auto spec=RuntimeShapes::Match(renderer,RuntimeShapes::SourceMesh(renderer)))if(RuntimeControls::controlGraph)for(const auto& author:*RuntimeControls::controlGraph)if(author.id==spec->package)expected=author.meshes.at(author.parts.at(spec->part).mesh).bones;
 void* nativeBones=RuntimeGameBones::DisplayPose::InstalledNativeBones(renderer);
 auto array=nativeBones?Ref::Make(nativeBones,false):Ref::Make(FullResourceReload::Call(RuntimeShapes::api.bones,renderer),false);size_t count=0;
 Require(ArrayLength(array.Get(),&count),"effect owner bone array unavailable: "+effect.part);
 Require(count==expected.size(),"effect owner bone palette differs: part="+effect.part+" expected="+std::to_string(expected.size())+" actual="+std::to_string(count));
 auto bones=FullResourceReload::ReferenceArray(array.Get(),count);Require(!bones.empty(),"effect owner mesh has no skeleton provenance");
 void* nativeRoot=RuntimeGameBones::DisplayPose::InstalledNativeRootBone(renderer);
 auto rootBone=RuntimeShapes::Alive(nativeRoot)?Ref::Make(nativeRoot,false):Ref::Make(FullResourceReload::Call(RuntimeShapes::api.rootBone,renderer),false);FullResourceReload::BoneHierarchy hierarchy(root);void* anchor=nullptr;size_t anchors=0;
 for(auto candidate:hierarchy.Chain(rootBone.Get())){bool matches=true;for(size_t i=0;i<bones.size();++i){auto chain=hierarchy.Chain(bones[i]);if(std::find(chain.begin(),chain.end(),candidate)==chain.end()||hierarchy.Relative(chain,candidate)!=expected[i]){matches=false;break;}}if(matches){anchor=candidate;++anchors;}}
 Require(anchors==1,"effect skeleton anchor missing/ambiguous");FullResourceReload::AssemblyTree tree(root);void* parent=nullptr;size_t matches=0;
 for(const auto& node:tree.nodes){auto chain=hierarchy.Chain(node.second.Get());if(std::find(chain.begin(),chain.end(),anchor)!=chain.end()&&hierarchy.Relative(chain,anchor)==effect.bone){parent=node.second.Get();++matches;}}
 Require(matches==1,"effect bone path absent/ambiguous in owner skeleton: "+effect.bone);return parent;
}
void ModelReadyDetails(void* root,bool audit){
 if(!needed&&bindings.empty()){if(root)retryOwners.erase(root);return;}
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::EffectBind);
 if(!root||!Native::enabled||!RuntimeShapes::Main())return;
 if(!RuntimeShapes::Alive(root)){retryOwners.erase(root);return;}
 auto packages=RuntimePackages();
 bool any=false;for(auto p:packages)any|=!Effects(*p).empty();if(!any){retryOwners.erase(root);return;}performance.hit=true;bool retry=false;
 DemandLoadingProbe::ObserveNativeMeshSource(root,OwnerPath(root));
 auto renderers=FullResourceReload::Components(root);
 for(auto package:packages){const auto& p=*package;std::map<std::string,EffectAttachment> effects=Effects(p);for(const auto& replacement:overrides)if(replacement.first.first==p.id)effects[replacement.first.second]=replacement.second;
  for(const auto& row:effects){const auto& e=row.second;if(IsGamePrefabReplacement(e))continue;std::vector<Ref> matched;std::unique_ptr<FullResourceReload::BoneHierarchy> rendererHierarchy;
   auto rendererPath=[&](const Ref& r,const RuntimeControls::Spec* part=nullptr){
    if(!rendererHierarchy)rendererHierarchy=std::make_unique<FullResourceReload::BoneHierarchy>(root);
    auto go=Ref::Make(Call(FullResourceReload::api.componentGo,r.Get()),false);
    auto transform=Call(FullResourceReload::api.goTransform,go.Get());
    auto chain=rendererHierarchy->Chain(transform);
    // Generated Parts are direct children of the original Renderer owner.
    // The tag must agree with the already matched Part before using its parent.
    if(part&&chain.size()>1){
     const auto marker=RendererPartMarker(rendererHierarchy->Name(transform));
     if(marker==part->marker||RuntimeControls::FindPartSpec(marker)==part)
      chain.erase(chain.begin());
    }
    return rendererHierarchy->Relative(chain,rendererHierarchy->root.Get());
   };
  // A postmodel and a gameplay/display prefab can share the same source Mesh.
  // Verify renderer address + proven logical Mesh identity + skeleton palette;
  // the author prefab is provenance, not a live instance address.
  // RuntimeControls prepares this Part's proven marker for EVERY target in
  // its Replace rule, including inactive LODs. Never fall back to a sibling
  // Part or an unverified same-name Mesh when the attachment has a Part.
   for(const auto& r:renderers){auto mesh=RuntimeShapes::SourceMesh(r.Get());if(!RuntimeShapes::Alive(mesh))continue;
    auto spec=RuntimeShapes::Match(r.Get(),mesh);bool provenPart=spec&&spec->package==p.id&&!e.part.empty()&&spec->part==e.part;
    if(!provenPart&&!e.part.empty())continue;
    // A Part binds all of its generated renderers unless explicit LOD routes
    // were authored. The source path can name their original parent only.
    if(provenPart&&e.lodTargets.empty()){matched.push_back(r);continue;}
    auto identities=DemandLoadingProbe::ProvenNativeMeshIdentities(mesh);
    if(spec&&e.part.empty()&&RuntimeControls::controlGraph)for(const auto& author:*RuntimeControls::controlGraph)if(author.id==spec->package)
     for(const auto& rule:author.rules)if(std::find(rule.second.parts.begin(),rule.second.parts.end(),spec->part)!=rule.second.parts.end())
      for(const auto& target:rule.second.targets)identities.insert(target.second);
    if(DeclaredRendererMatches(e,e.rendererPath.empty()&&e.lodTargets.empty()?std::string():rendererPath(r,provenPart?spec:nullptr),identities,provenPart))matched.push_back(r);}
  if(audit&&!matched.empty()){size_t packageRenderers=0;std::string sample;
   for(const auto& r:renderers){auto mesh=RuntimeShapes::SourceMesh(r.Get());auto spec=RuntimeShapes::Match(r.Get(),mesh);if(spec&&spec->package==p.id){++packageRenderers;if(sample.empty())sample=spec->part;}}
   Log("[EFFECT-ATTACHMENT-MATCH] package=%s effect=%s owner=%p scope=%s path=%s renderers=%zu packageRenderers=%zu matched=%zu requiredPart=%s samplePart=%s",p.id.c_str(),e.id.c_str(),root,FullResourceReload::liveUIModels.count(root)?"ui":"model-part",OwnerPath(root).c_str(),renderers.size(),packageRenderers,matched.size(),e.part.c_str(),sample.c_str());
  }
  std::map<void*,std::vector<Ref>> groups;
  try{void* staticAnchor=nullptr;if(e.lodAnchor&&!matched.empty()){
    auto transform=Parent(root,matched.front().Get(),p,e);if(!rendererHierarchy)rendererHierarchy=std::make_unique<FullResourceReload::BoneHierarchy>(root);
    auto chain=rendererHierarchy->Chain(transform);
    for(auto ancestor:chain)if(rendererHierarchy->Relative(rendererHierarchy->Chain(ancestor),rendererHierarchy->root.Get())==e.lodAnchor->path){staticAnchor=ancestor;break;}
    Require(staticAnchor,"effect stable LOD ancestor absent");
   }
   for(const auto& r:matched){auto target=e;if(e.part.empty()&&!e.lodTargets.empty()){auto actual=rendererPath(r);for(const auto& lod:e.lodTargets)if(lod.renderer==actual)target.targetBones=lod.bones;}
    groups[staticAnchor?staticAnchor:Parent(root,r.Get(),p,target)].push_back(r);}}
  catch(const std::exception& error){retry=true;Log("[EFFECT-ATTACHMENT-GAP] package=%s effect=%s reason=%s previousInstanceRetained=1",p.id.c_str(),e.id.c_str(),error.what());continue;}
  const auto ownerKey=reinterpret_cast<uintptr_t>(root);
  for(auto it=bindings.lower_bound({p.id,e.id,ownerKey,0});it!=bindings.end()&&std::get<0>(it->first)==p.id&&std::get<1>(it->first)==e.id&&std::get<2>(it->first)==ownerKey;)
   if(!groups.count(reinterpret_cast<void*>(std::get<3>(it->first)))){Release(it->second);it=bindings.erase(it);}else ++it;
  for(auto& group:groups){auto key=KeyFor(p.id,e.id,root,group.first);auto& matched=group.second;auto existing=bindings.find(key);
  if(existing!=bindings.end()){auto& old=existing->second;const auto& a=old.attachment;bool same=old.generation&&old.generation->manifest->key==e.native->key&&!old.failed&&a.part==e.part&&a.bone==e.bone&&a.variable==e.variable&&a.targetPrefab==e.targetPrefab&&a.rendererPath==e.rendererPath&&a.targetPath==e.targetPath&&a.targetAsset==e.targetAsset&&a.targetBones==e.targetBones&&a.position==e.position&&a.rotation==e.rotation&&a.scale==e.scale&&a.autoplay==e.autoplay;
   if(same){same=EffectLodIdentity(a)==EffectLodIdentity(e)&&a.node==e.node&&bool(a.hierarchy)==bool(e.hierarchy)&&
     a.audioSpawn==e.audioSpawn&&a.audioLoop==e.audioLoop&&a.audioStop==e.audioStop&&
     (!e.hierarchy||(old.mount&&RuntimeShapes::Alive(old.mount->root.Get())&&old.mount->signature==RuntimeAuthorTransforms::Signature(p,*e.hierarchy)))&&
     (!e.lodAnchor||(old.anchor&&old.anchor->basis&&RuntimeShapes::Alive(old.anchor->basis->root.Get())));}
   if(same){bool sameRenderers=old.renderers.size()==matched.size();for(size_t i=0;sameRenderers&&i<matched.size();++i)sameRenderers=old.renderers[i].Get()==matched[i].Get();
    // A late/retired LOD only changes which Renderer supplies visibility and
    // layer. Keep the bone's running simulation and native resource pins.
    if(!sameRenderers){old.renderers=std::move(matched);CacheRendererGos(old);Log("[EFFECT-ATTACHMENT-LOD] package=%s effect=%s owner=%p renderers=%zu lodCoverage=all playbackRetained=1",p.id.c_str(),e.id.c_str(),root,old.renderers.size());}continue;}}
  try{Binding b;b.package=p.id;b.id=e.id;b.variable=e.variable;b.attachment=e;b.changed=true;b.owner=Ref::Make(root,true);b.parent=Ref::Make(group.first,false);b.renderers=std::move(matched);CacheRendererGos(b);
   if(e.lodAnchor||e.hierarchy)b.anchor=std::make_shared<AnchorPin>();
   if(e.lodAnchor)b.anchor->basis=RuntimeAuthorTransforms::AcquireBasis(root,group.first,p,e);
   if(e.hierarchy){b.mount=RuntimeAuthorTransforms::Acquire(root,b.anchor->basis?b.anchor->basis->tip.Get():group.first,p,e.hierarchy);b.anchor->mount=b.mount;}
   auto contextPath=OwnerPath(root);if(contextPath.rfind("assets/",0)!=0&&contextPath.rfind("packages/",0)!=0)contextPath=e.targetPath;
   b.contextPath=contextPath;
   b.generation=Acquire(e.native,contextPath);
   if(existing!=bindings.end()){if(existing->second.audioLoopKey){RuntimeAudio::StopEffectLoop(existing->second.audioLoopKey);existing->second.audioLoopKey=0;}b.instance=std::move(existing->second.instance);if(existing->second.generation){--existing->second.generation->externalPins;Native::nativeWork=true;}existing->second=std::move(b);}else bindings.emplace(key,std::move(b));
   UnityApi::MarkEngagedObject(root);
   SyncBindingDisplayParent(bindings.at(key));
    Log("[EFFECT-ATTACHMENT-BIND] package=%s effect=%s part=%s bone=%s owner=%p scope=%s renderers=%zu targetRenderer=%s path=%s",p.id.c_str(),e.id.c_str(),e.part.c_str(),e.bone.c_str(),root,FullResourceReload::liveUIModels.count(root)?"ui":"model-part",bindings.at(key).renderers.size(),e.rendererPath.c_str(),OwnerPath(root).c_str());
  }catch(const std::exception& error){Log("[EFFECT-ATTACHMENT-GAP] package=%s effect=%s reason=%s previousInstanceRetained=1",p.id.c_str(),e.id.c_str(),error.what());}
  }
 }}
 if(retry)retryOwners[root]=Ref::Make(root,true);else retryOwners.erase(root);
}
void ModelReady(void* root){ModelReadyDetails(root,false);}
void Reload(const std::string& package,const EffectAttachment& effect){
 Require(RuntimeControls::controlGraph&&RuntimeShapes::Main(),"attachment reload requires live Unity graph");const Package* owner=nullptr;for(const auto& p:*RuntimeControls::controlGraph)if(p.id==package)owner=&p;
 Require(owner&&owner->effects.count(effect.id),"attachment reload requires an exported Mod effect declaration");const auto& previous=owner->effects.at(effect.id);
 Require(previous.part==effect.part&&previous.bone==effect.bone&&previous.variable==effect.variable,"changing effect owner/bone/control requires Mod export and F10");
 overrides[{package,effect.id}]=effect;activeStamps=CaptureStamps();stampsInitialized=true;for(const auto& row:ReconcileOwners())ModelReady(row.second.Get());
 Log("[EFFECT-ATTACHMENT-RELOAD] package=%s effect=%s key=%s modelRebuilds=0",package.c_str(),effect.id.c_str(),effect.native->key.c_str());
}
void OwnerReleasing(void* root) noexcept {
 if(!root)return;pendingOwners.erase(root);retryOwners.erase(root);if(bindings.empty()||!RuntimeShapes::Main())return;
 try{
  auto containsSafe=[&](void* child) noexcept -> bool {
   if(!child)return false;
   if(child==root)return true;
   try{return FullResourceReload::RootContains(root,child);}catch(...){return false;}
  };
  for(auto it=bindings.begin();it!=bindings.end();){
   void* o=it->second.owner.Get();
   if(o==root||!RuntimeShapes::Alive(o)||containsSafe(o)){Release(it->second,/*detachAnchors=*/true);it=bindings.erase(it);}
   else ++it;
  }
 }catch(const std::exception& e){Log("[EFFECT-ATTACHMENT-GAP] ownerRelease=%s",e.what());}
}
void Frame(){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::EffectFrame);
 if(RuntimeControls::panel.modsHidden&&!reloadPending.load(std::memory_order_relaxed)&&
    revision==RuntimeControls::revision&&bindings.empty()&&pendingOwners.empty())return;
 bool diskReload=false,forceDiskReload=false;
 if(reloadPending.load()){std::lock_guard<std::mutex> lock(reloadMutex);if(reloadPending.exchange(false)){standalone=std::move(pendingStandalone);overrides.clear();diskEffects=std::move(pendingEffects);pendingEffects.clear();diskReload=true;forceDiskReload=pendingForceReload;pendingForceReload=false;needed=false;needsAllHelpers=false;for(const auto& p:*standalone)if(!RuntimeControls::disabledAppearanceMods.count(p.id)){const auto& ef=Effects(p);needed|=HasMountEffects(ef);needsAllHelpers|=HasNonSurfaceMountTargets(ef);}for(const auto& p:diskEffects)if(!RuntimeControls::disabledAppearanceMods.count(p.first)){needed|=HasMountEffects(p.second);needsAllHelpers|=HasNonSurfaceMountTargets(p.second);}if(forceDiskReload)for(auto& b:bindings){b.second.failed=false;if(b.second.mount)b.second.mount->failed.clear();if(b.second.generation&&b.second.generation->phase==Native::Phase::Rejected)b.second.generation->retryRequested=true;}PublishPrefabReplacements();}}
  bool controlsChanged=revision!=RuntimeControls::revision;
 if(controlsChanged){revision=RuntimeControls::revision;if(!diskReload)overrides.clear();needed=false;needsAllHelpers=false;if(RuntimeControls::controlGraph)for(const auto& p:*RuntimeControls::controlGraph)if(!IsStandalonePackage(p)&&!RuntimeControls::disabledAppearanceMods.count(p.id)){const auto& ef=Effects(p);needed|=HasMountEffects(ef);needsAllHelpers|=HasNonSurfaceMountTargets(ef);}if(standalone)for(const auto& p:*standalone)if(!RuntimeControls::disabledAppearanceMods.count(p.id)){const auto& ef=Effects(p);needed|=HasMountEffects(ef);needsAllHelpers|=HasNonSurfaceMountTargets(ef);}PublishPrefabReplacements();}
 bool sourceChanged=controlsChanged||diskReload;bool definitionsChanged=false;
 if(sourceChanged||!stampsInitialized){auto next=CaptureStamps();definitionsChanged=!stampsInitialized||next!=activeStamps;activeStamps=std::move(next);stampsInitialized=true;}
 bool reconcileAll=definitionsChanged||(diskReload&&forceDiskReload);
 if(!needed&&bindings.empty()){pendingOwners.clear();retryOwners.clear();return;}if(!Native::enabled||!RuntimeShapes::Main())return;
 if(reconcileAll){
  // Capture exact owners before removing obsolete bindings: replacing an
  // attachment ID must still allow the new declaration to bind that root.
  auto owners=ReconcileOwners();
  for(auto it=bindings.begin();it!=bindings.end();){bool exists=false;if(!RuntimeControls::disabledAppearanceMods.count(it->second.package)){for(const auto& p:*standalone)exists|=p.id==it->second.package&&DeclaresMount(p,it->second.id);if(RuntimeControls::controlGraph)for(const auto& p:*RuntimeControls::controlGraph)if(!IsStandalonePackage(p))exists|=p.id==it->second.package&&DeclaresMount(p,it->second.id);}if(!exists){Release(it->second);it=bindings.erase(it);}else ++it;}
  pendingOwners.clear();retryOwners.clear();for(auto& owner:owners)ModelReadyDetails(owner.second.Get(),forceDiskReload);reconcileClock=NativeBundle::Clock();
  if(forceDiskReload){for(auto& row:bindings){auto& b=row.second;Log("[EFFECT-ATTACHMENT-STATE] package=%s effect=%s owner=%p parent=%p renderers=%zu instance=%p failed=%d desiredDefault=%d",b.package.c_str(),b.id.c_str(),b.owner.Get(),b.parent.Get(),b.renderers.size(),b.instance?b.instance->object.Get():nullptr,int(b.failed),int(b.attachment.autoplay));
    if(b.instance){Native::Observation::Capture(*b.instance,"after-F10");b.instance->observationClock=NativeBundle::Clock();b.instance->observationStep=0;}}}
  Log("[EFFECT-RELOAD] committed standalone=%zu owners=%zu bindings=%zu diskReload=%d definitionsChanged=%d forced=%d modelRebuilds=0",standalone->size(),owners.size(),bindings.size(),int(diskReload),int(definitionsChanged),int(forceDiskReload));}
 else if(!pendingOwners.empty()&&!RuntimeControls::nativeSceneLoading&&!RuntimeStage::IsInLoadingOrTransition()){
  auto owners=std::move(pendingOwners);pendingOwners.clear();
  for(auto& owner:owners){void* live=owner.second.Get();if(live==owner.first&&RuntimeShapes::Alive(live))ModelReadyDetails(live,false);}
  reconcileClock=NativeBundle::Clock();
 }
 // A pooled model can rebuild its skeleton between owner callbacks. Retry
 // missing bindings against tracked game-owned models; never query the scene.
 if(!retryOwners.empty()&&!RuntimeControls::nativeSceneLoading&&!RuntimeStage::IsInLoadingOrTransition()&&NativeBundle::Ms(reconcileClock)>1000.){reconcileClock=NativeBundle::Clock();auto retry=std::move(retryOwners);retryOwners.clear();for(auto& owner:retry){void* live=owner.second.Get();if(live==owner.first&&RuntimeShapes::Alive(live))ModelReadyDetails(live,false);}}
 if(bindings.empty())return;performance.hit=true;auto clock=NativeBundle::Clock();std::set<Native::Generation*> stepped;++cleanupTick;
 const bool shown=active&&!RuntimeControls::panel.modsHidden&&!RuntimeControls::panel.stopping&&
                  !RuntimeControls::SuspendForVideoCg()&&!RuntimeStage::IsInLoadingOrTransition();
 const ULONGLONG frameNow=GetTickCount64();
 for(auto it=bindings.begin();it!=bindings.end();){auto& b=it->second;
  const EiemVariables* values=RuntimeControls::variables.count(b.package)?&RuntimeControls::EffectiveValues(b.package):nullptr;
  bool desired=shown&&(!values||!values->count(b.variable)?b.attachment.autoplay:values->at(b.variable)>=.5);
  bool visible=false;
  if(!desired&&!b.instance&&(std::get<2>(it->first)>>4)%64!=cleanupTick%64){++it;continue;}
  auto owner=b.owner.Get();bool ownerAlive=RuntimeShapes::Alive(owner);
  if(!ownerAlive||!RuntimeShapes::Alive(b.parent.Get())){if(ownerAlive)retryOwners[owner]=Ref::Make(owner,true);else FullResourceReload::ForgetControlledClone(reinterpret_cast<void*>(std::get<2>(it->first)));Release(b,true);it=bindings.erase(it);continue;}
  // The game's scene cleanup can retire an unmanaged effect independently of
  // its model. Back off if a game script repeatedly disables the clone to avoid
  // an infinite per-frame destroy/recreate storm.
  if(b.instance&&(!RuntimeShapes::Alive(b.instance->object.Get())||!Native::ActiveSelf(b.instance->object.Get()))){
   Stop(b,false);
   ++b.recoverCount;
   const ULONGLONG delayMs=(b.recoverCount>=4)?3000ULL:(ULONGLONG(b.recoverCount)*250ULL);
   b.recoverCooldownUntil=frameNow+delayMs;
   if(b.recoverCount>=10)b.failed=true;
   else b.changed=true;
   if(b.recoverCount<=4)Log("[EFFECT-ATTACHMENT-RECOVER] package=%s effect=%s owner=%p attempt=%u backoffMs=%llu reason=clone-retired-or-disabled",
       b.package.c_str(),b.id.c_str(),b.owner.Get(),b.recoverCount,(unsigned long long)delayMs);
  }
  void* layerSourceGo=nullptr;
  if(b.rendererGos.size()!=b.renderers.size())CacheRendererGos(b);
  for(size_t ri=0;ri<b.renderers.size();++ri){
   EiemLoadPerformance::Add(EiemLoadPerformance::Operation::EffectVisibility);
   auto rPtr=b.renderers[ri].Get();
   if(!RuntimeShapes::Alive(rPtr)||!RuntimeShapes::ActualEnabled(rPtr))continue;
   auto goPtr=b.rendererGos[ri].Get();
   if(!RuntimeShapes::Alive(goPtr)&&FullResourceReload::api.componentGo){
    try{goPtr=Call(FullResourceReload::api.componentGo,rPtr);}catch(...){}
    if(RuntimeShapes::Alive(goPtr))b.rendererGos[ri]=Ref::Make(goPtr,true);
   }
   if(RuntimeShapes::ActiveInHierarchy(goPtr)){visible=true;layerSourceGo=goPtr;break;}
  }
  desired&=visible;
  if(!desired){
   Stop(b,/*playStopAudio=*/shown);
   b.recoverCount=0;b.recoverCooldownUntil=0;
   // Release effect Generation pins after 15s hidden (or immediately on F11) so
   // hidden outfits' effect AssetBundles and gameLeases are evicted from VRAM.
   if(b.generation){
    const ULONGLONG now=GetTickCount64();
    if(!b.hiddenAt)b.hiddenAt=now;
    if(RuntimeControls::panel.modsHidden||RuntimeControls::panel.stopping||(now-b.hiddenAt>=15000)){
     --b.generation->externalPins;
     b.generation.reset();
     b.hiddenAt=0;
     b.changed=true;
     Native::nativeWork=true;
    }
   }
   ++it;continue;
  }
  b.hiddenAt=0;
  if(!b.generation){
   try{b.generation=Acquire(b.attachment.native,b.contextPath);b.changed=true;}
   catch(const std::exception& e){b.failed=true;Log("[EFFECT-ATTACHMENT-GAP] reacquire=%s",e.what());++it;continue;}
  }
  auto& g=*b.generation;if(!b.failed&&g.phase!=Native::Phase::Ready&&(g.phase!=Native::Phase::Rejected||g.retryRequested)&&stepped.insert(&g).second){try{
    if(g.phase==Native::Phase::Rejected){
     // F10 may retry identical content only after all prior native requests and
     // owned containers drain. Preserve the shared generation identity/pins;
     // no clone can have been created from a rejected preparation.
     if(!g.quarantined&&Native::Drain(g)){auto manifest=g.manifest;auto contextPath=std::move(g.contextPath);auto pins=g.externalPins;g=Native::Generation{};g.manifest=std::move(manifest);g.contextPath=std::move(contextPath);g.externalPins=pins;g.clock=NativeBundle::Clock();g.bundles.resize(g.manifest->bundles.size());Log("[EFFECT-ATTACHMENT-RETRY] key=%s previousRequestsDrained=1",g.manifest->key.c_str());}
     else if(g.quarantined)g.retryRequested=false;
    }
    while(g.phase!=Native::Phase::Rejected&&NativeBundle::Ms(clock)<1.&&Native::Step(g))if(g.phase==Native::Phase::Ready){Log("[EFFECT-ATTACHMENT-READY] key=%s prepareMs=%.3f",g.manifest->key.c_str(),NativeBundle::Ms(g.clock));break;}}
   catch(const std::exception& e){g.phase=Native::Phase::Rejected;g.retryRequested=false;g.failure=e.what();b.failed=true;Log("[EFFECT-ATTACHMENT-GAP] prepare=%s previousInstanceRetained=1",e.what());}}
  if(!b.failed&&g.phase==Native::Phase::Ready&&(b.changed||!b.instance||b.instance->generation!=b.generation)&&
     (!b.recoverCooldownUntil||frameNow>=b.recoverCooldownUntil))try{
   {
    EiemFrameTrace::Span trace(EiemFrameTrace::Kind::EffectPlay);
    const bool firstStart=!b.instance;
    if(b.mount||(b.anchor&&b.anchor->basis))SyncBindingDisplayParent(b);auto directParent=EffectiveBoneParent(b);auto parent=b.mount?b.mount->nodes.at(b.attachment.node).Get():b.anchor&&b.anchor->basis?b.anchor->basis->tip.Get():(directParent?directParent:b.parent.Get());auto next=Native::CreateInstance(b.generation,b.owner.Get(),parent,&b.attachment,layerSourceGo,FullResourceReload::liveUIModels.count(b.owner.Get())!=0);next->anchorOwner=b.anchor;Stop(b,false);++b.generation->externalPins;b.instance=std::move(next);b.instanceBornAt=frameNow;if(!b.mount&&!(b.anchor&&b.anchor->basis)&&RuntimeShapes::Alive(parent))b.activeParent=Ref::Make(parent,true);b.changed=false;b.recoverCooldownUntil=0;
    if((firstStart&&!b.attachment.audioSpawn.empty())||!b.attachment.audioLoop.empty()){
     std::array<float,3> pos{};
     const bool hasPos=TryGetEffectWorldPos(b,pos);
     if(firstStart&&!b.attachment.audioSpawn.empty())
      RuntimeAudio::TriggerAudio(b.package,b.attachment.audioSpawn,1.f,1.f,hasPos?&pos:nullptr);
     if(!b.attachment.audioLoop.empty()){
      b.audioLoopKey=nextEffectAudioKey++;
      RuntimeAudio::StartEffectLoop(b.audioLoopKey,b.package,b.attachment.audioLoop,hasPos?&pos:nullptr);
     }
    }
   }
   Log("[EFFECT-ATTACHMENT-PLAY] package=%s effect=%s owner=%p layer=%d particles=%zu readyToPlayMs=%.3f modelRebuilds=0",b.package.c_str(),b.id.c_str(),b.owner.Get(),b.instance->layer,b.instance->particles.size(),NativeBundle::Ms(clock));
  }
   catch(const std::exception& e){b.failed=true;Log("[EFFECT-ATTACHMENT-GAP] play=%s previousInstanceRetained=1",e.what());}
  if(b.instance&&!b.failed)try{
   if(b.recoverCount>0&&b.instanceBornAt!=0&&frameNow>=b.instanceBornAt+5000ULL)b.recoverCount=0;
   SyncBindingDisplayParent(b);Native::FollowLayer(*b.instance,layerSourceGo);Native::Observation::Tick(*b.instance);
   if(b.audioLoopKey){
    std::array<float,3> pos{};
    if(TryGetEffectWorldPos(b,pos))RuntimeAudio::UpdateEffectLoopPos(b.audioLoopKey,pos);
   }
  }catch(const std::exception& e){b.failed=true;Log("[EFFECT-ATTACHMENT-GAP] layer=%s previousInstanceRetained=1",e.what());}
  ++it;
 }
}
}
} // namespace Entry
