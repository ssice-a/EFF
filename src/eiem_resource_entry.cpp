#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX
#if !defined(EIEM_FORMAT3_RUNTIME)
#error The game DLL supports Format 3 Mods only. Legacy conversion belongs to Mod Manager.
#endif
#if !defined(EIEM_DIAGNOSTICS) && !defined(EIEM_MESH_TARGET_PROBE)
#define EIEM_DEMAND_LOADING_PROBE 1
#define EIEM_DEMAND_NATIVE_ACCEPTANCE 1
#endif
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <windows.h>

#include <atomic>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <mutex>
#include <set>
#include <string_view>

#include "eiem_mesh_input_builder.h"
#include "eiem_resource_directory.h"
#if defined(EIEM_MESH_TARGET_PROBE) || defined(EIEM_DEMAND_LOADING_PROBE)
#include "eiem_mesh_target_directory.h"
#endif
#if defined(EIEM_DEMAND_LOADING_PROBE)
#if defined(EIEM_DIAGNOSTICS) || defined(EIEM_MESH_TARGET_PROBE)
#error Demand loading probe must be isolated from other native loading probes.
#endif
#include "eiem_native_random_access.h"
#include "eiem_demand_request_registry.h"
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
#include "eiem_demand_mesh_preparation.h"
#include "eiem_demand_material_assembly.h"
#include "eiem_demand_material_build.h"
#include "eiem_demand_dependency_source.h"
#include "eiem_demand_shared_graph.h"
#include "eiem_demand_logical_asset_lookup.h"
#endif
#endif
#if defined(EIEM_CATALOG_SURVEY)
#include "legacy/eiem_static_resource_sources.h"
#include "probes/eiem_mounted_source_identity.h"
#endif
#if defined(EIEM_MESH_NATIVE_ACCEPTANCE)
#include <future>
#include <psapi.h>
#include "eiem_runtime_resource_payload.h"
#endif
#if defined(EIEM_PREFAB_ADAPTATION_PROBE) || defined(EIEM_MESH_NATIVE_ACCEPTANCE)
#include "eiem_runtime_author_directory.h"
#include "probes/eiem_prefab_bone_binding.h"
#endif
#include "il2cpp_api.h"
#include "eiem_load_performance.h"
#include "eiem_capture_skin_palette.h"
#include "eiem_entry_settings.h"
#include "eiem_shortcut_input.h"
#include "eiem_camera_fade_core.h"
#include "eiem_audio_engine.h"
#include "eiem_package_protocol.h"
#include "eiem_version.h"
#include "eiem_anim_timeline_engine.h"
#include "eiem_renderer_compositor_core.h"
#if defined(EIEM_SPLIT_TU_BUILD)
#include "entry_core_context.h"
#include "entry_demand_api.h"
#include "entry_surface_controls_api.h"
#include "entry_animation_api.h"
#include "entry_stage_api.h"
#else
#include "eiem_control_panel_win32.h"
#endif
#include "eiem_effect_relocation.h"
#include "eiem_native_generation_identity.h"
#if defined(EIEM_EFFECTS_DEBUG)
#include "probes/eiem_effect_debug_packet.h"
#endif
#if defined(EIEM_SHAPE_CAPTURE_GFXTRACE)
#include "../deps/renderdoc/renderdoc_app.h"
#endif
#define APPLEPIE_PLUGIN_IMPL
#include "applepie_mgr.h"
#if defined(EIEM_SCRIPT_BINDING_PROBE)
#include "../tools/diagnostics/script_binding_probe.h"
#endif

// Production base resources are replaced through serialized loading inputs. The
// separate Mesh-target acceptance build measures an uncompiled matching route.
// The optional shape path copies geometry for the capture consumer, through public
// Mesh bindings; it does not include retired base replacement/private fields.
namespace Entry {
using namespace EiemDirectory;
#if defined(EIEM_DEMAND_LOADING_PROBE)
namespace DemandLoadingProbe {
void ReadInstalledTargets();void Install(void**,size_t);
void BundleRequest(void*,uint64_t,const char*) noexcept;
void RememberListPool(void*,void*) noexcept;
void Dependencies(void*,uint64_t,void*,bool,bool) noexcept;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
std::shared_ptr<const std::vector<Package>> ReadInstalledPackages(const EiemGlobalConfig& config);
struct InstalledGeneration;
std::shared_ptr<const InstalledGeneration> PrepareInstalledGeneration(
    const std::shared_ptr<const std::vector<Package>>&);
std::shared_ptr<const InstalledGeneration> PrepareInstalledGeneration(unsigned textureMaxSize);
std::shared_ptr<const InstalledGeneration> CurrentInstalledGeneration();
std::shared_ptr<const std::vector<Package>> StandalonePackages(
    const std::shared_ptr<const InstalledGeneration>&);
std::set<std::string> DisabledAppearanceMods(
    const std::shared_ptr<const InstalledGeneration>&);
void PublishInstalledGeneration(std::shared_ptr<const InstalledGeneration>) noexcept;
bool SharedDependencies(void*,uint64_t,void*,bool,bool&) noexcept;
bool AppendSharedDependencies(void*,uint64_t,void*,bool,bool) noexcept;
bool DependenciesAndAppendShared(void*,uint64_t,void*,bool,bool,bool) noexcept;
void ForgetNativeDependencySelection(void*) noexcept;
bool SharedVfsLoad(uint64_t,uint32_t,bool,void*&) noexcept;
void Watchdog() noexcept;
void PumpSharedRetirements() noexcept;
void ObserveNativeMeshSource(void*,const std::string&,uint64_t = 0) noexcept;
bool HasObservedMeshTargets() noexcept;
bool IsProvenanceMissHash(uint64_t) noexcept;
bool HasActiveTargets() noexcept;
void FlushDeferredCaches(bool) noexcept;
bool MayBeTrackedClearKey(uint64_t) noexcept;
extern std::atomic<bool> sharedInputsEnabled;
std::set<EiemDirectory::Identity> ProvenNativeMeshIdentities(void*);
#endif
void Retire(void*,uint64_t) noexcept;
uint64_t BeginVfs(uint64_t) noexcept;uint64_t BeginHelper(void*,void*) noexcept;void EndHelper(uint64_t) noexcept;
uint64_t BeforeFile(void*,uint64_t,bool) noexcept;
bool SubmitCurrentHelper(uint32_t,bool,void*&) noexcept;
void Submitted(uint64_t,void*,bool) noexcept;void Completed(void*,void*) noexcept;
void UnsupportedInput(const char*) noexcept;void Report(int) noexcept;
}
#endif
#if defined(EIEM_MESH_TARGET_PROBE)
namespace MeshTargetProbe {
void* LoadedAsset(const EiemDirectory::Identity&,void*);
void ReadInstalledTargets();
void Dependencies(void*,uint64_t,void*,bool) noexcept;
void BundleCleared(void*,uint64_t) noexcept;
void ObserveHandle(void*,void*) noexcept;
void ObserveProxy(void*,uint64_t,void*) noexcept;
void BeforeClone(void*,const char*) noexcept;
void ConsumerList(void*,const char*) noexcept;
void Report(int) noexcept;
void Install(void**,size_t);
}
#if defined(EIEM_MESH_NATIVE_ACCEPTANCE)
namespace MeshNativeAcceptance {
void Matched(void*,void*,void*,const EiemMeshTargetDirectory::Target&,const std::string&);
void* Route(void*,const char*) noexcept;
void Consumer(void*,const char*) noexcept;
void Frame(int) noexcept;
void Install(void**,size_t);
}
#endif
#endif
static_assert(sizeof(void *) == 8,
              "Resource entry observers require Windows x64");
FILE *OpenLog(const std::filesystem::path &path, bool exclusive = false, bool append = false) {
  // Readers can follow flushed output. Competing writers must fail before
  // truncation, which would otherwise leave holes at our existing file offset.
  HANDLE handle = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE,
                              nullptr, exclusive ? CREATE_NEW : append ? OPEN_ALWAYS : CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle == INVALID_HANDLE_VALUE)
    return nullptr;
  int descriptor = _open_osfhandle((intptr_t)handle, _O_WRONLY | _O_BINARY | (append ? _O_APPEND : 0));
  if (descriptor < 0) {
    CloseHandle(handle);
    return nullptr;
  }
  auto file = _fdopen(descriptor, append ? "ab" : "wb");
  if (!file)
    _close(descriptor);
  else {
    setvbuf(file, nullptr, _IOFBF, 64 * 1024);
    if (append) _fseeki64(file, 0, SEEK_END);
  }
  return file;
}
struct ManagedAttachment {
  void *thread = nullptr;
  ManagedAttachment() = default;
  ManagedAttachment(const ManagedAttachment &) = delete;
  ManagedAttachment &operator=(const ManagedAttachment &) = delete;
  void Attach(void *domain) {
    if (thread)
      return;
    Require(domain && il2cpp_thread_attach && il2cpp_thread_detach,
            "managed thread lifetime exports unavailable");
    thread = il2cpp_thread_attach(domain);
    Require(thread != nullptr, "IL2CPP thread attachment failed");
  }
  void Detach() {
    if (!thread)
      return;
    auto attached = thread;
    thread = nullptr;
    il2cpp_thread_detach(attached);
  }
  ~ManagedAttachment() { Detach(); }
};
std::mutex logMutex;
FILE *logFile = nullptr;
FILE *logMirror = nullptr;
std::filesystem::path logCurrent, logPrevious;
HANDLE logWriterLock = INVALID_HANDLE_VALUE; // Owned for the process lifetime.
std::atomic<bool> runtimeLogging{false};
std::mutex logQueueMutex;
std::string logQueue, logBatch, logBuildLine;
size_t logDropped = 0;
std::atomic<bool> logQueueDirty{false};
std::atomic<bool> diagnosticLogDirty{false};
constexpr size_t logQueueLimit = 256 * 1024;
constexpr int64_t logFileLimit = 8 * 1024 * 1024;
constexpr ULONGLONG logFlushIntervalMs = 250;
ULONGLONG logFlushClock = 0; // Protected by logMutex.

