#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <future>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#if !defined(EIEM_SPLIT_TU_BUILD) || defined(EIEM_IMPL_AUDIO_ANIM_MATH)
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#endif
#endif

// Update-proof unified audio engine:
// - Built-in RIFF WAV decoder & streaming reader + dynamically loaded Windows
//   MediaFoundation decoder & streaming reader (MP3/FLAC/M4A/AAC/OGG-if-installed).
// - Hybrid memory model: bounded 96 MiB LRU decoded PCM cache for short SFX/voice
//   clips (<= 12s) + low-RAM streaming readers for long tracks (> 12s).
// - Single lazy event-driven WASAPI shared-mode software mixer (up to 48 concurrent
//   voices, 4 buses: Bgm/Sfx/Voice/Timeline, equal-power stereo panning, per-sample
//   gain/fade smoothing, soft limiter, IMMNotificationClient device hot-swap, 500ms
//   main-thread stall watchdog, auto-suspend to 0% CPU when idle).
// - Hardware IAudioClock -> media-time timeline synchronization for master tracks.
// - Zero game/IL2CPP/Wwise dependencies; single unified implementation across both
//   single-TU and 8-TU builds; Loader-Lock-safe DLL_PROCESS_DETACH.
namespace EiemAudioEngine {

#if defined(EIEM_SPLIT_TU_BUILD)
#define EIEM_AUDIO_LINKAGE
#else
#define EIEM_AUDIO_LINKAGE inline
#endif

enum class AudioBus : uint8_t {
  Bgm = 0,
  Sfx = 1,
  Voice = 2,
  Timeline = 3,
  Count = 4
};

using VoiceId = uint64_t;

struct VoiceStartParams {
  std::filesystem::path path;
  AudioBus bus = AudioBus::Sfx;
  double startTime = 0.0;
  double offset = 0.0;
  double speed = 1.0;
  float volume = 1.0f;
  float pan = 0.0f;  // [-1, +1] equal-power stereo pan
  float fadeInSec = 0.0f;
  float fadeOutSec = 0.0f;
  bool loop = false;
  bool startPaused = false;
  bool trackClock = false;
};

struct DecodedClip {
  uint32_t sampleRate = 0;
  std::vector<float> stereoPcm;  // interleaved L, R float32 in [-1, 1]

  uint64_t FrameCount() const noexcept { return stereoPcm.size() / 2; }
  double DurationSeconds() const noexcept {
    return sampleRate ? double(FrameCount()) / double(sampleRate) : 0.0;
  }
  size_t ByteSize() const noexcept { return stereoPcm.size() * sizeof(float); }
};

inline uint32_t RenderFrameCount(uint32_t available, bool loop, double cursor,
                                 double duration, double mediaStep) noexcept {
  if (loop) return available;
  if (cursor >= duration || mediaStep <= 0.0) return 0;
  return uint32_t((std::min)(double(available), std::ceil((duration - cursor) / mediaStep)));
}

struct TimelineSegment {
  uint64_t deviceStart = 0;
  uint64_t deviceCount = 0;
  double mediaStartSeconds = 0.0;
  double mediaSecondsPerDeviceFrame = 0.0;
  uint32_t epoch = 0;
};

struct TimelinePoint {
  bool found = false;
  uint32_t epoch = 0;
  double mediaSeconds = 0.0;
  double mediaSecondsPerDeviceFrame = 0.0;
};

class AudioTimelineMap {
  static constexpr size_t kCapacity = 512;
  TimelineSegment segments_[kCapacity]{};
  size_t head_ = 0;
  size_t count_ = 0;

 public:
  void Clear() noexcept { head_ = 0; count_ = 0; }

  void Append(const TimelineSegment& seg) noexcept {
    if (seg.deviceCount == 0) return;
    if (count_ > 0) {
      auto& last = segments_[(head_ + kCapacity - 1) % kCapacity];
      const double expectedMedia =
          last.mediaStartSeconds + double(last.deviceCount) * last.mediaSecondsPerDeviceFrame;
      if (last.deviceStart + last.deviceCount == seg.deviceStart &&
          last.epoch == seg.epoch &&
          std::fabs(last.mediaSecondsPerDeviceFrame - seg.mediaSecondsPerDeviceFrame) <= 1e-12 &&
          std::fabs(expectedMedia - seg.mediaStartSeconds) <= 1e-5) {
        last.deviceCount += seg.deviceCount;
        return;
      }
    }
    segments_[head_] = seg;
    head_ = (head_ + 1) % kCapacity;
    if (count_ < kCapacity) ++count_;
  }

