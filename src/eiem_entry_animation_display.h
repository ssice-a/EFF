#pragma once

namespace RuntimeGameBones::DisplayPose {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using EiemAuthorBoneAnimation::TransformSample;

struct Api {
  void *transformClass=nullptr,*setArrayItem=nullptr,*cloneArray=nullptr;
  void *culling=nullptr,*setCulling=nullptr,*setActive=nullptr;
  void *getLocalPos=nullptr,*getLocalRot=nullptr,*getLocalScale=nullptr;
} api;
using GetBones=void*(*)(void*);
using SetBones=void(*)(void*,void*);
using GetWeight=float(*)(void*,int);
using SetWeight=void(*)(void*,int,float);
GetBones originalGet=nullptr;
SetBones originalSet=nullptr;
struct TransformApi {GetBones get=nullptr;SetBones set=nullptr;};
enum RootSlot {RootBone,SkinningRoot,RootCount};
std::array<TransformApi,RootCount> rootApis;
GetWeight originalGetWeight=nullptr;
SetWeight originalSetWeight=nullptr;
bool enabled=false;

struct Palette {
  struct Weight {float native,applied;};
  struct Root {Ref native,display;bool installed=false;};
  Ref renderer,native,display,mesh;
  bool installed=false;
  std::map<int,Weight> weights;
  std::array<Root,RootCount> roots;
  bool dirty=false;
};
std::map<void*,Palette*> installed;
std::atomic<bool> hasInstalled{false};
uint64_t topologyRevision=0;
uint64_t TopologyRevision() noexcept {return topologyRevision;}

bool OnUnityThread() noexcept {
  return GetCurrentThreadId()==RuntimeShapes::visibilityThread.load(std::memory_order_relaxed);
}

void* GetNativeBones(void* renderer) {
  if(!hasInstalled.load(std::memory_order_relaxed))return originalGet(renderer);
  if(OnUnityThread()&&!RuntimeShapes::scope){
    auto found=installed.find(renderer);
    if(found!=installed.end()&&found->second->installed)try{return Call(api.cloneArray,found->second->native.Get());}
    catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] copy native palette=%s",error.what());}
  }
  return originalGet(renderer);
}

float GetNativeWeight(void* renderer,int index) {
  if(!hasInstalled.load(std::memory_order_relaxed))return originalGetWeight(renderer,index);
  if(OnUnityThread()&&!RuntimeShapes::scope){
    auto binding=installed.find(renderer);
    if(binding!=installed.end()){
      auto weight=binding->second->weights.find(index);
      if(weight!=binding->second->weights.end())return weight->second.native;
    }
  }
  return originalGetWeight(renderer,index);
}

void SetNativeWeight(void* renderer,int index,float value) {
  if(!hasInstalled.load(std::memory_order_relaxed)){originalSetWeight(renderer,index,value);return;}
  if(OnUnityThread()&&!RuntimeShapes::scope){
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
  if(OnUnityThread()&&!RuntimeShapes::scope){
    auto found=installed.find(renderer);
    if(found!=installed.end())try {
      const auto& palette=*found->second;
      // A native get/set round trip can happen after the display pose is
      // published. Only a different mesh or palette requires a rebind.
      if(palette.installed&&palette.renderer.Get()==renderer&&SamePalette(bones,palette.native.Get())&&
         palette.mesh.Get()==RuntimeShapes::SourceMesh(renderer))return;
    }catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] compare native palette=%s",error.what());}
  }
  originalSet(renderer,bones);
  if(!OnUnityThread())return;
  auto found=installed.find(renderer);
  if(found==installed.end())return;
  found->second->installed=false;
  found->second->dirty=true;
}

template<RootSlot slot>
void* GetNativeRoot(void* renderer) {
  if(!hasInstalled.load(std::memory_order_relaxed))return rootApis[slot].get(renderer);
  if(OnUnityThread()&&!RuntimeShapes::scope){
    auto found=installed.find(renderer);
    if(found!=installed.end()&&found->second->roots[slot].installed)
      return found->second->roots[slot].native.Get();
  }
  return rootApis[slot].get(renderer);
}