void OpenRuntimeLog(const std::filesystem::path& plugin) {
  std::lock_guard<std::mutex> writer(logMutex);
  logCurrent = plugin / "eff_log.txt";
  logPrevious = plugin / "eff_log.previous.txt";
  logQueue.reserve(logQueueLimit);
  logBatch.reserve(logQueueLimit);
  // One writer owns both files even while the current file is being rotated.
  logWriterLock = CreateFileW((plugin / "eff_log.lock").c_str(), GENERIC_WRITE, 0,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (logWriterLock == INVALID_HANDLE_VALUE) {
    // Never abort EFF initialization just because another process (e.g. a lingering helper
    // or log viewer) holds eff_log.lock: fall back to a PID-isolated log file cleanly.
    wchar_t fallbackName[64]{};
    swprintf_s(fallbackName, L"eff_log.%lu.txt", GetCurrentProcessId());
    logCurrent = plugin / fallbackName;
    logPrevious.clear();
    logFile = OpenLog(logCurrent, false, false);
    if (!logFile) return;
    logFlushClock = GetTickCount64();
    runtimeLogging.store(true, std::memory_order_release);
    return;
  }
  WIN32_FILE_ATTRIBUTE_DATA prior{};
  const bool hasPrior = GetFileAttributesExW(logCurrent.c_str(), GetFileExInfoStandard, &prior) &&
                        (prior.nFileSizeHigh || prior.nFileSizeLow);
  const bool append = hasPrior &&
      !MoveFileExW(logCurrent.c_str(), logPrevious.c_str(), MOVEFILE_REPLACE_EXISTING);
  logFile = OpenLog(logCurrent, false, append);
  if (!logFile) return;
  logFlushClock = GetTickCount64();
  runtimeLogging.store(true, std::memory_order_release);
}

bool DetailLog(std::string_view format) {
  if (format.empty() || format.front() != '[') return false;
  const auto end = format.find(']');
  if (end == std::string_view::npos) return false;
  const auto tag = format.substr(1, end - 1);
  // These describe successful inner steps. Keep outcomes, routing failures,
  // and reload transitions visible at the default level.
  return tag == "ENTRY-HELPER" || tag == "CONTROL-RUNTIME-KEY" ||
         tag == "CONTROL-STATE-SAVED" || tag == "DEMAND-PROXY-LOAD" ||
         tag == "DEMAND-PROXY-LOAD-RETURN" || tag == "DEMAND-SHARED-OPERATION" ||
         tag == "DEMAND-SHARED-TREE-BEGIN" || tag == "DEMAND-SHARED-TREE-END" ||
         tag == "DEMAND-SHARED-TREE-RAW" || tag == "DEMAND-SHARED-SUBMIT" ||
         tag == "SHAPE-RUNTIME-BIND" || tag == "CONTROL-RUNTIME-VISIBILITY" ||
         tag == "BONE-RETARGET-ACTIVE" || tag == "MATERIAL-ANIMATION-STATE" ||
         tag == "MATERIAL-ANIMATION-VECTOR" || tag == "MATERIAL-ANIMATION-BIND";
}

bool ImmediateLog(std::string_view line) {
  if (line.empty() || line.front() != '[') return false;
  auto end=line.find(']');if(end==std::string_view::npos)return false;
  auto tag=line.substr(1,end-1);
  if(tag=="BUILD"||tag=="CONTROL-PANEL-REQUEST"||
     tag=="ENTRY-GENERATION"||tag=="ENTRY-HOOK-BATCH"||tag=="ENTRY-RELOAD"||
     tag=="DEMAND-F10-PREPARED"||tag=="DEMAND-F10-COMMIT"||tag=="DEMAND-F10-SETTLED")return true;
  if(tag=="CONTROL-PANEL-GRAPHICS"){
    return line.find("stage=ready")!=std::string_view::npos||
           line.find("stage=first-paint")!=std::string_view::npos||
           line.find("stage=first-present")!=std::string_view::npos||
           line.find("retryMs=")!=std::string_view::npos||
           line.find("fallback=")!=std::string_view::npos;
  }
  while(!tag.empty()) {
    auto separator=tag.find('-');auto part=tag.substr(0,separator);
    // Keep non-fatal GAP/WARNING diagnostics on the async 250ms background queue so
    // burst diagnostics never block Unity's main thread with synchronous fflush()!
    if(part=="FATAL"||part=="CRASH"||part=="WATCHDOG")return true;
    if(separator==std::string_view::npos)break;
    tag.remove_prefix(separator+1);
  }
  return false;
}
void WriteLogBatch(std::string_view critical = {}, bool force = false, bool build = false) {
  if (!force && critical.empty() && !logQueueDirty.load(std::memory_order_acquire)) return;
  std::lock_guard<std::mutex> writer(logMutex);
  const auto now = GetTickCount64();
  if (!force && now - logFlushClock < logFlushIntervalMs) return;
  logFlushClock = now;
  size_t dropped = 0;
  {
    std::lock_guard<std::mutex> queue(logQueueMutex);
    logBatch.swap(logQueue);
    dropped = std::exchange(logDropped, 0);
    logQueueDirty.store(false, std::memory_order_release);
  }
  if (build) logBuildLine.assign(critical);
  if (logFile && (!logBatch.empty() || !critical.empty() || dropped)) {
    auto position = _ftelli64(logFile);
    if (!logPrevious.empty() && position >= 0 &&
        position + static_cast<int64_t>(logBatch.size() + critical.size()) + (dropped ? 128 : 0) > logFileLimit) {
      fclose(logFile);
      const bool rotated = MoveFileExW(logCurrent.c_str(), logPrevious.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
      logFile = OpenLog(logCurrent, false, !rotated);
      if (rotated && logFile) {
        if (!build) fwrite(logBuildLine.data(), 1, logBuildLine.size(), logFile);
        fputs("[LOG-ROTATED] See eff_log.previous.txt for the preceding segment.\n", logFile);
      }
    }
    if (logFile) {
      if (!logBatch.empty()) fwrite(logBatch.data(), 1, logBatch.size(), logFile);
      if (dropped) fprintf(logFile, "[LOG-DROPPED] background queue full, skipped=%zu ordinary events\n", dropped);
      if (!critical.empty()) fwrite(critical.data(), 1, critical.size(), logFile);
      fflush(logFile);
    }
  }
  logBatch.clear();
}
void FlushDiagnosticLog() {
  if (!diagnosticLogDirty.load(std::memory_order_acquire)) return;
  std::lock_guard<std::mutex> writer(logMutex);
  const auto now = GetTickCount64();
  if (now - logFlushClock < logFlushIntervalMs) return;
  if (logFile) fflush(logFile);
  if (logMirror) fflush(logMirror);
  diagnosticLogDirty.store(false, std::memory_order_release);
  logFlushClock = now;
}
std::filesystem::path gameDirectory, sessionDirectory;
std::atomic_bool active{true}, reload{false};
std::atomic<unsigned> toggleModsRequests{0};
std::atomic<uint64_t> reloadClock{0};
std::atomic<unsigned> generation{0};
EiemEntrySettings settings;
void CommitPendingReload();
namespace DemandGenerationReload {void Frame();}
namespace ReloadObservation {
uint64_t Clock();
void Asset(void*,void*,void*,uint64_t);
void Frame(int);
bool ShareMaterialInit();
void Material(void*,void*,void*,void*,bool,void*);
}
namespace LoadingObservation {
bool Active();
bool NativeStringObserved();
void Submitted(void*,const std::string&,unsigned,bool,const std::string&);
void Completed(void*,void*,const char*);
void Asset(void*,void*,const char*,void*,int64_t,void*,uint64_t);
void Unloaded(void*);
void Frame(int);
}
namespace RuntimeAttachments {
void CommitResourceGeneration(
    const std::shared_ptr<const DemandLoadingProbe::InstalledGeneration>&) noexcept;
}
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
namespace PrefabAdaptationProbe {
void ObserveHandle(void*,void*);
void ObserveProxy(void*,uint64_t,void*);
void Initializing(const char*);
void InstallOptional(void**,size_t);
void AdvancePending();
}
#endif
std::shared_ptr<const std::vector<Package>> published;
void CompleteRuleInput(void* request,void* bundle);
std::atomic<unsigned long long> vfsCalls{0}, readCalls{0}, memoryCalls{0},
    fileCalls{0}, publicFileCalls{0}, streamCalls{0};
std::atomic<unsigned long long> helperCalls[6]{};
std::atomic<unsigned> publicFileSamples[2]{};
#if defined(EIEM_DIAGNOSTICS)
std::atomic<unsigned> fileSnapshotRequests{0}, fileSnapshots{0}, captureIds{0};
using SnapshotKey = std::pair<std::string, uint64_t>;
std::map<SnapshotKey, size_t> selectedSnapshots;
std::set<SnapshotKey> queuedSnapshots;
std::mutex snapshotMutex;
unsigned genericSnapshots = 0;
std::string SnapshotPath(std::string path) {
  std::replace(path.begin(), path.end(), '\\', '/');
  std::transform(path.begin(), path.end(), path.begin(), [](unsigned char ch) {
    return char(ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch);
  });
  return path;
}
void LoadSnapshotSelection() {
  // Temporary diagnostic selection, outside Mod contents. It selects copies
  // only; actual resource matches still use the decoded path + asset identity.
  auto path = gameDirectory / "plugin" / "resource-input-diagnostics" /
              "snapshot-ranges.tsv";
  if (!std::filesystem::exists(path))
    return;
  auto bytes = Read(path);
  Require(bytes.size() <= 128 * 1024, "diagnostic range selection too large");
  std::istringstream lines(std::string(bytes.begin(), bytes.end()));
  std::string line;
  Require(bool(std::getline(lines, line)) &&
              line == "EFF_DIAGNOSTIC_INPUT_RANGES\t1",
          "unsupported diagnostic range selection");
  std::map<SnapshotKey, size_t> selection;
  while (std::getline(lines, line)) {
    auto first = line.find('\t'), second = first == std::string::npos
                                               ? first
                                               : line.find('\t', first + 1);
    Require(first != std::string::npos && second != std::string::npos &&
                line.find('\t', second + 1) == std::string::npos,
            "invalid diagnostic range selection row");
    auto physical = line.substr(0, first);
    auto offsetText = line.substr(first + 1, second - first - 1),
         sizeText = line.substr(second + 1);
    Require(!offsetText.empty() && !sizeText.empty() &&
                offsetText.find_first_not_of("0123456789") ==
                    std::string::npos &&
                sizeText.find_first_not_of("0123456789") == std::string::npos,
            "invalid diagnostic range offset/size");
    uint64_t offset = std::stoull(offsetText);
    size_t size = size_t(std::stoull(sizeText));
    auto normalized = SnapshotPath(physical);
    auto root = SnapshotPath(gameDirectory.u8string()) + "/";
    Require(std::filesystem::u8path(physical).is_absolute() &&
                normalized.rfind(root, 0) == 0 &&
                normalized.find("/../") == std::string::npos && size >= 48 &&
                size <= 64ull * 1024 * 1024 && selection.size() < 8,
            "invalid diagnostic selection path/size/count");
    Require(selection.emplace(SnapshotKey{normalized, offset}, size).second,
            "duplicate diagnostic range selection");
  }
  selectedSnapshots = std::move(selection);
  Log("[ENTRY-SNAPSHOT-SELECTION] selected=%zu genericLimit=4 totalLimit=12 "
      "purpose=diagnostic-copies replacementIdentity=decoded-path-and-asset",
      selectedSnapshots.size());
}
#endif
std::mutex samplesMutex;
std::set<std::pair<uintptr_t, unsigned>> sampled;
std::atomic<unsigned> inputSamples{0}, pathSamples{0};
std::atomic<unsigned> hashLoadSamples{0}, hashStreamSamples{0};
std::atomic<unsigned> streamSamples{0};
thread_local const char *bundleContext = nullptr;
constexpr const char *vfsPathType = "Beyond.Resource.StringPathHash";
std::mutex hashMutex;
std::map<int64_t, std::string> hashPaths;
struct Context {
  const char *previous;
  explicit Context(const char *path) : previous(bundleContext) {
    bundleContext = path;
  }
  ~Context() { bundleContext = previous; }
};
#if defined(EIEM_DIAGNOSTICS)
constexpr size_t captureLimit = 64ull * 1024 * 1024,
                 queueLimit = 128ull * 1024 * 1024;
struct Job {
  std::string origin, kind;
  std::filesystem::path physicalPath;
  uint64_t offset = 0;
  size_t expectedBytes = 0;
  Bytes bytes;
  unsigned generation = 0, id = 0;
  std::shared_ptr<const std::vector<Package>> graph;
};
std::mutex queueMutex;
std::deque<Job> jobs;
size_t queuedBytes = 0;
#endif
HANDLE queueEvent = nullptr;
#if defined(EIEM_DIAGNOSTICS)
std::atomic<unsigned> captures{0};
#endif

bool CopyRaw(const void *input, void *output, size_t bytes) {
  if (!input || !output || uintptr_t(input) > UINTPTR_MAX - bytes)
    return false;
  __try {
    memcpy(output, input, bytes);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}
bool ArrayLength(void *array, size_t *length) {
  uint64_t n = 0;
  if (!array || !CopyRaw((char *)array + 24, &n, 8))
    return false;
  *length = (size_t)n;
  return true;
}
std::string String(void *input) {
  char text[2048] = {};
  int n = ReadStrUtf8(input, text, sizeof(text));
  return n >= 0 ? std::string(text) : std::string("<unreadable-string>");
}
void Inventory(void *klass, const char *label) {
  if (!klass) {
    Log("[ENTRY-META] class=%s missing", label);
    return;
  }
  void *iterator = nullptr;
  while (void *method = il2cpp_class_get_methods(klass, &iterator)) {
    const char *name = il2cpp_method_get_name(method);
    if (!name)
      continue;
    // Only the load-input surface, never a dump of all classes/resources.
    if (!strstr(name, "Load") && !strstr(name, "Stream") &&
        strcmp(name, "Read") && strcmp(name, "get_Position") &&
        strcmp(name, "get_Length"))
      continue;
    std::string signature;
    unsigned count = il2cpp_method_get_param_count(method);
    for (unsigned i = 0; i < count; ++i) {
      auto type = il2cpp_method_get_param(method, i);
      auto text = type ? il2cpp_type_get_name(type) : nullptr;
      if (i)
        signature += ",";
      signature += text ? text : "?";
      if (text)
        il2cpp_free((void *)text);
    }
    auto type = il2cpp_method_get_return_type(method);
    auto result = type ? il2cpp_type_get_name(type) : nullptr;
    uint32_t impl = 0, flags = il2cpp_method_get_flags(method, &impl);
    void *address = ((MInfo *)method)->mp;
    Log("[ENTRY-META] %s.%s(%s)->%s static=%d address=%p rva=%llX", label, name,
        signature.c_str(), result ? result : "?", !!(flags & 0x10), address,
        (unsigned long long)(address ? (uintptr_t)address - (uintptr_t)hGA
                                     : 0));
    if (result)
      il2cpp_free((void *)result);
  }
}
void *Exact(void *klass, const char *name,
            std::initializer_list<const char *> arguments, const char *result,
            bool isStatic) {
  if (!klass)
    return nullptr;
  void *iterator = nullptr;
  void *found = nullptr;
  while (void *method = il2cpp_class_get_methods(klass, &iterator)) {
    const char *methodName = il2cpp_method_get_name(method);
    if (!methodName || strcmp(methodName, name) ||
        il2cpp_method_get_param_count(method) != arguments.size())
      continue;
    uint32_t impl = 0, flags = il2cpp_method_get_flags(method, &impl);
    if (bool(flags & 0x10) != isStatic)
      continue;
    auto type = il2cpp_method_get_return_type(method);
    auto text = type ? il2cpp_type_get_name(type) : nullptr;
    bool matches = text && strcmp(text, result) == 0;
    if (text)
      il2cpp_free((void *)text);
    unsigned i = 0;
    for (auto arg : arguments) {
      type = il2cpp_method_get_param(method, i++);
      text = type ? il2cpp_type_get_name(type) : nullptr;
      matches &= text && strcmp(text, arg) == 0;
      if (text)
        il2cpp_free((void *)text);
    }
    if (matches && ((MInfo *)method)->mp) {
      if (found) {
        Log("[ENTRY-HOOK] ambiguous signature %s; rejected", name);
        return nullptr;
      }
      found = method;
    }
  }
  return found;
}
void *Address(void *method) { return method ? ((MInfo *)method)->mp : nullptr; }
bool HashAbi(void *klass) {
  if (!klass || !il2cpp_class_value_size || !il2cpp_class_get_type ||
      !il2cpp_type_get_type || !il2cpp_class_get_fields ||
      !il2cpp_field_get_flags || !il2cpp_field_get_type ||
      !il2cpp_field_get_offset)
    return false;
  uint32_t alignment = 0;
  auto size = il2cpp_class_value_size(klass, &alignment);
  auto type = il2cpp_class_get_type(klass);
  // Windows x64 passes an 8-byte aggregate in an integer register even when
  // packed. The actual game reports alignment=1, size=8 and one Int64 field.
  bool valid = type && il2cpp_type_get_type(type) == 0x11 && size == 8 &&
               (alignment == 1 || alignment == 8);
  unsigned fields = 0;
  void *iterator = nullptr;
  while (auto field = il2cpp_class_get_fields(klass, &iterator)) {
    if (il2cpp_field_get_flags(field) & 0x10)
      continue;
    ++fields;
    auto fieldType = il2cpp_field_get_type(field);
    auto name = fieldType ? il2cpp_type_get_name(fieldType) : nullptr;
    auto offset = il2cpp_field_get_offset(field);
    // IL2CPP reports value-type fields relative to the boxed object header.
    valid &=
        name &&
        (!strcmp(name, "System.Int64") || !strcmp(name, "System.UInt64")) &&
        offset == 16;
    Log("[ENTRY-ABI] StringPathHash field=%s offset=%zu", name ? name : "?",
        offset);
    if (name)
      il2cpp_free((void *)name);
  }
  valid &= fields == 1;
  Log("[ENTRY-ABI] StringPathHash size=%d alignment=%u instanceFields=%u "
      "supported=%d",
      size, alignment, fields, valid);
  return valid;
}
bool LoaderPosAbi(void *klass) {
  if (!klass || !il2cpp_class_value_size || !il2cpp_class_get_type ||
      !il2cpp_type_get_type || !il2cpp_class_get_fields ||
      !il2cpp_field_get_flags || !il2cpp_field_get_type ||
      !il2cpp_field_get_offset)
    return false;
  uint32_t alignment = 0;
  auto size = il2cpp_class_value_size(klass, &alignment);
  auto type = il2cpp_class_get_type(klass);
  bool valid =
      type && il2cpp_type_get_type(type) == 0x11 && size == 1 && alignment == 1;
  unsigned fields = 0;
  void *iterator = nullptr;
  while (auto field = il2cpp_class_get_fields(klass, &iterator)) {
    if (il2cpp_field_get_flags(field) & 0x10)
      continue;
    ++fields;
    auto fieldType = il2cpp_field_get_type(field);
    auto name = fieldType ? il2cpp_type_get_name(fieldType) : nullptr;
    valid &= name && !strcmp(name, "System.Byte") &&
             il2cpp_field_get_offset(field) == 16;
    if (name)
      il2cpp_free((void *)name);
  }
  valid &= fields == 1;
  Log("[ENTRY-ABI] EFileLoaderPosType size=%d alignment=%u fields=%u "
      "supported=%d",
      size, alignment, fields, valid);
  return valid;
}
std::set<void *> installed;
size_t queuedEntryHooks=0;
bool entryHookBatchApplied=false;
double entryHookLookupMs=0.0,entryHookPatchMs=0.0;
std::vector<std::string> entryHookNames;
bool InstallAddress(void* address,const char* name,void* detour,void** original) {
  if(!address){*original=nullptr;return false;}
  if(installed.count(address)){*original=nullptr;return false;}
  auto patchBegin=std::chrono::steady_clock::now();auto status=MH_CreateHook(address,detour,original);
  if(status==MH_OK){status=entryHookBatchApplied?MH_EnableHook(address):MH_QueueEnableHook(address);
    if(status!=MH_OK)MH_RemoveHook(address);else if(!entryHookBatchApplied)++queuedEntryHooks;}
  entryHookPatchMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-patchBegin).count();
  if(status!=MH_OK){*original=nullptr;return false;}
  installed.insert(address);entryHookNames.emplace_back(name?name:"native-icall");return true;
}
bool Install(void *klass, const char *name,
             std::initializer_list<const char *> args, const char *result,
             bool isStatic, void *detour, void **original) {
  auto lookupBegin=std::chrono::steady_clock::now();
  auto method = Exact(klass, name, args, result, isStatic);
  entryHookLookupMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-lookupBegin).count();
  if (!method) {
    Log("[ENTRY-HOOK] absent or incompatible %s argc=%zu static=%d", name,
        args.size(), isStatic);
    return false;
  }
  auto address = ((MInfo *)method)->mp;
  if (installed.count(address)) {
    Log("[ENTRY-HOOK] duplicate native address rejected %s address=%p", name,
        address);
    return false;
  }
  if(!InstallAddress(address,name,detour,original)){
    *original = nullptr;
    Log("[ENTRY-HOOK] failed %s", name);
    return false;
  }
  return true;
}
void ApplyEntryHookBatch(){
  if(entryHookBatchApplied)return;
  auto begin=std::chrono::steady_clock::now();auto status=MH_ApplyQueued();
  if(status!=MH_OK){Log("[ENTRY-HOOK-BATCH-GAP] queued=%zu status=%d",queuedEntryHooks,int(status));
    throw std::runtime_error("MinHook queued entry hook batch failed");}
  entryHookBatchApplied=true;
  std::string names;for(const auto& name:entryHookNames){if(!names.empty())names+=',';names+=name;}
  Log("[ENTRY-HOOK-BATCH] queued=%zu enabled=1 lookupMs=%.3f patchMs=%.3f applyMs=%.3f names=%s",queuedEntryHooks,
    entryHookLookupMs,entryHookPatchMs,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count(),names.c_str());
}
std::vector<std::filesystem::path> DiscoverModRoots(bool allowModJunctions) {
  auto onSkip=[](const std::filesystem::path& entry,const char* reason){
    Log("[MOD-JUNCTION-SKIP] entry=%s reason=%s",entry.filename().u8string().c_str(),reason?reason:"rejected");
  };
  return EiemComposedPackage::Roots(gameDirectory/"plugin/mods",true,allowModJunctions,
      allowModJunctions?std::function<void(const std::filesystem::path&,const char*)>(onSkip):nullptr);
}
std::vector<std::filesystem::path> DiscoverModRoots() {
  return DiscoverModRoots(settings.Get().allowModJunctions);
}
bool InstalledAuthorsMatch(const std::vector<Package>& graph) {
 return EiemComposedPackage::Matches(gameDirectory/"plugin/mods",graph,settings.Get().allowModJunctions);
}
void LoadInitialPackages() {
  auto config=EiemEntrySettings::Read(gameDirectory);
  auto next=DemandLoadingProbe::ReadInstalledPackages(config);
  settings.Publish(config);
  std::atomic_store(&published,next);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  RuntimeAttachments::CommitResourceGeneration(DemandLoadingProbe::CurrentInstalledGeneration());
#endif
  ++generation;
  Log("[ENTRY-GENERATION] initial=%u mods=%zu",generation.load(),next->size());
}
#if defined(EIEM_DIAGNOSTICS)
void Sample(const char *kind, void *identity, const void *data, size_t length,
            const std::string &path) {
  if (!active.load() || !length || !data)
    return;
  unsigned char head[64] = {};
  size_t n = std::min(length, sizeof(head));
  if (!CopyRaw(data, head, n))
    return;
  bool unityFs = n >= 8 && !memcmp(head, "UnityFS\0", 8);
  // Startup JSON/config reads must not exhaust the bundle observation budget.
  // A recognizable bundle header is useful even outside a synchronous context.
  if (!strncmp(kind, "VFS.Read", 8) && !bundleContext && !unityFs)
    return;
  unsigned g = generation.load();
  {
    std::lock_guard<std::mutex> lock(samplesMutex);
    if (sampled.size() >= 512 ||
        !sampled.emplace((uintptr_t)identity, g).second)
      return;
  }
  unsigned slot = ++inputSamples;
  if (slot > 96)
    return;
  Log("[ENTRY-INPUT] sample=%u kind=%s identity=%p generation=%u bytes=%zu "
      "path=%s head=%s",
      slot, kind, identity, g, length, path.c_str(), Hex(head, n).c_str());
}
void CaptureMemory(const char *kind, void *array) {
  ++memoryCalls;
  size_t length = 0;
  if (!active.load() || !ArrayLength(array, &length))
    return;
  std::string path = bundleContext ? bundleContext : "<no-vfs-context>";
  Sample(kind, array, (char *)array + 32, length, path);
  unsigned char magic[8] = {};
  if (length < 8 || length > captureLimit ||
      !CopyRaw((char *)array + 32, magic, 8))
    return;
  // Capture only complete recognizable plaintext input. Hashes validate capture
  // integrity; they never choose a replacement target.
  if (memcmp(magic, "UnityFS\0", 8) != 0)
    return;
  unsigned slot = ++captures;
  if (slot > 12) {
    if (slot == 13)
      Log("[ENTRY-CAPTURE] complete-input budget exhausted");
    return;
  }
  Job job;
  job.kind = kind;
  job.origin = path;
  job.generation = generation.load();
  job.id = ++captureIds;
  job.graph = std::atomic_load(&published);
  {
    std::lock_guard<std::mutex> lock(queueMutex);
    if (length > queueLimit - queuedBytes) {
      Log("[ENTRY-CAPTURE] queue byte budget full bytes=%zu", length);
      return;
    }
    job.bytes.resize(length);
    if (!CopyRaw((char *)array + 32, job.bytes.data(), length)) {
      Log("[ENTRY-CAPTURE] copy failed bytes=%zu", length);
      return;
    }
    queuedBytes += length;
    jobs.push_back(std::move(job));
  }
  SetEvent(queueEvent);
}
void QueueFileSnapshot(const char *kind, void *path, uint64_t offset) {
  if (!active.load() || !queueEvent || selectedSnapshots.empty() || fileSnapshotRequests.load() >= 12)
    return;
  auto text = String(path);
  auto physical = std::filesystem::u8path(text);
  Require(physical.is_absolute(), "file input path is not absolute");
  SnapshotKey key{SnapshotPath(text), offset};
  auto selected = selectedSnapshots.find(key);
  if (selected == selectedSnapshots.end()) return;
  {
    std::lock_guard<std::mutex> lock(snapshotMutex);
    if (queuedSnapshots.count(key) ||
        (selected == selectedSnapshots.end() && genericSnapshots >= 4) ||
        fileSnapshotRequests >= 12)
      return;
    queuedSnapshots.insert(key);
    if (selected == selectedSnapshots.end())
      ++genericSnapshots;
    ++fileSnapshotRequests;
  }
  Job job;
  job.kind = std::string(kind) + ".disk-snapshot";
  job.origin = bundleContext ? bundleContext : "<no-vfs-context>";
  job.physicalPath = std::move(physical);
  job.offset = offset;
  job.expectedBytes =
      selected == selectedSnapshots.end() ? 0 : selected->second;
  job.id = ++captureIds;
  job.generation = generation.load();
  job.graph = std::atomic_load(&published);
  {
    std::lock_guard<std::mutex> lock(queueMutex);
    jobs.push_back(std::move(job));
  }
  SetEvent(queueEvent);
}
void PathEvent(const char *kind, void *path) {
  if (!active.load())
    return;
  unsigned slot = ++pathSamples;
  if (slot <= 160)
    Log("[ENTRY-LOAD] event=%s path=%s context=%s thread=%lu", kind,
        String(path).c_str(), bundleContext ? bundleContext : "<none>",
        GetCurrentThreadId());
}
#else
void Sample(const char*,void*,const void*,size_t,const std::string&) {}
void CaptureMemory(const char*,void*) {}
void QueueFileSnapshot(const char*,void*,uint64_t) {}
void PathEvent(const char*,void*) {}
#endif
void RememberHash(int64_t hash, void *path) {
  auto text = String(path);
  if (text.empty() || text[0] == '<' || text.size() > 2047)
    return;
  std::replace(text.begin(), text.end(), '\\', '/');
  std::lock_guard<std::mutex> lock(hashMutex);
  auto found = hashPaths.find(hash);
  if (found != hashPaths.end()) {
    if (found->second != text) {
      found->second = "<ambiguous-pathhash>";
      Log("[ENTRY-HASH] conflicting observed mapping hash=%016llX",
          (unsigned long long)hash);
    }
  } else if (hashPaths.size() < 4096) {
    hashPaths.emplace(hash, std::move(text));
  }
}
std::string HashPath(int64_t hash) {
  std::lock_guard<std::mutex> lock(hashMutex);
  auto found = hashPaths.find(hash);
  if (found != hashPaths.end())
    return found->second;
  char text[48];
  snprintf(text, sizeof(text), "<pathhash:%016llX>", (unsigned long long)hash);
  return text;
}
std::string HashEvent(const char *kind, int64_t hash,
                      std::atomic<unsigned> &budget) {
  auto text = HashPath(hash);
  if (active.load() && ++budget <= 160)
    Log("[ENTRY-LOAD] event=%s hash=%016llX path=%s thread=%lu", kind,
        (unsigned long long)hash, text.c_str(), GetCurrentThreadId());
  return text;
}
// Observer exceptions must never alter the game's return value or leave TLS
// pointing at a destroyed local string.
#ifndef EIEM_ENTRY_OBSERVE_DEFINED
template <class F> void Observe(F f) {
  try {
    f();
  } catch (const std::exception &e) {
    Log("[ENTRY-OBSERVER] rejected reason=%s", e.what());
  } catch (...) {
    Log("[ENTRY-OBSERVER] rejected unknown C++ exception");
  }
}
#endif

using VfsFn = void *(__fastcall *)(void *, int64_t, void *);
using VfsPosFn = void *(__fastcall *)(void *, int64_t, void *, uint32_t,
                                      void *);
using StringVfsFn = void *(__fastcall *)(void *, void *, void *);
using HashStreamPosFn = void *(__fastcall *)(void *, int64_t, void *, void *);
using HashMapFn = bool(__fastcall *)(void *, int64_t, void **, void *);
using HashGetPathFn = void *(__fastcall *)(void *, void *);
using ReadFn = int(__fastcall *)(void *, void *, int, int, void *);
using SpanFn = int(__fastcall *)(void *, void *, void *);
using FileFn = void *(__fastcall *)(void *, uint32_t, uint64_t, void *);
using RequestBundleFn = void *(__fastcall *)(void *, void *);
using LoadAssetFn = void *(__fastcall *)(void *, void *, void *, void *);
using MemoryFn = void *(__fastcall *)(void *, uint32_t, void *);
using StreamFn = void *(__fastcall *)(void *, uint32_t, uint32_t, void *);
using HelperFn = void *(__fastcall *)(void *, void *, uint64_t, uint8_t,
                                      uint32_t, void *);
using HelperLeafFn = void *(__fastcall *)(void *, void *, uint64_t, uint32_t,
                                          void *);
VfsFn vfs = nullptr, vfsAsync = nullptr, getStreamHash = nullptr;
StringVfsFn getStream = nullptr;
HashStreamPosFn getStreamHashPos = nullptr;
VfsPosFn vfsPos = nullptr, vfsAsyncPos = nullptr;
HashMapFn hashMap = nullptr;
HashGetPathFn hashGetPath = nullptr;
ReadFn read = nullptr;
SpanFn readSpan = nullptr;
FileFn file = nullptr, fileAsync = nullptr;
FileFn filePublic = nullptr, fileAsyncPublic = nullptr;
void* ObservePublicFile(const char* kind,size_t index,FileFn call,void* path,uint32_t crc,uint64_t offset,void* info);
RequestBundleFn requestBundle = nullptr;
LoadAssetFn loadAsset = nullptr;
HelperFn helper = nullptr, helperAsync = nullptr;
HelperLeafFn helperStream = nullptr, helperStreamAsync = nullptr,
             helperPersist = nullptr, helperPersistAsync = nullptr;
MemoryFn memory = nullptr, memoryAsync = nullptr;
StreamFn stream = nullptr, streamAsync = nullptr;

// A pointer is kept only for comparison, never dereferenced or used to invoke
// a method. The witness is per thread and only records completed sync loads.
struct VfsLoadWitness {void* instance=nullptr;int64_t hash=0;};
thread_local VfsLoadWitness lastVfsSync;

template <bool Async, bool TrackWitness, class Fn>
void *DispatchVfs(const char *tag, void *self, int64_t path, uint32_t crc, Fn &&call) {
#if defined(EIEM_DEMAND_LOADING_PROBE)
  struct Scope {
    uint64_t previous = 0;
    bool active = false;
    Scope(uint64_t h) {
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
      if (!DemandLoadingProbe::sharedInputsEnabled.load(std::memory_order_acquire))
#endif
      {
        previous = DemandLoadingProbe::BeginVfs(h);
        active = true;
      }
    }
    ~Scope() { if (active) DemandLoadingProbe::EndHelper(previous); }
  } scope{uint64_t(path)};
#endif
#if defined(EIEM_DIAGNOSTICS)
  ++vfsCalls;
  std::string text;
  Observe([&] { text = HashEvent(tag, path, hashLoadSamples); });
  Context c(text.c_str());
#else
  (void)tag;
#endif
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  void *sharedResult = nullptr;
  if (DemandLoadingProbe::SharedVfsLoad(uint64_t(path), crc, Async, sharedResult)) {
    if constexpr (TrackWitness) {
      if (sharedResult) lastVfsSync = {self, path};
    }
    return sharedResult;
  }
#else
  (void)crc;
#endif
  auto result = call();
  if constexpr (TrackWitness) {
    if (result) lastVfsSync = {self, path};
  }
  return result;
}
void *__fastcall Vfs(void *self, int64_t path, void *info) {
  return DispatchVfs<false, true>("VFS.sync", self, path, 0, [&] { return vfs(self, path, info); });
}
void *__fastcall VfsAsync(void *self, int64_t path, void *info) {
  return DispatchVfs<true, false>("VFS.async", self, path, 0, [&] { return vfsAsync(self, path, info); });
}
void *__fastcall VfsPos(void *self, int64_t path, void *pos, uint32_t crc, void *info) {
  return DispatchVfs<false, true>("VFS.syncPos", self, path, crc, [&] { return vfsPos(self, path, pos, crc, info); });
}
void *__fastcall VfsAsyncPos(void *self, int64_t path, void *pos, uint32_t crc, void *info) {
  return DispatchVfs<true, false>("VFS.asyncPos", self, path, crc, [&] { return vfsAsyncPos(self, path, pos, crc, info); });
}
bool __fastcall HashMap(void *self, int64_t hash, void **path, void *info) {
  auto result = hashMap(self, hash, path, info);
  Observe([&] {
    void *string = nullptr;
    if (active.load() && result && CopyRaw(path, &string, sizeof(string)))
      RememberHash(hash, string);
  });
  return result;
}
void *__fastcall HashGetPath(void *self, void *info) {
  auto result = hashGetPath(self, info);
  Observe([&] {
    int64_t hash = 0;
    if (active.load() && result && CopyRaw(self, &hash, sizeof(hash)))
      RememberHash(hash, result);
  });
  return result;
}
void *__fastcall GetStreamHash(void *self, int64_t path, void *info) {
  std::string text;
  Observe([&] {
    text = HashEvent("VFS.GetAssetStreamHash", path, hashStreamSamples);
  });
  Context c(text.c_str());
  auto result = getStreamHash(self, path, info);
  Observe([&] {
    if (active.load() && result && ++streamSamples <= 160)
      Log("[ENTRY-STREAM] stream=%p hash=%016llX path=%s", result,
          (unsigned long long)path, HashPath(path).c_str());
  });
  return result;
}
void *__fastcall GetStreamHashPos(void *self, int64_t path, void *pos,
                                  void *info) {
  std::string text;
  Observe([&] {
    text = HashEvent("VFS.GetAssetStreamHashPos", path, hashStreamSamples);
  });
  Context c(text.c_str());
  auto result = getStreamHashPos(self, path, pos, info);
  Observe([&] {
    if (active.load() && result && ++streamSamples <= 160)
      Log("[ENTRY-STREAM] stream=%p hash=%016llX path=%s", result,
          (unsigned long long)path, HashPath(path).c_str());
  });
  return result;
}
void *__fastcall GetStream(void *self, void *path, void *info) {
  std::string text;
  Observe([&] {
    text = String(path);
    PathEvent("VFS.GetAssetStream", path);
  });
  Context c(text.c_str());
  auto result = getStream(self, path, info);
  Observe([&] {
    if (active.load() && result && ++streamSamples <= 160)
      Log("[ENTRY-STREAM] stream=%p path=%s", result, text.c_str());
  });
  return result;
}
int __fastcall Read(void *self, void *buffer, int offset, int count,
                    void *info) {
  ++readCalls;
  int result = read(self, buffer, offset, count, info);
  Observe([&] {
    size_t n = 0;
    if (result > 0 && offset >= 0 && count >= result &&
        ArrayLength(buffer, &n) && (size_t)offset <= n &&
        (size_t)result <= n - offset)
      Sample("VFS.Read.byte[]", self, (char *)buffer + 32 + offset,
             (size_t)result,
             bundleContext ? bundleContext : "<no-vfs-context>");
  });
  return result;
}
int __fastcall ReadSpan(void *self, void *span, void *info) {
  ++readCalls;
  int result = readSpan(self, span, info);
  Observe([&] {
    struct S {
      void *data;
      int length;
      int padding;
    };
    S s{};
    if (result > 0 && CopyRaw(span, &s, sizeof(s)) && s.length >= result)
      Sample("VFS.Read.Span", self, s.data, (size_t)result,
             bundleContext ? bundleContext : "<no-vfs-context>");
  });
  return result;
}
void *__fastcall File(void *path, uint32_t crc, uint64_t offset, void *info) {
  ++fileCalls;
  Observe([&] { PathEvent("Unity.LoadFromFile", path); });
  return ObservePublicFile("Unity.LoadFromFile.internal",0,file,path,crc,offset,info);
}
void *__fastcall FileAsync(void *path, uint32_t crc, uint64_t offset,
                           void *info) {
  ++fileCalls;
  Observe([&] { PathEvent("Unity.LoadFromFileAsync", path); });
  return ObservePublicFile("Unity.LoadFromFileAsync.internal",1,fileAsync,path,crc,offset,info);
}
template <class F>
void *ObserveHelper(const char *kind, size_t index, void *dir, void *name,
                    uint64_t offset, int pos, uint32_t crc, F call) {
#if defined(EIEM_DEMAND_LOADING_PROBE)
  struct Scope {uint64_t previous;Scope(void* d,void* n):previous(DemandLoadingProbe::BeginHelper(d,n)){}~Scope(){DemandLoadingProbe::EndHelper(previous);}} scope(dir,name);
#endif
  auto sequence = ++helperCalls[index];
  std::string directory, filename, context;
  bool observed = false;
  Observe([&] {
    if (!active.load() || sequence > 32 ||
        (runtimeLogging.load(std::memory_order_relaxed) && !settings.DetailedDiagnostics()))
      return;
    directory = String(dir);
    filename = String(name);
    context = bundleContext ? bundleContext : "<no-vfs-context>";
    Log("[ENTRY-HELPER] event=%s sequence=%llu phase=enter dir=%s name=%s "
        "offset=%llu pos=%d crc=%u context=%s",
        kind, sequence, directory.c_str(), filename.c_str(), offset, pos, crc,
        context.c_str());
    observed = true;
  });
  auto result = call();
  Observe([&] {
    if (observed)
      Log("[ENTRY-HELPER] event=%s sequence=%llu phase=return result=%p "
          "async=%d",
          kind, sequence, result, int(index % 2));
  });
  return result;
}
void *__fastcall Helper(void *dir, void *name, uint64_t offset, uint8_t pos,
                        uint32_t crc, void *info) {
  return ObserveHelper("ReadAssetBundle", 0, dir, name, offset, pos, crc, [&] {
    return helper(dir, name, offset, pos, crc, info);
  });
}
void *__fastcall HelperAsync(void *dir, void *name, uint64_t offset,
                             uint8_t pos, uint32_t crc, void *info) {
  return ObserveHelper(
      "ReadAssetBundleAsync", 1, dir, name, offset, pos, crc,
      [&] { return helperAsync(dir, name, offset, pos, crc, info); });
}
void *__fastcall HelperStream(void *dir, void *name, uint64_t offset,
                              uint32_t crc, void *info) {
  return ObserveHelper(
      "ReadStreamAssetBundle", 2, dir, name, offset, -1, crc,
      [&] { return helperStream(dir, name, offset, crc, info); });
}
void *__fastcall HelperStreamAsync(void *dir, void *name, uint64_t offset,
                                   uint32_t crc, void *info) {
  return ObserveHelper(
      "ReadStreamAssetBundleAsync", 3, dir, name, offset, -1, crc,
      [&] { return helperStreamAsync(dir, name, offset, crc, info); });
}
void *__fastcall HelperPersist(void *dir, void *name, uint64_t offset,
                               uint32_t crc, void *info) {
  return ObserveHelper(
      "ReadPersistAssetBundle", 4, dir, name, offset, -1, crc,
      [&] { return helperPersist(dir, name, offset, crc, info); });
}
void *__fastcall HelperPersistAsync(void *dir, void *name, uint64_t offset,
                                    uint32_t crc, void *info) {
  return ObserveHelper(
      "ReadPersistAssetBundleAsync", 5, dir, name, offset, -1, crc,
      [&] { return helperPersistAsync(dir, name, offset, crc, info); });
}
void *ObservePublicFile(const char *kind, size_t index, FileFn call, void *path,
                        uint32_t crc, uint64_t offset, void *info) {
  ++publicFileCalls;
#if defined(EIEM_DEMAND_LOADING_PROBE)
  auto demandToken=DemandLoadingProbe::BeforeFile(path,offset,bool(index%2));
#endif
#if defined(EIEM_DIAGNOSTICS)
  auto sequence = ++publicFileSamples[index];
  std::string text, context;
  bool observed = false;
  Observe([&] {
    if (!active.load() || sequence > 96)
      return;
    text = String(path);
    context = bundleContext ? bundleContext : "<no-vfs-context>";
    Log("[ENTRY-FILE] event=%s sequence=%u phase=enter path=%s offset=%llu "
        "crc=%u context=%s",
        kind, sequence, text.c_str(), offset, crc, context.c_str());
    observed = true;
  });
#endif
  void* selectedPath = path;
  uint64_t selectedOffset = offset;
  auto result = call(selectedPath, crc, selectedOffset, info);
#if defined(EIEM_DEMAND_LOADING_PROBE)
  DemandLoadingProbe::Submitted(demandToken,result,bool(index%2));
#endif
#if defined(EIEM_DIAGNOSTICS)
  Observe([&] {
    if (result)
      QueueFileSnapshot(kind, path, offset);
    if (observed)
      Log("[ENTRY-FILE] event=%s sequence=%u phase=return result=%p async=%d",
          kind, sequence, result, int(index % 2));
  });
#else
  (void)kind;
#endif
  return result;
}
void* __fastcall RequestBundle(void* self, void* info) {
  auto result = requestBundle(self, info);
  CompleteRuleInput(self,result);
#if defined(EIEM_DEMAND_LOADING_PROBE)
  DemandLoadingProbe::Completed(self,result);
#endif
#if defined(EIEM_DIAGNOSTICS)
  Observe([&] {
    if(LoadingObservation::Active()){LoadingObservation::Completed(self,result,"managed.get_assetBundle");return;}
  });
#endif
  return result;
}
void* __fastcall LoadAsset(void* self, void* name, void* type, void* info) {
#if defined(EIEM_DIAGNOSTICS)
  auto probeStart=ReloadObservation::Clock();
#endif
  auto result = loadAsset(self, name, type, info);
#if defined(EIEM_DIAGNOSTICS)
  Observe([&]{ReloadObservation::Asset(self,name,result,probeStart);});
  Observe([&] {
    if(LoadingObservation::Active()){if(!LoadingObservation::NativeStringObserved())LoadingObservation::Asset(self,result,"managed.LoadAsset.String",name,0,type,probeStart);return;}
  });
#endif
  return result;
}
void *__fastcall FilePublic(void *path, uint32_t crc, uint64_t offset,
                            void *info) {
  return ObservePublicFile("Unity.LoadFromFile.public", 0, filePublic, path,
                           crc, offset, info);
}
void *__fastcall FileAsyncPublic(void *path, uint32_t crc, uint64_t offset,
                                 void *info) {
  return ObservePublicFile("Unity.LoadFromFileAsync.public", 1, fileAsyncPublic,
                           path, crc, offset, info);
}
void *__fastcall Memory(void *array, uint32_t crc, void *info) {
#if defined(EIEM_DEMAND_LOADING_PROBE)
  void* replacement=nullptr;
  if(DemandLoadingProbe::SubmitCurrentHelper(crc,false,replacement))return replacement;
  DemandLoadingProbe::UnsupportedInput("memory-sync");
#else
  Observe([&] { CaptureMemory("Unity.LoadFromMemory", array); });
#endif
  return memory(array, crc, info);
}
void *__fastcall MemoryAsync(void *array, uint32_t crc, void *info) {
#if defined(EIEM_DEMAND_LOADING_PROBE)
  void* replacement=nullptr;
  if(DemandLoadingProbe::SubmitCurrentHelper(crc,true,replacement))return replacement;
  DemandLoadingProbe::UnsupportedInput("memory-async");
#else
  Observe([&] { CaptureMemory("Unity.LoadFromMemoryAsync", array); });
#endif
  return memoryAsync(array, crc, info);
}
void *__fastcall Stream(void *input, uint32_t crc, uint32_t bufferSize,
                        void *info) {
  ++streamCalls;
  Observe([&] {
    if (streamCalls <= 32)
      Log("[ENTRY-LOAD] event=Unity.LoadFromStream stream=%p crc=%u "
          "readBuffer=%u context=%s",
          input, crc, bufferSize, bundleContext ? bundleContext : "<none>");
  });
#if defined(EIEM_DEMAND_LOADING_PROBE)
  void* replacement=nullptr;
  if(DemandLoadingProbe::SubmitCurrentHelper(crc,false,replacement))return replacement;
  DemandLoadingProbe::UnsupportedInput("stream-sync");
#endif
  return stream(input, crc, bufferSize, info);
}
void *__fastcall StreamAsync(void *input, uint32_t crc, uint32_t bufferSize,
                             void *info) {
  ++streamCalls;
  Observe([&] {
    if (streamCalls <= 32)
      Log("[ENTRY-LOAD] event=Unity.LoadFromStreamAsync stream=%p crc=%u "
          "readBuffer=%u context=%s",
          input, crc, bufferSize, bundleContext ? bundleContext : "<none>");
  });
#if defined(EIEM_DEMAND_LOADING_PROBE)
  void* replacement=nullptr;
  if(DemandLoadingProbe::SubmitCurrentHelper(crc,true,replacement))return replacement;
  DemandLoadingProbe::UnsupportedInput("stream-async");
#endif
  return streamAsync(input, crc, bufferSize, info);
}

namespace RuntimeCharacterSurface {
void OwnerReleasing(void* root) noexcept;
void RestoreAllOutputs() noexcept;
}
namespace RuntimeGlobalCloth {
void OwnerReleasing(void* rootGo) noexcept;
}
namespace RuntimeStage {
bool OwnsNpcLod(void* target) noexcept;
bool IsSpawningStandIn() noexcept;
bool IsInLoadingOrTransition() noexcept;
uint64_t SceneTransitionRevision() noexcept;
}
#if !defined(EIEM_SPLIT_TU_BUILD)
namespace RuntimePerf {
bool IsSampling() noexcept;
bool IsAbTestRunning() noexcept;
void ResetIfActive() noexcept;
void BeginFrame(int frame, int64_t nowQpc, int64_t freq) noexcept;
void AddBucketTicks(EiemPerf::Bucket bucket, int64_t ticks) noexcept;
void EndFrame(int frame, int64_t nowQpc, bool modsHidden, bool inLoading, bool videoCg) noexcept;
void RecordDemandLoad(uint64_t bundleHash, const std::string& modsSummary, double prepareMs,
                      size_t openedHeaders, size_t preparedInputs, size_t materials,
                      double headerReadMs = 0.0, double materialBuildMs = 0.0,
                      double texturePrepMs = 0.0) noexcept;
void HandleCommand(EiemControlPanel::Action action) noexcept;
void PollSystemMemoryOffMainThread(bool force = false) noexcept;
}
#endif
#ifndef EIEM_ENTRY_RELEASE_KIND_DEFINED
enum class ReleaseKind : uint8_t {
  PartRelease,       // BaseModelViewPart / ComplexModelViewPart.ReleaseModel
  UIUnload,          // UIModelLoader.UnloadModel / Dispose
  HelperRelease,     // EntityRenderHelper.OnRelease / root change
  StageDespawn,      // RuntimeStage::SafeDestroySpawnedObject
  ReloadRetire,      // DemandGenerationReload::RetireOwnerBindings
  ProvisionalRetire, // UIComplete staged candidate
  DeadKeyPrune,      // PruneExpiredCaches: raw map key already destroyed/GC-collected (NEVER dereference!)
};
#endif
size_t NotifyOwnerReleasing(void* root, ReleaseKind kind) noexcept;
} // namespace Entry
#include "eiem_entry_skinning_observation.h"
#include "eiem_entry_capture_observation.h"
#if !defined(EIEM_SPLIT_TU_BUILD)
#include "eiem_entry_unity_api.h"
#include "eiem_entry_renderer_compositor.h"
#include "eiem_entry_force_lod.h"
#include "eiem_entry_runtime_shapes.h"
#include "eiem_entry_camera_fade.h"
#endif
#include "eiem_entry_reload_observation.h"
#include "eiem_entry_loading_observation.h"
#include "eiem_native_bundle_loader.h"
#include "eiem_entry_bundle_dependencies.h"
namespace Entry {
void CompleteRuleInput(void* request,void* bundle){NativeBundle::CompleteMemory(request,bundle,true);}
} // namespace Entry
#if !defined(EIEM_SPLIT_TU_BUILD)
#include "eiem_entry_prefab_owner_registry.h"
#endif
#include "eiem_entry_full_resource_reload.h"
#if !defined(EIEM_SPLIT_TU_BUILD)
#include "eiem_entry_physics_runtime.h"
#endif
#if defined(EIEM_DEMAND_LOADING_PROBE)
#include "eiem_entry_demand_loading_probe.h"
#endif
#if defined(EIEM_MESH_TARGET_PROBE) || defined(EIEM_MESH_NATIVE_ACCEPTANCE) || defined(EIEM_PREFAB_ADAPTATION_PROBE)
namespace Entry {
#if defined(EIEM_MESH_TARGET_PROBE)
#include "probes/eiem_entry_mesh_target_probe.h"
#endif
#if defined(EIEM_MESH_NATIVE_ACCEPTANCE)
#include "probes/eiem_entry_mesh_native_acceptance.h"
#endif
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
#include "probes/eiem_entry_prefab_adaptation_probe.h"
#endif
} // namespace Entry
#endif
#include "eiem_effect_debug.h"
#if !defined(EIEM_SPLIT_TU_BUILD)
#include "eiem_entry_material_animation.h"
#endif
#include "eiem_standalone_effect_mods.h"
#include "eiem_entry_author_transforms.h"
#include "eiem_entry_effect_attachments.h"
#if !defined(EIEM_SPLIT_TU_BUILD)
#include "eiem_entry_bone_animation.h"
#include "eiem_entry_cloth_layers.h"
#include "eiem_entry_game_animation_cloth.h"
#include "eiem_entry_game_face_animation.h"
#include "eiem_entry_game_bone_animation.h"
#include "eiem_entry_display_actor_pipeline.h"
#endif
#include "eiem_entry_native_author_resources.h"
#if !defined(EIEM_SPLIT_TU_BUILD)
#include "eiem_entry_stage_gizmo.h"
#include "eiem_entry_stage.h"
#include "eiem_entry_pointer.h"
#include "eiem_entry_camera_animation.h"
#include "eiem_entry_audio.h"
#include "eiem_entry_global_cloth.h"
#include "eiem_entry_global_bone_pose.h"
#include "eiem_entry_story.h"
#include "eiem_entry_character_surface.h"
#include "eiem_entry_perf_monitor.h"
#endif
namespace Entry {
size_t NotifyOwnerReleasing(void* root, ReleaseKind kind) noexcept {
  if (!root || !RuntimeShapes::Main()) return 0;
  thread_local std::set<void*> releasingRoots;
  if (!releasingRoots.insert(root).second) return 0;
  struct ReentrancyGuard {
    std::set<void*>& set;
    void* key;
    ~ReentrancyGuard() { set.erase(key); }
  } guard{releasingRoots, root};

  const bool deadKey = (kind == ReleaseKind::DeadKeyPrune);
  UnityApi::DeadReleasingKeyScope deadScope(root, deadKey);
  const bool provisional = (kind == ReleaseKind::ProvisionalRetire);
  const bool suspendOnly = (kind == ReleaseKind::ReloadRetire || provisional);
  const bool engaged = UnityApi::IsEngagedRoot(root);

  if (!provisional) {
    // 1. Stage & Pointer first: unconditionally detaches Unity-parented child stage props under root,
    //    releases any active 3D drag grab on this root, and evicts weatherSrcRoot / actorRegistry.
    RuntimeStage::OwnerReleasing(root, /*skipSlots=*/kind == ReleaseKind::StageDespawn);
    if (RuntimeControls::anyPointerConsumer) RuntimePointer::OwnerReleasing(root);
    if (engaged) {
      // 2. Effects & attachments: detaches EFF effect GameObjects & destroys author transform mounts.
      try { EffectDebug::OwnerReleasing(root); }
      catch (const std::exception& e) { Log("[EFFECT-NATIVE-CLEANUP-GAP] ownerRelease=%s", e.what()); }
      RuntimeAttachments::OwnerReleasing(root);
      // 3. GlobalBonePoses BEFORE GlobalCloth so GlobalCloth's InvalidateAnimationCloth -> RefreshRootCloth
      //    hits an O(1) miss instead of rescanning cloth chains on a dying skeleton, and BEFORE RuntimeBones::Forget.
      RuntimeGlobalBonePoses::OwnerReleasing(root);
      // 4. GlobalCloth: deactivates & destroys attached BeyondBoneCloth host nodes.
      RuntimeGlobalCloth::OwnerReleasing(root);
      // 4b. GameBones: cleans coreFaceOverrides, previewFaceOverrides, fallbackRigMetrics & DisplayPose.
      RuntimeGameBones::OwnerReleasing(root);
    }
  }
  // 5. CharacterSurface: detach surface material clones/MPBs/vis/PerDraw BEFORE RetireRenderer inspects slot 0.
  if (engaged) RuntimeCharacterSurface::OwnerReleasing(root);
  // 6. Single shared renderer walk: ONLY run GetComponentsInChildren<Renderer>(true) if this root
  //    (or a descendant under it) was actually engaged by a mod/compositor/material/bone binding!
  size_t visitedRenderers = 0;
  if (!deadKey && engaged && UnityApi::Alive(root) &&
      (!RuntimeShapes::bound.empty() || RuntimeMaterials::BoundCount() > 0 ||
       !RendererCompositor::Empty() || RuntimeBones::HasAnyBones())) {
    try {
      FullResourceReload::ForEachRenderer(root, [&](void* r) {
        auto bIt = RuntimeShapes::bound.find(r);
        const bool keepRetiredVis = !suspendOnly && bIt != RuntimeShapes::bound.end() && bIt->second.tracksNativeEnabled;
        RuntimeShapes::RetireRenderer(r, keepRetiredVis);
        if (suspendOnly) RuntimeMaterials::Suspend(r);
        else RuntimeMaterials::Forget(r);
        RendererCompositor::RetireRenderer(r, suspendOnly, keepRetiredVis);
        ++visitedRenderers;
      });
    } catch (const std::exception& e) {
      Log("[FULL-RELOAD-PART-GAP] notifyOwnerReleasingRenderers=%s", e.what());
    }
  }
  // 7. Owner-registry cleanup (kept intact on ReloadRetire/ProvisionalRetire until game release runs).
  if (!suspendOnly) {
    if (!deadKey && engaged && (kind == ReleaseKind::PartRelease || kind == ReleaseKind::UIUnload || kind == ReleaseKind::StageDespawn)) {
      FullResourceReload::ForgetHelperModels(root);
    }
    FullResourceReload::ForgetControlledClone(root);
    FullResourceReload::liveMaterialClones.erase(root);
    if (deadKey) UnityApi::EraseDeadEngagedRoot(root);
  }
  return visitedRenderers;
}
} // namespace Entry
#if !defined(EIEM_SPLIT_TU_BUILD)
#include "eiem_entry_animation_frame.h"
#endif
#include "eiem_entry_demand_generation_reload.h"
#if defined(EIEM_NATIVE_ANIMATION_PROBE) || defined(EIEM_MOD_ANIMATION_PROBE) || defined(EIEM_GAME_ANIMATION_ORDER_PROBE) || defined(EIEM_MESH_CLOTH_DRAW_PROBE) || defined(EIEM_SHAPE_DRAW_PROBE) || defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
namespace Entry {
#if defined(EIEM_NATIVE_ANIMATION_PROBE) || defined(EIEM_MOD_ANIMATION_PROBE)
#include "../tools/diagnostics/native_animation_probe.h"
#endif
#if defined(EIEM_MOD_ANIMATION_PROBE)
#include "../tools/diagnostics/mod_animation_probe.h"
#endif
#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
#include "../tools/diagnostics/game_animation_order_probe.h"
#endif
#if defined(EIEM_MESH_CLOTH_DRAW_PROBE)
#include "../tools/diagnostics/mesh_cloth_draw_probe.h"
#endif
#if defined(EIEM_SHAPE_DRAW_PROBE)
#include "../tools/diagnostics/shape_draw_probe.h"
#endif
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
#include "probes/eiem_entry_mesh_cloth_writeback.h"
#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
#include "../tools/diagnostics/mesh_cloth_runtime_probe.h"
#endif
#include "probes/eiem_entry_mesh_cloth_selection.h"
#endif
} // namespace Entry
#endif
#include "eiem_entry_reload.h"

