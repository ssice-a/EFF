#pragma once
#include "eiem_shape_snapshot.h"
#include "eiem_runtime_shape_identity.h"
#include "eiem_entry_controls.h"
namespace RuntimeMaterials {
void Register(void*,void*,const RuntimeControls::Spec&);void Frame();void Forget(void*);void Suspend(void*);void Install(void**,size_t);
void BeginDissolve(void*,void*,const RuntimeControls::Spec&,bool,bool);
bool BeginDissolve(void*,void*,const RuntimeControls::Spec&,float,bool,
                   const std::shared_ptr<const RuntimeControls::DissolveProfiles>&,void*,void* = nullptr);
std::optional<bool> DissolveVisibility(void*) noexcept;
std::optional<float> DissolveAmount(void*) noexcept;
void RetireDissolve(void*) noexcept;
bool IsSwitchSlot(void*,void*,void*);
bool PrepareSwitchOutgoing(void*,void*,void*);
void ClearSwitchOutgoing(void*,void*);
bool CanRenderDissolve(void*);
bool SwitchSlot(void*,void*);
void* CurrentSlot(void*);
struct ReleaseScope {
 ReleaseScope();~ReleaseScope();
 ReleaseScope(const ReleaseScope&)=delete;
 ReleaseScope& operator=(const ReleaseScope&)=delete;
};
struct HelperInitScope {
 explicit HelperInitScope(void* helper,void* renderersList) noexcept;~HelperInitScope() noexcept;
 HelperInitScope(const HelperInitScope&)=delete;
 HelperInitScope& operator=(const HelperInitScope&)=delete;
};
}
namespace RuntimeBones {void Register(void*,const RuntimeControls::Spec&);void Forget(void*) noexcept;void FrameRetargets();void ApplyBonePoses(int) noexcept;}
namespace RuntimeGameBones {void Tail() noexcept;bool OwnsShape(void*,int,bool sourceOnly=false);void RegisterSkin(void*) noexcept;void RegisterAnchors(void*,void*);}
namespace RuntimeStage {void PinStagePlacement() noexcept;void OwnerReleasing(void* rootGo) noexcept;}
namespace RuntimeAttachments {void ModelReady(void*);void QueueOwnerReady(void*);void OwnerReleasing(void*) noexcept;void Frame();}
namespace RuntimeAnimations {void Frame(double,int,bool);}
namespace RuntimeStory {void Refresh() noexcept;}
namespace RuntimeCharacterSurface {void Frame() noexcept;}
namespace RuntimeGlobalCloth {void Frame() noexcept;}
namespace RuntimeGlobalBonePoses {void Apply(int,bool=false) noexcept;}
namespace DemandLoadingProbe {struct Manifest;}
namespace FullResourceReload {
void HelperReady(void*);
const RuntimeControls::Spec* PrimaryRendererPart(void* owner,void* mesh,const std::string& meshName,
    uint64_t* materialScope=nullptr,void** outgoingRenderer=nullptr);
}
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
namespace MeshClothWriteback {void* OriginalMesh(void* renderer,void* attached) noexcept;}
#endif
#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
namespace GameAnimationOrderProbe {void Frame();}
#endif
#if defined(EIEM_MESH_CLOTH_DRAW_PROBE)
namespace MeshClothDrawProbe {void Frame();}
#endif
#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
namespace MeshClothRuntimeProbe {void Frame();}
#endif
#if defined(EIEM_SHAPE_DRAW_PROBE)
namespace ShapeDrawProbe {float Weight(void*,void*,int,float) noexcept;void Frame(int) noexcept;}
#endif
#if defined(EIEM_MOD_ANIMATION_PROBE)
namespace ModAnimationProbe {
 void BeginFrame();void Forget(void*);
 std::set<std::string> Apply(void*,void*,const RuntimeControls::Spec&);
}
#endif

