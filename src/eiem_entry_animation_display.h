#pragma once
namespace Entry {
namespace RuntimeGameBones { void* AnimatorType() noexcept; }

namespace RuntimeGameBones::DisplayPose {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using EiemAuthorBoneAnimation::TransformSample;

#ifndef EIEM_DISPLAY_POSE_TYPES_DEFINED
struct Api {
  void *transformClass=nullptr,*setArrayItem=nullptr,*cloneArray=nullptr;
  void *culling=nullptr,*setCulling=nullptr,*setActive=nullptr;
  void *getLocalPos=nullptr,*getLocalRot=nullptr,*getLocalScale=nullptr;
  void *hasTransformHierarchy=nullptr,*deoptimizeHierarchy=nullptr;
  void (*setTransformHierarchyInternalIcall)(void*,unsigned char)=nullptr;
  void (*setOptimizedAvatarDataSetIcall)(void*,unsigned char)=nullptr;
};
#endif
Api api;
using GetBones=void*(*)(void*);
using SetBones=void(*)(void*,void*);
using GetWeight=float(*)(void*,int);
using SetWeight=void(*)(void*,int,float);
GetBones originalGet=nullptr;
SetBones originalSet=nullptr;
struct TransformApi {GetBones get=nullptr;SetBones set=nullptr;};
#ifndef EIEM_DISPLAY_POSE_TYPES_DEFINED
enum RootSlot {RootBone,SkinningRoot,RootCount};
#endif
std::array<TransformApi,RootCount> rootApis;
GetWeight originalGetWeight=nullptr;
SetWeight originalSetWeight=nullptr;
bool enabled=false;

#ifndef EIEM_DISPLAY_POSE_TYPES_DEFINED
struct Palette {
  struct Weight {float native,applied;};
  struct Root {Ref native,display;bool installed=false;};
  Ref renderer,native,display,mesh;
  bool installed=false;
  std::map<int,Weight> weights;
  std::array<Root,RootCount> roots;
  bool dirty=false;
};
#endif
std::map<void*,Palette*> installed;
std::atomic<bool> hasInstalled{false};
std::atomic<bool> hasWeightOverrides{false};
uint64_t topologyRevision=0;
uint64_t TopologyRevision() noexcept {return topologyRevision;}

void* InstalledNativeBones(void* renderer) noexcept {
  if(!hasInstalled.load(std::memory_order_relaxed))return nullptr;
  auto it=installed.find(renderer);
  if(it!=installed.end()&&it->second->installed)return it->second->native.Get();
  return nullptr;
}
void* InstalledNativeRootBone(void* renderer) noexcept {
  if(!hasInstalled.load(std::memory_order_relaxed))return nullptr;
  auto it=installed.find(renderer);
  if(it!=installed.end()&&it->second->roots[RootBone].installed)return it->second->roots[RootBone].native.Get();
  return nullptr;
}

bool OnUnityThread() noexcept {
  return UnityApi::OnMainThreadFast();
}

void* GetNativeBones(void* renderer) {
  if(!hasInstalled.load(std::memory_order_relaxed))return originalGet(renderer);
  if(OnUnityThread()&&!RuntimeShapes::IsCaptureScopeActive()){
    auto found=installed.find(renderer);
    if(found!=installed.end()&&found->second->installed&&found->second->native.Get())try{return Call(api.cloneArray,found->second->native.Get());}
    catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] copy native palette=%s",error.what());}
  }
  return originalGet(renderer);
}

float GetNativeWeight(void* renderer,int index) {
  if(!hasWeightOverrides.load(std::memory_order_relaxed))return originalGetWeight(renderer,index);
  if(OnUnityThread()&&!RuntimeShapes::IsCaptureScopeActive()){
    auto binding=installed.find(renderer);
    if(binding!=installed.end()){
      auto weight=binding->second->weights.find(index);
      if(weight!=binding->second->weights.end())return weight->second.native;
    }
  }
  return originalGetWeight(renderer,index);
}

void SetNativeWeight(void* renderer,int index,float value) {
  if(!hasWeightOverrides.load(std::memory_order_relaxed)){originalSetWeight(renderer,index,value);return;}
  if(OnUnityThread()&&!RuntimeShapes::IsCaptureScopeActive()){
    auto binding=installed.find(renderer);
    if(binding!=installed.end()){
      auto weight=binding->second->weights.find(index);
      if(weight!=binding->second->weights.end()){
        weight->second.native=value;
        return;
      }
    }
  }
  originalSetWeight(renderer,index,value);
}

bool SamePalette(void* left,void* right) {
  if(left==right)return true;
  if(!left||!right)return false;
  size_t n1=0,n2=0;
  if(!ArrayLength(left,&n1)||!ArrayLength(right,&n2)||n1!=n2)return false;
  return n1==0||std::memcmp(static_cast<const char*>(left)+32,static_cast<const char*>(right)+32,n1*sizeof(void*))==0;
}

void SetNativeBones(void* renderer,void* bones) {
  if(!hasInstalled.load(std::memory_order_relaxed)){originalSet(renderer,bones);return;}
  const bool inCapture=RuntimeShapes::IsCaptureScopeActive();
  bool wasInstalled=false;
  if(OnUnityThread()){
    auto found=installed.find(renderer);
    if(found!=installed.end()){
      wasInstalled=true;
      if(!inCapture)try {
        const auto& palette=*found->second;
        // A native get/set round trip can happen after the display pose is
        // published. Only a different mesh or palette requires a rebind.
        if(palette.installed&&palette.renderer.Get()==renderer&&palette.native.Get()&&
           SamePalette(bones,palette.native.Get())&&
           palette.mesh.Get()==RuntimeShapes::SourceMesh(renderer))return;
      }catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] compare native palette=%s",error.what());}
    }
  }
  originalSet(renderer,bones);
  if(!wasInstalled||inCapture)return;
  auto found=installed.find(renderer);
  if(found==installed.end())return;
  found->second->installed=false;
  found->second->dirty=true;
}