namespace Entry {
void ProcessReloadRequests() {
  DemandLoadingProbe::Watchdog();
  DemandGenerationReload::FlushAppearance();
  namespace G = DemandGenerationReload;
  if (!toggleModsRequests.load() && !reload.load() &&
      G::comparisonTarget.load() == G::ComparisonTarget::None && !G::HasAppearanceRequest()) return;
  // Cover dequeue -> prepare -> candidate publication, including rejected requests.
  G::PrepareScope preparing;
  const bool toggle = (toggleModsRequests.exchange(0) & 1) != 0;
  const bool readConfig = reload.exchange(false);
  const auto target = G::comparisonTarget.exchange(G::ComparisonTarget::None);
  if (readConfig || toggle || target != G::ComparisonTarget::None || G::HasAppearanceRequest()) {
    if (FullResourceReload::enabled && DemandLoadingProbe::enabled.load())
      G::Prepare(toggle, readConfig, target);
    else Log("[DEMAND-F10-REJECT] phase=trigger reason=format3DemandRuntimeUnavailable previousGenerationRetained=1");
  }
}

void InstallHooks(void **assemblies, size_t count) {
#if defined(EIEM_SCRIPT_BINDING_PROBE)
  Observe([&]{
    auto module=GetModuleHandleW(L"UnityPlayer.dll");wchar_t path[32768]{};
    Require(module&&GetModuleFileNameW(module,path,32768)&&EiemScriptBindingProbe::Compatible(module),"script-binding probe Unity image signature differs");
    auto image=EiemDirectory::Read(std::filesystem::path(path));auto digest=EiemDirectory::Sha(image.data(),image.size());
    Require(EiemDirectory::Hex(digest.data(),digest.size())=="9AA9397A6C5EE4FA083EA379B81FF14019EEBA26A76D15446318D5947FB3D2D0","script-binding probe Unity SHA256 differs");
    auto output=gameDirectory/"plugin/script-binding-diagnostics"/("pid-"+std::to_string(GetCurrentProcessId())+".jsonl");
    Require(EiemScriptBindingProbe::Start(output,uintptr_t(module)),"script-binding probe output unavailable");
    if(!InstallAddress((char*)module+EiemScriptBindingProbe::bindingRva,"diagnostic-script-binding",(void*)EiemScriptBindingProbe::Binding,(void**)&EiemScriptBindingProbe::original)){
      EiemScriptBindingProbe::Stop();throw std::runtime_error("script-binding probe hook failed");
    }
    Log("[DEBUG-scriptbind-READY] output=%s targets=SphereCollider,EmotionShaderSyncMono eventLimit=512 nativeCallsAdded=0 mutations=0",output.u8string().c_str());
  });
#endif
  UnityApi::Bind(assemblies, count);
  RendererCompositor::Install(assemblies, count);
  RuntimeShapes::InstallOptional(assemblies,count);
  PhysicsRuntime::Install(assemblies,count);
  // Arm depends on the capture completion trampoline. Finish that binding
  // before enabling controls, memory submission, or file interception.
  CaptureObservation::InstallOptional(assemblies, count);
  RuntimeShapes::Arm();
  NativeBundle::Install(assemblies,count);
  StartupDependencies::Install(assemblies,count);
#if defined(EIEM_DEMAND_LOADING_PROBE)
  auto demandVfs=FindClass("Beyond.VFS","VirtualFileSystem",assemblies,count);
  auto demandHash=FindClass("Beyond.Resource","StringPathHash",assemblies,count);
  if(HashAbi(demandHash)) {
    Install(demandVfs,"LoadBundleFromFile",{vfsPathType},"UnityEngine.AssetBundle",false,(void*)Vfs,(void**)&vfs);
    Install(demandVfs,"LoadBundleFromFileAsync",{vfsPathType},"UnityEngine.AssetBundleCreateRequest",false,(void*)VfsAsync,(void**)&vfsAsync);
    Install(demandVfs,"LoadBundleFromFile",{vfsPathType,"Beyond.VFS.EFileLoaderPosType&","System.UInt32"},"UnityEngine.AssetBundle",false,(void*)VfsPos,(void**)&vfsPos);
    Install(demandVfs,"LoadBundleFromFileAsync",{vfsPathType,"Beyond.VFS.EFileLoaderPosType&","System.UInt32"},"UnityEngine.AssetBundleCreateRequest",false,(void*)VfsAsyncPos,(void**)&vfsAsyncPos);
  }
#endif
  auto bundleClass = FindClass("UnityEngine", "AssetBundle", assemblies, count);
  auto requestClass = FindClass("UnityEngine", "AssetBundleCreateRequest", assemblies, count);
#if defined(EIEM_DIAGNOSTICS)
  auto vfsClass =
      FindClass("Beyond.VFS", "VirtualFileSystem", assemblies, count);
  auto readClass =
      FindClass("Beyond.VFS", "VFSFileReadStream", assemblies, count);
  auto hashClass =
      FindClass("Beyond.Resource", "StringPathHash", assemblies, count);
  auto mappingClass =
      FindClass("Beyond.Resource", "StringPathHashBinary", assemblies, count);
#endif
#if defined(EIEM_DIAGNOSTICS) || defined(EIEM_DEMAND_LOADING_PROBE)
  auto helperClass =
      FindClass("Beyond.VFS", "UnityFileLoaderHelper", assemblies, count);
  auto helperStreamClass =
      FindClass("Beyond.VFS", "UnityStreamingFileHelper", assemblies, count);
  auto helperPersistClass =
      FindClass("Beyond.VFS", "UnityPersistFileHelper", assemblies, count);
  auto posClass =
      FindClass("Beyond.VFS", "EFileLoaderPosType", assemblies, count);
#if defined(EIEM_DIAGNOSTICS)
  Inventory(vfsClass, "VirtualFileSystem");
  Inventory(readClass, "VFSFileReadStream");
  Inventory(bundleClass, "AssetBundle");
  Inventory(helperClass, "UnityFileLoaderHelper");
  Inventory(helperStreamClass, "UnityStreamingFileHelper");
  Inventory(helperPersistClass, "UnityPersistFileHelper");
#endif
  if (LoaderPosAbi(posClass)) {
    Install(helperClass, "ReadAssetBundle",
            {"System.String", "System.String", "System.UInt64",
             "Beyond.VFS.EFileLoaderPosType", "System.UInt32"},
            "UnityEngine.AssetBundle", true, (void *)Helper, (void **)&helper);
    Install(helperClass, "ReadAssetBundleAsync",
            {"System.String", "System.String", "System.UInt64",
             "Beyond.VFS.EFileLoaderPosType", "System.UInt32"},
            "UnityEngine.AssetBundleCreateRequest", true, (void *)HelperAsync,
            (void **)&helperAsync);
  }
  for (auto candidate : {std::make_pair(helperStreamClass, false),
                         std::make_pair(helperPersistClass, true)}) {
    bool persist = candidate.second;
    Install(
        candidate.first,
        persist ? "ReadPersistAssetBundle" : "ReadStreamAssetBundle",
        {"System.String", "System.String", "System.UInt64", "System.UInt32"},
        "UnityEngine.AssetBundle", true,
        persist ? (void *)HelperPersist : (void *)HelperStream,
        persist ? (void **)&helperPersist : (void **)&helperStream);
    Install(
        candidate.first,
        persist ? "ReadPersistAssetBundleAsync" : "ReadStreamAssetBundleAsync",
        {"System.String", "System.String", "System.UInt64", "System.UInt32"},
        "UnityEngine.AssetBundleCreateRequest", true,
        persist ? (void *)HelperPersistAsync : (void *)HelperStreamAsync,
        persist ? (void **)&helperPersistAsync : (void **)&helperStreamAsync);
  }
#endif
#if defined(EIEM_DIAGNOSTICS)
  if (HashAbi(hashClass)) {
    Install(hashClass, "get_path", {}, "System.String", false,
            (void *)HashGetPath, (void **)&hashGetPath);
    Install(mappingClass, "GetMappingStrByHash",
            {"System.Int64", "System.String&"}, "System.Boolean", false,
            (void *)HashMap, (void **)&hashMap);
    Install(vfsClass, "LoadBundleFromFile", {vfsPathType},
            "UnityEngine.AssetBundle", false, (void *)Vfs, (void **)&vfs);
    Install(vfsClass, "LoadBundleFromFileAsync", {vfsPathType},
            "UnityEngine.AssetBundleCreateRequest", false, (void *)VfsAsync,
            (void **)&vfsAsync);
    Install(vfsClass, "LoadBundleFromFile",
            {vfsPathType, "Beyond.VFS.EFileLoaderPosType&", "System.UInt32"},
            "UnityEngine.AssetBundle", false, (void *)VfsPos, (void **)&vfsPos);
    Install(vfsClass, "LoadBundleFromFileAsync",
            {vfsPathType, "Beyond.VFS.EFileLoaderPosType&", "System.UInt32"},
            "UnityEngine.AssetBundleCreateRequest", false, (void *)VfsAsyncPos,
            (void **)&vfsAsyncPos);
    Install(vfsClass, "GetAssetStream", {vfsPathType}, "System.IO.Stream",
            false, (void *)GetStreamHash, (void **)&getStreamHash);
    Install(vfsClass, "GetAssetStream",
            {vfsPathType, "Beyond.VFS.EFileLoaderPosType&"}, "System.IO.Stream",
            false, (void *)GetStreamHashPos, (void **)&getStreamHashPos);
  } else {
    Log("[ENTRY-HOOK] hash VFS observers rejected: unsupported StringPathHash "
        "ABI");
  }
  Install(vfsClass, "GetAssetStream", {"System.String"}, "System.IO.Stream",
          false, (void *)GetStream, (void **)&getStream);
  Install(readClass, "Read", {"System.Byte[]", "System.Int32", "System.Int32"},
          "System.Int32", false, (void *)Read, (void **)&read);
  Install(readClass, "Read", {"System.Span<System.Byte>"}, "System.Int32",
          false, (void *)ReadSpan, (void **)&readSpan);
#endif
  Install(bundleClass, "LoadFromFile_Internal",
          {"System.String", "System.UInt32", "System.UInt64"},
          "UnityEngine.AssetBundle", true, (void *)File, (void **)&file);
  Install(bundleClass, "LoadFromFileAsync_Internal",
          {"System.String", "System.UInt32", "System.UInt64"},
          "UnityEngine.AssetBundleCreateRequest", true, (void *)FileAsync,
          (void **)&fileAsync);
  // AOT public wrappers inline the icall dispatch and bypass the _Internal
  // method pointers. Resolve their real signatures, never a fixed file RVA.
  Install(bundleClass, "LoadFromFile",
          {"System.String", "System.UInt32", "System.UInt64"},
          "UnityEngine.AssetBundle", true, (void *)FilePublic,
          (void **)&filePublic);
  Install(bundleClass, "LoadFromFileAsync",
          {"System.String", "System.UInt32", "System.UInt64"},
          "UnityEngine.AssetBundleCreateRequest", true, (void *)FileAsyncPublic,
          (void **)&fileAsyncPublic);
  Install(requestClass, "get_assetBundle", {}, "UnityEngine.AssetBundle", false,
          (void*)RequestBundle, (void**)&requestBundle);
  Install(bundleClass, "LoadAsset", {"System.String", "System.Type"}, "UnityEngine.Object", false,
          (void*)LoadAsset, (void**)&loadAsset);
#if defined(EIEM_DIAGNOSTICS) || defined(EIEM_DEMAND_LOADING_PROBE)
  Install(bundleClass, "LoadFromMemory_Internal",
          {"System.Byte[]", "System.UInt32"}, "UnityEngine.AssetBundle", true,
          (void *)Memory, (void **)&memory);
  Install(bundleClass, "LoadFromMemoryAsync_Internal",
          {"System.Byte[]", "System.UInt32"},
          "UnityEngine.AssetBundleCreateRequest", true, (void *)MemoryAsync,
          (void **)&memoryAsync);
  Install(bundleClass, "LoadFromStreamInternal",
          {"System.IO.Stream", "System.UInt32", "System.UInt32"},
          "UnityEngine.AssetBundle", true, (void *)Stream, (void **)&stream);
  Install(bundleClass, "LoadFromStreamAsyncInternal",
          {"System.IO.Stream", "System.UInt32", "System.UInt32"},
          "UnityEngine.AssetBundleCreateRequest", true, (void *)StreamAsync,
          (void **)&streamAsync);
#endif
  // Optional diagnostics must never prevent validated inputs from being
  // published, nor unwind the production startup and thread-detach sequence.
  EntryCameraFade::InstallOptional(assemblies,count);
  EntryForceLod::InstallOptional(assemblies,count);
#if defined(EIEM_DIAGNOSTICS)
  ReloadObservation::InstallOptional(assemblies,count);
  LoadingObservation::InstallOptional(assemblies,count);
#endif
  FullResourceReload::Install(assemblies,count);
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
  MeshClothWriteback::Install(assemblies,count);
  MeshClothSelection::Install(assemblies,count);
#endif
  RuntimeStory::Install(assemblies,count);
  RuntimeCharacterSurface::Install(assemblies,count);
  RuntimeGameBones::Install(assemblies,count);
  RuntimeStageGizmo::Install(assemblies,count);
  RuntimeStage::InstallOptional(assemblies,count);
  RuntimeCamera::InstallOptional(assemblies,count);
  RuntimeAudio::InstallOptional(assemblies,count);
  RuntimeGlobalCloth::Bind(assemblies,count);
  RuntimeGlobalBonePoses::Bind(assemblies,count);
#if defined(EIEM_GAME_ANIMATION_ORDER_PROBE)
  GameAnimationOrderProbe::Install(assemblies,count);
#endif
#if defined(EIEM_DEMAND_LOADING_PROBE)
  DemandLoadingProbe::Install(assemblies,count);
#endif
#if defined(EIEM_MESH_TARGET_PROBE)
  MeshTargetProbe::Install(assemblies,count);
#endif
#if defined(EIEM_MESH_NATIVE_ACCEPTANCE)
  MeshNativeAcceptance::Install(assemblies,count);
#endif
  EffectDebug::Install(assemblies,count);
  RuntimeMaterials::Install(assemblies,count);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  DemandLoadingProbe::BindMaterialSwitch(RuntimeMaterials::enabled&&RendererCompositor::materialHooksEnabled);
#endif
#if defined(EIEM_PREFAB_ADAPTATION_PROBE)
  PrefabAdaptationProbe::InstallOptional(assemblies,count);
#endif
#if defined(EIEM_DIAGNOSTICS)
  SkinningObservation::StartOptionalReadback([&] {
    SkinningObservation::InstallReadback(assemblies, count);
  });
#endif
#if defined(EIEM_DEMAND_LOADING_PROBE) && defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  const bool demandReplacementArmed=DemandLoadingProbe::enabled.load()&&DemandLoadingProbe::sharedInputsEnabled.load();
#else
  const bool demandReplacementArmed=false;
#endif
  ApplyEntryHookBatch();
  Log("[ENTRY-READY] installed=%zu vfs=%d memory=%d file=%d stream=%d read=%d "
      "publicFile=%d helper=%d "
      "replacementArmed=%d demandReplacementArmed=%d controlArmed=%d ruleMemoryArmed=%d "
      "RenderDocRequested=0",
      installed.size(), !!vfsPos || !!vfs, !!memory || !!memoryAsync,
      !!file || !!fileAsync || !!filePublic || !!fileAsyncPublic,
      !!stream || !!streamAsync, !!read || !!readSpan,
      !!filePublic || !!fileAsyncPublic,
      !!helper || !!helperAsync || !!helperStream || !!helperStreamAsync ||
          !!helperPersist || !!helperPersistAsync,
      int(demandReplacementArmed),
      int(demandReplacementArmed),
      0, 0);
}
DWORD WINAPI ProcessJobs(void *) {
  for (;;) {
    WaitForSingleObject(queueEvent, 1000);
    ProcessReloadRequests();
    RuntimeStage::ProcessAuthorBundleInput();
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    DemandLoadingProbe::ProcessMaterialSwitchJobs();
#endif
#if defined(EIEM_DIAGNOSTICS)
    for (;;) {
      Job job;
      {
        std::lock_guard<std::mutex> lock(queueMutex);
        if (jobs.empty())
          break;
        job = std::move(jobs.front());
        jobs.pop_front();
        queuedBytes -= job.bytes.size();
      }
      try {
        if (!job.physicalPath.empty()) {
          job.bytes = EiemNativeInput::EndfieldInput::Snapshot(job.physicalPath,
                                                               job.offset);
          Require(!job.expectedBytes || job.bytes.size() == job.expectedBytes,
                  "diagnostic selected range size differs from current input");
          ++fileSnapshots;
          Log("[ENTRY-SNAPSHOT] input=%u path=%s offset=%llu bytes=%zu "
              "origin=independent-disk-read nativeReadBufferOwned=0",
              job.id, job.physicalPath.u8string().c_str(), job.offset,
              job.bytes.size());
        }
        auto hash = Sha(job.bytes.data(), job.bytes.size());
        auto folder = sessionDirectory;
        std::filesystem::create_directories(folder);
        auto output =
            folder /
            ("input-" + std::to_string(job.id) +
             (EiemNativeInput::EndfieldInput::Recognized(job.bytes) ? ".vfs"
                                                                    : ".ab"));
        std::ofstream out(output, std::ios::binary | std::ios::trunc);
        out.write((const char *)job.bytes.data(), job.bytes.size());
        Require(bool(out), "capture disk write failed");
        out.close();
        auto assets = EiemNativeInput::Inspect(job.bytes);
        auto packages = job.graph;
        size_t matches = 0;
        for (const auto &asset : assets)
          if (packages)
            for (const auto &package : *packages) {
              Identity id{asset.path, asset.asset};
              auto rule = package.targetIndex.find(id);
              if (rule != package.targetIndex.end()) {
                Require(asset.classId == 43,
                        "matched identity is not a native Mesh");
                const auto &replacement = package.rules.at(rule->second);
                for (const auto &partId : replacement.parts) {
                  const auto &mesh =
                      package.meshes.at(package.parts.at(partId).mesh);
                  Require(package.resources.at(mesh.resource)->type ==
                              asset.type,
                          "matched native Mesh schema hash is incompatible: " +
                              partId);
                }
                ++matches;
                Log("[ENTRY-MATCH] input=%u mod=%s rule=%s path=%s asset=%s "
                    "cab=%s pathId=%lld "
                    "typeHash=%s generation=%u replacement=0",
                    job.id, package.id.c_str(), rule->second.c_str(),
                    asset.path.c_str(), asset.asset.c_str(), asset.cab.c_str(),
                    (long long)asset.pathId, Hex(asset.type.data(), 16).c_str(),
                    job.generation);
              }
            }
        Log("[ENTRY-CAPTURE] input=%u kind=%s bytes=%zu sha256=%s assets=%zu "
            "meshMatches=%zu "
            "origin=%s file=%s generation=%u graphReady=%d replacement=0",
            job.id, job.kind.c_str(), job.bytes.size(),
            Hex(hash.data(), 32).c_str(), assets.size(), matches,
            job.origin.c_str(), output.u8string().c_str(), job.generation,
            !!packages);

      } catch (const std::exception &e) {
        Log("[ENTRY-CAPTURE] input=%u rejected reason=%s origin=%s", job.id,
            e.what(), job.origin.c_str());
      }
    }
#endif
  }
}
DWORD StartImpl() {
  wchar_t executable[32768] = {};
  GetModuleFileNameW(nullptr, executable, _countof(executable));
  gameDirectory = std::filesystem::path(executable).parent_path();
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  EiemNativeRandomAccess::snapshotDirectory = gameDirectory / "plugin" / ".eff-cache" / "snapshots";
#endif
#if defined(EIEM_DIAGNOSTICS)
  FILETIME created{}, exited{}, kernel{}, user{};
  Require(
      GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user),
      "process creation time unavailable");
  char runName[80];
  snprintf(runName, sizeof(runName), "run-%lu-%08lX%08lX",
           GetCurrentProcessId(), created.dwHighDateTime,
           created.dwLowDateTime);
  sessionDirectory =
      gameDirectory / "plugin" / "resource-input-diagnostics" / runName;
  std::filesystem::create_directories(sessionDirectory);
  auto logPath = sessionDirectory / "entry.log";
  logFile = OpenLog(logPath, true);
#else
  std::filesystem::create_directories(gameDirectory / "plugin");
  auto logPath = gameDirectory / "plugin" / "eff_log.txt";
  OpenRuntimeLog(logPath.parent_path());
#endif
  if (!logFile) {
#if defined(EIEM_DIAGNOSTICS)
    OutputDebugStringA("EFF entry log could not be opened; observer "
                       "initialization cancelled\n");
    return 1;
#else
    OutputDebugStringA("EFF entry log unavailable; continuing mod runtime without file log\n");
#endif
  }
#if defined(EIEM_DIAGNOSTICS)
  logMirror = OpenLog(gameDirectory / "plugin" / "eff_log.txt");
#endif
  Log("[BUILD] resource-directory-entry %s %s pid=%lu effVersion=" EIEM_VERSION " package-contract=structures "
#if defined(EIEM_FORMAT3_RUNTIME)
      "mode=format3-runtime compiledBackend=disabled replacementApplied=before-deserialize",
#elif defined(EIEM_DEMAND_LOADING_PROBE) && defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
      "mode=demand-native-acceptance compiledBackend=disabled replacementApplied=before-deserialize",
#elif defined(EIEM_DEMAND_LOADING_PROBE)
      "mode=demand-loading-observation compiledBackend=disabled replacementApplied=0",
#elif defined(EIEM_MESH_TARGET_PROBE)
      "mode=mesh-target-matching compiledBackend=disabled replacementApplied=0",
#else
      "mode=serialized-loading-input startup=initializing replacement=not-yet-armed",
#endif
      __DATE__, __TIME__, GetCurrentProcessId());
  Log("[ENTRY-LOG] file=%s diagnostics=%d rotating=%d",
      logPath.filename().u8string().c_str(), !!logMirror, int(runtimeLogging.load()));
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  Log("[DEMAND-SNAPSHOT-STORAGE] directory=%s",
      EiemNativeRandomAccess::snapshotDirectory.u8string().c_str());
#endif
  // Start scanning author mod declarations from disk concurrently with the
  // GameAssembly.dll / VFS readiness wait (LoadInitialPackages uses zero IL2CPP APIs).
  std::exception_ptr initialLoadError;
  std::thread initialLoadThread([&]{
    try { LoadInitialPackages(); }
    catch (...) { initialLoadError = std::current_exception(); }
  });
  struct InitialLoadJoiner {
    std::thread& th;
    ~InitialLoadJoiner() { if (th.joinable()) th.join(); }
  } initialLoadJoiner{initialLoadThread};
  while (!GetModuleHandleW(L"GameAssembly.dll"))
    Sleep(100);
  // Preserve the startup timing verified by the previous game run. Module
  // presence and assembly enumeration alone do not prove VFS/hotfix readiness.
  Sleep(3000);
  if (!Resolve()) {
    Log("[ENTRY-FATAL] IL2CPP exports unavailable");
    return 1;
  }
  void **assemblies = nullptr;
  size_t count = 0;
  ManagedAttachment managed;
  for (unsigned attempt = 0; attempt < 500; ++attempt) {
    auto domain = il2cpp_domain_get();
    if (domain)
      managed.Attach(domain);
    if (domain)
      assemblies = il2cpp_domain_get_assemblies(domain, &count);
    if (assemblies && count)
      break;
    Sleep(20);
  }
  if (!assemblies || !count) {
    Log("[ENTRY-FATAL] IL2CPP assemblies unavailable");
    return 1;
  }
  if (!il2cpp_free || !il2cpp_method_get_flags || !il2cpp_method_get_param ||
      !il2cpp_method_get_return_type) {
    Log("[ENTRY-FATAL] exact signature exports unavailable");
    return 1;
  }
  queueEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  if (!queueEvent) {
    Log("[ENTRY-FATAL] queue event failed err=%lu", GetLastError());
    return 1;
  }
  auto status = MH_Initialize();
  if (status != MH_OK) {
    Log("[ENTRY-FATAL] MinHook init status=%d", (int)status);
    return 1;
  }
  // Ensure author-compiled rules finished loading before installing game loading hooks.
  if (initialLoadThread.joinable()) initialLoadThread.join();
  if (initialLoadError) std::rethrow_exception(initialLoadError);
#if defined(EIEM_DIAGNOSTICS)
  Observe([] { LoadSnapshotSelection(); });
#endif
  InstallHooks(assemblies, count);
  RuntimeControls::collectLiveCharacters=[]()->std::set<std::string>{
    std::set<std::string> live;
    auto addPath=[&](const std::string& raw){
      if(raw.empty())return;
      auto code=EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(raw));
      if(!code.empty())live.insert(std::move(code));
    };
    for(const auto& [k,part]:FullResourceReload::liveParts)
      if(RuntimeShapes::Alive(part.root.Get()))addPath(part.path);
    for(const auto& [k,ui]:FullResourceReload::liveUIModels)
      if(RuntimeShapes::Alive(ui.root.Get()))addPath(ui.path);
    for(const auto& [k,clone]:FullResourceReload::liveControlledClones)
      if(RuntimeShapes::Alive(clone.root.Get()))addPath(clone.path);
    RuntimeStage::CollectCachedSquadCharacters(live);
    return live;
  };
  managed.Detach();
  if(!RuntimeControls::panel.Read()) RuntimeControls::PublishPanel();
  RuntimeControls::panel.guiSettingsPath=gameDirectory/"plugin"/"eff_ui.ini";
  EiemForceLod::LoadSavedOptions(RuntimeControls::panel.guiSettingsPath,RuntimeControls::panel.forceLod);
  RuntimeControls::panel.logDirectory=logPath.parent_path().u8string();
  RuntimeControls::panel.requestAppearance=DemandGenerationReload::RequestAppearance;
  RuntimeControls::panel.requestAllCharactersAppearance=DemandGenerationReload::RequestAllCharactersAppearance;
  RuntimeControls::panel.diagnostic=[](const std::string& message){Log("[CONTROL-PANEL-GRAPHICS] %s",message.c_str());};