template<RootSlot slot>
void SetNativeRoot(void* renderer,void* transform) {
  if(!hasInstalled.load(std::memory_order_relaxed)){rootApis[slot].set(renderer,transform);return;}
  if(OnUnityThread()){
    auto found=installed.find(renderer);
    if(found!=installed.end()){
      auto& root=found->second->roots[slot];
      if(root.installed&&!RuntimeShapes::scope&&transform==root.native.Get())return;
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

struct Node {Ref source,display;};
struct Binding;
std::vector<Binding*> activeBindings;
std::map<void*,void*> activeSourceToDisplay;

struct Binding {
  Ref animator,animatorRoot,root;
  std::map<void*,Node> nodes;
  std::map<void*,Palette> palettes;
  std::optional<int> previousCulling;
  mutable int verifiedFrame=-2;
  mutable bool verifiedResult=false;

  ~Binding(){Reset();}
  Binding()=default;
  Binding(const Binding&)=delete;
  Binding& operator=(const Binding&)=delete;

  void Reset() noexcept {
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
        if(RuntimeAuthorTransforms::api.destroy){
          RuntimeAuthorTransforms::Destroy(root);
        }else if(RuntimeShapes::api.destroy){
          void* dArgs[]={go};
          Call(RuntimeShapes::api.destroy,nullptr,dArgs);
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

  void* Target(void* source) const {
    auto found=nodes.find(source);
    return found==nodes.end()?nullptr:found->second.display.Get();
  }

  template<class ReadPose>
  void* CopyBranch(void* source,void* animatorRoot,void* displayRoot,const ReadPose& readPose) {
    if(source==animatorRoot)return displayRoot;
    if(auto found=nodes.find(source);found!=nodes.end())return found->second.display.Get();
    auto parent=Call(RuntimeBones::methods.parent,source);
    Require(Alive(parent),"display bone is outside the matched Animator");
    auto displayParent=CopyBranch(parent,animatorRoot,displayRoot,readPose);
    auto [object,transform]=RuntimeAuthorTransforms::Create("EFF display bone",displayParent);
    RuntimeBones::Write(transform.Get(),readPose(source));
    auto target=transform.Get();
    nodes.emplace(source,Node{Ref::Make(source,true),std::move(transform)});
    return target;
  }

  template<class ReadPose>
  void Prepare(void* ownerAnimator,void* ownerAnimatorRoot,const std::vector<void*>& renderers,const ReadPose& readPose) {
    Require(!root.Get()&&enabled&&!renderers.empty(),"display has no matched skin Renderer");
    RuntimeAuthorTransforms::Bind();
    RuntimeBones::BindMethods();
    animator=Ref::Make(ownerAnimator,true);
    animatorRoot=Ref::Make(ownerAnimatorRoot,true);
    auto [object,displayRoot]=RuntimeAuthorTransforms::Create("EFF display pose",ownerAnimatorRoot);
    root=std::move(object);
    for(auto renderer:renderers){
      auto native=Ref::Make(originalGet(renderer),false);
      if(!native.Get())continue;
      auto slots=FullResourceReload::ReferenceArray(native.Get());
      if(slots.empty())continue;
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
      for(size_t slot=0;slot<palette.roots.size();++slot){
        auto source=rootApis[slot].get(renderer);
        if(!Alive(source)||source==ownerAnimatorRoot||!GameAnimationCloth::Descendant(source,ownerAnimatorRoot))continue;
        auto target=CopyBranch(source,ownerAnimatorRoot,displayRoot.Get(),readPose);
        palette.roots[slot]={Ref::Make(source,true),Ref::Make(target,false)};
      }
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

  void Publish() {
    if(palettes.empty()||palettes.begin()->second.installed)return;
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
      originalSet(renderer,palette.display.Get());
    }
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

  bool Current() const {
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

  void SetShape(void* renderer,int index,float value) {
    if(!originalSetWeight||!originalGetWeight)return;
    auto palette=palettes.find(renderer);
    if(palette==palettes.end())return;
    const float current=originalGetWeight(renderer,index);
    auto [weight,added]=palette->second.weights.try_emplace(index,Palette::Weight{current,current});
    if(!added&&current!=weight->second.applied)weight->second.native=current;
    weight->second.applied=value;
    if(current!=value)originalSetWeight(renderer,index,value);
  }

  template<class ReadPose>
  void CopyUnkeyed(const std::set<void*>& keyed,const ReadPose& readPose) {
    for(const auto& [source,node]:nodes)
      if(!keyed.count(source)&&node.source.Get()==source&&Alive(source)&&Alive(node.display.Get()))
        RuntimeBones::Write(node.display.Get(),readPose(source));
  }
};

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
}
