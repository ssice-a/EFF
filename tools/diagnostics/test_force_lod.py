"""Exercise the real EFF Force LOD0 runtime service with in-memory IL2CPP doubles (MSVC)."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def program():
    shapes = (ROOT / "src/eiem_entry_runtime_shapes.h").read_text(encoding="utf-8-sig")
    start = shapes.index("void ReconcileLodVisibility() {")
    reconcile = shapes[start:shapes.index("\n}\n", start) + 2]
    stage = (ROOT / "src/eiem_entry_stage.h").read_text(encoding="utf-8-sig")
    release = stage[stage.index("  void ReleaseNpcLodLock()"):stage.index("  void ReleaseDisplay()", stage.index("  void ReleaseNpcLodLock()"))]
    guard = stage[stage.index("struct NpcLodTakeoverGuard {"):stage.index("template <typename Fn>\nvoid ForEachSlotInstance(")]
    walk = stage[stage.index("template <typename Fn>\nvoid ForEachSlotInstance("):
                 stage.index("template <typename Fn>\nvoid ForEachSlotInstanceConst(")]
    start = stage.index("using NpcAvatarStartFn =")
    lifecycle = stage[start:stage.index("void InstallOptional(", start)]
    return r'''
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

static std::string readyLog;
void Log(const char* format, ...) {
  if (!std::strstr(format, "[FORCE-LOD0] ready")) return;
  char buffer[512]{};
  va_list args;
  va_start(args, format);
  std::vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  readyLog = buffer;
}

#include <initializer_list>

struct MInfo {
  void* mp;
  const char* name;
  std::vector<const char*> arguments;
  const char* result;
  bool isStatic;
};

struct FakeField {
  const char* name;
  int32_t value;
  const char* type = "HG.Rendering.Runtime.ArtTags";
  int flags = 0x50;
};

struct FakeClass {
  std::string ns, name;
  std::vector<MInfo*> methods;
  std::vector<FakeField> fields;
  int32_t width = 4;
};

static std::deque<FakeClass> g_classes;
static std::deque<MInfo> g_methods;
static int g_fieldReads = 0;

namespace FakeApi {
void* il2cpp_class_get_methods(void* k, void** iter) {
  auto* c = static_cast<FakeClass*>(k);
  size_t idx = reinterpret_cast<uintptr_t>(*iter);
  if (idx >= c->methods.size()) return nullptr;
  *iter = reinterpret_cast<void*>(idx + 1);
  return c->methods[idx];
}
const char* il2cpp_method_get_name(void* m) { return static_cast<MInfo*>(m)->name; }
uint32_t il2cpp_method_get_param_count(void* m) { return uint32_t(static_cast<MInfo*>(m)->arguments.size()); }
uint32_t il2cpp_method_get_flags(void* m, uint32_t*) { return static_cast<MInfo*>(m)->isStatic ? 0x10u : 0u; }
void* il2cpp_method_get_param(void* m, uint32_t i) {
  return const_cast<char*>(static_cast<MInfo*>(m)->arguments.at(i));
}
void* il2cpp_method_get_return_type(void* m) { return const_cast<char*>(static_cast<MInfo*>(m)->result); }
const char* il2cpp_type_get_name(void* t) { return static_cast<const char*>(t); }
void il2cpp_free(void*) {}  // Fake type names are literals.
void* il2cpp_class_get_fields(void* k, void** iter) {
  auto* c = static_cast<FakeClass*>(k);
  size_t idx = reinterpret_cast<uintptr_t>(*iter);
  if (idx >= c->fields.size()) return nullptr;
  *iter = reinterpret_cast<void*>(idx + 1);
  return &c->fields[idx];
}
const char* il2cpp_field_get_name(void* f) { return static_cast<FakeField*>(f)->name; }
int il2cpp_field_get_flags(void* f) { return static_cast<FakeField*>(f)->flags; }
void* il2cpp_field_get_type(void* f) { return const_cast<char*>(static_cast<FakeField*>(f)->type); }
int32_t il2cpp_class_value_size(void* k, uint32_t* alignment) {
  *alignment = 4;
  return static_cast<FakeClass*>(k)->width;
}
void il2cpp_field_static_get_value(void* f, void* out) {
  ++g_fieldReads;
  *static_cast<int32_t*>(out) = static_cast<FakeField*>(f)->value;
}
}  // namespace FakeApi

static auto il2cpp_class_get_methods = &FakeApi::il2cpp_class_get_methods;
static auto il2cpp_method_get_name = &FakeApi::il2cpp_method_get_name;
static auto il2cpp_method_get_param_count = &FakeApi::il2cpp_method_get_param_count;
static auto il2cpp_method_get_flags = &FakeApi::il2cpp_method_get_flags;
static auto il2cpp_method_get_param = &FakeApi::il2cpp_method_get_param;
static auto il2cpp_method_get_return_type = &FakeApi::il2cpp_method_get_return_type;
static auto il2cpp_type_get_name = &FakeApi::il2cpp_type_get_name;
static auto il2cpp_free = &FakeApi::il2cpp_free;
static auto il2cpp_class_get_fields = &FakeApi::il2cpp_class_get_fields;
static auto il2cpp_field_get_name = &FakeApi::il2cpp_field_get_name;
static auto il2cpp_field_get_flags = &FakeApi::il2cpp_field_get_flags;
static auto il2cpp_field_get_type = &FakeApi::il2cpp_field_get_type;
static auto il2cpp_class_value_size = &FakeApi::il2cpp_class_value_size;
static auto il2cpp_field_static_get_value = &FakeApi::il2cpp_field_static_get_value;

namespace Entry {
// Match Entry::Exact's contract, including rejection of duplicate signatures.
void* Exact(void* klass, const char* name, std::initializer_list<const char*> args,
            const char* result, bool isStatic) {
  if (!klass) return nullptr;
  void* match = nullptr;
  void* it = nullptr;
  while (void* m = il2cpp_class_get_methods(klass, &it)) {
    uint32_t impl = 0;
    if (!static_cast<MInfo*>(m)->mp || std::strcmp(il2cpp_method_get_name(m), name) ||
        il2cpp_method_get_param_count(m) != args.size() ||
        bool(il2cpp_method_get_flags(m, &impl) & 0x10) != isStatic) continue;
    auto same = [](void* type, const char* expected) {
      const char* actual = il2cpp_type_get_name(type);
      return actual && !std::strcmp(actual, expected);
    };
    if (!same(il2cpp_method_get_return_type(m), result)) continue;
    uint32_t i = 0;
    bool ok = true;
    for (const char* arg : args) ok &= same(il2cpp_method_get_param(m, i++), arg);
    if (!ok) continue;
    if (match) return nullptr;
    match = m;
  }
  return match;
}
}  // namespace Entry
void* FindClass(const char* ns, const char* name, void**, size_t) {
  for (auto& c : g_classes) {
    if (c.ns == ns && c.name == name) return &c;
  }
  return nullptr;
}

struct FakeManaged {
  uintptr_t klassPtr;
  int lastLod = -999;
  int lodCalls = 0;
  bool live = true;
  bool isCulled = false;
  bool isLoaded = true;
};

static uintptr_t g_fakeKlassSentinel = 0x12345678u;
static std::map<void*, int> g_gen;

// Hook table: maps original function pointer -> detour function pointer
static std::map<void*, void*> g_detours;

namespace Entry {
std::atomic_bool active{true};
void* Address(void* m) { return m ? static_cast<MInfo*>(m)->mp : nullptr; }
bool CopyRaw(const void* in, void* out, size_t bytes) {
  if (!in || !out) return false;
  std::memcpy(out, in, bytes);
  return true;
}
bool InstallAddress(void* addr, const char*, void* detour, void** orig) {
  if (!addr) return false;
  *orig = addr;
  g_detours[addr] = detour;
  return true;
}

namespace RuntimeStage {
void* owner = nullptr;
bool OwnsNpcLod(void* p) noexcept { return owner == p; }
}
namespace UnityApi {
void* Call(void* method, void* obj, void** args);
struct Ref {
  std::shared_ptr<int> handle;
  void* ptr = nullptr;
  int gen = 0;
  static inline bool weakHandle = true;
  static inline bool fail = false;
  void* Get() const { return (ptr && g_gen[ptr] == gen) ? ptr : nullptr; }
  static Ref Make(void* p, bool) {
    if (fail) throw std::runtime_error("weak handle unavailable");
    Ref r;
    if (!p) return r;
    r.handle = std::make_shared<int>(1);
    r.ptr = p;
    r.gen = g_gen[p];
    return r;
  }
};
inline bool mainThread = true;
inline bool OnMainThreadFast() noexcept { return mainThread; }
inline bool Alive(void* p) { return p && static_cast<FakeManaged*>(p)->live; }
}  // namespace UnityApi
}  // namespace Entry

// Fake game functions
static FakeManaged g_pipeline{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
static int g_enableAllCalls = 0;
static int g_disableAllCalls = 0;
static int g_registerBiasCalls = 0;
static std::map<int32_t, float> g_artTagBiases;
static float g_qualityLodBias = 1.25f;
static int32_t g_qualityMaxLod = 1;
static bool g_resetOnDisable = false;
static bool g_clampQuality = false;
static int g_setBiasCalls = 0, g_setMaxCalls = 0;
static bool g_safeUpdates = false;
static bool g_nativeUpdates = false;
static bool g_throwEligibility = false;

namespace Entry::EntryForceLod {
bool CanAssistNpcUpdates() noexcept { return g_safeUpdates; }
}

static void* g_current = &g_pipeline;
static void* GameGetCurrentPipeline(const void*) { return g_current; }
static void GameEnableForceLOD0(void*, const void*) { ++g_enableAllCalls; }
static void GameDisableForceLOD0(void*, const void*) {
  ++g_disableAllCalls;
  if (g_resetOnDisable) {
    g_qualityLodBias = 1.0f;
    g_qualityMaxLod = 0;
  }
}
static void GameRegisterArtTagLODBias(void*, const void*) {
  ++g_registerBiasCalls;
  g_artTagBiases.clear();
}
static uint8_t GameCheckGloablSetting(void*, const void*) { return 1; }
static int g_signedWrites = 0, g_unsignedWrites = 0;
static void GameSetArtTagLODBias(int32_t tag, float bias, const void*) {
  ++g_signedWrites;
  g_artTagBiases[tag] = bias;
}
static void GameSetArtTagLODBiasU32(uint32_t tag, float bias, const void*) {
  ++g_unsignedWrites;
  g_artTagBiases[static_cast<int32_t>(tag)] = bias;
}
static float GameQualityGetLodBias(const void*) { return g_qualityLodBias; }
static void GameQualitySetLodBias(float v, const void*) {
  ++g_setBiasCalls;
  g_qualityLodBias = g_clampQuality && v > 100.0f ? 100.0f : v;
}
static int32_t GameQualityGetMaxLod(const void*) { return g_qualityMaxLod; }
static void GameQualitySetMaxLod(int32_t v, const void*) {
  ++g_setMaxCalls;
  g_qualityMaxLod = v;
}
static void GameLodGroupForceLOD(void* self, int32_t lod, const void*) {
  auto* m = static_cast<FakeManaged*>(self);
  m->lastLod = lod;
  ++m->lodCalls;
}
static void GameModelOnLoaded(void*, const void*) {}
static void GameModelForceSetLod(void* self, int32_t lod, const void*) {
  auto* m = static_cast<FakeManaged*>(self);
  m->lastLod = lod;
  ++m->lodCalls;
}
static void GamePartRecoverVis(void*, const void*) {}
static void GamePartForceSetLod(void* self, int32_t lod, const void*) {
  auto* m = static_cast<FakeManaged*>(self);
  m->lastLod = lod;
  ++m->lodCalls;
}
static void GameNpcSetUpLodCfg(void*, const void*) {}
static void GameNpcSyncLodSetting(void*, void*, const void*) {}
static void GameNpcForceSetLod(void* self, int32_t lod, const void*) {
  auto* m = static_cast<FakeManaged*>(self);
  m->lastLod = lod;
  ++m->lodCalls;
}
static void GameCrowdCompForceSetLod(void* self, int32_t lod, const void*) {
  auto* m = static_cast<FakeManaged*>(self);
  m->lastLod = lod;
  ++m->lodCalls;
}
static uint8_t GameNpcLodGetIsCulled(void* self, const void*) {
  return static_cast<FakeManaged*>(self)->isCulled ? 1 : 0;
}
static uint8_t GameNpcLodGetIsLoaded(void* self, const void*) {
  if (g_throwEligibility) throw std::runtime_error("NPC eligibility unavailable");
  return static_cast<FakeManaged*>(self)->isLoaded ? 1 : 0;
}
static uint8_t GameCanUpdateCloth(void*, const void*) { return g_nativeUpdates; }
static uint8_t GameCanUpdateFace(void*, const void*) { return g_nativeUpdates; }

#include "eiem_entry_force_lod.h"

void* Entry::UnityApi::Call(void* method, void* obj, void** args) {
  auto index = *static_cast<int*>(args[0]);
  if (method == EntryForceLod::state.miNpcForceSetLod)
    EntryForceLod::HkNpcForceSetLod(obj, index, method);
  else if (method == EntryForceLod::state.miCrowdCompForceSetLod)
    EntryForceLod::HkCrowdCompForceSetLod(obj, index, method);
  else throw std::runtime_error("unexpected Stage setter");
  return nullptr;
}

// Exercise the actual Stage hook order, including main + mirror ownership.
namespace Entry::RuntimeShapes {
bool managedAlive = true;
bool enabled = true;
bool Main() { return UnityApi::mainThread; }
}
namespace Entry::RuntimeStage {
using UnityApi::Ref;
using UnityApi::Call;
struct { void *npcAvatarForceSetLod, *npcCrowdForceSetLod; } api;
struct SlotInstance {
  // SLOT_RELEASE
  Ref npcLodAvatar, npcLodCrowd;
  std::map<void*, std::unique_ptr<SlotInstance>> mirrorInstances;
};
struct Live { Ref npcAvatar, npcCrowd; };
std::map<int, SlotInstance> slots;
std::map<void*, Live> liveWorldNpcRoots;
std::set<void*> nonCharacterRoots;
unsigned worldNpcRevision = 0;
void* rootGo = nullptr;
void* ReadNpcAvatarModelGo(void*) { return rootGo; }
void RestoreAndReleaseNpcModOverlay(void*) {}
bool IsSpawningStandIn() { return false; }
void InspectAndRecordNpcAvatar(void*, void*, bool) {}
// NPC_CALLBACKS
}


static FakeClass& AddClass(const char* ns, const char* name) {
  g_classes.push_back({ns, name, {}, {}});
  return g_classes.back();
}
template <typename Fn>
static void AddMethod(FakeClass& cls, const char* name, std::initializer_list<const char*> args,
                      const char* result, bool isStatic, Fn fn) {
  g_methods.push_back({reinterpret_cast<void*>(fn), name, std::vector<const char*>(args), result, isStatic});
  cls.methods.push_back(&g_methods.back());
}

// Use the real transition reconciliation loop with only the renderer API
// mocked. No Unity runtime, graphics device or project DLL needed.
namespace VisibilityTest {
struct Ref {
  void* ptr = nullptr;
  void* Get() const { return ptr; }
};
struct Switch { uint64_t revision = 0; };
struct Binding {
  Ref renderer, mesh;
  bool tracksNativeEnabled = true, restoreNativeIntent = false, nativeEnabled = false;
  uint64_t visibilityRevision = 0;
  bool lazyMaterial = false;
  Switch* materialSwitch = nullptr;
};
std::vector<void*> boundKeys;
std::map<void*, Binding> bound;
std::set<void*> deferredInactiveRenderers, lazyActiveRenderers, switchActiveRenderers;
bool Alive(void* key) { return static_cast<FakeManaged*>(key)->live; }
namespace EiemRender { constexpr unsigned DirtyVisibility=1; }
bool OwnsMeshForCompositor(void* key, void* mesh) { return key == mesh; }
namespace RendererCompositor {
struct Record {
  Ref renderer;
  struct { bool isOutgoingClone=false; Ref trackedMesh; } layer0;
  bool helperInitDetached=false, retiring=false;
  unsigned dirty=0, flushes=0;
  struct { bool suppressed=false; } hw;
  bool retiredIntentOnly=false, shown=false;
  unsigned reads=0;
};
std::map<void*,Record> records;
Record* FindRecord(void* key) { return &records.at(key); }
bool ReadHardwareEnabled(void* key) { return records.at(key).shown; }
void FlushRecord(Record& rec) {
  if (rec.dirty & EiemRender::DirtyVisibility) {
    ++rec.flushes;
    if (rec.hw.suppressed) rec.shown=false;
    rec.dirty=0;
  }
}
bool RefreshNativeEnabledFromHardware(void* key) {
  auto& rec=records.at(key);
  ++rec.reads;
  return rec.shown;
}
}
int changed = 0;
void OnNativeEnabledChanged(void* key, bool shown) {
  ++changed;
  bound.at(key).nativeEnabled=shown;
  if (shown) deferredInactiveRenderers.erase(key);
}
// INSERT_LOD_RECONCILE
template<class Fn> void Exercise(Fn check) {
  FakeManaged models[8]{};
  Switch sw;
  for (auto& m:models) {
    boundKeys.push_back(&m);
    bound[&m].renderer.ptr=bound[&m].mesh.ptr=&m;
    auto& rec=RendererCompositor::records[&m];
    rec.shown=true;
    rec.renderer.ptr=rec.layer0.trackedMesh.ptr=&m;
  }
  bound[models].materialSwitch=&sw;
  bound[models+1].lazyMaterial=true;
  deferredInactiveRenderers.insert(models+1);
  RendererCompositor::records[models+2].hw.suppressed=true;
  RendererCompositor::records[models+3].retiredIntentOnly=true;
  models[4].live=false;
  bound[models+5].renderer.ptr=nullptr;
  auto& stale=RendererCompositor::records[models+6];
  stale.hw.suppressed=true;
  stale.layer0.trackedMesh.ptr=models;
  auto& clone=RendererCompositor::records[models+7];
  clone.hw.suppressed=clone.layer0.isOutgoingClone=true;
  ReconcileLodVisibility();
  check(changed==2 && switchActiveRenderers.count(models) && sw.revision==~uint64_t(0) &&
        lazyActiveRenderers.count(models+1) && deferredInactiveRenderers.empty(),
        "LOD transition wakes lazy textures and invalidates material switch");
  check(!RendererCompositor::records[models+2].reads && !RendererCompositor::records[models+3].reads &&
        !RendererCompositor::records[models+4].reads && !RendererCompositor::records[models+5].reads,
        "never adopt suppressed or stale hardware as game intent");
  auto& hidden=RendererCompositor::records[models+2];
  check(!hidden.shown && hidden.flushes==1 && stale.shown && clone.shown,
        "LOD wake reapplies suppression only to the owned mesh");
  check(RendererCompositor::records[models].flushes==1, "native wake recomposes visibility");
  ReconcileLodVisibility();
  check(changed==2 && hidden.flushes==1,"stable visibility not reapplied");
  RendererCompositor::records[models].shown=false;
  ReconcileLodVisibility();
  check(changed==3 && !bound[models].nativeEnabled,"native hide propagated after LOD restore");
}
} // namespace VisibilityTest

int main(int argc, char** argv) {
  int failures = 0;
  auto check = [&](bool ok, const char* label) {
    if (!ok) ++failures;
    std::cout << (ok ? "PASS " : "FAIL ") << label << "\n";
  };

  VisibilityTest::Exercise(check);
  // Pure parsing checks
  EiemForceLod::Mode parsed = EiemForceLod::Mode::Off;
  check(EiemForceLod::ParseMode("off", parsed) && parsed == EiemForceLod::Mode::Off, "parse off");
  check(EiemForceLod::ParseMode("character", parsed) && parsed == EiemForceLod::Mode::Character, "parse character");
  check(EiemForceLod::ParseMode("ALL", parsed) && parsed == EiemForceLod::Mode::All, "parse all");
  check(!EiemForceLod::ParseMode("invalid", parsed), "reject invalid mode");


  // Wrong-width and non-literal fields must be rejected before any value read.
  FakeClass badTags{};
  badTags.fields = {{"value__", 0, "System.Int32", 0}, {"Character", 9}};
  badTags.width = 8;
  check(!Entry::EntryForceLod::ResolveCharacterArtTags(&badTags) && g_fieldReads == 0,
        "unsupported enum width never touches static values");
  badTags.fields = {{"Character", 9, "System.Int32", 0x10}, {"Weapon", 13, "System.Int64"}};
  check(!Entry::EntryForceLod::ResolveCharacterArtTags(&badTags) && g_fieldReads == 0 &&
        Entry::EntryForceLod::state.charArtTagCount == 0, "invalid fields have no numeric fallback");

  // Synthetic metadata includes same-arity overloads with incompatible ABIs.
  auto& lodGroupCls = AddClass("UnityEngine", "LODGroup");
  AddMethod(lodGroupCls, "ForceLOD", {"System.Int32"}, "System.Void", false, &GameLodGroupForceLOD);

  auto& qualityCls = AddClass("UnityEngine", "QualitySettings");
  AddMethod(qualityCls, "get_lodBias", {}, "System.Single", true, &GameQualityGetLodBias);
  AddMethod(qualityCls, "get_lodBias", {}, "System.Int32", true, &GameQualityGetMaxLod);
  AddMethod(qualityCls, "set_lodBias", {"System.Single"}, "System.Void", true, &GameQualitySetLodBias);
  AddMethod(qualityCls, "get_maximumLODLevel", {}, "System.Int32", true, &GameQualityGetMaxLod);
  AddMethod(qualityCls, "set_maximumLODLevel", {"System.Int32"}, "System.Void", true, &GameQualitySetMaxLod);

  auto& cullCls = AddClass("UnityEngine.HyperGryph", "HGCullingSystem");
  const std::string scenario = argc > 1 ? argv[1] : "";
  const bool legacy = scenario == "signed" || scenario == "enum";
  const char* tagParam = scenario == "enum" ? "HG.Rendering.Runtime.ArtTags" :
                         legacy ? "System.Int32" : "System.UInt32";
  // The live setter takes UInt32 even though ArtTags.value__ is Int32.
  AddMethod(cullCls, "SetArtTagLODBias", {"System.Int64", "System.Single"}, "System.Void", true,
            &GameSetArtTagLODBias);
  if (legacy)
    AddMethod(cullCls, "SetArtTagLODBias", {tagParam, "System.Single"}, "System.Void", true,
              &GameSetArtTagLODBias);
  else if (scenario != "nosetter")
    AddMethod(cullCls, "SetArtTagLODBias", {tagParam, "System.Single"}, "System.Void", true,
              &GameSetArtTagLODBiasU32);

  auto& pipeCls = AddClass("HG.Rendering.Runtime", "HGRenderPipeline");
  AddMethod(pipeCls, "get_currentPipeline", {}, "HG.Rendering.Runtime.HGRenderPipeline", true,
            &GameGetCurrentPipeline);
  AddMethod(pipeCls, "EnableForceLOD0", {}, "System.Void", false, &GameEnableForceLOD0);
  AddMethod(pipeCls, "DisableForceLOD0", {}, "System.Void", false, &GameDisableForceLOD0);
  if (scenario != "norestore") AddMethod(pipeCls, "RegisterArtTagLODBias", {}, "System.Void", false, &GameRegisterArtTagLODBias);
  AddMethod(pipeCls, "CheckGloablSetting", {}, "System.Boolean", false, &GameCheckGloablSetting);

  auto& artTagsCls = AddClass("HG.Rendering.Runtime", "ArtTags");
  artTagsCls.fields = {{"value__", 0, "System.Int32", 0}, {"Character", 9}, {"NPC", 12},
                       {"Weapon", 13}, {"Terrain", 2}, {"Actor", 9}, {"Enemy", 21, "System.Int64"}};
  check(Entry::EntryForceLod::ResolveCharacterArtTags(&artTagsCls) &&
        Entry::EntryForceLod::state.charArtTagCount == 3, "ignore duplicate IDs and wrong field types");
  artTagsCls.fields = {{"value__", 0, "System.Int32", 0}, {"Character", 9}, {"NPC", 12},
                       {"Weapon", 13}, {"Terrain", 2}, {"Actor", 10}, {"Enemy", 21}, {"Animal", 31},
                       {"Cloth", 32}, {"SceneSkinAnimated", 42}, {"ShadowProxy", 127}};

  auto& modelCls = AddClass("Beyond.Gameplay.View", "BaseModelComponent");
  AddMethod(modelCls, "OnModelLoaded", {}, "System.Void", false, &GameModelOnLoaded);
  AddMethod(modelCls, "ForceSetLod", {"System.Int32"}, "System.Void", false, &GameModelForceSetLod);
  AddMethod(modelCls, "ForceSetLod", {"UnityEngine.LODGroup"}, "System.Void", false, &GameNpcSyncLodSetting);

  auto& partCls = AddClass("Beyond.Gameplay.View", "BaseModelViewPart");
  AddMethod(partCls, "_RecoverRenderVisibility", {}, "System.Void", false, &GamePartRecoverVis);
  AddMethod(partCls, "ForceSetLod", {"System.Int32"}, "System.Void", false, &GamePartForceSetLod);

  auto& npcCls = AddClass("Beyond.NPC.Avatar", "NPCAvatar");
  AddMethod(npcCls, "SetUpLodConfig", {}, "System.Void", false, &GameNpcSetUpLodCfg);
  AddMethod(npcCls, "SyncLodSetting", {"UnityEngine.LODGroup"}, "System.Void", false, &GameNpcSyncLodSetting);
  AddMethod(npcCls, "ForceSetLod", {"System.Int32"}, "System.Void", false, &GameNpcForceSetLod);

  auto& crowdCompCls = AddClass("Beyond.NPC", "NPCCrowdEntityComponent");
  AddMethod(crowdCompCls, "ForceSetLod", {"System.Int32"}, "System.Void", false, &GameCrowdCompForceSetLod);

  auto& crowdLodCls = AddClass("Beyond.NPC.Lod", "NPCCrowdLOD");
  AddMethod(crowdLodCls, "get_isCulled", {}, "System.Boolean", false, &GameNpcLodGetIsCulled);
  AddMethod(crowdLodCls, "get_isLoadedModel", {}, "System.Boolean", false, &GameNpcLodGetIsLoaded);
  AddMethod(crowdLodCls, "CanUpdateBeyondCloth", {}, "System.Boolean", false, &GameCanUpdateCloth);
  AddMethod(crowdLodCls, "CanUpdateFace", {}, "System.Boolean", false, &GameCanUpdateFace);

  if (scenario == "notags") artTagsCls.fields.clear();
  namespace Service = Entry::EntryForceLod;
  auto* stageMethod = Service::ResolveForceSetLod(&npcCls);
  check(stageMethod && !Service::ResolveForceSetLod(nullptr), "Stage resolves independently before global install");
  Service::InstallOptional(nullptr, 0);
  check(Service::state.hooksArmed.load() &&
        Service::state.hooksCount.load() == (scenario == "norestore" ? 11 : 12), "no extra NPC lifecycle hooks");
  check(Service::ResolveForceSetLod(&npcCls) == stageMethod && stageMethod == Service::state.miNpcForceSetLod &&
        Service::ResolveForceSetLod(&crowdCompCls) == Service::state.miCrowdCompForceSetLod,
        "Stage shares exact NPC and crowd MethodInfo with global LOD");
  const char* expected = scenario == "notags" ? "artTags=0 artTagsResolved=0 artTagSetter=unchecked artTagRestore=1" :
                         scenario == "nosetter" ? "artTags=0 artTagsResolved=9 artTagSetter=missing artTagRestore=1" :
                         scenario == "norestore" ? "artTags=0 artTagsResolved=9 artTagSetter=matched artTagRestore=0" :
                         "artTags=9 artTagsResolved=9 artTagSetter=matched artTagRestore=1";
  std::cout << readyLog << "\n";
  check(readyLog.find(expected) != std::string::npos, "independent tag diagnostics");
  const bool noMatch = scenario == "notags" || scenario == "nosetter";
  check(readyLog.find(std::string("artTagParam=") + (noMatch ? "none" : tagParam)) != std::string::npos,
        "diagnostics identify exact setter parameter");
  if (noMatch || scenario == "norestore") {
    EiemForceLod::Channel opts;
    FakeManaged actor{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
    Service::HkNpcForceSetLod(&actor, 2, nullptr);
    opts.Write({EiemForceLod::Mode::Character, true});
    Service::Tick(opts, false, false);
    check(actor.lastLod == 0 && g_artTagBiases.empty(), "NPC works without unsafe tag writes");
    Service::Tick(opts, true, false);
    check(actor.lastLod == 2, "NPC restored without tag support");
    return failures ? 1 : 0;
  }

  // 1. Default Off: no forced writes
  EiemForceLod::Channel ch;
  Entry::EntryForceLod::Tick(ch, false, false);
  FakeManaged modelA{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
  FakeManaged partA{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
  FakeManaged npcA{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
  FakeManaged lodGroupA{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
  FakeManaged crowdLodA{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
  Entry::EntryForceLod::HkModelOnLoaded(&modelA, nullptr);
  Entry::EntryForceLod::HkPartRecoverVis(&partA, nullptr);
  Entry::EntryForceLod::HkNpcSetUpLodCfg(&npcA, nullptr);
  Entry::EntryForceLod::HkModelForceSetLod(&modelA, 2, nullptr);
  check(modelA.lastLod == 2 && g_enableAllCalls == 0 && g_artTagBiases.empty() && g_registerBiasCalls == 0,
        "no forced writes when Off");
  check(Entry::EntryForceLod::HkCanUpdateCloth(&crowdLodA, nullptr) == 0 &&
        Entry::EntryForceLod::HkCanUpdateFace(&crowdLodA, nullptr) == 0,
        "cloth/face untouched when Off");

  // 2. Switch to Character mode -> immediate 1-frame refresh of tracked models/parts/NPCs + character ArtTags only
  ch.Write({EiemForceLod::Mode::Character, true}, true);
  Entry::EntryForceLod::Tick(ch, false, false);
  check(modelA.lastLod == 0 && partA.lastLod == 0 && npcA.lastLod == 0, "live models/parts/NPCs locked to LOD0");
  check(g_signedWrites == (legacy ? 9 : 0) && g_unsignedWrites == (legacy ? 0 : 9),
        "each tag uses the matching typed setter exactly once");
  check(g_artTagBiases.size() == 9 && g_artTagBiases[9] == 1.0e-7f &&
        g_artTagBiases[127] == 1.0e-7f && g_artTagBiases.count(2) == 0,
        "Character mode biases only character ArtTags (leaves Terrain native)");
  check(g_enableAllCalls == 0 && g_qualityLodBias == 1.25f && g_qualityMaxLod == 1,
        "Character mode preserves QualitySettings");

  // Game attempts to downgrade model & crowd component to LOD2 -> clamped to 0
  Entry::EntryForceLod::HkModelForceSetLod(&modelA, 2, nullptr);
  FakeManaged crowdCompA{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
  Entry::EntryForceLod::HkCrowdCompForceSetLod(&crowdCompA, 2, nullptr);
  Entry::EntryForceLod::HkNpcSyncLodSetting(&npcA, &lodGroupA, nullptr);
  check(modelA.lastLod == 0 && crowdCompA.lastLod == 0 && lodGroupA.lastLod == 0,
        "downgrades and SyncLodSetting LODGroup clamped to LOD0");

  // The shared frame gate is false while paused, transitioning, in CG, or
  // lacking positive world state. Do not override a native approval either.
  auto npcUpdates = [&](int expected) {
    return Entry::EntryForceLod::HkCanUpdateCloth(&crowdLodA, nullptr) == expected &&
           Entry::EntryForceLod::HkCanUpdateFace(&crowdLodA, nullptr) == expected;
  };
  check(npcUpdates(0), "unknown or unsafe frame leaves native NPC update veto intact");
  g_nativeUpdates = true;
  check(npcUpdates(1), "safety gate never suppresses a native NPC approval");
  g_nativeUpdates = false;
  g_safeUpdates = true;
  Entry::active.store(false);
  check(npcUpdates(0), "host disable prevents assistance before the next Tick");
  Entry::active.store(true);
  Entry::UnityApi::mainThread = false;
  check(npcUpdates(0), "worker thread never overrides NPC eligibility");
  Entry::UnityApi::mainThread = true;
  g_throwEligibility = true;
  check(npcUpdates(0), "failed NPC eligibility query falls back to the native answer");
  g_throwEligibility = false;
  check(!Entry::EntryForceLod::CanUpdate(nullptr, &crowdLodA, nullptr),
        "missing original cannot authorize NPC updates");

  // Distant cloth & face keepalive respects isCulled / isLoaded / option toggle
  check(Entry::EntryForceLod::HkCanUpdateCloth(&crowdLodA, nullptr) == 1 &&
        Entry::EntryForceLod::HkCanUpdateFace(&crowdLodA, nullptr) == 1,
        "distant cloth/face enabled when loaded & not culled");
  crowdLodA.isCulled = true;
  check(Entry::EntryForceLod::HkCanUpdateCloth(&crowdLodA, nullptr) == 0, "culled NPC stays culled");
  crowdLodA.isCulled = false;
  crowdLodA.isLoaded = false;
  check(Entry::EntryForceLod::HkCanUpdateFace(&crowdLodA, nullptr) == 0, "unloaded NPC stays skipped");
  crowdLodA.isLoaded = true;
  ch.Write({EiemForceLod::Mode::Character, false}, true);
  Entry::EntryForceLod::Tick(ch, false, false);
  check(Entry::EntryForceLod::HkCanUpdateCloth(&crowdLodA, nullptr) == 0 &&
        Entry::EntryForceLod::HkCanUpdateFace(&crowdLodA, nullptr) == 0,
        "keepFarClothFace=false disables cloth/face keepalive");

  // Game re-registers ArtTag biases -> hook re-applies our bias automatically
  Entry::EntryForceLod::HkRegisterArtTagLODBias(&g_pipeline, nullptr);
  check(g_artTagBiases.size() == 9 && g_artTagBiases[12] == 1.0e-7f,
        "RegisterArtTagLODBias re-applies Character bias");

  // 3. Switch to All Scene mode -> calls EnableForceLOD0 + saves/overrides QualitySettings
  ch.Write({EiemForceLod::Mode::All, true}, true);
  Entry::EntryForceLod::Tick(ch, false, false);
  check(g_enableAllCalls == 1 && g_qualityMaxLod == 0 && g_qualityLodBias == 10000.0f,
        "All mode enables pipeline ForceLOD0 and QualitySettings");

  // GC collects partA before switching Off -> must skip dead weak ref safely
  ++g_gen[&partA];
  const int partCallsBeforeOff = partA.lodCalls;

  // 4. Switch back to Off -> restores QualitySettings + native ArtTags + restores latest requests
  ch.Write({EiemForceLod::Mode::Off, true}, true);
  Entry::EntryForceLod::Tick(ch, false, false);
  check(g_qualityLodBias == 1.25f && g_qualityMaxLod == 1 && g_artTagBiases.empty(),
        "Off restores saved QualitySettings and native ArtTag biases");
  check(modelA.lastLod == 2 && npcA.lastLod == -1 && partA.lodCalls == partCallsBeforeOff,
        "Off restores latest requests and skips GC-collected weak refs");

  // 5. SeedFromConfig respects UI override
  EiemForceLod::Channel cfgCh;
  cfgCh.SeedFromConfig({EiemForceLod::Mode::Character, false});
  check(cfgCh.Read().mode == EiemForceLod::Mode::Character && !cfgCh.Read().keepFarClothFace,
        "SeedFromConfig applies eff.ini defaults before UI override");
  cfgCh.Write({EiemForceLod::Mode::All, true}, true);
  cfgCh.SeedFromConfig({EiemForceLod::Mode::Off, false});
  check(cfgCh.Read().mode == EiemForceLod::Mode::All && cfgCh.Read().keepFarClothFace,
        "SeedFromConfig never clobbers explicit Ins UI selection");

  // Independent activation intervals, suspended host and Stage ownership.
  using Mode = EiemForceLod::Mode;
  namespace Lod = Entry::EntryForceLod;
  auto setMode = [&](Mode m) {
    ch.Write({m, true}, true);
    Lod::Tick(ch, false, false);
  };
  check(crowdCompA.lastLod == 2 && lodGroupA.lastLod == -1,
        "Off restores crowd request and releases direct LODGroup override");
  g_qualityLodBias = 2.5f;
  g_qualityMaxLod = 3;
  setMode(Mode::All);
  setMode(Mode::Off);
  check(g_qualityLodBias == 2.5f && g_qualityMaxLod == 3,
        "restore latest native settings after second activation");
  if (argc > 1 && std::string(argv[1]) == "offshutdown") {
    g_qualityLodBias = 3.5f;
    g_qualityMaxLod = 4;
    Lod::Tick(ch, true, false);
    check(g_qualityLodBias == 3.5f && g_qualityMaxLod == 4 && !Lod::Tick(ch, true, false),
          "shutdown while Off is idempotent and leaves newer native changes alone");
    return failures ? 1 : 0;
  }
  // A field changed by the game during All belongs to the game, even when
  // its sibling is still ours. Matching values should not invoke setters.
  setMode(Mode::All);
  g_qualityLodBias = 5.0f;
  const int biasCalls = g_setBiasCalls;
  setMode(Mode::Character);
  check(g_qualityLodBias == 5.0f && g_qualityMaxLod == 3 && g_setBiasCalls == biasCalls,
        "All -> Character leaves a new native bias alone and restores maximum");
  setMode(Mode::All);
  g_qualityMaxLod = 4;
  const int maxCalls = g_setMaxCalls;
  setMode(Mode::Off);
  check(g_qualityLodBias == 5.0f && g_qualityMaxLod == 4 && g_setMaxCalls == maxCalls,
        "All -> Off leaves a new native maximum alone and restores bias");

  // The pipeline may rewrite both settings. Capture before it does.
  g_resetOnDisable = true;
  g_clampQuality = true;
  setMode(Mode::All);
  check(g_qualityLodBias == 100.0f, "simulate clamped engine bias");
  g_qualityMaxLod = 2;
  setMode(Mode::Off);
  check(g_qualityLodBias == 5.0f && g_qualityMaxLod == 2,
        "restore using actual owned value before a pipeline reset");
  g_clampQuality = false;
  setMode(Mode::All);
  g_qualityMaxLod = 3;
  Entry::EntryForceLod::HkRegisterArtTagLODBias(g_current, nullptr);
  check(g_qualityMaxLod == 0, "native registration reapplies All ownership");
  g_qualityLodBias = 6.0f;
  Entry::active.store(false);
  Lod::Tick(ch, false, false);
  check(g_qualityLodBias == 6.0f && g_qualityMaxLod == 3,
        "registration then disable restores most recent external value per field");
  g_resetOnDisable = false;
  Entry::active.store(true);
  setMode(Mode::Off);

  g_qualityLodBias = 1.25f;
  g_qualityMaxLod = 1;
  Entry::UnityApi::mainThread = false;
  ch.Write({Mode::All, true}, true);
  Lod::HkNpcForceSetLod(&npcA, 3, nullptr);
  check(!Lod::Tick(ch, false, false) && npcA.lastLod == 3 && g_qualityMaxLod == 1,
        "worker thread never applies the override or consumes pending settings");
  Entry::UnityApi::mainThread = true;
  setMode(Mode::Off);
  const auto getter = Lod::state.fnQualityGetLodBias;
  Lod::state.fnQualityGetLodBias = nullptr;
  setMode(Mode::All);
  check(g_qualityLodBias == 1.25f && g_qualityMaxLod == 1,
        "missing getter prevents partial writes even during All");
  setMode(Mode::Off);
  Lod::state.fnQualityGetLodBias = getter;
  setMode(Mode::All);
  const auto beforeTrial = ch.Read();
  const auto beforeRevision = ch.revision.load();
  check(ch.BeginTest(), "F11 comparison freezes preferences");
  ch.Write({Mode::Off, false}, true);
  check(!Lod::Tick(ch, false, false) && ch.Effective() == beforeTrial && g_qualityMaxLod == 0 &&
        modelA.lastLod == 0, "no LOD change before F11 visibility is committed");
  const auto beforeHide = g_disableAllCalls;
  check(Lod::Tick(ch, false, true) && ch.View()->appliedMode == Mode::Off &&
        !ch.View()->appliedKeepFarClothFace && npcUpdates(0) && g_disableAllCalls == beforeHide + 1 &&
        g_qualityLodBias == 1.25f && g_qualityMaxLod == 1 && modelA.lastLod == 2 &&
        crowdCompA.lastLod == 2 && lodGroupA.lastLod == -1,
        "F11 hidden releases global quality, models, crowd, LODGroup and cloth/face assistance");
  const auto callsHidden = modelA.lodCalls;
  check(!Lod::Tick(ch, false, true) && modelA.lodCalls == callsHidden && ch.TestUnchanged() &&
        ch.Read() == beforeTrial && ch.Effective() == beforeTrial, "hidden frames are idle and keep preferences");
  check(Lod::Tick(ch, false, false) && ch.View()->appliedMode == Mode::All &&
        g_qualityMaxLod == 0 && modelA.lastLod == 0 && npcUpdates(1),
        "F11 restore reapplies global LOD without editing the channel");
  ch.EndTest();
  check(ch.revision.load() == beforeRevision && ch.Read() == beforeTrial, "F11 leaves no saved LOD change");
  {
    setMode(Mode::Character);
    check(!g_artTagBiases.empty() && Lod::Tick(ch, false, true) && g_artTagBiases.empty() &&
          modelA.lastLod == 2, "manual F11 restores native character tags and model request");
    Lod::HkModelForceSetLod(&modelA, 4, nullptr);
    Lod::HkRegisterArtTagLODBias(g_current, nullptr);
    check(modelA.lastLod == 4 && g_artTagBiases.empty(), "native LOD changes pass through while hidden");
    Entry::active.store(false);
    Lod::Tick(ch, false, true);
    Entry::active.store(true);
    Lod::Tick(ch, false, true);
    check(ch.View()->appliedMode == Mode::Off && modelA.lastLod == 4,
          "host re-enable cannot bypass F11");
    check(Lod::Tick(ch, false, false) && !g_artTagBiases.empty() && modelA.lastLod == 0,
          "manual F11 restore reapplies character-only mode");
    check(Lod::Tick(ch, false, true) && modelA.lastLod == 4, "new native request survives the next F11 cycle");
    ch.Write({Mode::All, false}, false);
    Lod::Tick(ch, false, true);
    check(g_qualityMaxLod == 1 && ch.View()->appliedMode == Mode::Off && modelA.lastLod == 4,
          "settings reload while hidden does not reactivate LOD");
    g_qualityLodBias = 2.75f;
    check(Lod::Tick(ch, false, false) && ch.View()->appliedMode == Mode::All &&
          !ch.View()->appliedKeepFarClothFace && modelA.lastLod == 0,
          "showing Mods uses current preferences, not a stale pre-hide copy");
    setMode(Mode::Off);
    check(g_qualityLodBias == 2.75f && modelA.lastLod == 4, "native quality edited during F11 is preserved");
    const auto enables = g_enableAllCalls;
    Lod::Tick(ch, false, true);
    Lod::Tick(ch, false, false);
    check(g_enableAllCalls == enables && ch.View()->appliedMode == Mode::Off && modelA.lastLod == 4,
          "initially native mode stays native across F11");
    g_qualityLodBias = 1.25f;
    Lod::HkModelForceSetLod(&modelA, 2, nullptr);
    setMode(Mode::All);
  }
  Entry::active.store(false);
  Lod::Tick(ch, false, false);
  check(g_qualityLodBias == 1.25f && g_qualityMaxLod == 1 && modelA.lastLod == 2 &&
        ch.View()->appliedMode == Mode::Off, "plugin disable releases without shutdown");
  Lod::HkCrowdCompForceSetLod(&crowdCompA, 3, nullptr);
  check(crowdCompA.lastLod == 3 && !Lod::Tick(ch, false, false), "disabled frame remains native");
  Entry::active.store(true);
  Lod::Tick(ch, false, false);
  check(g_qualityMaxLod == 0 && modelA.lastLod == 0 && crowdCompA.lastLod == 0,
        "re-enable without new channel revision reapplies requested mode");
  setMode(Mode::Character);
  check(g_qualityLodBias == 1.25f && g_qualityMaxLod == 1 && modelA.lastLod == 0,
        "All to Character releases only global quality");
  setMode(Mode::Off);
  check(crowdCompA.lastLod == 3, "honor later native request during disabled interval");

  {
    namespace Stage = Entry::RuntimeStage;
    const auto k = reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel);
    FakeManaged avatar{k}, crowd{k}, other{k};
    Stage::originalNpcAvatarStart = [](void* av, void*, void* request) {
      Lod::HkNpcSetUpLodCfg(av, nullptr);
      if (request) Lod::HkNpcForceSetLod(av, 2, nullptr);
    };
    Stage::originalNpcAvatarReset = [](void* av, void* cr) {
      static_cast<FakeManaged*>(av)->lastLod = -1;  // game silently restores automatic selection
      if (cr) {
        Lod::HkCrowdCompForceSetLod(cr, -1, nullptr);
        Lod::HkNpcForceSetLod(av, -1, nullptr);
        Lod::HkNpcSetUpLodCfg(av, nullptr);
      }
    };
    Lod::HkNpcForceSetLod(&avatar, 3, nullptr);
    Stage::NpcAvatarStartHook(&avatar, &crowd, nullptr);
    setMode(Mode::Character);
    setMode(Mode::Off);
    check(avatar.lastLod == 3, "first StartNPC retains a pre-start request");
    setMode(Mode::All);
    Stage::rootGo = &avatar;
    auto& primary = Stage::slots[0];
    auto& mirror = primary.mirrorInstances[&avatar];
    mirror = std::make_unique<Stage::SlotInstance>();
    primary.npcLodAvatar = mirror->npcLodAvatar = Entry::UnityApi::Ref::Make(&avatar, true);
    primary.npcLodCrowd = mirror->npcLodCrowd = Entry::UnityApi::Ref::Make(&crowd, true);
    Stage::liveWorldNpcRoots[&avatar] = {primary.npcLodAvatar, primary.npcLodCrowd};
    Stage::NpcAvatarResetHook(&avatar, nullptr);
    check(!primary.npcLodAvatar.Get() && !mirror->npcLodCrowd.Get() && Stage::liveWorldNpcRoots.empty(),
          "Reset releases primary and mirror ownership");
    Stage::NpcAvatarStartHook(&avatar, &crowd, nullptr);
    setMode(Mode::Off);
    check(avatar.lastLod == -1, "same managed identity after silent Reset does not restore old request 3");
    setMode(Mode::Character);
    Stage::NpcAvatarResetHook(&avatar, &crowd);
    check(avatar.lastLod == -1 && crowd.lastLod == -1 &&
          !Lod::state.avatars.entries.count(&avatar) && !Lod::state.crowds.entries.count(&crowd),
          "rootless Reset passes through native writes and does not rediscover retiring pair");
    Stage::NpcAvatarStartHook(&avatar, &crowd, &avatar);
    Lod::HkNpcSetUpLodCfg(&avatar, nullptr);
    setMode(Mode::Off);
    check(avatar.lastLod == 2, "new request inside native StartNPC survives configuration refresh");
    Stage::NpcAvatarStartHook(&avatar, &crowd, nullptr);
    setMode(Mode::All);
    setMode(Mode::Off);
    check(avatar.lastLod == -1, "repeated StartNPC is a boundary when Reset was missed");
    Stage::NpcAvatarStartHook(&other, &crowd, nullptr);
    Stage::liveWorldNpcRoots[&avatar] = {Entry::UnityApi::Ref::Make(&other,true),Entry::UnityApi::Ref::Make(&crowd,true)};
    Lod::HkCrowdCompForceSetLod(&crowd, 3, nullptr);
    setMode(Mode::Character);
    Stage::NpcAvatarResetHook(&avatar, nullptr);
    setMode(Mode::Off);
    check(crowd.lastLod == 3 && Stage::liveWorldNpcRoots.count(&avatar),
          "late Reset preserves replacement root and rebound crowd");
    Stage::NpcAvatarResetHook(&other, nullptr);
    Stage::rootGo = nullptr;
    Stage::slots.clear();
  }

  {
    namespace S = Entry::RuntimeStage;
    using Entry::UnityApi::Ref;
    const auto k = reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel);
    FakeManaged a{k}, c{k};
    ++g_gen[&a]; ++g_gen[&c];
    S::api = {Lod::state.miNpcForceSetLod, Lod::state.miCrowdCompForceSetLod};
    S::liveWorldNpcRoots[&a] = {Ref::Make(&a,true),Ref::Make(&c,true)};
    setMode(Mode::Off);
    Lod::HkNpcForceSetLod(&a, 2, nullptr);
    Lod::HkCrowdCompForceSetLod(&c, 1, nullptr);
    S::NpcLodTakeoverGuard guard;
    guard.Acquire(&a);
    check(a.lastLod == 0 && c.lastLod == 0, "Stage acquires avatar and crowd");
    guard.Rollback();
    check(a.lastLod == 2 && c.lastLod == 1, "Stage rollback restores native requests, not automatic LOD");
    guard.Acquire(&a);
    S::SlotInstance slot;
    guard.CommitTo(slot);
    Lod::HkNpcForceSetLod(&a, 3, nullptr);
    S::NpcLodTakeoverGuard mirror;
    mirror.Acquire(&a);
    mirror.Rollback();
    check(a.lastLod == 0 && c.lastLod == 0, "mirror rollback keeps the primary Stage lock");
    setMode(Mode::All);
    Lod::HkCrowdCompForceSetLod(&c, 2, nullptr);
    setMode(Mode::Off);
    check(a.lastLod == 0 && c.lastLod == 0, "global unlock cannot drop a Stage lock");
    setMode(Mode::All);
    slot.ReleaseNpcLodLock();
    check(a.lastLod == 0 && c.lastLod == 0, "Stage release waits for global unlock");
    Lod::Tick(ch, false, true);
    check(a.lastLod == 3 && c.lastLod == 2, "F11 restores latest game requests after Stage yields");
    Lod::Tick(ch, false, false);
    check(a.lastLod == 0 && c.lastLod == 0, "F11 reapplies preferred LOD");
    setMode(Mode::Off);
    S::liveWorldNpcRoots.erase(&a);
    ++g_gen[&a]; ++g_gen[&c];
  }

  FakeManaged owner{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
  Lod::HkNpcForceSetLod(&owner, 0, nullptr);
  setMode(Mode::Character);
  setMode(Mode::Off);
  check(owner.lastLod == 0, "keep an existing external lock");
  Entry::RuntimeStage::owner = &owner;
  setMode(Mode::Character);
  Lod::HkNpcForceSetLod(&owner, 2, nullptr);
  setMode(Mode::Off);
  check(owner.lastLod == 0, "independent Stage owner has priority over native downgrade");
  setMode(Mode::All);
  Lod::HkNpcForceSetLod(&owner, -1, nullptr);
  Entry::RuntimeStage::owner = nullptr;
  setMode(Mode::Off);
  check(owner.lastLod == -1, "Stage release during All is not resurrected");

  setMode(Mode::Character);
  FakeManaged noHandle{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
  Entry::UnityApi::Ref::fail = true;
  Lod::HkModelOnLoaded(&noHandle, nullptr);
  Lod::HkModelForceSetLod(&noHandle, 4, nullptr);
  Entry::UnityApi::Ref::fail = false;
  check(noHandle.lodCalls == 1 && noHandle.lastLod == 4,
        "weak handle failure allows the native call unchanged");
  std::vector<FakeManaged> extra(257);
  for (auto& o : extra) {
    o.klassPtr = reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel);
    Lod::HkModelOnLoaded(&o, nullptr);
  }
  int locked = 0;
  for (const auto& o : extra) locked += o.lastLod == 0;
  ++g_gen[&modelA];
  Lod::HkModelOnLoaded(&modelA, nullptr);
  lodGroupA.live = false;
  const int destroyedCalls = lodGroupA.lodCalls;
  setMode(Mode::Off);
  int restored = 0;
  for (const auto& o : extra) restored += o.lastLod == -1;
  check(locked == 257 && restored == 257, "no live eviction beyond 256 models");
  check(modelA.lastLod == -1 && lodGroupA.lodCalls == destroyedCalls,
        "address reuse discards old requests and destroyed Unity objects are skipped");
  Lod::HkModelForceSetLod(&modelA, 2, nullptr);

  g_current = nullptr;
  const auto enabled = g_enableAllCalls, disabled = g_disableAllCalls;
  setMode(Mode::All);
  check(g_enableAllCalls == enabled, "no pipeline writes before creation");
  g_current = &g_pipeline;
  Lod::HkCheckGlobalSetting(g_current, nullptr);
  Lod::HkCheckGlobalSetting(g_current, nullptr);
  check(g_enableAllCalls == enabled + 1, "late pipeline enabled only once");
  ++g_gen[g_current];
  Lod::HkCheckGlobalSetting(g_current, nullptr);
  setMode(Mode::Off);
  check(g_enableAllCalls == enabled + 2 && g_disableAllCalls == disabled + 1,
        "recreated pipeline at same address has its own lifetime");
  const int beforeRegister = g_registerBiasCalls;
  setMode(Mode::Character);
  Lod::HkRegisterArtTagLODBias(g_current, nullptr);
  check(g_registerBiasCalls == beforeRegister + 1 && g_artTagBiases.size() == 9,
        "native registration occurs once and character tags are reapplied");
  setMode(Mode::Off);

  // Persisted options must apply before ImGui or MiniHUD starts.
  {
    EiemForceLod::Channel saved;
    const auto ini = std::filesystem::path("test-startup-lod.ini");
    auto load = [&](const char* text) {
      std::ofstream(ini, std::ios::binary) << text;
      return EiemForceLod::LoadSavedOptions(ini, saved);
    };
    check(!load("[Other]\nForceLodMode=2\n[EFF][Ins]\nForceLodMode=1x\nForceLodClothFace=2\n"),
          "ignore invalid values and unrelated sections");
    check(load("[EFF][Ins]\r\nMiniHud=0\r\nForceLodMode=1\r\n[Other]\r\nForceLodMode=2\r\n"),
          "load saved mode without opening Ins");
    saved.SeedFromConfig({Mode::All, false});
    check(saved.Effective().mode==Mode::Character && !saved.Effective().keepFarClothFace,
          "a partial UI override must not pin the cloth option");
    load("[EFF][Ins]\nForceLodMode=0\nForceLodClothFace=1\n");
    saved.SeedFromConfig({Mode::All, false});
    check(saved.Effective().mode==Mode::Off && saved.Effective().keepFarClothFace,
          "saved explicit Off and cloth survive config reload");
    std::filesystem::remove(ini);
  }
  {
    setMode(Mode::Character);
    g_current=nullptr;
    Lod::Tick(ch,false,true);
    check(ch.View()->appliedMode==Mode::Character && !g_artTagBiases.empty(),
          "missing pipeline does not acknowledge F11 release");
    check(!Lod::Tick(ch,false,true),"no duplicate notifications while waiting for pipeline");
    const int before=g_registerBiasCalls;
    g_current=&g_pipeline;
    Lod::HkCheckGlobalSetting(g_current,nullptr);
    Lod::Tick(ch,false,true);
    Lod::Tick(ch,false,true);
    check(ch.View()->appliedMode==Mode::Off && g_artTagBiases.empty() && g_registerBiasCalls==before+1,
          "same pipeline restores character tags once after F11");
    g_qualityLodBias=2.75f;g_qualityMaxLod=2;g_resetOnDisable=true;
    setMode(Mode::All);
    const int oldDisable=g_disableAllCalls;
    g_current=nullptr;
    Lod::Tick(ch,false,true);
    g_current=&g_pipeline;
    Lod::Tick(ch,false,true);
    Lod::Tick(ch,false,true);
    check(g_disableAllCalls==oldDisable+1 && g_qualityLodBias==2.75f && g_qualityMaxLod==2 &&
          ch.View()->appliedMode==Mode::Off,"deferred All release preserves quality even without callbacks");
    g_resetOnDisable=false;
    setMode(Mode::All);
    g_current=nullptr;
    Lod::Tick(ch,false,true);
    g_current=&g_pipeline;
    ++g_gen[g_current];
    Lod::Tick(ch,false,true);
    check(g_disableAllCalls==oldDisable+1 && ch.View()->appliedMode==Mode::Off,
          "recycled address cannot inherit a pending pipeline release");
    setMode(Mode::Off);
    g_qualityLodBias=1.25f;g_qualityMaxLod=1;
  }

  // 6. Shutdown restores active Force LOD0 cleanly
  ch.Write({EiemForceLod::Mode::All, true}, true);
  Entry::EntryForceLod::Tick(ch, false, false);
  check(modelA.lastLod == 0 && g_qualityMaxLod == 0, "re-enabled All before shutdown");
  Entry::EntryForceLod::Tick(ch, true, false);
  check(modelA.lastLod == 2 && g_qualityMaxLod == 1 && g_qualityLodBias == 1.25f,
        "shutdown cleanly restores native LOD and QualitySettings");

  return failures ? 1 : 0;
}
'''.replace('// INSERT_LOD_RECONCILE', reconcile).replace('// NPC_CALLBACKS', guard + walk + lifecycle).replace('// SLOT_RELEASE', release)


def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output(
        [vswhere, "-latest", "-products", "*", "-requires",
         "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
         "-property", "installationPath"],
        text=True,
    ).strip()
    vcvars = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    with TemporaryDirectory() as tmp:
        path = Path(tmp)
        (path / "check.cpp").write_text(program(), encoding="utf8")
        cmd = (
            f'call "{vcvars}" >nul && cl /nologo /utf-8 /EHsc /std:c++17 /MT /W4 '
            f'/I"{ROOT / "src"}" check.cpp /Fecheck.exe'
        )
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        subprocess.run([path / "check.exe"], cwd=tmp, check=True)
        for scenario in ("signed", "enum", "offshutdown", "notags", "nosetter", "norestore"):
            subprocess.run([path / "check.exe", scenario], cwd=tmp, check=True)
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
