#pragma once
namespace Entry {

namespace RuntimeStory {
using RuntimeShapes::Call;
using RuntimeShapes::Alive;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using FullResourceReload::ObjectField;
using FullResourceReload::ReadBoundObject;

struct Api {
  ObjectField cutscene,dialogTimeline,dialog;
  ObjectField levelLoader,narrativeManager,videoManager,playerSquadManager;
  void *mainHandle=nullptr,*mainPlaying=nullptr,*beforeScreen=nullptr,*afterScreen=nullptr;
  void *dialogPlaying=nullptr,*dialogPreparing=nullptr,*dialogHandle=nullptr;
  void *loaderIsLoading=nullptr,*loaderIsSeamless=nullptr,*loaderIsLoadingCg=nullptr;
  void *narrativeInNarrative=nullptr;
  void *videoIsPlayingFmv=nullptr,*videoGetName=nullptr;
  void *getPlayer=nullptr,*squadLeaderIndex=nullptr,*squadIsLoading=nullptr;
} api;
bool installed=false;
unsigned entryDepth=0;
std::map<void*,Ref> activeCgPerformers;
bool cgPerformerIsUnityObject=false;
bool hookFmvFlag=false;
int lastObservedLeaderIndex=-999;
bool lastObservedSquadLoading=false;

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

ULONGLONG nextIdleCheck=0;

void (*originalBindingTracks)(void*,void*,void*)=nullptr;
void BindingTracks(void* self,void* handle,void* info) {
  originalBindingTracks(self,handle,info);
  ++timelineBindingRevision;
  nextIdleCheck=0;
}

void (*originalAnimationTrackBinding)(void*,void*,void*,void*,void*,void*)=nullptr;
void AnimationTrackBinding(void* self,void* descriptor,void* id,void* track,void* director,void* info) {
  originalAnimationTrackBinding(self,descriptor,id,track,director,info);
  ++timelineBindingRevision;
  nextIdleCheck=0;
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
    // An appearance-only package also needs Timeline ownership for keyboard input.
    const bool wantTimelineActors = (RuntimeControls::storyOwnsAnimation&&!RuntimeShapes::bound.empty()) ||
                                    !RuntimeControls::globalCloths.empty() ||
                                    RuntimeControls::renderRules.hasGlobalRendererRules ||
                                    !RuntimeControls::globalBonePoses.empty() ||
                                    RuntimeControls::stageEngine.HasAnyStageSessions() ||
                                    RuntimeGameBones::HasAnyCustomAnimated();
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
  nextIdleCheck=0;
  if(std::exchange(RuntimeControls::storyOwnsAnimation,true))return;
  // User Policy #1: Real-time story (skippable dialog & unskippable cutscene) allows
  // user-enabled animations / KeepLive Replace-mode Stage to stay active, while Camera,
  // Free-Mode Stage, and 3D Gizmo ALWAYS yield cleanly to the game.
  RuntimeStage::YieldForStory();
  RuntimeCamera::YieldToGame();
  Log("[STORY-ANIMATION] nativeOwnership=1");
}

void EnterVideoCg(const char* source) {
  nextIdleCheck=0;
  if(std::exchange(RuntimeControls::videoCgActive,true))return;
  RuntimeControls::panel.videoCgActive.store(true,std::memory_order_release);
  RuntimeGameBones::YieldToGame();
  RuntimeStage::YieldToGame();
  RuntimeCamera::YieldToGame();
  RuntimeAudio::YieldToGame();
  Log("[VIDEO-CG] active=1 source=%s",source?source:"unknown");
}

void ExitVideoCg() {
  if(!std::exchange(RuntimeControls::videoCgActive,false))return;
  RuntimeControls::panel.videoCgActive.store(false,std::memory_order_release);
  Log("[VIDEO-CG] active=0");
}

bool worldReleaseHooked = false;
bool cachedWorldPresent = false;
ULONGLONG cachedWorldTick = 0;

bool TryCachedWorldPresent(bool& outPresent) noexcept {
  if (!installed || !worldReleaseHooked || cachedWorldTick == 0) return false;
  if ((GetTickCount64() - cachedWorldTick) > 400) return false;
  outPresent = cachedWorldPresent;
  return true;
}

bool MainTimelineBusy(void* manager, void** outHandle = nullptr){
  if(!manager)return false;
  auto h=Call(api.mainHandle,manager);
  if(outHandle)*outHandle=h;
  return h||Scalar<unsigned char>(api.mainPlaying,manager)||
         Scalar<unsigned char>(api.beforeScreen,manager)||Scalar<unsigned char>(api.afterScreen,manager);
}

bool NativeBusy(void* world, std::array<void*,3>* outHandles = nullptr, size_t* outCount = nullptr){
  if(outCount)*outCount=0;
  if(!world)return false;
  bool busy=false;
  auto capture=[&](void* h){
    if(!h||!outHandles||!outCount)return;
    if(*outCount<outHandles->size()&&std::find(outHandles->begin(),outHandles->begin()+*outCount,h)==outHandles->begin()+*outCount)
      (*outHandles)[(*outCount)++]=h;
  };
  void *h1=nullptr,*h2=nullptr;
  if(MainTimelineBusy(ReadBoundObject(api.cutscene,world), outHandles?&h1:nullptr))busy=true;
  if(h1)capture(h1);
  if(!busy||outHandles){
    if(MainTimelineBusy(ReadBoundObject(api.dialogTimeline,world), outHandles?&h2:nullptr))busy=true;
    if(h2)capture(h2);
  }
  if(!busy||outHandles){
    const auto dialog=ReadBoundObject(api.dialog,world);
    if(dialog){
      auto dh=Call(api.dialogHandle,dialog);
      if(dh){busy=true;capture(dh);}
      else if(!busy&&(Scalar<unsigned char>(api.dialogPreparing,dialog)||Scalar<unsigned char>(api.dialogPlaying,dialog)))
        busy=true;
    }
  }
  if(!busy&&api.narrativeManager.field&&api.narrativeInNarrative){
    const auto narr=ReadBoundObject(api.narrativeManager,world);
    if(narr&&Scalar<unsigned char>(api.narrativeInNarrative,narr))busy=true;
  }
  return busy;
}

bool NativeVideoCgBusy(void* instance,void* world,bool hasKnownLoadingCg=false,bool knownLoadingCg=false){
  bool readLiveFmv=false;
  if(instance&&api.videoManager.field&&api.videoIsPlayingFmv){
    if(auto vm=ReadBoundObject(api.videoManager,instance)){
      readLiveFmv=true;
      if(Scalar<unsigned char>(api.videoIsPlayingFmv,vm))return true;
      // Reconcile stale hookFmvFlag against live VideoManager state so a missed
      // set_isPlayingFMV(false) (e.g. off-thread reset / manager recreation) can never deadlock.
      hookFmvFlag=false;
    }
  }
  if(!readLiveFmv&&hookFmvFlag)return true;
  for(auto it=activeCgPerformers.begin();it!=activeCgPerformers.end();){
    if(it->second.Get()!=it->first||(cgPerformerIsUnityObject&&!Alive(it->first)))
      it=activeCgPerformers.erase(it);
    else return true;
  }
  if(hasKnownLoadingCg)return knownLoadingCg;
  if(world&&api.levelLoader.field&&api.loaderIsLoadingCg){
    if(auto loader=ReadBoundObject(api.levelLoader,world)){
      if(Scalar<unsigned char>(api.loaderIsLoadingCg,loader))return true;
    }
  }
  return false;
}

bool NativeSceneLoading(void* world,bool* outLoadingCg=nullptr){
  if(outLoadingCg)*outLoadingCg=false;
  if(!world)return RuntimeControls::nativeSceneLoading;
  if(api.levelLoader.field){
    if(auto loader=ReadBoundObject(api.levelLoader,world)){
      const bool cg=api.loaderIsLoadingCg&&Scalar<unsigned char>(api.loaderIsLoadingCg,loader)!=0;
      if(outLoadingCg)*outLoadingCg=cg;
      if(cg)return true;
      if(api.loaderIsLoading&&Scalar<unsigned char>(api.loaderIsLoading,loader))return true;
      if(api.loaderIsSeamless&&Scalar<unsigned char>(api.loaderIsSeamless,loader))return true;
      return false;
    }
  }
  return false;
}

void PollSquadLeadSignal() noexcept {
  if(!api.getPlayer||!api.playerSquadManager.field||!api.squadLeaderIndex)return;
  try {
    auto player=Call(api.getPlayer);
    if(!player)return;
    auto squadMgr=ReadBoundObject(api.playerSquadManager,player);
    if(!squadMgr)return;
    const int leader=Scalar<int>(api.squadLeaderIndex,squadMgr);
    const bool loading=api.squadIsLoading?(Scalar<unsigned char>(api.squadIsLoading,squadMgr)!=0):false;
    if(lastObservedLeaderIndex!=-999&&(leader!=lastObservedLeaderIndex||loading!=lastObservedSquadLoading)){
      RuntimeControls::nativeSquadEventRevision.fetch_add(1,std::memory_order_release);
    }
    lastObservedLeaderIndex=leader;
    lastObservedSquadLoading=loading;
  }catch(...){}
}

void Refresh() noexcept {
  if(!installed||!RuntimeControls::storyAnimationContract||entryDepth)return;
  // Story entry, FMV, CgPerformer, and GameWorld scene transitions are hooked synchronously.
  // Throttle fallback polling: 100ms while story/CG/timeline is active, 150ms during loading/stage,
  // 250ms when completely idle (eliminating 60-120Hz reflective polls during cutscenes/CG).
  const bool activeWatch=RuntimeControls::storyOwnsAnimation||RuntimeControls::videoCgActive||
                         !timelineClothHandles.empty();
  const auto now=GetTickCount64();
  if(now<nextIdleCheck)return;
  const bool fastPoll=RuntimeControls::nativeSceneLoading||
                      RuntimeControls::stageEngine.HasAnyStageSessions();
  nextIdleCheck=now+(activeWatch?100:(fastPoll?150:250));
  try {
    const auto instance=Call(FullResourceReload::api.instance);
    const auto world=instance?ReadBoundObject(FullResourceReload::api.world,instance):nullptr;
    cachedWorldPresent=(world!=nullptr);
    cachedWorldTick=now;
    bool loadingCg=false;
    const bool loading=NativeSceneLoading(world,&loadingCg);
    RuntimeControls::nativeSceneLoading=loading;
    const bool cgBusy=NativeVideoCgBusy(instance,world,world!=nullptr,loadingCg);
    if(cgBusy)EnterVideoCg("poll");
    else ExitVideoCg();
    const auto busy=NativeBusy(world);
    if(busy)Enter();
    else if(std::exchange(RuntimeControls::storyOwnsAnimation,false)){
      RuntimeStage::OnStoryExit();
      Log("[STORY-ANIMATION] nativeOwnership=0");
    }
    if(busy||!timelineClothHandles.empty())RefreshTimelineCloth(busy?world:nullptr);
    if(world&&!loading&&!cgBusy&&
       (RuntimeControls::panel.open.load(std::memory_order_relaxed)||
        RuntimeControls::stageEngine.HasAnyStageSessions()||
        RuntimeStage::HasAnyActiveStage())){
      PollSquadLeadSignal();
    }
  }catch(const std::exception& error){
    // Transient IL2CPP read errors (e.g. mid-map-unload GameWorld teardown) must NEVER
    // permanently brick storyAnimationContract or spuriously yield unrelated active state.
    if(!timelineClothHandles.empty())RefreshTimelineCloth(nullptr);
    static unsigned transientErrors=0;
    if(transientErrors++<8)Log("[STORY-ANIMATION-GAP] read=%s transient=1",error.what());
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

// Optional native Video CG / FMV & GameWorld lifecycle hooks (zero-latency detection).
void (*originalSetIsPlayingFmv)(void*,unsigned char,void*)=nullptr;
void SetIsPlayingFmv(void* self,unsigned char playing,void* info){
  if(installed&&RuntimeShapes::Main()){
    hookFmvFlag=(playing!=0);
    nextIdleCheck=0;
    if(playing)EnterVideoCg("VideoManager.set_isPlayingFMV");
  }
  originalSetIsPlayingFmv(self,playing,info);
}

void (*originalCgPlay)(void*,void*)=nullptr;
void CgPerformerPlay(void* self,void* info){
  if(installed&&RuntimeShapes::Main()&&self){
    activeCgPerformers.insert_or_assign(self,Ref::Make(self,true));
    EnterVideoCg("CgPerformer.Play");
  }
  originalCgPlay(self,info);
}
void (*originalCgStop)(void*,void*)=nullptr;
void CgPerformerStop(void* self,void* info){
  if(installed&&RuntimeShapes::Main()&&self){activeCgPerformers.erase(self);nextIdleCheck=0;}
  originalCgStop(self,info);
}
void (*originalCgEnd)(void*,void*)=nullptr;
void CgPerformerEnd(void* self,void* info){
  if(installed&&RuntimeShapes::Main()&&self){activeCgPerformers.erase(self);nextIdleCheck=0;}
  originalCgEnd(self,info);
}

void (*originalWorldPreInitChangeScene)(void*)=nullptr;
void WorldPreInitChangeScene(void* info){
  if(installed&&RuntimeShapes::Main()){
    activeCgPerformers.clear();
    nextIdleCheck=0;
    RuntimeControls::nativeSceneLoading=true;
    RuntimeControls::nativeSceneEventRevision.fetch_add(1,std::memory_order_release);
    RuntimeCamera::YieldToGame();
  }
  originalWorldPreInitChangeScene(info);
}
void (*originalWorldPreInitEnterScene)(void*)=nullptr;
void WorldPreInitEnterScene(void* info){
  if(installed&&RuntimeShapes::Main()){
    nextIdleCheck=0;
    try {
      const auto instance=Call(FullResourceReload::api.instance);
      const auto world=instance?ReadBoundObject(FullResourceReload::api.world,instance):nullptr;
      RuntimeControls::nativeSceneLoading=!world||NativeSceneLoading(world);
    }catch(...){
      RuntimeControls::nativeSceneLoading=true;
    }
    RuntimeControls::nativeSceneEventRevision.fetch_add(1,std::memory_order_release);
  }
  originalWorldPreInitEnterScene(info);
}
void (*originalWorldRelease)(void*,void*)=nullptr;
void WorldRelease(void* self,void* info){
  if(installed&&RuntimeShapes::Main()){
    activeCgPerformers.clear();
    nextIdleCheck=0;
    cachedWorldPresent=false;
    cachedWorldTick=GetTickCount64();
    RuntimeControls::nativeSceneLoading=true;
    RuntimeControls::nativeSceneEventRevision.fetch_add(1,std::memory_order_release);
    RuntimeCamera::YieldToGame();
  }
  originalWorldRelease(self,info);
}
void (*originalWorldStart)(void*,void*)=nullptr;
void WorldStart(void* self,void* info){
  originalWorldStart(self,info);
  if(installed&&RuntimeShapes::Main()){
    nextIdleCheck=0;
    cachedWorldPresent=true;
    cachedWorldTick=GetTickCount64();
    RuntimeControls::nativeSceneEventRevision.fetch_add(1,std::memory_order_release);
    RuntimeControls::nativeSquadEventRevision.fetch_add(1,std::memory_order_release);
  }
}

void InstallOptionalNativeObservers(void* world,void** assemblies,size_t count) noexcept {
  bool loaderOk=false,videoOk=false,fmvHook=false,cgHooks=false,worldHooks=false,narrOk=false,squadOk=false;
  try {
    if(auto loaderCls=FindClass("Beyond.Gameplay.Core","GameLevelLoader",assemblies,count)){
      try{api.levelLoader=FullResourceReload::BindObjectField(world,"levelLoader","Beyond.Gameplay.Core.GameLevelLoader");}catch(...){}
      api.loaderIsLoading=Exact(loaderCls,"get_isLoading",{},"System.Boolean",false);
      api.loaderIsSeamless=Exact(loaderCls,"get_isSeamlessLoading",{},"System.Boolean",false);
      api.loaderIsLoadingCg=Exact(loaderCls,"get_isPlayingLoadingCg",{},"System.Boolean",false);
      loaderOk=api.levelLoader.field&&(api.loaderIsLoading||api.loaderIsSeamless||api.loaderIsLoadingCg);
    }
  }catch(...){}
  try {
    if(auto narrCls=FindClass("Beyond.Gameplay.Core","NarrativeManager",assemblies,count)){
      try{api.narrativeManager=FullResourceReload::BindObjectField(world,"narrativeManager","Beyond.Gameplay.Core.NarrativeManager");}catch(...){}
      api.narrativeInNarrative=Exact(narrCls,"get_inNarrative",{},"System.Boolean",false);
      narrOk=api.narrativeManager.field&&api.narrativeInNarrative;
    }
  }catch(...){}
  try {
    auto giCls=FindClass("Beyond.Gameplay","GameInstance",assemblies,count);
    auto vmCls=FindClass("Beyond.Gameplay.View","VideoManager",assemblies,count);
    if(giCls&&vmCls){
      try{api.videoManager=FullResourceReload::BindObjectField(giCls,"videoManager","Beyond.Gameplay.View.VideoManager");}catch(...){}
      api.videoIsPlayingFmv=Exact(vmCls,"get_isPlayingFMV",{},"System.Boolean",false);
      api.videoGetName=Exact(vmCls,"get_videoName",{},"System.String",false);
      videoOk=api.videoManager.field&&api.videoIsPlayingFmv;
      fmvHook=Entry::Install(vmCls,"set_isPlayingFMV",{"System.Boolean"},"System.Void",false,
                             (void*)SetIsPlayingFmv,(void**)&originalSetIsPlayingFmv);
    }
  }catch(...){}
  try {
    if(auto cgCls=FindClass("Beyond.Gameplay.Core","CgPerformer",assemblies,count)){
      cgPerformerIsUnityObject=FullResourceReload::InheritsClass(cgCls,"UnityEngine","Object");
      // Install Stop / _OnCgEnd FIRST and only hook Play if at least one exit hook succeeded!
      bool s=Entry::Install(cgCls,"Stop",{},"System.Void",false,(void*)CgPerformerStop,(void**)&originalCgStop);
      bool e=Entry::Install(cgCls,"_OnCgEnd",{},"System.Void",false,(void*)CgPerformerEnd,(void**)&originalCgEnd);
      bool p=(s||e)&&Entry::Install(cgCls,"Play",{},"System.Void",false,(void*)CgPerformerPlay,(void**)&originalCgPlay);
      cgHooks=p&&(s||e);
    }
  }catch(...){}
  try {
    bool h1=Entry::Install(world,"OnPreInitChangeScene",{},"System.Void",true,
                           (void*)WorldPreInitChangeScene,(void**)&originalWorldPreInitChangeScene);
    bool h2=Entry::Install(world,"OnPreInitEnterScene",{},"System.Void",true,
                           (void*)WorldPreInitEnterScene,(void**)&originalWorldPreInitEnterScene);
    bool h3=Entry::Install(world,"OnRelease",{},"System.Void",false,
                           (void*)WorldRelease,(void**)&originalWorldRelease);
    worldReleaseHooked=h3;
    bool h4=Entry::Install(world,"OnWorldStart",{},"System.Void",false,
                           (void*)WorldStart,(void**)&originalWorldStart);
    worldHooks=h1||h2||h3||h4;
  }catch(...){}
  try {
    auto giCls=FindClass("Beyond.Gameplay","GameInstance",assemblies,count);
    auto gpCls=FindClass("Beyond.Gameplay","GamePlayer",assemblies,count);
    auto sqCls=FindClass("Beyond.Gameplay.Core","SquadManager",assemblies,count);
    if(giCls&&gpCls&&sqCls){
      api.getPlayer=Exact(giCls,"get_player",{},"Beyond.Gameplay.GamePlayer",true);
      try{api.playerSquadManager=FullResourceReload::BindObjectField(gpCls,"squadManager","Beyond.Gameplay.Core.SquadManager");}catch(...){}
      api.squadLeaderIndex=Exact(sqCls,"get_leaderIndex",{},"System.Int32",false);
      api.squadIsLoading=Exact(sqCls,"get_isSquadLoading",{},"System.Boolean",false);
      squadOk=api.getPlayer&&api.playerSquadManager.field&&api.squadLeaderIndex;
    }
  }catch(...){}
  Log("[NATIVE-LIFECYCLE-OBSERVERS] loader=%d narrative=%d video=%d fmvHook=%d cgHooks=%d worldHooks=%d squadSignal=%d",
      int(loaderOk),int(narrOk),int(videoOk),int(fmvHook),int(cgHooks),int(worldHooks),int(squadOk));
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
    InstallOptionalNativeObservers(world,assemblies,count);
    InstallTimelineCloth(handleClass,name,assemblies,count);
  }catch(const std::exception& error){Log("[STORY-ANIMATION-GAP] bind=%s",error.what());}
}
}
} // namespace Entry
