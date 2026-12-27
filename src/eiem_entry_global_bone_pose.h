#pragma once
#include <deque>
namespace Entry {
namespace RuntimeCharacterSurface {
bool IsAllowedCharacterOrNpcHelper(void* hlp) noexcept;
}
#ifndef EIEM_GLOBAL_CLOTH_TYPES_DEFINED
namespace RuntimeGlobalCloth {
void CompleteMasterJob() noexcept;
bool IsDrivenBone(void* tr) noexcept;
}
#endif

// Runtime engine for global anti-clipping auxiliary bone pose rules
// (`scope=global`, `target=game.character.bone_pose`, script_version=3).
//
// Features:
//  - Works across normal overworld/UI characters, spawned Stage stand-ins, and
//    Stage DisplayPose live-takeover actors.
//  - Extracts exact T-Pose/Bind-Pose local rest transforms from Mesh.bindposes
//    (with live ReadPose fallback for unskinned helper/aim bones).
//  - Strict local-Mod priority isolation: skips any bone already owned by a
//    per-Mod `[Rule...]` (`RuntimeBones::bones`) so hand-tuned skin Mod rules
//    are never overwritten or double-applied.
namespace RuntimeGlobalBonePoses {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using EiemAuthorBoneAnimation::Rotation;
using EiemAuthorBoneAnimation::TransformSample;

struct Api {
  void* getBindposes = nullptr;
  void* getPos = nullptr;
  void* getRot = nullptr;
  void (*getLossyScaleIcall)(void*, float*) = nullptr;
  bool bound = false;
} api;

void Bind(void** assemblies, size_t count) noexcept {
  if (api.bound) return;
  try {
    if (auto mesh = FindClass("UnityEngine", "Mesh", assemblies, count)) {
      api.getBindposes = Exact(mesh, "get_bindposes", {}, "UnityEngine.Matrix4x4[]", false);
    }
    if (auto tr = FindClass("UnityEngine", "Transform", assemblies, count)) {
      api.getPos = Exact(tr, "get_position", {}, "UnityEngine.Vector3", false);
      api.getRot = Exact(tr, "get_rotation", {}, "UnityEngine.Quaternion", false);
    }
    if (il2cpp_resolve_icall) {
      api.getLossyScaleIcall = reinterpret_cast<void (*)(void*, float*)>(
          il2cpp_resolve_icall("UnityEngine.Transform::get_lossyScale_Injected(UnityEngine.Vector3&)"));
    }
    api.bound = true;
    Log("[GLOBAL-BONE-POSE-READY] bindposesApi=%d worldApi=%d lossyIcall=%d mode=chain-pose+gly-root-hinge",
        int(api.getBindposes != nullptr), int(api.getPos != nullptr && api.getRot != nullptr),
        int(api.getLossyScaleIcall != nullptr));
  } catch (const std::exception& error) {
    Log("[GLOBAL-BONE-POSE-GAP] bind=%s", error.what());
  }
}

using EiemMath3D::IdentityMat4;
using EiemMath3D::InvertAffineMat4;
using EiemMath3D::Mat4;
using EiemMath3D::Mat4Pos;
using EiemMath3D::Mat4Rot;
using EiemMath3D::MulMat4;
using EiemMath3D::TrsToMat4;

inline bool DecomposeMat4(const Mat4& mat, TransformSample& out) noexcept {
  EiemMath3D::Vec3 pos{}, scale{};
  EiemMath3D::Quat rot{};
  if (!EiemMath3D::DecomposeMat4ToTrs(mat, pos, rot, scale)) return false;
  out = {pos[0], pos[1], pos[2], rot[0], rot[1], rot[2], rot[3], scale[0], scale[1], scale[2]};
  return true;
}

struct SmrBindTable {
  std::map<void*, Mat4> bones;
  std::optional<Mat4> smrInRoot;
};
using BindPoseTables = std::vector<SmrBindTable>;

inline BindPoseTables CollectRootBindMatrices(void* rootGo) noexcept {
  BindPoseTables result;
  if (!api.getBindposes || !Alive(rootGo) || !FullResourceReload::api.components ||
      !RuntimeGameBones::api.skinType.Get() || !RuntimeShapes::api.bones)
    return result;
  try {
    void* rootTr = FullResourceReload::api.goTransform ? Call(FullResourceReload::api.goTransform, rootGo) : nullptr;
    unsigned char inactive = 1;
    void* args[] = {RuntimeGameBones::api.skinType.Get(), &inactive};
    auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
    std::unordered_set<void*> seenMeshes;
    std::unordered_set<void*> coveredBones;
    for (auto skin : FullResourceReload::ReferenceArray(arr.Get())) {
      if (!Alive(skin)) continue;
      auto mesh = RuntimeShapes::SourceMesh(skin);
      if (!Alive(mesh) || !seenMeshes.insert(mesh).second) continue;
      std::vector<void*> bones;
      if (RuntimeGameBones::DisplayPose::hasInstalled.load(std::memory_order_relaxed)) {
        if (auto instIt = RuntimeGameBones::DisplayPose::installed.find(skin);
            instIt != RuntimeGameBones::DisplayPose::installed.end() &&
            instIt->second->installed && instIt->second->native.Get()) {
          bones = FullResourceReload::ReferenceArray(instIt->second->native.Get());
        }
      }
      if (bones.empty()) {
        auto bonesArr = Ref::Make(Call(RuntimeShapes::api.bones, skin), false);
        bones = FullResourceReload::ReferenceArray(bonesArr.Get());
      }
      if (bones.empty()) continue;
      bool introducesNewBone = false;
      for (void* b : bones) {
        if (b && !coveredBones.count(b)) { introducesNewBone = true; break; }
      }
      if (!introducesNewBone) continue;
      auto bpArr = Ref::Make(Call(api.getBindposes, mesh), false);
      size_t bpCount = 0;
      if (!bpArr.Get() || !ArrayLength(bpArr.Get(), &bpCount) || bpCount != bones.size()) continue;
      std::vector<Mat4> mats(bpCount);
      if (!CopyRaw(reinterpret_cast<char*>(bpArr.Get()) + 32, mats.data(), bpCount * sizeof(Mat4))) continue;
      SmrBindTable tbl;
      for (size_t i = 0; i < bones.size(); ++i) {
        if (bones[i]) {
          tbl.bones.try_emplace(bones[i], mats[i]);
          coveredBones.insert(bones[i]);
        }
      }
      if (!tbl.bones.empty()) {
        if (Alive(rootTr) && UnityApi::componentTransform && FullResourceReload::api.parent) {
          void* skinTr = Call(UnityApi::componentTransform, skin);
          if (Alive(skinTr)) {
            std::vector<void*> chainToRoot;
            std::unordered_set<void*> seenAnc;
            void* cur = skinTr;
            bool staticContainer = true;
            for (int hop = 0; hop < 16 && Alive(cur) && cur != rootTr; ++hop) {
              if (!seenAnc.insert(cur).second || tbl.bones.count(cur) || coveredBones.count(cur)) {
                staticContainer = false;
                break;
              }
              if (RuntimeShapes::api.name) {
                const auto leaf = EiemRigProfile::NormalizeKey(String(Call(RuntimeShapes::api.name, cur)));
                if (leaf.rfind("bip", 0) == 0) {
                  staticContainer = false;
                  break;
                }
              }
              chainToRoot.push_back(cur);
              cur = Call(FullResourceReload::api.parent, cur);
            }
            if (staticContainer && cur == rootTr) {
              Mat4 acc = IdentityMat4();
              for (auto it = chainToRoot.rbegin(); it != chainToRoot.rend(); ++it) {
                acc = MulMat4(acc, TrsToMat4(RuntimeGameBones::ReadPose(*it)));
              }
              Mat4 checkInv;
              if (InvertAffineMat4(acc, checkInv)) tbl.smrInRoot = acc;
            }
          }
        }
        result.push_back(std::move(tbl));
      }
    }
  } catch (...) {}
  return result;
}

inline bool TryBindRootMat4(void* boneTr, const BindPoseTables& smrBinds, Mat4& out) noexcept {
  if (smrBinds.empty() || !Alive(boneTr)) return false;
  for (const auto& tbl : smrBinds) {
    if (!tbl.smrInRoot) continue;
    auto bIt = tbl.bones.find(boneTr);
    if (bIt == tbl.bones.end()) continue;
    Mat4 invBone;
    if (!InvertAffineMat4(bIt->second, invBone)) continue;
    out = MulMat4(*tbl.smrInRoot, invBone);
    return true;
  }
  return false;
}

inline bool TryBindRelativeMat4(void* refTr, void* boneTr, const BindPoseTables& smrBinds, Mat4& out) noexcept {
  if (smrBinds.empty() || !Alive(refTr) || !Alive(boneTr)) return false;
  for (const auto& tbl : smrBinds) {
    auto rIt = tbl.bones.find(refTr);
    if (rIt == tbl.bones.end()) continue;
    auto bIt = tbl.bones.find(boneTr);
    if (bIt == tbl.bones.end()) continue;
    Mat4 invBone;
    if (!InvertAffineMat4(bIt->second, invBone)) continue;
    out = MulMat4(rIt->second, invBone);
    return true;
  }
  return false;
}

inline bool TryBindLocalPose(void* boneTr, const BindPoseTables& smrBinds, TransformSample& out) noexcept {
  if (smrBinds.empty() || !FullResourceReload::api.parent) return false;
  try {
    auto parentTr = Call(FullResourceReload::api.parent, boneTr);
    if (!Alive(parentTr)) return false;
    Mat4 localMat;
    if (!TryBindRelativeMat4(parentTr, boneTr, smrBinds, localMat)) return false;
    return DecomposeMat4(localMat, out);
  } catch (...) {
    return false;
  }
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void CollectRootBindLocalPoses(void* rootGo,
                                      std::map<void*, TransformSample>& out) noexcept {
  out.clear();
  const auto smrBinds = CollectRootBindMatrices(rootGo);
  if (smrBinds.empty()) return;
  for (const auto& smrMap : smrBinds) {
    for (const auto& [boneTr, mat] : smrMap.bones) {
      if (!Alive(boneTr) || out.count(boneTr)) continue;
      TransformSample rest{};
      if (TryBindLocalPose(boneTr, smrBinds, rest)) {
        out.emplace(boneTr, rest);
      }
    }
  }
}

struct Binding {
  std::string package;
  const EiemControlProgram::GlobalBonePoseRule* rule = nullptr;
  Ref root;
  Ref target;
  Ref source;
  Ref source2;
  std::vector<size_t> ancestorIndices;
  std::string targetLeafLower;
  TransformSample targetRest{};
  Rotation sourceRest{0.f, 0.f, 0.f, 1.f};
  Rotation source2Rest{0.f, 0.f, 0.f, 1.f};
  bool authoredPhysics = false;
  bool inClothChain = false;
  bool clothMoving = false;
  uint8_t clothBackends = 0;
  bool ownedByAuthorMod = false;
  uint64_t checkedBoneOwnerRev = ~uint64_t(0);
  std::vector<double> inputs;
  uint64_t checkedRevision = ~uint64_t(0);
  uint64_t checkedGlobalRevision = ~uint64_t(0);
  uint64_t checkedPointerRev = ~uint64_t(0);
  size_t stageActiveSlot = SIZE_MAX;
  size_t customAnimSlot = SIZE_MAX;
  size_t authoredPhysSlot = SIZE_MAX;
  size_t storyActiveSlot = SIZE_MAX;
  size_t inClothChainSlot = SIZE_MAX;
  std::optional<TransformSample> applied;
  std::optional<TransformSample> displayApplied;
  bool reported = false;
  bool failed = false;
};

struct ChainLinkBinding {
  Ref bone;
  std::string leafLower;
  TransformSample restPose{};
  EiemChainPose::LinkSpec spec;
  bool authoredPhysics = false;
  bool inClothChain = false;
  bool clothMoving = false;
  uint8_t clothBackends = 0;
  bool markedActive = false;
  std::optional<TransformSample> applied;
  std::optional<TransformSample> displayApplied;
  bool failed = false;
};

struct ChainStrandBinding {
  Ref parent;
  std::vector<size_t> ancestorIndices;
  EiemChainPose::Vec3 bindParentScale{1.f, 1.f, 1.f};
  std::array<EiemChainPose::Quat, EiemChainPose::kMaxDrivers> bindParentRotInFrame{};
  std::array<uint8_t, EiemChainPose::kMaxDrivers> parentIsDriverRoot{};
  EiemChainPose::ChainRootSpec rootSpec;
  float azimuth = 0.f;
  float heightAboveRef = 0.f;
  size_t neighborPrev = SIZE_MAX;
  size_t neighborNext = SIZE_MAX;
  float neighborPrevCos = 0.f;
  float neighborNextCos = 0.f;
  bool anyAuthoredPhysics = false;
  bool anyInClothChain = false;
  bool ownedByAuthorMod = false;
  EiemChainPose::Vec3 prevParentPosW{0.f, 0.f, 0.f};
  bool hasPrevParentPosW = false;
  EiemChainPose::Vec3 prevDisplayParentPosW{0.f, 0.f, 0.f};
  bool hasPrevDisplayParentPosW = false;
  std::vector<ChainLinkBinding> links;
  std::vector<EiemChainPose::LinkSpec> linkSpecs;
  std::vector<EiemChainPose::Quat> smoothedRots;
  std::vector<EiemChainPose::Quat> displaySmoothedRots;
  std::vector<EiemChainPose::SolvedLink> scratchSolved;
};

struct BoundCollider {
  int idxA = -1;
  int idxB = -1;
  EiemChainPose::CapsuleSpec spec;
};

struct BoundDriver {
  int frameRootIdx = -1;
  int limbLeftA = -1, limbLeftB = -1;
  int limbRightA = -1, limbRightB = -1;
  int secLeftA = -1, secLeftB = -1;
  int secRightA = -1, secRightB = -1;
  EiemChainPose::DriverFrame bindFrame;
};

struct ChainRuleInstance {
  std::string package;
  const EiemControlProgram::GlobalBonePoseRule* rule = nullptr;
  Ref rootTr;
  std::vector<Ref> landmarks;
  std::vector<BoundCollider> boundColliders;
  std::vector<BoundDriver> boundDrivers;
  std::vector<int> groundFallbackIdx;
  float groundFallbackDrop = 0.05f;
  float teleportResetSq = 2.25f;
  float bodyScale = 1.f;
  std::vector<double> inputs;
  uint64_t checkedRevision = ~uint64_t(0);
  uint64_t checkedGlobalRevision = ~uint64_t(0);
  uint64_t checkedPointerRev = ~uint64_t(0);
  size_t stageActiveSlot = SIZE_MAX;
  size_t customAnimSlot = SIZE_MAX;
  size_t authoredPhysSlot = SIZE_MAX;
  size_t storyActiveSlot = SIZE_MAX;
  size_t inClothChainSlot = SIZE_MAX;
  EiemChainPose::ChainParams cachedParams[2][2];
  bool cachedParamsValid = false;
  bool cachedStageActive = false, cachedCustomAnim = false, cachedStoryActive = false;
  std::vector<ChainStrandBinding> strands;
  std::vector<void*> scratchLmDst;
  std::vector<EiemChainPose::Vec3> scratchLmPos;
  std::vector<uint8_t> scratchLmOk;
  std::vector<uint8_t> scratchActive;
  std::vector<std::array<float, EiemChainPose::kMaxDrivers>> scratchDrvLift;
  std::vector<float> scratchRingBuf;
  bool strandFlagsReady = false;
  bool hasCombo[2][2]{};
  uint64_t checkedBoneOwnerRev = ~uint64_t(0);
  bool anyApplied = false;
  bool anyDisplayApplied = false;
  int lastSolveFrame = -1;
  bool reported = false;
  bool failed = false;
};

struct InteractiveBoneNode {
  Ref bone;
  Ref parent;
  TransformSample restPose{0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f};
  EiemMath3D::Vec3 aimLocal{0.f, 1.f, 0.f};
  float effLen = 0.15f;
  bool clothMoving = false;
  uint8_t clothBackends = 0;
  bool hasApplied = false;
  bool hasDisplayApplied = false;
  Rotation lastBaseRot{0.f, 0.f, 0.f, 1.f};
  Rotation lastWrittenRot{0.f, 0.f, 0.f, 1.f};
  std::array<float, 3> lastBasePos{0.f, 0.f, 0.f};
  std::array<float, 3> lastWrittenPos{0.f, 0.f, 0.f};
  Rotation lastDispBaseRot{0.f, 0.f, 0.f, 1.f};
  Rotation lastDispWrittenRot{0.f, 0.f, 0.f, 1.f};
  std::array<float, 3> lastDispBasePos{0.f, 0.f, 0.f};
  std::array<float, 3> lastDispWrittenPos{0.f, 0.f, 0.f};
};

struct InteractiveBinding {
  std::string package;
  const EiemControlProgram::GlobalBonePoseRule* rule = nullptr;
  Ref root;
  std::vector<InteractiveBoneNode> chain;
  std::vector<size_t> ancestorIndices;
  bool authoredPhysics = false;
  bool inClothChain = false;
  bool clothMoving = false;
  uint8_t clothBackends = 0;
  bool ownedByAuthorMod = false;
  uint64_t checkedBoneOwnerRev = ~uint64_t(0);
  std::vector<double> inputs;
  uint64_t checkedRevision = ~uint64_t(0);
  uint64_t checkedGlobalRevision = ~uint64_t(0);
  uint64_t checkedPointerRev = ~uint64_t(0);
  size_t stageActiveSlot = SIZE_MAX;
  size_t customAnimSlot = SIZE_MAX;
  size_t authoredPhysSlot = SIZE_MAX;
  size_t storyActiveSlot = SIZE_MAX;
  size_t inClothChainSlot = SIZE_MAX;
  EiemMath3D::Quat smoothedLookDelta{0.f, 0.f, 0.f, 1.f};
  EiemMath3D::Quat displaySmoothedLookDelta{0.f, 0.f, 0.f, 1.f};
  int lastSmoothFrame = -1;
  int lastDisplaySmoothFrame = -1;
  bool anyApplied = false;
  bool anyDisplayApplied = false;
  int lastSolveFrame = -1;
  bool reported = false;
  bool failed = false;
};

struct RootCache {
  Ref root;
  std::string character;
  std::vector<Ref> sharedAncestors;
  std::vector<Binding> bindings;
  std::vector<ChainRuleInstance> chainRules;
  std::vector<InteractiveBinding> interactiveBindings;
  bool hasClothOnlyChainRules = false;
  bool hasAnyNonCustomRule = false;
  bool cachedNonCustomActive = false;
  uint64_t cachedNonCustomRev = ~uint64_t(0);
  bool isUiModel = false;
  bool anyAppliedState = false;
  size_t lastClothBoneCount = 0;
  int lastPreSolveFrame = -1;
  int lastChainSolveFrame = -1;
  bool lastChainSolveWasPostPose = false;
  std::set<void*> lastDisplayAnimKeyed;
  bool HasAny() const noexcept { return !bindings.empty() || !chainRules.empty() || !interactiveBindings.empty(); }
};

struct SourceRotCache {
  static constexpr size_t kCap = 8;
  std::array<std::pair<void*, Rotation>, kCap> entries{};
  size_t count = 0;
  Rotation Read(void* tr) {
    for (size_t i = 0; i < count; ++i) {
      if (entries[i].first == tr) return entries[i].second;
    }
    const auto rot = RuntimeBones::ReadLocalRot(tr);
    if (count < kCap) entries[count++] = {tr, rot};
    return rot;
  }
};

struct SavedRestEntry {
  Ref root;
  std::map<void*, TransformSample> poses;
  bool completeTPose = false;
};
std::map<void*, SavedRestEntry> savedSpawnedRestPoses;
uint64_t seenSceneRev = ~uint64_t(0);

std::map<void*, RootCache> roots;
std::unordered_set<void*> ownedTargetTransforms;
std::unordered_set<void*> activeChainTransforms;
size_t totalBindings = 0;
bool anyRootHasAppliedState = false;
uint64_t seenControlsRev = ~uint64_t(0);
uint64_t seenGlobalBonePoseRev = ~uint64_t(0);
uint64_t seenOwnerRev = ~uint64_t(0);
uint64_t seenMaterialCloneRev = ~uint64_t(0);
uint64_t seenStageSpawnRev = ~uint64_t(0);
uint64_t seenNpcOverlayRev = ~uint64_t(0);
uint64_t lastReconcileCustomAnimSig = 0;
int lastPreClothFrame = -1;
int lastMagicaPreFrame = -1;
int lastPostPoseFrame = -1;
int lastReconcileFrame = -100;
int lastDtFrame = -1;
std::chrono::steady_clock::time_point lastDtClock{};
float currentDt = 1.f / 60.f;

float UpdateFrameDt(int frame) noexcept {
  if (frame == lastDtFrame) return currentDt;
  const auto now = std::chrono::steady_clock::now();
  if (lastDtFrame >= 0) {
    const float sec = std::chrono::duration<float>(now - lastDtClock).count();
    currentDt = std::clamp(sec, 1.f / 240.f, 0.1f);
  } else {
    currentDt = 1.f / 60.f;
  }
  lastDtClock = now;
  lastDtFrame = frame;
  return currentDt;
}

bool IsRuntimeGlobalClothComponent(void* component) noexcept {
  return component && GameAnimationCloth::IsGlobalClothComponent(component);
}

bool OwnsTransform(void* tr) noexcept {
  return tr && (ownedTargetTransforms.count(tr) != 0 || activeChainTransforms.count(tr) != 0);
}

void EnsureBoneReadMethods() noexcept {
  RuntimeBones::BindMethods();
  auto klass = RuntimeShapes::api.transformClass;
  if (!klass) return;
  if (!RuntimeBones::methods.getRotation)
    RuntimeBones::methods.getRotation = Exact(klass, "get_localRotation", {}, "UnityEngine.Quaternion", false);
  if (!RuntimeBones::methods.getPosition)
    RuntimeBones::methods.getPosition = Exact(klass, "get_localPosition", {}, "UnityEngine.Vector3", false);
  if (!RuntimeBones::methods.getScale)
    RuntimeBones::methods.getScale = Exact(klass, "get_localScale", {}, "UnityEngine.Vector3", false);
  if (!api.getPos) api.getPos = Exact(klass, "get_position", {}, "UnityEngine.Vector3", false);
  if (!api.getRot) api.getRot = Exact(klass, "get_rotation", {}, "UnityEngine.Quaternion", false);
}

void RestoreCache(RootCache& cache, bool saveRest = true) noexcept {
  if (!RuntimeShapes::managedAlive) return;
  try {
    RuntimeBones::BindMethods();
    for (auto& b : cache.bindings) {
      if (!b.applied) continue;
      auto tr = b.target.Get();
      if (Alive(tr) && !RuntimeBones::OwnsTransformFast(tr)) {
        try { RuntimeBones::Write(tr, b.targetRest); } catch (...) {}
      }
      b.applied.reset();
    }
    for (auto& cr : cache.chainRules) {
      cr.anyApplied = false;
      cr.anyDisplayApplied = false;
      for (auto& st : cr.strands) {
        st.smoothedRots.clear();
        st.displaySmoothedRots.clear();
        for (auto& lk : st.links) {
          lk.displayApplied.reset();
          auto tr = lk.bone.Get();
          if (lk.markedActive) {
            if (tr) activeChainTransforms.erase(tr);
            lk.markedActive = false;
          }
          if (!lk.applied) continue;
          if (Alive(tr) && !RuntimeBones::OwnsTransformFast(tr)) {
            try { RuntimeBones::WriteLocalPosRot(tr, lk.restPose); } catch (...) {}
          }
          lk.applied.reset();
        }
      }
    }
    for (auto& ib : cache.interactiveBindings) {
      ib.anyApplied = false;
      ib.anyDisplayApplied = false;
      ib.smoothedLookDelta = {0.f, 0.f, 0.f, 1.f};
      ib.displaySmoothedLookDelta = {0.f, 0.f, 0.f, 1.f};
      for (auto& nd : ib.chain) {
        if (nd.hasApplied) {
          if (auto tr = nd.bone.Get(); Alive(tr) && !RuntimeBones::OwnsTransformFast(tr)) {
            try { RuntimeBones::WriteLocalPosRot(tr, nd.lastBasePos.data(), nd.lastBaseRot.data()); } catch (...) {}
          }
          nd.hasApplied = false;
        }
        nd.hasDisplayApplied = false;
      }
    }
    // Snapshot pristine rest poses before RestoreAll wipes roots on F10 so rebinding a
    // mid-dance stand-in or live character never captures a mid-dance pose as T-pose rest!
    if (saveRest && !RuntimeControls::globalBonePoses.empty()) {
      if (auto rootGo = cache.root.Get(); Alive(rootGo)) {
        auto& saved = savedSpawnedRestPoses[rootGo];
        if (saved.root.Get() != rootGo) {
          saved.poses.clear();
          saved.completeTPose = false;
          saved.root = Ref::Make(rootGo, true);
        }
        for (const auto& b : cache.bindings) {
          if (auto tr = b.target.Get(); Alive(tr)) saved.poses.try_emplace(tr, b.targetRest);
        }
        for (const auto& cr : cache.chainRules) {
          for (const auto& st : cr.strands) {
            for (const auto& lk : st.links) {
              if (auto tr = lk.bone.Get(); Alive(tr)) saved.poses.try_emplace(tr, lk.restPose);
            }
          }
        }
        for (const auto& ib : cache.interactiveBindings) {
          for (const auto& nd : ib.chain) {
            if (auto tr = nd.bone.Get(); Alive(tr)) saved.poses.try_emplace(tr, nd.restPose);
          }
        }
      }
    }
    cache.anyAppliedState = false;
  } catch (...) {}
}

void RestoreCacheNative(RootCache& cache) noexcept {
  if (!RuntimeShapes::managedAlive) return;
  try {
    RuntimeBones::BindMethods();
    for (auto& b : cache.bindings) {
      if (!b.applied) continue;
      auto tr = b.target.Get();
      if (Alive(tr) && !RuntimeBones::OwnsTransformFast(tr)) {
        try { RuntimeBones::Write(tr, b.targetRest); } catch (...) {}
      }
      b.applied.reset();
    }
    for (auto& cr : cache.chainRules) {
      cr.anyApplied = false;
      for (auto& st : cr.strands) {
        st.smoothedRots.clear();
        for (auto& lk : st.links) {
          auto tr = lk.bone.Get();
          if (lk.markedActive) {
            if (tr) activeChainTransforms.erase(tr);
            lk.markedActive = false;
          }
          if (!lk.applied) continue;
          if (Alive(tr) && !RuntimeBones::OwnsTransformFast(tr)) {
            try { RuntimeBones::WriteLocalPosRot(tr, lk.restPose); } catch (...) {}
          }
          lk.applied.reset();
        }
      }
    }
    for (auto& ib : cache.interactiveBindings) {
      ib.anyApplied = false;
      ib.smoothedLookDelta = {0.f, 0.f, 0.f, 1.f};
      for (auto& nd : ib.chain) {
        if (nd.hasApplied) {
          if (auto tr = nd.bone.Get(); Alive(tr) && !RuntimeBones::OwnsTransformFast(tr)) {
            try { RuntimeBones::WriteLocalPosRot(tr, nd.lastBasePos.data(), nd.lastBaseRot.data()); } catch (...) {}
          }
          nd.hasApplied = false;
        }
      }
    }
    // Snapshot pristine rest poses before RestoreAll wipes roots on F10 so rebinding a
    // mid-dance stand-in or live character never captures a mid-dance pose as T-pose rest!
    if (auto rootGo = cache.root.Get(); Alive(rootGo)) {
      auto& saved = savedSpawnedRestPoses[rootGo];
      if (saved.root.Get() != rootGo) {
        saved.poses.clear();
        saved.completeTPose = false;
        saved.root = Ref::Make(rootGo, true);
      }
      for (const auto& b : cache.bindings) {
        if (auto tr = b.target.Get(); Alive(tr)) saved.poses.try_emplace(tr, b.targetRest);
      }
      for (const auto& cr : cache.chainRules) {
        for (const auto& st : cr.strands) {
          for (const auto& lk : st.links) {
            if (auto tr = lk.bone.Get(); Alive(tr)) saved.poses.try_emplace(tr, lk.restPose);
          }
        }
      }
      for (const auto& ib : cache.interactiveBindings) {
        for (const auto& nd : ib.chain) {
          if (auto tr = nd.bone.Get(); Alive(tr)) saved.poses.try_emplace(tr, nd.restPose);
        }
      }
    }
    cache.anyAppliedState = false;
  } catch (...) {}
}

void ClearDisplayForRoot(void* rootGo) noexcept {
  if (!rootGo) return;
  auto it = roots.find(rootGo);
  if (it == roots.end()) return;
  for (auto& b : it->second.bindings) b.displayApplied.reset();
  for (auto& cr : it->second.chainRules) {
    cr.anyDisplayApplied = false;
    for (auto& st : cr.strands) {
      st.displaySmoothedRots.clear();
      st.hasPrevDisplayParentPosW = false;
      for (auto& lk : st.links) lk.displayApplied.reset();
    }
  }
  for (auto& ib : it->second.interactiveBindings) {
    ib.anyDisplayApplied = false;
    ib.displaySmoothedLookDelta = {0.f, 0.f, 0.f, 1.f};
    for (auto& nd : ib.chain) nd.hasDisplayApplied = false;
  }
  it->second.lastDisplayAnimKeyed.clear();
}

void ClearCacheActiveTransforms(RootCache& cache) noexcept {
  for (auto& cr : cache.chainRules) {
    for (auto& st : cr.strands) {
      for (auto& lk : st.links) {
        if (lk.markedActive) {
          if (auto tr = lk.bone.Get()) activeChainTransforms.erase(tr);
          lk.markedActive = false;
        }
      }
    }
  }
}

struct UnmatchedRootEntry {
  Ref root;
  uint64_t controlsRev = ~uint64_t(0);
  uint64_t ownerRev = ~uint64_t(0);
};
std::unordered_map<void*, UnmatchedRootEntry> unmatchedRoots;

void RestoreAll() noexcept {
  for (auto& [rootPtr, cache] : roots) RestoreCache(cache);
  roots.clear();
  unmatchedRoots.clear();
  ownedTargetTransforms.clear();
  activeChainTransforms.clear();
  totalBindings = 0;
  anyRootHasAppliedState = false;
  lastReconcileCustomAnimSig = 0;
  seenOwnerRev = ~uint64_t(0);
  seenMaterialCloneRev = ~uint64_t(0);
  seenStageSpawnRev = ~uint64_t(0);
  lastPreClothFrame = -1;
  lastMagicaPreFrame = -1;
  lastPostPoseFrame = -1;
}

void AddRootToOwnedSet(const RootCache& cache) noexcept {
  totalBindings += cache.bindings.size();
  for (const auto& b : cache.bindings) {
    if (auto tr = b.target.Get(); Alive(tr) && !RuntimeBones::OwnsTransformFast(tr))
      ownedTargetTransforms.insert(tr);
  }
  for (const auto& cr : cache.chainRules) {
    for (const auto& st : cr.strands) {
      totalBindings += st.links.size();
      for (const auto& lk : st.links) {
        if (lk.markedActive) {
          if (auto tr = lk.bone.Get(); Alive(tr)) activeChainTransforms.insert(tr);
        }
      }
    }
  }
  totalBindings += cache.interactiveBindings.size();
}

void RebuildOwnedSet() noexcept {
  ownedTargetTransforms.clear();
  activeChainTransforms.clear();
  totalBindings = 0;
  for (const auto& [rootPtr, cache] : roots) {
    AddRootToOwnedSet(cache);
  }
}

void PruneDeadRoots() noexcept {
  if (!RuntimeShapes::enabled || !RuntimeShapes::Main() ||
      (roots.empty() && savedSpawnedRestPoses.empty() && unmatchedRoots.empty())) return;
  bool removedAny = false;
  for (auto it = roots.begin(); it != roots.end();) {
    if (!Alive(it->second.root.Get())) {
      ClearCacheActiveTransforms(it->second);
      it = roots.erase(it);
      removedAny = true;
    } else {
      ++it;
    }
  }
  for (auto it = savedSpawnedRestPoses.begin(); it != savedSpawnedRestPoses.end();) {
    if (!Alive(it->second.root.Get())) it = savedSpawnedRestPoses.erase(it);
    else ++it;
  }
  for (auto it = unmatchedRoots.begin(); it != unmatchedRoots.end();) {
    if (it->second.root.Get() != it->first || !Alive(it->first)) it = unmatchedRoots.erase(it);
    else ++it;
  }
  if (removedAny) {
    RebuildOwnedSet();
    if (roots.empty()) anyRootHasAppliedState = false;
  }
}

void OwnerReleasing(void* rootGo) noexcept {
  if (!rootGo) return;
  unmatchedRoots.erase(rootGo);
  auto containsSafe = [&](void* child) noexcept -> bool {
    if (!child) return false;
    if (child == rootGo) return true;
    try { return FullResourceReload::RootContains(rootGo, child); } catch (...) { return false; }
  };
  bool erased = false;
  for (auto it = roots.begin(); it != roots.end();) {
    void* r = it->second.root.Get();
    if (it->first == rootGo || !Alive(r) || containsSafe(r)) {
      if (Alive(r)) RestoreCache(it->second, false);
      else ClearCacheActiveTransforms(it->second);
      it = roots.erase(it);
      erased = true;
    } else {
      ++it;
    }
  }
  for (auto it = savedSpawnedRestPoses.begin(); it != savedSpawnedRestPoses.end();) {
    void* r = it->second.root.Get();
    if (it->first == rootGo || !Alive(r) || containsSafe(r)) it = savedSpawnedRestPoses.erase(it);
    else ++it;
  }
  if (erased) RebuildOwnedSet();
}

constexpr uint8_t ClothBackendBit(bool isMagica) noexcept {
  return isMagica ? 2u : 1u;
}

void ClassifyRootCloth(void* rootGo, RootCache& cache,
                       const std::vector<GameAnimationCloth::Chain>* preCollectedChains = nullptr) noexcept {
  if (!cache.HasAny() || !Alive(rootGo) || !FullResourceReload::api.goTransform) return;
  try {
    auto rootTr = Call(FullResourceReload::api.goTransform, rootGo);
    if (!Alive(rootTr)) return;
    std::vector<GameAnimationCloth::Chain> ownedChains;
    const auto& allChains = preCollectedChains
                                ? *preCollectedChains
                                : (ownedChains = GameAnimationCloth::Collect(rootGo, rootTr, [](void*) { return true; }, true));
    // Pre-filter out EFF's own RuntimeGlobalCloth (e.g. EFF_Secondary_Physics breast cloth on Bip001_Spine2)
    // so it NEVER falsely flags vanilla hair/coats/sleeves as skin-mod `authored_physics`!
    std::vector<uint8_t> isGlobalCloth(allChains.size(), 0);
    std::set<void*> authoredClothRoots;
    for (size_t ci = 0; ci < allChains.size(); ++ci) {
      const auto& chain = allChains[ci];
      if (chain.isGlobalCloth || IsRuntimeGlobalClothComponent(chain.component.Get())) {
        isGlobalCloth[ci] = 1;
        continue;
      }
      if (!chain.authored) continue;
      for (const auto& rootRef : chain.roots) {
        if (void* rTr = rootRef.Get(); Alive(rTr)) authoredClothRoots.insert(rTr);
      }
    }
    // Pure topological provenance (zero hardcoded bone-name prefixes): a target bone is
    // authored physics if it is actually moved/rooted by a skin-mod authored cloth chain
    // (strictly obeying `chain.ignored`!), OR is a dedicated auxiliary parent whose direct
    // children are all skin-mod authored cloth roots.
    auto isDedicatedAuthoredAimParent = [&](void* boneTr) -> bool {
      if (authoredClothRoots.empty() || !FullResourceReload::api.childCount || !FullResourceReload::api.getChild)
        return false;
      const int childCount = Scalar<int>(FullResourceReload::api.childCount, boneTr);
      if (childCount <= 0) return false;
      for (int i = 0; i < childCount; ++i) {
        int idx = i;
        void* args[] = {&idx};
        void* ch = Call(FullResourceReload::api.getChild, boneTr, args);
        if (!Alive(ch) || !authoredClothRoots.count(ch)) return false;
      }
      return true;
    };
    auto classifyBone = [&](void* boneTr, bool& outAuthored, bool& outInChain, bool& outMoving,
                            uint8_t& backends) {
      backends = 0;
      outAuthored = false;
      outInChain = false;
      outMoving = false;
      if (!Alive(boneTr)) return;
      for (size_t ci = 0; ci < allChains.size(); ++ci) {
        if (isGlobalCloth[ci]) continue;
        const auto& chain = allChains[ci];
        const bool m = GameAnimationCloth::MayMove(chain, boneTr);
        const bool r = GameAnimationCloth::IsClothRoot(chain, boneTr, true);
        if (m) { outMoving = true; outInChain = true; }
        if (r) outInChain = true;
        if (m || r) backends |= ClothBackendBit(chain.backend == GameAnimationCloth::Backend::Magica);
        if (chain.authored && (m || r)) outAuthored = true;
      }
      if (!outAuthored && isDedicatedAuthoredAimParent(boneTr)) outAuthored = true;
    };
    for (auto& b : cache.bindings) {
      classifyBone(b.target.Get(), b.authoredPhysics, b.inClothChain, b.clothMoving, b.clothBackends);
    }
    for (auto& ib : cache.interactiveBindings) {
      ib.authoredPhysics = false;
      ib.inClothChain = false;
      ib.clothMoving = false;
      ib.clothBackends = 0;
      for (size_t ni = 0; ni < ib.chain.size(); ++ni) {
        auto& nd = ib.chain[ni];
        bool na = false, niChain = false, nm = false;
        uint8_t nb = 0;
        classifyBone(nd.bone.Get(), na, niChain, nm, nb);
        nd.clothMoving = nm;
        nd.clothBackends = nb;
        if (na) ib.authoredPhysics = true;
        if (niChain) ib.inClothChain = true;
        ib.clothBackends |= nb;
        if (ni + 1 == ib.chain.size()) ib.clothMoving = nm;
      }
    }
    for (auto& cr : cache.chainRules) {
      cr.strandFlagsReady = false;
      for (auto& st : cr.strands) {
        st.anyAuthoredPhysics = false;
        st.anyInClothChain = false;
        for (auto& lk : st.links) {
          classifyBone(lk.bone.Get(), lk.authoredPhysics, lk.inClothChain, lk.clothMoving, lk.clothBackends);
          if (lk.authoredPhysics) st.anyAuthoredPhysics = true;
          if (lk.inClothChain) st.anyInClothChain = true;
        }
      }
    }
    size_t clothBones = 0;
    for (size_t ci = 0; ci < allChains.size(); ++ci) {
      if (isGlobalCloth[ci]) continue;
      clothBones += allChains[ci].roots.size() + allChains[ci].moving.size();
    }
    cache.lastClothBoneCount = clothBones;
  } catch (...) {}
}

void BindRoot(void* rootGo, const std::string& character,
              const std::vector<PreScannedBone>* preScanned = nullptr,
              const std::map<void*, TransformSample>* preRestPoses = nullptr,
              bool preRestIsCompleteTPose = false) noexcept;

void RefreshRootCloth(void* rootGo) noexcept {
  if (!rootGo) return;
  if (seenControlsRev != RuntimeControls::revision) {
    RestoreAll();
    seenControlsRev = RuntimeControls::revision;
    return;
  }
  auto it = roots.find(rootGo);
  if (it == roots.end()) return;
  const size_t prevCount = it->second.lastClothBoneCount;
  ClassifyRootCloth(rootGo, it->second);
  // If a cloth_only chain_pose rule exists and a real non-GlobalCloth cloth component was added,
  // rebind while preserving previously captured bind-rest poses so mid-dance poses are never baked as rest!
  if (it->second.hasClothOnlyChainRules && it->second.lastClothBoneCount != prevCount && Alive(rootGo)) {
    const std::string ch = it->second.character;
    std::map<void*, TransformSample> savedRest;
    for (const auto& b : it->second.bindings) {
      if (auto tr = b.target.Get(); Alive(tr)) savedRest[tr] = b.targetRest;
    }
    for (const auto& cr : it->second.chainRules) {
      for (const auto& st : cr.strands) {
        for (const auto& lk : st.links) {
          if (auto tr = lk.bone.Get(); Alive(tr)) savedRest[tr] = lk.restPose;
        }
      }
    }
    for (const auto& ib : it->second.interactiveBindings) {
      for (const auto& nd : ib.chain) {
        if (auto tr = nd.bone.Get(); Alive(tr)) savedRest[tr] = nd.restPose;
      }
    }
    RestoreCache(it->second);
    BindRoot(rootGo, ch, nullptr, savedRest.empty() ? nullptr : &savedRest);
    RebuildOwnedSet();
  }
}

void BindRoot(void* rootGo, const std::string& character,
              const std::vector<PreScannedBone>* preScanned,
              const std::map<void*, TransformSample>* preRestPoses,
              bool preRestIsCompleteTPose) noexcept {
  if (!Alive(rootGo) || !FullResourceReload::api.goTransform || !FullResourceReload::api.childCount ||
      !FullResourceReload::api.getChild || !RuntimeShapes::api.name) {
    return;
  }
  // O(1) pre-indexed character filter BEFORE allocating weak GCHandles, 2048-node BFS, or CollectRootBindMatrices()!
  const auto& matchedRoutes = RuntimeControls::GlobalBonePoseRoutesForCharacter(character);
  if (matchedRoutes.empty()) {
    try {
      auto& entry = unmatchedRoots[rootGo];
      if (entry.root.Get() != rootGo) entry.root = Ref::Make(rootGo, true);
      entry.controlsRev = RuntimeControls::revision;
      entry.ownerRev = FullResourceReload::ownerRevision;
    } catch (...) {}
    return;
  }
  unmatchedRoots.erase(rootGo);
  auto rootTr = Call(FullResourceReload::api.goTransform, rootGo);
  if (!Alive(rootTr)) {
    return;
  }
  RootCache cache;
  try {
    cache.root = Ref::Make(rootGo, true);
  } catch (...) {
    return;
  }
  cache.character = character;
  for (const auto& [k, ui] : FullResourceReload::liveUIModels) {
    if (ui.root.Get() == rootGo) { cache.isUiModel = true; break; }
  }
  try {
    std::vector<PreScannedBone> ownedNodes;
    if (!preScanned) {
      ownedNodes.reserve(256);
      struct QueueItem { void* tr; void* parentTr; std::string prefix; };
      std::vector<QueueItem> queue;
      queue.reserve(256);
      queue.push_back({rootTr, nullptr, ""});
      constexpr size_t kMaxNodes = 2048;
      for (size_t head = 0; head < queue.size() && head < kMaxNodes; ++head) {
        void* node = queue[head].tr;
        void* parentTr = queue[head].parentTr;
        const auto prefix = queue[head].prefix;
        if (!Alive(node)) continue;
        if (head > 0) {
          auto rawName = String(Call(RuntimeShapes::api.name, node));
          // Never traverse into isolated mod companion rigs (__EFF_AnimationRig_*).
          if (rawName.rfind("__EFF_AnimationRig_", 0) == 0) continue;
          auto leafLower = EiemRigProfile::NormalizeKey(rawName);
          auto fullLower = prefix.empty() ? leafLower : (prefix + "/" + leafLower);
          ownedNodes.push_back({node, parentTr, fullLower, leafLower});
          const int count = Scalar<int>(FullResourceReload::api.childCount, node);
          for (int i = 0; i < count && queue.size() < kMaxNodes; ++i) {
            void* args[] = {&i};
            auto child = Call(FullResourceReload::api.getChild, node, args);
            if (Alive(child)) queue.push_back({child, node, fullLower});
          }
        } else {
          const int count = Scalar<int>(FullResourceReload::api.childCount, node);
          for (int i = 0; i < count && queue.size() < kMaxNodes; ++i) {
            void* args[] = {&i};
            auto child = Call(FullResourceReload::api.getChild, node, args);
            if (Alive(child)) queue.push_back({child, rootTr, ""});
          }
        }
      }
    }
    const std::vector<PreScannedBone>& nodes = preScanned ? *preScanned : ownedNodes;
    std::unordered_map<void*, size_t> nodeIndex;
    nodeIndex.reserve(nodes.size() * 2 + 16);
    std::unordered_map<void*, std::vector<size_t>> nodeChildren;
    for (size_t idx = 0; idx < nodes.size(); ++idx) {
      nodeIndex[nodes[idx].tr] = idx;
      if (nodes[idx].parentTr) nodeChildren[nodes[idx].parentTr].push_back(idx);
    }

    std::unordered_map<std::string, void*> exactLeafMap;
    exactLeafMap.reserve(nodes.size() * 2 + 16);
    for (const auto& n : nodes) {
      if (!n.leafLower.empty()) exactLeafMap.emplace(n.leafLower, n.tr);
    }
    auto findBone = [&](const std::string& pattern) -> void* {
      if (pattern.find('*') == std::string::npos && pattern.find('?') == std::string::npos &&
          pattern.find('/') == std::string::npos) {
        if (auto it = exactLeafMap.find(pattern); it != exactLeafMap.end()) return it->second;
      }
      for (const auto& n : nodes) {
        if (EiemControlProgram::GlobalBonePoseRule::MatchesBonePattern(n.fullLower, n.leafLower, pattern))
          return n.tr;
      }
      return nullptr;
    };

    // Only freshly spawned T-pose stand-ins supply a complete skeleton in preRestPoses.
    // Partial target-only snapshots saved on F10/DisplayPose MUST still collect SMR bindposes
    // so driver, collider, landmark, and chain-parent bones never bake a live mid-idle pose!
    const auto bindMats = (preRestPoses && preRestIsCompleteTPose) ? BindPoseTables{} : CollectRootBindMatrices(rootGo);
    std::unordered_map<void*, TransformSample> restLocalCache;
    auto readRest = [&](void* tr) -> TransformSample {
      if (preRestPoses) {
        if (auto pIt = preRestPoses->find(tr); pIt != preRestPoses->end()) return pIt->second;
      }
      if (auto it = restLocalCache.find(tr); it != restLocalCache.end()) return it->second;
      TransformSample sample{};
      if (!TryBindLocalPose(tr, bindMats, sample)) sample = RuntimeGameBones::ReadPose(tr);
      restLocalCache.emplace(tr, sample);
      return sample;
    };

    // Lazily compose exact T-Pose root-space matrices ONLY for bones queried by chain_pose rules!
    // When binding a live character without preRestPoses, anchor skinned bones through SMR
    // invBindPoses (`TryBindRelativeMat4`) so unskinned animated ancestors (e.g. Bip001 mid-idle)
    // never contaminate T-pose capsule/strand calibration!
    void* smrBindAnchor = nullptr;
    if (!bindMats.empty()) {
      std::unordered_map<void*, size_t> smrFreq;
      size_t bestScore = 0;
      for (const auto& tbl : bindMats) {
        const size_t w = tbl.bones.size();
        for (const auto& [bTr, _mat] : tbl.bones) {
          if (!Alive(bTr) || !nodeIndex.count(bTr)) continue;
          const size_t sc = (smrFreq[bTr] += w + 1000);
          if (sc > bestScore) {
            bestScore = sc;
            smrBindAnchor = bTr;
          }
        }
      }
    }
    std::unordered_map<void*, Mat4> restRootMats;
    restRootMats.reserve(nodes.size() / 2 + 16);
    restRootMats[rootTr] = IdentityMat4();
    // Pre-seed smrBindAnchor via static SMR-in-root * invBindPose (immune to live Bip001 idle
    // animation!), falling back to parent-chain composition only if SMR container path is animated.
    if (smrBindAnchor && !restRootMats.count(smrBindAnchor)) {
      Mat4 directAnchor;
      if (TryBindRootMat4(smrBindAnchor, bindMats, directAnchor)) {
        restRootMats[smrBindAnchor] = directAnchor;
      } else {
        std::vector<void*> chain;
        std::unordered_set<void*> seen;
        void* cur = smrBindAnchor;
        for (int hop = 0; hop < 64 && cur && !restRootMats.count(cur) && seen.insert(cur).second; ++hop) {
          auto nIt = nodeIndex.find(cur);
          if (nIt == nodeIndex.end()) break;
          chain.push_back(cur);
          cur = nodes[nIt->second].parentTr;
        }
        Mat4 acc = (cur && restRootMats.count(cur)) ? restRootMats[cur] : IdentityMat4();
        for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
          acc = MulMat4(acc, TrsToMat4(readRest(*it)));
          restRootMats[*it] = acc;
        }
      }
    }
    std::unordered_set<void*> restRootActive;
    std::function<Mat4(void*, int)> getRestRootMatDepth = [&](void* tr, int depth) -> Mat4 {
      if (!tr || depth > 64) return IdentityMat4();
      if (auto it = restRootMats.find(tr); it != restRootMats.end()) return it->second;
      auto nIt = nodeIndex.find(tr);
      if (nIt == nodeIndex.end()) return restRootMats.emplace(tr, IdentityMat4()).first->second;
      if (!restRootActive.insert(tr).second) return IdentityMat4();
      Mat4 result = IdentityMat4();
      bool resolved = false;
      if (!bindMats.empty() && TryBindRootMat4(tr, bindMats, result)) {
        resolved = true;
      }
      if (!resolved && smrBindAnchor && tr != smrBindAnchor && !bindMats.empty()) {
        if (auto aIt = restRootMats.find(smrBindAnchor); aIt != restRootMats.end()) {
          Mat4 relMat;
          if (TryBindRelativeMat4(smrBindAnchor, tr, bindMats, relMat)) {
            result = MulMat4(aIt->second, relMat);
            resolved = true;
          }
        }
      }
      if (!resolved) {
        const auto& n = nodes[nIt->second];
        const Mat4 pMat = n.parentTr ? getRestRootMatDepth(n.parentTr, depth + 1) : IdentityMat4();
        result = MulMat4(pMat, TrsToMat4(readRest(tr)));
      }
      restRootActive.erase(tr);
      restRootMats[tr] = result;
      return result;
    };
    auto getRestRootMat = [&](void* tr) -> Mat4 { return getRestRootMatDepth(tr, 0); };

    std::set<void*> bindClothSet;
    std::set<void*> bindClothMovingSet;
    std::unordered_map<void*, size_t> ancIndexMap;
    auto internAncestor = [&](void* anc) -> size_t {
      auto it = ancIndexMap.find(anc);
      if (it != ancIndexMap.end()) return it->second;
      const size_t idx = cache.sharedAncestors.size();
      cache.sharedAncestors.push_back(Ref::Make(anc, true));
      ancIndexMap.emplace(anc, idx);
      return idx;
    };
    std::vector<GameAnimationCloth::Chain> cachedAllChains;
    bool bindClothCollected = false;
    auto ensureBindClothSet = [&]() {
      if (bindClothCollected) return;
      bindClothCollected = true;
      try {
        cachedAllChains = GameAnimationCloth::Collect(rootGo, rootTr, [](void*) { return true; }, true);
        for (const auto& chain : cachedAllChains) {
          if (chain.isGlobalCloth || IsRuntimeGlobalClothComponent(chain.component.Get())) continue;
          if (chain.backend == GameAnimationCloth::Backend::Magica) {
            for (const auto& r : chain.roots) {
              if (void* tr = r.Get(); Alive(tr)) bindClothSet.insert(tr);
            }
            for (const auto& m : chain.moving) {
              if (void* tr = m.Get(); Alive(tr)) {
                bindClothSet.insert(tr);
                bindClothMovingSet.insert(tr);
              }
            }
            continue;
          }
          std::set<void*> ignoredSet;
          for (const auto& ig : chain.ignored) {
            if (void* tr = ig.Get(); Alive(tr)) ignoredSet.insert(tr);
          }
          // O(N_cloth) top-down BFS from chain.roots via nodeChildren, stopping cleanly at ignored subtrees!
          // Track both cloth roots (bindClothSet) and simulated moving descendants (bindClothMovingSet).
          std::vector<std::pair<void*, bool>> stack;
          for (const auto& r : chain.roots) {
            void* tr = r.Get();
            if (!Alive(tr) || ignoredSet.count(tr)) continue;
            bindClothSet.insert(tr);
            stack.push_back({tr, false});
          }
          while (!stack.empty()) {
            const auto [cur, isMoving] = stack.back();
            stack.pop_back();
            auto chIt = nodeChildren.find(cur);
            if (chIt == nodeChildren.end()) continue;
            for (size_t cni : chIt->second) {
              void* ctr = nodes[cni].tr;
              if (!ctr || ignoredSet.count(ctr)) continue;
              bindClothMovingSet.insert(ctr);
              if (!bindClothSet.insert(ctr).second && isMoving) continue;
              stack.push_back({ctr, true});
            }
          }
        }
      } catch (...) {}
    };

    std::set<void*> claimedTargets;
    std::set<void*> interactiveClaimed;
    auto hasClaimedAncestor = [&](void* boneTr) -> bool {
      if (claimedTargets.empty()) return false;
      auto itIdx = nodeIndex.find(boneTr);
      if (itIdx == nodeIndex.end()) return false;
      void* pCur = nodes[itIdx->second].parentTr;
      for (int up = 0; up < 16 && pCur; ++up) {
        if (claimedTargets.count(pCur)) return true;
        auto pIdx = nodeIndex.find(pCur);
        if (pIdx == nodeIndex.end()) break;
        pCur = nodes[pIdx->second].parentTr;
      }
      return false;
    };
    for (const auto& route : matchedRoutes) {
      if (!route.owner || !route.rule) continue;
      const auto& rule = *route.rule;
      if (!route.MatchesCharacter(character)) continue;

      if (rule.chainPose) {
        using namespace EiemChainPose;
        const auto& cfg = *rule.chainPose;
        const auto* prog = route.owner->program.get();
        if (!prog) continue;
        if (cfg.clothOnly) {
          cache.hasClothOnlyChainRules = true;
        }
        // Always collect cloth topology once per root so moving-cloth parent feedback checks
        // work for both cloth_only and non-cloth_only chain_pose rules!
        ensureBindClothSet();
        auto findBoneOpt = [&](const std::string& pat, const std::string& fb = {}) -> void* {
          if (!pat.empty()) {
            if (void* tr = findBone(pat); Alive(tr)) return tr;
          }
          if (!fb.empty()) {
            if (void* tr = findBone(fb); Alive(tr)) return tr;
          }
          return nullptr;
        };

        auto rootSpacePos = [&](void* tr) -> Vec3 { return Mat4Pos(getRestRootMat(tr)); };
        auto rootSpaceRot = [&](void* tr) -> Quat { return Mat4Rot(getRestRootMat(tr)); };

        // Estimate body scale purely from INI-declared `chain.scale_ref` / `chain.scale_ref_fallback`.
        float bodyScale = 1.f;
        auto tryScaleRef = [&](const std::string& pA, const std::string& pB, float refLen) -> bool {
          if (pA.empty() || pB.empty() || !(refLen > 0.01f)) return false;
          void* aTr = findBone(pA);
          void* bTr = findBone(pB);
          if (!Alive(aTr) || !Alive(bTr)) return false;
          const float dist = Length(Sub(rootSpacePos(bTr), rootSpacePos(aTr)));
          if (dist > 0.05f && dist < 5.0f) {
            bodyScale = std::clamp(dist / refLen, 0.40f, 2.50f);
            return true;
          }
          return false;
        };
        if (!tryScaleRef(cfg.scaleRefA, cfg.scaleRefB, cfg.scaleRefLength)) {
          tryScaleRef(cfg.scaleRefFallbackA, cfg.scaleRefFallbackB, cfg.scaleRefFallbackLength);
        }

        // Resolve INI-declared anchor & stop-ancestor sets (zero hardcoded bone names in DLL!).
        std::set<void*> anchorSet;
        for (const auto& pat : cfg.anchorBones) {
          if (void* tr = findBone(pat); Alive(tr)) anchorSet.insert(tr);
        }
        std::set<void*> stopSet;
        for (const auto& pat : cfg.stopAncestors) {
          if (void* tr = findBone(pat); Alive(tr)) stopSet.insert(tr);
        }
        auto matchesAnchorHierarchy = [&](void* boneTr) -> bool {
          if (anchorSet.empty() && stopSet.empty()) return true;
          void* cur = boneTr;
          for (int up = 0; up < 32 && cur; ++up) {
            if (stopSet.count(cur)) return false;
            if (!anchorSet.empty() && anchorSet.count(cur)) return true;
            auto itIdx = nodeIndex.find(cur);
            if (itIdx == nodeIndex.end()) break;
            cur = nodes[itIdx->second].parentTr;
          }
          return anchorSet.empty() || cfg.allowUnanchored;
        };

        ChainRuleInstance inst;
        inst.package = route.owner->id;
        inst.rule = &rule;
        inst.rootTr = Ref::Make(rootTr, true);
        inst.bodyScale = bodyScale;
        inst.groundFallbackDrop = cfg.groundFallbackDrop;
        inst.teleportResetSq = cfg.teleportResetDist * cfg.teleportResetDist;

        // Deduplicated landmark table for all INI-declared colliders, drivers, and ground fallbacks.
        std::unordered_map<void*, int> landmarkIndex;
        std::set<void*> landmarkSet;
        for (void* tr : anchorSet) landmarkSet.insert(tr);
        for (void* tr : stopSet) landmarkSet.insert(tr);
        auto internLandmark = [&](void* tr) -> int {
          if (!Alive(tr)) return -1;
          landmarkSet.insert(tr);
          auto it = landmarkIndex.find(tr);
          if (it != landmarkIndex.end()) return it->second;
          const int idx = int(inst.landmarks.size());
          inst.landmarks.push_back(Ref::Make(tr, true));
          landmarkIndex.emplace(tr, idx);
          return idx;
        };

        // 1) Resolve INI-declared [Collider*] capsules & build bind-pose calibration set.
        CapsuleSet bindCaps;
        for (const auto& cid : cfg.colliderIds) {
          auto cIt = prog->colliders.find(cid);
          if (cIt == prog->colliders.end()) continue;
          const auto& cdef = cIt->second;
          void* aTr = findBoneOpt(cdef.boneA, cdef.fallbackA);
          void* bTr = findBoneOpt(cdef.boneB, cdef.fallbackB);
          if (!Alive(aTr) || !Alive(bTr)) continue;
          if (inst.boundColliders.size() >= kMaxCapsules) break;
          BoundCollider bc;
          bc.idxA = internLandmark(aTr);
          bc.idxB = internLandmark(bTr);
          bc.spec = cdef.spec;
          bindCaps.caps[bindCaps.count++] = BuildCapsuleFromPoints(rootSpacePos(aTr), rootSpacePos(bTr), cdef.spec, bodyScale);
          inst.boundColliders.push_back(bc);
        }
        for (const auto& pat : cfg.groundFallbackBones) {
          if (void* tr = findBone(pat); Alive(tr)) {
            inst.groundFallbackIdx.push_back(internLandmark(tr));
          }
        }
        if (cfg.groundEnabled) {
          bindCaps.groundY = 0.f;
          bindCaps.hasGround = true;
        }

        // 2) Resolve INI-declared [ChainDriver*] frames (0..kMaxDrivers, 100% generic).
        struct BindDriverBuild {
          void* frameRootTr = nullptr;
          Mat4 invFrameRoot = IdentityMat4();
          Quat frameRootRot = {0.f, 0.f, 0.f, 1.f};
          Vec3 midF{0.f, 0.f, 0.f};
          Vec3 rightF{1.f, 0.f, 0.f};
          Vec3 upF{0.f, 1.f, 0.f};
          Vec3 fwdF{0.f, 0.f, 1.f};
          DriverConfig cfg;
          bool valid = false;
        };
        std::vector<BindDriverBuild> bindDrvBuilds;
        for (const auto& did : cfg.driverIds) {
          auto dIt = prog->chainDrivers.find(did);
          if (dIt == prog->chainDrivers.end()) continue;
          const auto& ddef = dIt->second;
          void* rootFTr = findBone(ddef.frameRoot);
          void* fLeftTr = findBone(ddef.frameLeft);
          void* fRightTr = findBone(ddef.frameRight);
          void* lLA = findBone(ddef.limbLeftA);
          void* lLB = findBone(ddef.limbLeftB);
          void* lRA = findBone(ddef.limbRightA);
          void* lRB = findBone(ddef.limbRightB);
          if (!Alive(rootFTr) || !Alive(fLeftTr) || !Alive(fRightTr) ||
              !Alive(lLA) || !Alive(lLB) || !Alive(lRA) || !Alive(lRB))
            continue;
          if (inst.boundDrivers.size() >= kMaxDrivers) break;

          BindDriverBuild bdb;
          bdb.frameRootTr = rootFTr;
          bdb.cfg = ddef.cfg;
          if (nodeIndex.count(rootFTr)) InvertAffineMat4(getRestRootMat(rootFTr), bdb.invFrameRoot);
          bdb.frameRootRot = rootSpaceRot(rootFTr);
          auto frameSpaceMat = [&](void* tr) -> Mat4 {
            if (!Alive(tr) || tr == rootFTr) return IdentityMat4();
            Mat4 direct;
            if (!bindMats.empty() && TryBindRelativeMat4(rootFTr, tr, bindMats, direct)) return direct;
            if (nodeIndex.count(tr)) return MulMat4(bdb.invFrameRoot, getRestRootMat(tr));
            return IdentityMat4();
          };
          const Vec3 pFL = Mat4Pos(frameSpaceMat(fLeftTr));
          const Vec3 pFR = Mat4Pos(frameSpaceMat(fRightTr));
          bdb.midF = Scale(Add(pFL, pFR), 0.5f);
          bdb.rightF = NormalizeVec(Sub(pFR, pFL), {1.f, 0.f, 0.f});

          void* dLTr = findBoneOpt(ddef.frameDownLeft);
          void* dRTr = findBoneOpt(ddef.frameDownRight);
          void* upRefTr = findBoneOpt(ddef.frameUpRef);
          if (Alive(dLTr) && Alive(dRTr)) {
            const Vec3 downMid = Scale(Add(Mat4Pos(frameSpaceMat(dLTr)), Mat4Pos(frameSpaceMat(dRTr))), 0.5f);
            const Vec3 downRaw = NormalizeVec(Sub(downMid, bdb.midF), {0.f, -1.f, 0.f});
            const Vec3 upRaw = Sub(Scale(downRaw, -1.f), Scale(bdb.rightF, Dot(Scale(downRaw, -1.f), bdb.rightF)));
            bdb.upF = NormalizeVec(upRaw, {0.f, 1.f, 0.f});
          } else if (Alive(upRefTr)) {
            const Vec3 upRef = Sub(Mat4Pos(frameSpaceMat(upRefTr)), bdb.midF);
            bdb.upF = NormalizeVec(Sub(upRef, Scale(bdb.rightF, Dot(upRef, bdb.rightF))), {0.f, 1.f, 0.f});
          } else {
            bdb.upF = NormalizeVec(Sub(Vec3{0.f, 1.f, 0.f}, Scale(bdb.rightF, bdb.rightF[1])), {0.f, 1.f, 0.f});
          }
          bdb.fwdF = NormalizeVec(Cross(bdb.rightF, bdb.upF), {0.f, 0.f, 1.f});

          void* fwdATr = findBoneOpt(ddef.frameFwdA);
          void* fwdBTr = findBoneOpt(ddef.frameFwdB);
          if (!Alive(fwdATr) || !Alive(fwdBTr)) {
            fwdATr = findBoneOpt(ddef.frameFwdFallbackA);
            fwdBTr = findBoneOpt(ddef.frameFwdFallbackB);
          }
          if (Alive(fwdATr) && Alive(fwdBTr)) {
            const Vec3 fwdRefRoot = Sub(rootSpacePos(fwdBTr), rootSpacePos(fwdATr));
            const Vec3 fwdWorld = QuatRotate(bdb.frameRootRot, bdb.fwdF);
            if (Length(fwdRefRoot) > 0.02f && Dot(fwdWorld, fwdRefRoot) < 0.f) {
              bdb.fwdF = Scale(bdb.fwdF, -1.f);
            }
          }

          BoundDriver bd;
          bd.frameRootIdx = internLandmark(rootFTr);
          bd.limbLeftA = internLandmark(lLA);
          bd.limbLeftB = internLandmark(lLB);
          bd.limbRightA = internLandmark(lRA);
          bd.limbRightB = internLandmark(lRB);
          bd.bindFrame.active = true;
          bd.bindFrame.cfg = ddef.cfg;
          bd.bindFrame.frameUp = bdb.upF;
          bd.bindFrame.bindDirL = NormalizeVec(Sub(Mat4Pos(frameSpaceMat(lLB)), Mat4Pos(frameSpaceMat(lLA))), Scale(bdb.upF, -1.f));
          bd.bindFrame.bindDirR = NormalizeVec(Sub(Mat4Pos(frameSpaceMat(lRB)), Mat4Pos(frameSpaceMat(lRA))), Scale(bdb.upF, -1.f));
          bd.bindFrame.curDirL = bd.bindFrame.bindDirL;
          bd.bindFrame.curDirR = bd.bindFrame.bindDirR;

          void* sLA = findBoneOpt(ddef.secondaryLeftA);
          void* sLB = findBoneOpt(ddef.secondaryLeftB);
          void* sRA = findBoneOpt(ddef.secondaryRightA);
          void* sRB = findBoneOpt(ddef.secondaryRightB);
          if (Alive(sLA) && Alive(sLB) && Alive(sRA) && Alive(sRB)) {
            bd.secLeftA = internLandmark(sLA);
            bd.secLeftB = internLandmark(sLB);
            bd.secRightA = internLandmark(sRA);
            bd.secRightB = internLandmark(sRB);
            bd.bindFrame.hasSecondary = true;
            bd.bindFrame.bindSecL = NormalizeVec(Sub(Mat4Pos(frameSpaceMat(sLB)), Mat4Pos(frameSpaceMat(sLA))), Scale(bdb.upF, -1.f));
            bd.bindFrame.bindSecR = NormalizeVec(Sub(Mat4Pos(frameSpaceMat(sRB)), Mat4Pos(frameSpaceMat(sRA))), Scale(bdb.upF, -1.f));
            bd.bindFrame.curSecL = bd.bindFrame.bindSecL;
            bd.bindFrame.curSecR = bd.bindFrame.bindSecR;
          }
          bdb.valid = true;
          bindDrvBuilds.push_back(bdb);
          inst.boundDrivers.push_back(bd);
        }

        inst.inputs.assign(rule.InputCount() + rule.parameters.size(), 0.0);
        size_t slotCursor = 0;
        for (size_t bit = 0; bit < EiemControlProgram::GlobalBoneInputs.size(); ++bit) {
          if (!(rule.reads & (1u << bit))) continue;
          if (bit == 8) inst.stageActiveSlot = slotCursor;
          else if (bit == 9) inst.customAnimSlot = slotCursor;
          else if (bit == 10) inst.authoredPhysSlot = slotCursor;
          else if (bit == 11) inst.storyActiveSlot = slotCursor;
          else if (bit == 12) inst.inClothChainSlot = slotCursor;
          ++slotCursor;
        }

        auto isExcludedTarget = [&](const PreScannedBone& bn) -> bool {
          for (const auto& pat : rule.excludeTargetPatterns) {
            if (EiemControlProgram::GlobalBonePoseRule::MatchesBonePattern(bn.fullLower, bn.leafLower, pat))
              return true;
          }
          return false;
        };

        std::unordered_set<void*> skinnedBones;
        if (!cfg.clothOnly && cfg.skinnedOnly && !bindMats.empty()) {
          for (const auto& tbl : bindMats) {
            for (const auto& [bTr, _mat] : tbl.bones) skinnedBones.insert(bTr);
          }
        }
        auto isSkinnedOrHasSkinnedChild = [&](void* tr) -> bool {
          if (skinnedBones.empty()) return true;
          if (skinnedBones.count(tr)) return true;
          if (auto chIt = nodeChildren.find(tr); chIt != nodeChildren.end()) {
            for (size_t cni : chIt->second) {
              if (skinnedBones.count(nodes[cni].tr)) return true;
            }
          }
          return false;
        };
        Vec3 hubCenter{0.f, 0.f, 0.f};
        if (!bindDrvBuilds.empty() && Alive(bindDrvBuilds[0].frameRootTr)) {
          hubCenter = rootSpacePos(bindDrvBuilds[0].frameRootTr);
        } else if (!anchorSet.empty()) {
          hubCenter = rootSpacePos(*anchorSet.begin());
        }
        auto isRadialContainerHub = [&](void* tr) -> bool {
          if (!cfg.splitRadialHubs) return false;
          auto chIt = nodeChildren.find(tr);
          if (chIt == nodeChildren.end() || chIt->second.size() < 3) return false;
          std::vector<float> azs;
          azs.reserve(chIt->second.size());
          for (size_t cni : chIt->second) {
            const auto& cn = nodes[cni];
            if (landmarkSet.count(cn.tr) || isExcludedTarget(cn)) continue;
            if (cfg.clothOnly && !bindClothSet.count(cn.tr)) continue;
            const Vec3 cp = rootSpacePos(cn.tr);
            const float dx = cp[0] - hubCenter[0];
            const float dz = cp[2] - hubCenter[2];
            if (dx * dx + dz * dz < 1e-4f) continue;
            azs.push_back(std::atan2(dx, dz));
          }
          if (azs.size() < 3) return false;
          std::sort(azs.begin(), azs.end());
          float maxGap = (azs.front() + 2.f * kPi) - azs.back();
          for (size_t k = 1; k < azs.size(); ++k) maxGap = (std::max)(maxGap, azs[k] - azs[k - 1]);
          const float span = 2.f * kPi - maxGap;
          return span > (100.f * kPi / 180.f);
        };

        std::set<void*> candidateRoots;
        for (const auto& n : nodes) {
          if (n.tr == rootTr || n.leafLower.empty()) continue;
          if (landmarkSet.count(n.tr) || claimedTargets.count(n.tr)) continue;
          if (!rule.MatchesTarget(n.fullLower, n.leafLower)) continue;
          if (cfg.clothOnly && !bindClothSet.count(n.tr)) continue;
          if (!cfg.clothOnly && cfg.skinnedOnly && !isSkinnedOrHasSkinnedChild(n.tr)) continue;
          if (!matchesAnchorHierarchy(n.tr)) continue;
          if (isRadialContainerHub(n.tr)) continue;
          candidateRoots.insert(n.tr);
        }

        std::set<void*> ruleClaimed;
        for (size_t ni = 0; ni < nodes.size(); ++ni) {
          const auto& rootNode = nodes[ni];
          if (!candidateRoots.count(rootNode.tr) || ruleClaimed.count(rootNode.tr) || claimedTargets.count(rootNode.tr))
            continue;
          bool ancestorIsCand = false;
          void* pCur = rootNode.parentTr;
          for (int up = 0; up < 16 && pCur; ++up) {
            if (candidateRoots.count(pCur) || ruleClaimed.count(pCur) || claimedTargets.count(pCur)) {
              ancestorIsCand = true;
              break;
            }
            auto pIdx = nodeIndex.find(pCur);
            if (pIdx == nodeIndex.end()) break;
            pCur = nodes[pIdx->second].parentTr;
          }
          if (ancestorIsCand) continue;
          void* chainParentTr = rootNode.parentTr ? rootNode.parentTr : rootTr;
          if (!Alive(chainParentTr)) continue;
          // Never spawn a separate procedural strand whose parent is itself a moving simulated
          // cloth bone (e.g. ribbon/bag/yibai hanging off a moving collar/skirt bone): reading the
          // parent's simulated cloth pose and feeding the child back into BeyondBoneCloth causes
          // a 60Hz parent-child feedback oscillation loop!
          // Exception: static radial container hubs skipped above are structural containers, not moving links.
          if (bindClothMovingSet.count(chainParentTr) && !isRadialContainerHub(chainParentTr)) continue;

          struct WalkItem { size_t nodeIdx; int parentLink; int depth; };
          std::vector<WalkItem> walked;
          walked.reserve(size_t(cfg.maxDepth) * 2);
          walked.push_back({ni, -1, 0});
          std::set<void*> inWalk{rootNode.tr};
          for (size_t wi = 0; wi < walked.size() && walked.size() < 24; ++wi) {
            const auto item = walked[wi];
            if (item.depth + 1 >= cfg.maxDepth) continue;
            auto chIt = nodeChildren.find(nodes[item.nodeIdx].tr);
            if (chIt == nodeChildren.end()) continue;
            for (size_t cni : chIt->second) {
              const auto& cn = nodes[cni];
              if (inWalk.count(cn.tr) || landmarkSet.count(cn.tr) || claimedTargets.count(cn.tr) ||
                  ruleClaimed.count(cn.tr))
                continue;
              if (isExcludedTarget(cn)) continue;
              if (cfg.clothOnly && !bindClothSet.count(cn.tr)) continue;
              inWalk.insert(cn.tr);
              walked.push_back({cni, int(wi), item.depth + 1});
              if (walked.size() >= 24) break;
            }
          }
          if (int(walked.size()) < cfg.minLinks) continue;

          int maxFoundDepth = 0;
          for (const auto& w : walked) maxFoundDepth = (std::max)(maxFoundDepth, w.depth);

          std::vector<Vec3> linkPosR(walked.size());
          std::vector<Quat> linkRotR(walked.size());
          for (size_t li = 0; li < walked.size(); ++li) {
            const Mat4 mR = getRestRootMat(nodes[walked[li].nodeIdx].tr);
            linkPosR[li] = Mat4Pos(mR);
            linkRotR[li] = Mat4Rot(mR);
          }

          std::vector<Vec3> linkDirR(walked.size(), {0.f, -1.f, 0.f});
          std::vector<float> linkSegLen(walked.size(), 0.08f * bodyScale);
          float totalChainLen = 0.f;
          for (size_t li = 0; li < walked.size(); ++li) {
            Vec3 avgChild{0.f, 0.f, 0.f};
            int childCnt = 0;
            for (size_t cj = li + 1; cj < walked.size(); ++cj) {
              if (walked[cj].parentLink == int(li)) {
                avgChild = Add(avgChild, linkPosR[cj]);
                ++childCnt;
              }
            }
            if (childCnt == 0) {
              if (auto cIt = nodeChildren.find(nodes[walked[li].nodeIdx].tr); cIt != nodeChildren.end()) {
                for (size_t cni : cIt->second) {
                  if (landmarkSet.count(nodes[cni].tr)) continue;
                  const Vec3 cp = rootSpacePos(nodes[cni].tr);
                  const float d = Length(Sub(cp, linkPosR[li]));
                  if (d > 0.005f && d < 0.60f * bodyScale) {
                    avgChild = Add(avgChild, cp);
                    ++childCnt;
                  }
                }
              }
            }
            if (childCnt > 0) {
              const Vec3 diff = Sub(Scale(avgChild, 1.f / float(childCnt)), linkPosR[li]);
              const float dLen = Length(diff);
              if (dLen > 0.005f) {
                linkDirR[li] = Scale(diff, 1.f / dLen);
                linkSegLen[li] = std::clamp(dLen, 0.02f * bodyScale, 0.55f * bodyScale);
                totalChainLen += linkSegLen[li];
                continue;
              }
            }
            if (walked[li].parentLink >= 0) {
              linkDirR[li] = linkDirR[size_t(walked[li].parentLink)];
              linkSegLen[li] = std::clamp(linkSegLen[size_t(walked[li].parentLink)] * 0.75f,
                                          0.03f * bodyScale, 0.14f * bodyScale);
            } else {
              linkDirR[li] = {0.f, -1.f, 0.f};
              linkSegLen[li] = 0.12f * bodyScale;
            }
            totalChainLen += linkSegLen[li];
          }
          if (totalChainLen < cfg.minLength) continue;

          ChainStrandBinding strand;
          strand.parent = Ref::Make(chainParentTr, true);
          {
            void* anc = chainParentTr;
            for (int up = 0; up < 24 && Alive(anc) && anc != rootTr; ++up) {
              strand.ancestorIndices.push_back(internAncestor(anc));
              auto aIt = nodeIndex.find(anc);
              if (aIt == nodeIndex.end()) break;
              anc = nodes[aIt->second].parentTr;
            }
          }
          {
            TransformSample pDecomp{};
            if (DecomposeMat4(getRestRootMat(chainParentTr), pDecomp)) {
              strand.bindParentScale = {pDecomp[7], pDecomp[8], pDecomp[9]};
            }
          }
          strand.rootSpec.bodyScale = bodyScale;
          strand.rootSpec.driverCount = bindDrvBuilds.size();

          Vec3 outwardRoot{0.f, 0.f, 1.f};
          bool primarySet = false;
          for (size_t di = 0; di < bindDrvBuilds.size(); ++di) {
            const auto& bdb = bindDrvBuilds[di];
            auto frameSpaceMat = [&](void* tr) -> Mat4 {
              if (!Alive(tr) || tr == bdb.frameRootTr) return IdentityMat4();
              Mat4 direct;
              if (!bindMats.empty() && TryBindRelativeMat4(bdb.frameRootTr, tr, bindMats, direct)) return direct;
              if (nodeIndex.count(tr)) return MulMat4(bdb.invFrameRoot, getRestRootMat(tr));
              return IdentityMat4();
            };
            const Vec3 p0 = Mat4Pos(frameSpaceMat(rootNode.tr));
            const Vec3 rel0 = Sub(p0, bdb.midF);
            const float hAboveMid = Dot(rel0, bdb.upF);
            Vec3 radial = Sub(rel0, Scale(bdb.upF, hAboveMid));
            if (Length(radial) < 0.018f * bodyScale && walked.size() >= 2) {
              const Vec3 p1 = Mat4Pos(frameSpaceMat(nodes[walked[1].nodeIdx].tr));
              const Vec3 rel1 = Sub(p1, bdb.midF);
              radial = Sub(rel1, Scale(bdb.upF, Dot(rel1, bdb.upF)));
            }
            const Vec3 outF = Length(radial) >= 0.012f * bodyScale ? NormalizeVec(radial, bdb.fwdF) : bdb.fwdF;
            const Vec3 hingeF = NormalizeVec(Cross(Scale(bdb.upF, -1.f), outF), bdb.rightF);
            const bool isDrvRoot = (chainParentTr == bdb.frameRootTr);
            const Mat4 parentFMat = !isDrvRoot ? frameSpaceMat(chainParentTr) : IdentityMat4();
            const Quat parentRotF = Mat4Rot(parentFMat);
            const Quat invParentRotF = QuatConj(parentRotF);
            strand.bindParentRotInFrame[di] = parentRotF;
            strand.parentIsDriverRoot[di] = isDrvRoot ? 1 : 0;
            const float parentColScale = Length({parentFMat.At(0, 0), parentFMat.At(1, 0), parentFMat.At(2, 0)});

            auto& db = strand.rootSpec.drivers[di];
            db.outwardFrame = outF;
            db.hingeParentLocal = NormalizeVec(QuatRotate(invParentRotF, hingeF), {-1.f, 0.f, 0.f});
            db.outwardParentLocal = NormalizeVec(QuatRotate(invParentRotF, outF), {0.f, 0.f, 1.f});
            db.upParentLocal = NormalizeVec(QuatRotate(invParentRotF, bdb.upF), {0.f, 1.f, 0.f});
            db.frontness = std::clamp(Dot(outF, bdb.fwdF), -1.f, 1.f);
            db.rightness = std::clamp(Dot(outF, bdb.rightF), -1.f, 1.f);
            if (bdb.cfg.useDirectionalLift) {
              db.wL = std::clamp(bdb.cfg.sideBias - (std::max)(0.f, db.rightness) * bdb.cfg.sideSlope, 0.f, 1.f);
              db.wR = std::clamp(bdb.cfg.sideBias - (std::max)(0.f, -db.rightness) * bdb.cfg.sideSlope, 0.f, 1.f);
            } else {
              db.wL = std::clamp(bdb.cfg.sideBias - db.rightness * bdb.cfg.sideSlope, 0.f, 1.f);
              db.wR = std::clamp(bdb.cfg.sideBias + db.rightness * bdb.cfg.sideSlope, 0.f, 1.f);
            }
            db.heightAboveMid = hAboveMid;
            const float parentH = Dot(Sub(Mat4Pos(parentFMat), bdb.midF), bdb.upF);
            db.parentAboveRoot = parentH - hAboveMid;

            float minLinkH = hAboveMid, maxLinkH = hAboveMid;
            for (size_t li = 0; li < walked.size(); ++li) {
              const float hl = Dot(Sub(Mat4Pos(frameSpaceMat(nodes[walked[li].nodeIdx].tr)), bdb.midF), bdb.upF);
              minLinkH = (std::min)(minLinkH, hl);
              maxLinkH = (std::max)(maxLinkH, hl);
            }
            const float minTipH = minLinkH - linkSegLen.back() * 0.5f;
            bool ok = true;
            if (bdb.cfg.eligibleRootMin > -1e5f && hAboveMid < bdb.cfg.eligibleRootMin * bodyScale) ok = false;
            if (bdb.cfg.eligibleRootMax < 1e5f && hAboveMid > bdb.cfg.eligibleRootMax * bodyScale) ok = false;
            if (bdb.cfg.eligibleTipMax < 1e5f && minTipH > bdb.cfg.eligibleTipMax * bodyScale) ok = false;
            if (bdb.cfg.eligibleSpanBelow > 1e-4f && maxLinkH < -bdb.cfg.eligibleSpanBelow * bodyScale) ok = false;
            if (bdb.cfg.eligibleSpanAbove > 1e-4f && (minLinkH - linkSegLen.back()) > bdb.cfg.eligibleSpanAbove * bodyScale) ok = false;
            db.eligible = ok;

            if (!primarySet || bdb.cfg.ringCoupled) {
              primarySet = true;
              strand.rootSpec.outwardParentLocal = db.outwardParentLocal;
              strand.rootSpec.upParentLocal = db.upParentLocal;
              strand.rootSpec.frontness = db.frontness;
              const float parentRootScale =
                  (std::fabs(strand.bindParentScale[0]) + std::fabs(strand.bindParentScale[1]) +
                   std::fabs(strand.bindParentScale[2])) / 3.f;
              const float effParentScale = parentRootScale > 1e-4f ? parentRootScale : parentColScale;
              strand.rootSpec.parentPosUnitScale = effParentScale > 1e-4f
                                                       ? std::clamp(1.f / effParentScale, 0.005f, 200.f)
                                                       : 1.f;
              strand.azimuth = std::atan2(db.rightness, db.frontness);
              strand.heightAboveRef = hAboveMid;
              outwardRoot = NormalizeVec(QuatRotate(bdb.frameRootRot, outF), {0.f, 0.f, 1.f});
            }
          }
          if (!primarySet) {
            const Vec3 relH = Sub(linkPosR[0], hubCenter);
            const Vec3 horizH{relH[0], 0.f, relH[2]};
            outwardRoot = Length(horizH) >= 0.012f * bodyScale ? NormalizeVec(horizH, {0.f, 0.f, 1.f}) : Vec3{0.f, 0.f, 1.f};
            const Quat invParentRoot = QuatConj(rootSpaceRot(chainParentTr));
            strand.rootSpec.outwardParentLocal = NormalizeVec(QuatRotate(invParentRoot, outwardRoot), {0.f, 0.f, 1.f});
            strand.rootSpec.upParentLocal = NormalizeVec(QuatRotate(invParentRoot, {0.f, 1.f, 0.f}), {0.f, 1.f, 0.f});
            const float parentRootScale =
                (std::fabs(strand.bindParentScale[0]) + std::fabs(strand.bindParentScale[1]) +
                 std::fabs(strand.bindParentScale[2])) / 3.f;
            strand.rootSpec.parentPosUnitScale = parentRootScale > 1e-4f
                                                     ? std::clamp(1.f / parentRootScale, 0.005f, 200.f)
                                                     : 1.f;
            strand.azimuth = std::atan2(outwardRoot[0], outwardRoot[2]);
            strand.heightAboveRef = relH[1];
          }

          strand.links.reserve(walked.size());
          strand.linkSpecs.reserve(walked.size());
          for (size_t li = 0; li < walked.size(); ++li) {
            const auto& ln = nodes[walked[li].nodeIdx];
            const auto restLocal = readRest(ln.tr);
            const Quat invLinkRotR = QuatConj(linkRotR[li]);

            ChainLinkBinding lk;
            lk.bone = Ref::Make(ln.tr, true);
            lk.leafLower = ln.leafLower;
            lk.restPose = restLocal;

            LinkSpec ls;
            ls.parentLink = walked[li].parentLink;
            ls.depth = walked[li].depth;
            ls.depthRatio = maxFoundDepth > 0 ? float(walked[li].depth) / float(maxFoundDepth) : 0.f;
            ls.restLocalPos = {restLocal[0], restLocal[1], restLocal[2]};
            ls.restLocalRot = QuatNormalize({restLocal[3], restLocal[4], restLocal[5], restLocal[6]});
            ls.restLocalScale = {restLocal[7], restLocal[8], restLocal[9]};
            ls.restDirLocal = NormalizeVec(QuatRotate(invLinkRotR, linkDirR[li]), {0.f, -1.f, 0.f});
            ls.outwardLocal = NormalizeVec(QuatRotate(invLinkRotR, outwardRoot), {0.f, 0.f, 1.f});
            ls.segLen = linkSegLen[li];
            ls.restTiltFromDownRad = std::acos(std::clamp(Dot(linkDirR[li], {0.f, -1.f, 0.f}), -1.f, 1.f));

            const Vec3 bindTip = Add(linkPosR[li], Scale(linkDirR[li], ls.segLen));
            CalibrateLinkCapsules(ls, linkPosR[li], bindTip, bindCaps);

            lk.spec = ls;
            strand.linkSpecs.push_back(ls);
            strand.links.push_back(std::move(lk));
            claimedTargets.insert(ln.tr);
            ruleClaimed.insert(ln.tr);
          }

          strand.scratchSolved.resize(strand.links.size());
          inst.strands.push_back(std::move(strand));
        }

        if (inst.strands.size() >= 3) {
          std::vector<size_t> order(inst.strands.size());
          for (size_t i = 0; i < order.size(); ++i) order[i] = i;
          std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            return inst.strands[a].azimuth < inst.strands[b].azimuth;
          });
          const size_t m = order.size();
          constexpr float kTwoPi = 2.f * kPi;
          constexpr float kMaxGapRad = 72.f * (kPi / 180.f);
          for (size_t pos = 0; pos < m; ++pos) {
            const size_t cur = order[pos];
            const size_t prev = order[(pos + m - 1) % m];
            const size_t next = order[(pos + 1) % m];
            auto angGap = [&](float a, float b) {
              float d = std::fabs(a - b);
              if (d > kPi) d = kTwoPi - d;
              return d;
            };
            const float gPrev = angGap(inst.strands[cur].azimuth, inst.strands[prev].azimuth);
            const float hPrev = std::fabs(inst.strands[cur].heightAboveRef - inst.strands[prev].heightAboveRef);
            if (gPrev < kMaxGapRad && hPrev < 0.25f * bodyScale) {
              inst.strands[cur].neighborPrev = prev;
              inst.strands[cur].neighborPrevCos = std::cos(gPrev * 0.75f);
            }
            const float gNext = angGap(inst.strands[cur].azimuth, inst.strands[next].azimuth);
            const float hNext = std::fabs(inst.strands[cur].heightAboveRef - inst.strands[next].heightAboveRef);
            if (gNext < kMaxGapRad && hNext < 0.25f * bodyScale) {
              inst.strands[cur].neighborNext = next;
              inst.strands[cur].neighborNextCos = std::cos(gNext * 0.75f);
            }
          }
        }

        if (!inst.strands.empty()) {
          if (!rule.requiresCustomAnimation) cache.hasAnyNonCustomRule = true;
          cache.chainRules.push_back(std::move(inst));
        }
        continue;
      }
      if (rule.pullPose || rule.lookAtPose) {
        auto rootSpacePos = [&](void* tr) -> EiemMath3D::Vec3 { return Mat4Pos(getRestRootMat(tr)); };
        auto rootSpaceRot = [&](void* tr) -> EiemMath3D::Quat { return Mat4Rot(getRestRootMat(tr)); };
        for (const auto& n : nodes) {
          if (claimedTargets.count(n.tr) || hasClaimedAncestor(n.tr)) continue;
          if (!rule.MatchesTarget(n.fullLower, n.leafLower)) continue;

          std::vector<void*> chainTrs;
          if (rule.pullPose && !rule.pullPose->chainRootPattern.empty()) {
            void* cur = n.tr;
            bool foundChainRoot = false;
            for (int up = 0; up < 8 && Alive(cur); ++up) {
              chainTrs.push_back(cur);
              auto itIdx = nodeIndex.find(cur);
              if (itIdx == nodeIndex.end()) break;
              const auto& cn = nodes[itIdx->second];
              if (EiemControlProgram::GlobalBonePoseRule::MatchesBonePattern(
                      cn.fullLower, cn.leafLower, rule.pullPose->chainRootPattern)) {
                foundChainRoot = true;
                break;
              }
              cur = cn.parentTr;
            }
            if (foundChainRoot && chainTrs.size() >= 2) {
              std::reverse(chainTrs.begin(), chainTrs.end());
            } else {
              chainTrs = {n.tr};
            }
          } else {
            chainTrs = {n.tr};
          }

          InteractiveBinding ib;
          ib.package = route.owner->id;
          ib.rule = &rule;
          ib.root = Ref::Make(rootGo, true);
          ib.chain.reserve(chainTrs.size());

          for (size_t ci = 0; ci < chainTrs.size(); ++ci) {
            void* bTr = chainTrs[ci];
            auto itIdx = nodeIndex.find(bTr);
            void* pTr = (itIdx != nodeIndex.end() && Alive(nodes[itIdx->second].parentTr))
                            ? nodes[itIdx->second].parentTr
                            : rootTr;
            InteractiveBoneNode node;
            node.bone = Ref::Make(bTr, true);
            node.parent = Ref::Make(pTr, true);
            node.restPose = readRest(bTr);
            const auto invRotR = EiemMath3D::QuatConj(rootSpaceRot(bTr));
            if (rule.lookAtPose) {
              if (rule.lookAtPose->hasForwardAxis) {
                node.aimLocal = EiemMath3D::NormalizeVec(rule.lookAtPose->forwardAxis, {0.f, 0.f, 1.f});
              } else {
                node.aimLocal = EiemMath3D::NormalizeVec(
                    EiemMath3D::QuatRotate(invRotR, {0.f, 0.f, 1.f}), {0.f, 0.f, 1.f});
              }
              node.effLen = 0.20f;
            } else {
              EiemMath3D::Vec3 dirR{0.f, 1.f, 0.f};
              float segLen = 0.16f;
              const auto p0 = rootSpacePos(bTr);
              void* nextTr = (ci + 1 < chainTrs.size()) ? chainTrs[ci + 1] : nullptr;
              if (!nextTr) {
                if (auto chIt = nodeChildren.find(bTr); chIt != nodeChildren.end() && !chIt->second.empty()) {
                  nextTr = nodes[chIt->second.front()].tr;
                }
              }
              if (Alive(nextTr)) {
                const auto delta = EiemMath3D::Sub(rootSpacePos(nextTr), p0);
                const float dLen = EiemMath3D::Length(delta);
                if (dLen > 0.015f) {
                  dirR = EiemMath3D::Scale(delta, 1.f / dLen);
                  segLen = std::clamp(dLen, 0.06f, 0.60f);
                }
              }
              node.aimLocal = EiemMath3D::NormalizeVec(EiemMath3D::QuatRotate(invRotR, dirR), {0.f, 1.f, 0.f});
              node.effLen = segLen;
            }
            ib.chain.push_back(std::move(node));
          }

          if (auto itIdx = nodeIndex.find(chainTrs.front()); itIdx != nodeIndex.end()) {
            void* anc = nodes[itIdx->second].parentTr;
            for (int up = 0; up < 16 && Alive(anc) && anc != rootTr; ++up) {
              ib.ancestorIndices.push_back(internAncestor(anc));
              auto aIt = nodeIndex.find(anc);
              if (aIt == nodeIndex.end()) break;
              anc = nodes[aIt->second].parentTr;
            }
          }

          ib.inputs.assign(rule.InputCount() + rule.parameters.size(), 0.0);
          size_t slotCursor = 0;
          for (size_t bit = 0; bit < EiemControlProgram::GlobalBoneInputs.size(); ++bit) {
            if (!(rule.reads & (1u << bit))) continue;
            if (bit == 8) ib.stageActiveSlot = slotCursor;
            else if (bit == 9) ib.customAnimSlot = slotCursor;
            else if (bit == 10) ib.authoredPhysSlot = slotCursor;
            else if (bit == 11) ib.storyActiveSlot = slotCursor;
            else if (bit == 12) ib.inClothChainSlot = slotCursor;
            ++slotCursor;
          }
          if (!rule.requiresCustomAnimation) cache.hasAnyNonCustomRule = true;
          for (void* cTr : chainTrs) interactiveClaimed.insert(cTr);
          cache.interactiveBindings.push_back(std::move(ib));
        }
        continue;
      }
      void* srcTr = findBone(rule.sourcePattern);
      if (!Alive(srcTr)) continue;
      void* src2Tr = nullptr;
      if (!rule.source2Pattern.empty()) {
        src2Tr = findBone(rule.source2Pattern);
        if (!Alive(src2Tr)) continue;
      }
      const auto srcRestSample = readRest(srcTr);
      const auto srcRestRot = EiemAuthorBoneAnimation::Normalize(
          {srcRestSample[3], srcRestSample[4], srcRestSample[5], srcRestSample[6]});
      Rotation src2RestRot{0.f, 0.f, 0.f, 1.f};
      if (Alive(src2Tr)) {
        const auto s2 = readRest(src2Tr);
        src2RestRot = EiemAuthorBoneAnimation::Normalize({s2[3], s2[4], s2[5], s2[6]});
      }
      void* srcParent = rule.planeTrack && FullResourceReload::api.parent
                            ? Call(FullResourceReload::api.parent, srcTr)
                            : nullptr;
      for (const auto& n : nodes) {
        if (n.tr == srcTr || n.tr == src2Tr || claimedTargets.count(n.tr) ||
            interactiveClaimed.count(n.tr) || hasClaimedAncestor(n.tr)) continue;
        if (!rule.MatchesTarget(n.fullLower, n.leafLower)) continue;
        if (rule.planeTrack && FullResourceReload::api.parent) {
          if (Call(FullResourceReload::api.parent, n.tr) != srcParent) continue;
        }
        claimedTargets.insert(n.tr);
        Binding b;
        b.package = route.owner->id;
        b.rule = &rule;
        b.root = Ref::Make(rootGo, true);
        b.target = Ref::Make(n.tr, true);
        b.source = Ref::Make(srcTr, true);
        if (Alive(src2Tr)) b.source2 = Ref::Make(src2Tr, true);
        {
          void* anc = n.parentTr;
          for (int up = 0; up < 16 && Alive(anc) && anc != rootTr; ++up) {
            b.ancestorIndices.push_back(internAncestor(anc));
            auto aIt = nodeIndex.find(anc);
            if (aIt == nodeIndex.end()) break;
            anc = nodes[aIt->second].parentTr;
          }
        }
        b.targetLeafLower = n.leafLower;
        b.targetRest = readRest(n.tr);
        b.sourceRest = srcRestRot;
        b.source2Rest = src2RestRot;
        b.inputs.assign(rule.InputCount() + rule.parameters.size(), 0.0);
        size_t slotCursor = 0;
        for (size_t bit = 0; bit < EiemControlProgram::GlobalBoneInputs.size(); ++bit) {
          if (!(rule.reads & (1u << bit))) continue;
          if (bit == 8) b.stageActiveSlot = slotCursor;
          else if (bit == 9) b.customAnimSlot = slotCursor;
          else if (bit == 10) b.authoredPhysSlot = slotCursor;
          else if (bit == 11) b.storyActiveSlot = slotCursor;
          else if (bit == 12) b.inClothChainSlot = slotCursor;
          ++slotCursor;
        }
        if (!rule.requiresCustomAnimation) cache.hasAnyNonCustomRule = true;
        cache.bindings.push_back(std::move(b));
      }
    }
    ClassifyRootCloth(rootGo, cache, bindClothCollected ? &cachedAllChains : nullptr);
    if (cache.HasAny()) {
      size_t authoredCount = 0;
      for (const auto& b : cache.bindings) if (b.authoredPhysics) ++authoredCount;
      size_t chainStrands = 0, chainLinks = 0, chainInCloth = 0;
      for (const auto& cr : cache.chainRules) {
        chainStrands += cr.strands.size();
        for (const auto& st : cr.strands) {
          chainLinks += st.links.size();
          for (const auto& lk : st.links) if (lk.inClothChain) ++chainInCloth;
        }
      }
      Log("[GLOBAL-BONE-POSE-BIND] root=%p char=%s bindings=%zu interactive=%zu authoredPhys=%zu chainStrands=%zu chainLinks=%zu chainInCloth=%zu bindSmrs=%zu",
          rootGo, character.c_str(), cache.bindings.size(), cache.interactiveBindings.size(), authoredCount,
          chainStrands, chainLinks, chainInCloth, bindMats.size());
    }
  } catch (const std::exception& error) {
    Log("[GLOBAL-BONE-POSE-GAP] root=%p reason=%s", rootGo, error.what());
  }
  UnityApi::MarkEngagedObject(rootGo);
  roots.insert_or_assign(rootGo, std::move(cache));
}

