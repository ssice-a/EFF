#pragma once

namespace RuntimeStory {
using RuntimeShapes::Call;
using RuntimeShapes::Alive;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using FullResourceReload::ObjectField;
using FullResourceReload::ReadBoundObject;

struct Api {
  ObjectField cutscene,dialogTimeline,dialog;
  void *mainHandle=nullptr,*mainPlaying=nullptr,*beforeScreen=nullptr,*afterScreen=nullptr;
  void *dialogPlaying=nullptr,*dialogPreparing=nullptr,*dialogHandle=nullptr;
} api;
bool installed=false;
unsigned entryDepth=0;

struct TimelineClothApi {
  void *ready=nullptr,*stopped=nullptr,*director=nullptr,*root=nullptr;
  void *asset=nullptr,*trackCount=nullptr,*trackAt=nullptr,*animatorBinding=nullptr;
  Ref directorType;
} timelineClothApi;
struct TimelineClothHandle {
  Ref handle;
  bool ready=false;
  uint64_t bindingRevision=0;
  std::map<void*,Ref> actors;
};
std::map<void*,TimelineClothHandle> timelineClothHandles;
std::atomic<uint64_t> timelineBindingRevision{0};
uint64_t storyActorRevision=0;
uint64_t ActorRevision() noexcept {return storyActorRevision;}

void (*originalBindingTracks)(void*,void*,void*)=nullptr;
void BindingTracks(void* self,void* handle,void* info) {
  originalBindingTracks(self,handle,info);
  ++timelineBindingRevision;
}

void (*originalAnimationTrackBinding)(void*,void*,void*,void*,void*,void*)=nullptr;
void AnimationTrackBinding(void* self,void* descriptor,void* id,void* track,void* director,void* info) {
  originalAnimationTrackBinding(self,descriptor,id,track,director,info);
  ++timelineBindingRevision;
}

std::map<void*,Ref> ReadTimelineClothActors(void* handle) {
  namespace Models=FullResourceReload;
  std::map<void*,Ref> directors,actors;
  const auto addDirector=[&](void* director){
    if(Alive(director)&&!directors.count(director))directors.emplace(director,Ref::Make(director,false));
  };
  const auto& native=timelineClothApi;
  addDirector(Call(native.director,handle));
  auto marker=Ref::Make(Call(native.root,handle),false);
  if(marker.Get()&&Models::Inherits(marker.Get(),"UnityEngine","Component")&&Alive(marker.Get())){
    auto root=Ref::Make(Call(Models::api.componentGo,marker.Get()),false);
    if(Alive(root.Get())){
      // Search the current timeline's output directors, including nested ones.
      unsigned char includeInactive=1;
      void* args[]={native.directorType.Get(),&includeInactive};
      auto components=Ref::Make(Call(Models::api.components,root.Get(),args),false);
      for(auto director:Models::ReferenceArray(components.Get()))addDirector(director);
    }
  }
  for(const auto& [director,reference]:directors){
    auto asset=Ref::Make(Call(native.asset,director),false);
    if(!Alive(asset.Get())||!Models::Inherits(asset.Get(),"UnityEngine.Timeline","TimelineAsset"))continue;
    const auto count=Scalar<int>(native.trackCount,asset.Get());
    for(int index=0;index<count;++index){
      void* trackArgs[]={&index};
      auto track=Ref::Make(Call(native.trackAt,asset.Get(),trackArgs),false);
      if(!Alive(track.Get())||!Models::Inherits(track.Get(),"UnityEngine.Timeline","AnimationTrack"))continue;
      void* bindingArgs[]={director};
      auto animator=Call(native.animatorBinding,track.Get(),bindingArgs);
      if(Alive(animator)&&!actors.count(animator))actors.emplace(animator,Ref::Make(animator,true));
    }
  }
  return actors;
}

void CollectLiveStoryAnimators(std::vector<void*>& out) noexcept {
  out.clear();
  for (const auto& [handle, state] : timelineClothHandles) {
    for (const auto& [key, actor] : state.actors) {
      if (actor.Get() == key && Alive(key)) out.push_back(key);
    }
  }
}

void RefreshTimelineCloth(void* world) noexcept {
  if(!timelineClothApi.ready)return;
  try {
    std::array<void*,3> live{};
    size_t count=0;
    const bool wantTimelineActors = !RuntimeControls::globalCloths.empty() || !RuntimeControls::animations.empty();
    if(world&&wantTimelineActors){
      const auto addHandle=[&](const ObjectField& field,void* getter){
        if(auto manager=ReadBoundObject(field,world))if(auto handle=Call(getter,manager)){
          unsigned char stopped=0;
          il2cpp_field_get_value(handle,timelineClothApi.stopped,&stopped);
          if(!stopped&&std::find(live.begin(),live.begin()+count,handle)==live.begin()+count)
            live[count++]=handle;
        }
      };
      addHandle(api.cutscene,api.mainHandle);
      addHandle(api.dialogTimeline,api.mainHandle);
      addHandle(api.dialog,api.dialogHandle);
    }
    bool changed=false;
    for(auto it=timelineClothHandles.begin();it!=timelineClothHandles.end();){
      if(std::find(live.begin(),live.begin()+count,it->first)!=live.begin()+count&&
         it->second.handle.Get()==it->first){++it;continue;}
      it=timelineClothHandles.erase(it);
      changed=true;
    }
    const auto revision=timelineBindingRevision.load(std::memory_order_relaxed);
    for(size_t index=0;index<count;++index){
      auto handle=live[index];
      auto& state=timelineClothHandles.try_emplace(handle).first->second;
      if(!state.handle.handle)state.handle=Ref::Make(handle,true);
      if(!Scalar<unsigned char>(timelineClothApi.ready,handle)){
        state.ready=false;
        if(!state.actors.empty()){
          state.actors.clear();
          changed=true;
        }
        continue;
      }
      if(state.ready&&state.bindingRevision==revision)continue;
      state.ready=true;
      state.bindingRevision=revision;
      try {
        state.actors=ReadTimelineClothActors(handle);
        Log("[STORY-CLOTH-ACTORS] timeline=%p animators=%zu",handle,state.actors.size());
      }catch(const std::exception& error){
        state.actors.clear();
        Log("[STORY-CLOTH-GAP] bindings=%s",error.what());
      }
      changed=true;
    }
    if(changed){
      ++storyActorRevision;
      std::map<void*,Ref> actors;
      for(const auto& [handle,state]:timelineClothHandles)
        for(const auto& [key,actor]:state.actors)if(actor.Get()==key)actors.try_emplace(key,actor);
      RuntimeGlobalCloth::SetTimelineActors(std::move(actors));
    }
  }catch(const std::exception& error){
    timelineClothHandles.clear();
    ++storyActorRevision;
    RuntimeGlobalCloth::SetTimelineActors({});
    static unsigned reports=0;
    if(reports++<4)Log("[STORY-CLOTH-GAP] lifecycle=%s",error.what());
  }
}

void InstallTimelineCloth(void* handle,const char* handleName,void** assemblies,size_t count) noexcept {
  try {
    const auto director=FindClass("UnityEngine.Playables","PlayableDirector",assemblies,count);
    const auto asset=FindClass("UnityEngine.Timeline","TimelineAsset",assemblies,count);
    const auto track=FindClass("UnityEngine.Timeline","AnimationTrack",assemblies,count);
    const auto manager=FindClass("Beyond.Gameplay.Core","CinematicTimelineManagerBase",assemblies,count);
    namespace Models=FullResourceReload;
    TimelineClothApi next;
    next.ready=Models::Method(handle,"get_isTrackBindFinish",{},"System.Boolean",false);
    next.stopped=Models::Field(handle,"isStopped","System.Boolean");
    next.director=Models::Method(handle,"get_director",{},"UnityEngine.Playables.PlayableDirector",false);
    next.root=Models::Method(handle,"get_timelineRoot",{},"UnityEngine.Timeline.ITimelineRootMarker",false);
    next.asset=Models::Method(director,"get_playableAsset",{},"UnityEngine.Playables.PlayableAsset",false);
    next.trackCount=Models::Method(asset,"get_outputTrackCount",{},"System.Int32",false);
    next.trackAt=Models::Method(asset,"GetOutputTrack",{"System.Int32"},"UnityEngine.Timeline.TrackAsset",false);
    next.animatorBinding=Models::Method(track,"GetBinding",{"UnityEngine.Playables.PlayableDirector"},"UnityEngine.Animator",false);
    next.directorType=Models::Type(director);
    const bool batch=Entry::Install(manager,"BindingTracks",{handleName},"System.Void",false,
                                    (void*)BindingTracks,(void**)&originalBindingTracks);
    const bool trackEvent=Entry::Install(manager,"OnAnimationTrackBinding",
        {"Beyond.Gameplay.CutsceneObjectDescriptor","System.String","UnityEngine.Timeline.TrackAsset",
         "UnityEngine.Playables.PlayableDirector"},"System.Void",false,
        (void*)AnimationTrackBinding,(void**)&originalAnimationTrackBinding);
    Require(batch||trackEvent,"native Timeline binding events unavailable");
    timelineClothApi=std::move(next);
    Log("[STORY-CLOTH-READY] batchBinding=%d trackBinding=%d",int(batch),int(trackEvent));
  }catch(const std::exception& error){Log("[STORY-CLOTH-GAP] metadata=%s",error.what());}
}

void Enter() {
  if(std::exchange(RuntimeControls::storyOwnsAnimation,true))return;
  RuntimeGameBones::YieldToGame();
  RuntimeStage::YieldForStory();
  RuntimeCamera::YieldToGame();
  RuntimeAudio::YieldToGame();
  Log("[STORY-ANIMATION] nativeOwnership=1");
}

bool MainTimelineBusy(void* manager){
  return manager&&(Call(api.mainHandle,manager)||Scalar<unsigned char>(api.mainPlaying,manager)||
                   Scalar<unsigned char>(api.beforeScreen,manager)||Scalar<unsigned char>(api.afterScreen,manager));
}

bool NativeBusy(void* world){
  if(!world)return false;
  if(MainTimelineBusy(ReadBoundObject(api.cutscene,world))||
     MainTimelineBusy(ReadBoundObject(api.dialogTimeline,world)))return true;
  const auto dialog=ReadBoundObject(api.dialog,world);
  return dialog&&(Scalar<unsigned char>(api.dialogPreparing,dialog)||Scalar<unsigned char>(api.dialogPlaying,dialog)||
                  Call(api.dialogHandle,dialog));
}

void Refresh() noexcept {
  if(!installed||!RuntimeControls::storyAnimationContract||entryDepth)return;
  // Story entry is already hooked synchronously via PlayMainTimelineSync/_PlayMainTimelineStep2/
  // _BeforePrepareCommon/_DoPrepareCommon (NativeEntry -> Enter()). When NOT currently in a story,
  // skip per-frame 12-invoke NativeBusy polling (run a lightweight 1Hz fallback safety check only).
  if(!RuntimeControls::storyOwnsAnimation&&timelineClothHandles.empty()){
    static ULONGLONG nextIdleCheck=0;
    const auto now=GetTickCount64();
    if(now<nextIdleCheck)return;
    nextIdleCheck=now+1000;
  }
  try {
    const auto instance=Call(FullResourceReload::api.instance);
    const auto world=instance?ReadBoundObject(FullResourceReload::api.world,instance):nullptr;
    const auto busy=NativeBusy(world);
    if(busy)Enter();
    else if(std::exchange(RuntimeControls::storyOwnsAnimation,false)){
      RuntimeStage::OnStoryExit();
      Log("[STORY-ANIMATION] nativeOwnership=0");
    }
    if(busy||!timelineClothHandles.empty())RefreshTimelineCloth(busy?world:nullptr);
  }catch(const std::exception& error){
    // Animation takes over the native Animator. A failed ownership check
    // invalidates that capability, while ordinary asset loading can continue.
    RuntimeControls::storyAnimationContract=false;
    RuntimeControls::storyOwnsAnimation=false;
    RuntimeGameBones::YieldToGame();
    RuntimeStage::YieldToGame();
    RuntimeGlobalBonePoses::RestoreAll();
    RuntimeCamera::YieldToGame();
    RuntimeAudio::YieldToGame();
    RefreshTimelineCloth(nullptr);
    Log("[STORY-ANIMATION-GAP] read=%s",error.what());
  }
}

struct NativeEntry {
  bool unityThread=false;
  NativeEntry() noexcept {
    if(!installed)return;
    try {
      if(!RuntimeShapes::Main()||!RuntimeControls::storyAnimationContract)return;
      ++entryDepth;
      unityThread=true;
      Enter();
    }catch(const std::exception& error){Log("[STORY-ANIMATION-GAP] handoff=%s",error.what());}
  }
  ~NativeEntry(){if(unityThread)--entryDepth;}
};
void (*originalMainPrepare)(void*,void*,void*)=nullptr;
void MainPrepare(void* self,void* handle,void* info){
  NativeEntry entry;
  originalMainPrepare(self,handle,info);
}
void (*originalMainStart)(void*,void*,unsigned char,void*)=nullptr;
void MainStart(void* self,void* handle,unsigned char force,void* info){
  NativeEntry entry;
  originalMainStart(self,handle,force,info);
}
void (*originalDialogPrepare)(void*,void*)=nullptr;
void DialogPrepare(void* self,void* info){
  NativeEntry entry;
  originalDialogPrepare(self,info);
}
void (*originalDialogSetup)(void*,unsigned char,void*)=nullptr;
void DialogSetup(void* self,unsigned char synchronous,void* info){
  NativeEntry entry;
  originalDialogSetup(self,synchronous,info);
}

void Install(void** assemblies,size_t count){
  RuntimeControls::storyAnimationContract=false;
  if(!RuntimeShapes::enabled)return;
  try {
    auto type=[&](const char* name){return FindClass("Beyond.Gameplay.Core",name,assemblies,count);};
    const auto world=type("GameWorld"),main=type("MainStreamTimelineManagerBase"),dialog=type("DialogManager");
    Require(world&&main&&dialog&&FullResourceReload::api.instance&&FullResourceReload::api.world.field,
            "native story managers unavailable");
    Api next;
    next.cutscene=FullResourceReload::BindObjectField(world,"cutsceneManager","Beyond.Gameplay.Core.CutsceneManager");
    next.dialogTimeline=FullResourceReload::BindObjectField(world,"dialogTimelineManager","Beyond.Gameplay.Core.DialogTimelineManager");
    next.dialog=FullResourceReload::BindObjectField(world,"dialogManager","Beyond.Gameplay.Core.DialogManager");
    auto handleField=FullResourceReload::Field(main,"m_mainTimelineHandle",nullptr);
    auto handleType=il2cpp_field_get_type(handleField);
    Require(handleType&&il2cpp_type_get_type(handleType)==0x12,"native timeline handle is not a reference type");
    const auto handleClass=il2cpp_class_from_type(handleType);
    const auto deleter=[](const char* p){il2cpp_free(const_cast<char*>(p));};
    const std::unique_ptr<const char,decltype(deleter)> typeName(il2cpp_type_get_name(handleType),deleter);
    const auto name=typeName.get();
    Require(name&&handleClass&&std::strcmp(il2cpp_class_get_name(handleClass),"TimelineHandle")==0,
            "native TimelineHandle type differs");
    auto flag=[](void* owner,const char* getter){return Exact(owner,getter,{},"System.Boolean",false);};
    next.mainHandle=Exact(main,"get_mainTimelineHandle",{},name,false);
    next.mainPlaying=flag(main,"get_isMainTimelinePlaying");
    next.beforeScreen=flag(main,"get_isInBeforeScreen");
    next.afterScreen=flag(main,"get_isInAfterScreen");
    next.dialogPlaying=flag(dialog,"get_isPlaying");
    next.dialogPreparing=flag(dialog,"get_isPreparing");
    next.dialogHandle=Exact(dialog,"get_playingTimeline",{},name,false);
    Require(next.mainHandle&&next.mainPlaying&&next.beforeScreen&&next.afterScreen&&next.dialogPlaying&&
            next.dialogPreparing&&next.dialogHandle,"native story state accessors unavailable");
    Require(Entry::Install(main,"PlayMainTimelineSync",{name},"System.Void",false,
                          (void*)MainPrepare,(void**)&originalMainPrepare)&&
            Entry::Install(main,"_PlayMainTimelineStep2",{name,"System.Boolean"},"System.Void",false,
                          (void*)MainStart,(void**)&originalMainStart)&&
            Entry::Install(dialog,"_BeforePrepareCommon",{},"System.Void",false,
                          (void*)DialogPrepare,(void**)&originalDialogPrepare)&&
            Entry::Install(dialog,"_DoPrepareCommon",{"System.Boolean"},"System.Void",false,
                          (void*)DialogSetup,(void**)&originalDialogSetup),"native story entry boundary unavailable");
    api=next;
    installed=true;
    RuntimeControls::storyAnimationContract=true;
    Log("[STORY-ANIMATION-READY] cutscene=1 dialog=1");
    InstallTimelineCloth(handleClass,name,assemblies,count);
  }catch(const std::exception& error){Log("[STORY-ANIMATION-GAP] bind=%s",error.what());}
}
}