  TimelinePoint Lookup(double deviceFrame, uint32_t requiredEpoch = 0) const noexcept {
    TimelinePoint out;
    if (count_ == 0 || !std::isfinite(deviceFrame)) return out;
    for (size_t i = 0; i < count_; ++i) {
      const auto& seg = segments_[(head_ + kCapacity - 1 - i) % kCapacity];
      if (requiredEpoch && seg.epoch != requiredEpoch) continue;
      if (deviceFrame < double(seg.deviceStart)) continue;
      const double offset = (std::min)(deviceFrame - double(seg.deviceStart), double(seg.deviceCount));
      out.found = true;
      out.epoch = seg.epoch;
      out.mediaSecondsPerDeviceFrame = seg.mediaSecondsPerDeviceFrame;
      out.mediaSeconds = seg.mediaStartSeconds + offset * seg.mediaSecondsPerDeviceFrame;
      return out;
    }
    return out;
  }
};

inline float Hermite(float xm1, float x0, float x1, float x2, float t) noexcept {
  const float c = (x1 - xm1) * 0.5f;
  const float v = x0 - x1;
  const float w = c + v;
  const float a = w + v + (x2 - x0) * 0.5f;
  const float bNeg = w + a;
  return (((a * t) - bNeg) * t + c) * t + x0;
}

inline void SampleStereoHermite(const float* pcm, uint64_t frames, double position,
                                float& outL, float& outR) noexcept {
  outL = 0.f;
  outR = 0.f;
  if (!pcm || frames == 0 || !std::isfinite(position) || position < 0.0) return;
  const double base = std::floor(position);
  const float t = float(position - base);
  const int64_t idx = int64_t(base);
  float l[4]{}, r[4]{};
  for (int k = 0; k < 4; ++k) {
    const int64_t s = idx - 1 + k;
    if (s < 0 || uint64_t(s) >= frames) continue;
    l[k] = pcm[size_t(s) * 2];
    r[k] = pcm[size_t(s) * 2 + 1];
  }
  outL = Hermite(l[0], l[1], l[2], l[3], t);
  outR = Hermite(r[0], r[1], r[2], r[3], t);
}

inline uint16_t ReadU16Le(const uint8_t* p) noexcept {
  return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}
inline uint32_t ReadU32Le(const uint8_t* p) noexcept {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

#ifdef _WIN32
// Set by DllMain(DLL_PROCESS_DETACH) so destructors never call thread::join()
// or COM Release() under the Windows Loader Lock.
inline std::atomic<bool> processDetaching{false};

// Shared read-only handle returned to Player / Service for lock-free state queries.
struct VoiceState {
  std::atomic<bool> playing{false};
  std::atomic<bool> outputRunning{false};
  std::atomic<bool> paused{false};
  std::atomic<bool> finished{false};
  std::atomic<bool> retired{false};
  std::atomic<bool> hasClockTime{false};
  std::atomic<bool> hasError{false};
  std::atomic<uint32_t> epoch{0};
  std::atomic<uint32_t> requestedEpoch{0};
  std::atomic<double> duration{0.0};
  std::atomic<double> lastMediaTime{0.0};

  mutable std::mutex errorMutex;
  std::string lastError;

  mutable std::mutex clockMutex;
  AudioTimelineMap timeline;
  double mediaOffset = 0.0;
  struct ClockAnchor {
    double mediaTime = 0.0;
    int64_t steadyNs = 0;
    double speed = 1.0;
    double duration = 0.0;
    uint32_t epoch = 0;
    bool loop = false;
    bool valid = false;
  } anchor;
};
#endif

// ---- Public declarations (always visible to all TUs) ----
#if defined(EIEM_SPLIT_TU_BUILD) && !defined(EIEM_IMPL_AUDIO_ANIM_MATH)
std::shared_ptr<const DecodedClip> DecodeWavBytes(const uint8_t* bytes, size_t size);
#ifdef _WIN32
void SweepClipCache() noexcept;
std::shared_ptr<const DecodedClip> DecodeFile(
    const std::filesystem::path& path, const std::atomic<bool>* cancel = nullptr);
double ProbeDuration(const std::filesystem::path& path) noexcept;

class Mixer {
 public:
  static Mixer& Instance() noexcept;
  VoiceId StartVoice(const VoiceStartParams& params, std::shared_ptr<VoiceState> externalState = nullptr);
  void StopVoice(VoiceId id, float fadeOutSec = 0.0f) noexcept;
  void DestroyVoice(VoiceId id) noexcept;
  void StopBus(AudioBus bus, float fadeOutSec = 0.0f) noexcept;
  void StopAll(float fadeOutSec = 0.0f) noexcept;
  void SetVoiceVolume(VoiceId id, float volume, float pan = 0.0f) noexcept;
  void SetVoiceSpeed(VoiceId id, double speed) noexcept;
  void SetVoiceMuted(VoiceId id, bool muted) noexcept;
  void PauseVoice(VoiceId id) noexcept;
  void ResumeVoice(VoiceId id) noexcept;
  void SeekVoice(VoiceId id, double seconds, uint32_t targetEpoch = 0) noexcept;
  void SetBusGain(AudioBus bus, float gain) noexcept;
  void SetMasterMuted(bool muted) noexcept;
  void SetWatchdogEnabled(bool enabled) noexcept;
  void TouchHeartbeat() noexcept;
  bool IsVoiceActive(VoiceId id) const noexcept;
  size_t ActiveVoiceCount() const noexcept;
};
#endif
#else

// ============================================================================
// Unified implementation (compiled once in eff_audio_anim_math.cpp for 8-TU,
// or inline in single-TU builds). ZERO split-TU forks.
// ============================================================================

struct WavFormatInfo {
  uint16_t formatTag = 0;
  uint16_t channels = 0;
  uint16_t bitsPerSample = 0;
  uint16_t blockAlign = 0;
  uint32_t sampleRate = 0;
  uint64_t dataOffset = 0;
  uint64_t dataSize = 0;
  uint64_t totalFrames = 0;
  double DurationSeconds() const noexcept {
    return sampleRate ? double(totalFrames) / double(sampleRate) : 0.0;
  }
};

inline bool ParseWavHeaderFromStream(std::istream& input, WavFormatInfo& out) noexcept {
  input.seekg(0, std::ios::end);
  const auto fileEnd = input.tellg();
  if (fileEnd < 44) return false;
  const uint64_t fileSize = uint64_t(fileEnd);
  input.seekg(0, std::ios::beg);
  uint8_t riff[12]{};
  input.read(reinterpret_cast<char*>(riff), 12);
  if (input.gcount() != 12 || std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(riff + 8, "WAVE", 4) != 0)
    return false;

  bool hasFmt = false, hasData = false;
  uint64_t pos = 12;
  while (pos + 8 <= fileSize) {
    input.seekg(std::streamoff(pos), std::ios::beg);
    uint8_t hdr[8]{};
    input.read(reinterpret_cast<char*>(hdr), 8);
    if (input.gcount() != 8) break;
    const uint32_t chunkSize = ReadU32Le(hdr + 4);
    const uint64_t body = pos + 8;
    if (body + chunkSize > fileSize) break;
    if (std::memcmp(hdr, "fmt ", 4) == 0 && chunkSize >= 16) {
      uint8_t fmt[40]{};
      const size_t toRead = (std::min)(size_t(chunkSize), sizeof(fmt));
      input.read(reinterpret_cast<char*>(fmt), std::streamsize(toRead));
      if (size_t(input.gcount()) < 16) break;
      out.formatTag = ReadU16Le(fmt);
      out.channels = ReadU16Le(fmt + 2);
      out.sampleRate = ReadU32Le(fmt + 4);
      out.blockAlign = ReadU16Le(fmt + 12);
      out.bitsPerSample = ReadU16Le(fmt + 14);
      if (out.formatTag == 0xFFFE && toRead >= 40) {
        out.formatTag = ReadU16Le(fmt + 24);
      }
      hasFmt = true;
    } else if (std::memcmp(hdr, "data", 4) == 0) {
      out.dataOffset = body;
      out.dataSize = chunkSize;
      hasData = true;
      if (hasFmt) break;
    }
    pos = body + chunkSize + (chunkSize & 1u);
  }
  if (!hasFmt || !hasData || !out.dataSize || !out.channels || !out.sampleRate || !out.blockAlign)
    return false;
  if (out.formatTag != 1 && out.formatTag != 3) return false;
  const size_t bps = out.bitsPerSample / 8;
  if (!bps || size_t(out.channels) * bps > out.blockAlign) return false;
  if ((out.formatTag == 1 && out.bitsPerSample != 8 && out.bitsPerSample != 16 &&
       out.bitsPerSample != 24 && out.bitsPerSample != 32) ||
      (out.formatTag == 3 && out.bitsPerSample != 32))
    return false;
  out.totalFrames = out.dataSize / out.blockAlign;
  return out.totalFrames > 0;
}

inline void ConvertWavRawFramesToStereo(const uint8_t* raw, size_t frameCount,
                                        const WavFormatInfo& fmt, float* outStereo) noexcept {
  const size_t bytesPerSample = fmt.bitsPerSample / 8;
  auto readCh = [&](const uint8_t* fp, uint16_t ch) noexcept -> float {
    const uint8_t* s = fp + size_t(ch) * bytesPerSample;
    if (fmt.formatTag == 3) {
      float f = 0.f;
      std::memcpy(&f, s, 4);
      return std::isfinite(f) ? std::clamp(f, -1.f, 1.f) : 0.f;
    }
    if (fmt.bitsPerSample == 8) return float(int(s[0]) - 128) / 128.f;
    if (fmt.bitsPerSample == 16) return float(int16_t(ReadU16Le(s))) / 32768.f;
    if (fmt.bitsPerSample == 24) {
      int32_t v = int32_t(s[0]) | (int32_t(s[1]) << 8) | (int32_t(s[2]) << 16);
      if (v & 0x800000) v |= ~0xFFFFFF;
      return float(v) / 8388608.f;
    }
    return float(double(int32_t(ReadU32Le(s))) / 2147483648.0);
  };
  for (size_t i = 0; i < frameCount; ++i) {
    const uint8_t* fp = raw + i * fmt.blockAlign;
    const float l = readCh(fp, 0);
    const float r = fmt.channels >= 2 ? readCh(fp, 1) : l;
    outStereo[i * 2] = l;
    outStereo[i * 2 + 1] = r;
  }
}

EIEM_AUDIO_LINKAGE std::shared_ptr<const DecodedClip> DecodeWavBytes(const uint8_t* bytes, size_t size) {
  if (!bytes || size < 44 || std::memcmp(bytes, "RIFF", 4) != 0 || std::memcmp(bytes + 8, "WAVE", 4) != 0)
    return nullptr;
  WavFormatInfo fmt;
  bool hasFmt = false;
  const uint8_t* dataPtr = nullptr;
  size_t pos = 12;
  while (pos + 8 <= size) {
    const uint32_t chunkSize = ReadU32Le(bytes + pos + 4);
    const size_t body = pos + 8;
    if (body + chunkSize > size) break;
    if (std::memcmp(bytes + pos, "fmt ", 4) == 0 && chunkSize >= 16) {
      fmt.formatTag = ReadU16Le(bytes + body);
      fmt.channels = ReadU16Le(bytes + body + 2);
      fmt.sampleRate = ReadU32Le(bytes + body + 4);
      fmt.blockAlign = ReadU16Le(bytes + body + 12);
      fmt.bitsPerSample = ReadU16Le(bytes + body + 14);
      if (fmt.formatTag == 0xFFFE && chunkSize >= 40) fmt.formatTag = ReadU16Le(bytes + body + 24);
      hasFmt = true;
    } else if (std::memcmp(bytes + pos, "data", 4) == 0) {
      dataPtr = bytes + body;
      fmt.dataSize = chunkSize;
    }
    pos = body + chunkSize + (chunkSize & 1u);
  }
  if (!hasFmt || !dataPtr || !fmt.dataSize || !fmt.channels || !fmt.sampleRate || !fmt.blockAlign)
    throw std::runtime_error("WAV header or audio payload is incomplete");
  if (fmt.formatTag != 1 && fmt.formatTag != 3)
    throw std::runtime_error("unsupported WAV sample encoding");
  const size_t bytesPerSample = fmt.bitsPerSample / 8;
  if (!bytesPerSample || size_t(fmt.channels) * bytesPerSample > fmt.blockAlign)
    throw std::runtime_error("invalid WAV sample stride");
  if ((fmt.formatTag == 1 && fmt.bitsPerSample != 8 && fmt.bitsPerSample != 16 &&
       fmt.bitsPerSample != 24 && fmt.bitsPerSample != 32) ||
      (fmt.formatTag == 3 && fmt.bitsPerSample != 32))
    throw std::runtime_error("unsupported WAV bit depth");

  const size_t frames = size_t(fmt.dataSize / fmt.blockAlign);
  if (!frames) throw std::runtime_error("WAV audio clip is empty");
  constexpr size_t kMaxWavSamples = 128u * 1024u * 1024u;
  if (frames > kMaxWavSamples / 2)
    throw std::runtime_error("WAV decoded sample count exceeds 512 MiB PCM limit");
  auto clip = std::make_shared<DecodedClip>();
  clip->sampleRate = fmt.sampleRate;
  clip->stereoPcm.resize(frames * 2);
  ConvertWavRawFramesToStereo(dataPtr, frames, fmt, clip->stereoPcm.data());
  return clip;
}

#ifdef _WIN32

inline HMODULE CachedSystemLibrary(const wchar_t* name) noexcept {
  static std::mutex libMutex;
  static HMODULE ole32 = nullptr, mfplat = nullptr, mfread = nullptr;
  std::lock_guard<std::mutex> lk(libMutex);
  auto load = [&](HMODULE& slot) -> HMODULE {
    if (!slot) {
      slot = GetModuleHandleW(name);
      if (!slot) slot = LoadLibraryW(name);
    }
    return slot;
  };
  if (wcscmp(name, L"ole32.dll") == 0) return load(ole32);
  if (wcscmp(name, L"mfplat.dll") == 0) return load(mfplat);
  if (wcscmp(name, L"mfreadwrite.dll") == 0) return load(mfread);
  return GetModuleHandleW(name);
}

struct MfProcs {
  using CoInitFn = HRESULT(WINAPI*)(LPVOID, DWORD);
  using CoUninitFn = void(WINAPI*)();
  using MfStartupFn = HRESULT(WINAPI*)(ULONG, DWORD);
  using MfShutdownFn = HRESULT(WINAPI*)();
  using MfCreateTypeFn = HRESULT(WINAPI*)(IMFMediaType**);
  using MfCreateReaderFn = HRESULT(WINAPI*)(LPCWSTR, IMFAttributes*, IMFSourceReader**);
  CoInitFn coInit = nullptr;
  CoUninitFn coUninit = nullptr;
  MfStartupFn mfStartup = nullptr;
  MfShutdownFn mfShutdown = nullptr;
  MfCreateTypeFn mfCreateType = nullptr;
  MfCreateReaderFn mfCreateReader = nullptr;
  bool valid = false;

  static const MfProcs& Get() noexcept {
    static const MfProcs p = [] {
      MfProcs r;
      HMODULE ole32 = CachedSystemLibrary(L"ole32.dll");
      HMODULE mfplat = CachedSystemLibrary(L"mfplat.dll");
      HMODULE mfread = CachedSystemLibrary(L"mfreadwrite.dll");
      if (ole32 && mfplat && mfread) {
        r.coInit = reinterpret_cast<CoInitFn>(GetProcAddress(ole32, "CoInitializeEx"));
        r.coUninit = reinterpret_cast<CoUninitFn>(GetProcAddress(ole32, "CoUninitialize"));
        r.mfStartup = reinterpret_cast<MfStartupFn>(GetProcAddress(mfplat, "MFStartup"));
        r.mfShutdown = reinterpret_cast<MfShutdownFn>(GetProcAddress(mfplat, "MFShutdown"));
        r.mfCreateType = reinterpret_cast<MfCreateTypeFn>(GetProcAddress(mfplat, "MFCreateMediaType"));
        r.mfCreateReader = reinterpret_cast<MfCreateReaderFn>(GetProcAddress(mfread, "MFCreateSourceReaderFromURL"));
        r.valid = r.coInit && r.coUninit && r.mfStartup && r.mfShutdown && r.mfCreateType && r.mfCreateReader;
      }
      return r;
    }();
    return p;
  }
};

namespace MfGuids {
inline constexpr GUID kMtMajorType = {0x48eba18e, 0xf8c9, 0x4687, {0xbf, 0x11, 0x0a, 0x74, 0xc9, 0xf9, 0x6a, 0x8f}};
inline constexpr GUID kMtSubtype = {0xf7e34c9a, 0x42e8, 0x4714, {0xb7, 0x4b, 0xcb, 0x29, 0xd7, 0x2c, 0x35, 0xe5}};
inline constexpr GUID kMediaTypeAudio = {0x73647561, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
inline constexpr GUID kAudioFormatFloat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
inline constexpr GUID kMtAudioNumChannels = {0x37e48bf5, 0x645e, 0x4c5b, {0x89, 0xde, 0xad, 0xa9, 0xe2, 0x9b, 0x69, 0x6a}};
inline constexpr GUID kMtAudioSamplesPerSec = {0x5faeeae7, 0x0290, 0x4c31, {0x9e, 0x8a, 0xc5, 0x34, 0xf6, 0x8d, 0x9d, 0xba}};
inline constexpr GUID kMtAudioBitsPerSample = {0xf2deb57f, 0x40fa, 0x4764, {0xaa, 0x33, 0xed, 0x4f, 0x2d, 0x1f, 0xf6, 0x69}};
inline constexpr GUID kPdDuration = {0x6c990d33, 0xbb8e, 0x477a, {0x85, 0x98, 0x0d, 0x5d, 0x96, 0xfc, 0xd8, 0x8a}};
}  // namespace MfGuids

inline bool EnsureMfStartedOnce() noexcept {
  static std::atomic<int> state{0};  // 0=uninit, 1=ok, -1=failed
  int s = state.load(std::memory_order_acquire);
  if (s != 0) return s == 1;
  static std::mutex m;
  std::lock_guard<std::mutex> lk(m);
  s = state.load(std::memory_order_relaxed);
  if (s != 0) return s == 1;
  const auto& p = MfProcs::Get();
  if (!p.valid) { state.store(-1, std::memory_order_release); return false; }
  const HRESULT hr = p.mfStartup(MF_VERSION, MFSTARTUP_NOSOCKET);
  state.store(SUCCEEDED(hr) ? 1 : -1, std::memory_order_release);
  return SUCCEEDED(hr);
}

// Fast header-only duration probe (0 PCM decoding). Returns 0.0 on failure.
EIEM_AUDIO_LINKAGE double ProbeDuration(const std::filesystem::path& path) noexcept {
  try {
    std::ifstream input(path, std::ios::binary);
    if (!input) return 0.0;
    WavFormatInfo wavFmt;
    if (ParseWavHeaderFromStream(input, wavFmt)) return wavFmt.DurationSeconds();
    input.close();

    const auto& mf = MfProcs::Get();
    if (!mf.valid || !EnsureMfStartedOnce()) return 0.0;
    const HRESULT comHr = mf.coInit(nullptr, COINIT_MULTITHREADED);
    const bool ownsCom = SUCCEEDED(comHr);
    struct ComGuard {
      bool owns; MfProcs::CoUninitFn fn;
      ~ComGuard() { if (owns && fn && !processDetaching.load(std::memory_order_acquire)) fn(); }
    } cg{ownsCom, mf.coUninit};

    IMFSourceReader* reader = nullptr;
    const std::wstring wide = path.wstring();
    if (FAILED(mf.mfCreateReader(wide.c_str(), nullptr, &reader)) || !reader) return 0.0;
    struct Rel {
      IUnknown* ptr;
      ~Rel() { if (ptr && !processDetaching.load(std::memory_order_acquire)) ptr->Release(); }
    } rg{reader};

    PROPVARIANT pv{};
    if (SUCCEEDED(reader->GetPresentationAttribute(DWORD(MF_SOURCE_READER_MEDIASOURCE), MfGuids::kPdDuration, &pv))) {
      double sec = 0.0;
      if (pv.vt == VT_UI8) sec = double(pv.uhVal.QuadPart) * 1e-7;
      else if (pv.vt == VT_I8) sec = double(pv.hVal.QuadPart) * 1e-7;
      if (std::isfinite(sec) && sec > 0.0) return sec;
    }
  } catch (...) {}
  return 0.0;
}

inline std::shared_ptr<const DecodedClip> DecodeWithMediaFoundation(
    const std::filesystem::path& path, const std::atomic<bool>* cancel = nullptr) {
  const auto& mf = MfProcs::Get();
  if (!mf.valid) throw std::runtime_error("Windows MediaFoundation audio decoder is unavailable");

  const HRESULT comHr = mf.coInit(nullptr, COINIT_MULTITHREADED);
  const bool ownsCom = SUCCEEDED(comHr);
  if (FAILED(comHr) && comHr != RPC_E_CHANGED_MODE)
    throw std::runtime_error("audio COM initialization failed");
  struct ComGuard {
    bool owns = false; MfProcs::CoUninitFn fn = nullptr;
    ~ComGuard() { if (owns && fn && !processDetaching.load(std::memory_order_acquire)) fn(); }
  } comGuard{ownsCom, mf.coUninit};

  if (!EnsureMfStartedOnce()) throw std::runtime_error("MediaFoundation startup failed");

  IMFSourceReader* reader = nullptr;
  const std::wstring wide = path.wstring();
  if (FAILED(mf.mfCreateReader(wide.c_str(), nullptr, &reader)) || !reader)
    throw std::runtime_error("could not open audio file with Windows MediaFoundation");
  struct Rel {
    IUnknown* ptr = nullptr;
    ~Rel() { if (ptr && !processDetaching.load(std::memory_order_acquire)) ptr->Release(); }
  } readerGuard{reader};

  IMFMediaType* partial = nullptr;
  if (FAILED(mf.mfCreateType(&partial)) || !partial)
    throw std::runtime_error("could not allocate audio media type");
  Rel partialGuard{partial};
  partial->SetGUID(MfGuids::kMtMajorType, MfGuids::kMediaTypeAudio);
  partial->SetGUID(MfGuids::kMtSubtype, MfGuids::kAudioFormatFloat);
  partial->SetUINT32(MfGuids::kMtAudioBitsPerSample, 32);
  if (FAILED(reader->SetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), nullptr, partial)))
    throw std::runtime_error("unsupported audio codec for MediaFoundation decoding");

  UINT32 sampleRate = 0, channels = 0;
  auto readCurrentFormat = [&]() {
    IMFMediaType* actual = nullptr;
    if (FAILED(reader->GetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), &actual)) || !actual)
      throw std::runtime_error("could not read decoded audio format");
    Rel actualGuard{actual};
    UINT32 sr = 0, ch = 0;
    actual->GetUINT32(MfGuids::kMtAudioSamplesPerSec, &sr);
    actual->GetUINT32(MfGuids::kMtAudioNumChannels, &ch);
    if (!sr || !ch) throw std::runtime_error("decoded audio format is invalid");
    sampleRate = sr;
    channels = ch;
  };
  readCurrentFormat();

  auto clip = std::make_shared<DecodedClip>();
  clip->sampleRate = sampleRate;
  constexpr size_t kMaxSamples = 128u * 1024u * 1024u;
  while (true) {
    if (cancel && cancel->load(std::memory_order_relaxed))
      throw std::runtime_error("audio decode cancelled");
    DWORD streamIndex = 0, flags = 0;
    LONGLONG timestamp = 0;
    IMFSample* sample = nullptr;
    const HRESULT hr = reader->ReadSample(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), 0,
                                          &streamIndex, &flags, &timestamp, &sample);
    if (FAILED(hr)) throw std::runtime_error("audio stream decoding failed");
    if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
      readCurrentFormat();
      if (clip->stereoPcm.empty()) clip->sampleRate = sampleRate;
    }
    if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
      if (sample && !processDetaching.load(std::memory_order_acquire)) sample->Release();
      break;
    }
    if (!sample) continue;
    Rel sampleGuard{sample};
    IMFMediaBuffer* buffer = nullptr;
    if (FAILED(sample->ConvertToContiguousBuffer(&buffer)) || !buffer) continue;
    Rel bufGuard{buffer};
    BYTE* raw = nullptr;
    DWORD maxLen = 0, curLen = 0;
    if (SUCCEEDED(buffer->Lock(&raw, &maxLen, &curLen)) && raw && curLen >= sizeof(float) * channels) {
      const size_t frameCount = curLen / (sizeof(float) * channels);
      if (clip->stereoPcm.size() + frameCount * 2 > kMaxSamples) {
        buffer->Unlock();
        throw std::runtime_error("decoded audio exceeds memory limit");
      }
      const auto* floats = reinterpret_cast<const float*>(raw);
      const size_t base = clip->stereoPcm.size();
      clip->stereoPcm.resize(base + frameCount * 2);
      for (size_t f = 0; f < frameCount; ++f) {
        const float l = floats[f * channels];
        const float r = channels >= 2 ? floats[f * channels + 1] : l;
        clip->stereoPcm[base + f * 2] = std::isfinite(l) ? std::clamp(l, -1.f, 1.f) : 0.f;
        clip->stereoPcm[base + f * 2 + 1] = std::isfinite(r) ? std::clamp(r, -1.f, 1.f) : 0.f;
      }
      buffer->Unlock();
    }
  }
  if (clip->stereoPcm.empty()) throw std::runtime_error("decoded audio file contains no samples");
  return clip;
}

