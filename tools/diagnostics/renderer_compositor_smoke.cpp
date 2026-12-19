#include "../../src/eiem_renderer_compositor_core.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>

using namespace EiemRender;

namespace {

void Check(bool cond, const char* msg) {
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", msg);
    std::exit(1);
  }
}

bool Near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

void TestVisibilityTruthTable() {
  // 1. nativeEnabled == false always yields false (normal renderer)
  {
    VisibilityInputs v;
    v.nativeEnabled = false;
    v.preReadyBypass = true;
    v.authorVisible = true;
    v.dissolveVis = true;
    v.surfaceVis = true;
    Check(!ComposeVisibility(v), "nativeEnabled=false must always disable hardware");
  }
  // 2. retiredCompanionHold hides even when nativeEnabled=true
  {
    VisibilityInputs v;
    v.nativeEnabled = true;
    v.retiredCompanionHold = true;
    v.preReadyBypass = true;
    Check(!ComposeVisibility(v), "retiredCompanionHold must hide");
  }
  // 3. preReadyBypass respects surfaceVis=false (Phase 0/2 Bug B fix!)
  {
    VisibilityInputs v;
    v.nativeEnabled = true;
    v.preReadyBypass = true;
    v.authorVisible = false;
    v.surfaceVis = std::nullopt;
    Check(ComposeVisibility(v), "preReadyBypass allows visibility when surfaceVis=nullopt");
    v.surfaceVis = true;
    Check(ComposeVisibility(v), "preReadyBypass allows visibility when surfaceVis=true");
    v.surfaceVis = false;
    Check(!ComposeVisibility(v), "preReadyBypass must still obey surfaceVis=false");
  }
  // 4. dissolveVis overrides authorVisible=false while fading out, still respects surfaceVis=false & companion gate
  {
    VisibilityInputs v;
    v.nativeEnabled = true;
    v.authorVisible = false;
    v.dissolveVis = true;
    Check(ComposeVisibility(v), "dissolveVis=true overrides authorVisible=false");
    v.surfaceVis = false;
    Check(!ComposeVisibility(v), "surfaceVis=false still hides during dissolve");
    v.surfaceVis = std::nullopt;
    v.animationCompanion = true;
    v.animationVisible = false;
    Check(!ComposeVisibility(v), "animationCompanion=true with animationVisible=false must hide");
    v.animationVisible = true;
    Check(ComposeVisibility(v), "animationCompanion=true with animationVisible=true allows dissolve");
  }
  // 5. dissolveVis=false (WaitingForMask && amount==0) hides even when authorVisible=true
  {
    VisibilityInputs v;
    v.nativeEnabled = true;
    v.authorVisible = true;
    v.dissolveVis = false;
    Check(!ComposeVisibility(v), "dissolveVis=false must hide while waiting for mask");
  }
  // 6. outgoingForcedEnabled ignores nativeEnabled and uses outgoingDesired
  {
    VisibilityInputs v;
    v.nativeEnabled = false;
    v.outgoingForcedEnabled = true;
    v.outgoingDesired = true;
    Check(ComposeVisibility(v), "outgoingForcedEnabled=true follows outgoingDesired=true");
    v.outgoingDesired = false;
    Check(!ComposeVisibility(v), "outgoingForcedEnabled=true follows outgoingDesired=false");
  }
  std::puts("PASS ComposeVisibility: full truth table & Bug A/B/D invariants");
}

