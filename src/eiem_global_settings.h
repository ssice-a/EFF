#pragma once
#include <windows.h>
#include "eiem_keys.h"
#include "eiem_force_lod.h"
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
  bool allowModCamera = true;
  bool disableOutline = false;
  bool detailedDiagnostics = false;
  unsigned modTextureMaxSize = 0;
  EiemForceLod::Mode forceLodMode = EiemForceLod::Mode::Off;
  bool forceLodClothFace = true;
  bool legacyLuaPanels = false;
  bool allowModJunctions = false;
  float audioVolume = 1.0f;
  bool audioMuteUnfocused = true;
  int stageAudioMixMode = 1;       // 0=mix, 1=distance, 2=solo
  double stageAudioMaxDist = 20.0; // meters (5..60)
};

static bool EiemShortcutOverlapsGlobal(const EiemKeyChord &chord,
                                       const EiemKeyChord &global) noexcept {
  if (!chord.vk || !global.vk || chord.vk != global.vk) return false;
  return global.modifiers == 0 || chord.modifiers == global.modifiers;
}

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
    "; Allow Mod-authored camera animations.\n"
    "allow_mod_camera=true\n"
    "; Zero-clone all-slot outline pass removal (CharacterOutline/DepthOnlyOutline).\n"
    "disable_outline=false\n"
    "; Mod DDS longest side. 0 keeps full resolution.\n"
    "; With a cap, use existing lower mips or the declared game texture if no mip fits.\n"
    "mod_texture_max_size=0\n"
    "; Engine-level Force LOD0 lock: off | character | all (default off).\n"
    "; character leaves world LOD native; all also locks world LOD (higher GPU cost).\n"
    "; Ins settings override only the individual values changed in the panel.\n"
    "force_lod0=off\n"
    "; Keep distant NPC/operator cloth physics and facial updates active while force_lod0 is enabled.\n"
    "force_lod0_cloth_face=true\n"
    "\n[Audio]\n"
    "; Global Mod audio master volume multiplier (0..2).\n"
    "volume=1.0\n"
    "; Mute Mod audio when the game window is unfocused.\n"
    "mute_unfocused=true\n"
    "; Multi-stage audio strategy: mix | distance | solo.\n"
    "stage_mix_mode=distance\n"
    "; Falloff radius in meters for distance mode (5..60).\n"
    "stage_max_distance=20\n"
    "\n[Compatibility]\n"
    "; Enable scripted author panels from older Mods.\n"
    "legacy_lua_panels=false\n"
    "; Allow direct local Mod junctions under plugin/mods. Only enable for trusted libraries.\n"
    "allow_mod_junctions=false\n"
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
      else if (!_stricmp(line.c_str(), "[Audio]")) section = "audio";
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
      bool* option = nullptr;
      if (key == "legacy_lua_panels") option = &next.legacyLuaPanels;
      else if (key == "allow_mod_junctions") option = &next.allowModJunctions;
      else return fail("Unknown setting: " + key);
      if (!_stricmp(value.c_str(), "true")) *option = true;
      else if (!_stricmp(value.c_str(), "false")) *option = false;
      else return fail(key + " expects true or false");
      continue;
    }
    if (section == "diagnostics") {
      if (key != "detailed") return fail("Unknown setting: " + key);
      if (!_stricmp(value.c_str(), "true")) next.detailedDiagnostics = true;
      else if (!_stricmp(value.c_str(), "false")) next.detailedDiagnostics = false;
      else return fail("detailed expects true or false");
      continue;
    }
    if (section == "audio") {
      if (key == "volume") {
        char *end = nullptr;
        double vol = std::strtod(value.c_str(), &end);
        if (!end || *end != '\0' || !std::isfinite(vol) || vol < 0.0 || vol > 2.0)
          return fail("audio volume expects a number in 0..2");
        next.audioVolume = float(vol);
        continue;
      }
      if (key == "mute_unfocused") {
        if (!_stricmp(value.c_str(), "true")) next.audioMuteUnfocused = true;
        else if (!_stricmp(value.c_str(), "false")) next.audioMuteUnfocused = false;
        else return fail("mute_unfocused expects true or false");
        continue;
      }
      if (key == "stage_mix_mode") {
        if (!_stricmp(value.c_str(), "mix") || value == "0") next.stageAudioMixMode = 0;
        else if (!_stricmp(value.c_str(), "distance") || value == "1") next.stageAudioMixMode = 1;
        else if (!_stricmp(value.c_str(), "solo") || value == "2") next.stageAudioMixMode = 2;
        else return fail("stage_mix_mode expects mix, distance, or solo");
        continue;
      }
      if (key == "stage_max_distance") {
        char *end = nullptr;
        double dist = std::strtod(value.c_str(), &end);
        if (!end || *end != '\0' || !std::isfinite(dist) || dist < 5.0 || dist > 60.0)
          return fail("stage_max_distance expects a number in 5..60");
        next.stageAudioMaxDist = dist;
        continue;
      }
      return fail("Unknown setting: " + key);
    }
    if (section == "graphics") {
      if (key == "allow_mod_camera") {
        if (!_stricmp(value.c_str(), "true")) next.allowModCamera = true;
        else if (!_stricmp(value.c_str(), "false")) next.allowModCamera = false;
        else return fail("allow_mod_camera expects true or false");
        continue;
      }
      if (key == "disable_outline") {
        if (!_stricmp(value.c_str(), "true")) next.disableOutline = true;
        else if (!_stricmp(value.c_str(), "false")) next.disableOutline = false;
        else return fail("disable_outline expects true or false");
        continue;
      }
      if (key == "mod_texture_max_size") {
        auto parsed = std::from_chars(value.data(), value.data()+value.size(), next.modTextureMaxSize);
        if (parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || next.modTextureMaxSize>16384)
          return fail("mod_texture_max_size expects an integer from 0 to 16384");
        continue;
      }
      if (key == "force_lod0") {
        if (!EiemForceLod::ParseMode(value, next.forceLodMode))
          return fail("force_lod0 expects off, character, or all");
        continue;
      }
      if (key == "force_lod0_cloth_face") {
        if (!_stricmp(value.c_str(), "true")) next.forceLodClothFace = true;
        else if (!_stricmp(value.c_str(), "false")) next.forceLodClothFace = false;
        else return fail("force_lod0_cloth_face expects true or false");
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
  if (next.reload == next.gui) return fail("reload and gui must use different shortcuts");
  if (next.toggleMods == next.reload || next.toggleMods == next.gui)
    return fail("toggle_mods must use a different key from reload and gui");
  *out = next;
  return true;
}