// Main Meshes retain native blend shapes. Only the capture consumer receives
// a local-space, immutable, shape-evaluated copy through its Mesh getter.
// No private native layout, shader patch, forced completion, or count override.
namespace RuntimeShapes {
using namespace EiemShapeSnapshot;
using namespace RuntimeControls;
std::atomic<bool> managedAlive{true};
struct Ref {
  std::shared_ptr<uint32_t> handle;
  void* pinned = nullptr;
  void* Get() const {
    if (!managedAlive || !handle) return nullptr;
    return pinned ? pinned : il2cpp_gchandle_get_target(*handle);
  }
  static Ref Make(void* object, bool weak) {
    Ref r;
    if (!object) return r;
    auto h = weak ? weakHandle(object, false) : il2cpp_gchandle_new(object, false);
    Require(h != 0, "runtime shape GC handle failed");
    EiemLoadPerformance::Add(EiemLoadPerformance::Operation::HandleCreate);
    r.handle = std::shared_ptr<uint32_t>(new uint32_t(h), [](uint32_t* p) {
      if (managedAlive && il2cpp_gchandle_free) {il2cpp_gchandle_free(*p);EiemLoadPerformance::Add(EiemLoadPerformance::Operation::HandleFree);}
      delete p;
    });
    if (!weak) r.pinned = object;
    return r;
  }
  static inline uint32_t (*weakHandle)(void*, bool) = nullptr;
};
struct SwitchMaterial {
  enum Status {Waiting,Ready,Failed};
  Status status=Waiting;
  Ref object;
};
using MaterialSwitchOwner=std::shared_ptr<DemandLoadingProbe::Manifest>;
MaterialSwitchOwner (*materialSwitchOwner)(uint64_t)=nullptr;
using RequestSwitchMaterial=std::shared_ptr<SwitchMaterial>(*)(const MaterialSwitchOwner&,const std::string&,const std::string&,bool);
RequestSwitchMaterial requestSwitchMaterial=nullptr;
struct Cached {
  Ref mesh;
  Geometry base;
  std::vector<Channel> channels;
};
struct ModelVisibility {
  std::vector<Ref> renderers;
  int sampledFrame = -2;
  bool visible = false;
};
struct Bound {
  Ref renderer, mesh;
  std::string marker;
  std::map<std::string,int> indices;
  bool nativeEnabled = true;
  bool authorVisible = true;
  bool authorSuppressed = false;
  bool animationCompanion = false;
  bool animationVisible = false;
  bool tracksNativeEnabled = false;
  bool restoreNativeIntent = false;
  bool modelReady = false;
  bool bonesRegistered = false;
  int rendererKind = 0;
  Ref filter;
  uint64_t visibilityRevision=~uint64_t(0);
  uint64_t visibilityCheckedRevision=~uint64_t(0);
  bool shapeCompatible = true;
  std::shared_ptr<ModelVisibility> modelVisibility;
  struct MaterialSwitch {
    std::shared_ptr<SwitchMaterial> displayed,requested,outgoingMaterial;
    MaterialSwitchOwner owner;
    Ref original,outgoingRenderer,outgoingFallback;
    std::string selectedPart,displayedPart,outgoingPart,material;
    std::shared_ptr<const DissolveProfiles> profiles;
    uint64_t revision=~uint64_t(0);
    uint64_t controlsRevision=0;
    bool waiting=false;
    bool slotBlocked=false,slotChanged=false;
  };
  std::shared_ptr<MaterialSwitch> materialSwitch;
};
struct RetiredNativeIntent {
  Ref renderer,mesh;
  bool nativeEnabled=true,animationCompanion=false,authorSuppressed=false;
};
struct Snapshot { Ref mesh; };
struct CaptureScope {
  CaptureScope* previous = nullptr;
  std::map<void*,bool> ready;
  std::map<void*,void*> supplied;
  std::map<void*,EiemCaptureSkin::Palette> capturePalettes;
  std::vector<Snapshot> snapshots;
  unsigned assignments = 0;
  CaptureScope();
  ~CaptureScope();
};
struct Group { Ref owner, entity; std::vector<Snapshot> snapshots; };
struct Api {
  void *main = nullptr, *alive = nullptr, *name = nullptr, *mesh = nullptr, *vertices = nullptr;
  void *normals = nullptr, *tangents = nullptr, *readable = nullptr, *vertexCount = nullptr;
  void *shapeCount = nullptr, *shapeName = nullptr, *frameCount = nullptr, *frameWeight = nullptr, *frameVertices = nullptr;
  void *getWeight = nullptr, *setWeight = nullptr, *instantiate = nullptr, *clear = nullptr;
  void *setChannel = nullptr, *recalculateBounds = nullptr, *destroy = nullptr;
  void *frame = nullptr, *elapsed = nullptr;
  void *getEnabled = nullptr, *modelRenderers = nullptr, *rendererType = nullptr;
  void* vec3Class = nullptr;
  void (*clearIcall)(void*) = nullptr;
  void *bindPoses = nullptr, *boneWeights = nullptr, *indices = nullptr;
  void *bones = nullptr, *rootBone = nullptr, *transform = nullptr;
  void *localToWorld = nullptr, *worldToLocal = nullptr, *skinningRoot = nullptr;
  void* transformClass = nullptr;
  void *attributeCount = nullptr, *attributeDescriptor = nullptr, *bonesPerVertex = nullptr, *filterMesh = nullptr;
  void *getComponent = nullptr, *filterType = nullptr;
  void *rendererGameObject = nullptr;
  void *activeInHierarchy = nullptr, *forceRenderingOff = nullptr, *rendererVisible = nullptr;
  bool (*rendererVisibleIcall)(void*) = nullptr;
  void* cachedPtrField = nullptr;
  size_t cachedPtrOffset = 0;
  void* skinnedMeshClass = nullptr;
  void* meshRendererClass = nullptr;
  int (*frameIcall)() = nullptr;
  float (*elapsedIcall)() = nullptr;
  float (*getWeightIcall)(void*, int) = nullptr;
  void (*setWeightIcall)(void*, int, float) = nullptr;
  unsigned char (*activeInHierarchyIcall)(void*) = nullptr;
  void (*localToWorldIcall)(void*, Matrix4x4*) = nullptr;
  void (*worldToLocalIcall)(void*, Matrix4x4*) = nullptr;
} api;
std::atomic<bool> enabled{false};
std::atomic<unsigned> boundCount{0};
unsigned packageGeneration = 0, checkedGeneration = 0;
bool registrationPaused = false;
thread_local bool visibilityWriting = false;
std::atomic<DWORD> visibilityThread{0};
using EnabledSetterFn = void (*)(void*,bool);
EnabledSetterFn originalEnabledSetter = nullptr;
std::map<void*,Bound> bound;
uint64_t companionVisibilityRevision=0;
std::map<void*,RetiredNativeIntent> retiredNativeIntents;
std::map<void*,Cached> cached;
std::vector<Group> groups;
thread_local CaptureScope* scope = nullptr;
thread_local bool building = false;
int lastFrame = -1;
unsigned snapshotSequence = 0;
size_t liveSnapshots = 0;
using CaptureFn = void* (*)(void*, void*, int, void*);
using RendererMaskFn = bool (*)(void*, void*, int, void*);
using ReleaseFn = void (*)(void*, void*, void*);
using TickFn = void (*)(void*, void*);
using InitFn = void (*)(void*, void*, void*, void*, bool, void*);
using MeshGetterFn = void* (*)(void*);
CaptureFn originalCapture = nullptr;
RendererMaskFn originalRendererMask = nullptr;
ReleaseFn originalRelease = nullptr;
TickFn originalTick = nullptr, originalReset = nullptr, originalFrameTick = nullptr;
InitFn originalInit = nullptr;
TickFn originalHelperInit = nullptr;
void* helperRenderersField=nullptr;
using EnabledGetterFn = bool (*)(void*);
EnabledGetterFn originalEnabledGetter=nullptr;
MeshGetterFn originalMeshGetter = nullptr;
using ShapeCountFn = int (*)(void*);
using FilterSetterFn = void (*)(void*,void*);
using MatrixRequestFn = bool (*)(void*,void*,int);
ShapeCountFn originalShapeCount = nullptr;
FilterSetterFn originalFilterSetter = nullptr;
MatrixRequestFn originalMatrixRequest = nullptr;
bool traceBoundaries = false;
thread_local bool observing = false;
unsigned boundarySamples = 0;
#if defined(EIEM_SHAPE_CAPTURE_GFXTRACE)
RENDERDOC_API_1_6_0* gpuCaptureApi = nullptr;
bool gpuCaptureEnabled = false, gpuCaptureTriggered = false, gpuCaptureReported = false;
unsigned gpuCaptureAttempts = 0, gpuCaptureFirst = 0;
void RequestGpuCapture(unsigned assignments) {
  if (!gpuCaptureEnabled || gpuCaptureTriggered || !assignments || gpuCaptureAttempts>=8) return;
  try {
    ++gpuCaptureAttempts;
    if (!gpuCaptureApi) {
      auto module=GetModuleHandleW(L"gfxtrace.dll");
      auto get=module?(pRENDERDOC_GetAPI)GetProcAddress(module,"RENDERDOC_GetAPI"):nullptr;
      Require(get && get(eRENDERDOC_API_Version_1_6_0,(void**)&gpuCaptureApi)==1 && gpuCaptureApi,"GfxTrace public API not loaded");
      wchar_t path[32768]{}; GetModuleFileNameW(module,path,32768);
      Log("[DEBUG-shape-v24-GPU-MODULE] path=%s",std::filesystem::path(path).u8string().c_str());
    }
    Require(gpuCaptureApi->TriggerCapture && gpuCaptureApi->GetNumCaptures && gpuCaptureApi->GetCapture &&
            gpuCaptureApi->SetCaptureFilePathTemplate && gpuCaptureApi->IsFrameCapturing,"GfxTrace public capture API incomplete");
    auto prefix=gameDirectory/"plugin/resource-input-diagnostics"/
      ("body-afterimage-v24-pid"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
    gpuCaptureApi->SetCaptureFilePathTemplate(prefix.u8string().c_str());
    gpuCaptureFirst=gpuCaptureApi->GetNumCaptures();
    bool captureInProgress=gpuCaptureApi->IsFrameCapturing()!=0;
    if (!captureInProgress) gpuCaptureApi->TriggerCapture();
    gpuCaptureTriggered=true;
    Log("[DEBUG-shape-v24-GPU-REQUEST] assignments=%u alreadyActive=%d captureIndex=%u prefix=%s oneShot=1 nativeCapturePreserved=1",
        assignments,int(captureInProgress),gpuCaptureFirst,prefix.u8string().c_str());
  } catch(const std::exception& e) { Log("[DEBUG-shape-v24-GPU-GAP] reason=%s shapeBridgePreserved=1",e.what()); }
}
void PollGpuCapture() {
  if (!gpuCaptureTriggered || gpuCaptureReported || !gpuCaptureApi || gpuCaptureApi->GetNumCaptures()<=gpuCaptureFirst) return;
  try {
    uint32_t length=0;uint64_t timestamp=0;
    Require(gpuCaptureApi->GetCapture(gpuCaptureFirst,nullptr,&length,&timestamp)==1 && length>0 && length<32768,"GfxTrace saved capture metadata");
    std::vector<char> path(size_t(length)+1,0);++length;
    Require(gpuCaptureApi->GetCapture(gpuCaptureFirst,path.data(),&length,&timestamp)==1 && length<=path.size(),"GfxTrace saved capture path");
    Log("[DEBUG-shape-v24-GPU-SAVED] index=%u path=%s timestamp=%llu exists=%d",
        gpuCaptureFirst,path.data(),(unsigned long long)timestamp,int(std::filesystem::is_regular_file(std::filesystem::u8path(path.data()))));
    gpuCaptureReported=true;
  } catch(const std::exception& e) { Log("[DEBUG-shape-v24-GPU-GAP] phase=saved reason=%s",e.what()); }
}
#else
void RequestGpuCapture(unsigned) {}
void PollGpuCapture() {}
#endif
struct ObservationGuard {
  ObservationGuard() { observing=true; }
  ~ObservationGuard() { observing=false; }
};

void* Call(void* method, void* self = nullptr, void** arguments = nullptr) {
  Require(method && il2cpp_runtime_invoke, "runtime shape method missing");
  EiemLoadPerformance::Add(EiemLoadPerformance::Operation::ManagedInvoke);
#if defined(EIEM_LOAD_PERF)
  if(method==api.getWeight)EiemLoadPerformance::Add(EiemLoadPerformance::Operation::ShapeRead);
  if(method==api.setWeight)EiemLoadPerformance::Add(EiemLoadPerformance::Operation::ShapeWrite);
#endif
  void* exception = nullptr;
  auto value = il2cpp_runtime_invoke(method,self,arguments,&exception);
  Require(!exception, "runtime shape managed call failed");
  return value;
}
template <class T> T Scalar(void* method, void* self = nullptr, void** arguments = nullptr) {
  auto boxed = Call(method,self,arguments);
  T result{};
  Require(boxed && CopyRaw(il2cpp_object_unbox(boxed),&result,sizeof(result)), "runtime shape scalar result");
  return result;
}
bool ActualEnabled(void* renderer) {
  // DLL consumers need the rendered flag, never the game's native-intent view.
  return originalEnabledGetter?originalEnabledGetter(renderer):Scalar<unsigned char>(api.getEnabled,renderer)!=0;
}
bool Main() {
  const DWORD cachedTid = visibilityThread.load(std::memory_order_relaxed);
  if (cachedTid != 0) return GetCurrentThreadId() == cachedTid;
  bool main = Scalar<unsigned char>(api.main) != 0;
  if (main) {
    visibilityThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
    EiemLoadPerformance::ObserveMainThread();
  }
  return main;
}
bool Alive(void* object) {
  if (!object) return false;
  if (api.cachedPtrOffset) {
    uintptr_t ptr = 0;
    std::memcpy(&ptr, static_cast<const char*>(object) + api.cachedPtrOffset, sizeof(ptr));
    return ptr != 0;
  }
  if (api.cachedPtrField) {
    uintptr_t ptr = 0;
    il2cpp_field_get_value(object, api.cachedPtrField, &ptr);
    return ptr != 0;
  }
  void* arguments[] = {object};
  return Scalar<unsigned char>(api.alive, nullptr, arguments) != 0;
}
int CurrentFrame() {
  return api.frameIcall ? api.frameIcall() : (api.frame ? Scalar<int>(api.frame) : lastFrame);
}
bool ActiveInHierarchy(void* go) {
  if (!Alive(go)) return false;
  if (api.activeInHierarchyIcall) return api.activeInHierarchyIcall(go) != 0;
  if (!api.activeInHierarchy) return true;
  return Scalar<unsigned char>(api.activeInHierarchy, go) != 0;
}
float ReadBlendShapeWeight(void* renderer, int index) {
  if (api.getWeightIcall) {
#if defined(EIEM_LOAD_PERF)
    EiemLoadPerformance::Add(EiemLoadPerformance::Operation::ShapeRead);
#endif
    return api.getWeightIcall(renderer, index);
  }
  void* readArgs[] = {&index};
  return Scalar<float>(api.getWeight, renderer, readArgs);
}
void WriteBlendShapeWeight(void* renderer, int index, float target) {
  if (api.setWeightIcall) {
#if defined(EIEM_LOAD_PERF)
    EiemLoadPerformance::Add(EiemLoadPerformance::Operation::ShapeWrite);
#endif
    api.setWeightIcall(renderer, index, target);
    return;
  }
  void* writeArgs[] = {&index, &target};
  Call(api.setWeight, renderer, writeArgs);
}
std::optional<RetiredNativeIntent> TakeRetiredNativeIntent(void* renderer) {
  auto found=retiredNativeIntents.find(renderer);
  if(found==retiredNativeIntents.end())return std::nullopt;
  auto intent=std::move(found->second);
  retiredNativeIntents.erase(found);
  if(intent.renderer.Get()!=renderer||!Alive(renderer))return std::nullopt;
  return intent;
}
bool WriteEnabled(void* renderer,bool target) {
  if(ActualEnabled(renderer)==target)return false;
  struct Guard {bool old=visibilityWriting;Guard(){visibilityWriting=true;}~Guard(){visibilityWriting=old;}} guard;
  originalEnabledSetter(renderer,target);
  Require(ActualEnabled(renderer)==target,"runtime visibility readback mismatch");
  return true;
}
void RestoreReusedVisibility(void* renderer,void* mesh) {
  auto previous=retiredNativeIntents.find(renderer);
  // A retired model can remain displayed while the game finishes its handoff.
  // Restore the game's flag only once this Renderer leaves that Mesh.
  if(previous==retiredNativeIntents.end()||previous->second.mesh.Get()==mesh)return;
  auto intent=TakeRetiredNativeIntent(renderer);
  if(intent&&intent->authorSuppressed&&WriteEnabled(renderer,true)){
    static unsigned reported=0;
    if(reported<32){
      ++reported;
      Log("[CONTROL-RUNTIME-VISIBILITY-RESTORE] renderer=%p mesh=%p nativeEnabled=1",renderer,mesh);
    }
  }
}
void StopSwitchOutgoing(void* outgoing,Bound& binding) noexcept {
  auto& state=*binding.materialSwitch;
  state.outgoingMaterial.reset();
  state.outgoingPart.clear();
  try{
    RuntimeMaterials::RetireDissolve(outgoing);
    if(Alive(outgoing)){
      WriteEnabled(outgoing,false);
      RuntimeMaterials::ClearSwitchOutgoing(outgoing,state.outgoingFallback.Get());
    }
  }catch(const std::exception& e){
    Log("[MATERIAL-SWITCH-GAP] clearOutgoing=%s",e.what());
  }
}
void RestoreSwitchSlot(void* renderer,Bound& binding) {
  auto& state=*binding.materialSwitch;
  RuntimeMaterials::RetireDissolve(renderer);
  if(state.displayed&&RuntimeMaterials::CurrentSlot(renderer)==state.displayed->object.Get())
    RuntimeMaterials::SwitchSlot(renderer,state.original.Get());
  state.displayed.reset();
  state.displayedPart.clear();
}
void SwitchSlotChanged(void* renderer) noexcept {
  if(!boundCount.load(std::memory_order_relaxed)||GetCurrentThreadId()!=visibilityThread.load(std::memory_order_relaxed))return;
  auto found=bound.find(renderer);
  if(found!=bound.end()&&found->second.renderer.Get()==renderer&&found->second.materialSwitch){
    auto& state=*found->second.materialSwitch;
    if(state.slotBlocked||state.displayed)state.slotChanged=true;
    if(state.outgoingMaterial)try{
      auto current=RuntimeMaterials::CurrentSlot(renderer);
      auto displayed=state.displayed?state.displayed->object.Get():nullptr;
      if(current!=displayed&&!RuntimeMaterials::IsSwitchSlot(renderer,displayed,current))
        StopSwitchOutgoing(state.outgoingRenderer.Get(),found->second);
    }catch(const std::exception& e){Log("[MATERIAL-SWITCH-GAP] nativeSlot=%s",e.what());}
  }
}
void RetireRenderer(void* renderer) {
  auto found=bound.find(renderer);
  RuntimeMaterials::RetireDissolve(renderer);
#if defined(EIEM_MOD_ANIMATION_PROBE)
  ModAnimationProbe::Forget(renderer);
#endif
  RuntimeBones::Forget(renderer);
  if(found==bound.end())return;
  try {
    auto target=found->second.renderer.Get();
    if(auto state=found->second.materialSwitch;state&&state->outgoingMaterial)
      StopSwitchOutgoing(state->outgoingRenderer.Get(),found->second);
    if(target==renderer&&Alive(target)&&found->second.materialSwitch&&found->second.materialSwitch->displayed)
      RestoreSwitchSlot(renderer,found->second);
    if(target==renderer&&Alive(target)&&found->second.tracksNativeEnabled)
      retiredNativeIntents[renderer]=RetiredNativeIntent{found->second.renderer,Ref::Make(found->second.mesh.Get(),true),
        found->second.nativeEnabled,found->second.animationCompanion,found->second.authorSuppressed};
  } catch(const std::exception& e) {Log("[CONTROL-RUNTIME-GAP] nativeIntentRetire=%s",e.what());}
  if(found->second.animationCompanion)++companionVisibilityRevision;
  bound.erase(found);
  boundCount.store(unsigned(bound.size()));
}
void RetireAllRenderers() {while(!bound.empty())RetireRenderer(bound.begin()->first);}
void PruneCached(){
  // Cached source geometry is consulted only by capture/model events. Its
  // weak ownership is checked at those boundaries, not on every game frame.
  for(auto it=cached.begin();it!=cached.end();)if(!Alive(it->second.mesh.Get()))it=cached.erase(it);else ++it;
  for(auto it=retiredNativeIntents.begin();it!=retiredNativeIntents.end();)if(!Alive(it->second.renderer.Get()))it=retiredNativeIntents.erase(it);else ++it;
}
template <class V> std::vector<V> Array(void* object, size_t expected) {
  size_t length = 0;
  Require(ArrayLength(object,&length) && length == expected, "runtime shape array size");
  SkinningObservation::ArrayElementSize(object,sizeof(V));
  std::vector<V> result(length);
  Require(!length || CopyRaw((char*)object+32,result.data(),length*sizeof(V)), "runtime shape array data");
  return result;
}
void* VectorArray(size_t count) {
  auto value = il2cpp_array_new(api.vec3Class,count);
  Require(value != nullptr, "runtime shape delta array allocation");
  return value;
}
void Retire(std::vector<Snapshot>& snapshots) {
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::CaptureRetire);performance.hit=!snapshots.empty();
  for (auto& snapshot : snapshots) {
    auto mesh = snapshot.mesh.Get();
    if (Alive(mesh)) { void* args[] = {mesh}; Call(api.destroy,nullptr,args); }
    if (liveSnapshots) --liveSnapshots;
  }
  snapshots.clear();
}
CaptureScope::CaptureScope() : previous(scope) { scope = this; }
CaptureScope::~CaptureScope() {
  scope = previous;
  try { if (!snapshots.empty()) Retire(snapshots); }
  catch (const std::exception& e) { Log("[SHAPE-CAPTURE-GAP] retire=%s",e.what()); }
}
void Finished(void* renderer, bool ready) {
  try { if (enabled && scope && !building && renderer) scope->ready[renderer] = ready; }
  catch (const std::exception& e) { Log("[SHAPE-CAPTURE-GAP] readiness=%s",e.what()); }
}
// Registration/ownership checks always inspect the original Renderer Mesh,
// even when Capture's scoped getter is supplying an evaluated snapshot.
int RendererKind(void* renderer) {
  if(!renderer)return 0;
  // Direct diagnostic callers can provide the native getter without metadata.
  if(!il2cpp_object_get_class)return 137;
  auto c=il2cpp_object_get_class(renderer);
  if(c){
    if(c==api.skinnedMeshClass)return 137;
    if(c==api.meshRendererClass)return 23;
  }
  if(!il2cpp_class_get_name||!il2cpp_class_get_namespace||!il2cpp_class_get_parent)return 137;
  for(;c;c=il2cpp_class_get_parent(c)){
    if(c==api.skinnedMeshClass)return 137;
    if(c==api.meshRendererClass)return 23;
    auto name=il2cpp_class_get_name(c),ns=il2cpp_class_get_namespace(c);
    if(!name||!ns||strcmp(ns,"UnityEngine"))continue;
    if(!strcmp(name,"SkinnedMeshRenderer"))return 137;
    if(!strcmp(name,"MeshRenderer"))return 23;
  }return 0;
}
void* SourceFilter(void* renderer) {
  Require(api.getComponent&&api.filterType&&api.filterMesh,"static MeshFilter access unavailable");
  void* args[]={api.filterType};return Call(api.getComponent,renderer,args);
}
void* SourceMesh(void* renderer) {
  auto kind=RendererKind(renderer);
  if(kind==23){auto filter=Ref::Make(SourceFilter(renderer),false);
    return Alive(filter.Get())?Call(api.filterMesh,filter.Get()):nullptr;
  }
  return kind==137?(originalMeshGetter?originalMeshGetter(renderer):Call(api.mesh,renderer)):nullptr;
}
void* SourceMeshFor(void* renderer,const Bound& binding) {
  if(binding.filter.handle){
    auto filter=binding.filter.Get();
    return Alive(filter)?Call(api.filterMesh,filter):nullptr;
  }
  if(binding.rendererKind==137)return originalMeshGetter?originalMeshGetter(renderer):Call(api.mesh,renderer);
  return SourceMesh(renderer);
}
void* BindingMesh(void* renderer,void* attached) {
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
  if(auto original=MeshClothWriteback::OriginalMesh(renderer,attached))return original;
#endif
  return attached;
}
bool OwnsMesh(void* renderer,void* attached,void* original) {
  return attached==original||(original&&BindingMesh(renderer,attached)==original);
}
const Spec* Match(void* renderer,void* mesh,uint64_t* materialScope=nullptr,void** outgoingRenderer=nullptr,
                  bool* isOutgoing=nullptr) {
  const Spec* meshSpec=nullptr;
  std::string meshName;
  if(mesh) {
    meshName=String(Call(api.name,mesh));
    meshSpec=FindPartSpec(meshName);
  }
  if(renderer&&api.rendererGameObject&&api.name) {
    auto owner=Ref::Make(Call(api.rendererGameObject,renderer),false);
    if(Alive(owner.Get())) {
      auto marker=EiemDirectory::RendererPartMarker(String(Call(api.name,owner.Get())));
      if(EiemMaterialSwitch::OutgoingMarker(marker)){
        if(isOutgoing)*isOutgoing=true;
        return nullptr;
      }
      auto part=FindPartSpec(marker);
      if(part&&(!meshSpec||(part->package==meshSpec->package&&part->meshResource==meshSpec->meshResource)))return part;
      if(!meshSpec&&primaryMeshNames.count(meshName))
        return FullResourceReload::PrimaryRendererPart(owner.Get(),mesh,meshName,materialScope,outgoingRenderer);
    }
  }
  return meshSpec;
}
const Spec* Match(void* mesh) {return Match(nullptr,mesh);}
void Bind(void* renderer, void* mesh, const Spec& spec,uint64_t materialScope=0,void* outgoingRenderer=nullptr) {
  auto existing = bound.find(renderer);
  if (existing != bound.end() && existing->second.renderer.Get() == renderer && existing->second.mesh.Get() == mesh) return;
  if(existing!=bound.end()) {
    if(existing->second.renderer.Get()==renderer)RetireRenderer(renderer);
    else RetireRenderer(renderer);
  }
  Require(Alive(renderer) && Alive(mesh), "runtime shape binding target is no longer alive");
  // A managed Mesh wrapper can be collected while its native Renderer still
  // uses the asset. Keep that wrapper until this Renderer binding retires;
  // native validity is still checked independently on the main thread.
  Bound b{Ref::Make(renderer,true),Ref::Make(mesh,false),spec.marker,{}};
  if(spec.materialSwitch){
    b.materialSwitch=std::make_shared<Bound::MaterialSwitch>();
    if(materialSwitchOwner)b.materialSwitch->owner=materialSwitchOwner(materialScope);
    if(auto current=RuntimeMaterials::CurrentSlot(renderer))
      b.materialSwitch->original=Ref::Make(current,false);
    b.materialSwitch->outgoingRenderer=Ref::Make(outgoingRenderer,true);
    if(auto fallback=RuntimeMaterials::CurrentSlot(outgoingRenderer))
      b.materialSwitch->outgoingFallback=Ref::Make(fallback,false);
    b.authorVisible=false;
  }
  b.animationCompanion=spec.additive&&!spec.gameSkeleton.empty();
  b.tracksNativeEnabled=bool(spec.visible)||b.animationCompanion;
  b.shapeCompatible=spec.channels.empty();
  b.rendererKind=RendererKind(renderer);
  if(!spec.channels.empty()) {
    auto rendererKind=b.rendererKind;
    auto actualVertices=Scalar<int>(api.vertexCount,mesh);
    auto actualShapes=Scalar<int>(api.shapeCount,mesh);
    b.shapeCompatible=rendererKind!=23 && actualVertices==int(spec.vertices) &&
      actualShapes==int(spec.channels.size());
    if(b.shapeCompatible) for(size_t i=0;i<spec.channels.size();++i) {
      int index=int(i);void* args[]={&index};
      if(String(Call(api.shapeName,mesh,args))!=spec.channels[i]) {b.shapeCompatible=false;break;}
      b.indices.emplace(spec.channels[i],index);
    }
    if(!b.shapeCompatible)
      Log("[SHAPE-RUNTIME-LAYOUT] part=%s expectedVertices=%u actualVertices=%d expectedChannels=%zu actualChannels=%d rendererKind=%d shapeControls=disabled visibilityIndependent=1",
          spec.part.c_str(),spec.vertices,actualVertices,spec.channels.size(),actualShapes,rendererKind);
  }
  if(b.rendererKind==23)b.filter=Ref::Make(SourceFilter(renderer),false);
  auto intent=TakeRetiredNativeIntent(renderer);
  const bool restoredNativeIntent=intent&&(intent->mesh.Get()==mesh||intent->authorSuppressed);
  if (b.tracksNativeEnabled) {
    if(restoredNativeIntent){
      b.nativeEnabled=intent->nativeEnabled;
      b.authorSuppressed=intent->authorSuppressed;
      b.restoreNativeIntent=true;
    }
    else b.nativeEnabled=ActualEnabled(renderer);
  }else if(restoredNativeIntent&&intent->authorSuppressed)WriteEnabled(renderer,true);
  bound[renderer] = std::move(b);
  boundCount.store(unsigned(bound.size()));
  Log("[SHAPE-RUNTIME-BIND] renderer=%p mesh=%p part=%s vertices=%u channels=%zu shapeCompatible=%d nativeShapesRetained=1",
      renderer,mesh,spec.part.c_str(),spec.vertices,spec.channels.size(),int(bound.at(renderer).shapeCompatible));
}
Cached& Read(void* mesh, const Spec& spec) {
  auto existing = cached.find(mesh);
  if (existing != cached.end() && existing->second.mesh.Get() == mesh) return existing->second;
  Require(Scalar<unsigned char>(api.readable,mesh), "runtime shape source not readable/cache limit");
  Cached c; c.mesh = Ref::Make(mesh,true);
  c.base.positions = Array<Vec3>(Call(api.vertices,mesh),spec.vertices);
  c.base.normals = Array<Vec3>(Call(api.normals,mesh),spec.vertices);
  c.base.tangents = Array<Vec4>(Call(api.tangents,mesh),spec.vertices);
  for (size_t channelIndex=0;channelIndex<spec.channels.size();++channelIndex) {
    int index=int(channelIndex); void* indexArgs[] = {&index};
    int frames = Scalar<int>(api.frameCount,mesh,indexArgs);
    Require(frames > 0, "runtime shape native frame count");
    Channel channel{spec.channels[channelIndex],{}};
    for (int f=0;f<frames;++f) {
      void* weightArgs[] = {&index,&f};
      Frame frame; frame.weight = Scalar<float>(api.frameWeight,mesh,weightArgs);
      // Strong handles cover the whole managed call/readback sequence.
      auto positions = Ref::Make(VectorArray(spec.vertices),false);
      auto normals = Ref::Make(VectorArray(spec.vertices),false);
      auto tangents = Ref::Make(VectorArray(spec.vertices),false);
      void* args[] = {&index,&f,positions.Get(),normals.Get(),tangents.Get()};
      Call(api.frameVertices,mesh,args);
      frame.positions = Array<Vec3>(positions.Get(),spec.vertices);
      frame.normals = Array<Vec3>(normals.Get(),spec.vertices);
      frame.tangents = Array<Vec3>(tangents.Get(),spec.vertices);
      channel.frames.push_back(std::move(frame));
    }
    c.channels.push_back(std::move(channel));
  }
  Validate(c.base,c.channels);
  return cached[mesh] = std::move(c);
}
void SetChannel(void* mesh, int channel, int dimension, const void* values, int length) {
  int format = 0, start = 0, flags = 0; // Float32; normal notifications/validation.
  void* pointer = const_cast<void*>(values);
  void* args[] = {&channel,&format,&dimension,&pointer,&length,&start,&length,&flags};
  Call(api.setChannel,mesh,args);
}
// Bounded probes at the native gate and actual consumer assignment. They
// preserve every argument/result; eligibility observation alone does not
// prove that Capture's later blendShapeCount branch accepted the snapshot.
bool Supplied(void* mesh) {
  if (!scope) return false;
  for (const auto& item:scope->supplied) if (item.second==mesh) return true;
  return false;
}
#if defined(EIEM_DIAGNOSTICS)
void ObserveLayout(void* mesh,const char* phase) {
  if (!traceBoundaries || snapshotSequence>=3 || !api.attributeCount || !api.attributeDescriptor || !api.bonesPerVertex) return;
  try {
    ObservationGuard guard;
    int attributes=Scalar<int>(api.attributeCount,mesh);
    Require(attributes>=0 && attributes<=32,"capture layout attribute count");
    Log("[DEBUG-shape-v20-LAYOUT] seq=%u phase=%s mesh=%p shapes=%d boneEncoding=%d attributes=%d",
        snapshotSequence+1,phase,mesh,Scalar<int>(api.shapeCount,mesh),Scalar<int>(api.bonesPerVertex,mesh),attributes);
    for(int index=0;index<attributes;++index) {
      void* args[]={&index}; auto boxed=Call(api.attributeDescriptor,mesh,args);
      auto type=boxed?il2cpp_object_get_class(boxed):nullptr; uint32_t alignment=0;
      Require(type && il2cpp_class_value_size(type,&alignment)==16,"capture layout descriptor ABI");
      int descriptor[4]{};
      Require(CopyRaw(il2cpp_object_unbox(boxed),descriptor,sizeof(descriptor)),"capture layout descriptor read");
      Log("[DEBUG-shape-v20-ATTRIBUTE] seq=%u phase=%s attr=%d format=%d dimension=%d stream=%d",
          snapshotSequence+1,phase,descriptor[0],descriptor[1],descriptor[2],descriptor[3]);
    }
  } catch(const std::exception& e) { Log("[DEBUG-shape-v20-GAP] phase=%s reason=%s nativeCallUnaffected=1",phase,e.what()); }
}
int ShapeCount(void* mesh) {
  void* caller=_ReturnAddress();
  int result=originalShapeCount(mesh);
  if (!enabled || !traceBoundaries || !scope || building || observing || boundarySamples>=128 || !mesh) return result;
  try {
    ObservationGuard guard;
    auto name=api.name?String(Call(api.name,mesh)):std::string();
    if (!Supplied(mesh) && name.find("__EFF_SHAPE_")==std::string::npos) return result;
    ++boundarySamples;
    Log("[DEBUG-shape-v20-GATE] mesh=%p name=%s actualCount=%d suppliedSnapshot=%d callerRva=%llX originalResultPreserved=1",
        mesh,name.c_str(),result,int(Supplied(mesh)),(unsigned long long)((uintptr_t)caller-(uintptr_t)hGA));
  } catch(const std::exception& e) { Log("[DEBUG-shape-v20-GAP] phase=count reason=%s nativeCallUnaffected=1",e.what()); }
  return result;
}
void SetFilterMesh(void* filter,void* mesh) {
  void* caller=_ReturnAddress();
  originalFilterSetter(filter,mesh);
  if (scope && Supplied(mesh)) ++scope->assignments;
  if (!enabled || !traceBoundaries || !scope || observing || boundarySamples>=128 || !Supplied(mesh)) return;
  try {
    ObservationGuard guard; ++boundarySamples;
    auto actual=api.filterMesh?Call(api.filterMesh,filter):nullptr;
    Log("[DEBUG-shape-v20-ASSIGN] filter=%p submitted=%p readback=%p same=%d callerRva=%llX originalCallPreserved=1",
        filter,mesh,actual,int(actual==mesh),(unsigned long long)((uintptr_t)caller-(uintptr_t)hGA));
  } catch(const std::exception& e) { Log("[DEBUG-shape-v20-GAP] phase=assignment reason=%s nativeCallUnaffected=1",e.what()); }
}
#endif
bool RequestMatrices(void* renderer,void* pointer,int size) {
  const bool nativeResult=originalMatrixRequest(renderer,pointer,size);
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::CaptureMatrices);
  bool result=nativeResult;
  if (!scope || !enabled || building || observing || !scope->supplied.count(renderer)) return result;
  // An accepted native request owns this destination until its own completion.
  // A refused request registers no pending work. Supply only the complete
  // frozen palette prepared for this renderer's supplied snapshot; retain the
  // real Finished result and never keep or write a private renderer pointer.
  auto palette=scope->capturePalettes.find(renderer);
  auto ready=scope->ready.find(renderer);
  if (!nativeResult && palette!=scope->capturePalettes.end() && ready!=scope->ready.end() && ready->second) {
    result=EiemCaptureSkin::Deliver(palette->second,pointer,size);
    performance.hit=result;
    Log("[SHAPE-CAPTURE-MATRICES] renderer=%p bytes=%d matrices=%zu nativeAccepted=0 delivered=%d synchronous=1 callerBufferOnly=1",
        renderer,size,palette->second.size(),int(result));
#if defined(EIEM_DIAGNOSTICS)
    if (result && traceBoundaries && snapshotSequence<=3) try {
      const auto path=gameDirectory/"plugin/resource-input-diagnostics"/
        ("capture-palette-v24-pid"+std::to_string(GetCurrentProcessId())+"-seq"+std::to_string(snapshotSequence)+".bin");
      std::ofstream file(path,std::ios::binary|std::ios::trunc);
      file.write(reinterpret_cast<const char*>(palette->second.data()),size);
      Require(bool(file),"capture palette evidence write failed");
      Log("[DEBUG-shape-v24-PALETTE] path=%s bytes=%d",path.u8string().c_str(),size);
    } catch(const std::exception& e) { Log("[DEBUG-shape-v24-GAP] phase=palette-evidence reason=%s delivered=%d",e.what(),int(result)); }
#endif
  }
#if defined(EIEM_DIAGNOSTICS)
  if (traceBoundaries && boundarySamples<128) {
    ++boundarySamples;
    Log("[DEBUG-shape-v24-MATRICES] renderer=%p destination=%p bytes=%d nativeAccepted=%d returned=%d nativeRequestForwarded=1",
        renderer,pointer,size,int(nativeResult),int(result));
  }
#endif
  return result;
}
EiemCaptureSkin::Palette CapturePaletteFor(void* renderer,void* mesh) {
  Require(Main(),"capture skin palette must be read on Unity thread");
  auto bonesArray=Ref::Make(Call(api.bones,renderer),false);
  size_t count=0;
  Require(ArrayLength(bonesArray.Get(),&count) && count>0 && count<=256,"capture renderer bone slot count");
  // Transform[] is a reference array: class_value_size describes Transform's
  // object data, not its pointer-sized array elements.
  Require(il2cpp_class_get_element_class(il2cpp_object_get_class(bonesArray.Get()))==api.transformClass,
          "capture renderer bone array type");
  std::vector<void*> bones(count);
  Require(CopyRaw((char*)bonesArray.Get()+32,bones.data(),count*sizeof(void*)),"capture renderer bone array read");
  auto posesArray=Ref::Make(Call(api.bindPoses,mesh),false);
  auto poses=Array<Matrix4x4>(posesArray.Get(),count);
  auto transform=Call(api.transform,renderer);
  Require(Alive(transform),"capture renderer Transform absent");
  auto rootBone=Call(api.rootBone,renderer);
  auto captureRoot=Call(api.skinningRoot,renderer);
  const char* frameSource="skinningRoot";
  // Match the actual native Capture parent selection. Renderer/Component
  // matrices can contain the source Mesh's axis conversion; Capture resets
  // its new MeshFilter under skinningRoot, or rootBone when that is absent.
  if (!Alive(captureRoot)) {captureRoot=Alive(rootBone)?rootBone:nullptr;frameSource=captureRoot?"rootBone":"world";}
  auto root=rootBone;
  if (!root) root=transform; // Public rootBone contract permits a null root.
  Require(Alive(root),"capture root Transform expired");
  auto matrix=[&](void* method,void(*icall)(void*,Matrix4x4*),void* object) {
    Matrix4x4 value{};
    if (icall) icall(object,&value);
    else value=Scalar<Matrix4x4>(method,object);
    EiemCaptureSkin::Matrix result{};
    static_assert(sizeof(result)==sizeof(value),"public Unity Matrix4x4 extent");
    std::memcpy(result.m,value.m,sizeof(result.m));
    return result;
  };
  const auto rootWorld=matrix(api.localToWorld,api.localToWorldIcall,root);
  const auto inverse=captureRoot?matrix(api.worldToLocal,api.worldToLocalIcall,captureRoot):EiemSkinProbe::Identity();
#if defined(EIEM_DIAGNOSTICS)
  if (traceBoundaries && snapshotSequence<3) {
    const auto rows=EiemCaptureSkin::RowMatrix(inverse);
    Log("[DEBUG-shape-v24-FRAME] renderer=%p inverseSource=%s parent=%p rootBone=%p rows=%.9g,%.9g,%.9g,%.9g;%.9g,%.9g,%.9g,%.9g;%.9g,%.9g,%.9g,%.9g",
        renderer,frameSource,captureRoot,rootBone,rows[0],rows[1],rows[2],rows[3],rows[4],rows[5],rows[6],rows[7],rows[8],rows[9],rows[10],rows[11]);
  }
#endif
  std::vector<EiemCaptureSkin::Matrix> world,bindPoses;world.reserve(count);bindPoses.reserve(count);
  for (size_t slot=0;slot<count;++slot) {
    Require(Alive(bones[slot]),"capture bone Transform absent from this renderer");
    world.push_back(matrix(api.localToWorld,api.localToWorldIcall,bones[slot]));
    EiemCaptureSkin::Matrix pose{};std::memcpy(pose.m,poses[slot].m,sizeof(pose.m));bindPoses.push_back(pose);
  }
  return EiemCaptureSkin::Build(rootWorld,inverse,world,bindPoses);
}
void* SnapshotFor(void* renderer, void* source, const Spec& spec) {
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::CaptureSnapshot);
  Require(bool(scope), "runtime shape snapshot budget");
  auto ready = scope->ready.find(renderer);
  Require(ready != scope->ready.end() && ready->second, "runtime shape native skin matrices not finished");
  auto duplicate = scope->supplied.find(renderer);
  if (duplicate != scope->supplied.end()) return duplicate->second;
  performance.hit=true;
  Bind(renderer,source,spec);
  Require(bound.at(renderer).shapeCompatible,"runtime shape provenance/layout mismatch");
  auto& data = Read(source,spec);
  std::map<std::string,float> weights;
  for (const auto& item : bound.at(renderer).indices) {
    weights[item.first] = ReadBlendShapeWeight(renderer, item.second);
  }
  auto geometry = Evaluate(data.base,data.channels,weights);
  auto palette=CapturePaletteFor(renderer,source);
