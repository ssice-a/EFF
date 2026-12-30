"""Exercise the real EFF Force LOD0 runtime service with in-memory IL2CPP doubles (MSVC)."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def program():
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
#include <stdexcept>
#include <string>
#include <vector>

void Log(const char*, ...) {}

struct MInfo {
  void* mp;
  const char* name;
  unsigned paramCount;
  bool isStatic;
};

struct FakeField {
  const char* name;
  int32_t value;
};

struct FakeClass {
  std::string ns, name;
  FakeClass* parent = nullptr;
  std::vector<MInfo*> methods;
  std::vector<FakeField> fields;
};

static std::deque<FakeClass> g_classes;
static std::deque<MInfo> g_methods;

void* il2cpp_class_get_methods(void* k, void** iter) {
  auto* c = static_cast<FakeClass*>(k);
  size_t idx = reinterpret_cast<uintptr_t>(*iter);
  if (idx >= c->methods.size()) return nullptr;
  *iter = reinterpret_cast<void*>(idx + 1);
  return c->methods[idx];
}
const char* il2cpp_method_get_name(void* m) { return static_cast<MInfo*>(m)->name; }
uint32_t il2cpp_method_get_param_count(void* m) { return static_cast<MInfo*>(m)->paramCount; }
uint32_t il2cpp_method_get_flags(void* m, uint32_t*) { return static_cast<MInfo*>(m)->isStatic ? 0x10u : 0u; }
void* il2cpp_class_get_parent(void* k) { return static_cast<FakeClass*>(k)->parent; }
void* il2cpp_class_get_fields(void* k, void** iter) {
  auto* c = static_cast<FakeClass*>(k);
  size_t idx = reinterpret_cast<uintptr_t>(*iter);
  if (idx >= c->fields.size()) return nullptr;
  *iter = reinterpret_cast<void*>(idx + 1);
  return &c->fields[idx];
}
const char* il2cpp_field_get_name(void* f) { return static_cast<FakeField*>(f)->name; }
void il2cpp_field_static_get_value(void* f, void* out) {
  *static_cast<int32_t*>(out) = static_cast<FakeField*>(f)->value;
}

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

namespace UnityApi {
struct Ref {
  std::shared_ptr<int> handle;
  void* ptr = nullptr;
  int gen = 0;
  static inline bool weakHandle = true;
  void* Get() const { return (ptr && g_gen[ptr] == gen) ? ptr : nullptr; }
  static Ref Make(void* p, bool) {
    Ref r;
    if (!p) return r;
    r.handle = std::make_shared<int>(1);
    r.ptr = p;
    r.gen = g_gen[p];
    return r;
  }
};
inline bool OnMainThreadFast() noexcept { return true; }
inline bool Alive(void* p) { return p && static_cast<FakeManaged*>(p)->live; }
}  // namespace UnityApi
}  // namespace Entry

// Fake game functions
static FakeManaged g_pipeline{reinterpret_cast<uintptr_t>(&g_fakeKlassSentinel)};
static int g_enableAllCalls = 0;
static int g_disableAllCalls = 0;
static int g_registerBiasCalls = 0;
static float g_parentBias = 1.0f;
static std::map<int32_t, float> g_artTagBiases;
static float g_qualityLodBias = 1.25f;
static int32_t g_qualityMaxLod = 1;

static void* GameGetCurrentPipeline(const void*) { return &g_pipeline; }
static void GameEnableForceLOD0(void*, const void*) { ++g_enableAllCalls; }
static void GameDisableForceLOD0(void*, const void*) { ++g_disableAllCalls; }
static void GameRegisterArtTagLODBias(void*, const void*) {
  ++g_registerBiasCalls;
  g_artTagBiases.clear();
  g_parentBias = 1.0f;
}
static uint8_t GameCheckGloablSetting(void*, const void*) { return 1; }
static void GameSetArtTagLODBias(int32_t tag, float bias, const void*) { g_artTagBiases[tag] = bias; }
static void GameSetParentLODBias(float bias, const void*) { g_parentBias = bias; }
static float GameQualityGetLodBias(const void*) { return g_qualityLodBias; }
static void GameQualitySetLodBias(float v, const void*) { g_qualityLodBias = v; }
static int32_t GameQualityGetMaxLod(const void*) { return g_qualityMaxLod; }
static void GameQualitySetMaxLod(int32_t v, const void*) { g_qualityMaxLod = v; }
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
  return static_cast<FakeManaged*>(self)->isLoaded ? 1 : 0;
}
static uint8_t GameCanUpdateCloth(void*, const void*) { return 0; }
static uint8_t GameCanUpdateFace(void*, const void*) { return 0; }

#include "eiem_entry_force_lod.h"

static FakeClass& AddClass(const char* ns, const char* name) {
  g_classes.push_back({ns, name, nullptr, {}, {}});
  return g_classes.back();
}
static void AddMethod(FakeClass& cls, const char* name, unsigned argc, bool isStatic, void* fn) {
  g_methods.push_back({fn, name, argc, isStatic});
  cls.methods.push_back(&g_methods.back());
}

int main() {
  int failures = 0;
  auto check = [&](bool ok, const char* label) {
    if (!ok) ++failures;
    std::cout << (ok ? "PASS " : "FAIL ") << label << "\n";
  };

  // Pure parsing checks
  EiemForceLod::Mode parsed = EiemForceLod::Mode::Off;
  check(EiemForceLod::ParseMode("off", parsed) && parsed == EiemForceLod::Mode::Off, "parse off");
  check(EiemForceLod::ParseMode("character", parsed) && parsed == EiemForceLod::Mode::Character, "parse character");
  check(EiemForceLod::ParseMode("ALL", parsed) && parsed == EiemForceLod::Mode::All, "parse all");
  check(!EiemForceLod::ParseMode("invalid", parsed), "reject invalid mode");

  // Build synthetic IL2CPP class graph
  auto& lodGroupCls = AddClass("UnityEngine", "LODGroup");
  AddMethod(lodGroupCls, "ForceLOD", 1, false, reinterpret_cast<void*>(&GameLodGroupForceLOD));

  auto& qualityCls = AddClass("UnityEngine", "QualitySettings");
  AddMethod(qualityCls, "get_lodBias", 0, true, reinterpret_cast<void*>(&GameQualityGetLodBias));
  AddMethod(qualityCls, "set_lodBias", 1, true, reinterpret_cast<void*>(&GameQualitySetLodBias));
  AddMethod(qualityCls, "get_maximumLODLevel", 0, true, reinterpret_cast<void*>(&GameQualityGetMaxLod));
  AddMethod(qualityCls, "set_maximumLODLevel", 1, true, reinterpret_cast<void*>(&GameQualitySetMaxLod));

  auto& cullCls = AddClass("UnityEngine.HyperGryph", "HGCullingSystem");
  AddMethod(cullCls, "SetArtTagLODBias", 2, true, reinterpret_cast<void*>(&GameSetArtTagLODBias));
  AddMethod(cullCls, "set_parentLODBias", 1, true, reinterpret_cast<void*>(&GameSetParentLODBias));

  auto& pipeCls = AddClass("HG.Rendering.Runtime", "HGRenderPipeline");
  AddMethod(pipeCls, "get_currentPipeline", 0, true, reinterpret_cast<void*>(&GameGetCurrentPipeline));
  AddMethod(pipeCls, "EnableForceLOD0", 0, false, reinterpret_cast<void*>(&GameEnableForceLOD0));
  AddMethod(pipeCls, "DisableForceLOD0", 0, false, reinterpret_cast<void*>(&GameDisableForceLOD0));
  AddMethod(pipeCls, "RegisterArtTagLODBias", 0, false, reinterpret_cast<void*>(&GameRegisterArtTagLODBias));
  AddMethod(pipeCls, "CheckGloablSetting", 0, false, reinterpret_cast<void*>(&GameCheckGloablSetting));

  auto& artTagsCls = AddClass("HG.Rendering.Runtime", "ArtTags");
  artTagsCls.fields = {{"Character", 9}, {"NPC", 12}, {"Weapon", 13}, {"Terrain", 2}};

  auto& modelCls = AddClass("Beyond.Gameplay.View", "BaseModelComponent");
  AddMethod(modelCls, "OnModelLoaded", 0, false, reinterpret_cast<void*>(&GameModelOnLoaded));
  AddMethod(modelCls, "ForceSetLod", 1, false, reinterpret_cast<void*>(&GameModelForceSetLod));

  auto& partCls = AddClass("Beyond.Gameplay.View", "BaseModelViewPart");
  AddMethod(partCls, "_RecoverRenderVisibility", 0, false, reinterpret_cast<void*>(&GamePartRecoverVis));
  AddMethod(partCls, "ForceSetLod", 1, false, reinterpret_cast<void*>(&GamePartForceSetLod));

  auto& npcCls = AddClass("Beyond.NPC.Avatar", "NPCAvatar");
  AddMethod(npcCls, "SetUpLodConfig", 0, false, reinterpret_cast<void*>(&GameNpcSetUpLodCfg));
  AddMethod(npcCls, "SyncLodSetting", 1, false, reinterpret_cast<void*>(&GameNpcSyncLodSetting));
  AddMethod(npcCls, "ForceSetLod", 1, false, reinterpret_cast<void*>(&GameNpcForceSetLod));

  auto& crowdCompCls = AddClass("Beyond.NPC", "NPCCrowdEntityComponent");
  AddMethod(crowdCompCls, "ForceSetLod", 1, false, reinterpret_cast<void*>(&GameCrowdCompForceSetLod));

  auto& crowdLodCls = AddClass("Beyond.NPC.Lod", "NPCCrowdLOD");
  AddMethod(crowdLodCls, "get_isCulled", 0, false, reinterpret_cast<void*>(&GameNpcLodGetIsCulled));
  AddMethod(crowdLodCls, "get_isLoadedModel", 0, false, reinterpret_cast<void*>(&GameNpcLodGetIsLoaded));
  AddMethod(crowdLodCls, "CanUpdateBeyondCloth", 0, false, reinterpret_cast<void*>(&GameCanUpdateCloth));
  AddMethod(crowdLodCls, "CanUpdateFace", 0, false, reinterpret_cast<void*>(&GameCanUpdateFace));

  Entry::EntryForceLod::InstallOptional(nullptr, 0);
  check(Entry::EntryForceLod::state.hooksArmed.load() && Entry::EntryForceLod::state.hooksCount.load() == 12,
        "all 12 optional hooks armed");
  check(Entry::EntryForceLod::state.charArtTagCount == 3, "character ArtTags resolved dynamically");

  // 1. Default Off: zero-touch fast path
  EiemForceLod::Channel ch;
  Entry::EntryForceLod::Tick(ch, false);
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
        "zero-touch fast path when Off");
  check(Entry::EntryForceLod::HkCanUpdateCloth(&crowdLodA, nullptr) == 0 &&
        Entry::EntryForceLod::HkCanUpdateFace(&crowdLodA, nullptr) == 0,
        "cloth/face untouched when Off");

  // 2. Switch to Character mode -> immediate 1-frame refresh of tracked models/parts/NPCs + character ArtTags only
  ch.Write({EiemForceLod::Mode::Character, true}, true);
  Entry::EntryForceLod::Tick(ch, false);
  check(modelA.lastLod == 0 && partA.lastLod == 0 && npcA.lastLod == 0, "live models/parts/NPCs locked to LOD0");
  check(g_artTagBiases.size() == 3 && g_artTagBiases[9] == 100000.0f && g_artTagBiases.count(2) == 0,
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
  Entry::EntryForceLod::Tick(ch, false);
  check(Entry::EntryForceLod::HkCanUpdateCloth(&crowdLodA, nullptr) == 0 &&
        Entry::EntryForceLod::HkCanUpdateFace(&crowdLodA, nullptr) == 0,
        "keepFarClothFace=false disables cloth/face keepalive");

  // Game re-registers ArtTag biases -> hook re-applies our bias automatically
  Entry::EntryForceLod::HkRegisterArtTagLODBias(&g_pipeline, nullptr);
  check(g_artTagBiases.size() == 3 && g_artTagBiases[12] == 100000.0f,
        "RegisterArtTagLODBias re-applies Character bias");

  // 3. Switch to All Scene mode -> calls EnableForceLOD0 + saves/overrides QualitySettings
  ch.Write({EiemForceLod::Mode::All, true}, true);
  Entry::EntryForceLod::Tick(ch, false);
  check(g_enableAllCalls == 1 && g_qualityMaxLod == 0 && g_qualityLodBias == 10000.0f,
        "All mode enables pipeline ForceLOD0 and QualitySettings");

  // GC collects partA before switching Off -> must skip dead weak ref safely
  ++g_gen[&partA];
  const int partCallsBeforeOff = partA.lodCalls;

  // 4. Switch back to Off -> restores QualitySettings + native ArtTags + releases live models to -1
  ch.Write({EiemForceLod::Mode::Off, true}, true);
  Entry::EntryForceLod::Tick(ch, false);
  check(g_qualityLodBias == 1.25f && g_qualityMaxLod == 1 && g_artTagBiases.empty(),
        "Off restores saved QualitySettings and native ArtTag biases");
  check(modelA.lastLod == -1 && npcA.lastLod == -1 && partA.lodCalls == partCallsBeforeOff,
        "Off releases live models to -1 and skips GC-collected weak refs");

  // 5. SeedFromConfig respects UI override
  EiemForceLod::Channel cfgCh;
  cfgCh.SeedFromConfig({EiemForceLod::Mode::Character, false});
  check(cfgCh.Read().mode == EiemForceLod::Mode::Character && !cfgCh.Read().keepFarClothFace,
        "SeedFromConfig applies eff.ini defaults before UI override");
  cfgCh.Write({EiemForceLod::Mode::All, true}, true);
  cfgCh.SeedFromConfig({EiemForceLod::Mode::Off, false});
  check(cfgCh.Read().mode == EiemForceLod::Mode::All && cfgCh.Read().keepFarClothFace,
        "SeedFromConfig never clobbers explicit Ins UI selection");

  // 6. Shutdown restores active Force LOD0 cleanly
  ch.Write({EiemForceLod::Mode::All, true}, true);
  Entry::EntryForceLod::Tick(ch, false);
  check(modelA.lastLod == 0 && g_qualityMaxLod == 0, "re-enabled All before shutdown");
  Entry::EntryForceLod::Tick(ch, true);
  check(modelA.lastLod == -1 && g_qualityMaxLod == 1 && g_qualityLodBias == 1.25f,
        "shutdown cleanly restores native LOD and QualitySettings");

  return failures ? 1 : 0;
}
'''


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
        return subprocess.call([path / "check.exe"], cwd=tmp)


if __name__ == "__main__":
    raise SystemExit(main())