template<RootSlot slot>
void* GetNativeRoot(void* renderer) {
  if(!hasInstalled.load(std::memory_order_relaxed))return rootApis[slot].get(renderer);
  if(OnUnityThread()&&!RuntimeShapes::IsCaptureScopeActive()){
    auto found=installed.find(renderer);
    if(found!=installed.end()&&found->second->roots[slot].installed)
      return found->second->roots[slot].native.Get();
  }
  return rootApis[slot].get(renderer);
}

template<RootSlot slot>
void SetNativeRoot(void* renderer,void* transform) {
  if(!hasInstalled.load(std::memory_order_relaxed)){rootApis[slot].set(renderer,transform);return;}
  const bool inCapture=RuntimeShapes::IsCaptureScopeActive();
  if(OnUnityThread()&&!inCapture){
    auto found=installed.find(renderer);
    if(found!=installed.end()){
      auto& root=found->second->roots[slot];
      if(root.installed&&transform==root.native.Get())return;
      root.installed=false;
      found->second->dirty=true;
    }
  }
  rootApis[slot].set(renderer,transform);
}

Ref MakePalette(const std::vector<void*>& slots) {
  auto array=Ref::Make(il2cpp_array_new(api.transformClass,slots.size()),false);
  Require(array.Get(),"display bone palette allocation failed");
  for(size_t i=0;i<slots.size();++i){
    int index=int(i);
    void* args[]={slots[i],&index};
    Call(api.setArrayItem,array.Get(),args);
  }
  return array;
}

#ifndef EIEM_DISPLAY_POSE_TYPES_DEFINED
struct Node {Ref source,display;};
struct Binding;
#endif
std::vector<Binding*> activeBindings;
std::map<void*,void*> activeSourceToDisplay;

#ifndef EIEM_DISPLAY_POSE_TYPES_DEFINED
struct Binding {
  Ref animator,animatorRoot,root;
  std::map<void*,Node> nodes;
  std::map<void*,Palette> palettes;
  std::optional<int> previousCulling;
  bool published=false;
  mutable int verifiedFrame=-2;
  mutable bool verifiedResult=false;
  mutable std::vector<void*> liveDrivenSources;
  mutable uint64_t liveDrivenRev=~uint64_t(0);
  mutable std::vector<void*> passiveAuthorSources;
  mutable uint64_t passiveAuthorRev=~uint64_t(0);

  ~Binding();
  Binding()=default;
  Binding(const Binding&)=delete;
  Binding& operator=(const Binding&)=delete;

  void Reset() noexcept;
  void Publish();
  bool IsPublished() const noexcept;
  bool ReadyOrPrepared() const;
  bool Current() const;
  void* Target(void* source) const;
  void SetShape(void* renderer,int index,float value);
  void* CopyBranch(void* source,void* animatorRoot,void* displayRoot,
                   const std::function<TransformSample(void*)>& readPose);
  void Prepare(void* ownerAnimator,void* ownerAnimatorRoot,const std::vector<void*>& renderers,
               const std::function<TransformSample(void*)>& readPose);
  void CopyUnkeyed(const std::set<void*>& keyed,
                   const std::function<TransformSample(void*)>& readPose);
};
#endif

Binding::~Binding(){Reset();}