void TestScenarioA_DissolvePlusBodyRainFlow() {
  constexpr HandleId kBaseMat = 1001;
  constexpr HandleId kBaseShader = 2001;
  constexpr HandleId kNprShader = 2002;
  constexpr HandleId kIncompatibleShader = 2003;
  constexpr HandleId kDissolveMaskTex = 3001;
  constexpr int kPropSmoothness = 10;
  constexpr int kPropDissolveProg = 20;
  constexpr int kPropTint = 30;
  constexpr int kPropMaskTex = 40;

  // Step 1: Steady state Body-Rain-Flow (HGRP/CharacterNPR + _Smoothness=0.85 + PerDraw wet/rain)
  MaterialIntentInputs mi;
  mi.nativeSlot0Mat = kBaseMat;
  mi.nativeSlot0Shader = kBaseShader;
  mi.layer1Shader = kNprShader;
  mi.layer1Keywords = {{"_RAIN_FLOW_ON", true}};

  auto intent1 = ComposeMaterialIntent(mi);
  Check(intent1.baseMaterial == kBaseMat, "Scenario A.1 baseMaterial");
  Check(intent1.effectiveShader == kNprShader, "Scenario A.1 effectiveShader == S_npr");
  Check(intent1.needsClone, "Scenario A.1 needsClone");
  Check(!intent1.needsCopyFromBase, "Scenario A.1 no CopyFromBase initially");
  Check(intent1.composedKeywords.size() == 1 && intent1.composedKeywords[0].first == "_RAIN_FLOW_ON",
        "Scenario A.1 rain keyword");

  PropOverrideTier l1;
  l1.floats = {{kPropSmoothness, 0.85f}};
  VecPropOverride l1Tint;
  l1Tint.mask = 0x07;      // RGB
  l1Tint.colorMask = 0x07; // Color
  l1Tint.values[0] = 0.9f; l1Tint.values[1] = 0.8f; l1Tint.values[2] = 0.7f;
  l1.vecs = {{kPropTint, l1Tint}};

  auto props1 = ComposePropertyOverrides(l1, {}, {});
  Check(props1.needsBlock && props1.floats.size() == 1 && Near(props1.floats[0].second, 0.85f),
        "Scenario A.1 _Smoothness=0.85");

  // Step 2: Outfit Dissolve starts on SAME renderer; HGRP/CharacterNPR supports dissolve -> requiresBaseShader=false!
  mi.layer2DissolveActive = true;
  mi.layer2DissolveRequiresBaseShader = false;
  mi.layer2DissolveKeyword = "VFX_CHARACTER_DISSOLVE";
  auto intent2 = ComposeMaterialIntent(mi);
  Check(intent2.effectiveShader == kNprShader, "Scenario A.2 S_npr stays active during dissolve!");
  Check(intent2.needsClone && intent2.materialDirectPropsNeeded, "Scenario A.2 single shared clone");
  Check(intent2.composedKeywords.size() == 2 &&
        intent2.composedKeywords[0].first == "VFX_CHARACTER_DISSOLVE" &&
        intent2.composedKeywords[1].first == "_RAIN_FLOW_ON",
        "Scenario A.2 both dissolve and rain keywords coexist sorted");

  PropOverrideTier l2Dissolve;
  l2Dissolve.floats = {{kPropDissolveProg, 0.42f}};
  l2Dissolve.texId = kPropMaskTex;
  l2Dissolve.texHandle = kDissolveMaskTex;
  // Also test Layer 2 Anim writing alpha of _Tint while Layer 1 owns RGB as Color
  PropOverrideTier l2Anim;
  VecPropOverride l2TintA;
  l2TintA.mask = 0x08;      // A only
  l2TintA.colorMask = 0x00; // Vector4
  l2TintA.values[3] = 0.5f;
  l2Anim.vecs = {{kPropTint, l2TintA}};

  auto props2 = ComposePropertyOverrides(l1, l2Anim, l2Dissolve);
  Check(props2.floats.size() == 2, "Scenario A.2 disjoint floats coexist");
  Check(props2.floats[0].first == kPropSmoothness && Near(props2.floats[0].second, 0.85f),
        "Scenario A.2 _Smoothness preserved during dissolve");
  Check(props2.floats[1].first == kPropDissolveProg && Near(props2.floats[1].second, 0.42f),
        "Scenario A.2 _DissolveProgress present");
  Check(props2.vecs.size() == 1 && props2.vecs[0].second.mask == 0x0F && props2.vecs[0].second.colorMask == 0x07,
        "Scenario A.2 per-component Color(RGB) + Vector(A) merge without double-gamma");
  Check(Near(props2.vecs[0].second.values[0], 0.9f) && Near(props2.vecs[0].second.values[3], 0.5f),
        "Scenario A.2 merged vector values exact");
  Check(props2.texId == kPropMaskTex && props2.texHandle == kDissolveMaskTex,
        "Scenario A.2 dissolve mask texture preserved");

  // Step 3: Dissolve ends -> CopyPropertiesFromMaterial requested while keeping S_npr clone alive!
  mi.layer2DissolveActive = false;
  mi.layer2DissolveKeyword.clear();
  mi.wasCloneHasDirectPropWrites = true;
  mi.dissolveJustEnded = true;
  auto intent3 = ComposeMaterialIntent(mi);
  Check(intent3.effectiveShader == kNprShader, "Scenario A.3 S_npr remains active after dissolve");
  Check(intent3.needsClone && !intent3.materialDirectPropsNeeded, "Scenario A.3 clone retained for S_npr");
  Check(intent3.needsCopyFromBase, "Scenario A.3 CopyPropertiesFromMaterial cleans dissolve constants");
  Check(intent3.composedKeywords.size() == 1 && intent3.composedKeywords[0].first == "_RAIN_FLOW_ON",
        "Scenario A.3 rain keyword retained, dissolve keyword removed");

  // Step 4: Incompatible shader fallback during dissolve
  mi.layer1Shader = kIncompatibleShader;
  mi.layer2DissolveActive = true;
  mi.layer2DissolveRequiresBaseShader = true;
  mi.layer2DissolveKeyword = "VFX_CHARACTER_DISSOLVE";
  mi.dissolveJustEnded = false;
  auto intent4 = ComposeMaterialIntent(mi);
  Check(intent4.effectiveShader == kBaseShader,
        "Scenario A.4 incompatible Layer1 shader yields to baseShader during dissolve");

  std::puts("PASS Scenario A: Dissolve + Body-Rain-Flow coexistence & fallback");
}