#if defined(EIEM_SPLIT_TU_BUILD)
  HANDLE panelThread=CreateThread(nullptr,0,EiemControlPanel::RunWindowThread,&RuntimeControls::panel,0,nullptr);
#else
  HANDLE panelThread=CreateThread(nullptr,0,EiemControlPanel::Window::Run,&RuntimeControls::panel,0,nullptr);
#endif
  if(panelThread) {CloseHandle(panelThread);Log("[CONTROL-PANEL] workerStarted=1 shortcut=gui selectedModOnly=1");}
  else {RuntimeControls::panel.failed=true;Log("[CONTROL-PANEL-GAP] workerStartFailed=%lu",GetLastError());}
  Log("[ENTRY-LIFETIME] startup thread detached; poller=Win32-only "
      "worker=native-parser-only");
  HANDLE worker = CreateThread(nullptr, 0, ProcessJobs, nullptr, 0, nullptr);
  if (worker)
    CloseHandle(worker);
  else
    Log("[ENTRY-FATAL] evidence worker failed err=%lu", GetLastError());
#if !defined(EIEM_MESH_TARGET_PROBE) && (!defined(EIEM_DEMAND_LOADING_PROBE) || defined(EIEM_DEMAND_NATIVE_ACCEPTANCE))
  RuntimeAttachments::PrepareDiskReload(false);