void Binding::Reset() noexcept {
  activeBindings.erase(std::remove(activeBindings.begin(),activeBindings.end(),this),activeBindings.end());
  bool removedMaps=false;
  for(const auto& [source,node]:nodes){
    auto it=activeSourceToDisplay.find(source);
    if(it!=activeSourceToDisplay.end()&&it->second==node.display.Get()){
      activeSourceToDisplay.erase(it);
      removedMaps=true;
    }
  }
  if(!RuntimeShapes::managedAlive)return;
  published=false;
  verifiedFrame=-2;verifiedResult=false;
  if(removedMaps)++topologyRevision;
  // Reparent any custom [AttachEffect*] instances back onto native bones BEFORE destroying
  // the display root GameObject so Unity DestroyImmediate never destroys active effects.
  if(removedMaps)RuntimeAttachments::SyncDisplayParents();
  for(auto& [renderer,palette]:palettes){
    if(auto found=installed.find(renderer);found!=installed.end()&&found->second==&palette)installed.erase(found);
    try{
      if(palette.renderer.Get()!=renderer||!Alive(renderer))continue;
      if(palette.mesh.Get()==RuntimeShapes::SourceMesh(renderer))for(const auto& [index,weight]:palette.weights)
        if(originalGetWeight(renderer,index)==weight.applied)originalSetWeight(renderer,index,weight.native);
      if(palette.installed&&palette.native.Get())originalSet(renderer,palette.native.Get());
      for(size_t slot=0;slot<palette.roots.size();++slot){
        auto& root=palette.roots[slot];
        if(root.installed&&Alive(root.native.Get())&&rootApis[slot].get(renderer)==root.display.Get())
          rootApis[slot].set(renderer,root.native.Get());
      }
    }catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] restore palette=%s",error.what());}
  }
  hasInstalled.store(!installed.empty(),std::memory_order_release);
  if(installed.empty()){
    hasWeightOverrides.store(false,std::memory_order_release);
  }else{
    bool anyWeights=false;
    for(const auto& row:installed)if(row.second&&!row.second->weights.empty()){anyWeights=true;break;}
    hasWeightOverrides.store(anyWeights,std::memory_order_release);
  }
  palettes.clear();
  nodes.clear();
  try{
    if(previousCulling&&Alive(animator.Get())&&Scalar<int>(api.culling,animator.Get())==0){
      void* args[]={&*previousCulling};
      Call(api.setCulling,animator.Get(),args);
    }
  }catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] restore culling=%s",error.what());}
  previousCulling.reset();
  try{
    if(auto go=root.Get();Alive(go)){
      if(api.setActive){
        unsigned char off=0;
        void* actArgs[]={&off};
        Call(api.setActive,go,actArgs);
      }
      // Prefer deferred Object.Destroy so Unity tears down the display hierarchy safely
      // at end-of-frame without racing in-flight Cross-Frame cloth/render jobs!
      if(RuntimeShapes::api.destroy){
        void* dArgs[]={go};
        Call(RuntimeShapes::api.destroy,nullptr,dArgs);
      }else if(RuntimeAuthorTransforms::api.destroy){
        RuntimeAuthorTransforms::Destroy(root);
      }else{
        RuntimeAuthorTransforms::Bind();
        RuntimeAuthorTransforms::Destroy(root);
      }
    }
  }
  catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] destroy=%s",error.what());}
  animator={};
  animatorRoot={};
  root={};
}

void* Binding::Target(void* source) const {
  auto found=nodes.find(source);
  return found==nodes.end()?nullptr:found->second.display.Get();
}

void* Binding::CopyBranch(void* source,void* ownerAnimatorRoot,void* displayRoot,
                          const std::function<TransformSample(void*)>& readPose) {
  if(source==ownerAnimatorRoot)return displayRoot;
  if(auto found=nodes.find(source);found!=nodes.end())return found->second.display.Get();
  auto parent=Call(RuntimeBones::methods.parent,source);
  Require(Alive(parent),"display bone is outside the matched Animator");
  auto displayParent=CopyBranch(parent,ownerAnimatorRoot,displayRoot,readPose);
  std::string boneName="EFF display bone";
  if(RuntimeShapes::api.name){
    try{
      auto raw=String(Call(RuntimeShapes::api.name,source));
      if(!raw.empty())boneName=std::move(raw);
    }catch(...){}
  }
  auto [object,transform]=RuntimeAuthorTransforms::Create(boneName,displayParent);
  RuntimeBones::Write(transform.Get(),readPose(source));
  auto target=transform.Get();
  nodes.emplace(source,Node{Ref::Make(source,true),std::move(transform)});
  return target;
}

