#pragma once
#include "eiem_native_view_writer.h"
#include "eiem_serialized_writer.h"
#include "eiem_input_span_view.h"
#include "eiem_load_performance.h"
#include <array>
#include <atomic>
#include <cstring>
#include <list>
#include <optional>
#include <new>
#include <winioctl.h>

// No game objects, author indexes or consumer lists. A source is only the
// file range/stream the game is actually asking to load. Untouched data blocks
// are neither read nor decoded. Limits bound a preparation task, not Mod size.
namespace EiemNativeRandomAccess {
using namespace EiemNativeInput;
using ReadRange = std::function<void(size_t, unsigned char*, size_t)>;
// The game entry point sets the preferred directory before installing load
// hooks. Standalone tools use the caller's temporary directory.
inline std::filesystem::path snapshotDirectory;
struct Limits {
  size_t directoryBytes = 16 * 1024 * 1024;
  size_t metadataBytes = 32 * 1024 * 1024;
  size_t blockBytes = 64 * 1024 * 1024;
  size_t fieldBytes = 16 * 1024 * 1024;
  size_t cacheBytes = 4 * 1024 * 1024;
  size_t readBytes = 64 * 1024 * 1024;
};
// A fixed input and fixed limits cannot succeed when retried in the same
// manifest generation. Keep this distinct from transient dependency failures.
struct InspectionBudgetExceeded : std::runtime_error {
  explicit InspectionBudgetExceeded(const char* reason="native inspection read budget exhausted") : std::runtime_error(reason) {}
};
struct Statistics {
  size_t reads = 0, encodedBytes = 0, inflatedBytes = 0, inflatedBlocks = 0;
  size_t cacheHits = 0, cacheResident = 0, cachePeak = 0, largestBlock = 0;
  size_t pinnedBytes = 0;
};
class File {
public:
  using SnapshotKey = std::array<uint64_t,9>;
private:
  HANDLE handle_ = INVALID_HANDLE_VALUE;
  uint64_t offset_ = 0;
  size_t available_ = 0;
  BY_HANDLE_FILE_INFORMATION stamp_{};
  std::mutex mutex_;
  bool frozen_ = false;
  bool directLease_ = false;
  mutable std::atomic<ULONGLONG> lastDirectVerifyTick_{0};
  mutable std::atomic<uint64_t> directBytesSinceVerify_{0};
  bool hasSnapshotKey_ = false;
  SnapshotKey snapshotKey_{};
  struct SourceHandle {
    HANDLE value;
    HANDLE Release() noexcept { HANDLE h = value; value = INVALID_HANDLE_VALUE; return h; }
    ~SourceHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
  };
  static constexpr size_t snapshotChunkBytes = 256 * 1024;
  static uint64_t QueryUsn(HANDLE file) noexcept {
    READ_FILE_USN_DATA versions{2, 3};
    alignas(USN_RECORD_V3) BYTE record[1024];
    DWORD bytes = 0;
    if (!DeviceIoControl(file, FSCTL_READ_FILE_USN_DATA, &versions, sizeof(versions),
                         record, sizeof(record), &bytes, nullptr) ||
        bytes < sizeof(USN_RECORD_COMMON_HEADER))
      return 0;
    USN_RECORD_COMMON_HEADER header{};
    std::memcpy(&header, record, sizeof(header));
    size_t off = 0;
    switch (header.MajorVersion) {
      case 2: off = offsetof(USN_RECORD_V2, Usn); break;
      case 3: off = offsetof(USN_RECORD_V3, Usn); break;
      default: return 0;
    }
    USN usn = 0;
    if (header.RecordLength <= bytes && header.RecordLength >= off + sizeof(usn))
      std::memcpy(&usn, record + off, sizeof(usn));
    return uint64_t(usn);
  }
  File() = default;
public:
  File(const std::filesystem::path& path, uint64_t offset, bool immutableAuthor = false) : offset_(offset) {
    handle_ = CreateFileW(path.c_str(), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    try {
      Require(handle_ != INVALID_HANDLE_VALUE && GetFileInformationByHandle(handle_, &stamp_),
              "native range source open/stamp failed");
      uint64_t size = (uint64_t(stamp_.nFileSizeHigh) << 32) | stamp_.nFileSizeLow;
      Require(offset <= size && size - offset <= SIZE_MAX && size <= INT64_MAX,
              "native range source offset differs");
      available_ = size_t(size - offset);
      if (immutableAuthor) Freeze();
    } catch (...) { if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_); throw; }
  }
  ~File() { if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_); }
  File(const File&) = delete;
  size_t Size() const { return available_; }
  HANDLE NativeHandle() const noexcept { return handle_; }
  // A retained handle survives rename/delete, but does not isolate in-place
  // writes. Only actual author payload demands freeze their backing bytes.
  // Metadata-only catalog reads and original game ranges stay lazy. The copy
  // uses bounded scratch memory and is deleted by Windows on close/crash.
  void Freeze() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (frozen_) return;
    auto snapshot = CopyRange(0, available_);
    std::swap(handle_, snapshot->handle_);
    offset_ = 0;
    stamp_ = snapshot->stamp_;
    frozen_ = true;
  }
  std::unique_ptr<File> SnapshotRange(size_t start, size_t length) {
    std::lock_guard<std::mutex> lock(mutex_);
    Require(start <= available_ && length <= available_ - start, "author snapshot range exceeds source");
    return CopyRange(start, length);
  }
  Bytes ReadAllProtected() {
    std::lock_guard<std::mutex> lock(mutex_);
    auto source = ProtectSource();
    VerifyStable();
    Bytes bytes(available_);
    if (!bytes.empty()) {
      SeekSnapshotSource(source.value, 0);
      for (size_t at = 0; at < bytes.size();) {
        const auto count = DWORD(std::min(bytes.size() - at, snapshotChunkBytes));
        EiemLoadPerformance::Scope performance(EiemLoadPerformance::NativeRead);
        performance.hit = true;
        ReadSnapshotSource(source.value, bytes.data() + at, count);
        EiemLoadPerformance::Bytes(EiemLoadPerformance::NativeRead, count);
        at += count;
      }
    }
    VerifyStable();
    return bytes;
  }
  bool GetSnapshotKey(SnapshotKey& out) const noexcept {
    if (!hasSnapshotKey_) return false;
    out = snapshotKey_;
    return true;
  }
  // Zero-copy read-only sub-range lease backed directly by the source file via ReOpenFile.
  // Eliminates multi-GB synchronous temp-file disk copies on heavy hub loads (e.g. Dijiang)
  // while preserving NTFS SnapshotKey identity for dds_digest_v1.cache, atomic-replace
  // immunity (FILE_SHARE_DELETE), in-place edit compatibility (FILE_SHARE_WRITE), and
  // mid-read stability checks (VerifyStable).
  std::shared_ptr<File> LeaseDirectRange(size_t start, size_t length) {
    std::lock_guard<std::mutex> lock(mutex_);
    Require(start <= available_ && length <= available_ - start, "author direct range exceeds source");
    VerifyStable();
    FILE_BASIC_INFO info{};
    const bool hasKey = GetFileInformationByHandleEx(handle_, FileBasicInfo, &info, sizeof(info)) &&
                        info.ChangeTime.QuadPart && (stamp_.nFileIndexHigh || stamp_.nFileIndexLow);
    SnapshotKey key{};
    static std::mutex directIndexMutex;
    static std::map<SnapshotKey, std::weak_ptr<File>> directLeases;
    if (hasKey) {
      const uint64_t usn = QueryUsn(handle_);
      key = SnapshotKey{stamp_.dwVolumeSerialNumber,
        (uint64_t(stamp_.nFileIndexHigh) << 32) | stamp_.nFileIndexLow,
        uint64_t(offset_ + available_), uint64_t(info.CreationTime.QuadPart),
        uint64_t(info.LastWriteTime.QuadPart), uint64_t(info.ChangeTime.QuadPart), offset_ + start, length, usn};
      if (usn != 0) {
        std::lock_guard<std::mutex> indexLock(directIndexMutex);
        if (auto found = directLeases.find(key); found != directLeases.end()) {
          if (auto live = found->second.lock(); live && live->Size() == length) return live;
          directLeases.erase(found);
        }
      }
    }
    SourceHandle reopened{ReOpenFile(handle_, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, FILE_FLAG_SEQUENTIAL_SCAN)};
    Require(reopened.value != INVALID_HANDLE_VALUE, "author direct range reopen failed");
    std::shared_ptr<File> lease(new File);
    lease->handle_ = reopened.Release();
    lease->offset_ = offset_ + start;
    lease->available_ = length;
    lease->stamp_ = stamp_;
    lease->frozen_ = false;
    lease->directLease_ = true;
    lease->lastDirectVerifyTick_.store(GetTickCount64(), std::memory_order_relaxed);
    lease->directBytesSinceVerify_.store(0, std::memory_order_relaxed);
    if (hasKey) {
      lease->snapshotKey_ = key;
      lease->hasSnapshotKey_ = true;
      if (key[8] != 0) {
        std::lock_guard<std::mutex> indexLock(directIndexMutex);
        constexpr size_t indexLimit = 4096;
        if (directLeases.size() >= indexLimit) {
          for (auto it = directLeases.begin(); it != directLeases.end();) {
            if (it->second.expired()) it = directLeases.erase(it);
            else ++it;
          }
        }
        if (directLeases.size() < indexLimit) {
          auto& slot = directLeases[key];
          if (auto live = slot.lock(); live && live->Size() == length) return live;
          slot = lease;
        }
      }
    }
    return lease;
  }
  // Mesh inputs only need stable random reads, not a file handle. Keep small
  // payloads in memory to avoid creating a temporary file for each Part.
  class SnapshotLease {
    friend class File;
    static constexpr size_t maxPayload = 512 * 1024;
    static constexpr size_t budget = 64 * 1024 * 1024;
    inline static std::atomic<size_t> resident{0};
    size_t length_;
    std::unique_ptr<unsigned char[]> bytes_;
    std::unique_ptr<File> disk_;

    explicit SnapshotLease(size_t length) : length_(length) {}
    bool TryReserve() {
      if (!length_ || length_ > maxPayload) return false;
      auto used = resident.load(std::memory_order_relaxed);
      do {
        if (used > budget - length_) return false;
      } while (!resident.compare_exchange_weak(used, used + length_, std::memory_order_relaxed));
      bytes_.reset(new (std::nothrow) unsigned char[length_]);
      if (!bytes_) resident.fetch_sub(length_, std::memory_order_relaxed);
      return bool(bytes_);
    }
  public:
    ~SnapshotLease() {
      if (bytes_) {
        bytes_.reset();
        resident.fetch_sub(length_, std::memory_order_relaxed);
      }
    }
    size_t Size() const noexcept { return length_; }
    void ReadAt(size_t at, unsigned char* output, size_t size) const {
      if (disk_) return disk_->ReadAt(at, output, size);
      Require(at <= length_ && size <= length_ - at, "native file read exceeds observed range");
      if (size) std::memcpy(output, bytes_.get() + at, size);
    }
  };
  std::shared_ptr<SnapshotLease> LeaseSnapshot(size_t start, size_t length) {
    std::lock_guard<std::mutex> lock(mutex_);
    Require(start <= available_ && length <= available_ - start, "author snapshot range exceeds source");
    auto source = ProtectSource();
    VerifyStable();
    auto copy = [&] {
      std::shared_ptr<SnapshotLease> lease(new SnapshotLease(length));
      if (!lease->TryReserve()) {
        lease->disk_ = CopyRangeFrom(source.value, start, length);
      } else {
        EiemLoadPerformance::Scope snapshot(EiemLoadPerformance::AuthorSnapshot);
        snapshot.hit = true;
        SeekSnapshotSource(source.value, start);
        ReadSnapshotSource(source.value, lease->bytes_.get(), DWORD(length));
        VerifyStable();
        EiemLoadPerformance::Bytes(EiemLoadPerformance::AuthorSnapshot, length);
      }
      return lease;
    };
    FILE_BASIC_INFO info{};
    if (!GetFileInformationByHandleEx(source.value, FileBasicInfo, &info, sizeof(info)) ||
        !info.ChangeTime.QuadPart || (!stamp_.nFileIndexHigh && !stamp_.nFileIndexLow))
      return copy();
    const uint64_t usn = QueryUsn(source.value);
    const SnapshotKey key{stamp_.dwVolumeSerialNumber,
      (uint64_t(stamp_.nFileIndexHigh) << 32) | stamp_.nFileIndexLow,
      uint64_t(offset_ + available_), uint64_t(info.CreationTime.QuadPart),
      uint64_t(info.LastWriteTime.QuadPart), uint64_t(info.ChangeTime.QuadPart), offset_ + start, length, usn};
    static std::mutex indexMutex;
    static std::map<SnapshotKey,std::weak_ptr<SnapshotLease>> snapshots;
    std::shared_ptr<SnapshotLease> candidate;
    {
      std::lock_guard<std::mutex> indexLock(indexMutex);
      auto found = snapshots.find(key);
      if (found != snapshots.end()) {
        candidate = found->second.lock();
        if (!candidate) snapshots.erase(found);
      }
    }
    // On NTFS with a valid non-zero USN, (vol, fileId, size, timestamps, range, USN) under
    // ProtectSource() proves the bytes are identical without re-reading tens of MiB synchronously.
    // On filesystems without USN support (usn == 0), fall back to byte comparison.
    if (candidate && candidate->Size() == length &&
        (usn != 0 || MatchesSnapshot(source.value, start, length, *candidate)))
      return candidate;
    auto snapshot = copy();
    std::lock_guard<std::mutex> indexLock(indexMutex);
    constexpr size_t indexLimit = 4096;
    if (snapshots.size() >= indexLimit) {
      for (auto found = snapshots.begin(); found != snapshots.end();) {
        if (found->second.expired()) found = snapshots.erase(found);
        else ++found;
      }
    }
    if (snapshots.size() < indexLimit) {
      auto& slot = snapshots[key];
      // A different candidate was published concurrently while this handle
      // denied writes to the source. Both workers observed the same bytes.
      if (auto live = slot.lock(); live && live != candidate) return live;
      slot = snapshot;
    }
    return snapshot;
  }