// ---- Bounded 96 MiB LRU Decoded PCM Cache (short SFX / voice clips) ----
struct SharedClipCacheKey {
  std::wstring path;
  uint64_t size = 0;
  int64_t mtime = 0;
  bool operator<(const SharedClipCacheKey& o) const noexcept {
    return std::tie(path, size, mtime) < std::tie(o.path, o.size, o.mtime);
  }
};

struct SharedClipCache {
  static constexpr size_t kMaxLruBytes = 96u * 1024u * 1024u;     // 96 MiB strong LRU cap
  static constexpr double kMaxLruClipSec = 12.5;                  // cache short SFX/voice <= 12.5s
  static constexpr size_t kMaxSingleClipBytes = 8u * 1024u * 1024u;
  std::mutex mutex;
  std::map<SharedClipCacheKey, std::weak_ptr<const DecodedClip>> weakClips;
  struct LruNode {
    SharedClipCacheKey key;
    std::shared_ptr<const DecodedClip> clip;
    size_t bytes = 0;
  };
  std::list<LruNode> lruList;
  std::map<SharedClipCacheKey, std::list<LruNode>::iterator> lruIndex;
  size_t lruBytes = 0;
  std::map<SharedClipCacheKey, std::shared_future<std::shared_ptr<const DecodedClip>>> inFlight;

  void InsertLruLocked(const SharedClipCacheKey& key, const std::shared_ptr<const DecodedClip>& clip) {
    if (!clip) return;
    const size_t bytes = clip->ByteSize();
    if (clip->DurationSeconds() > kMaxLruClipSec || bytes > kMaxSingleClipBytes) return;
    if (auto it = lruIndex.find(key); it != lruIndex.end()) {
      lruList.splice(lruList.begin(), lruList, it->second);
      return;
    }
    lruList.push_front({key, clip, bytes});
    lruIndex[key] = lruList.begin();
    lruBytes += bytes;
    while (lruBytes > kMaxLruBytes && lruList.size() > 1) {
      auto& back = lruList.back();
      lruBytes -= back.bytes;
      lruIndex.erase(back.key);
      lruList.pop_back();
    }
  }
};

inline SharedClipCache& ClipCache() {
  static SharedClipCache* cache = new SharedClipCache();
  return *cache;
}

EIEM_AUDIO_LINKAGE void SweepClipCache() noexcept {
  if (processDetaching.load(std::memory_order_acquire)) return;
  try {
    auto& cache = ClipCache();
    std::lock_guard<std::mutex> lk(cache.mutex);
    for (auto it = cache.weakClips.begin(); it != cache.weakClips.end();) {
      if (it->second.expired()) it = cache.weakClips.erase(it);
      else ++it;
    }
  } catch (...) {}
}

inline std::shared_ptr<const DecodedClip> DecodeFileUncached(
    const std::filesystem::path& path, const std::atomic<bool>* cancel = nullptr) {
  std::ifstream input(path, std::ios::binary);
  if (!input) throw std::runtime_error("audio file could not be opened");
  uint8_t header[12]{};
  input.read(reinterpret_cast<char*>(header), sizeof(header));
  if (input.gcount() == 12 && std::memcmp(header, "RIFF", 4) == 0 && std::memcmp(header + 8, "WAVE", 4) != 0) {
    // Not WAVE
  } else if (input.gcount() == 12 && std::memcmp(header, "RIFF", 4) == 0 && std::memcmp(header + 8, "WAVE", 4) == 0) {
    input.seekg(0, std::ios::end);
    const auto fileSize = input.tellg();
    if (fileSize <= 0 || fileSize > 256ll * 1024 * 1024)
      throw std::runtime_error("WAV file size exceeds 256 MiB limit");
    input.seekg(0, std::ios::beg);
    std::vector<uint8_t> bytes(static_cast<size_t>(fileSize));
    input.read(reinterpret_cast<char*>(bytes.data()), fileSize);
    if (!input) throw std::runtime_error("WAV file read failed");
    return DecodeWavBytes(bytes.data(), bytes.size());
  }
  input.close();
  return DecodeWithMediaFoundation(path, cancel);
}

inline bool TryBuildCacheKey(const std::filesystem::path& path, SharedClipCacheKey& out) noexcept {
  try {
    std::error_code ec;
    const auto canon = std::filesystem::weakly_canonical(path, ec);
    const auto fsize = std::filesystem::file_size(path, ec);
    const auto ftime = std::filesystem::last_write_time(path, ec);
    if (!ec) {
      out = {canon.wstring(), uint64_t(fsize), int64_t(ftime.time_since_epoch().count())};
      return true;
    }
  } catch (...) {}
  return false;
}

inline std::shared_ptr<const DecodedClip> TryGetCachedClip(const std::filesystem::path& path) noexcept {
  SharedClipCacheKey key;
  if (!TryBuildCacheKey(path, key)) return nullptr;
  auto& cache = ClipCache();
  std::lock_guard<std::mutex> lk(cache.mutex);
  if (auto it = cache.lruIndex.find(key); it != cache.lruIndex.end()) {
    cache.lruList.splice(cache.lruList.begin(), cache.lruList, it->second);
    return it->second->clip;
  }
  if (auto it = cache.weakClips.find(key); it != cache.weakClips.end()) {
    if (auto sp = it->second.lock()) return sp;
    cache.weakClips.erase(it);
  }
  return nullptr;
}

EIEM_AUDIO_LINKAGE std::shared_ptr<const DecodedClip> DecodeFile(
    const std::filesystem::path& path, const std::atomic<bool>* cancel) {
  auto& cache = ClipCache();
  SharedClipCacheKey cacheKey;
  if (!TryBuildCacheKey(path, cacheKey)) return DecodeFileUncached(path, cancel);

  std::shared_future<std::shared_ptr<const DecodedClip>> waitFuture;
  std::shared_ptr<std::promise<std::shared_ptr<const DecodedClip>>> myPromise;
  {
    std::lock_guard<std::mutex> lk(cache.mutex);
    if (auto lit = cache.lruIndex.find(cacheKey); lit != cache.lruIndex.end()) {
      cache.lruList.splice(cache.lruList.begin(), cache.lruList, lit->second);
      return lit->second->clip;
    }
    if (auto found = cache.weakClips.find(cacheKey); found != cache.weakClips.end()) {
      if (auto shared = found->second.lock()) return shared;
      cache.weakClips.erase(found);
    }
    if (auto infl = cache.inFlight.find(cacheKey); infl != cache.inFlight.end()) {
      waitFuture = infl->second;
    } else {
      myPromise = std::make_shared<std::promise<std::shared_ptr<const DecodedClip>>>();
      cache.inFlight.emplace(cacheKey, myPromise->get_future().share());
    }
  }

  if (waitFuture.valid()) {
    while (waitFuture.wait_for(std::chrono::milliseconds(15)) != std::future_status::ready) {
      if (cancel && cancel->load(std::memory_order_acquire))
        throw std::runtime_error("audio decode cancelled");
    }
    return waitFuture.get();
  }

  try {
    auto decoded = DecodeFileUncached(path, cancel);
    {
      std::lock_guard<std::mutex> lk(cache.mutex);
      if (decoded) {
        cache.weakClips[cacheKey] = decoded;
        cache.InsertLruLocked(cacheKey, decoded);
      }
      cache.inFlight.erase(cacheKey);
    }
    myPromise->set_value(decoded);
    return decoded;
  } catch (...) {
    {
      std::lock_guard<std::mutex> lk(cache.mutex);
      cache.inFlight.erase(cacheKey);
    }
    myPromise->set_exception(std::current_exception());
    throw;
  }
}

// ---- Unified Audio Source (cached DecodedClip OR low-RAM streaming source) ----
class AudioSource {
 public:
  virtual ~AudioSource() = default;
  virtual uint32_t SampleRate() const noexcept = 0;
  virtual double DurationSeconds() const noexcept = 0;
  virtual void SampleStereo(double framePos, float& outL, float& outR) noexcept = 0;
};

class CachedClipSource final : public AudioSource {
  std::shared_ptr<const DecodedClip> clip_;
 public:
  explicit CachedClipSource(std::shared_ptr<const DecodedClip> clip) : clip_(std::move(clip)) {}
  uint32_t SampleRate() const noexcept override { return clip_ ? clip_->sampleRate : 0; }
  double DurationSeconds() const noexcept override { return clip_ ? clip_->DurationSeconds() : 0.0; }
  void SampleStereo(double framePos, float& outL, float& outR) noexcept override {
    if (!clip_) { outL = outR = 0.f; return; }
    SampleStereoHermite(clip_->stereoPcm.data(), clip_->FrameCount(), framePos, outL, outR);
  }
};

// Streaming WAV source: O(1) seek, ~64 KB sliding PCM window instead of loading 100+ MiB WAVs.
class WavStreamSource final : public AudioSource {
  static constexpr uint64_t kWindowFrames = 8192;
  std::ifstream file_;
  WavFormatInfo fmt_{};
  uint64_t winStart_ = 0;
  uint64_t winCount_ = 0;
  bool ioFailed_ = false;
  std::vector<uint8_t> rawBuf_;
  std::vector<float> pcmBuf_;

  void FillWindow(uint64_t startFrame) noexcept {
    if (ioFailed_ || startFrame >= fmt_.totalFrames) { winStart_ = startFrame; winCount_ = 0; return; }
    const uint64_t want = (std::min)(kWindowFrames, fmt_.totalFrames - startFrame);
    const uint64_t byteOff = fmt_.dataOffset + startFrame * fmt_.blockAlign;
    const size_t byteLen = size_t(want) * fmt_.blockAlign;
    if (rawBuf_.size() < byteLen) rawBuf_.resize(byteLen);
    if (pcmBuf_.size() < size_t(want) * 2) pcmBuf_.resize(size_t(want) * 2);
    file_.clear();
    file_.seekg(std::streamoff(byteOff), std::ios::beg);
    file_.read(reinterpret_cast<char*>(rawBuf_.data()), std::streamsize(byteLen));
    const size_t gotFrames = size_t(file_.gcount()) / fmt_.blockAlign;
    if (gotFrames == 0) {
      ioFailed_ = true;
      winStart_ = startFrame;
      winCount_ = 0;
      return;
    }
    ConvertWavRawFramesToStereo(rawBuf_.data(), gotFrames, fmt_, pcmBuf_.data());
    winStart_ = startFrame;
    winCount_ = gotFrames;
  }

  void FetchFrame(int64_t idx, float& l, float& r) noexcept {
    if (ioFailed_ || idx < 0 || uint64_t(idx) >= fmt_.totalFrames) { l = r = 0.f; return; }
    const uint64_t u = uint64_t(idx);
    if (u < winStart_ || u >= winStart_ + winCount_) {
      const uint64_t targetStart = u > 64 ? (u - 64) : 0;
      FillWindow(targetStart);
    }
    if (u < winStart_ || u >= winStart_ + winCount_) { l = r = 0.f; return; }
    const size_t rel = size_t(u - winStart_);
    l = pcmBuf_[rel * 2];
    r = pcmBuf_[rel * 2 + 1];
  }

 public:
  WavStreamSource(std::ifstream file, const WavFormatInfo& fmt)
      : file_(std::move(file)), fmt_(fmt) {
    FillWindow(0);
  }
  uint32_t SampleRate() const noexcept override { return fmt_.sampleRate; }
  double DurationSeconds() const noexcept override { return fmt_.DurationSeconds(); }
  void SampleStereo(double framePos, float& outL, float& outR) noexcept override {
    if (!std::isfinite(framePos) || framePos < 0.0 || fmt_.totalFrames == 0) { outL = outR = 0.f; return; }
    const double base = std::floor(framePos);
    const float t = float(framePos - base);
    const int64_t idx = int64_t(base);
    float l[4]{}, r[4]{};
    for (int k = 0; k < 4; ++k) FetchFrame(idx - 1 + k, l[k], r[k]);
    outL = Hermite(l[0], l[1], l[2], l[3], t);
    outR = Hermite(r[0], r[1], r[2], r[3], t);
  }
};

// Streaming MediaFoundation source: ~256 KB rolling PCM buffer for long MP3/FLAC/M4A tracks.
class MfStreamSource final : public AudioSource {
  static constexpr size_t kMaxWindowFrames = 32768;  // ~256 KB stereo float32
  IMFSourceReader* reader_ = nullptr;
  uint32_t sampleRate_ = 0;
  uint32_t channels_ = 2;
  double durationSec_ = 0.0;
  uint64_t totalFramesEstimate_ = 0;
  uint64_t winStart_ = 0;
  uint64_t minReachableFrame_ = 0;
  uint64_t lastSeekTarget_ = ~uint64_t(0);
  uint64_t lastSeekLanded_ = 0;
  uint64_t lastFailedSeekTarget_ = ~uint64_t(0);
  std::vector<float> pcm_;  // interleaved stereo starting at winStart_
  bool eof_ = false;
  bool seekFailed_ = false;

