#pragma once
#include "eiem_file_io.h"
#include "eiem_global_settings.h"
#include <atomic>
#include <filesystem>
#include <memory>
#include <stdexcept>
class EiemEntrySettings {
  std::shared_ptr<const EiemGlobalConfig> published=std::make_shared<const EiemGlobalConfig>();
  std::atomic_bool detailedDiagnostics{false};
  std::atomic_bool disableCameraFade{false};
  std::atomic_bool disableOutline{false};
  std::atomic<int> forceLodMode{int(EiemForceLod::Mode::Off)};
  std::atomic_bool forceLodClothFace{true};
  std::atomic<uint64_t> revision{0};
  std::atomic<uint32_t> toggleModsVk{0};
  std::atomic<uint32_t> toggleModsModifiers{0};
 public:
  EiemGlobalConfig Get() const {return *std::atomic_load(&published);}
  bool DetailedDiagnostics() const noexcept {return detailedDiagnostics.load(std::memory_order_relaxed);}
  bool DisableCameraFade() const noexcept {return disableCameraFade.load(std::memory_order_relaxed);}
  bool DisableOutline() const noexcept {return disableOutline.load(std::memory_order_relaxed);}
  EiemForceLod::Mode ForceLodMode() const noexcept {
    return EiemForceLod::ClampMode(forceLodMode.load(std::memory_order_relaxed));
  }
  bool ForceLodClothFace() const noexcept {return forceLodClothFace.load(std::memory_order_relaxed);}
  uint64_t Revision() const noexcept {return revision.load(std::memory_order_acquire);}
  EiemKeyChord ToggleModsChord() const noexcept {
    EiemKeyChord c{};
    c.vk=toggleModsVk.load(std::memory_order_relaxed);
    c.modifiers=toggleModsModifiers.load(std::memory_order_relaxed);
    return c;
  }
  using Snapshot=std::shared_ptr<const EiemGlobalConfig>;
  static Snapshot Prepare(const EiemGlobalConfig& value) {return std::make_shared<const EiemGlobalConfig>(value);}
  void Publish(const EiemGlobalConfig& value) {PublishPrepared(Prepare(value));}
  void PublishPrepared(const Snapshot& value) noexcept {
    std::atomic_store(&published,value);
    detailedDiagnostics.store(value->detailedDiagnostics,std::memory_order_relaxed);
    disableCameraFade.store(value->disableCameraFade,std::memory_order_relaxed);
    disableOutline.store(value->disableOutline,std::memory_order_relaxed);
    forceLodMode.store(int(value->forceLodMode),std::memory_order_relaxed);
    forceLodClothFace.store(value->forceLodClothFace,std::memory_order_relaxed);
    toggleModsVk.store(value->toggleMods.vk,std::memory_order_relaxed);
    toggleModsModifiers.store(value->toggleMods.modifiers,std::memory_order_relaxed);
    revision.fetch_add(1,std::memory_order_release);
  }
  static EiemGlobalConfig Read(const std::filesystem::path& game) {
    auto path=game/"plugin/eff.ini";
    if (!std::filesystem::exists(path)) {
      std::filesystem::create_directories(path.parent_path());
      EiemFileIo::WriteTextAtomic(path, kEiemDefaultGlobalConfig);
    }
    std::ifstream input(path,std::ios::binary);EiemGlobalConfig next;std::string error;
    if (!input || !EiemParseGlobalConfig(input,&next,error)) throw std::runtime_error("eff.ini: "+(error.empty()?std::string("read failed"):error));
    return next;
  }
};