#if defined(EIEM_DIAGNOSTICS)
  ObserveLayout(source,"source");
#endif
  void* args[] = {source};
  auto mesh = Call(api.instantiate,nullptr,args);
  Require(mesh && mesh != source, "runtime shape snapshot allocation");
  // Attach ownership immediately: any later failure retires this copy.
  auto rooted = Ref::Make(mesh,false);
  scope->snapshots.push_back({rooted}); ++liveSnapshots;
#if defined(EIEM_DIAGNOSTICS)
  ObserveLayout(mesh,"clone");
#endif
  if (api.clear) Call(api.clear,mesh); else api.clearIcall(mesh);
#if defined(EIEM_DIAGNOSTICS)
  ObserveLayout(mesh,"clear");
#endif
  SetChannel(mesh,0,3,geometry.positions.data(),int(spec.vertices));
  SetChannel(mesh,1,3,geometry.normals.data(),int(spec.vertices));
  SetChannel(mesh,2,4,geometry.tangents.data(),int(spec.vertices));
#if defined(EIEM_DIAGNOSTICS)
  ObserveLayout(mesh,"channels");
#endif
  Call(api.recalculateBounds,mesh);
#if defined(EIEM_DIAGNOSTICS)
  Require(Scalar<int>(api.shapeCount,mesh) == 0 && Scalar<int>(api.vertexCount,mesh) == int(spec.vertices),
          "runtime shape snapshot native channel contract");
  Require(Array<Vec3>(Call(api.vertices,mesh),spec.vertices) == geometry.positions &&
          Array<Vec3>(Call(api.normals,mesh),spec.vertices) == geometry.normals &&
          Array<Vec4>(Call(api.tangents,mesh),spec.vertices) == geometry.tangents,
          "runtime shape snapshot vertex readback mismatch");
  // Public vertex setters must not disturb skinning or triangle connectivity.
  int submesh=0; unsigned char applyBase=1; void* indexArgs[]={&submesh,&applyBase};
  auto compareArray=[&](void* method,size_t step,void** a=nullptr) {
    auto first=Ref::Make(Call(method,source,a),false), second=Ref::Make(Call(method,mesh,a),false);
    size_t x=0,y=0;
    Require(ArrayLength(first.Get(),&x) && ArrayLength(second.Get(),&y) && x==y,"runtime snapshot skin/index count");
    SkinningObservation::ArrayElementSize(first.Get(),int(step)); SkinningObservation::ArrayElementSize(second.Get(),int(step));
    Bytes left(x*step),right(y*step);
    Require((!x || (CopyRaw((char*)first.Get()+32,left.data(),left.size()) && CopyRaw((char*)second.Get()+32,right.data(),right.size()))) && left==right,
            "runtime snapshot changed topology/skin palette");
  };
  compareArray(api.indices,4,indexArgs); compareArray(api.bindPoses,64); compareArray(api.boneWeights,32);
  Require(Scalar<int>(api.shapeCount,source)==int(spec.channels.size()) &&
          Array<Vec3>(Call(api.vertices,source),spec.vertices)==data.base.positions,
          "runtime snapshot changed its source Mesh");
