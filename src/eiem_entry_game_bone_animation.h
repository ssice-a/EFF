#pragma once
#include "eiem_entry_animation_display.h"
namespace Entry {

namespace RuntimeGlobalCloth {
void UpdateNative(void* self,void* info,void (*update)(void*,void*));
void RunMagicaWithPreviewGuard(void* magicaMgr,void* info,void (*update)(void*,void*)) noexcept;
bool PreservesProjectedTwist(void* bone,void* animator,void* component);
bool IsDrivenBone(void* tr) noexcept;
}
#ifndef EIEM_GLOBAL_BONE_POSE_TYPES_DEFINED
namespace RuntimeGlobalBonePoses {
void Apply(int frame, bool postPose, bool isMagica) noexcept;
void ApplyToDisplay(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                    std::set<void*>& keyedSources, bool stageActive = true) noexcept;
bool IsDisplayDrivenChainRoot(void* rootGo, void* srcBone) noexcept;
void ClampDisplayPostCloth(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                           bool stageActive = true,
                           std::map<void*, EiemAuthorBoneAnimation::TransformSample>* displaySolved = nullptr) noexcept;
void RestoreAll() noexcept;
void ClearDisplayForRoot(void* rootGo) noexcept;
}
#endif

#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
namespace GameAnimationOrderProbe {
struct Watch;
Watch* SolverBeginning(void*) noexcept;
void SolverFinished(void*,Watch*) noexcept;
void GraphFinished(void*) noexcept;
void ClothBeginning() noexcept;
void ClothFinished() noexcept;
}
#endif

namespace RuntimeStage {
bool HasAnyActiveStage() noexcept;
bool HasLiveAnimators() noexcept;
bool OwnsLiveAnimator(void* animator) noexcept;
bool IsAnimatorSpawned(void* animator) noexcept;
bool IsSpawningStandIn() noexcept;
bool IsInLoadingOrTransition() noexcept;
bool HasActiveClothSlots() noexcept;
void PrepareClothFrame(GameAnimationCloth::Projection& next,std::optional<bool>& project,int frame,std::set<void*>& alreadyProjected) noexcept;
void PublishClothFrame(const GameAnimationCloth::Projection& next,int frame) noexcept;
void InvalidateClothForAnimator(void* animator) noexcept;
}

namespace RuntimeGameBones {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using EiemAuthorBoneAnimation::TransformSample;
using EiemShapeAnimation::BoneTarget;
using Clip=EiemDirectory::ShapeAnimation;

#ifndef EIEM_RUNTIME_GAME_BONES_API_DEFINED
struct Api {
  Ref animatorType,ikType,skinType;
  void *parentComponent=nullptr,*componentTransform=nullptr,*active=nullptr;
  void *initialized=nullptr,*layers=nullptr,*state=nullptr,*next=nullptr,*transition=nullptr,*inTransition=nullptr;
  void *hash=nullptr,*phase=nullptr,*loop=nullptr,*transitionPhase=nullptr;
  void *position=nullptr,*rotation=nullptr,*scale=nullptr,*worldPosition=nullptr,*lossyScale=nullptr;
  void *animatorEnabled=nullptr,*setAnimatorEnabled=nullptr;
  void *keepAnimatorState=nullptr,*setKeepAnimatorState=nullptr;
  void *updateWhenOffscreen=nullptr,*setUpdateWhenOffscreen=nullptr;
  void *localComponents=nullptr;
  bool includeInactive=false;
};
#endif
Api api;
void* AnimatorType() noexcept { return api.animatorType.Get(); }
using Dispatch=void(*)(void*,void*);
Dispatch originalIk=nullptr,originalGraph=nullptr,originalCloth=nullptr,originalMagicaCloth=nullptr;
using FaceDispatch=void(*)(void*,float,void*);
FaceDispatch originalFace=nullptr;

struct Bone {
  Ref transform;
  bool source=false;
  size_t consumers=0;
  TransformSample before{},applied{};
  bool written=false;
  std::optional<TransformSample> bindPose;
};
struct Shape {
  std::string variable;
  float before=0,applied=0;
  bool written=false;
  size_t consumers=0,sourceConsumers=0;
};
struct ShapeTarget {Ref renderer,mesh;std::map<int,Shape> channels;};
struct Companion {Ref renderer;bool ownsBounds=false;std::optional<bool> visible;};
struct Phase {double current=0,next=0,blend=0;};
struct Rig {
  Ref animator,owner;
  std::shared_ptr<EiemAnimationSamples::Owner> samplesOwner;
  std::string package;
  std::map<BoneTarget,Bone> bones;
  std::map<void*,ShapeTarget> shapes;
  std::map<void*,Companion> companions;
  uint64_t visibilityRevision=~uint64_t(0);
  std::map<std::string,size_t> faceSkeletons;
  GameFaceAnimation::Pose facePose;
  std::unique_ptr<DisplayPose::Binding> display;
  std::vector<AnimPipeline::SavedSkinBounds> savedOffscreen;
  Ref displayAvatar;
  bool displayUsesFaceCore=false;
  GameFaceAnimation::DynamicDirectFacePose displayFace;
  std::set<void*> displayKeyed;
  std::set<void*> lastClothKeyedSources;
  std::map<void*,std::vector<size_t>> displayClothBones;
  std::map<void*,TransformSample> lastSourcePoses;
  std::map<void*,TransformSample> displaySolved;
  std::map<void*,std::vector<size_t>> displayClothOutputs;
  const Clip* faceClip=nullptr;
  std::optional<Phase> facePhase;
  uint64_t faceRevision=0;
  bool faceDirty=true;
  std::vector<GameAnimationCloth::Chain> cloth;
  std::vector<std::pair<const Clip::BoneTrack*,Bone*>> plan;
  std::set<void*> skinTransforms;
  std::map<void*,Ref> dynamicSkins;
  std::optional<Phase> phase;
  uint64_t controlRevision=0;
  const EiemDirectory::Package* controls=nullptr;
  const Clip* clip=nullptr;
  int lastFrame=-1,lastDisplayFrame=-1;
  bool planDirty=true,clothBound=false,failed=false,shapeActive=false,nativePose=false,authorOnly=false,displayMode=false;
  bool previewEffectsSuppressed=false;
  Ref previewEffectsModel;
  std::map<void*,Ref> hiddenPreviewProps;
  std::map<void*,Ref> previewDecoAnimators;
  std::map<void*,std::pair<Ref,float>> pausedPreviewAnimators;
  std::string previewModelPath;
  Ref previewModelRoot;
  uint64_t previewPathRevision=~uint64_t(0);
  size_t clothReports=0,magicaReports=0;
  uint64_t previewOwnerRevision=~uint64_t(0),idleOwnerRevision=~uint64_t(0);
};
struct AnimatorRigs {
  Ref animator,displayFaceCore;
  std::string character;
  std::map<std::string,Rig> packages;
  std::map<void*,Ref> solvers;
  bool ownsAnimatorDisable=false,ownsKeepAnimatorState=false;
  Rig* active=nullptr;
  Rig* face=nullptr;
  EiemRigProfile::Metrics rigMetrics;
  uint64_t rigMetricsRevision=~uint64_t(0);
};
struct Renderer {
  void* animator=nullptr;
  Rig* rig=nullptr;
  std::vector<BoneTarget> bones;
  std::vector<std::string> faceSkeletons;
  struct ShapeBinding {void* renderer;int index;bool source;};
  std::vector<ShapeBinding> shapes;
};
struct ModFaceOwner {
  Ref animator;
  Ref owner;
  Ref previewModelRoot;
  uint64_t previewPathRevision=~uint64_t(0);
  std::map<std::string,size_t> packages;
};
struct ModFaceRendererBinding {
  void* animator=nullptr;
  std::string package;
};
std::map<void*,AnimatorRigs> rigs;
std::map<void*,ModFaceOwner> modFaceOwners;
std::map<void*,ModFaceRendererBinding> modFaceRenderers;
uint64_t rigProfileSelectionRevision=0;
std::map<void*,Renderer> renderers;
struct AnchorBinding {Ref renderer,mesh;std::map<std::string,Ref> anchors;};
std::map<void*,AnchorBinding> anchorBindings;
std::map<void*,void*> solverOwners;
std::map<void*,std::set<Rig*>> shapeOwners;
std::map<void*,Rig*> skinOwners;
size_t skinPlans=0;
size_t faceRigs=0;
bool useDisplayPlayback=false;

bool UsesDisplay(const Clip* clip) {
  return useDisplayPlayback&&clip&&clip->DrivesGameRig();
}

bool HasAnyRigs() noexcept { return !rigs.empty(); }

bool HasAnyCustomAnimated() noexcept {
  if(rigs.empty())return false;
  const int curFrame=RuntimeShapes::lastFrame;
  for(const auto& [anim,group]:rigs){
    auto* rig=group.active;
    if(!rig||rig->failed||!rig->clip)continue;
    if(rig->lastFrame>=0&&(curFrame<0||(curFrame-rig->lastFrame)<=2))return true;
  }
  return false;
}

bool IsRootCustomAnimated(void* rootGo) noexcept {
  if(!rootGo||rigs.empty())return false;
  const int curFrame=RuntimeShapes::lastFrame;
  for(const auto& [anim,group]:rigs){
    auto* rig=group.active;
    if(!rig||rig->failed||!rig->clip||rig->owner.Get()!=rootGo)continue;
    if(rig->lastFrame>=0&&(curFrame<0||(curFrame-rig->lastFrame)<=2))return true;
  }
  return false;
}

bool IsRootDisplayActive(void* rootGo) noexcept {
  if(!rootGo||rigs.empty())return false;
  for(const auto& [anim,group]:rigs){
    auto* rig=group.active;
    if(rig&&!rig->failed&&rig->display&&rig->display->Current()&&rig->owner.Get()==rootGo)return true;
  }
  return false;
}

namespace PreviewAnimationEffects {
void Update(Rig& rig) noexcept;
void Restore(Rig& rig) noexcept;
void ClearEffectsForRoot(void* rootGo) noexcept;
}
namespace NativeSpecialIdle { void Update(Rig& rig) noexcept; }

void ClearDisplay(Rig& rig) noexcept {
  PreviewAnimationEffects::Restore(rig);
  for(const auto& saved:rig.savedOffscreen){
    if(void* r=saved.renderer.Get()){
      auto it=skinOwners.find(r);
      if(it!=skinOwners.end()&&it->second==&rig)skinOwners.erase(it);
    }
  }
  AnimPipeline::ActorBinder::ReleaseDisplay(rig.display, rig.savedOffscreen, rig.cloth,
      Alive(rig.previewModelRoot.Get())?rig.previewModelRoot.Get():rig.owner.Get(), /*restoreCloth=*/true);
  rig.displayAvatar={};
  rig.displayFace={};
  rig.displayKeyed.clear();
  rig.lastClothKeyedSources.clear();
  rig.displayClothBones.clear();
  rig.displayClothOutputs.clear();
  rig.lastSourcePoses.clear();
  rig.displaySolved.clear();
  rig.lastDisplayFrame=-1;
  rig.idleOwnerRevision=~uint64_t(0);
}

void WriteAnimatorFlag(void* setter,void* animator,unsigned char value) {
  void* args[]={&value};
  Call(setter,animator,args);
}

void RestoreNativeAnimator(AnimatorRigs& group) noexcept {
  if(!group.ownsAnimatorDisable&&!group.ownsKeepAnimatorState)return;
  try {
    auto animator=group.animator.Get();
    if(Alive(animator)){
      if(group.ownsAnimatorDisable&&!Scalar<unsigned char>(api.animatorEnabled,animator))
        WriteAnimatorFlag(api.setAnimatorEnabled,animator,1);
      group.ownsAnimatorDisable=false;
      if(group.ownsKeepAnimatorState)
        WriteAnimatorFlag(api.setKeepAnimatorState,animator,0);
    }
    group.ownsAnimatorDisable=false;
    group.ownsKeepAnimatorState=false;
  }catch(const std::exception& error){Log("[GAME-ANIMATION-GAP] resume Animator=%s",error.what());}
}

void SuspendNativeAnimator(AnimatorRigs& group,void* animator) {
  Require(api.animatorEnabled&&api.setAnimatorEnabled,"native Animator enabled property unavailable");
  if(!Scalar<unsigned char>(api.animatorEnabled,animator))return;
  if(api.keepAnimatorState&&api.setKeepAnimatorState&&!Scalar<unsigned char>(api.keepAnimatorState,animator)){
    group.ownsKeepAnimatorState=true;
    WriteAnimatorFlag(api.setKeepAnimatorState,animator,1);
  }
  group.ownsAnimatorDisable=true;
  WriteAnimatorFlag(api.setAnimatorEnabled,animator,0);
}

void SetDynamicBounds(void* renderer,unsigned char enabled) {
  void* args[]={&enabled};
  Call(api.setUpdateWhenOffscreen,renderer,args);
}

void RestoreBounds(void* renderer,const Ref& reference) noexcept {
  try {
    if(reference.Get()==renderer&&Alive(renderer))SetDynamicBounds(renderer,0);
  }catch(const std::exception& error){Log("[GAME-ANIMATION-GAP] restore dynamic bounds=%s",error.what());}
}

void RestoreCompanionBounds(void* renderer,Companion& companion) noexcept {
  if(!companion.ownsBounds)return;
  companion.ownsBounds=false;
  RestoreBounds(renderer,companion.renderer);
}

void ReleaseSkinBounds(Rig& rig) noexcept {
  if(rig.skinTransforms.empty())return;
  for(const auto& [renderer,reference]:rig.dynamicSkins) {
    RestoreBounds(renderer,reference);
    skinOwners.erase(renderer);
  }
  rig.dynamicSkins.clear();
  if(!rig.display){
    for(const auto& saved:rig.savedOffscreen){
      if(void* r=saved.renderer.Get()){
        auto it=skinOwners.find(r);
        if(it!=skinOwners.end()&&it->second==&rig)skinOwners.erase(it);
      }
    }
    AnimPipeline::ActorBinder::RestoreOffscreenRenderers(rig.savedOffscreen);
  }
  rig.skinTransforms.clear();
  --skinPlans;
}

void UpdateCompanions(Rig& rig,bool playing) {
  for(auto& [renderer,companion]:rig.companions){
    if(companion.renderer.Get()!=renderer||!Alive(renderer))continue;
    const auto bound=RuntimeShapes::bound.find(renderer);
    if(bound==RuntimeShapes::bound.end())continue;
    const auto binding=renderers.find(renderer);
    bool posed=false;
    if(playing&&binding!=renderers.end()){
      posed=std::any_of(binding->second.bones.begin(),binding->second.bones.end(),[&](const auto& key){
        auto bone=rig.bones.find(key);
        return bone!=rig.bones.end()&&!bone->second.source&&bone->second.written;
      });
      if(auto shapes=rig.shapes.find(renderer);!posed&&shapes!=rig.shapes.end())
        posed=std::any_of(shapes->second.channels.begin(),shapes->second.channels.end(),
                          [](const auto& row){return row.second.written;});
    }
    const bool visible=posed&&bound->second.authorVisible;
    if(bound->second.animationVisible!=posed){
      bound->second.animationVisible=posed;
      RuntimeShapes::WriteVisibility(renderer,bound->second);
    }
    if(companion.visible==visible)continue;
    companion.visible=visible;
    if(!visible)RestoreCompanionBounds(renderer,companion);
    else if(api.setUpdateWhenOffscreen&&!Scalar<unsigned char>(api.updateWhenOffscreen,renderer)){
      // Independent animation can carry the authored skin out of its PFB's
      // rest bounds before the game considers it visible.
      SetDynamicBounds(renderer,1);
      companion.ownsBounds=true;
    }
    int active=-1,forceOff=-1;
    if(RuntimeShapes::api.activeInHierarchy&&RuntimeShapes::api.rendererGameObject){
      auto go=Call(RuntimeShapes::api.rendererGameObject,renderer);
      if(go)active=Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy,go);
    }
    if(RuntimeShapes::api.forceRenderingOff)forceOff=Scalar<unsigned char>(RuntimeShapes::api.forceRenderingOff,renderer);
    Log("[GAME-ANIMATION-RENDERER] package=%s renderer=%p playing=%d authorVisible=%d enabled=%d active=%d forceOff=%d dynamicBounds=%d",
        rig.package.c_str(),renderer,int(playing),int(bound->second.authorVisible),
        int(RuntimeShapes::ActualEnabled(renderer)),active,forceOff,int(companion.ownsBounds));
  }
  rig.visibilityRevision=RuntimeControls::StateRevision(rig.package);
}

void* ParentComponent(void* transform,void* type) {
  unsigned char includeInactive=1;
  void* args[]={type,api.includeInactive?&includeInactive:nullptr};
  return Call(api.parentComponent,transform,args);
}

void* SkinAnimator(void* renderer) {
  auto root=Call(RuntimeShapes::api.rootBone,renderer);
  if(!Alive(root))root=Call(api.componentTransform,renderer);
  return Alive(root)?ParentComponent(root,api.animatorType.Get()):nullptr;
}

void AcquireSkinBounds(Rig& rig,void* renderer,void* animatorRoot,std::map<void*,bool>& influence) {
  // Animation companions already acquire and release this setting with their
  // visibility. A separate skin Mod and the original skin share this path.
  const auto binding=RuntimeShapes::bound.find(renderer);
  if(binding!=RuntimeShapes::bound.end()&&binding->second.animationCompanion)return;
  if(skinOwners.count(renderer))return;
  if(!UnityApi::CanSetSmrLocalBounds()&&(!UnityApi::IsPrimaryLodSmr(renderer)||Scalar<unsigned char>(api.updateWhenOffscreen,renderer)))return;
  auto array=Ref::Make(Call(RuntimeShapes::api.bones,renderer),false);
  if(!array.Get())return;
  std::vector<void*> path;
  for(auto bone:FullResourceReload::ReferenceArray(array.Get())) {
    if(!bone)continue;
    path.clear();
    auto ancestor=bone;
    bool affected=false;
    while(ancestor&&ancestor!=animatorRoot) {
      auto known=influence.find(ancestor);
      if(known!=influence.end()){affected=known->second;break;}
      if(rig.skinTransforms.count(ancestor)){affected=true;break;}
      path.push_back(ancestor);
      ancestor=Call(FullResourceReload::api.parent,ancestor);
    }
    for(auto node:path)influence.emplace(node,affected);
    if(!affected)continue;
    if(UnityApi::CanSetSmrLocalBounds()){
      // Pad localBounds directly instead of forcing updateWhenOffscreen=true across all LODs!
      std::array<float, 6> origBounds{};
      const bool got = UnityApi::GetSmrLocalBounds(renderer, origBounds);
      if(UnityApi::ExpandSmrLocalBounds(renderer, 2.0f, 3.0f)){
        if(got){
          AnimPipeline::SavedSkinBounds saved;
          saved.renderer = Ref::Make(renderer, true);
          saved.hasOrigBounds = true;
          saved.origBounds = origBounds;
          rig.savedOffscreen.push_back(std::move(saved));
          skinOwners.emplace(renderer, &rig);
        }
        return;
      }
    }
    if(!UnityApi::IsPrimaryLodSmr(renderer)||Scalar<unsigned char>(api.updateWhenOffscreen,renderer))return;
    // Keep the managed wrapper until the flag is restored. The game's native
    // Destroy/Release still owns the Renderer lifetime.
    auto reference=Ref::Make(renderer,false);
    auto skin=rig.dynamicSkins.emplace(renderer,std::move(reference)).first;
    try{
      skinOwners.emplace(renderer,&rig);
      SetDynamicBounds(renderer,1);
    }catch(...){
      RestoreBounds(renderer,skin->second);
      skinOwners.erase(renderer);
      rig.dynamicSkins.erase(skin);
      throw;
    }
    return;
  }
}

void RegisterSkin(void* renderer) noexcept {
  if(!renderer||(!skinPlans&&(!useDisplayPlayback||DisplayPose::installed.empty())))return;
  try {
    if(RuntimeShapes::RendererKind(renderer)!=137)return;
    auto bound=RuntimeShapes::bound.find(renderer);
    if(bound!=RuntimeShapes::bound.end()&&bound->second.animationCompanion)return;
    if(auto existing=skinOwners.find(renderer);existing!=skinOwners.end()){
      auto& owned=existing->second->dynamicSkins;
      auto skin=owned.find(renderer);
      if(skin!=owned.end()&&skin->second.Get()==renderer)return;
      const auto& saved=existing->second->savedOffscreen;
      if(std::any_of(saved.begin(),saved.end(),[&](const auto& s){return s.renderer.Get()==renderer;}))return;
      owned.erase(renderer);
      skinOwners.erase(existing);
    }
    auto animator=SkinAnimator(renderer);
    auto group=rigs.find(animator);
    if(group==rigs.end()||group->second.animator.Get()!=animator)return;
    auto* rig=group->second.active;
    if(!rig)return;
    if(rig->display&&!rig->display->palettes.count(renderer)){
      ClearDisplay(*rig);
      rig->planDirty=true;
    }
    if(rig->skinTransforms.empty())return;
    std::map<void*,bool> influence;
    AcquireSkinBounds(*rig,renderer,Call(api.componentTransform,animator),influence);
  }catch(const std::exception& error){Log("[GAME-ANIMATION-GAP] register dynamic bounds=%s",error.what());}
}

void BindSkinBounds(Rig& rig,void* animator) {
  if(!rig.skinTransforms.empty()||rig.plan.empty()||(!UnityApi::CanSetSmrLocalBounds()&&!api.setUpdateWhenOffscreen)||!api.skinType.Get()||
     !FullResourceReload::api.parent||!Alive(rig.owner.Get()))return;
  std::set<void*> transforms;
  for(const auto& [track,bone]:rig.plan)if(bone->written)
    if(auto transform=bone->transform.Get())transforms.insert(transform);
  if(transforms.empty())return;
  rig.skinTransforms=std::move(transforms);
  ++skinPlans;
  // Use the same local component enumeration as the game's model-ready path.
  // Cache ancestry only for this pass; subsequent frames use Unity's bounds.
  try{
    const auto animatorRoot=Call(api.componentTransform,animator);
    unsigned char inactive=1;
    void* args[]={api.skinType.Get(),&inactive};
    auto array=Ref::Make(Call(FullResourceReload::api.components,rig.owner.Get(),args),false);
    std::map<void*,bool> influence;
    for(auto renderer:FullResourceReload::ReferenceArray(array.Get()))try{
      if(Alive(renderer)&&SkinAnimator(renderer)==animator)
        AcquireSkinBounds(rig,renderer,animatorRoot,influence);
    }catch(const std::exception& error){Log("[GAME-ANIMATION-GAP] skin dynamic bounds=%s",error.what());}
    Log("[GAME-ANIMATION-BOUNDS] package=%s animator=%p transforms=%zu updatedSkins=%zu",
        rig.package.c_str(),animator,rig.skinTransforms.size(),rig.dynamicSkins.size());
  }catch(const std::exception& error){Log("[GAME-ANIMATION-GAP] collect dynamic bounds=%s",error.what());}
}

TransformSample ReadPose(void* transform) {
  return RuntimeBones::ReadLocalPose(transform,api.position,api.rotation,api.scale);
}

void RestoreBone(Bone& bone) {
  if(!bone.written)return;
  bone.written=false;
  auto transform=bone.transform.Get();
  if(!Alive(transform))return;
  const auto current=ReadPose(transform);
  auto restored=current;
  // The Animator or a solver may already have supplied a newer pose.
  // Release only channels that still hold the value written by this adapter.
  if(std::equal(current.begin(),current.begin()+3,bone.applied.begin()))
    std::copy_n(bone.before.begin(),3,restored.begin());
  if(RuntimeBones::SameRotation({current[3],current[4],current[5],current[6]},
                               {bone.applied[3],bone.applied[4],bone.applied[5],bone.applied[6]}))
    std::copy_n(bone.before.begin()+3,4,restored.begin()+3);
  if(std::equal(current.begin()+7,current.end(),bone.applied.begin()+7))
    std::copy_n(bone.before.begin()+7,3,restored.begin()+7);
  if(restored!=current)RuntimeBones::Write(transform,restored);
}

void RestoreCloth(GameAnimationCloth::Chain& chain) noexcept {
  try {GameAnimationCloth::Restore(chain);}
  catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] restore=%s",error.what());}
}

void RestoreBoneSafely(Bone& bone) noexcept {
  try {RestoreBone(bone);}
  catch(const std::exception& error){Log("[GAME-ANIMATION-GAP] restore=%s",error.what());}
}

void RestoreShape(const ShapeTarget& target,int index,Shape& shape) noexcept {
  if(!shape.written)return;
  shape.written=false;
  try {
    auto renderer=target.renderer.Get();
    if(!Alive(renderer)||RuntimeShapes::SourceMesh(renderer)!=target.mesh.Get())return;
    if(RuntimeShapes::ReadBlendShapeWeight(renderer,index)==shape.applied)
      RuntimeShapes::WriteBlendShapeWeight(renderer,index,shape.before);
  } catch(const std::exception& error) {Log("[GAME-ANIMATION-SHAPE-GAP] restore=%s",error.what());}
}

void RestoreShapes(ShapeTarget& target) noexcept {
  for(auto& [index,shape]:target.channels)RestoreShape(target,index,shape);
}

bool OwnsShape(void* renderer,int index,bool sourceOnly) {
  const bool protectSource=sourceOnly||RuntimeControls::SuspendForVideoCg();
  auto owners=shapeOwners.find(renderer);
  if(owners!=shapeOwners.end())for(auto rig:owners->second){
    auto& target=rig->shapes.at(renderer);
    auto channel=target.channels.find(index);
    if(target.renderer.Get()==renderer&&channel!=target.channels.end()&&
       ((!sourceOnly&&channel->second.written)||(protectSource&&channel->second.sourceConsumers)))return true;
  }
  return false;
}

// The animation clock advances before ApplyOutputs, but the rig plan is
// rebuilt in Tail. A stopped/replaced clip must not block the new control
// value for a frame or restore the old "before" after a same-value edit.
bool RetainsShapeControl(void* renderer,void* mesh,int index,const std::string& package,const std::string& variable) {
  auto owners=shapeOwners.find(renderer);
  if(owners==shapeOwners.end())return false;
  const bool protectedSource=RuntimeControls::SuspendForVideoCg();
  Shape* previous=nullptr;
  for(auto rig:owners->second){
    auto& target=rig->shapes.at(renderer);
    if(target.renderer.Get()!=renderer)continue;
    auto channel=target.channels.find(index);
    if(channel==target.channels.end())continue;
    auto& shape=channel->second;
    if(protectedSource&&shape.sourceConsumers)return true;
    if(!shape.written)continue;
    // Never take over a native, ambiguous or rebound channel.
    if(previous||shape.sourceConsumers||target.mesh.Get()!=mesh||
       rig->package!=package||shape.variable!=variable)return true;
    previous=&shape;
  }
  if(!previous)return false;
  const auto player=RuntimeControls::animations.find(package);
  if(player==RuntimeControls::animations.end())return true;
  const auto& id=player->second.gameClip;
  if(!id.empty()){
    const auto owner=RuntimeControls::controlOwners.find(package);
    if(owner==RuntimeControls::controlOwners.end()||!owner->second)return true;
    const auto& clips=owner->second->shapeAnimations;
    const auto next=clips.find(id);
    if(next!=clips.end()&&next->second.tracks.count(variable)&&next->second.SamplesActive())return true;
  }
  previous->written=false;
  return false;
}

bool HasModFaceRenderer(void* renderer) noexcept {
  return renderer && modFaceRenderers.count(renderer) != 0;
}