// Called right after spawning a fresh stand-in (while still in pristine T-pose rest)
// so unskinned helper bones never capture frame-0 dance poses as rest.
void NotifySpawnedRoot(void* rootGo, const std::string& rawCode,
                       const std::vector<PreScannedBone>* preScanned,
                       const std::map<void*, TransformSample>* preRestPoses) noexcept {
  if (!Alive(rootGo) || !RuntimeShapes::Main()) return;
  if (RuntimeControls::globalBonePoses.empty()) return;
  if (preRestPoses && !preRestPoses->empty()) {
    UnityApi::MarkEngagedObject(rootGo);
    savedSpawnedRestPoses.insert_or_assign(rootGo, SavedRestEntry{Ref::Make(rootGo, true), *preRestPoses, true});
  }
  if (seenControlsRev != RuntimeControls::revision) {
    RestoreAll();
    seenControlsRev = RuntimeControls::revision;
  }
  const bool existed = roots.count(rootGo) != 0;
  std::string code = EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(rawCode));
  if (code.empty() && RuntimeShapes::api.name) {
    try { code = RuntimeGameBones::CharacterFromObjectName(String(Call(RuntimeShapes::api.name, rootGo))); }
    catch (...) {}
  }
  BindRoot(rootGo, code, preScanned, preRestPoses, preRestPoses && !preRestPoses->empty());
  if (existed) {
    RebuildOwnedSet();
  } else if (auto it = roots.find(rootGo); it != roots.end()) {
    AddRootToOwnedSet(it->second);
  }
}

