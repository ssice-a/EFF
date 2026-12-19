#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Pure C++17 RendererCompositor composition core (zero IL2CPP / zero Win32).
// Included at top level of src/eiem_resource_entry.cpp (outside namespace Entry)
// and directly unit-tested by tools/diagnostics/renderer_compositor_smoke.cpp.
namespace EiemRender {

using HandleId = uint64_t;

enum DirtyBits : uint32_t {
  DirtyNone          = 0u,
  DirtyVisibility    = 1u << 0,
  DirtyBaseMaterial  = 1u << 1, // Layer 0 switchMaterial or external SetMaterial changed base
  DirtyMaterialClone = 1u << 2, // Shader / keywords / Layer-2 material constants changed
  DirtyPropertyBlock = 1u << 3, // Slot-0 MPB baseline or Layer 1/2 block props changed
  DirtyPerDraw       = 1u << 4, // Layer 1 PerDraw patch or native word changed
  DirtyAll           = 0x1Fu,
};

struct VecPropOverride {
  uint8_t mask = 0;       // bit 0..3: component authored
  uint8_t colorMask = 0;  // bit 0..3: component authored as Color (sRGB->linear), else Vector4
  float values[4]{0.f, 0.f, 0.f, 0.f};

  bool operator==(const VecPropOverride& o) const noexcept {
    if (mask != o.mask || colorMask != o.colorMask) return false;
    for (int i = 0; i < 4; ++i) {
      if ((mask & (1u << i)) && values[i] != o.values[i]) return false;
    }
    return true;
  }
  bool operator!=(const VecPropOverride& o) const noexcept { return !(*this == o); }
  bool operator<(const VecPropOverride& o) const noexcept {
    if (mask != o.mask) return mask < o.mask;
    if (colorMask != o.colorMask) return colorMask < o.colorMask;
    for (int i = 0; i < 4; ++i) {
      if (mask & (1u << i)) {
        if (values[i] != o.values[i]) return values[i] < o.values[i];
      }
    }
    return false;
  }
};

struct PerDrawPatch {
  uint32_t mask = 0;
  uint32_t bits = 0;

  uint32_t Apply(uint32_t nativeWord) const noexcept {
    return (nativeWord & ~mask) | (bits & mask);
  }
  bool operator==(const PerDrawPatch& o) const noexcept { return mask == o.mask && bits == o.bits; }
  bool operator!=(const PerDrawPatch& o) const noexcept { return !(*this == o); }
};

using KeywordList   = std::vector<std::pair<std::string, bool>>;       // sorted by keyword
using FloatPropList = std::vector<std::pair<int, float>>;              // sorted by propertyId
using VecPropList   = std::vector<std::pair<int, VecPropOverride>>;    // sorted by propertyId

struct VisibilityInputs {
  bool nativeEnabled = true;          // Game's last set_enabled() request
  bool preReadyBypass = false;        // layer0.active && !modelReady && !animationCompanion && !materialSwitch && !lazyMaterial
  bool authorVisible = true;          // Layer 0 part visibility (spec.visible / materialSwitch / lazyMaterial)
  std::optional<bool> dissolveVis;    // Layer 2 DissolveVisibility (true during dissolve; false while WaitingForMask && amount==0)
  std::optional<bool> surfaceVis;     // Layer 1 CharacterSurface / RendererRule `Visible`
  bool animationCompanion = false;    // spec.additive && !spec.gameSkeleton.empty()
  bool animationVisible = false;      // RuntimeGameBones companion gate
  bool retiredCompanionHold = false;  // Retired animationCompanion still owning its old mesh
  bool outgoingForcedEnabled = false; // True only for MaterialSwitch dedicated outgoing clone
  bool outgoingDesired = false;       // DissolveVisibility(outgoing).value_or(false)
};

inline bool ComposeVisibility(const VisibilityInputs& in) noexcept {
  if (in.outgoingForcedEnabled) return in.outgoingDesired;
  if (!in.nativeEnabled) return false;
  if (in.retiredCompanionHold) return false;
  const bool partGate = in.preReadyBypass
      ? true
      : (in.dissolveVis.value_or(in.authorVisible) &&
         (!in.animationCompanion || in.animationVisible));
  return partGate && in.surfaceVis.value_or(true);
}

struct MaterialIntentInputs {
  HandleId nativeSlot0Mat = 0;
  HandleId nativeSlot0Shader = 0;
  bool externalMaterialOverride = false;
  // True when slot 0 currently holds a same-shader game MeshMaterialController clone
  // (e.g. *_VFXInstance during dash dissolve). Preserve slot 0 so the game's VFX
  // controller animates natively, while still writing Layer 2 anim props directly + MPB.
  bool gameReplacingSlot0 = false;

  // Layer 0 (MaterialSwitch / LazyMaterial)
  HandleId layer0SwitchMat = 0;
  HandleId layer0SwitchShader = 0;

