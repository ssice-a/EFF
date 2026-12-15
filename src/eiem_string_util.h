#pragma once
#include <algorithm>
#include <string>
#include <string_view>

// Shared pure-C++ ASCII string, asset-path, character-code, and wildcard utilities.
// Zero Unity/Windows dependencies; used by runtime, parser, and author tools.
namespace EiemStringUtil {

inline char LowerChar(char c) noexcept {
  return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
}

inline std::string LowerAscii(std::string_view text) {
  std::string out(text.size(), '\0');
  for (size_t i = 0; i < text.size(); ++i) out[i] = LowerChar(text[i]);
  return out;
}

inline bool EqualsIgnoreCase(std::string_view a, std::string_view b) noexcept {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (LowerChar(a[i]) != LowerChar(b[i])) return false;
  }
  return true;
}

inline bool StartsWithIgnoreCase(std::string_view text, std::string_view prefix) noexcept {
  return text.size() >= prefix.size() && EqualsIgnoreCase(text.substr(0, prefix.size()), prefix);
}

inline std::string NormalizeAssetPath(std::string_view value) {
  std::string out(value.size(), '\0');
  for (size_t i = 0; i < value.size(); ++i) {
    const char c = value[i];
    out[i] = (c == '\\') ? '/' : LowerChar(c);
  }
  return out;
}

// Strips a leading "chr_<digits>_" prefix (case-insensitive) when followed by a non-empty code.
// Always returns a lowercased ASCII copy.
inline std::string ShortCharacterCode(std::string_view id) {
  auto low = LowerAscii(id);
  if (low.size() > 5 && low.compare(0, 4, "chr_") == 0) {
    const auto sep = low.find('_', 4);
    if (sep != std::string::npos && sep > 4 &&
        std::all_of(low.begin() + 4, low.begin() + sep,
                    [](unsigned char c) { return c >= '0' && c <= '9'; })) {
      auto code = low.substr(sep + 1);
      if (!code.empty()) return code;
    }
  }
  return low;
}

inline bool CharacterCodeEquals(std::string_view actual, std::string_view expected) {
  if (actual.empty() && expected.empty()) return true;
  if (actual.empty() || expected.empty()) return false;
  const auto a = LowerAscii(actual);
  const auto b = LowerAscii(expected);
  if (a == b) return true;
  const auto sa = ShortCharacterCode(a);
  const auto sb = ShortCharacterCode(b);
  return sa == b || a == sb || sa == sb;
}

// Non-recursive O(N) wildcard match supporting '*' (0..N chars) and '?' (single char).
inline bool WildcardMatch(std::string_view pattern, std::string_view text,
                          bool caseInsensitive = true) noexcept {
  auto eq = [&](char a, char b) noexcept {
    return caseInsensitive ? (LowerChar(a) == LowerChar(b)) : (a == b);
  };
  size_t pi = 0, ti = 0, star = std::string_view::npos, match = 0;
  while (ti < text.size()) {
    if (pi < pattern.size() && (pattern[pi] == '?' || eq(pattern[pi], text[ti]))) {
      ++pi;
      ++ti;
    } else if (pi < pattern.size() && pattern[pi] == '*') {
      star = pi++;
      match = ti;
    } else if (star != std::string_view::npos) {
      pi = star + 1;
      ti = ++match;
    } else {
      return false;
    }
  }
  while (pi < pattern.size() && pattern[pi] == '*') ++pi;
  return pi == pattern.size();
}

}  // namespace EiemStringUtil