std::string ResolveCharacterCodeForRoot(void* rootGo) noexcept {
  if (!Alive(rootGo)) return {};
  auto extract = [&](const std::string& raw) -> std::string {
    std::string code = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(raw));
    if (code.empty()) code = EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(raw));
    return code;
  };
  for (const auto& [k, live] : FullResourceReload::liveParts)
    if (live.root.Get() == rootGo) { if (auto c = extract(live.path); !c.empty()) return c; }
  for (const auto& [k, cl] : FullResourceReload::liveControlledClones)
    if (cl.root.Get() == rootGo) { if (auto c = extract(cl.path); !c.empty()) return c; }
  for (const auto& [k, mt] : FullResourceReload::liveMaterialClones)
    if (mt.root.Get() == rootGo) { if (auto c = extract(mt.path); !c.empty()) return c; }
  for (const auto& [k, ui] : FullResourceReload::liveUIModels)
    if (ui.root.Get() == rootGo) { if (auto c = extract(ui.path); !c.empty()) return c; }
  {
    struct FindStageCodeCtx { void* rootGo; std::string foundCode; } ctx{rootGo, {}};
    RuntimeStage::ForEachActiveSlotRoot([](void* p, void* root, const char* code) {
      auto* c = static_cast<FindStageCodeCtx*>(p);
      if (c->foundCode.empty() && root == c->rootGo && code && *code) c->foundCode = code;
    }, &ctx);
    if (!ctx.foundCode.empty()) return ctx.foundCode;
  }
  if (auto npcCode = RuntimeStage::ResolveWorldNpcCode(rootGo); !npcCode.empty()) return npcCode;
  if (RuntimeShapes::api.name) {
    try { return RuntimeGameBones::CharacterFromObjectName(String(Call(RuntimeShapes::api.name, rootGo))); }
    catch (...) {}
  }
  return {};
}