void RegisterModFaceOwner(void* renderer,const std::string& package) noexcept {
  if(!renderer||package.empty()||!api.animatorType.Get()||!Alive(renderer)||modFaceRenderers.count(renderer))return;
  try {
    void* animator=nullptr;
    if(RuntimeShapes::RendererKind(renderer)==137){
      animator=SkinAnimator(renderer);
    }else if(api.componentTransform){
      auto tr=Call(api.componentTransform,renderer);
      if(Alive(tr))animator=ParentComponent(tr,api.animatorType.Get());
    }
    if(!Alive(animator))return;
    if(RuntimeStage::IsSpawningStandIn()||RuntimeStage::IsAnimatorSpawned(animator))return;
    auto owner=FullResourceReload::api.componentGo?Call(FullResourceReload::api.componentGo,animator):nullptr;
    if(!Alive(owner))return;
    UnityApi::MarkEngagedObject(owner);
    auto& entry=modFaceOwners[animator];
    if(entry.animator.Get()!=animator)entry.animator=Ref::Make(animator,true);
    if(entry.owner.Get()!=owner){
      entry.owner=Ref::Make(owner,true);
      entry.previewPathRevision=~uint64_t(0);
    }
    ++entry.packages[package];
    modFaceRenderers.emplace(renderer,ModFaceRendererBinding{animator,package});
    ++rigProfileSelectionRevision;
  }catch(...){}
}

void ForgetModFaceRenderer(void* renderer) noexcept {
  auto mfIt=modFaceRenderers.find(renderer);
  if(mfIt==modFaceRenderers.end())return;
  auto ownerIt=modFaceOwners.find(mfIt->second.animator);
  if(ownerIt!=modFaceOwners.end()){
    auto pIt=ownerIt->second.packages.find(mfIt->second.package);
    if(pIt!=ownerIt->second.packages.end()){
      if(pIt->second<=1)ownerIt->second.packages.erase(pIt);
      else --pIt->second;
    }
    if(ownerIt->second.packages.empty())modFaceOwners.erase(ownerIt);
  }
  modFaceRenderers.erase(mfIt);
  ++rigProfileSelectionRevision;
}

void Forget(void* renderer) noexcept {
  ForgetModFaceRenderer(renderer);
  if(auto anchors=anchorBindings.extract(renderer);!anchors.empty())
    for(const auto& [marker,anchor]:anchors.mapped().anchors)Forget(anchor.Get());
  if(auto owner=skinOwners.find(renderer);owner!=skinOwners.end()){
    auto& skins=owner->second->dynamicSkins;
    if(auto skin=skins.find(renderer);skin!=skins.end()){
      RestoreBounds(renderer,skin->second);
      skins.erase(skin);
    }
    auto& saved=owner->second->savedOffscreen;
    for(const auto& s:saved){
      if(s.renderer.Get()!=renderer)continue;
      if(Alive(renderer)){
        try{
          if(s.hasOrigBounds)UnityApi::SetSmrLocalBounds(renderer,s.origBounds);
          if(s.touchedOffscreen&&api.setUpdateWhenOffscreen){
            unsigned char val=s.origOffscreen?1:0;
            void* args[]={&val};
            Call(api.setUpdateWhenOffscreen,renderer,args);
          }
        }catch(...){}
      }
    }
    saved.erase(std::remove_if(saved.begin(),saved.end(),[&](const auto& s){return s.renderer.Get()==renderer;}),saved.end());
    skinOwners.erase(owner);
  }
  auto binding=renderers.find(renderer);
  // A separate skin Mod can retire one Renderer while the playing animation
  // package remains bound to the rest of the actor.
  if(auto display=DisplayPose::installed.find(renderer);display!=DisplayPose::installed.end()){
    for(auto& [owner,group]:rigs){
      auto active=group.active;
      if(active&&active->display&&active->display->palettes.count(renderer)){
        ClearDisplay(*active);
        active->planDirty=true;
        break;
      }
    }
  }
  if(binding==renderers.end())return;
  auto animator=rigs.find(binding->second.animator);
  if(animator!=rigs.end()) {
    auto& group=animator->second;
    auto& instance=*binding->second.rig;
    ClearDisplay(instance);
    instance.plan.clear();
    instance.planDirty=true;
    if(auto companion=instance.companions.find(renderer);companion!=instance.companions.end()){
      RestoreCompanionBounds(renderer,companion->second);
      try{
        auto target=RuntimeShapes::bound.find(renderer);
        if(target!=RuntimeShapes::bound.end()&&target->second.renderer.Get()==renderer&&Alive(renderer)){
          target->second.animationVisible=false;
          RuntimeShapes::WriteVisibility(renderer,target->second);
        }
      }catch(const std::exception& error){Log("[GAME-ANIMATION-GAP] hide companion=%s",error.what());}
      instance.companions.erase(companion);
    }
    for(const auto& [output,index,source]:binding->second.shapes){
      auto target=instance.shapes.find(output);
      if(target==instance.shapes.end())continue;
      auto channel=target->second.channels.find(index);
      if(channel==target->second.channels.end())continue;
      if(source)--channel->second.sourceConsumers;
      if(--channel->second.consumers)continue;
      RestoreShape(target->second,index,channel->second);
      target->second.channels.erase(channel);
      if(target->second.channels.empty()){
        instance.shapes.erase(target);
        auto owners=shapeOwners.find(output);
        if(owners!=shapeOwners.end()){
          owners->second.erase(&instance);
          if(owners->second.empty())shapeOwners.erase(owners);
        }
      }
    }
    for(const auto& id:binding->second.faceSkeletons){
      auto face=instance.faceSkeletons.find(id);
      if(face!=instance.faceSkeletons.end()&&!--face->second){
        instance.faceSkeletons.erase(face);
        instance.faceDirty=true;
        if(instance.faceSkeletons.empty()){
          instance.facePose.Restore();
          --faceRigs;
        }
      }
    }
    for(const auto& target:binding->second.bones) {
      auto bone=instance.bones.find(target);
      if(bone==instance.bones.end()||--bone->second.consumers)continue;
      RestoreBoneSafely(bone->second);
      instance.bones.erase(bone);
    }
    if(instance.bones.empty()&&instance.faceSkeletons.empty()&&instance.shapes.empty()&&instance.companions.empty()) {
      ReleaseSkinBounds(instance);
      for(auto& chain:instance.cloth)RestoreCloth(chain);
      if(group.active==&instance)group.active=nullptr;
      if(group.face==&instance)group.face=nullptr;
      group.packages.erase(instance.package);
      ++rigProfileSelectionRevision;
      if(group.packages.empty()) {
        RestoreNativeAnimator(group);
        for(const auto& solver:group.solvers)solverOwners.erase(solver.first);
        rigs.erase(animator);
      } else if(!group.active) {
        RestoreNativeAnimator(group);
      }
    }
  }
  renderers.erase(binding);
}

std::string_view Segment(const std::string& path) {
  return std::string_view(path).substr(path.find_last_of('/')+1);
}

void ResolveGameSkeleton(void* nativeRoot,void* animatorRoot,const EiemAuthorBoneAnimation::Skeleton& skeleton,
                         const std::set<std::string>& requested,const std::string& id,
                         std::map<BoneTarget,std::pair<void*,bool>>& resolved,
                         std::map<BoneTarget,TransformSample>* bindPoses=nullptr) {
  // Older exports can include authored branches in the game Skeleton
  // declaration. Only paths continuously rooted in native nodes are usable.
  std::vector<bool> native(skeleton.nodes.size()),used(skeleton.nodes.size());
  for(size_t i=0;i<native.size();++i){
    const auto& node=skeleton.nodes[i];
    native[i]=node.source&&(node.parent<0||native[size_t(node.parent)]);
  }
  for(size_t i=used.size();i-->0;){
    const auto& node=skeleton.nodes[i];
    used[i]=native[i]&&(used[i]||requested.count(node.path));
    if(used[i]&&node.parent>=0)used[size_t(node.parent)]=true;
  }
  if(used.empty()||!used.front())return;
  const auto rootName=String(Call(RuntimeShapes::api.name,nativeRoot));
  std::set<void*> anchors;
  for(size_t i=0;i<skeleton.nodes.size();++i){
    if(!native[i]||Segment(skeleton.nodes[i].path)!=rootName)continue;
    auto actual=nativeRoot;
    for(auto index=int32_t(i);index>=0;index=skeleton.nodes[size_t(index)].parent){
      const auto& node=skeleton.nodes[size_t(index)];
      if(!Alive(actual)||(!node.path.empty()&&Segment(node.path)!=String(Call(RuntimeShapes::api.name,actual))))break;
      if(node.parent<0){anchors.insert(actual);break;}
      if(actual==animatorRoot)break;
      actual=Call(RuntimeBones::methods.parent,actual);
    }
  }
  Require(anchors.size()==1,"no unique native Renderer skeleton origin: "+id);
  const auto& children=FullResourceReload::api;
  Require(children.childCount&&children.getChild,"game animation Transform child API unavailable");
  std::vector<void*> transforms(skeleton.nodes.size());
  transforms.front()=*anchors.begin();
  std::map<int32_t,std::map<std::string,void*>> byParent;
  for(size_t i=1;i<skeleton.nodes.size();++i){
    const auto& node=skeleton.nodes[i];
    if(!used[i]||!transforms[size_t(node.parent)])continue;
    auto [entry,inserted]=byParent.try_emplace(node.parent);
    if(inserted){
      auto parent=transforms[size_t(node.parent)];
      const auto count=Scalar<int>(children.childCount,parent);
      for(int at=0;at<count;++at){
        void* args[]={&at};
        auto child=Call(children.getChild,parent,args);
        if(!Alive(child))continue;
        auto prior=entry->second.emplace(String(Call(RuntimeShapes::api.name,child)),child);
        if(!prior.second)prior.first->second=nullptr;
      }
    }
    auto child=entry->second.find(std::string(Segment(node.path)));
    if(child!=entry->second.end())transforms[i]=child->second;
  }
  for(size_t i=0;i<skeleton.nodes.size();++i){
    const auto& node=skeleton.nodes[i];
    auto transform=transforms[i];
    if(!used[i]||!Alive(transform)||!GameAnimationCloth::Descendant(transform,animatorRoot))continue;
    if(!requested.count(node.path)&&(!bindPoses||node.parent<0))continue;
    const BoneTarget key{id,node.path};
    resolved.emplace(key,std::make_pair(transform,true));
    if(bindPoses){
      TransformSample rest;
      std::copy(node.position.begin(),node.position.end(),rest.begin());
      std::copy(node.rotation.begin(),node.rotation.end(),rest.begin()+3);
      std::copy(node.scale.begin(),node.scale.end(),rest.begin()+7);
      bindPoses->emplace(key,rest);
    }
  }
}

std::map<void*,Ref> FindSolvers(void* owner,void* animator) {
  std::map<void*,Ref> solvers;
  if(!api.ikType.Get())return solvers;
  unsigned char includeInactive=1;
  void* args[]={api.ikType.Get(),&includeInactive};
  auto list=Ref::Make(Call(FullResourceReload::api.components,owner,args),false);
  for(auto component:FullResourceReload::ReferenceArray(list.Get())) {
    if(!Alive(component))continue;
    auto transform=Call(api.componentTransform,component);
    if(Alive(transform)&&ParentComponent(transform,api.animatorType.Get())==animator)
      solvers.emplace(component,Ref::Make(component,true));
  }
  return solvers;
}

void BindShapeChannels(ShapeTarget& target,const std::map<std::string,int>& indices,
                       const std::map<std::string,std::string>& controls,const std::set<std::string>& variables,
                       bool source=false) {
  for(const auto& [name,variable]:controls){
    auto index=indices.find(name);
    if(index!=indices.end()&&index->second>=0&&variables.count(variable)){
      Shape channel{variable};
      channel.sourceConsumers=source;
      target.channels.emplace(index->second,std::move(channel));
    }
  }
}

Ref SourceRenderer(void* additive) {
  if(!api.skinType.Get()||!api.localComponents)return {};
  auto transform=Call(api.componentTransform,additive);
  auto parent=Alive(transform)?Call(RuntimeBones::methods.parent,transform):nullptr;
  if(!Alive(parent))return {};
  auto owner=Ref::Make(Call(FullResourceReload::api.componentGo,parent),false);
  if(!Alive(owner.Get()))return {};
  void* args[]={api.skinType.Get()};
  auto components=Ref::Make(Call(api.localComponents,owner.Get(),args),false);
  const auto candidates=FullResourceReload::ReferenceArray(components.Get());
  if(candidates.size()!=1||!Alive(candidates.front()))return {};
  return Ref::Make(candidates.front(),true);
}

ShapeTarget SourceShapeTarget(Ref source,const RuntimeControls::Spec& spec,
                              const std::set<std::string>& variables) {
  ShapeTarget result;
  if(!source.Get())return result;
  result.renderer=std::move(source);
  result.mesh=Ref::Make(RuntimeShapes::SourceMesh(result.renderer.Get()),false);
  if(!Alive(result.mesh.Get()))return result;
  std::map<std::string,int> indices;
  const auto count=Scalar<int>(RuntimeShapes::api.shapeCount,result.mesh.Get());
  for(int index=0;index<count;++index){
    void* nameArgs[]={&index};
    auto name=String(Call(RuntimeShapes::api.shapeName,result.mesh.Get(),nameArgs));
    if(!spec.sourceShapes.count(name))continue;
    auto found=indices.emplace(std::move(name),index);
    if(!found.second)found.first->second=-1;
  }
  BindShapeChannels(result,indices,spec.sourceShapes,variables,true);
  return result;
}

void Register(void* renderer,const RuntimeControls::Spec& spec,const EiemAuthorBoneAnimation::Skeleton& skeleton,
              const std::vector<std::string>& palette,const std::set<std::string>& requested,bool face,void* anchor) {
  face=face&&originalFace!=nullptr;
  auto bindingKey=anchor?anchor:renderer;
  if(!api.animatorType.Get()||renderers.count(bindingKey))return;
  auto player=RuntimeControls::animations.find(spec.package);
  if(player==RuntimeControls::animations.end())return;
  RuntimeBones::BindMethods();
  void* rootBone=nullptr;
  if(DisplayPose::hasInstalled.load(std::memory_order_relaxed)){
    if(auto inst=DisplayPose::installed.find(renderer);
       inst!=DisplayPose::installed.end()&&inst->second->roots[DisplayPose::RootBone].installed){
      rootBone=inst->second->roots[DisplayPose::RootBone].native.Get();
    }
  }
  if(!Alive(rootBone))rootBone=Call(RuntimeShapes::api.rootBone,renderer);
  if(!Alive(rootBone))return;
  auto animator=Ref::Make(ParentComponent(rootBone,api.animatorType.Get()),false);
  Require(Alive(animator.Get()),"matched Renderer has no owning Animator");
  if(RuntimeStage::IsSpawningStandIn()||RuntimeStage::IsAnimatorSpawned(animator.Get()))return;
  auto owner=Ref::Make(Call(FullResourceReload::api.componentGo,animator.Get()),false);
  auto ownerTransform=Call(api.componentTransform,animator.Get());
  if(!Alive(owner.Get())||!Alive(ownerTransform))return;

  std::map<BoneTarget,std::pair<void*,bool>> resolved;
  std::map<BoneTarget,TransformSample> bindPoses;
  if(!requested.empty()){
  std::vector<void*> transforms;
  if(DisplayPose::hasInstalled.load(std::memory_order_relaxed)){
    if(auto inst=DisplayPose::installed.find(renderer);
       inst!=DisplayPose::installed.end()&&inst->second->installed&&inst->second->native.Get()){
      transforms=FullResourceReload::ReferenceArray(inst->second->native.Get(),palette.size());
    }
  }
  if(transforms.empty()){
    auto slots=Ref::Make(Call(RuntimeShapes::api.bones,renderer),false);
    transforms=FullResourceReload::ReferenceArray(slots.Get(),palette.size());
  }
  std::map<std::string_view,size_t> indices;
  for(size_t i=0;i<skeleton.nodes.size();++i)indices.emplace(skeleton.nodes[i].path,i);
  for(size_t slot=0;slot<palette.size();++slot) {
    auto entry=indices.find(palette[slot]);
    if(entry==indices.end())continue;
    auto transform=transforms[slot];
    for(auto index=int32_t(entry->second);index>=0;index=skeleton.nodes[size_t(index)].parent) {
      const auto& node=skeleton.nodes[size_t(index)];
      // Stop at the Animator root. Its root motion and whole-model placement
      // always belong to the game. Each slot comes from the assembled PFB.
      if(!Alive(transform)||transform==ownerTransform)break;
      if(requested.count(node.path)) {
        if(transform!=transforms[slot]) {
          const auto segment=node.path.substr(node.path.find_last_of('/')+1);
          Require(String(Call(RuntimeShapes::api.name,transform))==segment,
                  "game animation palette ancestor differs: "+node.path);
        }
        auto found=resolved.emplace(BoneTarget{spec.skeleton,node.path},std::make_pair(transform,node.source));
        Require(found.second||found.first->second.first==transform,"game animation palette is ambiguous: "+node.path);
      }
      if(node.parent>=0)transform=Call(RuntimeBones::methods.parent,transform);
    }
  }
  }
  std::set<std::string> faces;
  if(face)faces.insert(spec.skeleton);
  const auto sourceRenderer=anchor?Ref::Make(renderer,true):
      spec.additive&&(!spec.gameSkeleton.empty()||!spec.sourceShapes.empty())?SourceRenderer(renderer):Ref{};
  if(!spec.gameSkeleton.empty()){
    const auto source=player->second.gameBonePaths.find(spec.gameSkeleton);
    if(source!=player->second.gameBonePaths.end())try {
      auto generation=DemandLoadingProbe::CurrentInstalledGeneration();
      Require(generation&&generation->authors.count(spec.package),"game Skeleton Mod generation unavailable");
      auto declared=generation->authors.at(spec.package)->catalog->GetSkeleton(spec.gameSkeleton);
      Require(!spec.additive||sourceRenderer.Get(),"no unique matched native SkinnedMeshRenderer");
      void* gameRoot=rootBone;
      if(spec.additive){
        gameRoot=nullptr;
        if(DisplayPose::hasInstalled.load(std::memory_order_relaxed)){
          if(auto inst=DisplayPose::installed.find(sourceRenderer.Get());
             inst!=DisplayPose::installed.end()&&inst->second->roots[DisplayPose::RootBone].installed){
            gameRoot=inst->second->roots[DisplayPose::RootBone].native.Get();
          }
        }
        if(!Alive(gameRoot))gameRoot=Call(RuntimeShapes::api.rootBone,sourceRenderer.Get());
      }
      Require(Alive(gameRoot),"matched native SkinnedMeshRenderer has no root bone");
      ResolveGameSkeleton(gameRoot,ownerTransform,*declared,source->second,spec.gameSkeleton,resolved,&bindPoses);
      if(!bindPoses.empty())faces.insert(spec.gameSkeleton);
    }catch(const std::exception& error){
      Log("[GAME-ANIMATION-SOURCE-GAP] package=%s part=%s skeleton=%s reason=%s",
          spec.package.c_str(),spec.part.c_str(),spec.gameSkeleton.c_str(),error.what());
    }
    if(player->second.faceSkeletons.count(spec.gameSkeleton))faces.insert(spec.gameSkeleton);
  }
  std::vector<ShapeTarget> shapes;
  const auto& variables=player->second.gameShapeVariables;
  if(auto bIt=RuntimeShapes::bound.find(renderer);bIt!=RuntimeShapes::bound.end()){
    const auto& bound=bIt->second;
    if(bound.shapeCompatible&&!spec.controls.empty()){
      ShapeTarget own{Ref::Make(renderer,true),Ref::Make(bound.mesh.Get(),false),{}};
      BindShapeChannels(own,bound.indices,spec.controls,variables);
      if(!own.channels.empty())shapes.push_back(std::move(own));
    }
  }
  if(!spec.sourceShapes.empty())try {
    auto source=SourceShapeTarget(sourceRenderer,spec,variables);
    if(!source.channels.empty())shapes.push_back(std::move(source));
  }catch(const std::exception& error){
    Log("[GAME-ANIMATION-SHAPE-GAP] package=%s part=%s source=%s",spec.package.c_str(),spec.part.c_str(),error.what());
  }
  const bool companion=spec.additive&&!spec.gameSkeleton.empty();
  if(resolved.empty()&&faces.empty()&&shapes.empty()&&!companion)return;

  auto generation=DemandLoadingProbe::CurrentInstalledGeneration();
  Require(generation&&generation->authors.count(spec.package),"game animation Mod generation unavailable");

  auto group=rigs.find(animator.Get());
  if(group==rigs.end()) {
    AnimatorRigs instance;
    instance.animator=Ref::Make(animator.Get(),true);
    instance.solvers=FindSolvers(owner.Get(),animator.Get());
    group=rigs.emplace(animator.Get(),std::move(instance)).first;
    for(const auto& solver:group->second.solvers)solverOwners[solver.first]=animator.Get();
  }
  auto& packages=group->second.packages;
  auto found=packages.find(spec.package);
  if(found!=packages.end()) {
    for(const auto& [target,pose]:resolved) {
      auto existing=found->second.bones.find(target);
      Require(existing==found->second.bones.end()||existing->second.transform.Get()==pose.first,
              "matched renderers disagree on an Animator bone");
    }
  } else {
    Rig rig;
    rig.animator=Ref::Make(animator.Get(),true);
    rig.owner=Ref::Make(owner.Get(),true);
    rig.samplesOwner=generation->authors.at(spec.package)->catalog->AcquireAnimationOwner();
    rig.package=spec.package;
    UnityApi::MarkEngagedObject(owner.Get());
    found=packages.emplace(spec.package,std::move(rig)).first;
    ++rigProfileSelectionRevision;
  }
  auto& rig=found->second;
  if(companion){
    rig.companions.try_emplace(renderer,Companion{Ref::Make(renderer,true)});
    rig.visibilityRevision=~uint64_t(0);
  }
  if(!spec.gameSkeleton.empty())
    Log("[GAME-ANIMATION-BIND] package=%s part=%s animator=%p bones=%zu faces=%zu shapeRenderers=%zu",
        spec.package.c_str(),spec.part.c_str(),animator.Get(),resolved.size(),faces.size(),shapes.size());
  auto& binding=renderers.emplace(bindingKey,Renderer{animator.Get(),&rig,{},{},{}}).first->second;
  binding.faceSkeletons.reserve(faces.size());
  for(const auto& id:faces){
    binding.faceSkeletons.push_back(id);
    const bool first=rig.faceSkeletons.empty();
    if(!rig.faceSkeletons[id]++)rig.faceDirty=true;
    if(first)++faceRigs;
  }
  // Pre-validate shape channel consistency before mutating rig.shapes / shapeOwners
  // so a conflicting channel throw never leaves orphaned entries.
  for(const auto& shapeTarget:shapes){
    auto output=shapeTarget.renderer.Get();
    if(auto existing=rig.shapes.find(output);existing!=rig.shapes.end()){
      Require(existing->second.renderer.Get()==output&&existing->second.mesh.Get()==shapeTarget.mesh.Get(),
              "game animation shape renderer changed Mesh during binding");
      for(const auto& [index,shape]:shapeTarget.channels){
        if(auto ch=existing->second.channels.find(index);ch!=existing->second.channels.end())
          Require(ch->second.variable==shape.variable,
                  "game animation shape bindings disagree on a Renderer channel");
      }
    }
  }
  for(auto& shapeTarget:shapes){
    auto output=shapeTarget.renderer.Get();
    auto [entry,inserted]=rig.shapes.try_emplace(output);
    auto& target=entry->second;
    if(inserted){
      target.renderer=std::move(shapeTarget.renderer);
      target.mesh=std::move(shapeTarget.mesh);
      shapeOwners[output].insert(&rig);
    }
    for(auto& [index,shape]:shapeTarget.channels){
      const bool source=shape.sourceConsumers!=0;
      shape.sourceConsumers=0;
      auto channel=target.channels.try_emplace(index,std::move(shape));
      binding.shapes.push_back({output,index,source});
      ++channel.first->second.consumers;
      channel.first->second.sourceConsumers+=source;
    }
  }
  binding.bones.reserve(resolved.size());
  rig.planDirty=true;
  for(const auto& [target,pose]:resolved) {
    const auto& [transform,source]=pose;
    Require(GameAnimationCloth::Descendant(transform,ownerTransform),"game animation bone outside its matched Animator");
    auto bone=rig.bones.find(target);
    if(bone==rig.bones.end())bone=rig.bones.emplace(target,Bone{Ref::Make(transform,true),source}).first;
    else Require(bone->second.transform.Get()==transform&&bone->second.source==source,
                 "game animation Skeleton path resolves to different instance bones: "+target.first+"/"+target.second);
    if(auto rest=bindPoses.find(target);rest!=bindPoses.end())bone->second.bindPose=rest->second;
    binding.bones.push_back(target);
    ++bone->second.consumers;
  }
}

void BindAnchor(void* renderer,void* anchor,const RuntimeControls::Spec& spec) {
  const auto empty=EiemAuthorBoneAnimation::Skeleton{};
  try{Register(renderer,spec,empty,{},{},false,anchor);}
  catch(const std::exception& error){
    Forget(anchor);
    Log("[GAME-ANIMATION-BIND-GAP] package=%s part=%s reason=%s",spec.package.c_str(),spec.part.c_str(),error.what());
  }
}

size_t anchorSpecRevision=~size_t(0);
bool hasAnchorSpecs=false;
void RegisterAnchors(void* renderer,void* mesh) {
  if(anchorSpecRevision!=RuntimeControls::revision){
    anchorSpecRevision=RuntimeControls::revision;
    hasAnchorSpecs=std::any_of(RuntimeControls::specs.begin(),RuntimeControls::specs.end(),[](const auto& row){return row.second.animationAnchor;});
  }
  if(!hasAnchorSpecs||!api.componentTransform||!mesh||RuntimeShapes::RendererKind(renderer)!=137)return;
  if(auto prior=anchorBindings.find(renderer);prior!=anchorBindings.end()){
    if(prior->second.renderer.Get()==renderer&&prior->second.mesh.Get()==mesh)return;
    Forget(renderer);
  }
  const auto& hierarchy=FullResourceReload::api;
  if(!hierarchy.childCount||!hierarchy.getChild)return;
  auto transform=Call(api.componentTransform,renderer);
  if(!Alive(transform))return;
  const auto count=Scalar<int>(hierarchy.childCount,transform);
  for(int i=0;i<count;++i){
    void* args[]={&i};
    auto child=Call(hierarchy.getChild,transform,args);
    if(!Alive(child))continue;
    auto anchor=Call(hierarchy.componentGo,child);
    if(!Alive(anchor))continue;
    auto marker=EiemDirectory::RendererPartMarker(String(Call(RuntimeShapes::api.name,anchor)));
    auto spec=RuntimeControls::specs.find(marker);
    if(spec==RuntimeControls::specs.end()||!spec->second.animationAnchor)continue;
    auto [binding,created]=anchorBindings.try_emplace(renderer);
    if(created){
      binding->second.renderer=Ref::Make(renderer,true);
      binding->second.mesh=Ref::Make(mesh,false);
    }
    auto inserted=binding->second.anchors.try_emplace(marker,Ref::Make(anchor,false));
    if(inserted.second)BindAnchor(renderer,anchor,spec->second);
  }
}