void Binding::Prepare(void* ownerAnimator,void* ownerAnimatorRoot,const std::vector<void*>& renderers,
                      const std::function<TransformSample(void*)>& readPose) {
  Require(!root.Get()&&enabled&&!renderers.empty(),"display has no matched skin Renderer");
  RuntimeAuthorTransforms::Bind();
  RuntimeBones::BindMethods();
  animator=Ref::Make(ownerAnimator,true);
  animatorRoot=Ref::Make(ownerAnimatorRoot,true);
  auto [object,displayRoot]=RuntimeAuthorTransforms::Create("EFF display pose",ownerAnimatorRoot);
  root=std::move(object);
  bool mirroredFullSkeleton=false;
  auto mirrorFullSkeleton=[&](){
    if(mirroredFullSkeleton||!FullResourceReload::api.childCount||!FullResourceReload::api.getChild)return;
    mirroredFullSkeleton=true;
    std::vector<void*> queue;
    queue.reserve(256);
    queue.push_back(ownerAnimatorRoot);
    constexpr size_t kMaxMirrorNodes=1024;
    for(size_t head=0;head<queue.size()&&head<kMaxMirrorNodes;++head){
      void* cur=queue[head];
      if(!Alive(cur))continue;
      int cnt=0;
      try{cnt=Scalar<int>(FullResourceReload::api.childCount,cur);}catch(...){continue;}
      for(int i=0;i<cnt&&queue.size()<kMaxMirrorNodes;++i){
        void* cArgs[]={&i};
        void* child=nullptr;
        try{child=Call(FullResourceReload::api.getChild,cur,cArgs);}catch(...){continue;}
        if(!Alive(child)||child==displayRoot.Get())continue;
        if(RuntimeShapes::api.name){
          try{
            auto nm=String(Call(RuntimeShapes::api.name,child));
            if(nm=="EFF display pose"||nm.rfind("__EFF_AnimationRig_",0)==0)continue;
          }catch(...){}
        }
        CopyBranch(child,ownerAnimatorRoot,displayRoot.Get(),readPose);
        queue.push_back(child);
      }
    }
  };
  auto bindPaletteRoots=[&](void* renderer,Palette& palette){
    for(size_t slot=0;slot<palette.roots.size();++slot){
      auto source=rootApis[slot].get(renderer);
      if(!Alive(source))continue;
      if(source==ownerAnimatorRoot){
        if(slot==SkinningRoot)
          palette.roots[slot]={Ref::Make(source,true),Ref::Make(displayRoot.Get(),false)};
        continue;
      }
      if(!GameAnimationCloth::Descendant(source,ownerAnimatorRoot))continue;
      auto target=CopyBranch(source,ownerAnimatorRoot,displayRoot.Get(),readPose);
      palette.roots[slot]={Ref::Make(source,true),Ref::Make(target,false)};
    }
  };
  for(auto renderer:renderers){
    auto native=Ref::Make(originalGet(renderer),false);
    std::vector<void*> slots;
    if(native.Get()){
      try{slots=FullResourceReload::ReferenceArray(native.Get());}catch(...){}
    }
    if(!slots.empty()){
      bool remapped=false;
      for(auto& slot:slots)if(Alive(slot)&&GameAnimationCloth::Descendant(slot,ownerAnimatorRoot)){
        slot=CopyBranch(slot,ownerAnimatorRoot,displayRoot.Get(),readPose);
        remapped=true;
      }
      if(!remapped)continue;
      auto display=MakePalette(slots);
      auto& palette=palettes.emplace(renderer,Palette{
          Ref::Make(renderer,true),std::move(native),std::move(display),
          Ref::Make(RuntimeShapes::SourceMesh(renderer),true)}).first->second;
      bindPaletteRoots(renderer,palette);
      continue;
    }
    // SkinningRoot-bound SMR with empty m_Bones (e.g. NPCAvatar CreateNpcComponent parts):
    // mirror the deoptimized skeleton under displayRoot with real bone names and redirect skinningRoot/rootBone.
    void* skinRoot=rootApis[SkinningRoot].get(renderer);
    void* rootBone=rootApis[RootBone].get(renderer);
    const bool validSkinRoot=Alive(skinRoot)&&(skinRoot==ownerAnimatorRoot||GameAnimationCloth::Descendant(skinRoot,ownerAnimatorRoot));
    const bool validRootBone=Alive(rootBone)&&(rootBone==ownerAnimatorRoot||GameAnimationCloth::Descendant(rootBone,ownerAnimatorRoot));
    if(!validSkinRoot&&!validRootBone)continue;
    mirrorFullSkeleton();
    auto& palette=palettes.emplace(renderer,Palette{
        Ref::Make(renderer,true),Ref{},Ref{},
        Ref::Make(RuntimeShapes::SourceMesh(renderer),true)}).first->second;
    bindPaletteRoots(renderer,palette);
  }
  Require(!palettes.empty(),"display has no remappable skin palettes");
  // Also mirror any active [AttachEffect*] target bones (e.g. zero-weight cloth tip bones
  // like EFF_SkirtFront_Center_04) so they receive solved animation & cloth poses too.
  std::vector<void*> extraEffectBones;
  RuntimeAttachments::CollectEffectBones(ownerAnimatorRoot,extraEffectBones);
  for(void* bone:extraEffectBones){
    if(Alive(bone)&&bone!=ownerAnimatorRoot&&GameAnimationCloth::Descendant(bone,ownerAnimatorRoot))
      CopyBranch(bone,ownerAnimatorRoot,displayRoot.Get(),readPose);
  }
}