  // Layer 1 (Surface / RendererRule)
  HandleId layer1Shader = 0;
  KeywordList layer1Keywords;

  // Layer 2 (RuntimeMaterials: authored tracks + Dissolve)
  bool layer2HasAnimProps = false;
  bool layer2DissolveActive = false;       // hasDissolve && !dissolveWaitingForMask
  bool layer2DissolveRequiresBaseShader = false;
  std::string layer2DissolveKeyword;

  // Previous applied hardware state (determines CopyPropertiesFromMaterial)
  bool wasCloneHasDirectPropWrites = false;
  bool layer2PropSetShrank = false;
  bool dissolveJustEnded = false;
};

struct MaterialIntent {
  HandleId baseMaterial = 0;
  HandleId baseShader = 0;
  HandleId effectiveShader = 0;
  KeywordList composedKeywords;
  bool materialDirectPropsNeeded = false;
  bool needsClone = false;
  bool needsCopyFromBase = false;
  bool preserveCurrentSlot0 = false;
  bool writeDirectToCurrentSlot0 = false;
};

inline void UpsertKeywordSorted(KeywordList& list, const std::string& kw, bool enabled) {
  if (kw.empty()) return;
  auto it = std::lower_bound(list.begin(), list.end(), kw,
                             [](const auto& a, const std::string& b) { return a.first < b; });
  if (it != list.end() && it->first == kw) it->second = enabled;
  else list.emplace(it, kw, enabled);
}

inline MaterialIntent ComposeMaterialIntent(const MaterialIntentInputs& in) {
  MaterialIntent out;
  const bool useSwitch = !in.externalMaterialOverride && in.layer0SwitchMat != 0;
  out.baseMaterial = useSwitch ? in.layer0SwitchMat : in.nativeSlot0Mat;
  out.baseShader = useSwitch ? in.layer0SwitchShader : in.nativeSlot0Shader;
  if (out.baseMaterial == 0) return out;

  const bool dissolveActive = !in.externalMaterialOverride && in.layer2DissolveActive;
  const bool animActive = !in.externalMaterialOverride && in.layer2HasAnimProps;
  const bool layer1Allowed = !in.externalMaterialOverride;

  if (in.gameReplacingSlot0 && !in.externalMaterialOverride) {
    out.effectiveShader = out.baseShader;
    out.materialDirectPropsNeeded = animActive;
    out.needsClone = false;
    out.needsCopyFromBase = false;
    out.preserveCurrentSlot0 = true;
    out.writeDirectToCurrentSlot0 = animActive;
    return out;
  }

  if (dissolveActive && in.layer2DissolveRequiresBaseShader) {
    out.effectiveShader = out.baseShader;
  } else if (layer1Allowed && in.layer1Shader != 0) {
    out.effectiveShader = in.layer1Shader;
  } else {
    out.effectiveShader = out.baseShader;
  }

  if (layer1Allowed) {
    for (const auto& [kw, en] : in.layer1Keywords) {
      UpsertKeywordSorted(out.composedKeywords, kw, en);
    }
  }
  if (dissolveActive && !in.layer2DissolveKeyword.empty()) {
    UpsertKeywordSorted(out.composedKeywords, in.layer2DissolveKeyword, true);
  }

  out.materialDirectPropsNeeded = dissolveActive || animActive;
  out.needsClone = (out.effectiveShader != out.baseShader) ||
                   !out.composedKeywords.empty() ||
                   out.materialDirectPropsNeeded;
  out.needsCopyFromBase = out.needsClone &&
                          in.wasCloneHasDirectPropWrites &&
                          (!out.materialDirectPropsNeeded || in.layer2PropSetShrank || in.dissolveJustEnded);
  return out;
}

inline std::string StripMaterialInstanceSuffix(std::string_view name, std::string_view extraPostfix = {}) {
  while (!name.empty()) {
    if (!extraPostfix.empty() && name.size() > extraPostfix.size() &&
        name.substr(name.size() - extraPostfix.size()) == extraPostfix) {
      name.remove_suffix(extraPostfix.size());
    } else if (name.size() > 12 && name.substr(name.size() - 12) == "_VFXInstance") {
      name.remove_suffix(12);
    } else if (name.size() > 8 && name.substr(name.size() - 8) == "_RHClone") {
      name.remove_suffix(8);
    } else if (name.size() > 11 && name.substr(name.size() - 11) == " (Instance)") {
      name.remove_suffix(11);
    } else if (name.size() > 10 && name.substr(name.size() - 10) == "(Instance)") {
      name.remove_suffix(10);
    } else if (name.size() > 8 && name.substr(name.size() - 8) == " (Clone)") {
      name.remove_suffix(8);
    } else if (name.size() > 7 && name.substr(name.size() - 7) == "(Clone)") {
      name.remove_suffix(7);
    } else {
      break;
    }
  }
  return std::string(name);
}

inline bool HasVfxMaterialSuffix(std::string_view name, std::string_view extraPostfix = {}) noexcept {
  if (name.empty()) return false;
  auto endsWith = [&](std::string_view s, std::string_view pfx) noexcept {
    return !pfx.empty() && s.size() > pfx.size() && s.substr(s.size() - pfx.size()) == pfx;
  };
  // Strip trailing Unity (Instance)/(Clone) first in case Unity cloned a _VFXInstance material.
  while (!name.empty()) {
    if (endsWith(name, " (Instance)")) name.remove_suffix(11);
    else if (endsWith(name, "(Instance)")) name.remove_suffix(10);
    else if (endsWith(name, " (Clone)")) name.remove_suffix(8);
    else if (endsWith(name, "(Clone)")) name.remove_suffix(7);
    else break;
  }
  // Do NOT treat _RHClone as a transient VFX replacement: RenderHelper persistent clones stay on
  // the Renderer indefinitely and are handled via StripMaterialInstanceSuffix family matching.
  return endsWith(name, extraPostfix) || endsWith(name, "_VFXInstance");
}

struct PropOverrideTier {
  FloatPropList floats;
  VecPropList vecs;
  int texId = 0;
  HandleId texHandle = 0;
};

struct ComposedProps {
  FloatPropList floats;
  VecPropList vecs;
  int texId = 0;
  HandleId texHandle = 0;
  bool needsBlock = false;