  void ReadNextChunk() noexcept {
    if (!reader_ || eof_) return;
    DWORD streamIdx = 0, flags = 0;
    LONGLONG ts = 0;
    IMFSample* sample = nullptr;
    if (FAILED(reader_->ReadSample(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), 0,
                                   &streamIdx, &flags, &ts, &sample))) {
      eof_ = true;
      return;
    }
    if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
      IMFMediaType* actual = nullptr;
      if (SUCCEEDED(reader_->GetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), &actual)) && actual) {
        UINT32 sr = 0, ch = 0;
        actual->GetUINT32(MfGuids::kMtAudioSamplesPerSec, &sr);
        actual->GetUINT32(MfGuids::kMtAudioNumChannels, &ch);
        if (sr) sampleRate_ = sr;
        if (ch) channels_ = ch;
        if (!processDetaching.load(std::memory_order_acquire)) actual->Release();
      }
    }
    if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
      eof_ = true;
      const uint64_t exactFrames = winStart_ + pcm_.size() / 2;
      if (exactFrames > 0 && sampleRate_ > 0) {
        totalFramesEstimate_ = exactFrames;
        durationSec_ = double(exactFrames) / double(sampleRate_);
      }
    }
    if (!sample) return;
    IMFMediaBuffer* buf = nullptr;
    if (SUCCEEDED(sample->ConvertToContiguousBuffer(&buf)) && buf) {
      BYTE* raw = nullptr;
      DWORD maxLen = 0, curLen = 0;
      if (SUCCEEDED(buf->Lock(&raw, &maxLen, &curLen)) && raw && curLen >= sizeof(float) * channels_) {
        const size_t frames = curLen / (sizeof(float) * channels_);
        const auto* flt = reinterpret_cast<const float*>(raw);
        if (pcm_.empty() && ts > 0 && sampleRate_ > 0) {
          const uint64_t tsFrame = uint64_t(std::llround(double(ts) * 1e-7 * double(sampleRate_)));
          if (tsFrame > winStart_ + 2048 || winStart_ > tsFrame + 2048) winStart_ = tsFrame;
        }
        const size_t base = pcm_.size();
        pcm_.resize(base + frames * 2);
        for (size_t i = 0; i < frames; ++i) {
          const float l = flt[i * channels_];
          const float r = channels_ >= 2 ? flt[i * channels_ + 1] : l;
          pcm_[base + i * 2] = std::isfinite(l) ? std::clamp(l, -1.f, 1.f) : 0.f;
          pcm_[base + i * 2 + 1] = std::isfinite(r) ? std::clamp(r, -1.f, 1.f) : 0.f;
        }
        buf->Unlock();
      }
      if (!processDetaching.load(std::memory_order_acquire)) buf->Release();
    }
    if (!processDetaching.load(std::memory_order_acquire)) sample->Release();
    // Trim old frames from front to keep rolling RAM bounded.
    const size_t curFrames = pcm_.size() / 2;
    if (curFrames > kMaxWindowFrames) {
      const size_t drop = curFrames - (kMaxWindowFrames / 2);
      pcm_.erase(pcm_.begin(), pcm_.begin() + ptrdiff_t(drop * 2));
      winStart_ += drop;
    }
  }

  void SeekToFrame(uint64_t targetFrame) noexcept {
    if (!reader_ || !sampleRate_) return;
    const uint64_t seekFrame = targetFrame > 512 ? (targetFrame - 512) : 0;
    PROPVARIANT pv{};
    pv.vt = VT_I8;
    pv.hVal.QuadPart = LONGLONG(double(seekFrame) * 1e7 / double(sampleRate_));
    if (SUCCEEDED(reader_->SetCurrentPosition(GUID_NULL, pv))) {
      seekFailed_ = false;
      pcm_.clear();
      winStart_ = seekFrame;
      eof_ = false;
      // Prime decoder until we reach or pass targetFrame.
      int guard = 0;
      while (!eof_ && winStart_ + pcm_.size() / 2 <= targetFrame + 16 && guard++ < 64) {
        ReadNextChunk();
      }
      if (seekFrame == 0 && winStart_ > minReachableFrame_) {
        minReachableFrame_ = winStart_;
      }
      lastSeekTarget_ = seekFrame;
      lastSeekLanded_ = winStart_;
    } else {
      seekFailed_ = true;
      lastFailedSeekTarget_ = targetFrame;
      eof_ = true;
    }
  }

  void EnsureFrame(int64_t idx, float& l, float& r) noexcept {
    if (idx < 0 || !reader_) { l = r = 0.f; return; }
    const uint64_t u = uint64_t(idx);
    if (u < minReachableFrame_) { l = r = 0.f; return; }
    if (totalFramesEstimate_ > 0 && u >= totalFramesEstimate_ && eof_) { l = r = 0.f; return; }
    if (seekFailed_ && lastFailedSeekTarget_ != ~uint64_t(0)) {
      const uint64_t diff = u >= lastFailedSeekTarget_ ? (u - lastFailedSeekTarget_) : (lastFailedSeekTarget_ - u);
      if (diff <= kMaxWindowFrames) { l = r = 0.f; return; }
    }
    const uint64_t winEnd = winStart_ + pcm_.size() / 2;
    if (u < winStart_) {
      // Do not re-seek in a loop if a VBR / initial-timestamp seek already landed past u.
      if (lastSeekTarget_ != ~uint64_t(0) && u >= lastSeekTarget_ && u < lastSeekLanded_) {
        l = r = 0.f;
        return;
      }
      SeekToFrame(u);
    } else if (u > winEnd + kMaxWindowFrames) {
      SeekToFrame(u);
    }
    int guard = 0;
    while (!eof_ && u >= winStart_ + pcm_.size() / 2 && guard++ < 64) {
      ReadNextChunk();
    }
    if (u < winStart_ || u >= winStart_ + pcm_.size() / 2) { l = r = 0.f; return; }
    const size_t rel = size_t(u - winStart_);
    l = pcm_[rel * 2];
    r = pcm_[rel * 2 + 1];
  }

 public:
  MfStreamSource(IMFSourceReader* reader, uint32_t sr, uint32_t ch, double dur)
      : reader_(reader), sampleRate_(sr), channels_(ch), durationSec_(dur),
        totalFramesEstimate_(uint64_t(std::llround(dur * double(sr)))) {
    pcm_.reserve(kMaxWindowFrames * 2);
    ReadNextChunk();
    if (winStart_ > 0) minReachableFrame_ = winStart_;
  }
  ~MfStreamSource() override {
    if (reader_ && !processDetaching.load(std::memory_order_acquire)) reader_->Release();
    reader_ = nullptr;
  }
  uint32_t SampleRate() const noexcept override { return sampleRate_; }
  double DurationSeconds() const noexcept override { return durationSec_; }
  void SampleStereo(double framePos, float& outL, float& outR) noexcept override {
    if (!std::isfinite(framePos) || framePos < 0.0) { outL = outR = 0.f; return; }
    const double base = std::floor(framePos);
    const float t = float(framePos - base);
    const int64_t idx = int64_t(base);
    float l[4]{}, r[4]{};
    for (int k = 0; k < 4; ++k) EnsureFrame(idx - 1 + k, l[k], r[k]);
    outL = Hermite(l[0], l[1], l[2], l[3], t);
    outR = Hermite(r[0], r[1], r[2], r[3], t);
  }
};

// Opens either a cached DecodedClip (<= 12.5s) or a streaming source (> 12.5s).
inline std::unique_ptr<AudioSource> OpenAudioSource(
    const std::filesystem::path& path, const std::atomic<bool>* cancel = nullptr) {
  if (auto cached = TryGetCachedClip(path)) return std::make_unique<CachedClipSource>(std::move(cached));

  // Inspect WAV header first (zero COM overhead).
  {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("audio file could not be opened");
    WavFormatInfo fmt;
    if (ParseWavHeaderFromStream(input, fmt)) {
      if (fmt.DurationSeconds() <= SharedClipCache::kMaxLruClipSec &&
          fmt.totalFrames * 2 * sizeof(float) <= SharedClipCache::kMaxSingleClipBytes) {
        input.close();
        return std::make_unique<CachedClipSource>(DecodeFile(path, cancel));
      }
      return std::make_unique<WavStreamSource>(std::move(input), fmt);
    }
  }

  // Non-WAV: open via MediaFoundation; stream if > 12.5s, else cache decoded PCM in LRU.
  const auto& mf = MfProcs::Get();
  if (!mf.valid) throw std::runtime_error("Windows MediaFoundation audio decoder is unavailable");
  if (!EnsureMfStartedOnce()) throw std::runtime_error("MediaFoundation startup failed");

  IMFSourceReader* reader = nullptr;
  const std::wstring wide = path.wstring();
  if (FAILED(mf.mfCreateReader(wide.c_str(), nullptr, &reader)) || !reader)
    throw std::runtime_error("could not open audio file with Windows MediaFoundation");

  double probedDur = 0.0;
  PROPVARIANT pv{};
  if (SUCCEEDED(reader->GetPresentationAttribute(DWORD(MF_SOURCE_READER_MEDIASOURCE), MfGuids::kPdDuration, &pv))) {
    if (pv.vt == VT_UI8) probedDur = double(pv.uhVal.QuadPart) * 1e-7;
    else if (pv.vt == VT_I8) probedDur = double(pv.hVal.QuadPart) * 1e-7;
  }

  if (probedDur > 0.0 && probedDur <= SharedClipCache::kMaxLruClipSec) {
    if (!processDetaching.load(std::memory_order_acquire)) reader->Release();
    return std::make_unique<CachedClipSource>(DecodeFile(path, cancel));
  }

  // Configure reader for float32 streaming.
  IMFMediaType* partial = nullptr;
  if (FAILED(mf.mfCreateType(&partial)) || !partial) {
    if (!processDetaching.load(std::memory_order_acquire)) reader->Release();
    throw std::runtime_error("could not allocate audio media type");
  }
  partial->SetGUID(MfGuids::kMtMajorType, MfGuids::kMediaTypeAudio);
  partial->SetGUID(MfGuids::kMtSubtype, MfGuids::kAudioFormatFloat);
  partial->SetUINT32(MfGuids::kMtAudioBitsPerSample, 32);
  const HRESULT setHr = reader->SetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), nullptr, partial);
  if (!processDetaching.load(std::memory_order_acquire)) partial->Release();
  if (FAILED(setHr)) {
    if (!processDetaching.load(std::memory_order_acquire)) reader->Release();
    throw std::runtime_error("unsupported audio codec for MediaFoundation streaming");
  }

  IMFMediaType* actual = nullptr;
  if (FAILED(reader->GetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), &actual)) || !actual) {
    if (!processDetaching.load(std::memory_order_acquire)) reader->Release();
    throw std::runtime_error("could not read streaming audio format");
  }
  UINT32 sr = 0, ch = 0;
  actual->GetUINT32(MfGuids::kMtAudioSamplesPerSec, &sr);
  actual->GetUINT32(MfGuids::kMtAudioNumChannels, &ch);
  if (!processDetaching.load(std::memory_order_acquire)) actual->Release();
  if (!sr || !ch || probedDur <= 0.0) {
    if (!processDetaching.load(std::memory_order_acquire)) reader->Release();
    return std::make_unique<CachedClipSource>(DecodeFile(path, cancel));
  }
  return std::make_unique<MfStreamSource>(reader, sr, ch, probedDur);
}

// ============================================================================
// Single Lazy Event-Driven WASAPI Software Mixer (up to 48 concurrent voices)
// ============================================================================
class Mixer {
  static constexpr size_t kMaxVoices = 48;

  struct Cmd {
    enum class Kind {
      Start, Prepared, PrepareFailed, Stop, Destroy, StopBus, StopAll,
      SetVolPan, SetSpeed, SetMuted, Pause, Resume, Seek
    } kind = Kind::Stop;
    VoiceId id = 0;
    AudioBus bus = AudioBus::Sfx;
    VoiceStartParams start{};
    std::shared_ptr<VoiceState> state;
    std::unique_ptr<AudioSource> source;
    std::string error;
    double valueD = 0.0;
    float valueF = 0.0f;
    float valueF2 = 0.0f;
    uint32_t epoch = 0;
    bool flag = false;
  };

  struct Voice {
    VoiceId id = 0;
    AudioBus bus = AudioBus::Sfx;
    std::filesystem::path path;
    std::shared_ptr<VoiceState> state;
    std::unique_ptr<AudioSource> source;
    bool prepared = false;
    bool preparing = false;
    bool prepareFailed = false;
    bool active = false;
    bool paused = false;
    bool loop = false;
    bool muted = false;
    bool trackClock = false;
    bool destroyWhenDone = false;
    bool eofSubmitted = false;
    uint64_t eofDeviceFrame = 0;
    double cursorSec = 0.0;
    double offsetSec = 0.0;
    double speed = 1.0;
    float volume = 1.0f;
    float pan = 0.0f;
    float curGainL = 0.0f;
    float curGainR = 0.0f;
    float fadeInSec = 0.0f;
    float fadeInElapsed = 0.0f;
    bool fadingOut = false;
    float fadeOutDur = 0.0f;
    float fadeOutRem = 0.0f;
    uint32_t epoch = 1;
    uint32_t prepEpoch = 0;
    std::shared_ptr<std::atomic<bool>> cancelPrep;
  };

  struct PrepJob {
    VoiceId id = 0;
    uint32_t epoch = 0;
    std::filesystem::path path;
    std::shared_ptr<std::atomic<bool>> cancel;
  };