private:
  SourceHandle ProtectSource() const {
    // Reopen the same file object, not its possibly replaced pathname. Deny
    // concurrent writers while copying, while allowing atomic replacement.
    auto handle = ReOpenFile(handle_, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, FILE_FLAG_SEQUENTIAL_SCAN);
    Require(handle != INVALID_HANDLE_VALUE, "author resource is being written; retry loading after replacement completes");
    return {handle};
  }
  void SeekSnapshotSource(HANDLE source, size_t start) const {
    LARGE_INTEGER position{}; position.QuadPart = LONGLONG(offset_ + start);
    Require(SetFilePointerEx(source, position, nullptr, FILE_BEGIN), "author snapshot source seek failed");
  }
  static void ReadSnapshotSource(HANDLE source, unsigned char* output, DWORD count) {
    DWORD read = 0;
    Require(ReadFile(source, output, count, &read, nullptr) && read == count,
            "author snapshot source read truncated");
  }
  bool MatchesSnapshot(HANDLE source, size_t start, size_t length, const SnapshotLease& snapshot) const {
    if (!length) return true;
    SeekSnapshotSource(source, start);
    const auto chunk = std::min(length, snapshotChunkBytes);
    std::unique_ptr<unsigned char[]> scratch(new unsigned char[2 * chunk]);
    for (size_t at = 0; at < length;) {
      const auto count = DWORD(std::min(length - at, chunk));
      {
        EiemLoadPerformance::Scope performance(EiemLoadPerformance::NativeRead);
        performance.hit = true;
        ReadSnapshotSource(source, scratch.get(), count);
        EiemLoadPerformance::Bytes(EiemLoadPerformance::NativeRead, count);
      }
      snapshot.ReadAt(at, scratch.get() + chunk, count);
      if (std::memcmp(scratch.get(), scratch.get() + chunk, count)) return false;
      at += count;
    }
    return true;
  }
  std::unique_ptr<File> CopyRange(size_t start, size_t length) {
    auto source = ProtectSource();
    VerifyStable();
    return CopyRangeFrom(source.value, start, length);
  }
  std::unique_ptr<File> CopyRangeFrom(HANDLE source, size_t start, size_t length) {
    EiemLoadPerformance::Scope performance(EiemLoadPerformance::AuthorSnapshot);
    performance.hit=true;
    std::unique_ptr<File> snapshot;
    if (snapshotDirectory.empty()) {
      snapshot = CopyRangeTo(source, start, length, TemporarySnapshotDirectory());
    } else {
      try {
        snapshot = CopyRangeTo(source, start, length, snapshotDirectory);
      } catch (const SnapshotStorageError& preferred) {
        // Preserve the same protected source across attempts. Only destination
        // failures are retried and an incomplete destination closes first.
        try {
          snapshot = CopyRangeTo(source, start, length, TemporarySnapshotDirectory());
        } catch (const SnapshotStorageError& temporary) {
          throw std::runtime_error(std::string(preferred.what()) + "; TEMP fallback: " + temporary.what());
        }
      }
    }
    VerifyStable();
    snapshot->available_ = length;
    snapshot->frozen_ = true;
    EiemLoadPerformance::Bytes(EiemLoadPerformance::AuthorSnapshot,length);
    return snapshot;
  }
  struct SnapshotStorageError : std::system_error {
    using std::system_error::system_error;
  };
  static std::filesystem::path TemporarySnapshotDirectory() {
    wchar_t temporary[MAX_PATH + 1]{};
    auto length = GetTempPathW(_countof(temporary), temporary);
    if (!length || length >= _countof(temporary)) {
      const auto error = length ? ERROR_INSUFFICIENT_BUFFER : GetLastError();
      throw SnapshotStorageError(int(error), std::system_category(), "author snapshot TEMP path unavailable");
    }
    return std::filesystem::path(temporary) / L"EFF-demand-snapshots";
  }
  std::unique_ptr<File> CopyRangeTo(HANDLE source, size_t start, size_t length,
                                    const std::filesystem::path& directory) {
    std::error_code directoryError;
    std::filesystem::create_directories(directory, directoryError);
    if (directoryError)
      throw SnapshotStorageError(directoryError, "author snapshot directory unavailable: " + directory.u8string());
    ULARGE_INTEGER available{};
    if (GetDiskFreeSpaceExW(directory.c_str(), &available, nullptr, nullptr) && length > available.QuadPart)
      throw SnapshotStorageError(ERROR_DISK_FULL, std::system_category(),
          "author snapshot insufficient free space: " + directory.u8string());
    static std::atomic<uint64_t> serial{0};
    auto path = directory / (std::to_wstring(GetCurrentProcessId()) + L"-" +
        std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(serial.fetch_add(1)) + L".snapshot");
    std::unique_ptr<File> snapshot(new File);
    snapshot->handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (snapshot->handle_ == INVALID_HANDLE_VALUE) {
      const auto error = GetLastError();
      throw SnapshotStorageError(int(error), std::system_category(),
          "author resource snapshot creation failed: " + directory.u8string());
    }
    SeekSnapshotSource(source, start);
    const size_t chunk = std::min(length, snapshotChunkBytes);
    std::unique_ptr<unsigned char[]> scratch(new unsigned char[chunk]);
    for (size_t at = 0; at < length;) {
      auto count = DWORD(std::min(length - at, chunk)); DWORD written = 0;
      ReadSnapshotSource(source, scratch.get(), count);
      const auto writeOk = WriteFile(snapshot->handle_, scratch.get(), count, &written, nullptr);
      if (!writeOk || written != count) {
        const auto error = writeOk ? ERROR_WRITE_FAULT : GetLastError();
        throw SnapshotStorageError(int(error), std::system_category(),
            "author resource snapshot write failed: " + directory.u8string());
      }
      at += count;
    }
    if (!GetFileInformationByHandle(snapshot->handle_, &snapshot->stamp_)) {
      const auto error = GetLastError();
      throw SnapshotStorageError(int(error), std::system_category(),
          "author snapshot stamp unavailable: " + directory.u8string());
    }
    return snapshot;
  }