void Binding::Publish() {
  if(palettes.empty()||published)return;
  const int mode=Scalar<int>(api.culling,animator.Get());
  if(mode!=0){
    int alwaysAnimate=0;
    void* args[]={&alwaysAnimate};
    Call(api.setCulling,animator.Get(),args);
    previousCulling=mode;
  }
  // These are the game's original Renderers. Preserve their skinning and
  // bounds mode when assigning the display bones.
  for(auto& [renderer,palette]:palettes){
    Require(installed.emplace(renderer,&palette).second,"Renderer already uses a display palette");
    // Unity derives the skin matrices from the palette and these roots.
    // Keep them on the same hierarchy when it rebuilds the matrices later.
    for(size_t slot=0;slot<palette.roots.size();++slot){
      auto& root=palette.roots[slot];
      if(!root.display.Get())continue;
      rootApis[slot].set(renderer,root.display.Get());
      root.installed=true;
    }
    palette.installed=true;
    if(palette.display.Get())originalSet(renderer,palette.display.Get());
  }
  published=true;
  hasInstalled.store(!installed.empty(),std::memory_order_release);
  verifiedFrame=-2;verifiedResult=false;
  if(std::find(activeBindings.begin(),activeBindings.end(),this)==activeBindings.end())
    activeBindings.push_back(this);
  for(const auto& [source,node]:nodes){
    if(auto disp=node.display.Get();Alive(source)&&Alive(disp))
      activeSourceToDisplay[source]=disp;
  }
  ++topologyRevision;
  RuntimeAttachments::SyncDisplayParents();
}

bool Binding::IsPublished() const noexcept {
  return published && !palettes.empty();
}

bool Binding::ReadyOrPrepared() const {
  return IsPublished() ? Current() : (Alive(root.Get()) && !palettes.empty());
}

bool Binding::Current() const {
  const int frame=RuntimeShapes::lastFrame;
  if(frame>=0&&verifiedFrame==frame&&verifiedResult){
    for(const auto& [renderer,palette]:palettes)
      if(!palette.installed||palette.dirty)return false;
    return true;
  }
  const bool ok=Alive(root.Get())&&std::all_of(palettes.begin(),palettes.end(),[](const auto& row){
    const auto& [renderer,palette]=row;
    return palette.installed&&!palette.dirty&&palette.renderer.Get()==renderer&&Alive(renderer)&&
           palette.mesh.Get()==RuntimeShapes::SourceMesh(renderer);
  });
  if(frame>=0){verifiedFrame=frame;verifiedResult=ok;}
  return ok;
}

void Binding::SetShape(void* renderer,int index,float value) {
  if(!originalSetWeight||!originalGetWeight)return;
  auto palette=palettes.find(renderer);
  if(palette==palettes.end())return;
  const float current=originalGetWeight(renderer,index);
  auto [weight,added]=palette->second.weights.try_emplace(index,Palette::Weight{current,current});
  if(added)hasWeightOverrides.store(true,std::memory_order_release);
  if(!added&&current!=weight->second.applied)weight->second.native=current;
  weight->second.applied=value;
  if(current!=value)originalSetWeight(renderer,index,value);
}

void Binding::CopyUnkeyed(const std::set<void*>& keyed,
                          const std::function<TransformSample(void*)>& readPose) {
  for(const auto& [source,node]:nodes)
    if(!keyed.count(source)&&node.source.Get()==source&&Alive(source)&&Alive(node.display.Get()))
      RuntimeBones::Write(node.display.Get(),readPose(source));
}

void* ActiveTarget(void* source) noexcept {
  if(!source||activeSourceToDisplay.empty())return nullptr;
  auto it=activeSourceToDisplay.find(source);
  if(it==activeSourceToDisplay.end())return nullptr;
  return Alive(it->second)?it->second:nullptr;
}

void* EnsureBoneForSource(void* source) noexcept {
  if(!Alive(source)||activeBindings.empty())return nullptr;
  if(auto existing=ActiveTarget(source))return existing;
  for(auto* b:activeBindings){
    if(!b||!b->Current())continue;
    auto animRoot=b->animatorRoot.Get();
    auto rootGo=b->root.Get();
    if(!Alive(animRoot)||!Alive(rootGo)||source==animRoot)continue;
    try{
      if(!GameAnimationCloth::Descendant(source,animRoot))continue;
      auto displayRootTr=Call(FullResourceReload::api.goTransform,rootGo);
      if(!Alive(displayRootTr))continue;
      auto target=b->CopyBranch(source,animRoot,displayRootTr,[](void* s){
        return RuntimeBones::Read(s);
      });
      for(const auto& [src,node]:b->nodes){
        if(auto disp=node.display.Get();Alive(src)&&Alive(disp))
          activeSourceToDisplay[src]=disp;
      }
      ++topologyRevision;
      return Alive(target)?target:nullptr;
    }catch(...){}
  }
  return nullptr;
}