  // Minimal COM IMMNotificationClient for instant Windows audio endpoint hot-swap.
  class DeviceNotifier final : public IMMNotificationClient {
    std::atomic<ULONG> refs_{1};
    std::atomic<bool>* dirty_;
    HANDLE wakeEvent_;
   public:
    DeviceNotifier(std::atomic<bool>* dirty, HANDLE wake) noexcept : dirty_(dirty), wakeEvent_(wake) {}
    ULONG STDMETHODCALLTYPE AddRef() override { return refs_.fetch_add(1, std::memory_order_relaxed) + 1; }
    ULONG STDMETHODCALLTYPE Release() override {
      ULONG n = refs_.fetch_sub(1, std::memory_order_acq_rel) - 1;
      if (n == 0) delete this;
      return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
      static constexpr IID kIidUnknown = {0x00000000, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
      static constexpr IID kIidNotify = {0x7991eec9, 0x7e89, 0x4d85, {0x83, 0x90, 0x6c, 0x70, 0x3c, 0xec, 0x60, 0xc0}};
      if (!ppv) return E_POINTER;
      if (std::memcmp(&riid, &kIidUnknown, sizeof(GUID)) == 0 ||
          std::memcmp(&riid, &kIidNotify, sizeof(GUID)) == 0) {
        *ppv = static_cast<IMMNotificationClient*>(this);
        AddRef();
        return S_OK;
      }
      *ppv = nullptr;
      return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override {
      dirty_->store(true, std::memory_order_release);
      if (wakeEvent_) SetEvent(wakeEvent_);
      return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override {
      dirty_->store(true, std::memory_order_release);
      if (wakeEvent_) SetEvent(wakeEvent_);
      return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override {
      if (flow == eRender && role == eConsole) {
        dirty_->store(true, std::memory_order_release);
        if (wakeEvent_) SetEvent(wakeEvent_);
      }
      return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
  };

  static int64_t SteadyNowNs() noexcept {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
  }

  static float SoftLimit(float x) noexcept {
    const float ax = std::fabs(x);
    if (ax <= 0.92f) return x;
    // Smooth knee compression into [-1, 1] without harsh digital clipping.
    const float over = ax - 0.92f;
    const float shaped = 0.92f + 0.08f * std::tanh(over / 0.08f);
    return x < 0.f ? -shaped : shaped;
  }

  mutable std::mutex cmdMutex_;
  std::deque<Cmd> cmds_;
  HANDLE wakeEvent_ = nullptr;
  std::atomic<bool> threadsStarted_{false};
  std::atomic<bool> deviceDirty_{false};
  std::atomic<VoiceId> nextVoiceId_{1};
  std::atomic<size_t> activeVoiceCount_{0};
  std::array<std::atomic<float>, size_t(AudioBus::Count)> busGains_;
  std::atomic<bool> masterMuted_{false};
  std::atomic<bool> watchdogEnabled_{false};
  std::atomic<int64_t> lastHeartbeatNs_{0};

  // Dedicated 1-thread async source preparation queue (keeps mixer thread 100% glitch-free).
  std::mutex prepMutex_;
  std::condition_variable prepCv_;
  std::deque<PrepJob> prepQueue_;

  // Track currently active voice IDs for lock-free/fast IsVoiceActive queries.
  mutable std::mutex liveIdsMutex_;
  std::unordered_map<VoiceId, std::weak_ptr<VoiceState>> liveVoiceStates_;

  void EnsureThreads() noexcept {
    if (threadsStarted_.load(std::memory_order_acquire)) return;
    static std::mutex startMutex;
    std::lock_guard<std::mutex> lk(startMutex);
    if (threadsStarted_.load(std::memory_order_relaxed)) return;
    wakeEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    lastHeartbeatNs_.store(SteadyNowNs(), std::memory_order_relaxed);
    std::thread([this] { PrepWorkerLoop(); }).detach();
    std::thread([this] { MixerLoop(); }).detach();
    threadsStarted_.store(true, std::memory_order_release);
  }

  void EnqueueCmd(Cmd cmd) noexcept {
    if (processDetaching.load(std::memory_order_acquire)) return;
    EnsureThreads();
    {
      std::lock_guard<std::mutex> lk(cmdMutex_);
      if (cmds_.size() >= 1024) cmds_.pop_front();
      cmds_.push_back(std::move(cmd));
    }
    if (wakeEvent_) SetEvent(wakeEvent_);
  }

  void EnqueuePrep(PrepJob job) noexcept {
    if (processDetaching.load(std::memory_order_acquire)) return;
    {
      std::lock_guard<std::mutex> lk(prepMutex_);
      prepQueue_.push_back(std::move(job));
    }
    prepCv_.notify_one();
  }

  void PrepWorkerLoop() {
    const auto& mf = MfProcs::Get();
    if (mf.coInit) mf.coInit(nullptr, COINIT_MULTITHREADED);
    while (!processDetaching.load(std::memory_order_acquire)) {
      PrepJob job;
      {
        std::unique_lock<std::mutex> lk(prepMutex_);
        prepCv_.wait(lk, [&] {
          return processDetaching.load(std::memory_order_acquire) || !prepQueue_.empty();
        });
        if (processDetaching.load(std::memory_order_acquire)) return;
        job = std::move(prepQueue_.front());
        prepQueue_.pop_front();
      }
      if (job.cancel && job.cancel->load(std::memory_order_acquire)) continue;
      try {
        auto src = OpenAudioSource(job.path, job.cancel.get());
        if (job.cancel && job.cancel->load(std::memory_order_acquire)) continue;
        Cmd c;
        c.kind = Cmd::Kind::Prepared;
        c.id = job.id;
        c.epoch = job.epoch;
        c.source = std::move(src);
        EnqueueCmd(std::move(c));
      } catch (const std::exception& e) {
        if (job.cancel && job.cancel->load(std::memory_order_acquire)) continue;
        Cmd c;
        c.kind = Cmd::Kind::PrepareFailed;
        c.id = job.id;
        c.epoch = job.epoch;
        c.error = e.what();
        EnqueueCmd(std::move(c));
      }
    }
  }

  void MixerLoop() {
    using CoInitFn = HRESULT(WINAPI*)(LPVOID, DWORD);
    using CoCreateFn = HRESULT(WINAPI*)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
    using CoTaskFreeFn = void(WINAPI*)(LPVOID);

    static constexpr CLSID kClsidMmDeviceEnumerator = {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
    static constexpr IID kIidMmDeviceEnumerator = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
    static constexpr IID kIidAudioClient = {0x1cb9ad4c, 0xdbfa, 0x4c32, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}};
    static constexpr IID kIidAudioRenderClient = {0xf294acfc, 0x3146, 0x4483, {0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2}};
    static constexpr IID kIidAudioClock = {0xcd63314f, 0x3fba, 0x4a1b, {0x81, 0x2c, 0xef, 0x96, 0x35, 0x87, 0x28, 0xe7}};
    static constexpr GUID kKsSubFloat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
    static constexpr GUID kKsSubPcm = {0x00000001, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};

    HMODULE ole32 = CachedSystemLibrary(L"ole32.dll");
    auto coInit = ole32 ? reinterpret_cast<CoInitFn>(GetProcAddress(ole32, "CoInitializeEx")) : nullptr;
    auto coCreate = ole32 ? reinterpret_cast<CoCreateFn>(GetProcAddress(ole32, "CoCreateInstance")) : nullptr;
    auto coFree = ole32 ? reinterpret_cast<CoTaskFreeFn>(GetProcAddress(ole32, "CoTaskMemFree")) : nullptr;
    if (coInit) coInit(nullptr, COINIT_MULTITHREADED);

    IMMDeviceEnumerator* enumerator = nullptr;
    DeviceNotifier* notifier = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioRenderClient* render = nullptr;
    IAudioClock* clock = nullptr;
    HANDLE bufferEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    bool eventCallbackMode = false;

    enum class MixSampleFormat { Float32, Pcm16, Pcm24, Pcm32 };
    uint32_t bufferFrames = 0;
    uint32_t mixRate = 48000;
    uint16_t mixChannels = 2;
    MixSampleFormat mixFormat = MixSampleFormat::Float32;
    uint64_t writtenFrames = 0;
    uint64_t clockFreq = 0;
    bool wasapiRunning = false;
    float masterRamp = 1.0f;

    std::vector<Voice> voices;
    voices.reserve(kMaxVoices);
    std::vector<float> mixScratch;

    auto ensureEnumerator = [&]() {
      if (enumerator || !coCreate) return;
      if (SUCCEEDED(coCreate(kClsidMmDeviceEnumerator, nullptr, CLSCTX_ALL, kIidMmDeviceEnumerator,
                             reinterpret_cast<void**>(&enumerator))) && enumerator) {
        notifier = new DeviceNotifier(&deviceDirty_, wakeEvent_);
        enumerator->RegisterEndpointNotificationCallback(notifier);
      }
    };

    auto releaseWasapi = [&]() {
      if (processDetaching.load(std::memory_order_acquire)) {
        wasapiRunning = false;
        client = nullptr; render = nullptr; clock = nullptr; device = nullptr;
        return;
      }
      if (client && wasapiRunning) client->Stop();
      wasapiRunning = false;
      if (clock) { clock->Release(); clock = nullptr; }
      if (render) { render->Release(); render = nullptr; }
      if (client) { client->Release(); client = nullptr; }
      if (device) { device->Release(); device = nullptr; }
      writtenFrames = 0;
      clockFreq = 0;
      eventCallbackMode = false;
      for (auto& v : voices) {
        if (v.state) {
          v.state->outputRunning.store(false, std::memory_order_relaxed);
          std::lock_guard<std::mutex> lk(v.state->clockMutex);
          v.state->timeline.Clear();
          v.state->anchor.valid = false;
        }
        v.eofSubmitted = false;
      }
    };

    auto openWasapi = [&]() -> bool {
      if (client) return true;
      ensureEnumerator();
      if (!enumerator || !coFree) return false;
      if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) || !device) {
        releaseWasapi();
        return false;
      }
      if (FAILED(device->Activate(kIidAudioClient, CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client))) || !client) {
        releaseWasapi();
        return false;
      }
      WAVEFORMATEX* mix = nullptr;
      if (FAILED(client->GetMixFormat(&mix)) || !mix) {
        releaseWasapi();
        return false;
      }
      mixRate = mix->nSamplesPerSec ? mix->nSamplesPerSec : 48000;
      mixChannels = mix->nChannels ? mix->nChannels : 2;
      bool formatSupported = false;
      if (mix->wFormatTag == WAVE_FORMAT_IEEE_FLOAT && mix->wBitsPerSample == 32) {
        mixFormat = MixSampleFormat::Float32; formatSupported = true;
      } else if (mix->wFormatTag == WAVE_FORMAT_PCM) {
        if (mix->wBitsPerSample == 16) { mixFormat = MixSampleFormat::Pcm16; formatSupported = true; }
        else if (mix->wBitsPerSample == 24) { mixFormat = MixSampleFormat::Pcm24; formatSupported = true; }
        else if (mix->wBitsPerSample == 32) { mixFormat = MixSampleFormat::Pcm32; formatSupported = true; }
      } else if (mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
                 mix->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) {
        const auto* ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(mix);
        if (std::memcmp(&ext->SubFormat, &kKsSubFloat, sizeof(GUID)) == 0 && mix->wBitsPerSample == 32) {
          mixFormat = MixSampleFormat::Float32; formatSupported = true;
        } else if (std::memcmp(&ext->SubFormat, &kKsSubPcm, sizeof(GUID)) == 0) {
          if (mix->wBitsPerSample == 16) { mixFormat = MixSampleFormat::Pcm16; formatSupported = true; }
          else if (mix->wBitsPerSample == 24) { mixFormat = MixSampleFormat::Pcm24; formatSupported = true; }
          else if (mix->wBitsPerSample == 32) { mixFormat = MixSampleFormat::Pcm32; formatSupported = true; }
        }
      }
      if (!formatSupported) { coFree(mix); releaseWasapi(); return false; }

      // Prefer event-driven shared-mode (0 polling waste!); fall back to timer-driven if driver rejects it.
      const REFERENCE_TIME durationHns = 600000;  // 60 ms shared buffer
      HRESULT initHr = E_FAIL;
      if (bufferEvent) {
        initHr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
                                    durationHns, 0, mix, nullptr);
        if (SUCCEEDED(initHr) && SUCCEEDED(client->SetEventHandle(bufferEvent))) {
          eventCallbackMode = true;
        } else {
          eventCallbackMode = false;
          client->Release();
          client = nullptr;
          if (FAILED(device->Activate(kIidAudioClient, CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client))) || !client) {
            coFree(mix); releaseWasapi(); return false;
          }
          initHr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, durationHns, 0, mix, nullptr);
        }
      } else {
        initHr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, durationHns, 0, mix, nullptr);
      }
      coFree(mix);
      if (FAILED(initHr) ||
          FAILED(client->GetBufferSize(&bufferFrames)) || !bufferFrames ||
          FAILED(client->GetService(kIidAudioRenderClient, reinterpret_cast<void**>(&render))) || !render ||
          FAILED(client->GetService(kIidAudioClock, reinterpret_cast<void**>(&clock))) || !clock) {
        releaseWasapi();
        return false;
      }
      if (FAILED(clock->GetFrequency(&clockFreq)) || !clockFreq) clockFreq = mixRate;
      writtenFrames = 0;
      deviceDirty_.store(false, std::memory_order_relaxed);
      for (auto& v : voices) {
        if (v.state) {
          std::lock_guard<std::mutex> lk(v.state->clockMutex);
          v.state->timeline.Clear();
          v.state->anchor.valid = false;
        }
      }
      return true;
    };

    auto findVoice = [&](VoiceId id) -> Voice* {
      for (auto& v : voices) if (v.id == id) return &v;
      return nullptr;
    };

    auto retireVoiceState = [&](Voice& v) {
      if (v.cancelPrep) v.cancelPrep->store(true, std::memory_order_release);
      if (v.state) {
        v.state->playing.store(false, std::memory_order_relaxed);
        v.state->outputRunning.store(false, std::memory_order_relaxed);
        v.state->retired.store(true, std::memory_order_release);
      }
      std::lock_guard<std::mutex> lk(liveIdsMutex_);
      liveVoiceStates_.erase(v.id);
    };

    auto finishVoice = [&](Voice& v, double dur) {
      v.cursorSec = dur;
      v.active = false;
      v.eofSubmitted = false;
      if (v.state) {
        {
          std::lock_guard<std::mutex> lk(v.state->clockMutex);
          v.state->anchor.valid = false;
        }
        v.state->lastMediaTime.store((std::max)(0.0, dur - v.offsetSec), std::memory_order_relaxed);
        v.state->hasClockTime.store(true, std::memory_order_release);
        v.state->finished.store(true, std::memory_order_release);
        v.state->playing.store(false, std::memory_order_release);
        v.state->outputRunning.store(false, std::memory_order_relaxed);
      }
      if (!v.loop && v.destroyWhenDone) {
        v.source.reset();
      }
    };

    auto lastWall = std::chrono::steady_clock::now();
    auto nextWasapiRetry = lastWall;
    auto idleSince = lastWall;
    bool wasIdle = true;

    while (!processDetaching.load(std::memory_order_acquire)) {
      // 1. Drain all queued commands in FIFO order.
      std::deque<Cmd> batch;
      {
        std::lock_guard<std::mutex> lk(cmdMutex_);
        batch.swap(cmds_);
      }
      for (auto& cmd : batch) {
        switch (cmd.kind) {
          case Cmd::Kind::Start: {
            Voice* existing = findVoice(cmd.id);
            if (!existing) {
              if (voices.size() >= kMaxVoices) {
                // Evict oldest finished or non-clock voice cleanly.
                auto victim = std::find_if(voices.begin(), voices.end(), [](const Voice& x) {
                  return !x.active && x.destroyWhenDone;
                });
                if (victim == voices.end()) {
                  victim = std::find_if(voices.begin(), voices.end(), [](const Voice& x) { return !x.trackClock; });
                }
                if (victim != voices.end()) {
                  retireVoiceState(*victim);
                  voices.erase(victim);
                } else {
                  if (cmd.state) {
                    cmd.state->playing.store(false, std::memory_order_relaxed);
                    cmd.state->retired.store(true, std::memory_order_release);
                  }
                  break;
                }
              }
              voices.emplace_back();
              existing = &voices.back();
              existing->id = cmd.id;
            }
            Voice& v = *existing;
            if (v.cancelPrep) v.cancelPrep->store(true, std::memory_order_release);
            v.bus = cmd.start.bus;
            v.path = cmd.start.path;
            v.state = cmd.state;
            v.offsetSec = cmd.start.offset;
            v.cursorSec = (std::max)(0.0, cmd.start.startTime + cmd.start.offset);
            v.speed = std::clamp(cmd.start.speed, 0.1, 4.0);
            v.volume = std::clamp(cmd.start.volume, 0.f, 2.f);
            v.pan = std::clamp(cmd.start.pan, -1.f, 1.f);
            v.fadeInSec = std::clamp(cmd.start.fadeInSec, 0.f, 30.f);
            v.fadeInElapsed = 0.f;
            v.fadingOut = false;
            v.fadeOutDur = 0.f;
            v.fadeOutRem = 0.f;
            v.loop = cmd.start.loop;
            v.paused = cmd.start.startPaused;
            v.trackClock = cmd.start.trackClock;
            v.destroyWhenDone = !cmd.start.trackClock;
            v.prepareFailed = false;
            v.active = true;
            v.eofSubmitted = false;
            v.curGainL = 0.f;
            v.curGainR = 0.f;
            v.epoch = cmd.epoch ? cmd.epoch : (v.epoch + 1);
            if (v.state) {
              v.state->retired.store(false, std::memory_order_release);
              v.state->epoch.store(v.epoch, std::memory_order_relaxed);
              v.state->finished.store(false, std::memory_order_relaxed);
              v.state->playing.store(true, std::memory_order_release);
              v.state->paused.store(v.paused, std::memory_order_relaxed);
              v.state->hasClockTime.store(false, std::memory_order_release);
              v.state->lastMediaTime.store((std::max)(0.0, cmd.start.startTime), std::memory_order_relaxed);
              {
                std::lock_guard<std::mutex> lk(v.state->clockMutex);
                v.state->mediaOffset = v.offsetSec;
                v.state->timeline.Clear();
                v.state->anchor.valid = false;
              }
              {
                std::lock_guard<std::mutex> lk(v.state->errorMutex);
                v.state->lastError.clear();
                v.state->hasError.store(false, std::memory_order_release);
              }
            }
            // Instant 0ms start if already in LRU cache!
            if (auto cached = TryGetCachedClip(v.path)) {
              v.source = std::make_unique<CachedClipSource>(std::move(cached));
              v.prepared = true;
              v.preparing = false;
              ++v.prepEpoch;
              v.cancelPrep.reset();
              if (v.state) v.state->duration.store(v.source->DurationSeconds(), std::memory_order_relaxed);
            } else {
              v.source.reset();
              v.prepared = false;
              v.preparing = true;
              const uint32_t pe = ++v.prepEpoch;
              v.cancelPrep = std::make_shared<std::atomic<bool>>(false);
              EnqueuePrep({v.id, pe, v.path, v.cancelPrep});
            }
            break;
          }
          case Cmd::Kind::Prepared: {
            if (Voice* v = findVoice(cmd.id); v && v->preparing && v->prepEpoch == cmd.epoch) {
              v->source = std::move(cmd.source);
              v->prepared = bool(v->source);
              v->preparing = false;
              if (v->prepared && v->state) {
                v->state->duration.store(v->source->DurationSeconds(), std::memory_order_relaxed);
              }
            }
            break;
          }
          case Cmd::Kind::PrepareFailed: {
            if (Voice* v = findVoice(cmd.id); v && v->preparing && v->prepEpoch == cmd.epoch) {
              v->preparing = false;
              v->prepared = false;
              v->prepareFailed = true;
              v->active = false;
              if (v->state) {
                v->state->playing.store(false, std::memory_order_relaxed);
                v->state->paused.store(false, std::memory_order_relaxed);
                v->state->hasClockTime.store(false, std::memory_order_release);
                std::lock_guard<std::mutex> lk(v->state->errorMutex);
                v->state->lastError = std::move(cmd.error);
                v->state->hasError.store(true, std::memory_order_release);
              }
            }
            break;
          }
          case Cmd::Kind::Stop: {
            if (Voice* v = findVoice(cmd.id)) {
              if (cmd.valueF > 1e-3f && v->active && !v->paused && v->prepared) {
                v->fadingOut = true;
                v->fadeOutDur = cmd.valueF;
                v->fadeOutRem = cmd.valueF;
              } else {
                if (v->cancelPrep) v->cancelPrep->store(true, std::memory_order_release);
                ++v->prepEpoch;
                v->active = false;
                v->paused = false;
                v->preparing = false;
                v->eofSubmitted = false;
                v->source.reset();
                v->prepared = false;
                if (v->state) {
                  v->state->playing.store(false, std::memory_order_relaxed);
                  v->state->paused.store(false, std::memory_order_relaxed);
                  v->state->finished.store(false, std::memory_order_relaxed);
                  v->state->outputRunning.store(false, std::memory_order_relaxed);
                  v->state->hasClockTime.store(false, std::memory_order_release);
                  std::lock_guard<std::mutex> lk(v->state->clockMutex);
                  v->state->timeline.Clear();
                  v->state->anchor.valid = false;
                }
              }
            }
            break;
          }
          case Cmd::Kind::Destroy: {
            for (auto it = voices.begin(); it != voices.end(); ++it) {
              if (it->id == cmd.id) {
                retireVoiceState(*it);
                voices.erase(it);
                break;
              }
            }
            break;
          }
          case Cmd::Kind::StopBus: {
            for (auto& v : voices) {
              if (v.bus != cmd.bus) continue;
              if (cmd.valueF > 1e-3f && v.active && !v.paused && v.prepared) {
                v.fadingOut = true; v.fadeOutDur = cmd.valueF; v.fadeOutRem = cmd.valueF;
              } else {
                if (v.cancelPrep) v.cancelPrep->store(true, std::memory_order_release);
                ++v.prepEpoch;
                v.active = false; v.paused = false; v.preparing = false; v.eofSubmitted = false;
                v.source.reset(); v.prepared = false;
                if (v.state) {
                  v.state->playing.store(false, std::memory_order_relaxed);
                  v.state->paused.store(false, std::memory_order_relaxed);
                  v.state->finished.store(false, std::memory_order_relaxed);
                  v.state->outputRunning.store(false, std::memory_order_relaxed);
                  v.state->hasClockTime.store(false, std::memory_order_release);
                  std::lock_guard<std::mutex> lk(v.state->clockMutex);
                  v.state->timeline.Clear();
                  v.state->anchor.valid = false;
                }
              }
            }
            break;
          }
          case Cmd::Kind::StopAll: {
            for (auto& v : voices) {
              if (cmd.valueF > 1e-3f && v.active && !v.paused && v.prepared) {
                v.fadingOut = true; v.fadeOutDur = cmd.valueF; v.fadeOutRem = cmd.valueF;
              } else {
                if (v.cancelPrep) v.cancelPrep->store(true, std::memory_order_release);
                ++v.prepEpoch;
                v.active = false; v.paused = false; v.preparing = false; v.eofSubmitted = false;
                v.source.reset(); v.prepared = false;
                if (v.state) {
                  v.state->playing.store(false, std::memory_order_relaxed);
                  v.state->paused.store(false, std::memory_order_relaxed);
                  v.state->finished.store(false, std::memory_order_relaxed);
                  v.state->outputRunning.store(false, std::memory_order_relaxed);
                  v.state->hasClockTime.store(false, std::memory_order_release);
                  std::lock_guard<std::mutex> lk(v.state->clockMutex);
                  v.state->timeline.Clear();
                  v.state->anchor.valid = false;
                }
              }
            }
            break;
          }
          case Cmd::Kind::SetVolPan: {
            if (Voice* v = findVoice(cmd.id)) {
              v->volume = std::clamp(cmd.valueF, 0.f, 2.f);
              v->pan = std::clamp(cmd.valueF2, -1.f, 1.f);
            }
            break;
          }
          case Cmd::Kind::SetSpeed: {
            if (Voice* v = findVoice(cmd.id)) v->speed = std::clamp(cmd.valueD, 0.1, 4.0);
            break;
          }
          case Cmd::Kind::SetMuted: {
            if (Voice* v = findVoice(cmd.id)) v->muted = cmd.flag;
            break;
          }
          case Cmd::Kind::Pause: {
            if (Voice* v = findVoice(cmd.id)) {
              v->paused = true;
              if (v->state) {
                v->state->paused.store(true, std::memory_order_relaxed);
                std::lock_guard<std::mutex> lk(v->state->clockMutex);
                v->state->anchor.valid = false;
              }
            }
            break;
          }
          case Cmd::Kind::Resume: {
            if (Voice* v = findVoice(cmd.id)) {
              v->paused = false;
              if (v->state) v->state->paused.store(false, std::memory_order_relaxed);
            }
            break;
          }
          case Cmd::Kind::Seek: {
            if (Voice* v = findVoice(cmd.id)) {
              v->cursorSec = (std::max)(0.0, cmd.valueD + v->offsetSec);
              v->epoch = cmd.epoch ? cmd.epoch : (v->epoch + 1);
              v->eofSubmitted = false;
              v->fadingOut = false;
              if (!v->active && !v->prepareFailed && (!v->path.empty() || v->source)) {
                v->active = true;
                if (!v->source && !v->preparing && !v->path.empty()) {
                  if (auto cached = TryGetCachedClip(v->path)) {
                    v->source = std::make_unique<CachedClipSource>(std::move(cached));
                    v->prepared = true;
                  } else {
                    v->preparing = true;
                    const uint32_t pe = ++v->prepEpoch;
                    v->cancelPrep = std::make_shared<std::atomic<bool>>(false);
                    EnqueuePrep({v->id, pe, v->path, v->cancelPrep});
                  }
                }
              }
              if (v->state) {
                v->state->epoch.store(v->epoch, std::memory_order_relaxed);
                v->state->finished.store(false, std::memory_order_relaxed);
                v->state->playing.store(v->active, std::memory_order_relaxed);
                v->state->paused.store(v->paused, std::memory_order_relaxed);
                v->state->hasClockTime.store(false, std::memory_order_release);
                v->state->lastMediaTime.store((std::max)(0.0, cmd.valueD), std::memory_order_relaxed);
                std::lock_guard<std::mutex> lk(v->state->clockMutex);
                v->state->timeline.Clear();
                v->state->anchor.valid = false;
              }
            }
            break;
          }
        }
      }

      // Prune completed one-shot voices.
      for (auto it = voices.begin(); it != voices.end();) {
        if (!it->active && !it->preparing && it->destroyWhenDone) {
          retireVoiceState(*it);
          it = voices.erase(it);
        } else {
          ++it;
        }
      }

      // Count active unpaused voices.
      size_t runningVoices = 0;
      bool anyPreparing = false;
      for (const auto& v : voices) {
        if (v.active && !v.paused && v.prepared) ++runningVoices;
        if (v.preparing) anyPreparing = true;
      }
      activeVoiceCount_.store(runningVoices, std::memory_order_relaxed);

      const auto now = std::chrono::steady_clock::now();
      if (deviceDirty_.exchange(false, std::memory_order_acq_rel)) {
        releaseWasapi();
        nextWasapiRetry = now;
      }

      // Auto-suspend WASAPI & sleep indefinitely when 100% idle for > 2s (0% CPU, 0 wakeups!).
      if (runningVoices == 0 && !anyPreparing) {
        if (!wasIdle) {
          wasIdle = true;
          idleSince = now;
        }
        if (client && std::chrono::duration<double>(now - idleSince).count() >= 2.0) {
          releaseWasapi();
        }
        if (!client) {
          if (wakeEvent_) WaitForSingleObject(wakeEvent_, INFINITE);
          else std::this_thread::sleep_for(std::chrono::milliseconds(50));
          lastWall = std::chrono::steady_clock::now();
          continue;
        }
        // Keep device open briefly (<=2s) writing silence so rapid back-to-back SFX have 0ms reopen latency.
      } else {
        wasIdle = false;
      }

      if (!client && runningVoices > 0 && now >= nextWasapiRetry) {
        if (openWasapi()) {
          lastWall = now;
        } else {
          nextWasapiRetry = now + std::chrono::milliseconds(1500);
        }
      }

      // Check 500ms main-thread stall watchdog.
      bool watchdogMuted = false;
      if (watchdogEnabled_.load(std::memory_order_relaxed)) {
        const int64_t ageNs = SteadyNowNs() - lastHeartbeatNs_.load(std::memory_order_relaxed);
        if (ageNs > 500'000'000LL) watchdogMuted = true;
      }
      const float targetMaster = (masterMuted_.load(std::memory_order_relaxed) || watchdogMuted) ? 0.f : 1.f;

      if (client && render && clock && bufferFrames > 0) {
        UINT32 padding = 0;
        if (FAILED(client->GetCurrentPadding(&padding))) {
          releaseWasapi();
          nextWasapiRetry = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
          continue;
        }
        const UINT32 avail = bufferFrames > padding ? (bufferFrames - padding) : 0;
        bool wasapiFailed = false;
        if (avail > 0) {
          if (mixScratch.size() < size_t(avail) * 2) mixScratch.resize(size_t(avail) * 2);
          std::memset(mixScratch.data(), 0, size_t(avail) * 2 * sizeof(float));

          const float rampStep = 1.0f / (std::max)(1.0f, float(mixRate) * 0.004f);  // 4ms click-free ramp
          const double invMixRate = 1.0 / double(mixRate);

          for (auto& v : voices) {
            if (!v.active || v.paused || !v.prepared || !v.source || v.eofSubmitted) continue;
            const double clipDur = v.source->DurationSeconds();
            const uint32_t srcRate = v.source->SampleRate();
            if (clipDur <= 0.0 || srcRate == 0) { finishVoice(v, 0.0); continue; }
            const double secPerDevFrame = v.speed * invMixRate;
            const UINT32 count = RenderFrameCount(avail, v.loop, v.cursorSec, clipDur, secPerDevFrame);
            if (count == 0) {
              v.eofSubmitted = true;
              v.eofDeviceFrame = writtenFrames;
              continue;
            }
            const float busGain = busGains_[size_t(v.bus)].load(std::memory_order_relaxed);
            const float baseVol = v.muted ? 0.f : (v.volume * busGain);
            // Equal-power stereo panning (pan in [-1, 1]).
            const float angle = (v.pan + 1.0f) * 0.25f * 3.14159265f;
            const float panL = std::cos(angle) * 1.41421356f;
            const float panR = std::sin(angle) * 1.41421356f;
            const float targetL = baseVol * (std::min)(panL, 1.4142f);
            const float targetR = baseVol * (std::min)(panR, 1.4142f);

            std::vector<TimelineSegment> segs;
            if (v.trackClock) segs.reserve(2);
            uint64_t segStartDev = writtenFrames;
            double segStartMedia = v.cursorSec;
            uint32_t segFrames = 0;
            auto flushSeg = [&]() {
              if (v.trackClock && segFrames > 0) {
                segs.push_back({segStartDev, segFrames, segStartMedia, secPerDevFrame, v.epoch});
                segFrames = 0;
              }
            };

            const double packetStart = v.cursorSec;
            bool stoppedMidPacket = false;
            for (UINT32 i = 0; i < count; ++i) {
              if (v.loop && v.cursorSec >= clipDur) {
                flushSeg();
                const double loopBase = (v.offsetSec > 0.0 && v.offsetSec < clipDur) ? v.offsetSec : 0.0;
                const double loopSpan = (std::max)(1e-3, clipDur - loopBase);
                v.cursorSec = loopBase + std::fmod((std::max)(0.0, v.cursorSec - loopBase), loopSpan);
                segStartDev = writtenFrames + i;
                segStartMedia = v.cursorSec;
              }
              const double sampleTime = v.loop ? v.cursorSec : (packetStart + i * secPerDevFrame);
              float sl = 0.f, sr = 0.f;
              v.source->SampleStereo(sampleTime * double(srcRate), sl, sr);
              if (v.loop) v.cursorSec += secPerDevFrame;
              ++segFrames;

              float env = 1.0f;
              if (v.fadeInSec > 1e-4f && v.fadeInElapsed < v.fadeInSec) {
                env *= std::clamp(v.fadeInElapsed / v.fadeInSec, 0.f, 1.f);
                v.fadeInElapsed += float(invMixRate);
              }
              if (v.fadingOut) {
                if (v.fadeOutRem <= 0.f) {
                  v.active = false;
                  v.fadingOut = false;
                  stoppedMidPacket = true;
                  break;
                }
                env *= std::clamp(v.fadeOutRem / (std::max)(1e-4f, v.fadeOutDur), 0.f, 1.f);
                v.fadeOutRem -= float(invMixRate);
              }
              const float dstL = targetL * env;
              const float dstR = targetR * env;
              v.curGainL += std::clamp(dstL - v.curGainL, -rampStep, rampStep);
              v.curGainR += std::clamp(dstR - v.curGainR, -rampStep, rampStep);
              mixScratch[size_t(i) * 2] += sl * v.curGainL;
              mixScratch[size_t(i) * 2 + 1] += sr * v.curGainR;
            }
            if (!v.loop && !stoppedMidPacket) {
              v.cursorSec = (std::min)(clipDur, packetStart + count * secPerDevFrame);
              if (v.cursorSec >= clipDur) {
                v.eofSubmitted = true;
                v.eofDeviceFrame = writtenFrames + count;
              }
            }
            flushSeg();
            if (v.trackClock && v.state && !segs.empty()) {
              std::lock_guard<std::mutex> lk(v.state->clockMutex);
              for (const auto& s : segs) v.state->timeline.Append(s);
            }
            if (stoppedMidPacket) {
              v.paused = false;
              v.eofSubmitted = false;
              v.source.reset();
              v.prepared = false;
              if (v.state) {
                v.state->playing.store(false, std::memory_order_relaxed);
                v.state->paused.store(false, std::memory_order_relaxed);
                v.state->finished.store(false, std::memory_order_relaxed);
                v.state->outputRunning.store(false, std::memory_order_relaxed);
                v.state->hasClockTime.store(false, std::memory_order_release);
                std::lock_guard<std::mutex> lk(v.state->clockMutex);
                v.state->timeline.Clear();
                v.state->anchor.valid = false;
              }
            }
          }

          BYTE* dst = nullptr;
          if (SUCCEEDED(render->GetBuffer(avail, &dst)) && dst) {
            for (UINT32 i = 0; i < avail; ++i) {
              masterRamp += std::clamp(targetMaster - masterRamp, -rampStep, rampStep);
              const float l = SoftLimit(mixScratch[size_t(i) * 2] * masterRamp);
              const float r = SoftLimit(mixScratch[size_t(i) * 2 + 1] * masterRamp);
              const float mono = (l + r) * 0.5f;
              if (mixFormat == MixSampleFormat::Float32) {
                auto* out = reinterpret_cast<float*>(dst) + size_t(i) * mixChannels;
                if (mixChannels == 1) out[0] = mono;
                else for (uint16_t ch = 0; ch < mixChannels; ++ch) out[ch] = ch == 0 ? l : (ch == 1 ? r : 0.f);
              } else if (mixFormat == MixSampleFormat::Pcm16) {
                auto* out = reinterpret_cast<int16_t*>(dst) + size_t(i) * mixChannels;
                if (mixChannels == 1) out[0] = int16_t(std::clamp(int(std::lrintf(mono * 32767.f)), -32768, 32767));
                else {
                  const int16_t il = int16_t(std::clamp(int(std::lrintf(l * 32767.f)), -32768, 32767));
                  const int16_t ir = int16_t(std::clamp(int(std::lrintf(r * 32767.f)), -32768, 32767));
                  for (uint16_t ch = 0; ch < mixChannels; ++ch) out[ch] = ch == 0 ? il : (ch == 1 ? ir : 0);
                }
              } else if (mixFormat == MixSampleFormat::Pcm24) {
                auto* out = dst + size_t(i) * mixChannels * 3;
                auto write24 = [&](uint16_t ch, float val) {
                  const int32_t v24 = int32_t(std::clamp(std::llround(double(val) * 8388607.0), -8388608LL, 8388607LL));
                  out[ch * 3 + 0] = BYTE(v24 & 0xFF);
                  out[ch * 3 + 1] = BYTE((v24 >> 8) & 0xFF);
                  out[ch * 3 + 2] = BYTE((v24 >> 16) & 0xFF);
                };
                if (mixChannels == 1) write24(0, mono);
                else for (uint16_t ch = 0; ch < mixChannels; ++ch) write24(ch, ch == 0 ? l : (ch == 1 ? r : 0.f));
              } else {
                auto* out = reinterpret_cast<int32_t*>(dst) + size_t(i) * mixChannels;
                if (mixChannels == 1) out[0] = int32_t(std::clamp(std::llround(double(mono) * 2147483647.0), -2147483648LL, 2147483647LL));
                else {
                  const int32_t il = int32_t(std::clamp(std::llround(double(l) * 2147483647.0), -2147483648LL, 2147483647LL));
                  const int32_t ir = int32_t(std::clamp(std::llround(double(r) * 2147483647.0), -2147483648LL, 2147483647LL));
                  for (uint16_t ch = 0; ch < mixChannels; ++ch) out[ch] = ch == 0 ? il : (ch == 1 ? ir : 0);
                }
              }
            }
            wasapiFailed = FAILED(render->ReleaseBuffer(avail, 0));
            writtenFrames += avail;
            if (!wasapiFailed && !wasapiRunning) {
              if (SUCCEEDED(client->Start())) wasapiRunning = true;
              else wasapiFailed = true;
            }
          } else {
            wasapiFailed = true;
          }
        }

        if (wasapiFailed) {
          releaseWasapi();
          lastWall = std::chrono::steady_clock::now();
          nextWasapiRetry = lastWall + std::chrono::milliseconds(500);
          continue;
        }

        // Hardware IAudioClock -> per-voice media-time + exact short-clip EOF drain detection!
        lastWall = std::chrono::steady_clock::now();
        UINT64 pos = 0, qpcPos100ns = 0;
        if (wasapiRunning && SUCCEEDED(clock->GetPosition(&pos, &qpcPos100ns)) && clockFreq > 0) {
          LARGE_INTEGER qpcNow{}, qpcFreq{};
          QueryPerformanceCounter(&qpcNow);
          QueryPerformanceFrequency(&qpcFreq);
          const int64_t nowSteady = SteadyNowNs();
          const double devFrame = double(pos) * double(mixRate) / double(clockFreq);
          double qpcLagSec = 0.0;
          if (qpcPos100ns > 0 && qpcFreq.QuadPart > 0) {
            const double now100ns = double(qpcNow.QuadPart) * 1e7 / double(qpcFreq.QuadPart);
            const double lag = (now100ns - double(qpcPos100ns)) * 1e-7;
            if (std::isfinite(lag) && lag >= 0.0 && lag <= 0.08) qpcLagSec = lag;
          }
          for (auto& v : voices) {
            if (!v.active || !v.prepared || !v.source) continue;
            if (v.state) v.state->outputRunning.store(!v.paused, std::memory_order_relaxed);
            const double clipDur = v.source->DurationSeconds();
            if (v.eofSubmitted && devFrame + qpcLagSec * double(mixRate) >= double(v.eofDeviceFrame)) {
              finishVoice(v, clipDur);
              continue;
            }
            if (!v.trackClock || v.paused || !v.state) continue;
            std::lock_guard<std::mutex> lk(v.state->clockMutex);
            const auto pt = v.state->timeline.Lookup(devFrame, v.epoch);
            if (pt.found) {
              const double packetSpeed = std::clamp(pt.mediaSecondsPerDeviceFrame * double(mixRate), 0.1, 4.0);
              const double effectiveDur = (std::max)(0.0, clipDur - v.state->mediaOffset);
              double timelineSec = (std::max)(0.0, pt.mediaSeconds - v.state->mediaOffset) + qpcLagSec * packetSpeed;
              if (effectiveDur > 0.0) {
                timelineSec = v.loop ? std::fmod(timelineSec, effectiveDur) : (std::min)(timelineSec, effectiveDur);
              }
              if (v.epoch == v.state->requestedEpoch.load(std::memory_order_acquire)) {
                v.state->anchor = {timelineSec, nowSteady, packetSpeed, effectiveDur, v.epoch, v.loop, true};
                v.state->lastMediaTime.store(timelineSec, std::memory_order_relaxed);
                v.state->hasClockTime.store(true, std::memory_order_release);
              }
            }
          }
        }

        // Wait on WASAPI buffer event OR new command event (zero spin!).
        if (eventCallbackMode && bufferEvent && wakeEvent_) {
          HANDLE handles[2] = {bufferEvent, wakeEvent_};
          WaitForMultipleObjects(2, handles, FALSE, 20);
        } else if (wakeEvent_) {
          WaitForSingleObject(wakeEvent_, 6);
        } else {
          std::this_thread::sleep_for(std::chrono::milliseconds(6));
        }
      } else {
        // Headless / no-audio-device fallback: advance active voices on monotonic wall clock.
        const auto curWall = std::chrono::steady_clock::now();
        const double dt = std::clamp(std::chrono::duration<double>(curWall - lastWall).count(), 0.0, 0.25);
        lastWall = curWall;
        for (auto& v : voices) {
          if (!v.active || v.paused || !v.prepared || !v.source) continue;
          const double clipDur = v.source->DurationSeconds();
          v.cursorSec += dt * v.speed;
          if (clipDur > 0.0 && v.cursorSec >= clipDur) {
            if (v.loop) {
              const double loopBase = (v.offsetSec > 0.0 && v.offsetSec < clipDur) ? v.offsetSec : 0.0;
              const double loopSpan = clipDur - loopBase;
              v.cursorSec = loopSpan > 1e-6 ? (loopBase + std::fmod(v.cursorSec - loopBase, loopSpan)) : loopBase;
            } else {
              finishVoice(v, clipDur);
              continue;
            }
          }
          if (v.trackClock && v.state) {
            const double timelineSec = (std::max)(0.0, v.cursorSec - v.offsetSec);
            const double effectiveDur = (std::max)(0.0, clipDur - v.offsetSec);
            std::lock_guard<std::mutex> lk(v.state->clockMutex);
            if (v.epoch == v.state->requestedEpoch.load(std::memory_order_acquire)) {
              v.state->anchor = {timelineSec, SteadyNowNs(), v.speed, effectiveDur, v.epoch, v.loop, true};
              v.state->lastMediaTime.store(timelineSec, std::memory_order_relaxed);
              v.state->hasClockTime.store(true, std::memory_order_release);
            }
          }
        }
        if (wakeEvent_) WaitForSingleObject(wakeEvent_, 8);
        else std::this_thread::sleep_for(std::chrono::milliseconds(8));
      }
    }
  }

  Mixer() {
    for (auto& g : busGains_) g.store(1.0f, std::memory_order_relaxed);
  }

 public:
  static Mixer& Instance() noexcept;
  VoiceId StartVoice(const VoiceStartParams& params, std::shared_ptr<VoiceState> externalState = nullptr);
  void StopVoice(VoiceId id, float fadeOutSec = 0.0f) noexcept;
  void DestroyVoice(VoiceId id) noexcept;
  void StopBus(AudioBus bus, float fadeOutSec = 0.0f) noexcept;
  void StopAll(float fadeOutSec = 0.0f) noexcept;
  void SetVoiceVolume(VoiceId id, float volume, float pan = 0.0f) noexcept;
  void SetVoiceSpeed(VoiceId id, double speed) noexcept;
  void SetVoiceMuted(VoiceId id, bool muted) noexcept;
  void PauseVoice(VoiceId id) noexcept;
  void ResumeVoice(VoiceId id) noexcept;
  void SeekVoice(VoiceId id, double seconds, uint32_t targetEpoch = 0) noexcept;
  void SetBusGain(AudioBus bus, float gain) noexcept;
  void SetMasterMuted(bool muted) noexcept;
  void SetWatchdogEnabled(bool enabled) noexcept;
  void TouchHeartbeat() noexcept;
  bool IsVoiceActive(VoiceId id) const noexcept;
  size_t ActiveVoiceCount() const noexcept;
};