void RefreshAnchors(const std::set<std::string>& packages) {
  for(auto it=anchorBindings.begin();it!=anchorBindings.end();){
    auto renderer=it->first;
    auto& binding=it->second;
    if(binding.renderer.Get()!=renderer||!Alive(renderer)){
      for(const auto& [marker,anchor]:binding.anchors)if(auto a=anchor.Get())Forget(a);
      it=anchorBindings.erase(it);
      continue;
    }
    for(auto aIt=binding.anchors.begin();aIt!=binding.anchors.end();){
      const auto& marker=aIt->first;
      auto anchor=aIt->second.Get();
      if(!Alive(anchor)){
        if(anchor)Forget(anchor);
        aIt=binding.anchors.erase(aIt);
        continue;
      }
      auto spec=RuntimeControls::specs.find(marker);
      if(spec==RuntimeControls::specs.end()||!spec->second.animationAnchor||
         RuntimeControls::disabledAppearanceMods.count(spec->second.package)){
        Forget(anchor);
        aIt=binding.anchors.erase(aIt);
        continue;
      }
      if(packages.count(spec->second.package)){
        Forget(anchor);
        BindAnchor(renderer,anchor,spec->second);
      }
      ++aIt;
    }
    if(binding.anchors.empty())it=anchorBindings.erase(it);
    else ++it;
  }
}

const Clip* Selected(Rig& rig,const EiemShapeAnimation::Player& player) {
  if(rig.controlRevision!=RuntimeControls::revision) {
    rig.controls=nullptr;
    rig.controlRevision=RuntimeControls::revision;
    if(RuntimeControls::controlGraph)for(const auto& package:*RuntimeControls::controlGraph)
      if(package.id==rig.package){rig.controls=&package;break;}
    rig.planDirty=true;
  }
  if(!rig.controls||player.gameClip.empty())return nullptr;
  auto clip=rig.controls->shapeAnimations.find(player.gameClip);
  return clip!=rig.controls->shapeAnimations.end()&&clip->second.SamplesActive()?&clip->second:nullptr;
}

void RefreshPreviewPath(Rig& rig);

void BuildPlan(Rig& rig,const Clip* clip) {
  const bool displayMode=UsesDisplay(clip);
  const bool authorOnly=RuntimeControls::SuspendForVideoCg()||(displayMode?!DisplayPose::enabled:false);
  if(rig.display&&(rig.planDirty||rig.clip!=clip||!displayMode))ClearDisplay(rig);
  const bool changingProtection=clip&&rig.clip==clip&&rig.authorOnly!=authorOnly;
  ReleaseSkinBounds(rig);
  for(auto& [renderer,target]:rig.shapes)for(auto& [index,shape]:target.channels)
    if(!changingProtection||(authorOnly&&OwnsShape(renderer,index,true)))RestoreShape(target,index,shape);
  if(clip!=rig.clip)rig.clothReports=rig.magicaReports=0;
  rig.clip=clip;
  rig.authorOnly=authorOnly;
  rig.displayMode=displayMode;
  rig.planDirty=false;
  if(!changingProtection)rig.phase.reset();
  rig.failed=false;
  rig.plan.clear();
  rig.shapeActive=clip&&!clip->tracks.empty()&&!rig.shapes.empty();
  if(rig.shapeActive&&authorOnly){
    rig.shapeActive=std::any_of(rig.shapes.begin(),rig.shapes.end(),[&](const auto& row){
      return std::any_of(row.second.channels.begin(),row.second.channels.end(),[&](const auto& channel){
        return clip->tracks.count(channel.second.variable)&&!OwnsShape(row.first,channel.first,true);
      });
    });
  }
  rig.lastFrame=-1;
  rig.lastClothKeyedSources.clear();
  rig.lastSourcePoses.clear();
  rig.displaySolved.clear();
  rig.displayClothOutputs.clear();
  rig.nativePose=false;
  if(!changingProtection)UpdateCompanions(rig,false);
  rig.visibilityRevision=~uint64_t(0);
  std::set<void*> keyed;
  bool native=false;
  if(clip)for(const auto& track:clip->boneTracks) {
    auto found=rig.bones.find({track.skeleton,track.path});
    if(found==rig.bones.end())continue;
    auto& bone=found->second;
    if(authorOnly&&bone.source)continue;
    auto transform=bone.transform.Get();
    if(!Alive(transform))continue;
    Require(keyed.insert(transform).second,"multiple tracks write the same Animator Transform");
    native|=bone.source;
    rig.plan.emplace_back(&track,&bone);
  }
  if(clip&&clip->clipClock&&native)for(const auto& track:clip->boneTracks){
    auto target=rig.bones.find({track.skeleton,track.path});
    if(target==rig.bones.end()||!target->second.source||!target->second.bindPose)continue;
    for(auto end=track.path.rfind('/');end!=std::string::npos;end=track.path.rfind('/',end-1)){
      if(!end)break;
      auto parent=rig.bones.find({track.skeleton,track.path.substr(0,end)});
      if(parent==rig.bones.end()||!parent->second.bindPose)continue;
      auto transform=parent->second.transform.Get();
      if(Alive(transform)&&keyed.insert(transform).second)rig.plan.emplace_back(nullptr,&parent->second);
    }
  }
  rig.nativePose=native;
  if(clip)
    Log("[GAME-ANIMATION-PLAN] package=%s group=%s animator=%p bones=%zu shapes=%d nativePose=%d clipClock=%d",
        rig.package.c_str(),clip->id.c_str(),rig.animator.Get(),rig.plan.size(),int(rig.shapeActive),
        int(rig.nativePose),int(clip->clipClock));
  for(auto& row:rig.bones)if(!keyed.count(row.second.transform.Get()))RestoreBoneSafely(row.second);
  if(native&&!displayMode&&!rig.clothBound) {
    try {
      auto animator=rig.animator.Get();
      const auto preview=rig.previewModelRoot.Get();
      const auto owner=Alive(preview)?preview:rig.owner.Get();
      rig.cloth=GameAnimationCloth::Collect(owner,Call(api.componentTransform,animator),[animator](void* bone){
        return ParentComponent(bone,api.animatorType.Get())==animator;
      },originalMagicaCloth!=nullptr);
      rig.clothBound=true;
    } catch(const std::exception& error) {Log("[GAME-ANIMATION-CLOTH-GAP] collect=%s",error.what());}
  }
  if(!displayMode)for(size_t i=0;i<rig.cloth.size();++i) {
    auto& chain=rig.cloth[i];
    chain.affected=false;
    bool hasKeys=false;
    if(native)for(const auto& [track,bone]:rig.plan){
      auto transform=bone->transform.Get();
      if(!transform||!GameAnimationCloth::MayMove(chain,transform))continue;
      hasKeys|=track!=nullptr;
    }
    chain.eligible=native&&!chain.authored&&!hasKeys;
    if(!chain.eligible)RestoreCloth(chain);
  }
}

Rig* SelectActive(AnimatorRigs& group) {
  Rig* active=nullptr;
  uint64_t activation=0;
  for(auto& [id,rig]:group.packages){
    auto player=RuntimeControls::animations.find(id);
    if(player==RuntimeControls::animations.end())continue;
    const auto* clip=Selected(rig,player->second);
    if(!clip)continue;
    const auto order=player->second.clips.at(clip->id).activation;
    if(!active||order>activation){active=&rig;activation=order;}
  }
  if(group.active&&group.active!=active)BuildPlan(*group.active,nullptr);
  if(group.active!=active)++rigProfileSelectionRevision;
  group.active=active;
  return active;
}

void ApplyShapes(Rig& rig,const Clip& clip,const EiemAnimationSamples::Data* data,const Phase& phase,bool tail=true) {
  for(auto& [renderer,target]:rig.shapes){
    if(target.renderer.Get()!=renderer||!Alive(renderer)||RuntimeShapes::SourceMesh(renderer)!=target.mesh.Get())continue;
    for(auto& [channel,shape]:target.channels){
      if(!clip.tracks.count(shape.variable)||(rig.authorOnly&&OwnsShape(renderer,channel,true)))continue;
      const bool displayShape=rig.displayMode&&shape.sourceConsumers;
      if(displayShape&&(!tail||!rig.display))continue;
      const auto& samples=clip.ScalarSamples(shape.variable,data);
      auto weight=EiemSampledAnimation::Sample(samples,phase.current);
      if(phase.blend>0)weight+=(EiemSampledAnimation::Sample(samples,phase.next)-weight)*phase.blend;
      if(!std::isfinite(weight)||std::abs(weight)>EiemControlProgram::MaxShapeWeight)continue;
      float target=float(weight*100.0);
      if(displayShape){
        rig.display->SetShape(renderer,channel,target);
        continue;
      }
      const auto current=RuntimeShapes::ReadBlendShapeWeight(renderer,channel);
      if(!shape.written||current!=shape.applied)shape.before=current;
      shape.applied=target;
      shape.written=true;
      if(current!=target)RuntimeShapes::WriteBlendShapeWeight(renderer,channel,target);
    }
  }
}

std::optional<double> StatePhase(void* state) {
  if(!state)return {};
  int hash=0;
  float phase=0;
  int loop=0;
  il2cpp_field_get_value(state,api.hash,&hash);
  il2cpp_field_get_value(state,api.phase,&phase);
  il2cpp_field_get_value(state,api.loop,&loop);
  if(!hash||!std::isfinite(phase))return {};
  return loop?double(phase)-std::floor(double(phase)):std::clamp(double(phase),0.0,1.0);
}

std::optional<Phase> ReadPhase(void* animator) {
  if(!Scalar<unsigned char>(api.active,animator)||!Scalar<unsigned char>(api.initialized,animator)||
     Scalar<int>(api.layers,animator)<1)return {};
  int layer=0;
  void* args[]={&layer};
  auto state=Ref::Make(Call(api.state,animator,args),false);
  auto current=StatePhase(state.Get());
  if(!current)return {};
  Phase phase{*current,*current,0.0};
  if(Scalar<unsigned char>(api.inTransition,animator,args)) {
    auto next=Ref::Make(Call(api.next,animator,args),false);
    auto nextPhase=StatePhase(next.Get());
    if(nextPhase) {
      auto transition=Ref::Make(Call(api.transition,animator,args),false);
      if(transition.Get()) {
        float progress=0;
        il2cpp_field_get_value(transition.Get(),api.transitionPhase,&progress);
        phase.next=*nextPhase;
        if(std::isfinite(progress))phase.blend=std::clamp(double(progress),0.0,1.0);
      }
    }
  }
  return phase;
}

bool HasActiveSolver(const AnimatorRigs& group) {
  return std::any_of(group.solvers.begin(),group.solvers.end(),[](const auto& solver){
    auto instance=solver.second.Get();
    return Alive(instance)&&Scalar<unsigned char>(api.active,instance);
  });
}

enum class Stage {Ik,Graph,Cloth,Tail};

TransformSample SamplePose(const Clip& clip,const Clip::BoneTrack* track,const Bone& bone,
                          const EiemAnimationSamples::Data* data,const Phase& phase) {
  if(!track)return *bone.bindPose;
  const auto& samples=clip.BoneSamples(*track,data);
  const auto pose=EiemAuthorBoneAnimation::Sample(samples,phase.current);
  return phase.blend>0?EiemAuthorBoneAnimation::Interpolate(pose,EiemAuthorBoneAnimation::Sample(samples,phase.next),phase.blend):pose;
}

namespace PreviewFace {
namespace Resources=FullResourceReload;
Ref assetType;
void *exists=nullptr,*assetData=nullptr;

struct Request {
  Resources::Lease lease;
  Ref data;
  int used=-1;
  bool failed=false;
  bool retiring=false;
};
std::map<std::string,Request> requests;

std::string CharacterName(const std::string& path) {
  constexpr std::string_view prefix="assets/beyond/dynamicassets/gameplay/prefabs/uimodels/chr_";
  constexpr std::string_view suffix="_uimodel.prefab";
  const auto normalized=Resources::NormalizeAssetPath(path);
  std::string_view name=normalized;
  if(name.size()<=prefix.size()+5+suffix.size()||name.substr(0,prefix.size())!=prefix||
     name.substr(name.size()-suffix.size())!=suffix)return {};
  name.remove_prefix(prefix.size());
  name.remove_suffix(suffix.size());
  if(name[4]!='_'||!std::all_of(name.begin(),name.begin()+4,[](char c){return c>='0'&&c<='9';}))return {};
  name.remove_prefix(5);
  if(name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=std::string_view::npos)return {};
  return std::string(name);
}

constexpr const char* kBodyTypeCategories[]={"boy","fatty","generic","gentleman","girl","grand","kids","lady",
                                             "littleboy","loli","panda","strong","tallmale"};
std::map<std::string,std::string> bodyTypeCache;
std::map<std::string,std::string> bodyTypeAvatarCache;
std::set<std::string> probedMissingBodyTypes;
uint64_t bodyTypeGraphRev=~uint64_t(0);

std::string StripLeadingNpcPrefix(std::string_view code) {
  for(std::string_view pfx:{"npc_major_","npc_spl_","npc_"}){
    if(code.size()>pfx.size()&&code.compare(0,pfx.size(),pfx)==0)
      return std::string(code.substr(pfx.size()));
  }
  return std::string(code);
}

void RecordBodyTypeInternal(std::string_view rawCode,std::string_view rawBodyType) noexcept {
  if(rawCode.empty()||rawBodyType.empty())return;
  const auto bt=EiemRigProfile::NormalizeKey(std::string(rawBodyType));
  const auto norm=EiemRigProfile::NormalizeKey(std::string(rawCode));
  if(bt.empty()||norm.empty())return;
  bodyTypeCache[norm]=bt;
  probedMissingBodyTypes.erase(norm);
  const auto sh=EiemRigProfile::ShortCharacter(norm);
  if(!sh.empty()&&sh!=norm){
    bodyTypeCache[sh]=bt;
    probedMissingBodyTypes.erase(sh);
  }
  const auto stripped=StripLeadingNpcPrefix(norm);
  if(!stripped.empty()&&stripped!=norm){
    bodyTypeCache.try_emplace(stripped,bt);
    probedMissingBodyTypes.erase(stripped);
  }
}

void RefreshModBodyTypes() noexcept {
  if(!RuntimeControls::controlGraph||bodyTypeGraphRev==RuntimeControls::revision)return;
  bodyTypeGraphRev=RuntimeControls::revision;
  for(const auto& pkg:*RuntimeControls::controlGraph){
    for(const auto& [identity,ruleId]:pkg.targetIndex){
      const auto bt=EiemCharacterMods::BodyType(identity.path);
      if(bt.empty())continue;
      const auto ch=EiemCharacterMods::Character(identity.path);
      if(!ch.empty())RecordBodyTypeInternal(ch,bt);
    }
  }
}

bool CheckFaceAvatarExists(const std::string& path) noexcept {
  if(!exists||path.empty())return false;
  try {
    namespace R=Resources;
    auto name=Ref::Make(il2cpp_string_new(path.c_str()),false);
    if(!name.Get())return false;
    void* args[]={name.Get(),R::api.rootCategory.Data()};
    return Scalar<unsigned char>(exists,nullptr,args)!=0;
  }catch(...){return false;}
}

std::string ResolveBodyTypeInternal(std::string_view rawCode) noexcept {
  if(rawCode.empty())return {};
  RefreshModBodyTypes();
  const auto norm=EiemRigProfile::NormalizeKey(std::string(rawCode));
  const auto sh=EiemRigProfile::ShortCharacter(norm);
  const auto stripped=StripLeadingNpcPrefix(norm);
  for(const auto& k:{norm,sh,stripped}){
    if(k.empty())continue;
    if(auto it=bodyTypeCache.find(k);it!=bodyTypeCache.end()&&!it->second.empty())return it->second;
  }
  const std::string& probeKey=!stripped.empty()?stripped:(!sh.empty()?sh:norm);
  if(probeKey.size()<3||!exists||probedMissingBodyTypes.count(probeKey))return {};
  for(const auto* cat:kBodyTypeCategories){
    const auto path=std::string("assets/beyond/dynamicassets/gamedata/skeletalmorph/skeletalmorphcfg/")+
        cat+"/data_facemorph_avatar_"+probeKey+".asset";
    if(CheckFaceAvatarExists(path)){
      RecordBodyTypeInternal(norm,cat);
      bodyTypeAvatarCache.try_emplace(cat,path);
      return cat;
    }
  }
  probedMissingBodyTypes.insert(probeKey);
  return {};
}

void Start(Resources::Lease& lease,const std::string& character) {
  // Query the current install's catalog using the game's Avatar naming convention.
  // Prioritize the character's official logical-path bodyType first (O(1) lookup),
  // strip leading NPC prefixes (npc_major_/npc_spl_/npc_) and trailing variant/form suffixes,
  // and fall back cleanly to same-body-type facial Avatars for NPCs without a dedicated file.
  std::vector<std::string> candidates;
  auto pushUnique=[&](const std::string& name){
    if(name.size()<3)return;
    if(std::find(candidates.begin(),candidates.end(),name)==candidates.end())candidates.push_back(name);
  };
  pushUnique(character);
  if(auto stripped=StripLeadingNpcPrefix(character);stripped!=character)pushUnique(stripped);
  const size_t prefixCount=candidates.size();
  for(size_t i=0;i<prefixCount;++i){
    for(std::string cur=candidates[i];;){
      const auto sep=cur.rfind('_');
      if(sep==std::string::npos||sep<3)break;
      cur.resize(sep);
      pushUnique(cur);
    }
  }
  const size_t baseCount=candidates.size();
  for(size_t i=0;i<baseCount;++i){
    std::string cur=candidates[i];
    while(cur.size()>3&&cur.back()>='0'&&cur.back()<='9')cur.pop_back();
    while(cur.size()>3&&cur.back()=='_')cur.pop_back();
    pushUnique(cur);
  }
  constexpr const char* formSuffixes[]={"past","unmasked","masked","ult","skin","story","battle","combat","alt","boss","npc"};
  const size_t digitStrippedCount=candidates.size();
  for(size_t i=0;i<digitStrippedCount;++i){
    const std::string cur=candidates[i];
    for(const char* sfx:formSuffixes){
      const std::string_view sv(sfx);
      if(cur.size()>=sv.size()+3&&cur.compare(cur.size()-sv.size(),sv.size(),sv)==0){
        std::string stem=cur.substr(0,cur.size()-sv.size());
        while(stem.size()>3&&stem.back()=='_')stem.pop_back();
        pushUnique(stem);
      }
    }
  }

  const std::string knownBody=ResolveBodyTypeInternal(character);
  std::vector<std::string> orderedCats;
  orderedCats.reserve(14);
  if(!knownBody.empty())orderedCats.push_back(knownBody);
  for(const auto* cat:kBodyTypeCategories){
    if(knownBody!=cat)orderedCats.emplace_back(cat);
  }

  namespace R=Resources;
  std::string selected;
  std::string matchedCandidate;
  std::string matchedCategory;
  for(const auto& candidate:candidates){
    for(const auto& category:orderedCats){
      auto path=std::string("assets/beyond/dynamicassets/gamedata/skeletalmorph/skeletalmorphcfg/")+
          category+"/data_facemorph_avatar_"+candidate+".asset";
      if(!CheckFaceAvatarExists(path))continue;
      selected=std::move(path);
      matchedCategory=category;
      break;
    }
    if(!selected.empty()){
      matchedCandidate=candidate;
      break;
    }
  }
  // Body-type fallback for major NPCs that share the rig's common facial bones without an individual Avatar SO:
  if(selected.empty()&&!knownBody.empty()){
    const std::string baseDir="assets/beyond/dynamicassets/gamedata/skeletalmorph/skeletalmorphcfg/"+knownBody+"/";
    for(const std::string& gen:{
        baseDir+"data_facemorph_avatar_"+knownBody+".asset",
        baseDir+"data_facemorph_avatar_npc_"+knownBody+".asset",
        baseDir+"data_facemorph_avatar_"+knownBody+"_01.asset",
        baseDir+"data_facemorph_avatar_common_"+knownBody+".asset",
        baseDir+"data_facemorph_avatar_common.asset"}){
      if(CheckFaceAvatarExists(gen)){
        selected=gen;
        matchedCandidate=knownBody;
        matchedCategory=knownBody;
        break;
      }
    }
    if(selected.empty()){
      if(auto it=bodyTypeAvatarCache.find(knownBody);it!=bodyTypeAvatarCache.end()&&!it->second.empty()){
        selected=it->second;
        matchedCandidate="bodytype:"+knownBody;
        matchedCategory=knownBody;
      }
    }
    if(selected.empty()){
      // Discover any peer character registered with this exact official bodyType (zero hardcoded names).
      RefreshModBodyTypes();
      for(const auto& [peerCode,peerBt]:bodyTypeCache){
        if(peerBt!=knownBody||peerCode==character)continue;
        const auto peerShort=StripLeadingNpcPrefix(EiemRigProfile::ShortCharacter(peerCode));
        if(peerShort.size()<3)continue;
        const auto peerPath=baseDir+"data_facemorph_avatar_"+peerShort+".asset";
        if(CheckFaceAvatarExists(peerPath)){
          selected=peerPath;
          matchedCandidate="peer:"+peerShort;
          matchedCategory=knownBody;
          break;
        }
      }
    }
  }
  Require(!selected.empty(),"native facial Avatar absent from current resource catalog");
  if(!matchedCategory.empty()){
    RecordBodyTypeInternal(character,matchedCategory);
    bodyTypeAvatarCache.try_emplace(matchedCategory,selected);
  }
  lease.pathHash=R::Path(selected);
  void* args[]={R::Self(lease.pathHash,R::api.pathClass),assetType.Get(),R::api.rootCategory.Data(),R::api.priority.Data()};
  lease.handle=Ref::Make(Call(R::api.load,nullptr,args),false);
  Require(lease.handle.Get(),"native facial Avatar request unavailable");
  if(matchedCandidate!=character){
    Log("[GAME-FACE-AVATAR] requested path=%s (fallback for=%s bodyType=%s)",
        selected.c_str(),character.c_str(),matchedCategory.c_str());
  }else{
    Log("[GAME-FACE-AVATAR] requested path=%s (bodyType=%s)",selected.c_str(),matchedCategory.c_str());
  }
}

void Poll(Request& request,bool use) {
  namespace R=Resources;
  auto& lease=request.lease;
  if(lease.done||!lease.handle.Get())return;
  const auto self=R::Self(lease.handle,R::api.handleClass);
  if(!Scalar<unsigned char>(R::api.done,self))return;
  lease.done=true;
  if(!use)return;
  Require(!Scalar<unsigned char>(R::api.error,self),"native facial Avatar request failed");
  auto asset=Ref::Make(Call(R::api.get,self),false);
  Require(Alive(asset.Get())&&R::Inherits(asset.Get(),"Beyond.Gameplay.Core","SkeletalMorphAvatarDataSO"),
          "native facial Avatar asset has the wrong type");
  request.data=Ref::Make(GameFaceAnimation::ReadReference(asset.Get(),assetData),false);
  Require(request.data.Get(),"native facial Avatar asset has no data");
}

void* DataByCharacter(const std::string& character,int frame) {
  if(!assetType.Get()||character.empty())return nullptr;
  auto normalized=EiemControlProgram::FaceRule::ShortCharacter(
      EiemControlProgram::FaceRule::NormalizeCharacter(character));
  if(normalized.empty()||normalized.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=std::string::npos)return nullptr;
  auto [entry,inserted]=requests.try_emplace(normalized);
  auto& request=entry->second;
  if(request.retiring)return nullptr;
  if(request.failed)return nullptr;
  request.used=frame;
  try {
    if(inserted)Start(request.lease,normalized);
    Poll(request,true);
  }catch(const std::exception& error){
    Log("[GAME-FACE-GAP] preview Avatar=%s character=%s",error.what(),normalized.c_str());
    if(request.lease.done){try{Resources::Dispose(request.lease);}catch(...){} request.lease={};}
    request.data={};
    request.failed=true;
    return nullptr;
  }
  return request.data.Get();
}

void* Data(const Rig& rig,int frame) {
  if(rig.previewModelPath.empty())return nullptr;
  return DataByCharacter(CharacterName(rig.previewModelPath),frame);
}

void RetireUnused(int frame,bool forceAll=false) noexcept {
  for(auto it=requests.begin();it!=requests.end();){
    auto item=it++;
    auto& request=item->second;
    if(!forceAll&&!request.retiring&&frame>=request.used&&frame-request.used<=60)continue;
    request.retiring=true;
    try {
      Poll(request,false);
      if(request.lease.handle.Get()&&!request.lease.done)continue;
      Resources::Dispose(request.lease);
      requests.erase(item);
    }catch(const std::exception& error){
      Log("[GAME-FACE-GAP] release preview Avatar=%s",error.what());
      if(!request.lease.handle.Get()||request.lease.done)requests.erase(item);
    }
  }
}

void Build(GameFaceAnimation::DynamicDirectFacePose& face,Rig& rig,void* avatar) {
  std::map<std::string,void*> targets;
  std::map<std::string,int> targetDepths;
  void* animRoot=Alive(rig.animator.Get())&&api.componentTransform?Call(api.componentTransform,rig.animator.Get()):nullptr;
  for(const auto& [source,node]:rig.display->nodes){
    if(!Alive(source))continue;
    auto rawName=String(Call(RuntimeShapes::api.name,source));
    if(rawName.empty()||rawName.rfind("__EFF_AnimationRig_",0)==0)continue;
    int depth=0;
    bool underCompanionRig=false;
    if(FullResourceReload::api.parent){
      void* cur=Call(FullResourceReload::api.parent,source);
      for(;depth<64&&Alive(cur)&&cur!=animRoot;++depth){
        auto seg=String(Call(RuntimeShapes::api.name,cur));
        if(seg.rfind("__EFF_AnimationRig_",0)==0){underCompanionRig=true;break;}
        cur=Call(FullResourceReload::api.parent,cur);
      }
    }
    if(underCompanionRig)continue;
    auto dIt=targetDepths.find(rawName);
    if(dIt==targetDepths.end()){
      targets.emplace(rawName,source);
      targetDepths.emplace(rawName,depth);
    }else if(depth<dIt->second){
      targets[rawName]=source;
      dIt->second=depth;
    }
  }
  face.BuildForNamedTargets(avatar,targets,rig.displayKeyed,[&](void* source){return rig.display->Target(source);});
  Log("[GAME-FACE-BONES] preview Avatar controls=%zu bones=%zu",face.controls.size(),face.bones.size());
}

void Install(void** assemblies,size_t count) {
  if(!GameFaceAnimation::directFaceApi.complete)return;
  try {
    auto asset=FindClass("Beyond.Gameplay.Core","SkeletalMorphAvatarDataSO",assemblies,count);
    auto manager=FindClass("Beyond.Resource","ResourceManager",assemblies,count);
    exists=Exact(manager,"CheckExists",{"System.String","Beyond.Resource.RootCategory"},"System.Boolean",true);
    Require(asset&&exists&&Resources::api.load&&Resources::api.get&&Resources::api.done&&Resources::api.dispose,
            "preview Avatar resource API unavailable");
    assetData=Resources::Field(asset,"data","Beyond.Gameplay.Core.SkeletalMorphAvatarData");
    assetType=Resources::Type(asset);
  }catch(const std::exception& error){Log("[GAME-FACE-GAP] preview Avatar install=%s",error.what());}
}
} // namespace PreviewFace