#endif
  scope->capturePalettes.emplace(renderer,std::move(palette));
  scope->supplied.emplace(renderer,mesh);
  Log("[SHAPE-CAPTURE-SNAPSHOT] seq=%u renderer=%p source=%p snapshot=%p vertices=%u sourceShapes=%zu snapshotShapes=0 localSpace=1 immutable=1 live=%zu",
      ++snapshotSequence,renderer,source,mesh,spec.vertices,data.channels.size(),liveSnapshots);
  for (const auto& w : weights) Log("[SHAPE-CAPTURE-WEIGHT] seq=%u channel=%s weight=%.6g",snapshotSequence,w.first.c_str(),w.second);
  return mesh;
}
void* GetMesh(void* renderer) {
  auto mesh = originalMeshGetter(renderer);
  if (!scope || !enabled || building || !renderer || packageGeneration != generation.load()) return mesh;
  try {
    if (!Main()) return mesh;
    const auto* spec = Match(renderer,mesh);
    if (!spec || spec->channels.empty()) return mesh; // Uncontrolled/shape-free consumers retain native capture.
    struct Guard { Guard() { building=true; } ~Guard() { building=false; } } guard;
    return SnapshotFor(renderer,mesh,*spec);
  } catch (const std::exception& error) {
    Log("[SHAPE-CAPTURE-GAP] renderer=%p source=%p reason=%s nativeSourcePreserved=1",renderer,mesh,error.what());
    return mesh;
  }
}
void* Capture(void* self, void* root, int mask, void* info) {
  bool main=false;
  try { main=enabled && Main(); } catch(const std::exception& e) { Log("[SHAPE-CAPTURE-GAP] thread-check=%s",e.what()); }
  if (!main) return originalCapture(self,root,mask,info);
  CaptureScope capture;
  auto result = originalCapture(self,root,mask,info);
  if (result && !capture.snapshots.empty()) {
    try {
      groups.push_back({Ref::Make(self,true),Ref::Make(result,true),std::move(capture.snapshots)});
      Log("[SHAPE-CAPTURE-OWNER] controller=%p entity=%p snapshots=%zu groups=%zu",self,result,groups.back().snapshots.size(),groups.size());
      RequestGpuCapture(capture.assignments);
    } catch(const std::exception& e) {
      // The original capture already holds these Meshes. Do not retire them
      // early if ownership bookkeeping fails; retain until process shutdown.
      static std::vector<Snapshot> retained;
      for (auto& snapshot:capture.snapshots) retained.push_back(std::move(snapshot));
      capture.snapshots.clear();
      Log("[SHAPE-CAPTURE-GAP] owner=%s retainedUntilShutdown=1",e.what());
    }
  }
  return result;
}
bool PassRendererMask(void* self, void* renderer, int mask, void* info) {
  if (!originalRendererMask(self,renderer,mask,info)) return false;
  if (!scope || !enabled || !renderer || packageGeneration != generation.load()) return true;
  try {
    // Preserve the game's LOD visibility and readiness checks. Filter only
    // when it adds an eligible Renderer to the capture list.
    auto binding = bound.find(renderer);
    if (binding == bound.end()) return true;
    auto spec = specs.find(binding->second.marker);
    if (spec == specs.end() || spec->second.afterimage || binding->second.renderer.Get() != renderer) return true;
    return !Alive(renderer) || !OwnsMesh(renderer,SourceMesh(renderer),binding->second.mesh.Get());
  } catch (const std::exception& e) {
    Log("[SHAPE-CAPTURE-GAP] rendererMask=%s",e.what());
    return true;
  }
}
void Release(void* self, void* entity, void* info) {
  originalRelease(self,entity,info);
  try {
  if (!enabled || !Main()) return;
  for (auto it=groups.begin();it!=groups.end();) {
    if (it->owner.Get()==self && it->entity.Get()==entity) {
      Retire(it->snapshots); it=groups.erase(it);
      Log("[SHAPE-CAPTURE-RELEASE] controller=%p entity=%p live=%zu",self,entity,liveSnapshots);
    } else ++it;
  }
  PruneCached();
  } catch(const std::exception& e) { Log("[SHAPE-CAPTURE-GAP] release=%s",e.what()); }
}
void Reset(void* self, void* info) {
  originalReset(self,info);
  try {
  if (!enabled || !Main()) return;
  // Reset can discard managed bookkeeping without completing native capture
  // consumers. Only the game's Release call grants snapshot retirement.
  size_t retained=0;
  for (const auto& group:groups) if (group.owner.Get()==self) retained+=group.snapshots.size();
  if (retained) Log("[SHAPE-CAPTURE-RESET] controller=%p retained=%zu awaitingNativeRelease=1",self,retained);
  } catch(const std::exception& e) { Log("[SHAPE-CAPTURE-GAP] reset=%s",e.what()); }
}
bool AllowsVisibility(const Bound& binding,void* renderer=nullptr) {
  const auto dissolve=renderer?RuntimeMaterials::DissolveVisibility(renderer):std::nullopt;
  return dissolve.value_or(binding.authorVisible)&&
         (!binding.animationCompanion||binding.animationVisible);
}
bool ModelRendered(void* renderer);
void UpdateMaterialSwitch(void* renderer,Bound& binding,const Spec& spec) {
  auto& state=*binding.materialSwitch;
  const auto revision=RuntimeControls::StateRevision(spec.package);
  if(state.controlsRevision!=RuntimeControls::revision){
    state.controlsRevision=RuntimeControls::revision;
    state.profiles.reset();
    if(state.outgoingMaterial)StopSwitchOutgoing(state.outgoingRenderer.Get(),binding);
  }
  if(state.revision!=revision){
    const auto choice=spec.materialSwitch->Select(EffectiveValues(spec.package));
    const auto part=choice?*choice:std::string{};
    if(state.selectedPart!=part){
      state.profiles.reset();
      const auto event=RuntimeControls::partTransitions.find({spec.package,choice?part:state.selectedPart});
      if(state.revision!=~uint64_t(0)&&event!=RuntimeControls::partTransitions.end()&&event->second.visible==bool(choice))
        state.profiles=event->second.profiles;
      state.selectedPart=part;
    }
    const auto material=choice?controlOwners.at(spec.package)->parts.at(*choice).material:std::string{};
    if(state.material!=material||(choice&&!state.requested)||
       (state.requested&&state.requested->status==SwitchMaterial::Failed)){
      state.requested.reset();
      state.material=material;
      if(choice&&requestSwitchMaterial)try{
        state.requested=requestSwitchMaterial(state.owner,spec.package,material,spec.scopedMaterial);
      }catch(const std::exception& e){
        Log("[MATERIAL-SWITCH-GAP] request mod=%s material=%s reason=%s",spec.package.c_str(),material.c_str(),e.what());
      }
    }
    state.revision=revision;
  }
  state.waiting=state.requested&&state.requested->status==SwitchMaterial::Waiting;
  if(state.waiting)return;
  // A failed first choice leaves the native material in the slot. Keep that
  // draw visible for a selected Part; native visibility is applied separately.
  binding.authorVisible=!state.selectedPart.empty();
  const bool slotChanged=std::exchange(state.slotChanged,false);
  state.slotBlocked=false;
  const auto target=state.requested&&state.requested->status==SwitchMaterial::Ready?state.requested:nullptr;
  const bool changing=state.selectedPart.empty()?bool(state.displayed):
    target&&(target!=state.displayed||state.selectedPart!=state.displayedPart);
  if(!changing){
    if(slotChanged&&target&&target==state.displayed){
      const auto current=RuntimeMaterials::CurrentSlot(renderer);
      if(current==state.original.Get())RuntimeMaterials::SwitchSlot(renderer,target->object.Get());
    }
    state.profiles.reset();
    return;
  }
  auto* material=target?target->object.Get():nullptr;
  if(target&&!Alive(material)){state.profiles.reset();return;}
  const auto current=RuntimeMaterials::CurrentSlot(renderer);
  auto previous=state.displayed?state.displayed->object.Get():nullptr;
  // A native slot override supersedes the selected outfit until the game
  // restores its slot. Keep the most recent selection and its lease.
  if(target&&state.displayed&&current!=previous&&current!=state.original.Get()&&
     !RuntimeMaterials::IsSwitchSlot(renderer,previous,current)){
    state.slotBlocked=true;
    return;
  }
  auto profiles=std::move(state.profiles);
  auto* outgoing=state.outgoingRenderer.Get();
  const auto fadeOut=RuntimeMaterials::DissolveAmount(renderer).value_or(1.0f);
  const auto fadeIn=target&&target==state.outgoingMaterial&&state.selectedPart==state.outgoingPart?
    RuntimeMaterials::DissolveAmount(outgoing).value_or(0.0f):0.0f;
  if(state.outgoingMaterial)StopSwitchOutgoing(outgoing,binding);
  RuntimeMaterials::RetireDissolve(renderer);
  const auto mesh=binding.mesh.Get();
  const bool canFade=profiles&&binding.modelReady&&binding.nativeEnabled&&Alive(outgoing)&&
    RuntimeMaterials::CanRenderDissolve(renderer)&&ModelRendered(renderer);
  if(canFade&&previous&&RuntimeMaterials::CurrentSlot(renderer)==previous){
    try{
      state.outgoingMaterial=state.displayed;
      state.outgoingPart=state.displayedPart;
      if(RuntimeMaterials::PrepareSwitchOutgoing(renderer,outgoing,previous)&&
         RuntimeMaterials::BeginDissolve(outgoing,mesh,spec,fadeOut,false,profiles,renderer,renderer))
        WriteEnabled(outgoing,RuntimeMaterials::DissolveVisibility(outgoing).value_or(false));
      else StopSwitchOutgoing(outgoing,binding);
    }catch(const std::exception& e){
      StopSwitchOutgoing(outgoing,binding);
      Log("[MATERIAL-SWITCH-GAP] outgoing mod=%s reason=%s",spec.package.c_str(),e.what());
    }
  }
  if(!target)RestoreSwitchSlot(renderer,binding);
  else {
    if(!state.displayed&&!state.original.Get())state.original=Ref::Make(current,false);
    if((target!=state.displayed||current!=material)&&!RuntimeMaterials::SwitchSlot(renderer,material)){
      if(state.outgoingMaterial)StopSwitchOutgoing(outgoing,binding);
      return;
    }
    state.displayed=target;
    state.displayedPart=state.selectedPart;
  }
  if(canFade&&target)RuntimeMaterials::BeginDissolve(renderer,mesh,spec,fadeIn,true,profiles,renderer,renderer);
}
void UpdateAuthorVisibility(void* renderer,Bound& binding,const Spec& spec) {
  if(binding.materialSwitch){
    UpdateMaterialSwitch(renderer,binding,spec);
    return;
  }
  const bool previous=binding.authorVisible;
  binding.authorVisible=!spec.visible||spec.visible->Evaluate(EffectiveValues(spec.package))!=0;
  // A native enable refresh can consume the same state change before ApplyOutputs.
  // Arm the transition at either entry point before writing the rendered flag.
  if(binding.visibilityRevision!=~uint64_t(0)&&!binding.animationCompanion&&
     binding.nativeEnabled&&previous!=binding.authorVisible)
    RuntimeMaterials::BeginDissolve(renderer,binding.mesh.Get(),spec,previous,binding.authorVisible);
}
// Native intent and author visibility are separate. A game request to disable
// a controlled Renderer remains disabled even when the author's part is shown.
void SetEnabled(void* renderer,bool nativeRequest) {
  bool output=nativeRequest;
  try {
    if (enabled && !visibilityWriting && Main() &&
        (!bound.empty() || !retiredNativeIntents.empty())) {
      auto it=bound.find(renderer);
      if (it!=bound.end() && it->second.renderer.Get()==renderer && Alive(renderer)) {
        auto& binding=it->second;
        if(binding.tracksNativeEnabled){
          // The same native Renderer can receive a new Mesh before registration.
          if(binding.animationCompanion&&binding.nativeEnabled!=nativeRequest)++companionVisibilityRevision;
          binding.nativeEnabled=nativeRequest;
          if(OwnsMesh(renderer,SourceMeshFor(renderer,binding),binding.mesh.Get())){
            if(!nativeRequest&&binding.materialSwitch){
              auto& state=*binding.materialSwitch;
              state.profiles.reset();
              if(state.outgoingMaterial)StopSwitchOutgoing(state.outgoingRenderer.Get(),binding);
              RuntimeMaterials::RetireDissolve(renderer);
            }
            auto spec=specs.find(binding.marker);
            if(spec!=specs.end()&&spec->second.visible&&nativeRequest&&binding.modelReady&&
               !binding.materialSwitch)
              UpdateAuthorVisibility(renderer,binding,spec->second);
            output=nativeRequest && ((!binding.modelReady && !binding.animationCompanion && !binding.materialSwitch) || AllowsVisibility(binding,renderer));
          }
          binding.authorSuppressed=nativeRequest&&!output;
        }
      } else {
        auto retired=retiredNativeIntents.find(renderer);
        if(retired!=retiredNativeIntents.end()) {
          auto target=retired->second.renderer.Get();
          if(target==renderer&&Alive(target)) {
            retired->second.nativeEnabled=nativeRequest;
            if(retired->second.animationCompanion&&OwnsMesh(renderer,SourceMesh(renderer),retired->second.mesh.Get()))output=false;
            retired->second.authorSuppressed=nativeRequest&&!output;
          }
          else retiredNativeIntents.erase(retired);
        }
      }
    }
  } catch(const std::exception& e) {Log("[CONTROL-RUNTIME-GAP] nativeEnabled=%s",e.what());}
  originalEnabledSetter(renderer,output);
}
bool WriteVisibility(void* renderer,Bound& binding) {
  const bool output=binding.nativeEnabled&&AllowsVisibility(binding,renderer);
  const bool changed=WriteEnabled(renderer,output);
  binding.authorSuppressed=binding.nativeEnabled&&!output;
  if(changed&&binding.animationCompanion)++companionVisibilityRevision;
  return changed;
}
bool VisibilityDirty(Bound& binding,const Spec& spec) {
  if(binding.visibilityCheckedRevision==RuntimeControls::valueRevision)return false;
  if(binding.visibilityRevision!=RuntimeControls::StateRevision(spec.package))return true;
  binding.visibilityCheckedRevision=RuntimeControls::valueRevision;
  return false;
}
void ApplyVisibility(void* renderer,Bound& binding,const Spec& spec,bool onlyIfChanged=false) {
  if (!binding.tracksNativeEnabled || (!binding.modelReady&&!binding.animationCompanion&&!binding.materialSwitch)) return;
  if(onlyIfChanged&&!(binding.materialSwitch&&(binding.materialSwitch->waiting||binding.materialSwitch->slotChanged))&&!VisibilityDirty(binding,spec))return;
  const auto first=binding.visibilityRevision==~uint64_t(0);
  UpdateAuthorVisibility(renderer,binding,spec);
  const bool changed=WriteVisibility(renderer,binding);
  binding.visibilityRevision=RuntimeControls::StateRevision(spec.package);
  binding.visibilityCheckedRevision=RuntimeControls::valueRevision;
  if(changed||(first&&binding.animationCompanion))
    Log("[CONTROL-RUNTIME-VISIBILITY] package=%s part=%s renderer=%p authorVisible=%d nativeEnabled=%d enabled=%d",
        spec.package.c_str(),spec.part.c_str(),renderer,int(binding.authorVisible),int(binding.nativeEnabled),int(ActualEnabled(renderer)));
}
void RegisterRenderer(void* renderer,void* mesh,bool modelReady=true) {
  if (registrationPaused) return;
  mesh=BindingMesh(renderer,mesh);
  uint64_t materialScope=0;
  void* outgoing=nullptr;
  bool isOutgoing=false;
  if (auto spec=Match(renderer,mesh,&materialScope,&outgoing,&isOutgoing)) {
    Bind(renderer,mesh,*spec,materialScope,outgoing);
    auto& binding=bound.at(renderer);
    if(modelReady && !binding.modelReady) {
      // Companions are already hidden during initialization. Their actual flag
      // no longer reflects the game's last enabled request.
      if(binding.tracksNativeEnabled&&!binding.animationCompanion&&!binding.materialSwitch&&!binding.restoreNativeIntent)
        binding.nativeEnabled=ActualEnabled(renderer);
      binding.restoreNativeIntent=false;
      binding.modelReady=true;
    }
    ApplyVisibility(renderer,binding,*spec);
    if(modelReady&&(!spec->skeleton.empty()||!spec->gameSkeleton.empty()||!spec->controls.empty()||!spec->sourceShapes.empty())&&!binding.bonesRegistered){
      RuntimeBones::Register(renderer,*spec);binding.bonesRegistered=true;
    }
    if(modelReady)RuntimeMaterials::Register(renderer,mesh,*spec);
  }else if(isOutgoing)return;
  else{
    auto previous=bound.find(renderer);
    if(previous!=bound.end()&&previous->second.mesh.Get()!=mesh)RetireRenderer(renderer);
    RestoreReusedVisibility(renderer,mesh);
  }
  if(modelReady){
    RuntimeGameBones::RegisterAnchors(renderer,mesh);
    RuntimeGameBones::RegisterSkin(renderer);
  }
}
bool CurrentGeneration() {
  unsigned current=generation.load();if (current==packageGeneration) return true;
  if (current==checkedGeneration) return false;
  auto graph=std::atomic_load(&published);
  if (current!=generation.load()) return false;
  checkedGeneration=current;
  if (!graph || !controlGraph) return false;
  if(graph!=controlGraph){
    bool same=true;
    for(const auto& package:*graph){auto found=std::find_if(controlGraph->begin(),controlGraph->end(),[&](const Package& p){return p.id==package.id&&p.root==package.root;});
      same=same&&found!=controlGraph->end()&&EiemNativeInput::PackageDigest(package)==EiemNativeInput::PackageDigest(*found);}
    if(!same)Log("[CONTROL-RUNTIME-GENERATION] generation=%u committedGraphMismatch=1 activeControlsRetained=1 registrationContinues=1",current);
  }
  packageGeneration=current;
  Log("[CONTROL-RUNTIME-GENERATION] generation=%u activeControlGraph=1 registrationContinues=1",current);
  return true;
}
void RegisterModelVisibility(const std::vector<void*>& renderers,bool replace) {
  if(!api.rendererVisible&&!api.rendererVisibleIcall)return;
  std::vector<Bound*> consumers;
  for(auto renderer:renderers) {
    auto found=bound.find(renderer);
    if(found!=bound.end()&&found->second.tracksNativeEnabled&&(replace||!found->second.modelVisibility))
      consumers.push_back(&found->second);
  }
  if(consumers.empty())return;
  auto visibility=std::make_shared<ModelVisibility>();
  visibility->renderers.reserve(renderers.size());
  for(auto renderer:renderers) {
    auto found=bound.find(renderer);
    visibility->renderers.push_back(found==bound.end()?Ref::Make(renderer,true):found->second.renderer);
  }
  for(auto consumer:consumers)consumer->modelVisibility=visibility;
}
bool RendererRendered(void* renderer) {
  return Alive(renderer)&&(api.rendererVisibleIcall?api.rendererVisibleIcall(renderer):
                           Scalar<unsigned char>(api.rendererVisible,renderer)!=0);
}
bool ModelRendered(void* renderer) {
  auto found=bound.find(renderer);
  if(found==bound.end()||!found->second.modelVisibility||(!api.rendererVisible&&!api.rendererVisibleIcall))return true;
  // An author-hidden part cannot report isVisible. Its native model's other
  // renderers provide the draw signal for both incoming and outgoing parts.
  auto& model=*found->second.modelVisibility;
  if(model.sampledFrame!=lastFrame) {
    model.visible=std::any_of(model.renderers.begin(),model.renderers.end(),[](const Ref& ref){return RendererRendered(ref.Get());});
    model.sampledFrame=lastFrame;
  }
  return model.visible;
}
bool ShortcutModelRendered(const std::string& package) {
  if(!api.rendererVisible&&!api.rendererVisibleIcall)return true;
  // Build a visible Mod set only when consuming a physical shortcut. Separate
  // LODs and model copies still resolve to the same installed Mod state.
  static int sampledFrame=-2;
  static std::set<std::string> visiblePackages;
  if(sampledFrame!=lastFrame){
    visiblePackages.clear();
    for(const auto& [renderer,binding]:bound){
      if(!binding.modelReady||binding.renderer.Get()!=renderer)continue;
      auto spec=specs.find(binding.marker);
      if(spec==specs.end()||visiblePackages.count(spec->second.package))continue;
      if(binding.modelVisibility?ModelRendered(renderer):RendererRendered(renderer))visiblePackages.insert(spec->second.package);
    }
    sampledFrame=lastFrame;
  }
  return visiblePackages.count(package)!=0;
}
// The game's model completion callback supplies this exact instance root.
// Include inactive children so later visibility/LOD changes need no scene scan.
size_t RegisterModel(void* root) {
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::ModelRegister);
  if (!enabled || registrationPaused || !Main() || !Alive(root) || !CurrentGeneration()) return 0;
  PruneCached();
  Require(api.modelRenderers && api.rendererType,"runtime model registration unavailable");
  unsigned char inactive=1;void* args[]={api.rendererType,&inactive};
  auto objects=Ref::Make(Call(api.modelRenderers,root,args),false);size_t count=0;
  Require(ArrayLength(objects.Get(),&count),"runtime model renderer array absent");
  std::vector<void*> renderers;
  renderers.reserve(count);
  size_t ready=0;
  for (size_t i=0;i<count;++i) {
    void* renderer=nullptr;
    Require(CopyRaw((char*)objects.Get()+32+i*sizeof(void*),&renderer,sizeof(renderer)),"runtime model renderer element");
    if (Alive(renderer)) {
      renderers.push_back(renderer);
      auto mesh=SourceMesh(renderer);
      RegisterRenderer(renderer,mesh);
      auto binding=bound.find(renderer);
      if(binding!=bound.end()&&binding->second.renderer.Get()==renderer&&binding->second.modelReady)++ready;
    }
  }
  if(ready)RegisterModelVisibility(renderers,true);
  RuntimeAttachments::ModelReady(root);performance.hit=ready!=0;return ready;
}
size_t RegisterRendererList(void* renderers,bool modelReady) {
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::ModelRegister);
  auto klass=il2cpp_object_get_class(renderers);void *iterator=nullptr,*itemsField=nullptr,*sizeField=nullptr;
  while(auto field=il2cpp_class_get_fields(klass,&iterator)) {
    auto name=il2cpp_field_get_name(field);
    if(name&&!strcmp(name,"_items"))itemsField=field;
    if(name&&!strcmp(name,"_size"))sizeField=field;
  }
  Require(itemsField&&sizeField,"runtime shape renderer list metadata");
  void* items=nullptr;int size=0;size_t capacity=0;
  il2cpp_field_get_value(renderers,itemsField,&items);il2cpp_field_get_value(renderers,sizeField,&size);
  Require(size>=0&&ArrayLength(items,&capacity)&&size_t(size)<=capacity,"runtime shape renderer list range");
  std::vector<void*> modelRenderers;
  if(modelReady)modelRenderers.reserve(size);
  size_t ready=0;
  for(int i=0;i<size;++i) {
    void* renderer=nullptr;
    Require(CopyRaw((char*)items+32+i*sizeof(void*),&renderer,sizeof(renderer)),"runtime shape renderer list element");
    if(!Alive(renderer))continue;
    auto kind=RendererKind(renderer);
    auto mesh=kind?SourceMesh(renderer):nullptr;
    if(!kind)continue;
    if(modelReady)modelRenderers.push_back(renderer);
    RegisterRenderer(renderer,mesh,modelReady);
    auto binding=bound.find(renderer);
    if(binding!=bound.end()&&binding->second.renderer.Get()==renderer&&binding->second.modelReady)++ready;
  }
  if(ready)RegisterModelVisibility(modelRenderers,false);
  performance.hit=ready!=0;return ready;
}
bool GetEnabled(void* renderer) {
  // Capture selects a visible LOD before reading its meshes. Author-hidden
  // renderers must be excluded from that selection.
  if(scope)return originalEnabledGetter(renderer);
  // Game code can snapshot/replay visibility at any lifecycle boundary. Its
  // read must recover a Game enable flag we suppressed, even during Mesh handoff.
  // Bindings are main-thread-owned; other threads never inspect these maps.
  if(enabled&&(!bound.empty()||!retiredNativeIntents.empty())&&
     GetCurrentThreadId()==visibilityThread.load(std::memory_order_relaxed))try {
    auto binding=bound.find(renderer);
    if(binding!=bound.end()&&binding->second.tracksNativeEnabled&&
       binding->second.renderer.Get()==renderer&&Alive(renderer)&&
       (binding->second.authorSuppressed||OwnsMesh(renderer,SourceMeshFor(renderer,binding->second),binding->second.mesh.Get())))
      return binding->second.nativeEnabled;
    auto retired=retiredNativeIntents.find(renderer);
    if(retired!=retiredNativeIntents.end()&&retired->second.renderer.Get()==renderer&&Alive(renderer)&&
       (retired->second.authorSuppressed||
        (retired->second.mesh.Get()&&OwnsMesh(renderer,SourceMesh(renderer),retired->second.mesh.Get()))))
      return retired->second.nativeEnabled;
  } catch(const std::exception& e) {Log("[CONTROL-RUNTIME-GAP] nativeEnabledRead=%s",e.what());}
  return originalEnabledGetter(renderer);
}
void HelperInitialized(void* self,void* info) {
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
  PrefabAdaptationProbe::Initializing("EntityRenderHelper.InitAll");
#endif
  {
    void* preList=nullptr;
    if(helperRenderersField&&enabled&&Main())il2cpp_field_get_value(self,helperRenderersField,&preList);
    RuntimeMaterials::HelperInitScope materialInitScope(self,preList);
    originalHelperInit(self,info);
  }
#if defined(EIEM_MESH_TARGET_PROBE)
  if(Main()&&helperRenderersField)try{void* list=nullptr;il2cpp_field_get_value(self,helperRenderersField,&list);MeshTargetProbe::ConsumerList(list,"helper-init-completed");}
  catch(const std::exception& e){Log("[MESH-TARGET-GAP] phase=helper-renderer-list reason=%s",e.what());}
#endif
  try {
    if(!enabled||registrationPaused||!helperRenderersField||!Main()||!CurrentGeneration())return;
    void* list=nullptr;il2cpp_field_get_value(self,helperRenderersField,&list);
    if(!list)return;
    auto renderers=Ref::Make(list,false);auto ready=RegisterRendererList(renderers.Get(),true);
    FullResourceReload::HelperReady(self);
    if(ready)Log("[CONTROL-RUNTIME-HELPER] helper=%p ready=%zu cachedRendererList=1 sceneDiscovery=0",self,ready);
  }catch(const std::exception& e){Log("[CONTROL-RUNTIME-GAP] helperCompletion=%s",e.what());}
}
void Update() {
  EiemLoadPerformance::Scope entry(EiemLoadPerformance::UpdateEntry);
  if (!enabled || !Main()) return;
  int frame = api.frameIcall ? api.frameIcall() : Scalar<int>(api.frame);
  if (frame == lastFrame) return;
  lastFrame = frame;
  entry.hit=true;
  EiemLoadPerformance::MainFrame(unsigned(frame));
#if defined(EIEM_MESH_TARGET_PROBE)
  MeshTargetProbe::Report(frame);
#endif
#if defined(EIEM_DEMAND_LOADING_PROBE)
  DemandLoadingProbe::Report(frame);
#endif
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::PluginFrame);
#if defined(EIEM_DIAGNOSTICS)
  ReloadObservation::Frame(frame);
  LoadingObservation::Frame(frame);