// Out-of-line definitions ensure guaranteed external symbol emission in 8-TU builds
// (eff_audio_anim_math.cpp) and clean inline linkage in single-TU builds.
EIEM_AUDIO_LINKAGE Mixer& Mixer::Instance() noexcept {
  static Mixer* inst = new Mixer();
  return *inst;
}

EIEM_AUDIO_LINKAGE VoiceId Mixer::StartVoice(const VoiceStartParams& params,
                                             std::shared_ptr<VoiceState> externalState) {
  const VoiceId id = nextVoiceId_.fetch_add(1, std::memory_order_relaxed);
  auto st = externalState ? std::move(externalState) : std::make_shared<VoiceState>();
  const uint32_t nextEp = st->requestedEpoch.fetch_add(1, std::memory_order_acq_rel) + 1;
  st->retired.store(false, std::memory_order_release);
  st->playing.store(true, std::memory_order_release);
  st->paused.store(params.startPaused, std::memory_order_relaxed);
  st->hasClockTime.store(false, std::memory_order_release);
  {
    std::lock_guard<std::mutex> lk(st->clockMutex);
    st->anchor.valid = false;
  }
  {
    std::lock_guard<std::mutex> lk(liveIdsMutex_);
    liveVoiceStates_[id] = st;
  }
  Cmd c;
  c.kind = Cmd::Kind::Start;
  c.id = id;
  c.start = params;
  c.state = std::move(st);
  c.epoch = nextEp;
  EnqueueCmd(std::move(c));
  return id;
}