  bool operator==(const ComposedProps& o) const noexcept {
    return floats == o.floats && vecs == o.vecs &&
           texId == o.texId && texHandle == o.texHandle &&
           needsBlock == o.needsBlock;
  }
  bool operator!=(const ComposedProps& o) const noexcept { return !(*this == o); }
};

inline void UpsertFloatSorted(FloatPropList& list, int propId, float value) {
  auto it = std::lower_bound(list.begin(), list.end(), propId,
                             [](const auto& a, int b) { return a.first < b; });
  if (it != list.end() && it->first == propId) it->second = value;
  else list.emplace(it, propId, value);
}

inline void MergeVecSorted(VecPropList& list, int propId, const VecPropOverride& src) {
  if (!src.mask) return;
  auto it = std::lower_bound(list.begin(), list.end(), propId,
                             [](const auto& a, int b) { return a.first < b; });
  if (it == list.end() || it->first != propId) {
    VecPropOverride clean{};
    clean.mask = uint8_t(src.mask & 0x0Fu);
    clean.colorMask = uint8_t(src.colorMask & clean.mask);
    for (int c = 0; c < 4; ++c) {
      if (clean.mask & (1u << c)) clean.values[c] = src.values[c];
    }
    list.emplace(it, propId, clean);
    return;
  }
  auto& dst = it->second;
  for (int c = 0; c < 4; ++c) {
    const uint8_t bit = uint8_t(1u << c);
    if (src.mask & bit) {
      dst.mask |= bit;
      if (src.colorMask & bit) dst.colorMask |= bit;
      else dst.colorMask &= uint8_t(~bit);
      dst.values[c] = src.values[c];
    }
  }
}

inline ComposedProps ComposePropertyOverrides(const PropOverrideTier& layer1Surface,
                                              const PropOverrideTier& layer2Anim,
                                              const PropOverrideTier& layer2Dissolve) {
  ComposedProps out;
  const PropOverrideTier* tiers[3] = {&layer1Surface, &layer2Anim, &layer2Dissolve};
  for (const PropOverrideTier* t : tiers) {
    for (const auto& [id, val] : t->floats) UpsertFloatSorted(out.floats, id, val);
    for (const auto& [id, vec] : t->vecs) MergeVecSorted(out.vecs, id, vec);
    if (t->texId != 0 && t->texHandle != 0) {
      out.texId = t->texId;
      out.texHandle = t->texHandle;
    }
  }
  out.needsBlock = !out.floats.empty() || !out.vecs.empty() ||
                   (out.texId != 0 && out.texHandle != 0);
  return out;
}

struct PerDrawResult {
  uint32_t targetWord = 0;
  uint32_t restoreMask = 0;
  bool changed = false;
};

inline PerDrawResult ComposePerDraw(uint32_t latestWord, uint32_t nativeWord,
                                    PerDrawPatch prevApplied, PerDrawPatch desired) noexcept {
  PerDrawResult res;
  res.restoreMask = prevApplied.mask & ~desired.mask;
  const uint32_t restored = (latestWord & ~res.restoreMask) | (nativeWord & res.restoreMask);
  res.targetWord = desired.Apply(restored);
  res.changed = (res.targetWord != latestWord);
  return res;
}

inline uint32_t StripPerDrawOverlay(uint32_t currentWord, uint32_t nativeWord,
                                    PerDrawPatch active) noexcept {
  if (!active.mask) return currentWord;
  return (currentWord & ~active.mask) | (nativeWord & active.mask);
}

}  // namespace EiemRender