void TestScenarioB_MaterialSwitchAndExternalOverride() {
  constexpr HandleId kNativeMat = 100;
  constexpr HandleId kNativeSh = 200;
  constexpr HandleId kOutfitBMat = 101;
  constexpr HandleId kOutfitBSh = 201;
  constexpr HandleId kNprSh = 202;

  MaterialIntentInputs mi;
  mi.nativeSlot0Mat = kNativeMat;
  mi.nativeSlot0Shader = kNativeSh;
  mi.layer0SwitchMat = kOutfitBMat;
  mi.layer0SwitchShader = kOutfitBSh;
  mi.layer1Shader = kNprSh;
  mi.layer2DissolveActive = true;
  mi.layer2DissolveKeyword = "VFX_CHARACTER_DISSOLVE";

  auto intent = ComposeMaterialIntent(mi);
  Check(intent.baseMaterial == kOutfitBMat && intent.baseShader == kOutfitBSh,
        "Scenario B switchMaterial replaces slot-0 base atomically");
  Check(intent.effectiveShader == kNprSh && intent.needsClone,
        "Scenario B surface shader & dissolve compose on top of OutfitB base");

  // External game VFX material override (e.g. skill/hit flash) suspends Layer 0, Layer 1 AND Layer 2
  mi.externalMaterialOverride = true;
  auto extIntent = ComposeMaterialIntent(mi);
  Check(extIntent.baseMaterial == kNativeMat && extIntent.baseShader == kNativeSh,
        "Scenario B externalMaterialOverride preserves game's material as base");
  Check(extIntent.effectiveShader == kNativeSh && !extIntent.needsClone && extIntent.composedKeywords.empty(),
        "Scenario B externalMaterialOverride yields Layer 1 shader/keywords to game VFX material");
  Check(!extIntent.materialDirectPropsNeeded,
        "Scenario B externalMaterialOverride disables Layer 2 direct material writes");

  std::puts("PASS Scenario B: MaterialSwitch base swap & external VFX override");
}

