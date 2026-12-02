#pragma once

namespace RuntimeGameBones::DisplayPose {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using EiemAuthorBoneAnimation::TransformSample;

struct Api {
  void *transformClass=nullptr,*setArrayItem=nullptr,*cloneArray=nullptr;
  void *culling=nullptr,*setCulling=nullptr;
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

bool OnUnityThread() noexcept {
  return GetCurrentThreadId()==RuntimeShapes::visibilityThread.load(std::memory_order_relaxed);
}

void* GetNativeBones(void* renderer) {
  if(OnUnityThread()&&!RuntimeShapes::scope){
    auto found=installed.find(renderer);
    if(found!=installed.end()&&found->second->installed)try{return Call(api.cloneArray,found->second->native.Get());}
    catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] copy native palette=%s",error.what());}
  }
  return originalGet(renderer);
}

float GetNativeWeight(void* renderer,int index) {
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
  return left==right||(left&&right&&FullResourceReload::ReferenceArray(left)==FullResourceReload::ReferenceArray(right));
}

void SetNativeBones(void* renderer,void* bones) {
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
  if(OnUnityThread()&&!RuntimeShapes::scope){
    auto found=installed.find(renderer);
    if(found!=installed.end()&&found->second->roots[slot].installed)
      return found->second->roots[slot].native.Get();
  }
  return rootApis[slot].get(renderer);
}

template<RootSlot slot>
void SetNativeRoot(void* renderer,void* transform) {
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

struct Binding {
  Ref animator,root;
  std::map<void*,Node> nodes;
  std::map<void*,Palette> palettes;
  std::optional<int> previousCulling;

  ~Binding(){Reset();}
  Binding()=default;
  Binding(const Binding&)=delete;
  Binding& operator=(const Binding&)=delete;

  void Reset() noexcept {
    if(!RuntimeShapes::managedAlive)return;
    for(auto& [renderer,palette]:palettes){
      if(auto found=installed.find(renderer);found!=installed.end()&&found->second==&palette)installed.erase(found);
      try{
        if(palette.renderer.Get()!=renderer||!Alive(renderer))continue;
        if(palette.mesh.Get()==RuntimeShapes::SourceMesh(renderer))for(const auto& [index,weight]:palette.weights)
          if(originalGetWeight(renderer,index)==weight.applied)originalSetWeight(renderer,index,weight.native);
        for(size_t slot=0;slot<palette.roots.size();++slot){
          auto& root=palette.roots[slot];
          if(root.installed&&rootApis[slot].get(renderer)==root.display.Get())
            rootApis[slot].set(renderer,root.native.Get());
        }
        if(palette.installed)originalSet(renderer,palette.native.Get());
      }catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] restore palette=%s",error.what());}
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
    try{if(root.Get())RuntimeAuthorTransforms::Destroy(root);}
    catch(const std::exception& error){Log("[GAME-ANIMATION-DISPLAY-GAP] destroy=%s",error.what());}
    animator={};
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
  void Prepare(void* ownerAnimator,void* animatorRoot,const std::vector<void*>& renderers,const ReadPose& readPose) {
    Require(!root.Get()&&enabled&&!renderers.empty(),"display has no matched skin Renderer");
    RuntimeAuthorTransforms::Bind();
    RuntimeBones::BindMethods();
    animator=Ref::Make(ownerAnimator,true);
    auto [object,displayRoot]=RuntimeAuthorTransforms::Create("EFF display pose",animatorRoot);
    root=std::move(object);
    for(auto renderer:renderers){
      auto native=Ref::Make(originalGet(renderer),false);
      if(!native.Get())continue;
      auto slots=FullResourceReload::ReferenceArray(native.Get());
      if(slots.empty())continue;
      bool remapped=false;
      for(auto& slot:slots)if(Alive(slot)&&GameAnimationCloth::Descendant(slot,animatorRoot)){
        slot=CopyBranch(slot,animatorRoot,displayRoot.Get(),readPose);
        remapped=true;
      }
      if(!remapped)continue;
      auto display=MakePalette(slots);
      auto& palette=palettes.emplace(renderer,Palette{
          Ref::Make(renderer,true),std::move(native),std::move(display),
          Ref::Make(RuntimeShapes::SourceMesh(renderer),true)}).first->second;
      for(size_t slot=0;slot<palette.roots.size();++slot){
        auto source=rootApis[slot].get(renderer);
        if(!Alive(source)||source==animatorRoot||!GameAnimationCloth::Descendant(source,animatorRoot))continue;
        auto target=CopyBranch(source,animatorRoot,displayRoot.Get(),readPose);
        palette.roots[slot]={Ref::Make(source,true),Ref::Make(target,false)};
      }
    }
    Require(!palettes.empty(),"display has no remappable skin palettes");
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
  }

  bool Current() const {
    return Alive(root.Get())&&std::all_of(palettes.begin(),palettes.end(),[](const auto& row){
      const auto& [renderer,palette]=row;
      return palette.installed&&!palette.dirty&&palette.renderer.Get()==renderer&&Alive(renderer)&&
             palette.mesh.Get()==RuntimeShapes::SourceMesh(renderer);
    });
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
