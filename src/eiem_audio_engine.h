#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#endif

// Update-proof audio playback engine: built-in RIFF WAV decoder + dynamically
// loaded Windows MediaFoundation decoder (MP3/FLAC/M4A/AAC/OGG-if-installed)
// + WASAPI shared-mode render thread with hardware IAudioClock -> media-time
// timeline synchronization. Zero game/IL2CPP/Wwise dependencies.
namespace EiemAudioEngine {

struct DecodedClip {
  uint32_t sampleRate = 0;
  std::vector<float> stereoPcm;  // interleaved L, R float32 in [-1, 1]

  uint64_t FrameCount() const noexcept { return stereoPcm.size() / 2; }
  double DurationSeconds() const noexcept {
    return sampleRate ? double(FrameCount()) / double(sampleRate) : 0.0;
  }
};

inline uint32_t RenderFrameCount(uint32_t available, bool loop, double cursor,
                                 double duration, double mediaStep) noexcept {
  if (loop) return available;
  if (cursor >= duration) return 0;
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
      const double offset = std::min(deviceFrame - double(seg.deviceStart), double(seg.deviceCount));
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

// Built-in RIFF WAV decoder (PCM 8/16/24/32 + IEEE float32, mono/stereo/N-ch).
inline std::shared_ptr<const DecodedClip> DecodeWavBytes(const uint8_t* bytes, size_t size) {
  if (!bytes || size < 44 || std::memcmp(bytes, "RIFF", 4) != 0 || std::memcmp(bytes + 8, "WAVE", 4) != 0)
    return nullptr;
  uint16_t formatTag = 0, channels = 0, bitsPerSample = 0, blockAlign = 0;
  uint32_t sampleRate = 0;
  bool hasFmt = false;
  const uint8_t* dataPtr = nullptr;
  size_t dataSize = 0;

  size_t pos = 12;
  while (pos + 8 <= size) {
    const uint32_t chunkSize = ReadU32Le(bytes + pos + 4);
    const size_t body = pos + 8;
    if (body + chunkSize > size) break;
    if (std::memcmp(bytes + pos, "fmt ", 4) == 0 && chunkSize >= 16) {
      formatTag = ReadU16Le(bytes + body);
      channels = ReadU16Le(bytes + body + 2);
      sampleRate = ReadU32Le(bytes + body + 4);
      blockAlign = ReadU16Le(bytes + body + 12);
      bitsPerSample = ReadU16Le(bytes + body + 14);
      if (formatTag == 0xFFFE && chunkSize >= 40) {
        // WAVE_FORMAT_EXTENSIBLE: SubFormat first two bytes carry PCM(1) or IEEE_FLOAT(3).
        formatTag = ReadU16Le(bytes + body + 24);
      }
      hasFmt = true;
    } else if (std::memcmp(bytes + pos, "data", 4) == 0) {
      dataPtr = bytes + body;
      dataSize = chunkSize;
    }
    pos = body + chunkSize + (chunkSize & 1u);
  }
  if (!hasFmt || !dataPtr || !dataSize || !channels || !sampleRate || !blockAlign)
    throw std::runtime_error("WAV header or audio payload is incomplete");
  if (formatTag != 1 && formatTag != 3)
    throw std::runtime_error("unsupported WAV sample encoding");
  const size_t bytesPerSample = bitsPerSample / 8;
  if (!bytesPerSample || size_t(channels) * bytesPerSample > blockAlign)
    throw std::runtime_error("invalid WAV sample stride");
  if ((formatTag == 1 && bitsPerSample != 8 && bitsPerSample != 16 && bitsPerSample != 24 && bitsPerSample != 32) ||
      (formatTag == 3 && bitsPerSample != 32))
    throw std::runtime_error("unsupported WAV bit depth");

  const size_t frames = dataSize / blockAlign;
  if (!frames) throw std::runtime_error("WAV audio clip is empty");
  auto clip = std::make_shared<DecodedClip>();
  clip->sampleRate = sampleRate;
  clip->stereoPcm.resize(frames * 2);

  auto readChannel = [&](const uint8_t* framePtr, uint16_t ch) -> float {
    const uint8_t* s = framePtr + size_t(ch) * bytesPerSample;
    if (formatTag == 3) {
      float f = 0.f;
      std::memcpy(&f, s, 4);
      return std::isfinite(f) ? std::clamp(f, -1.f, 1.f) : 0.f;
    }
    if (bitsPerSample == 8) return (float(int(s[0]) - 128)) / 128.f;
    if (bitsPerSample == 16) {
      const int16_t v = int16_t(ReadU16Le(s));
      return float(v) / 32768.f;
    }
    if (bitsPerSample == 24) {
      int32_t v = int32_t(s[0]) | (int32_t(s[1]) << 8) | (int32_t(s[2]) << 16);
      if (v & 0x800000) v |= ~0xFFFFFF;
      return float(v) / 8388608.f;
    }
    const int32_t v = int32_t(ReadU32Le(s));
    return float(double(v) / 2147483648.0);
  };

  for (size_t i = 0; i < frames; ++i) {
    const uint8_t* fp = dataPtr + i * blockAlign;
    const float l = readChannel(fp, 0);
    const float r = channels >= 2 ? readChannel(fp, 1) : l;
    clip->stereoPcm[i * 2] = l;
    clip->stereoPcm[i * 2 + 1] = r;
  }
  return clip;
}

#ifdef _WIN32

// Set by DllMain(DLL_PROCESS_DETACH) so static destructors never call thread::join()
// under the Windows Loader Lock.
inline std::atomic<bool> processDetaching{false};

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

// Dynamically loaded Windows MediaFoundation decoder (zero static DLL import!).
inline std::shared_ptr<const DecodedClip> DecodeWithMediaFoundation(
    const std::filesystem::path& path, const std::atomic<bool>* cancel = nullptr) {
  static const GUID kMfMtMajorType = {0x48eba18e, 0xf8c9, 0x4687, {0xbf, 0x11, 0x0a, 0x74, 0xc9, 0xf9, 0x6a, 0x8f}};
  static const GUID kMfMtSubtype = {0xf7e34c9a, 0x42e8, 0x4714, {0xb7, 0x4b, 0xcb, 0x29, 0xd7, 0x2c, 0x35, 0xe5}};
  static const GUID kMfMediaTypeAudio = {0x73647561, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
  static const GUID kMfAudioFormatFloat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
  static const GUID kMfMtAudioNumChannels = {0x37e48bf5, 0x645e, 0x4c5b, {0x89, 0xde, 0xad, 0xa9, 0xe2, 0x9b, 0x69, 0x6a}};
  static const GUID kMfMtAudioSamplesPerSec = {0x5faeeae7, 0x0290, 0x4c31, {0x9e, 0x8a, 0xc5, 0x34, 0xf6, 0x8d, 0x9d, 0xba}};
  static const GUID kMfMtAudioBitsPerSample = {0xf2deb57f, 0x40fa, 0x4764, {0xaa, 0x33, 0xed, 0x4f, 0x2d, 0x1f, 0xf6, 0x69}};

  using CoInitFn = HRESULT(WINAPI*)(LPVOID, DWORD);
  using CoUninitFn = void(WINAPI*)();
  using MfStartupFn = HRESULT(WINAPI*)(ULONG, DWORD);
  using MfShutdownFn = HRESULT(WINAPI*)();
  using MfCreateTypeFn = HRESULT(WINAPI*)(IMFMediaType**);
  using MfCreateReaderFn = HRESULT(WINAPI*)(LPCWSTR, IMFAttributes*, IMFSourceReader**);

  HMODULE ole32 = CachedSystemLibrary(L"ole32.dll");
  HMODULE mfplat = CachedSystemLibrary(L"mfplat.dll");
  HMODULE mfread = CachedSystemLibrary(L"mfreadwrite.dll");
  if (!ole32 || !mfplat || !mfread)
    throw std::runtime_error("Windows MediaFoundation audio decoder is unavailable");
  auto coInit = reinterpret_cast<CoInitFn>(GetProcAddress(ole32, "CoInitializeEx"));
  auto coUninit = reinterpret_cast<CoUninitFn>(GetProcAddress(ole32, "CoUninitialize"));
  auto mfStartup = reinterpret_cast<MfStartupFn>(GetProcAddress(mfplat, "MFStartup"));
  auto mfShutdown = reinterpret_cast<MfShutdownFn>(GetProcAddress(mfplat, "MFShutdown"));
  auto mfCreateType = reinterpret_cast<MfCreateTypeFn>(GetProcAddress(mfplat, "MFCreateMediaType"));
  auto mfCreateReader = reinterpret_cast<MfCreateReaderFn>(GetProcAddress(mfread, "MFCreateSourceReaderFromURL"));
  if (!coInit || !coUninit || !mfStartup || !mfShutdown || !mfCreateType || !mfCreateReader)
    throw std::runtime_error("Windows MediaFoundation audio entry points unavailable");

  const HRESULT comHr = coInit(nullptr, COINIT_MULTITHREADED);
  const bool ownsCom = SUCCEEDED(comHr);
  if (FAILED(comHr) && comHr != RPC_E_CHANGED_MODE)
    throw std::runtime_error("audio COM initialization failed");
  struct ComGuard {
    bool owns = false;
    CoUninitFn fn = nullptr;
    ~ComGuard() {
      if (owns && fn && !processDetaching.load(std::memory_order_acquire)) fn();
    }
  } comGuard{ownsCom, coUninit};

  if (FAILED(mfStartup(MF_VERSION, MFSTARTUP_NOSOCKET)))
    throw std::runtime_error("MediaFoundation startup failed");
  struct MfGuard {
    MfShutdownFn fn = nullptr;
    ~MfGuard() {
      if (fn && !processDetaching.load(std::memory_order_acquire)) fn();
    }
  } mfGuard{mfShutdown};

  IMFSourceReader* reader = nullptr;
  const std::wstring wide = path.wstring();
  if (FAILED(mfCreateReader(wide.c_str(), nullptr, &reader)) || !reader)
    throw std::runtime_error("could not open audio file with Windows MediaFoundation");
  struct Rel {
    IUnknown* ptr = nullptr;
    ~Rel() {
      if (ptr && !processDetaching.load(std::memory_order_acquire)) ptr->Release();
    }
  } readerGuard{reader};

  IMFMediaType* partial = nullptr;
  if (FAILED(mfCreateType(&partial)) || !partial)
    throw std::runtime_error("could not allocate audio media type");
  Rel partialGuard{partial};
  partial->SetGUID(kMfMtMajorType, kMfMediaTypeAudio);
  partial->SetGUID(kMfMtSubtype, kMfAudioFormatFloat);
  partial->SetUINT32(kMfMtAudioBitsPerSample, 32);
  if (FAILED(reader->SetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), nullptr, partial)))
    throw std::runtime_error("unsupported audio codec for MediaFoundation decoding");

  UINT32 sampleRate = 0, channels = 0;
  auto readCurrentFormat = [&]() {
    IMFMediaType* actual = nullptr;
    if (FAILED(reader->GetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), &actual)) || !actual)
      throw std::runtime_error("could not read decoded audio format");
    Rel actualGuard{actual};
    UINT32 sr = 0, ch = 0;
    actual->GetUINT32(kMfMtAudioSamplesPerSec, &sr);
    actual->GetUINT32(kMfMtAudioNumChannels, &ch);
    if (!sr || !ch) throw std::runtime_error("decoded audio format is invalid");
    sampleRate = sr;
    channels = ch;
  };
  readCurrentFormat();

  auto clip = std::make_shared<DecodedClip>();
  clip->sampleRate = sampleRate;
  constexpr size_t kMaxSamples = 128u * 1024u * 1024u;  // 512 MiB float32 safety cap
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