public:
  size_t SnapshotBytes() const { return frozen_ ? available_ : 0; }
  void ReadAt(size_t at, unsigned char* output, size_t size) {
    EiemLoadPerformance::Scope performance(EiemLoadPerformance::NativeRead);performance.hit=true;
    Require(at <= available_ && size <= available_ - at, "native file read exceeds observed range");
    std::lock_guard<std::mutex> lock(mutex_);
    LARGE_INTEGER position{}; position.QuadPart = LONGLONG(offset_ + at);
    Require(SetFilePointerEx(handle_, position, nullptr, FILE_BEGIN), "native range seek failed");
    for (size_t p = 0; p < size;) {
      DWORD count = DWORD(std::min(size - p, size_t(1024 * 1024))), read = 0;
      Require(ReadFile(handle_, output + p, count, &read, nullptr) && read == count,
              "native range source truncated"); p += read;
    }
    if (directLease_) {
      const bool atBoundary = (at == 0 || at + size == available_);
      const uint64_t accumulated = directBytesSinceVerify_.fetch_add(size, std::memory_order_relaxed) + size;
      const ULONGLONG now = GetTickCount64();
      const ULONGLONG last = lastDirectVerifyTick_.load(std::memory_order_relaxed);
      if (atBoundary || accumulated >= 4ULL * 1024ULL * 1024ULL ||
          last == 0 || (now > last && (now - last) >= 250ULL)) {
        VerifyStable();
      }
    }
    EiemLoadPerformance::Bytes(EiemLoadPerformance::NativeRead,size);
  }
  void VerifyStable() const {
    BY_HANDLE_FILE_INFORMATION now{};
    Require(GetFileInformationByHandle(handle_, &now) &&
        now.nFileSizeHigh == stamp_.nFileSizeHigh && now.nFileSizeLow == stamp_.nFileSizeLow &&
        now.ftLastWriteTime.dwHighDateTime == stamp_.ftLastWriteTime.dwHighDateTime &&
        now.ftLastWriteTime.dwLowDateTime == stamp_.ftLastWriteTime.dwLowDateTime &&
        (!hasSnapshotKey_ || !snapshotKey_[8] || QueryUsn(handle_) == snapshotKey_[8]),
        "native range source changed during inspection");
    lastDirectVerifyTick_.store(GetTickCount64(), std::memory_order_relaxed);
    directBytesSinceVerify_.store(0, std::memory_order_relaxed);
  }
};