void RefreshPreviewPath(Rig& rig) {
  namespace R=FullResourceReload;
  if(rig.previewPathRevision==R::ownerRevision)return;
  rig.previewPathRevision=R::ownerRevision;
  const auto previousRoot=rig.previewModelRoot.Get();
  const auto setPreview=[&](const R::LiveUIModel* model){
    rig.previewModelPath=model?model->path:std::string{};
    rig.previewModelRoot=model?model->root:Ref{};
    if(rig.previewModelRoot.Get()!=previousRoot){
      if(previousRoot)RuntimeGlobalBonePoses::ClearDisplayForRoot(previousRoot);
      rig.clothBound=false;
      rig.magicaReports=0;
    }
  };
  auto root=rig.owner.Get();
  if(!Alive(root)||R::liveUIModels.empty()){setPreview(nullptr);return;}
  // UIModelLoader records the prefab's outer root. The Animator may be on
  // a child object. Match the nearest recorded ancestor of this instance.
  if(auto ui=R::liveUIModels.find(root);ui!=R::liveUIModels.end()&&ui->second.root.Get()==root){
    setPreview(&ui->second);
    return;
  }
  if(R::api.parent&&R::api.componentGo)
    for(auto node=Call(api.componentTransform,rig.animator.Get());Alive(node);node=Call(R::api.parent,node)){
      auto go=Call(R::api.componentGo,node);
      auto ui=R::liveUIModels.find(go);
      if(ui!=R::liveUIModels.end()&&ui->second.root.Get()==go){
        setPreview(&ui->second);
        return;
      }
    }
  setPreview(nullptr);
}

void RefreshPreviewPath(ModFaceOwner& owner) {
  namespace R=FullResourceReload;
  if(owner.previewPathRevision==R::ownerRevision)return;
  owner.previewPathRevision=R::ownerRevision;
  auto root=owner.owner.Get();
  if(!Alive(root)||R::liveUIModels.empty()){owner.previewModelRoot={};return;}
  if(auto ui=R::liveUIModels.find(root);ui!=R::liveUIModels.end()&&ui->second.root.Get()==root){
    owner.previewModelRoot=ui->second.root;
    return;
  }
  if(R::api.parent&&R::api.componentGo&&api.componentTransform){
    auto anim=owner.animator.Get();
    if(Alive(anim)){
      for(auto node=Call(api.componentTransform,anim);Alive(node);node=Call(R::api.parent,node)){
        auto go=Call(R::api.componentGo,node);
        auto ui=R::liveUIModels.find(go);
        if(ui!=R::liveUIModels.end()&&ui->second.root.Get()==go){
          owner.previewModelRoot=ui->second.root;
          return;
        }
      }
    }
  }
  owner.previewModelRoot={};
}

void RecordBodyType(std::string_view code,std::string_view bodyType) noexcept {
  PreviewFace::RecordBodyTypeInternal(code,bodyType);
}
std::string ResolveBodyType(std::string_view code) noexcept {
  return PreviewFace::ResolveBodyTypeInternal(code);
}

std::string CharacterFromObjectName(std::string_view raw) {
  std::string lower(raw);
  std::transform(lower.begin(),lower.end(),lower.begin(),[](unsigned char c){return char(std::tolower(c));});
  for(size_t pos=0;(pos=lower.find("chr_",pos))!=std::string::npos;pos+=4){
    if(pos>0&&std::isalnum(static_cast<unsigned char>(lower[pos-1])))continue;
    if(pos+9>=lower.size()||lower[pos+8]!='_'||
       !std::all_of(lower.begin()+pos+4,lower.begin()+pos+8,[](char c){return c>='0'&&c<='9';}))continue;
    const auto start=pos+9;
    auto end=start;
    while(end<lower.size()&&((lower[end]>='a'&&lower[end]<='z')||(lower[end]>='0'&&lower[end]<='9')))++end;
    if(end>start)return lower.substr(start,end-start);
  }
  // Major NPC object/mesh tokens: e.g. "npc_major_nefys", "S_npc_major_nefys_body_01_lod0", "npc_spl_nefys_01".
  for(std::string_view pfx:{"npc_major_","npc_spl_"}){
    for(size_t pos=0;(pos=lower.find(pfx,pos))!=std::string::npos;pos+=pfx.size()){
      if(pos>0&&std::isalnum(static_cast<unsigned char>(lower[pos-1])))continue;
      size_t start=pos+pfx.size();
      // Skip optional 4-digit ID segment in e.g. npc_spl_1007_raunyi
      if(start+5<lower.size()&&lower[start+4]=='_'&&
         std::all_of(lower.begin()+start,lower.begin()+start+4,[](char c){return c>='0'&&c<='9';})){
        start+=5;
      }
      auto end=start;
      while(end<lower.size()&&((lower[end]>='a'&&lower[end]<='z')||(lower[end]>='0'&&lower[end]<='9')))++end;
      if(end>start+2){
        std::string code=lower.substr(start,end-start);
        size_t cut=code.size();
        while(cut>3&&std::isdigit(static_cast<unsigned char>(code[cut-1])))--cut;
        code.resize(cut);
        return "npc_major_"+code;
      }
    }
  }
  // Standard Endfield character mesh/object tokens: e.g. "S_actor_wulfa_body_01_lod0", "SK_actor_chen_01".
  static constexpr std::string_view kActorIgnore[]={
      "common","body","hair","cloth","face","head","eye","hand","foot","weapon","prop","lod","vfx","fx",
      "dummy","test","girl","lady","loli","male","boy","gentleman","strong","strongm","kids","littleboy",
      "model","postmodel","uimodel","mesh","root","part","npc","player","main","char","character","default",
      "empty","shadow","collider","camera","effect","audio","trigger","spawn","controller","manager","group",
      "anchor","point","mount","node","socket","bone","slot","prefab","proxy","enemy","monster","boss"};
  for(size_t pos=0;(pos=lower.find("actor_",pos))!=std::string::npos;pos+=6){
    if(pos>0&&std::isalpha(static_cast<unsigned char>(lower[pos-1])))continue;
    const size_t start=pos+6;
    if(start>=lower.size()||!(lower[start]>='a'&&lower[start]<='z'))continue;
    size_t end=start;
    while(end<lower.size()&&((lower[end]>='a'&&lower[end]<='z')||(lower[end]>='0'&&lower[end]<='9')))++end;
    if(end<start+3)continue;
    std::string code=lower.substr(start,end-start);
    size_t cut=code.size();
    while(cut>3&&std::isdigit(static_cast<unsigned char>(code[cut-1])))--cut;
    code.resize(cut);
    if(code.size()<3)continue;
    bool ignored=false;
    for(const auto tok:kActorIgnore){if(code==tok){ignored=true;break;}}
    if(!ignored)return code;
  }
  return {};
}

std::string IdentifyCharacter(void* animator,void* core,AnimatorRigs* group) {
  namespace R=FullResourceReload;
  if(group){
    if(!group->character.empty())return group->character;
    for(const auto& [id,rig]:group->packages){
      if(!rig.previewModelPath.empty()){
        if(auto name=PreviewFace::CharacterName(rig.previewModelPath);!name.empty())return group->character=name;
        if(auto name=EiemCharacterMods::Character(rig.previewModelPath);!name.empty())return group->character=name;
      }
    }
  }
  std::string nameFallback;
  void* rootGo=nullptr;
  if(api.componentTransform&&R::api.componentGo){
    void* startComponent=Alive(animator)?animator:GameFaceAnimation::CoreAnimator(core);
    if(startComponent){
      auto node=Call(api.componentTransform,startComponent);
      for(int depth=0;depth<16&&Alive(node);++depth){
        auto go=Call(R::api.componentGo,node);
        if(Alive(go)){
          rootGo=go;
          if(auto ui=R::liveUIModels.find(go);ui!=R::liveUIModels.end()&&ui->second.root.Get()==go){
            auto name=PreviewFace::CharacterName(ui->second.path);
            if(name.empty())name=EiemCharacterMods::Character(ui->second.path);
            if(!name.empty()){if(group)group->character=name;return name;}
          }
          if(auto clone=R::liveControlledClones.find(go);clone!=R::liveControlledClones.end()&&clone->second.root.Get()==go){
            if(auto name=EiemCharacterMods::Character(clone->second.path);!name.empty()){if(group)group->character=name;return name;}
          }
          if(auto mat=R::liveMaterialClones.find(go);mat!=R::liveMaterialClones.end()&&mat->second.root.Get()==go){
            if(auto name=EiemCharacterMods::Character(mat->second.path);!name.empty()){if(group)group->character=name;return name;}
          }
          if(nameFallback.empty()&&RuntimeShapes::api.name){
            if(auto parsed=CharacterFromObjectName(String(Call(RuntimeShapes::api.name,go)));!parsed.empty())
              nameFallback=std::move(parsed);
          }
        }
        if(!R::api.parent)break;
        node=Call(R::api.parent,node);
      }
    }
  }
  if(!nameFallback.empty()){if(group)group->character=nameFallback;return nameFallback;}
  if(group){
    for(const auto& [id,rig]:group->packages){
      auto owner=RuntimeControls::controlOwners.find(id);
      if(owner==RuntimeControls::controlOwners.end()||!owner->second)continue;
      for(const auto& [identity,ruleId]:owner->second->targetIndex){
        if(auto name=EiemCharacterMods::Character(identity.path);!name.empty())return group->character=name;
      }
    }
  }
  if(rootGo&&!R::liveParts.empty()&&R::api.goTransform&&R::api.isChild){
    for(const auto& [key,part]:R::liveParts){
      if(Alive(part.root.Get())&&R::RootContains(part.root.Get(),rootGo)){
        if(auto name=EiemCharacterMods::Character(part.path);!name.empty()){if(group)group->character=name;return name;}
      }
    }
  }
  return {};
}

std::map<std::string,void*> CollectNamedTransforms(void* gameObjectRoot) {
  namespace R=FullResourceReload;
  std::map<std::string,void*> targets;
  if(!Alive(gameObjectRoot)||!R::api.goTransform||!R::api.childCount||!R::api.getChild||!RuntimeShapes::api.name)return targets;
  auto rootTransform=Call(R::api.goTransform,gameObjectRoot);
  if(!Alive(rootTransform))return targets;
  // BFS keeps shallower primary skeleton transforms first and skips isolated __EFF_AnimationRig_*
  // companion subtrees so companion rigs never erase the host character's facial bones.
  std::vector<void*> queue;
  queue.reserve(512);
  queue.push_back(rootTransform);
  for(size_t head=0;head<queue.size()&&head<4096;++head){
    auto current=queue[head];
    if(!Alive(current))continue;
    auto rawName=String(Call(RuntimeShapes::api.name,current));
    if(head>0&&rawName.rfind("__EFF_AnimationRig_",0)==0)continue;
    if(!rawName.empty())targets.try_emplace(std::move(rawName),current);
    const auto count=Scalar<int>(R::api.childCount,current);
    for(int i=0;i<count&&queue.size()<4096;++i){
      void* args[]={&i};
      auto child=Call(R::api.getChild,current,args);
      if(Alive(child))queue.push_back(child);
    }
  }
  return targets;
}

GameFaceAnimation::FaceLayerState ComposeFaceLayers(
    const std::string& character,AnimatorRigs* group,const Rig* displayRig,const Clip* displayClip,
    const EiemAnimationSamples::Data* displayData,const Phase* displayPhase,void* animator,int frame,
    const ModFaceOwner* modFaceOwner=nullptr) {
  using namespace GameFaceAnimation;
  using Mode=EiemControlProgram::FaceRule::Mode;
  FaceLayerState state;
  if(RuntimeControls::panel.modsHidden||RuntimeControls::panel.stopping)return state;
  const auto sampleClip=[&](const Rig& rig,const Clip& clip,const EiemAnimationSamples::Data* data,const Phase& phase,bool checkSkeleton){
    const auto mode=clip.clipClock?Mode::Replace:Mode::Override;
    if(clip.clipClock&&(rig.nativePose||!clip.faceTracks.empty()))state.fullReplace=true;
    for(const auto& track:clip.faceTracks){
      if(checkSkeleton&&!rig.faceSkeletons.empty()&&!rig.faceSkeletons.count(track.skeleton))continue;
      const auto& samples=clip.FaceSamples(track,data);
      auto weight=EiemSampledAnimation::Sample(samples,phase.current);
      if(phase.blend>0)weight+=(EiemSampledAnimation::Sample(samples,phase.next)-weight)*phase.blend;
      if(std::isfinite(weight))state.SetControl(track.control,float(weight),mode,true);
    }
  };
  const bool suspendCg=RuntimeControls::SuspendForVideoCg();
  if(displayRig&&displayClip&&displayPhase&&!suspendCg)sampleClip(*displayRig,*displayClip,displayData,*displayPhase,true);
  std::vector<std::string> modPackages;
  if(group){
    Rig* selectedFaceRig=nullptr;
    const Clip* selectedFaceClip=nullptr;
    uint64_t activation=0;
    for(auto& [id,rig]:group->packages){
      modPackages.push_back(id);
      if(suspendCg)continue;
      auto player=RuntimeControls::animations.find(id);
      if(player==RuntimeControls::animations.end()||player->second.faceClip.empty())continue;
      if(rig.controlRevision!=RuntimeControls::revision){
        rig.controls=nullptr;
        rig.controlRevision=RuntimeControls::revision;
        if(RuntimeControls::controlGraph)for(const auto& package:*RuntimeControls::controlGraph)
          if(package.id==rig.package){rig.controls=&package;break;}
      }
      if(!rig.controls)continue;
      auto row=rig.controls->shapeAnimations.find(player->second.faceClip);
      if(row==rig.controls->shapeAnimations.end()||!row->second.SamplesActive())continue;
      if(displayRig==&rig&&displayClip==&row->second)continue;
      const auto order=player->second.clips.at(row->first).activation;
      if(!selectedFaceRig||order>activation){selectedFaceRig=&rig;selectedFaceClip=&row->second;activation=order;}
    }
    if(!suspendCg&&selectedFaceRig&&selectedFaceClip){
      auto& player=RuntimeControls::animations.at(selectedFaceRig->package);
      const auto& playback=player.clips.at(selectedFaceClip->id);
      std::optional<Phase> phase;
      if(!selectedFaceClip->gameClock)phase=Phase{playback.time/selectedFaceClip->duration,0,0};
      else if(!playback.paused&&Alive(animator))phase=ReadPhase(animator);
      if(phase)sampleClip(*selectedFaceRig,*selectedFaceClip,player.Samples(*selectedFaceClip),*phase,true);
    }
  }
  if(!modFaceOwner&&animator&&!modFaceOwners.empty()){
    if(auto mfIt=modFaceOwners.find(animator);mfIt!=modFaceOwners.end())modFaceOwner=&mfIt->second;
  }
  if(modFaceOwner){
    for(const auto& [id,_]:modFaceOwner->packages){
      if(std::find(modPackages.begin(),modPackages.end(),id)==modPackages.end())
        modPackages.push_back(id);
    }
  }
  const auto directives=RuntimeControls::CollectFaceDirectives(character,modPackages);
  for(const auto& directive:directives){
    if(directive.rule->kind==EiemControlProgram::FaceRule::Kind::Control){
      state.SetControl(directive.rule->control,float(directive.weight),directive.rule->mode);
    }else{
      presets.Evaluate(directive.rule->expression,float(directive.weight),frame,state,directive.rule->mode);
    }
  }
  return state;
}

// Shared SkeletalMorph facial animation binder + evaluator reused by both
// single-actor display rigs and multi-actor Stage slots.
template<class CollectExcluded>
bool ApplyClipFaceDirect(GameFaceAnimation::DynamicDirectFacePose& facePose,
                         Ref& faceAvatar,std::string& faceCode,
                         const std::string& charCode,
                         const std::map<std::string,Ref>& exactBones,
                         const CollectExcluded& collectExcluded,
                         const Clip& clip,const EiemAnimationSamples::Data* data,
                         double phase,int frame,
                         const char* logPrefix,const std::string& logMod,const std::string& logSlot) {
  if(clip.faceTracks.empty()||charCode.empty()||exactBones.empty()||
     !GameFaceAnimation::directFaceApi.boneNames)return false;
  void* avatar=PreviewFace::DataByCharacter(charCode,frame);
  if(!avatar)return false;
  if(faceAvatar.Get()!=avatar||faceCode!=charCode||facePose.bones.empty()||
     facePose.boundExcludeClipId!=clip.id||facePose.boundExcludeControlRev!=RuntimeControls::revision){
    if(!facePose.dirtyBones.empty())facePose.Restore(nullptr);
    std::map<std::string,void*> targets;
    for(const auto& [name,ref]:exactBones)
      if(auto tr=ref.Get();Alive(tr))targets.emplace(name,tr);
    std::set<void*> excluded;
    collectExcluded(excluded);
    facePose.BuildForNamedTargets(avatar,targets,excluded,{},true);
    facePose.boundExcludeClipId=clip.id;
    facePose.boundExcludeControlRev=RuntimeControls::revision;
    faceAvatar=Ref::Make(avatar,true);
    faceCode=charCode;
    if(logPrefix)
      Log("[%s] mod=%s slot=%s code=%s controls=%zu bones=%zu",
          logPrefix,logMod.c_str(),logSlot.c_str(),charCode.c_str(),
          facePose.controls.size(),facePose.bones.size());
  }
  if(facePose.bones.empty())return false;
  facePose.ApplyDirectClip(clip,data,phase,RuntimeControls::revision);
  return true;
}

bool ApplyClipFaceDirectBox(GameFaceAnimation::DirectFacePoseBox& facePose,
                            Ref& faceAvatar,std::string& faceCode,
                            const std::string& charCode,
                            const std::map<std::string,Ref>& exactBones,
                            void (*collectExcluded)(void* ctx,std::set<void*>& out),void* ctx,
                            const Clip& clip,const EiemAnimationSamples::Data* data,
                            double phase,int frame,
                            const char* logPrefix,const std::string& logMod,const std::string& logSlot) {
  if(!facePose.impl)facePose.impl=std::make_shared<GameFaceAnimation::DynamicDirectFacePose>();
  return ApplyClipFaceDirect(*facePose.impl,faceAvatar,faceCode,charCode,exactBones,
                             [&](std::set<void*>& out){if(collectExcluded)collectExcluded(ctx,out);},
                             clip,data,phase,frame,logPrefix,logMod,logSlot);
}

void ApplyDisplay(Rig& rig,const Clip& clip,const EiemAnimationSamples::Data* data,const Phase& phase,
                  int frame,const Ref& nativeFaceCore,AnimatorRigs* group=nullptr) {
  auto animator=rig.animator.Get();
  if(AnimPipeline::ActorBinder::IsOwnedByHigherPriority(animator,AnimPipeline::ActorRole::SingleActorLive)){
    ClearDisplay(rig);return;
  }
  const auto character=IdentifyCharacter(animator,nativeFaceCore.Get(),group);
  const auto faceState=ComposeFaceLayers(character,group,&rig,&clip,data,&phase,animator,frame);
  const bool needBody=rig.nativePose;
  const bool replaceBody=clip.clipClock&&needBody;
  const bool replaceFace=faceState.fullReplace||(clip.clipClock&&(needBody||!clip.faceTracks.empty()));
  const bool needFace=faceState.HasWork()||replaceFace;
  void* core=nullptr;
  void* avatar=nullptr;
  if(needFace&&GameFaceAnimation::directFaceApi.complete)try {
    auto faceCore=nativeFaceCore.Get();
    if(GameFaceAnimation::CoreReady(faceCore)){
      avatar=GameFaceAnimation::ReadReference(faceCore,GameFaceAnimation::api.avatar);
      if(avatar)core=faceCore;
    }
    if(!core)avatar=PreviewFace::Data(rig,frame);
    if(!core&&!avatar&&!character.empty())avatar=PreviewFace::DataByCharacter(character,frame);
  }catch(const std::exception& error){Log("[GAME-FACE-GAP] resolve display Avatar=%s",error.what());}
  const bool needShape=rig.shapeActive&&std::any_of(rig.shapes.begin(),rig.shapes.end(),[&](const auto& row){
    return std::any_of(row.second.channels.begin(),row.second.channels.end(),[&](const auto& channel){
      return channel.second.sourceConsumers&&clip.tracks.count(channel.second.variable);
    });
  });
  if(!needBody&&!avatar&&!needShape){ClearDisplay(rig);return;}
  if(rig.display&&!rig.display->ReadyOrPrepared())ClearDisplay(rig);

  AnimPipeline::DisplayActorConfig cfg;
  cfg.role = AnimPipeline::ActorRole::SingleActorLive;
  cfg.usesDisplayPose = true;
  cfg.replaceBody = replaceBody;
  cfg.stageActive = false;
  cfg.forceOffscreen = true;
  cfg.applyStageClothOverride = replaceBody;
  cfg.holdBeyondExternally = replaceBody;
  cfg.clothEnabled = needBody;

  if(!rig.display){
    std::map<void*,const TransformSample*> extraRest;
    if(replaceBody)for(const auto& [key,bone]:rig.bones)
      if(bone.source&&bone.bindPose)extraRest.try_emplace(bone.transform.Get(),&*bone.bindPose);
    auto boundDisp = AnimPipeline::ActorBinder::PrepareDisplay(rig.owner.Get(), animator, cfg, core, &extraRest);
    Require(boundDisp.display != nullptr, "display Animator owner retired or has no remappable skin palettes");
    rig.displayKeyed.clear();
    for(const auto& [track,bone]:rig.plan)if(bone->source){
      auto source=bone->transform.Get();
      if(boundDisp.display->Target(source))rig.displayKeyed.insert(source);
    }
    Require(!needBody||!rig.displayKeyed.empty(),"animation has no display bones on a matched skin palette");
    rig.display = std::move(boundDisp.display);
    rig.savedOffscreen = std::move(boundDisp.savedOffscreen);
  }
  if(rig.displayAvatar.Get()!=avatar||rig.displayUsesFaceCore!=bool(core)){
    using namespace GameFaceAnimation;
    rig.displayFace={};
    rig.displayAvatar=Ref::Make(avatar,true);
    rig.displayUsesFaceCore=core!=nullptr;
    if(avatar)try{
      DynamicDirectFacePose face;
      if(core)face.BuildForCore(core,avatar,rig.displayKeyed,
                                [&](void* source){return rig.display->Target(source);});
      else PreviewFace::Build(face,rig,avatar);
      rig.displayFace=std::move(face);
    }catch(const std::exception& error){
      Log("[GAME-ANIMATION-DISPLAY-GAP] bind face=%s",error.what());
    }
  }else if(core&&!rig.displayFace.bones.empty())try{Call(GameFaceAnimation::directFaceApi.complete,core);}
  catch(const std::exception& error){rig.displayFace={};Log("[GAME-ANIMATION-DISPLAY-GAP] sample face=%s",error.what());}

  // Pass 1: Unkeyed copy (partial overlay) or cloth bone reset + clip tracks
  if(!replaceBody)rig.display->CopyUnkeyed(rig.displayKeyed,ReadPose);
  else {
    for(const auto& [source,chains]:rig.displayClothBones){
      const auto& node=rig.display->nodes.at(source);
      if(node.source.Get()==source&&Alive(source)&&Alive(node.display.Get()))
        RuntimeBones::Write(node.display.Get(),ReadPose(source));
    }
  }
  // BuildPlan inserts null tracks for bind-pose ancestors. They supply
  // input via CaptureClothInputSnapshot, but do not own moving bones.
  std::set<void*> effectiveKeyed;
  for(const auto& [track,bone]:rig.plan)if(bone->source){
    auto source=bone->transform.Get();
    auto target=rig.display->Target(source);
    if(!target)continue;
    RuntimeBones::Write(target,SamplePose(clip,track,*bone,data,phase));
    if(track)effectiveKeyed.insert(source);
  }

  // Passes 3 + 4 + 5 + 7a via CanonicalPosePipeline (SyncPassiveAuthorSources -> ApplyLiveToDisplay
  // -> SyncDisplayClothBinding -> GlobalBonePoses::ApplyToDisplay -> CaptureClothInputSnapshot
  // -> FaceCompositor -> WriteLocalPosRot displaySolved + ClampDisplayPostCloth + deferred Publish!)
  struct FaceCtx {
    Rig* rig;
    void* avatar;
    void* core;
    const GameFaceAnimation::FaceLayerState* faceState;
    bool replaceBody;
  } faceCtx{&rig, avatar, core, &faceState, replaceBody};
  AnimPipeline::FaceCallback faceCb{[](void* p) {
    auto* c = static_cast<FaceCtx*>(p);
    if(c->avatar&&!c->rig->displayFace.bones.empty()){
      if(c->faceState->HasWork())try{
        const bool stable=c->replaceBody&&c->faceState->entries.empty();
        c->rig->displayFace.Apply(c->core,*c->faceState,true,stable,c->replaceBody);
      }catch(const std::exception& error){c->rig->displayFace={};Log("[GAME-ANIMATION-DISPLAY-GAP] apply face=%s",error.what());}
      else if(c->replaceBody&&!c->rig->displayFace.dirtyBones.empty()){
        c->rig->displayFace.RestoreDisplayRest();
      }
    }
  }, &faceCtx};

  void* clothOwner = Alive(rig.previewModelRoot.Get()) ? rig.previewModelRoot.Get() : rig.owner.Get();
  const bool first = AnimPipeline::CanonicalPosePipeline::FinishDisplayPoseFrame(
      clothOwner, animator, *rig.display, cfg, effectiveKeyed,
      rig.cloth, rig.clothBound, rig.lastClothKeyedSources,
      rig.displayClothBones, rig.displayClothOutputs,
      rig.lastSourcePoses, rig.displaySolved, faceCb);
  if(first)Log("[GAME-ANIMATION-DISPLAY] package=%s clip=%s skins=%zu bones=%zu facialBones=%zu",
               rig.package.c_str(),clip.id.c_str(),rig.display->palettes.size(),rig.displayKeyed.size(),rig.displayFace.bones.size());
}

uint64_t seenControlsSwapRevision=~uint64_t(0);

void OnControlsSwapped() noexcept {
  seenControlsSwapRevision=RuntimeControls::revision;
  const bool hiding=RuntimeControls::panel.modsHidden||RuntimeControls::panel.stopping;
  for(auto& [animator,group]:rigs){
    bool clearedAny=false;
    for(auto& [pkg,rig]:group.packages){
      const bool removed=hiding||!RuntimeControls::animations.count(pkg)||
                         RuntimeControls::disabledAppearanceMods.count(pkg)!=0;
      if(removed){
        if(rig.display)ClearDisplay(rig);
        ReleaseSkinBounds(rig);
        if(rig.facePose.core.Get()){
          try{rig.facePose.Restore();}catch(...){}
        }
        for(auto& [bk,b]:rig.bones)RestoreBoneSafely(b);
        for(auto& [rk,sh]:rig.shapes)RestoreShapes(sh);
        for(auto& c:rig.cloth)RestoreCloth(c);
        UpdateCompanions(rig,false);
        if(Alive(rig.owner.Get()))PreviewAnimationEffects::ClearEffectsForRoot(rig.owner.Get());
        rig.lastFrame=-1;
        clearedAny=true;
      }
      rig.controls=nullptr;
      rig.clip=nullptr;
      rig.faceClip=nullptr;
      rig.plan.clear();
      rig.planDirty=true;
      rig.faceDirty=true;
      rig.controlRevision=~uint64_t(0);
    }
    if(clearedAny||hiding)RestoreNativeAnimator(group);
    group.active=nullptr;
    group.face=nullptr;
  }
}

inline void EnsureControlsCurrent() noexcept {
  if(seenControlsSwapRevision!=RuntimeControls::revision)OnControlsSwapped();
}

