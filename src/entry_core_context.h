#pragma once
// Shared core context contract for IL2CPP runtime TUs (TU5-TU8).
// Defines ZERO ImGui, Lua, D3D11, WIC, ACL/RTM, or WASAPI/MF implementations.
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#if !defined(EIEM_FORMAT3_RUNTIME)
#define EIEM_FORMAT3_RUNTIME 1
#endif
#if !defined(EIEM_DIAGNOSTICS) && !defined(EIEM_MESH_TARGET_PROBE)
#ifndef EIEM_DEMAND_LOADING_PROBE
#define EIEM_DEMAND_LOADING_PROBE 1
#endif
#ifndef EIEM_DEMAND_NATIVE_ACCEPTANCE
#define EIEM_DEMAND_NATIVE_ACCEPTANCE 1
#endif
#endif

#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "il2cpp_api.h"
#include "eiem_resource_directory.h"
#include "eiem_load_performance.h"
#include "eiem_entry_settings.h"
#include "eiem_shortcut_input.h"
#include "eiem_anim_timeline_engine.h"
#include "eiem_renderer_compositor_core.h"
#include "eiem_control_panel.h"
#include "eiem_control_panel_thread.h"
#include "eiem_entry_preferences.h"
#include "eiem_shape_snapshot.h"
#include "eiem_runtime_shape_identity.h"
#include "eiem_material_switch_plan.h"
#include "eiem_mod_key_settings.h"
#include "eiem_camera_fade_core.h"
#include "eiem_audio_engine.h"
#include "eiem_model_pool_discard.h"
#include "eiem_render_assembly_description.h"
#include "eiem_capture_skin_palette.h"
#include "eiem_author_transform_hierarchy.h"
#include "eiem_physics_component_identity.h"
#include "eiem_input_span_view.h"
#include "eiem_character_mods.h"
#include "eiem_composed_package.h"
#include "eiem_rig_profile.h"

namespace Entry {
using namespace EiemDirectory;

extern std::filesystem::path gameDirectory, sessionDirectory;
extern std::atomic_bool active, reload;
extern std::atomic<unsigned> toggleModsRequests;
extern std::atomic<uint64_t> reloadClock;
extern std::atomic<unsigned> generation;
extern EiemEntrySettings settings;
extern std::shared_ptr<const std::vector<Package>> published;
extern HANDLE queueEvent;
extern std::set<void*> installed;

#if defined(EIEM_SPLIT_TU_BUILD)
#define EIEM_SPLIT_TU_INLINE
#else
#define EIEM_SPLIT_TU_INLINE inline
#endif

enum class ReleaseKind : uint8_t {
  PartRelease,       // BaseModelViewPart.ReleaseModel / OnDestroy
  UIUnload,          // UIModelLoader.UnloadModel / Dispose
  HelperRelease,     // EntityRenderHelper.OnRelease / root change
  StageDespawn,      // RuntimeStage::SafeDestroySpawnedObject
  ReloadRetire,      // DemandGenerationReload::RetireOwnerBindings
  ProvisionalRetire, // UIComplete staged candidate
  DeadKeyPrune,      // PruneExpiredCaches: raw map key whose Unity object is already destroyed/GC-collected (NEVER dereference!)
};
#define EIEM_ENTRY_RELEASE_KIND_DEFINED 1

size_t NotifyOwnerReleasing(void* root, ReleaseKind kind) noexcept;
bool CopyRaw(const void* input, void* output, size_t bytes);
bool ArrayLength(void* array, size_t* length);
std::string String(void* input);
void* Exact(void* klass, const char* name, std::initializer_list<const char*> arguments,
            const char* result, bool isStatic);
void* Address(void* method);
bool InstallAddress(void* address, const char* name, void* detour, void** original);
bool Install(void* klass, const char* name, std::initializer_list<const char*> args,
             const char* result, bool isStatic, void* detour, void** original);
void CommitPendingReload();
std::vector<std::filesystem::path> DiscoverModRoots(bool allowModJunctions);
std::vector<std::filesystem::path> DiscoverModRoots();

template <class F>
inline void Observe(F f) noexcept {
  try {
    f();
  } catch (const std::exception& e) {
    Log("[ENTRY-OBSERVER] rejected reason=%s", e.what());
  } catch (...) {
    Log("[ENTRY-OBSERVER] rejected unknown C++ exception");
  }
}
#define EIEM_ENTRY_OBSERVE_DEFINED 1
}  // namespace Entry

#include "eiem_entry_unity_api.h"
#include "eiem_entry_prefab_owner_registry.h"