class DecodedViewSource {
  ReadRange source_;
  std::vector<EiemNativeViewWriter::OriginalBlock> blocks_;
  size_t decodedSize_ = 0, cacheLimit_ = 0, blockLimit_ = 0;
  struct Cached { size_t index; std::shared_ptr<const Bytes> bytes; };
  mutable std::mutex mutex_;
  mutable std::list<Cached> cache_;
  mutable size_t cacheResident_ = 0;
  mutable size_t pinnedIndex_ = SIZE_MAX;
  mutable std::shared_ptr<const Bytes> pinned_;

  std::shared_ptr<const Bytes> Block(size_t index) const {
    if (pinned_ && pinnedIndex_ == index) return pinned_;
    for (auto it = cache_.begin(); it != cache_.end(); ++it) if (it->index == index) {
      auto bytes = it->bytes; cache_.splice(cache_.begin(), cache_, it); return bytes;
    }
    const auto& block = blocks_.at(index).block;
    Require(block.flags==5,"Endfield extended storage block payload cannot be inspected");
    if(!(block.encoded <= blockLimit_ && block.decoded <= blockLimit_))throw InspectionBudgetExceeded{"native streamed block budget exhausted"};
    Bytes encoded(block.encoded); source_(blocks_[index].offset, encoded.data(), encoded.size());
    EiemLoadPerformance::Scope performance(EiemLoadPerformance::NativeStreamDecode);performance.hit=true;
    EndfieldInput::CryptBlock(encoded);
    auto decoded = std::make_shared<const Bytes>(Lz4(encoded.data(), encoded.size(), block.decoded, true));
    EiemLoadPerformance::Bytes(EiemLoadPerformance::NativeStreamDecode,decoded->size());
    pinned_.reset(); pinnedIndex_ = SIZE_MAX;
    if (decoded->size() <= cacheLimit_) {
      while (!cache_.empty() && decoded->size() > cacheLimit_ - cacheResident_) {
        cacheResident_ -= cache_.back().bytes->size(); cache_.pop_back();
      }
      cache_.push_front({index, decoded}); cacheResident_ += decoded->size();
    } else {
      pinned_ = decoded; pinnedIndex_ = index;
    }
    return decoded;
  }
public:
  DecodedViewSource(ReadRange source, std::vector<EiemNativeViewWriter::OriginalBlock> blocks,
      size_t decodedSize, size_t cacheLimit, size_t blockLimit)
      : source_(std::move(source)), blocks_(std::move(blocks)), decodedSize_(decodedSize),
        cacheLimit_(cacheLimit), blockLimit_(blockLimit) {
    Require(bool(source_) && !blocks_.empty(), "native decoded view source absent");
  }
  void ReadAt(size_t at, unsigned char* output, size_t size) const {
    Require(at <= decodedSize_ && size <= decodedSize_ - at, "native decoded view read exceeds input");
    if (!size) return;
    Require(output, "native decoded view destination absent");
    std::lock_guard<std::mutex> lock(mutex_);
    auto found = std::upper_bound(blocks_.begin(), blocks_.end(), at,
        [](size_t position, const auto& block) { return position < block.decodedOffset; });
    Require(found != blocks_.begin(), "native decoded view block absent"); --found;
    while (size) {
      const auto& original = *found;
      auto local = at - original.decodedOffset;
      auto count = std::min(size, original.block.decoded - local);
      Require(count, "native decoded view block has no progress");
      if (!original.block.flags) source_(original.offset + local, output, count);
      else {
        auto bytes = Block(size_t(found - blocks_.begin()));
        std::memcpy(output, bytes->data() + local, count);
      }
      at += count; output += count; size -= count; ++found;
    }
  }
};