void Reconcile(int frame, bool anyCustomAnimActive, void* activeInteractRoot = nullptr) noexcept {
  if (RuntimeControls::globalBonePoses.empty()) {
    if (!roots.empty()) RestoreAll();
    seenControlsRev = RuntimeControls::revision;
    seenGlobalBonePoseRev = RuntimeControls::globalBonePoseNonCustomRevision;
    return;
  }
  if (RuntimeControls::nativeSceneLoading) return;
  const bool revChanged = seenControlsRev != RuntimeControls::revision;
  const bool bonePoseRevChanged = seenGlobalBonePoseRev != RuntimeControls::globalBonePoseNonCustomRevision;
  const bool ownerChanged = seenOwnerRev != FullResourceReload::ownerRevision;
  const bool matCloneChanged = seenMaterialCloneRev != FullResourceReload::materialCloneRevision;
  const bool spawnChanged = seenStageSpawnRev != RuntimeStage::spawnRevision;
  const bool npcOverlayChanged = seenNpcOverlayRev != RuntimeStage::NpcOverlayRevision();
  uint64_t customAnimSig = 0;
  if (anyCustomAnimActive) {
    customAnimSig = 1;
    RuntimeStage::ForEachActiveSlotRoot([](void* p, void* root, const char*) {
      auto* sig = static_cast<uint64_t*>(p);
      *sig ^= (reinterpret_cast<uintptr_t>(root) * 0x9E3779B97F4A7C15ull) + 0x517cc1b727220a95ull;
    }, &customAnimSig);
    for (const auto& [anim, group] : RuntimeGameBones::rigs) {
      if (group.active) customAnimSig ^= (reinterpret_cast<uintptr_t>(group.active->owner.Get()) * 0xBF58476D1CE4E5B9ull) + 0x94d049bb133111ebull;
    }
  }
  const bool customAnimChanged = anyCustomAnimActive && (customAnimSig != lastReconcileCustomAnimSig);
  if (!revChanged && !bonePoseRevChanged && !ownerChanged && !matCloneChanged && !spawnChanged && !npcOverlayChanged && !customAnimChanged) return;
  lastReconcileFrame = frame;
  if (revChanged || npcOverlayChanged) {
    RestoreAll();
    seenControlsRev = RuntimeControls::revision;
  }
  seenGlobalBonePoseRev = RuntimeControls::globalBonePoseNonCustomRevision;
  seenOwnerRev = FullResourceReload::ownerRevision;
  seenMaterialCloneRev = FullResourceReload::materialCloneRevision;
  seenStageSpawnRev = RuntimeStage::spawnRevision;
  seenNpcOverlayRev = RuntimeStage::NpcOverlayRevision();
  lastReconcileCustomAnimSig = customAnimSig;

  // Hit-only fast-out: when no custom animation is active AND no GlobalBonePose rule runs outside
  // custom animation, skip enumerating liveHelperModels/liveParts/Object.get_name on 200+ scene objects!
  if (!anyCustomAnimActive && !RuntimeControls::anyGlobalBonePoseRunsOutsideCustomAnim) {
    if (!roots.empty()) {
      bool pruned = false;
      for (auto it = roots.begin(); it != roots.end();) {
        if (!Alive(it->second.root.Get())) {
          ClearCacheActiveTransforms(it->second);
          it = roots.erase(it);
          pruned = true;
        } else {
          ++it;
        }
      }
      if (pruned) RebuildOwnedSet();
    }
    return;
  }

  std::map<void*, std::string> liveRoots;
  auto addRoot = [&](void* go, const std::string& rawPathOrCode, bool requireCharacterCode = false) {
    if (!Alive(go) || liveRoots.count(go)) return;
    std::string code = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(rawPathOrCode));
    if (code.empty() && !rawPathOrCode.empty() &&
        rawPathOrCode.find('/') == std::string::npos && rawPathOrCode.find('\\') == std::string::npos) {
      code = EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(rawPathOrCode));
    }
    if (code.empty() && RuntimeShapes::api.name) {
      try { code = RuntimeGameBones::CharacterFromObjectName(String(Call(RuntimeShapes::api.name, go))); }
      catch (...) {}
    }
    if (requireCharacterCode && code.empty()) return;
    liveRoots.emplace(go, std::move(code));
  };
  const auto isExcludedPosePath = [](const std::string& p) noexcept -> bool {
    if (p.empty()) return false;
    const auto lo = EiemCharacterMods::LowerAscii(p);
    return lo.find("abilityentity_") != std::string::npos ||
           lo.find("/abilityentities/") != std::string::npos ||
           lo.find("/effects/") != std::string::npos ||
           lo.find("/fx/") != std::string::npos ||
           lo.find("p_fx") != std::string::npos ||
           lo.find("projectile") != std::string::npos;
  };
  for (const auto& [k, live] : FullResourceReload::liveParts) addRoot(live.root.Get(), live.path);
  for (const auto& [k, cl] : FullResourceReload::liveControlledClones)
    if (!isExcludedPosePath(cl.path)) addRoot(cl.root.Get(), cl.path);
  for (const auto& [k, mt] : FullResourceReload::liveMaterialClones)
    if (!isExcludedPosePath(mt.path)) addRoot(mt.root.Get(), mt.path);
  for (const auto& [k, ui] : FullResourceReload::liveUIModels) addRoot(ui.root.Get(), ui.path);
  // Only scan liveHelperModels during active custom animations, gated to Character/Npc helpers.
  if (anyCustomAnimActive) {
    for (const auto& [k, hm] : FullResourceReload::liveHelperModels) {
      if (hm.classified && !hm.IsClothOrPoseCandidate()) continue;
      if (!hm.classified) {
        void* hPtr = hm.helper.Get();
        if (PrefabOwnerRegistry::classifyHelperFn &&
            PrefabOwnerRegistry::classifyHelperFn(hPtr, hm.cachedRenderType, hm.cachedEntityType)) {
          hm.classified = true;
          if (!hm.IsClothOrPoseCandidate()) continue;
        } else if (!RuntimeCharacterSurface::IsAllowedCharacterOrNpcHelper(hPtr)) {
          continue;
        }
      }
      addRoot(hm.root.Get(), {}, true);
    }
  }
  {
    struct AddSlotCtx { decltype(addRoot)& fn; } ctx{addRoot};
    RuntimeStage::ForEachActiveSlotRoot([](void* p, void* root, const char* code) {
      static_cast<AddSlotCtx*>(p)->fn(root, code ? std::string(code) : std::string{}, false);
    }, &ctx);
  }

  bool changed = false;
  for (auto it = roots.begin(); it != roots.end();) {
    if ((!liveRoots.count(it->first) && it->first != activeInteractRoot) || !Alive(it->second.root.Get())) {
      if (Alive(it->second.root.Get())) RestoreCache(it->second);
      else ClearCacheActiveTransforms(it->second);
      it = roots.erase(it);
      changed = true;
    } else {
      ++it;
    }
  }
  for (const auto& [go, code] : liveRoots) {
    if (roots.count(go)) continue;
    // Lazy binding: NEVER run 2048-node BFS + Mesh.bindposes scan on an idle character when all
    // matching rules for this character require `runtime.custom_animation`!
    const bool rootNeedsBind =
        RuntimeControls::CharacterHasNonCustomGlobalBonePose(code) ||
        (anyCustomAnimActive && (RuntimeStage::IsRootStageActive(go) || RuntimeGameBones::IsRootCustomAnimated(go)));
    if (!rootNeedsBind) continue;
    const std::map<void*, TransformSample>* savedRest = nullptr;
    bool savedComplete = false;
    if (auto srIt = savedSpawnedRestPoses.find(go); srIt != savedSpawnedRestPoses.end() && srIt->second.root.Get() == go) {
      savedRest = &srIt->second.poses;
      savedComplete = srIt->second.completeTPose;
    }
    BindRoot(go, code, nullptr, savedRest, savedComplete);
    changed = true;
  }
  if (changed) RebuildOwnedSet();
}

bool ComputePose(Binding& b, void* srcTr, void* src2Tr,
                 bool stageActive, bool customAnimActive, bool storyActive,
                 SourceRotCache& rotCache,
                 TransformSample& outPose, bool& outConditionTrue) {
  outConditionTrue = false;
  const auto& rule = *b.rule;
  auto& inputs = b.inputs;
  if (!rule.parameters.empty()) {
    const uint64_t curPtrRev = (rule.pointerTokenMask == 0u) ? 0u
                             : (rule.pointerTokenMask == 1u) ? RuntimePointer::MouseRevision()
                             : (rule.pointerTokenMask == 2u) ? RuntimePointer::InteractRevision()
                                                             : RuntimePointer::Revision();
    if (b.checkedGlobalRevision != RuntimeControls::globalBonePoseRevision || b.checkedPointerRev != curPtrRev) {
      const uint64_t pkgRev = RuntimeControls::StateRevision(b.package);
      const bool refreshVars = (b.checkedRevision != pkgRev);
      const auto* values = refreshVars ? &RuntimeControls::EffectiveValues(b.package) : nullptr;
      const auto offset = rule.InputCount();
      for (size_t i = 0; i < rule.parameters.size(); ++i) {
        const auto& pName = rule.parameters[i];
        if (EiemPointerInteract::IsPointerOrInteractToken(pName)) {
          inputs[offset + i] = RuntimePointer::ReadToken(pName);
        } else if (values) {
          if (auto vIt = values->find(pName); vIt != values->end())
            inputs[offset + i] = vIt->second;
        }
      }
      if (refreshVars) b.checkedRevision = pkgRev;
      b.checkedGlobalRevision = RuntimeControls::globalBonePoseRevision;
      b.checkedPointerRev = curPtrRev;
    }
  }
  if (b.stageActiveSlot != SIZE_MAX) inputs[b.stageActiveSlot] = stageActive ? 1.0 : 0.0;
  if (b.customAnimSlot != SIZE_MAX) inputs[b.customAnimSlot] = (stageActive || customAnimActive) ? 1.0 : 0.0;
  if (b.authoredPhysSlot != SIZE_MAX) inputs[b.authoredPhysSlot] = b.authoredPhysics ? 1.0 : 0.0;
  if (b.storyActiveSlot != SIZE_MAX) inputs[b.storyActiveSlot] = storyActive ? 1.0 : 0.0;
  if (b.inClothChainSlot != SIZE_MAX) inputs[b.inClothChainSlot] = b.inClothChain ? 1.0 : 0.0;

  outPose = b.targetRest;
  // Fast short-circuit BEFORE any Unity Transform IL2CPP reads when `when=` does not depend on source.*!
  if (!rule.conditionUsesSource) {
    outConditionTrue = rule.condition->EvaluateSlots(inputs) != 0;
    if (!outConditionTrue) return true;
  }

  size_t idx = 0;
  Rotation srcRot{};
  std::array<float, 3> srcPos{}, srcScale{};
  if (rule.ReadsRotation()) {
    if (!RuntimeBones::methods.getRotation && !RuntimeBones::methods.getLocalRotIcall) return false;
    srcRot = rotCache.Read(srcTr);
    if (rule.reads & 1) {
      inputs[idx++] = EiemAuthorBoneAnimation::SignedTwistDegrees(srcRot, b.sourceRest, rule.sourceAxis);
    }
  }
  if (rule.ReadsPosition()) {
    if (!RuntimeBones::methods.getPosition && !RuntimeBones::methods.getLocalPosIcall) return false;
    srcPos = RuntimeBones::ReadLocalPos(srcTr);
    for (size_t a = 0; a < 3; ++a)
      if (rule.reads & (1u << (1 + a))) inputs[idx++] = srcPos[a];
  }
  if (rule.ReadsScale()) {
    if (!RuntimeBones::methods.getScale && !RuntimeBones::methods.getLocalScaleIcall) return false;
    srcScale = RuntimeBones::ReadLocalScale(srcTr);
    for (size_t a = 0; a < 3; ++a)
      if (rule.reads & (1u << (4 + a))) inputs[idx++] = srcScale[a];
  }
  if (rule.ReadsSource2()) {
    if ((!RuntimeBones::methods.getRotation && !RuntimeBones::methods.getLocalRotIcall) || !Alive(src2Tr)) return false;
    const auto src2Rot = rotCache.Read(src2Tr);
    inputs[idx++] = EiemAuthorBoneAnimation::SignedTwistDegrees(src2Rot, b.source2Rest, rule.source2Axis);
  }

  if (rule.conditionUsesSource) {
    outConditionTrue = rule.condition->EvaluateSlots(inputs) != 0;
    if (!outConditionTrue) return true;
  }

  const Rotation restRot{b.targetRest[3], b.targetRest[4], b.targetRest[5], b.targetRest[6]};
  if (rule.planeTrack) {
    const auto tracked = rule.planeTrack->Apply(
        srcRot, srcPos, restRot,
        {b.targetRest[0], b.targetRest[1], b.targetRest[2]},
        rule.influence->EvaluateSlots(inputs));
    std::copy(tracked.begin(), tracked.end(), outPose.begin() + 3);
    return true;
  }
  const auto vals = rule.Evaluate(inputs);
  if (vals[0] != 0.0) {
    const auto rot = EiemAuthorBoneAnimation::ParentRotationOffset(restRot, rule.targetAxis, vals[0]);
    std::copy(rot.begin(), rot.end(), outPose.begin() + 3);
  }
  for (size_t a = 0; a < 3; ++a) {
    const double p = double(outPose[a]) + vals[a + 1];
    const double s = double(outPose[a + 7]) * vals[a + 4];
    if (!std::isfinite(p) || !std::isfinite(s) ||
        std::abs(p) > FLT_MAX || s == 0.0 || std::abs(s) > FLT_MAX)
      return false;
    outPose[a] = float(p);
    outPose[a + 7] = float(s);
  }
  return true;
}