template<RootSlot slot>
bool InstallRoots(const char* getterName,const char* setterName) {
  auto getter=il2cpp_resolve_icall(getterName),setter=il2cpp_resolve_icall(setterName);
  return getter&&setter&&
      Entry::InstallAddress(getter,getterName,reinterpret_cast<void*>(GetNativeRoot<slot>),
                            reinterpret_cast<void**>(&rootApis[slot].get))&&
      Entry::InstallAddress(setter,setterName,reinterpret_cast<void*>(SetNativeRoot<slot>),
                            reinterpret_cast<void**>(&rootApis[slot].set));
}

bool EnsureDeoptimizedHierarchy(void* rootGo,void* primaryAnimator) noexcept {
  if(!api.hasTransformHierarchy||!api.deoptimizeHierarchy||!FullResourceReload::api.componentGo)return false;
  bool anyDeoptimized=false;
  auto deoptOne=[&](void* anim){
    if(!Alive(anim))return;
    try{
      if(Scalar<unsigned char>(api.hasTransformHierarchy,anim)!=0)return;
      void* animGo=Call(FullResourceReload::api.componentGo,anim);
      if(!Alive(animGo))return;
      if(api.setTransformHierarchyInternalIcall)api.setTransformHierarchyInternalIcall(anim,0);
      void* args[]={animGo};
      Call(api.deoptimizeHierarchy,nullptr,args);
      if(api.setOptimizedAvatarDataSetIcall)api.setOptimizedAvatarDataSetIcall(anim,0);
      const bool nowHas=Scalar<unsigned char>(api.hasTransformHierarchy,anim)!=0;
      anyDeoptimized=true;
      Log("[DISPLAY-POSE-DEOPTIMIZE] root=%p anim=%p animGo=%p afterHasHierarchy=%d",
          rootGo,anim,animGo,int(nowHas));
    }catch(const std::exception& error){
      Log("[DISPLAY-POSE-DEOPTIMIZE-GAP] root=%p anim=%p reason=%s",rootGo,anim,error.what());
    }catch(...){}
  };
  deoptOne(primaryAnimator);
  if(Alive(rootGo)&&FullResourceReload::api.components&&RuntimeGameBones::AnimatorType()){
    try{
      unsigned char inactive=1;
      void* args[]={RuntimeGameBones::AnimatorType(),&inactive};
      auto arr=Ref::Make(Call(FullResourceReload::api.components,rootGo,args),false);
      for(void* anim:FullResourceReload::ReferenceArray(arr.Get())){
        if(anim!=primaryAnimator)deoptOne(anim);
      }
    }catch(...){}
  }
  return anyDeoptimized;
}