inline bool IsRigRootActive(void* ownerGo) noexcept {
  if(!Alive(ownerGo))return false;
  return RuntimeShapes::ActiveInHierarchy(ownerGo);
}

void Apply(Rig& rig,AnimatorRigs& group,Stage stage) noexcept {
  try {
    EnsureControlsCurrent();
    auto animPtr=group.animator.Get();
    if(!Entry::active.load(std::memory_order_relaxed)||
       RuntimeControls::panel.modsHidden||
       RuntimeControls::panel.stopping||
       RuntimeControls::SuspendForVideoCg()||
       RuntimeStage::IsInLoadingOrTransition()||
       RuntimeStage::IsAnimatorSpawned(animPtr)||
       RuntimeStage::OwnsLiveAnimator(animPtr)||
       !IsRigRootActive(rig.owner.Get())){
      if(rig.display)ClearDisplay(rig);
      ReleaseSkinBounds(rig);
      RestoreNativeAnimator(group);
      for(auto& [bk,b]:rig.bones)RestoreBoneSafely(b);
      for(auto& [rk,sh]:rig.shapes)RestoreShapes(sh);
      for(auto& c:rig.cloth)RestoreCloth(c);
      UpdateCompanions(rig,false);
      rig.lastFrame=-1;
      return;
    }
    auto player=RuntimeControls::animations.find(rig.package);
    const auto* clip=player==RuntimeControls::animations.end()?nullptr:Selected(rig,player->second);
    const bool displayClip=UsesDisplay(clip);
    if(displayClip){
      const bool clothBound=rig.clothBound;
      RefreshPreviewPath(rig);
      if(clothBound&&!rig.clothBound)rig.planDirty=true;
    }
    const bool authorOnly=RuntimeControls::SuspendForVideoCg()||(displayClip?!DisplayPose::enabled:false);
    if(rig.planDirty||rig.clip!=clip||rig.authorOnly!=authorOnly)BuildPlan(rig,clip);
    if(!clip||(rig.plan.empty()&&!rig.shapeActive&&(!rig.displayMode||rig.faceSkeletons.empty()))||rig.failed){
      RestoreNativeAnimator(group);return;
    }
    const bool display=rig.displayMode&&!rig.authorOnly;
    if(display&&(stage==Stage::Ik||stage==Stage::Graph))return;
    if(stage==Stage::Ik&&!rig.nativePose)return;
    const auto frame=RuntimeShapes::CurrentFrame();
    const bool replacePose=clip->clipClock&&rig.nativePose&&!rig.displayMode;
    // Retain rig.displaySolved across frames until next cloth publish (eliminates 1-frame snap when cloth is throttled).
    const bool firstSample=rig.lastFrame!=frame;
    if(!firstSample&&!(replacePose&&stage==Stage::Graph)&&!(display&&stage==Stage::Tail))return;
    auto animator=rig.animator.Get();
    if(!Alive(animator)){ClearDisplay(rig);ReleaseSkinBounds(rig);return;}
    if(replacePose)SuspendNativeAnimator(group,animator);
    else RestoreNativeAnimator(group);
    if(rig.nativePose&&!display&&!replacePose&&stage!=Stage::Ik&&HasActiveSolver(group))return;
    const auto& playback=player->second.clips.at(clip->id);
    // Cloth can run before the frame input/clock tick. Keep the phase used
    // for the companion pose so the head and body render at the same time.
    if(firstSample||!display){
      if(clip->clipClock)rig.phase=Phase{playback.time/clip->duration,0,0};
      else if(!playback.paused)rig.phase=ReadPhase(animator);
    }
    if(!rig.phase){
      if(rig.display)ClearDisplay(rig);
      return;
    }
    const auto* data=player->second.Samples(*clip);
    const auto& phase=*rig.phase;
    if(firstSample||!display)for(const auto& [track,bone]:rig.plan) {
      if(display&&bone->source)continue;
      // The companion pose is already the cloth input for this frame.
      if(!bone->source&&!firstSample)continue;
      auto transform=bone->transform.Get();
      if(!Alive(transform))continue;
      const auto pose=SamplePose(*clip,track,*bone,data,phase);
      const auto current=ReadPose(transform);
      for(size_t i=0;i<current.size();++i)
        if(!bone->written||current[i]!=bone->applied[i])bone->before[i]=current[i];
      bone->applied=pose;
      bone->written=true;
      RuntimeBones::Write(transform,pose);
    }
    if(display&&(stage==Stage::Tail||(stage==Stage::Cloth&&clip->clipClock&&rig.display&&rig.display->Current()))){
      if(rig.lastDisplayFrame!=frame){
        ApplyDisplay(rig,*clip,data,phase,frame,group.displayFaceCore,&group);
        rig.lastDisplayFrame=frame;
      }
      if(stage==Stage::Tail){
        PreviewAnimationEffects::Update(rig);
        NativeSpecialIdle::Update(rig);
      }
    }
    if(rig.shapeActive)ApplyShapes(rig,*clip,data,phase,stage==Stage::Tail);
    if((!display||stage==Stage::Tail)&&rig.visibilityRevision!=RuntimeControls::StateRevision(rig.package))
      UpdateCompanions(rig,clip->clipClock);
    if(!rig.authorOnly&&!display)BindSkinBounds(rig,animator);
    rig.lastFrame=frame;
  } catch(const std::exception& error) {
    ClearDisplay(rig);
    ReleaseSkinBounds(rig);
    for(auto& row:rig.shapes)RestoreShapes(row.second);
    for(auto& row:rig.bones)RestoreBoneSafely(row.second);
    for(auto& chain:rig.cloth)RestoreCloth(chain);
    try{UpdateCompanions(rig,false);}
    catch(const std::exception& failure){Log("[GAME-ANIMATION-GAP] hide companions=%s",failure.what());}
    rig.failed=true;
    RestoreNativeAnimator(group);
    Log("[GAME-ANIMATION-GAP] package=%s reason=%s",rig.package.c_str(),error.what());
  }
}

void YieldToGame() noexcept {
  EnsureControlsCurrent();
  for(auto& [animator,group]:rigs){
    for(auto& [pkg,rig]:group.packages){
      if(rig.previewEffectsSuppressed)PreviewAnimationEffects::Restore(rig);
      if(rig.display)ClearDisplay(rig);
    }
    if(auto face=std::exchange(group.face,nullptr)){
      face->facePose.Restore();
      face->faceDirty=true;
      face->facePhase.reset();
      face->faceClip=nullptr;
    }
    if(auto rig=group.active;rig&&!rig->displayMode){
      ReleaseSkinBounds(*rig);
      for(auto& [renderer,target]:rig->shapes)for(auto& [index,shape]:target.channels)
        if(OwnsShape(renderer,index,true))RestoreShape(target,index,shape);
      for(auto& row:rig->bones)if(row.second.source)RestoreBoneSafely(row.second);
      for(auto& chain:rig->cloth)RestoreCloth(chain);
      const bool clipIsClock=rig->controlRevision==RuntimeControls::revision&&rig->clip&&rig->clip->clipClock;
      try{UpdateCompanions(*rig,clipIsClock);}
      catch(const std::exception& error){Log("[GAME-ANIMATION-GAP] refresh companions=%s",error.what());}
      rig->planDirty=true;
    }
    RestoreNativeAnimator(group);
  }
}

void ReleaseDisplayForAnimator(void* animator) noexcept {
  if(!animator)return;
  auto found=rigs.find(animator);
  if(found==rigs.end())return;
  auto& group=found->second;
  for(auto& [pkg,rig]:group.packages){
    if(rig.display)ClearDisplay(rig);
  }
  RestoreNativeAnimator(group);
}

Rig* DispatchAnimation(AnimatorRigs& group,Stage stage) noexcept {
  EnsureControlsCurrent();
  if(!Entry::active.load(std::memory_order_relaxed)||
     RuntimeControls::SuspendForVideoCg()||
     RuntimeStage::IsInLoadingOrTransition()){
    for(auto& [pkg,rig]:group.packages)if(rig.display)ClearDisplay(rig);
    RestoreNativeAnimator(group);
    return nullptr;
  }
  try {
    auto active=SelectActive(group);
    if(active)Apply(*active,group,stage);
    else RestoreNativeAnimator(group);
    return active;
  } catch(const std::exception& error) {
    if(group.active)ReleaseSkinBounds(*group.active);
    RestoreNativeAnimator(group);
    Log("[GAME-ANIMATION-GAP] dispatch=%s",error.what());
    return nullptr;
  }
}

bool OnMainThread() noexcept {
  return RuntimeShapes::enabled&&UnityApi::OnMainThreadFast();
}

Rig* ReplacingDisplay(void* animator) {
  if(!OnMainThread()||!DisplayPose::enabled||RuntimeControls::SuspendForVideoCg()||
     RuntimeControls::panel.modsHidden||RuntimeControls::panel.stopping)return nullptr;
  const auto group=rigs.find(animator);
  if(group==rigs.end()||group->second.animator.Get()!=animator)return nullptr;
  auto* rig=group->second.active;
  if(!rig||rig->controlRevision!=RuntimeControls::revision||!rig->controls||!rig->clip||
     rig->failed||!rig->nativePose||!rig->displayMode||!rig->display||!rig->clip->clipClock)return nullptr;
  const auto player=RuntimeControls::animations.find(rig->package);
  return player!=RuntimeControls::animations.end()&&player->second.gameClip==rig->clip->id?rig:nullptr;
}

namespace PreviewAnimationEffects {
// On Win64 this value type is passed through a pointer to the caller's copy.
using StateEnter=void(*)(void*,void*,void*,int,void*);
using AnimationEvent=void(*)(void*,void*,void*,void*,void*);
StateEnter originalEnter=nullptr;
AnimationEvent originalEvent=nullptr;
Dispatch originalLoadDeco=nullptr;
Dispatch originalLoadPotential=nullptr;
void *modelAnimator=nullptr,*helperField=nullptr,*clearEffects=nullptr;
void *decoField=nullptr,*decoItems=nullptr,*decoSize=nullptr,*decoCurve=nullptr,*decoRoot=nullptr;
void *decoAnimator=nullptr,*decoHelper=nullptr;
void *potentialField=nullptr,*potentialItems=nullptr,*potentialSize=nullptr;
void *setForceOff=nullptr,*getSpeed=nullptr,*setSpeed=nullptr;
Ref modelType,helperType;
std::map<void*,Rig*> decoOwners;

bool Suppressed(void* animator) {
  if(rigs.empty()&&decoOwners.empty()&&!RuntimeStage::HasLiveAnimators())return false;
  if(OnMainThread()&&RuntimeStage::OwnsLiveAnimator(animator))return true;
  const auto rig=ReplacingDisplay(animator);
  if(rig){
    if(rig->previewEffectsModel.Get())return true;
    const auto owner=rig->owner.Get();
    const auto ui=FullResourceReload::liveUIModels.find(owner);
    return ui!=FullResourceReload::liveUIModels.end()&&ui->second.root.Get()==owner;
  }
  if(!OnMainThread())return false;
  auto found=decoOwners.find(animator);
  if(found==decoOwners.end())return false;
  auto owner=found->second;
  if(ReplacingDisplay(owner->animator.Get())!=owner)return false;
  auto deco=owner->previewDecoAnimators.find(animator);
  return deco!=owner->previewDecoAnimators.end()&&deco->second.Get()==animator;
}

void ForceOff(void* renderer,unsigned char value) {
  void* args[]={&value};
  Call(setForceOff,renderer,args);
}

void SetSpeed(void* animator,float value) {
  void* args[]={&value};
  Call(setSpeed,animator,args);
}

void PauseAnimator(Rig& rig,void* animator) {
  if(!getSpeed||!setSpeed||!Alive(animator))return;
  const auto speed=Scalar<float>(getSpeed,animator);
  if(!std::isfinite(speed)||speed==0.f)return;
  rig.pausedPreviewAnimators.insert_or_assign(animator,std::make_pair(Ref::Make(animator,true),speed));
  SetSpeed(animator,0.f);
}

void ForgetDeco(Rig& rig) noexcept {
  for(const auto& [animator,ref]:rig.previewDecoAnimators)
    if(auto it=decoOwners.find(animator);it!=decoOwners.end()&&it->second==&rig)decoOwners.erase(it);
  rig.previewDecoAnimators.clear();
}

void Restore(Rig& rig) noexcept {
  rig.previewEffectsSuppressed=false;
  rig.previewOwnerRevision=~uint64_t(0);
  rig.previewEffectsModel={};
  ForgetDeco(rig);
  for(const auto& [animator,entry]:rig.pausedPreviewAnimators)try {
    if(entry.first.Get()==animator&&Alive(animator)&&Scalar<float>(getSpeed,animator)==0.f)
      SetSpeed(animator,entry.second);
  }catch(const std::exception& error){Log("[GAME-ANIMATION-EFFECT-GAP] restore preview Animator=%s",error.what());}
  rig.pausedPreviewAnimators.clear();
  for(const auto& [renderer,ref]:rig.hiddenPreviewProps)try {
    if(ref.Get()==renderer&&Alive(renderer)&&Scalar<unsigned char>(RuntimeShapes::api.forceRenderingOff,renderer))
      ForceOff(renderer,0);
  }catch(const std::exception& error){Log("[GAME-ANIMATION-EFFECT-GAP] restore preview prop=%s",error.what());}
  rig.hiddenPreviewProps.clear();
}

std::vector<void*> ListItems(void* model,void* field,void* items,void* size) {
  auto list=Ref::Make(GameFaceAnimation::ReadReference(model,field),false);
  if(!list.Get())return {};
  int count=0;
  il2cpp_field_get_value(list.Get(),size,&count);
  if(count<=0)return {};
  auto array=Ref::Make(GameFaceAnimation::ReadReference(list.Get(),items),false);
  auto values=FullResourceReload::ReferenceArray(array.Get());
  Require(size_t(count)<=values.size(),"preview list exceeds its backing array");
  values.resize(size_t(count));
  return values;
}

void HideRenderer(Rig& rig,void* renderer) {
  if(!Alive(renderer)||Scalar<unsigned char>(RuntimeShapes::api.forceRenderingOff,renderer))return;
  rig.hiddenPreviewProps.insert_or_assign(renderer,Ref::Make(renderer,true));
  ForceOff(renderer,1);
}

void HideDeco(Rig& rig,void* model) {
  using GameFaceAnimation::ReadReference;
  if(!setForceOff||!decoField)return;
  ForgetDeco(rig);
  for(auto item:ListItems(model,decoField,decoItems,decoSize)){
    if(!item)continue;
    int curve=0;
    il2cpp_field_get_value(item,decoCurve,&curve);
    auto animator=decoAnimator?ReadReference(item,decoAnimator):nullptr;
    const bool animated=animator!=rig.animator.Get()&&Alive(animator);
    if(!curve&&!animated)continue;
    const auto root=ReadReference(item,decoRoot);
    if(!Alive(root))continue;
    if(animated){
      rig.previewDecoAnimators.emplace(animator,Ref::Make(animator,true));
      decoOwners.insert_or_assign(animator,&rig);
      PauseAnimator(rig,animator);
    }
    for(const auto& ref:FullResourceReload::Components(root))HideRenderer(rig,ref.Get());
    if(decoHelper&&clearEffects){
      auto effectHelper=Ref::Make(ReadReference(item,decoHelper),false);
      if(Alive(effectHelper.Get()))Call(clearEffects,effectHelper.Get());
    }
  }
}

void HidePotential(Rig& rig,void* model) {
  if(!setForceOff||!potentialField)return;
  for(auto renderer:ListItems(model,potentialField,potentialItems,potentialSize))HideRenderer(rig,renderer);
}

Rig* ModelRig(void* model) {
  if(!OnMainThread()||rigs.empty())return nullptr;
  auto rig=ReplacingDisplay(GameFaceAnimation::ReadReference(model,modelAnimator));
  return rig&&rig->previewEffectsModel.Get()==model?rig:nullptr;
}

void LoadDeco(void* model,void* info) {
  originalLoadDeco(model,info);
  try {
    if(auto rig=ModelRig(model))HideDeco(*rig,model);
  }catch(const std::exception& error){Log("[GAME-ANIMATION-EFFECT-GAP] load preview prop=%s",error.what());}
}

void LoadPotential(void* model,void* info) {
  originalLoadPotential(model,info);
  try {
    if(auto rig=ModelRig(model))HidePotential(*rig,model);
  }catch(const std::exception& error){Log("[GAME-ANIMATION-EFFECT-GAP] load preview VFX=%s",error.what());}
}

void Enter(void* self,void* animator,void* state,int layer,void* info) {
  if(!Suppressed(animator)){originalEnter(self,animator,state,layer,info);return;}
  static bool reported=false;
  if(!reported&&settings.DetailedDiagnostics()&&!std::exchange(reported,true))
    Log("[GAME-ANIMATION-EFFECT] suppressed preview state effect animator=%p",animator);
}

void Event(void* self,void* event,void* animator,void* object,void* info) {
  if(!Suppressed(animator)){originalEvent(self,event,animator,object,info);return;}
  static bool reported=false;
  if(!reported&&settings.DetailedDiagnostics()&&!std::exchange(reported,true))
    Log("[GAME-ANIMATION-EFFECT] suppressed preview event effect animator=%p",animator);
}

void Update(Rig& rig) noexcept {
  auto animator=rig.animator.Get();
  if(ReplacingDisplay(animator)!=&rig){if(rig.previewEffectsSuppressed)Restore(rig);return;}
  try {
    if(rig.previewEffectsSuppressed){
      PauseAnimator(rig,animator);
      for(const auto& [deco,ref]:rig.previewDecoAnimators)if(ref.Get()==deco)PauseAnimator(rig,deco);
      return;
    }
    if(!modelType.Get()||!modelAnimator||rig.previewOwnerRevision==FullResourceReload::ownerRevision)return;
    rig.previewOwnerRevision=FullResourceReload::ownerRevision;
    auto model=Ref::Make(ParentComponent(animator,modelType.Get()),false);
    using GameFaceAnimation::ReadReference;
    if(!Alive(model.Get())||ReadReference(model.Get(),modelAnimator)!=animator)return;
    rig.previewEffectsModel=Ref::Make(model.Get(),true);
    rig.previewEffectsSuppressed=true;
    PauseAnimator(rig,animator);
    HideDeco(rig,model.Get());
    HidePotential(rig,model.Get());
    auto helper=clearEffects?Ref::Make(ReadReference(model.Get(),helperField),false):Ref{};
    if(Alive(helper.Get())){
      Call(clearEffects,helper.Get());
    }
    Log("[GAME-ANIMATION-EFFECT] preview display animator=%p props=%zu effects=%d paused=%zu",
        animator,rig.hiddenPreviewProps.size(),int(Alive(helper.Get())),rig.pausedPreviewAnimators.size());
  }catch(const std::exception& error){Log("[GAME-ANIMATION-EFFECT-GAP] preview cleanup=%s",error.what());}
}

void Install(void** assemblies,size_t count) {
  auto behaviour=FindClass("Beyond.Gameplay","AnimatorBehaviourPlayEffect",assemblies,count);
  auto handler=FindClass("Beyond.Gameplay.View.Animation","PlayEffectHandler",assemblies,count);
  auto state=FindClass("UnityEngine","AnimatorStateInfo",assemblies,count);
  uint32_t alignment=0;
  if(state&&il2cpp_class_value_size&&il2cpp_class_value_size(state,&alignment)>8)
    Entry::Install(behaviour,"OnStateEnter",{"UnityEngine.Animator","UnityEngine.AnimatorStateInfo","System.Int32"},
                   "System.Void",false,(void*)Enter,(void**)&originalEnter);
  auto eventSignature=Exact(handler,"OnFastAnimationEvent",
      {"UnityEngine.FastAnimationEvent&","UnityEngine.Animator","Beyond.Gameplay.Core.ObjectMono"},"System.Void",false);
  auto eventType=FindClass("UnityEngine","FastAnimationEvent",assemblies,count);
  if(!eventSignature&&eventType&&il2cpp_class_value_size&&il2cpp_class_value_size(eventType,&alignment)>8)
    eventSignature=Exact(handler,"OnFastAnimationEvent",
        {"UnityEngine.FastAnimationEvent","UnityEngine.Animator","Beyond.Gameplay.Core.ObjectMono"},"System.Void",false);
  if(eventSignature)
    Entry::InstallAddress(Address(eventSignature),"PlayEffectHandler.OnFastAnimationEvent",(void*)Event,(void**)&originalEvent);
  auto model=FindClass("Beyond.Gameplay.View","CharUIModelMono",assemblies,count);
  try {
    if(model){
      modelAnimator=FullResourceReload::Field(model,"m_animator","UnityEngine.Animator");
      modelType=FullResourceReload::Type(model);
      auto animator=FindClass("UnityEngine","Animator",assemblies,count);
      getSpeed=Exact(animator,"get_speed",{},"System.Single",false);
      setSpeed=Exact(animator,"set_speed",{"System.Single"},"System.Void",false);
    }
    auto helper=FindClass("Beyond.Gameplay","AnimatorBehaviourPlayEffectHelper",assemblies,count);
    if(helper){
      helperType=FullResourceReload::Type(helper);
      clearEffects=Exact(helper,"ClearAllEffects",{},"System.Void",false);
    }
    if(originalEnter&&model&&helper){
      helperField=FullResourceReload::Field(model,"animatorPlayEffectHelper","Beyond.Gameplay.AnimatorBehaviourPlayEffectHelper");
    }
  }catch(const std::exception& error){Log("[GAME-ANIMATION-EFFECT-GAP] preview metadata=%s",error.what());}
  try {
    using FullResourceReload::Field;
    if(modelAnimator&&RuntimeShapes::api.forceRenderingOff&&FullResourceReload::api.components&&
       FullResourceReload::rendererType.Get()){
      auto listField=Field(model,"decoItems",nullptr);
      auto list=il2cpp_class_from_type(il2cpp_field_get_type(listField));
      decoItems=Field(list,"_items",nullptr);
      decoSize=Field(list,"_size","System.Int32");
      auto array=il2cpp_class_from_type(il2cpp_field_get_type(decoItems));
      auto element=il2cpp_class_get_element_class(array);
      Require(element&&il2cpp_class_get_name(element)&&!std::strcmp(il2cpp_class_get_name(element),"DecoItemBundle")&&
              !FullResourceReload::InheritsClass(element,"System","ValueType"),"preview decoration element type differs");
      decoCurve=Field(element,"hideCurveHash","System.Int32");
      decoRoot=Field(element,"decoItem","UnityEngine.GameObject");
      decoAnimator=Field(element,"animator","UnityEngine.Animator");
      decoHelper=Field(element,"animatorPlayEffectHelper","Beyond.Gameplay.AnimatorBehaviourPlayEffectHelper");
      setForceOff=Exact(FindClass("UnityEngine","Renderer",assemblies,count),
                       "set_forceRenderingOff",{"System.Boolean"},"System.Void",false);
      if(setForceOff){
        decoField=listField;
        Entry::Install(model,"LoadDecoItems",{},"System.Void",false,(void*)LoadDeco,(void**)&originalLoadDeco);
      }
    }
  }catch(const std::exception& error){Log("[GAME-ANIMATION-EFFECT-GAP] preview decoration metadata=%s",error.what());}
  try {
    using FullResourceReload::Field;
    if(modelAnimator&&setForceOff){
      auto field=Field(model,"m_potentialVfxRenderers",nullptr);
      auto list=il2cpp_class_from_type(il2cpp_field_get_type(field));
      potentialItems=Field(list,"_items","UnityEngine.Renderer[]");
      potentialSize=Field(list,"_size","System.Int32");
      potentialField=field;
      Entry::Install(model,"LoadPotentialEffects",{},"System.Void",false,(void*)LoadPotential,(void**)&originalLoadPotential);
    }
  }catch(const std::exception& error){Log("[GAME-ANIMATION-EFFECT-GAP] preview VFX metadata=%s",error.what());}
  Log("[GAME-ANIMATION-EFFECT-READY] previewState=%d previewEvent=%d previewCleanup=%d previewProps=%d previewVfx=%d",
      int(originalEnter!=nullptr),int(originalEvent!=nullptr),int(clearEffects!=nullptr),int(decoField!=nullptr),int(potentialField!=nullptr));
}
void ClearEffectsForRoot(void* rootGo) noexcept {
  if(!Alive(rootGo)||!clearEffects||!helperType.Get()||!FullResourceReload::api.components)return;
  try {
    unsigned char inactive=1;
    void* args[]={helperType.Get(),&inactive};
    auto arr=Ref::Make(Call(FullResourceReload::api.components,rootGo,args),false);
    for(auto h:FullResourceReload::ReferenceArray(arr.Get()))
      if(Alive(h))Call(clearEffects,h);
  }catch(...){}
}
} // namespace PreviewAnimationEffects

namespace NativeSpecialIdle {
using Play=void(*)(void*,void*,void*);
Play originalPlay=nullptr;
void *playing=nullptr,*stop=nullptr;

void Start(void* component,void* id,void* info) {
  const auto animatorMethod=FullResourceReload::api.animationAnimator;
  if(OnMainThread()&&(!rigs.empty()||RuntimeStage::HasLiveAnimators())&&animatorMethod)try {
    auto anim=Call(animatorMethod,component);
    if(ReplacingDisplay(anim)||RuntimeStage::OwnsLiveAnimator(anim))return;
  }catch(const std::exception& error){Log("[GAME-ANIMATION-EFFECT-GAP] native idle start=%s",error.what());}
  originalPlay(component,id,info);
}

void ForceStopForAnimator(void* rootGo,void* animator) noexcept {
  namespace Game=FullResourceReload;
  if(!stop||!playing||!Alive(rootGo)||!Alive(animator))return;
  if(!Game::api.animationAnimator||!Game::api.getModel||!Game::api.modelEntity||
     !Game::api.released||!Game::api.animationCom)return;
  try {
    for(const auto& [key,part]:Game::liveParts){
      const auto root=part.root.Get();
      const auto model=part.model.Get();
      if(!model||!part.part.Get()||!Alive(root)||(root!=rootGo&&!Game::RootContains(root,rootGo))||
         Call(Game::api.getModel,model)!=root)continue;
      const auto entity=Call(Game::api.modelEntity,model);
      if(!entity||Scalar<unsigned char>(Game::api.released,entity))continue;
      const auto component=Ref::Make(Call(Game::api.animationCom,entity),false);
      if(!Game::Inherits(component.Get(),"Beyond.Gameplay.View","CharacterAnimationComponent")||
         Call(Game::api.animationAnimator,component.Get())!=animator)continue;
      if(Scalar<unsigned char>(playing,component.Get())){
        unsigned char stopAnimatorState=0;
        void* args[]={&stopAnimatorState};
        Call(stop,component.Get(),args);
        Log("[STAGE-IDLE-STOP] ended native special idle animator=%p",animator);
      }
      return;
    }
  }catch(...){}
}

void Update(Rig& rig) noexcept {
  namespace Game=FullResourceReload;
  if(!stop||!playing)return;
  const auto animator=rig.animator.Get();
  if(ReplacingDisplay(animator)!=&rig){rig.idleOwnerRevision=~uint64_t(0);return;}
  if(rig.idleOwnerRevision==Game::ownerRevision)return;
  rig.idleOwnerRevision=Game::ownerRevision;
  if(!Game::api.animationAnimator||!Game::api.getModel||!Game::api.modelEntity||
     !Game::api.released||!Game::api.animationCom)return;
  try {
    const auto owner=rig.owner.Get();
    for(const auto& [key,part]:Game::liveParts){
      const auto root=part.root.Get();
      const auto model=part.model.Get();
      if(!model||!part.part.Get()||!Alive(root)||!Game::RootContains(root,owner)||
         Call(Game::api.getModel,model)!=root)continue;
      const auto entity=Call(Game::api.modelEntity,model);
      if(!entity||Scalar<unsigned char>(Game::api.released,entity))continue;
      const auto component=Ref::Make(Call(Game::api.animationCom,entity),false);
      if(!Game::Inherits(component.Get(),"Beyond.Gameplay.View","CharacterAnimationComponent")||
         Call(Game::api.animationAnimator,component.Get())!=animator)continue;
      if(Scalar<unsigned char>(playing,component.Get())){
        unsigned char stopAnimatorState=0;
        void* args[]={&stopAnimatorState};
        Call(stop,component.Get(),args);
        Log("[GAME-ANIMATION-EFFECT] ended native special idle animator=%p",animator);
      }
      return;
    }
  }catch(const std::exception& error){Log("[GAME-ANIMATION-EFFECT-GAP] native idle cleanup=%s",error.what());}
}

void Install(void** assemblies,size_t count) {
  auto character=FindClass("Beyond.Gameplay.View","CharacterAnimationComponent",assemblies,count);
  if(!character)return;
  playing=Exact(character,"IsPlayingSpIdlePerform",{},"System.Boolean",false);
  stop=Exact(character,"ForceStopSpIdlePerform",{"System.Boolean"},"System.Void",false);
  Entry::Install(character,"_DoPlaySpIdlePerform",{"System.String"},"System.Void",false,
                 (void*)Start,(void**)&originalPlay);
  Log("[GAME-ANIMATION-EFFECT-READY] specialIdleStart=%d specialIdleCleanup=%d",
      int(originalPlay!=nullptr),int(stop&&playing));
}
} // namespace NativeSpecialIdle