inline std::shared_ptr<const DecodedClip> DecodeFile(
    const std::filesystem::path& path, const std::atomic<bool>* cancel = nullptr) {
  std::ifstream input(path, std::ios::binary);
  if (!input) throw std::runtime_error("audio file could not be opened");
  uint8_t header[12]{};
  input.read(reinterpret_cast<char*>(header), sizeof(header));
  if (input.gcount() == 12 && std::memcmp(header, "RIFF", 4) == 0 && std::memcmp(header + 8, "WAVE", 4) == 0) {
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

// Asynchronous WASAPI shared-mode audio player with hardware IAudioClock
// synchronization, FIFO command queue, device-loss reconnection, and
// Loader-Lock-safe shutdown.
class Player {
  struct Command {
    enum class Kind { None, Start, Seek, Pause, Resume, Stop } kind = Kind::None;
    std::filesystem::path path;
    double startTime = 0.0;
    double offset = 0.0;
    bool loop = false;
    double speed = 1.0;
    float volume = 1.0f;
  };

  // Shared ownership keeps worker thread memory valid even if DLL_PROCESS_DETACH
  // detaches the thread to avoid joining under the Windows Loader Lock.
  struct Core {
    mutable std::mutex mutex;
    std::atomic<bool> stopThread{false};
    std::deque<Command> queue;
    std::atomic<float> volume{1.0f};
    std::atomic<double> speed{1.0};
    std::atomic<bool> muted{false};
    std::atomic<bool> playing{false};
    std::atomic<bool> outputRunning{false};
    std::atomic<bool> paused{false};
    std::atomic<bool> finished{false};
    std::atomic<uint32_t> epoch{0};
    std::atomic<double> duration{0.0};
    std::atomic<double> lastMediaTime{0.0};
    std::atomic<bool> hasClockTime{false};
    std::atomic<bool> hasError{false};
    std::string lastError;

    mutable std::mutex clockMutex;
    AudioTimelineMap timeline;
    uint64_t deviceRate = 0;
    uint64_t lastKnownDeviceFrame = 0;
    double mediaOffset = 0.0;
  };

  std::shared_ptr<Core> core_ = std::make_shared<Core>();
  std::thread worker_;

  void EnsureWorkerLocked() {
    if (worker_.joinable()) return;
    core_->stopThread.store(false, std::memory_order_release);
    auto shared = core_;
    worker_ = std::thread([shared] { WorkerMain(shared); });
  }

  void PushCommandLocked(Command cmd, bool clearPrior = false) {
    if (clearPrior) core_->queue.clear();
    if (core_->queue.size() >= 64) core_->queue.pop_front();
    core_->queue.push_back(std::move(cmd));
  }

  static void WorkerMain(std::shared_ptr<Core> core) {
    using CoInitFn = HRESULT(WINAPI*)(LPVOID, DWORD);
    using CoUninitFn = void(WINAPI*)();
    using CoCreateFn = HRESULT(WINAPI*)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
    using CoTaskFreeFn = void(WINAPI*)(LPVOID);

    static const CLSID kClsidMmDeviceEnumerator = {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
    static const IID kIidMmDeviceEnumerator = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
    static const IID kIidAudioClient = {0x1cb9ad4c, 0xdbfa, 0x4c32, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}};
    static const IID kIidAudioRenderClient = {0xf294acfc, 0x3146, 0x4483, {0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2}};
    static const IID kIidAudioClock = {0xcd63314f, 0x3fba, 0x4a1b, {0x81, 0x2c, 0xef, 0x96, 0x35, 0x87, 0x28, 0xe7}};

    HMODULE ole32 = CachedSystemLibrary(L"ole32.dll");
    auto coInit = ole32 ? reinterpret_cast<CoInitFn>(GetProcAddress(ole32, "CoInitializeEx")) : nullptr;
    auto coUninit = ole32 ? reinterpret_cast<CoUninitFn>(GetProcAddress(ole32, "CoUninitialize")) : nullptr;
    auto coCreate = ole32 ? reinterpret_cast<CoCreateFn>(GetProcAddress(ole32, "CoCreateInstance")) : nullptr;
    auto coFree = ole32 ? reinterpret_cast<CoTaskFreeFn>(GetProcAddress(ole32, "CoTaskMemFree")) : nullptr;

    const bool ownsCom = coInit && SUCCEEDED(coInit(nullptr, COINIT_MULTITHREADED));
    struct ComDrop {
      bool owns = false;
      CoUninitFn fn = nullptr;
      ~ComDrop() {
        if (owns && fn && !processDetaching.load(std::memory_order_acquire)) fn();
      }
    } comDrop{ownsCom, coUninit};

    std::shared_ptr<const DecodedClip> clip;
    std::filesystem::path loadedPath;
    bool active = false, isPaused = false, loop = false;
    double cursorSeconds = 0.0;
    double offsetSeconds = 0.0;
    uint32_t currentEpoch = 0;

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioRenderClient* render = nullptr;
    IAudioClock* clock = nullptr;
    enum class MixSampleFormat { Float32, Pcm16, Pcm24, Pcm32 };
    uint32_t bufferFrames = 0;
    uint32_t mixRate = 48000;
    uint16_t mixChannels = 2;
    MixSampleFormat mixFormat = MixSampleFormat::Float32;
    uint64_t writtenFrames = 0;
    uint64_t clockFreq = 0;
    auto& wasapiRunning = core->outputRunning;

    auto releaseWasapi = [&]() {
      if (client && wasapiRunning) client->Stop();
      wasapiRunning = false;
      if (clock) { clock->Release(); clock = nullptr; }
      if (render) { render->Release(); render = nullptr; }
      if (client) { client->Release(); client = nullptr; }
      if (device) { device->Release(); device = nullptr; }
      if (enumerator) { enumerator->Release(); enumerator = nullptr; }
      writtenFrames = 0;
      clockFreq = 0;
    };
    struct WasapiGuard {
      decltype(releaseWasapi)& fn;
      ~WasapiGuard() {
        if (!processDetaching.load(std::memory_order_acquire)) fn();
      }
    } wasapiGuard{releaseWasapi};

    auto openWasapi = [&]() -> bool {
      if (client) return true;
      if (!coCreate || !coFree) return false;
      if (FAILED(coCreate(kClsidMmDeviceEnumerator, nullptr, CLSCTX_ALL, kIidMmDeviceEnumerator,
                          reinterpret_cast<void**>(&enumerator))) || !enumerator)
        return false;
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
      static const GUID kKsSubFloat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
      static const GUID kKsSubPcm = {0x00000001, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
      mixRate = mix->nSamplesPerSec ? mix->nSamplesPerSec : 48000;
      mixChannels = mix->nChannels ? mix->nChannels : 2;
      bool formatSupported = false;
      if (mix->wFormatTag == WAVE_FORMAT_IEEE_FLOAT && mix->wBitsPerSample == 32) {
        mixFormat = MixSampleFormat::Float32;
        formatSupported = true;
      } else if (mix->wFormatTag == WAVE_FORMAT_PCM) {
        if (mix->wBitsPerSample == 16) { mixFormat = MixSampleFormat::Pcm16; formatSupported = true; }
        else if (mix->wBitsPerSample == 24) { mixFormat = MixSampleFormat::Pcm24; formatSupported = true; }
        else if (mix->wBitsPerSample == 32) { mixFormat = MixSampleFormat::Pcm32; formatSupported = true; }
      } else if (mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
                 mix->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) {
        const auto* ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(mix);
        if (std::memcmp(&ext->SubFormat, &kKsSubFloat, sizeof(GUID)) == 0 && mix->wBitsPerSample == 32) {
          mixFormat = MixSampleFormat::Float32;
          formatSupported = true;
        } else if (std::memcmp(&ext->SubFormat, &kKsSubPcm, sizeof(GUID)) == 0) {
          if (mix->wBitsPerSample == 16) { mixFormat = MixSampleFormat::Pcm16; formatSupported = true; }
          else if (mix->wBitsPerSample == 24) { mixFormat = MixSampleFormat::Pcm24; formatSupported = true; }
          else if (mix->wBitsPerSample == 32) { mixFormat = MixSampleFormat::Pcm32; formatSupported = true; }
        }
      }
      if (!formatSupported) {
        coFree(mix);
        releaseWasapi();
        return false;
      }
      const REFERENCE_TIME durationHns = 1000000;  // 100 ms shared buffer
      const HRESULT initHr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, durationHns, 0, mix, nullptr);
      coFree(mix);
      if (FAILED(initHr) ||
          FAILED(client->GetBufferSize(&bufferFrames)) ||
          FAILED(client->GetService(kIidAudioRenderClient, reinterpret_cast<void**>(&render))) || !render ||
          FAILED(client->GetService(kIidAudioClock, reinterpret_cast<void**>(&clock))) || !clock) {
        releaseWasapi();
        return false;
      }
      if (FAILED(clock->GetFrequency(&clockFreq)) || !clockFreq) clockFreq = mixRate;
      writtenFrames = 0;
      {
        std::lock_guard<std::mutex> lk(core->clockMutex);
        core->timeline.Clear();
        core->deviceRate = mixRate;
        core->lastKnownDeviceFrame = 0;
      }
      return true;
    };

    auto lastWall = std::chrono::steady_clock::now();
    auto nextWasapiRetry = lastWall;
    auto finish = [&](double duration) {
      cursorSeconds = duration;
      active = false;
      core->lastMediaTime.store(std::max(0.0, duration - offsetSeconds), std::memory_order_relaxed);
      core->hasClockTime.store(true, std::memory_order_release);
      core->finished.store(true, std::memory_order_release);
      core->playing.store(false, std::memory_order_release);
      releaseWasapi();
    };

    while (!core->stopThread.load(std::memory_order_acquire)) {
      // Drain all pending FIFO commands in order (e.g. Start followed immediately by Pause).
      while (!core->stopThread.load(std::memory_order_acquire)) {
        Command cmd;
        {
          std::lock_guard<std::mutex> lk(core->mutex);
          if (core->queue.empty()) break;
          cmd = std::move(core->queue.front());
          core->queue.pop_front();
        }

        if (cmd.kind == Command::Kind::Stop) {
          active = false;
          isPaused = false;
          core->playing.store(false, std::memory_order_relaxed);
          core->paused.store(false, std::memory_order_relaxed);
          core->finished.store(false, std::memory_order_relaxed);
          core->hasClockTime.store(false, std::memory_order_release);
          releaseWasapi();
        } else if (cmd.kind == Command::Kind::Pause) {
          isPaused = true;
          core->paused.store(true, std::memory_order_relaxed);
          if (client && wasapiRunning) {
            client->Stop();
            wasapiRunning = false;
          }
        } else if (cmd.kind == Command::Kind::Resume) {
          isPaused = false;
          core->paused.store(false, std::memory_order_relaxed);
          lastWall = std::chrono::steady_clock::now();
          if (active && client && !wasapiRunning) {
            if (SUCCEEDED(client->Start())) {
              wasapiRunning = true;
            } else {
              releaseWasapi();
              nextWasapiRetry = lastWall + std::chrono::milliseconds(1000);
            }
          }
        } else if (cmd.kind == Command::Kind::Seek) {
          if (clip && core->finished.load(std::memory_order_relaxed)) {
            active = true;
            core->playing.store(true, std::memory_order_relaxed);
            nextWasapiRetry = std::chrono::steady_clock::now();
          }
          cursorSeconds = std::max(0.0, cmd.startTime + offsetSeconds);
          ++currentEpoch;
          core->epoch.store(currentEpoch, std::memory_order_relaxed);
          core->finished.store(false, std::memory_order_relaxed);
          core->hasClockTime.store(false, std::memory_order_release);
          core->lastMediaTime.store(std::max(0.0, cmd.startTime), std::memory_order_relaxed);
          if (client) {
            if (wasapiRunning) { client->Stop(); wasapiRunning = false; }
            client->Reset();
            writtenFrames = 0;
            std::lock_guard<std::mutex> lk(core->clockMutex);
            core->timeline.Clear();
            core->lastKnownDeviceFrame = 0;
          }
          lastWall = std::chrono::steady_clock::now();
        } else if (cmd.kind == Command::Kind::Start) {
          try {
            if (!clip || loadedPath != cmd.path) {
              clip = DecodeFile(cmd.path, &core->stopThread);
              loadedPath = cmd.path;
            }
            if (core->stopThread.load(std::memory_order_acquire)) break;
            core->duration.store(clip->DurationSeconds(), std::memory_order_relaxed);
            loop = cmd.loop;
            offsetSeconds = cmd.offset;
            cursorSeconds = std::max(0.0, cmd.startTime + offsetSeconds);
            ++currentEpoch;
            core->epoch.store(currentEpoch, std::memory_order_relaxed);
            active = true;
            isPaused = false;
            core->finished.store(false, std::memory_order_relaxed);
            core->playing.store(true, std::memory_order_relaxed);
            core->paused.store(false, std::memory_order_relaxed);
            core->hasClockTime.store(false, std::memory_order_release);
            core->lastMediaTime.store(std::max(0.0, cmd.startTime), std::memory_order_relaxed);
            {
              std::lock_guard<std::mutex> lk(core->clockMutex);
              core->mediaOffset = offsetSeconds;
              core->timeline.Clear();
            }
            {
              std::lock_guard<std::mutex> lk(core->mutex);
              core->lastError.clear();
              core->hasError.store(false, std::memory_order_release);
            }
            releaseWasapi();
            const bool opened = openWasapi();
            lastWall = std::chrono::steady_clock::now();
            nextWasapiRetry = opened ? lastWall : (lastWall + std::chrono::milliseconds(1500));
          } catch (const std::exception& e) {
            active = false;
            core->playing.store(false, std::memory_order_relaxed);
            core->paused.store(false, std::memory_order_relaxed);
            core->hasClockTime.store(false, std::memory_order_release);
            std::lock_guard<std::mutex> lk(core->mutex);
            core->lastError = e.what();
            core->hasError.store(true, std::memory_order_release);
          }
        }
      }

      if (core->stopThread.load(std::memory_order_acquire)) break;

      if (!active || isPaused || !clip) {
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
        lastWall = std::chrono::steady_clock::now();
        continue;
      }

      const double spd = std::clamp(core->speed.load(std::memory_order_relaxed), 0.1, 4.0);
      const float vol = core->muted.load(std::memory_order_relaxed)
                            ? 0.f
                            : std::clamp(core->volume.load(std::memory_order_relaxed), 0.f, 2.f);
      const double clipDur = clip->DurationSeconds();

      if (!client) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= nextWasapiRetry) {
          if (openWasapi()) {
            lastWall = now;
          } else {
            nextWasapiRetry = now + std::chrono::milliseconds(1500);
          }
        }
      }

      if (client && render && clock && bufferFrames > 0) {
        UINT32 padding = 0;
        if (FAILED(client->GetCurrentPadding(&padding))) {
          releaseWasapi();
          lastWall = std::chrono::steady_clock::now();
          nextWasapiRetry = lastWall + std::chrono::milliseconds(1000);
          continue;
        }
        const double secPerDeviceFrame = spd / double(mixRate);
        const UINT32 avail = RenderFrameCount(bufferFrames > padding ? bufferFrames - padding : 0,
                                              loop, cursorSeconds, clipDur, secPerDeviceFrame);
        bool wasapiFailed = false;
        if (avail > 0) {
          const double packetStart = cursorSeconds;
          BYTE* dst = nullptr;
          if (SUCCEEDED(render->GetBuffer(avail, &dst)) && dst) {
            const uint64_t totalClipFrames = clip->FrameCount();
            std::vector<TimelineSegment> segs;
            segs.reserve(2);
            uint64_t segStartDev = writtenFrames;
            double segStartMedia = cursorSeconds;
            uint32_t segFrames = 0;
            auto flushSeg = [&]() {
              if (segFrames > 0) {
                segs.push_back({segStartDev, segFrames, segStartMedia, secPerDeviceFrame, currentEpoch});
                segFrames = 0;
              }
            };

            for (UINT32 i = 0; i < avail; ++i) {
              float l = 0.f, r = 0.f;
              if (loop && cursorSeconds >= clipDur) {
                flushSeg();
                cursorSeconds = std::fmod(cursorSeconds, clipDur);
                segStartDev = writtenFrames + i;
                segStartMedia = cursorSeconds;
              }
              const double sampleTime = loop ? cursorSeconds : packetStart + i * secPerDeviceFrame;
              SampleStereoHermite(clip->stereoPcm.data(), totalClipFrames, sampleTime * double(clip->sampleRate), l, r);
              if (loop) cursorSeconds += secPerDeviceFrame;
              ++segFrames;
              l = std::clamp(l * vol, -1.f, 1.f);
              r = std::clamp(r * vol, -1.f, 1.f);
              if (mixFormat == MixSampleFormat::Float32) {
                auto* out = reinterpret_cast<float*>(dst) + size_t(i) * mixChannels;
                for (uint16_t ch = 0; ch < mixChannels; ++ch) out[ch] = ch == 0 ? l : (ch == 1 ? r : 0.f);
              } else if (mixFormat == MixSampleFormat::Pcm16) {
                auto* out = reinterpret_cast<int16_t*>(dst) + size_t(i) * mixChannels;
                const int16_t il = int16_t(std::clamp(int(std::lrintf(l * 32767.f)), -32768, 32767));
                const int16_t ir = int16_t(std::clamp(int(std::lrintf(r * 32767.f)), -32768, 32767));
                for (uint16_t ch = 0; ch < mixChannels; ++ch) out[ch] = ch == 0 ? il : (ch == 1 ? ir : 0);
              } else if (mixFormat == MixSampleFormat::Pcm24) {
                auto* out = dst + size_t(i) * mixChannels * 3;
                const int32_t il = int32_t(std::clamp(std::llround(double(l) * 8388607.0), -8388608LL, 8388607LL));
                const int32_t ir = int32_t(std::clamp(std::llround(double(r) * 8388607.0), -8388608LL, 8388607LL));
                for (uint16_t ch = 0; ch < mixChannels; ++ch) {
                  const int32_t v = ch == 0 ? il : (ch == 1 ? ir : 0);
                  out[ch * 3 + 0] = BYTE(v & 0xFF);
                  out[ch * 3 + 1] = BYTE((v >> 8) & 0xFF);
                  out[ch * 3 + 2] = BYTE((v >> 16) & 0xFF);
                }
              } else {
                auto* out = reinterpret_cast<int32_t*>(dst) + size_t(i) * mixChannels;
                const int32_t il = int32_t(std::clamp(std::llround(double(l) * 2147483647.0), -2147483648LL, 2147483647LL));
                const int32_t ir = int32_t(std::clamp(std::llround(double(r) * 2147483647.0), -2147483648LL, 2147483647LL));
                for (uint16_t ch = 0; ch < mixChannels; ++ch) out[ch] = ch == 0 ? il : (ch == 1 ? ir : 0);
              }
            }
            if (!loop) cursorSeconds = (std::min)(clipDur, packetStart + avail * secPerDeviceFrame);
            flushSeg();
            wasapiFailed = FAILED(render->ReleaseBuffer(avail, 0));
            if (!segs.empty()) {
              std::lock_guard<std::mutex> lk(core->clockMutex);
              for (const auto& s : segs) core->timeline.Append(s);
            }
            writtenFrames += avail;
            if (!wasapiFailed && !wasapiRunning) {
              if (SUCCEEDED(client->Start())) {
                wasapiRunning = true;
              } else {
                wasapiFailed = true;
              }
            }
          } else {
            wasapiFailed = true;
          }
          if (wasapiFailed) cursorSeconds = packetStart;
        }

        if (wasapiFailed) {
          releaseWasapi();
          lastWall = std::chrono::steady_clock::now();
          nextWasapiRetry = lastWall + std::chrono::milliseconds(1000);
          continue;
        }

        // Update authoritative hardware clock reading and keep wall clock fresh for seamless fallback.
        lastWall = std::chrono::steady_clock::now();
        UINT64 pos = 0;
        if (wasapiRunning && SUCCEEDED(clock->GetPosition(&pos, nullptr)) && clockFreq > 0) {
          const double devFrame = double(pos) * double(mixRate) / double(clockFreq);
          std::lock_guard<std::mutex> lk(core->clockMutex);
          core->lastKnownDeviceFrame = uint64_t(std::max(0.0, devFrame));
          const auto pt = core->timeline.Lookup(devFrame, currentEpoch);
          if (pt.found) {
            const double timelineSec = std::max(0.0, pt.mediaSeconds - core->mediaOffset);
            core->lastMediaTime.store(timelineSec, std::memory_order_relaxed);
            core->hasClockTime.store(true, std::memory_order_release);
          }
        }

        // Padding is from before this packet. A short first packet must still drain.
        if (!loop && !avail && cursorSeconds >= clipDur && padding == 0) finish(clipDur);
      } else {
        // Headless/no-audio-device fallback: advance on monotonic wall clock.
        const auto now = std::chrono::steady_clock::now();
        const double dt = std::clamp(std::chrono::duration<double>(now - lastWall).count(), 0.0, 0.25);
        lastWall = now;
        cursorSeconds += dt * spd;
        if (clipDur > 0.0 && cursorSeconds >= clipDur) {
          if (loop) cursorSeconds = std::fmod(cursorSeconds, clipDur);
          else { finish(clipDur); continue; }
        }
        core->lastMediaTime.store(std::max(0.0, cursorSeconds - offsetSeconds), std::memory_order_relaxed);
        core->hasClockTime.store(true, std::memory_order_release);
      }

      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
  }

 public:
  Player() = default;
  ~Player() { Shutdown(); }
  Player(const Player&) = delete;
  Player& operator=(const Player&) = delete;

  void Start(const std::filesystem::path& path, double startTime, double offset,
             bool loop, double speed, float volume) {
    std::lock_guard<std::mutex> lk(core_->mutex);
    core_->volume.store(std::clamp(volume, 0.f, 2.f), std::memory_order_relaxed);
    core_->speed.store(std::clamp(speed, 0.1, 4.0), std::memory_order_relaxed);
    EnsureWorkerLocked();
    PushCommandLocked({Command::Kind::Start, path, startTime, offset, loop, speed, volume}, true);
  }

  void Seek(double seconds) {
    std::lock_guard<std::mutex> lk(core_->mutex);
    if (!worker_.joinable()) return;
    PushCommandLocked({Command::Kind::Seek, {}, seconds, 0.0, false, 1.0, 1.0f});
  }

  void Pause() {
    std::lock_guard<std::mutex> lk(core_->mutex);
    if (!worker_.joinable()) return;
    PushCommandLocked({Command::Kind::Pause});
  }

  void Resume() {
    std::lock_guard<std::mutex> lk(core_->mutex);
    if (!worker_.joinable()) return;
    PushCommandLocked({Command::Kind::Resume});
  }

  void Stop() {
    std::lock_guard<std::mutex> lk(core_->mutex);
    if (!worker_.joinable()) return;
    PushCommandLocked({Command::Kind::Stop}, true);
  }

  void RequestShutdown() noexcept {
    core_->stopThread.store(true, std::memory_order_release);
  }

  bool WorkerExited() noexcept {
    return !worker_.joinable() || WaitForSingleObject(worker_.native_handle(), 0) == WAIT_OBJECT_0;
  }

  void Shutdown() {
    RequestShutdown();
    if (worker_.joinable()) {
      if (processDetaching.load(std::memory_order_acquire)) {
        // Avoid deadlocking under Windows Loader Lock during DLL_PROCESS_DETACH.
        worker_.detach();
      } else {
        worker_.join();
      }
    }
  }

  void SetVolume(float v) noexcept { core_->volume.store(std::clamp(v, 0.f, 2.f), std::memory_order_relaxed); }
  void SetSpeed(double s) noexcept { core_->speed.store(std::clamp(s, 0.1, 4.0), std::memory_order_relaxed); }
  void SetMuted(bool m) noexcept { core_->muted.store(m, std::memory_order_relaxed); }

  bool Playing() const noexcept { return core_->playing.load(std::memory_order_acquire); }
  bool OutputRunning() const noexcept { return core_->outputRunning.load(std::memory_order_acquire); }
  bool Paused() const noexcept { return core_->paused.load(std::memory_order_relaxed); }
  bool Finished() const noexcept { return core_->finished.load(std::memory_order_acquire); }
  double Duration() const noexcept { return core_->duration.load(std::memory_order_relaxed); }

  bool QueryMediaTime(double& outSeconds) const noexcept {
    if (!core_->hasClockTime.load(std::memory_order_acquire)) return false;
    outSeconds = core_->lastMediaTime.load(std::memory_order_relaxed);
    return std::isfinite(outSeconds);
  }

  std::string Error() const {
    if (!core_->hasError.load(std::memory_order_acquire)) return {};
    std::lock_guard<std::mutex> lk(core_->mutex);
    return core_->lastError;
  }
};
#endif  // _WIN32

}  // namespace EiemAudioEngine