void Install(void** assemblies,size_t count) {
  try {
    auto animator=FindClass("UnityEngine","Animator",assemblies,count);
    auto skin=FindClass("UnityEngine","SkinnedMeshRenderer",assemblies,count);
    auto array=FindClass("System","Array",assemblies,count);
    Api next;
    next.transformClass=RuntimeShapes::api.transformClass;
    next.setArrayItem=Exact(array,"SetValue",{"System.Object","System.Int32"},"System.Void",false);
    next.cloneArray=Exact(array,"Clone",{},"System.Object",false);
    next.culling=Exact(animator,"get_cullingMode",{},"UnityEngine.AnimatorCullingMode",false);
    next.setCulling=Exact(animator,"set_cullingMode",{"UnityEngine.AnimatorCullingMode"},"System.Void",false);
    next.hasTransformHierarchy=Exact(animator,"get_hasTransformHierarchy",{},"System.Boolean",false);
    if(auto animUtil=FindClass("UnityEngine","AnimatorUtility",assemblies,count))
      next.deoptimizeHierarchy=Exact(animUtil,"DeoptimizeTransformHierarchy",{"UnityEngine.GameObject"},"System.Void",true);
    if(il2cpp_resolve_icall){
      next.setTransformHierarchyInternalIcall=reinterpret_cast<void(*)(void*,unsigned char)>(
          il2cpp_resolve_icall("UnityEngine.Animator::SetTransformHierarchyInternal(System.Boolean)"));
      next.setOptimizedAvatarDataSetIcall=reinterpret_cast<void(*)(void*,unsigned char)>(
          il2cpp_resolve_icall("UnityEngine.Animator::SetOptimizedAvatarDataSet(System.Boolean)"));
    }
    if(auto go=FindClass("UnityEngine","GameObject",assemblies,count))
      next.setActive=Exact(go,"SetActive",{"System.Boolean"},"System.Void",false);
    if(next.transformClass){
      next.getLocalPos=Exact(next.transformClass,"get_localPosition",{},"UnityEngine.Vector3",false);
      next.getLocalRot=Exact(next.transformClass,"get_localRotation",{},"UnityEngine.Quaternion",false);
      next.getLocalScale=Exact(next.transformClass,"get_localScale",{},"UnityEngine.Vector3",false);
    }
    auto getter=il2cpp_resolve_icall("UnityEngine.SkinnedMeshRenderer::get_bones()");
    auto setter=il2cpp_resolve_icall("UnityEngine.SkinnedMeshRenderer::set_bones(UnityEngine.Transform[])");
    Require(next.transformClass&&next.cloneArray&&next.setArrayItem&&next.culling&&next.setCulling&&getter&&setter,
            "display pose Unity API unavailable");
    api=next;
    Require(Entry::InstallAddress(getter,"SkinnedMeshRenderer.get_bones",reinterpret_cast<void*>(GetNativeBones),
                                  reinterpret_cast<void**>(&originalGet))&&
            Entry::InstallAddress(setter,"SkinnedMeshRenderer.set_bones",reinterpret_cast<void*>(SetNativeBones),
                                  reinterpret_cast<void**>(&originalSet)),"display pose bone palette hooks unavailable");
    Require(InstallRoots<RootBone>("UnityEngine.SkinnedMeshRenderer::get_rootBone()",
                                 "UnityEngine.SkinnedMeshRenderer::set_rootBone(UnityEngine.Transform)")&&
            InstallRoots<SkinningRoot>("UnityEngine.SkinnedMeshRenderer::get_skinningRoot()",
                                     "UnityEngine.SkinnedMeshRenderer::set_skinningRoot(UnityEngine.Transform)"),
            "display pose root Transform hooks unavailable");
    auto getWeight=il2cpp_resolve_icall("UnityEngine.SkinnedMeshRenderer::GetBlendShapeWeight(System.Int32)");
    auto setWeight=il2cpp_resolve_icall("UnityEngine.SkinnedMeshRenderer::SetBlendShapeWeight(System.Int32,System.Single)");
    if(getWeight&&setWeight&&Entry::InstallAddress(getWeight,"SkinnedMeshRenderer.GetBlendShapeWeight",
         reinterpret_cast<void*>(GetNativeWeight),reinterpret_cast<void**>(&originalGetWeight)))
      Entry::InstallAddress(setWeight,"SkinnedMeshRenderer.SetBlendShapeWeight",
         reinterpret_cast<void*>(SetNativeWeight),reinterpret_cast<void**>(&originalSetWeight));
    enabled=true;
    Log("[GAME-ANIMATION-DISPLAY-READY] nativeAnimator=preserved sharedRenderer=1 sourceShapes=%d",int(originalSetWeight!=nullptr));
  }catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] bind=%s",error.what());}
}

template <class SkipFn, class ReadPoseFn>
inline void SyncPassiveAuthorSources(const Binding& binding, const SkipFn& shouldSkip,
                                     const ReadPoseFn& readPose) {
  if (binding.passiveAuthorRev != RuntimeBones::ownershipRevision) {
    binding.passiveAuthorSources.clear();
    if (!RuntimeBones::ownedTransforms.empty()) {
      for (const auto& [source, _node] : binding.nodes) {
        if (RuntimeBones::OwnsTransformFast(source) && !RuntimeBones::drivenByTransform.count(source))
          binding.passiveAuthorSources.push_back(source);
      }
    }
    binding.passiveAuthorRev = RuntimeBones::ownershipRevision;
  }
  for (void* source : binding.passiveAuthorSources) {
    if (shouldSkip(source)) continue;
    if (auto target = binding.Target(source); Alive(target) && Alive(source))
      RuntimeBones::Write(target, readPose(source));
  }
}
}