#endif
  if(CurrentGeneration())RuntimeStory::Refresh();
  CommitPendingReload();
  EiemLoadPerformance::Scope controls(EiemLoadPerformance::Controls);
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
  PrefabAdaptationProbe::AdvancePending();
#endif
  if (!CurrentGeneration()) return;
  PollGpuCapture();
  // Poll once per Unity frame, independent of the number of model instances.
  double elapsed = api.elapsedIcall ? double(api.elapsedIcall()) : double(Scalar<float>(api.elapsed));
  Require(std::isfinite(elapsed) && elapsed >= 0, "runtime shape frame delta");
  EiemLoadPerformance::Frame(elapsed);
  auto window = GetForegroundWindow(); DWORD pid=0; GetWindowThreadProcessId(window,&pid);
  bool focused = active.load() && pid == GetCurrentProcessId();
  {EiemLoadPerformance::Scope input(EiemLoadPerformance::ControlInput);partTransitions.clear();EiemShortcutInput::wheelFrame.Capture(focused);PanelCommands(focused);PollControls(focused,elapsed);}
  RuntimeAnimations::Frame(elapsed,frame,focused);
  RuntimeControls::RefreshCharacterSurface();
  RuntimeCharacterSurface::Frame();
}
void ApplyOutputs(int frame) {
#if defined(EIEM_MOD_ANIMATION_PROBE)
  ModAnimationProbe::BeginFrame();
#endif
#if defined(EIEM_DIAGNOSTICS)
  if (traceBoundaries && frame%300==0)
    Log("[DEBUG-shape-v24-INPUT] frame=%d focusPid=%lu focused=%d packages=%zu bound=%zu delta=%.9g",
        frame,pid,int(focused),keys.size(),bound.size(),elapsed);
#endif
  EiemLoadPerformance::Scope bindings(EiemLoadPerformance::ControlBindings);
  for (auto it=bound.begin();it!=bound.end();) {
    auto found=specs.find(it->second.marker);
    const auto* spec=found==specs.end()?nullptr:&found->second;
    bool visibilityDirty=spec&&spec->visible&&it->second.modelReady&&
      (VisibilityDirty(it->second,*spec)||(it->second.materialSwitch&&(it->second.materialSwitch->waiting||it->second.materialSwitch->slotChanged)));
    // Shape channels can be rewritten by animation each frame. Visibility
    // already follows native setters and only needs work on author changes.
    // Spread idle weak-reference cleanup instead of polling every Renderer.
    bool cleanup=(uintptr_t(it->first)>>4)%64==unsigned(frame)%64;
    if((!spec||spec->controls.empty())&&!visibilityDirty&&!cleanup){++it;continue;}
    auto renderer=it->second.renderer.Get(), mesh=it->second.mesh.Get();
    if (renderer!=it->first || !Alive(renderer)) {
      auto key=it->first;++it;RetireRenderer(key);continue;
    }
    auto current=SourceMeshFor(renderer,it->second);
    if (!Alive(mesh)||!OwnsMesh(renderer,current,mesh)) {
      auto key=it->first;++it;RetireRenderer(key);
      if(current!=mesh&&retiredNativeIntents.count(key)&&(!current||!Match(renderer,current)))
        RestoreReusedVisibility(renderer,current);
      continue;
    }
    // The current generation may no longer define this retained Renderer.
    // Leave its last authored output intact until the owner retires it.
    if(!spec){++it;continue;}
    ApplyVisibility(renderer,it->second,*spec,true);
#if defined(EIEM_MOD_ANIMATION_PROBE)
    auto nativeShapes=it->second.shapeCompatible&&it->second.modelReady?
      ModAnimationProbe::Apply(renderer,mesh,*spec):std::set<std::string>{};
#endif
    if(it->second.shapeCompatible) for (const auto& control : spec->controls) {
#if defined(EIEM_MOD_ANIMATION_PROBE)
      if(nativeShapes.count(control.first))continue;
#endif
      // A stable Part marker can also name a replacement with new channels.
      auto channel=it->second.indices.find(control.first);
      if(channel==it->second.indices.end())continue;
      int index=channel->second;
      if(RuntimeGameBones::OwnsShape(renderer,index))continue;
      const auto weight=ShapeValue(spec->package,control.second);
      if(!std::isfinite(weight)||std::abs(weight)>EiemControlProgram::MaxShapeWeight)continue;
      float target=float(weight*100.0);
#if defined(EIEM_SHAPE_DRAW_PROBE)
      target=ShapeDrawProbe::Weight(renderer,mesh,index,target);
#endif
      float before=ReadBlendShapeWeight(renderer,index);
      if (before!=target) {
        WriteBlendShapeWeight(renderer,index,target);
#if defined(EIEM_DIAGNOSTICS)
        Require(std::abs(ReadBlendShapeWeight(renderer,index)-target)<0.0001f,"runtime shape weight readback");
        if (frame%30==0) Log("[SHAPE-RUNTIME-WEIGHT] renderer=%p channel=%s value=%.6g",renderer,control.first.c_str(),target);
#endif
      }
    }
    ++it;
  }
#if defined(EIEM_SHAPE_DRAW_PROBE)
  ShapeDrawProbe::Frame(frame);
#endif
  boundCount.store(unsigned(bound.size()));
  // Losing a managed weak reference does not prove native/GPU consumers have
  // retired. Keep their immutable snapshots until an observed native Release.
}
void Tick(void* self, void* info) {
  originalTick(self,info);
  try { Update(); } catch(const std::exception& e) { Log("[SHAPE-RUNTIME-GAP] update=%s",e.what()); }
}
void FrameTick(void* self,void* info) {
  originalFrameTick(self,info);
  try {
    Update();
    RuntimeGameBones::Tail();
    RuntimeStage::PinStagePlacement();
    RuntimeBones::FrameRetargets();
    if(Main()&&lastFrame>=0){
      RuntimeBones::ApplyBonePoses(lastFrame);
      RuntimeGlobalBonePoses::Apply(lastFrame, true);
    }
    RuntimeGlobalCloth::Frame();
#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
    GameAnimationOrderProbe::Frame();
#endif
#if defined(EIEM_MESH_CLOTH_DRAW_PROBE)
    MeshClothDrawProbe::Frame();
#endif
#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
    MeshClothRuntimeProbe::Frame();
#endif
  } catch(const std::exception& e) { Log("[SHAPE-RUNTIME-GAP] frameUpdate=%s",e.what()); }
}
void Init(void* self, void* renderers, void* configs, void* custom, bool skip, void* info) {
#if defined(EIEM_MESH_TARGET_PROBE)
  MeshTargetProbe::ConsumerList(renderers,"before-material-controller-init");
#endif
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
  PrefabAdaptationProbe::Initializing("EntityRenderHelperMaterialController.Init");
#endif
  // Share the existing exact Init detour with optional observation. The
  // observer calls this same original once; no second MinHook layer.
#if defined(EIEM_DIAGNOSTICS)
  if(ReloadObservation::ShareMaterialInit()) ReloadObservation::Material(self,renderers,configs,custom,skip,info);
  else
#endif
    originalInit(self,renderers,configs,custom,skip,info);
  try {
    if (!enabled || registrationPaused || !renderers || !Main()) return;
    // Material controllers can initialize before BaseModelViewPart saves
    // Renderer enabled state. Complete-model callbacks activate filtering.
    RegisterRendererList(renderers,false);
  } catch(const std::exception& e) { Log("[SHAPE-RUNTIME-GAP] registration=%s",e.what()); }
}
void InstallOptional(void** assemblies,size_t count) {
  // Format-2 controls are a normal feature. Diagnostic markers only govern
  // probes and GPU captures, not whether author keys work.
  auto graph=std::atomic_load(&published);
  if (!graph) return;
  bool needed=false;
  for (const auto& package:*graph) needed|=!package.parts.empty();
  try {
    Require(il2cpp_resolve_icall,"runtime shape icall resolver unavailable");
    Require(bool(graph),"runtime control package graph unavailable");
    LoadControls(graph);
    Require(!needed || !specs.empty(),"runtime controls absent");
    auto object=FindClass("UnityEngine","Object",assemblies,count), mesh=FindClass("UnityEngine","Mesh",assemblies,count);
    auto skin=FindClass("UnityEngine","SkinnedMeshRenderer",assemblies,count), time=FindClass("UnityEngine","Time",assemblies,count);
    api.vec3Class=FindClass("UnityEngine","Vector3",assemblies,count);
    api.main=Exact(object,"CurrentThreadIsMainThread",{},"System.Boolean",true);
    api.alive=Exact(object,"op_Implicit",{"UnityEngine.Object"},"System.Boolean",true);
    api.name=Exact(object,"get_name",{},"System.String",false);
    api.mesh=Exact(skin,"get_sharedMesh",{},"UnityEngine.Mesh",false);
    auto renderer=FindClass("UnityEngine","Renderer",assemblies,count);
    api.rendererGameObject=Exact(FindClass("UnityEngine","Component",assemblies,count),"get_gameObject",{},"UnityEngine.GameObject",false);
    api.activeInHierarchy=Exact(FindClass("UnityEngine","GameObject",assemblies,count),"get_activeInHierarchy",{},"System.Boolean",false);
    api.forceRenderingOff=Exact(FindClass("UnityEngine","Renderer",assemblies,count),"get_forceRenderingOff",{},"System.Boolean",false);
    api.skinnedMeshClass=skin;
    api.meshRendererClass=FindClass("UnityEngine","MeshRenderer",assemblies,count);
    api.rendererVisible=Exact(renderer,"get_isVisible",{},"System.Boolean",false);
    api.rendererVisibleIcall=(decltype(api.rendererVisibleIcall))il2cpp_resolve_icall("UnityEngine.Renderer::get_isVisible()");
    if(!api.rendererVisibleIcall)
      api.rendererVisibleIcall=(decltype(api.rendererVisibleIcall))il2cpp_resolve_icall("UnityEngine.Renderer::get_isVisible");
    Require(api.rendererGameObject,"runtime Renderer GameObject getter unavailable");
    api.getEnabled=Exact(renderer,"get_enabled",{},"System.Boolean",false);
    Require(api.getEnabled,"runtime Renderer enabled getter unavailable");
    api.modelRenderers=Exact(FindClass("UnityEngine","GameObject",assemblies,count),"GetComponentsInChildren",{"System.Type","System.Boolean"},"UnityEngine.Component[]",false);
    Require(api.modelRenderers && il2cpp_class_get_type && il2cpp_type_get_object,"runtime model renderer registration unavailable");
    api.rendererType=il2cpp_type_get_object(il2cpp_class_get_type(renderer));
    Require(api.rendererType,"runtime Renderer type missing");
    auto filter=FindClass("UnityEngine","MeshFilter",assemblies,count);
    api.filterType=il2cpp_type_get_object(il2cpp_class_get_type(filter));
    api.filterMesh=Exact(filter,"get_sharedMesh",{},"UnityEngine.Mesh",false);
    api.getComponent=Exact(FindClass("UnityEngine","Component",assemblies,count),"GetComponent",{"System.Type"},"UnityEngine.Component",false);
    Require(api.filterType&&api.filterMesh&&api.getComponent,"runtime static MeshFilter access unavailable");
    Log("[CONTROL-RUNTIME-REGISTRATION] modelCompletion=1 includeInactive=1 controllerInit=1 sceneRendererDiscovery=0");
    api.vertexCount=Exact(mesh,"get_vertexCount",{},"System.Int32",false);
    api.vertices=Exact(mesh,"get_vertices",{},"UnityEngine.Vector3[]",false);
    api.normals=Exact(mesh,"get_normals",{},"UnityEngine.Vector3[]",false);
    api.tangents=Exact(mesh,"get_tangents",{},"UnityEngine.Vector4[]",false);
    api.readable=Exact(mesh,"get_isReadable",{},"System.Boolean",false);
    api.shapeCount=Exact(mesh,"get_blendShapeCount",{},"System.Int32",false);
    api.shapeName=Exact(mesh,"GetBlendShapeName",{"System.Int32"},"System.String",false);
    api.frameCount=Exact(mesh,"GetBlendShapeFrameCount",{"System.Int32"},"System.Int32",false);
    api.frameWeight=Exact(mesh,"GetBlendShapeFrameWeight",{"System.Int32","System.Int32"},"System.Single",false);
    api.frameVertices=Exact(mesh,"GetBlendShapeFrameVertices",{"System.Int32","System.Int32","UnityEngine.Vector3[]","UnityEngine.Vector3[]","UnityEngine.Vector3[]"},"System.Void",false);
    api.getWeight=Exact(skin,"GetBlendShapeWeight",{"System.Int32"},"System.Single",false);
    api.setWeight=Exact(skin,"SetBlendShapeWeight",{"System.Int32","System.Single"},"System.Void",false);
    api.instantiate=Exact(object,"Instantiate",{"UnityEngine.Object"},"UnityEngine.Object",true);
    api.clear=Exact(mesh,"ClearBlendShapes",{},"System.Void",false);
    // This build strips the managed wrapper, but UnityPlayer retains the
    // engine's registered public Mesh binding. Resolve it through IL2CPP,
    // with no file RVA or private native pointer layout.
    if (!api.clear) {
      api.clearIcall=(decltype(api.clearIcall))il2cpp_resolve_icall("UnityEngine.Mesh::ClearBlendShapes()");
      if (!api.clearIcall) api.clearIcall=(decltype(api.clearIcall))il2cpp_resolve_icall("UnityEngine.Mesh::ClearBlendShapes");
    }
    Require(api.clear || api.clearIcall,"runtime shape snapshot ClearBlendShapes binding absent");
    api.bindPoses=Exact(mesh,"get_bindposes",{},"UnityEngine.Matrix4x4[]",false);
    auto component=FindClass("UnityEngine","Component",assemblies,count);
    auto transform=FindClass("UnityEngine","Transform",assemblies,count);
    api.transformClass=transform;
    api.bones=Exact(skin,"get_bones",{},"UnityEngine.Transform[]",false);
    api.rootBone=Exact(skin,"get_rootBone",{},"UnityEngine.Transform",false);
    api.skinningRoot=Exact(skin,"get_skinningRoot",{},"UnityEngine.Transform",false);
    api.transform=Exact(component,"get_transform",{},"UnityEngine.Transform",false);
    api.localToWorld=Exact(transform,"get_localToWorldMatrix",{},"UnityEngine.Matrix4x4",false);
    api.worldToLocal=Exact(transform,"get_worldToLocalMatrix",{},"UnityEngine.Matrix4x4",false);
    api.boneWeights=Exact(mesh,"get_boneWeights",{},"UnityEngine.BoneWeight[]",false);
    api.indices=Exact(mesh,"GetIndicesImpl",{"System.Int32","System.Boolean"},"System.Int32[]",false);
    api.setChannel=Exact(mesh,"SetSizedNativeArrayForChannel",{"UnityEngine.Rendering.VertexAttribute","UnityEngine.Rendering.VertexAttributeFormat","System.Int32","System.IntPtr","System.Int32","System.Int32","System.Int32","UnityEngine.Rendering.MeshUpdateFlags"},"System.Void",false);
    api.recalculateBounds=Exact(mesh,"RecalculateBounds",{},"System.Void",false);
    api.destroy=Exact(object,"Destroy",{"UnityEngine.Object"},"System.Void",true);
    api.frame=Exact(time,"get_frameCount",{},"System.Int32",true);
    api.elapsed=Exact(time,"get_unscaledDeltaTime",{},"System.Single",true);
    for (auto method : {api.main,api.alive,api.name,api.mesh,api.vertexCount,api.vertices,api.normals,api.tangents,api.readable,
      api.shapeCount,api.shapeName,api.frameCount,api.frameWeight,api.frameVertices,api.getWeight,api.setWeight,api.instantiate,
      api.bindPoses,api.boneWeights,api.indices,api.bones,api.rootBone,api.skinningRoot,api.transform,api.localToWorld,api.worldToLocal,api.transformClass,
      api.setChannel,api.recalculateBounds,api.destroy,api.frame,api.elapsed,api.vec3Class}) Require(method!=nullptr,"runtime shape exact API signature absent");
    Ref::weakHandle=(decltype(Ref::weakHandle))GetProcAddress(hGA,"il2cpp_gchandle_new_weakref");
    Require(Ref::weakHandle && il2cpp_array_new && il2cpp_gchandle_new && il2cpp_gchandle_get_target && il2cpp_gchandle_free,
            "runtime shape managed lifetime exports absent");
    Require(il2cpp_resolve_icall && il2cpp_class_get_parent && il2cpp_class_get_name && il2cpp_class_get_namespace &&
            il2cpp_object_get_class && il2cpp_class_get_fields && il2cpp_field_get_name && il2cpp_field_get_value &&
            il2cpp_class_value_size && il2cpp_class_get_element_class && il2cpp_object_unbox,
            "runtime shape metadata/readback exports absent");
    // Optional zero-boxing fast paths (fall back gracefully to Scalar/Call if any Unity update renames them).
    {
      void* fit = nullptr;
      while (auto f = il2cpp_class_get_fields(object, &fit)) {
        auto fn = il2cpp_field_get_name(f);
        if (!fn || strcmp(fn, "m_CachedPtr")) continue;
        if (il2cpp_field_get_flags(f) & 0x10) continue;
        auto ft = il2cpp_type_get_name(il2cpp_field_get_type(f));
        const bool ok = ft && !strcmp(ft, "System.IntPtr");
        if (ft) il2cpp_free((void*)ft);
        if (ok) {
          api.cachedPtrField = f;
          if (il2cpp_field_get_offset) {
            const size_t off = il2cpp_field_get_offset(f);
            if (off >= 2 * sizeof(void*) && off <= 64) api.cachedPtrOffset = off;
          }
          break;
        }
      }
      api.frameIcall = (int (*)())il2cpp_resolve_icall("UnityEngine.Time::get_frameCount()");
      api.elapsedIcall = (float (*)())il2cpp_resolve_icall("UnityEngine.Time::get_unscaledDeltaTime()");
      api.getWeightIcall = (float (*)(void*, int))il2cpp_resolve_icall("UnityEngine.SkinnedMeshRenderer::GetBlendShapeWeight(System.Int32)");
      api.setWeightIcall = (void (*)(void*, int, float))il2cpp_resolve_icall("UnityEngine.SkinnedMeshRenderer::SetBlendShapeWeight(System.Int32,System.Single)");
      api.activeInHierarchyIcall = (unsigned char (*)(void*))il2cpp_resolve_icall("UnityEngine.GameObject::get_activeInHierarchy()");
      api.localToWorldIcall = (void (*)(void*, Matrix4x4*))il2cpp_resolve_icall("UnityEngine.Transform::get_localToWorldMatrix_Injected(UnityEngine.Matrix4x4&)");
      api.worldToLocalIcall = (void (*)(void*, Matrix4x4*))il2cpp_resolve_icall("UnityEngine.Transform::get_worldToLocalMatrix_Injected(UnityEngine.Matrix4x4&)");
      Log("[SHAPE-RUNTIME-FAST] cachedPtr=%d(off=%zu) frame=%d dt=%d weight=%d/%d active=%d vis=%d mat=%d/%d",
          int(api.cachedPtrField != nullptr), api.cachedPtrOffset, int(api.frameIcall != nullptr), int(api.elapsedIcall != nullptr),
          int(api.getWeightIcall != nullptr), int(api.setWeightIcall != nullptr),
          int(api.activeInHierarchyIcall != nullptr), int(api.rendererVisibleIcall != nullptr),
          int(api.localToWorldIcall != nullptr), int(api.worldToLocalIcall != nullptr));
    }
    auto mask=FindClass("Beyond.Rendering","EntityVFXRendererMask",assemblies,count); uint32_t alignment=0;
    Require(mask && il2cpp_class_value_size(mask,&alignment)==4,"runtime capture renderer mask ABI mismatch");
    Log("[SHAPE-RUNTIME-API] clearManaged=%d clearRegisteredBinding=%p captureMaskBytes=4",!!api.clear,api.clearIcall);
    auto controller=FindClass("Beyond.Rendering","EntityRenderCaptureMeshController",assemblies,count);
    auto material=FindClass("Beyond.Rendering","EntityRenderHelperMaterialController",assemblies,count);
    Require(Install(controller,"Capture",{"UnityEngine.GameObject","Beyond.Rendering.EntityVFXRendererMask"},"Beyond.Rendering.EntityRenderCapturedEntity",false,(void*)Capture,(void**)&originalCapture),"runtime capture hook absent");
    if (!Install(controller,"_PassRendererMaskFilter",{"UnityEngine.Renderer","Beyond.Rendering.EntityVFXRendererMask"},"System.Boolean",false,(void*)PassRendererMask,(void**)&originalRendererMask))
      Log("[SHAPE-CAPTURE-GAP] rendererMask=unavailable PartAfterimageOverrides=disabled");
    Require(Install(controller,"Release",{"Beyond.Rendering.EntityRenderCapturedEntity"},"System.Void",false,(void*)Release,(void**)&originalRelease),"runtime capture release hook absent");
    Require(Install(controller,"Reset",{},"System.Void",false,(void*)Reset,(void**)&originalReset),"runtime capture reset hook absent");
    Require(Install(controller,"LateTick",{},"System.Void",false,(void*)Tick,(void**)&originalTick),"runtime shape tick hook absent");
    auto loop=FindClass("Beyond","TailGameLoop",assemblies,count);
    Require(Install(loop,"LateUpdate",{},"System.Void",false,(void*)FrameTick,(void**)&originalFrameTick),"runtime shape regular frame hook absent");
    Log("[SHAPE-RUNTIME-FRAME-API] entry=Beyond.TailGameLoop.LateUpdate perUnityFrame=1 captureIndependent=1");
    Require(Install(material,"Init",{"System.Collections.Generic.List<UnityEngine.Renderer>","System.Collections.Generic.List<Beyond.Rendering.EntityRendererTypeConfig>","Beyond.Rendering.EntityCustomizeRendererPropertyConfig","System.Boolean"},"System.Void",false,(void*)Init,(void**)&originalInit),"runtime shape registration hook absent");
    // Capture's managed getter wrapper dispatches to this public icall.
    // Only capture consumers receive an adapted Mesh inside a TLS scope.
    auto getter=il2cpp_resolve_icall("UnityEngine.SkinnedMeshRenderer::get_sharedMesh()");
    Require(getter && !installed.count(getter),"runtime capture shared Mesh getter unavailable");
    Require(Entry::InstallAddress(getter,"SkinnedMeshRenderer.get_sharedMesh",(void*)GetMesh,(void**)&originalMeshGetter),"runtime capture getter hook failed");
    // This adapter is required for shaped captures whose native renderer has
    // no matrix-provider job. It is independent of the optional debug marker.
    auto installIcall=[&](const char* name,void* hook,void** original) {
      auto target=il2cpp_resolve_icall(name);
      if (!target && !strcmp(name,"UnityEngine.Renderer::set_enabled(System.Boolean)"))
        target=il2cpp_resolve_icall("UnityEngine.Renderer::set_enabled");
      Require(target && !installed.count(target),"capture public binding unavailable");
      Require(Entry::InstallAddress(target,name,hook,original),"capture public hook failed");
    };
    // Public enabled binding: self, bool; writes retain native intent.
    installIcall("UnityEngine.Renderer::set_enabled(System.Boolean)",(void*)SetEnabled,(void**)&originalEnabledSetter);
    installIcall("UnityEngine.Renderer::get_enabled()",(void*)GetEnabled,(void**)&originalEnabledGetter);
    auto renderHelper=FindClass("Beyond.Gameplay.View","EntityRenderHelper",assemblies,count);
    Require(renderHelper,"runtime Renderer helper class absent");
    void* helperFields=nullptr;
    while(auto f=il2cpp_class_get_fields(renderHelper,&helperFields)) {
      auto name=il2cpp_field_get_name(f);
      if(!name||strcmp(name,"m_allChildrenRenderers"))continue;
      Require(!(il2cpp_field_get_flags(f)&0x10),"runtime helper Renderer list unexpectedly static");
      auto type=il2cpp_type_get_name(il2cpp_field_get_type(f));
      bool matches=type&&!strcmp(type,"System.Collections.Generic.List<UnityEngine.Renderer>");
      if(type)il2cpp_free((void*)type);
      Require(matches,"runtime helper Renderer list type differs");helperRenderersField=f;break;
    }
    Require(helperRenderersField&&Install(renderHelper,"InitAll",{},"System.Void",false,(void*)HelperInitialized,(void**)&originalHelperInit),"runtime helper completion hook absent");
    Log("[CONTROL-RUNTIME-HELPER-API] completion=EntityRenderHelper.InitAll cachedRendererList=1 nativeSnapshotGetter=1 sceneDiscovery=0");
    // Registered binding: self, void* destination, int bytes; no MethodInfo.
    installIcall("UnityEngine.SkinnedMeshRenderer::RequestCurrentFrameSkinMatrices",(void*)RequestMatrices,(void**)&originalMatrixRequest);
    Log("[SHAPE-CAPTURE-MATRIX-API] installed=1 perRendererSlots=1 publicTransforms=1 synchronousRefusalFallback=1");
#if defined(EIEM_DIAGNOSTICS)
    traceBoundaries=std::filesystem::exists(gameDirectory/"plugin/resource-input-diagnostics/shape-capture-boundaries.enabled");
#if defined(EIEM_SHAPE_CAPTURE_GFXTRACE)
    gpuCaptureEnabled=std::filesystem::exists(gameDirectory/"plugin/resource-input-diagnostics/shape-capture-gpu.enabled");
#endif
    if (traceBoundaries) {
      // Optional evidence must never disable the working runtime shape bridge.
      try {
        api.attributeCount=Exact(mesh,"GetVertexAttributeCountImpl",{},"System.Int32",false);
        api.attributeDescriptor=Exact(mesh,"GetVertexAttribute",{"System.Int32"},"UnityEngine.Rendering.VertexAttributeDescriptor",false);
        api.bonesPerVertex=Exact(mesh,"GetBonesPerVertexValue",{},"System.Int32",false);
        installIcall("UnityEngine.Mesh::get_blendShapeCount()",(void*)ShapeCount,(void**)&originalShapeCount);
        installIcall("UnityEngine.MeshFilter::set_sharedMesh(UnityEngine.Mesh)",(void*)SetFilterMesh,(void**)&originalFilterSetter);
        Log("[DEBUG-shape-v24-READY] count=%d assignment=%d matrixRequest=%d layout=%d sampleLimit=128 nativeCountPreserved=1",
            !!originalShapeCount,!!originalFilterSetter,!!originalMatrixRequest,
            int(api.attributeCount && api.attributeDescriptor && api.bonesPerVertex && api.filterMesh));
      } catch(const std::exception& e) { Log("[DEBUG-shape-v20-GAP] phase=install reason=%s shapeBridgePreserved=1",e.what()); }
    }
#endif
    packageGeneration=generation.load();
    CaptureObservation::afterFinished=Finished;
    Log("[SHAPE-RUNTIME-PREPARED] controlledMeshes=%zu generation=%u nativeShapeChannelsRetained=1 captureLocalSnapshot=1 captureMatrixFallback=1",specs.size(),packageGeneration);
  } catch(const std::exception& e) {
    enabled=false; CaptureObservation::afterFinished=nullptr;
    Log("[SHAPE-RUNTIME-DISABLED] reason=%s nativeSourcePreserved=1",e.what());
  }
}
void Arm() {
  enabled=CaptureObservation::afterFinished && CaptureObservation::originalFinished && originalCapture && originalRelease && originalReset && originalTick && originalFrameTick && originalInit && originalMeshGetter && originalMatrixRequest && originalEnabledSetter && originalEnabledGetter && originalHelperInit;
  RuntimeControls::shortcutModelRendered=enabled?ShortcutModelRendered:nullptr;
  if (CaptureObservation::afterFinished) Log("[SHAPE-RUNTIME-READY] enabled=%d controlsBound=%u sourceShapesRetained=1 captureSnapshotReadyGuard=1",int(enabled.load()),boundCount.load());
}
} // namespace RuntimeShapes