struct CoreFaceOverride {
  Ref core,avatar,animator;
  GameFaceAnimation::DynamicDirectFacePose pose;
  std::string character;
  uint64_t ownerRevision=~uint64_t(0),materialRevision=~uint64_t(0);
  int lastSeenFrame=-1;
};
std::map<void*,CoreFaceOverride> coreFaceOverrides;

struct PreviewFaceOverride {
  Ref root,avatar;
  GameFaceAnimation::DynamicDirectFacePose pose;
  std::string character;
};
std::map<void*,PreviewFaceOverride> previewFaceOverrides;

struct CoreFaceNegativeCache {
  Ref core;
  std::string character;
  uint64_t ownerRevision = ~uint64_t(0);
  uint64_t materialRevision = ~uint64_t(0);
  uint64_t faceRuleRevision = ~uint64_t(0);
  uint64_t controlRevision = ~uint64_t(0);
  uint64_t rigSelectionRevision = ~uint64_t(0);
  size_t groupPackageCount = 0;
  bool protectsNative = false;
  bool characterResolved = false;
};
std::map<void*, CoreFaceNegativeCache> negCoreFaceCache;

void ApplyCoreFaceOverride(void* core,AnimatorRigs* group,const ModFaceOwner* modFace,int frame) noexcept {
  using namespace GameFaceAnimation;
  if(!directFaceApi.complete||!core)return;
  try {
    auto existing=coreFaceOverrides.find(core);
    if(existing==coreFaceOverrides.end()&&!group&&!modFace&&RuntimeControls::globalFaceRules.empty())return;
    const bool protectsNative=RuntimeControls::SuspendForVideoCg();
    const size_t curGroupPkgCount=(group?group->packages.size():0)+(modFace?modFace->packages.size():0);
    if(existing==coreFaceOverrides.end()&&(!group||(!group->face&&!group->active))){
      // O(1) negative cache for non-matching NPCs: avoids 16-level parent walk + liveParts
      // RootContains scan on every frame for every NPC without an active face rule!
      // Re-check if character was unresolved when owner/material revisions changed, or if rig packages changed.
      if(auto nIt=negCoreFaceCache.find(core);nIt!=negCoreFaceCache.end()&&
         nIt->second.core.Get()==core&&
         nIt->second.faceRuleRevision==RuntimeControls::faceRuleRevision&&
         nIt->second.controlRevision==RuntimeControls::revision&&
         nIt->second.rigSelectionRevision==rigProfileSelectionRevision&&
         nIt->second.groupPackageCount==curGroupPkgCount&&
         nIt->second.protectsNative==protectsNative&&
         (!nIt->second.character.empty()||
          (nIt->second.ownerRevision==FullResourceReload::ownerRevision&&
           nIt->second.materialRevision==FullResourceReload::materialCloneRevision))){
        return;
      }
    }
    if(!GameFaceAnimation::CoreReady(core)){
      if(existing!=coreFaceOverrides.end())existing->second.pose.Restore(nullptr);
      return;
    }
    auto avatar=ReadReference(core,GameFaceAnimation::api.avatar);
    if(!avatar){
      if(existing!=coreFaceOverrides.end())existing->second.pose.Restore(core);
      return;
    }
    auto animator=ReadReference(core,GameFaceAnimation::api.baseAnimator);
    if(!Alive(animator))animator=ReadReference(core,GameFaceAnimation::api.faceAnimator);
    std::string character;
    if(existing!=coreFaceOverrides.end()&&!existing->second.character.empty()){
      character=existing->second.character;
    }else if(auto nIt=negCoreFaceCache.find(core);nIt!=negCoreFaceCache.end()&&
             nIt->second.core.Get()==core&&nIt->second.characterResolved&&
             nIt->second.ownerRevision==FullResourceReload::ownerRevision&&
             nIt->second.materialRevision==FullResourceReload::materialCloneRevision){
      character=nIt->second.character;
    }else if(existing==coreFaceOverrides.end()||
             existing->second.ownerRevision!=FullResourceReload::ownerRevision||
             existing->second.materialRevision!=FullResourceReload::materialCloneRevision){
      character=IdentifyCharacter(animator,core,group);
    }
    const auto state=ComposeFaceLayers(character,group,nullptr,nullptr,nullptr,nullptr,animator,frame,modFace);
    if(!state.HasWork()){
      if(existing!=coreFaceOverrides.end())existing->second.pose.Restore(core);
      else if(!state.pendingPreset) {
        if(negCoreFaceCache.size()>256){
          for(auto it=negCoreFaceCache.begin();it!=negCoreFaceCache.end();){
            if(it->second.core.Get()!=it->first||!GameFaceAnimation::CoreReady(it->first))it=negCoreFaceCache.erase(it);
            else ++it;
          }
        }
        auto& nc=negCoreFaceCache[core];
        if(nc.core.Get()!=core)nc.core=Ref::Make(core,true);
        nc.character=character;
        nc.characterResolved=true;
        nc.ownerRevision=FullResourceReload::ownerRevision;
        nc.materialRevision=FullResourceReload::materialCloneRevision;
        nc.faceRuleRevision=RuntimeControls::faceRuleRevision;
        nc.controlRevision=RuntimeControls::revision;
        nc.rigSelectionRevision=rigProfileSelectionRevision;
        nc.groupPackageCount=curGroupPkgCount;
        nc.protectsNative=protectsNative;
      }
      return;
    }
    negCoreFaceCache.erase(core);
    auto& entry=existing!=coreFaceOverrides.end()?existing->second:coreFaceOverrides[core];
    entry.ownerRevision=FullResourceReload::ownerRevision;
    entry.materialRevision=FullResourceReload::materialCloneRevision;
    if(!character.empty())entry.character=character;
    entry.lastSeenFrame=frame;
    if(entry.core.Get()!=core||entry.avatar.Get()!=avatar){
      auto prevCore=entry.core.Get();
      entry.pose.Restore(GameFaceAnimation::CoreReady(prevCore)?prevCore:nullptr);
      entry.core=Ref::Make(core,true);
      entry.avatar=Ref::Make(avatar,true);
      entry.animator=Alive(animator)?Ref::Make(animator,true):Ref{};
      if(Alive(animator))UnityApi::MarkEngagedComponent(animator);
      entry.pose.BuildForCore(core,avatar);
    }else if(!Alive(entry.animator.Get())&&Alive(animator)){
      entry.animator=Ref::Make(animator,true);
      UnityApi::MarkEngagedComponent(animator);
    }
    entry.pose.Apply(core,state,false);
  }catch(const std::exception& error){
    if(auto found=coreFaceOverrides.find(core);found!=coreFaceOverrides.end())found->second.pose.Restore(GameFaceAnimation::CoreReady(core)?core:nullptr);
    static std::string lastError;
    if(lastError!=error.what()){lastError=error.what();Log("[GAME-FACE-GAP] visual override=%s",error.what());}
  }
}

void UpdatePreviewFaceOverrides(int frame) noexcept {
  using namespace GameFaceAnimation;
  if(!directFaceApi.complete)return;
  if(!faceRigs&&!RuntimeControls::hasFaceRules&&previewFaceOverrides.empty())return;
  const bool hidden=RuntimeControls::panel.modsHidden||RuntimeControls::panel.stopping;
  std::set<void*> activeRoots;
  for(const auto& [rootPtr,model]:FullResourceReload::liveUIModels){
    if(!Alive(model.root.Get())||model.root.Get()!=rootPtr)continue;
    if(!RuntimeShapes::ActiveInHierarchy(rootPtr))continue;
    AnimatorRigs* group=nullptr;
    for(auto& [animKey,candidate]:rigs){
      for(auto& [pkgId,rig]:candidate.packages){
        RefreshPreviewPath(rig);
        if(rig.previewModelRoot.Get()==rootPtr||
           (Alive(rig.owner.Get())&&FullResourceReload::api.goTransform&&FullResourceReload::api.isChild&&
            FullResourceReload::RootContains(rootPtr,rig.owner.Get()))){
          group=&candidate;
          break;
        }
      }
      if(group)break;
    }
    const ModFaceOwner* modFace=nullptr;
    if(!modFaceOwners.empty()){
      for(auto& [animKey,mf]:modFaceOwners){
        RefreshPreviewPath(mf);
        if(mf.previewModelRoot.Get()==rootPtr||
           (Alive(mf.owner.Get())&&FullResourceReload::api.goTransform&&FullResourceReload::api.isChild&&
            FullResourceReload::RootContains(rootPtr,mf.owner.Get()))){
          modFace=&mf;
          break;
        }
      }
    }
    if(group&&group->active&&group->active->display){
      if(auto found=previewFaceOverrides.find(rootPtr);found!=previewFaceOverrides.end()){
        found->second.pose.Restore(nullptr);
        previewFaceOverrides.erase(found);
      }
      continue;
    }
    if(hidden)continue;
    auto character=PreviewFace::CharacterName(model.path);
    if(character.empty())character=EiemCharacterMods::Character(model.path);
    auto animator=group?group->animator.Get():(modFace?modFace->animator.Get():nullptr);
    const auto state=ComposeFaceLayers(character,group,nullptr,nullptr,nullptr,nullptr,animator,frame,modFace);
    if(!state.HasWork())continue;
    activeRoots.insert(rootPtr);
    auto avatar=PreviewFace::DataByCharacter(character,frame);
    if(!avatar)continue;
    try {
      auto& entry=previewFaceOverrides[rootPtr];
      if(entry.root.Get()!=rootPtr||entry.avatar.Get()!=avatar){
        entry.pose.Restore(nullptr);
        entry.root=Ref::Make(rootPtr,true);
        entry.avatar=Ref::Make(avatar,true);
        entry.character=character;
        UnityApi::MarkEngagedObject(rootPtr);
        entry.pose.BuildForNamedTargets(avatar,CollectNamedTransforms(rootPtr));
      }
      entry.pose.Apply(nullptr,state,false);
    }catch(const std::exception& error){
      if(auto found=previewFaceOverrides.find(rootPtr);found!=previewFaceOverrides.end()){
        found->second.pose.Restore(nullptr);
        previewFaceOverrides.erase(found);
      }
      static std::string lastError;
      if(lastError!=error.what()){lastError=error.what();Log("[GAME-FACE-GAP] preview override=%s",error.what());}
    }
  }
  for(auto it=previewFaceOverrides.begin();it!=previewFaceOverrides.end();){
    if(activeRoots.count(it->first)){++it;continue;}
    if(Alive(it->second.root.Get()))it->second.pose.Restore(nullptr);
    it=previewFaceOverrides.erase(it);
  }
}

void FaceUpdated(void* core,float delta,void* info) {
  using namespace GameFaceAnimation;
  if(!OnMainThread()||!Entry::active.load(std::memory_order_relaxed)||
     (!faceRigs&&RuntimeControls::globalFaceRules.empty()&&((rigs.empty()&&modFaceOwners.empty())||!RuntimeControls::hasFaceRules)&&coreFaceOverrides.empty())){
    originalFace(core,delta,info);
    return;
  }
  AnimatorRigs* groupPtr=nullptr;
  const ModFaceOwner* modFacePtr=nullptr;
  bool displayOwner=false;
  try {
    auto baseAnim=ReadReference(core,GameFaceAnimation::api.baseAnimator);
    auto faceAnim=ReadReference(core,GameFaceAnimation::api.faceAnimator);
    if(RuntimeStage::OwnsLiveAnimator(baseAnim)||RuntimeStage::OwnsLiveAnimator(faceAnim)){
      displayOwner=true;
    }
    auto found=rigs.find(baseAnim);
    if(found==rigs.end())found=rigs.find(faceAnim);
    if(found!=rigs.end()){
      groupPtr=&found->second;
      if(groupPtr->displayFaceCore.Get()!=core&&GameFaceAnimation::CoreReady(core))
        groupPtr->displayFaceCore=Ref::Make(core,true);
      if(!displayOwner&&useDisplayPlayback){
        if(auto rig=SelectActive(*groupPtr);rig){
          auto player=RuntimeControls::animations.find(rig->package);
          displayOwner=player!=RuntimeControls::animations.end()&&UsesDisplay(Selected(*rig,player->second));
        }
      }
    }
    if(!modFaceOwners.empty()){
      auto mf=modFaceOwners.find(baseAnim);
      if(mf==modFaceOwners.end())mf=modFaceOwners.find(faceAnim);
      if(mf!=modFaceOwners.end())modFacePtr=&mf->second;
    }
  }catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] face owner=%s",error.what());}
  if(displayOwner){
    if(auto found=coreFaceOverrides.find(core);found!=coreFaceOverrides.end())found->second.pose.Restore(core);
    originalFace(core,delta,info);
    return;
  }
  GameFaceAnimation::Readback* sample=nullptr;
  DirectFacePose* direct=nullptr;
  const Clip* directClip=nullptr;
  const EiemAnimationSamples::Data* directSamples=nullptr;
  double directPhase=0;
  GameFaceAnimation::PoseParts parts(core);
  if(faceRigs&&groupPtr&&!RuntimeControls::SuspendForVideoCg())try {
    if(Scalar<unsigned char>(GameFaceAnimation::api.ready,core)){
      auto& group=*groupPtr;
      auto active=SelectActive(group);
      Rig* selected=nullptr;
      const Clip* clip=nullptr;
      uint64_t activation=0;
      for(auto& [id,rig]:group.packages){
        if(rig.faceSkeletons.empty()||(active&&active!=&rig))continue;
        auto player=RuntimeControls::animations.find(id);
        if(player==RuntimeControls::animations.end()||player->second.faceClip.empty()||!rig.controls)continue;
        auto row=rig.controls->shapeAnimations.find(player->second.faceClip);
        if(row==rig.controls->shapeAnimations.end()||!row->second.SamplesActive()||
           (active&&row->first!=player->second.gameClip))continue;
        const auto order=player->second.clips.at(row->first).activation;
        if(!selected||order>activation){selected=&rig;clip=&row->second;activation=order;}
      }
      if(group.face&&group.face!=selected){group.face->facePose.Restore();group.face->faceDirty=true;}
      group.face=selected;
      if(selected&&clip){
        auto& rig=*selected;
        auto& player=RuntimeControls::animations.at(rig.package);
        auto avatar=ReadReference(core,GameFaceAnimation::api.avatar);
        const bool useDirect=clip->clipClock&&active==selected&&group.ownsAnimatorDisable&&!rig.failed;
        if(rig.faceDirty||rig.faceRevision!=RuntimeControls::revision||rig.faceClip!=clip||
           rig.facePose.core.Get()!=core||rig.facePose.avatar.Get()!=avatar||rig.facePose.directEnabled!=useDirect){
          rig.facePose.Restore();
          rig.faceDirty=false;
          rig.faceRevision=RuntimeControls::revision;
          rig.faceClip=clip;
          rig.facePhase.reset();
          if(avatar){
            std::vector<const Clip::FaceTrack*> tracks;
            for(const auto& track:clip->faceTracks)
              if(rig.faceSkeletons.count(track.skeleton))tracks.push_back(&track);
            if(!tracks.empty()){
              std::set<void*> authoredBones;
              if(useDirect)for(const auto& track:clip->boneTracks){
                const auto bone=rig.bones.find({track.skeleton,track.path});
                if(bone!=rig.bones.end())authoredBones.insert(bone->second.transform.Get());
              }
              rig.facePose.Build(core,avatar,*clip,player.Samples(*clip),tracks,useDirect,authoredBones);
            }
          }
        }
        if(rig.facePose.clip.Get()){
          const auto& playback=player.clips.at(clip->id);
          if(!clip->gameClock)rig.facePhase=Phase{playback.time/clip->duration,0,0};
          else if(!playback.paused)rig.facePhase=ReadPhase(rig.animator.Get());
          if(rig.facePhase){
            const auto& phase=*rig.facePhase;
            rig.facePose.Apply(core,*clip,phase.current,phase.next,phase.blend);
            if(rig.facePose.base.applied)parts.Enable(rig.facePose.partsMask);
            if(useDirect&&!rig.facePose.direct.bones.empty()){
              directSamples=player.Samples(*clip);
              directClip=clip;
              directPhase=phase.current;
              direct=&rig.facePose.direct;
            }
            auto& readback=rig.facePose.readback;
            if(rig.facePose.base.applied&&readback.Begin(rig.facePose.base.applied->first)){
              readback.Sample(core,"before",false);
              for(const auto& control:readback.controls)for(const auto& bone:control.bones)
                for(const auto& entry:rig.plan)if(entry.second->transform.Get()==bone.transform.Get())
                  Log("[GAME-FACE-READBACK] core=%p bone=%d bodyTrack=%s",core,bone.id,
                      entry.first?entry.first->path.c_str():"(bind pose)");
              sample=&readback;
            }
          }
        }
      }
    }
  } catch(const std::exception& error) {
    static bool reported=false;
    if(!reported){reported=true;Log("[GAME-FACE-GAP] update=%s",error.what());}
  }
  // Always advance the game's native SkeletalMorphCore unmodified so story,
  // dialog timelines, and lip-sync logic continue without interruption.
  originalFace(core,delta,info);
  if(!direct&&!sample&&!groupPtr&&!modFacePtr&&RuntimeControls::globalFaceRules.empty()&&coreFaceOverrides.empty())return;
  const auto frame=RuntimeShapes::api.frame||RuntimeShapes::api.frameIcall?RuntimeShapes::CurrentFrame():0;
  if(direct&&!RuntimeControls::SuspendForVideoCg())try {direct->Apply(core,*directClip,directSamples,directPhase);}
  catch(const std::exception& error){
    direct->Restore(core);
    Log("[GAME-FACE-GAP] apply direct pose=%s",error.what());
  }
  // Apply visual-only facial overrides (INI rules and authored face tracks)
  // in both open-world and story/cutscenes without touching story logic.
  ApplyCoreFaceOverride(core,groupPtr,modFacePtr,frame);
  if(sample&&!RuntimeControls::SuspendForVideoCg()){
    sample->Sample(core,"after",true);
    sample->tailPending=true;
  }
}

void SolveIk(void* solver,void* info) {
#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
  auto watch=GameAnimationOrderProbe::SolverBeginning(solver);
#endif
  bool skipIk=false;
  try {
    if(OnMainThread()&&!solverOwners.empty()) {
      auto owner=solverOwners.find(solver);
      if(owner!=solverOwners.end()) {
        auto rig=rigs.find(owner->second);
        if(rig!=rigs.end()) {
          auto binding=rig->second.solvers.find(solver);
          if(binding!=rig->second.solvers.end()&&binding->second.Get()==solver) {
            auto active=DispatchAnimation(rig->second,Stage::Ik);
            skipIk=active&&active->clip&&active->nativePose&&!active->displayMode&&!active->failed&&
                   active->lastFrame==RuntimeShapes::CurrentFrame();
          }
        }
      }
    }
  } catch(const std::exception& error) {
    Log("[GAME-ANIMATION-GAP] IK dispatch=%s",error.what());
  }
  if(!skipIk)originalIk(solver,info);
#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
  GameAnimationOrderProbe::SolverFinished(solver,watch);
#endif
}

void GraphUpdated(void* animator,void* info) {
  originalGraph(animator,info);
  if(OnMainThread()&&!rigs.empty()) {
    auto rig=rigs.find(animator);
    if(rig!=rigs.end())DispatchAnimation(rig->second,Stage::Graph);
  }
#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
  GameAnimationOrderProbe::GraphFinished(animator);
#endif
}

// Unified DisplayPose cloth projection shared by single-actor Rigs and Stage slots.
template<class PushKeyed>
void ProjectDisplayCloth(void* animator,const DisplayPose::Binding* display,
                         const std::vector<GameAnimationCloth::Chain>& cloth,
                         const std::map<void*,std::vector<size_t>>& displayClothBones,
                         const std::map<void*,std::vector<size_t>>& displayClothOutputs,
                         GameAnimationCloth::Projection& projection,
                         const PushKeyed& pushKeyed,
                         bool holdBeyondExternally,
                         std::set<void*>* alreadyProjected=nullptr) {
  using namespace GameAnimationCloth;
  std::vector<const Chain*> running;
  std::vector<bool> activeChains(cloth.size());
  for(size_t i=0;i<cloth.size();++i){
    const auto& chain=cloth[i];
    if(chain.backend!=projection.backend||!chain.affected)continue;
    if((chain.stageOverride&&chain.stageOverride->runningSynced)||Running(chain)){
      running.push_back(&chain);
      activeChains[i]=true;
    }
  }
  if(running.empty())return;
  const auto animatorRoot=Alive(animator)&&api.componentTransform?Call(api.componentTransform,animator):nullptr;
  const auto inputCount=projection.inputs.size();
  size_t keyedEnd=inputCount;
  std::map<void*,TransformSample> segmentInputs;
  std::vector<void*> addedTransforms;
  std::set<void*> keyedSet;
  try {
    pushKeyed(animatorRoot,[&](void* source,const Ref& sourceRef,const TransformSample& pose){
      if(!Alive(source)||source==animatorRoot||keyedSet.count(source)||
         (alreadyProjected&&alreadyProjected->count(source)))return;
      projection.inputs.push_back({sourceRef,pose});
      keyedSet.insert(source);
      if(alreadyProjected){alreadyProjected->insert(source);addedTransforms.push_back(source);}
    });
    keyedEnd=projection.inputs.size();
    if(display)for(const auto& [transform,chains]:displayClothBones){
      if(keyedSet.count(transform)||(alreadyProjected&&alreadyProjected->count(transform)))continue;
      bool moved=false,keepTwist=false;
      for(auto index:chains)if(activeChains[index]){
        moved=true;
        keepTwist|=RuntimeGlobalCloth::PreservesProjectedTwist(transform,animator,cloth[index].component.Get());
      }
      if(!moved)continue;
      auto nodeIt=display->nodes.find(transform);
      if(nodeIt==display->nodes.end()||nodeIt->second.source.Get()!=transform||!Alive(transform))continue;
      const auto pose=ReadPose(transform);
      projection.inputs.push_back({nodeIt->second.source,pose});
      if(alreadyProjected){alreadyProjected->insert(transform);addedTransforms.push_back(transform);}
      if(keepTwist)segmentInputs.try_emplace(transform,pose);
    }
  }catch(...){
    if(alreadyProjected)for(void* tr:addedTransforms)alreadyProjected->erase(tr);
    projection.inputs.resize(inputCount);
    throw;
  }
  if(projection.inputs.size()==inputCount)return;
  for(size_t i=inputCount;i<projection.inputs.size();++i){
    const auto& input=projection.inputs[i];
    const auto transform=input.transform.Get();
    if(i>=keyedEnd){
      projection.outputs.try_emplace(transform,input.pose);
      continue;
    }
    auto found=displayClothOutputs.find(transform);
    const std::vector<size_t>* outChains=(found!=displayClothOutputs.end())?&found->second:nullptr;
    if(!outChains){
      auto bf=displayClothBones.find(transform);
      if(bf!=displayClothBones.end())outChains=&bf->second;
    }
    if(!outChains||!std::any_of(outChains->begin(),outChains->end(),
        [&](size_t index){return activeChains[index];}))continue;
    projection.outputs.try_emplace(transform,input.pose);
    if(std::any_of(outChains->begin(),outChains->end(),[&](size_t index){
         return activeChains[index]&&RuntimeGlobalCloth::PreservesProjectedTwist(
             transform,animator,cloth[index].component.Get());
       }))segmentInputs.try_emplace(transform,input.pose);
  }
  for(const auto& [transform,pose]:segmentInputs)projection.outputs.try_emplace(transform,pose);
  projection.segmentInputs.merge(segmentInputs);
  for(const auto* chain:running){
    if(!chain->eligible||(chain->backend==Backend::Beyond&&
       (holdBeyondExternally||chain->authored||IsGlobalClothComponent(chain->component.Get()))))continue;
    const auto previous=Read(chain->component.Get(),chain->backend);
    if(!std::isfinite(previous.simulate)||!std::isfinite(previous.blend)||
       (previous.simulate==1.f&&previous.blend==1.f))continue;
    if(projection.weights.empty())projection.CompleteMagicaJobs();
    projection.weights.push_back({chain->component,previous,chain->backend});
    Write(chain->component.Get(),{1.f,1.f},chain->backend);
  }
}

size_t CopyDisplayClothOutputs(const DisplayPose::Binding* display,bool writeToDisplay,
                               const std::map<void*,TransformSample>& outputs,
                               std::map<void*,TransformSample>& displaySolved,
                               const std::map<void*,std::vector<size_t>>& displayClothBones,
                               const std::map<void*,std::vector<size_t>>* displayClothOutputs=nullptr,
                               void* rootGo=nullptr) {
  size_t copied=0;
  const auto copyOne=[&](void* source){
    if(rootGo&&RuntimeGlobalBonePoses::IsDisplayDrivenChainRoot(rootGo,source))return;
    auto solved=outputs.find(source);
    if(solved==outputs.end())return;
    displaySolved.insert_or_assign(source,solved->second);
    if(writeToDisplay&&display)
      if(auto target=display->Target(source);Alive(target)){RuntimeBones::WriteLocalPosRot(target,solved->second);++copied;}
  };
  if(displayClothOutputs)for(const auto& [source,chains]:*displayClothOutputs)copyOne(source);
  for(const auto& [source,chains]:displayClothBones)copyOne(source);
  return copied;
}

