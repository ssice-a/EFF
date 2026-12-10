#pragma once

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
    api.bound = true;
    Log("[GLOBAL-BONE-POSE-READY] bindposesApi=%d worldApi=%d mode=gly-root-hinge",
        int(api.getBindposes != nullptr), int(api.getPos != nullptr && api.getRot != nullptr));
  } catch (const std::exception& error) {
    Log("[GLOBAL-BONE-POSE-GAP] bind=%s", error.what());
  }
}

struct Mat4 {
  // Unity Matrix4x4 is column-major: m[col * 4 + row].
  float m[16]{};
  float At(int row, int col) const noexcept { return m[col * 4 + row]; }
  float& At(int row, int col) noexcept { return m[col * 4 + row]; }
};

inline Mat4 MulMat4(const Mat4& a, const Mat4& b) noexcept {
  Mat4 out;
  for (int c = 0; c < 4; ++c) {
    for (int r = 0; r < 4; ++r) {
      double s = 0.0;
      for (int k = 0; k < 4; ++k) s += double(a.At(r, k)) * double(b.At(k, c));
      out.At(r, c) = float(s);
    }
  }
  return out;
}

inline bool InvertAffineMat4(const Mat4& a, Mat4& out) noexcept {
  // General 4x4 Gauss-Jordan inverse (robust for any valid bindpose matrix).
  double aug[4][8]{};
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) aug[r][c] = double(a.At(r, c));
    aug[r][4 + r] = 1.0;
  }
  for (int col = 0; col < 4; ++col) {
    int pivot = col;
    double best = std::abs(aug[col][col]);
    for (int r = col + 1; r < 4; ++r) {
      if (std::abs(aug[r][col]) > best) {
        best = std::abs(aug[r][col]);
        pivot = r;
      }
    }
    if (best < 1e-10 || !std::isfinite(best)) return false;
    if (pivot != col) {
      for (int c = 0; c < 8; ++c) std::swap(aug[col][c], aug[pivot][c]);
    }
    const double invDiag = 1.0 / aug[col][col];
    for (int c = 0; c < 8; ++c) aug[col][c] *= invDiag;
    for (int r = 0; r < 4; ++r) {
      if (r == col) continue;
      const double f = aug[r][col];
      if (f == 0.0) continue;
      for (int c = 0; c < 8; ++c) aug[r][c] -= f * aug[col][c];
    }
  }
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      if (!std::isfinite(aug[r][4 + c])) return false;
      out.At(r, c) = float(aug[r][4 + c]);
    }
  }
  return true;
}

inline bool DecomposeMat4(const Mat4& mat, TransformSample& out) noexcept {
  const double px = mat.At(0, 3), py = mat.At(1, 3), pz = mat.At(2, 3);
  double c0[3] = {mat.At(0, 0), mat.At(1, 0), mat.At(2, 0)};
  double c1[3] = {mat.At(0, 1), mat.At(1, 1), mat.At(2, 1)};
  double c2[3] = {mat.At(0, 2), mat.At(1, 2), mat.At(2, 2)};
  double sx = std::sqrt(c0[0] * c0[0] + c0[1] * c0[1] + c0[2] * c0[2]);
  double sy = std::sqrt(c1[0] * c1[0] + c1[1] * c1[1] + c1[2] * c1[2]);
  double sz = std::sqrt(c2[0] * c2[0] + c2[1] * c2[1] + c2[2] * c2[2]);
  if (!(sx > 1e-6) || !(sy > 1e-6) || !(sz > 1e-6) ||
      !std::isfinite(sx) || !std::isfinite(sy) || !std::isfinite(sz)) return false;
  for (int i = 0; i < 3; ++i) { c0[i] /= sx; c1[i] /= sy; c2[i] /= sz; }
  // Gram-Schmidt orthonormalization so non-uniform ancestor scale / shear
  // never feeds a skewed matrix into quaternion extraction.
  const double dot01 = c0[0] * c1[0] + c0[1] * c1[1] + c0[2] * c1[2];
  for (int i = 0; i < 3; ++i) c1[i] -= dot01 * c0[i];
  const double len1 = std::sqrt(c1[0] * c1[0] + c1[1] * c1[1] + c1[2] * c1[2]);
  if (len1 < 1e-6) return false;
  for (int i = 0; i < 3; ++i) c1[i] /= len1;
  double cross[3] = {
      c0[1] * c1[2] - c0[2] * c1[1],
      c0[2] * c1[0] - c0[0] * c1[2],
      c0[0] * c1[1] - c0[1] * c1[0],
  };
  const double det = cross[0] * c2[0] + cross[1] * c2[1] + cross[2] * c2[2];
  if (std::abs(det) < 1e-6) return false;
  if (det < 0.0) {
    sx = -sx;
    for (int i = 0; i < 3; ++i) { c0[i] = -c0[i]; cross[i] = -cross[i]; }
  }
  for (int i = 0; i < 3; ++i) c2[i] = cross[i];
  // Rotation matrix R has orthonormal columns c0, c1, c2 -> R[row][col].
  const double r00 = c0[0], r01 = c1[0], r02 = c2[0];
  const double r10 = c0[1], r11 = c1[1], r12 = c2[1];
  const double r20 = c0[2], r21 = c1[2], r22 = c2[2];
  double qx = 0.0, qy = 0.0, qz = 0.0, qw = 1.0;
  const double trace = r00 + r11 + r22;
  if (trace > 0.0) {
    const double s = std::sqrt((std::max)(0.0, trace + 1.0)) * 2.0;
    if (s < 1e-9) return false;
    qw = 0.25 * s;
    qx = (r21 - r12) / s;
    qy = (r02 - r20) / s;
    qz = (r10 - r01) / s;
  } else if (r00 > r11 && r00 > r22) {
    const double s = std::sqrt((std::max)(0.0, 1.0 + r00 - r11 - r22)) * 2.0;
    if (s < 1e-9) return false;
    qw = (r21 - r12) / s;
    qx = 0.25 * s;
    qy = (r01 + r10) / s;
    qz = (r02 + r20) / s;
  } else if (r11 > r22) {
    const double s = std::sqrt((std::max)(0.0, 1.0 + r11 - r00 - r22)) * 2.0;
    if (s < 1e-9) return false;
    qw = (r02 - r20) / s;
    qx = (r01 + r10) / s;
    qy = 0.25 * s;
    qz = (r12 + r21) / s;
  } else {
    const double s = std::sqrt((std::max)(0.0, 1.0 + r22 - r00 - r11)) * 2.0;
    if (s < 1e-9) return false;
    qw = (r10 - r01) / s;
    qx = (r02 + r20) / s;
    qy = (r12 + r21) / s;
    qz = 0.25 * s;
  }
  const double qLen = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
  if (!(qLen > 1e-9) || !std::isfinite(qLen)) return false;
  out = {float(px), float(py), float(pz),
         float(qx / qLen), float(qy / qLen), float(qz / qLen), float(qw / qLen),
         float(sx), float(sy), float(sz)};
  for (float v : out) if (!std::isfinite(v)) return false;
  return true;
}

using BindPoseTables = std::vector<std::map<void*, Mat4>>;

inline BindPoseTables CollectRootBindMatrices(void* rootGo) noexcept {
  BindPoseTables result;
  if (!api.getBindposes || !Alive(rootGo) || !FullResourceReload::api.components ||
      !RuntimeGameBones::api.skinType.Get() || !RuntimeShapes::api.bones)
    return result;
  try {
    unsigned char inactive = 1;
    void* args[] = {RuntimeGameBones::api.skinType.Get(), &inactive};
    auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
    for (auto skin : FullResourceReload::ReferenceArray(arr.Get())) {
      if (!Alive(skin)) continue;
      auto mesh = RuntimeShapes::SourceMesh(skin);
      if (!Alive(mesh)) continue;
      auto bonesArr = Ref::Make(Call(RuntimeShapes::api.bones, skin), false);
      auto bones = FullResourceReload::ReferenceArray(bonesArr.Get());
      if (bones.empty()) continue;
      auto bpArr = Ref::Make(Call(api.getBindposes, mesh), false);
      size_t bpCount = 0;
      if (!bpArr.Get() || !ArrayLength(bpArr.Get(), &bpCount) || bpCount != bones.size()) continue;
      std::vector<Mat4> mats(bpCount);
      if (!CopyRaw(reinterpret_cast<char*>(bpArr.Get()) + 32, mats.data(), bpCount * sizeof(Mat4))) continue;
      std::map<void*, Mat4> smrMap;
      for (size_t i = 0; i < bones.size(); ++i) {
        if (Alive(bones[i])) smrMap.try_emplace(bones[i], mats[i]);
      }
      if (!smrMap.empty()) result.push_back(std::move(smrMap));
    }
  } catch (...) {}
  return result;
}