#endif
  EiemControlPanel::Shortcut reloadKey, guiKey, toggleModsKey;
  EiemControlPanel::GuiShortcuts customGuiKeys;
  EiemShortcutInput::Sampler shortcutInput;
#if defined(EIEM_DIAGNOSTICS)
  ULONGLONG report = GetTickCount64();
#endif
  for (;;) {
    HWND window = GetForegroundWindow();
    DWORD process = 0;
    if (window)
      GetWindowThreadProcessId(window, &process);
    if(process==GetCurrentProcessId() && window!=RuntimeControls::panel.window.load() &&
       !(GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_TOOLWINDOW)) RuntimeControls::panel.gameWindow=window;
    const auto config=settings.Get();
    EiemShortcutInput::WatchVk(config.gui.vk);
    EiemShortcutInput::WatchVk(config.reload.vk);
    EiemShortcutInput::WatchVk(config.toggleMods.vk);
    const auto inputFeatures=EiemShortcutInput::modFeatures.load(std::memory_order_relaxed)|
      EiemShortcutInput::FeatureFor(config.gui.vk)|EiemShortcutInput::FeatureFor(config.reload.vk)|
      EiemShortcutInput::FeatureFor(config.toggleMods.vk);
    shortcutInput.Poll(active && process==GetCurrentProcessId() && !RuntimeControls::panel.editingText.load(),inputFeatures);
    const bool cgBlocked=RuntimeControls::panel.videoCgActive.load(std::memory_order_relaxed);
    const bool allowHotkeys=active && process==GetCurrentProcessId() && !cgBlocked;
    auto gui=config.gui;
    bool guiPhysical=RuntimeControls::ShortcutDown(gui);
    if(guiKey.Press(gui,guiPhysical,allowHotkeys)) {
      const bool open=!RuntimeControls::panel.open.load();
      // Keep the request on disk before the worker can enter Win32 or D3D.
      Log("[CONTROL-PANEL-REQUEST] requestedOpen=%d vk=%u modifiers=%u",int(open),gui.vk,gui.modifiers);
      RuntimeControls::panel.open=open;
      RuntimeControls::panel.WakeUi();
    }
    if(!active) RuntimeControls::panel.Close();
    auto shortcut=config.reload;
    bool physical=RuntimeControls::ShortcutDown(shortcut);
    customGuiKeys.Poll(RuntimeControls::panel,gui,shortcut,
      allowHotkeys && !RuntimeControls::panel.editingText,RuntimeControls::ShortcutDown,config.toggleMods);
    const bool abRunning=RuntimePerf::IsAbTestRunning();
    if(toggleModsKey.Press(config.toggleMods,RuntimeControls::ShortcutDown(config.toggleMods),
        allowHotkeys && !RuntimeControls::panel.editingText && !abRunning)) {
      ++toggleModsRequests;
      SetEvent(queueEvent);
      Log("[ENTRY-MOD-VISIBILITY] transaction=queued");
    }
    if (reloadKey.Press(shortcut,physical,allowHotkeys && !abRunning)) {
      reloadClock.store(NativeBundle::Clock());
      reload.store(true);
      SetEvent(queueEvent);
      Log("[ENTRY-RELOAD] requested vk=%u modifiers=%u transaction=queued",shortcut.vk,shortcut.modifiers);
    }
#if defined(EIEM_DIAGNOSTICS)
    auto now = GetTickCount64();
    if (now - report >= 10000) {
      report = now;
      Log("[ENTRY-COUNTERS] vfs=%llu reads=%llu memory=%llu file=%llu "
          "stream=%llu samples=%u "
          "captures=%u generation=%u publicFile=%llu "
          "helperSync=%llu helperAsync=%llu streamingSync=%llu "
          "streamingAsync=%llu "
          "persistSync=%llu persistAsync=%llu",
          vfsCalls.load(), readCalls.load(), memoryCalls.load(),
          fileCalls.load(), streamCalls.load(), inputSamples.load(),
          captures.load(), generation.load(), publicFileCalls.load(),
          helperCalls[0].load(), helperCalls[1].load(), helperCalls[2].load(),
          helperCalls[3].load(), helperCalls[4].load(), helperCalls[5].load());
      Log("[ENTRY-SNAPSHOT-COUNTERS] requested=%u complete=%u limit=12",
          fileSnapshotRequests.load(), fileSnapshots.load());
      Log("[ENTRY-SUBMIT-COUNTERS] submitted=0 bundlesReturned=0 assetsReturned=0 "
          "controlsBound=%u dynamicRegistrationVerified=0", RuntimeShapes::boundCount.load());
      Observe([&]{LoadingObservation::Counters();});
    }
#endif
    RuntimePerf::PollSystemMemoryOffMainThread();
    RuntimeControls::preferences.Flush(Log);
    EiemLoadPerformance::Flush();
    if (runtimeLogging.load(std::memory_order_relaxed)) WriteLogBatch();
    else FlushDiagnosticLog();
    Sleep(25);
  }
}
DWORD WINAPI Start(void *) {
  try {
    return StartImpl();
  } catch (const std::exception &e) {
    Log("[ENTRY-FATAL] startup rejected reason=%s", e.what());
    return 1;
  } catch (...) {
    Log("[ENTRY-FATAL] startup rejected unknown C++ exception");
    return 1;
  }
}
} // namespace Entry

