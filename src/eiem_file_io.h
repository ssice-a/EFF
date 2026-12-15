#pragma once

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace EiemFileIo {

inline void WriteTextAtomic(const std::filesystem::path& path, std::string_view text) {
  if (!path.parent_path().empty()) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
  }
#if defined(_WIN32)
  static std::atomic<uint64_t> tempSeq{0};
  const uint64_t seq = tempSeq.fetch_add(1, std::memory_order_relaxed) + 1;
  auto tmp = path;
  tmp += L".tmp-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
         std::to_wstring(GetCurrentThreadId()) + L"-" + std::to_wstring(seq);
  HANDLE file = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    throw std::runtime_error("cannot create temporary settings file");
  }
  size_t offset = 0;
  bool ok = true;
  while (ok && offset < text.size()) {
    DWORD written = 0;
    const DWORD count = DWORD((std::min)(text.size() - offset, size_t(1024 * 1024)));
    ok = WriteFile(file, text.data() + offset, count, &written, nullptr) && written == count;
    offset += written;
  }
  if (ok) ok = FlushFileBuffers(file) != FALSE;
  CloseHandle(file);
  if (ok) ok = MoveFileExW(tmp.c_str(), path.c_str(),
                           MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
  if (!ok) DeleteFileW(tmp.c_str());
  if (!ok) {
    throw std::runtime_error("atomic settings save failed; previous file retained");
  }
#else
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out) throw std::runtime_error("cannot open settings file");
  if (!text.empty()) out.write(text.data(), static_cast<std::streamsize>(text.size()));
  out.flush();
  if (!out) throw std::runtime_error("settings write failed");
#endif
}

// Invariant Unicode lowercase UTF-8 key for Windows NTFS paths (identical to ASCII tolower
// for ASCII paths, and consistent for non-ASCII letters like Cyrillic/Greek/accented Latin).
inline std::string LowerInvariantUtf8Path(const std::filesystem::path& path) {
  std::wstring wide = path.wstring();
  for (auto& ch : wide) {
    if (ch == L'\\') ch = L'/';
  }
#if defined(_WIN32)
  if (!wide.empty()) {
    const int needed = LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE,
                                     wide.data(), int(wide.size()), nullptr, 0,
                                     nullptr, nullptr, 0);
    if (needed > 0) {
      std::wstring lowered(static_cast<size_t>(needed), L'\0');
      if (LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE,
                        wide.data(), int(wide.size()), lowered.data(), needed,
                        nullptr, nullptr, 0) > 0) {
        wide = std::move(lowered);
      }
    }
  }
  if (wide.empty()) return {};
  const int utf8Len = WideCharToMultiByte(CP_UTF8, 0, wide.data(), int(wide.size()),
                                          nullptr, 0, nullptr, nullptr);
  if (utf8Len > 0) {
    std::string out(static_cast<size_t>(utf8Len), '\0');
    if (WideCharToMultiByte(CP_UTF8, 0, wide.data(), int(wide.size()),
                            out.data(), utf8Len, nullptr, nullptr) > 0) {
      return out;
    }
  }
#endif
  std::string fallback = path.u8string();
  std::replace(fallback.begin(), fallback.end(), '\\', '/');
  std::transform(fallback.begin(), fallback.end(), fallback.begin(),
                 [](unsigned char c) { return char(std::tolower(c)); });
  return fallback;
}

}  // namespace EiemFileIo

// Strict Mod-local file syntax, independent of either author INI dialect.
// Canonical directory containment still needs to be checked by the caller.
inline bool EiemRelativeFilePath(const std::string& value) {
  if (value.empty() || value.front() == '/' || value.front() == '\\' ||
      value.find(':') != std::string::npos || value.find('\0') != std::string::npos)
    return false;
  size_t begin = 0;
  while (begin < value.size()) {
    const auto end = value.find_first_of("/\\", begin);
    const auto part = value.substr(begin, end == std::string::npos ? end : end - begin);
    if (part.empty() || part == "." || part == "..") return false;
    if (end == std::string::npos) return true;
    begin = end + 1;
  }
  return false;
}

// Mod strings are UTF-8. Convert at the disk boundary so the narrow CRT never
// interprets a filename in the system code page.
static std::ifstream EiemOpenUtf8Input(
    const char *path, std::ios::openmode mode = std::ios::binary) {
  std::ifstream input;
  if (path && path[0]) {
    try {
      input.open(std::filesystem::u8path(path), mode);
    } catch (const std::exception &) {
      input.setstate(std::ios::failbit);
    }
  } else {
    input.setstate(std::ios::failbit);
  }
  return input;
}
