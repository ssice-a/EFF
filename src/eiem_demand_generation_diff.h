#pragma once
#include <cstddef>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <filesystem>
#include <stdexcept>
#include <windows.h>
#include <winioctl.h>

namespace EiemDemandGenerationDiff {
struct Target {
  std::string rule;
  unsigned lod = 0;
  std::string path;
  std::string asset;
  std::set<std::string> parts;
  bool skip = false;

  bool operator<(const Target& other) const {
    return std::tie(rule, lod, path, asset, parts, skip) <
           std::tie(other.rule, other.lod, other.path, other.asset,
                    other.parts, other.skip);
  }
  bool operator==(const Target& other) const {
    return rule == other.rule && lod == other.lod && path == other.path &&
           asset == other.asset && parts == other.parts && skip == other.skip;
  }
};

struct Mod {
  std::string root;
  std::map<std::string, std::string> files;
  std::set<std::string> controlOnlyFiles;
  std::set<Target> targets;
  std::string resourceDeclarations;

  bool operator==(const Mod& other) const {
    return root == other.root && files == other.files && resourceDeclarations==other.resourceDeclarations &&
           targets == other.targets;
  }
};

inline bool PrefabFilesEqual(const Mod& a, const Mod& b) {
  auto filter = [](const Mod& m) {
    std::map<std::string, std::string> out;
    for (const auto& [k, v] : m.files) {
      if (k == "mod.ini" || m.controlOnlyFiles.count(k)) continue;
      out.emplace(k, v);
    }
    return out;
  };
  return filter(a) == filter(b);
}

using Snapshot = std::map<std::string, Mod>;

inline USN ReadFileUsn(HANDLE file) {
  READ_FILE_USN_DATA versions{2, 3};
  alignas(USN_RECORD_V3) BYTE record[1024];
  DWORD bytes = 0;
  if (!DeviceIoControl(file, FSCTL_READ_FILE_USN_DATA, &versions, sizeof(versions),
                       record, sizeof(record), &bytes, nullptr) ||
      bytes < sizeof(USN_RECORD_COMMON_HEADER))
    return 0;
  USN_RECORD_COMMON_HEADER header{};
  std::memcpy(&header, record, sizeof(header));
  size_t offset = 0;
  switch (header.MajorVersion) {
    case 2: offset = offsetof(USN_RECORD_V2, Usn); break;
    case 3: offset = offsetof(USN_RECORD_V3, Usn); break;
    default: return 0;
  }
  USN usn = 0;
  if (header.RecordLength <= bytes && header.RecordLength >= offset + sizeof(usn))
    std::memcpy(&usn, record + offset, sizeof(usn));
  return usn;
}

inline std::string FileFingerprintHandle(HANDLE file, const std::string& label) {
  BY_HANDLE_FILE_INFORMATION info{};
  const bool regular = GetFileInformationByHandle(file, &info) &&
      !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
  FILE_BASIC_INFO basic{};
  // Last-write time can be preserved by the authoring tool. Use filesystem
  // change metadata, including the journal sequence when available.
  const bool hasChangeTime = regular &&
      GetFileInformationByHandleEx(file, FileBasicInfo, &basic, sizeof(basic));
  const USN usn = regular ? ReadFileUsn(file) : 0;
  if (!regular)
    throw std::runtime_error("declared resource is not a regular file: " + label);
  auto number = [](DWORD high, DWORD low) {
    return std::to_string((uint64_t(high) << 32) | low);
  };
  return number(info.nFileSizeHigh, info.nFileSizeLow) + "/" +
      number(info.ftLastWriteTime.dwHighDateTime, info.ftLastWriteTime.dwLowDateTime) + "/" +
      std::to_string(info.dwVolumeSerialNumber) + "/" +
      number(info.nFileIndexHigh, info.nFileIndexLow) + "/" +
      std::to_string(hasChangeTime ? basic.ChangeTime.QuadPart : 0) + "/" +
      std::to_string(usn);
}

inline std::string FileFingerprint(const std::filesystem::path& path) {
  HANDLE file = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    throw std::runtime_error("cannot fingerprint declared resource file: " + path.u8string());
  struct HandleGuard { HANDLE h; ~HandleGuard() { CloseHandle(h); } } guard{file};
  return FileFingerprintHandle(file, path.u8string());
}

// Non-throwing probe for checking whether a file from a *previous* generation
// still exists and matches its recorded fingerprint (e.g. F10 catalog reuse or
// unchanged-generation checks). A deleted or renamed old file is a normal edit,
// never a fatal error.
inline std::optional<std::string> TryFileFingerprint(const std::filesystem::path& path) noexcept {
  try {
    HANDLE file = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return std::nullopt;
    struct HandleGuard { HANDLE h; ~HandleGuard() { CloseHandle(h); } } guard{file};
    return FileFingerprintHandle(file, path.u8string());
  } catch (...) {
    return std::nullopt;
  }
}

inline bool FileMatchesFingerprint(const std::filesystem::path& path, const std::string& expected) noexcept {
  const auto actual = TryFileFingerprint(path);
  return actual.has_value() && *actual == expected;
}

struct Delta {
  bool changed = false;
  bool targetDeclarationsChanged = false;
  std::set<std::string> packages;
  std::set<std::string> addedPackages;
  std::set<std::string> removedPackages;
  std::set<std::string> modifiedPackages;
  std::set<std::string> controlOnlyPackages;
  std::set<std::pair<std::string, std::string>> targets;
};

inline void AddTargets(Delta& delta, const Mod& mod) {
  for (const auto& target : mod.targets)
    delta.targets.emplace(target.path, target.asset);
}

inline Delta Compare(const Snapshot& previous, const Snapshot& next) {
  Delta delta;
  auto oldMod = previous.begin();
  auto newMod = next.begin();
  while (oldMod != previous.end() || newMod != next.end()) {
    if (newMod == next.end() ||
        (oldMod != previous.end() && oldMod->first < newMod->first)) {
      delta.changed = true;
      delta.packages.insert(oldMod->first);
      delta.removedPackages.insert(oldMod->first);
      delta.targetDeclarationsChanged = delta.targetDeclarationsChanged ||
          !oldMod->second.targets.empty();
      AddTargets(delta, oldMod->second);
      ++oldMod;
      continue;
    }
    if (oldMod == previous.end() || newMod->first < oldMod->first) {
      delta.changed = true;
      delta.packages.insert(newMod->first);
      delta.addedPackages.insert(newMod->first);
      delta.targetDeclarationsChanged = delta.targetDeclarationsChanged ||
          !newMod->second.targets.empty();
      AddTargets(delta, newMod->second);
      ++newMod;
      continue;
    }
    if (!(oldMod->second == newMod->second)) {
      delta.changed = true;
      delta.packages.insert(oldMod->first);
      delta.modifiedPackages.insert(oldMod->first);
      if(!oldMod->second.resourceDeclarations.empty()&&oldMod->second.root==newMod->second.root&&
         PrefabFilesEqual(oldMod->second,newMod->second)&&
         oldMod->second.targets==newMod->second.targets&&oldMod->second.resourceDeclarations==newMod->second.resourceDeclarations)
        delta.controlOnlyPackages.insert(oldMod->first);
      if (oldMod->second.targets != newMod->second.targets) {
        delta.targetDeclarationsChanged = true;
        AddTargets(delta, oldMod->second);
        AddTargets(delta, newMod->second);
      }
    }
    ++oldMod;
    ++newMod;
  }
  return delta;
}
}  // namespace EiemDemandGenerationDiff