void TestScenarioCAndD_PerDrawAndFullRestore() {
  // Wetness = bits [0..7], Snow = bits [8..15], Rain = bits [16..23]
  const uint32_t nativeWord = 0x11223344u;
  const PerDrawPatch wetPatch{0x000000FFu, 0x000000C8u};
  const PerDrawPatch wetAndSnow{0x0000FFFFu, 0x0000AA80u};
  const PerDrawPatch snowOnly{0x0000FF00u, 0x0000AA00u};

  // Initial apply wetness
  auto r1 = ComposePerDraw(nativeWord, nativeWord, {}, wetPatch);
  Check(r1.changed && r1.restoreMask == 0u && r1.targetWord == 0x112233C8u,
        "PerDraw initial wet patch");

  // Upgrade to wet + snow
  auto r2 = ComposePerDraw(r1.targetWord, nativeWord, wetPatch, wetAndSnow);
  Check(r2.changed && r2.restoreMask == 0u && r2.targetWord == 0x1122AA80u,
        "PerDraw upgrade wet -> wet+snow");

  // Drop wet, keep snow -> wet byte restores from nativeWord (0x44), untouched upper bytes keep latest!
  const uint32_t latestWithGameUpdate = 0x9922AA80u;
  auto r3 = ComposePerDraw(latestWithGameUpdate, nativeWord, wetAndSnow, snowOnly);
  Check(r3.changed && r3.restoreMask == 0x000000FFu && r3.targetWord == 0x9922AA44u,
        "PerDraw partial release restores wet from native while keeping game's 0x99 byte & snow");

  // StripPerDrawOverlay recovers exact native bits for CopyPerDraw / ReadNativePerDraw
  const uint32_t stripped = StripPerDrawOverlay(r3.targetWord, nativeWord, snowOnly);
  Check(stripped == 0x99223344u, "StripPerDrawOverlay strips snow overlay cleanly");

  // Full F11/teardown restore (desired={0,0})
  auto r4 = ComposePerDraw(r3.targetWord, nativeWord, snowOnly, {});
  Check(r4.changed && r4.restoreMask == 0x0000FF00u && r4.targetWord == 0x99223344u,
        "Scenario D full PerDraw restore leaves game bytes intact");

  // Idempotent when already matching
  auto r5 = ComposePerDraw(r4.targetWord, nativeWord, {}, {});
  Check(!r5.changed && r5.targetWord == r4.targetWord, "PerDraw idempotent when empty");

  // Full MaterialIntent teardown -> needsClone == false
  MaterialIntentInputs emptyMi;
  emptyMi.nativeSlot0Mat = 500;
  emptyMi.nativeSlot0Shader = 600;
  auto emptyIntent = ComposeMaterialIntent(emptyMi);
  Check(!emptyIntent.needsClone && emptyIntent.effectiveShader == 600 &&
        emptyIntent.composedKeywords.empty(),
        "Scenario D empty layers yield needsClone=false (zero clone)");

  // Precedence check: Layer 2 Dissolve > Layer 2 Anim > Layer 1 Surface on same float & vec component
  PropOverrideTier t1, t2, t3;
  t1.floats = {{1, 0.1f}, {2, 0.2f}};
  t2.floats = {{2, 0.5f}, {3, 0.3f}};
  t3.floats = {{3, 0.9f}};
  auto comp = ComposePropertyOverrides(t1, t2, t3);
  Check(comp.floats.size() == 3 &&
        Near(comp.floats[0].second, 0.1f) &&
        Near(comp.floats[1].second, 0.5f) &&
        Near(comp.floats[2].second, 0.9f),
        "3-tier precedence Layer1 < Layer2Anim < Layer2Dissolve");

  std::puts("PASS Scenarios C & D: PerDraw partial/full restore, strip overlay & 3-tier precedence");
}