void ApplyChainRules(RootCache& cache, bool baseEnabled, bool stageActive,
                     bool customAnimActive, bool storyActive,
                     bool postPose, bool preRanThisFrame,
                     const RuntimeGameBones::DisplayPose::Binding* display,
                     std::set<void*>* keyedSources,
                     const std::set<void*>* animKeyed,
                     float dt,
                     bool postClothOnly = false,
                     std::map<void*, TransformSample>* displaySolved = nullptr,
                     int frame = -1,
                     bool skipAutoClamp = false) noexcept {
  if (cache.chainRules.empty() || !api.getPos || !api.getRot) return;
  bool completedMasterJob = false;
  using namespace EiemChainPose;
  auto resolveTr = [&](void* srcTr) -> void* {
    if (!Alive(srcTr)) return nullptr;
    return display ? display->Target(srcTr) : srcTr;
  };
  auto readLossyScale = [&](void* tr, const Vec3& fallback) -> Vec3 {
    if (api.getLossyScaleIcall && Alive(tr)) {
      float v[3]{fallback[0], fallback[1], fallback[2]};
      api.getLossyScaleIcall(tr, v);
      if (std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]) &&
          std::fabs(v[0]) > 1e-5f && std::fabs(v[1]) > 1e-5f && std::fabs(v[2]) > 1e-5f) {
        return {v[0], v[1], v[2]};
      }
    }
    return fallback;
  };

  // Shared per-character world-pose cache across all chain_pose rules on this character
  // so ~12 body landmarks and up to 64 unique chain parents are read AT MOST ONCE per frame!
  struct ParentWorldEntry { void* tr = nullptr; Vec3 pos{}; Quat rot{}; Vec3 scale{1.f, 1.f, 1.f}; };
  std::array<ParentWorldEntry, 64> parentCache{};
  size_t parentCacheCount = 0;
  auto readParentWorld = [&](void* dstParentTr, const Vec3& fallbackScale,
                             Vec3& outPos, Quat& outRot, Vec3& outScale) {
    for (size_t i = 0; i < parentCacheCount; ++i) {
      if (parentCache[i].tr == dstParentTr) {
        outPos = parentCache[i].pos;
        outRot = parentCache[i].rot;
        outScale = parentCache[i].scale;
        return;
      }
    }
    outPos = RuntimeBones::ReadWorldPos(dstParentTr, api.getPos);
    outRot = QuatNormalize(RuntimeBones::ReadWorldRot(dstParentTr, api.getRot));
    outScale = readLossyScale(dstParentTr, fallbackScale);
    if (parentCacheCount < parentCache.size()) {
      parentCache[parentCacheCount++] = {dstParentTr, outPos, outRot, outScale};
    }
  };

  struct LandmarkWorldEntry { void* tr = nullptr; Vec3 pos{}; Quat rot{}; bool hasRot = false; };
  std::array<LandmarkWorldEntry, 64> lmCache{};
  size_t lmCacheCount = 0;
  auto readLmPos = [&](void* dstTr) -> Vec3 {
    for (size_t i = 0; i < lmCacheCount; ++i) {
      if (lmCache[i].tr == dstTr) return lmCache[i].pos;
    }
    const Vec3 p = RuntimeBones::ReadWorldPos(dstTr, api.getPos);
    if (lmCacheCount < lmCache.size()) lmCache[lmCacheCount++] = {dstTr, p, {0.f, 0.f, 0.f, 1.f}, false};
    return p;
  };
  auto readLmRot = [&](void* dstTr) -> Quat {
    for (size_t i = 0; i < lmCacheCount; ++i) {
      if (lmCache[i].tr == dstTr) {
        if (!lmCache[i].hasRot) {
          lmCache[i].rot = QuatNormalize(RuntimeBones::ReadWorldRot(dstTr, api.getRot));
          lmCache[i].hasRot = true;
        }
        return lmCache[i].rot;
      }
    }
    const Vec3 p = RuntimeBones::ReadWorldPos(dstTr, api.getPos);
    const Quat r = QuatNormalize(RuntimeBones::ReadWorldRot(dstTr, api.getRot));
    if (lmCacheCount < lmCache.size()) lmCache[lmCacheCount++] = {dstTr, p, r, true};
    return r;
  };

  // Share root world-scale lookup across all chain_pose rules on this character.
  void* cachedScaleRootTr = nullptr;
  float cachedRootWorldScale = 1.f;
  auto readRootWorldScale = [&](void* rootDst) -> float {
    if (!Alive(rootDst)) return 1.f;
    if (rootDst == cachedScaleRootTr) return cachedRootWorldScale;
    float s = 1.f;
    const Vec3 rs = readLossyScale(rootDst, {1.f, 1.f, 1.f});
    const float avgS = (std::fabs(rs[0]) + std::fabs(rs[1]) + std::fabs(rs[2])) / 3.f;
    if (std::isfinite(avgS) && avgS >= 0.1f && avgS <= 10.f) s = avgS;
    cachedScaleRootTr = rootDst;
    cachedRootWorldScale = s;
    return s;
  };

  const uint64_t curBoneOwnerRev = RuntimeBones::ownershipRevision;
  const bool hasAnyAuthorLocalBones = !RuntimeBones::ownedTransforms.empty();
  auto isInteractiveClaimed = [&](void* srcTr) noexcept -> bool {
    if (!srcTr) return false;
    for (const auto& ib : cache.interactiveBindings) {
      if (!(display ? ib.anyDisplayApplied : ib.anyApplied)) continue;
      for (const auto& nd : ib.chain) {
        if ((display ? nd.hasDisplayApplied : nd.hasApplied) && nd.bone.Get() == srcTr) return true;
      }
    }
    return false;
  };

  for (auto& cr : cache.chainRules) {
    if (cr.failed || !cr.rule || !cr.rule->chainPose || cr.strands.empty()) continue;
    const auto& rule = *cr.rule;
    const auto& cfg = *rule.chainPose;
    using Phase = EiemControlProgram::BonePosePhase;
    const Phase phase = rule.phase;
    if (display) {
      if (!postClothOnly) {
        if (phase == Phase::PostCloth) continue;
      } else {
        if (phase == Phase::PreCloth) continue;
        if (phase == Phase::Auto && (!baseEnabled || !cfg.postClothClamp)) continue;
        if ((phase == Phase::PostCloth || phase == Phase::Both) && !baseEnabled) continue;
      }
    } else {
      if (!postPose) {
        if (baseEnabled && phase == Phase::PostCloth) continue;
        if (frame >= 0 && cr.lastSolveFrame == frame) continue;
      } else if (!postClothOnly) {
        if (baseEnabled && phase == Phase::PreCloth) continue;
        if (frame >= 0 && cr.lastSolveFrame == frame) continue;
      } else {
        if (phase == Phase::PreCloth || phase == Phase::PostCloth) continue;
        if (!baseEnabled) continue;
        if (phase == Phase::Auto && (!cfg.postClothClamp || skipAutoClamp)) continue;
      }
    }
    const bool runGeometricClampOnly =
        postClothOnly && (phase == Phase::Auto || (phase == Phase::Both && cfg.postClothClamp));
    const bool allowPostClothOverride = (phase == Phase::PostCloth || phase == Phase::Both);
    bool& crDirty = display ? cr.anyDisplayApplied : cr.anyApplied;
    // Ultra-fast O(1) skip for custom-anim-only rules when this character is NOT custom-animated!
    if (rule.requiresCustomAnimation && !(stageActive || customAnimActive) && !crDirty) continue;
    if (postClothOnly && !display && !completedMasterJob) {
      // Ensure async BeyondBoneCloth double-buffer transform writeback jobs have completed
      // lazily only when at least one post-cloth chain rule actually executes.
      RuntimeGlobalCloth::CompleteMasterJob();
      completedMasterJob = true;
    }

    auto& inputs = cr.inputs;
    bool paramsChanged = false;
    if (!rule.parameters.empty()) {
      const uint64_t curPtrRev = (rule.pointerTokenMask == 0u) ? 0u
                               : (rule.pointerTokenMask == 1u) ? RuntimePointer::MouseRevision()
                               : (rule.pointerTokenMask == 2u) ? RuntimePointer::InteractRevision()
                                                               : RuntimePointer::Revision();
      if (cr.checkedGlobalRevision != RuntimeControls::globalBonePoseRevision || cr.checkedPointerRev != curPtrRev) {
        const uint64_t pkgRev = RuntimeControls::StateRevision(cr.package);
        const bool refreshVars = (cr.checkedRevision != pkgRev);
        const auto* values = refreshVars ? &RuntimeControls::EffectiveValues(cr.package) : nullptr;
        const auto offset = rule.InputCount();
        for (size_t i = 0; i < rule.parameters.size(); ++i) {
          const auto& pName = rule.parameters[i];
          if (EiemPointerInteract::IsPointerOrInteractToken(pName)) {
            const double nv = RuntimePointer::ReadToken(pName);
            if (inputs[offset + i] != nv) {
              inputs[offset + i] = nv;
              paramsChanged = true;
            }
          } else if (values) {
            if (auto vIt = values->find(pName); vIt != values->end()) {
              inputs[offset + i] = vIt->second;
              paramsChanged = true;
            }
          }
        }
        if (refreshVars) cr.checkedRevision = pkgRev;
        cr.checkedGlobalRevision = RuntimeControls::globalBonePoseRevision;
        cr.checkedPointerRev = curPtrRev;
      }
    }
    if (cr.stageActiveSlot != SIZE_MAX) inputs[cr.stageActiveSlot] = stageActive ? 1.0 : 0.0;
    if (cr.customAnimSlot != SIZE_MAX) inputs[cr.customAnimSlot] = (stageActive || customAnimActive) ? 1.0 : 0.0;
    if (cr.storyActiveSlot != SIZE_MAX) inputs[cr.storyActiveSlot] = storyActive ? 1.0 : 0.0;

    auto releaseStrand = [&](ChainStrandBinding& st) {
      auto& smVec = display ? st.displaySmoothedRots : st.smoothedRots;
      smVec.clear();
      for (auto& lk : st.links) {
        auto& prev = display ? lk.displayApplied : lk.applied;
        auto srcTr = lk.bone.Get();
        if (!display && lk.markedActive) {
          if (srcTr) activeChainTransforms.erase(srcTr);
          lk.markedActive = false;
        }
        if (prev) {
          auto tr = resolveTr(srcTr);
          if (Alive(tr) && !RuntimeBones::OwnsTransformFast(srcTr) && !isInteractiveClaimed(srcTr)) {
            if (!(!display && lk.inClothChain && (stageActive || customAnimActive))) {
              try { RuntimeBones::WriteLocalPosRot(tr, lk.restPose); } catch (...) {}
            }
          }
          prev.reset();
        }
      }
    };

    if (!baseEnabled) {
      if (crDirty) {
        for (auto& st : cr.strands) releaseStrand(st);
        crDirty = false;
      }
      continue;
    }

    if (!cr.strandFlagsReady) {
      for (int a = 0; a < 2; ++a) for (int c = 0; c < 2; ++c) cr.hasCombo[a][c] = false;
      for (const auto& st : cr.strands) {
        cr.hasCombo[st.anyAuthoredPhysics ? 1 : 0][st.anyInClothChain ? 1 : 0] = true;
      }
      cr.strandFlagsReady = true;
    }

    bool allowCombo[2][2]{};
    bool anyAllowed = false;
    try {
      const bool depA = (cr.authoredPhysSlot != SIZE_MAX);
      const bool depC = (cr.inClothChainSlot != SIZE_MAX);
      if (!depA && !depC) {
        const bool cond = rule.condition->EvaluateSlots(inputs) != 0;
        for (int a = 0; a < 2; ++a) for (int c = 0; c < 2; ++c) allowCombo[a][c] = cond;
        anyAllowed = cond;
      } else {
        for (int a = 0; a < 2; ++a) {
          for (int c = 0; c < 2; ++c) {
            if (!cr.hasCombo[a][c]) continue;
            if (depA) inputs[cr.authoredPhysSlot] = double(a);
            if (depC) inputs[cr.inClothChainSlot] = double(c);
            allowCombo[a][c] = rule.condition->EvaluateSlots(inputs) != 0;
            if (allowCombo[a][c]) anyAllowed = true;
          }
        }
      }
    } catch (...) {
      if (crDirty) {
        for (auto& st : cr.strands) releaseStrand(st);
        crDirty = false;
      }
      cr.failed = true;
      continue;
    }
    if (!anyAllowed) {
      if (crDirty) {
        for (auto& st : cr.strands) releaseStrand(st);
        crDirty = false;
      }
      continue;
    }

    // Refresh whole-strand author-mod ownership ONLY when RuntimeBones::ownershipRevision changes!
    // Checks ALL ancestors AND ALL links in the strand so we NEVER half-drive a bone chain owned by an author mod!
    if (cr.checkedBoneOwnerRev != curBoneOwnerRev) {
      for (auto& st : cr.strands) {
        bool owned = false;
        if (hasAnyAuthorLocalBones) {
          for (size_t ai : st.ancestorIndices) {
            if (ai < cache.sharedAncestors.size() &&
                RuntimeBones::OwnsTransformFast(cache.sharedAncestors[ai].Get())) {
              owned = true;
              break;
            }
          }
          if (!owned) {
            for (const auto& lk : st.links) {
              if (RuntimeBones::OwnsTransformFast(lk.bone.Get())) { owned = true; break; }
            }
          }
        }
        st.ownedByAuthorMod = owned;
      }
      cr.checkedBoneOwnerRev = curBoneOwnerRev;
    }

    try {
      if (!cr.cachedParamsValid || paramsChanged ||
          cr.cachedStageActive != stageActive ||
          cr.cachedCustomAnim != customAnimActive ||
          cr.cachedStoryActive != storyActive) {
        auto evalCombo = [&](int a, int c) -> ChainParams {
          if (cr.authoredPhysSlot != SIZE_MAX) inputs[cr.authoredPhysSlot] = double(a);
          if (cr.inClothChainSlot != SIZE_MAX) inputs[cr.inClothChainSlot] = double(c);
          auto evalVal = [&](const EiemControlProgram::Expr& e, double fallback) -> float {
            if (!e) return float(fallback);
            const double v = e->EvaluateSlots(inputs);
            return std::isfinite(v) ? float(v) : float(fallback);
          };
          ChainParams p;
          p.groundEnabled = cfg.groundEnabled;
          p.gravity = std::clamp(evalVal(cfg.gravity, 0.55), 0.f, 1.f);
          p.gravityRoot = std::clamp(evalVal(cfg.gravityRoot, 0.15), 0.f, 1.f);
          p.gravityTip = std::clamp(evalVal(cfg.gravityTip, 0.85), 0.f, 1.f);
          p.gravityMaxAngleDeg = std::clamp(evalVal(cfg.gravityMaxAngle, 85.0), 5.f, 165.f);
          p.preserveRestTilt = std::clamp(evalVal(cfg.preserveRestTilt, 1.0), 0.f, 1.f);
          p.driverWeight = std::clamp(evalVal(cfg.driverWeight, 0.85), 0.f, 2.f);
          p.frontLift = std::clamp(evalVal(cfg.frontLift, 1.0), 0.f, 3.f);
          p.backLift = std::clamp(evalVal(cfg.backLift, 1.0), 0.f, 3.f);
          p.sideLift = std::clamp(evalVal(cfg.sideLift, 0.85), 0.f, 3.f);
          p.leadInDeg = std::clamp(evalVal(cfg.leadIn, 6.0), 0.f, 35.f);
          p.clearanceShift = std::clamp(evalVal(cfg.clearanceShift, 0.0), 0.f, 0.08f);
          p.colliderScale = std::clamp(evalVal(cfg.colliderScale, 0.95), 0.25f, 1.8f);
          p.colliderMargin = std::clamp(evalVal(cfg.colliderMargin, 0.018), 0.f, 0.12f);
          p.groundOffset = std::clamp(evalVal(cfg.groundOffset, 0.025), 0.f, 0.25f);
          p.ringCoupling = std::clamp(evalVal(cfg.ringCoupling, 0.0), 0.f, 1.f);
          p.maxAngleDeg = std::clamp(evalVal(cfg.maxAngle, 88.0), 5.f, 145.f);
          p.childMaxAngleDeg = std::clamp(evalVal(cfg.childMaxAngle, 65.0), 5.f, 145.f);
          p.smoothing = std::clamp(evalVal(cfg.smoothing, 0.16), 0.f, 0.85f);
          p.postSmoothing = std::clamp(evalVal(cfg.postSmoothing, 0.0), 0.f, 0.85f);
          p.maxAngularSpeedDeg = std::clamp(evalVal(cfg.maxAngularSpeed, 0.0), 0.f, 3600.f);
          p.colliderDepth = cfg.colliderDepth;
          p.postClothClamp = cfg.postClothClamp;
          return p;
        };
        const bool depAC = (cr.authoredPhysSlot != SIZE_MAX || cr.inClothChainSlot != SIZE_MAX);
        if (!depAC) {
          const ChainParams p0 = evalCombo(0, 0);
          for (int a = 0; a < 2; ++a) for (int c = 0; c < 2; ++c) cr.cachedParams[a][c] = p0;
        } else {
          for (int a = 0; a < 2; ++a) {
            for (int c = 0; c < 2; ++c) {
              if (cr.hasCombo[a][c]) cr.cachedParams[a][c] = evalCombo(a, c);
            }
          }
        }
        cr.cachedStageActive = stageActive;
        cr.cachedCustomAnim = customAnimActive;
        cr.cachedStoryActive = storyActive;
        cr.cachedParamsValid = true;
      }

      // Pick representative params for rule-level ground/ring checks; per-strand solver uses exact [a][c].
      const auto* repP = &cr.cachedParams[0][0];
      for (int a = 0; a < 2; ++a) for (int c = 0; c < 2; ++c) if (cr.hasCombo[a][c] && allowCombo[a][c]) { repP = &cr.cachedParams[a][c]; break; }
      const auto& p = *repP;

      void* rootDst = resolveTr(cr.rootTr.Get());
      const float runtimeWorldScale = readRootWorldScale(rootDst);

      const size_t nLm = cr.landmarks.size();
      cr.scratchLmDst.assign(nLm, nullptr);
      cr.scratchLmPos.resize(nLm);
      cr.scratchLmOk.assign(nLm, 0);
      auto& lmDst = cr.scratchLmDst;
      auto& lmPos = cr.scratchLmPos;
      auto& lmOk = cr.scratchLmOk;
      for (size_t li = 0; li < nLm; ++li) {
        void* d = resolveTr(cr.landmarks[li].Get());
        if (Alive(d)) {
          lmDst[li] = d;
          lmPos[li] = readLmPos(d);
          lmOk[li] = 1;
        }
      }

      CapsuleSet caps;
      const float effCapScale = cr.bodyScale * runtimeWorldScale;
      for (const auto& bc : cr.boundColliders) {
        if (caps.count >= kMaxCapsules) break;
        if (bc.idxA >= 0 && bc.idxB >= 0 && size_t(bc.idxA) < nLm && size_t(bc.idxB) < nLm &&
            lmOk[size_t(bc.idxA)] && lmOk[size_t(bc.idxB)]) {
          caps.caps[caps.count++] = BuildCapsuleFromPoints(lmPos[size_t(bc.idxA)], lmPos[size_t(bc.idxB)], bc.spec, effCapScale);
        } else {
          caps.caps[caps.count++].valid = false;
        }
      }
      if (p.groundEnabled) {
        bool hasRootY = false;
        float rootY = 0.f;
        if (Alive(rootDst)) {
          rootY = readLmPos(rootDst)[1];
          hasRootY = true;
        }
        float fallbackY = 0.f;
        bool hasFallbackY = false;
        if (!cr.groundFallbackIdx.empty()) {
          float fy = 1e6f;
          for (int fi : cr.groundFallbackIdx) {
            if (fi >= 0 && size_t(fi) < nLm && lmOk[size_t(fi)]) {
              fy = (std::min)(fy, lmPos[size_t(fi)][1]);
              hasFallbackY = true;
            }
          }
          if (hasFallbackY) fallbackY = fy - cr.groundFallbackDrop * effCapScale;
        }
        if (hasRootY && hasFallbackY) {
          caps.groundY = (std::min)(rootY, fallbackY);
          caps.hasGround = true;
        } else if (hasRootY) {
          caps.groundY = rootY;
          caps.hasGround = true;
        } else if (hasFallbackY) {
          caps.groundY = fallbackY;
          caps.hasGround = true;
        }
      }

      const size_t nDrv = (std::min)(cr.boundDrivers.size(), kMaxDrivers);
      std::array<DriverFrame, kMaxDrivers> drvFrames{};
      std::array<DriverConfig, kMaxDrivers> drvCfgs{};
      std::array<Vec3, kMaxDrivers> drvWorldDirL{}, drvWorldDirR{}, drvWorldSecL{}, drvWorldSecR{};
      float globalFlexRad = 0.f;
      for (size_t di = 0; di < nDrv; ++di) {
        const auto& bd = cr.boundDrivers[di];
        drvFrames[di] = bd.bindFrame;
        drvCfgs[di] = bd.bindFrame.cfg;
        auto okIdx = [&](int idx) { return idx >= 0 && size_t(idx) < nLm && lmOk[size_t(idx)]; };
        if (bd.bindFrame.active && okIdx(bd.frameRootIdx) &&
            okIdx(bd.limbLeftA) && okIdx(bd.limbLeftB) &&
            okIdx(bd.limbRightA) && okIdx(bd.limbRightB)) {
          const Quat invFrame = QuatConj(readLmRot(lmDst[size_t(bd.frameRootIdx)]));
          drvWorldDirL[di] = NormalizeVec(Sub(lmPos[size_t(bd.limbLeftB)], lmPos[size_t(bd.limbLeftA)]), {0.f, -1.f, 0.f});
          drvWorldDirR[di] = NormalizeVec(Sub(lmPos[size_t(bd.limbRightB)], lmPos[size_t(bd.limbRightA)]), {0.f, -1.f, 0.f});
          drvFrames[di].curDirL = NormalizeVec(QuatRotate(invFrame, drvWorldDirL[di]), bd.bindFrame.bindDirL);
          drvFrames[di].curDirR = NormalizeVec(QuatRotate(invFrame, drvWorldDirR[di]), bd.bindFrame.bindDirR);
          const float flexL = std::acos(std::clamp(Dot(drvFrames[di].curDirL, bd.bindFrame.bindDirL), -1.f, 1.f));
          const float flexR = std::acos(std::clamp(Dot(drvFrames[di].curDirR, bd.bindFrame.bindDirR), -1.f, 1.f));
          globalFlexRad = (std::max)(globalFlexRad, (std::max)(flexL, flexR));
          if (bd.bindFrame.hasSecondary && okIdx(bd.secLeftA) && okIdx(bd.secLeftB) &&
              okIdx(bd.secRightA) && okIdx(bd.secRightB)) {
            drvWorldSecL[di] = NormalizeVec(Sub(lmPos[size_t(bd.secLeftB)], lmPos[size_t(bd.secLeftA)]), {0.f, -1.f, 0.f});
            drvWorldSecR[di] = NormalizeVec(Sub(lmPos[size_t(bd.secRightB)], lmPos[size_t(bd.secRightA)]), {0.f, -1.f, 0.f});
            drvFrames[di].curSecL = NormalizeVec(QuatRotate(invFrame, drvWorldSecL[di]), bd.bindFrame.bindSecL);
            drvFrames[di].curSecR = NormalizeVec(QuatRotate(invFrame, drvWorldSecR[di]), bd.bindFrame.bindSecR);
          } else {
            drvFrames[di].hasSecondary = false;
          }
        } else {
          drvFrames[di].active = false;
        }
      }

      const size_t nStrands = cr.strands.size();
      cr.scratchActive.assign(nStrands, 0);
      cr.scratchDrvLift.assign(nStrands, std::array<float, kMaxDrivers>{});
      for (size_t si = 0; si < nStrands; ++si) {
        auto& st = cr.strands[si];
        if (!allowCombo[st.anyAuthoredPhysics ? 1 : 0][st.anyInClothChain ? 1 : 0]) {
          releaseStrand(st);
          continue;
        }
        void* pDst = resolveTr(st.parent.Get());
        if (!Alive(pDst)) continue;
        cr.scratchActive[si] = 1;
        const auto& stParams = cr.cachedParams[st.anyAuthoredPhysics ? 1 : 0][st.anyInClothChain ? 1 : 0];
        bool hasParentRot = false;
        Vec3 stParPos{};
        Quat stParRot{0.f, 0.f, 0.f, 1.f};
        Vec3 stParScale{1.f, 1.f, 1.f};
        for (size_t di = 0; di < nDrv && di < st.rootSpec.driverCount; ++di) {
          if (drvFrames[di].active && !st.parentIsDriverRoot[di]) {
            if (!hasParentRot) {
              readParentWorld(pDst, st.bindParentScale, stParPos, stParRot, stParScale);
              hasParentRot = true;
            }
            // Express live limb vectors in the strand parent's coordinate frame (e.g. Spine/Spine1/Spine2)
            // mapped back to bind frame basis: R_bind * P(t)^-1 * L_world.
            // Exact identity at bind pose and when pelvis rotates rigidly; automatically adds torso
            // forward crouch pitch (30-50 deg) onto thigh elevation for Spine-parented skirts!
            DriverFrame adjDrv = drvFrames[di];
            const Quat invParentToFrame = QuatNormalize(QuatMul(st.bindParentRotInFrame[di], QuatConj(stParRot)));
            adjDrv.curDirL = NormalizeVec(QuatRotate(invParentToFrame, drvWorldDirL[di]), adjDrv.bindDirL);
            adjDrv.curDirR = NormalizeVec(QuatRotate(invParentToFrame, drvWorldDirR[di]), adjDrv.bindDirR);
            const float adjFlexL = std::acos(std::clamp(Dot(adjDrv.curDirL, adjDrv.bindDirL), -1.f, 1.f));
            const float adjFlexR = std::acos(std::clamp(Dot(adjDrv.curDirR, adjDrv.bindDirR), -1.f, 1.f));
            globalFlexRad = (std::max)(globalFlexRad, (std::max)(adjFlexL, adjFlexR));
            if (adjDrv.hasSecondary) {
              adjDrv.curSecL = NormalizeVec(QuatRotate(invParentToFrame, drvWorldSecL[di]), adjDrv.bindSecL);
              adjDrv.curSecR = NormalizeVec(QuatRotate(invParentToFrame, drvWorldSecR[di]), adjDrv.bindSecR);
            }
            cr.scratchDrvLift[si][di] = ComputeDriverLiftRad(st.rootSpec.drivers[di], adjDrv, stParams);
          } else {
            cr.scratchDrvLift[si][di] = ComputeDriverLiftRad(st.rootSpec.drivers[di], drvFrames[di], stParams);
          }
        }
      }

      if (nStrands >= 3 && p.ringCoupling > 0.01f) {
        cr.scratchRingBuf.resize(nStrands);
        for (size_t di = 0; di < nDrv; ++di) {
          if (!drvCfgs[di].ringCoupled) continue;
          for (int iter = 0; iter < 2; ++iter) {
            for (size_t si = 0; si < nStrands; ++si) cr.scratchRingBuf[si] = cr.scratchDrvLift[si][di];
            for (size_t si = 0; si < nStrands; ++si) {
              if (!cr.scratchActive[si]) continue;
              const auto& st = cr.strands[si];
              if (di >= st.rootSpec.driverCount || !st.rootSpec.drivers[di].eligible) continue;
              if (st.neighborPrev < nStrands && cr.scratchActive[st.neighborPrev] &&
                  di < cr.strands[st.neighborPrev].rootSpec.driverCount &&
                  cr.strands[st.neighborPrev].rootSpec.drivers[di].eligible && st.neighborPrevCos > 0.f) {
                cr.scratchRingBuf[si] = (std::max)(
                    cr.scratchRingBuf[si], cr.scratchDrvLift[st.neighborPrev][di] * (p.ringCoupling * st.neighborPrevCos));
              }
              if (st.neighborNext < nStrands && cr.scratchActive[st.neighborNext] &&
                  di < cr.strands[st.neighborNext].rootSpec.driverCount &&
                  cr.strands[st.neighborNext].rootSpec.drivers[di].eligible && st.neighborNextCos > 0.f) {
                cr.scratchRingBuf[si] = (std::max)(
                    cr.scratchRingBuf[si], cr.scratchDrvLift[st.neighborNext][di] * (p.ringCoupling * st.neighborNextCos));
              }
            }
            for (size_t si = 0; si < nStrands; ++si) cr.scratchDrvLift[si][di] = cr.scratchRingBuf[si];
          }
        }
      }

      std::array<EiemPointerInteract::ChainAttractor, 8> interactAttractors{};
      size_t interactAttractorCount = 0;
      if (!postClothOnly && !cfg.interactHandles.empty()) {
        float effStrength = 1.f;
        if (cfg.interactStrength) {
          const double sv = cfg.interactStrength->EvaluateSlots(inputs);
          if (std::isfinite(sv)) effStrength = std::clamp(float(sv), 0.f, 4.f);
        }
        void* rootKey = cache.root.Get();
        if (effStrength > 1e-4f) {
          for (const auto& hName : cfg.interactHandles) {
            if (interactAttractorCount >= interactAttractors.size()) break;
            EiemPointerInteract::InteractState ist{};
            if (!RuntimePointer::GetInteractState(hName, ist)) continue;
            if (ist.activeRoot && ist.activeRoot != rootKey) continue;
            if (EiemMath3D::LengthSq(ist.worldOffset) <= 1e-10f) continue;
            EiemPointerInteract::ChainAttractor att;
            att.anchorPos = ist.worldAnchor;
            att.worldOffset = ist.worldOffset;
            att.radius = cfg.interactRadius * runtimeWorldScale;
            att.strength = effStrength;
            att.active = true;
            interactAttractors[interactAttractorCount++] = att;
          }
        }
      }

      bool anyStrandAppliedThisPass = false;
      for (size_t si = 0; si < nStrands; ++si) {
        if (!cr.scratchActive[si]) continue;
        auto& st = cr.strands[si];
        if (st.links.empty()) continue;
        void* rootSrcBone = st.links[0].bone.Get();
        const bool ownedByLocalOrAnim =
            st.ownedByAuthorMod ||
            (animKeyed && rootSrcBone && animKeyed->count(rootSrcBone));
        if (ownedByLocalOrAnim) {
          if (crDirty) releaseStrand(st);
          continue;
        }
        void* pDst = resolveTr(st.parent.Get());
        if (!Alive(pDst)) continue;

        Vec3 pPosW{};
        Quat pRotW{};
        Vec3 pScaleW{1.f, 1.f, 1.f};
        readParentWorld(pDst, st.bindParentScale, pPosW, pRotW, pScaleW);

        auto& smVec = display ? st.displaySmoothedRots : st.smoothedRots;
        auto& prevPos = display ? st.prevDisplayParentPosW : st.prevParentPosW;
        auto& hasPrevPos = display ? st.hasPrevDisplayParentPosW : st.hasPrevParentPosW;
        if (cr.teleportResetSq > 1e-4f && hasPrevPos && LengthSq(Sub(pPosW, prevPos)) > cr.teleportResetSq) {
          smVec.clear();
        }
        prevPos = pPosW;
        hasPrevPos = true;

        const auto& stParams = cr.cachedParams[st.anyAuthoredPhysics ? 1 : 0][st.anyInClothChain ? 1 : 0];
        if (runGeometricClampOnly) {
          // Pure geometric post-cloth collision projection: runs AFTER BeyondBoneCloth writes
          // simulated poses and pushes out BOTH Verlet-dragged joint positions AND link directions
          // that cloth gravity dragged inside thighs/calves/ground! Leaves non-penetrating cloth
          // links 100% untouched (zero jitter, 100% lively dynamics!).
          if (!stParams.postClothClamp || (caps.count == 0 && !stParams.groundEnabled)) continue;
          const Vec3 rootOutW = NormalizeVec(QuatRotate(pRotW, st.rootSpec.outwardParentLocal), {0.f, 0.f, 1.f});
          const Vec3 parentUpW = NormalizeVec(QuatRotate(pRotW, st.rootSpec.upParentLocal), {0.f, 1.f, 0.f});
          float maxDrvLiftRad = 0.f;
          for (size_t di = 0; di < nDrv && di < st.rootSpec.driverCount; ++di) {
            if (st.rootSpec.drivers[di].eligible)
              maxDrvLiftRad = (std::max)(maxDrvLiftRad, cr.scratchDrvLift[si][di]);
          }
          const float bindRelaxT = SmoothStep(0.12f, 0.48f, (std::max)(maxDrvLiftRad, globalFlexRad));
          const bool anyDrv = (nDrv > 0 && st.rootSpec.driverCount > 0);
          const float maxRootRad = std::clamp(stParams.maxAngleDeg, 5.f, 145.f) * (kPi / 180.f);
          const float maxChildRad = std::clamp(stParams.childMaxAngleDeg, 5.f, 145.f) * (kPi / 180.f);
          const float ws = std::clamp(runtimeWorldScale, 0.1f, 10.f);
          const float capScale = std::clamp(stParams.colliderScale, 0.25f, 1.8f);
          const float margin = std::clamp(stParams.colliderMargin, 0.f, 0.12f) * ws;
          const size_t nCaps = (std::min)(caps.count, kMaxCapsules);
          std::array<Quat, 24> liveWorldRots{};
          std::array<Vec3, 24> liveWorldPos{};
          std::array<Vec3, 24> liveWorldScale{};
          std::array<uint8_t, 24> liveHasPose{};
          for (size_t li = 0; li < st.links.size() && li < 24; ++li) {
            auto& lk = st.links[li];
            if (lk.failed || !lk.inClothChain) continue;
            void* srcBone = lk.bone.Get();
            if (!Alive(srcBone)) continue;
            if (animKeyed && animKeyed->count(srcBone)) continue;
            if (isInteractiveClaimed(srcBone)) continue;
            void* dstBone = resolveTr(srcBone);
            if (!Alive(dstBone)) continue;
            const auto& lspec = st.linkSpecs[li];
            const bool isRoot = (lspec.parentLink < 0 || size_t(lspec.parentLink) >= li);
            if (!display && !lk.clothMoving) {
              // On non-display characters, ensure BeyondBoneCloth's restore job did not revert
              // our Frame-N lifted fixed cloth root B_0 before resolving child links B_1..B_k!
              if (isRoot && lk.applied && !RuntimeBones::OwnsTransformFast(srcBone)) {
                try { RuntimeBones::WriteLocalPosRot(dstBone, *lk.applied); } catch (...) {}
              }
              liveWorldPos[li] = RuntimeBones::ReadWorldPos(dstBone, api.getPos);
              liveWorldRots[li] = QuatNormalize(RuntimeBones::ReadWorldRot(dstBone, api.getRot));
              liveWorldScale[li] = readLossyScale(dstBone, {1.f, 1.f, 1.f});
              liveHasPose[li] = 1;
              continue;
            }
            const bool allowCap = (stParams.colliderDepth < 0 || lspec.depth <= stParams.colliderDepth);
            if (!allowCap && !stParams.groundEnabled) continue;
            Vec3 parPosW = pPosW;
            Quat parRotW = pRotW;
            Vec3 parScaleW = pScaleW;
            if (!isRoot) {
              const size_t pi = size_t(lspec.parentLink);
              if (liveHasPose[pi]) {
                parPosW = liveWorldPos[pi];
                parRotW = liveWorldRots[pi];
                parScaleW = liveWorldScale[pi];
              } else {
                void* parSrc = st.links[pi].bone.Get();
                void* parDst = Alive(parSrc) ? resolveTr(parSrc) : nullptr;
                if (Alive(parDst)) {
                  parPosW = RuntimeBones::ReadWorldPos(parDst, api.getPos);
                  parRotW = QuatNormalize(RuntimeBones::ReadWorldRot(parDst, api.getRot));
                  parScaleW = readLossyScale(parDst, {1.f, 1.f, 1.f});
                  liveWorldPos[pi] = parPosW;
                  liveWorldRots[pi] = parRotW;
                  liveWorldScale[pi] = parScaleW;
                  liveHasPose[pi] = 1;
                }
              }
            }
            Vec3 posW = RuntimeBones::ReadWorldPos(dstBone, api.getPos);
            const Quat origRotW = QuatNormalize(RuntimeBones::ReadWorldRot(dstBone, api.getRot));
            bool posPushed = false;
            std::array<float, 3> pushedLocalPos{};
            // Verlet cloth moves child bone localPosition too! If BeyondBoneCloth dragged joint B_i's
            // world position inside a flexed thigh/calf capsule, push posW radially outward first so
            // segment rotation is not trapped with its pivot inside the leg.
            if (!isRoot && allowCap && nCaps > 0) {
              Vec3 totalPush{0.f, 0.f, 0.f};
              const size_t pi = size_t(lspec.parentLink);
              for (size_t c = 0; c < nCaps; ++c) {
                const auto& cap = caps.caps[c];
                if (!cap.valid) continue;
                const float bindPosDistRaw = st.linkSpecs[pi].bindTipDist[c];
                if (bindPosDistRaw < 0.015f) continue;
                const float maxReach = cap.boundR * (std::max)(1.f, capScale) + margin + 0.02f * ws;
                if (LengthSq(Sub(posW, cap.mid)) > maxReach * maxReach) continue;
                Vec3 closest{};
                float t = 0.f;
                const float distSq = ClosestPointOnSegmentSq(posW, cap.a, cap.b, closest, t);
                const float rawR = (cap.rA + (cap.rB - cap.rA) * t) * capScale + margin;
                float rEff = rawR;
                if (bindPosDistRaw < 10.f) {
                  const float restClamped = (std::min)(rawR, (std::max)(0.f, bindPosDistRaw * ws - 0.002f * ws));
                  rEff = restClamped + (rawR - restClamped) * bindRelaxT;
                }
                if (rEff <= 1e-4f || distSq >= rEff * rEff) continue;
                const float dist = std::sqrt(distSq);
                const float pen = rEff - dist;
                if (pen <= 1e-4f) continue;
                Vec3 pushDir = (dist > 1e-4f) ? Scale(Sub(posW, closest), 1.f / dist) : rootOutW;
                if (cap.outwardGuard > 1e-4f && anyDrv) {
                  const Vec3 capAxis = NormalizeVec(Sub(cap.b, cap.a), {0.f, -1.f, 0.f});
                  const Vec3 pref = ComputePreferredOutward(capAxis, rootOutW, parentUpW, st.rootSpec.frontness);
                  const float dPref = Dot(pushDir, pref);
                  const float centerW = 1.f - SmoothStep(0.08f * rEff, 0.45f * rEff, dist);
                  const float wrongT = SmoothStep(0.25f, -0.30f, dPref);
                  const float minOut = 0.25f + 0.65f * std::clamp(cap.outwardGuard, 0.f, 1.f);
                  const float effDp = (std::max)(dPref + (minOut - dPref) * wrongT, centerW * minOut);
                  const Vec3 tVec = Sub(pushDir, Scale(pref, dPref));
                  pushDir = NormalizeVec(Add(Scale(tVec, 1.f - centerW), Scale(pref, effDp)), pref);
                }
                const float bDot = Dot(Sub(posW, closest), pushDir);
                const float disc = (std::max)(0.f, bDot * bDot + (rEff * rEff - dist * dist));
                const float pushDist = (std::min)((std::max)(pen, -bDot + std::sqrt(disc)), 0.075f * ws);
                totalPush = Add(totalPush, Scale(pushDir, pushDist));
              }
              const float pushLen = Length(totalPush);
              if (pushLen > 0.001f * ws) {
                if (pushLen > 0.075f * ws) totalPush = Scale(totalPush, (0.075f * ws) / pushLen);
                posW = Add(posW, totalPush);
                const Vec3 relLocal = QuatRotate(QuatConj(parRotW), Sub(posW, parPosW));
                const float sx = (std::fabs(parScaleW[0]) > 1e-4f) ? parScaleW[0] : 1.f;
                const float sy = (std::fabs(parScaleW[1]) > 1e-4f) ? parScaleW[1] : 1.f;
                const float sz = (std::fabs(parScaleW[2]) > 1e-4f) ? parScaleW[2] : 1.f;
                pushedLocalPos = {relLocal[0] / sx, relLocal[1] / sy, relLocal[2] / sz};
                posPushed = true;
              }
            }
            Quat rotW = origRotW;
            Vec3 dirW = NormalizeVec(QuatRotate(rotW, lspec.restDirLocal), {0.f, -1.f, 0.f});
            const Quat restWorldRot = QuatMul(parRotW, lspec.restLocalRot);
            const float linkMaxSwing = isRoot ? maxRootRad : maxChildRad;
            if (allowCap) {
              ResolveLinkCollisions(lspec, posW, caps, stParams, rootOutW, rotW, dirW,
                                    st.rootSpec.frontness, parentUpW, runtimeWorldScale, anyDrv,
                                    &restWorldRot, linkMaxSwing, bindRelaxT);
            } else {
              CapsuleSet groundOnly;
              groundOnly.groundY = caps.groundY;
              groundOnly.hasGround = caps.hasGround;
              ResolveLinkCollisions(lspec, posW, groundOnly, stParams, rootOutW, rotW, dirW,
                                    st.rootSpec.frontness, parentUpW, runtimeWorldScale, anyDrv,
                                    &restWorldRot, linkMaxSwing, bindRelaxT);
            }
            Quat finalRotW = rotW;
            const bool rotPushed = QuatAngleRad(rotW, origRotW) > 0.004f;
            if (posPushed || rotPushed) {
              const Quat clampedLocal = ClampQuatDeviation(
                  QuatNormalize(QuatMul(QuatConj(parRotW), rotW)), lspec.restLocalRot, linkMaxSwing);
              if (posPushed) {
                RuntimeBones::WriteLocalPosRot(dstBone, pushedLocalPos.data(), clampedLocal.data());
              } else {
                RuntimeBones::WriteRotation(dstBone, clampedLocal);
              }
              finalRotW = QuatNormalize(QuatMul(parRotW, clampedLocal));
              if (displaySolved) {
                auto dsIt = displaySolved->find(srcBone);
                if (dsIt != displaySolved->end()) {
                  if (posPushed) {
                    dsIt->second[0] = pushedLocalPos[0];
                    dsIt->second[1] = pushedLocalPos[1];
                    dsIt->second[2] = pushedLocalPos[2];
                  }
                  dsIt->second[3] = clampedLocal[0];
                  dsIt->second[4] = clampedLocal[1];
                  dsIt->second[5] = clampedLocal[2];
                  dsIt->second[6] = clampedLocal[3];
                }
              }
            }
            liveWorldPos[li] = posW;
            liveWorldRots[li] = finalRotW;
            liveWorldScale[li] = readLossyScale(dstBone, {1.f, 1.f, 1.f});
            liveHasPose[li] = 1;
          }
          continue;
        }
        const float solveDt = (display && postClothOnly && phase == Phase::Both) ? 0.f : dt;
        SolveChain(st.rootSpec, st.linkSpecs, pPosW, pRotW, pScaleW,
                   cr.scratchDrvLift[si], drvCfgs, nDrv, caps, stParams,
                   &smVec, st.scratchSolved, solveDt, runtimeWorldScale,
                   interactAttractorCount > 0 ? interactAttractors.data() : nullptr,
                   interactAttractorCount, globalFlexRad);
        if (!smVec.empty()) anyStrandAppliedThisPass = true;

        for (size_t li = 0; li < st.links.size(); ++li) {
          auto& lk = st.links[li];
          if (lk.failed) continue;
          void* srcBone = lk.bone.Get();
          if (!Alive(srcBone)) { if (!display) lk.failed = true; continue; }
          if (animKeyed && animKeyed->count(srcBone)) {
            if (!display && lk.markedActive) {
              activeChainTransforms.erase(srcBone);
              lk.markedActive = false;
            }
            (display ? lk.displayApplied : lk.applied).reset();
            continue;
          }
          if (!display && postPose && preRanThisFrame && lk.clothMoving && !allowPostClothOverride) {
            if (lk.applied || lk.markedActive) anyStrandAppliedThisPass = true;
            continue;
          }
          void* dstBone = resolveTr(srcBone);
          if (!Alive(dstBone)) continue;

          const auto& solved = st.scratchSolved[li];
          TransformSample next = lk.restPose;
          next[0] = solved.localPos[0];
          next[1] = solved.localPos[1];
          next[2] = solved.localPos[2];
          next[3] = solved.localRot[0];
          next[4] = solved.localRot[1];
          next[5] = solved.localRot[2];
          next[6] = solved.localRot[3];

          auto& prevSlot = display ? lk.displayApplied : lk.applied;
          if (display) {
            if (solved.moved || prevSlot || lk.inClothChain) {
              RuntimeBones::WriteLocalPosRot(dstBone, next);
              if (postClothOnly && displaySolved) {
                if (auto dsIt = displaySolved->find(srcBone); dsIt != displaySolved->end()) {
                  for (size_t k = 0; k < 7; ++k) dsIt->second[k] = next[k];
                }
              }
              if (solved.moved || lk.inClothChain) {
                prevSlot = next;
                anyStrandAppliedThisPass = true;
                if (keyedSources) keyedSources->insert(srcBone);
                if (!cr.reported && solved.moved) {
                  cr.reported = true;
                  Log("[GLOBAL-BONE-POSE-ACTIVE] mode=chain-display package=%s rule=%s char=%s strands=%zu authored=%d stage=%d",
                      cr.package.c_str(), rule.id.c_str(), cache.character.c_str(),
                      nStrands, int(lk.authoredPhysics), int(stageActive));
                }
              } else {
                prevSlot.reset();
              }
            }
          } else {
            // During custom animations or on custom mod physics bones, force-write B_0..B_k every
            // PreCloth frame so unkeyed child links never accumulate BeyondBoneCloth feedback drift.
            // During PostCloth with explicit phase=post_cloth/both, force-write cloth links over solved output.
            const bool needsDriftReset = (customAnimActive || lk.authoredPhysics);
            const bool forceWrite =
                (postPose && allowPostClothOverride && (solved.moved || prevSlot.has_value())) ||
                (lk.inClothChain && !postPose && (solved.moved || prevSlot.has_value() || needsDriftReset));
            const auto prev = prevSlot.value_or(lk.restPose);
            if (!forceWrite && !solved.moved && !prevSlot) {
              if (lk.markedActive) {
                activeChainTransforms.erase(srcBone);
                lk.markedActive = false;
              }
              continue;
            }
            if (!forceWrite && next == prev) {
              if (prevSlot || lk.markedActive) anyStrandAppliedThisPass = true;
              continue;
            }
            RuntimeBones::WriteLocalPosRot(dstBone, next);
            if (solved.moved || needsDriftReset) {
              if (!lk.markedActive) {
                activeChainTransforms.insert(srcBone);
                lk.markedActive = true;
              }
              prevSlot = next;
              anyStrandAppliedThisPass = true;
              if (!cr.reported && solved.moved) {
                cr.reported = true;
                Log("[GLOBAL-BONE-POSE-ACTIVE] mode=chain package=%s rule=%s char=%s strands=%zu authored=%d customAnim=%d",
                    cr.package.c_str(), rule.id.c_str(), cache.character.c_str(),
                    nStrands, int(lk.authoredPhysics), int(customAnimActive));
              }
            } else {
              if (lk.markedActive) {
                activeChainTransforms.erase(srcBone);
                lk.markedActive = false;
              }
              prevSlot.reset();
            }
          }
        }
      }
      if (!runGeometricClampOnly) {
        crDirty = anyStrandAppliedThisPass;
        if (!display && frame >= 0) cr.lastSolveFrame = frame;
      }
    } catch (const std::exception& error) {
      if (!display) cr.failed = true;
      Log("[GLOBAL-BONE-POSE-GAP] mode=chain package=%s rule=%s reason=%s",
          cr.package.c_str(), rule.id.c_str(), error.what());
    }
  }
}

