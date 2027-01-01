#pragma once
#include "eiem_frame_trace.h"
#include "eiem_shape_snapshot.h"
#include "eiem_runtime_shape_identity.h"
#include "eiem_entry_controls.h"
#include "eiem_entry_game_ui.h"
#include "eiem_entry_gpu_probe.h"
namespace Entry {
namespace RuntimePerf { void OnGenerationGap(bool hidden) noexcept; }
namespace RuntimeStory { bool TryCachedWorldPresent(bool& outPresent) noexcept; }
namespace RuntimeMaterials {
bool Register(void*,void*,const RuntimeControls::Spec&);
void ForgetLazySource(void*,void*);
void Frame();void Forget(void*);void Suspend(void*);void Install(void**,size_t);
void BeginDissolve(void*,void*,const RuntimeControls::Spec&,bool,bool);
bool BeginDissolve(void*,void*,const RuntimeControls::Spec&,float,bool,
                   const std::shared_ptr<const RuntimeControls::DissolveProfiles>&,void*,void* = nullptr);
std::optional<bool> DissolveVisibility(void*) noexcept;
std::optional<float> DissolveAmount(void*) noexcept;
void RetireDissolve(void*) noexcept;
bool CanRenderDissolve(void*);
#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
using ReleaseScope = RendererCompositor::ReleaseScope;
#endif
using HelperInitScope = RendererCompositor::HelperInitScope;
}
#if !defined(EIEM_SPLIT_TU_BUILD)
namespace RuntimeBones {void Register(void*,const RuntimeControls::Spec&);void Forget(void*) noexcept;void FrameRetargets(bool postPass=false);void ApplyBonePoses(int,bool postPass=false) noexcept;}
namespace RuntimeGameBones {void Tail() noexcept;bool HasAnyRigs() noexcept;bool OwnsShape(void*,int,bool sourceOnly=false);
bool RetainsShapeControl(void*,void*,int,const std::string&,const std::string&);
void RegisterSkin(void*) noexcept;void RegisterAnchors(void*,void*);}
namespace RuntimeStage {void PinStagePlacement() noexcept;void OwnerReleasing(void* rootGo, bool skipSlots = false) noexcept;bool UpdateSceneTransitionState() noexcept;}
namespace RuntimeAttachments {void ModelReady(void*);void QueueOwnerReady(void*);bool NeedsAllHelpers() noexcept;void OwnerReleasing(void*) noexcept;void Frame();}
namespace RuntimeAnimations {void Frame(double,int,bool);}
namespace RuntimeStory {void Refresh() noexcept;}
namespace RuntimeCharacterSurface {
void Frame(int frame = 0, double dt = 0.0) noexcept;
}
namespace RuntimeGlobalCloth {void Frame() noexcept;}
namespace RuntimeGlobalBonePoses {void Apply(int,bool=false,bool=false) noexcept;}
namespace DemandLoadingProbe {struct Manifest;}
namespace FullResourceReload {
bool RootContains(void*,void*);
void HelperReady(void*, bool hasModRenderers = false);
const RuntimeControls::Spec* PrimaryRendererPart(void* owner,void* mesh,const std::string& meshName,
    uint64_t* materialScope=nullptr,void** outgoingRenderer=nullptr,bool* isLazyMaterial=nullptr);
}
#else
namespace RuntimeStory {void Refresh() noexcept;}
namespace RuntimeCharacterSurface {void Frame(int frame = 0, double dt = 0.0) noexcept;}
#endif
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
#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
inline std::atomic<bool>& managedAlive = UnityApi::managedAlive;
using Ref = UnityApi::Ref;
struct SwitchMaterial {
  enum Status {Waiting,Ready,Failed};
  Status status=Waiting;
  Ref object;
  std::atomic<uint32_t> activeHolders{0};
  std::atomic<uint64_t> idleSeq{0};
};
extern std::atomic<uint64_t> switchLeaseReleaseRevision;
// Explicit atomic holder lease for SwitchMaterial — eliminates cross-thread
// shared_ptr::use_count() heuristics between disk worker and Unity main thread.
struct SwitchMaterialLease {
  std::shared_ptr<SwitchMaterial> ptr;
  SwitchMaterialLease() noexcept = default;
  SwitchMaterialLease(std::nullptr_t) noexcept {}
  explicit SwitchMaterialLease(std::shared_ptr<SwitchMaterial> p) noexcept : ptr(std::move(p)) {
    if (ptr) {
      ptr->activeHolders.fetch_add(1, std::memory_order_acq_rel);
      ptr->idleSeq.store(0, std::memory_order_relaxed);
    }
  }
  SwitchMaterialLease(const SwitchMaterialLease& o) noexcept : ptr(o.ptr) {
    if (ptr) {
      ptr->activeHolders.fetch_add(1, std::memory_order_acq_rel);
      ptr->idleSeq.store(0, std::memory_order_relaxed);
    }
  }
  SwitchMaterialLease(SwitchMaterialLease&& o) noexcept : ptr(std::move(o.ptr)) {}
  SwitchMaterialLease& operator=(std::nullptr_t) noexcept { reset(); return *this; }
  SwitchMaterialLease& operator=(const SwitchMaterialLease& o) noexcept {
    if (this != &o) {
      if (o.ptr) {
        o.ptr->activeHolders.fetch_add(1, std::memory_order_acq_rel);
        o.ptr->idleSeq.store(0, std::memory_order_relaxed);
      }
      ReleaseRef();
      ptr = o.ptr;
    }
    return *this;
  }
  SwitchMaterialLease& operator=(SwitchMaterialLease&& o) noexcept {
    if (this != &o) {
      ReleaseRef();
      ptr = std::move(o.ptr);
    }
    return *this;
  }
  ~SwitchMaterialLease() { ReleaseRef(); }
  void reset() noexcept {
    ReleaseRef();
    ptr.reset();
  }
  void ReleaseRef() noexcept {
    if (ptr) {
      if (ptr->activeHolders.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        const uint64_t seq = switchLeaseReleaseRevision.fetch_add(1, std::memory_order_acq_rel) + 1;
        ptr->idleSeq.store(seq, std::memory_order_release);
      }
    }
  }
  explicit operator bool() const noexcept { return static_cast<bool>(ptr); }
  SwitchMaterial* get() const noexcept { return ptr.get(); }
  SwitchMaterial* operator->() const noexcept { return ptr.get(); }
  SwitchMaterial& operator*() const noexcept { return *ptr; }
  bool operator==(const SwitchMaterialLease& o) const noexcept { return ptr == o.ptr; }
  bool operator!=(const SwitchMaterialLease& o) const noexcept { return ptr != o.ptr; }
  bool operator==(std::nullptr_t) const noexcept { return !ptr; }
  bool operator!=(std::nullptr_t) const noexcept { return static_cast<bool>(ptr); }
};
using MaterialSwitchOwner=std::shared_ptr<DemandLoadingProbe::Manifest>;
using RequestSwitchMaterial=SwitchMaterialLease(*)(const MaterialSwitchOwner&,const std::string&,const std::string&,bool,bool);
using IsSwitchMaterialWarmFn=bool(*)(const MaterialSwitchOwner&,const std::string&,const std::string&,bool,bool) noexcept;
#endif
std::atomic<uint64_t> switchLeaseReleaseRevision{0};
MaterialSwitchOwner (*materialSwitchOwner)(uint64_t)=nullptr;
RequestSwitchMaterial requestSwitchMaterial=nullptr;
IsSwitchMaterialWarmFn isSwitchMaterialWarm=nullptr;
struct Cached {
  Ref mesh;
  unsigned generation = 0;
  Geometry base;
  std::vector<Channel> channels;
  // FIFO of materialized frames. Eviction releases only CPU deltas, never a live ghost.
  std::deque<std::pair<size_t,size_t>> residentFrames;
  static constexpr size_t MaxBytes=128ull*1024ull*1024ull;
  size_t approxBytes = 0;
  int lastUsedFrame = 0;
};
#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
struct ModelVisibility {
  Ref root;
  std::vector<Ref> renderers;
  int sampledFrame = -2;
  bool visible = false;
};
struct Bound {
  Ref renderer, mesh, trackedMeshRef;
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
  uint64_t cachedSpecRevision=~uint64_t(0);
  const Spec* cachedSpec=nullptr;
  const uint64_t* cachedPkgStateRev=nullptr;
  uint64_t cachedPkgStateRevCtrlRev=~uint64_t(0);
  bool shapeCompatible = true;
  std::shared_ptr<ModelVisibility> modelVisibility;
  struct MaterialSwitch {
    SwitchMaterialLease displayed,requested,outgoingMaterial;
    MaterialSwitchOwner owner;
    Ref original,outgoingRenderer,outgoingFallback;
    std::string selectedPart,displayedPart,outgoingPart,material;
    std::shared_ptr<const DissolveProfiles> profiles;
    uint64_t revision=~uint64_t(0);
    uint64_t controlsRevision=0;
    bool waiting=false;
    bool slotBlocked=false,slotChanged=false,deferredForInactive=false;
    ULONGLONG failedAt=0;
  };
  std::shared_ptr<MaterialSwitch> materialSwitch;
  struct LazyMaterial {
    MaterialSwitchOwner owner;
    SwitchMaterialLease requested,displayed;
    Ref original;
    std::string material;
    std::shared_ptr<const DissolveProfiles> pendingProfiles;
    uint64_t pendingControlsRevision=0;
    uint64_t failedStateRev=~uint64_t(0);
    uint64_t failedControlsRev=~uint64_t(0);
    bool pendingTarget=false,settled=false,prevWantVisible=false;
    bool scoped=false,waiting=false,slotChanged=false,holdingForSibling=false,deferredForInactive=false;
    Ref bindingSource;
    bool bindingPending = false;
    ULONGLONG bindingRetryAt = 0;
    ULONGLONG failedAt=0;
  };
  std::shared_ptr<LazyMaterial> lazyMaterial;
};
#endif
struct CachedSnapshotEntry {
  void* sourceKey = nullptr;
  Ref source;
  Ref mesh;
  std::vector<float> weightKey;
  uint32_t vertices = 0;
  unsigned generation = 0;
  size_t activeHolders = 0;
  int lastUsedFrame = 0;
  bool evictOnRelease = false;
};
struct Snapshot {
  Ref mesh;
  std::shared_ptr<CachedSnapshotEntry> cached;
};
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
#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
struct Api {
  void *main = nullptr, *alive = nullptr, *name = nullptr, *mesh = nullptr, *vertices = nullptr;
  void *normals = nullptr, *tangents = nullptr, *readable = nullptr, *vertexCount = nullptr;
  void *shapeCount = nullptr, *shapeName = nullptr, *frameCount = nullptr, *frameWeight = nullptr, *frameVertices = nullptr;
  void *getWeight = nullptr, *setWeight = nullptr, *instantiate = nullptr, *clear = nullptr;
  void *setChannel = nullptr, *recalculateBounds = nullptr, *destroy = nullptr;
  void *frame = nullptr, *elapsed = nullptr;
  void *getEnabled = nullptr, *getShadowCastingMode = nullptr, *modelRenderers = nullptr, *rendererType = nullptr;
  int (*getShadowCastingModeIcall)(void*) = nullptr;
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
};
#endif
Api api;
std::atomic<bool> enabled{false};
std::atomic<unsigned> boundCount{0};
std::atomic<uint64_t> boundRevision{0};
unsigned packageGeneration = 0, checkedGeneration = 0;
bool registrationPaused = false;
std::unordered_map<void*,Bound> bound;
std::vector<void*> boundKeys;
std::unordered_map<void*,size_t> boundKeyIndex;
std::unordered_map<std::string,std::vector<void*>> boundByPackage;
std::unordered_map<void*,std::string> boundPackageOf;
std::unordered_set<void*> shapeControlKeys;
std::unordered_set<void*> lazyActiveRenderers;
std::unordered_set<void*> switchActiveRenderers;
std::unordered_set<void*> deferredInactiveRenderers;
size_t lazyBoundCount = 0;
uint64_t lastApplyControlRev = ~uint64_t(0);
uint64_t lastApplyValueRev = ~uint64_t(0);
uint64_t lastApplyBoundRev = ~uint64_t(0);
uint64_t lastApplyCompanionRev = ~uint64_t(0);
bool anyLazyInFlight = false;
bool anySwitchInFlight = false;
uint64_t companionVisibilityRevision=0;
std::map<void*,Cached> cached;
std::vector<std::shared_ptr<CachedSnapshotEntry>> snapshotPool;
unsigned snapshotPoolGeneration = 0;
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
void* helperMatCtrlField=nullptr;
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

#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
void* Call(void* method, void* self = nullptr, void** arguments = nullptr) {
#else
void* Call(void* method, void* self, void** arguments) {
#endif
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
#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
template <class T> T Scalar(void* method, void* self = nullptr, void** arguments = nullptr) {
  auto boxed = Call(method,self,arguments);
  T result{};
  Require(boxed && CopyRaw(il2cpp_object_unbox(boxed),&result,sizeof(result)), "runtime shape scalar result");
  return result;
}
#endif
bool ActualEnabled(void* renderer) {
  // DLL consumers need the rendered flag, never the game's native-intent view.
  return RendererCompositor::ReadHardwareEnabled(renderer);
}
bool Main() {
  return UnityApi::Main();
}
bool Alive(void* object) {
  return UnityApi::Alive(object);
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
bool WriteEnabled(void* renderer,bool target) {
  return RendererCompositor::WriteHardwareEnabled(renderer,target);
}
void RestoreReusedVisibility(void* renderer,void* mesh) {
  RendererCompositor::RestoreReusedVisibility(renderer,mesh);
}
void StopSwitchOutgoing(void* outgoing,Bound& binding) noexcept {
  auto& state=*binding.materialSwitch;
  state.outgoingMaterial.reset();
  state.outgoingPart.clear();
  try{
    RuntimeMaterials::RetireDissolve(outgoing);
    RendererCompositor::ClearSwitchOutgoing(outgoing,state.outgoingFallback.Get());
  }catch(const std::exception& e){
    Log("[MATERIAL-SWITCH-GAP] clearOutgoing=%s",e.what());
  }
}
void RestoreSwitchSlot(void* renderer,Bound& binding) {
  auto& state=*binding.materialSwitch;
  RuntimeMaterials::RetireDissolve(renderer);
  if(state.displayed&&Alive(renderer))
    RendererCompositor::SetSwitchMaterial(renderer,state.original,{});
  state.displayed.reset();
  state.displayedPart.clear();
}
// Slot installation and model readiness can finish in either order.
// A slot event wakes a blocked handoff. Successful leases leave the active set.
void WakeLazyRenderer(void* renderer) noexcept {
  if(!renderer)return;
  lazyActiveRenderers.insert(renderer);
  anyLazyInFlight=true;
}
void BindLazySource(void* renderer,Bound& binding,const Spec& spec) {
  auto& lm=*binding.lazyMaterial;
  if(!lm.bindingPending||!binding.modelReady||!lm.displayed)return;
  if(lm.bindingRetryAt&&GetTickCount64()<lm.bindingRetryAt){
    WakeLazyRenderer(renderer);
    return;
  }
  auto mat=lm.displayed->object.Get();
  if(!Alive(mat)||RendererCompositor::UnwrappedBaseMaterial(renderer)!=mat)return;
  if(RuntimeMaterials::Register(renderer,binding.mesh.Get(),spec)){
    lm.bindingSource=lm.displayed->object;
    lm.bindingPending=false;
    lm.bindingRetryAt=0;
  }else{
    lm.bindingSource={};
    lm.bindingPending=true;
    lm.bindingRetryAt=GetTickCount64()+2000;
    WakeLazyRenderer(renderer);
  }
}
void ReleaseLazySource(void* renderer,Bound::LazyMaterial& lm) {
  // The lease may have cleared its object before the dead-slot notification.
  if(auto source=lm.bindingSource.Get())RuntimeMaterials::ForgetLazySource(renderer,source);
  lm.bindingSource={};
  lm.bindingPending=false;
  lm.bindingRetryAt=0;
}
void RestoreLazySlot(void* renderer,Bound& binding) {
  if(!binding.lazyMaterial)return;
  auto& lm=*binding.lazyMaterial;
  ReleaseLazySource(renderer,lm);
  RuntimeMaterials::RetireDissolve(renderer);
  if(lm.displayed&&Alive(renderer))
    RendererCompositor::SetSwitchMaterial(renderer,lm.original,{});
  lm.displayed.reset();
  lm.requested.reset();
  lm.waiting=false;
  lm.slotChanged=false;
  lm.holdingForSibling=false;
}
void SwitchSlotChanged(void* renderer) noexcept {
  if(!boundCount.load(std::memory_order_relaxed)||!UnityApi::OnMainThreadFast())return;
  auto found=bound.find(renderer);
  if(found==bound.end()||found->second.renderer.Get()!=renderer)return;
  if(found->second.lazyMaterial&&found->second.lazyMaterial->displayed){
    found->second.lazyMaterial->slotChanged=true;
    lazyActiveRenderers.insert(renderer);
    anyLazyInFlight=true;
  }
  if(found->second.materialSwitch){
    auto& state=*found->second.materialSwitch;
    if(state.slotBlocked||state.displayed){
      state.slotChanged=true;
      switchActiveRenderers.insert(renderer);
      anySwitchInFlight=true;
    }
    if(state.outgoingMaterial)try{
      auto current=RendererCompositor::UnwrappedBaseMaterial(renderer);
      auto displayed=state.displayed?state.displayed->object.Get():nullptr;
      if(current!=displayed)
        StopSwitchOutgoing(state.outgoingRenderer.Get(),found->second);
    }catch(const std::exception& e){Log("[MATERIAL-SWITCH-GAP] nativeSlot=%s",e.what());}
  }
}
void OnExternalSlotChanged(void* renderer) noexcept { SwitchSlotChanged(renderer); }
#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
void RetireRenderer(void* renderer, bool keepRetiredVisIntent = true) {
#else
void RetireRenderer(void* renderer, bool keepRetiredVisIntent) {
#endif
  auto found=bound.find(renderer);
  RuntimeMaterials::RetireDissolve(renderer);
#if defined(EIEM_MOD_ANIMATION_PROBE)
  ModAnimationProbe::Forget(renderer);
#endif
  RuntimeBones::Forget(renderer);
  if(found==bound.end())return;
  const bool tracksVis=found->second.tracksNativeEnabled && keepRetiredVisIntent;
  try {
    auto target=found->second.renderer.Get();
    if(auto state=found->second.materialSwitch;state&&state->outgoingMaterial)
      StopSwitchOutgoing(state->outgoingRenderer.Get(),found->second);
    if(target==renderer&&Alive(target)&&found->second.materialSwitch&&found->second.materialSwitch->displayed)
      RestoreSwitchSlot(renderer,found->second);
    if(target==renderer&&Alive(target)&&found->second.lazyMaterial&&found->second.lazyMaterial->displayed)
      RestoreLazySlot(renderer,found->second);
    RendererCompositor::ClearSwitchAndPartLayer(renderer,tracksVis);
  } catch(const std::exception& e) {Log("[CONTROL-RUNTIME-GAP] nativeIntentRetire=%s",e.what());}
  if(found->second.animationCompanion)++companionVisibilityRevision;
  if(found->second.lazyMaterial&&lazyBoundCount>0)--lazyBoundCount;
  lazyActiveRenderers.erase(renderer);
  switchActiveRenderers.erase(renderer);
  deferredInactiveRenderers.erase(renderer);
  shapeControlKeys.erase(renderer);
  if(auto pi=boundPackageOf.find(renderer);pi!=boundPackageOf.end()){
    if(auto bpi=boundByPackage.find(pi->second);bpi!=boundByPackage.end()){
      auto& vec=bpi->second;
      for(size_t i=0;i<vec.size();++i){
        if(vec[i]==renderer){vec[i]=vec.back();vec.pop_back();break;}
      }
      if(vec.empty())boundByPackage.erase(bpi);
    }
    boundPackageOf.erase(pi);
  }
  if(auto ki=boundKeyIndex.find(renderer);ki!=boundKeyIndex.end()){
    const size_t idx=ki->second,last=boundKeys.size()-1;
    if(idx!=last){void* moved=boundKeys[last];boundKeys[idx]=moved;boundKeyIndex[moved]=idx;}
    boundKeys.pop_back();boundKeyIndex.erase(ki);
  }
  bound.erase(found);
  boundCount.store(unsigned(bound.size()));
  boundRevision.fetch_add(1,std::memory_order_release);
}
void DestroySnapshotMesh(void* mesh) {
  if (Alive(mesh) && api.destroy) { void* args[] = {mesh}; Call(api.destroy,nullptr,args); }
}
void PruneSnapshotPool(bool evictAllUnheld = false) {
  constexpr size_t kMaxSnapshotPool = 12;
  constexpr size_t kMaxSnapshotsPerSource = 2;
  for (auto it = snapshotPool.begin(); it != snapshotPool.end();) {
    auto& e = *it;
    if (evictAllUnheld || e->generation != packageGeneration) e->evictOnRelease = true;
    const bool sourceDead = !Alive(e->source.Get()) || e->source.Get() != e->sourceKey;
    const bool meshDead = !Alive(e->mesh.Get());
    if (e->activeHolders == 0 && (e->evictOnRelease || sourceDead || meshDead)) {
      if (!meshDead) DestroySnapshotMesh(e->mesh.Get());
      it = snapshotPool.erase(it);
    } else {
      ++it;
    }
  }
  if (evictAllUnheld) return;
  // Cap per-source cached snapshots to avoid hoarding transient intermediate weights.
  std::map<void*, size_t> perSource;
  for (const auto& e : snapshotPool) ++perSource[e->sourceKey];
  for (const auto& [srcKey, count] : perSource) {
    size_t cur = count;
    while (cur > kMaxSnapshotsPerSource) {
      auto oldest = snapshotPool.end();
      for (auto it = snapshotPool.begin(); it != snapshotPool.end(); ++it) {
        if ((*it)->sourceKey != srcKey || (*it)->activeHolders > 0) continue;
        if (oldest == snapshotPool.end() || (*it)->lastUsedFrame < (*oldest)->lastUsedFrame) oldest = it;
      }
      if (oldest == snapshotPool.end()) break;
      DestroySnapshotMesh((*oldest)->mesh.Get());
      snapshotPool.erase(oldest);
      --cur;
    }
  }
  while (snapshotPool.size() > kMaxSnapshotPool) {
    auto oldest = snapshotPool.end();
    for (auto it = snapshotPool.begin(); it != snapshotPool.end(); ++it) {
      if ((*it)->activeHolders > 0) continue;
      if (oldest == snapshotPool.end() || (*it)->lastUsedFrame < (*oldest)->lastUsedFrame) oldest = it;
    }
    if (oldest == snapshotPool.end()) break;
    DestroySnapshotMesh((*oldest)->mesh.Get());
    snapshotPool.erase(oldest);
  }
}
void RetireAllRenderers() {
  while(!bound.empty())RetireRenderer(bound.begin()->first);
  cached.clear();
  try { PruneSnapshotPool(true); } catch (...) {}
}
void TelemetryCounts(size_t& outCached, size_t& outGroups, size_t& outLiveSnapshots) noexcept {
  outCached = cached.size();
  outGroups = groups.size();
  outLiveSnapshots = liveSnapshots;
}
#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
void PruneCached(void* protectMesh=nullptr){
#else
void PruneCached(void* protectMesh){
#endif
  // Cached source geometry is consulted only by capture/model events. Enforce both
  // dead-ref cleanup and a bounded LRU budget so shaped outfits cannot bloat CPU RAM.
  constexpr size_t kMaxCachedEntries=16;
  constexpr size_t kMaxCachedBytes=Cached::MaxBytes;
  size_t totalBytes=0;
  for(auto it=cached.begin();it!=cached.end();){
    if(it->first!=protectMesh&&!Alive(it->second.mesh.Get()))it=cached.erase(it);
    else{totalBytes+=it->second.approxBytes;++it;}
  }
  while(cached.size()>kMaxCachedEntries||totalBytes>kMaxCachedBytes){
    auto oldest=cached.end();
    for(auto it=cached.begin();it!=cached.end();++it){
      if(it->first==protectMesh)continue;
      if(oldest==cached.end()||it->second.lastUsedFrame<oldest->second.lastUsedFrame)oldest=it;
    }
    if(oldest==cached.end())break;
    totalBytes=totalBytes>=oldest->second.approxBytes?totalBytes-oldest->second.approxBytes:0;
    cached.erase(oldest);
  }
  PruneSnapshotPool(false);
}
void SweepDeadRuntimeState() noexcept;
#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
template <class V> std::vector<V> Array(void* object, size_t expected) {
  size_t length = 0;
  Require(ArrayLength(object,&length) && length == expected, "runtime shape array size");
  SkinningObservation::ArrayElementSize(object,sizeof(V));
  std::vector<V> result(length);
  Require(!length || CopyRaw((char*)object+32,result.data(),length*sizeof(V)), "runtime shape array data");
  return result;
}
#endif
void* VectorArray(size_t count) {
  auto value = il2cpp_array_new(api.vec3Class,count);
  Require(value != nullptr, "runtime shape delta array allocation");
  return value;
}
void Retire(std::vector<Snapshot>& snapshots) {
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::CaptureRetire);performance.hit=!snapshots.empty();
  for (auto& snapshot : snapshots) {
    if (snapshot.cached) {
      auto& entry = *snapshot.cached;
      if (entry.activeHolders > 0) --entry.activeHolders;
      if (entry.activeHolders == 0 && (entry.evictOnRelease || !Alive(entry.source.Get()) || entry.source.Get() != entry.sourceKey)) {
        DestroySnapshotMesh(entry.mesh.Get());
        auto it = std::find(snapshotPool.begin(), snapshotPool.end(), snapshot.cached);
        if (it != snapshotPool.end()) snapshotPool.erase(it);
      }
      snapshot.cached.reset();
    } else {
      DestroySnapshotMesh(snapshot.mesh.Get());
    }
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
void* SourceMeshWithKind(void* renderer,int kind) {
  if(kind==23){auto filter=Ref::Make(SourceFilter(renderer),false);
    if(!Alive(filter.Get()))return nullptr;
    return UnityApi::meshFilterSharedMeshGetIcall?UnityApi::meshFilterSharedMeshGetIcall(filter.Get()):Call(api.filterMesh,filter.Get());
  }
  return kind==137?(originalMeshGetter?originalMeshGetter(renderer):Call(api.mesh,renderer)):nullptr;
}
void* SourceMesh(void* renderer) {
  return SourceMeshWithKind(renderer,RendererKind(renderer));
}
void* SourceMeshFor(void* renderer,const Bound& binding) {
  if(binding.filter.handle){
    auto filter=binding.filter.Get();
    if(!Alive(filter))return nullptr;
    return UnityApi::meshFilterSharedMeshGetIcall?UnityApi::meshFilterSharedMeshGetIcall(filter):Call(api.filterMesh,filter);
  }
  if(binding.rendererKind==137)return originalMeshGetter?originalMeshGetter(renderer):Call(api.mesh,renderer);
  return SourceMesh(renderer);
}
void* BindingMesh(void* renderer,void* attached) {
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
  if(auto original=MeshClothWriteback::OriginalMesh(renderer,attached))return original;
#else
  (void)renderer;
#endif
  return attached;
}
bool IsCaptureScopeActive() noexcept { return scope != nullptr; }
bool IsVisibilityRuntimeEnabled() noexcept { return enabled.load(std::memory_order_relaxed); }
bool OwnsMesh(void* renderer,void* attached,void* original) {
  return attached==original||(original&&BindingMesh(renderer,attached)==original);
}
bool OwnsMeshForCompositor(void* renderer,void* trackedMesh) {
  if(!trackedMesh)return true;
  auto it=bound.find(renderer);
  void* src=(it!=bound.end()&&it->second.renderer.Get()==renderer)?SourceMeshFor(renderer,it->second):SourceMesh(renderer);
  return OwnsMesh(renderer,src,trackedMesh);
}
#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
const Spec* Match(void* renderer,void* mesh,uint64_t* materialScope=nullptr,void** outgoingRenderer=nullptr,
                  bool* isOutgoing=nullptr,bool* isLazyMaterial=nullptr) {
#else
const Spec* Match(void* renderer,void* mesh,uint64_t* materialScope,void** outgoingRenderer,
                  bool* isOutgoing,bool* isLazyMaterial) {
#endif
  if(isLazyMaterial)*isLazyMaterial=false;
  if(RuntimeControls::specs.empty()&&primaryMeshNames.empty())return nullptr;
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
      size_t lazyBase=0;
      uint64_t lazyScope=0;
      const bool hasLazy=EiemMaterialSwitch::HasLazyMarker(marker,lazyBase,lazyScope);
      auto part=FindPartSpec(marker);
      if(part&&(!meshSpec||(part->package==meshSpec->package&&part->meshResource==meshSpec->meshResource))){
        if(hasLazy){
          if(isLazyMaterial)*isLazyMaterial=true;
          if(materialScope)*materialScope=lazyScope;
        }
        return part;
      }
      if(!meshSpec&&primaryMeshNames.count(meshName))
        return FullResourceReload::PrimaryRendererPart(owner.Get(),mesh,meshName,materialScope,outgoingRenderer,isLazyMaterial);
    }
  }
  return meshSpec;
}
const Spec* Match(void* mesh) {return Match(nullptr,mesh);}
void Bind(void* renderer, void* mesh, const Spec& spec,uint64_t materialScope=0,void* outgoingRenderer=nullptr,bool isLazyMaterial=false) {
  auto existing = bound.find(renderer);
  if (existing != bound.end() && existing->second.renderer.Get() == renderer && existing->second.mesh.Get() == mesh) return;
  if (existing != bound.end()) RetireRenderer(renderer);
  Require(Alive(renderer) && Alive(mesh), "runtime shape binding target is no longer alive");
  UnityApi::MarkEngagedComponent(renderer);
  // A managed Mesh wrapper can be collected while its native Renderer still
  // uses the asset. Keep that wrapper until this Renderer binding retires;
  // native validity is still checked independently on the main thread.
  Bound b{Ref::Make(renderer,true),Ref::Make(mesh,false),Ref::Make(mesh,true),spec.marker,{}};
  if(spec.materialSwitch){
    b.materialSwitch=std::make_shared<Bound::MaterialSwitch>();
    if(materialSwitchOwner)b.materialSwitch->owner=materialSwitchOwner(materialScope);
    if(auto current=RendererCompositor::UnwrappedBaseMaterial(renderer))
      b.materialSwitch->original=Ref::Make(current,false);
    b.materialSwitch->outgoingRenderer=Ref::Make(outgoingRenderer,true);
    if(auto fallback=RendererCompositor::UnwrappedBaseMaterial(outgoingRenderer))
      b.materialSwitch->outgoingFallback=Ref::Make(fallback,false);
    b.authorVisible=false;
  }else if(isLazyMaterial&&!spec.material.empty()){
    b.lazyMaterial=std::make_shared<Bound::LazyMaterial>();
    if(materialSwitchOwner)b.lazyMaterial->owner=materialSwitchOwner(materialScope);
    if(auto current=RendererCompositor::UnwrappedBaseMaterial(renderer))
      b.lazyMaterial->original=Ref::Make(current,false);
    b.lazyMaterial->material=spec.material;
    b.lazyMaterial->scoped=spec.scopedMaterial;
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
  bool restoredNativeVal=true,restoredSuppressedVal=false;
  const bool restoredNativeIntent=RendererCompositor::TakeRetiredIntent(renderer,mesh,restoredNativeVal,restoredSuppressedVal);
  if (b.tracksNativeEnabled) {
    if(restoredNativeIntent){
      b.nativeEnabled=restoredNativeVal;
      b.authorSuppressed=restoredSuppressedVal;
      b.restoreNativeIntent=true;
    }
    else b.nativeEnabled=RendererCompositor::ReadNativeEnabled(renderer);
  }else if(restoredNativeIntent&&restoredSuppressedVal)WriteEnabled(renderer,true);
  auto& stored=bound[renderer]=std::move(b);
  if(boundKeyIndex.find(renderer)==boundKeyIndex.end()){
    boundKeyIndex.emplace(renderer,boundKeys.size());
    boundKeys.push_back(renderer);
  }
  if(auto prevPkg=boundPackageOf.find(renderer);prevPkg!=boundPackageOf.end()&&prevPkg->second!=spec.package){
    if(auto bpi=boundByPackage.find(prevPkg->second);bpi!=boundByPackage.end()){
      auto& vec=bpi->second;
      for(size_t i=0;i<vec.size();++i){if(vec[i]==renderer){vec[i]=vec.back();vec.pop_back();break;}}
      if(vec.empty())boundByPackage.erase(bpi);
    }
    prevPkg->second=spec.package;
    boundByPackage[spec.package].push_back(renderer);
  }else if(prevPkg==boundPackageOf.end()){
    boundPackageOf.emplace(renderer,spec.package);
    boundByPackage[spec.package].push_back(renderer);
  }
  if(stored.shapeCompatible&&!spec.controls.empty())shapeControlKeys.insert(renderer);
  else shapeControlKeys.erase(renderer);
  if(stored.lazyMaterial)++lazyBoundCount;
  if(stored.tracksNativeEnabled||stored.materialSwitch||stored.lazyMaterial){
    RendererCompositor::SwitchAndPartLayer l0;
    l0.active=true;
    l0.hasSwitchCapability=bool(stored.materialSwitch)||bool(stored.lazyMaterial);
    if(stored.materialSwitch)l0.originalMaterial=stored.materialSwitch->original;
    else if(stored.lazyMaterial)l0.originalMaterial=stored.lazyMaterial->original;
    l0.tracksVisibility=stored.tracksNativeEnabled;
    l0.preReadyBypass=!stored.modelReady&&!stored.animationCompanion&&!stored.materialSwitch&&!stored.lazyMaterial;
    l0.authorVisible=stored.authorVisible;
    l0.animationCompanion=stored.animationCompanion;
    l0.animationVisible=stored.animationVisible;
    l0.trackedMesh=Ref::Make(stored.mesh.Get(),true);
    RendererCompositor::SetSwitchAndPartLayer(renderer,l0,stored.nativeEnabled);
  }
  boundCount.store(unsigned(bound.size()));
  boundRevision.fetch_add(1,std::memory_order_release);
  Log("[SHAPE-RUNTIME-BIND] renderer=%p mesh=%p part=%s vertices=%u channels=%zu shapeCompatible=%d nativeShapesRetained=1",
      renderer,mesh,spec.part.c_str(),spec.vertices,spec.channels.size(),int(bound.at(renderer).shapeCompatible));
}
Cached& Read(void* mesh, const Spec& spec) {
  auto existing = cached.find(mesh);
  if (existing != cached.end() && existing->second.generation == packageGeneration &&
      existing->second.mesh.Get() == mesh) {
    Require(existing->second.base.positions.size()==spec.vertices &&
            existing->second.channels.size()==spec.channels.size(),"runtime shape cached layout");
    existing->second.lastUsedFrame = lastFrame;
    return existing->second;
  }
  Require(Scalar<unsigned char>(api.readable,mesh), "runtime shape source not readable/cache limit");
  Cached c; c.mesh = Ref::Make(mesh,true); c.generation = packageGeneration; c.lastUsedFrame = lastFrame;
  c.base.positions = Array<Vec3>(Call(api.vertices,mesh),spec.vertices);
  c.base.normals = Array<Vec3>(Call(api.normals,mesh),spec.vertices);
  c.base.tangents = Array<Vec4>(Call(api.tangents,mesh),spec.vertices);
  c.approxBytes = c.base.positions.size()*sizeof(Vec3) + c.base.normals.size()*sizeof(Vec3) + c.base.tangents.size()*sizeof(Vec4);
  Validate(c.base,{});
  c.channels.reserve(spec.channels.size());
  for (const auto& name:spec.channels) c.channels.push_back({name,{}});
  auto& slot = (cached[mesh] = std::move(c));
  PruneCached(mesh);
  return slot;
}
// Keep only the frame weights until a channel is active. The interpolation
// routine can then ask for one or two contributing deltas, in native order.
void ReadChannelWeights(void* mesh,Channel& channel,int index) {
  if (!channel.frames.empty()) return;
  void* args[]={&index};
  const int count=Scalar<int>(api.frameCount,mesh,args);
  Require(count>0 && count<=256,"runtime shape native frame count");
  std::vector<Frame> frames(count);
  float last=-INFINITY;
  for (int f=0;f<count;++f) {
    void* weightArgs[]={&index,&f};
    float w=Scalar<float>(api.frameWeight,mesh,weightArgs);
    Require(std::isfinite(w) && w>last,"shape frame weights must increase");
    frames[f].weight=last=w;
  }
  channel.frames=std::move(frames);
}
const Frame& ReadSnapshotFrame(void* mesh,Cached& c,size_t ci,size_t fi) {
  auto& slot=c.channels[ci].frames[fi];
  if (!slot.positions.empty()) return slot;
  const size_t vertices=c.base.positions.size();
  const size_t bytes=vertices*3*sizeof(Vec3);
  // A single source can exceed the LRU budget. Release old delta arrays
  // without invalidating the descriptors used by the current interpolation.
  while (c.approxBytes+bytes>Cached::MaxBytes && !c.residentFrames.empty()) {
    const auto oldest=c.residentFrames.front();
    c.residentFrames.pop_front();
    auto& old=c.channels[oldest.first].frames[oldest.second];
    const float weight=old.weight;
    old=Frame{};
    old.weight=weight;
    c.approxBytes-=bytes;
  }
  // Validate caps the base at 1M vertices: base plus one frame always fits.
  Require(c.approxBytes+bytes<=Cached::MaxBytes,"runtime shape snapshot cache budget");
  int index=int(ci),f=int(fi);
  auto positions=Ref::Make(VectorArray(vertices),false);
  auto normals=Ref::Make(VectorArray(vertices),false);
  auto tangents=Ref::Make(VectorArray(vertices),false);
  void* args[]={&index,&f,positions.Get(),normals.Get(),tangents.Get()};
  Call(api.frameVertices,mesh,args);
  Frame frame;
  frame.weight=slot.weight;
  frame.positions=Array<Vec3>(positions.Get(),vertices);
  frame.normals=Array<Vec3>(normals.Get(),vertices);
  frame.tangents=Array<Vec3>(tangents.Get(),vertices);
  ValidateFrame(vertices,frame);
  c.residentFrames.emplace_back(ci,fi);
  slot=std::move(frame);
  c.approxBytes+=bytes;
  return slot;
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
  // Time the original request only while the game is taking a snapshot.
  // A refused request can log a native error before EFF supplies its palette.
  const bool nativeResult = [&] {
    if (!scope) return originalMatrixRequest(renderer,pointer,size);
    EiemFrameTrace::Span native(EiemFrameTrace::Kind::NativeMatrices);
    return originalMatrixRequest(renderer,pointer,size);
  }();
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
    EiemFrameTrace::Span trace(EiemFrameTrace::Kind::Matrices);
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
  // Matrix work includes building the palette even when the mesh is pooled.
  EiemFrameTrace::Span trace(EiemFrameTrace::Kind::Matrices);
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
  EiemFrameTrace::Span trace(EiemFrameTrace::Kind::Snapshot);
  performance.hit=true;
  Bind(renderer,source,spec);
  Require(bound.at(renderer).shapeCompatible,"runtime shape provenance/layout mismatch");
  // Key by native channel order, not rounded weights: tiny nonzero
  // deformations must never reuse an undeformed snapshot (or vice versa).
  const auto& indices = bound.at(renderer).indices;
  Require(spec.vertices && spec.vertices<=1000000 && indices.size()==spec.channels.size(),
          "runtime shape snapshot layout");
  std::vector<float> weightKey;
  weightKey.reserve(indices.size());
  bool baseOnly = true;
  for (size_t i=0; i<spec.channels.size(); ++i) {
    auto index = indices.find(spec.channels[i]);
    Require(!spec.channels[i].empty() && index!=indices.end() && index->second==int(i),"runtime shape snapshot channel order");
    const float w = ReadBlendShapeWeight(renderer,int(i));
    Require(std::isfinite(w),"nonfinite shape weight");
    weightKey.push_back(w);
    if (w!=0.0f) baseOnly = false;
  }
  if (snapshotPoolGeneration != packageGeneration) {
    PruneSnapshotPool(true);
    snapshotPoolGeneration = packageGeneration;
  }
  // Immutable local-space snapshot reuse: avoids instantiating/copying/destroying
  // tens of thousands of vertices on every dash afterimage when blendshape weights
  // have not changed (especially the common all-zero weight state).
  for (auto& entry : snapshotPool) {
    if (entry->evictOnRelease || entry->generation != packageGeneration ||
        entry->sourceKey != source || entry->vertices != spec.vertices) continue;
    if (entry->weightKey != weightKey) continue;
    if (entry->source.Get() != source || !Alive(source)) continue;
    void* cachedMesh = entry->mesh.Get();
    if (!Alive(cachedMesh)) continue;
    auto palette = CapturePaletteFor(renderer, source);
    scope->snapshots.push_back({entry->mesh, entry});
    ++entry->activeHolders;
    ++liveSnapshots;
    entry->lastUsedFrame = lastFrame;
    scope->capturePalettes.emplace(renderer, std::move(palette));
    scope->supplied.emplace(renderer, cachedMesh);
    return cachedMesh;
  }
  Geometry geometry;
  if (baseOnly) {
    Require(Scalar<unsigned char>(api.readable,source),"runtime shape source not readable/cache limit");
  } else {
    std::map<std::string,float> weights;
    auto& data = Read(source,spec);
    for (size_t i=0; i<weightKey.size(); ++i) {
      if (weightKey[i]==0.0f) continue;
      auto& channel=data.channels[i];
      Require(channel.name==spec.channels[i],"runtime shape cached channel order");
      ReadChannelWeights(source,channel,int(i));
      weights.emplace(channel.name,weightKey[i]);
    }
    const auto priorBytes=data.approxBytes;
    geometry = EvaluateFrames(data.base,data.channels,weights,[&](size_t ci,size_t fi)->const Frame& {
      return ReadSnapshotFrame(source,data,ci,fi);
    });
    if (data.approxBytes>priorBytes) PruneCached(source);
  }
#if defined(EIEM_DIAGNOSTICS)
  const auto& data = Read(source,spec);
  const auto& expected = baseOnly ? data.base : geometry;
#endif
  auto palette=CapturePaletteFor(renderer,source);
#if defined(EIEM_DIAGNOSTICS)
  ObserveLayout(source,"source");
#endif
  void* args[] = {source};
  auto mesh = Call(api.instantiate,nullptr,args);
  Require(mesh && mesh != source, "runtime shape snapshot allocation");
  // Attach ownership immediately: any later failure retires this copy.
  auto rooted = Ref::Make(mesh,false);
  scope->snapshots.push_back({rooted, {}}); ++liveSnapshots;
#if defined(EIEM_DIAGNOSTICS)
  ObserveLayout(mesh,"clone");
#endif
  if (api.clear) Call(api.clear,mesh); else api.clearIcall(mesh);
#if defined(EIEM_DIAGNOSTICS)
  ObserveLayout(mesh,"clear");
#endif
  // Instantiate already copied the undeformed streams, skin, indices and
  // authored bounds. ClearBlendShapes only strips the clone's morph data.
  Require(Scalar<int>(api.shapeCount,mesh) == 0 && Scalar<int>(api.vertexCount,mesh) == int(spec.vertices),
          "runtime shape snapshot native channel contract");
  if (!baseOnly) {
    SetChannel(mesh,0,3,geometry.positions.data(),int(spec.vertices));
    SetChannel(mesh,1,3,geometry.normals.data(),int(spec.vertices));
    SetChannel(mesh,2,4,geometry.tangents.data(),int(spec.vertices));
#if defined(EIEM_DIAGNOSTICS)
    ObserveLayout(mesh,"channels");
#endif
    Call(api.recalculateBounds,mesh);
  }
#if defined(EIEM_DIAGNOSTICS)
  Require(Array<Vec3>(Call(api.vertices,mesh),spec.vertices) == expected.positions &&
          Array<Vec3>(Call(api.normals,mesh),spec.vertices) == expected.normals &&
          Array<Vec4>(Call(api.tangents,mesh),spec.vertices) == expected.tangents,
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
  auto poolEntry = std::make_shared<CachedSnapshotEntry>();
  poolEntry->sourceKey = source;
  poolEntry->source = Ref::Make(source, true);
  poolEntry->mesh = rooted;
  poolEntry->weightKey = std::move(weightKey);
  poolEntry->vertices = spec.vertices;
  poolEntry->generation = packageGeneration;
  poolEntry->activeHolders = 1;
  poolEntry->lastUsedFrame = lastFrame;
  snapshotPool.push_back(poolEntry);
  snapshotPoolGeneration = packageGeneration;
  scope->snapshots.back().cached = std::move(poolEntry);
  PruneSnapshotPool(false);
  scope->capturePalettes.emplace(renderer,std::move(palette));
  scope->supplied.emplace(renderer,mesh);
  Log("[SHAPE-CAPTURE-SNAPSHOT] seq=%u renderer=%p source=%p snapshot=%p vertices=%u sourceShapes=%zu snapshotShapes=0 localSpace=1 immutable=1 pooled=1 live=%zu baseOnly=%d",
      ++snapshotSequence,renderer,source,mesh,spec.vertices,spec.channels.size(),liveSnapshots,int(baseOnly));
  const auto& captured = scope->snapshots.back().cached->weightKey;
  for (size_t i=0; i<captured.size(); ++i)
    Log("[SHAPE-CAPTURE-WEIGHT] seq=%u channel=%s weight=%.6g",snapshotSequence,spec.channels[i].c_str(),captured[i]);
  return mesh;
}
void* GetMesh(void* renderer) {
  auto mesh = originalMeshGetter(renderer);
  if (!scope || !enabled || building || !renderer || bound.empty() || packageGeneration != generation.load()) return mesh;
  try {
    if (!Main()) return mesh;
    auto bIt = bound.find(renderer);
    if (bIt == bound.end() || bIt->second.renderer.Get() != renderer) return mesh;
    const RuntimeControls::Spec* spec = nullptr;
    if (bIt->second.cachedSpecRevision == RuntimeControls::revision && bIt->second.cachedSpec) {
      spec = bIt->second.cachedSpec;
    } else if (auto sIt = RuntimeControls::specs.find(bIt->second.marker); sIt != RuntimeControls::specs.end()) {
      spec = &sIt->second;
    }
    if (!spec || spec->channels.empty() || !OwnsMesh(renderer, mesh, bIt->second.mesh.Get())) return mesh;
    struct Guard { Guard() { building=true; } ~Guard() { building=false; } } guard;
    return SnapshotFor(renderer,mesh,*spec);
  } catch (const std::exception& error) {
    Log("[SHAPE-CAPTURE-GAP] renderer=%p source=%p reason=%s nativeSourcePreserved=1",renderer,mesh,error.what());
    return mesh;
  }
}
void* Capture(void* self, void* root, int mask, void* info) {
  if (!enabled || bound.empty()) return originalCapture(self,root,mask,info);
  bool main=false;
  try { main=Main(); } catch(const std::exception& e) { Log("[SHAPE-CAPTURE-GAP] thread-check=%s",e.what()); }
  if (!main) return originalCapture(self,root,mask,info);
  // Outer timing includes the game callback and CaptureScope cleanup.
  EiemFrameTrace::Span trace(EiemFrameTrace::Kind::Capture);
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
  // Include native release as well as EFF snapshot retirement.
  EiemFrameTrace::Span trace(EiemFrameTrace::Kind::Release);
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
#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED
bool AllowsVisibility(const Bound& binding,void* renderer=nullptr) {
#else
bool AllowsVisibility(const Bound& binding,void* renderer) {
#endif
  const auto dissolve=renderer?RuntimeMaterials::DissolveVisibility(renderer):std::nullopt;
  std::optional<bool> surfaceVis;
  if(renderer)if(auto* rec=RendererCompositor::FindRecord(renderer);rec&&rec->layer1.active)surfaceVis=rec->layer1.visible;
  return dissolve.value_or(binding.authorVisible)&&
         surfaceVis.value_or(true)&&
         (!binding.animationCompanion||binding.animationVisible);
}
bool ModelRendered(void* renderer);
bool IsShadowsOnlyRenderer(void* renderer) noexcept {
  if(!Alive(renderer))return false;
  try {
    if(api.getShadowCastingModeIcall)return api.getShadowCastingModeIcall(renderer)==3;
    if(api.getShadowCastingMode)return Scalar<int>(api.getShadowCastingMode,renderer)==3;
  }catch(...){}
  return false;
}
void UpdateMaterialSwitch(void* renderer,Bound& binding,const Spec& spec) {
  auto& state=*binding.materialSwitch;
  const auto revision=RuntimeControls::StateRevision(spec.package);
  if(state.controlsRevision!=RuntimeControls::revision){
    state.controlsRevision=RuntimeControls::revision;
    state.profiles.reset();
    if(state.outgoingMaterial)StopSwitchOutgoing(state.outgoingRenderer.Get(),binding);
  }
  if(state.displayed&&!Alive(state.displayed->object.Get())){
    state.displayed.reset();
    state.requested.reset();
    state.revision=~uint64_t(0);
    state.failedAt=0;
  }
  if(!state.selectedPart.empty()&&
     ((state.requested&&state.requested->status==SwitchMaterial::Failed)||(!state.requested&&state.failedAt!=0))){
    const ULONGLONG now=GetTickCount64();
    if(!state.failedAt)state.failedAt=now;
    else if(now-state.failedAt>=2000){
      state.failedAt=0;
      state.revision=~uint64_t(0);
    }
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
    if(choice&&!binding.nativeEnabled&&
       (state.material!=material||!state.requested||state.requested->status!=SwitchMaterial::Ready)){
      const bool warmCached=!isSwitchMaterialWarm||
                            isSwitchMaterialWarm(state.owner,spec.package,material,spec.scopedMaterial,IsShadowsOnlyRenderer(renderer));
      if(!warmCached){
        state.deferredForInactive=true;
        deferredInactiveRenderers.insert(renderer);
        state.waiting=false;
        state.revision=revision;
        binding.authorVisible=false;
        return;
      }
    }
    state.deferredForInactive=false;
    if(!binding.lazyMaterial||!binding.lazyMaterial->deferredForInactive)deferredInactiveRenderers.erase(renderer);
    if(state.material!=material||(choice&&!state.requested)||
       (state.requested&&state.requested->status==SwitchMaterial::Failed)){
      state.requested.reset();
      state.material=material;
      state.failedAt=0;
      if(choice&&requestSwitchMaterial)try{
        state.requested=requestSwitchMaterial(state.owner,spec.package,material,spec.scopedMaterial,IsShadowsOnlyRenderer(renderer));
      }catch(const std::exception& e){
        state.failedAt=GetTickCount64();
        Log("[MATERIAL-SWITCH-GAP] request mod=%s material=%s reason=%s",spec.package.c_str(),material.c_str(),e.what());
      }
    }
    state.revision=revision;
  }
  state.waiting=state.requested&&state.requested->status==SwitchMaterial::Waiting;
  if(state.waiting)return;
  if(!state.selectedPart.empty()&&state.requested&&state.requested->status==SwitchMaterial::Failed&&!state.failedAt)
    state.failedAt=GetTickCount64();
  // A failed first choice leaves the native material in the slot. Keep that
  // draw visible for a selected Part; native visibility is applied separately.
  binding.authorVisible=!state.selectedPart.empty();
  const bool slotChanged=std::exchange(state.slotChanged,false);
  state.slotBlocked=false;
  const auto target=state.requested&&state.requested->status==SwitchMaterial::Ready?state.requested:nullptr;
  const bool changing=state.selectedPart.empty()?bool(state.displayed):
    target&&(target!=state.displayed||state.selectedPart!=state.displayedPart);
  if(!changing){
    if(slotChanged&&target&&target==state.displayed&&
       !RendererCompositor::HasExternalMaterialOverride(renderer)&&
       !RendererCompositor::IsGameReplacingSlot0(renderer)){
      const auto current=RendererCompositor::UnwrappedBaseMaterial(renderer);
      if(current!=target->object.Get()&&Alive(target->object.Get())){
        RendererCompositor::SetSwitchMaterial(renderer,state.original,target->object);
      }
    }
    state.profiles.reset();
    return;
  }
  auto* material=target?target->object.Get():nullptr;
  if(target&&!Alive(material)){
    // Keep the displayed lease. Arm the outer retry set even if no other
    // control revision changes, without issuing another request this frame.
    state.requested.reset();
    state.failedAt=(std::max)(ULONGLONG(1),GetTickCount64());
    state.profiles.reset();
    return;
  }
  const auto current=RendererCompositor::UnwrappedBaseMaterial(renderer);
  auto previous=state.displayed?state.displayed->object.Get():nullptr;
  // A native slot override supersedes the selected outfit until the game
  // restores its slot. Keep the most recent selection and its lease.
  if(target&&state.displayed&&RendererCompositor::HasExternalMaterialOverride(renderer)&&
     current!=previous&&current!=state.original.Get()){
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
  const bool canFade=profiles&&binding.modelReady&&binding.nativeEnabled&&
    RuntimeMaterials::CanRenderDissolve(renderer)&&ModelRendered(renderer);
  if(canFade&&Alive(outgoing)&&previous&&RendererCompositor::UnwrappedBaseMaterial(renderer)==previous){
    try{
      state.outgoingMaterial=state.displayed;
      state.outgoingPart=state.displayedPart;
      if(RendererCompositor::PrepareSwitchOutgoing(renderer,outgoing,previous)&&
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
    if(!state.displayed&&!state.original.Get()&&Alive(current)&&
       !RendererCompositor::IsGameReplacingMaterial(renderer,current)&&
       !RendererCompositor::HasExternalMaterialOverride(renderer)){
      state.original=Ref::Make(current,false);
    }
    if(target!=state.displayed||current!=material){
      if(!RendererCompositor::materialHooksEnabled){
        if(state.outgoingMaterial)StopSwitchOutgoing(outgoing,binding);
        return;
      }
      RendererCompositor::SetSwitchMaterial(renderer,state.original,target->object);
    }
    state.displayed=target;
    state.displayedPart=state.selectedPart;
  }
  if(canFade&&target)RuntimeMaterials::BeginDissolve(renderer,mesh,spec,fadeIn,true,profiles,renderer,renderer);
}
const Spec* SpecFor(Bound& binding) noexcept;
bool SiblingLazyWaiting(const Bound& binding,const std::string& package) {
  if(!binding.modelVisibility)return false;
  for(const auto& ref:binding.modelVisibility->renderers){
    void* other=ref.Get();
    if(!other)continue;
    auto it=bound.find(other);
    if(it==bound.end()||&it->second==&binding||!it->second.lazyMaterial)continue;
    const auto* otherSpec=SpecFor(it->second);
    if(!otherSpec||otherSpec->package!=package)continue;
    const auto& otherLm=*it->second.lazyMaterial;
    const bool liveWaiting=otherLm.requested?otherLm.requested->status==SwitchMaterial::Waiting:otherLm.waiting;
    if(liveWaiting)return true;
  }
  return false;
}
void UpdateLazyMaterial(void* renderer,Bound& binding,const Spec& spec) {
  auto& lm=*binding.lazyMaterial;
  if(lm.pendingControlsRevision!=RuntimeControls::revision){
    lm.pendingProfiles.reset();
    lm.pendingControlsRevision=RuntimeControls::revision;
  }
  const bool previous=binding.authorVisible;
  const bool wantVisible=!spec.visible||spec.visible->Evaluate(EffectiveValues(spec.package))!=0;
  const bool wasWantVisible=lm.prevWantVisible;
  lm.prevWantVisible=wantVisible;
  // Capture per-frame partTransitions BEFORE any early return for async lazy load or sibling hold,
  // because RuntimeShapes::Update() clears partTransitions on Frame N+1!
  if(lm.settled){
    const auto event=RuntimeControls::partTransitions.find({spec.package,spec.part});
    if(event!=RuntimeControls::partTransitions.end()&&event->second.visible==wantVisible&&event->second.profiles){
      lm.pendingProfiles=event->second.profiles;
      lm.pendingTarget=wantVisible;
      lm.pendingControlsRevision=RuntimeControls::revision;
    }else if(wantVisible==previous&&lm.pendingProfiles&&lm.pendingTarget!=wantVisible){
      lm.pendingProfiles.reset();
    }
  }
  auto resolveDissolveProfiles=[&](bool target)->std::shared_ptr<const DissolveProfiles>{
    if(lm.pendingProfiles&&lm.pendingTarget==target&&lm.pendingControlsRevision==RuntimeControls::revision)
      return std::move(lm.pendingProfiles);
    const auto event=RuntimeControls::partTransitions.find({spec.package,spec.part});
    if(event!=RuntimeControls::partTransitions.end()&&event->second.visible==target)
      return event->second.profiles;
    return nullptr;
  };
  if(wantVisible){
    lm.holdingForSibling=false;
    if(lm.displayed&&!Alive(lm.displayed->object.Get())){
      ReleaseLazySource(renderer,lm);
      lm.displayed.reset();
      lm.requested.reset();
      lm.failedAt=0;
    }
    if(lm.requested&&lm.requested->status==SwitchMaterial::Ready&&!Alive(lm.requested->object.Get()))
      lm.requested.reset();
    // Skip cold async switch loads on disabled LOD1/2/3 renderers until Unity enables them;
    // warm cached materials still bind immediately with zero I/O, and OnNativeEnabledChanged
    // wakes deferred renderers with zero placeholder flash.
    if(!binding.nativeEnabled&&(!lm.requested||lm.requested->status!=SwitchMaterial::Ready||lm.material!=spec.material)){
      const bool warmCached=!isSwitchMaterialWarm||
                            isSwitchMaterialWarm(lm.owner,spec.package,spec.material,spec.scopedMaterial,IsShadowsOnlyRenderer(renderer));
      if(!warmCached){
        lm.deferredForInactive=true;
        deferredInactiveRenderers.insert(renderer);
        lm.waiting=false;
        binding.authorVisible=false;
        return;
      }
    }
    lm.deferredForInactive=false;
    if(!binding.materialSwitch||!binding.materialSwitch->deferredForInactive)deferredInactiveRenderers.erase(renderer);
    const uint64_t curStateRev=StateRevision(spec.package);
    const bool isFailed=(lm.requested&&lm.requested->status==SwitchMaterial::Failed)||(!lm.requested&&lm.failedAt!=0);
    const ULONGLONG now=GetTickCount64();
    if(isFailed){
      if(lm.failedStateRev==~uint64_t(0)){
        lm.failedStateRev=curStateRev;
        lm.failedControlsRev=RuntimeControls::revision;
      }
      if(!lm.failedAt)lm.failedAt=now;
    }else{
      lm.failedAt=0;
    }
    const bool retryAfterFailure=isFailed&&
      (!wasWantVisible||lm.material!=spec.material||lm.scoped!=spec.scopedMaterial||
       lm.failedStateRev!=curStateRev||lm.failedControlsRev!=RuntimeControls::revision||
       (lm.failedAt!=0&&now-lm.failedAt>=2000));
    const bool needRequest=(!lm.requested&&lm.failedAt==0)||lm.material!=spec.material||
      lm.scoped!=spec.scopedMaterial||retryAfterFailure;
    if(needRequest){
      lm.material=spec.material;
      lm.scoped=spec.scopedMaterial;
      lm.failedStateRev=~uint64_t(0);
      lm.failedControlsRev=~uint64_t(0);
      lm.failedAt=0;
      lm.requested.reset();
      if(requestSwitchMaterial)try{
        lm.requested=requestSwitchMaterial(lm.owner,spec.package,lm.material,lm.scoped,IsShadowsOnlyRenderer(renderer));
      }catch(const std::exception& e){
        lm.failedStateRev=curStateRev;
        lm.failedControlsRev=RuntimeControls::revision;
        lm.failedAt=now;
        Log("[LAZY-PART-GAP] request mod=%s part=%s material=%s reason=%s",
            spec.package.c_str(),spec.part.c_str(),lm.material.c_str(),e.what());
      }
    }
    lm.waiting=lm.requested&&lm.requested->status==SwitchMaterial::Waiting;
    if(lm.waiting){
      // Hold newly toggled-on Part hidden until its async material finishes loading (zero flash).
      binding.authorVisible=false;
      return;
    }
    if(lm.requested&&lm.requested->status==SwitchMaterial::Failed){
      if(lm.failedStateRev==~uint64_t(0)){
        lm.failedStateRev=curStateRev;
        lm.failedControlsRev=RuntimeControls::revision;
      }
      if(!lm.failedAt)lm.failedAt=now;
    }
    const bool slotChanged=std::exchange(lm.slotChanged,false);
    const bool hadDisplayed=static_cast<bool>(lm.displayed);
    bool materialReady=false;
    if(lm.requested&&lm.requested->status==SwitchMaterial::Ready){
      void* mat=lm.requested->object.Get();
      if(Alive(mat)){
        const bool needApply=(lm.displayed!=lm.requested)||
          (slotChanged&&!RendererCompositor::HasExternalMaterialOverride(renderer)&&
           !RendererCompositor::IsGameReplacingSlot0(renderer));
        if(needApply){
          if(lm.displayed!=lm.requested){
            if(lm.displayed&&lm.displayed->object.Get()!=mat)ReleaseLazySource(renderer,lm);
            lm.bindingPending=true;
            lm.bindingRetryAt=0;
          }
          const auto current=RendererCompositor::UnwrappedBaseMaterial(renderer);
          if(!lm.displayed&&!lm.original.Get()&&Alive(current)&&
             !RendererCompositor::IsGameReplacingMaterial(renderer,current)&&
             !RendererCompositor::HasExternalMaterialOverride(renderer)){
            lm.original=Ref::Make(current,false);
          }
          if(current!=mat){
            RendererCompositor::SetSwitchMaterial(renderer,lm.original,lm.requested->object);
          }
          if(!hadDisplayed&&(RendererCompositor::HasExternalMaterialOverride(renderer)||
                             RendererCompositor::IsGameReplacingSlot0(renderer))){
            // Defer initial reveal while a dash/vanish/VFX override holds slot 0 so we never
            // flash the spawn-time vanilla placeholder material; LazyActive retries next frame.
            binding.authorVisible=false;
            return;
          }
          lm.displayed=lm.requested;
        }
        if(!hadDisplayed&&(RendererCompositor::HasExternalMaterialOverride(renderer)||
                           RendererCompositor::IsGameReplacingSlot0(renderer))){
          binding.authorVisible=false;
          return;
        }
        BindLazySource(renderer,binding,spec);
        materialReady=true;
      }
    }
    if(!materialReady){
      // Do not expose native placeholder material if lazy load failed or was retired.
      binding.authorVisible=false;
      return;
    }
    const bool wasSettled=lm.settled;
    lm.settled=true;
    binding.authorVisible=true;
    if(wasSettled&&!binding.animationCompanion&&binding.nativeEnabled&&!previous&&binding.authorVisible){
      auto profiles=resolveDissolveProfiles(true);
      RuntimeMaterials::BeginDissolve(renderer,binding.mesh.Get(),spec,0.f,true,profiles,renderer,renderer);
    }
    lm.pendingProfiles.reset();
    return;
  }
  // Hidden branch: zero-flicker sibling handoff — keep outgoing outfit visible for the
  // 1-4 frames while a sibling lazy outfit in the same model is asynchronously loading.
  lm.waiting=false;
  lm.deferredForInactive=false;
  if(!binding.materialSwitch||!binding.materialSwitch->deferredForInactive)deferredInactiveRenderers.erase(renderer);
  if(previous&&SiblingLazyWaiting(binding,spec.package)){
    lm.holdingForSibling=true;
    binding.authorVisible=true;
    return;
  }
  lm.holdingForSibling=false;
  const bool wasSettled=lm.settled;
  lm.settled=true;
  binding.authorVisible=false;
  if(wasSettled&&!binding.animationCompanion&&binding.nativeEnabled&&previous&&!binding.authorVisible){
    auto profiles=resolveDissolveProfiles(false);
    RuntimeMaterials::BeginDissolve(renderer,binding.mesh.Get(),spec,1.f,false,profiles,renderer,renderer);
  }
  lm.pendingProfiles.reset();
  // Release the hidden Part's material lease immediately once dissolve finishes.
  // DemandLoadingProbe's event-driven bounded LRU (kMaxIdleSwitchCache=2) keeps recent
  // toggles instant with zero per-frame timers or polling.
  const bool dissolvingNow=RuntimeMaterials::DissolveVisibility(renderer).has_value();
  if((lm.displayed||lm.requested)&&!dissolvingNow){
    RestoreLazySlot(renderer,binding);
  }
}
void UpdateAuthorVisibility(void* renderer,Bound& binding,const Spec& spec) {
  if(binding.materialSwitch){
    UpdateMaterialSwitch(renderer,binding,spec);
    return;
  }
  if(binding.lazyMaterial){
    UpdateLazyMaterial(renderer,binding,spec);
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
const Spec* SpecFor(Bound& binding) noexcept {
  if(binding.cachedSpecRevision==RuntimeControls::revision)return binding.cachedSpec;
  auto found=specs.find(binding.marker);
  binding.cachedSpec=found==specs.end()?nullptr:&found->second;
  binding.cachedSpecRevision=RuntimeControls::revision;
  return binding.cachedSpec;
}
void SyncLayer0(void* renderer,Bound& binding) {
  RendererCompositor::SwitchAndPartLayer l0;
  l0.active=true;
  l0.hasSwitchCapability=bool(binding.materialSwitch)||bool(binding.lazyMaterial);
  if(binding.materialSwitch){
    l0.originalMaterial=binding.materialSwitch->original;
    if(binding.materialSwitch->displayed)l0.switchMaterial=binding.materialSwitch->displayed->object;
  }else if(binding.lazyMaterial){
    l0.originalMaterial=binding.lazyMaterial->original;
    if(binding.lazyMaterial->displayed)l0.switchMaterial=binding.lazyMaterial->displayed->object;
  }
  l0.tracksVisibility=binding.tracksNativeEnabled;
  l0.preReadyBypass=!binding.modelReady&&!binding.animationCompanion&&!binding.materialSwitch&&!binding.lazyMaterial;
  l0.authorVisible=binding.authorVisible;
  l0.animationCompanion=binding.animationCompanion;
  l0.animationVisible=binding.animationVisible;
  if(binding.trackedMeshRef.Get()!=binding.mesh.Get())binding.trackedMeshRef=Ref::Make(binding.mesh.Get(),true);
  l0.trackedMesh=binding.trackedMeshRef;
  RendererCompositor::SetSwitchAndPartLayer(renderer,l0,binding.nativeEnabled);
}
void OnNativeEnabledChanged(void* renderer,bool nativeRequest) noexcept {
  auto it=bound.find(renderer);
  if(it==bound.end()||it->second.renderer.Get()!=renderer||!it->second.tracksNativeEnabled)return;
  auto& binding=it->second;
  if(binding.animationCompanion&&binding.nativeEnabled!=nativeRequest)++companionVisibilityRevision;
  binding.nativeEnabled=nativeRequest;
  try{
    if(!nativeRequest&&binding.materialSwitch){
      auto& state=*binding.materialSwitch;
      state.profiles.reset();
      if(state.outgoingMaterial)StopSwitchOutgoing(state.outgoingRenderer.Get(),binding);
      RuntimeMaterials::RetireDissolve(renderer);
    }
    if(nativeRequest&&binding.lazyMaterial&&binding.lazyMaterial->deferredForInactive){
      binding.lazyMaterial->deferredForInactive=false;
      binding.visibilityRevision=~uint64_t(0);
      lazyActiveRenderers.insert(renderer);
      anyLazyInFlight=true;
    }
    if(nativeRequest&&binding.materialSwitch&&binding.materialSwitch->deferredForInactive){
      binding.materialSwitch->deferredForInactive=false;
      binding.materialSwitch->revision=~uint64_t(0);
      binding.visibilityRevision=~uint64_t(0);
      switchActiveRenderers.insert(renderer);
      anySwitchInFlight=true;
    }
    if(nativeRequest)deferredInactiveRenderers.erase(renderer);
    const auto* spec=SpecFor(binding);
    if(spec&&spec->visible&&nativeRequest&&binding.modelReady&&
       !binding.materialSwitch&&!binding.lazyMaterial){
      UpdateAuthorVisibility(renderer,binding,*spec);
      if(auto* rec=RendererCompositor::FindRecord(renderer)){
        rec->layer0.authorVisible=binding.authorVisible;
      }
    }
  }catch(const std::exception& e){Log("[CONTROL-RUNTIME-GAP] nativeEnabled=%s",e.what());}
}
bool WriteVisibility(void* renderer,Bound& binding) {
  binding.nativeEnabled=RendererCompositor::ReadNativeEnabled(renderer);
  const bool prevHw=ActualEnabled(renderer);
  SyncLayer0(renderer,binding);
  const bool nowHw=ActualEnabled(renderer);
  binding.authorSuppressed=binding.nativeEnabled&&!nowHw;
  const bool changed=(nowHw!=prevHw);
  if(changed&&binding.animationCompanion)++companionVisibilityRevision;
  return changed;
}
bool VisibilityDirty(Bound& binding,const Spec& spec) {
  // A native wake invalidates the binding even if no control value changed.
  if(binding.visibilityRevision==~uint64_t(0))return true;
  if(binding.visibilityCheckedRevision==RuntimeControls::shapeValueRevision)return false;
  if(binding.cachedPkgStateRevCtrlRev!=RuntimeControls::revision){
    auto it=RuntimeControls::shapeStateRevisions.find(spec.package);
    binding.cachedPkgStateRev=(it!=RuntimeControls::shapeStateRevisions.end())?&it->second:nullptr;
    binding.cachedPkgStateRevCtrlRev=RuntimeControls::revision;
  }
  const uint64_t pkgRev=binding.cachedPkgStateRev?*binding.cachedPkgStateRev:RuntimeControls::shapeValueRevision;
  if(binding.visibilityRevision!=pkgRev)return true;
  binding.visibilityCheckedRevision=RuntimeControls::shapeValueRevision;
  return false;
}
bool LazyActive(const Bound& binding) noexcept {
  if(!binding.lazyMaterial)return false;
  const auto& lm=*binding.lazyMaterial;
  const bool reqPending = lm.requested && lm.requested->status != SwitchMaterial::Failed;
  const bool displayedDead = lm.displayed && !Alive(lm.displayed->object.Get());
  const bool retryDue = lm.prevWantVisible && lm.failedAt != 0 && (GetTickCount64() - lm.failedAt >= 2000);
  const bool pending=lm.bindingPending&&binding.modelReady&&lm.prevWantVisible&&
      (!lm.bindingRetryAt||GetTickCount64()>=lm.bindingRetryAt)&&
      lm.displayed&&lm.displayed==lm.requested&&!RendererCompositor::HasExternalMaterialOverride(binding.renderer.Get())&&
      !RendererCompositor::IsGameReplacingSlot0(binding.renderer.Get());
  return pending||lm.waiting||lm.slotChanged||lm.holdingForSibling||displayedDead||retryDue||
         (lm.deferredForInactive&&binding.nativeEnabled)||
         ((lm.displayed||reqPending)&&!binding.authorVisible);
}
bool SwitchRetryOrDead(const Bound& binding) noexcept {
  if(!binding.materialSwitch)return false;
  const auto& st=*binding.materialSwitch;
  if(st.waiting||st.slotChanged||(st.deferredForInactive&&binding.nativeEnabled))return true;
  if(st.displayed&&!Alive(st.displayed->object.Get()))return true;
  if(!st.selectedPart.empty()&&st.failedAt!=0&&(GetTickCount64()-st.failedAt>=2000))return true;
  return false;
}
void ApplyVisibility(void* renderer,Bound& binding,const Spec& spec,bool onlyIfChanged=false) {
  if (!binding.tracksNativeEnabled || (!binding.modelReady&&!binding.animationCompanion&&!binding.materialSwitch&&!binding.lazyMaterial)) return;
  if(onlyIfChanged&&!SwitchRetryOrDead(binding)&&!LazyActive(binding)&&!VisibilityDirty(binding,spec))return;
  const auto first=binding.visibilityRevision==~uint64_t(0);
  if(first)binding.nativeEnabled=RendererCompositor::ReadNativeEnabled(renderer);
  UpdateAuthorVisibility(renderer,binding,spec);
  const bool changed=WriteVisibility(renderer,binding);
  auto revIt=RuntimeControls::shapeStateRevisions.find(spec.package);
  binding.visibilityRevision=(revIt!=RuntimeControls::shapeStateRevisions.end())?revIt->second:RuntimeControls::shapeValueRevision;
  binding.visibilityCheckedRevision=RuntimeControls::shapeValueRevision;
  if(changed||(first&&binding.animationCompanion))
    Log("[CONTROL-RUNTIME-VISIBILITY] package=%s part=%s renderer=%p authorVisible=%d nativeEnabled=%d enabled=%d",
        spec.package.c_str(),spec.part.c_str(),renderer,int(binding.authorVisible),int(binding.nativeEnabled),int(ActualEnabled(renderer)));
}
void RegisterRenderer(void* renderer,void* mesh,bool modelReady=true) {
  if (registrationPaused) return;
  mesh=BindingMesh(renderer,mesh);
  // An empty marker must not enter Bind or count a previous mesh as ready.
  if (!Alive(renderer)) return;
  if (!mesh || !Alive(mesh)) {
    if (bound.count(renderer)) RetireRenderer(renderer);
    if (RendererCompositor::HasRetiredIntent(renderer)) RestoreReusedVisibility(renderer,nullptr);
    return;
  }
  // Fast-path: on repeated EntityRenderHelper.InitAll calls, skip Match() (3x il2cpp_runtime_invoke + string allocs)
  // when this Renderer is already bound to the exact same Mesh at the current controls revision and readiness!
  if(mesh){
    auto prevFast=bound.find(renderer);
    if(prevFast!=bound.end()&&prevFast->second.renderer.Get()==renderer&&prevFast->second.mesh.Get()==mesh&&
       prevFast->second.modelReady==modelReady&&prevFast->second.cachedSpecRevision==RuntimeControls::revision&&
       prevFast->second.cachedSpec!=nullptr){
      if(modelReady){
        RuntimeGameBones::RegisterAnchors(renderer,mesh);
        if(RuntimeGameBones::HasAnyRigs())RuntimeGameBones::RegisterSkin(renderer);
      }
      return;
    }
  }
  uint64_t materialScope=0;
  void* outgoing=nullptr;
  bool isOutgoing=false;
  bool isLazyMaterial=false;
  if (auto spec=Match(renderer,mesh,&materialScope,&outgoing,&isOutgoing,&isLazyMaterial)) {
    const auto prevIt=bound.find(renderer);
    const bool alreadyBoundSame =
        prevIt!=bound.end() && prevIt->second.renderer.Get()==renderer &&
        prevIt->second.mesh.Get()==mesh && prevIt->second.marker==spec->marker &&
        prevIt->second.modelReady==modelReady;
    Bind(renderer,mesh,*spec,materialScope,outgoing,isLazyMaterial);
    auto& binding=bound.at(renderer);
    if(modelReady && !binding.modelReady) {
      // Refresh live hardware enabled when EFF has not suppressed this renderer
      // (covers preReadyBypass normal parts AND initially-disabled LazyMaterial/MaterialSwitch
      // renderers activated by Unity C++ between MaterialController.Init and InitAll/RegisterModel).
      if(binding.tracksNativeEnabled&&!binding.animationCompanion&&!binding.restoreNativeIntent){
        const bool refreshed=RendererCompositor::RefreshNativeEnabledFromHardware(renderer);
        binding.nativeEnabled=refreshed;
        if(refreshed){
          if(binding.lazyMaterial&&binding.lazyMaterial->deferredForInactive){
            binding.lazyMaterial->deferredForInactive=false;
            binding.visibilityRevision=~uint64_t(0);
            lazyActiveRenderers.insert(renderer);
            anyLazyInFlight=true;
          }
          if(binding.materialSwitch&&binding.materialSwitch->deferredForInactive){
            binding.materialSwitch->deferredForInactive=false;
            binding.materialSwitch->revision=~uint64_t(0);
            binding.visibilityRevision=~uint64_t(0);
            switchActiveRenderers.insert(renderer);
            anySwitchInFlight=true;
          }
          deferredInactiveRenderers.erase(renderer);
        }
      }
      binding.restoreNativeIntent=false;
      binding.modelReady=true;
    }
    if(!alreadyBoundSame) ApplyVisibility(renderer,binding,*spec);
    if(binding.lazyMaterial&&binding.lazyMaterial->bindingPending&&
       (LazyActive(binding)||binding.lazyMaterial->bindingRetryAt!=0))
      WakeLazyRenderer(renderer);
    const bool hasModFace = RuntimeControls::modFaceRules.count(spec->package) != 0;
    if(modelReady&&(!spec->skeleton.empty()||!spec->gameSkeleton.empty()||!spec->controls.empty()||!spec->sourceShapes.empty()||hasModFace)&&!binding.bonesRegistered){
      RuntimeBones::Register(renderer,*spec);binding.bonesRegistered=true;
    }
    if(modelReady&&!alreadyBoundSame&&!binding.lazyMaterial)
      RuntimeMaterials::Register(renderer,mesh,*spec);
  }else if(isOutgoing)return;
  else{
    auto previous=bound.find(renderer);
    if(previous!=bound.end()&&previous->second.mesh.Get()!=mesh)RetireRenderer(renderer);
    RestoreReusedVisibility(renderer,mesh);
  }
  if(modelReady){
    RuntimeGameBones::RegisterAnchors(renderer,mesh);
    if(RuntimeGameBones::HasAnyRigs())RuntimeGameBones::RegisterSkin(renderer);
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
  try { PruneSnapshotPool(true); } catch (...) {}
  Log("[CONTROL-RUNTIME-GENERATION] generation=%u activeControlGraph=1 registrationContinues=1",current);
  return true;
}
void RegisterModelVisibility(const std::vector<void*>& renderers,bool replace,void* root=nullptr) {
  if(!api.rendererVisible&&!api.rendererVisibleIcall)return;
  std::vector<Bound*> consumers;
  for(auto renderer:renderers) {
    auto found=bound.find(renderer);
    if(found!=bound.end()&&(replace||!found->second.modelVisibility))
      consumers.push_back(&found->second);
  }
  if(consumers.empty())return;
  auto visibility=std::make_shared<ModelVisibility>();
  if(Alive(root))visibility->root=Ref::Make(root,true);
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
// Unlike ModelRendered (used for transitions), a shortcut needs evidence
// for this package, not just any renderer attached to the character.
bool ShortcutModelRendered(const std::string& package) {
  if(!api.rendererVisible&&!api.rendererVisibleIcall)return false;
  const auto group=boundByPackage.find(package);
  if(group==boundByPackage.end())return false;
  static int sampledFrame=-2;
  static uint64_t sampledBound=0,sampledControls=0;
  static RuntimePointer::ShortcutView view;
  static bool valid=false;
  static std::unordered_map<std::string,bool> decisions;
  const auto revision=boundRevision.load(std::memory_order_acquire);
  if(sampledFrame!=lastFrame||sampledBound!=revision||sampledControls!=RuntimeControls::revision){
    decisions.clear();
    valid=RuntimePointer::ResolveShortcutView(view);
    sampledFrame=lastFrame;sampledBound=revision;sampledControls=RuntimeControls::revision;
  }
  if(!valid)return false;
  if(auto cached=decisions.find(package);cached!=decisions.end())return cached->second;

  auto eligible=[](void* r){
    if(!Alive(r)||UnityApi::ShadowMode(r)==3||!api.forceRenderingOff||
       Scalar<unsigned char>(api.forceRenderingOff,r))return false;
    auto go=UnityApi::ComponentGo(r);
    return Alive(go)&&ActiveInHierarchy(go);
  };
  auto drawn=[](void* r){
    return ActualEnabled(r)&&RendererRendered(r)&&RuntimePointer::ShortcutOnScreen(view,r);
  };
  bool visible=false;
  try {
    std::unordered_set<const ModelVisibility*> checked;
    for(void* renderer:group->second){
      auto it=bound.find(renderer);if(it==bound.end())continue;
      auto& b=it->second;
      if(!b.modelReady||b.renderer.Get()!=renderer||!eligible(renderer))continue;
      const auto* spec=SpecFor(b);
      auto mesh=b.mesh.Get();
      if(!spec||spec->package!=package||!Alive(mesh)||!OwnsMesh(renderer,SourceMeshFor(renderer,b),mesh))continue;
      if(drawn(renderer)){visible=true;break;}

      // Only an intentional EFF hide can be undone by another key. Native
      // disables, loading placeholders and global hide rules don't qualify.
      if(!b.modelVisibility||!b.nativeEnabled||!RendererCompositor::ReadNativeEnabled(renderer))continue;
      const auto* rec=RendererCompositor::FindRecord(renderer);
      if(rec&&rec->layer1.visible==false)continue;
      const bool hidden=b.materialSwitch ? (!b.materialSwitch->waiting&&b.materialSwitch->selectedPart.empty()) :
        b.lazyMaterial ? (b.lazyMaterial->settled&&!b.lazyMaterial->waiting&&!b.lazyMaterial->prevWantVisible) :
        (spec->visible&&!b.authorVisible);
      const bool dormant=b.animationCompanion&&!b.animationVisible;
      if((!hidden&&!dormant)||ActualEnabled(renderer))continue;
      const auto* model=b.modelVisibility.get();
      if(!checked.insert(model).second)continue;
      // The same live host must still be drawn. A second Mod or another
      // copy of the character cannot serve as the native witness.
      void* root=model->root.Get();
      if(!Alive(root)||!ActiveInHierarchy(root)||
         !FullResourceReload::RootContains(root,UnityApi::ComponentGo(renderer)))continue;
      for(const auto& ref:model->renderers){
        void* native=ref.Get();
        if(!native||bound.count(native)||!eligible(native)||!drawn(native))continue;
        if(FullResourceReload::RootContains(root,UnityApi::ComponentGo(native))){visible=true;break;}
      }
      if(visible)break;
    }
  }catch(...){visible=false;}
  decisions.emplace(package,visible);
  return visible;
}
// A missing native PPtr cannot be identified by mesh name. Observe the
// existing registration pass, before controls touch the renderer.
void ReportMissingEyeMesh(void* root,void* renderer) noexcept {
  static unsigned reported=0; // RegisterModel runs on the main thread.
  if(reported>=48)return;
  try {
    if(RendererKind(renderer)!=137)return;
    const auto name=UnityApi::Name(renderer);
    if(name.find("_iris_")==std::string::npos&&name.find("_eye")==std::string::npos&&name.find("_brow_")==std::string::npos)return;
    const int id=UnityApi::objectInstanceId?Scalar<int>(UnityApi::objectInstanceId,root):0;
    ++reported;
    Log("[MODEL-EYE-MESH-MISSING] frame=%d rootId=%d root=%s renderer=%s sharedMesh=null phase=register",
        lastFrame,id,UnityApi::Name(root).c_str(),name.c_str());
  }catch(...){}
}
// The game's model completion callback supplies this exact instance root.
// Include inactive children so later visibility/LOD changes need no scene scan.
size_t RegisterModel(void* root) {
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::ModelRegister);
  if (!enabled || registrationPaused || !Main() || !Alive(root) || !CurrentGeneration()) return 0;
  const bool needParts = !RuntimeControls::specs.empty() || !primaryMeshNames.empty();
  if (!needParts && !bound.empty()) PruneCached();
  if (!needParts) {
    RuntimeAttachments::ModelReady(root);
    return 0;
  }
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
      if(!mesh)ReportMissingEyeMesh(root,renderer);
      RegisterRenderer(renderer,mesh);
      auto binding=bound.find(renderer);
      if(binding!=bound.end()&&binding->second.renderer.Get()==renderer&&binding->second.modelReady)++ready;
    }
  }
  if(ready){
    UnityApi::MarkEngagedObject(root);
    RegisterModelVisibility(renderers,true,root);
  }
  RuntimeAttachments::ModelReady(root);performance.hit=ready!=0;return ready;
}
size_t RegisterRendererList(void* renderers,bool modelReady,void* root=nullptr) {
  if (RuntimeControls::specs.empty() && primaryMeshNames.empty() && bound.empty()) return 0;
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::ModelRegister);
  auto klass=il2cpp_object_get_class(renderers);
  static void* cachedListClass=nullptr;
  static void* cachedItemsField=nullptr;
  static void* cachedSizeField=nullptr;
  void *itemsField=nullptr,*sizeField=nullptr;
  if(klass==cachedListClass&&cachedItemsField&&cachedSizeField){
    itemsField=cachedItemsField;sizeField=cachedSizeField;
  }else{
    void* iterator=nullptr;
    while(auto field=il2cpp_class_get_fields(klass,&iterator)) {
      auto name=il2cpp_field_get_name(field);
      if(name&&!strcmp(name,"_items"))itemsField=field;
      if(name&&!strcmp(name,"_size"))sizeField=field;
    }
    if(itemsField&&sizeField){cachedListClass=klass;cachedItemsField=itemsField;cachedSizeField=sizeField;}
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
    if(!kind)continue;
    auto mesh=SourceMeshWithKind(renderer,kind);
    if(modelReady)modelRenderers.push_back(renderer);
    RegisterRenderer(renderer,mesh,modelReady);
    auto binding=bound.find(renderer);
    if(binding!=bound.end()&&binding->second.renderer.Get()==renderer&&binding->second.modelReady)++ready;
  }
  if(ready)RegisterModelVisibility(modelRenderers,false,root);
  performance.hit=ready!=0;return ready;
}
void HelperInitialized(void* self,void* info) {
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
  PrefabAdaptationProbe::Initializing("EntityRenderHelper.InitAll");
#endif
  {
    void* preList=nullptr;
    if(helperRenderersField&&enabled&&Main())il2cpp_field_get_value(self,helperRenderersField,&preList);
    RendererCompositor::HelperInitScope materialInitScope(self,preList);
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
    auto renderers=Ref::Make(list,false);
    void* helperRoot=UnityApi::ComponentGo(self);
    auto ready=RegisterRendererList(renderers.Get(),true,helperRoot);
    FullResourceReload::HelperReady(self,ready>0);
    if(helperMatCtrlField&&(ready>0||!RendererCompositor::Empty())){
      void* matCtrl=nullptr;
      il2cpp_field_get_value(self,helperMatCtrlField,&matCtrl);
      if(matCtrl){
        RendererCompositor::BindMaterialController(matCtrl,[](void* r) noexcept {
          return bound.count(r)!=0;
        });
      }
    }
    if(ready)Log("[CONTROL-RUNTIME-HELPER] helper=%p ready=%zu cachedRendererList=1 sceneDiscovery=0",self,ready);
  }catch(const std::exception& e){Log("[CONTROL-RUNTIME-GAP] helperCompletion=%s",e.what());}
}
struct FramePerfState {
  int64_t freq = 0;
  int64_t lastFrameQpc = 0;
  int64_t windowStartQpc = 0;
  int lastModsHidden = -1;
  uint32_t frames = 0;
  double reloadTicks = 0.0, lodTicks = 0.0;
  double inputTicks = 0.0;
  double animTicks = 0.0;
  double shapesTicks = 0.0;
  double surfaceTicks = 0.0;
  double postAnimTicks = 0.0;
  static constexpr size_t maxSamples = 32768; // > 1000 FPS for a 30 s window
  std::vector<float> frameDtMs;
  float peakMs = 0.f;
  void Sample(float ms) {
    if (!(ms > 0.f)) return;
    peakMs = (std::max)(peakMs, ms);
    if (frameDtMs.size() < maxSamples) frameDtMs.push_back(ms);
  }

  static int64_t Now() noexcept {
    LARGE_INTEGER v{};
    QueryPerformanceCounter(&v);
    return v.QuadPart;
  }
  void EnsureInit() noexcept {
    if (freq > 0) return;
    LARGE_INTEGER f{};
    QueryPerformanceFrequency(&f);
    freq = f.QuadPart > 0 ? f.QuadPart : 10000000;
    frameDtMs.reserve(maxSamples);
  }
  void Flush(int frame, bool modsHiddenVal, int64_t now) noexcept {
    const float maxMs = std::exchange(peakMs, 0.f);
    if (frames < 10 || freq <= 0) {
      frames = 0;
      reloadTicks = lodTicks = inputTicks = animTicks = shapesTicks = surfaceTicks = postAnimTicks = 0.0;
      frameDtMs.clear();
      windowStartQpc = now;
      lastModsHidden = int(modsHiddenVal);
      return;
    }
    const double wallSec = (std::max)(1e-3, double(now - windowStartQpc) / double(freq));
    const double avgFps = double(frames) / wallSec;
    float p95 = 0.f, p99 = 0.f;
    if (!frameDtMs.empty()) {
      std::sort(frameDtMs.begin(), frameDtMs.end());
      const size_t n = frameDtMs.size();
      p95 = frameDtMs[(std::min)(n - 1, (n * 95) / 100)];
      p99 = frameDtMs[(std::min)(n - 1, (n * 99) / 100)];
    }
    const double toMs = 1000.0 / (double(freq) * double(frames));
    const double rMs = reloadTicks * toMs, lodMs = lodTicks * toMs;
    const double iMs = inputTicks * toMs;
    const double shMs = shapesTicks * toMs;
    const double aMs = (std::max)(0.0, (animTicks - shapesTicks) * toMs);
    const double sMs = surfaceTicks * toMs;
    const double pMs = postAnimTicks * toMs;
    const double totMs = rMs + lodMs + iMs + aMs + shMs + sMs + pMs;
    Log("[EFF-FRAME-PERF] frame=%d modsHidden=%d frames=%u avgFps=%.1f p95Ms=%.2f p99Ms=%.2f maxMs=%.2f "
        "effMs=%.3f (reload=%.3f lod=%.3f input=%.3f anim=%.3f shapes=%.3f surface=%.3f post=%.3f) "
        "bound=%zu lazy=%zu hooks(vis=%u mat=%u blk=%u pd=%u) pooledClones=%zu",
        frame, lastModsHidden >= 0 ? lastModsHidden : int(modsHiddenVal), frames,
        avgFps, double(p95), double(p99), double(maxMs),
        totMs, rMs, lodMs, iMs, aMs, shMs, sMs, pMs,
        bound.size(), lazyBoundCount,
        RendererCompositor::activeVisCount.load(std::memory_order_relaxed),
        RendererCompositor::activeMatCount.load(std::memory_order_relaxed),
        RendererCompositor::activeBlockCount.load(std::memory_order_relaxed),
        RendererCompositor::activePerDrawCount.load(std::memory_order_relaxed),
        RendererCompositor::pooledClones.size());
    frames = 0;
    reloadTicks = lodTicks = inputTicks = animTicks = shapesTicks = surfaceTicks = postAnimTicks = 0.0;
    frameDtMs.clear();
    windowStartQpc = now;
    lastModsHidden = int(modsHiddenVal);
  }
} framePerf;

// Unity can switch renderers from native code without calling set_enabled.
// Reconcile only tracked renderers on a real LOD transition, then once again
// next frame for deferred culling. Do not override suppression or a retired owner.
struct LodWakeWindow {
  EiemForceLod::Mode last = EiemForceLod::Mode::Off;
  int remaining = 0;

  void Observe(EiemForceLod::Mode mode) noexcept {
    if (mode != last) {
      last = mode;
      remaining = 2;
    }
  }

  bool Consume() noexcept {
    if (!remaining) return false;
    --remaining;
    return true;
  }
};

void ReconcileLodVisibility() {
  if (boundKeys.empty()) return;
  static thread_local std::vector<void*> keys;
  keys.assign(boundKeys.begin(), boundKeys.end());
  for (void* key : keys) {
    auto it = bound.find(key);
    if (it == bound.end()) continue;
    auto& b = it->second;
    if (!b.tracksNativeEnabled || b.restoreNativeIntent || b.renderer.Get() != key || !Alive(key)) continue;
    auto ownedRecord = [key](const auto& binding) {
      auto* rec = RendererCompositor::FindRecord(key);
      if (!rec || rec->retiring || rec->retiredIntentOnly || rec->helperInitDetached ||
          rec->layer0.isOutgoingClone) return decltype(rec)(nullptr);
      void* mesh = binding.mesh.Get();
      void* tracked = rec->layer0.trackedMesh.Get();
      return mesh && (!tracked || tracked == mesh) && OwnsMeshForCompositor(key, mesh) ? rec : nullptr;
    };
    auto* record = ownedRecord(b);
    if (!record) continue;
    if (record->hw.suppressed) {
      // A culling refresh can turn hardware back on without set_enabled.
      // Re-compose the existing intent, never adopt our own suppression as native.
      if (RendererCompositor::ReadHardwareEnabled(key)) {
        record->dirty |= EiemRender::DirtyVisibility;
        RendererCompositor::FlushRecord(*record);
      }
      continue;
    }
    const bool enabledNow = RendererCompositor::RefreshNativeEnabledFromHardware(key);
    if (b.nativeEnabled == enabledNow && !(enabledNow && deferredInactiveRenderers.count(key))) continue;
    b.visibilityRevision = ~uint64_t(0);
    if (b.materialSwitch) b.materialSwitch->revision = ~uint64_t(0);
    OnNativeEnabledChanged(key, enabledNow);
    // The callback may have retired/rebound the renderer, or only changed intent.
    auto live = bound.find(key);
    if (live == bound.end() || live->second.renderer.Get() != key || !Alive(key) ||
        live->second.restoreNativeIntent || !live->second.tracksNativeEnabled) continue;
    record = ownedRecord(live->second);
    if (!record) continue;
    if (enabledNow) {
      if (live->second.lazyMaterial) lazyActiveRenderers.insert(key);
      if (live->second.materialSwitch) switchActiveRenderers.insert(key);
    }
    record->dirty |= EiemRender::DirtyVisibility;
    RendererCompositor::FlushRecord(*record);
  }
}

void Update() {
  EiemLoadPerformance::Scope entry(EiemLoadPerformance::UpdateEntry);
  if (!enabled || !Main()) return;
  static thread_local bool inUpdate = false;
  if (inUpdate) return;
  int frame = api.frameIcall ? api.frameIcall() : Scalar<int>(api.frame);
  if (frame == lastFrame) return;
  lastFrame = frame;
  struct UpdateGuard {
    bool& f;
    explicit UpdateGuard(bool& v) : f(v) { f = true; }
    ~UpdateGuard() { f = false; }
  } updateGuard(inUpdate);
  entry.hit=true;
  framePerf.EnsureInit();
  const int64_t t0 = FramePerfState::Now();
  const bool modsHiddenNow = RuntimeControls::panel.modsHidden;
  const bool loading = RuntimeStage::IsInLoadingOrTransition();
  EiemFrameTrace::Boundary(frame,t0,framePerf.freq,GetTickCount64(),modsHiddenNow,loading,
                           RuntimeControls::videoCgActive,::Log);
  EiemFrameTrace::Span frameWork(EiemFrameTrace::Kind::Runtime);
  const bool perfSampling = RuntimePerf::IsSampling();
  if (perfSampling) {
    RuntimePerf::EndFrame(frame - 1, t0, modsHiddenNow, loading,
                          RuntimeControls::videoCgActive);
    RuntimePerf::BeginFrame(frame, t0, framePerf.freq);
  } else {
    RuntimePerf::ResetIfActive();
  }
  // Close the previous frame, including post-animation time and its final
  // wall interval, before switching windows or recording this frame's work.
  if (framePerf.lastFrameQpc > 0)
    framePerf.Sample(float(double(t0 - framePerf.lastFrameQpc) * 1000.0 / double(framePerf.freq)));
  framePerf.lastFrameQpc = t0;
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
  RuntimeStage::UpdateSceneTransitionState();
  auto& uiPanel=RuntimeControls::panel;
  if(RuntimeGameUi::service.Tick(uiPanel.gameUi,uiPanel.open.load(),GetTickCount64(),
         RuntimeStage::SceneTransitionRevision(),uiPanel.stopping.load()))
    uiPanel.PanelDataUpdated();
  // Only a committed F11 toggle changes visibility. Stage releases its NPC
  // locks during this commit, before the global LOD override is reconciled.
  {
    EiemFrameTrace::Span commit(EiemFrameTrace::Kind::Commit);
    CommitPendingReload();
  }
  const bool hiddenAfterCommit = uiPanel.modsHidden.load(std::memory_order_acquire);
  EiemFrameTrace::Committed(hiddenAfterCommit, RuntimeStage::IsInLoadingOrTransition());
  const int64_t lodStart = FramePerfState::Now();
  {
    EiemFrameTrace::Span lod(EiemFrameTrace::Kind::Lod);
    static uint64_t seededForceLodRev=0;
    const uint64_t sRev=settings.Revision();
    if(sRev!=seededForceLodRev){
      seededForceLodRev=sRev;
      uiPanel.forceLod.SeedFromConfig({settings.ForceLodMode(),settings.ForceLodClothFace()});
    }
    static LodWakeWindow wake;
    if(EntryForceLod::Tick(uiPanel.forceLod,uiPanel.stopping.load(),hiddenAfterCommit)) {
      if (auto current = uiPanel.forceLod.View()) wake.Observe(current->appliedMode);
      uiPanel.ForceLodUpdated();
    }
    if (wake.remaining && !hiddenAfterCommit && !uiPanel.stopping.load() && CurrentGeneration() && wake.Consume())
      ReconcileLodVisibility();
  }
  const int64_t lodTicks = FramePerfState::Now() - lodStart;
  if (snapshotPoolGeneration != packageGeneration) {
    try { PruneSnapshotPool(true); } catch (...) {}
    snapshotPoolGeneration = packageGeneration;
  }
  const int64_t t1 = FramePerfState::Now();
  const int64_t reloadTicks = (t1 - t0) - lodTicks;
  // The committed state owns the entire new frame, including the reload.
  if (framePerf.windowStartQpc == 0) {
    framePerf.windowStartQpc = t0;
    framePerf.lastModsHidden = int(hiddenAfterCommit);
  } else if (framePerf.lastModsHidden != int(hiddenAfterCommit) ||
             double(t0 - framePerf.windowStartQpc) >= double(framePerf.freq) * 30.0) {
    framePerf.Flush(frame, hiddenAfterCommit, t0);
  }
  ++framePerf.frames;
  framePerf.reloadTicks += double(reloadTicks);
  framePerf.lodTicks += double(lodTicks);
  if (perfSampling) {
    RuntimePerf::AddBucketTicks(EiemPerf::Bucket::ForceLod, lodTicks);
    RuntimePerf::AddBucketTicks(EiemPerf::Bucket::Reload, reloadTicks);
  }
  EiemLoadPerformance::Scope controls(EiemLoadPerformance::Controls);
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
  PrefabAdaptationProbe::AdvancePending();
#endif
  if (!CurrentGeneration()) {
    if (RuntimePerf::IsAbTestRunning()) RuntimePerf::OnGenerationGap(hiddenAfterCommit);
    RuntimePerf::ResetIfActive();
    RuntimeCharacterSurface::RestoreAllOutputs();
    return;
  }
  EiemFrameTrace::Span inputWork(EiemFrameTrace::Kind::Input);
  PollGpuCapture();
  // Poll once per Unity frame, independent of the number of model instances.
  double elapsed = api.elapsedIcall ? double(api.elapsedIcall()) : double(Scalar<float>(api.elapsed));
  Require(std::isfinite(elapsed) && elapsed >= 0, "runtime shape frame delta");
  EiemLoadPerformance::Frame(elapsed);
  auto window = GetForegroundWindow(); DWORD pid=0; GetWindowThreadProcessId(window,&pid);
  bool focused = active.load() && pid == GetCurrentProcessId();
  EiemFrameTrace::Focused(focused);
  {EiemLoadPerformance::Scope input(EiemLoadPerformance::ControlInput);partTransitions.clear();EiemShortcutInput::wheelFrame.Capture(focused);EiemShortcutInput::vkFrame.Capture(focused,RuntimeControls::panel.editingText.load());PanelCommands(focused);
    if(RuntimeControls::anyPointerConsumer&&!RuntimeControls::panel.modsHidden&&!RuntimeControls::panel.stopping&&!RuntimeControls::SuspendForVideoCg()){
      static std::vector<RuntimePointer::FiredEvent> firedInteractEvents;
      RuntimePointer::Frame(focused,elapsed,frame,firedInteractEvents);
      if(!firedInteractEvents.empty())RuntimeControls::DispatchInteractEvents(firedInteractEvents,elapsed);
    }else if(RuntimePointer::ActiveThisFrame()||RuntimePointer::AnyInteractActive()){
      RuntimePointer::ClearForHide();
    }
    if(RuntimeControls::anyPointerConsumer||RuntimeControls::anySpringConsumer){
      RuntimeControls::StepPointerAndSprings(elapsed);
    }
    PollControls(focused,elapsed);}
  inputWork.Stop();
  const int64_t t2 = FramePerfState::Now();
  framePerf.inputTicks += double(t2 - t1);
  if (perfSampling) RuntimePerf::AddBucketTicks(EiemPerf::Bucket::InputInteract, t2 - t1);
  {
    EiemFrameTrace::Span animation(EiemFrameTrace::Kind::Animation);
    RuntimeAnimations::Frame(elapsed,frame,focused);
  }
  const int64_t t3 = FramePerfState::Now();
  framePerf.animTicks += double(t3 - t2);
  {
    EiemFrameTrace::Span surface(EiemFrameTrace::Kind::Surface);
    RuntimeControls::RefreshCharacterSurface();
    RuntimeCharacterSurface::Frame(frame, elapsed);
  }
  const int64_t t4 = FramePerfState::Now();
  framePerf.surfaceTicks += double(t4 - t3);
  if (perfSampling) RuntimePerf::AddBucketTicks(EiemPerf::Bucket::SurfaceMaterial, t4 - t3);
}
void ApplyOutputs(int frame) {
  if (RuntimeControls::panel.modsHidden && RuntimeControls::specs.empty() && bound.empty() && (unsigned(frame) % 64u) != 0u) {
    return;
  }
  const int64_t shapesStartQpc = FramePerfState::Now();
  struct ShapesTimer {
    int64_t start;
    ~ShapesTimer() noexcept { framePerf.shapesTicks += double(FramePerfState::Now() - start); }
  } shapesTimer{shapesStartQpc};
#if defined(EIEM_MOD_ANIMATION_PROBE)
  ModAnimationProbe::BeginFrame();
#endif
#if defined(EIEM_DIAGNOSTICS)
  if (traceBoundaries && frame%300==0)
    Log("[DEBUG-shape-v24-INPUT] frame=%d focusPid=%lu focused=%d packages=%zu bound=%zu delta=%.9g",
        frame,pid,int(focused),keys.size(),bound.size(),elapsed);
#endif
  EiemLoadPerformance::Scope bindings(EiemLoadPerformance::ControlBindings);
  RendererCompositor::CheckPendingMaterialRestores(frame);
  RendererCompositor::RecheckSuppressedVisibility();
  const uint64_t curCtrlRev = RuntimeControls::revision;
  const uint64_t curValRev = RuntimeControls::shapeValueRevision;
  const uint64_t curBoundRev = boundRevision.load(std::memory_order_acquire);
  const uint64_t curCompRev = companionVisibilityRevision;
  const bool structuralChanged = (curCtrlRev != lastApplyControlRev) ||
                                 (curBoundRev != lastApplyBoundRev) || (curCompRev != lastApplyCompanionRev);
  const bool valChanged = (curValRev != lastApplyValueRev);
  const bool needFullScan = structuralChanged;

  // Two-pass ordering for LazyMaterial parts: advance incoming (wantVisible=true) lazy parts FIRST
  // so their async material requests set lm.waiting=true before any outgoing sibling part runs in
  // hash-map iteration order (eliminates asymmetric 1-frame flash / overlap on outfit switch!).
  // Steady-state fast-out: skip Pass 1 completely when no state changed and no lazy swap is in flight!
  static thread_local std::unordered_set<void*> lazyPass1Applied;
  lazyPass1Applied.clear();
  auto runLazyPass1On = [&](void* renderer, Bound& binding) {
    if (!binding.lazyMaterial) return;
    const auto* spec = SpecFor(binding);
    if (!spec || !spec->visible) return;
    if (!VisibilityDirty(binding, *spec) && !LazyActive(binding)) return;
    if (binding.renderer.Get() != renderer || !Alive(renderer)) return;
    auto mesh = binding.mesh.Get();
    if (!Alive(mesh) || !OwnsMesh(renderer, SourceMeshFor(renderer, binding), mesh)) return;
    if (spec->visible->Evaluate(EffectiveValues(spec->package)) != 0) {
      ApplyVisibility(renderer, binding, *spec, true);
      lazyPass1Applied.insert(renderer);
    }
  };

  auto trackActiveSet = [&](void* key, bool la, bool sw) {
    if (la) lazyActiveRenderers.insert(key); else lazyActiveRenderers.erase(key);
    if (sw) switchActiveRenderers.insert(key); else switchActiveRenderers.erase(key);
  };
  auto processOne = [&](void* key, bool checkVis, bool& lazyActiveOut, bool& switchActiveOut) {
    auto it = bound.find(key);
    if (it == bound.end()) {
      lazyActiveRenderers.erase(key);
      switchActiveRenderers.erase(key);
      return;
    }
    const auto* spec = SpecFor(it->second);
    if (!spec) {
      RetireRenderer(key);
      return;
    }
    const bool visReady = it->second.modelReady || it->second.animationCompanion || it->second.materialSwitch || it->second.lazyMaterial;
    bool visibilityDirty = false;
    bool itemLazyActive = false, itemSwitchActive = false;
    if (checkVis && spec->visible && visReady) {
      itemLazyActive = LazyActive(it->second);
      itemSwitchActive = SwitchRetryOrDead(it->second);
      if (itemLazyActive) lazyActiveOut = true;
      if (itemSwitchActive) switchActiveOut = true;
      visibilityDirty = VisibilityDirty(it->second, *spec) || itemSwitchActive || itemLazyActive;
    }
    const bool hasControls = !spec->controls.empty();
    if (!hasControls && !visibilityDirty && checkVis) {
      const bool lazyRetryPending = it->second.lazyMaterial && it->second.lazyMaterial->prevWantVisible &&
                                    (it->second.lazyMaterial->failedAt != 0 || it->second.lazyMaterial->bindingRetryAt != 0);
      const bool switchRetryPending = it->second.materialSwitch && !it->second.materialSwitch->selectedPart.empty() &&
                                      it->second.materialSwitch->failedAt != 0;
      if ((lazyRetryPending || switchRetryPending) &&
          (it->second.renderer.Get() != key || !Alive(key))) {
        RetireRenderer(key);
        return;
      }
      trackActiveSet(key, itemLazyActive || lazyRetryPending, itemSwitchActive || switchRetryPending);
      return;
    }
    auto renderer = it->second.renderer.Get(), mesh = it->second.mesh.Get();
    if (renderer != key || !Alive(renderer)) {
      RetireRenderer(key);
      return;
    }
    auto current = SourceMeshFor(renderer, it->second);
    if (!Alive(mesh) || !OwnsMesh(renderer, current, mesh)) {
      RetireRenderer(key);
      if (current != mesh && RendererCompositor::HasRetiredIntent(key) && (!current || !Match(renderer, current)))
        RestoreReusedVisibility(renderer, current);
      return;
    }
    if (checkVis) {
      if (!lazyPass1Applied.count(renderer)) {
        ApplyVisibility(renderer, it->second, *spec, true);
      }
      itemLazyActive = LazyActive(it->second);
      itemSwitchActive = SwitchRetryOrDead(it->second);
      const bool lazyRetryPending = it->second.lazyMaterial && it->second.lazyMaterial->prevWantVisible &&
                                    (it->second.lazyMaterial->failedAt != 0 || it->second.lazyMaterial->bindingRetryAt != 0);
      const bool switchRetryPending = it->second.materialSwitch && !it->second.materialSwitch->selectedPart.empty() &&
                                      it->second.materialSwitch->failedAt != 0;
      if (itemLazyActive || lazyRetryPending) lazyActiveOut = true;
      if (itemSwitchActive || switchRetryPending) switchActiveOut = true;
      trackActiveSet(renderer, itemLazyActive || lazyRetryPending, itemSwitchActive || switchRetryPending);
    }
#if defined(EIEM_MOD_ANIMATION_PROBE)
    auto nativeShapes = it->second.shapeCompatible && it->second.modelReady ?
      ModAnimationProbe::Apply(renderer, mesh, *spec) : std::set<std::string>{};
#endif
    if (it->second.shapeCompatible && !spec->controls.empty()) {
      const auto& pkgVals = RuntimeControls::EffectiveValues(spec->package);
      for (const auto& control : spec->controls) {
#if defined(EIEM_MOD_ANIMATION_PROBE)
        if (nativeShapes.count(control.first)) continue;
#endif
        auto channel = it->second.indices.find(control.first);
        if (channel == it->second.indices.end()) continue;
        int index = channel->second;
        auto vIt = pkgVals.find(control.second);
        if (vIt == pkgVals.end()) continue;
        const auto weight = vIt->second;
        if (!std::isfinite(weight) || std::abs(weight) > EiemControlProgram::MaxShapeWeight) continue;
        float target = float(weight * 100.0);
#if defined(EIEM_SHAPE_DRAW_PROBE)
        target = ShapeDrawProbe::Weight(renderer, mesh, index, target);
#endif
        if (RuntimeGameBones::RetainsShapeControl(renderer,mesh,index,spec->package,control.second)) continue;
        float before = ReadBlendShapeWeight(renderer, index);
        if (before != target) {
          WriteBlendShapeWeight(renderer, index, target);
#if defined(EIEM_DIAGNOSTICS)
          Require(std::abs(ReadBlendShapeWeight(renderer, index) - target) < 0.0001f, "runtime shape weight readback");
          if (frame % 30 == 0) Log("[SHAPE-RUNTIME-WEIGHT] renderer=%p channel=%s value=%.6g", renderer, control.first.c_str(), target);
#endif
        }
      }
    }
  };

  // Wake deferred LazyMaterial / MaterialSwitch renderers if Unity C++ (LODGroup or native
  // prefab activation) enabled them without calling managed Renderer.set_enabled(true).
  // Hoisted above all ApplyOutputs branches so continuous shape animation never starves LOD wake-up.
  if (!deferredInactiveRenderers.empty() && (frame & 7) == 0) {
    static thread_local std::vector<void*> defSnap;
    defSnap.clear();
    defSnap.reserve(deferredInactiveRenderers.size());
    for (void* key : deferredInactiveRenderers) defSnap.push_back(key);
    for (void* key : defSnap) {
      auto it = bound.find(key);
      if (it == bound.end()) { deferredInactiveRenderers.erase(key); continue; }
      auto& b = it->second;
      const bool isDefLazy = b.lazyMaterial && b.lazyMaterial->deferredForInactive;
      const bool isDefSw = b.materialSwitch && b.materialSwitch->deferredForInactive;
      if (!isDefLazy && !isDefSw) { deferredInactiveRenderers.erase(key); continue; }
      if (b.renderer.Get() != key || !Alive(key)) { RetireRenderer(key); continue; }
      if (RendererCompositor::RefreshNativeEnabledFromHardware(key)) {
        b.nativeEnabled = true;
        deferredInactiveRenderers.erase(key);
        if (isDefLazy) {
          b.lazyMaterial->deferredForInactive = false;
          b.visibilityRevision = ~uint64_t(0);
          lazyActiveRenderers.insert(key);
        }
        if (isDefSw) {
          b.materialSwitch->deferredForInactive = false;
          b.materialSwitch->revision = ~uint64_t(0);
          b.visibilityRevision = ~uint64_t(0);
          switchActiveRenderers.insert(key);
        }
      }
    }
  }

  if (needFullScan) {
    bool nextLazy = false, nextSwitch = false;
    lazyActiveRenderers.clear();
    switchActiveRenderers.clear();
    static thread_local std::vector<void*> snapshotKeys;
    snapshotKeys.assign(boundKeys.begin(), boundKeys.end());
    if (lazyBoundCount > 0 && !snapshotKeys.empty()) {
      for (void* key : snapshotKeys) {
        auto it = bound.find(key);
        if (it != bound.end()) runLazyPass1On(key, it->second);
      }
    }
    for (void* key : snapshotKeys) {
      processOne(key, true, nextLazy, nextSwitch);
    }
    // Keep shapeControlKeys in sync when controls revision changes
    if (curCtrlRev != lastApplyControlRev) {
      shapeControlKeys.clear();
      for (auto& [r, b] : bound) {
        const auto* sp = SpecFor(b);
        if (sp && b.shapeCompatible && !sp->controls.empty()) shapeControlKeys.insert(r);
      }
    }
    anyLazyInFlight = !lazyActiveRenderers.empty() || nextLazy;
    anySwitchInFlight = !switchActiveRenderers.empty() || nextSwitch;
    lastApplyControlRev = curCtrlRev;
    lastApplyValueRev = curValRev;
    lastApplyBoundRev = boundRevision.load(std::memory_order_acquire);
    lastApplyCompanionRev = companionVisibilityRevision;
  } else if (valChanged) {
    // Package-targeted fast path: ONLY visit renderers of packages whose shape/visibility
    // state actually changed since lastApplyValueRev (plus any already in-flight lazy/switch renderers!).
    bool nextLazy = false, nextSwitch = false;
    static thread_local std::vector<void*> pkgSnap;
    pkgSnap.clear();
    for (const auto& [pkg, pkgRev] : RuntimeControls::shapeStateRevisions) {
      if (pkgRev <= lastApplyValueRev) continue;
      auto bp = boundByPackage.find(pkg);
      if (bp == boundByPackage.end()) continue;
      pkgSnap.insert(pkgSnap.end(), bp->second.begin(), bp->second.end());
    }
    for (void* key : lazyActiveRenderers) pkgSnap.push_back(key);
    for (void* key : switchActiveRenderers) pkgSnap.push_back(key);
    if (pkgSnap.size() > 1) {
      std::sort(pkgSnap.begin(), pkgSnap.end());
      pkgSnap.erase(std::unique(pkgSnap.begin(), pkgSnap.end()), pkgSnap.end());
    }
    if (lazyBoundCount > 0 && !pkgSnap.empty()) {
      for (void* key : pkgSnap) {
        auto it = bound.find(key);
        if (it != bound.end()) runLazyPass1On(key, it->second);
      }
    }
    for (void* key : pkgSnap) {
      processOne(key, true, nextLazy, nextSwitch);
    }
    if (!shapeControlKeys.empty()) {
      // Other packages' blendshapes can still be overwritten by Unity's Animator every frame;
      // refresh any shapeControlKeys not already processed in pkgSnap.
      static thread_local std::vector<void*> shapeSnap;
      shapeSnap.clear();
      shapeSnap.reserve(shapeControlKeys.size());
      const bool checkDisabledHw = ((frame & 7) == 0);
      for (void* key : shapeControlKeys) {
        if (std::binary_search(pkgSnap.begin(), pkgSnap.end(), key)) continue;
        auto it = bound.find(key);
        if (it == bound.end()) continue;
        if (it->second.tracksNativeEnabled && !it->second.nativeEnabled) {
          if (!checkDisabledHw) continue;
          if (!Alive(key) || !RendererCompositor::RefreshNativeEnabledFromHardware(key)) continue;
          it->second.nativeEnabled = true;
        }
        shapeSnap.push_back(key);
      }
      for (void* key : shapeSnap) processOne(key, false, nextLazy, nextSwitch);
    }
    anyLazyInFlight = !lazyActiveRenderers.empty() || nextLazy;
    anySwitchInFlight = !switchActiveRenderers.empty() || nextSwitch;
    lastApplyValueRev = curValRev;
  } else {
    // Steady-state O(inFlightLazySwitch + shapedRenderers) fast path:
    // ZERO full scan of bound renderers!
    bool dummyL = false, dummyS = false;
    if (!lazyActiveRenderers.empty() || !switchActiveRenderers.empty()) {
      static thread_local std::vector<void*> activeSnap;
      activeSnap.clear();
      activeSnap.reserve(lazyActiveRenderers.size() + switchActiveRenderers.size());
      for (void* key : lazyActiveRenderers) activeSnap.push_back(key);
      for (void* key : switchActiveRenderers) {
        if (!lazyActiveRenderers.count(key)) activeSnap.push_back(key);
      }
      if (lazyBoundCount > 0) {
        for (void* key : activeSnap) {
          auto it = bound.find(key);
          if (it != bound.end()) runLazyPass1On(key, it->second);
        }
      }
      for (void* key : activeSnap) {
        processOne(key, true, dummyL, dummyS);
      }
      anyLazyInFlight = !lazyActiveRenderers.empty();
      anySwitchInFlight = !switchActiveRenderers.empty();
    } else {
      anyLazyInFlight = false;
      anySwitchInFlight = false;
    }
    if (!shapeControlKeys.empty()) {
      // Blendshape channels can be overwritten by Unity's Animator every frame;
      // keep checking active bound renderers that actually declare shape controls,
      // and periodically refresh hardware enabled state for C++-activated LOD renderers.
      static thread_local std::vector<void*> shapeSnap;
      shapeSnap.clear();
      shapeSnap.reserve(shapeControlKeys.size());
      const bool checkDisabledHw = ((frame & 7) == 0);
      for (void* key : shapeControlKeys) {
        auto it = bound.find(key);
        if (it == bound.end()) continue;
        if (it->second.tracksNativeEnabled && !it->second.nativeEnabled) {
          if (!checkDisabledHw) continue;
          if (!Alive(key) || !RendererCompositor::RefreshNativeEnabledFromHardware(key)) continue;
          it->second.nativeEnabled = true;
        }
        shapeSnap.push_back(key);
      }
      for (void* key : shapeSnap) processOne(key, false, dummyL, dummyS);
    }
  }
#if defined(EIEM_SHAPE_DRAW_PROBE)
  ShapeDrawProbe::Frame(frame);
#endif
  boundCount.store(unsigned(bound.size()));
}
void SweepDeadRuntimeState() noexcept {
  if (!enabled || !Main()) return;
  try {
    if (!boundKeys.empty()) {
      static thread_local std::vector<void*> snap;
      snap.assign(boundKeys.begin(), boundKeys.end());
      for (void* key : snap) {
        auto it = bound.find(key);
        if (it == bound.end()) continue;
        auto renderer = it->second.renderer.Get(), mesh = it->second.mesh.Get();
        if (renderer != key || !Alive(renderer)) { RetireRenderer(key); continue; }
        auto current = SourceMeshFor(renderer, it->second);
        if (!Alive(mesh) || !OwnsMesh(renderer, current, mesh)) {
          RetireRenderer(key);
          if (current != mesh && RendererCompositor::HasRetiredIntent(key) && (!current || !Match(renderer, current)))
            RestoreReusedVisibility(renderer, current);
        }
      }
      boundCount.store(unsigned(bound.size()));
    }
    if (!groups.empty()) {
      for (auto it = groups.begin(); it != groups.end();) {
        if (it->owner.Get() && it->entity.Get()) {
          ++it;
          continue;
        }
        try { Retire(it->snapshots); } catch (...) {}
        it = groups.erase(it);
      }
    }
    PruneSnapshotPool(false);
    RendererCompositor::SweepDeadRecords();
  } catch (...) {}
}
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void EnsureFrameUpdated() noexcept {
  if (!enabled || !Main()) return;
  try { Update(); } catch(const std::exception& e) { Log("[SHAPE-RUNTIME-GAP] earlyUpdate=%s",e.what()); }
}
void Tick(void* self, void* info) {
  originalTick(self,info);
  try { Update(); } catch(const std::exception& e) { Log("[SHAPE-RUNTIME-GAP] update=%s",e.what()); }
}
void FrameTick(void* self,void* info) {
  originalFrameTick(self,info);
  // Independent compute only: no camera, graph buffers or scene dependencies.
  // Poll every LateUpdate even during transitions, without skipping F10 frames.
  auto& panel=RuntimeControls::panel;
  if (panel.gpuProbe.Pending()) {
    EiemFrameTrace::Span gpu(EiemFrameTrace::Kind::GpuProbe);
    if(panel.gpuProbe.Pending()&&UnityApi::OnMainThreadFast()&&
       RuntimeGpuProbe::service.Tick(panel.gpuProbe,GetTickCount64(),
          RuntimeStage::IsInLoadingOrTransition(),panel.stopping.load()||!Entry::active.load()))
      panel.PanelDataUpdated();
  }
  try {
    Update();
    EiemFrameTrace::Span post(EiemFrameTrace::Kind::Post);
    const int64_t postT0 = FramePerfState::Now();
    const bool perfSampling = RuntimePerf::IsSampling();
    RuntimeGameBones::Tail();
    const int64_t postT1 = perfSampling ? FramePerfState::Now() : postT0;
    RuntimeStage::PinStagePlacement();
    const int64_t postT2 = perfSampling ? FramePerfState::Now() : postT0;
    if(Main()&&lastFrame>=0){
      RuntimeBones::ApplyBonePoses(lastFrame, true);
      RuntimeGlobalBonePoses::Apply(lastFrame, true);
    }
    RuntimeBones::FrameRetargets(true);
    const int64_t postT3 = perfSampling ? FramePerfState::Now() : postT0;
    {
      EiemFrameTrace::Span cloth(EiemFrameTrace::Kind::Cloth);
      RuntimeGlobalCloth::Frame();
    }
    const int64_t postT4 = FramePerfState::Now();
    framePerf.postAnimTicks += double(postT4 - postT0);
    if (perfSampling) {
      RuntimePerf::AddBucketTicks(EiemPerf::Bucket::Animation, (postT1 - postT0) + (postT3 - postT2));
      RuntimePerf::AddBucketTicks(EiemPerf::Bucket::StageAudio, postT2 - postT1);
      RuntimePerf::AddBucketTicks(EiemPerf::Bucket::ClothPhysics, postT4 - postT3);
    }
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
  // Share the existing exact Init detour with optional observation. Detach any EFF
  // cloned materials first so MaterialController never snapshots a temporary clone!
  {
    RendererCompositor::HelperInitScope materialInitScope(nullptr, renderers);
#if defined(EIEM_DIAGNOSTICS)
    if(ReloadObservation::ShareMaterialInit()) ReloadObservation::Material(self,renderers,configs,custom,skip,info);
    else
#endif
      originalInit(self,renderers,configs,custom,skip,info);
  }
  try {
    if (!enabled || registrationPaused || !renderers || !Main() || !CurrentGeneration()) return;
    // Material controllers can initialize before BaseModelViewPart saves
    // Renderer enabled state. Complete-model callbacks activate filtering.
    RegisterRendererList(renderers,false);
    // Hit-only: bind EntityRenderHelperMaterialController.RendererInfo references ONLY for
    // Renderers already tracked by EFF so MaterialSwitch/LazyMaterial can sync sourceMaterials[0]
    // and coexist natively with MeshMaterialController (_VFXInstance) & AddedMaterialController.
    if (!bound.empty() || !RendererCompositor::Empty()) {
      RendererCompositor::BindMaterialController(self, [](void* r) noexcept {
        return bound.count(r) != 0;
      });
    }
  } catch(const std::exception& e) { Log("[SHAPE-RUNTIME-GAP] registration=%s",e.what()); }
}
void InstallOptional(void** assemblies,size_t count) {
  RuntimeGameUi::Install(assemblies,count);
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
    // Populate api.* from central UnityApi table (bound once at start of InstallHooks)
    auto mesh=UnityApi::meshClass;
    api.vec3Class=UnityApi::vec3Class;
    api.main=UnityApi::objectMainThread;
    api.alive=UnityApi::objectAlive;
    api.name=UnityApi::objectName;
    api.mesh=UnityApi::smrSharedMeshGet;
    api.rendererGameObject=UnityApi::componentGo;
    api.activeInHierarchy=UnityApi::goActiveInHierarchy;
    api.forceRenderingOff=UnityApi::rendererForceOffGet;
    api.skinnedMeshClass=UnityApi::skinnedMeshClass;
    api.meshRendererClass=UnityApi::meshRendererClass;
    api.rendererVisible=UnityApi::rendererIsVisible;
    api.rendererVisibleIcall=UnityApi::rendererIsVisibleIcall;
    Require(api.rendererGameObject,"runtime Renderer GameObject getter unavailable");
    api.getEnabled=UnityApi::rendererEnabledGet;
    Require(api.getEnabled,"runtime Renderer enabled getter unavailable");
    api.getShadowCastingMode=UnityApi::rendererShadowMode;
    api.getShadowCastingModeIcall=UnityApi::rendererShadowModeIcall;
    api.modelRenderers=UnityApi::goGetComponentsInChildren;
    Require(api.modelRenderers && il2cpp_class_get_type && il2cpp_type_get_object,"runtime model renderer registration unavailable");
    api.rendererType=UnityApi::rendererType.Get();
    Require(api.rendererType,"runtime Renderer type missing");
    api.filterType=UnityApi::meshFilterType.Get();
    api.filterMesh=UnityApi::meshFilterSharedMeshGet;
    api.getComponent=UnityApi::componentGetComponent;
    Require(api.filterType&&api.filterMesh&&api.getComponent,"runtime static MeshFilter access unavailable");
    Log("[CONTROL-RUNTIME-REGISTRATION] modelCompletion=1 includeInactive=1 controllerInit=1 sceneRendererDiscovery=0");
    api.vertexCount=UnityApi::meshVertexCount;
    api.vertices=UnityApi::meshVertices;
    api.normals=UnityApi::meshNormals;
    api.tangents=UnityApi::meshTangents;
    api.readable=UnityApi::meshIsReadable;
    api.shapeCount=UnityApi::meshShapeCount;
    api.shapeName=UnityApi::meshShapeName;
    api.frameCount=UnityApi::meshFrameCount;
    api.frameWeight=UnityApi::meshFrameWeight;
    api.frameVertices=UnityApi::meshFrameVertices;
    api.getWeight=UnityApi::smrGetWeight;
    api.setWeight=UnityApi::smrSetWeight;
    api.instantiate=UnityApi::objectInstantiate;
    api.clear=UnityApi::meshClearBlendShapes;
    api.clearIcall=UnityApi::meshClearBlendShapesIcall;
    Require(api.clear || api.clearIcall,"runtime shape snapshot ClearBlendShapes binding absent");
    api.bindPoses=UnityApi::meshBindPoses;
    api.transformClass=UnityApi::transformClass;
    api.bones=UnityApi::smrBonesGet;
    api.rootBone=UnityApi::smrRootBoneGet;
    api.skinningRoot=UnityApi::smrSkinningRootGet;
    api.transform=UnityApi::componentTransform;
    api.localToWorld=UnityApi::trLocalToWorld;
    api.worldToLocal=UnityApi::trWorldToLocal;
    api.boneWeights=UnityApi::meshBoneWeights;
    api.indices=UnityApi::meshIndicesImpl;
    api.setChannel=UnityApi::meshSetChannel;
    api.recalculateBounds=UnityApi::meshRecalcBounds;
    api.destroy=UnityApi::objectDestroy;
    api.frame=UnityApi::timeFrameCount;
    api.elapsed=UnityApi::timeUnscaledDeltaTime;
    for (auto method : {api.main,api.alive,api.name,api.mesh,api.vertexCount,api.vertices,api.normals,api.tangents,api.readable,
      api.shapeCount,api.shapeName,api.frameCount,api.frameWeight,api.frameVertices,api.getWeight,api.setWeight,api.instantiate,
      api.bindPoses,api.boneWeights,api.indices,api.bones,api.rootBone,api.skinningRoot,api.transform,api.localToWorld,api.worldToLocal,api.transformClass,
      api.setChannel,api.recalculateBounds,api.destroy,api.frame,api.elapsed,api.vec3Class}) Require(method!=nullptr,"runtime shape exact API signature absent");
    Require(Ref::weakHandle && il2cpp_array_new && il2cpp_gchandle_new && il2cpp_gchandle_get_target && il2cpp_gchandle_free,
            "runtime shape managed lifetime exports absent");
    Require(il2cpp_resolve_icall && il2cpp_class_get_parent && il2cpp_class_get_name && il2cpp_class_get_namespace &&
            il2cpp_object_get_class && il2cpp_class_get_fields && il2cpp_field_get_name && il2cpp_field_get_value &&
            il2cpp_class_value_size && il2cpp_class_get_element_class && il2cpp_object_unbox,
            "runtime shape metadata/readback exports absent");
    api.cachedPtrField = UnityApi::cachedPtrField;
    api.cachedPtrOffset = UnityApi::cachedPtrOffset;
    api.frameIcall = UnityApi::timeFrameCountIcall;
    api.elapsedIcall = UnityApi::timeUnscaledDeltaTimeIcall;
    api.getWeightIcall = UnityApi::smrGetWeightIcall;
    api.setWeightIcall = UnityApi::smrSetWeightIcall;
    api.activeInHierarchyIcall = UnityApi::goActiveInHierarchyIcall;
    api.localToWorldIcall = UnityApi::trLocalToWorldIcall;
    api.worldToLocalIcall = UnityApi::trWorldToLocalIcall;
    Log("[SHAPE-RUNTIME-FAST] cachedPtr=%d(off=%zu) frame=%d dt=%d weight=%d/%d active=%d vis=%d mat=%d/%d",
        int(api.cachedPtrField != nullptr), api.cachedPtrOffset, int(api.frameIcall != nullptr), int(api.elapsedIcall != nullptr),
        int(api.getWeightIcall != nullptr), int(api.setWeightIcall != nullptr),
        int(api.activeInHierarchyIcall != nullptr), int(api.rendererVisibleIcall != nullptr),
        int(api.localToWorldIcall != nullptr), int(api.worldToLocalIcall != nullptr));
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
    // Visibility hooks (set_enabled/get_enabled) are owned centrally by RendererCompositor.
    Require(RendererCompositor::visibilityHooksEnabled,"compositor visibility hooks unavailable");
    auto renderHelper=FindClass("Beyond.Gameplay.View","EntityRenderHelper",assemblies,count);
    Require(renderHelper,"runtime Renderer helper class absent");
    void* helperFields=nullptr;
    while(auto f=il2cpp_class_get_fields(renderHelper,&helperFields)) {
      auto name=il2cpp_field_get_name(f);
      if(!name)continue;
      if(il2cpp_field_get_flags(f)&0x10)continue;
      auto type=il2cpp_type_get_name(il2cpp_field_get_type(f));
      if(!strcmp(name,"m_allChildrenRenderers")){
        bool matches=type&&!strcmp(type,"System.Collections.Generic.List<UnityEngine.Renderer>");
        if(type)il2cpp_free((void*)type);
        Require(matches,"runtime helper Renderer list type differs");helperRenderersField=f;
        continue;
      }
      if(!helperMatCtrlField&&type&&!strcmp(type,"Beyond.Rendering.EntityRenderHelperMaterialController")){
        helperMatCtrlField=f;
      }
      if(type)il2cpp_free((void*)type);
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
  enabled=CaptureObservation::afterFinished && CaptureObservation::originalFinished && originalCapture && originalRelease && originalReset && originalTick && originalFrameTick && originalInit && originalMeshGetter && originalMatrixRequest && RendererCompositor::visibilityHooksEnabled && originalHelperInit;
  RuntimeControls::shortcutModelRendered=enabled?ShortcutModelRendered:nullptr;
  if (CaptureObservation::afterFinished) Log("[SHAPE-RUNTIME-READY] enabled=%d controlsBound=%u sourceShapesRetained=1 captureSnapshotReadyGuard=1",int(enabled.load()),boundCount.load());
}
} // namespace RuntimeShapes
namespace EntryForceLod {
// Called only after the native predicate declined an update. A missing scene,
// unknown time source or paused clock is not permission to run simulation.
bool CanAssistNpcUpdates() noexcept {
  if (!UnityApi::OnMainThreadFast() || !Entry::active.load(std::memory_order_relaxed) ||
      !RuntimeShapes::managedAlive || RuntimeControls::panel.stopping.load(std::memory_order_relaxed) ||
      RuntimeControls::ProtectNativeAnimation() || RuntimeStage::IsInLoadingOrTransition()) return false;
  bool present = false;
  if (!RuntimeStory::TryCachedWorldPresent(present) || !present || !UnityApi::timeDeltaTime) return false;
  const int frame = RuntimeShapes::lastFrame;
  if (frame < 0) return false;
  static int sampled = -1;
  static bool advancing = false;
  if (sampled != frame) {
    sampled = frame;
    advancing = false;
    try {
      const auto dt = RuntimeShapes::Scalar<float>(UnityApi::timeDeltaTime);
      advancing = std::isfinite(dt) && dt > 0.0f;
    } catch (...) {}
  }
  return advancing;
}
} // namespace EntryForceLod
} // namespace Entry
