#pragma once
#include <unordered_set>
namespace Entry {

namespace RuntimeCharacterSurface {
using UnityApi::Ref;
using PerDraw = RendererCompositor::PerDraw;
using Patch = EiemRender::PerDrawPatch;

int wetShift = 0, snowShift = 0;
int rainShift = -1, wetLocalShift = -1;

// Optional Unity / Game reflection bindings (all discovered dynamically from IL2CPP metadata)
void* helperType = nullptr;
void* helperEntityField = nullptr;
bool helperEntityIsPtr = false;
void* entityPtrClass = nullptr;
uint32_t entityPtrSize = 0;
void* entityPtrIsEmpty = nullptr;
void* entityPtrGetEntity = nullptr;
void* entityObjectType = nullptr;
bool hasEntityObjectType = false;
std::unordered_map<uint32_t, std::string> objectTypeNames;
std::unordered_map<uint32_t, std::string> renderHelperTypeNames;
uint32_t characterType = 0, mixedType = 0;

std::optional<int> weatherProperty;
std::unordered_map<std::string, Ref> knownShaders;
uint64_t knownShadersRevision = 0;
uint64_t lastKnownShadersRevision = 0;

// Optional GameWorld / GameInstance live-state bindings (combat & native weather)
FullResourceReload::ObjectField worldBattleField{};
bool battleOnInstance = false;
void* battleInFight = nullptr;
void* battleInBossFight = nullptr;
FullResourceReload::ObjectField worldWaterField{};
bool waterOnInstance = false;
void* waterRaining = nullptr;
void* waterRainIntensity = nullptr;
void* waterSnowing = nullptr;
void* waterSnowIntensity = nullptr;

Patch Decode(uint32_t value) {
  Patch patch;
  if (value & 0x100u) {
    patch.mask |= 0xffu << wetShift;
    patch.bits |= (value & 0xffu) << wetShift;
  }
  if (value & 0x20000u) {
    patch.mask |= 0xffu << snowShift;
    patch.bits |= ((value >> 9) & 0xffu) << snowShift;
  }
  return patch;
}

std::unordered_set<void*> activeLayer1Renderers;
std::unordered_map<void*, Ref> candidates;
Patch overlay;
Ref scratchReadBlock;

struct GameStateSnapshot {
  bool inCombat = false;
  bool inBossFight = false;
  bool inUi = false;
  bool inCutscene = false;
  bool raining = false;
  double rainIntensity = 0.0;
  bool snowing = false;
  double snowIntensity = 0.0;
  int frame = 0;
  double dt = 0.0;
  int sampledFrame = -1;
};
GameStateSnapshot gameState;

struct RootMeta {
  Ref ref;
  Ref gameObjectRef;             // Always a GameObject* (differs from ref only when source=="mod" fallback keys by Renderer*)
  std::string source;            // "part", "ui", "clone", "stage_game", "stage_author", "helper", "mod"
  std::string path;              // normalized asset path (if known)
  std::string entityType;        // Beyond.Gameplay.Core.ObjectType name or inferred ("Character", "Enemy", "AuthorPrefab", ...)
  std::string entityCode;        // character/prefab code
  std::string renderHelperType;  // Beyond.Rendering.RenderHelperType name or "None"
  void* cachedHelperPtr = nullptr;
  bool isStageSpawn = false;
  std::vector<void*> renderers;
};

struct RendererMeta {
  Ref ref;
  Ref gameObject;
  void* root = nullptr;
  std::string name;
  std::string path;
  int layer = 0;
  int materialCount = 0;
  bool shadowOnly = false;
  Ref lastSlot0Mat;
  std::string baseShader;
  std::vector<std::string> allShaders;
  std::unordered_map<std::string, std::pair<bool, bool>> propCache;  // prop -> (anyHas, allHas)
  std::unordered_map<std::string, bool> keywordCache;                // kw -> unwrapped base material has keyword
  std::string modPackage;
  std::string modPart;
  std::string modMaterial;
  // Structural match cache: indices into RuntimeControls::renderRules.rendererRules
  // that passed scope + static whereExpr checks on this renderer.
  std::vector<uint32_t> matchedRules;
  std::vector<std::string> matchedRuleOwners;
  bool hasDynamicMatch = false;
  bool hasGameStateMatch = false;
  bool hasPointerMatch = false;
  bool hasMouseMatch = false;
  bool hasInteractMatch = false;
  uint64_t matchedRuleRev = ~uint64_t(0);
};

// Keep legacy Root struct for smoke-test / legacy path
struct Root {
  Ref object;
  std::vector<Ref> renderers;
};
std::unordered_map<void*, Root> roots;
std::unordered_map<void*, RootMeta> rootMetas;
std::unordered_map<void*, RendererMeta> rendererMetas;
std::unordered_set<void*> dynamicRenderers;
std::unordered_set<void*> gameStateRenderers;
std::unordered_set<void*> mouseRenderers;
std::unordered_set<void*> interactRenderers;
std::unordered_map<std::string, std::unordered_set<void*>> renderersByRuleOwner;
std::unordered_set<std::string> whereParamOwnerPackages;
std::unordered_set<std::string> globalWhereParamOwnerPackages;
std::unordered_set<std::string> globalWhenParamOwnerPackages;
std::unordered_set<void*> materialsDirty;
std::unordered_set<void*> pendingShaderRenderers;
uint16_t activeGameStateMask = 0;
bool anyRuleUsesLayer = false;
uint64_t activeGameStateMaskRev = ~uint64_t(0);
uint64_t gameStateRevision = 0;
uint64_t appliedGameStateRevision = ~uint64_t(0);
uint64_t appliedMouseRevision = ~uint64_t(0);
uint64_t appliedInteractRevision = ~uint64_t(0);
uint64_t appliedDirtyPkgRevision = ~uint64_t(0);
bool anyWhereHasParams = false;
unsigned pollSlice = 0;

uint64_t ownerRevision = 0, cloneRevision = 0, stageSpawnRevision = 0, storyActorRevision = 0, npcOverlayRevision = 0;
uint64_t appliedRuleRevision = ~uint64_t(0);
uint64_t appliedRuleValuesRevision = ~uint64_t(0);
uint64_t appliedBoundRevision = ~uint64_t(0);
bool unifiedActive = false;
bool globalScanActive = false;
uint32_t applied = 0;
uint32_t candidatePollCounter = 0;

void CopyPerDraw(void* source, void* target, bool stripOverlay) {
  RendererCompositor::CopyPerDraw(source, target, stripOverlay);
}

bool IsLitShaderName(std::string_view shaderName) noexcept;
bool IsCharacterNprShaderName(std::string_view shaderName) noexcept;
bool SupportsSurface(void* renderer);

bool IsWeatherSurfaceRenderer(void* renderer) noexcept {
  if (!UnityApi::Alive(renderer)) return false;
  if (auto mIt = rendererMetas.find(renderer); mIt != rendererMetas.end() && mIt->second.ref.Get() == renderer) {
    const auto& meta = mIt->second;
    if (meta.allShaders.empty()) {
      if (!IsCharacterNprShaderName(meta.baseShader)) return false;
    } else {
      for (const auto& s : meta.allShaders) {
        if (!IsCharacterNprShaderName(s)) return false;
      }
    }
    if (auto pIt = meta.propCache.find("_DisableRainEffectOnMaterial"); pIt != meta.propCache.end()) {
      return pIt->second.second;
    }
  }
  try {
    return SupportsSurface(renderer);
  } catch (...) {
    return false;
  }
}

bool ReadNativePerDraw(void* sourceRenderer, std::array<uint32_t, 4>& outNative) noexcept {
  return RendererCompositor::ReadNativePerDraw(sourceRenderer, outNative);
}

bool SyncNativePerDraw(void* targetRenderer, const std::array<uint32_t, 4>& nativeValue,
                       bool fullInit) noexcept {
  if (!IsWeatherSurfaceRenderer(targetRenderer)) return false;
  return RendererCompositor::SyncNativePerDraw(targetRenderer, nativeValue, fullInit);
}

bool IsCharacter(const std::string& path) {
  return !EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(path)).empty();
}

std::string ObjectName(void* obj) {
  return UnityApi::Name(obj);
}

int PropertyId(const std::string& prop) {
  return UnityApi::PropertyId(prop);
}

bool MaterialHasPropId(void* material, int id) {
  return UnityApi::MatHasPropertyId(material, id);
}

std::string MaterialShaderName(void* material) {
  if (!UnityApi::matShaderGet || !UnityApi::objectName || !UnityApi::Alive(material)) return {};
  try {
    void* shader = UnityApi::Call(UnityApi::matShaderGet, material);
    if (!UnityApi::Alive(shader)) return {};
    auto name = UnityApi::Name(shader);
    if (!name.empty()) {
      auto it = knownShaders.find(name);
      if (it == knownShaders.end() || !UnityApi::Alive(it->second.Get())) {
        knownShaders.insert_or_assign(name, Ref::Make(shader, true));
        ++knownShadersRevision;
      }
    }
    return name;
  } catch (...) {
    return {};
  }
}

Ref ResolveShaderRefByName(const std::string& name) {
  if (name.empty() || name == "Hidden/InternalErrorShader") return {};
  if (auto it = knownShaders.find(name); it != knownShaders.end()) {
    if (UnityApi::Alive(it->second.Get())) return it->second;
  }
  if (UnityApi::shaderFind) {
    try {
      void* args[] = {il2cpp_string_new(name.c_str())};
      void* found = UnityApi::Call(UnityApi::shaderFind, nullptr, args);
      if (UnityApi::Alive(found)) {
        const std::string foundName = UnityApi::Name(found);
        if (foundName == "Hidden/InternalErrorShader") return {};
        if (UnityApi::shaderIsSupported &&
            !RuntimeShapes::Scalar<unsigned char>(UnityApi::shaderIsSupported, found)) {
          return {};
        }
        Ref r = Ref::Make(found, true);
        knownShaders.insert_or_assign(name, r);
        ++knownShadersRevision;
        return r;
      }
    } catch (...) {}
  }
  return {};
}

void* ResolveShaderByName(const std::string& name) {
  return ResolveShaderRefByName(name).Get();
}

bool IsLitShaderName(std::string_view shaderName) noexcept {
  if (shaderName.empty()) return false;
  return EiemRendererQuery::WildcardMatch("*/Lit*", shaderName) ||
         EiemRendererQuery::WildcardMatch("*LitPoly*", shaderName);
}

bool IsCharacterNprShaderName(std::string_view shaderName) noexcept {
  if (shaderName.empty()) return false;
  if (EiemRendererQuery::WildcardMatch("*VFX*", shaderName) ||
      EiemRendererQuery::WildcardMatch("*/Lit*", shaderName) ||
      EiemRendererQuery::WildcardMatch("*LitPoly*", shaderName))
    return false;
  return EiemRendererQuery::WildcardMatch("HGRP/CharacterNPR*", shaderName);
}

bool SupportsSurface(void* renderer) {
  if (!weatherProperty) {
    const int id = UnityApi::PropertyId("_DisableRainEffectOnMaterial");
    if (!id) return false;
    weatherProperty = id;
  }
  auto materials = Ref::Make(FullResourceReload::Call(FullResourceReload::api.materials, renderer), false);
  if (!materials.Get()) return false;
  bool anyValid = false;
  for (auto material : FullResourceReload::ReferenceArray(materials.Get())) {
    if (!UnityApi::Alive(material)) continue;
    material = RendererCompositor::UnwrappedBaseMaterial(renderer, material);
    if (!UnityApi::Alive(material)) continue;
    anyValid = true;
    // Strict all-slot character shader gate: Slot 2 PerDraw is multiplexed with
    // TRAIL_EFFECT_DISPLAY_INDEX / LIT_EMISSIVE_INDEX / MOVING_BAMBOO_CUR_PARAM_INDEX
    // (IEEE-754 floats), so ONLY pure HGRP/CharacterNPR* materials may ever receive it!
    if (!MaterialHasPropId(material, *weatherProperty)) return false;
    if (!IsCharacterNprShaderName(MaterialShaderName(material))) return false;
  }
  return anyValid;
}

void* ResolveHelperEntity(void* hlp) {
  if (!helperEntityField || !RuntimeShapes::Alive(hlp)) return nullptr;
  try {
    if (!helperEntityIsPtr) {
      void* ent = nullptr;
      il2cpp_field_get_value(hlp, helperEntityField, &ent);
      return ent;
    }
    if (!entityPtrClass || !entityPtrSize || !entityPtrGetEntity) return nullptr;
    std::vector<uint8_t> buf(entityPtrSize);
    il2cpp_field_get_value(hlp, helperEntityField, buf.data());
    if (entityPtrIsEmpty && RuntimeShapes::Scalar<unsigned char>(entityPtrIsEmpty, buf.data()) != 0) return nullptr;
    return FullResourceReload::Call(entityPtrGetEntity, buf.data());
  } catch (...) {
    return nullptr;
  }
}

std::string HelperEntityTypeName(void* hlp) {
  if (!hasEntityObjectType || !entityObjectType || !hlp) return {};
  if (void* ent = ResolveHelperEntity(hlp); ent != nullptr) {
    try {
      const auto objType = RuntimeShapes::Scalar<uint32_t>(entityObjectType, ent);
      if (auto it = objectTypeNames.find(objType); it != objectTypeNames.end()) return it->second;
      return std::to_string(objType);
    } catch (...) {}
  }
  return {};
}

std::string HelperRenderTypeName(void* hlp) {
  if (!helperType || !RuntimeShapes::Alive(hlp)) return "None";
  try {
    unsigned char force = 0;
    void* args[] = {&force};
    const auto type = RuntimeShapes::Scalar<uint32_t>(
        il2cpp_object_get_virtual_method(hlp, helperType), hlp, args);
    if (auto it = renderHelperTypeNames.find(type); it != renderHelperTypeNames.end()) return it->second;
    return std::to_string(type);
  } catch (...) {
    return "Unknown";
  }
}

bool IsAllowedCharacterOrNpcHelper(void* hlp) noexcept {
  if (!hlp || !RuntimeShapes::Alive(hlp)) return false;
  const auto rt = HelperRenderTypeName(hlp);
  if (rt != "Character" && rt != "Mix") return false;
  const auto et = HelperEntityTypeName(hlp);
  if (!et.empty() && et != "Character" && et != "Npc") return false;
  return true;
}

std::string InferEntityTypeFromText(const std::string& pathOrName) {
  if (pathOrName.empty()) return "Unknown";
  const auto low = EiemCharacterMods::LowerAscii(pathOrName);
  if (low.find("/enemies/") != std::string::npos || low.find("/enemy/") != std::string::npos ||
      low.find("eny_") != std::string::npos || low.find("enemy_") != std::string::npos)
    return "Enemy";
  if (low.find("npc_") != std::string::npos) return "Npc";
  if (low.find("chr_") != std::string::npos || !EiemCharacterMods::Character(pathOrName).empty())
    return "Character";
  return "Unknown";
}

// ---------- Material / Visibility Readback Primitives ----------

void* EnsureReadBlock() {
  if (!UnityApi::blockClass || !UnityApi::mpbCtor) return nullptr;
  if (!scratchReadBlock.Get()) {
    try {
      scratchReadBlock = UnityApi::NewPropertyBlock();
    } catch (...) {
      return nullptr;
    }
  }
  return scratchReadBlock.Get();
}

void* RendererSlot0Material(void* renderer) {
  if (!UnityApi::Alive(renderer)) return nullptr;
  if (UnityApi::rendererSharedMaterial) {
    try {
      auto mat = UnityApi::GetSharedMaterial(renderer);
      if (UnityApi::Alive(mat)) return mat;
    } catch (...) {}
  }
  try {
    auto materials = Ref::Make(FullResourceReload::Call(FullResourceReload::api.materials, renderer), false);
    if (!materials.Get()) return nullptr;
    for (auto m : FullResourceReload::ReferenceArray(materials.Get())) {
      if (UnityApi::Alive(m)) return m;
    }
  } catch (...) {}
  return nullptr;
}

double ReadRendererMaterialValue(void* renderer, EiemRendererQuery::MatKind kind,
                                 const std::string& prop, int comp) {
  if (!UnityApi::Alive(renderer) || comp < 0 || comp > 3) return 0.0;
  const int id = PropertyId(prop);
  if (!id) return 0.0;
  // 1. Check native per-renderer slot-0 MaterialPropertyBlock baseline (never EFF's own workBlock!)
  if (RendererCompositor::blockHooksEnabled && RendererCompositor::originalGetSlot) {
    if (void* blk = EnsureReadBlock()) {
      try {
        RendererCompositor::ReadNativeSlot0Block(renderer, blk);
        if (!UnityApi::BlockIsEmpty(blk)) {
          if (kind == EiemRendererQuery::MatKind::Float) {
            if (UnityApi::mpbHasFloatIcall && UnityApi::mpbGetFloatIcall && UnityApi::mpbHasFloatIcall(blk, id)) {
              const float v = UnityApi::mpbGetFloatIcall(blk, id);
              return std::isfinite(v) ? double(v) : 0.0;
            }
          } else {
            const bool hasVec = UnityApi::mpbHasVectorIcall && UnityApi::mpbHasVectorIcall(blk, id);
            if (hasVec) {
              UnityApi::Vec4Aligned vec{};
              if (kind == EiemRendererQuery::MatKind::Color && UnityApi::mpbGetColorIcall) {
                UnityApi::mpbGetColorIcall(blk, id, &vec);
                return std::isfinite(vec.v[comp]) ? double(vec.v[comp]) : 0.0;
              }
              if (UnityApi::mpbGetVectorIcall) {
                UnityApi::mpbGetVectorIcall(blk, id, &vec);
                return std::isfinite(vec.v[comp]) ? double(vec.v[comp]) : 0.0;
              }
            }
          }
        }
      } catch (...) {}
    }
  }
  // 2. Fallback to unwrapped base slot-0 Material value (never EFF's cloned Material!)
  void* mat = RendererCompositor::UnwrappedBaseMaterial(renderer, RendererSlot0Material(renderer));
  if (!UnityApi::Alive(mat)) return 0.0;
  try {
    if (kind == EiemRendererQuery::MatKind::Float) {
      if (UnityApi::matGetFloatIcall) {
        const float v = UnityApi::matGetFloatIcall(mat, id);
        return std::isfinite(v) ? double(v) : 0.0;
      }
      if (UnityApi::matGetFloat) {
        int key = id;
        void* args[] = {&key};
        const float v = UnityApi::Scalar<float>(UnityApi::matGetFloat, mat, args);
        return std::isfinite(v) ? double(v) : 0.0;
      }
      return 0.0;
    }
    if (kind == EiemRendererQuery::MatKind::Color) {
      if (UnityApi::matGetColorIcall) {
        UnityApi::Vec4Aligned c{};
        UnityApi::matGetColorIcall(mat, id, &c);
        return std::isfinite(c.v[comp]) ? double(c.v[comp]) : 0.0;
      }
      if (UnityApi::matGetColor) {
        int key = id;
        void* args[] = {&key};
        auto c = UnityApi::Scalar<std::array<float, 4>>(UnityApi::matGetColor, mat, args);
        return std::isfinite(c[comp]) ? double(c[comp]) : 0.0;
      }
    }
    if (UnityApi::matGetVectorIcall) {
      UnityApi::Vec4Aligned v{};
      UnityApi::matGetVectorIcall(mat, id, &v);
      return std::isfinite(v.v[comp]) ? double(v.v[comp]) : 0.0;
    }
    if (UnityApi::matGetVector) {
      int key = id;
      void* args[] = {&key};
      auto v = UnityApi::Scalar<std::array<float, 4>>(UnityApi::matGetVector, mat, args);
      return std::isfinite(v[comp]) ? double(v[comp]) : 0.0;
    }
  } catch (...) {}
  return 0.0;
}

bool ReadRendererVisibility(void* renderer, EiemRendererQuery::VisKind kind) {
  if (!UnityApi::Alive(renderer)) return false;
  if (kind == EiemRendererQuery::VisKind::IsVisible) {
    if (UnityApi::rendererIsVisibleIcall || UnityApi::rendererIsVisible) {
      try { return UnityApi::IsVisible(renderer); } catch (...) {}
    }
    return RendererCompositor::ReadHardwareEnabled(renderer);
  }
  if (kind == EiemRendererQuery::VisKind::Author) {
    auto bIt = RuntimeShapes::bound.find(renderer);
    if (bIt != RuntimeShapes::bound.end() && bIt->second.renderer.Get() == renderer)
      return bIt->second.authorVisible;
    return RendererCompositor::ReadHardwareEnabled(renderer);
  }
  if (kind == EiemRendererQuery::VisKind::Native) {
    return RendererCompositor::ReadNativeEnabled(renderer);
  }
  return RendererCompositor::ReadHardwareEnabled(renderer);
}

bool MaterialHasKeyword(void* mat, const std::string& keyword) {
  try { return UnityApi::MatIsKeywordEnabled(mat, keyword); }
  catch (...) { return false; }
}

bool ReadRendererKeyword(void* renderer, const std::string& keyword) {
  return MaterialHasKeyword(RendererSlot0Material(renderer), keyword);
}

double ReadRendererPerDrawChannel(void* renderer, EiemRendererQuery::PerDrawKind ch) {
  if (!RendererCompositor::readPerDraw || !UnityApi::Alive(renderer)) return 0.0;
  int shift = -1;
  switch (ch) {
    case EiemRendererQuery::PerDrawKind::Wetness: shift = wetShift; break;
    case EiemRendererQuery::PerDrawKind::Snow: shift = snowShift; break;
    case EiemRendererQuery::PerDrawKind::Rain: shift = rainShift; break;
    case EiemRendererQuery::PerDrawKind::WetLocal: shift = wetLocalShift; break;
  }
  if (shift < 0 || shift > 24) return 0.0;
  const uint32_t word = RendererCompositor::ReadNativePerDrawWord(renderer, 0xffu << shift);
  return double((word >> shift) & 0xffu) / 255.0;
}

void RefreshRendererRuleFlags() noexcept {
  if (activeGameStateMaskRev == RuntimeControls::rendererRulesRevision) return;
  uint16_t mask = 0;
  bool usesLayer = false;
  for (const auto& [owner, rule] : RuntimeControls::renderRules.rendererRules) {
    if (!rule) continue;
    if (rule->whereExpr) { mask |= rule->whereExpr->gameStateMask; usesLayer = usesLayer || rule->whereExpr->usesLayer; }
    if (rule->whenExpr) { mask |= rule->whenExpr->gameStateMask; usesLayer = usesLayer || rule->whenExpr->usesLayer; }
    if (rule->valueExpr) { mask |= rule->valueExpr->gameStateMask; usesLayer = usesLayer || rule->valueExpr->usesLayer; }
    for (const auto& act : rule->actions) if (act.valueExpr) { mask |= act.valueExpr->gameStateMask; usesLayer = usesLayer || act.valueExpr->usesLayer; }
  }
  activeGameStateMask = mask;
  anyRuleUsesLayer = usesLayer;
  activeGameStateMaskRev = RuntimeControls::rendererRulesRevision;
}

void SampleGameState(int frame, double dt, uint16_t extraMask = 0) noexcept {
  RefreshRendererRuleFlags();
  static uint16_t sampledFrameMask = 0;
  static uint16_t sampledManagedMask = 0;
  if (gameState.sampledFrame == frame && (extraMask & ~sampledFrameMask) == 0) return;
  if (gameState.sampledFrame != frame) {
    gameState.sampledFrame = frame;
    gameState.frame = frame;
    gameState.dt = dt;
    sampledFrameMask = 0;
  }
  const uint16_t mask = activeGameStateMask | extraMask;
  sampledFrameMask |= mask;
  const bool prevInCombat = gameState.inCombat;
  const bool prevInBoss = gameState.inBossFight;
  const bool prevInUi = gameState.inUi;
  const bool prevInCutscene = gameState.inCutscene;
  const bool prevRaining = gameState.raining;
  const bool prevSnowing = gameState.snowing;
  const long prevRainQ = std::lround(gameState.rainIntensity * 255.0);
  const long prevSnowQ = std::lround(gameState.snowIntensity * 255.0);
  constexpr uint16_t kInCombat = 1u << int(EiemRendererQuery::GameStateKind::InCombat);
  constexpr uint16_t kInBoss = 1u << int(EiemRendererQuery::GameStateKind::InBossFight);
  constexpr uint16_t kInUi = 1u << int(EiemRendererQuery::GameStateKind::InUi);
  constexpr uint16_t kInWorld = 1u << int(EiemRendererQuery::GameStateKind::InWorld);
  constexpr uint16_t kInCutscene = 1u << int(EiemRendererQuery::GameStateKind::InCutscene);
  constexpr uint16_t kRain = 1u << int(EiemRendererQuery::GameStateKind::WeatherRaining);
  constexpr uint16_t kRainI = 1u << int(EiemRendererQuery::GameStateKind::WeatherRainIntensity);
  constexpr uint16_t kSnow = 1u << int(EiemRendererQuery::GameStateKind::WeatherSnowing);
  constexpr uint16_t kSnowI = 1u << int(EiemRendererQuery::GameStateKind::WeatherSnowIntensity);
  if (mask & (kInCutscene | kInWorld)) gameState.inCutscene = RuntimeControls::storyOwnsAnimation;
  if (mask & (kInUi | kInWorld)) gameState.inUi = RuntimeStage::HasActiveUIModel();
  const uint16_t battleBits = mask & (kInCombat | kInBoss);
  const uint16_t waterBits = mask & (kRain | kRainI | kSnow | kSnowI);
  const uint16_t managedBits = battleBits | waterBits;
  static int lastManagedStateSampleFrame = -1000;
  static uint64_t lastManagedStateSampleRev = ~uint64_t(0);
  const bool windowExpired =
      lastManagedStateSampleRev != RuntimeControls::rendererRulesRevision ||
      frame < lastManagedStateSampleFrame ||
      (frame - lastManagedStateSampleFrame) >= 15;
  const uint16_t missingBits = windowExpired ? managedBits : uint16_t(managedBits & ~sampledManagedMask);
  const bool sampleBattle = (missingBits & (kInCombat | kInBoss)) != 0;
  const bool sampleWater = (missingBits & (kRain | kRainI | kSnow | kSnowI)) != 0;
  if ((sampleBattle || sampleWater) && FullResourceReload::api.world.field) {
    if (windowExpired) {
      lastManagedStateSampleFrame = frame;
      lastManagedStateSampleRev = RuntimeControls::rendererRulesRevision;
      sampledManagedMask = managedBits;
    } else {
      sampledManagedMask |= missingBits;
    }
    if (sampleBattle) {
      if (missingBits & kInCombat) gameState.inCombat = false;
      if (missingBits & kInBoss) gameState.inBossFight = false;
    }
    if (sampleWater) {
      if (missingBits & kRain) gameState.raining = false;
      if (missingBits & kRainI) gameState.rainIntensity = 0.0;
      if (missingBits & kSnow) gameState.snowing = false;
      if (missingBits & kSnowI) gameState.snowIntensity = 0.0;
    }
    try {
      void* world = FullResourceReload::api.world.field ? FullResourceReload::ReadManager(FullResourceReload::api.world) : nullptr;
      void* gameInst = nullptr;
      auto readRoot = [&](const FullResourceReload::ObjectField& f, bool onInst) -> void* {
        if (!f.field) return nullptr;
        if (f.isStatic) return FullResourceReload::ReadBoundObject(f, nullptr);
        if (onInst) {
          if (!gameInst && FullResourceReload::api.instance) gameInst = FullResourceReload::Call(FullResourceReload::api.instance);
          return gameInst ? FullResourceReload::ReadBoundObject(f, gameInst) : nullptr;
        }
        return world ? FullResourceReload::ReadBoundObject(f, world) : nullptr;
      };
      if (sampleBattle && worldBattleField.field) {
        void* battle = readRoot(worldBattleField, battleOnInstance);
        if (battle) {
          if ((missingBits & kInCombat) && battleInFight) gameState.inCombat = RuntimeShapes::Scalar<unsigned char>(battleInFight, battle) != 0;
          if ((missingBits & kInBoss) && battleInBossFight) gameState.inBossFight = RuntimeShapes::Scalar<unsigned char>(battleInBossFight, battle) != 0;
        }
      }
      if (sampleWater && worldWaterField.field) {
        void* water = readRoot(worldWaterField, waterOnInstance);
        if (water) {
          if ((missingBits & kRain) && waterRaining) gameState.raining = RuntimeShapes::Scalar<unsigned char>(waterRaining, water) != 0;
          if ((missingBits & kRainI) && waterRainIntensity) gameState.rainIntensity = double(RuntimeShapes::Scalar<float>(waterRainIntensity, water));
          if ((missingBits & kSnow) && waterSnowing) gameState.snowing = RuntimeShapes::Scalar<unsigned char>(waterSnowing, water) != 0;
          if ((missingBits & kSnowI) && waterSnowIntensity) gameState.snowIntensity = double(RuntimeShapes::Scalar<float>(waterSnowIntensity, water));
        }
      }
    } catch (...) {}
  }
  const long curRainQ = std::lround(gameState.rainIntensity * 255.0);
  const long curSnowQ = std::lround(gameState.snowIntensity * 255.0);
  if (gameState.inCombat != prevInCombat || gameState.inBossFight != prevInBoss ||
      gameState.inUi != prevInUi || gameState.inCutscene != prevInCutscene ||
      gameState.raining != prevRaining || gameState.snowing != prevSnowing ||
      curRainQ != prevRainQ || curSnowQ != prevSnowQ) {
    ++gameStateRevision;
  }
}

// ---------- Renderer Metadata Inspection ----------

void RefreshRendererMaterials(void* renderer, RendererMeta& meta) {
  meta.allShaders.clear();
  meta.baseShader.clear();
  meta.propCache.clear();
  meta.keywordCache.clear();
  meta.materialCount = 0;
  meta.lastSlot0Mat = {};
  if (!UnityApi::Alive(renderer)) return;
  try {
    auto materials = Ref::Make(FullResourceReload::Call(FullResourceReload::api.materials, renderer), false);
    if (!materials.Get()) return;
    auto arr = FullResourceReload::ReferenceArray(materials.Get());
    meta.materialCount = int(arr.size());
    for (auto mat : arr) {
      if (!UnityApi::Alive(mat)) continue;
      std::string unwrappedSh = RendererCompositor::UnwrappedBaseShaderName(renderer, mat);
      void* baseMat = RendererCompositor::UnwrappedBaseMaterial(renderer, mat);
      if (!meta.lastSlot0Mat.Get() && UnityApi::Alive(baseMat)) meta.lastSlot0Mat = Ref::Make(baseMat, true);
      std::string sh = !unwrappedSh.empty() ? std::move(unwrappedSh)
                                            : MaterialShaderName(UnityApi::Alive(baseMat) ? baseMat : mat);
      if (meta.baseShader.empty() && !sh.empty()) meta.baseShader = sh;
      if (!sh.empty()) meta.allShaders.push_back(std::move(sh));
    }
  } catch (...) {}
}

std::pair<bool, bool> QueryRendererHasProperty(void* renderer, RendererMeta& meta, const std::string& prop) {
  if (auto it = meta.propCache.find(prop); it != meta.propCache.end()) return it->second;
  bool anyHas = false, allHas = true;
  int validCount = 0;
  const int id = PropertyId(prop);
  if (id && UnityApi::Alive(renderer)) {
    try {
      auto materials = Ref::Make(FullResourceReload::Call(FullResourceReload::api.materials, renderer), false);
      if (materials.Get()) {
        for (auto mat : FullResourceReload::ReferenceArray(materials.Get())) {
          if (!UnityApi::Alive(mat)) continue;
          mat = RendererCompositor::UnwrappedBaseMaterial(renderer, mat);
          if (!UnityApi::Alive(mat)) continue;
          ++validCount;
          if (MaterialHasPropId(mat, id)) anyHas = true;
          else allHas = false;
        }
      }
    } catch (...) {}
  }
  if (validCount == 0) allHas = false;
  meta.propCache.emplace(prop, std::make_pair(anyHas, allHas));
  return {anyHas, allHas};
}

bool PopulateRendererModIdentity(void* renderer, RendererMeta& meta) {
  std::string nextPkg, nextPart, nextMat;
  auto bIt = RuntimeShapes::bound.find(renderer);
  if (bIt != RuntimeShapes::bound.end() && bIt->second.renderer.Get() == renderer) {
    if (const auto* spec = RuntimeShapes::SpecFor(bIt->second)) {
      nextPkg = spec->package;
      nextPart = spec->part;
      nextMat = spec->material;
    }
  }
  const bool changed = (meta.modPackage != nextPkg) || (meta.modPart != nextPart) || (meta.modMaterial != nextMat);
  meta.modPackage = std::move(nextPkg);
  meta.modPart = std::move(nextPart);
  meta.modMaterial = std::move(nextMat);
  return changed;
}

void PopulateRendererMeta(void* renderer, void* root, const RootMeta& rmeta, RendererMeta& meta) {
  meta.ref = Ref::Make(renderer, true);
  meta.root = root;
  meta.name = ObjectName(renderer);
  meta.path = !rmeta.path.empty() ? rmeta.path : meta.name;
  meta.shadowOnly = (UnityApi::ShadowMode(renderer) == 3);
  meta.layer = 0;
  meta.gameObject = {};
  if (UnityApi::componentGoIcall || UnityApi::componentGo) {
    try {
      void* go = UnityApi::ComponentGo(renderer);
      if (UnityApi::Alive(go)) {
        meta.gameObject = Ref::Make(go, true);
        if (anyRuleUsesLayer && (UnityApi::goGetLayerIcall || UnityApi::goGetLayer)) {
          meta.layer = UnityApi::goGetLayerIcall ? UnityApi::goGetLayerIcall(go)
                                                 : UnityApi::Scalar<int>(UnityApi::goGetLayer, go);
        }
      }
    } catch (...) {}
  }
  PopulateRendererModIdentity(renderer, meta);
  RefreshRendererMaterials(renderer, meta);
}

// ---------- EvalContext Bridge ----------

struct EvalUserData {
  void* renderer = nullptr;
  RendererMeta* meta = nullptr;
  const RootMeta* rootMeta = nullptr;
  const std::string* rulePackage = nullptr;
};

bool CbHasProperty(void* user, const std::string& prop) {
  auto* u = static_cast<EvalUserData*>(user);
  return u && u->meta && QueryRendererHasProperty(u->renderer, *u->meta, prop).first;
}
bool CbAllHasProperty(void* user, const std::string& prop) {
  auto* u = static_cast<EvalUserData*>(user);
  return u && u->meta && QueryRendererHasProperty(u->renderer, *u->meta, prop).second;
}
bool CbHasShader(void* user, const std::string& pattern) {
  auto* u = static_cast<EvalUserData*>(user);
  if (!u || !u->meta) return false;
  for (const auto& sh : u->meta->allShaders) {
    if (EiemRendererQuery::WildcardMatch(pattern, sh)) return true;
  }
  return false;
}
bool QueryRendererHasKeyword(void* renderer, RendererMeta& meta, const std::string& kw) {
  if (auto it = meta.keywordCache.find(kw); it != meta.keywordCache.end()) return it->second;
  void* mat = RendererCompositor::UnwrappedBaseMaterial(renderer);
  if (!UnityApi::Alive(mat)) mat = RendererSlot0Material(renderer);
  const bool has = MaterialHasKeyword(mat, kw);
  meta.keywordCache.emplace(kw, has);
  return has;
}
bool CbHasKeyword(void* user, const std::string& kw) {
  auto* u = static_cast<EvalUserData*>(user);
  return u && u->meta && QueryRendererHasKeyword(u->renderer, *u->meta, kw);
}
std::string CbSlotShader(void* user, int idx) {
  auto* u = static_cast<EvalUserData*>(user);
  if (!u || !u->meta || idx < 0 || size_t(idx) >= u->meta->allShaders.size()) return {};
  return u->meta->allShaders[size_t(idx)];
}
bool CbTargetVisible(void* user, EiemRendererQuery::VisKind kind) {
  auto* u = static_cast<EvalUserData*>(user);
  return u && ReadRendererVisibility(u->renderer, kind);
}
double CbReadTargetMaterial(void* user, EiemRendererQuery::MatKind kind, const std::string& prop, int comp) {
  auto* u = static_cast<EvalUserData*>(user);
  return u ? ReadRendererMaterialValue(u->renderer, kind, prop, comp) : 0.0;
}
double CbReadTargetPerDraw(void* user, EiemRendererQuery::PerDrawKind ch) {
  auto* u = static_cast<EvalUserData*>(user);
  return u ? ReadRendererPerDrawChannel(u->renderer, ch) : 0.0;
}
bool CbEntityMeshQuery(void* user, EiemRendererQuery::EntityMeshKind kind, const std::string& pat) {
  auto* u = static_cast<EvalUserData*>(user);
  if (!u || !u->rootMeta) return false;
  for (void* r : u->rootMeta->renderers) {
    auto it = rendererMetas.find(r);
    if (it == rendererMetas.end() || it->second.ref.Get() != r || !RuntimeShapes::Alive(r)) continue;
    if (!EiemRendererQuery::WildcardMatch(pat, it->second.name)) continue;
    if (kind == EiemRendererQuery::EntityMeshKind::Exists) return true;
    if (ReadRendererVisibility(r, EiemRendererQuery::VisKind::Effective)) return true;
  }
  return false;
}
double CbEntityMaterialQuery(void* user, EiemRendererQuery::MatKind kind, const std::string& pat,
                             const std::string& prop, int comp) {
  auto* u = static_cast<EvalUserData*>(user);
  if (!u || !u->rootMeta) return 0.0;
  for (void* r : u->rootMeta->renderers) {
    auto it = rendererMetas.find(r);
    if (it == rendererMetas.end() || it->second.ref.Get() != r || !RuntimeShapes::Alive(r)) continue;
    if (EiemRendererQuery::WildcardMatch(pat, it->second.name))
      return ReadRendererMaterialValue(r, kind, prop, comp);
  }
  return 0.0;
}
void* FindSiblingModRenderer(const EvalUserData& u, const std::string& refId, bool isPart) {
  if (!u.rulePackage) return nullptr;
  auto matchMeta = [&](const RendererMeta& m) {
    return m.modPackage == *u.rulePackage && (isPart ? m.modPart == refId : m.modMaterial == refId);
  };
  if (u.rootMeta) {
    for (void* r : u.rootMeta->renderers) {
      auto it = rendererMetas.find(r);
      if (it != rendererMetas.end() && it->second.ref.Get() == r && RuntimeShapes::Alive(r) && matchMeta(it->second))
        return r;
    }
  }
  for (const auto& [r, m] : rendererMetas) {
    if (m.ref.Get() == r && RuntimeShapes::Alive(r) && matchMeta(m)) return r;
  }
  return nullptr;
}
bool CbPartVisible(void* user, const std::string& partId, EiemRendererQuery::VisKind kind) {
  auto* u = static_cast<EvalUserData*>(user);
  if (!u) return false;
  void* r = FindSiblingModRenderer(*u, partId, true);
  return r && ReadRendererVisibility(r, kind);
}
double CbReadPartMaterial(void* user, const std::string& refId, bool isPart,
                          EiemRendererQuery::MatKind kind, const std::string& prop, int comp) {
  auto* u = static_cast<EvalUserData*>(user);
  if (!u) return 0.0;
  void* r = FindSiblingModRenderer(*u, refId, isPart);
  return r ? ReadRendererMaterialValue(r, kind, prop, comp) : 0.0;
}
double CbReadGameState(void*, EiemRendererQuery::GameStateKind kind) {
  using K = EiemRendererQuery::GameStateKind;
  switch (kind) {
    case K::InCombat: return gameState.inCombat ? 1.0 : 0.0;
    case K::InBossFight: return gameState.inBossFight ? 1.0 : 0.0;
    case K::InUi: return gameState.inUi ? 1.0 : 0.0;
    case K::InWorld: return (!gameState.inUi && !gameState.inCutscene) ? 1.0 : 0.0;
    case K::InCutscene: return gameState.inCutscene ? 1.0 : 0.0;
    case K::WeatherRaining: return gameState.raining ? 1.0 : 0.0;
    case K::WeatherRainIntensity: return gameState.rainIntensity;
    case K::WeatherSnowing: return gameState.snowing ? 1.0 : 0.0;
    case K::WeatherSnowIntensity: return gameState.snowIntensity;
    case K::Frame: return double(gameState.frame);
    case K::DeltaTime: return gameState.dt;
  }
  return 0.0;
}

double CbReadMouse(void*, EiemPointerInteract::MouseField field) {
  return RuntimePointer::ReadMouseField(field);
}

double CbReadInteract(void*, const std::string& handleName, EiemPointerInteract::InteractField field) {
  return RuntimePointer::ReadInteractField(handleName, field);
}

EiemRendererQuery::EvalContext MakeEvalContext(EvalUserData& u, const EiemVariables* vars) {
  EiemRendererQuery::EvalContext ctx;
  ctx.vars = vars;
  ctx.user = &u;
  if (u.meta) {
    ctx.name = &u.meta->name;
    ctx.path = &u.meta->path;
    ctx.shader = &u.meta->baseShader;
    ctx.layer = u.meta->layer;
    ctx.materialCount = u.meta->materialCount;
  }
  if (u.rootMeta) {
    ctx.source = &u.rootMeta->source;
    ctx.entityType = &u.rootMeta->entityType;
    ctx.entityCode = &u.rootMeta->entityCode;
    ctx.renderHelperType = &u.rootMeta->renderHelperType;
    ctx.isStageSpawn = u.rootMeta->isStageSpawn;
  }
  ctx.hasProperty = CbHasProperty;
  ctx.allHasProperty = CbAllHasProperty;
  ctx.hasShader = CbHasShader;
  ctx.hasKeyword = CbHasKeyword;
  ctx.slotShader = CbSlotShader;
  ctx.targetVisible = CbTargetVisible;
  ctx.readTargetMaterial = CbReadTargetMaterial;
  ctx.readTargetPerDraw = CbReadTargetPerDraw;
  ctx.entityMeshQuery = CbEntityMeshQuery;
  ctx.entityMaterialQuery = CbEntityMaterialQuery;
  ctx.partVisible = CbPartVisible;
  ctx.readPartMaterial = CbReadPartMaterial;
  ctx.readGameState = CbReadGameState;
  ctx.readMouse = CbReadMouse;
  ctx.readInteract = CbReadInteract;
  return ctx;
}

// ---------- Declarative Layer 1 Submission to RendererCompositor ----------

void UnregisterRendererRuleOwners(void* renderer, RendererMeta& meta) noexcept;

void ForgetSurfaceRenderer(void* r) noexcept {
  dynamicRenderers.erase(r);
  gameStateRenderers.erase(r);
  mouseRenderers.erase(r);
  interactRenderers.erase(r);
  materialsDirty.erase(r);
  pendingShaderRenderers.erase(r);
  if (auto it = rendererMetas.find(r); it != rendererMetas.end()) {
    UnregisterRendererRuleOwners(r, it->second);
    rendererMetas.erase(it);
  }
  candidates.erase(r);
  if (activeLayer1Renderers.erase(r)) RendererCompositor::ClearSurfaceLayer(r);
}

// A live NPC overlay changes selected renderers, not the lifetime of its root.
// Remove every cached occurrence (including fallback and helper roots) so a later
// root release cannot evict a newly rebound renderer via a stale membership.
void OverlayRenderersReleasing(const std::unordered_set<void*>& renderers) noexcept {
  if (renderers.empty() || !UnityApi::Main()) return;
  auto detach = [&](auto& index, auto get) {
    for (auto it = index.begin(); it != index.end();) {
      auto& list = it->second.renderers;
      const auto end = std::remove_if(list.begin(), list.end(), [&](const auto& item) {
        return renderers.count(get(item)) != 0;
      });
      if (end != list.end()) {
        list.erase(end, list.end());
        if (list.empty()) { it = index.erase(it); continue; }
      }
      ++it;
    }
  };
  detach(rootMetas, [](void* renderer) { return renderer; });
  detach(roots, [](const Ref& ref) { return ref.Get(); });
  for (void* renderer : renderers) ForgetSurfaceRenderer(renderer);
}

void OwnerReleasing(void* root) noexcept {
  if (!root || !UnityApi::Main()) return;
  if (rootMetas.empty() && rendererMetas.empty() && activeLayer1Renderers.empty() && roots.empty() && candidates.empty()) return;
  auto containsSafe = [&](void* child) noexcept -> bool {
    if (!child) return false;
    if (child == root) return true;
    if (UnityApi::IsDeadReleasingKey(root)) return false;
    try { return FullResourceReload::RootContains(root, child); } catch (...) { return false; }
  };
  std::vector<void*> toClean;
  for (auto it = rootMetas.begin(); it != rootMetas.end();) {
    void* liveRef = it->second.ref.Get();
    void* rGo = it->second.gameObjectRef.handle ? it->second.gameObjectRef.Get() : liveRef;
    if (it->first == root || liveRef != it->first || !UnityApi::Alive(liveRef) || !UnityApi::Alive(rGo) || containsSafe(rGo)) {
      toClean.insert(toClean.end(), it->second.renderers.begin(), it->second.renderers.end());
      it = rootMetas.erase(it);
    } else ++it;
  }
  for (auto it = rendererMetas.begin(); it != rendererMetas.end();) {
    if (it->second.root == root || !rootMetas.count(it->second.root) ||
        it->second.ref.Get() != it->first || !UnityApi::Alive(it->first)) {
      UnregisterRendererRuleOwners(it->first, it->second);
      toClean.push_back(it->first);
      it = rendererMetas.erase(it);
    } else ++it;
  }
  for (auto it = roots.begin(); it != roots.end();) {
    void* rGo = it->second.object.Get();
    if (it->first == root || !UnityApi::Alive(rGo) || containsSafe(rGo)) {
      for (const auto& rRef : it->second.renderers) {
        if (void* r = rRef.Get()) {
          candidates.erase(r);
          toClean.push_back(r);
        }
      }
      it = roots.erase(it);
    } else ++it;
  }
  for (void* r : toClean) ForgetSurfaceRenderer(r);
}

void RestoreAllOutputs() noexcept {
  RendererCompositor::ClearAllSurfaceLayers();
  activeLayer1Renderers.clear();
  candidates.clear();
  roots.clear();
  rootMetas.clear();
  rendererMetas.clear();
  dynamicRenderers.clear();
  gameStateRenderers.clear();
  mouseRenderers.clear();
  interactRenderers.clear();
  renderersByRuleOwner.clear();
  materialsDirty.clear();
  pendingShaderRenderers.clear();
  if (RuntimeControls::panel.stopping) {
    scratchReadBlock = {};
    RendererCompositor::scratchProbeBlock = {};
    knownShaders.clear();
    UnityApi::ClearCaches();
  }
  candidatePollCounter = 0;
  overlay = {};
  applied = 0;
  unifiedActive = false;
  globalScanActive = false;
  RendererCompositor::watchMaterialChanges.store(false, std::memory_order_relaxed);
}

struct DesiredVecState {
  uint8_t colorMask = 0;
  std::array<std::optional<float>, 4> comps;
};
struct DesiredRendererState {
  Patch perDraw{};
  std::map<int, float> floats;
  std::map<int, DesiredVecState> vecs;  // propId -> (per-component colorMask, comps)
  std::map<std::string, bool> keywords;
  std::string shader;
  std::optional<bool> visible;
  bool dynamicProps = false;
};

void ApplyDesiredToRenderer(void* renderer, const Ref&, const DesiredRendererState& desired) {
  RendererCompositor::SurfaceLayer l1;
  l1.dynamicProps = desired.dynamicProps;
  l1.perDraw = desired.perDraw;
  l1.visible = desired.visible;

  if (!desired.shader.empty() && UnityApi::matShaderSet) {
    l1.shaderName = desired.shader;
    Ref resolvedRef = ResolveShaderRefByName(desired.shader);
    if (UnityApi::Alive(resolvedRef.Get())) {
      l1.resolvedShader = std::move(resolvedRef);
      pendingShaderRenderers.erase(renderer);
    } else {
      pendingShaderRenderers.insert(renderer);
      lastKnownShadersRevision = knownShadersRevision;
    }
  } else {
    pendingShaderRenderers.erase(renderer);
  }

  l1.floats.reserve(desired.floats.size());
  for (const auto& [propId, val] : desired.floats) {
    l1.floats.emplace_back(propId, val);
  }
  l1.vecs.reserve(desired.vecs.size());
  for (const auto& [propId, entry] : desired.vecs) {
    EiemRender::VecPropOverride ov{};
    for (int c = 0; c < 4; ++c) {
      if (entry.comps[c].has_value()) {
        const uint8_t bit = uint8_t(1u << c);
        ov.mask |= bit;
        if (entry.colorMask & bit) ov.colorMask |= bit;
        ov.values[c] = *entry.comps[c];
      }
    }
    if (ov.mask) l1.vecs.emplace_back(propId, ov);
  }
  l1.keywords.reserve(desired.keywords.size());
  for (const auto& [kw, en] : desired.keywords) {
    l1.keywords.emplace_back(kw, en);
  }

  try {
    if (l1.Empty()) {
      if (activeLayer1Renderers.erase(renderer)) {
        RendererCompositor::ClearSurfaceLayer(renderer);
      }
    } else {
      activeLayer1Renderers.insert(renderer);
      RendererCompositor::SetSurfaceLayer(renderer, l1);
    }
  } catch (const std::exception& e) {
    Log("[RENDER-RULE-MAT-GAP] renderer=%p reason=%s", renderer, e.what());
    activeLayer1Renderers.erase(renderer);
    RendererCompositor::ClearSurfaceLayer(renderer);
  }
}

void HoistRuleOwnerVars(std::vector<const EiemVariables*>& out) noexcept {
  const auto& rules = RuntimeControls::renderRules.rendererRules;
  out.assign(rules.size(), nullptr);
  for (size_t i = 0; i < rules.size(); ++i) {
    const auto* owner = rules[i].owner;
    if (!owner) continue;
    try { out[i] = &RuntimeControls::EffectiveValues(owner->id); } catch (...) {}
  }
}

bool RuleIsPerFrameDynamic(const EiemControlRenderRules::RendererRule& rule) noexcept {
  constexpr uint16_t kPerFrameMask =
      (1u << int(EiemRendererQuery::GameStateKind::Frame)) |
      (1u << int(EiemRendererQuery::GameStateKind::DeltaTime));
  auto exprPerFrame = [&](const std::shared_ptr<const EiemRendererQuery::Expr>& e) noexcept {
    return e && (e->usesLiveTarget || (e->gameStateMask & kPerFrameMask) != 0);
  };
  if (exprPerFrame(rule.whereExpr) || exprPerFrame(rule.whenExpr) || exprPerFrame(rule.valueExpr)) return true;
  for (const auto& act : rule.actions) if (exprPerFrame(act.valueExpr)) return true;
  return false;
}

bool RuleIsGameStateDynamic(const EiemControlRenderRules::RendererRule& rule) noexcept {
  return !RuleIsPerFrameDynamic(rule) && rule.UsesGameState();
}

void UnregisterRendererRuleOwners(void* renderer, RendererMeta& meta) noexcept {
  for (const auto& ownerId : meta.matchedRuleOwners) {
    if (auto it = renderersByRuleOwner.find(ownerId); it != renderersByRuleOwner.end()) {
      it->second.erase(renderer);
      if (it->second.empty()) renderersByRuleOwner.erase(it);
    }
  }
  meta.matchedRuleOwners.clear();
}

void RebuildRendererRuleMatches(void* renderer, RendererMeta& meta, const RootMeta& rmeta,
                                const std::vector<const EiemVariables*>& hoistedVars) {
  UnregisterRendererRuleOwners(renderer, meta);
  meta.matchedRules.clear();
  meta.hasDynamicMatch = false;
  meta.hasGameStateMatch = false;
  meta.hasPointerMatch = false;
  meta.hasMouseMatch = false;
  meta.hasInteractMatch = false;
  meta.matchedRuleRev = RuntimeControls::rendererRulesRevision;
  const auto& rules = RuntimeControls::renderRules.rendererRules;
  for (size_t i = 0; i < rules.size(); ++i) {
    const auto& [owner, rule] = rules[i];
    if (!owner || !rule) continue;
    // Shadow-only proxies render depth only (no fragment shader); never clone materials, attach MPBs,
    // or write weather PerDraw onto shadow-only proxies (only allow explicit Visible rules).
    if (meta.shadowOnly && !rule->HasVisibleAction()) continue;
    if (!rule->global) {
      if (meta.modPackage != owner->id) continue;
      if (!rule->partId.empty() && meta.modPart != rule->partId) continue;
      if (rule->partId.empty() && !rule->materialId.empty() && meta.modMaterial != rule->materialId) continue;
    }
    const EiemVariables* vars = (i < hoistedVars.size()) ? hoistedVars[i] : nullptr;
    if (!vars) continue;
    bool structuralOk = true;
    try {
      // Evaluate non-dynamic whereExpr structurally even when it references $params!
      // ($params only change on user UI clicks, which trigger ruleValuesChanged -> rebuildMatches!)
      if (rule->whereExpr && !rule->whereExpr->usesDynamic) {
        EvalUserData u{renderer, &meta, &rmeta, &owner->id};
        const auto ctx = MakeEvalContext(u, vars);
        structuralOk = rule->whereExpr->EvalBool(ctx);
      } else if (!rule->whereExpr && rule->legacyCharacterDefault) {
        if (!QueryRendererHasProperty(renderer, meta, "_DisableRainEffectOnMaterial").first) {
          structuralOk = false;
        } else {
          for (const auto& sh : meta.allShaders) {
            if (IsLitShaderName(sh)) { structuralOk = false; break; }
          }
        }
      }
    } catch (...) {
      structuralOk = false;
    }
    if (!structuralOk) continue;
    meta.matchedRules.push_back(uint32_t(i));
    if (std::find(meta.matchedRuleOwners.begin(), meta.matchedRuleOwners.end(), owner->id) ==
        meta.matchedRuleOwners.end()) {
      meta.matchedRuleOwners.push_back(owner->id);
      renderersByRuleOwner[owner->id].insert(renderer);
    }
    if (RuleIsPerFrameDynamic(*rule)) meta.hasDynamicMatch = true;
    else {
      if (RuleIsGameStateDynamic(*rule)) meta.hasGameStateMatch = true;
      if (rule->UsesPointer()) {
        meta.hasPointerMatch = true;
        if (rule->UsesMouse()) meta.hasMouseMatch = true;
        if (rule->UsesInteract()) meta.hasInteractMatch = true;
      }
    }
  }
  if (meta.hasDynamicMatch) dynamicRenderers.insert(renderer);
  else dynamicRenderers.erase(renderer);
  if (meta.hasGameStateMatch) gameStateRenderers.insert(renderer);
  else gameStateRenderers.erase(renderer);
  if (meta.hasMouseMatch) mouseRenderers.insert(renderer);
  else mouseRenderers.erase(renderer);
  if (meta.hasInteractMatch) interactRenderers.insert(renderer);
  else interactRenderers.erase(renderer);
}

void EvaluateSingleRenderer(void* renderer, RendererMeta& meta, const RootMeta& rmeta,
                            const std::vector<const EiemVariables*>* hoistedVars = nullptr,
                            bool rebuildMatches = false) {
  static thread_local bool evaluating = false;
  if (evaluating) return;
  evaluating = true;
  struct Guard {
    bool& f;
    ~Guard() { f = false; }
  } guard{evaluating};

  std::vector<const EiemVariables*> localHoisted;
  if (!hoistedVars) {
    HoistRuleOwnerVars(localHoisted);
    hoistedVars = &localHoisted;
  }
  if (rebuildMatches || meta.matchedRuleRev != RuntimeControls::rendererRulesRevision) {
    RebuildRendererRuleMatches(renderer, meta, rmeta, *hoistedVars);
  }
  if (meta.matchedRules.empty()) {
    // Fast-path restore if this renderer previously had Layer 1 outputs but now matches 0 rules.
    if (activeLayer1Renderers.erase(renderer)) {
      RendererCompositor::ClearSurfaceLayer(renderer);
    }
    return;
  }

  static thread_local DesiredRendererState desired;
  desired.perDraw = {};
  desired.floats.clear();
  desired.vecs.clear();
  desired.keywords.clear();
  desired.shader.clear();
  desired.visible.reset();
  desired.dynamicProps = false;
  uint32_t claimedPerDrawMask = 0;
  static thread_local std::set<int> claimedFloats;
  static thread_local std::map<int, unsigned> claimedVecComps;
  static thread_local std::set<std::string> claimedKeywords;
  claimedFloats.clear();
  claimedVecComps.clear();
  claimedKeywords.clear();

  const auto& rules = RuntimeControls::renderRules.rendererRules;
  for (uint32_t ruleIdx : meta.matchedRules) {
    if (ruleIdx >= rules.size()) continue;
    const auto& [owner, rule] = rules[ruleIdx];
    if (!owner || !rule) continue;

    using AK = EiemControlRenderRules::RendererRule::ActionKind;
    using Act = EiemControlRenderRules::RendererRule::Action;
    const auto perDrawShiftFor = [&](AK k) noexcept -> int {
      if (k == AK::PerDrawWetness) return wetShift;
      if (k == AK::PerDrawSnow) return snowShift;
      if (k == AK::PerDrawRain) return rainShift;
      if (k == AK::PerDrawWetLocal) return wetLocalShift;
      return -1;
    };

    // Fast single-action priority short-circuit before evaluating where=/when=
    if (rule->actions.size() <= 1) {
      const AK k = rule->actions.empty() ? rule->action : rule->actions.front().kind;
      if (k == AK::PerDrawWetness || k == AK::PerDrawSnow || k == AK::PerDrawRain || k == AK::PerDrawWetLocal) {
        const int chShift = perDrawShiftFor(k);
        if (chShift < 0 || chShift > 24 || (claimedPerDrawMask & (0xffu << chShift))) continue;
      } else if (k == AK::MaterialShader) {
        if (!desired.shader.empty()) continue;
      } else if (k == AK::Visible) {
        if (desired.visible.has_value()) continue;
      }
    }

    const EiemVariables* vars = (ruleIdx < hoistedVars->size()) ? (*hoistedVars)[ruleIdx] : nullptr;
    if (!vars) continue;
    EvalUserData u{renderer, &meta, &rmeta, &owner->id};
    const auto ctx = MakeEvalContext(u, vars);

    try {
      // Non-dynamic whereExpr (including $params) already verified in RebuildRendererRuleMatches;
      // only re-evaluate truly dynamic whereExpr live here.
      if (rule->whereExpr && rule->whereExpr->usesDynamic) {
        if (!rule->whereExpr->EvalBool(ctx)) continue;
      }
      // 2. Dynamic activation condition (`when=`) — evaluated ONCE for all batched actions in this rule!
      if (rule->whenExpr && !rule->whenExpr->EvalBool(ctx)) continue;

      // 3. Apply 1..N batched actions (`do=`)
      auto applyAction = [&](const Act& act) {
        if (meta.shadowOnly && act.kind != AK::Visible) return;
        if (act.kind == AK::MaterialShader) {
          if (desired.shader.empty() && !act.stringValue.empty()) desired.shader = act.stringValue;
          return;
        }
        const int chShift = perDrawShiftFor(act.kind);
        if (act.IsPerDraw()) {
          if (chShift < 0 || chShift > 24 || (claimedPerDrawMask & (0xffu << chShift))) return;
        } else if (act.kind == AK::Visible) {
          if (desired.visible.has_value()) return;
        }
        const double rawVal = act.valueExpr ? act.valueExpr->EvalNumber(ctx) : 0.0;
        if (!std::isfinite(rawVal)) return;

        if (act.IsPerDraw()) {
          const double clamped = std::clamp(rawVal, 0.0, 1.0);
          const uint32_t byteVal = uint32_t(std::lround(clamped * 255.0)) & 0xffu;
          const uint32_t chMask = 0xffu << chShift;
          claimedPerDrawMask |= chMask;
          desired.perDraw.mask |= chMask;
          desired.perDraw.bits = (desired.perDraw.bits & ~chMask) | (byteVal << chShift);
        } else if (act.kind == AK::MaterialFloat) {
          const int id = PropertyId(act.property);
          if (id && claimedFloats.insert(id).second && std::abs(rawVal) <= FLT_MAX) {
            desired.floats[id] = float(rawVal);
            if (RuleIsPerFrameDynamic(*rule) || rule->UsesPointer()) desired.dynamicProps = true;
          }
        } else if (act.kind == AK::MaterialColorComp || act.kind == AK::MaterialVectorComp) {
          const int id = PropertyId(act.property);
          const unsigned bit = 1u << act.component;
          if (id && !(claimedVecComps[id] & bit) && std::abs(rawVal) <= FLT_MAX) {
            claimedVecComps[id] |= bit;
            auto& entry = desired.vecs[id];
            if (act.kind == AK::MaterialColorComp) entry.colorMask |= uint8_t(bit);
            else entry.colorMask &= uint8_t(~bit);
            entry.comps[act.component] = float(rawVal);
            if (RuleIsPerFrameDynamic(*rule) || rule->UsesPointer()) desired.dynamicProps = true;
          }
        } else if (act.kind == AK::MaterialKeyword) {
          if (claimedKeywords.insert(act.property).second) {
            desired.keywords[act.property] = (rawVal != 0.0);
          }
        } else if (act.kind == AK::Visible) {
          desired.visible = (rawVal != 0.0);
        }
      };

      if (!rule->actions.empty()) {
        for (const auto& act : rule->actions) applyAction(act);
      } else {
        Act single{rule->action, rule->property, rule->stringValue, rule->component, rule->valueExpr};
        applyAction(single);
      }
    } catch (const std::exception& err) {
      Log("[RENDER-RULE-GAP] mod=%s rule=%s reason=%s", owner->id.c_str(), rule->id.c_str(), err.what());
    }
  }

  ApplyDesiredToRenderer(renderer, meta.ref, desired);
}

bool CanGateGlobalScan(const EiemRendererQuery::Expr& when) noexcept {
  constexpr uint16_t kPerFrameMask =
      (1u << int(EiemRendererQuery::GameStateKind::Frame)) |
      (1u << int(EiemRendererQuery::GameStateKind::DeltaTime));
  return !when.usesTarget && !when.usesLiveTarget && !when.usesPointer &&
         (when.gameStateMask & kPerFrameMask) == 0;
}

bool GlobalWhenPackageDirty() noexcept {
  const auto& rules = RuntimeControls::renderRules;
  if (appliedDirtyPkgRevision == rules.dirtyRuleValuePkgRevision ||
      globalWhenParamOwnerPackages.empty()) return false;
  for (const auto& id : rules.dirtyRuleValuePackages) {
    if (globalWhenParamOwnerPackages.count(id)) return true;
  }
  return false;
}

bool AnyGlobalRulePotentiallyActive() noexcept {
  if (!RuntimeControls::renderRules.hasGlobalRendererRules) return false;
  // Short-circuit without hoisting unrelated mod-local variables on every spring tick.
  for (const auto& [owner, rule] : RuntimeControls::renderRules.rendererRules) {
    if (!owner || !rule || !rule->global) continue;
    const EiemVariables* vars = nullptr;
    try { vars = &RuntimeControls::EffectiveValues(owner->id); } catch (...) { continue; }
    if (rule->whenExpr && CanGateGlobalScan(*rule->whenExpr)) {
      EiemRendererQuery::EvalContext ctx;
      ctx.vars = vars;
      ctx.readGameState = CbReadGameState;
      try {
        if (!rule->whenExpr->EvalBool(ctx)) continue;
      } catch (...) {}
    }
    return true;
  }
  return false;
}

// Structural updates first: a local where= can newly match an unindexed renderer.
// A package may own both local where= rules and global value-only actions.
template<class Packages, class Visit>
void VisitDirtyRuleTargets(const Packages& dirtyPkgs, Visit&& visit) {
  for (const auto& id : dirtyPkgs) {
    if (!globalWhereParamOwnerPackages.count(id)) continue;
    for (const auto& [r, meta] : rendererMetas) visit(r, true);
    return;
  }
  for (const auto& id : dirtyPkgs) {
    if (!whereParamOwnerPackages.count(id)) continue;
    for (const auto& [r, meta] : rendererMetas) {
      if (meta.modPackage == id) visit(r, true);
    }
  }
  for (const auto& id : dirtyPkgs) {
    auto it = renderersByRuleOwner.find(id);
    if (it == renderersByRuleOwner.end()) continue;
    // Evaluation can change the rule-owner index. Never retain its iterators across it.
    std::vector<void*> targets(it->second.begin(), it->second.end());
    for (void* r : targets) visit(r, false);
  }
}

// ---------- Owner & Renderer Reconciliation (Unified Path) ----------

void ReconcileUnified(bool forceRescanExistingRoots, bool structuralRulesChanged, bool ruleValuesChanged,
                      bool scanGlobalOwners) {
  RefreshRendererRuleFlags();
  // Build helper lookup by root first so ALL owners (even liveParts / clones) get real ObjectType & RenderHelperType!
  std::unordered_map<void*, void*> helperByRoot;
  struct PendingOwner {
    Ref ref;
    std::string source;
    std::string path;
    std::string entityType;
    std::string entityCode;
    std::string renderHelperType;
    bool isStageSpawn = false;
  };
  std::unordered_map<void*, PendingOwner> nextOwners;
  std::vector<void*> orderedOwnerRoots;
  auto recordOwner = [&](void* root, PendingOwner&& po, bool overwrite = false) {
    if (overwrite) {
      auto [it, inserted] = nextOwners.insert_or_assign(root, std::move(po));
      if (inserted) orderedOwnerRoots.push_back(root);
    } else {
      auto [it, inserted] = nextOwners.emplace(root, std::move(po));
      if (inserted) orderedOwnerRoots.push_back(root);
    }
  };

  if (scanGlobalOwners) {
    helperByRoot.reserve(FullResourceReload::liveHelperModels.size() + 8);
    for (const auto& entry : FullResourceReload::liveHelperModels) {
      auto root = entry.second.root.Get();
      auto hlp = entry.second.helper.Get();
      if (root && hlp) helperByRoot.emplace(root, hlp);
    }
    nextOwners.reserve(rootMetas.size() + 16);
    orderedOwnerRoots.reserve(rootMetas.size() + 16);

  auto findPrevRoot = [&](void* root) noexcept -> const RootMeta* {
    auto it = rootMetas.find(root);
    return (it != rootMetas.end() && it->second.ref.Get() == root) ? &it->second : nullptr;
  };

  auto fillHelperInfo = [&](void* root, PendingOwner& po) {
    auto hIt = helperByRoot.find(root);
    void* hlp = (hIt != helperByRoot.end()) ? hIt->second : nullptr;
    // Reuse cached RenderHelperType & EntityType when root already exists with the exact same helper!
    if (const auto* prev = findPrevRoot(root);
        prev && prev->cachedHelperPtr == hlp && !prev->renderHelperType.empty()) {
      po.renderHelperType = prev->renderHelperType;
      if (po.entityType.empty()) po.entityType = prev->entityType;
      return;
    }
    if (hlp && RuntimeShapes::Alive(hlp)) {
      if (auto hmIt = FullResourceReload::liveHelperModels.find(hlp);
          hmIt != FullResourceReload::liveHelperModels.end() && hmIt->second.classified) {
        po.renderHelperType = hmIt->second.cachedRenderType;
        if (!hmIt->second.cachedEntityType.empty()) {
          po.entityType = hmIt->second.cachedEntityType;
        } else if (hmIt->second.cachedRenderType == "Character" || hmIt->second.cachedRenderType == "Mix") {
          auto et = HelperEntityTypeName(hlp);
          if (!et.empty()) {
            hmIt->second.cachedEntityType = et;
            po.entityType = std::move(et);
          }
        }
      } else {
        po.renderHelperType = HelperRenderTypeName(hlp);
        auto et = HelperEntityTypeName(hlp);
        if (!et.empty()) po.entityType = std::move(et);
      }
    } else if (po.renderHelperType.empty()) {
      po.renderHelperType = "None";
    }
    if (po.entityType.empty()) {
      po.entityType = InferEntityTypeFromText(!po.path.empty() ? po.path : ObjectName(root));
    }
  };

  auto isExcludedSurfacePath = [](const std::string& p) noexcept -> bool {
    if (p.empty()) return false;
    const auto low = EiemCharacterMods::LowerAscii(p);
    return low.find("/effects/") != std::string::npos ||
           low.find("/abilityentities/") != std::string::npos ||
           low.find("abilityentity_") != std::string::npos ||
           low.find("/fx/") != std::string::npos ||
           low.find("p_fx") != std::string::npos;
  };
  auto isExcludedEntityType = [](const std::string& et) noexcept -> bool {
    return et == "AbilityEntity" || et == "Projectile" ||
           et == "Interactive" || et == "FactoryRegion" || et == "SocialBuilding";
  };

  // Register UI preview models and Story/Cutscene actors BEFORE liveParts so a dual-registered
  // UI or timeline actor always keeps its authoritative "ui" / "timeline" source identity.
  for (const auto& entry : FullResourceReload::liveUIModels) {
    const auto& model = entry.second;
    if (auto root = model.root.Get(); root && model.loader.Get() && RuntimeShapes::Alive(root)) {
      PendingOwner po;
      po.ref = model.root;
      po.source = "ui";
      if (const auto* prev = findPrevRoot(root); prev && prev->source == "ui" && !prev->path.empty()) {
        po.path = prev->path;
        po.entityCode = prev->entityCode;
      } else {
        po.path = FullResourceReload::NormalizeAssetPath(model.path);
        po.entityCode = EiemCharacterMods::Character(po.path);
      }
      if (isExcludedSurfacePath(po.path)) continue;
      fillHelperInfo(root, po);
      recordOwner(root, std::move(po));
    }
  }
  {
    std::vector<void*> storyAnimators;
    RuntimeStory::CollectLiveStoryAnimators(storyAnimators);
    for (void* anim : storyAnimators) {
      if (!RuntimeShapes::Alive(anim) || !FullResourceReload::api.componentGo) continue;
      void* root = nullptr;
      try { root = FullResourceReload::Call(FullResourceReload::api.componentGo, anim); } catch (...) {}
      if (!root || nextOwners.count(root) || !RuntimeShapes::Alive(root)) continue;
      PendingOwner po;
      const auto* prev = findPrevRoot(root);
      po.ref = prev ? prev->ref : Ref::Make(root, true);
      po.source = "timeline";
      po.entityCode = (prev && !prev->entityCode.empty()) ? prev->entityCode : ObjectName(root);
      fillHelperInfo(root, po);
      recordOwner(root, std::move(po));
    }
  }
  for (const auto& entry : FullResourceReload::liveParts) {
    const auto& part = entry.second;
    if (auto root = part.root.Get(); root && part.part.Get() && RuntimeShapes::Alive(root)) {
      PendingOwner po;
      po.ref = part.root;
      po.source = "part";
      if (const auto* prev = findPrevRoot(root); prev && prev->source == "part" && !prev->path.empty()) {
        po.path = prev->path;
        po.entityCode = prev->entityCode;
      } else {
        po.path = FullResourceReload::NormalizeAssetPath(part.path);
        po.entityCode = EiemCharacterMods::Character(po.path);
      }
      if (isExcludedSurfacePath(po.path)) continue;
      fillHelperInfo(root, po);
      if (isExcludedEntityType(po.entityType)) continue;
      recordOwner(root, std::move(po));
    }
  }
  for (const auto& entry : FullResourceReload::liveControlledClones) {
    const auto& clone = entry.second;
    if (auto root = clone.root.Get(); root && RuntimeShapes::Alive(root)) {
      PendingOwner po;
      po.ref = clone.root;
      po.source = "clone";
      if (const auto* prev = findPrevRoot(root); prev && prev->source == "clone" && !prev->path.empty()) {
        po.path = prev->path;
        po.entityCode = prev->entityCode;
      } else {
        po.path = FullResourceReload::NormalizeAssetPath(clone.path);
        po.entityCode = EiemCharacterMods::Character(po.path);
      }
      if (isExcludedSurfacePath(po.path)) continue;
      fillHelperInfo(root, po);
      if (isExcludedEntityType(po.entityType)) continue;
      recordOwner(root, std::move(po));
    }
  }
  for (const auto& entry : FullResourceReload::liveMaterialClones) {
    const auto& clone = entry.second;
    if (auto root = clone.root.Get(); root && RuntimeShapes::Alive(root)) {
      PendingOwner po;
      po.ref = clone.root;
      po.source = "clone";
      if (const auto* prev = findPrevRoot(root); prev && prev->source == "clone" && !prev->path.empty()) {
        po.path = prev->path;
        po.entityCode = prev->entityCode;
      } else {
        po.path = FullResourceReload::NormalizeAssetPath(clone.path);
        po.entityCode = EiemCharacterMods::Character(po.path);
      }
      if (isExcludedSurfacePath(po.path)) continue;
      fillHelperInfo(root, po);
      if (isExcludedEntityType(po.entityType)) continue;
      recordOwner(root, std::move(po));
    }
  }
  // Active RuntimeStage actors (both spawned game:* / author:* AND borrowed squad actors)
  std::unordered_map<void*, RuntimeStage::StageSurfaceRoot> stageRoots;
  RuntimeStage::CollectSurfaceRoots(stageRoots);
  for (auto& [root, sr] : stageRoots) {
    if (!RuntimeShapes::Alive(root)) continue;
    auto existing = nextOwners.find(root);
    if (existing != nextOwners.end() && !sr.isStageSpawn) continue;
    PendingOwner po;
    po.ref = sr.root;
    po.source = sr.source;
    po.entityType = sr.entityType;
    po.entityCode = sr.entityCode;
    po.isStageSpawn = sr.isStageSpawn;
    fillHelperInfo(root, po);
    recordOwner(root, std::move(po), true);
  }
  // Live EntityRenderHelper models: strictly gate to Character / Mix render helpers
  // (excludes Lit props, Unknown/VFX helpers, AbilityEntity, Projectile, Interactive, FactoryRegion)
  // so vanilla characters & NPCs still work cleanly while zero non-character/VFX renderers enter!
  for (const auto& entry : FullResourceReload::liveHelperModels) {
    const auto& model = entry.second;
    if (model.classified && !model.IsSurfaceCandidate()) continue;
    auto root = model.root.Get();
    auto hlp = model.helper.Get();
    if (!root || nextOwners.count(root) || !RuntimeShapes::Alive(root) || !RuntimeShapes::Alive(hlp)) continue;
    if (!model.classified) {
      model.cachedRenderType = HelperRenderTypeName(hlp);
      model.cachedEntityType = HelperEntityTypeName(hlp);
      model.classified = true;
      if (!model.IsSurfaceCandidate()) continue;
    }
    PendingOwner po;
    po.ref = model.root;
    po.source = "helper";
    if (const auto* prev = findPrevRoot(root); prev && !prev->entityCode.empty()) po.entityCode = prev->entityCode;
    else po.entityCode = ObjectName(root);
    po.renderHelperType = model.cachedRenderType;
    if (!model.cachedEntityType.empty()) po.entityType = model.cachedEntityType;
    else po.entityType = InferEntityTypeFromText(po.entityCode);
    if (po.renderHelperType != "Character" && po.renderHelperType != "Mix") continue;
    if (isExcludedEntityType(po.entityType) || isExcludedSurfacePath(po.entityCode)) continue;
    recordOwner(root, std::move(po));
  }
  // Live CharInteractPerform temporary actors (interactive NPC / operator performances)
  for (const auto& entry : RuntimeGlobalCloth::performance) {
    const auto& src = entry.second;
    auto root = src.root.Get();
    if (!root || nextOwners.count(root) || !RuntimeShapes::Alive(root)) continue;
    PendingOwner po;
    po.ref = src.root;
    po.source = "performance";
    if (const auto* prev = findPrevRoot(root); prev && prev->source == "performance") {
      po.path = prev->path;
      po.entityCode = prev->entityCode;
    } else {
      po.path = FullResourceReload::NormalizeAssetPath(src.path);
      po.entityCode = EiemCharacterMods::Character(po.path);
      if (po.entityCode.empty()) po.entityCode = ObjectName(root);
    }
    fillHelperInfo(root, po);
    recordOwner(root, std::move(po));
  }
  } // if (scanGlobalOwners)

  // Incremental RootMeta & RendererMeta update:
  // Iterate in deterministic source priority order (part/ui/clone/stage before helper/timeline/performance)
  // so child helper roots never shadow a UI or Part parent root's source identity.
  std::unordered_set<void*> aliveRenderers;
  aliveRenderers.reserve(rendererMetas.size() + 64);
  std::unordered_set<void*> changedRenderers;
  const bool needFullEval = structuralRulesChanged || ruleValuesChanged;
  // A global slider event re-evaluates values, but does not necessarily rebuild
  // cached matches. Retain identity changes even on those full-value frames.
  const bool rebuildAll = structuralRulesChanged || (ruleValuesChanged && anyWhereHasParams);

  for (void* root : orderedOwnerRoots) {
    auto ownerIt = nextOwners.find(root);
    if (ownerIt == nextOwners.end()) continue;
    auto& po = ownerIt->second;
    auto existingIt = rootMetas.find(root);
    const bool existed = (existingIt != rootMetas.end() && existingIt->second.ref.Get() == root);
    auto& rm = existed ? existingIt->second : rootMetas[root];
    if (!existed) UnityApi::MarkEngagedObject(root);
    const bool rootMetaChanged = !existed ||
        rm.source != po.source ||
        rm.entityType != po.entityType ||
        rm.entityCode != po.entityCode ||
        rm.renderHelperType != po.renderHelperType ||
        rm.isStageSpawn != po.isStageSpawn;
    rm.ref = po.ref;
    rm.source = std::move(po.source);
    rm.path = std::move(po.path);
    rm.entityType = std::move(po.entityType);
    rm.entityCode = std::move(po.entityCode);
    rm.renderHelperType = std::move(po.renderHelperType);
    auto hItCache = helperByRoot.find(root);
    rm.cachedHelperPtr = (hItCache != helperByRoot.end()) ? hItCache->second : nullptr;
    rm.isStageSpawn = po.isStageSpawn;

    bool canReuseRenderers = existed && !forceRescanExistingRoots && !rm.renderers.empty();
    if (canReuseRenderers) {
      for (void* r : rm.renderers) {
        auto mIt = rendererMetas.find(r);
        if (mIt == rendererMetas.end() || mIt->second.ref.Get() != r || !UnityApi::Alive(r)) {
          canReuseRenderers = false;
          break;
        }
      }
    }

    if (canReuseRenderers) {
      for (void* r : rm.renderers) {
        if (!aliveRenderers.insert(r).second) continue;
        auto mIt = rendererMetas.find(r);
        if (mIt == rendererMetas.end()) continue;
        mIt->second.root = root;
        bool touched = rootMetaChanged;
        if (anyRuleUsesLayer && (UnityApi::goGetLayerIcall || UnityApi::goGetLayer)) {
          try {
            void* go = mIt->second.gameObject.Get();
            if (!UnityApi::Alive(go) && (UnityApi::componentGoIcall || UnityApi::componentGo)) {
              go = UnityApi::ComponentGo(r);
              if (UnityApi::Alive(go)) mIt->second.gameObject = Ref::Make(go, true);
            }
            if (UnityApi::Alive(go)) {
              const int curLayer = UnityApi::goGetLayerIcall ? UnityApi::goGetLayerIcall(go)
                                                             : UnityApi::Scalar<int>(UnityApi::goGetLayer, go);
              if (mIt->second.layer != curLayer) {
                mIt->second.layer = curLayer;
                touched = true;
              }
            }
          } catch (...) {}
        }
        if (materialsDirty.count(r) &&
            !RendererCompositor::HasExternalMaterialOverride(r) &&
            !RendererCompositor::IsGameReplacingSlot0(r)) {
          RefreshRendererMaterials(r, mIt->second);
          touched = true;
        }
        if (RuntimeControls::renderRules.hasModLocalRendererRules && PopulateRendererModIdentity(r, mIt->second))
          touched = true;
        if (touched && !rebuildAll) changedRenderers.insert(r);
      }
      continue;
    }

    rm.renderers.clear();
    FullResourceReload::ForEachRenderer(root, [&](void* r) {
      if (!RuntimeShapes::RendererKind(r)) return;
      if (aliveRenderers.count(r)) {
        if (auto mIt = rendererMetas.find(r); mIt != rendererMetas.end()) {
          if (auto existingRm = rootMetas.find(mIt->second.root); existingRm != rootMetas.end()) {
            bool upgraded = false;
            if (existingRm->second.renderHelperType == "None" && rm.renderHelperType != "None") {
              existingRm->second.renderHelperType = rm.renderHelperType;
              upgraded = true;
            }
            if (existingRm->second.entityType == "Unknown" && !rm.entityType.empty() && rm.entityType != "Unknown") {
              existingRm->second.entityType = rm.entityType;
              upgraded = true;
            }
            if (upgraded && !rebuildAll) changedRenderers.insert(r);
          }
        }
        return;
      }
      rm.renderers.push_back(r);
      aliveRenderers.insert(r);
      auto mIt = rendererMetas.find(r);
      if (mIt == rendererMetas.end() || mIt->second.ref.Get() != r) {
        PopulateRendererMeta(r, root, rm, rendererMetas[r]);
        if (!rebuildAll) changedRenderers.insert(r);
      } else {
        mIt->second.root = root;
        bool touched = rootMetaChanged;
        if (anyRuleUsesLayer && (UnityApi::goGetLayerIcall || UnityApi::goGetLayer)) {
          try {
            void* go = mIt->second.gameObject.Get();
            if (!UnityApi::Alive(go) && (UnityApi::componentGoIcall || UnityApi::componentGo)) {
              go = UnityApi::ComponentGo(r);
              if (UnityApi::Alive(go)) mIt->second.gameObject = Ref::Make(go, true);
            }
            if (UnityApi::Alive(go)) {
              const int curLayer = UnityApi::goGetLayerIcall ? UnityApi::goGetLayerIcall(go)
                                                             : UnityApi::Scalar<int>(UnityApi::goGetLayer, go);
              if (mIt->second.layer != curLayer) {
                mIt->second.layer = curLayer;
                touched = true;
              }
            }
          } catch (...) {}
        }
        if (materialsDirty.count(r) &&
            !RendererCompositor::HasExternalMaterialOverride(r) &&
            !RendererCompositor::IsGameReplacingSlot0(r)) {
          RefreshRendererMaterials(r, mIt->second);
          touched = true;
        }
        if (RuntimeControls::renderRules.hasModLocalRendererRules && PopulateRendererModIdentity(r, mIt->second))
          touched = true;
        if (touched && !rebuildAll) changedRenderers.insert(r);
      }
    });
  }

  // Also ensure mod-local rule targets in RuntimeShapes::bound are always tracked even if their root isn't in nextOwners
  if (RuntimeControls::renderRules.hasModLocalRendererRules) {
    for (auto& [r, binding] : RuntimeShapes::bound) {
      if (binding.renderer.Get() != r || !RuntimeShapes::Alive(r)) continue;
      if (aliveRenderers.count(r)) continue;
      const auto* spec = RuntimeShapes::SpecFor(binding);
      if (!spec || !RuntimeControls::renderRules.rendererRuleOwners.count(spec->package)) continue;
      auto& rm = rootMetas[r];
      if (rm.ref.Get() != r) {
        rm.ref = binding.renderer;
        rm.gameObjectRef = {};
        if (UnityApi::componentGo) {
          try {
            if (void* rGo = UnityApi::Call(UnityApi::componentGo, r); UnityApi::Alive(rGo)) {
              rm.gameObjectRef = Ref::Make(rGo, true);
            }
          } catch (...) {}
        }
        rm.source = "mod";
        rm.entityType = "ModPart";
        rm.entityCode = spec->package;
        rm.renderHelperType = "None";
        rm.renderers = {r};
        UnityApi::MarkEngagedComponent(r);
      }
      if (auto mIt = rendererMetas.find(r); mIt == rendererMetas.end() || mIt->second.ref.Get() != r) {
        PopulateRendererMeta(r, r, rm, rendererMetas[r]);
        if (!rebuildAll) changedRenderers.insert(r);
      } else {
        if (mIt->second.root != r) {
          mIt->second.root = r;
          if (!rebuildAll) changedRenderers.insert(r);
        }
        if (PopulateRendererModIdentity(r, mIt->second) && !rebuildAll) changedRenderers.insert(r);
        if (materialsDirty.count(r) &&
            !RendererCompositor::HasExternalMaterialOverride(r) &&
            !RendererCompositor::IsGameReplacingSlot0(r)) {
          RefreshRendererMaterials(r, mIt->second);
          if (!rebuildAll) changedRenderers.insert(r);
        }
      }
      aliveRenderers.insert(r);
    }
  }

  // Prune retired roots, metas, and cleanly restore retired outputs
  for (auto it = rootMetas.begin(); it != rootMetas.end();) {
    if (!nextOwners.count(it->first) &&
        !(it->second.source == "mod" && aliveRenderers.count(it->first)))
      it = rootMetas.erase(it);
    else
      ++it;
  }
  for (auto it = rendererMetas.begin(); it != rendererMetas.end();) {
    if (!aliveRenderers.count(it->first)) {
      dynamicRenderers.erase(it->first);
      gameStateRenderers.erase(it->first);
      mouseRenderers.erase(it->first);
      interactRenderers.erase(it->first);
      UnregisterRendererRuleOwners(it->first, it->second);
      pendingShaderRenderers.erase(it->first);
      it = rendererMetas.erase(it);
    } else ++it;
  }
  for (auto it = activeLayer1Renderers.begin(); it != activeLayer1Renderers.end();) {
    if (aliveRenderers.count(*it)) { ++it; continue; }
    RendererCompositor::ClearSurfaceLayer(*it);
    it = activeLayer1Renderers.erase(it);
  }
  materialsDirty.clear();

  // A spawn can coincide with a spring tick, game-state edge or pointer event.
  // Merge indexed value targets with changed owners before consuming their revisions.
  std::unordered_set<void*> valueTargets;
  if (!needFullEval) {
    auto include = [&](const auto& targets) { valueTargets.insert(targets.begin(), targets.end()); };
    if (appliedGameStateRevision != gameStateRevision) include(gameStateRenderers);
    if (appliedMouseRevision != RuntimePointer::MouseRevision()) include(mouseRenderers);
    if (appliedInteractRevision != RuntimePointer::InteractRevision()) include(interactRenderers);
    include(dynamicRenderers);
    const auto& rules = RuntimeControls::renderRules;
    if (appliedDirtyPkgRevision != rules.dirtyRuleValuePkgRevision) {
      VisitDirtyRuleTargets(rules.dirtyRuleValuePackages, [&](void* r, bool rebuild) {
        (rebuild ? changedRenderers : valueTargets).insert(r);
      });
    }
  }

  // Evaluate rules: full pass only on structural/value rule changes; incremental pass on spawns!
  std::vector<const EiemVariables*> hoistedVars;
  if (needFullEval) {
    HoistRuleOwnerVars(hoistedVars);
    for (auto& [r, meta] : rendererMetas) {
      if (meta.ref.Get() != r || !RuntimeShapes::Alive(r)) continue;
      auto rIt = rootMetas.find(meta.root);
      if (rIt == rootMetas.end()) continue;
      EvaluateSingleRenderer(r, meta, rIt->second, &hoistedVars, rebuildAll || changedRenderers.count(r));
    }
  } else if (!changedRenderers.empty() || !valueTargets.empty()) {
    HoistRuleOwnerVars(hoistedVars);
    auto evaluate = [&](void* r, bool rebuild) {
      auto mIt = rendererMetas.find(r);
      if (mIt == rendererMetas.end() || mIt->second.ref.Get() != r || !RuntimeShapes::Alive(r)) return;
      auto rIt = rootMetas.find(mIt->second.root);
      if (rIt == rootMetas.end()) return;
      EvaluateSingleRenderer(r, mIt->second, rIt->second, &hoistedVars, rebuild);
    };
    for (void* r : changedRenderers) evaluate(r, true);
    for (void* r : valueTargets) if (!changedRenderers.count(r)) evaluate(r, false);
  }
}

// ---------- Legacy characterSurface Path (Smoke-Test & Direct Bitmask Compatibility) ----------

void BindLegacy(void* renderer, Patch patch) {
  RendererCompositor::SurfaceLayer l1;
  l1.perDraw = patch;
  RendererCompositor::SetSurfaceLayer(renderer, l1);
  if (patch.mask) activeLayer1Renderers.insert(renderer);
  else activeLayer1Renderers.erase(renderer);
}

void ReconcileLegacy(Patch patch) {
  std::unordered_map<void*, Ref> owners;
  for (const auto& entry : FullResourceReload::liveParts) {
    const auto& part = entry.second;
    if (auto root = part.root.Get(); root && part.part.Get() && IsCharacter(part.path))
      owners.emplace(root, part.root);
  }
  for (const auto& entry : FullResourceReload::liveUIModels) {
    const auto& model = entry.second;
    if (auto root = model.root.Get(); root && model.loader.Get() && IsCharacter(model.path))
      owners.emplace(root, model.root);
  }
  for (const auto& entry : FullResourceReload::liveControlledClones) {
    const auto& clone = entry.second;
    if (auto root = clone.root.Get(); root && IsCharacter(clone.path))
      owners.emplace(root, clone.root);
  }
  for (const auto& entry : FullResourceReload::liveMaterialClones) {
    const auto& clone = entry.second;
    if (auto root = clone.root.Get(); root && IsCharacter(clone.path))
      owners.emplace(root, clone.root);
  }
  std::unordered_map<void*, RuntimeStage::StageSurfaceRoot> stageRoots;
  RuntimeStage::CollectSurfaceRoots(stageRoots);
  for (const auto& [root, sr] : stageRoots) owners.emplace(root, sr.root);
  for (const auto& entry : FullResourceReload::liveHelperModels) {
    const auto& model = entry.second;
    if (model.classified && model.cachedRenderType != "Character" && model.cachedRenderType != "Mix") continue;
    auto root = model.root.Get(), hlp = model.helper.Get();
    if (!root || owners.count(root) || !UnityApi::Alive(hlp)) continue;
    if (model.classified && (model.cachedRenderType == "Character" || model.cachedRenderType == "Mix")) {
      owners.emplace(root, model.root);
      continue;
    }
    unsigned char force = 0;
    void* args[] = {&force};
    const auto type = UnityApi::Scalar<uint32_t>(
        il2cpp_object_get_virtual_method(hlp, helperType), hlp, args);
    if (type == characterType || type == mixedType) owners.emplace(root, model.root);
  }

  std::unordered_map<void*, Ref> next;
  for (const auto& [root, ref] : owners) {
    if (!UnityApi::Alive(root)) continue;
    Root owner{ref, {}};
    for (const auto& renderer : FullResourceReload::Components(root)) {
      auto object = renderer.Get();
      if (UnityApi::Alive(object) && RuntimeShapes::RendererKind(object))
        owner.renderers.push_back(Ref::Make(object, true));
    }
    auto found = roots.insert_or_assign(root, std::move(owner)).first;
    UnityApi::MarkEngagedObject(root);
    for (const auto& renderer : found->second.renderers)
      if (auto object = renderer.Get()) next.emplace(object, renderer);
  }
  for (auto it = roots.begin(); it != roots.end();)
    if (!owners.count(it->first)) it = roots.erase(it);
    else ++it;
  for (auto it = activeLayer1Renderers.begin(); it != activeLayer1Renderers.end();) {
    if (next.count(*it)) { ++it; continue; }
    RendererCompositor::ClearSurfaceLayer(*it);
    it = activeLayer1Renderers.erase(it);
  }
  for (auto& [renderer, reference] : next) {
    if (activeLayer1Renderers.count(renderer) || !UnityApi::Alive(renderer) || !SupportsSurface(renderer)) continue;
    BindLegacy(renderer, patch);
  }
  candidates = std::move(next);
}

void OnMaterialsChanged(void* renderer) noexcept {
  if (!UnityApi::OnMainThreadFast()) return;
  if (unifiedActive) {
    if (auto mIt = rendererMetas.find(renderer); mIt != rendererMetas.end() && mIt->second.ref.Get() == renderer) {
      materialsDirty.insert(renderer);
    }
    return;
  }
  if (!overlay.mask) return;
  const auto candidate = candidates.find(renderer);
  if (candidate == candidates.end() || candidate->second.Get() != renderer) return;
  try {
    const bool hasActive = activeLayer1Renderers.count(renderer) != 0;
    if (SupportsSurface(renderer)) {
      if (!hasActive) BindLegacy(renderer, overlay);
    } else if (hasActive) {
      activeLayer1Renderers.erase(renderer);
      RendererCompositor::ClearSurfaceLayer(renderer);
    }
  } catch (const std::exception& error) {
    Log("[LUA-CHARACTER-SURFACE-GAP] material=%s", error.what());
  }
}

void OnBaseMaterialChanged(void* renderer, void*) noexcept {
  if (!UnityApi::OnMainThreadFast() || !unifiedActive) return;
  if (auto mIt = rendererMetas.find(renderer); mIt != rendererMetas.end() && mIt->second.ref.Get() == renderer) {
    materialsDirty.insert(renderer);
  }
}

int ChannelShift(int channel, int bias) {
  Require(channel >= bias && bias >= 0, "character environment channel is below the packing bias");
  const auto shift = channel - bias;
  Require(shift <= 24 && shift % 8 == 0, "character environment channel is outside the packed value");
  return shift;
}

void Frame(int frame, double dt) noexcept {
  if (!RendererCompositor::perDrawHooksEnabled) return;
  const bool hasUnifiedRules = !RuntimeControls::renderRules.rendererRules.empty();
  const bool rulesAllowed = active.load(std::memory_order_relaxed) &&
                            !RuntimeControls::panel.modsHidden &&
                            !RuntimeControls::panel.stopping;

  // ---------- Unified Renderer Rules Path ----------
  if (hasUnifiedRules) {
    if (!rulesAllowed) {
      if (unifiedActive || !activeLayer1Renderers.empty()) {
        RestoreAllOutputs();
      }
      return;
    }
    // Defer all global/surface scans and rule evaluations while the game is mid-loading-screen!
    if (RuntimeControls::nativeSceneLoading) return;
    const bool prevUsesLayer = anyRuleUsesLayer;
    RefreshRendererRuleFlags();
    const bool layerNeedActivated = (!prevUsesLayer && anyRuleUsesLayer);
    if (RuntimeControls::renderRules.hasGameStateRendererRules) SampleGameState(frame, dt);
    const bool structuralRulesChanged = appliedRuleRevision != RuntimeControls::rendererRulesRevision || layerNeedActivated;
    const bool ruleValuesChanged = appliedRuleValuesRevision != RuntimeControls::rendererRuleValuesRevision;
    const bool gameStateChanged = appliedGameStateRevision != gameStateRevision;
    // A disabled global rule has no renderer index yet. Spring/derived values only
    // bump the package revision, so recheck eligible global gates before owner discovery.
    const bool wantGlobalScan =
        (!unifiedActive || structuralRulesChanged || ruleValuesChanged || gameStateChanged ||
         GlobalWhenPackageDirty())
            ? AnyGlobalRulePotentiallyActive()
            : globalScanActive;
    const bool globalScanChanged = (wantGlobalScan != globalScanActive);
    const auto curBoundRev = RuntimeShapes::boundRevision.load(std::memory_order_acquire);
    const auto curStoryRev = RuntimeStory::ActorRevision();
    const auto curNpcOverlayRev = RuntimeStage::NpcOverlayRevision();
    const bool npcOverlayChanged = npcOverlayRevision != curNpcOverlayRev;
    const bool fullOwnerChanged = !unifiedActive || globalScanChanged ||
                                  (wantGlobalScan &&
                                   (ownerRevision != FullResourceReload::ownerRevision ||
                                    cloneRevision != FullResourceReload::materialCloneRevision ||
                                    npcOverlayChanged));
    const bool ownersChanged = fullOwnerChanged ||
                               (wantGlobalScan &&
                                (stageSpawnRevision != RuntimeStage::spawnRevision ||
                                 storyActorRevision != curStoryRev)) ||
                               (RuntimeControls::renderRules.hasModLocalRendererRules &&
                                (appliedBoundRevision != curBoundRev ||
                                 cloneRevision != FullResourceReload::materialCloneRevision ||
                                 npcOverlayChanged));

    if (structuralRulesChanged) {
      anyWhereHasParams = false;
      whereParamOwnerPackages.clear();
      globalWhereParamOwnerPackages.clear();
      globalWhenParamOwnerPackages.clear();
      for (const auto& [owner, rule] : RuntimeControls::renderRules.rendererRules) {
        if (owner && rule && rule->global && rule->whenExpr && !rule->whenExpr->params.empty() &&
            CanGateGlobalScan(*rule->whenExpr)) {
          globalWhenParamOwnerPackages.insert(owner->id);
        }
        if (owner && rule && rule->whereExpr && !rule->whereExpr->usesDynamic && !rule->whereExpr->params.empty()) {
          anyWhereHasParams = true;
          whereParamOwnerPackages.insert(owner->id);
          if (rule->global) globalWhereParamOwnerPackages.insert(owner->id);
        }
      }
    }

    if (ownersChanged || structuralRulesChanged) {
      const bool firstUnified = !unifiedActive || (wantGlobalScan && !globalScanActive);
      ownerRevision = FullResourceReload::ownerRevision;
      cloneRevision = FullResourceReload::materialCloneRevision;
      stageSpawnRevision = RuntimeStage::spawnRevision;
      storyActorRevision = curStoryRev;
      npcOverlayRevision = curNpcOverlayRev;
      appliedRuleRevision = RuntimeControls::rendererRulesRevision;
      appliedRuleValuesRevision = RuntimeControls::rendererRuleValuesRevision;
      const auto pendingGameState = gameStateRevision;
      const auto pendingMouse = RuntimePointer::MouseRevision();
      const auto pendingInteract = RuntimePointer::InteractRevision();
      const auto pendingDirty = RuntimeControls::renderRules.dirtyRuleValuePkgRevision;
      appliedBoundRevision = curBoundRev;
      unifiedActive = true;
      globalScanActive = wantGlobalScan;
      overlay = {};
      try {
        // Never force-rescan all 33+ existing roots on unrelated spawns; new roots always scan,
        // and any existing root with dead/replaced renderers auto-rescans in canReuseRenderers!
        // Existing mod-local targets can change source or stay bound across a gate
        // transition. Rebuild their matches once alongside newly discovered targets.
        ReconcileUnified(firstUnified || npcOverlayChanged, structuralRulesChanged || globalScanChanged,
                         ruleValuesChanged, wantGlobalScan);
        appliedGameStateRevision = pendingGameState;
        appliedMouseRevision = pendingMouse;
        appliedInteractRevision = pendingInteract;
        appliedDirtyPkgRevision = pendingDirty;
        if (pendingDirty == RuntimeControls::renderRules.dirtyRuleValuePkgRevision)
          RuntimeControls::renderRules.dirtyRuleValuePackages.clear();
        RendererCompositor::watchMaterialChanges.store(!rendererMetas.empty(), std::memory_order_relaxed);
        if (structuralRulesChanged) {
          Log("[RENDER-RULES] rules=%zu tracked=%zu activeLayer1=%zu dynPerFrame=%zu dynGameState=%zu perDraw=%u mat=%u vis=%u",
              RuntimeControls::renderRules.rendererRules.size(), rendererMetas.size(),
              activeLayer1Renderers.size(), dynamicRenderers.size(), gameStateRenderers.size(),
              RendererCompositor::activePerDrawCount.load(std::memory_order_relaxed),
              RendererCompositor::activeMatCount.load(std::memory_order_relaxed),
              RendererCompositor::activeVisCount.load(std::memory_order_relaxed));
        }
      } catch (const std::exception& error) {
        Log("[RENDER-RULES-GAP] reconcile=%s", error.what());
        RestoreAllOutputs();
      }
      return;
    }

    if (ruleValuesChanged) {
      appliedRuleValuesRevision = RuntimeControls::rendererRuleValuesRevision;
      appliedGameStateRevision = gameStateRevision;
      appliedMouseRevision = RuntimePointer::MouseRevision();
      appliedInteractRevision = RuntimePointer::InteractRevision();
      RuntimeControls::renderRules.dirtyRuleValuePackages.clear();
      appliedDirtyPkgRevision = RuntimeControls::renderRules.dirtyRuleValuePkgRevision;
      std::vector<const EiemVariables*> hoistedVars;
      HoistRuleOwnerVars(hoistedVars);
      const bool rebuild = anyWhereHasParams;
      for (auto& [r, meta] : rendererMetas) {
        if (!rebuild && meta.matchedRules.empty()) continue;
        if (meta.ref.Get() != r || !RuntimeShapes::Alive(r)) continue;
        auto rIt = rootMetas.find(meta.root);
        if (rIt == rootMetas.end()) continue;
        EvaluateSingleRenderer(r, meta, rIt->second, &hoistedVars, rebuild);
      }
      return;
    }

    // Fast path: 1) Refresh renderers whose materials just changed (e.g. combat VFX overlay added/removed)
    std::vector<const EiemVariables*> frameHoistedVars;
    bool hoistedReady = false;
    auto ensureHoisted = [&]() {
      if (!hoistedReady) { HoistRuleOwnerVars(frameHoistedVars); hoistedReady = true; }
    };
    if (!materialsDirty.empty()) {
      ensureHoisted();
      std::vector<void*> dirty(materialsDirty.begin(), materialsDirty.end());
      materialsDirty.clear();
      for (void* r : dirty) {
        auto mIt = rendererMetas.find(r);
        if (mIt == rendererMetas.end() || mIt->second.ref.Get() != r || !UnityApi::Alive(r)) continue;
        // Skip surface metadata re-inspection while the game holds a transient dash/VFX override
        // on slot 0 so temporary VFX/vanish materials never clear Layer 1 or misclassify Face/Body.
        if (RendererCompositor::HasExternalMaterialOverride(r) || RendererCompositor::IsGameReplacingSlot0(r)) continue;
        auto rIt = rootMetas.find(mIt->second.root);
        if (rIt == rootMetas.end()) continue;
        try {
          RefreshRendererMaterials(r, mIt->second);
          EvaluateSingleRenderer(r, mIt->second, rIt->second, &frameHoistedVars, true);
        } catch (...) {}
      }
    }

    // Fast path: 2a) Event-driven GameState rules (e.g. game.weather.raining / game.in_combat):
    //                ZERO per-frame work — runs ONLY on the exact frame a game state actually transitions!
    if (appliedGameStateRevision != gameStateRevision) {
      appliedGameStateRevision = gameStateRevision;
      if (!gameStateRenderers.empty()) {
        ensureHoisted();
        for (auto it = gameStateRenderers.begin(); it != gameStateRenderers.end();) {
          void* r = *it;
          auto mIt = rendererMetas.find(r);
          if (mIt == rendererMetas.end() || mIt->second.ref.Get() != r || !UnityApi::Alive(r)) {
            it = gameStateRenderers.erase(it);
            continue;
          }
          auto rIt = rootMetas.find(mIt->second.root);
          if (rIt != rootMetas.end()) {
            EvaluateSingleRenderer(r, mIt->second, rIt->second, &frameHoistedVars, false);
          }
          ++it;
        }
      }
    }

    // Fast path: 2a-ptr) Event-driven Pointer/Interact shader rules (split Mouse vs Interact!):
    //                    Interact-only shader rules (e.g. _TouchPos) do ZERO work while moving the mouse idly!
    if (RuntimeControls::renderRules.hasPointerRendererRules) {
      auto evalRendererSet = [&](std::unordered_set<void*>& set) {
        if (set.empty()) return;
        ensureHoisted();
        for (auto it = set.begin(); it != set.end();) {
          void* r = *it;
          auto mIt = rendererMetas.find(r);
          if (mIt == rendererMetas.end() || mIt->second.ref.Get() != r || !UnityApi::Alive(r)) {
            it = set.erase(it);
            continue;
          }
          auto rIt = rootMetas.find(mIt->second.root);
          if (rIt != rootMetas.end()) {
            EvaluateSingleRenderer(r, mIt->second, rIt->second, &frameHoistedVars, false);
          }
          ++it;
        }
      };
      if (RuntimeControls::renderRules.hasMouseRendererRules) {
        const uint64_t curMouseRev = RuntimePointer::MouseRevision();
        if (appliedMouseRevision != curMouseRev) {
          appliedMouseRevision = curMouseRev;
          evalRendererSet(mouseRenderers);
        }
      }
      if (RuntimeControls::renderRules.hasInteractRendererRules) {
        const uint64_t curInteractRev = RuntimePointer::InteractRevision();
        if (appliedInteractRevision != curInteractRev) {
          appliedInteractRevision = curInteractRev;
          evalRendererSet(interactRenderers);
        }
      }
    }

    // Fast path: 2a-pkg) Package-targeted spring/pointer $param dirty set:
    //                    Re-evaluates ONLY the 1-4 renderers matching rules owned by changed packages
    //                    (instead of scanning all 1,000+ scene renderers every spring frame!).
    if (appliedDirtyPkgRevision != RuntimeControls::renderRules.dirtyRuleValuePkgRevision) {
      appliedDirtyPkgRevision = RuntimeControls::renderRules.dirtyRuleValuePkgRevision;
      if (!RuntimeControls::renderRules.dirtyRuleValuePackages.empty()) {
        std::vector<std::string> dirtyPkgs(RuntimeControls::renderRules.dirtyRuleValuePackages.begin(),
                                           RuntimeControls::renderRules.dirtyRuleValuePackages.end());
        RuntimeControls::renderRules.dirtyRuleValuePackages.clear();
        ensureHoisted();
        static thread_local std::unordered_set<void*> visited;
        visited.clear();
        VisitDirtyRuleTargets(dirtyPkgs, [&](void* r, bool rebuild) {
          if (!visited.insert(r).second) return;
          auto mIt = rendererMetas.find(r);
          if (mIt == rendererMetas.end() || mIt->second.ref.Get() != r || !UnityApi::Alive(r)) return;
          auto rIt = rootMetas.find(mIt->second.root);
          if (rIt != rootMetas.end())
            EvaluateSingleRenderer(r, mIt->second, rIt->second, &frameHoistedVars, rebuild);
        });
      }
    }

    // Fast path: 2b) True per-frame dynamic rules (target.visible / target.material.* / game.frame):
    //                Empty (0 renderers) for standard weather / body-streak rules!
    if (RuntimeControls::renderRules.hasDynamicRendererRules && !dynamicRenderers.empty()) {
      ensureHoisted();
      for (auto it = dynamicRenderers.begin(); it != dynamicRenderers.end();) {
        void* r = *it;
        auto mIt = rendererMetas.find(r);
        if (mIt == rendererMetas.end() || mIt->second.ref.Get() != r || !UnityApi::Alive(r)) {
          it = dynamicRenderers.erase(it);
          continue;
        }
        auto rIt = rootMetas.find(mIt->second.root);
        if (rIt != rootMetas.end()) {
          EvaluateSingleRenderer(r, mIt->second, rIt->second, &frameHoistedVars, false);
        }
        ++it;
      }
    }

    // Fast path: 2.5) Retry renderers waiting on a newly discovered/reloaded shader!
    if (!pendingShaderRenderers.empty() && knownShadersRevision != lastKnownShadersRevision) {
      lastKnownShadersRevision = knownShadersRevision;
      ensureHoisted();
      std::vector<void*> retryList(pendingShaderRenderers.begin(), pendingShaderRenderers.end());
      pendingShaderRenderers.clear();
      for (void* r : retryList) {
        auto mIt = rendererMetas.find(r);
        if (mIt == rendererMetas.end() || mIt->second.ref.Get() != r || !UnityApi::Alive(r)) continue;
        auto rIt = rootMetas.find(mIt->second.root);
        if (rIt != rootMetas.end()) EvaluateSingleRenderer(r, mIt->second, rIt->second, &frameHoistedVars, false);
      }
    }

    // Fast path: 2.6) Bounded hit-only PerDraw drift self-heal (checks <= perDrawKeys.size()/64
    // renderers per frame, 0 work when no PerDraw rule is active) so UI Formation / scene
    // activations can never silently clear applied rain/wetness PerDraw channels.
    if (!RendererCompositor::perDrawKeys.empty()) {
      RendererCompositor::HealPerDrawDrift();
    }

    // Fast path: 3) Dead rootMetas / rendererMetas sweep strictly on scene transitions
    // (active despawns use OwnerReleasing; 30s safety sweep runs in ReportRuntimeMemory).
    static uint64_t seenSurfaceSceneRev = RuntimeStage::SceneTransitionRevision();
    const uint64_t curSceneRev = RuntimeStage::SceneTransitionRevision();
    const bool sceneChanged = (seenSurfaceSceneRev != curSceneRev);
    seenSurfaceSceneRev = curSceneRev;
    if (sceneChanged) {
      if (!knownShaders.empty()) {
        for (auto it = knownShaders.begin(); it != knownShaders.end();) {
          if (!UnityApi::Alive(it->second.Get())) it = knownShaders.erase(it);
          else ++it;
        }
      }
      for (auto it = rootMetas.begin(); it != rootMetas.end();) {
        if (!UnityApi::Alive(it->second.ref.Get())) it = rootMetas.erase(it);
        else ++it;
      }
      for (auto it = rendererMetas.begin(); it != rendererMetas.end();) {
        if (it->second.ref.Get() != it->first || !UnityApi::Alive(it->first) || !rootMetas.count(it->second.root)) {
          void* deadR = it->first;
          dynamicRenderers.erase(deadR);
          gameStateRenderers.erase(deadR);
          mouseRenderers.erase(deadR);
          interactRenderers.erase(deadR);
          UnregisterRendererRuleOwners(deadR, it->second);
          materialsDirty.erase(deadR);
          pendingShaderRenderers.erase(deadR);
          if (activeLayer1Renderers.erase(deadR)) {
            RendererCompositor::ClearSurfaceLayer(deadR);
          }
          it = rendererMetas.erase(it);
        } else {
          ++it;
        }
      }
      for (auto it = activeLayer1Renderers.begin(); it != activeLayer1Renderers.end();) {
        auto mIt = rendererMetas.find(*it);
        if (mIt == rendererMetas.end() || mIt->second.ref.Get() != *it || !UnityApi::Alive(*it)) {
          RendererCompositor::ClearSurfaceLayer(*it);
          it = activeLayer1Renderers.erase(it);
        } else {
          ++it;
        }
      }
      RendererCompositor::SweepDeadRecords();
      UnityApi::PruneDeadEngagedRoots();
    }
    return;
  }

  // If transitioning away from unified rules (e.g. F10 unloaded logic mod), restore unified outputs first.
  if (unifiedActive) RestoreAllOutputs();

  // ---------- Legacy characterSurface Bitmask Path (Smoke-Test Compatibility) ----------
  const auto value = active.load(std::memory_order_relaxed)
                         ? RuntimeControls::characterSurface.load(std::memory_order_relaxed)
                         : 0;
  if (!value && !applied && activeLayer1Renderers.empty()) return;
  const auto curNpcOverlayRev = RuntimeStage::NpcOverlayRevision();
  const bool ownersChanged = npcOverlayRevision != curNpcOverlayRev ||
                             ownerRevision != FullResourceReload::ownerRevision ||
                             cloneRevision != FullResourceReload::materialCloneRevision ||
                             stageSpawnRevision != RuntimeStage::spawnRevision;
  if (value == applied && !ownersChanged) {
    if (!value || !overlay.mask) return;
    if ((++candidatePollCounter % 30u) == 0u) {
      try {
        for (const auto& [renderer, reference] : candidates) {
          if (activeLayer1Renderers.count(renderer) || reference.Get() != renderer || !UnityApi::Alive(renderer)) continue;
          if (SupportsSurface(renderer)) BindLegacy(renderer, overlay);
        }
      } catch (...) {}
    }
    return;
  }
  ownerRevision = FullResourceReload::ownerRevision;
  cloneRevision = FullResourceReload::materialCloneRevision;
  stageSpawnRevision = RuntimeStage::spawnRevision;
  npcOverlayRevision = curNpcOverlayRev;
  try {
    const auto patch = Decode(value);
    if (value && (!applied || ownersChanged)) ReconcileLegacy(patch);
    if (value != applied) {
      std::vector<void*> keys(activeLayer1Renderers.begin(), activeLayer1Renderers.end());
      for (void* r : keys) {
        auto cIt = candidates.find(r);
        if (cIt != candidates.end() && cIt->second.Get() == r && UnityApi::Alive(r)) BindLegacy(r, patch);
        else activeLayer1Renderers.erase(r);
      }
      Log("[LUA-CHARACTER-SURFACE] wetness=%d snow=%d renderers=%zu",
          value & 0x100u ? int(value & 0xffu) : -1,
          value & 0x20000u ? int((value >> 9) & 0xffu) : -1, activeLayer1Renderers.size());
    }
    if (!value) {
      RendererCompositor::ClearAllSurfaceLayers();
      activeLayer1Renderers.clear();
      candidates.clear();
      roots.clear();
      candidatePollCounter = 0;
    }
    overlay = patch;
    applied = value;
    RendererCompositor::watchMaterialChanges.store(overlay.mask != 0, std::memory_order_relaxed);
  } catch (const std::exception& error) {
    Log("[LUA-CHARACTER-SURFACE-GAP] frame=%s", error.what());
    RendererCompositor::ClearAllSurfaceLayers();
    activeLayer1Renderers.clear();
    candidates.clear();
    roots.clear();
    candidatePollCounter = 0;
    overlay = {};
    applied = value;
    RendererCompositor::watchMaterialChanges.store(false, std::memory_order_relaxed);
  }
}

void PopulateEnumNames(void* enumCls, std::unordered_map<uint32_t, std::string>& out) {
  if (!enumCls || !il2cpp_field_static_get_value) return;
  void* iter = nullptr;
  while (auto f = il2cpp_class_get_fields(enumCls, &iter)) {
    const int flags = il2cpp_field_get_flags(f);
    if ((flags & 0x50) != 0x50) continue;  // static | literal
    const char* name = il2cpp_field_get_name(f);
    if (!name || !*name) continue;
    uint64_t raw = 0;
    il2cpp_field_static_get_value(f, &raw);
    out.emplace(uint32_t(raw), name);
  }
}

void Install(void** assemblies, size_t count) noexcept {
  if (!RuntimeShapes::enabled || !FullResourceReload::enabled) return;
  try {
    auto channel = FindClass("Beyond.Rendering", "CustomPerDrawDataChannelUtils", assemblies, count);
    auto type = FindClass("Beyond.Rendering", "RenderHelperType", assemblies, count);
    auto hlpCls = FindClass("Beyond.Gameplay.View", "EntityRenderHelper", assemblies, count);
    Require(channel && type && hlpCls && il2cpp_field_static_get_value && RendererCompositor::perDrawHooksEnabled,
            "character surface rendering metadata/compositor unavailable");
    const auto literal = [&](const char* name) {
      auto field = FullResourceReload::Field(channel, name, "System.Int32", true);
      Require(il2cpp_field_get_flags(field) & 0x40, "per-draw field is not a constant");
      int value = 0;
      il2cpp_field_static_get_value(field, &value);
      return value;
    };
    const auto optionalLiteral = [&](const char* name, int bias) -> int {
      try {
        return ChannelShift(literal(name), bias);
      } catch (...) {
        return -1;
      }
    };
    const auto bias = literal("CHARACTER_PARAMS_CHANNEL_BIT_BIAS");
    wetShift = ChannelShift(literal("CHARACTER_WET_EFFECT_GLOBAL_INTENSITY_CHANNEL_BIT"), bias);
    snowShift = ChannelShift(literal("CHARACTER_SNOW_EFFECT_INTENSITY_CHANNEL_BIT"), bias);
    rainShift = optionalLiteral("CHARACTER_RAIN_EFFECT_INTENSITY_CHANNEL_BIT", bias);
    wetLocalShift = optionalLiteral("CHARACTER_WET_EFFECT_INTENSITY_CHANNEL_BIT", bias);
    Require(wetShift != snowShift, "character environment per-draw packing differs");

    auto character = FullResourceReload::Enum(type, "Character"), mixed = FullResourceReload::Enum(type, "Mix");
    Require(character.width == 4 && mixed.width == 4, "character helper type extent differs");
    characterType = uint32_t(character.bits);
    mixedType = uint32_t(mixed.bits);
    PopulateEnumNames(type, renderHelperTypeNames);
    helperType = FullResourceReload::Method(hlpCls, "GetRenderHelperType", {"System.Boolean"},
                                            "Beyond.Rendering.RenderHelperType", false);

    // Optional Entity ObjectType binding — exposes exact entity type string to INI (`target.entity.type`)
    try {
      void* fIter = nullptr;
      while (auto f = il2cpp_class_get_fields(hlpCls, &fIter)) {
        auto fn = il2cpp_field_get_name(f);
        if (!fn || std::strcmp(fn, "m_entity") != 0 || (il2cpp_field_get_flags(f) & 0x10)) continue;
        auto ft = il2cpp_type_get_name(il2cpp_field_get_type(f));
        std::string ftype = ft ? ft : "";
        if (ft) il2cpp_free((void*)ft);
        if (ftype == "Beyond.Gameplay.Core.Entity") {
          helperEntityField = f;
          helperEntityIsPtr = false;
          break;
        }
        if (ftype == "Beyond.Gameplay.Core.EntityPtr") {
          auto ptrCls = FindClass("Beyond.Gameplay.Core", "EntityPtr", assemblies, count);
          if (ptrCls) {
            uint32_t align = 0;
            const auto sz = il2cpp_class_value_size(ptrCls, &align);
            auto getEnt = Exact(ptrCls, "GetEntity", {}, "Beyond.Gameplay.Core.Entity", false);
            if (sz > 0 && getEnt) {
              helperEntityField = f;
              helperEntityIsPtr = true;
              entityPtrClass = ptrCls;
              entityPtrSize = sz;
              entityPtrGetEntity = getEnt;
              entityPtrIsEmpty = Exact(ptrCls, "get_isEmpty", {}, "System.Boolean", false);
              break;
            }
          }
        }
      }
      if (helperEntityField) {
        auto entCls = FindClass("Beyond.Gameplay.Core", "Entity", assemblies, count);
        auto objTypeCls = FindClass("Beyond.Gameplay.Core", "ObjectType", assemblies, count);
        if (entCls && objTypeCls) {
          entityObjectType = Exact(entCls, "get_objectType", {}, "Beyond.Gameplay.Core.ObjectType", false);
          if (entityObjectType) {
            PopulateEnumNames(objTypeCls, objectTypeNames);
            hasEntityObjectType = !objectTypeNames.empty();
          }
        }
      }
      if (helperType) {
        PrefabOwnerRegistry::classifyHelperFn = [](void* hlp, std::string& outRt, std::string& outEt) noexcept -> bool {
          if (!hlp || !RuntimeShapes::Alive(hlp)) return false;
          outRt = HelperRenderTypeName(hlp);
          outEt = HelperEntityTypeName(hlp);
          return true;
        };
      }
    } catch (...) {}

    // Optional GameWorld / GameInstance live-state bindings (BattleManager & WaterSensorSystem)
    try {
      auto scanOwner = [&](void* ownerCls, bool isGameInstance) {
        for (unsigned d = 0; ownerCls && d < 8; ++d, ownerCls = il2cpp_class_get_parent(ownerCls)) {
          void* fIter = nullptr;
          while (auto f = il2cpp_class_get_fields(ownerCls, &fIter)) {
            const auto flags = il2cpp_field_get_flags(f);
            if (flags & 0x40) continue;
            const bool isStatic = (flags & 0x10) != 0;
            auto ft = il2cpp_type_get_name(il2cpp_field_get_type(f));
            std::string ftype = ft ? ft : "";
            if (ft) il2cpp_free((void*)ft);
            if (!worldBattleField.field &&
                (ftype == "Beyond.Gameplay.Core.BattleManager" ||
                 (ftype.size() >= 14 && ftype.compare(ftype.size() - 14, 14, ".BattleManager") == 0))) {
              worldBattleField = {f, isStatic};
              battleOnInstance = isGameInstance;
              auto bCls = FindClass("Beyond.Gameplay.Core", "BattleManager", assemblies, count);
              if (bCls) {
                battleInFight = Exact(bCls, "get_isSquadInFight", {}, "System.Boolean", false);
                battleInBossFight = Exact(bCls, "get_isInBossFight", {}, "System.Boolean", false);
              }
            } else if (!worldWaterField.field &&
                       (ftype == "Beyond.Gameplay.Water.WaterSensorSystem" ||
                        (ftype.size() >= 18 && ftype.compare(ftype.size() - 18, 18, ".WaterSensorSystem") == 0))) {
              worldWaterField = {f, isStatic};
              waterOnInstance = isGameInstance;
              auto wCls = FindClass("Beyond.Gameplay.Water", "WaterSensorSystem", assemblies, count);
              if (wCls) {
                waterRaining = Exact(wCls, "get_raining", {}, "System.Boolean", false);
                waterRainIntensity = Exact(wCls, "get_rainIntensity", {}, "System.Single", false);
                waterSnowing = Exact(wCls, "get_snowing", {}, "System.Boolean", false);
                waterSnowIntensity = Exact(wCls, "get_snowIntensity", {}, "System.Single", false);
              }
            }
          }
        }
      };
      scanOwner(FindClass("Beyond.Gameplay.Core", "GameWorld", assemblies, count), false);
      if (!worldBattleField.field || !worldWaterField.field)
        scanOwner(FindClass("Beyond.Gameplay.Core", "GameInstance", assemblies, count), true);
    } catch (...) {}

    Log("[RENDER-RULES-READY] slot=%d comp=%d shifts=(rain=%d,wetL=%d,wet=%d,snow=%d) entityTypes=%zu "
        "readback=(blkF=%d,blkV=%d,matF=%d,matV=%d) gameState=(battle=%d,water=%d)",
        RendererCompositor::perDrawSlot, RendererCompositor::perDrawComponent,
        rainShift, wetLocalShift, wetShift, snowShift, objectTypeNames.size(),
        int(UnityApi::mpbGetFloatIcall != nullptr), int(UnityApi::mpbGetVectorIcall != nullptr),
        int(UnityApi::matGetFloatIcall != nullptr), int(UnityApi::matGetVectorIcall != nullptr),
        int(battleInFight != nullptr), int(waterRaining != nullptr));
  } catch (const std::exception& error) {
    Log("[LUA-CHARACTER-SURFACE-GAP] install=%s", error.what());
  }
}

double ReadGameStateQuery(EiemRendererQuery::GameStateKind kind) noexcept {
  SampleGameState(RuntimeShapes::lastFrame, 0.0, uint16_t(1u << int(kind)));
  return CbReadGameState(nullptr, kind);
}

}  // namespace RuntimeCharacterSurface
} // namespace Entry