void PrepareClothProjection(Rig& rig,GameAnimationCloth::Projection& projection,
                            std::optional<bool>& project,std::set<void*>& alreadyProjected) {
  if(!rig.nativePose||!rig.phase||!rig.display||!rig.display->Current())return;
  if(RuntimeStage::OwnsLiveAnimator(rig.animator.Get()))return;
  AnimPipeline::DisplayActorConfig cfg;
  cfg.role = AnimPipeline::ActorRole::SingleActorLive;
  cfg.replaceBody = rig.clip && rig.clip->clipClock;
  cfg.stageActive = false;
  cfg.applyStageClothOverride = cfg.replaceBody;
  cfg.holdBeyondExternally = cfg.replaceBody;
  // Animator-clock overlays compose at Tail. Before Tail, the retained
  // snapshot belongs to the previous frame, so sample this frame's phase.
  const bool beforeOverlay=!cfg.replaceBody&&rig.lastDisplayFrame!=RuntimeShapes::CurrentFrame();
  if(!rig.lastSourcePoses.empty()&&!beforeOverlay){
    AnimPipeline::CanonicalPosePipeline::PrepareDisplayClothProjection(
        rig.animator.Get(), rig.display.get(), cfg, rig.cloth,
        rig.displayClothBones, rig.displayClothOutputs,
        rig.lastSourcePoses, projection, project, alreadyProjected);
    return;
  }
  // First frame or Animator-clock update before display composition.
  if(!project)project = projection.backend == GameAnimationCloth::Backend::Beyond
                            ? GameAnimationCloth::CanProject()
                            : GameAnimationCloth::magicaProjectionReady;
  if(!*project)return;
  auto& player=RuntimeControls::animations.at(rig.package);
  const auto* data=player.Samples(*rig.clip);
  ProjectDisplayCloth(
      rig.animator.Get(),rig.display.get(),rig.cloth,rig.displayClothBones,rig.displayClothOutputs,projection,
      [&](void* animatorRoot,const auto& emit){
        for(const auto& [track,bone]:rig.plan)if(bone->source){
          auto transform=bone->transform.Get();
          if(transform!=animatorRoot)emit(transform,bone->transform,SamplePose(*rig.clip,track,*bone,data,*rig.phase));
        }
        // Preserve the auxiliary sources and ancestor walk. The dedup set
        // keeps each fresh track above in preference to its retained sample.
        if(beforeOverlay)for(const auto& [source,pose]:rig.lastSourcePoses){
          auto node=rig.display->nodes.find(source);
          if(node!=rig.display->nodes.end()&&node->second.source.Get()==source)
            emit(source,node->second.source,pose);
        }
      },
      cfg.holdBeyondExternally,&alreadyProjected);
}

int PrepareClothFrame(GameAnimationCloth::Projection& next,std::optional<bool>& project) {
  using namespace GameAnimationCloth;
  int frame=-1;
  if(OnMainThread()&&(!rigs.empty()||RuntimeStage::HasActiveClothSlots())&&!projection&&!magicaProjection)try {
    // Active-only frame sync: while a Stage or custom animation is actively playing, ensure
    // frame-N animation clocks and poses are computed BEFORE BeyondDynamicBone / MagicaCloth
    // simulate so cloth & auxiliary bones never lag behind animated actors by 1 frame
    // (0 overhead and 0 frame-order change during normal gameplay, combat, or idle UI).
    if(HasAnyCustomAnimated()||RuntimeStage::HasActiveClothSlots()||RuntimeStage::HasAnyActiveStage()){
      RuntimeShapes::EnsureFrameUpdated();
    }
    frame=RuntimeShapes::CurrentFrame();
    std::set<void*> alreadyProjected;
    for(const auto& input:next.inputs)if(auto tr=input.transform.Get())alreadyProjected.insert(tr);
    for(auto& row:rigs) {
      auto rig=DispatchAnimation(row.second,Stage::Cloth);
      if(!rig||rig->authorOnly)continue;
      if(rig->displayMode){
        if(!rig->failed&&rig->lastFrame==frame&&std::any_of(rig->cloth.begin(),rig->cloth.end(),[&](const auto& chain){
          return chain.backend==next.backend&&chain.affected;
        }))try {
          PrepareClothProjection(*rig,next,project,alreadyProjected);
        }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] prepare display=%s",error.what());}
        continue;
      }
      for(auto& chain:rig->cloth)try {
        if(chain.backend!=next.backend)continue;
        if(!rig->failed&&rig->lastFrame==frame)Update(chain);
        else Restore(chain);
      } catch(const std::exception& error) {
        chain.eligible=false;
        RestoreCloth(chain);
        Log("[GAME-ANIMATION-CLOTH-GAP] package=%s update=%s",rig->package.c_str(),error.what());
      }
    }
    RuntimeStage::PrepareClothFrame(next,project,frame,alreadyProjected);
  } catch(const std::exception& error) {Log("[GAME-ANIMATION-CLOTH-GAP] dispatch=%s",error.what());}
  return frame;
}

void PublishClothFrame(const GameAnimationCloth::Projection& next,int frame) {
  if(next.wrote&&!next.failed){
    AnimPipeline::DisplayActorConfig cfg;
    cfg.role = AnimPipeline::ActorRole::SingleActorLive;
    cfg.stageActive = false;
    for(auto& row:rigs)try {
      auto rig=row.second.active;
      if(!rig||!rig->displayMode||rig->lastFrame!=frame||!rig->display)continue;
      const bool displayPublished=rig->lastDisplayFrame==frame;
      AnimPipeline::CanonicalPosePipeline::PublishDisplayClothOutputs(
          Alive(rig->previewModelRoot.Get())?rig->previewModelRoot.Get():rig->owner.Get(),
          rig->display.get(), displayPublished, cfg,
          next, rig->displaySolved, rig->displayClothBones, rig->displayClothOutputs);
    }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] copy display output=%s",error.what());}
    RuntimeStage::PublishClothFrame(next,frame);
    static bool beyondReported=false,magicaReported=false;
    auto& reported=next.backend==GameAnimationCloth::Backend::Beyond?beyondReported:magicaReported;
    if(!reported){
      reported=true;
      Log("[GAME-ANIMATION-CLOTH-DISPLAY] backend=%s sampled=%zu solvedBones=%zu weightedChains=%zu",
          next.backend==GameAnimationCloth::Backend::Beyond?"BeyondDynamicBone":"MagicaCloth",
          next.inputs.size(),next.outputs.size(),next.weights.size());
    }
  }
}

// Native UI showcases may run with no custom Rig at all. Sample the
// prefab root, which may sit above the Animator, only in diagnostic mode.
void ReportNativeUiCloth() noexcept {
  namespace R=FullResourceReload;
  if(!settings.DetailedDiagnostics()||!OnMainThread()||R::liveUIModels.empty()||
     !R::api.goTransform||!R::api.components)return;
  try {
    const int frame=RuntimeShapes::CurrentFrame();
    static int last=-1;
    if(frame<0||(frame>=last&&last>=0&&frame-last<120))return;
    last=frame;
    for(const auto& [root,model]:R::liveUIModels){
      if(model.root.Get()!=root||!IsRigRootActive(root))continue;
      const auto tr=Call(R::api.goTransform,root);
      if(!Alive(tr))continue;
      const auto cloth=GameAnimationCloth::Collect(root,tr,[](void*){return true;},true);
      size_t magica=0,running=0,low=0,moving=0,beyond=0,authored=0,beyondRunning=0;
      for(const auto& chain:cloth){
        const auto diag=GameAnimationCloth::InspectChain(chain);
        if(chain.backend==GameAnimationCloth::Backend::Magica){
          ++magica;
          running+=diag.running;
          low+=diag.simulate<=.05f||diag.blend<=.05f;
          moving+=chain.moving.size();
        }else{
          ++beyond;
          authored+=chain.authored;
          beyondRunning+=diag.running;
        }
      }
      Log("[GAME-UI-CLOTH] frame=%d path=%s magica=%zu active=%zu lowWeight=%zu movingBones=%zu beyond=%zu beyondRunning=%zu authored=%zu",
          frame,model.path.c_str(),magica,running,low,moving,beyond,beyondRunning,authored);
    }
  }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] UI inspection=%s",error.what());}
}

void ReportMagicaProjection(const GameAnimationCloth::Projection& next,int frame) noexcept {
  if(frame<0||!settings.DetailedDiagnostics())return;
  for(auto& [animator,group]:rigs)try{
    auto rig=group.active;
    if(!rig||!rig->display||!rig->clip||rig->lastFrame!=frame||rig->magicaReports>=3)continue;
    size_t chains=0,eligible=0,running=0,mapped=0,changed=0;
    for(const auto& chain:rig->cloth)if(chain.backend==GameAnimationCloth::Backend::Magica){
      ++chains;
      eligible+=chain.eligible;
      running+=GameAnimationCloth::Running(chain);
    }
    if(!chains&&!rig->previewModelRoot.Get())continue;
    for(const auto& [source,pose]:next.outputs){
      if(!Alive(rig->display->Target(source)))continue;
      ++mapped;
      changed+=next.writtenOutputs.count(source);
    }
    ++rig->magicaReports;
    Log("[GAME-ANIMATION-MAGICA] frame=%d animator=%p preview=%d chains=%zu eligible=%zu active=%zu inputsAll=%zu wroteAny=%d failed=%d mapped=%zu changed=%zu",
        frame,animator,int(rig->previewModelRoot.Get()!=nullptr),chains,eligible,running,
        next.inputs.size(),int(next.wrote),int(next.failed),mapped,changed);
  }catch(...){}
}

void UpdateMagicaCloth(void* self,void* info) {
  using namespace GameAnimationCloth;
  RecordMagicaManager(self);
  if(magicaProjection)return originalMagicaCloth(self,info);
  ReportNativeUiCloth();
  if(rigs.empty()&&!RuntimeStage::HasActiveClothSlots()&&!RuntimeBones::liveCount&&
     RuntimeBones::poseBones.empty()&&!RuntimeClothLayers::HasActive()){
    if(!RuntimeControls::globalBonePoses.empty()&&!projection&&!magicaProjection&&OnMainThread()){
      RuntimeGlobalBonePoses::Apply(RuntimeShapes::CurrentFrame(), false, true);
    }
    RuntimeGlobalCloth::RunMagicaWithPreviewGuard(self,info,originalMagicaCloth);
    return;
  }
  Projection next;
  next.backend=Backend::Magica;
  next.magicaManager=self;
  std::optional<bool> project;
  const auto frame=PrepareClothFrame(next,project);
  if(!projection&&!magicaProjection&&OnMainThread()&&
     (RuntimeBones::liveCount||!RuntimeBones::poseBones.empty()||!RuntimeControls::globalBonePoses.empty()||RuntimeClothLayers::HasActive())){
    const int poseFrame=frame>=0?frame:RuntimeShapes::CurrentFrame();
    if(RuntimeBones::liveCount)try {
      RuntimeBones::FrameRetargets(false);
    }catch(const std::exception& error){Log("[BONE-RETARGET-FRAME-GAP] reason=%s",error.what());}
    if(!RuntimeBones::poseBones.empty())try {
      RuntimeBones::ApplyBonePoses(poseFrame, false);
    }catch(const std::exception& error){Log("[BONE-POSE-FRAME-GAP] reason=%s",error.what());}
    if(RuntimeClothLayers::HasActive())RuntimeClothLayers::ApplyPreCloth(poseFrame);
    if(!RuntimeControls::globalBonePoses.empty())
      RuntimeGlobalBonePoses::Apply(poseFrame, false, true);
  }
  if(next.inputs.empty()){
    ReportMagicaProjection(next,frame);
    RuntimeGlobalCloth::RunMagicaWithPreviewGuard(self,info,originalMagicaCloth);
    return;
  }
  struct Scope {
    explicit Scope(Projection& next){magicaProjection=&next;}
    ~Scope(){magicaProjection=nullptr;}
  } scope(next);
  RuntimeGlobalCloth::RunMagicaWithPreviewGuard(self,info,originalMagicaCloth);
  PublishClothFrame(next,frame);
  ReportMagicaProjection(next,frame);
}

void UpdateCloth(void* self,void* info) {
#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
  GameAnimationOrderProbe::ClothBeginning();
#endif
  using namespace GameAnimationCloth;
  if(rigs.empty()&&!RuntimeStage::HasActiveClothSlots()&&!RuntimeBones::liveCount&&
     RuntimeBones::poseBones.empty()&&!RuntimeClothLayers::HasActive()){
    if(!RuntimeControls::globalBonePoses.empty()&&!projection&&!magicaProjection&&OnMainThread()){
      RuntimeGlobalBonePoses::Apply(RuntimeShapes::CurrentFrame(), false);
    }
    RuntimeGlobalCloth::UpdateNative(self,info,originalCloth);
#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
    GameAnimationOrderProbe::ClothFinished();
#endif
    return;
  }
  Projection next;
  std::optional<bool> project;
  const auto frame=PrepareClothFrame(next,project);
  if(!projection&&!magicaProjection&&OnMainThread()&&
     (RuntimeBones::liveCount||!RuntimeBones::poseBones.empty()||!RuntimeControls::globalBonePoses.empty()||RuntimeClothLayers::HasActive())){
    const int poseFrame=frame>=0?frame:RuntimeShapes::CurrentFrame();
    if(RuntimeBones::liveCount)try {
      RuntimeBones::FrameRetargets(false);
    }catch(const std::exception& error){Log("[BONE-RETARGET-FRAME-GAP] reason=%s",error.what());}
    if(!RuntimeBones::poseBones.empty())try {
      RuntimeBones::ApplyBonePoses(poseFrame, false);
    }catch(const std::exception& error){Log("[BONE-POSE-FRAME-GAP] reason=%s",error.what());}
    if(RuntimeClothLayers::HasActive())RuntimeClothLayers::ApplyPreCloth(poseFrame);
    RuntimeGlobalBonePoses::Apply(poseFrame, false);
  }
  if(projection)originalCloth(self,info);
  else {
    struct Scope {
      explicit Scope(Projection& next){if(!next.inputs.empty())projection=&next;}
      ~Scope(){projection=nullptr;}
    } scope(next);
    RuntimeGlobalCloth::UpdateNative(self,info,originalCloth);
  }
  PublishClothFrame(next,frame);
  if(frame>=0&&settings.DetailedDiagnostics())for(auto& [animator,group]:rigs){
    auto rig=group.active;
    if(!rig||!rig->display||!rig->phase||!rig->clip||rig->lastFrame!=frame)continue;
    const bool preview=bool(rig->previewModelRoot.Get());
    constexpr std::array<double,3> sampleTimes{.25,1.0,2.5};
    const double seconds=rig->phase->current*rig->clip->duration;
    if(rig->clothReports>=(preview?sampleTimes.size():1)||seconds<sampleTimes[rig->clothReports])continue;
    ++rig->clothReports;
    size_t changed=0,mapped=0;
    double displacement=0,rotation=0;
    for(const auto& input:next.inputs){
      const auto source=input.transform.Get();
      const auto row=next.outputs.find(source);
      if(row==next.outputs.end()||row->second==input.pose||!rig->display->Target(source))continue;
      ++changed;
      if(!Alive(rig->display->Target(source)))continue;
      ++mapped;
      const auto& solved=row->second;
      const auto& pose=input.pose;
      displacement=std::max(displacement,std::hypot(double(solved[0])-pose[0],double(solved[1])-pose[1],
                                                    double(solved[2])-pose[2]));
      using EiemAuthorBoneAnimation::Normalize;
      const auto a=Normalize({pose[3],pose[4],pose[5],pose[6]});
      const auto b=Normalize({solved[3],solved[4],solved[5],solved[6]});
      const auto dot=double(a[0])*b[0]+double(a[1])*b[1]+double(a[2])*b[2]+double(a[3])*b[3];
      rotation=std::max(rotation,2.*std::acos(std::clamp(std::abs(dot),0.,1.))*180./3.14159265358979323846);
    }
    Log("[GAME-ANIMATION-CLOTH-RESULT] backend=BeyondDynamicBone animator=%p preview=%d seconds=%.3f chains=%zu displayBones=%zu projected=%d wrote=%d solved=%zu changed=%zu mapped=%zu maxLocalDistance=%.6g maxLocalDegrees=%.6g",
        animator,int(preview),seconds,rig->cloth.size(),rig->displayClothBones.size(),int(project.value_or(false)),
        int(next.wrote),next.outputs.size(),changed,mapped,displacement,rotation);
  }
#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
  GameAnimationOrderProbe::ClothFinished();
#endif
}

void ClearFallbackRigMetrics(void* root) noexcept;

void OwnerReleasing(void* root) noexcept {
  if(!root||!OnMainThread())return;
  try{
    const bool deadKey=UnityApi::IsDeadReleasingKey(root);
    auto containsSafe=[&](void* child) noexcept -> bool {
      if(!child)return false;
      if(child==root)return true;
      if(deadKey)return false;
      try{return FullResourceReload::RootContains(root,child);}catch(...){return false;}
    };
    for(auto it=coreFaceOverrides.begin();it!=coreFaceOverrides.end();){
      void* corePtr=it->first;
      void* liveCore=it->second.core.Get();
      const bool coreAlive=(liveCore==corePtr)&&GameFaceAnimation::CoreReady(liveCore);
      void* animPtr=it->second.animator.Get();
      const bool hadAnimator=bool(it->second.animator.handle);
      if(!Alive(animPtr)&&coreAlive)animPtr=GameFaceAnimation::CoreAnimator(liveCore);
      const bool animAlive=Alive(animPtr);
      void* animGo=(animAlive&&FullResourceReload::api.componentGo)?Call(FullResourceReload::api.componentGo,animPtr):nullptr;
      if(!coreAlive||(hadAnimator&&!animAlive)||(animGo&&containsSafe(animGo))){
        try{it->second.pose.Restore(coreAlive?liveCore:nullptr);}catch(...){}
        it=coreFaceOverrides.erase(it);
      }else ++it;
    }
    for(auto it=previewFaceOverrides.begin();it!=previewFaceOverrides.end();){
      void* liveRoot=it->second.root.Get();
      const bool rootAlive=(liveRoot==it->first)&&Alive(liveRoot);
      if(it->first==root||!rootAlive||containsSafe(liveRoot)){
        if(rootAlive)try{it->second.pose.Restore(nullptr);}catch(...){}
        it=previewFaceOverrides.erase(it);
      }else ++it;
    }
    for(auto it=negCoreFaceCache.begin();it!=negCoreFaceCache.end();){
      if(it->second.core.Get()!=it->first||!GameFaceAnimation::CoreReady(it->first))it=negCoreFaceCache.erase(it);
      else ++it;
    }
    ClearFallbackRigMetrics(root);
    // Collect matched Rig* and Animator keys BEFORE erasing rigs so ALL secondary raw-pointer
    // indices (renderers, shapeOwners, solverOwners, skinOwners, anchorBindings, decoOwners, faceRigs)
    // are scrubbed atomically — prevents heap UAF on subsequent Forget()/Hook callbacks during F10/F11!
    std::unordered_set<const Rig*> dyingRigs;
    std::unordered_set<void*> dyingAnimators;
    for(auto& [animPtr,group]:rigs){
      void* liveAnim=group.animator.Get();
      const bool animAlive=(liveAnim==animPtr)&&Alive(liveAnim);
      bool match=!animAlive;
      if(!match){
        for(auto& [pkg,rig]:group.packages){
          void* ownerGo=rig.owner.Get();
          if(ownerGo==root||(ownerGo&&Alive(ownerGo)&&containsSafe(ownerGo))){
            match=true;
            break;
          }
        }
      }
      if(!match&&animAlive&&FullResourceReload::api.componentGo){
        void* animGo=Call(FullResourceReload::api.componentGo,liveAnim);
        if(animGo&&containsSafe(animGo))match=true;
      }
      if(match){
        dyingAnimators.insert(animPtr);
        for(const auto& [pkg,rig]:group.packages)dyingRigs.insert(&rig);
      }
    }
    if(!dyingAnimators.empty()){
      for(auto it=renderers.begin();it!=renderers.end();){
        if(dyingAnimators.count(it->second.animator)||dyingRigs.count(it->second.rig))
          it=renderers.erase(it);
        else ++it;
      }
      for(auto it=skinOwners.begin();it!=skinOwners.end();){
        if(dyingRigs.count(it->second))it=skinOwners.erase(it);
        else ++it;
      }
      for(auto it=shapeOwners.begin();it!=shapeOwners.end();){
        for(auto sit=it->second.begin();sit!=it->second.end();){
          if(dyingRigs.count(*sit))sit=it->second.erase(sit);
          else ++sit;
        }
        if(it->second.empty())it=shapeOwners.erase(it);
        else ++it;
      }
      for(auto it=solverOwners.begin();it!=solverOwners.end();){
        if(dyingAnimators.count(it->second))it=solverOwners.erase(it);
        else ++it;
      }
      for(auto it=PreviewAnimationEffects::decoOwners.begin();it!=PreviewAnimationEffects::decoOwners.end();){
        if(dyingAnimators.count(it->first)||dyingRigs.count(it->second))it=PreviewAnimationEffects::decoOwners.erase(it);
        else ++it;
      }
      for(auto it=anchorBindings.begin();it!=anchorBindings.end();){
        bool drop=false;
        void* rPtr=it->first;
        void* liveR=it->second.renderer.Get();
        if(liveR!=rPtr||!Alive(liveR))drop=true;
        else if(FullResourceReload::api.componentGo){
          void* rGo=Call(FullResourceReload::api.componentGo,liveR);
          if(rGo&&containsSafe(rGo))drop=true;
        }
        if(drop)it=anchorBindings.erase(it);
        else ++it;
      }
      for(auto it=rigs.begin();it!=rigs.end();){
        if(!dyingAnimators.count(it->first)){++it;continue;}
        for(auto& [pkg,rig]:it->second.packages){
          if(rig.display)ClearDisplay(rig);
          ReleaseSkinBounds(rig);
          for(auto& chain:rig.cloth)try{RestoreCloth(chain);}catch(...){}
          if(!rig.faceSkeletons.empty()){
            try{rig.facePose.Restore();}catch(...){}
            if(faceRigs>0)--faceRigs;
            rig.faceSkeletons.clear();
          }
        }
        it->second.active=nullptr;
        it->second.face=nullptr;
        for(const auto& solver:it->second.solvers)solverOwners.erase(solver.first);
        RestoreNativeAnimator(it->second);
        it=rigs.erase(it);
      }
      ++rigProfileSelectionRevision;
    }
    if(!modFaceOwners.empty()){
      std::unordered_set<void*> dyingModFaceAnims;
      for(auto it=modFaceOwners.begin();it!=modFaceOwners.end();){
        void* animPtr=it->first;
        void* liveAnim=it->second.animator.Get();
        const bool animAlive=(liveAnim==animPtr)&&Alive(liveAnim);
        void* ownerGo=it->second.owner.Get();
        bool match=!animAlive||!Alive(ownerGo)||ownerGo==root||containsSafe(ownerGo);
        if(!match&&animAlive&&FullResourceReload::api.componentGo){
          void* animGo=Call(FullResourceReload::api.componentGo,liveAnim);
          if(animGo&&containsSafe(animGo))match=true;
        }
        if(match){
          dyingModFaceAnims.insert(animPtr);
          it=modFaceOwners.erase(it);
        }else ++it;
      }
      if(!dyingModFaceAnims.empty()){
        for(auto it=modFaceRenderers.begin();it!=modFaceRenderers.end();){
          if(dyingModFaceAnims.count(it->second.animator))it=modFaceRenderers.erase(it);
          else ++it;
        }
        ++rigProfileSelectionRevision;
      }
    }
  }catch(...){}
}

void Tail() noexcept {
  if(!OnMainThread())return;
  if(!Entry::active.load(std::memory_order_relaxed)||
     RuntimeControls::panel.modsHidden||
     RuntimeControls::panel.stopping){
    for(auto& [animator,group]:rigs){
      for(auto& [pkg,rig]:group.packages)if(rig.display)ClearDisplay(rig);
    }
    YieldToGame();
    for(auto it=coreFaceOverrides.begin();it!=coreFaceOverrides.end();){
      if(it->second.core.Get()==it->first&&GameFaceAnimation::CoreReady(it->first))it->second.pose.Restore(it->first);
      else it->second.pose.Restore(nullptr);
      it=coreFaceOverrides.erase(it);
    }
    for(auto it=previewFaceOverrides.begin();it!=previewFaceOverrides.end();){
      if(Alive(it->second.root.Get()))try{it->second.pose.Restore(nullptr);}catch(...){}
      it=previewFaceOverrides.erase(it);
    }
    PreviewFace::RetireUnused(0,true);
    GameFaceAnimation::presets.RetireUnused(0,true);
    return;
  }
  EnsureControlsCurrent();
  const bool show=RuntimeControls::panel.open;
  if(anchorBindings.empty()&&rigs.empty()&&coreFaceOverrides.empty()&&previewFaceOverrides.empty()&&
     !RuntimeControls::hasFaceRules&&PreviewFace::requests.empty()&&GameFaceAnimation::presets.requests.empty()&&
     (!show||RuntimeControls::boundAnimations.empty()))return;
  try {
    const auto frame=RuntimeShapes::api.frameIcall?RuntimeShapes::api.frameIcall():
      (RuntimeShapes::api.frame?Scalar<int>(RuntimeShapes::api.frame):0);
    if(!anchorBindings.empty()){
      for(auto i=anchorBindings.begin();i!=anchorBindings.end();){
        auto row=i++;
        if((uintptr_t(row->first)>>4)%64!=unsigned(frame)%64)continue;
        auto renderer=row->second.renderer.Get();
        if(renderer!=row->first||!Alive(renderer)||RuntimeShapes::SourceMesh(renderer)!=row->second.mesh.Get())Forget(row->first);
      }
    }
    std::set<std::pair<std::string,std::string>> active;
    for(auto& [animator,group]:rigs){
      DispatchAnimation(group,Stage::Tail);
      if(group.face){
        auto& face=group.face->facePose;
        if(std::exchange(face.readback.tailPending,false))
          if(auto core=face.core.Get())face.readback.Sample(core,"tail",false);
      }
      if(!show)continue;
      if(group.active&&!group.active->failed&&group.active->clip&&group.active->lastFrame>=0)
        active.emplace(group.active->package,group.active->clip->id);
      if(group.face&&group.face->faceClip&&group.face->facePhase&&group.face->facePose.clip.Get())
        active.emplace(group.face->package,group.face->faceClip->id);
    }
    for(auto it=coreFaceOverrides.begin();it!=coreFaceOverrides.end();){
      auto corePtr=it->first;
      auto& entry=it->second;
      if(entry.core.Get()!=corePtr||!GameFaceAnimation::CoreReady(corePtr)){
        entry.pose.Restore(nullptr);
        it=coreFaceOverrides.erase(it);
        continue;
      }
      AnimatorRigs* group=nullptr;
      const ModFaceOwner* modFace=nullptr;
      bool stageOwned=false;
      void* anim=entry.animator.Get();
      if(!Alive(anim))anim=GameFaceAnimation::CoreAnimator(corePtr);
      if(Alive(anim)){
        stageOwned=RuntimeStage::OwnsLiveAnimator(anim);
        if(auto found=rigs.find(anim);found!=rigs.end())group=&found->second;
        if(auto mf=modFaceOwners.find(anim);mf!=modFaceOwners.end())modFace=&mf->second;
      }
      if(stageOwned||(group&&group->active&&group->active->display)){
        entry.pose.Restore(corePtr);
      }else if(entry.lastSeenFrame!=frame){
        bool coreActive=true;
        if(Alive(anim)&&FullResourceReload::api.componentGo){
          try{
            void* ago=Call(FullResourceReload::api.componentGo,anim);
            if(Alive(ago)&&!RuntimeShapes::ActiveInHierarchy(ago))coreActive=false;
          }catch(...){}
        }
        if(coreActive)ApplyCoreFaceOverride(corePtr,group,modFace,frame);
      }
      if(entry.pose.dirtyBones.empty()&&frame-entry.lastSeenFrame>120){it=coreFaceOverrides.erase(it);continue;}
      ++it;
    }
    UpdatePreviewFaceOverrides(frame);
    if(!PreviewFace::requests.empty())PreviewFace::RetireUnused(frame);
    if(!GameFaceAnimation::presets.requests.empty())GameFaceAnimation::presets.RetireUnused(frame);
    if(show&&active!=RuntimeControls::boundAnimations){
      RuntimeControls::boundAnimations=std::move(active);
      RuntimeControls::PublishPanel(false);
    }
  }catch(const std::exception& error){Log("[GAME-ANIMATION-GAP] panel=%s",error.what());}
}