void TestScenarioE_DynamicPropsAndCloneSafety() {
  constexpr HandleId kBaseMat = 9001;
  constexpr HandleId kBaseShader = 9101;
  constexpr HandleId kNprShader = 9102;

  // 1. Dynamic Layer-1 props only (no shader change, no keywords, no Layer-2 anim/dissolve) -> ZERO clone needed!
  MaterialIntentInputs mi;
  mi.nativeSlot0Mat = kBaseMat;
  mi.nativeSlot0Shader = kBaseShader;
  auto intentNoClone = ComposeMaterialIntent(mi);
  Check(!intentNoClone.needsClone && !intentNoClone.materialDirectPropsNeeded,
        "Scenario E.1 MPB-only dynamic Layer-1 props must never force a material clone");

  // 2. Layer-2 prop set shrinks while clone is active -> needsCopyFromBase cleans removed constants!
  mi.layer1Shader = kNprShader;
  mi.layer2HasAnimProps = true;
  mi.wasCloneHasDirectPropWrites = true;
  mi.layer2PropSetShrank = true;
  auto intentShrank = ComposeMaterialIntent(mi);
  Check(intentShrank.needsClone && intentShrank.needsCopyFromBase,
        "Scenario E.2 shrinking Layer-2 prop set triggers CopyPropertiesFromMaterial");

  // 3. Switching from MaterialA -> MaterialB while Layer-2 dissolve ends cleanly drops clone when Layer-1 is empty
  MaterialIntentInputs miEnd;
  miEnd.nativeSlot0Mat = kBaseMat;
  miEnd.nativeSlot0Shader = kBaseShader;
  miEnd.wasCloneHasDirectPropWrites = true;
  miEnd.dissolveJustEnded = true;
  auto intentEnd = ComposeMaterialIntent(miEnd);
  Check(!intentEnd.needsClone && !intentEnd.needsCopyFromBase,
        "Scenario E.3 dissolve end without Layer-1 shader/keywords releases clone completely");

  // 4. Multi-channel PerDraw mask with rain(bits 16..23) + wetLocal(bits 24..31) + wet(0..7) + snow(8..15)
  const uint32_t orig = 0x10203040u;
  const PerDrawPatch rainAndWetLocal{0xFFFF0000u, 0xCC880000u};
  auto p1 = ComposePerDraw(orig, orig, {}, rainAndWetLocal);
  Check(p1.changed && p1.targetWord == 0xCC883040u, "Scenario E.4 upper PerDraw channels preserve lower native bytes");
  auto p2 = ComposePerDraw(p1.targetWord, orig, rainAndWetLocal, {});
  Check(p2.changed && p2.restoreMask == 0xFFFF0000u && p2.targetWord == orig,
        "Scenario E.4 full restore of upper PerDraw channels matches exact native word");

  std::puts("PASS Scenario E: MPB-only dynamic props (zero clone), shrink reset & upper PerDraw channels");
}