void Log(const char *format, ...) {
  const bool runtime = Entry::runtimeLogging.load(std::memory_order_acquire);
  if (runtime && Entry::DetailLog(format) && !Entry::settings.DetailedDiagnostics()) return;
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::Logging);
  // Use thread_local buffers on the normal path to avoid a 16.5 KB stack probe per Log() call,
  // with a small stack fallback if a recursive Log() ever fires on the same thread.
  thread_local bool inLog = false;
  thread_local char tlsLine[8192];
  thread_local char tlsRecord[8288];
  char fallbackLine[1024];
  char fallbackRecord[1120];
  const bool useTls = !inLog;
  struct LogDepthGuard { bool active; bool& flag; ~LogDepthGuard() { if (active) flag = false; } } guard{useTls, inLog};
  if (useTls) inLog = true;
  char *line = useTls ? tlsLine : fallbackLine;
  const size_t lineCap = useTls ? sizeof(tlsLine) : sizeof(fallbackLine);
  char *record = useTls ? tlsRecord : fallbackRecord;
  const size_t recordCap = useTls ? sizeof(tlsRecord) : sizeof(fallbackRecord);
  va_list args;
  va_start(args, format);
  vsnprintf(line, lineCap, format, args);
  va_end(args);
#if defined(EIEM_LOAD_PERF)
  // Separate the measurement report's own synchronous writes from game/event
  // logging, including reports passed through Log("%s", ...).
  if(!strncmp(line,"[DEBUG-loadperf]",16))performance.stage=EiemLoadPerformance::DiagnosticLogging;