struct CachedRootMetrics {
  Ref root;
  EiemRigProfile::Metrics metrics;
  uint64_t revision=~uint64_t(0);
};
std::map<void*,CachedRootMetrics> fallbackRigMetrics;
void ClearFallbackRigMetrics(void* root) noexcept { fallbackRigMetrics.erase(root); }

EiemRigProfile::Metrics MeasureTransformHierarchy(void* rootTr,const std::string& code,const std::string& authorId) noexcept {
  EiemRigProfile::Metrics empty;
  empty.code=code;
  empty.authorId=authorId;
  if(!Alive(rootTr)||!api.worldPosition||!RuntimeShapes::api.name||
     !FullResourceReload::api.childCount||!FullResourceReload::api.getChild)return empty;
  try {
    auto readWorldPosFast=[&](void* tr)->std::array<float,3>{
      if(UnityApi::trWorldPosGetIcall){
        ::Vector3 v{};
        UnityApi::trWorldPosGetIcall(tr,&v);
        return {v.x,v.y,v.z};
      }
      return RuntimeBones::ReadWorldPos(tr,api.worldPosition);
    };
    const auto rootPos=readWorldPosFast(rootTr);
    float invScale=1.f;
    if(UnityApi::trLossyScaleIcall||api.lossyScale){
      std::array<float,3> sc{1.f,1.f,1.f};
      if(UnityApi::trLossyScaleIcall){
        ::Vector3 v{};
        UnityApi::trLossyScaleIcall(rootTr,&v);
        sc={v.x,v.y,v.z};
      }else{
        sc=Scalar<std::array<float,3>>(api.lossyScale,rootTr);
      }
      const float avg=(std::fabs(sc[0])+std::fabs(sc[1])+std::fabs(sc[2]))/3.f;
      if(std::isfinite(avg)&&avg>0.05f&&avg<20.f)invScale=1.f/avg;
    }
    auto normPos=[&](const std::array<float,3>& p)->std::array<float,3>{
      return {rootPos[0]+(p[0]-rootPos[0])*invScale,
              rootPos[1]+(p[1]-rootPos[1])*invScale,
              rootPos[2]+(p[2]-rootPos[2])*invScale};
    };
    std::vector<std::pair<std::string,std::array<float,3>>> landmarks;
    landmarks.reserve(12);
    uint16_t seenMask=0;
    std::vector<void*> queue;
    queue.reserve(64);
    queue.push_back(rootTr);
    size_t visited=0;
    constexpr size_t maxNodes=1024;
    for(size_t head=0;head<queue.size()&&visited<maxNodes;++head){
      auto node=queue[head];
      if(!Alive(node))continue;
      ++visited;
      if(head>0){
        auto name=String(Call(RuntimeShapes::api.name,node));
        const auto lm=EiemRigProfile::Detail::ClassifyBoneName(name);
        if(lm!=EiemRigProfile::Detail::Landmark::None){
          const uint16_t bit=uint16_t(1u<<static_cast<unsigned>(lm));
          if((seenMask&bit)==0){
            seenMask|=bit;
            landmarks.emplace_back(std::move(name),normPos(readWorldPosFast(node)));
            if(landmarks.size()>=10)break;
          }
        }
      }
      const auto count=Scalar<int>(FullResourceReload::api.childCount,node);
      for(int i=0;i<count&&queue.size()<maxNodes;++i){
        void* args[]={&i};
        auto child=Call(FullResourceReload::api.getChild,node,args);
        if(Alive(child))queue.push_back(child);
      }
    }
    auto out=EiemRigProfile::ComputeMetricsFromBones(rootPos,landmarks,code,authorId);
    if(!out.code.empty())out.bodyType=ResolveBodyType(out.code);
    return out;
  }catch(const std::exception& error){
    Log("[RIG-PROFILE-GAP] measure=%s",error.what());
    return empty;
  }
}

// Zero-BFS fast path when Stage already indexed the skeleton's leaf bones on spawn!
EiemRigProfile::Metrics MeasureFromLeafBones(void* rootTr,
                                             const std::map<std::string,Ref>& leafBones,
                                             const std::string& code,
                                             const std::string& authorId) noexcept {
  EiemRigProfile::Metrics empty;
  empty.code=code;
  empty.authorId=authorId;
  if(!Alive(rootTr)||!api.worldPosition)return empty;
  try {
    auto readWorldPosFast=[&](void* tr)->std::array<float,3>{
      if(UnityApi::trWorldPosGetIcall){
        ::Vector3 v{};
        UnityApi::trWorldPosGetIcall(tr,&v);
        return {v.x,v.y,v.z};
      }
      return RuntimeBones::ReadWorldPos(tr,api.worldPosition);
    };
    const auto rootPos=readWorldPosFast(rootTr);
    float invScale=1.f;
    if(UnityApi::trLossyScaleIcall||api.lossyScale){
      std::array<float,3> sc{1.f,1.f,1.f};
      if(UnityApi::trLossyScaleIcall){
        ::Vector3 v{};
        UnityApi::trLossyScaleIcall(rootTr,&v);
        sc={v.x,v.y,v.z};
      }else{
        sc=Scalar<std::array<float,3>>(api.lossyScale,rootTr);
      }
      const float avg=(std::fabs(sc[0])+std::fabs(sc[1])+std::fabs(sc[2]))/3.f;
      if(std::isfinite(avg)&&avg>0.05f&&avg<20.f)invScale=1.f/avg;
    }
    std::vector<std::pair<std::string,std::array<float,3>>> landmarks;
    landmarks.reserve(12);
    for(const auto& [leafLower,ref]:leafBones){
      if(!EiemRigProfile::IsLandmarkBoneName(leafLower))continue;
      void* tr=ref.Get();
      if(!Alive(tr))continue;
      const auto wp=readWorldPosFast(tr);
      landmarks.emplace_back(leafLower,std::array<float,3>{
          rootPos[0]+(wp[0]-rootPos[0])*invScale,
          rootPos[1]+(wp[1]-rootPos[1])*invScale,
          rootPos[2]+(wp[2]-rootPos[2])*invScale});
      if(landmarks.size()>=10)break;
    }
    auto out=EiemRigProfile::ComputeMetricsFromBones(rootPos,landmarks,code,authorId);
    if(!out.code.empty())out.bodyType=ResolveBodyType(out.code);
    return out;
  }catch(const std::exception& error){
    Log("[RIG-PROFILE-GAP] measure-leaf=%s",error.what());
    return empty;
  }
}

void RefreshRigMetrics(AnimatorRigs& group) noexcept {
  const auto rev=FullResourceReload::ownerRevision;
  if(group.rigMetrics.valid&&group.rigMetricsRevision==rev&&!group.rigMetrics.code.empty())return;
  try {
    auto animator=group.animator.Get();
    if(!Alive(animator))return;
    const auto code=IdentifyCharacter(animator,group.displayFaceCore.Get(),&group);
    if(!group.rigMetrics.valid&&api.componentTransform){
      auto rootTr=Call(api.componentTransform,animator);
      auto measured=MeasureTransformHierarchy(rootTr,code,{});
      if(measured.valid){
        group.rigMetrics=std::move(measured);
        Log("[RIG-PROFILE-METRICS] animator=%p code=%s height=%.3f hip=%.3f shoulder=%.3f leg=%.3f",
            animator,group.rigMetrics.code.c_str(),group.rigMetrics.height,
            group.rigMetrics.hipHeight,group.rigMetrics.shoulderWidth,group.rigMetrics.legLength);
      }
    }
    if(!code.empty()){
      group.rigMetrics.code=code;
      if(group.rigMetrics.bodyType.empty())group.rigMetrics.bodyType=ResolveBodyType(code);
    }
    group.rigMetricsRevision=rev;
  }catch(const std::exception& error){
    Log("[RIG-PROFILE-GAP] refresh=%s",error.what());
  }
}

EiemRigProfile::Metrics ActiveMetricsForPackage(const std::string& packageId) noexcept {
  auto groupActive=[](const AnimatorRigs& group) noexcept -> bool {
    if(!Alive(group.animator.Get()))return false;
    for(const auto& [pkg,rig]:group.packages){
      if(IsRigRootActive(rig.owner.Get()))return true;
    }
    return false;
  };
  for(auto& [key,group]:rigs){
    if(group.active&&group.active->package==packageId&&groupActive(group)){
      RefreshRigMetrics(group);
      return group.rigMetrics;
    }
  }
  for(auto& [key,group]:rigs){
    if(group.packages.count(packageId)&&groupActive(group)){
      RefreshRigMetrics(group);
      return group.rigMetrics;
    }
  }
  AnimatorRigs* anyLive=nullptr;
  for(auto& [key,group]:rigs){
    if(!groupActive(group))continue;
    if(group.active){RefreshRigMetrics(group);return group.rigMetrics;}
    if(!anyLive)anyLive=&group;
  }
  if(anyLive){RefreshRigMetrics(*anyLive);return anyLive->rigMetrics;}

  // Standalone type=logic Mods may run without any skin Mod bound to RuntimeGameBones::rigs.
  // Inspect active live character roots from FullResourceReload (cached per ownerRevision).
  if(FullResourceReload::api.goTransform&&api.worldPosition){
    const auto rev=FullResourceReload::ownerRevision;
    static uint64_t lastPruneRev=~uint64_t(0);
    if(lastPruneRev!=rev){
      lastPruneRev=rev;
      for(auto it=fallbackRigMetrics.begin();it!=fallbackRigMetrics.end();){
        if(it->second.root.Get()!=it->first||!Alive(it->first))it=fallbackRigMetrics.erase(it);
        else ++it;
      }
    }
    auto probeRoot=[&](void* rootGo,const std::string& path)->std::optional<EiemRigProfile::Metrics>{
      if(!IsRigRootActive(rootGo))return {};
      auto& entry=fallbackRigMetrics[rootGo];
      if(entry.root.Get()==rootGo&&(entry.metrics.valid||entry.revision==rev)){
        if(entry.metrics.code.empty()){
          std::string code=PreviewFace::CharacterName(path);
          if(code.empty())code=EiemCharacterMods::Character(path);
          if(code.empty()&&RuntimeShapes::api.name)code=CharacterFromObjectName(String(Call(RuntimeShapes::api.name,rootGo)));
          if(!code.empty()){
            entry.metrics.code=code;
            entry.metrics.bodyType=ResolveBodyType(code);
          }
        } else if(entry.metrics.bodyType.empty()){
          entry.metrics.bodyType=ResolveBodyType(entry.metrics.code);
        }
        entry.revision=rev;
        if(entry.metrics.valid||!entry.metrics.code.empty())return entry.metrics;
        return {};
      }
      std::string code=PreviewFace::CharacterName(path);
      if(code.empty())code=EiemCharacterMods::Character(path);
      if(code.empty()&&RuntimeShapes::api.name)code=CharacterFromObjectName(String(Call(RuntimeShapes::api.name,rootGo)));
      if(const auto bt=EiemCharacterMods::BodyType(path);!bt.empty()&&!code.empty())RecordBodyType(code,bt);
      auto rootTr=Call(FullResourceReload::api.goTransform,rootGo);
      auto measured=MeasureTransformHierarchy(rootTr,code,{});
      entry.root=Ref::Make(rootGo,true);
      entry.metrics=measured;
      entry.revision=rev;
      if(!measured.valid&&code.empty())return {};
      return measured;
    };
    for(const auto& [rootPtr,model]:FullResourceReload::liveUIModels){
      if(model.root.Get()!=rootPtr)continue;
      if(auto m=probeRoot(rootPtr,model.path))return *m;
    }
    for(const auto& [partPtr,live]:FullResourceReload::liveParts){
      if(auto m=probeRoot(live.root.Get(),live.path))return *m;
    }
  }
  return {};
}

void SyncRigProfiles() noexcept {
  if(!RuntimeControls::controlGraph||RuntimeControls::panel.modsHidden||RuntimeControls::panel.stopping||
     RuntimeControls::nativeSceneLoading)return;
  // Hit-only idle gate: skip 30-frame liveUIModels/liveParts polling & skeleton BFS unless the user
  // opens the Ins panel or an active Stage / custom animation is running!
  if(!RuntimeControls::panel.open.load(std::memory_order_relaxed)&&
     !RuntimeStage::HasAnyActiveStage()&&!HasAnyCustomAnimated())return;
  // Gate the 30-frame probe completely when no loaded package declares [RigProfile] sections.
  static uint64_t cachedHasProfilesRev=~uint64_t(0);
  static bool cachedHasAnyRigProfiles=false;
  if(cachedHasProfilesRev!=RuntimeControls::revision){
    cachedHasProfilesRev=RuntimeControls::revision;
    cachedHasAnyRigProfiles=false;
    for(const auto& p:*RuntimeControls::controlGraph){
      if(p.program&&!p.program->rigProfiles.empty()){cachedHasAnyRigProfiles=true;break;}
    }
  }
  if(!cachedHasAnyRigProfiles)return;
  // Event-driven gate + lightweight 30-frame active-operator poll so 1/2/3/4 pooled squad switches
  // update [RigProfile] cleanly even when ownerRevision doesn't change!
  static uint64_t lastOwnerRev=~uint64_t(0),lastCtrlRev=~uint64_t(0);
  static uint64_t lastRigSelection=~uint64_t(0),lastActiveSig=~uint64_t(0);
  static int lastActiveProbeFrame=-100;
  const int curFrame=RuntimeShapes::lastFrame;
  bool activeSigChanged=false;
  if(curFrame-lastActiveProbeFrame>=30||curFrame<lastActiveProbeFrame){
    lastActiveProbeFrame=curFrame;
    uint64_t sig=14695981039346656037ull;
    auto mix=[&](void* p){ sig=(sig^reinterpret_cast<uintptr_t>(p))*1099511628211ull; };
    for(const auto& [rootPtr,model]:FullResourceReload::liveUIModels)
      if(model.root.Get()==rootPtr&&IsRigRootActive(rootPtr))mix(rootPtr);
    for(const auto& [partPtr,live]:FullResourceReload::liveParts)
      if(auto r=live.root.Get();IsRigRootActive(r))mix(r);
    if(sig!=lastActiveSig){lastActiveSig=sig;activeSigChanged=true;}
  }
  if(!activeSigChanged&&
     lastOwnerRev==FullResourceReload::ownerRevision&&
     lastCtrlRev==RuntimeControls::revision&&
     lastRigSelection==rigProfileSelectionRevision)return;
  lastOwnerRev=FullResourceReload::ownerRevision;
  lastCtrlRev=RuntimeControls::revision;
  lastRigSelection=rigProfileSelectionRevision;
  bool publish=false;
  for(const auto& p:*RuntimeControls::controlGraph){
    auto playerIt=RuntimeControls::animations.find(p.id);
    if(playerIt==RuntimeControls::animations.end())continue;
    auto& player=playerIt->second;
    if(!p.program||p.program->rigProfiles.empty()){
      if(!player.activeProfile.empty()){
        player.SetActiveProfile(p,{});
        RuntimeControls::Changed(p.id);
        publish=true;
      }
      continue;
    }
    const auto metrics=ActiveMetricsForPackage(p.id);
    const auto nextProfile=EiemRigProfile::Evaluate(p.program->rigProfiles,metrics);
    if(nextProfile==player.activeProfile)continue;
    try {
      if(player.SetActiveProfile(p,nextProfile)){
        RuntimeControls::Changed(p.id);
        publish=true;
        Log("[RIG-PROFILE] mod=%s code=%s bodyType=%s height=%.3f profile=%s",
            p.id.c_str(),metrics.code.c_str(),
            metrics.bodyType.empty()?"-":metrics.bodyType.c_str(),metrics.height,
            nextProfile.empty()?"(default)":nextProfile.c_str());
      }
    }catch(const std::exception& error){
      Log("[RIG-PROFILE-GAP] mod=%s profile=%s reason=%s",p.id.c_str(),nextProfile.c_str(),error.what());
    }
  }
  if(publish)RuntimeControls::PublishPanel(false);
}

void Install(void** assemblies,size_t count) {
  if(!RuntimeShapes::enabled)return;
  useDisplayPlayback=true;
  auto klass=[&](const char* ns,const char* name){return FindClass(ns,name,assemblies,count);};
  auto animator=klass("UnityEngine","Animator");
  auto ik=klass("RootMotion.FinalIK","BipedIK");
  auto cloth=klass("BeyondDynamicBone","ClothManager");
  if(ik)Entry::Install(ik,"UpdateSolver",{},"System.Void",false,(void*)SolveIk,(void**)&originalIk);
  if(animator)Entry::Install(animator,"Internal_CallAfterUpdateGraph",{"UnityEngine.Animator"},"System.Void",true,
                             (void*)GraphUpdated,(void**)&originalGraph);
  if(cloth)Entry::Install(cloth,"ClothUpdate",{},"System.Void",false,(void*)UpdateCloth,(void**)&originalCloth);
  try {
    auto component=klass("UnityEngine","Component");
    auto gameObject=klass("UnityEngine","GameObject");
    auto skin=klass("UnityEngine","SkinnedMeshRenderer");
    auto behaviour=klass("UnityEngine","Behaviour");
    auto transform=RuntimeShapes::api.transformClass;
    auto state=klass("UnityEngine","AnimatorStateInfo");
    auto transition=klass("UnityEngine","AnimatorTransitionInfo");
    Require(animator&&ik&&component&&behaviour&&transform&&state&&transition&&originalIk&&
            FullResourceReload::api.componentGo&&FullResourceReload::api.components&&FullResourceReload::api.isChild,
            "game animation pose or IK boundary unavailable");
    auto type=[](void* value){return Ref::Make(il2cpp_type_get_object(il2cpp_class_get_type(value)),false);};
    Api next;
    next.animatorType=type(animator);
    next.ikType=type(ik);
    if(skin&&gameObject){
      next.skinType=type(skin);
      next.localComponents=Exact(gameObject,"GetComponents",{"System.Type"},"UnityEngine.Component[]",false);
      next.updateWhenOffscreen=Exact(skin,"get_updateWhenOffscreen",{},"System.Boolean",false);
      if(next.updateWhenOffscreen)
        next.setUpdateWhenOffscreen=Exact(skin,"set_updateWhenOffscreen",{"System.Boolean"},"System.Void",false);
    }
    next.parentComponent=Exact(component,"GetComponentInParent",{"System.Type","System.Boolean"},"UnityEngine.Component",false);
    next.includeInactive=next.parentComponent!=nullptr;
    if(!next.parentComponent)
      next.parentComponent=Exact(component,"GetComponentInParent",{"System.Type"},"UnityEngine.Component",false);
    next.componentTransform=Exact(component,"get_transform",{},"UnityEngine.Transform",false);
    next.active=Exact(behaviour,"get_isActiveAndEnabled",{},"System.Boolean",false);
    next.animatorEnabled=Exact(behaviour,"get_enabled",{},"System.Boolean",false);
    next.setAnimatorEnabled=Exact(behaviour,"set_enabled",{"System.Boolean"},"System.Void",false);
    next.keepAnimatorState=Exact(animator,"get_keepAnimatorStateOnDisable",{},"System.Boolean",false);
    if(next.keepAnimatorState)
      next.setKeepAnimatorState=Exact(animator,"set_keepAnimatorStateOnDisable",{"System.Boolean"},"System.Void",false);
    next.initialized=Exact(animator,"get_isInitialized",{},"System.Boolean",false);
    next.layers=Exact(animator,"get_layerCount",{},"System.Int32",false);
    next.state=Exact(animator,"GetCurrentAnimatorStateInfo",{"System.Int32"},"UnityEngine.AnimatorStateInfo",false);
    next.next=Exact(animator,"GetNextAnimatorStateInfo",{"System.Int32"},"UnityEngine.AnimatorStateInfo",false);
    next.transition=Exact(animator,"GetAnimatorTransitionInfo",{"System.Int32"},"UnityEngine.AnimatorTransitionInfo",false);
    next.inTransition=Exact(animator,"IsInTransition",{"System.Int32"},"System.Boolean",false);
    next.hash=FullResourceReload::Field(state,"m_FullPath","System.Int32");
    next.phase=FullResourceReload::Field(state,"m_NormalizedTime","System.Single");
    next.loop=FullResourceReload::Field(state,"m_Loop","System.Int32");
    next.transitionPhase=FullResourceReload::Field(transition,"m_NormalizedTime","System.Single");
    next.position=Exact(transform,"get_localPosition",{},"UnityEngine.Vector3",false);
    next.rotation=Exact(transform,"get_localRotation",{},"UnityEngine.Quaternion",false);
    next.scale=Exact(transform,"get_localScale",{},"UnityEngine.Vector3",false);
    next.worldPosition=Exact(transform,"get_position",{},"UnityEngine.Vector3",false);
    next.lossyScale=Exact(transform,"get_lossyScale",{},"UnityEngine.Vector3",false);
    Require(next.animatorType.Get()&&next.ikType.Get()&&next.parentComponent&&next.componentTransform&&next.active&&
            next.initialized&&next.layers&&next.state&&next.next&&next.transition&&next.inTransition&&
            next.position&&next.rotation&&next.scale,"game animation metadata unavailable");
    api=std::move(next);
    DisplayPose::Install(assemblies,count);
    PreviewAnimationEffects::Install(assemblies,count);
    NativeSpecialIdle::Install(assemblies,count);
    RuntimeClothLayers::Bind(assemblies,count);
    auto face=klass("Beyond.Gameplay.Core","SkeletalMorphCore");
    if(GameFaceAnimation::Bind(assemblies,count,face)){
      PreviewFace::Install(assemblies,count);
      if(Entry::Install(face,"Update",{"System.Single"},"System.Void",false,(void*)FaceUpdated,(void**)&originalFace))
        Log("[GAME-FACE-READY] native SkeletalMorph curves");
    }
    GameAnimationCloth::Bind(assemblies,count);
    GameAnimationCloth::BindMagica(assemblies,count);
    GameAnimationCloth::InstallProjection(assemblies,count);
    if(GameAnimationCloth::InstallMagicaJobs(assemblies,count)){
      auto manager=klass("MagicaCloth","MagicaPhysicsManager");
      GameAnimationCloth::magicaProjectionReady=Entry::Install(manager,"DefaultUpdate",{},"System.Void",false,
          (void*)UpdateMagicaCloth,(void**)&originalMagicaCloth);
    }
    Log("[GAME-ANIMATION-READY] clock=Animator boneInput=preIK displayGraph=%d beyondCloth=%d magicaCloth=%d",
        int(originalGraph!=nullptr),int(originalCloth!=nullptr&&GameAnimationCloth::api.type.Get()),
        int(GameAnimationCloth::magicaProjectionReady));
  } catch(const std::exception& error) {Log("[GAME-ANIMATION-GAP] install=%s",error.what());}
}
bool ResolveCameraAnchorRig(
    const std::string& packageId, float heightRef,
    void* componentTransformFn, void* getPositionFn, void* getRotationFn,
    std::array<float, 3>& outPos, std::array<float, 4>& outRot, float& outHeightScale) {
  auto containsAsciiInsensitive = [](const std::string& hay, const char* needle) {
    const size_t nlen = std::strlen(needle);
    if (nlen == 0 || hay.size() < nlen) return false;
    for (size_t i = 0; i + nlen <= hay.size(); ++i) {
      bool ok = true;
      for (size_t j = 0; j < nlen; ++j) {
        if (std::tolower(static_cast<unsigned char>(hay[i + j])) !=
            std::tolower(static_cast<unsigned char>(needle[j]))) {
          ok = false; break;
        }
      }
      if (ok) return true;
    }
    return false;
  };
  auto rigEligible = [](const Rig* r, bool requireWorld) noexcept -> bool {
    if (!r) return false;
    void* owner = r->owner.Get();
    if (!IsRigRootActive(owner)) return false;
    if (requireWorld && FullResourceReload::liveUIModels.count(owner)) return false;
    return true;
  };
  void* anchorAnimator = nullptr;
  const Rig* anchorRig = nullptr;
  for (bool requireWorld : {true, false}) {
    if (anchorAnimator) break;
    for (const auto& [key, group] : rigs) {
      auto anim = group.animator.Get();
      if (!RuntimeShapes::Alive(anim)) continue;
      if (group.active && group.active->package == packageId && rigEligible(group.active, requireWorld)) {
        anchorAnimator = anim; anchorRig = group.active; break;
      }
    }
    if (!anchorAnimator) {
      for (const auto& [key, group] : rigs) {
        auto anim = group.animator.Get();
        if (!RuntimeShapes::Alive(anim)) continue;
        auto found = group.packages.find(packageId);
        if (found != group.packages.end() && rigEligible(&found->second, requireWorld)) {
          anchorAnimator = anim; anchorRig = &found->second; break;
        }
      }
    }
    if (!anchorAnimator) {
      for (const auto& [key, group] : rigs) {
        auto anim = group.animator.Get();
        if (!RuntimeShapes::Alive(anim)) continue;
        if (group.active && rigEligible(group.active, requireWorld)) {
          anchorAnimator = anim; anchorRig = group.active; break;
        }
        if (!anchorAnimator) {
          for (const auto& [pkg, rig] : group.packages) {
            if (rigEligible(&rig, requireWorld)) { anchorAnimator = anim; anchorRig = &rig; break; }
          }
        }
      }
    }
  }
  if (!anchorAnimator) return false;
  auto tr = RuntimeShapes::Call(componentTransformFn, anchorAnimator);
  if (!RuntimeShapes::Alive(tr)) return false;
  outPos = RuntimeBones::ReadWorldPos(tr, getPositionFn);
  outRot = EiemCameraAnimation::NormalizeQuat(RuntimeBones::ReadWorldRot(tr, getRotationFn));
  if (heightRef > 0.f) {
    float measuredH = 0.f;
    auto it = rigs.find(anchorAnimator);
    if (it != rigs.end()) {
      RefreshRigMetrics(it->second);
      if (it->second.rigMetrics.valid && it->second.rigMetrics.height > 0.4)
        measuredH = float(it->second.rigMetrics.height);
    }
    if (measuredH <= 0.4f && anchorRig) {
      for (const auto& [target, bone] : anchorRig->bones) {
        if (!containsAsciiInsensitive(target.second, "head")) continue;
        auto boneTr = bone.transform.Get();
        if (!RuntimeShapes::Alive(boneTr)) continue;
        const auto headPos = RuntimeBones::ReadWorldPos(boneTr, getPositionFn);
        const float h = headPos[1] - outPos[1];
        if (std::isfinite(h) && h >= 0.4f && h <= 3.0f) {
          measuredH = h; break;
        }
      }
    }
    if (measuredH >= 0.4f && measuredH <= 3.0f)
      outHeightScale = std::clamp(measuredH / heightRef, 0.5f, 2.0f);
  }
  return true;
}
} // namespace RuntimeGameBones

namespace GameAnimationCloth {
EiemAuthorBoneAnimation::TransformSample ReadNativePose(void* transform) {
  return RuntimeGameBones::ReadPose(transform);
}
}
} // namespace Entry
