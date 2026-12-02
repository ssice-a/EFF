#pragma once

namespace RuntimeStory {
using RuntimeShapes::Call;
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

void Enter() {
  if(std::exchange(RuntimeControls::storyOwnsAnimation,true))return;
  RuntimeGameBones::YieldToGame();
  Log("[STORY-ANIMATION] nativeOwnership=1");
}

bool MainTimelineBusy(void* manager){
  return manager&&(Call(api.mainHandle,manager)||Scalar<unsigned char>(api.mainPlaying,manager)||
                   Scalar<unsigned char>(api.beforeScreen,manager)||Scalar<unsigned char>(api.afterScreen,manager));
}

bool NativeBusy(){
  const auto instance=Call(FullResourceReload::api.instance);
  const auto world=instance?ReadBoundObject(FullResourceReload::api.world,instance):nullptr;
  if(!world)return false;
  if(MainTimelineBusy(ReadBoundObject(api.cutscene,world))||
     MainTimelineBusy(ReadBoundObject(api.dialogTimeline,world)))return true;
  const auto dialog=ReadBoundObject(api.dialog,world);
  return dialog&&(Scalar<unsigned char>(api.dialogPreparing,dialog)||Scalar<unsigned char>(api.dialogPlaying,dialog)||
                  Call(api.dialogHandle,dialog));
}

void Refresh() noexcept {
  if(!installed||!RuntimeControls::storyAnimationContract||entryDepth)return;
  try {
    if(NativeBusy())Enter();
    else if(std::exchange(RuntimeControls::storyOwnsAnimation,false))Log("[STORY-ANIMATION] nativeOwnership=0");
  }catch(const std::exception& error){
    // Animation takes over the native Animator. A failed ownership check
    // invalidates that capability, while ordinary asset loading can continue.
    RuntimeControls::storyAnimationContract=false;
    RuntimeControls::storyOwnsAnimation=false;
    RuntimeGameBones::YieldToGame();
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
  }catch(const std::exception& error){Log("[STORY-ANIMATION-GAP] bind=%s",error.what());}
}
}