void ApplyInteractiveBindings(RootCache& cache, int frame, bool baseEnabled, bool stageActive,
                              bool customAnimActive, bool storyActive,
                              const RuntimeGameBones::DisplayPose::Binding* display,
                              std::set<void*>* keyedSources,
                              const std::set<void*>* animKeyed,
                              float dt,
                              bool postPose = false,
                              bool preRanThisFrame = false,
                              bool displayPostCloth = false,
                              std::map<void*, TransformSample>* displaySolved = nullptr) noexcept {
  if (cache.interactiveBindings.empty() || !api.getPos || !api.getRot) return;
  using namespace EiemMath3D;
  auto resolveTr = [&](void* srcTr) -> void* {
    if (!Alive(srcTr)) return nullptr;
    return display ? display->Target(srcTr) : srcTr;
  };
  auto samePos = [](const std::array<float, 3>& a, const std::array<float, 3>& b) noexcept {
    return std::fabs(a[0] - b[0]) <= 1e-5f && std::fabs(a[1] - b[1]) <= 1e-5f && std::fabs(a[2] - b[2]) <= 1e-5f;
  };
  auto clampQuatAngle = [](const Quat& qRaw, float maxRad) noexcept -> Quat {
    const Quat q = QuatNormalize(qRaw);
    const float ang = EiemChainPose::QuatAngleRad(q, {0.f, 0.f, 0.f, 1.f});
    if (!(ang > maxRad) || !(ang > 1e-6f)) return q;
    return QuatSlerp({0.f, 0.f, 0.f, 1.f}, q, maxRad / ang);
  };
  auto isClothDrivenNode = [&](const InteractiveBoneNode& nd) noexcept -> bool {
    return nd.clothMoving || RuntimeGlobalCloth::IsDrivenBone(nd.bone.Get());
  };

  struct FrameBoneState {
    void* srcTr = nullptr;
    void* dstTr = nullptr;
    std::array<float, 3> animBasePos{0.f, 0.f, 0.f};
    Rotation animBaseRot{0.f, 0.f, 0.f, 1.f};
    std::array<float, 3> curPos{0.f, 0.f, 0.f};
    Rotation curRot{0.f, 0.f, 0.f, 1.f};
    bool pullClaimed = false;
    bool lookClaimed = false;
    bool modified = false;
    bool hadPrevApplied = false;
  };
  std::array<FrameBoneState, 24> inlineBones{};
  size_t inlineBoneCount = 0;
  std::deque<FrameBoneState> overflowBones;

  auto findBoneState = [&](void* dstTr) noexcept -> FrameBoneState* {
    for (size_t i = 0; i < inlineBoneCount; ++i) {
      if (inlineBones[i].dstTr == dstTr) return &inlineBones[i];
    }
    for (auto& b : overflowBones) {
      if (b.dstTr == dstTr) return &b;
    }
    return nullptr;
  };

  auto acquireBoneState = [&](InteractiveBoneNode& nd, bool clothDriven) -> FrameBoneState* {
    void* srcTr = nd.bone.Get();
    void* dstTr = resolveTr(srcTr);
    if (!Alive(dstTr)) return nullptr;
    if (auto* existing = findBoneState(dstTr)) {
      if (display ? nd.hasDisplayApplied : nd.hasApplied) existing->hadPrevApplied = true;
      return existing;
    }
    FrameBoneState fb;
    fb.srcTr = srcTr;
    fb.dstTr = dstTr;
    const auto liveRot = RuntimeBones::ReadLocalRot(dstTr);
    const auto livePos = RuntimeBones::ReadLocalPos(dstTr);

    const InteractiveBoneNode* prevAppliedNode = nullptr;
    for (const auto& otherIb : cache.interactiveBindings) {
      for (const auto& otherNd : otherIb.chain) {
        if (otherNd.bone.Get() != srcTr) continue;
        if (display ? otherNd.hasDisplayApplied : otherNd.hasApplied) {
          fb.hadPrevApplied = true;
          if (!prevAppliedNode) prevAppliedNode = &otherNd;
        }
      }
    }

    const bool unkeyedClothSim = clothDriven && !(animKeyed && animKeyed->count(srcTr));
    if (unkeyedClothSim) {
      fb.animBasePos = {nd.restPose[0], nd.restPose[1], nd.restPose[2]};
      fb.animBaseRot = EiemAuthorBoneAnimation::Normalize(
          {nd.restPose[3], nd.restPose[4], nd.restPose[5], nd.restPose[6]});
    } else if (prevAppliedNode) {
      const auto& prevWritRot = display ? prevAppliedNode->lastDispWrittenRot : prevAppliedNode->lastWrittenRot;
      const auto& prevWritPos = display ? prevAppliedNode->lastDispWrittenPos : prevAppliedNode->lastWrittenPos;
      const auto& prevBaseRot = display ? prevAppliedNode->lastDispBaseRot : prevAppliedNode->lastBaseRot;
      const auto& prevBasePos = display ? prevAppliedNode->lastDispBasePos : prevAppliedNode->lastBasePos;
      if (RuntimeBones::SameRotation(liveRot, prevWritRot) && samePos(livePos, prevWritPos)) {
        fb.animBasePos = prevBasePos;
        fb.animBaseRot = prevBaseRot;
      } else {
        fb.animBasePos = livePos;
        fb.animBaseRot = liveRot;
      }
    } else {
      fb.animBasePos = livePos;
      fb.animBaseRot = liveRot;
    }
    fb.curPos = fb.animBasePos;
    fb.curRot = fb.animBaseRot;

    if (inlineBoneCount < inlineBones.size()) {
      inlineBones[inlineBoneCount] = fb;
      return &inlineBones[inlineBoneCount++];
    }
    overflowBones.push_back(fb);
    return &overflowBones.back();
  };

  auto releaseBinding = [&](InteractiveBinding& ib) {
    bool& ibDirty = display ? ib.anyDisplayApplied : ib.anyApplied;
    for (auto& nd : ib.chain) {
      bool& appliedFlag = display ? nd.hasDisplayApplied : nd.hasApplied;
      if (!appliedFlag) continue;
      (void)acquireBoneState(nd, isClothDrivenNode(nd));
      appliedFlag = false;
    }
    ibDirty = false;
  };

  auto readLossyScale = [&](void* tr) noexcept -> Vec3 {
    Vec3 sc{1.f, 1.f, 1.f};
    if (api.getLossyScaleIcall && Alive(tr)) {
      float s[3]{1.f, 1.f, 1.f};
      api.getLossyScaleIcall(tr, s);
      for (int a = 0; a < 3; ++a) {
        if (std::isfinite(s[a]) && std::fabs(s[a]) > 1e-4f) sc[a] = s[a];
      }
    }
    return sc;
  };

  const uint64_t curBoneOwnerRev = RuntimeBones::ownershipRevision;
  const bool hasAnyAuthorLocalBones = !RuntimeBones::ownedTransforms.empty();
  const uint64_t curMousePtrRev = RuntimePointer::MouseRevision();
  const uint64_t curInteractPtrRev = RuntimePointer::InteractRevision();
  const uint64_t curAllPtrRev = RuntimePointer::Revision();
  const bool anyInteractActive = RuntimeControls::anyPointerConsumer && RuntimePointer::AnyInteractActive();
  const bool cursorRayActive = RuntimeControls::anyPointerConsumer && RuntimePointer::CursorVisibleAndOverViewport();
  const bool mouseRayMatchesRoot = cursorRayActive && (cache.isUiModel == RuntimePointer::IsRayForUiCamera());
  void* rootKey = cache.root.Get();

  for (auto& ib : cache.interactiveBindings) {
    if (ib.failed || !ib.rule || ib.chain.empty()) continue;
    const auto& rule = *ib.rule;
    using Phase = EiemControlProgram::BonePosePhase;
    const Phase phase = rule.phase;
    if (display) {
      if (!displayPostCloth && phase == Phase::PostCloth) continue;
      if (displayPostCloth && phase != Phase::PostCloth && phase != Phase::Both) continue;
    } else {
      if (baseEnabled && !postPose && phase == Phase::PostCloth) continue;
      if (baseEnabled && postPose && phase == Phase::PreCloth) continue;
    }
    bool& ibDirty = display ? ib.anyDisplayApplied : ib.anyApplied;
    if (rule.requiresCustomAnimation && !(stageActive || customAnimActive) && !ibDirty) continue;

    const bool tipClothDriven = isClothDrivenNode(ib.chain.back());
    const bool explicitPost = (phase == Phase::PostCloth || phase == Phase::Both);
    const bool ibRanPreThisFrame = preRanThisFrame && (phase != Phase::PostCloth) && (ib.lastSolveFrame == frame);
    // PostPose arbitration after PreCloth already ran this binding in this Unity frame:
    //  1) cloth-driven bones under phase=auto: NEVER re-apply post-cloth so simulated jiggle is preserved!
    //     Under explicit phase=post_cloth/both, allow overriding the post-cloth pose.
    //  2) non-cloth bones: skip duplicate IK/slerp work ONLY when this binding already solved in PreCloth
    //     this frame (ib.lastSolveFrame == frame) and native IK didn't overwrite it; never skip phase=post_cloth!
    if (!display && postPose && ibRanPreThisFrame && !(explicitPost && tipClothDriven)) {
      if (tipClothDriven) continue;
      if (ibDirty && baseEnabled) {
        bool unchanged = true;
        for (const auto& nd : ib.chain) {
          void* dstTr = resolveTr(nd.bone.Get());
          if (!Alive(dstTr) || !nd.hasApplied ||
              !RuntimeBones::SameRotation(RuntimeBones::ReadLocalRot(dstTr), nd.lastWrittenRot) ||
              !samePos(RuntimeBones::ReadLocalPos(dstTr), nd.lastWrittenPos)) {
            unchanged = false;
            break;
          }
        }
        if (unchanged) {
          for (auto& nd : ib.chain) {
            if (auto* fb = acquireBoneState(nd, isClothDrivenNode(nd))) {
              fb->curPos = nd.lastWrittenPos;
              fb->curRot = nd.lastWrittenRot;
              fb->modified = true;
              if (rule.lookAtPose) fb->lookClaimed = true;
              if (rule.pullPose) fb->pullClaimed = true;
            }
          }
          continue;
        }
      }
    }

    // 1-cycle O(1) idle fast-outs: zero Transform reads or expression evals when nothing is active!
    if (rule.pullPose && !anyInteractActive && !ibDirty) continue;
    if (rule.lookAtPose && !ibDirty) {
      const auto& smDeltaCheck = display ? ib.displaySmoothedLookDelta : ib.smoothedLookDelta;
      const bool settled = EiemChainPose::QuatAngleRad(smDeltaCheck, {0.f, 0.f, 0.f, 1.f}) <= 3e-4f;
      if (settled && (rule.lookAtPose->targetMouse ? !mouseRayMatchesRoot : !anyInteractActive)) continue;
    }

    if (ib.checkedBoneOwnerRev != curBoneOwnerRev) {
      bool owned = false;
      if (hasAnyAuthorLocalBones) {
        for (size_t ai : ib.ancestorIndices) {
          if (ai < cache.sharedAncestors.size() &&
              RuntimeBones::OwnsTransformFast(cache.sharedAncestors[ai].Get())) {
            owned = true;
            break;
          }
        }
        if (!owned) {
          for (const auto& nd : ib.chain) {
            if (RuntimeBones::OwnsTransformFast(nd.bone.Get())) { owned = true; break; }
          }
        }
      }
      ib.ownedByAuthorMod = owned;
      ib.checkedBoneOwnerRev = curBoneOwnerRev;
    }
    if (ib.ownedByAuthorMod) {
      if (ibDirty) releaseBinding(ib);
      continue;
    }

    if (!baseEnabled) {
      if (ibDirty) releaseBinding(ib);
      (display ? ib.displaySmoothedLookDelta : ib.smoothedLookDelta) = {0.f, 0.f, 0.f, 1.f};
      continue;
    }

    auto& inputs = ib.inputs;
    const uint64_t ibPtrRev = (rule.pointerTokenMask == 0u) ? 0u
                            : (rule.pointerTokenMask == 1u) ? curMousePtrRev
                            : (rule.pointerTokenMask == 2u) ? curInteractPtrRev
                                                            : curAllPtrRev;
    if (!rule.parameters.empty() &&
        (ib.checkedGlobalRevision != RuntimeControls::globalBonePoseRevision || ib.checkedPointerRev != ibPtrRev)) {
      const uint64_t pkgRev = RuntimeControls::StateRevision(ib.package);
      const bool refreshVars = (ib.checkedRevision != pkgRev);
      const auto* values = refreshVars ? &RuntimeControls::EffectiveValues(ib.package) : nullptr;
      const auto offset = rule.InputCount();
      for (size_t i = 0; i < rule.parameters.size(); ++i) {
        const auto& pName = rule.parameters[i];
        if (EiemPointerInteract::IsPointerOrInteractToken(pName)) {
          inputs[offset + i] = RuntimePointer::ReadToken(pName);
        } else if (values) {
          if (auto vIt = values->find(pName); vIt != values->end()) inputs[offset + i] = vIt->second;
        }
      }
      if (refreshVars) ib.checkedRevision = pkgRev;
      ib.checkedGlobalRevision = RuntimeControls::globalBonePoseRevision;
      ib.checkedPointerRev = ibPtrRev;
    }
    if (ib.stageActiveSlot != SIZE_MAX) inputs[ib.stageActiveSlot] = stageActive ? 1.0 : 0.0;
    if (ib.customAnimSlot != SIZE_MAX) inputs[ib.customAnimSlot] = (stageActive || customAnimActive) ? 1.0 : 0.0;
    if (ib.authoredPhysSlot != SIZE_MAX) inputs[ib.authoredPhysSlot] = ib.authoredPhysics ? 1.0 : 0.0;
    if (ib.storyActiveSlot != SIZE_MAX) inputs[ib.storyActiveSlot] = storyActive ? 1.0 : 0.0;
    if (ib.inClothChainSlot != SIZE_MAX) inputs[ib.inClothChainSlot] = ib.inClothChain ? 1.0 : 0.0;

    bool condOk = true;
    try {
      if (rule.condition) condOk = (rule.condition->EvaluateSlots(inputs) != 0.0);
    } catch (...) {
      condOk = false;
    }

    if (!display && frame >= 0) ib.lastSolveFrame = frame;
    try {
      if (rule.lookAtPose) {
        const auto& cfg = *rule.lookAtPose;
        auto& nd = ib.chain.back();
        void* srcTr = nd.bone.Get();
        void* parDst = resolveTr(nd.parent.Get());
        FrameBoneState* fb = acquireBoneState(nd, tipClothDriven);
        if (!fb || !Alive(parDst)) {
          if (ibDirty) releaseBinding(ib);
          continue;
        }
        void* dstTr = fb->dstTr;
        const auto basePos = fb->curPos;
        const Rotation baseRot = fb->curRot;
        const Quat parRotW = QuatNormalize(RuntimeBones::ReadWorldRot(parDst, api.getRot));
        const Quat baseRotW = QuatNormalize(QuatMul(parRotW, baseRot));
        const Vec3 bonePosW = RuntimeBones::ReadWorldPos(dstTr, api.getPos);
        const Vec3 baseFwdW = NormalizeVec(QuatRotate(baseRotW, nd.aimLocal), {0.f, 0.f, 1.f});

        Quat targetDeltaLocal{0.f, 0.f, 0.f, 1.f};
        if (condOk && !fb->lookClaimed) {
          float weight = 1.f;
          if (cfg.weight) {
            const double wv = cfg.weight->EvaluateSlots(inputs);
            if (std::isfinite(wv)) weight = std::clamp(float(wv), 0.f, 1.f);
          }
          Vec3 lookTargetW{};
          bool hasTarget = false;
          if (weight > 1e-4f) {
            if (cfg.targetMouse) {
              Vec3 rayO{}, rayD{}, camP{};
              bool cursorVis = false, overVp = false;
              if (mouseRayMatchesRoot &&
                  RuntimePointer::GetCursorRay(rayO, rayD, camP, cursorVis, overVp) && cursorVis && overVp) {
                const float camToBone = Length(Sub(bonePosW, rayO));
                const float inFront = (std::min)(cfg.refDistance, camToBone * 0.65f);
                const float t = (std::max)(0.25f, camToBone - inFront);
                lookTargetW = Add(rayO, Scale(rayD, t));
                hasTarget = true;
              }
            } else {
              EiemPointerInteract::InteractState ist{};
              if (RuntimePointer::GetInteractState(cfg.interactName, ist) &&
                  (!ist.activeRoot || ist.activeRoot == rootKey) &&
                  (ist.dragging || ist.hovered || LengthSq(ist.worldOffset) > 1e-8f)) {
                lookTargetW = Add(ist.worldAnchor, ist.worldOffset);
                hasTarget = true;
              }
            }
          }
          if (hasTarget) {
            const Vec3 toTarget = Sub(lookTargetW, bonePosW);
            if (LengthSq(toTarget) > 1e-6f) {
              const Vec3 desiredFwdW = NormalizeVec(toTarget, baseFwdW);
              const float facingDot = Dot(baseFwdW, desiredFwdW);
              const float facingFade = EiemChainPose::SmoothStep(-0.25f, 0.15f, facingDot);
              const float effW = weight * facingFade;
              if (effW > 1e-4f) {
                const Quat rawDeltaW = QuatFromTo(baseFwdW, desiredFwdW);
                const float maxRad = std::clamp(cfg.maxAngleDeg, 1.f, 120.f) * (kPi / 180.f);
                const Quat clampedW = clampQuatAngle(rawDeltaW, maxRad);
                const Quat weightedW = QuatSlerp({0.f, 0.f, 0.f, 1.f}, clampedW, effW);
                targetDeltaLocal = QuatNormalize(QuatMul(QuatConj(parRotW), QuatMul(weightedW, parRotW)));
              }
            }
          }
        }

        auto& smDelta = display ? ib.displaySmoothedLookDelta : ib.smoothedLookDelta;
        int& smFrame = display ? ib.lastDisplaySmoothFrame : ib.lastSmoothFrame;
        if (smFrame != frame) {
          smFrame = frame;
          if (cfg.smoothing > 1e-4f && dt > 0.f && !fb->lookClaimed) {
            const float alpha = 1.f - std::pow(std::clamp(cfg.smoothing, 0.f, 0.95f), dt * 60.f);
            smDelta = QuatSlerp(smDelta, targetDeltaLocal, std::clamp(alpha, 0.02f, 1.f));
          } else {
            smDelta = targetDeltaLocal;
          }
        }

        const float ang = fb->lookClaimed ? 0.f : EiemChainPose::QuatAngleRad(smDelta, {0.f, 0.f, 0.f, 1.f});
        if (ang <= 3e-4f) {
          smDelta = {0.f, 0.f, 0.f, 1.f};
          if (ibDirty) releaseBinding(ib);
          continue;
        }
        const Rotation finalRot = QuatNormalize(QuatMul(smDelta, baseRot));
        RuntimeBones::WriteLocalPosRot(dstTr, basePos.data(), finalRot.data());
        fb->curRot = finalRot;
        fb->lookClaimed = true;
        fb->modified = true;
        (display ? nd.hasDisplayApplied : nd.hasApplied) = true;
        ibDirty = true;
        if (keyedSources) keyedSources->insert(srcTr);
        if (!ib.reported) {
          ib.reported = true;
          Log("[GLOBAL-BONE-POSE-ACTIVE] mode=look_at package=%s rule=%s char=%s",
              ib.package.c_str(), rule.id.c_str(), cache.character.c_str());
        }
      } else if (rule.pullPose) {
        const auto& cfg = *rule.pullPose;
        EiemPointerInteract::InteractState ist{};
        const bool hasState = condOk && RuntimePointer::GetInteractState(cfg.interactName, ist) &&
                              (!ist.activeRoot || ist.activeRoot == rootKey);
        float weight = 1.f, scale = 1.f;
        if (hasState) {
          if (cfg.weight) {
            const double wv = cfg.weight->EvaluateSlots(inputs);
            if (std::isfinite(wv)) weight = std::clamp(float(wv), 0.f, 2.f);
          }
          if (cfg.scale) {
            const double sv = cfg.scale->EvaluateSlots(inputs);
            if (std::isfinite(sv)) scale = std::clamp(float(sv), 0.f, 5.f);
          }
        }
        const Vec3 pullW = hasState ? Scale(ist.worldOffset, weight * scale) : Vec3{0.f, 0.f, 0.f};
        if (LengthSq(pullW) <= 1e-10f) {
          if (ibDirty) releaseBinding(ib);
          continue;
        }

        const float maxRad = std::clamp(cfg.maxAngleDeg, 1.f, 180.f) * (kPi / 180.f);
        const bool doRot = (cfg.mode == EiemControlProgram::GlobalBonePoseRule::PullPoseConfig::Mode::Rotate ||
                            cfg.mode == EiemControlProgram::GlobalBonePoseRule::PullPoseConfig::Mode::Both);
        const bool doTrans = (cfg.mode == EiemControlProgram::GlobalBonePoseRule::PullPoseConfig::Mode::Translate ||
                              cfg.mode == EiemControlProgram::GlobalBonePoseRule::PullPoseConfig::Mode::Both);

        if (ib.chain.size() >= 2 && doRot) {
          const size_t nC = (std::min)(ib.chain.size(), size_t(8));
          std::array<FrameBoneState*, 8> fbs{};
          std::array<void*, 8> dstTrs{};
          std::array<std::array<float, 3>, 8> basePoss{};
          std::array<Rotation, 8> baseRots{};
          std::array<std::array<float, 3>, 8> curPoss{};
          std::array<Rotation, 8> curRots{};
          bool chainOk = true;
          bool anyClaimed = false;
          for (size_t i = 0; i < nC; ++i) {
            fbs[i] = acquireBoneState(ib.chain[i], isClothDrivenNode(ib.chain[i]));
            if (!fbs[i] || !Alive(fbs[i]->dstTr)) { chainOk = false; break; }
            if (fbs[i]->pullClaimed) anyClaimed = true;
            dstTrs[i] = fbs[i]->dstTr;
            basePoss[i] = fbs[i]->curPos;
            baseRots[i] = fbs[i]->curRot;
            curPoss[i] = basePoss[i];
            curRots[i] = baseRots[i];
          }
          void* chainParDst = resolveTr(ib.chain[0].parent.Get());
          if (!chainOk || !Alive(chainParDst)) {
            if (ibDirty) releaseBinding(ib);
            continue;
          }
          if (anyClaimed) {
            if (ibDirty) releaseBinding(ib);
            continue;
          }
          for (size_t i = 0; i < nC; ++i) {
            RuntimeBones::WriteLocalPosRot(dstTrs[i], basePoss[i].data(), baseRots[i].data());
          }
          const Vec3 endBaseW = RuntimeBones::ReadWorldPos(dstTrs[nC - 1], api.getPos);
          const Vec3 goalW = Add(endBaseW, pullW);
          const float perJointFrac = 1.f / float((std::max)(size_t(1), nC - 1));
          for (int iter = 0; iter < 2; ++iter) {
            for (size_t i = 0; i + 1 < nC; ++i) {
              const Vec3 jPosW = RuntimeBones::ReadWorldPos(dstTrs[i], api.getPos);
              const Vec3 ePosW = RuntimeBones::ReadWorldPos(dstTrs[nC - 1], api.getPos);
              const Vec3 toEnd = Sub(ePosW, jPosW);
              const Vec3 toGoal = Sub(goalW, jPosW);
              if (LengthSq(toEnd) <= 1e-6f || LengthSq(toGoal) <= 1e-6f) continue;
              const Quat stepW = QuatSlerp({0.f, 0.f, 0.f, 1.f}, QuatFromTo(toEnd, toGoal),
                                           std::clamp(perJointFrac * 1.15f, 0.15f, 0.85f));
              void* pDst = (i == 0) ? chainParDst : dstTrs[i - 1];
              const Quat pRotW = QuatNormalize(RuntimeBones::ReadWorldRot(pDst, api.getRot));
              const Quat jRotW = QuatNormalize(RuntimeBones::ReadWorldRot(dstTrs[i], api.getRot));
              const Quat candLocal = QuatNormalize(QuatMul(QuatConj(pRotW), QuatMul(stepW, jRotW)));
              curRots[i] = EiemChainPose::ClampQuatDeviation(candLocal, baseRots[i], maxRad);
              RuntimeBones::WriteRotation(dstTrs[i], curRots[i]);
            }
          }
          if (doTrans && cfg.maxTranslate > 1e-5f) {
            void* tipParDst = dstTrs[nC - 2];
            const Vec3 parScale = readLossyScale(tipParDst);
            const float scaleMag = (std::fabs(parScale[0]) + std::fabs(parScale[1]) + std::fabs(parScale[2])) / 3.f;
            const float effMaxTrans = cfg.maxTranslate * scaleMag;
            Vec3 remW = Sub(goalW, RuntimeBones::ReadWorldPos(dstTrs[nC - 1], api.getPos));
            const float remLen = Length(remW);
            if (remLen > 1e-6f) {
              if (remLen > effMaxTrans) remW = Scale(remW, effMaxTrans / remLen);
              const Quat tipParRotW = QuatNormalize(RuntimeBones::ReadWorldRot(tipParDst, api.getRot));
              const Vec3 localOff = QuatRotate(QuatConj(tipParRotW), remW);
              curPoss[nC - 1][0] = basePoss[nC - 1][0] + localOff[0] / parScale[0];
              curPoss[nC - 1][1] = basePoss[nC - 1][1] + localOff[1] / parScale[1];
              curPoss[nC - 1][2] = basePoss[nC - 1][2] + localOff[2] / parScale[2];
              RuntimeBones::WriteLocalPosRot(dstTrs[nC - 1], curPoss[nC - 1].data(), curRots[nC - 1].data());
            }
          }
          for (size_t i = 0; i < nC; ++i) {
            fbs[i]->curPos = curPoss[i];
            fbs[i]->curRot = curRots[i];
            fbs[i]->pullClaimed = true;
            fbs[i]->modified = true;
            (display ? ib.chain[i].hasDisplayApplied : ib.chain[i].hasApplied) = true;
            if (keyedSources) keyedSources->insert(ib.chain[i].bone.Get());
          }
          ibDirty = true;
        } else {
          auto& nd = ib.chain.back();
          void* srcTr = nd.bone.Get();
          void* parDst = resolveTr(nd.parent.Get());
          FrameBoneState* fb = acquireBoneState(nd, tipClothDriven);
          if (!fb || !Alive(parDst) || fb->pullClaimed) {
            if (ibDirty) releaseBinding(ib);
            continue;
          }
          void* dstTr = fb->dstTr;
          const auto basePos = fb->curPos;
          const Rotation baseRot = fb->curRot;
          const Quat parRotW = QuatNormalize(RuntimeBones::ReadWorldRot(parDst, api.getRot));
          const Quat baseRotW = QuatNormalize(QuatMul(parRotW, baseRot));

          Rotation finalRot = baseRot;
          std::array<float, 3> finalPos = basePos;

          const Vec3 parScale = readLossyScale(parDst);
          const float scaleMag = (std::fabs(parScale[0]) + std::fabs(parScale[1]) + std::fabs(parScale[2])) / 3.f;
          if (doRot) {
            const float effWorldLen = (std::max)(1e-3f, nd.effLen * scaleMag);
            const Vec3 curAimW = NormalizeVec(QuatRotate(baseRotW, nd.aimLocal), {0.f, 1.f, 0.f});
            const Vec3 desiredTipW = Add(Scale(curAimW, effWorldLen), pullW);
            if (LengthSq(desiredTipW) > 1e-6f) {
              const Quat deltaW = clampQuatAngle(QuatFromTo(curAimW, desiredTipW), maxRad);
              finalRot = QuatNormalize(QuatMul(QuatConj(parRotW), QuatMul(deltaW, baseRotW)));
            }
          }
          if (doTrans && cfg.maxTranslate > 1e-5f) {
            const float effMaxTrans = cfg.maxTranslate * scaleMag;
            Vec3 clampedW = pullW;
            const float len = Length(clampedW);
            if (len > effMaxTrans) clampedW = Scale(clampedW, effMaxTrans / len);
            const Vec3 localOff = QuatRotate(QuatConj(parRotW), clampedW);
            finalPos[0] = basePos[0] + localOff[0] / parScale[0];
            finalPos[1] = basePos[1] + localOff[1] / parScale[1];
            finalPos[2] = basePos[2] + localOff[2] / parScale[2];
          }

          RuntimeBones::WriteLocalPosRot(dstTr, finalPos.data(), finalRot.data());
          fb->curPos = finalPos;
          fb->curRot = finalRot;
          fb->pullClaimed = true;
          fb->modified = true;
          (display ? nd.hasDisplayApplied : nd.hasApplied) = true;
          ibDirty = true;
          if (keyedSources) keyedSources->insert(srcTr);
        }
        if (!ib.reported) {
          ib.reported = true;
          Log("[GLOBAL-BONE-POSE-ACTIVE] mode=pull package=%s rule=%s char=%s chain=%zu",
              ib.package.c_str(), rule.id.c_str(), cache.character.c_str(), ib.chain.size());
        }
      }
    } catch (const std::exception& error) {
      if (!display) ib.failed = true;
      Log("[GLOBAL-BONE-POSE-GAP] mode=interactive package=%s rule=%s reason=%s",
          ib.package.c_str(), rule.id.c_str(), error.what());
    }
  }

  // Finalize per-bone composite snapshots & restore any bone whose active interactive bindings all released.
  auto finalizeBone = [&](const FrameBoneState& fb) {
    if (!fb.modified && fb.hadPrevApplied && Alive(fb.dstTr) && !RuntimeBones::OwnsTransformFast(fb.srcTr)) {
      try {
        RuntimeBones::WriteLocalPosRot(fb.dstTr, fb.animBasePos.data(), fb.animBaseRot.data());
      } catch (...) {}
    }
  };
  for (size_t i = 0; i < inlineBoneCount; ++i) finalizeBone(inlineBones[i]);
  for (const auto& fb : overflowBones) finalizeBone(fb);

  if (inlineBoneCount > 0 || !overflowBones.empty()) {
    for (auto& ib : cache.interactiveBindings) {
      if (!(display ? ib.anyDisplayApplied : ib.anyApplied)) continue;
      for (auto& nd : ib.chain) {
        if (!(display ? nd.hasDisplayApplied : nd.hasApplied)) continue;
        if (const auto* fb = findBoneState(resolveTr(nd.bone.Get())); fb && fb->modified) {
          (display ? nd.lastDispBasePos : nd.lastBasePos) = fb->animBasePos;
          (display ? nd.lastDispWrittenPos : nd.lastWrittenPos) = fb->curPos;
          (display ? nd.lastDispBaseRot : nd.lastBaseRot) = fb->animBaseRot;
          (display ? nd.lastDispWrittenRot : nd.lastWrittenRot) = fb->curRot;
          if (display && displayPostCloth && displaySolved) {
            if (auto dsIt = displaySolved->find(nd.bone.Get()); dsIt != displaySolved->end()) {
              dsIt->second[0] = fb->curPos[0];
              dsIt->second[1] = fb->curPos[1];
              dsIt->second[2] = fb->curPos[2];
              dsIt->second[3] = fb->curRot[0];
              dsIt->second[4] = fb->curRot[1];
              dsIt->second[5] = fb->curRot[2];
              dsIt->second[6] = fb->curRot[3];
            }
          }
        }
      }
    }
  }
}