#endif
  SYSTEMTIME now;
  GetLocalTime(&now);
  const int size = snprintf(record, recordCap, "[%02u:%02u:%02u.%03u] [pid=%lu tid=%lu] %s\n",
                            now.wHour, now.wMinute, now.wSecond, now.wMilliseconds,
                            GetCurrentProcessId(), GetCurrentThreadId(), line);
  if (size <= 0 || static_cast<size_t>(size) >= recordCap) return;
  if (runtime) {
    if (Entry::ImmediateLog(line)) {
      Entry::WriteLogBatch(std::string_view(record, size), true, !strncmp(line, "[BUILD]", 7));
      return;
    }
    std::lock_guard<std::mutex> queue(Entry::logQueueMutex);
    if (Entry::logQueue.size() + size <= Entry::logQueueLimit)
      Entry::logQueue.append(record, size);
    else
      ++Entry::logDropped;
    Entry::logQueueDirty.store(true, std::memory_order_release);
    return;
  }
  std::lock_guard<std::mutex> lock(Entry::logMutex);
  if (!Entry::logFile) return;
  const bool immediate = Entry::ImmediateLog(line);
  for (auto output : {Entry::logFile, Entry::logMirror}) {
    if (!output) continue;
    fwrite(record, 1, size, output);
    if (immediate) fflush(output);
  }
  if (immediate || !Entry::diagnosticLogDirty.exchange(true, std::memory_order_acq_rel))
    Entry::logFlushClock = GetTickCount64();
  if (immediate) Entry::diagnosticLogDirty.store(false, std::memory_order_release);
}
AP_PluginInfo info = {APPLEPIE_PLUGIN_API_VERSION, "eff",     "EFF",
                      "Resource input validation", "eff.ini", true};