void TestScenarioF_GameMeshMaterialControllerCoexistence() {
  constexpr HandleId kOrigMat = 3001;
  constexpr HandleId kOrigSh = 3101;
  constexpr HandleId kSheerMat = 3002;
  constexpr HandleId kSheerSh = 3102;
  constexpr HandleId kRainSh = 3103;

  // 1. Suffix stripping covers Endfield's MeshMaterialController VFX_MATERIAL_POSTFIX (_VFXInstance),
  //    _RHClone, Unity (Instance)/(Clone), and custom runtime postfixes, including stacked suffixes.
  Check(StripMaterialInstanceSuffix("M_actor_zhuangfy_cloth_02_VFXInstance") == "M_actor_zhuangfy_cloth_02",
        "Scenario F.1 strip _VFXInstance");
  Check(StripMaterialInstanceSuffix("M_actor_zhuangfy_cloth_02_VFXInstance (Instance)") == "M_actor_zhuangfy_cloth_02",
        "Scenario F.1 strip stacked _VFXInstance + (Instance)");
  Check(StripMaterialInstanceSuffix("M_actor_zhuangfy_cloth_02_RHClone(Clone)") == "M_actor_zhuangfy_cloth_02",
        "Scenario F.1 strip _RHClone(Clone)");
  Check(StripMaterialInstanceSuffix("M_sheer_CustomVfx", "_CustomVfx") == "M_sheer",
        "Scenario F.1 strip runtime-read custom postfix");
  Check(HasVfxMaterialSuffix("M_actor_zhuangfy_cloth_02_VFXInstance"),
        "Scenario F.1 HasVfxMaterialSuffix detects _VFXInstance");
  Check(HasVfxMaterialSuffix("M_actor_zhuangfy_cloth_02_VFXInstance (Instance)"),
        "Scenario F.1 HasVfxMaterialSuffix detects stacked _VFXInstance (Instance)");
  Check(!HasVfxMaterialSuffix("M_actor_zhuangfy_cloth_02 (Instance)"),
        "Scenario F.1 HasVfxMaterialSuffix ignores plain Unity (Instance)");
  Check(!HasVfxMaterialSuffix("M_actor_zhuangfy_cloth_02_RHClone"),
        "Scenario F.1 HasVfxMaterialSuffix ignores persistent _RHClone");
  Check(!HasVfxMaterialSuffix("M_actor_zhuangfy_cloth_02_RHClone (Instance)"),
        "Scenario F.1 HasVfxMaterialSuffix ignores persistent _RHClone (Instance)");

  // 2. During dash dissolve (gameReplacingSlot0 == true), MeshMaterialController owns slot 0
  //    (M_sheer_VFXInstance). Compositor MUST preserve slot 0 (no EFF clone overwriting it)
  //    AND still write Layer 2 _BaseColor.a directly to slot 0 + MPB!
  MaterialIntentInputs mi;
  mi.nativeSlot0Mat = kOrigMat;
  mi.nativeSlot0Shader = kOrigSh;
  mi.layer0SwitchMat = kSheerMat;
  mi.layer0SwitchShader = kSheerSh;
  mi.layer1Shader = kRainSh;
  mi.layer1Keywords = {{"_RAIN_FLOW_ON", true}};
  mi.layer2HasAnimProps = true;
  mi.gameReplacingSlot0 = true;

  auto dashIntent = ComposeMaterialIntent(mi);
  Check(dashIntent.baseMaterial == kSheerMat && dashIntent.baseShader == kSheerSh,
        "Scenario F.2 switchMaterial remains logical base during game dash dissolve");
  Check(!dashIntent.needsClone && dashIntent.preserveCurrentSlot0 && dashIntent.writeDirectToCurrentSlot0,
        "Scenario F.2 preserves game _VFXInstance in slot 0 and writes Layer 2 props directly");
  Check(dashIntent.composedKeywords.empty() && dashIntent.effectiveShader == kSheerSh,
        "Scenario F.2 yields Layer 1 shader/keywords cleanly while game replacing material is active");

  // 3. When dash ends (gameReplacingSlot0 == false), normal Layer 1 + Layer 2 clone resumes cleanly.
  mi.gameReplacingSlot0 = false;
  auto postDashIntent = ComposeMaterialIntent(mi);
  Check(postDashIntent.needsClone && !postDashIntent.preserveCurrentSlot0 && !postDashIntent.writeDirectToCurrentSlot0,
        "Scenario F.3 resumes normal EFF clone immediately after dash dissolve finishes");
  Check(postDashIntent.effectiveShader == kRainSh && postDashIntent.materialDirectPropsNeeded,
        "Scenario F.3 Layer 1 shader and Layer 2 _BaseColor.a both resume cleanly");

  // 4. Incompatible external override still suspends everything even if gameReplacingSlot0 was set.
  mi.gameReplacingSlot0 = true;
  mi.externalMaterialOverride = true;
  auto extIntent = ComposeMaterialIntent(mi);
  Check(!extIntent.preserveCurrentSlot0 && !extIntent.writeDirectToCurrentSlot0 && !extIntent.needsClone,
        "Scenario F.4 externalMaterialOverride takes precedence over gameReplacingSlot0");

  std::puts("PASS Scenario F: Game MeshMaterialController (_VFXInstance) & MaterialSwitch coexistence");
}

}  // namespace

int main() {
  TestVisibilityTruthTable();
  TestScenarioA_DissolvePlusBodyRainFlow();
  TestScenarioB_MaterialSwitchAndExternalOverride();
  TestScenarioCAndD_PerDrawAndFullRestore();
  TestScenarioE_DynamicPropsAndCloneSafety();
  TestScenarioF_GameMeshMaterialControllerCoexistence();
  std::puts("ALL RENDERER COMPOSITOR CORE SMOKE TESTS PASSED!");
  return 0;
}