void Apply(int frame, bool postPose, bool isMagica) noexcept {
  if (RuntimeControls::globalBonePoses.empty() && roots.empty()) return;
  if (!RuntimeShapes::enabled || !RuntimeShapes::Main()) return;

  // 2-nanosecond zero-cost early-out during normal gameplay when no global bone pose rule
  // is currently enabled outside custom animations and no custom animation is playing!
  // Prune dead roots on scene transitions (despawns use OwnerReleasing; 30s safety sweep in ReportRuntimeMemory).
  const uint64_t curSceneRev = RuntimeStage::SceneTransitionRevision();
  if (seenSceneRev != curSceneRev) {
    seenSceneRev = curSceneRev;
    if (!roots.empty() || !savedSpawnedRestPoses.empty() || !unmatchedRoots.empty()) PruneDeadRoots();
  }
  const bool anyCustomGlobal =
      RuntimeStage::HasAnyActiveStage() || RuntimeGameBones::HasAnyCustomAnimated();
  const bool anyInteractActive =
      RuntimeControls::anyPointerConsumer && RuntimePointer::AnyInteractActive();
  if (!anyCustomGlobal && !anyInteractActive && !RuntimeControls::anyGlobalBonePoseRunsOutsideCustomAnim &&
      !anyRootHasAppliedState && seenControlsRev == RuntimeControls::revision &&
      seenGlobalBonePoseRev == RuntimeControls::globalBonePoseNonCustomRevision) {
    return;
  }

  const bool preRanThisFrame = (lastPreClothFrame == frame || lastMagicaPreFrame == frame);
  if (postPose) {
    if (lastPostPoseFrame == frame) return;
    lastPostPoseFrame = frame;
  } else if (isMagica) {
    if (lastMagicaPreFrame == frame) return;
    lastMagicaPreFrame = frame;
  } else {
    if (lastPreClothFrame == frame) return;
    lastPreClothFrame = frame;
  }
  auto rootNonCustomActive = [](RootCache& cache) noexcept -> bool {
    if (!cache.hasAnyNonCustomRule) return false;
    if (cache.cachedNonCustomRev != RuntimeControls::globalBonePoseRevision) {
      cache.cachedNonCustomRev = RuntimeControls::globalBonePoseRevision;
      cache.cachedNonCustomActive = RuntimeControls::CharacterHasNonCustomGlobalBonePose(cache.character);
    }
    return cache.cachedNonCustomActive;
  };
  // The first solver has already consumed the shared pose and may have
  // written its results. Replay only the second solver's own inputs.
  if (!postPose && preRanThisFrame) {
    const bool baseEnabledNow = active.load(std::memory_order_relaxed) &&
                                !RuntimeControls::panel.modsHidden &&
                                !RuntimeControls::panel.stopping;
    if (!baseEnabledNow || totalBindings == 0) return;
    bool allSolvedThisFrame = true;
    for (auto& [rootPtr, cache] : roots) {
      if (!cache.HasAny()) continue;
      if (cache.lastPreSolveFrame != frame) {
        if (cache.anyAppliedState || anyCustomGlobal || anyInteractActive ||
            rootNonCustomActive(cache)) {
          allSolvedThisFrame = false;
        }
        continue;
      }
      if (!cache.anyAppliedState) continue;
      auto rootGo = cache.root.Get();
      if (!Alive(rootGo) || !RuntimeShapes::ActiveInHierarchy(rootGo)) continue;
      if (RuntimeStage::IsRootDisplayActive(rootPtr) || RuntimeGameBones::IsRootDisplayActive(rootPtr)) continue;
      for (auto& b : cache.bindings) {
        if (b.failed || !b.rule || b.rule->phase == EiemControlProgram::BonePosePhase::PostCloth ||
            !(b.clothBackends & ClothBackendBit(isMagica)) || !b.applied || b.ownedByAuthorMod) continue;
        auto targetTr = b.target.Get();
        if (Alive(targetTr) && !RuntimeBones::OwnsTransformFast(targetTr)) {
          try { RuntimeBones::Write(targetTr, *b.applied); } catch (...) {}
        }
      }
      for (auto& cr : cache.chainRules) {
        if (cr.failed || !cr.anyApplied || !cr.rule ||
            cr.rule->phase == EiemControlProgram::BonePosePhase::PostCloth) continue;
        for (auto& st : cr.strands) {
          if (st.ownedByAuthorMod) continue;
          for (auto& lk : st.links) {
            if (lk.failed || !(lk.clothBackends & ClothBackendBit(isMagica)) || !lk.applied) continue;
            auto tr = lk.bone.Get();
            if (Alive(tr) && !RuntimeBones::OwnsTransformFast(tr)) {
              try { RuntimeBones::WriteLocalPosRot(tr, *lk.applied); } catch (...) {}
            }
          }
        }
      }
      for (auto& ib : cache.interactiveBindings) {
        if (ib.failed || !ib.anyApplied || ib.ownedByAuthorMod || !ib.rule ||
            ib.rule->phase == EiemControlProgram::BonePosePhase::PostCloth) continue;
        for (auto& nd : ib.chain) {
          if (!nd.hasApplied) continue;
          auto tr = nd.bone.Get();
          if (!Alive(tr) || RuntimeBones::OwnsTransformFast(tr)) continue;
          const bool matchBackend = (nd.clothBackends & ClothBackendBit(isMagica)) != 0 ||
                                    (!isMagica && RuntimeGlobalCloth::IsDrivenBone(tr));
          if (!matchBackend) continue;
          try { RuntimeBones::WriteLocalPosRot(tr, nd.lastWrittenPos.data(), nd.lastWrittenRot.data()); } catch (...) {}
        }
      }
    }
    if (allSolvedThisFrame) return;
  }
  void* activeInteractRoot = anyInteractActive ? RuntimePointer::ActiveInteractRoot() : nullptr;
  Reconcile(frame, anyCustomGlobal, activeInteractRoot);
  // On-demand single-root binding when hovering/dragging any character or open-world NPC without pre-binding idle roots!
  if (Alive(activeInteractRoot) && !roots.count(activeInteractRoot)) {
    auto uIt = unmatchedRoots.find(activeInteractRoot);
    const bool alreadyUnmatched = uIt != unmatchedRoots.end() &&
                                  uIt->second.root.Get() == activeInteractRoot &&
                                  uIt->second.controlsRev == RuntimeControls::revision &&
                                  uIt->second.ownerRev == FullResourceReload::ownerRevision;
    if (!alreadyUnmatched) {
      BindRoot(activeInteractRoot, ResolveCharacterCodeForRoot(activeInteractRoot), nullptr, nullptr, false);
      if (auto it = roots.find(activeInteractRoot); it != roots.end()) AddRootToOwnedSet(it->second);
    }
  }
  if (totalBindings == 0) {
    anyRootHasAppliedState = false;
    return;
  }
  EnsureBoneReadMethods();
  const float dt = UpdateFrameDt(frame);
  const bool baseEnabled = active.load(std::memory_order_relaxed) &&
                           !RuntimeControls::panel.modsHidden &&
                           !RuntimeControls::panel.stopping;
  const bool storyActive = RuntimeControls::ProtectNativeAnimation();
  const uint64_t curBoneOwnerRev = RuntimeBones::ownershipRevision;
  const bool hasAnyAuthorLocalBones = !RuntimeBones::ownedTransforms.empty();
  bool triedPostClampCam = false;
  bool hasPostClampCam = false;
  std::array<float, 3> postClampCamPos{0.f, 0.f, 0.f};
  bool nextAnyRootApplied = false;

  for (auto& [rootPtr, cache] : roots) {
    if (!cache.HasAny()) continue;
    const bool stageActive = anyCustomGlobal && RuntimeStage::IsRootStageActive(rootPtr);
    const bool customAnimActive = stageActive || (anyCustomGlobal && RuntimeGameBones::IsRootCustomAnimated(rootPtr));
    // O(1) per-character early skip: idle squad members with no active non-custom rules do ZERO work!
    const bool rootIsInteractTarget = anyInteractActive && (rootPtr == activeInteractRoot);
    const bool charNonCustom = rootNonCustomActive(cache);
    if (!customAnimActive && !charNonCustom && !rootIsInteractTarget && !cache.anyAppliedState) {
      if (!postPose) cache.lastPreSolveFrame = frame;
      continue;
    }

    auto rootGo = cache.root.Get();
    if (!Alive(rootGo)) {
      if (!postPose) cache.lastPreSolveFrame = frame;
      continue;
    }
    if (baseEnabled && !RuntimeShapes::ActiveInHierarchy(rootGo)) {
      if (!postPose) cache.lastPreSolveFrame = frame;
      // Clear strand temporal state while squad actor is pooled/inactive so reactivating
      // at a different world position never injects a velocity/slerp spike.
      for (auto& cr : cache.chainRules) {
        for (auto& st : cr.strands) {
          st.smoothedRots.clear();
          st.hasPrevParentPosW = false;
        }
      }
      for (auto& ib : cache.interactiveBindings) {
        ib.smoothedLookDelta = {0.f, 0.f, 0.f, 1.f};
        ib.lastSmoothFrame = -1;
      }
      if (cache.anyAppliedState) nextAnyRootApplied = true;
      continue;
    }
    // Skip hidden native skeletons whose rendering is handled by a DisplayPose skeleton
    // (those are evaluated directly on the DisplayPose hierarchy via ApplyToDisplay).
    if (RuntimeStage::IsRootDisplayActive(rootPtr) || RuntimeGameBones::IsRootDisplayActive(rootPtr)) {
      if (!postPose) cache.lastPreSolveFrame = frame;
      if (cache.anyAppliedState) RestoreCacheNative(cache);
      continue;
    }
    if (!postPose && cache.lastPreSolveFrame == frame) {
      if (cache.anyAppliedState) nextAnyRootApplied = true;
      continue;
    }
    if (!postPose) cache.lastPreSolveFrame = frame;
    using Phase = EiemControlProgram::BonePosePhase;
    bool hasExplicitPostRuleOnRoot = false;
    if (postPose) {
      for (const auto& b : cache.bindings) {
        if (!b.failed && b.rule && (b.rule->phase == Phase::PostCloth || b.rule->phase == Phase::Both)) {
          hasExplicitPostRuleOnRoot = true;
          break;
        }
      }
      if (!hasExplicitPostRuleOnRoot) {
        for (const auto& cr : cache.chainRules) {
          if (!cr.failed && cr.rule && (cr.rule->phase == Phase::PostCloth || cr.rule->phase == Phase::Both)) {
            hasExplicitPostRuleOnRoot = true;
            break;
          }
        }
      }
      if (!hasExplicitPostRuleOnRoot) {
        for (const auto& ib : cache.interactiveBindings) {
          if (!ib.failed && ib.rule && (ib.rule->phase == Phase::PostCloth || ib.rule->phase == Phase::Both)) {
            hasExplicitPostRuleOnRoot = true;
            break;
          }
        }
      }
      if (hasExplicitPostRuleOnRoot && baseEnabled) {
        RuntimeGlobalCloth::CompleteMasterJob();
      }
    }

    // In PostPose after PreCloth already ran this frame, NEVER re-run auto SolveChain (which
    // double-stepped smoothing/slew). Run explicit phase=post_cloth/both rules (after CompleteMasterJob),
    // pure geometric PostCloth collision clamping for chain.post_cloth_clamp=true, plus any
    // non-clothMoving regular bindings!
    bool skipPostClothClampForDist = false;
    if (postPose && preRanThisFrame) {
      void* clampRootTr = nullptr;
      bool anyPostClamp = false;
      bool anyNonClothBinding = hasExplicitPostRuleOnRoot;
      if (!anyNonClothBinding) {
        for (const auto& b : cache.bindings) {
          if (!b.failed && b.rule && b.rule->phase != Phase::PreCloth && !b.clothMoving) {
            anyNonClothBinding = true;
            break;
          }
        }
      }
      if (!anyNonClothBinding) {
        for (const auto& ib : cache.interactiveBindings) {
          if (!ib.failed && ib.rule && ib.rule->phase != Phase::PreCloth && !ib.clothMoving &&
              (ib.chain.empty() || !RuntimeGlobalCloth::IsDrivenBone(ib.chain.back().bone.Get()))) {
            anyNonClothBinding = true;
            break;
          }
        }
      }
      for (const auto& cr : cache.chainRules) {
        if (!cr.failed && cr.rule && cr.rule->chainPose &&
            cr.rule->phase != Phase::PreCloth && cr.rule->chainPose->postClothClamp) {
          anyPostClamp = true;
          if (!clampRootTr) clampRootTr = cr.rootTr.Get();
          break;
        }
      }
      if (!anyPostClamp && !anyNonClothBinding) {
        if (cache.anyAppliedState) nextAnyRootApplied = true;
        continue;
      }
      // Distant (>35m) stand-ins skip post-cloth collision clamping to save per-link world reads.
      if (anyPostClamp && (stageActive || customAnimActive) && Alive(clampRootTr) && UnityApi::trWorldPosGetIcall) {
        if (!triedPostClampCam) {
          triedPostClampCam = true;
          std::array<float, 3> fwd{}, right{};
          hasPostClampCam = RuntimeStage::TryGetCameraTransform(postClampCamPos, fwd, right);
        }
        if (hasPostClampCam) {
          ::Vector3 rp{};
          UnityApi::trWorldPosGetIcall(clampRootTr, &rp);
          const float dx = rp.x - postClampCamPos[0];
          const float dy = rp.y - postClampCamPos[1];
          const float dz = rp.z - postClampCamPos[2];
          if ((dx * dx + dy * dy + dz * dz) > 35.f * 35.f) {
            skipPostClothClampForDist = true;
            if (!anyNonClothBinding) {
              if (cache.anyAppliedState) nextAnyRootApplied = true;
              continue;
            }
          }
        }
      }
    }

    bool rootAppliedNow = false;
    SourceRotCache rotCache;
    for (auto& b : cache.bindings) {
      if (b.failed || !b.rule) continue;
      const Phase bPhase = b.rule->phase;
      if (baseEnabled && !postPose && bPhase == Phase::PostCloth) continue;
      if (baseEnabled && postPose && bPhase == Phase::PreCloth) {
        if (b.applied) rootAppliedNow = true;
        continue;
      }
      const bool explicitPost = (bPhase == Phase::PostCloth || bPhase == Phase::Both);
      if (b.rule->requiresCustomAnimation && !customAnimActive && !b.applied) continue;
      if (postPose && preRanThisFrame && b.clothMoving && !explicitPost) {
        if (b.applied) rootAppliedNow = true;
        continue;
      }
      auto targetTr = b.target.Get();
      if (!Alive(targetTr)) { b.failed = true; continue; }
      // Cached O(1) local-Mod priority isolation (target AND its ancestors!).
      if (b.checkedBoneOwnerRev != curBoneOwnerRev) {
        bool owned = hasAnyAuthorLocalBones && RuntimeBones::OwnsTransformFast(targetTr);
        if (!owned && hasAnyAuthorLocalBones) {
          for (size_t ai : b.ancestorIndices) {
            if (ai < cache.sharedAncestors.size() &&
                RuntimeBones::OwnsTransformFast(cache.sharedAncestors[ai].Get())) {
              owned = true;
              break;
            }
          }
        }
        b.ownedByAuthorMod = owned;
        b.checkedBoneOwnerRev = curBoneOwnerRev;
      }
      if (b.ownedByAuthorMod) { b.applied.reset(); continue; }
      // Story/cutscene policy is controlled declaratively by INI via `runtime.story_active`
      // (only global plugin hide/disable overrides unconditionally here).
      if (!baseEnabled) {
        if (b.applied) {
          try { RuntimeBones::Write(targetTr, b.targetRest); } catch (...) {}
          b.applied.reset();
        }
        continue;
      }
      auto srcTr = b.source.Get();
      if (!Alive(srcTr)) { b.failed = true; continue; }
      auto src2Tr = b.source2.Get();
      try {
        TransformSample next{};
        bool condTrue = false;
        if (!ComputePose(b, srcTr, src2Tr, stageActive, customAnimActive, storyActive, rotCache, next, condTrue)) continue;
        if (!condTrue) {
          // Rule inactive (e.g. vanilla bone during vanilla gameplay): release cleanly and
          // never touch the bone so native game animation stays 100% intact.
          if (b.applied) {
            if (!(b.inClothChain && (stageActive || customAnimActive))) RuntimeBones::Write(targetTr, b.targetRest);
            b.applied.reset();
          }
          continue;
        }
        // For bones inside a cloth chain (which PrepareClothFrame / BeyondBoneCloth resets or
        // writes every frame), force write every PreCloth frame; and for explicit PostCloth/Both
        // passes, always force write so cloth/late-update mutations cannot mask the override.
        const bool forceWrite = (b.inClothChain && !postPose) || (postPose && explicitPost);
        const auto prev = b.applied.value_or(b.targetRest);
        if (!forceWrite && next == prev) {
          if (b.applied) rootAppliedNow = true;
          continue;
        }
        RuntimeBones::Write(targetTr, next);
        if (next == b.targetRest) b.applied.reset();
        else {
          b.applied = next;
          rootAppliedNow = true;
          if (!b.reported) {
            b.reported = true;
            Log("[GLOBAL-BONE-POSE-ACTIVE] package=%s rule=%s char=%s authoredPhys=%d customAnim=%d",
                b.package.c_str(), b.rule->id.c_str(), cache.character.c_str(),
                int(b.authoredPhysics), int(customAnimActive));
          }
        }
      } catch (const std::exception& error) {
        b.failed = true;
        Log("[GLOBAL-BONE-POSE-GAP] package=%s rule=%s reason=%s",
            b.package.c_str(), b.rule->id.c_str(), error.what());
      }
    }
    // Per-rule phase scheduling for chain rules (supports mixed pre_cloth / post_cloth / both / auto
    // chain rules on the same character without double-stepping smoothedRots).
    if (!cache.chainRules.empty()) {
      const auto* animKeyed = stageActive ? RuntimeStage::AnimatedBonesForRoot(rootPtr) : nullptr;
      bool anyUnsolvedForPass = false;
      bool anyExplicitBothSecondPass = false;
      bool anyAutoClampSecondPass = false;
      bool anyPreReplay = false;
      for (const auto& cr : cache.chainRules) {
        if (cr.failed || !cr.rule || !cr.rule->chainPose) continue;
        const Phase ph = cr.rule->phase;
        if (!postPose) {
          if (baseEnabled && ph == Phase::PostCloth) continue;
          if (cr.lastSolveFrame != frame) anyUnsolvedForPass = true;
          else if (baseEnabled && cr.anyApplied) anyPreReplay = true;
        } else {
          if (baseEnabled && ph == Phase::PreCloth) continue;
          if (cr.lastSolveFrame != frame) anyUnsolvedForPass = true;
          else if (preRanThisFrame && baseEnabled) {
            if (ph == Phase::Both) anyExplicitBothSecondPass = true;
            else if (ph == Phase::Auto && cr.rule->chainPose->postClothClamp) anyAutoClampSecondPass = true;
          }
        }
      }
      if (anyUnsolvedForPass) {
        ApplyChainRules(cache, baseEnabled, stageActive, customAnimActive, storyActive,
                        postPose, preRanThisFrame, nullptr, nullptr, animKeyed, dt, false, nullptr, frame);
        cache.lastChainSolveFrame = frame;
        cache.lastChainSolveWasPostPose = postPose;
      }
      if (anyExplicitBothSecondPass || (anyAutoClampSecondPass && !skipPostClothClampForDist)) {
        ApplyChainRules(cache, baseEnabled, stageActive, customAnimActive, storyActive,
                        true, true, nullptr, nullptr, animKeyed, 0.f, true, nullptr, frame,
                        skipPostClothClampForDist);
      }
      if (anyPreReplay) {
        auto isInteractiveActiveOnBone = [&](void* boneTr) noexcept -> bool {
          for (const auto& ib : cache.interactiveBindings) {
            if (!ib.anyApplied) continue;
            for (const auto& nd : ib.chain) {
              if (nd.hasApplied && nd.bone.Get() == boneTr) return true;
            }
          }
          return false;
        };
        for (auto& cr : cache.chainRules) {
          if (cr.failed || !cr.anyApplied || !cr.rule || cr.rule->phase == Phase::PostCloth ||
              cr.lastSolveFrame != frame) continue;
          for (auto& st : cr.strands) {
            if (st.ownedByAuthorMod) continue;
            for (auto& lk : st.links) {
              if (lk.failed || !lk.inClothChain || !lk.applied) continue;
              auto tr = lk.bone.Get();
              if (Alive(tr) && !RuntimeBones::OwnsTransformFast(tr) && !isInteractiveActiveOnBone(tr)) {
                try { RuntimeBones::WriteLocalPosRot(tr, *lk.applied); } catch (...) {}
              }
            }
          }
        }
      }
    }
    if (!cache.interactiveBindings.empty()) {
      const auto* animKeyed = stageActive ? RuntimeStage::AnimatedBonesForRoot(rootPtr) : nullptr;
      ApplyInteractiveBindings(cache, frame, baseEnabled, stageActive, customAnimActive, storyActive,
                               nullptr, nullptr, animKeyed, dt, postPose, preRanThisFrame);
      for (const auto& ib : cache.interactiveBindings) {
        if (ib.anyApplied) { rootAppliedNow = true; break; }
      }
    }
    for (const auto& cr : cache.chainRules) {
      if (cr.anyApplied) { rootAppliedNow = true; break; }
    }
    cache.anyAppliedState = rootAppliedNow;
    if (rootAppliedNow) nextAnyRootApplied = true;
  }
  anyRootHasAppliedState = nextAnyRootApplied;
}