APPLEPIE_PLUGIN_EXPORT AP_PluginInfo *AP_GetPluginInfo() { return &info; }
APPLEPIE_PLUGIN_EXPORT bool AP_PluginEnable() {
  Entry::active = true;
  Log("[ENTRY] enabled");
  Entry::EntryCameraFade::Report();
  Entry::EntryForceLod::Report();
  return true;
}
APPLEPIE_PLUGIN_EXPORT bool AP_PluginDisable() {
  Entry::active = false;
#if defined(EIEM_EFFECTS_DEBUG)
  // Exported controls may be invoked from the host's worker thread. Native
  // effect retirement still belongs to the next Unity frame.
  if(Entry::EffectDebug::enabled)try{
    Entry::EffectDebug::Command command;command.op=Entry::EffectDebug::Op::Clear;
    Entry::EffectDebug::mailbox.Submit(std::move(command));
  }catch(const std::exception& e){Log("[EFFECT-DEBUG-CLEANUP-GAP] disableQueue=%s",e.what());}
#endif
  Entry::RuntimeControls::panel.Close();
  Log("[ENTRY] disabled");
  Entry::EntryCameraFade::Report();
  Entry::EntryForceLod::Report();
  return true;
}
APPLEPIE_PLUGIN_EXPORT bool AP_ReloadConfig() {
  Entry::reload = true;
  if (Entry::queueEvent)
    SetEvent(Entry::queueEvent);
  return true;
}
APPLEPIE_PLUGIN_EXPORT int AP_GetHotkeys(AP_HotkeyInfo *output, int maximum) {
  if(maximum<=0||!output)return 0;
  const auto config=Entry::settings.Get();
  // The host API exposes Win32 VKs only. Extended shortcuts are processed by EFF.
  const auto hostKey=[](EiemKeyChord chord){return chord.vk<=0xfe?int(chord.vk):0;};
  output[0]={"Reload Mod configuration","reload",hostKey(config.reload)};
  if(maximum>1)output[1]={"Open Mod controls","gui",hostKey(config.gui)};
  if(maximum>2)output[2]={"Toggle all Mods","toggle_mods",hostKey(config.toggleMods)};
  return std::min(maximum,3);
}
APPLEPIE_PLUGIN_EXPORT void AP_SetLanguage(const char *) {}
extern "C" __declspec(dllexport) unsigned EFF_ControlAbi() { return 2; }
extern "C" __declspec(dllexport) bool EFF_InvokeModBinding(const char* mod,const char* binding,const char* root) {
  try{return Entry::RuntimeControls::QueueExternalControl(EiemControlPanel::Action::ExternalInvoke,mod,binding,root,0);}
  catch(...){return false;}
}
extern "C" __declspec(dllexport) bool EFF_SetModControlValue(const char* mod,const char* variable,double value,const char* root) {
  try{return Entry::RuntimeControls::QueueExternalControl(EiemControlPanel::Action::ExternalValue,mod,variable,root,value);}
  catch(...){return false;}
}
static bool IsIgnoredAuxiliaryHostProcess() noexcept {
  wchar_t exePath[1024]{};
  const DWORD len = GetModuleFileNameW(nullptr, exePath, _countof(exePath));
  if (len == 0 || len >= _countof(exePath)) return false;
  const wchar_t* name = exePath;
  for (const wchar_t* p = exePath; *p; ++p) {
    if (*p == L'\\' || *p == L'/') name = p + 1;
  }
  auto containsCI = [](const wchar_t* hay, const wchar_t* needle) noexcept -> bool {
    for (const wchar_t* h = hay; *h; ++h) {
      const wchar_t* a = h;
      const wchar_t* b = needle;
      while (*a && *b) {
        wchar_t ca = (*a >= L'A' && *a <= L'Z') ? wchar_t(*a - L'A' + L'a') : *a;
        wchar_t cb = (*b >= L'A' && *b <= L'Z') ? wchar_t(*b - L'A' + L'a') : *b;
        if (ca != cb) break;
        ++a; ++b;
      }
      if (!*b) return true;
    }
    return false;
  };
  return containsCI(name, L"platformprocess") ||
         containsCI(name, L"qtwebengine") ||
         containsCI(name, L"crashhandler") ||
         containsCI(name, L"crashreport") ||
         containsCI(name, L"zfgamebrowser") ||
         containsCI(name, L"hgwebview");
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_DETACH) {
    EiemAudioEngine::processDetaching.store(true, std::memory_order_release);
    Entry::RuntimeShapes::managedAlive = false;
    Entry::RuntimeControls::panel.stopping = true;
    Entry::RuntimeControls::panel.WakeUi();
  }
  if (reason == DLL_PROCESS_ATTACH) {
    // Refuse attachment into sibling non-game helper processes (PlatformProcess.exe,
    // QtWebEngineProcess.exe, UnityCrashHandler64.exe) so they never lock eff.dll or
    // eff_log.lock or waste startup resources waiting for GameAssembly.dll.
    if (IsIgnoredAuxiliaryHostProcess()) return FALSE;
#if defined(_DLL)
    DisableThreadLibraryCalls(module);
#endif
    HANDLE thread = CreateThread(nullptr, 0, Entry::Start, nullptr, 0, nullptr);
    if (thread)
      CloseHandle(thread);
  }
  return TRUE;
}