inline Mat4 IdentityMat4() noexcept {
  Mat4 out;
  out.At(0, 0) = 1.f;
  out.At(1, 1) = 1.f;
  out.At(2, 2) = 1.f;
  out.At(3, 3) = 1.f;
  return out;
}

inline Mat4 TrsToMat4(const TransformSample& s) noexcept {
  double qx = s[3], qy = s[4], qz = s[5], qw = s[6];
  const double qLen = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
  float x = 0.f, y = 0.f, z = 0.f, w = 1.f;
  if (qLen > 1e-9 && std::isfinite(qLen)) {
    x = float(qx / qLen);
    y = float(qy / qLen);
    z = float(qz / qLen);
    w = float(qw / qLen);
  }
  const float xx = x * x, yy = y * y, zz = z * z;
  const float xy = x * y, xz = x * z, yz = y * z;
  const float wx = w * x, wy = w * y, wz = w * z;
  const float sx = s[7], sy = s[8], sz = s[9];
  Mat4 m;
  m.At(0, 0) = (1.f - 2.f * (yy + zz)) * sx;
  m.At(1, 0) = (2.f * (xy + wz)) * sx;
  m.At(2, 0) = (2.f * (xz - wy)) * sx;
  m.At(3, 0) = 0.f;
  m.At(0, 1) = (2.f * (xy - wz)) * sy;
  m.At(1, 1) = (1.f - 2.f * (xx + zz)) * sy;
  m.At(2, 1) = (2.f * (yz + wx)) * sy;
  m.At(3, 1) = 0.f;
  m.At(0, 2) = (2.f * (xz + wy)) * sz;
  m.At(1, 2) = (2.f * (yz - wx)) * sz;
  m.At(2, 2) = (1.f - 2.f * (xx + yy)) * sz;
  m.At(3, 2) = 0.f;
  m.At(0, 3) = s[0];
  m.At(1, 3) = s[1];
  m.At(2, 3) = s[2];
  m.At(3, 3) = 1.f;
  return m;
}

inline EiemSkirtCapsule::Vec3 Mat4Pos(const Mat4& m) noexcept {
  return {m.At(0, 3), m.At(1, 3), m.At(2, 3)};
}

inline EiemSkirtCapsule::Quat Mat4Rot(const Mat4& m) noexcept {
  TransformSample s{};
  if (DecomposeMat4(m, s)) return {s[3], s[4], s[5], s[6]};
  return {0.f, 0.f, 0.f, 1.f};
}