EIEM_AUDIO_LINKAGE void Mixer::StopVoice(VoiceId id, float fadeOutSec) noexcept {
  if (!id) return;
  Cmd c; c.kind = Cmd::Kind::Stop; c.id = id; c.valueF = fadeOutSec;
  EnqueueCmd(std::move(c));
}

EIEM_AUDIO_LINKAGE void Mixer::DestroyVoice(VoiceId id) noexcept {
  if (!id) return;
  Cmd c; c.kind = Cmd::Kind::Destroy; c.id = id;
  EnqueueCmd(std::move(c));
}

EIEM_AUDIO_LINKAGE void Mixer::StopBus(AudioBus bus, float fadeOutSec) noexcept {
  Cmd c; c.kind = Cmd::Kind::StopBus; c.bus = bus; c.valueF = fadeOutSec;
  EnqueueCmd(std::move(c));
}

EIEM_AUDIO_LINKAGE void Mixer::StopAll(float fadeOutSec) noexcept {
  Cmd c; c.kind = Cmd::Kind::StopAll; c.valueF = fadeOutSec;
  EnqueueCmd(std::move(c));
}

EIEM_AUDIO_LINKAGE void Mixer::SetVoiceVolume(VoiceId id, float volume, float pan) noexcept {
  if (!id) return;
  Cmd c; c.kind = Cmd::Kind::SetVolPan; c.id = id; c.valueF = volume; c.valueF2 = pan;
  EnqueueCmd(std::move(c));
}

