#pragma once
#include <windows.h>
#include "eiem_keys.h"
#include <algorithm>
#include <charconv>
#include <fstream>
#include <unordered_set>
#include <string>

struct EiemGlobalConfig {
  EiemKeyChord reload{VK_F10, 0};
  EiemKeyChord gui{VK_INSERT, 0};
  EiemKeyChord toggleMods{VK_F11, 0};
  bool disableCameraFade = true;
  bool detailedDiagnostics = false;
  unsigned modTextureMaxSize = 0;
  bool legacyLuaPanels = false;
};

static constexpr const char *kEiemGlobalConfigPath = "plugin\\eff.ini";
static constexpr const char *kEiemDefaultGlobalConfig =
    "; EFF global settings. Mod controls belong in mods/<name>/mod.ini.\n"
    "; After editing, press the reload shortcut once to load the new binding.\n"
    "[Hotkeys]\n"
    "reload=F10\n"
    "gui=INSERT\n"
    "toggle_mods=F11\n"
    "\n[Graphics]\n"
    "; Disable CameraMono camera fade; Mod mesh/skip state is unchanged.\n"
    "disable_camera_fade=true\n"
    "; Mod DDS longest side. 0 keeps full resolution.\n"
    "; With a cap, use existing lower mips or the declared game texture if no mip fits.\n"
    "mod_texture_max_size=0\n"
    "\n[Compatibility]\n"
    "; Enable scripted author panels from older Mods.\n"
    "legacy_lua_panels=false\n"
    "\n[Diagnostics]\n"
    "; Enable extra loading and particle traces for a targeted reproduction.\n"
    "; Startup, reload, resource failures and panel diagnostics are always recorded.\n"
    "detailed=false\n";

// Parse separately from publication/registration so the same API is testable.
static bool EiemParseGlobalConfig(std::istream &input, EiemGlobalConfig *out,
                                  std::string &error) {
  EiemGlobalConfig next;
  std::string line;
  size_t lineNumber = 0;
  std::string section;
  std::unordered_set<std::string> sections;
  std::unordered_set<std::string> seen;
  auto fail = [&](const std::string &message) {
    error = std::to_string(lineNumber) + ": " + message; return false;
  };
  while (std::getline(input, line)) {
    ++lineNumber;
    if (lineNumber == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
    EiemKeyTrim(line);
    if (line.empty() || line[0] == ';' || line[0] == '#') continue;
    if (line.front() == '[' && line.back() == ']') {
      if (!_stricmp(line.c_str(), "[Hotkeys]")) section = "hotkeys";
      else if (!_stricmp(line.c_str(), "[Graphics]")) section = "graphics";
      else if (!_stricmp(line.c_str(), "[Compatibility]")) section = "compatibility";
      else if (!_stricmp(line.c_str(), "[Diagnostics]")) section = "diagnostics";
      else return fail("Unknown section: " + line);
      if (!sections.insert(section).second) return fail("Duplicate section: " + line);
      continue;
    }
    size_t equals = line.find('=');
    if (section.empty() || equals == std::string::npos) return fail("Expected section and key=value");
    std::string key = line.substr(0, equals), value = line.substr(equals + 1);
    EiemKeyTrim(key); EiemKeyTrim(value);
    std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    if (!seen.insert(section + "." + key).second) return fail("Duplicate key: " + key);
    if (section == "compatibility") {
      if (key != "legacy_lua_panels") return fail("Unknown setting: " + key);
      if (!_stricmp(value.c_str(), "true")) next.legacyLuaPanels = true;
      else if (!_stricmp(value.c_str(), "false")) next.legacyLuaPanels = false;
      else return fail("legacy_lua_panels expects true or false");
      continue;
    }
    if (section == "diagnostics") {
      if (key != "detailed") return fail("Unknown setting: " + key);
      if (!_stricmp(value.c_str(), "true")) next.detailedDiagnostics = true;
      else if (!_stricmp(value.c_str(), "false")) next.detailedDiagnostics = false;
      else return fail("detailed expects true or false");
      continue;
    }
    if (section == "graphics") {
      if (key == "mod_texture_max_size") {
        auto parsed = std::from_chars(value.data(), value.data()+value.size(), next.modTextureMaxSize);
        if (parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || next.modTextureMaxSize>16384)
          return fail("mod_texture_max_size expects an integer from 0 to 16384");
        continue;
      }
      if (key != "disable_camera_fade") return fail("Unknown setting: " + key);
      if (!_stricmp(value.c_str(), "true")) next.disableCameraFade = true;
      else if (!_stricmp(value.c_str(), "false")) next.disableCameraFade = false;
      else return fail("disable_camera_fade expects true or false");
      continue;
    }
    EiemKeyChord chord;
    if (!EiemParseKeyChord(value, &chord)) return fail("Invalid shortcut: " + value);
    if (key == "reload") next.reload = chord;
    else if (key == "gui") next.gui = chord;
    else if (key == "toggle_mods") next.toggleMods = chord;
    // Older configs contain effects_reload=F9. Keep parsing that field so
    // existing eff.ini files remain valid; all resource reloads now use reload.
    else if (key == "effects_reload") {}
    else return fail("Unknown setting: " + key);
  }
  if (input.bad()) return fail("Read failed");
  if (next.reload.vk == next.gui.vk) return fail("reload and gui must use different shortcuts");
  if (next.toggleMods.vk == next.reload.vk || next.toggleMods.vk == next.gui.vk)
    return fail("toggle_mods must use a different key from reload and gui");
  *out = next;
  return true;
}