inline bool TryBindRelativeMat4(void* refTr, void* boneTr, const BindPoseTables& smrBinds, Mat4& out) noexcept {
  if (smrBinds.empty() || !Alive(refTr) || !Alive(boneTr)) return false;
  for (const auto& smrMap : smrBinds) {
    auto rIt = smrMap.find(refTr);
    if (rIt == smrMap.end()) continue;
    auto bIt = smrMap.find(boneTr);
    if (bIt == smrMap.end()) continue;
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

struct Binding {
  std::string package;
  const EiemControlProgram::GlobalBonePoseRule* rule = nullptr;
  Ref root;
  Ref target;
  Ref source;
  Ref source2;
  std::string targetLeafLower;
  TransformSample targetRest{};
  Rotation sourceRest{0.f, 0.f, 0.f, 1.f};
  Rotation source2Rest{0.f, 0.f, 0.f, 1.f};
  bool authoredPhysics = false;
  bool inClothChain = false;
  bool clothMoving = false;
  std::vector<double> inputs;
  uint64_t checkedRevision = ~uint64_t(0);
  size_t stageActiveSlot = SIZE_MAX;
  size_t customAnimSlot = SIZE_MAX;
  size_t authoredPhysSlot = SIZE_MAX;
  size_t storyActiveSlot = SIZE_MAX;
  std::optional<TransformSample> applied;
  std::optional<TransformSample> displayApplied;
  bool reported = false;
  bool failed = false;
};

struct CapsuleRootBinding {
  Ref bone;
  std::string leafLower;
  TransformSample restPose{};
  EiemSkirtCapsule::RootSpec spec;
  float azimuth = 0.f;
  float heightAboveHip = 0.f;
  size_t neighborPrev = SIZE_MAX;
  size_t neighborNext = SIZE_MAX;
  float neighborPrevCos = 0.f;
  float neighborNextCos = 0.f;
  bool authoredPhysics = false;
  bool inClothChain = false;
  bool clothMoving = false;
  std::optional<TransformSample> applied;
  std::optional<TransformSample> displayApplied;
  std::optional<float> smoothedAngle;
  std::optional<float> displaySmoothedAngle;
  bool failed = false;
};

struct CapsuleRuleInstance {
  std::string package;
  const EiemControlProgram::GlobalBonePoseRule* rule = nullptr;
  Ref pelvis, thighL, thighR, calfL, calfR;
  EiemSkirtCapsule::Vec3 pelvisUpPelvis{0.f, 1.f, 0.f};
  EiemSkirtCapsule::Vec3 bindLThighDir{0.f, -1.f, 0.f};
  EiemSkirtCapsule::Vec3 bindRThighDir{0.f, -1.f, 0.f};
  float legScale = 1.f;
  std::vector<double> inputs;
  uint64_t checkedRevision = ~uint64_t(0);
  size_t stageActiveSlot = SIZE_MAX;
  size_t customAnimSlot = SIZE_MAX;
  size_t authoredPhysSlot = SIZE_MAX;
  size_t storyActiveSlot = SIZE_MAX;
  std::vector<CapsuleRootBinding> roots;
  std::vector<uint8_t> scratchActive;
  std::vector<float> scratchLift;
  std::vector<float> scratchNextLift;
  float cachedFrontLift = 1.f, cachedBackLift = 1.f, cachedSideLift = 1.f;
  float cachedFollowRatio = 1.12f, cachedLeadInDeg = 8.f, cachedClearanceShift = 0.020f;
  float cachedMaxAngleDeg = 128.f, cachedRingCoupling = 0.62f, cachedSmoothing = 0.10f;
  bool cachedParamsValid = false;
  bool cachedStageActive = false, cachedCustomAnim = false, cachedStoryActive = false;
  bool rootFlagsReady = false, hasAuthoredRoots = false, hasVanillaRoots = false;
  bool reported = false;
  bool failed = false;
};

struct RootCache {
  Ref root;
  std::string character;
  std::vector<Binding> bindings;
  std::vector<CapsuleRuleInstance> capsuleRules;
  bool HasAny() const noexcept { return !bindings.empty() || !capsuleRules.empty(); }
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

std::map<void*, RootCache> roots;
std::set<void*> ownedTargetTransforms;
size_t totalBindings = 0;
uint64_t seenControlsRev = ~uint64_t(0);
uint64_t seenOwnerRev = ~uint64_t(0);
int lastPreClothFrame = -1;
int lastPostPoseFrame = -1;
int lastReconcileFrame = -100;

bool OwnsTransform(void* tr) noexcept {
  return tr && ownedTargetTransforms.count(tr) != 0;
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

void RestoreCache(RootCache& cache) noexcept {
  if (!RuntimeShapes::managedAlive) return;
  try {
    RuntimeBones::BindMethods();
    for (auto& b : cache.bindings) {
      if (!b.applied) continue;
      auto tr = b.target.Get();
      if (Alive(tr) && !RuntimeBones::bones.count(tr)) {
        try { RuntimeBones::Write(tr, b.targetRest); } catch (...) {}
      }
      b.applied.reset();
    }
    for (auto& cr : cache.capsuleRules) {
      for (auto& ch : cr.roots) {
        ch.displayApplied.reset();
        ch.displaySmoothedAngle.reset();
        if (!ch.applied) continue;
        auto tr = ch.bone.Get();
        if (Alive(tr) && !RuntimeBones::bones.count(tr)) {
          try { RuntimeBones::Write(tr, ch.restPose); } catch (...) {}
        }
        ch.applied.reset();
        ch.smoothedAngle.reset();
      }
    }
  } catch (...) {}
}

void ClearDisplayForRoot(void* rootGo) noexcept {
  if (!rootGo) return;
  auto it = roots.find(rootGo);
  if (it == roots.end()) return;
  for (auto& cr : it->second.capsuleRules) {
    for (auto& ch : cr.roots) {
      ch.displayApplied.reset();
      ch.displaySmoothedAngle.reset();
    }
  }
}

void RestoreAll() noexcept {
  for (auto& [rootPtr, cache] : roots) RestoreCache(cache);
  roots.clear();
  ownedTargetTransforms.clear();
  totalBindings = 0;
  lastPreClothFrame = -1;
  lastPostPoseFrame = -1;
}

void RebuildOwnedSet() noexcept {
  ownedTargetTransforms.clear();
  totalBindings = 0;
  for (const auto& [rootPtr, cache] : roots) {
    totalBindings += cache.bindings.size();
    for (const auto& b : cache.bindings) {
      if (auto tr = b.target.Get(); Alive(tr) && !RuntimeBones::bones.count(tr))
        ownedTargetTransforms.insert(tr);
    }
    for (const auto& cr : cache.capsuleRules) {
      totalBindings += cr.roots.size();
      for (const auto& ch : cr.roots) {
        if (auto tr = ch.bone.Get(); Alive(tr) && !RuntimeBones::bones.count(tr))
          ownedTargetTransforms.insert(tr);
      }
    }
  }
}

void ClassifyRootCloth(void* rootGo, RootCache& cache) noexcept {
  if (!cache.HasAny() || !Alive(rootGo) || !FullResourceReload::api.goTransform) return;
  try {
    auto rootTr = Call(FullResourceReload::api.goTransform, rootGo);
    if (!Alive(rootTr)) return;
    const auto allChains = GameAnimationCloth::Collect(rootGo, rootTr, [](void*) { return true; }, true);
    std::set<void*> authoredClothRoots;
    for (const auto& chain : allChains) {
      if (!chain.authored) continue;
      for (const auto& rootRef : chain.roots) {
        if (void* rTr = rootRef.Get(); Alive(rTr)) authoredClothRoots.insert(rTr);
      }
    }
    // Pure topological provenance (zero hardcoded bone-name prefixes): a target bone is
    // authored physics if it is part of / descended from an authored cloth chain, OR is a
    // dedicated auxiliary parent whose direct children are all authored cloth roots.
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
    auto classifyBone = [&](void* boneTr, bool& outAuthored, bool& outInChain, bool& outMoving) {
      outAuthored = false;
      outInChain = false;
      outMoving = false;
      if (!Alive(boneTr)) return;
      for (const auto& chain : allChains) {
        const bool m = GameAnimationCloth::MayMove(chain, boneTr);
        const bool r = GameAnimationCloth::IsClothRoot(chain, boneTr);
        if (m) { outMoving = true; outInChain = true; }
        if (r) outInChain = true;
        if (chain.authored && (m || r)) outAuthored = true;
        if (chain.authored && !outAuthored) {
          for (const auto& rootRef : chain.roots) {
            void* rTr = rootRef.Get();
            if (Alive(rTr) && GameAnimationCloth::Descendant(boneTr, rTr)) {
              outAuthored = true;
              break;
            }
          }
        }
      }
      if (!outAuthored && isDedicatedAuthoredAimParent(boneTr)) outAuthored = true;
    };
    for (auto& b : cache.bindings) {
      classifyBone(b.target.Get(), b.authoredPhysics, b.inClothChain, b.clothMoving);
    }
    for (auto& cr : cache.capsuleRules) {
      for (auto& ch : cr.roots) {
        classifyBone(ch.bone.Get(), ch.authoredPhysics, ch.inClothChain, ch.clothMoving);
      }
    }
  } catch (...) {}
}

void RefreshRootCloth(void* rootGo) noexcept {
  if (!rootGo) return;
  auto it = roots.find(rootGo);
  if (it != roots.end()) ClassifyRootCloth(rootGo, it->second);
}

void BindRoot(void* rootGo, const std::string& character) noexcept {
  RootCache cache;
  try {
    cache.root = Ref::Make(rootGo, true);
  } catch (...) {
    return;
  }
  cache.character = character;
  if (!Alive(rootGo) || !FullResourceReload::api.goTransform || !FullResourceReload::api.childCount ||
      !FullResourceReload::api.getChild || !RuntimeShapes::api.name) {
    roots.insert_or_assign(rootGo, std::move(cache));
    return;
  }
  // Early character filter BEFORE 2048-node Transform BFS & CollectRootBindMatrices()!
  bool anyRuleMatchesChar = false;
  for (const auto& entry : RuntimeControls::globalBonePoses) {
    if (entry.rule && entry.rule->MatchesCharacter(character)) {
      anyRuleMatchesChar = true;
      break;
    }
  }
  if (!anyRuleMatchesChar) {
    roots.insert_or_assign(rootGo, std::move(cache));
    return;
  }
  try {
    auto rootTr = Call(FullResourceReload::api.goTransform, rootGo);
    if (!Alive(rootTr)) {
      roots.insert_or_assign(rootGo, std::move(cache));
      return;
    }
    struct BoneNode {
      void* tr;
      void* parentTr;
      std::string fullLower;
      std::string leafLower;
    };
    std::vector<BoneNode> nodes;
    nodes.reserve(256);
    std::map<void*, size_t> nodeIndex;
    std::map<void*, std::vector<size_t>> nodeChildren;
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
        auto leafLower = EiemRigProfile::NormalizeKey(rawName);
        if (leafLower.rfind("eff_skirtcol_", 0) == 0) continue;
        auto fullLower = prefix.empty() ? leafLower : (prefix + "/" + leafLower);
        const size_t idx = nodes.size();
        nodes.push_back({node, parentTr, fullLower, leafLower});
        nodeIndex[node] = idx;
        if (parentTr) nodeChildren[parentTr].push_back(idx);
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

    auto findBone = [&](const std::string& pattern) -> void* {
      for (const auto& n : nodes) {
        if (EiemControlProgram::GlobalBonePoseRule::MatchesBonePattern(n.fullLower, n.leafLower, pattern))
          return n.tr;
      }
      return nullptr;
    };

    const auto bindMats = CollectRootBindMatrices(rootGo);
    std::map<void*, TransformSample> restLocalCache;
    auto readRest = [&](void* tr) -> TransformSample {
      if (auto it = restLocalCache.find(tr); it != restLocalCache.end()) return it->second;
      TransformSample sample{};
      if (!TryBindLocalPose(tr, bindMats, sample)) sample = RuntimeGameBones::ReadPose(tr);
      restLocalCache.emplace(tr, sample);
      return sample;
    };

    // Compose exact T-Pose root-space matrices lazily only if any skirt_capsule rule exists.
    bool hasCapsuleRules = false;
    for (const auto& route : RuntimeControls::globalBonePoses) {
      if (route.owner && route.rule && route.rule->skirtCapsule && route.rule->MatchesCharacter(character)) {
        hasCapsuleRules = true;
        break;
      }
    }
    std::map<void*, Mat4> restRootMats;
    if (hasCapsuleRules) {
      restRootMats[rootTr] = IdentityMat4();
      for (const auto& n : nodes) {
        auto pIt = restRootMats.find(n.parentTr);
        const Mat4 pMat = (pIt != restRootMats.end()) ? pIt->second : IdentityMat4();
        restRootMats[n.tr] = MulMat4(pMat, TrsToMat4(readRest(n.tr)));
      }
    }

    std::set<void*> claimedTargets;
    for (const auto& route : RuntimeControls::globalBonePoses) {
      if (!route.owner || !route.rule) continue;
      const auto& rule = *route.rule;
      if (!rule.MatchesCharacter(character)) continue;

      if (rule.skirtCapsule) {
        using namespace EiemSkirtCapsule;
        const auto& cfg = *rule.skirtCapsule;
        void* pelvisTr = findBone(cfg.pelvisPattern);
        void* thighLTr = findBone(cfg.thighLPattern);
        void* thighRTr = findBone(cfg.thighRPattern);
        void* calfLTr = findBone(cfg.calfLPattern);
        void* calfRTr = findBone(cfg.calfRPattern);
        if (!Alive(pelvisTr) || !Alive(thighLTr) || !Alive(thighRTr) ||
            !Alive(calfLTr) || !Alive(calfRTr)) continue;
        void* footLTr = findBone(cfg.footLPattern);
        void* footRTr = findBone(cfg.footRPattern);
        void* toeLTr = findBone("bip001_l_toe0");
        void* toeRTr = findBone("bip001_r_toe0");

        Mat4 invPelvisRoot = IdentityMat4();
        if (auto pIt = restRootMats.find(pelvisTr); pIt != restRootMats.end())
          InvertAffineMat4(pIt->second, invPelvisRoot);

        auto pelvisSpaceMat = [&](void* tr) -> Mat4 {
          if (tr == pelvisTr) return IdentityMat4();
          Mat4 direct;
          if (TryBindRelativeMat4(pelvisTr, tr, bindMats, direct)) return direct;
          auto it = restRootMats.find(tr);
          if (it != restRootMats.end()) return MulMat4(invPelvisRoot, it->second);
          return IdentityMat4();
        };

        const Vec3 pLThigh = Mat4Pos(pelvisSpaceMat(thighLTr));
        const Vec3 pRThigh = Mat4Pos(pelvisSpaceMat(thighRTr));
        const Vec3 pLCalf = Mat4Pos(pelvisSpaceMat(calfLTr));
        const Vec3 pRCalf = Mat4Pos(pelvisSpaceMat(calfRTr));
        const Vec3 pLFoot = Alive(footLTr) ? Mat4Pos(pelvisSpaceMat(footLTr))
                                           : Add(pLCalf, Sub(pLCalf, pLThigh));
        const Vec3 pRFoot = Alive(footRTr) ? Mat4Pos(pelvisSpaceMat(footRTr))
                                           : Add(pRCalf, Sub(pRCalf, pRThigh));

        const float thighLenL = Length(Sub(pLCalf, pLThigh));
        const float thighLenR = Length(Sub(pRCalf, pRThigh));
        const float bindThighLen = 0.5f * (thighLenL + thighLenR);
        if (!(bindThighLen > 0.10f && bindThighLen < 1.5f)) continue;
        const float legScale = std::clamp(bindThighLen / 0.40f, 0.55f, 1.50f);

        const Vec3 hipMid = Scale(Add(pLThigh, pRThigh), 0.5f);
        const Vec3 kneeMid = Scale(Add(pLCalf, pRCalf), 0.5f);
        const Vec3 pelvisRight = NormalizeVec(Sub(pRThigh, pLThigh), {1.f, 0.f, 0.f});
        const Vec3 downRaw = NormalizeVec(Sub(kneeMid, hipMid), {0.f, -1.f, 0.f});
        const Vec3 upRaw = Sub(Scale(downRaw, -1.f), Scale(pelvisRight, Dot(Scale(downRaw, -1.f), pelvisRight)));
        const Vec3 pelvisUp = NormalizeVec(upRaw, {0.f, 1.f, 0.f});
        // Unity left-handed coords (+X=Right, +Y=Up, +Z=Forward): Cross(Right, Up) == +Z (Forward).
        Vec3 pelvisFwd = NormalizeVec(Cross(pelvisRight, pelvisUp), {0.f, 0.f, 1.f});
        if (Alive(toeLTr) && Alive(footLTr)) {
          const Vec3 toeVec = Sub(Mat4Pos(pelvisSpaceMat(toeLTr)), pLFoot);
          if (Length(toeVec) > 0.02f && Dot(pelvisFwd, toeVec) < 0.f) pelvisFwd = Scale(pelvisFwd, -1.f);
        } else if (Alive(toeRTr) && Alive(footRTr)) {
          const Vec3 toeVec = Sub(Mat4Pos(pelvisSpaceMat(toeRTr)), pRFoot);
          if (Length(toeVec) > 0.02f && Dot(pelvisFwd, toeVec) < 0.f) pelvisFwd = Scale(pelvisFwd, -1.f);
        }

        const Vec3 bindLThighDir = NormalizeVec(Sub(pLCalf, pLThigh), Scale(pelvisUp, -1.f));
        const Vec3 bindRThighDir = NormalizeVec(Sub(pRCalf, pRThigh), Scale(pelvisUp, -1.f));

        std::set<void*> legBones{pelvisTr, thighLTr, thighRTr, calfLTr, calfRTr};
        if (Alive(footLTr)) legBones.insert(footLTr);
        if (Alive(footRTr)) legBones.insert(footRTr);

        CapsuleRuleInstance inst;
        inst.package = route.owner->id;
        inst.rule = &rule;
        inst.pelvis = Ref::Make(pelvisTr, true);
        inst.thighL = Ref::Make(thighLTr, true);
        inst.thighR = Ref::Make(thighRTr, true);
        inst.calfL = Ref::Make(calfLTr, true);
        inst.calfR = Ref::Make(calfRTr, true);
        inst.pelvisUpPelvis = pelvisUp;
        inst.bindLThighDir = bindLThighDir;
        inst.bindRThighDir = bindRThighDir;
        inst.legScale = legScale;
        inst.inputs.assign(rule.InputCount() + rule.parameters.size(), 0.0);
        size_t slotCursor = 0;
        for (size_t bit = 0; bit < EiemControlProgram::GlobalBoneInputs.size(); ++bit) {
          if (!(rule.reads & (1u << bit))) continue;
          if (bit == 8) inst.stageActiveSlot = slotCursor;
          else if (bit == 9) inst.customAnimSlot = slotCursor;
          else if (bit == 10) inst.authoredPhysSlot = slotCursor;
          else if (bit == 11) inst.storyActiveSlot = slotCursor;
          ++slotCursor;
        }

        // Bind ONLY each skirt strand's fixed waist root B_0 (never B_1..B_k!) so native
        // BeyondBoneCloth simulates all child links cleanly with zero folding or jitter.
        std::set<void*> ruleClaimed;
        for (size_t ni = 0; ni < nodes.size(); ++ni) {
          const auto& n = nodes[ni];
          if (legBones.count(n.tr) || claimedTargets.count(n.tr)) continue;
          if (!rule.MatchesTarget(n.fullLower, n.leafLower)) continue;
          {
            bool ancestorClaimed = false;
            void* pCur = n.parentTr;
            for (int up = 0; up < 16 && pCur; ++up) {
              if (ruleClaimed.count(pCur)) { ancestorClaimed = true; break; }
              auto pIdx = nodeIndex.find(pCur);
              if (pIdx == nodeIndex.end()) break;
              pCur = nodes[pIdx->second].parentTr;
            }
            if (ancestorClaimed) continue;
          }

          // Geometric lower-body sanity filter: rejects collars/sleeves/hair/hats/props.
          const Mat4 m0 = pelvisSpaceMat(n.tr);
          const Vec3 p0 = Mat4Pos(m0);
          const Vec3 rel0 = Sub(p0, hipMid);
          const float hAboveHip = Dot(rel0, pelvisUp);
          if (hAboveHip < -0.40f * legScale || hAboveHip > 0.58f * legScale) continue;
          const Vec3 horiz0 = Sub(rel0, Scale(pelvisUp, hAboveHip));
          const float rHoriz0 = Length(horiz0);
          if (rHoriz0 > 0.55f * legScale) continue;

          // Verify hang direction against direct child(ren) so upward collars/bows are rejected.
          Vec3 firstChildPelvis = Add(p0, Scale(pelvisUp, -0.14f * legScale));
          if (auto chIt0 = nodeChildren.find(n.tr); chIt0 != nodeChildren.end() && !chIt0->second.empty()) {
            Vec3 avg{0.f, 0.f, 0.f};
            int cnt = 0;
            for (size_t ci : chIt0->second) {
              if (legBones.count(nodes[ci].tr)) continue;
              const Vec3 cp = Mat4Pos(pelvisSpaceMat(nodes[ci].tr));
              const float dLen = Length(Sub(cp, p0));
              if (dLen > 0.008f && dLen < 0.50f * legScale) {
                avg = Add(avg, cp);
                ++cnt;
              }
            }
            if (cnt > 0) {
              firstChildPelvis = Scale(avg, 1.f / float(cnt));
              const Vec3 d0 = Sub(firstChildPelvis, p0);
              if (Length(d0) > 0.01f && Dot(NormalizeVec(d0), Scale(pelvisUp, -1.f)) < -0.20f) continue;
            }
          }

          // Compute exact bind-pose outward horizontal radial direction in Pelvis space.
          Vec3 radial = horiz0;
          if (Length(radial) < 0.018f * legScale) {
            const Vec3 relC = Sub(firstChildPelvis, hipMid);
            radial = Sub(relC, Scale(pelvisUp, Dot(relC, pelvisUp)));
          }
          Vec3 outwardPelvis;
          if (Length(radial) >= 0.012f * legScale) {
            outwardPelvis = NormalizeVec(radial, pelvisFwd);
          } else {
            if (n.leafLower.find("back") != std::string::npos || n.leafLower.find("rear") != std::string::npos)
              outwardPelvis = Scale(pelvisFwd, -1.f);
            else if (n.leafLower.find("_l_") != std::string::npos || n.leafLower.rfind("l_", 0) == 0)
              outwardPelvis = Scale(pelvisRight, -1.f);
            else if (n.leafLower.find("_r_") != std::string::npos || n.leafLower.rfind("r_", 0) == 0)
              outwardPelvis = pelvisRight;
            else
              outwardPelvis = pelvisFwd;
          }

          // Fixed waist-tangent hinge axis in Pelvis space, transformed once into B_0's parent local frame!
          // Cross(-pelvisUp, outwardPelvis) is always unit-length (orthogonal) and rotates downward -> outward -> upward.
          const Vec3 hingePelvis = NormalizeVec(Cross(Scale(pelvisUp, -1.f), outwardPelvis), pelvisRight);
          const Mat4 parentPelvisMat = (n.parentTr && n.parentTr != pelvisTr) ? pelvisSpaceMat(n.parentTr) : IdentityMat4();
          const Quat invParentRotP = QuatConj(Mat4Rot(parentPelvisMat));
          const float parentColScale = Length({parentPelvisMat.At(0, 0), parentPelvisMat.At(1, 0), parentPelvisMat.At(2, 0)});
          const float parentPosUnitScale = parentColScale > 1e-4f ? std::clamp(1.f / parentColScale, 0.005f, 200.f) : 1.f;

          const auto restLocal = readRest(n.tr);
          CapsuleRootBinding ch;
          ch.bone = Ref::Make(n.tr, true);
          ch.leafLower = n.leafLower;
          ch.restPose = restLocal;
          ch.spec.restLocalRot = QuatNormalize({restLocal[3], restLocal[4], restLocal[5], restLocal[6]});
          ch.spec.restLocalPos = {restLocal[0], restLocal[1], restLocal[2]};
          ch.spec.outwardPelvis = outwardPelvis;
          ch.spec.hingeParentLocal = NormalizeVec(QuatRotate(invParentRotP, hingePelvis), {-1.f, 0.f, 0.f});
          ch.spec.outwardParentLocal = NormalizeVec(QuatRotate(invParentRotP, outwardPelvis), {0.f, 0.f, 1.f});
          ch.spec.upParentLocal = NormalizeVec(QuatRotate(invParentRotP, pelvisUp), {0.f, 1.f, 0.f});
          ch.spec.frontness = std::clamp(Dot(outwardPelvis, pelvisFwd), -1.f, 1.f);
          ch.spec.rightness = std::clamp(Dot(outwardPelvis, pelvisRight), -1.f, 1.f);
          ch.spec.wL = std::clamp(1.0f - (std::max)(0.f, ch.spec.rightness) * 1.6f, 0.f, 1.f);
          ch.spec.wR = std::clamp(1.0f - (std::max)(0.f, -ch.spec.rightness) * 1.6f, 0.f, 1.f);
          ch.spec.legScale = legScale;
          ch.spec.parentPosUnitScale = parentPosUnitScale;
          ch.azimuth = std::atan2(ch.spec.rightness, ch.spec.frontness);
          ch.heightAboveHip = hAboveHip;

          claimedTargets.insert(n.tr);
          ruleClaimed.insert(n.tr);
          inst.roots.push_back(std::move(ch));
        }

        // Build 360-degree waist-ring angular neighbor graph for smooth root arch continuity.
        if (inst.roots.size() >= 3) {
          std::vector<size_t> order(inst.roots.size());
          for (size_t i = 0; i < order.size(); ++i) order[i] = i;
          std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            return inst.roots[a].azimuth < inst.roots[b].azimuth;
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
            const float gPrev = angGap(inst.roots[cur].azimuth, inst.roots[prev].azimuth);
            const float hPrev = std::fabs(inst.roots[cur].heightAboveHip - inst.roots[prev].heightAboveHip);
            if (gPrev < kMaxGapRad && hPrev < 0.22f * legScale) {
              inst.roots[cur].neighborPrev = prev;
              inst.roots[cur].neighborPrevCos = std::cos(gPrev * 0.75f);
            }
            const float gNext = angGap(inst.roots[cur].azimuth, inst.roots[next].azimuth);
            const float hNext = std::fabs(inst.roots[cur].heightAboveHip - inst.roots[next].heightAboveHip);
            if (gNext < kMaxGapRad && hNext < 0.22f * legScale) {
              inst.roots[cur].neighborNext = next;
              inst.roots[cur].neighborNextCos = std::cos(gNext * 0.75f);
            }
          }
        }

        if (!inst.roots.empty()) cache.capsuleRules.push_back(std::move(inst));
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
        if (n.tr == srcTr || n.tr == src2Tr || claimedTargets.count(n.tr)) continue;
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
          ++slotCursor;
        }
        cache.bindings.push_back(std::move(b));
      }
    }
    ClassifyRootCloth(rootGo, cache);
    if (cache.HasAny()) {
      size_t authoredCount = 0;
      for (const auto& b : cache.bindings) if (b.authoredPhysics) ++authoredCount;
      size_t capsuleRoots = 0, capsuleAuthored = 0;
      for (const auto& cr : cache.capsuleRules) {
        capsuleRoots += cr.roots.size();
        for (const auto& ch : cr.roots) {
          if (ch.authoredPhysics) ++capsuleAuthored;
        }
      }
      Log("[GLOBAL-BONE-POSE-BIND] root=%p char=%s bindings=%zu authoredPhys=%zu skirtRoots=%zu skirtAuthored=%zu bindSmrs=%zu",
          rootGo, character.c_str(), cache.bindings.size(), authoredCount,
          capsuleRoots, capsuleAuthored, bindMats.size());
    }
  } catch (const std::exception& error) {
    Log("[GLOBAL-BONE-POSE-GAP] root=%p reason=%s", rootGo, error.what());
  }
  roots.insert_or_assign(rootGo, std::move(cache));
}

// Called right after spawning a fresh stand-in (while still in pristine T-pose rest)
// so unskinned helper bones never capture frame-0 dance poses as rest.
void NotifySpawnedRoot(void* rootGo, const std::string& rawCode) noexcept {
  if (RuntimeControls::globalBonePoses.empty() || !Alive(rootGo) || !RuntimeShapes::Main()) return;
  if (seenControlsRev != RuntimeControls::revision) {
    RestoreAll();
    seenControlsRev = RuntimeControls::revision;
  }
  std::string code = EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(rawCode));
  if (code.empty() && RuntimeShapes::api.name) {
    try { code = RuntimeGameBones::CharacterFromObjectName(String(Call(RuntimeShapes::api.name, rootGo))); }
    catch (...) {}
  }
  BindRoot(rootGo, code);
  RebuildOwnedSet();
}

void Reconcile(int frame) noexcept {
  if (RuntimeControls::globalBonePoses.empty()) {
    if (!roots.empty()) RestoreAll();
    seenControlsRev = RuntimeControls::revision;
    return;
  }
  static uint64_t seenStageSpawnRev = ~uint64_t(0);
  const bool revChanged = seenControlsRev != RuntimeControls::revision;
  const bool ownerChanged = seenOwnerRev != FullResourceReload::ownerRevision;
  const bool spawnChanged = seenStageSpawnRev != RuntimeStage::spawnRevision;
  if (!revChanged && !ownerChanged && !spawnChanged) return;
  lastReconcileFrame = frame;
  if (revChanged) {
    RestoreAll();
    seenControlsRev = RuntimeControls::revision;
  }
  seenOwnerRev = FullResourceReload::ownerRevision;
  seenStageSpawnRev = RuntimeStage::spawnRevision;

  std::map<void*, std::string> liveRoots;
  auto addRoot = [&](void* go, const std::string& rawPathOrCode) {
    if (!Alive(go) || liveRoots.count(go)) return;
    std::string code = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(rawPathOrCode));
    if (code.empty()) code = EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(rawPathOrCode));
    if (code.empty() && RuntimeShapes::api.name) {
      try { code = RuntimeGameBones::CharacterFromObjectName(String(Call(RuntimeShapes::api.name, go))); }
      catch (...) {}
    }
    liveRoots.emplace(go, std::move(code));
  };
  for (const auto& [k, live] : FullResourceReload::liveParts) addRoot(live.root.Get(), live.path);
  for (const auto& [k, cl] : FullResourceReload::liveControlledClones) addRoot(cl.root.Get(), cl.path);
  for (const auto& [k, mt] : FullResourceReload::liveMaterialClones) addRoot(mt.root.Get(), mt.path);
  for (const auto& [k, ui] : FullResourceReload::liveUIModels) addRoot(ui.root.Get(), ui.path);
  for (const auto& [k, hm] : FullResourceReload::liveHelperModels) addRoot(hm.root.Get(), {});
  for (const auto& [k, inst] : RuntimeStage::slots) {
    if (inst.active) addRoot(inst.root.Get(), inst.metrics.code);
  }

  bool changed = false;
  for (auto it = roots.begin(); it != roots.end();) {
    if (!liveRoots.count(it->first) || !Alive(it->second.root.Get())) {
      if (Alive(it->second.root.Get())) RestoreCache(it->second);
      it = roots.erase(it);
      changed = true;
    } else {
      ++it;
    }
  }
  for (const auto& [go, code] : liveRoots) {
    if (!roots.count(go)) {
      BindRoot(go, code);
      changed = true;
    }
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
  const uint64_t pkgRev = RuntimeControls::StateRevision(b.package);
  if (!rule.parameters.empty() && b.checkedRevision != pkgRev) {
    const auto& values = RuntimeControls::EffectiveValues(b.package);
    const auto offset = rule.InputCount();
    for (size_t i = 0; i < rule.parameters.size(); ++i) {
      if (auto vIt = values.find(rule.parameters[i]); vIt != values.end())
        inputs[offset + i] = vIt->second;
    }
    b.checkedRevision = pkgRev;
  }
  if (b.stageActiveSlot != SIZE_MAX) inputs[b.stageActiveSlot] = stageActive ? 1.0 : 0.0;
  if (b.customAnimSlot != SIZE_MAX) inputs[b.customAnimSlot] = (stageActive || customAnimActive) ? 1.0 : 0.0;
  if (b.authoredPhysSlot != SIZE_MAX) inputs[b.authoredPhysSlot] = b.authoredPhysics ? 1.0 : 0.0;
  if (b.storyActiveSlot != SIZE_MAX) inputs[b.storyActiveSlot] = storyActive ? 1.0 : 0.0;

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
    if (!RuntimeBones::methods.getRotation) return false;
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
    if (!RuntimeBones::methods.getRotation || !Alive(src2Tr)) return false;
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

void ApplyCapsuleRules(RootCache& cache, bool baseEnabled, bool stageActive,
                       bool customAnimActive, bool storyActive,
                       bool postPose, bool preRanThisFrame,
                       const RuntimeGameBones::DisplayPose::Binding* display,
                       std::set<void*>* keyedSources) noexcept {
  if (cache.capsuleRules.empty() || !api.getPos || !api.getRot) return;
  using namespace EiemSkirtCapsule;
  auto resolveTr = [&](void* srcTr) -> void* {
    if (!Alive(srcTr)) return nullptr;
    return display ? display->Target(srcTr) : srcTr;
  };
  for (auto& cr : cache.capsuleRules) {
    if (cr.failed || !cr.rule || !cr.rule->skirtCapsule || cr.roots.empty()) continue;
    const auto& rule = *cr.rule;
    const auto& cfg = *rule.skirtCapsule;
    auto& inputs = cr.inputs;
    const uint64_t pkgRev = RuntimeControls::StateRevision(cr.package);
    bool paramsChanged = false;
    if (!rule.parameters.empty() && cr.checkedRevision != pkgRev) {
      const auto& values = RuntimeControls::EffectiveValues(cr.package);
      const auto offset = rule.InputCount();
      for (size_t i = 0; i < rule.parameters.size(); ++i) {
        if (auto vIt = values.find(rule.parameters[i]); vIt != values.end())
          inputs[offset + i] = vIt->second;
      }
      cr.checkedRevision = pkgRev;
      paramsChanged = true;
    }
    if (cr.stageActiveSlot != SIZE_MAX) inputs[cr.stageActiveSlot] = stageActive ? 1.0 : 0.0;
    if (cr.customAnimSlot != SIZE_MAX) inputs[cr.customAnimSlot] = (stageActive || customAnimActive) ? 1.0 : 0.0;
    if (cr.storyActiveSlot != SIZE_MAX) inputs[cr.storyActiveSlot] = storyActive ? 1.0 : 0.0;

    auto releaseRoot = [&](CapsuleRootBinding& ch) {
      auto& prev = display ? ch.displayApplied : ch.applied;
      auto& prevSm = display ? ch.displaySmoothedAngle : ch.smoothedAngle;
      if (prev) {
        auto srcTr = ch.bone.Get();
        auto tr = resolveTr(srcTr);
        if (Alive(tr) && !RuntimeBones::bones.count(srcTr)) {
          if (!(!display && ch.inClothChain && stageActive)) {
            try { RuntimeBones::WriteLocalPosRot(tr, ch.restPose); } catch (...) {}
          }
        }
        prev.reset();
      }
      prevSm.reset();
    };

    if (!baseEnabled) {
      for (auto& ch : cr.roots) releaseRoot(ch);
      continue;
    }

    if (!cr.rootFlagsReady) {
      cr.hasAuthoredRoots = false;
      cr.hasVanillaRoots = false;
      for (const auto& ch : cr.roots) {
        if (ch.authoredPhysics) cr.hasAuthoredRoots = true;
        else cr.hasVanillaRoots = true;
      }
      cr.rootFlagsReady = true;
    }

    // Evaluate condition AT MOST TWICE (authored vs vanilla) instead of per-root!
    bool allowAuthored = false, allowVanilla = false;
    try {
      if (cr.authoredPhysSlot == SIZE_MAX) {
        const bool cond = rule.condition->EvaluateSlots(inputs) != 0;
        allowAuthored = cond;
        allowVanilla = cond;
      } else {
        if (cr.hasAuthoredRoots) {
          inputs[cr.authoredPhysSlot] = 1.0;
          allowAuthored = rule.condition->EvaluateSlots(inputs) != 0;
        }
        if (cr.hasVanillaRoots) {
          inputs[cr.authoredPhysSlot] = 0.0;
          allowVanilla = rule.condition->EvaluateSlots(inputs) != 0;
        }
      }
    } catch (...) {
      for (auto& ch : cr.roots) releaseRoot(ch);
      cr.failed = true;
      continue;
    }
    if (!allowAuthored && !allowVanilla) {
      for (auto& ch : cr.roots) releaseRoot(ch);
      continue;
    }

    // Read ONLY the 5 leg landmarks ONCE for the entire character (zero reads on skirt bones!).
    void* pelvisTr = resolveTr(cr.pelvis.Get());
    void* thighLTr = resolveTr(cr.thighL.Get());
    void* thighRTr = resolveTr(cr.thighR.Get());
    void* calfLTr = resolveTr(cr.calfL.Get());
    void* calfRTr = resolveTr(cr.calfR.Get());
    if (!Alive(pelvisTr) || !Alive(thighLTr) || !Alive(thighRTr) ||
        !Alive(calfLTr) || !Alive(calfRTr)) {
      if (!display) cr.failed = true;
      continue;
    }

    try {
      const Quat pelvisRotW = QuatNormalize(RuntimeBones::ReadWorldRot(pelvisTr, api.getRot));
      const Vec3 lThighW = RuntimeBones::ReadWorldPos(thighLTr, api.getPos);
      const Vec3 rThighW = RuntimeBones::ReadWorldPos(thighRTr, api.getPos);
      const Vec3 lCalfW = RuntimeBones::ReadWorldPos(calfLTr, api.getPos);
      const Vec3 rCalfW = RuntimeBones::ReadWorldPos(calfRTr, api.getPos);
      const Quat invPelvisRotW = QuatConj(pelvisRotW);
      const Vec3 curLThighDir = NormalizeVec(QuatRotate(invPelvisRotW, Sub(lCalfW, lThighW)), cr.bindLThighDir);
      const Vec3 curRThighDir = NormalizeVec(QuatRotate(invPelvisRotW, Sub(rCalfW, rThighW)), cr.bindRThighDir);

      if (!cr.cachedParamsValid || paramsChanged ||
          cr.cachedStageActive != stageActive ||
          cr.cachedCustomAnim != customAnimActive ||
          cr.cachedStoryActive != storyActive) {
        auto evalVal = [&](const EiemControlProgram::Expr& e, double fallback) -> float {
          if (!e) return float(fallback);
          const double v = e->EvaluateSlots(inputs);
          return std::isfinite(v) ? float(v) : float(fallback);
        };
        cr.cachedFrontLift = std::clamp(evalVal(cfg.frontLift, 1.0), 0.0f, 3.0f);
        cr.cachedBackLift = std::clamp(evalVal(cfg.backLift, 1.0), 0.0f, 3.0f);
        cr.cachedSideLift = std::clamp(evalVal(cfg.sideLift, 1.0), 0.0f, 3.0f);
        cr.cachedFollowRatio = std::clamp(evalVal(cfg.followRatio, 1.12), 0.0f, 2.0f);
        cr.cachedLeadInDeg = std::clamp(evalVal(cfg.leadIn, 8.0), 0.0f, 35.0f);
        cr.cachedClearanceShift = std::clamp(evalVal(cfg.clearanceShift, 0.020), 0.0f, 0.08f);
        cr.cachedMaxAngleDeg = std::clamp(evalVal(cfg.maxAngle, 128.0), 5.0f, 145.0f);
        cr.cachedRingCoupling = std::clamp(evalVal(cfg.ringCoupling, 0.62), 0.0f, 1.0f);
        cr.cachedSmoothing = std::clamp(evalVal(cfg.smoothing, 0.10), 0.0f, 0.85f);
        cr.cachedStageActive = stageActive;
        cr.cachedCustomAnim = customAnimActive;
        cr.cachedStoryActive = storyActive;
        cr.cachedParamsValid = true;
      }

      FrameSpec frame;
      frame.pelvisUpPelvis = cr.pelvisUpPelvis;
      frame.bindLThighDir = cr.bindLThighDir;
      frame.bindRThighDir = cr.bindRThighDir;
      frame.curLThighDir = curLThighDir;
      frame.curRThighDir = curRThighDir;
      frame.frontLift = cr.cachedFrontLift;
      frame.backLift = cr.cachedBackLift;
      frame.sideLift = cr.cachedSideLift;
      frame.followRatio = cr.cachedFollowRatio;
      frame.leadInDeg = cr.cachedLeadInDeg;
      frame.clearanceShift = cr.cachedClearanceShift;
      frame.maxAngleDeg = cr.cachedMaxAngleDeg;
      const float ringCoupling = cr.cachedRingCoupling;
      const float smoothing = cr.cachedSmoothing;

      // Pass 1: Compute singularity-free gly-style scalar lift angle for each active root B_0.
      const size_t nRoots = cr.roots.size();
      cr.scratchActive.assign(nRoots, 0);
      cr.scratchLift.assign(nRoots, 0.f);
      auto& rootActive = cr.scratchActive;
      auto& liftRad = cr.scratchLift;
      for (size_t ci = 0; ci < nRoots; ++ci) {
        auto& ch = cr.roots[ci];
        if (ch.failed) continue;
        if (!(ch.authoredPhysics ? allowAuthored : allowVanilla)) {
          releaseRoot(ch);
          continue;
        }
        void* srcBone = ch.bone.Get();
        if (!Alive(srcBone)) { if (!display) ch.failed = true; continue; }
        // Strict isolation: never overwrite skin Mod local [Rule...] or cloth-moving particles!
        if (!RuntimeBones::bones.empty() && RuntimeBones::bones.count(srcBone)) { releaseRoot(ch); continue; }
        if (!display && postPose && preRanThisFrame && ch.clothMoving) continue;
        rootActive[ci] = 1;
        liftRad[ci] = ComputeRawRootLiftRad(ch.spec, frame);
      }

      // Pass 2: Smooth 360-degree waist-ring scalar continuity on B_0 (zero oscillation, zero folding!).
      if (nRoots >= 3 && ringCoupling > 0.01f) {
        cr.scratchNextLift.resize(nRoots);
        for (int iter = 0; iter < 2; ++iter) {
          std::copy(liftRad.begin(), liftRad.end(), cr.scratchNextLift.begin());
          for (size_t ci = 0; ci < nRoots; ++ci) {
            if (!rootActive[ci]) continue;
            const auto& ch = cr.roots[ci];
            if (ch.neighborPrev < nRoots && rootActive[ch.neighborPrev] && ch.neighborPrevCos > 0.f)
              cr.scratchNextLift[ci] = (std::max)(cr.scratchNextLift[ci], liftRad[ch.neighborPrev] * (ringCoupling * ch.neighborPrevCos));
            if (ch.neighborNext < nRoots && rootActive[ch.neighborNext] && ch.neighborNextCos > 0.f)
              cr.scratchNextLift[ci] = (std::max)(cr.scratchNextLift[ci], liftRad[ch.neighborNext] * (ringCoupling * ch.neighborNextCos));
          }
          liftRad.swap(cr.scratchNextLift);
        }
      }

      // Pass 3: Scalar-smooth each root angle and write B_0's clean local hinge TRS.
      for (size_t ci = 0; ci < nRoots; ++ci) {
        if (!rootActive[ci]) continue;
        auto& ch = cr.roots[ci];
        void* srcBone = ch.bone.Get();
        void* dstBone = resolveTr(srcBone);
        if (!Alive(dstBone)) continue;

        float finalAng = liftRad[ci];
        auto& smSlot = display ? ch.displaySmoothedAngle : ch.smoothedAngle;
        if (smoothing > 0.01f && smSlot) {
          finalAng = *smSlot + (finalAng - *smSlot) * (1.0f - smoothing);
        }
        smSlot = finalAng;

        Quat writeQ{};
        Vec3 writePos{};
        bool moved = false;
        BuildRootPose(ch.spec, frame, finalAng, writeQ, writePos, moved);

        TransformSample next = ch.restPose;
        next[0] = writePos[0];
        next[1] = writePos[1];
        next[2] = writePos[2];
        next[3] = writeQ[0];
        next[4] = writeQ[1];
        next[5] = writeQ[2];
        next[6] = writeQ[3];

        auto& prevSlot = display ? ch.displayApplied : ch.applied;
        if (display) {
          if (moved || prevSlot) {
            RuntimeBones::WriteLocalPosRot(dstBone, next);
            if (moved) {
              prevSlot = next;
              if (keyedSources && !ch.clothMoving) keyedSources->insert(srcBone);
              if (!cr.reported) {
                cr.reported = true;
                Log("[GLOBAL-BONE-POSE-ACTIVE] mode=gly-root-display package=%s rule=%s char=%s roots=%zu authored=%d stage=%d",
                    cr.package.c_str(), rule.id.c_str(), cache.character.c_str(),
                    nRoots, int(ch.authoredPhysics), int(stageActive));
              }
            } else {
              prevSlot.reset();
            }
          }
        } else {
          // Only force-write PreCloth when actively lifted or releasing a prior lift;
          // never spam idle restPose writes onto stationary skirt roots!
          const bool forceWrite = (!postPose && ch.inClothChain && (moved || prevSlot.has_value()));
          const auto prev = prevSlot.value_or(ch.restPose);
          if (!forceWrite && !moved && !prevSlot) continue;
          if (!forceWrite && next == prev) continue;
          RuntimeBones::WriteLocalPosRot(dstBone, next);
          if (!moved && next == ch.restPose) prevSlot.reset();
          else {
            prevSlot = next;
            if (!cr.reported && moved) {
              cr.reported = true;
              Log("[GLOBAL-BONE-POSE-ACTIVE] mode=gly-root package=%s rule=%s char=%s roots=%zu authored=%d customAnim=%d",
                  cr.package.c_str(), rule.id.c_str(), cache.character.c_str(),
                  nRoots, int(ch.authoredPhysics), int(customAnimActive));
            }
          }
        }
      }
    } catch (const std::exception& error) {
      if (!display) cr.failed = true;
      Log("[GLOBAL-BONE-POSE-GAP] mode=gly-root package=%s rule=%s reason=%s",
          cr.package.c_str(), rule.id.c_str(), error.what());
    }
  }
}

void Apply(int frame, bool postPose) noexcept {
  if (RuntimeControls::globalBonePoses.empty() && roots.empty()) return;
  if (!RuntimeShapes::enabled || !RuntimeShapes::Main()) return;
  const bool preRanThisFrame = (lastPreClothFrame == frame);
  if (postPose) {
    if (lastPostPoseFrame == frame) return;
    lastPostPoseFrame = frame;
  } else {
    if (lastPreClothFrame == frame) return;
    lastPreClothFrame = frame;
  }
  Reconcile(frame);
  if (totalBindings == 0) return;
  EnsureBoneReadMethods();
  const bool baseEnabled = active.load(std::memory_order_relaxed) &&
                           !RuntimeControls::panel.modsHidden &&
                           !RuntimeControls::panel.stopping;
  const bool storyActive = RuntimeControls::ProtectNativeAnimation();
  for (auto& [rootPtr, cache] : roots) {
    if (!cache.HasAny()) continue;
    auto rootGo = cache.root.Get();
    if (!Alive(rootGo)) continue;
    if (baseEnabled && !RuntimeShapes::ActiveInHierarchy(rootGo)) continue;
    // Skip hidden native skeletons whose rendering is handled by a DisplayPose skeleton
    // (those are evaluated directly on the DisplayPose hierarchy via ApplyToDisplay).
    if (RuntimeStage::IsRootDisplayActive(rootPtr) || RuntimeGameBones::IsRootDisplayActive(rootPtr))
      continue;
    const bool stageActive = RuntimeStage::IsRootStageActive(rootPtr);
    // In PostPose after PreCloth already ran this frame, only refresh non-cloth-moving
    // helper/root bones on spawned stage actors so thighs & helper bones stay in 0-frame
    // lockstep without clobbering BeyondBoneCloth's simulated output bones.
    if (postPose && preRanThisFrame && !stageActive) continue;
    const bool customAnimActive = stageActive || RuntimeGameBones::IsRootCustomAnimated(rootPtr);
    SourceRotCache rotCache;
    for (auto& b : cache.bindings) {
      if (b.failed || !b.rule) continue;
      if (postPose && preRanThisFrame && b.clothMoving) continue;
      auto targetTr = b.target.Get();
      if (!Alive(targetTr)) { b.failed = true; continue; }
      // Strict local-Mod priority isolation: never overwrite a skin Mod's local [Rule...].
      if (RuntimeBones::bones.count(targetTr)) { b.applied.reset(); continue; }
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
            if (!(b.inClothChain && stageActive)) RuntimeBones::Write(targetTr, b.targetRest);
            b.applied.reset();
          }
          continue;
        }
        // For bones inside a cloth chain (which PrepareClothFrame / BeyondBoneCloth resets or
        // writes every frame), force write every PreCloth frame so cloth never feeds back drift.
        const bool forceWrite = (!postPose && b.inClothChain);
        const auto prev = b.applied.value_or(b.targetRest);
        if (!forceWrite && next == prev) continue;
        RuntimeBones::Write(targetTr, next);
        if (next == b.targetRest) b.applied.reset();
        else {
          b.applied = next;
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
    // Avoid double-smoothing skirt roots on spawned stand-ins when PreCloth already ran this frame.
    if (!(postPose && preRanThisFrame)) {
      ApplyCapsuleRules(cache, baseEnabled, stageActive, customAnimActive, storyActive,
                        postPose, preRanThisFrame, nullptr, nullptr);
    }
  }
}

// Evaluates global anti-clipping bone pose rules on a DisplayPose live-takeover skeleton
// (both RuntimeStage mode=display and RuntimeGameBones single-actor animations), reading
// dancing DisplayPose thigh bones and writing to DisplayPose skirt bones while feeding
// the clean DCC base pose + native leg/pelvis colliders into BeyondBoneCloth.
void ApplyToDisplay(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                    std::set<void*>& keyedSources, bool stageActive) noexcept {
  if (RuntimeControls::globalBonePoses.empty() || !Alive(rootGo)) return;
  const bool baseEnabled = active.load(std::memory_order_relaxed) &&
                           !RuntimeControls::panel.modsHidden &&
                           !RuntimeControls::panel.stopping;
  auto it = roots.find(rootGo);
  if (it == roots.end()) {
    if (!baseEnabled) return;
    Reconcile(RuntimeShapes::lastFrame);
    it = roots.find(rootGo);
  }
  if (it == roots.end() || !it->second.HasAny()) return;
  if (!baseEnabled) {
    for (auto& b : it->second.bindings) b.displayApplied.reset();
    for (auto& cr : it->second.capsuleRules) {
      for (auto& ch : cr.roots) {
        ch.displayApplied.reset();
        ch.displaySmoothedAngle.reset();
      }
    }
    return;
  }
  EnsureBoneReadMethods();
  SourceRotCache rotCache;
  const bool storyActive = RuntimeControls::ProtectNativeAnimation();
  for (auto& b : it->second.bindings) {
    if (b.failed || !b.rule) continue;
    auto sourceTarget = b.target.Get();
    if (!Alive(sourceTarget) || RuntimeBones::bones.count(sourceTarget)) {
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
      // Only mark non-cloth-moving bones (helper bones / cloth roots) as keyedSources so we
      // feed their lifted pose into cloth projection without disqualifying moving cloth chains.
      if (!b.clothMoving) keyedSources.insert(sourceTarget);
      if (!b.reported && next != b.targetRest) {
        b.reported = true;
        Log("[GLOBAL-BONE-POSE-ACTIVE] mode=display package=%s rule=%s char=%s authoredPhys=%d stage=%d",
            b.package.c_str(), b.rule->id.c_str(), it->second.character.c_str(),
            int(b.authoredPhysics), int(stageActive));
      }
    } catch (...) {}
  }
  ApplyCapsuleRules(it->second, true, stageActive, true, storyActive,
                    false, false, &display, &keyedSources);
}

void CollectDisplayBaseOverrides(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& /*display*/,
                                 std::vector<std::pair<void*, TransformSample>>& out) noexcept {
  auto it = roots.find(rootGo);
  if (it == roots.end()) return;
  for (const auto& b : it->second.bindings) {
    if (!b.displayApplied || b.clothMoving) continue;
    if (auto src = b.target.Get(); Alive(src)) out.emplace_back(src, *b.displayApplied);
  }
  for (const auto& cr : it->second.capsuleRules) {
    for (const auto& ch : cr.roots) {
      if (!ch.displayApplied || ch.clothMoving) continue;
      if (auto src = ch.bone.Get(); Alive(src)) out.emplace_back(src, *ch.displayApplied);
    }
  }
}
}  // namespace RuntimeGlobalBonePoses