#ifndef EIEM_ANIM_PIPELINE_TYPES_DEFINED
namespace AnimPipeline {

enum class ActorRole : uint8_t {
  SingleActorLive,     // RuntimeGameBones takeover of live Animator
  StageReplaceLive,    // Stage Replace-mode live squad/UI actor (DisplayPose)
  StageSpawnedStandIn, // Stage Free-mode cloned stand-in (direct transform writes)
  AuthorProp,          // Authored stage/attachment prefab
};

struct DisplayActorConfig {
  ActorRole role = ActorRole::SingleActorLive;
  bool usesDisplayPose = true;
  bool replaceBody = true;
  bool stageActive = false;
  bool forceOffscreen = true;
  bool applyStageClothOverride = false;
  bool holdBeyondExternally = true;
  bool clothEnabled = true;
};

struct SavedSkinBounds {
  UnityApi::Ref renderer;
  bool origOffscreen = false;
  bool touchedOffscreen = false;
  bool hasOrigBounds = false;
  std::array<float, 6> origBounds{};
};

struct DisplayBindResult {
  std::unique_ptr<RuntimeGameBones::DisplayPose::Binding> display;
  std::vector<SavedSkinBounds> savedOffscreen;
  size_t bindPoseHits = 0;
};

struct ClothBindingStats {
  size_t beyondTotal = 0;
  size_t beyondVanilla = 0;
  size_t beyondEligible = 0;
  size_t beyondRunning = 0;
  size_t magicaTotal = 0;
};

struct FaceCallback {
  void (*fn)(void*) = nullptr;
  void* ctx = nullptr;
  void Invoke() const { if (fn) fn(ctx); }
};

namespace ActorBinder {
bool IsOwnedByHigherPriority(void* animator, ActorRole requester) noexcept;
void RestoreOffscreenRenderers(std::vector<SavedSkinBounds>& savedOffscreen) noexcept;
DisplayBindResult PrepareDisplay(
    void* rootGo,
    void* animator,
    const DisplayActorConfig& cfg,
    void* faceCore = nullptr,
    const std::map<void*, const EiemAuthorBoneAnimation::TransformSample*>* extraRestPoses = nullptr);
void ReleaseDisplay(
    std::unique_ptr<RuntimeGameBones::DisplayPose::Binding>& display,
    std::vector<SavedSkinBounds>& savedOffscreen,
    std::vector<GameAnimationCloth::Chain>& cloth,
    void* boundRootPtr,
    bool restoreCloth = true) noexcept;
}  // namespace ActorBinder

namespace CanonicalPosePipeline {
ClothBindingStats SyncDisplayClothBinding(
    void* rootGo,
    void* animator,
    const RuntimeGameBones::DisplayPose::Binding& display,
    const DisplayActorConfig& cfg,
    const std::set<void*>& effectiveKeyedSources,
    std::vector<GameAnimationCloth::Chain>& cloth,
    bool& clothBound,
    std::set<void*>& lastKeyedSources,
    std::map<void*, std::vector<size_t>>& displayClothBones,
    std::map<void*, std::vector<size_t>>& displayClothOutputs,
    std::map<void*, EiemAuthorBoneAnimation::TransformSample>& displaySolved,
    bool forceRebind = false);
void CaptureClothInputSnapshot(
    const RuntimeGameBones::DisplayPose::Binding& display,
    void* animator,
    const std::set<void*>& effectiveKeyedSources,
    std::map<void*, EiemAuthorBoneAnimation::TransformSample>& lastSourcePoses);
bool FinishDisplayPoseFrame(
    void* rootGo,
    void* animator,
    RuntimeGameBones::DisplayPose::Binding& display,
    const DisplayActorConfig& cfg,
    std::set<void*>& keyedSources,
    std::vector<GameAnimationCloth::Chain>& cloth,
    bool& clothBound,
    std::set<void*>& lastKeyedSources,
    std::map<void*, std::vector<size_t>>& displayClothBones,
    std::map<void*, std::vector<size_t>>& displayClothOutputs,
    std::map<void*, EiemAuthorBoneAnimation::TransformSample>& lastSourcePoses,
    std::map<void*, EiemAuthorBoneAnimation::TransformSample>& displaySolved,
    FaceCallback applyFace = {},
    ClothBindingStats* outClothStats = nullptr,
    bool forceClothRebind = false);
void PrepareDisplayClothProjection(
    void* animator,
    const RuntimeGameBones::DisplayPose::Binding* display,
    const DisplayActorConfig& cfg,
    std::vector<GameAnimationCloth::Chain>& cloth,
    const std::map<void*, std::vector<size_t>>& displayClothBones,
    const std::map<void*, std::vector<size_t>>& displayClothOutputs,
    const std::map<void*, EiemAuthorBoneAnimation::TransformSample>& lastSourcePoses,
    GameAnimationCloth::Projection& next,
    std::optional<bool>& project,
    std::set<void*>& alreadyProjected);
size_t PublishDisplayClothOutputs(
    void* rootGo,
    const RuntimeGameBones::DisplayPose::Binding* display,
    bool writeToDisplay,
    const DisplayActorConfig& cfg,
    const GameAnimationCloth::Projection& finished,
    std::map<void*, EiemAuthorBoneAnimation::TransformSample>& displaySolved,
    const std::map<void*, std::vector<size_t>>& displayClothBones,
    const std::map<void*, std::vector<size_t>>& displayClothOutputs);
}  // namespace CanonicalPosePipeline

}  // namespace AnimPipeline
#endif
} // namespace Entry