class Reader {
  ReadRange source_;
  size_t sourceSize_ = 0;
  struct Cached { size_t index; std::shared_ptr<const Bytes> bytes; };
  std::list<Cached> cache_;
  size_t pinnedIndex_ = SIZE_MAX;
  std::shared_ptr<const Bytes> pinned_;
  mutable std::mutex viewMutex_;
  mutable std::weak_ptr<DecodedViewSource> decodedView_;
  void Source(size_t at, unsigned char* output, size_t size) {
    Require(at <= sourceSize_ && size <= sourceSize_ - at, "native range read exceeds source");
    if(stats.encodedBytes > limits.readBytes || size > limits.readBytes - stats.encodedBytes)
      throw InspectionBudgetExceeded{};
    source_(at, output, size); ++stats.reads; stats.encodedBytes += size;
  }
  std::shared_ptr<const Bytes> Block(size_t index) {
    if (pinned_ && pinnedIndex_ == index) { ++stats.cacheHits; return pinned_; }
    for (auto it = cache_.begin(); it != cache_.end(); ++it) if (it->index == index) {
      auto bytes = it->bytes; cache_.splice(cache_.begin(), cache_, it); ++stats.cacheHits; return bytes;
    }
    const auto& block = directory.blocks.at(index);
    Require(block.block.flags==5,"Endfield extended storage block payload cannot be inspected");
    if(!(block.block.encoded <= limits.blockBytes && block.block.decoded <= limits.blockBytes))throw InspectionBudgetExceeded{"native inspection block budget exhausted"};
    pinned_.reset(); pinnedIndex_=SIZE_MAX; stats.pinnedBytes=0;
    Bytes encoded(block.block.encoded); Source(block.offset, encoded.data(), encoded.size());
    EiemLoadPerformance::Scope performance(EiemLoadPerformance::NativeDecode);performance.hit=true;
    EndfieldInput::CryptBlock(encoded);
    auto decoded = std::make_shared<const Bytes>(Lz4(encoded.data(), encoded.size(), block.block.decoded, true));
    EiemLoadPerformance::Bytes(EiemLoadPerformance::NativeDecode,decoded->size());
    ++stats.inflatedBlocks; stats.inflatedBytes += decoded->size();
    stats.largestBlock = std::max(stats.largestBlock, decoded->size());
    if (decoded->size() <= limits.cacheBytes) {
      while (!cache_.empty() && decoded->size() > limits.cacheBytes - stats.cacheResident) {
        stats.cacheResident -= cache_.back().bytes->size(); cache_.pop_back();
      }
      cache_.push_front({index, decoded}); stats.cacheResident += decoded->size();
      stats.cachePeak = std::max(stats.cachePeak, stats.cacheResident);
    } else { pinned_=decoded; pinnedIndex_=index; stats.pinnedBytes=decoded->size(); }
    return decoded;
  }
public:
  Limits limits;
  Statistics stats;
  Bytes headerBytes;
  EndfieldInput::Header header;
  EiemNativeViewWriter::Directory directory;
  Reader(size_t sourceSize, ReadRange source, Limits settings = {})
      : source_(std::move(source)), sourceSize_(sourceSize), limits(settings) {
    EiemLoadPerformance::Scope performance(EiemLoadPerformance::NativeDirectory);
    Require(bool(source_) && sourceSize >= 48, "native range source/header absent");
    headerBytes.resize(48); Source(0, headerBytes.data(), 48);
    header = EndfieldInput::ReadHeader(headerBytes);
    Require(header.bytes <= sourceSize_, "native header exceeds source range");
    if(!(header.compressedInfo <= limits.directoryBytes && header.decodedInfo <= limits.directoryBytes))throw InspectionBudgetExceeded{"native inspection directory budget exhausted"};
    auto at = header.flags & 0x80 ? header.bytes - header.compressedInfo : header.prefix;
    Bytes info(header.compressedInfo); Source(at, info.data(), info.size());
    directory = EiemNativeViewWriter::ReadDirectory(header, std::move(info));
  }
  void ReadAt(size_t at, unsigned char* output, size_t size) {
    Require(at <= directory.decoded && size <= directory.decoded - at, "native decoded read exceeds input");
    if (!size) return;
    Require(output, "native decoded read destination absent");
    auto found = std::upper_bound(directory.blocks.begin(), directory.blocks.end(), at,
        [](size_t position, const auto& block) { return position < block.decodedOffset; });
    Require(found != directory.blocks.begin(), "native decoded block absent"); --found;
    while (size) {
      const auto& block = *found;
      auto local = at - block.decodedOffset, count = std::min(size, block.block.decoded - local);
      Require(count, "native decoded block has no progress");
      if (!block.block.flags) Source(block.offset + local, output, count);
      else { auto bytes = Block(size_t(found - directory.blocks.begin())); std::memcpy(output, bytes->data() + local, count); }
      at += count; output += count; size -= count; ++found;
    }
  }
  Bytes ReadAt(size_t at, size_t size, size_t budget) {
    if(!(size <= budget))throw InspectionBudgetExceeded{"native inspection allocation budget exhausted"};
    Bytes bytes(size); ReadAt(at, bytes.data(), size); return bytes;
  }
  void DiscardDecodedCache() {
    cache_.clear();pinned_.reset();pinnedIndex_=SIZE_MAX;stats.cacheResident=0;stats.pinnedBytes=0;
  }
  void ResetRequestBudget() noexcept {
    stats.encodedBytes=0;
  }
private:
  Bytes MetadataPrefix(const EiemNativeViewWriter::Member& member) {
    Require(member.size >= 48, "native member has no serialized header");
    auto prefix = ReadAt(member.offset, 48, 48);
    EiemNativeInput::Reader h(prefix, 20, true);
    auto metadata = size_t(h.Get(4)), full = h.Get(8), data = h.Get(8);
    Require(full == member.size && data <= full && data >= 48 && metadata <= data - 48,
            "native member serialized header differs");
    if(!(metadata <= limits.metadataBytes))throw InspectionBudgetExceeded{"native inspection metadata budget exhausted"};
    prefix.resize(AddSize(48, metadata));
    ReadAt(member.offset + 48, prefix.data() + 48, metadata);
    return prefix;
  }
public:
  SerializedLayout Layout(const EiemNativeViewWriter::Member& member) {
    EiemLoadPerformance::Scope performance(EiemLoadPerformance::NativeMetadata);
    return ParseSerialized(MetadataPrefix(member),member.size);
  }
  std::optional<SerializedLayout> MeshRoutingLayout(const EiemNativeViewWriter::Member& member){
    EiemLoadPerformance::Scope performance(EiemLoadPerformance::NativeMetadata);
    auto prefix=MetadataPrefix(member);
    if(!SerializedMayContainMeshRoutes(prefix,member.size))return {};
    return ParseSerialized(prefix,member.size);
  }
  struct Cursor {
    Reader& owner; size_t position, end, base;
    void Skip(size_t size) { Require(position <= end && size <= end - position, "native projected field exceeds object"); position += size; }
    uint32_t Count() { uint32_t value=0; Require(position <= end && 4 <= end-position,"native projected count truncated"); owner.ReadAt(position,reinterpret_cast<unsigned char*>(&value),4); position += 4; Require(value<=INT_MAX,"native projected count invalid"); return value; }
  };
  template<class InputCursor>
  static void Skip(const Type& type, size_t index, InputCursor& c, size_t depth = 0) {
    Require(index < type.nodes.size() && depth < type.nodes.size(), "native projected schema cycle");
    const auto& node = type.nodes[index];
    if (node.fixedWidth) { c.Skip(node.fixedWidth); return; }
    if (auto width = Primitive(node.type)) c.Skip(width);
    else if (node.type == "string" || node.type == "TypelessData") { auto n = c.Count(); c.Skip(n); }
    else if (node.type == "Array") {
      Require(node.children.size() == 2, "native projected array schema differs");
      auto n = c.Count(); auto element = node.children[1]; const auto& child = type.nodes[element];
      auto elementWidth = child.fixedWidth ? child.fixedWidth : Primitive(child.type);
      if (elementWidth && !child.align) { Require(n <= (c.end-c.position)/elementWidth,"native projected array count exceeds field"); c.Skip(size_t(n)*elementWidth); }
      else for (uint32_t i = 0; i < n; ++i) Skip(type, element, c, depth + 1);
    } else {
      Require(!node.children.empty(), "native projected unknown leaf: " + node.type);
      for (auto child : node.children) Skip(type, child, c, depth + 1);
    }
    if (node.align || node.type == "string") c.Skip((size_t(0) - (c.position-c.base)) & 3);
  }
  std::map<std::string,Field> Ranges(const EiemNativeViewWriter::Member& member,const SerializedLayout& layout,int64_t id) {
    const auto& object=layout.objects.at(id);const auto& type=layout.types.at(object.type);auto begin=AddSize(member.offset,object.offset);
    Cursor cursor{*this,begin,AddSize(begin,object.size),begin};std::map<std::string,Field> fields;
    for(auto child:type.nodes.at(0).children){auto at=cursor.position;Skip(type,child,cursor);
      Require(fields.emplace(type.nodes[child].name,Field{child,at,cursor.position-at}).second,"native object top-level field duplicated");
    }
    if(type.nodes.at(0).align)cursor.Skip((size_t(0)-(cursor.position-begin))&3);
    Require(cursor.position==cursor.end,"native object field ranges do not consume payload");return fields;
  }
  // Expose decoded payload bytes without materializing the Bundle. Compressed
  // blocks are decoded only when read and cached within the configured budget.
  std::shared_ptr<const EiemInputSpanView::View> UncompressedView(ReadRange source) const {
    std::shared_ptr<DecodedViewSource> decoded;
    {
      std::lock_guard<std::mutex> lock(viewMutex_);
      decoded = decodedView_.lock();
      if (!decoded) {
        decoded = std::make_shared<DecodedViewSource>(std::move(source), directory.blocks,
            directory.decoded, limits.cacheBytes, limits.blockBytes);
        decodedView_ = decoded;
      }
    }
    std::vector<EiemInputSpanView::Span> spans;
    if (directory.decoded) spans.push_back({0, 0, directory.decoded, {}});
    return std::make_shared<const EiemInputSpanView::View>(std::move(spans),
        std::vector<size_t>{directory.decoded},
        [decoded=std::move(decoded)](size_t id,size_t at,unsigned char* out,size_t n) {
          Require(!id, "author native view source id differs"); decoded->ReadAt(at,out,n);
        });
  }
  template<class Visit> void VisitFields(const EiemNativeViewWriter::Member& member,
      const SerializedLayout& layout, int64_t id, const std::set<std::string>& wanted, Visit&& visit) {
    if(wanted.empty())return;
    const auto& object = layout.objects.at(id); const auto& type = layout.types.at(object.type);
    auto begin = AddSize(member.offset, object.offset);
    Cursor cursor{*this, begin, AddSize(begin, object.size), begin};
    size_t remaining=wanted.size();std::set<std::string> visited;
    for (auto child : type.nodes.at(0).children) {
      auto at = cursor.position; Skip(type, child, cursor);
      const auto& name = type.nodes[child].name; if (!wanted.count(name)) continue;
      auto size = cursor.position-at, padding = (at-begin)&3;
      if(!(size <= limits.fieldBytes))throw InspectionBudgetExceeded{"native inspection field budget exhausted"};
      Bytes bytes(AddSize(padding,size)); ReadAt(at,bytes.data()+padding,size);
      EiemNativeInput::Reader value(bytes,padding); auto decoded=ReadValue(type,child,value,0);
      Require(value.p==bytes.size()&&(type.nodes.front().uniqueFields||visited.insert(name).second),
        "native projected field extent/identity differs");
      visit(name,std::move(decoded));
      if(!--remaining)return;
    }
    Require(!remaining,"native projected field absent");
  }
  std::map<std::string, Value> Fields(const EiemNativeViewWriter::Member& member,
      const SerializedLayout& layout, int64_t id, const std::set<std::string>& wanted) {
    std::map<std::string,Value> result;
    VisitFields(member,layout,id,wanted,[&](const std::string& name,Value value){result.emplace(name,std::move(value));});
    return result;
  }
  Value Object(const EiemNativeViewWriter::Member& member,const SerializedLayout& layout,int64_t id) {
    const auto& object=layout.objects.at(id);const auto& type=layout.types.at(object.type);
    return DecodeValue(type,0,ReadAt(AddSize(member.offset,object.offset),object.size,limits.fieldBytes));
  }
  // Match ObjectFields' optional projection semantics: different native object
  // classes need not contain every requested field. Required fields are still
  // checked by the consumer's Child() access, before any input is published.
  Value Project(const EiemNativeViewWriter::Member& member,const SerializedLayout& layout,int64_t id,
      const std::set<std::string>& wanted) {
    const auto& object=layout.objects.at(id);
    const auto& type=layout.types.at(object.type);
    // Hierarchy metadata consists mostly of tiny GameObjects and Transforms.
    // One bounded read avoids a block lookup and byte buffer for each field.
    if(!wanted.empty()&&type.nodes.front().uniqueFields&&
        (type.classId==1||type.classId==4||type.classId==224)&&
        object.size<=std::min(limits.fieldBytes,size_t(512))){
      const auto bytes=ReadAt(AddSize(member.offset,object.offset),object.size,limits.fieldBytes);
      EiemNativeInput::Reader input(bytes);
      return ProjectObjectFields(type,input,wanted);
    }
    std::set<std::string> present;
    for(auto child:type.nodes.at(0).children)if(wanted.count(type.nodes.at(child).name))present.insert(type.nodes.at(child).name);
    Value result;
    if(type.nodes.front().uniqueFields){
      result.children.reserve(present.size());
      VisitFields(member,layout,id,present,[&](const std::string&,Value value){result.children.push_back(std::move(value));});
      return result;
    }
    auto values=Fields(member,layout,id,present);
    for(auto child:type.nodes.at(0).children){auto found=values.find(type.nodes.at(child).name);if(found!=values.end())result.children.push_back(std::move(found->second));}
    return result;
  }
  struct ContainerEntry {
    Asset asset;
    int64_t owner=0;
    size_t preloadIndex=0,preloadSize=0;
  };
  // Semantic directory rows, independent of target count. Object names and
  // preload tables remain lazy so unrelated payloads are not inspected.
  std::vector<ContainerEntry> Containers(const EiemNativeViewWriter::Member& member,const SerializedLayout& layout) {
    std::vector<ContainerEntry> result;
    for(auto id:layout.order){const auto& type=layout.types.at(layout.objects.at(id).type);if(type.classId!=142)continue;
      auto fields=Fields(member,layout,id,{"m_Container"});
      for(const auto& row:ArrayValue(type,fields.at("m_Container")).children){
        ContainerEntry entry;entry.owner=id;
        const auto& key=Child(type,row,"first");const auto& info=Child(type,row,"second");const auto& ptr=Child(type,info,"asset");
        auto file=Integer(Child(type,ptr,"m_FileID"));Require(file<=layout.externals.size(),"native container external index differs");
        auto& asset=entry.asset;asset.path=Text(key.raw.data(),key.raw.size());
        std::transform(asset.path.begin(),asset.path.end(),asset.path.begin(),[](unsigned char c){return char(std::tolower(c));});
        asset.cab=file?layout.externals[size_t(file)-1]:member.name;asset.pathId=int64_t(Integer(Child(type,ptr,"m_PathID")));
        entry.preloadIndex=size_t(Integer(Child(type,info,"preloadIndex")));entry.preloadSize=size_t(Integer(Child(type,info,"preloadSize")));
        auto target=layout.objects.find(asset.pathId);
        if(!file&&target!=layout.objects.end()){const auto& t=layout.types.at(target->second.type);asset.classId=t.classId;asset.type=t.hash;}
        result.push_back(std::move(entry));
      }
    }return result;
  }
  std::vector<NativeReference> Preloads(const EiemNativeViewWriter::Member& member,const SerializedLayout& layout,int64_t owner) {
    const auto& type=layout.types.at(layout.objects.at(owner).type);auto fields=Fields(member,layout,owner,{"m_PreloadTable"});
    std::vector<NativeReference> result;
    for(const auto& pointer:ArrayValue(type,fields.at("m_PreloadTable")).children){
      auto file=Integer(Child(type,pointer,"m_FileID"));Require(file<=layout.externals.size(),"native container preload external index differs");
      result.emplace_back(file?layout.externals[size_t(file)-1]:member.name,int64_t(Integer(Child(type,pointer,"m_PathID"))));
    }return result;
  }
  std::vector<Asset> Assets(const EiemNativeViewWriter::Member& member,const SerializedLayout& layout) {
    std::vector<Asset> result;
    for(auto& entry:Containers(member,layout)){auto& asset=entry.asset;auto object=layout.objects.find(asset.pathId);
      if(asset.cab==member.name&&object!=layout.objects.end()){const auto& type=layout.types.at(object->second.type);
        if(std::any_of(type.nodes[0].children.begin(),type.nodes[0].children.end(),[&](size_t n){return type.nodes[n].name=="m_Name";})){
          auto fields=Fields(member,layout,asset.pathId,{"m_Name"});const auto& name=fields.at("m_Name");asset.asset=Text(name.raw.data(),name.raw.size());
        }
      }result.push_back(std::move(asset));
    }return result;
  }
  std::vector<NativeReference> ContainerPreloads(const EiemNativeViewWriter::Member& member,const SerializedLayout& layout,const std::string& path) {
    std::set<NativeReference> result;std::map<int64_t,std::vector<NativeReference>> tables;
    for(const auto& entry:Containers(member,layout)){if(entry.asset.path!=path)continue;
      auto found=tables.find(entry.owner);if(found==tables.end())found=tables.emplace(entry.owner,Preloads(member,layout,entry.owner)).first;
      const auto& values=found->second;Require(entry.preloadIndex<=values.size()&&entry.preloadSize<=values.size()-entry.preloadIndex,"native container preload range differs");
      for(size_t i=entry.preloadIndex;i<entry.preloadIndex+entry.preloadSize;++i)if(values[i].second)result.insert(values[i]);
    }return {result.begin(),result.end()};
  }
  std::map<uint64_t,Asset> HashAssets(const EiemNativeViewWriter::Member& member, const SerializedLayout& layout) {
    std::map<uint64_t,Asset> result;
    for (auto id : layout.order) {
      const auto& type=layout.types.at(layout.objects.at(id).type); if(type.classId!=142)continue;
      if(!std::any_of(type.nodes[0].children.begin(),type.nodes[0].children.end(),[&](size_t n){return type.nodes[n].name=="m_HashContainer";}))continue;
      auto fields=Fields(member,layout,id,{"m_HashContainer"});
      for(const auto& row:ArrayValue(type,fields.at("m_HashContainer")).children){
        auto key=Integer(Child(type,row,"first"));const auto& ptr=Child(type,Child(type,row,"second"),"asset");
        auto file=Integer(Child(type,ptr,"m_FileID"));Require(file<=layout.externals.size(),"native hash container external index differs");
        Asset asset;asset.cab=file?layout.externals[size_t(file)-1]:member.name;asset.pathId=int64_t(Integer(Child(type,ptr,"m_PathID")));
        auto target=layout.objects.find(asset.pathId);
        if(!file&&target!=layout.objects.end()){const auto& t=layout.types.at(target->second.type);asset.classId=t.classId;asset.type=t.hash;}
        auto inserted=result.emplace(key,asset);Require(inserted.second||(inserted.first->second.cab==asset.cab&&inserted.first->second.pathId==asset.pathId),"native hash container ambiguous key");
      }
    }
    return result;
  }
};
} // namespace EiemNativeRandomAccess