// Evaluates global anti-clipping bone pose rules on a DisplayPose live-takeover skeleton
// (both RuntimeStage mode=display and RuntimeGameBones single-actor animations), reading
// dancing DisplayPose thigh bones and writing to DisplayPose skirt bones while feeding
// the clean DCC base pose + native leg/pelvis colliders into BeyondBoneCloth.
void ApplyToDisplay(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                    std::set<void*>& keyedSources, bool stageActive) noexcept {
  if (RuntimeControls::globalBonePoses.empty()) {
    if (!roots.empty()) RestoreAll();
    seenControlsRev = RuntimeControls::revision;
    return;
  }
  if (!Alive(rootGo)) return;
  if (seenControlsRev != RuntimeControls::revision) {
    RestoreAll();
    seenControlsRev = RuntimeControls::revision;
  }
  const bool baseEnabled = active.load(std::memory_order_relaxed) &&
                           !RuntimeControls::panel.modsHidden &&
                           !RuntimeControls::panel.stopping;
  auto it = roots.find(rootGo);
  if (it == roots.end()) {
    if (!baseEnabled) return;
    auto uIt = unmatchedRoots.find(rootGo);
    if (uIt != unmatchedRoots.end() && uIt->second.root.Get() == rootGo &&
        uIt->second.controlsRev == RuntimeControls::revision &&
        uIt->second.ownerRev == FullResourceReload::ownerRevision) {
      return;
    }
    // On-demand single-root bind: reuse pristine saved rest poses if available so F10
    // mid-dance rebinding never captures dancing bone poses as rest!
    const std::map<void*, TransformSample>* savedRest = nullptr;
    bool savedComplete = false;
    if (auto srIt = savedSpawnedRestPoses.find(rootGo);
        srIt != savedSpawnedRestPoses.end() && srIt->second.root.Get() == rootGo) {
      savedRest = &srIt->second.poses;
      savedComplete = srIt->second.completeTPose;
    }
    BindRoot(rootGo, ResolveCharacterCodeForRoot(rootGo), nullptr, savedRest, savedComplete);
    it = roots.find(rootGo);
    if (it != roots.end()) RebuildOwnedSet();
  }
  if (it == roots.end() || !it->second.HasAny()) return;
  if (!baseEnabled) {
    for (auto& b : it->second.bindings) b.displayApplied.reset();
    for (auto& cr : it->second.chainRules) {
      cr.anyDisplayApplied = false;
      for (auto& st : cr.strands) {
        st.displaySmoothedRots.clear();
        st.hasPrevDisplayParentPosW = false;
        for (auto& lk : st.links) lk.displayApplied.reset();
      }
    }
    for (auto& ib : it->second.interactiveBindings) {
      ib.anyDisplayApplied = false;
      ib.displaySmoothedLookDelta = {0.f, 0.f, 0.f, 1.f};
      for (auto& nd : ib.chain) nd.hasDisplayApplied = false;
    }
    return;
  }
  EnsureBoneReadMethods();
  const float dt = UpdateFrameDt(RuntimeShapes::lastFrame);
  // Snapshot animation-keyed bones BEFORE writing procedural poses so custom hand-animated
  // hair/skirt/tail keyframes and author local [Rule*] poses are never clobbered!
  static thread_local std::set<void*> animKeyedBuf;
  animKeyedBuf = keyedSources;
  const std::set<void*>& animKeyed = animKeyedBuf;
  SourceRotCache rotCache;
  const bool storyActive = RuntimeControls::ProtectNativeAnimation();
  const uint64_t curBoneOwnerRev = RuntimeBones::ownershipRevision;
  const bool hasAnyAuthorLocalBones = !RuntimeBones::ownedTransforms.empty();
  for (auto& b : it->second.bindings) {
    if (b.failed || !b.rule || b.rule->phase == EiemControlProgram::BonePosePhase::PostCloth) continue;
    auto sourceTarget = b.target.Get();
    if (!Alive(sourceTarget)) { b.displayApplied.reset(); continue; }
    if (b.checkedBoneOwnerRev != curBoneOwnerRev) {
      bool owned = hasAnyAuthorLocalBones && RuntimeBones::OwnsTransformFast(sourceTarget);
      if (!owned && hasAnyAuthorLocalBones) {
        for (size_t ai : b.ancestorIndices) {
          if (ai < it->second.sharedAncestors.size() &&
              RuntimeBones::OwnsTransformFast(it->second.sharedAncestors[ai].Get())) {
            owned = true;
            break;
          }
        }
      }
      b.ownedByAuthorMod = owned;
      b.checkedBoneOwnerRev = curBoneOwnerRev;
    }
    if (b.ownedByAuthorMod || animKeyed.count(sourceTarget)) {
      b.displayApplied.reset();
      continue;
    }
    auto dispTarget = display.Target(sourceTarget);
    if (!Alive(dispTarget)) continue;
    auto srcSource = b.source.Get();
    auto dispSource = Alive(srcSource) ? display.Target(srcSource) : nullptr;
    if (!Alive(dispSource)) continue;
    void* dispSource2 = nullptr;
    if (b.rule->ReadsSource2()) {
      auto s2 = b.source2.Get();
      dispSource2 = Alive(s2) ? display.Target(s2) : nullptr;
      if (!Alive(dispSource2)) continue;
    }
    try {
      TransformSample next{};
      bool condTrue = false;
      if (!ComputePose(b, dispSource, dispSource2, stageActive, true, storyActive, rotCache, next, condTrue) || !condTrue) {
        if (b.displayApplied) {
          RuntimeBones::Write(dispTarget, b.targetRest);
          b.displayApplied.reset();
        }
        continue;
      }
      RuntimeBones::Write(dispTarget, next);
      b.displayApplied = next;
      // Mark driven target as keyedSources so cloth projection feeds this lifted pose into
      // BeyondBoneCloth rather than falling back to the un-driven native idle pose.
      keyedSources.insert(sourceTarget);
      if (!b.reported && next != b.targetRest) {
        b.reported = true;
        Log("[GLOBAL-BONE-POSE-ACTIVE] mode=display package=%s rule=%s char=%s authoredPhys=%d stage=%d",
            b.package.c_str(), b.rule->id.c_str(), it->second.character.c_str(),
            int(b.authoredPhysics), int(stageActive));
      }
    } catch (...) {}
  }
  it->second.lastDisplayAnimKeyed = animKeyed;
  ApplyChainRules(it->second, true, stageActive, true, storyActive,
                  false, false, &display, &keyedSources, &animKeyed, dt, false);
  ApplyInteractiveBindings(it->second, RuntimeShapes::lastFrame, true, stageActive, true, storyActive,
                           &display, &keyedSources, &animKeyed, dt);
}

bool IsDisplayDrivenChainRoot(void* rootGo, void* srcBone) noexcept {
  if (!Alive(rootGo) || !srcBone || RuntimeControls::globalBonePoses.empty()) return false;
  auto it = roots.find(rootGo);
  if (it == roots.end()) return false;
  for (const auto& cr : it->second.chainRules) {
    if (cr.failed || !cr.anyDisplayApplied) continue;
    for (const auto& st : cr.strands) {
      if (st.ownedByAuthorMod || st.links.empty()) continue;
      const auto& rootLk = st.links[0];
      if (!rootLk.failed && !rootLk.clothMoving && rootLk.displayApplied && rootLk.bone.Get() == srcBone) {
        return true;
      }
    }
  }
  return false;
}

bool HasExplicitPostClothRules() noexcept {
  static uint64_t cachedRev = ~uint64_t(0);
  static bool cachedHas = false;
  if (cachedRev != RuntimeControls::revision) {
    cachedRev = RuntimeControls::revision;
    cachedHas = false;
    for (const auto& rt : RuntimeControls::globalBonePoses) {
      if (rt.rule && (rt.rule->phase == EiemControlProgram::BonePosePhase::PostCloth ||
                      rt.rule->phase == EiemControlProgram::BonePosePhase::Both)) {
        cachedHas = true;
        break;
      }
    }
  }
  return cachedHas;
}

void ClampDisplayPostCloth(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                           bool stageActive,
                           std::map<void*, TransformSample>* displaySolved) noexcept {
  if (RuntimeControls::globalBonePoses.empty() || !Alive(rootGo)) return;
  const bool baseEnabled = active.load(std::memory_order_relaxed) &&
                           !RuntimeControls::panel.modsHidden &&
                           !RuntimeControls::panel.stopping;
  if (!baseEnabled) return;
  auto it = roots.find(rootGo);
  if (it == roots.end() || !it->second.HasAny()) return;
  using Phase = EiemControlProgram::BonePosePhase;
  bool anyPostBinding = false;
  for (const auto& b : it->second.bindings) {
    if (!b.failed && b.rule && (b.rule->phase == Phase::PostCloth || b.rule->phase == Phase::Both)) {
      anyPostBinding = true;
      break;
    }
  }
  bool anyPostInteractive = false;
  for (const auto& ib : it->second.interactiveBindings) {
    if (!ib.failed && ib.rule && (ib.rule->phase == Phase::PostCloth || ib.rule->phase == Phase::Both)) {
      anyPostInteractive = true;
      break;
    }
  }
  if (it->second.chainRules.empty() && !anyPostBinding && !anyPostInteractive) return;
  EnsureBoneReadMethods();
  const bool storyActive = RuntimeControls::ProtectNativeAnimation();
  const auto* animKeyed = it->second.lastDisplayAnimKeyed.empty() ? nullptr : &it->second.lastDisplayAnimKeyed;

  if (anyPostBinding) {
    SourceRotCache rotCache;
    const uint64_t curBoneOwnerRev = RuntimeBones::ownershipRevision;
    const bool hasAnyAuthorLocalBones = !RuntimeBones::ownedTransforms.empty();
    for (auto& b : it->second.bindings) {
      if (b.failed || !b.rule || (b.rule->phase != Phase::PostCloth && b.rule->phase != Phase::Both)) continue;
      auto sourceTarget = b.target.Get();
      if (!Alive(sourceTarget)) continue;
      if (b.checkedBoneOwnerRev != curBoneOwnerRev) {
        bool owned = hasAnyAuthorLocalBones && RuntimeBones::OwnsTransformFast(sourceTarget);
        if (!owned && hasAnyAuthorLocalBones) {
          for (size_t ai : b.ancestorIndices) {
            if (ai < it->second.sharedAncestors.size() &&
                RuntimeBones::OwnsTransformFast(it->second.sharedAncestors[ai].Get())) {
              owned = true;
              break;
            }
          }
        }
        b.ownedByAuthorMod = owned;
        b.checkedBoneOwnerRev = curBoneOwnerRev;
      }
      if (b.ownedByAuthorMod || (animKeyed && animKeyed->count(sourceTarget))) continue;
      auto dispTarget = display.Target(sourceTarget);
      if (!Alive(dispTarget)) continue;
      auto srcSource = b.source.Get();
      auto dispSource = Alive(srcSource) ? display.Target(srcSource) : nullptr;
      if (!Alive(dispSource)) continue;
      void* dispSource2 = nullptr;
      if (b.rule->ReadsSource2()) {
        auto s2 = b.source2.Get();
        dispSource2 = Alive(s2) ? display.Target(s2) : nullptr;
        if (!Alive(dispSource2)) continue;
      }
      try {
        TransformSample next{};
        bool condTrue = false;
        if (!ComputePose(b, dispSource, dispSource2, stageActive, true, storyActive, rotCache, next, condTrue) || !condTrue) {
          continue;
        }
        RuntimeBones::Write(dispTarget, next);
        b.displayApplied = next;
        if (displaySolved) {
          if (auto dsIt = displaySolved->find(sourceTarget); dsIt != displaySolved->end()) {
            for (size_t k = 0; k < 7; ++k) dsIt->second[k] = next[k];
          }
        }
      } catch (...) {}
    }
  }
  if (!it->second.chainRules.empty()) {
    const float dt = UpdateFrameDt(RuntimeShapes::lastFrame);
    ApplyChainRules(it->second, true, stageActive, true, storyActive,
                    true, true, &display, nullptr, animKeyed, dt, true, displaySolved);
  }
  if (anyPostInteractive) {
    const float dt = UpdateFrameDt(RuntimeShapes::lastFrame);
    ApplyInteractiveBindings(it->second, RuntimeShapes::lastFrame, true, stageActive, true, storyActive,
                             &display, nullptr, animKeyed, dt, true, true, true, displaySolved);
  }
}
}  // namespace RuntimeGlobalBonePoses
} // namespace Entry