EIEM_AUDIO_LINKAGE void Mixer::SetVoiceSpeed(VoiceId id, double speed) noexcept {
  if (!id) return;
  Cmd c; c.kind = Cmd::Kind::SetSpeed; c.id = id; c.valueD = speed;
  EnqueueCmd(std::move(c));
}

EIEM_AUDIO_LINKAGE void Mixer::SetVoiceMuted(VoiceId id, bool muted) noexcept {
  if (!id) return;
  Cmd c; c.kind = Cmd::Kind::SetMuted; c.id = id; c.flag = muted;
  EnqueueCmd(std::move(c));
}

EIEM_AUDIO_LINKAGE void Mixer::PauseVoice(VoiceId id) noexcept {
  if (!id) return;
  Cmd c; c.kind = Cmd::Kind::Pause; c.id = id;
  EnqueueCmd(std::move(c));
}

EIEM_AUDIO_LINKAGE void Mixer::ResumeVoice(VoiceId id) noexcept {
  if (!id) return;
  Cmd c; c.kind = Cmd::Kind::Resume; c.id = id;
  EnqueueCmd(std::move(c));
}

EIEM_AUDIO_LINKAGE void Mixer::SeekVoice(VoiceId id, double seconds, uint32_t targetEpoch) noexcept {
  if (!id) return;
  Cmd c; c.kind = Cmd::Kind::Seek; c.id = id; c.valueD = seconds; c.epoch = targetEpoch;
  EnqueueCmd(std::move(c));
}

EIEM_AUDIO_LINKAGE void Mixer::SetBusGain(AudioBus bus, float gain) noexcept {
  const size_t idx = size_t(bus);
  if (idx < size_t(AudioBus::Count)) busGains_[idx].store(std::clamp(gain, 0.f, 2.f), std::memory_order_relaxed);
}

EIEM_AUDIO_LINKAGE void Mixer::SetMasterMuted(bool muted) noexcept {
  masterMuted_.store(muted, std::memory_order_relaxed);
}

EIEM_AUDIO_LINKAGE void Mixer::SetWatchdogEnabled(bool enabled) noexcept {
  watchdogEnabled_.store(enabled, std::memory_order_relaxed);
  if (enabled) TouchHeartbeat();
}

EIEM_AUDIO_LINKAGE void Mixer::TouchHeartbeat() noexcept {
  lastHeartbeatNs_.store(SteadyNowNs(), std::memory_order_relaxed);
}

EIEM_AUDIO_LINKAGE bool Mixer::IsVoiceActive(VoiceId id) const noexcept {
  if (!id) return false;
  std::lock_guard<std::mutex> lk(liveIdsMutex_);
  auto it = liveVoiceStates_.find(id);
  if (it == liveVoiceStates_.end()) return false;
  auto sp = it->second.lock();
  return sp && sp->playing.load(std::memory_order_acquire) && !sp->retired.load(std::memory_order_acquire);
}

EIEM_AUDIO_LINKAGE size_t Mixer::ActiveVoiceCount() const noexcept {
  return activeVoiceCount_.load(std::memory_order_relaxed);
}

#endif  // _WIN32
#endif  // !EIEM_SPLIT_TU_BUILD || EIEM_IMPL_AUDIO_ANIM_MATH

#ifdef _WIN32
// Backward-compatible RAII timeline-synchronized audio player backed directly
// by the unified event-driven WASAPI software Mixer (zero per-stream OS threads!).
class Player {
  std::shared_ptr<VoiceState> state_ = std::make_shared<VoiceState>();
  VoiceId voiceId_ = 0;
  AudioBus bus_ = AudioBus::Timeline;
  bool shutdownRequested_ = false;
  float pendingPan_ = 0.0f;
  float pendingVol_ = 1.0f;
  bool pendingMuted_ = false;
  mutable uint32_t smoothEpoch_ = 0;
  mutable bool smoothValid_ = false;
  mutable double smoothTime_ = 0.0;
  mutable int64_t smoothWallNs_ = 0;

  static int64_t SteadyNowNs() noexcept {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
  }

 public:
  explicit Player(AudioBus bus = AudioBus::Timeline) : bus_(bus) {}
  ~Player() { Shutdown(); }
  Player(const Player&) = delete;
  Player& operator=(const Player&) = delete;

  void Start(const std::filesystem::path& path, double startTime, double offset,
             bool loop, double speed, float volume, float fadeInSec = 0.0f, float pan = 0.0f) {
    shutdownRequested_ = false;
    pendingVol_ = std::clamp(volume, 0.f, 2.f);
    pendingPan_ = std::clamp(pan, -1.f, 1.f);
    VoiceStartParams p;
    p.path = path;
    p.bus = bus_;
    p.startTime = startTime;
    p.offset = offset;
    p.speed = speed;
    p.volume = pendingVol_;
    p.pan = pendingPan_;
    p.fadeInSec = fadeInSec;
    p.loop = loop;
    p.trackClock = true;
    if (voiceId_) {
      Mixer::Instance().DestroyVoice(voiceId_);
      voiceId_ = 0;
    }
    voiceId_ = Mixer::Instance().StartVoice(p, state_);
    if (pendingMuted_) Mixer::Instance().SetVoiceMuted(voiceId_, true);
  }

  void Seek(double seconds) {
    if (!voiceId_) return;
    const uint32_t nextEp = state_->requestedEpoch.fetch_add(1, std::memory_order_acq_rel) + 1;
    state_->hasClockTime.store(false, std::memory_order_release);
    {
      std::lock_guard<std::mutex> clk(state_->clockMutex);
      state_->anchor.valid = false;
    }
    Mixer::Instance().SeekVoice(voiceId_, seconds, nextEp);
  }

  void Pause() {
    if (voiceId_) Mixer::Instance().PauseVoice(voiceId_);
  }

  void Resume() {
    if (voiceId_) Mixer::Instance().ResumeVoice(voiceId_);
  }

  void Stop(float fadeOutSec = 0.0f) {
    if (!voiceId_) return;
    state_->requestedEpoch.fetch_add(1, std::memory_order_acq_rel);
    state_->hasClockTime.store(false, std::memory_order_release);
    {
      std::lock_guard<std::mutex> clk(state_->clockMutex);
      state_->anchor.valid = false;
    }
    Mixer::Instance().StopVoice(voiceId_, fadeOutSec);
  }

  void RequestShutdown() noexcept {
    shutdownRequested_ = true;
    if (voiceId_) {
      Mixer::Instance().DestroyVoice(voiceId_);
    }
  }

  bool WorkerExited() noexcept {
    if (!voiceId_) return true;
    return state_->retired.load(std::memory_order_acquire);
  }

  void Shutdown() {
    if (!voiceId_) return;
    RequestShutdown();
    voiceId_ = 0;
  }

  void SetVolume(float v) noexcept {
    pendingVol_ = std::clamp(v, 0.f, 2.f);
    if (voiceId_) Mixer::Instance().SetVoiceVolume(voiceId_, pendingVol_, pendingPan_);
  }
  void SetVolumeAndPan(float v, float pan) noexcept {
    pendingVol_ = std::clamp(v, 0.f, 2.f);
    pendingPan_ = std::clamp(pan, -1.f, 1.f);
    if (voiceId_) Mixer::Instance().SetVoiceVolume(voiceId_, pendingVol_, pendingPan_);
  }
  void SetSpeed(double s) noexcept {
    if (voiceId_) Mixer::Instance().SetVoiceSpeed(voiceId_, s);
  }
  void SetMuted(bool m) noexcept {
    pendingMuted_ = m;
    if (voiceId_) Mixer::Instance().SetVoiceMuted(voiceId_, m);
  }

  bool Playing() const noexcept { return state_->playing.load(std::memory_order_acquire); }
  bool OutputRunning() const noexcept { return state_->outputRunning.load(std::memory_order_acquire); }
  bool Paused() const noexcept { return state_->paused.load(std::memory_order_relaxed); }
  bool Finished() const noexcept { return state_->finished.load(std::memory_order_acquire); }
  double Duration() const noexcept { return state_->duration.load(std::memory_order_relaxed); }

  bool QueryMediaTime(double& outSeconds) const noexcept {
    if (!state_->hasClockTime.load(std::memory_order_acquire)) return false;
    if (state_->finished.load(std::memory_order_acquire) ||
        state_->paused.load(std::memory_order_relaxed)) {
      smoothValid_ = false;
      outSeconds = state_->lastMediaTime.load(std::memory_order_relaxed);
      return std::isfinite(outSeconds);
    }
    VoiceState::ClockAnchor a;
    {
      std::lock_guard<std::mutex> lk(state_->clockMutex);
      a = state_->anchor;
    }
    if (!a.valid) {
      smoothValid_ = false;
      outSeconds = state_->lastMediaTime.load(std::memory_order_relaxed);
      return std::isfinite(outSeconds);
    }
    const int64_t nowNs = SteadyNowNs();
    const double ageSec = std::clamp(double(nowNs - a.steadyNs) * 1e-9, 0.0, 0.08);
    double target = a.mediaTime + ageSec * a.speed;
    if (a.duration > 0.0) {
      if (a.loop) target = std::fmod((std::max)(0.0, target), a.duration);
      else target = (std::min)(target, a.duration);
    }
    if (!smoothValid_ || smoothEpoch_ != a.epoch) {
      smoothTime_ = target;
      smoothEpoch_ = a.epoch;
      smoothWallNs_ = nowNs;
      smoothValid_ = true;
    } else {
      const double dt = std::clamp(double(nowNs - smoothWallNs_) * 1e-9, 0.0, 0.1);
      const double predicted = smoothTime_ + dt * a.speed;
      const double err = target - predicted;
      const bool loopWrapped = a.loop && a.duration > 0.05 && err < -0.5 * a.duration;
      if (loopWrapped || std::fabs(err) > 0.12) {
        smoothTime_ = target;
      } else {
        const double rateScale = std::clamp(1.0 + err * 6.0, 0.92, 1.08);
        double next = smoothTime_ + dt * a.speed * rateScale;
        if (a.duration > 0.0) {
          if (a.loop) {
            if (next >= a.duration) next = std::fmod(next, a.duration);
            else if (next < 0.0) next = 0.0;
          } else if (next > a.duration) {
            next = a.duration;
          }
        }
        smoothTime_ = next;
      }
      smoothWallNs_ = nowNs;
    }
    outSeconds = smoothTime_;
    return std::isfinite(outSeconds);
  }

  std::string Error() const {
    if (!state_->hasError.load(std::memory_order_acquire)) return {};
    std::lock_guard<std::mutex> lk(state_->errorMutex);
    return state_->lastError;
  }
};
#endif  // _WIN32

#undef EIEM_AUDIO_LINKAGE
}  // namespace EiemAudioEngine
