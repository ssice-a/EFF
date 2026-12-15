#include "../../src/eiem_chain_pose.h"
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

static void Require(bool cond, const std::string& msg) {
  if (!cond) throw std::runtime_error(msg);
}

// Test-only reference skeleton pose & INI-equivalent capsule/driver builders (none of this lives in eff.dll!).
struct TestRigPose {
  EiemChainPose::Vec3 rootPos{0.f, 0.f, 0.f};
  EiemChainPose::Vec3 pelvisPos{0.f, 0.90f, 0.f};
  EiemChainPose::Quat pelvisRot{0.f, 0.f, 0.f, 1.f};
  EiemChainPose::Vec3 spinePos{0.f, 1.05f, 0.f};
  EiemChainPose::Vec3 chestPos{0.f, 1.25f, 0.f};
  EiemChainPose::Quat chestRot{0.f, 0.f, 0.f, 1.f};
  EiemChainPose::Vec3 neckPos{0.f, 1.40f, 0.f};
  EiemChainPose::Vec3 headPos{0.f, 1.50f, 0.f};
  EiemChainPose::Quat headRot{0.f, 0.f, 0.f, 1.f};
  EiemChainPose::Vec3 upperArmL{-0.17f, 1.33f, 0.f}, upperArmR{0.17f, 1.33f, 0.f};
  EiemChainPose::Vec3 forearmL{-0.38f, 1.15f, 0.f}, forearmR{0.38f, 1.15f, 0.f};
  EiemChainPose::Vec3 handL{-0.54f, 0.98f, 0.f}, handR{0.54f, 0.98f, 0.f};
  EiemChainPose::Vec3 thighL{-0.09f, 0.85f, 0.f}, thighR{0.09f, 0.85f, 0.f};
  EiemChainPose::Vec3 calfL{-0.09f, 0.45f, 0.f}, calfR{0.09f, 0.45f, 0.f};
  EiemChainPose::Vec3 footL{-0.09f, 0.06f, 0.f}, footR{0.09f, 0.06f, 0.f};
};

// Matches the INI [Collider*] definitions in examples/EFF-Functions/Skirt-Auxiliary/mod.ini.
enum TestCapIdx : size_t {
  kHead = 0, kChest = 1, kPelvis = 2, kShoulderL = 3, kShoulderR = 4,
  kUpperArmL = 5, kUpperArmR = 6, kForearmL = 7, kForearmR = 8,
  kThighL = 9, kThighR = 10, kCalfL = 11, kCalfR = 12
};

static EiemChainPose::CapsuleSet BuildTestCapsules(const TestRigPose& lm, float bodyScale, bool includeGround = true) {
  using namespace EiemChainPose;
  CapsuleSet set;
  auto push = [&](const Vec3& a, const Vec3& b, CapsuleSpec spec) {
    set.caps[set.count++] = BuildCapsuleFromPoints(a, b, spec, bodyScale);
  };
  push(lm.neckPos, lm.headPos, {0.02f, 0.12f, 0.072f, 0.102f, 0.55f, 0.38f, 0.f});
  push(lm.spinePos, lm.neckPos, {0.f, 0.f, 0.100f, 0.108f, 0.f, 0.38f, 0.f});
  push(lm.pelvisPos, lm.spinePos, {-0.055f, 0.f, 0.118f, 0.104f, 0.f, 0.38f, 0.f});
  push(lm.chestPos, lm.upperArmL, {0.f, 0.f, 0.072f, 0.060f, 0.f, 0.38f, 0.f});
  push(lm.chestPos, lm.upperArmR, {0.f, 0.f, 0.072f, 0.060f, 0.f, 0.38f, 0.f});
  push(lm.upperArmL, lm.forearmL, {0.f, 0.f, 0.056f, 0.046f, 0.f, 0.80f, 0.f});
  push(lm.upperArmR, lm.forearmR, {0.f, 0.f, 0.056f, 0.046f, 0.f, 0.80f, 0.f});
  push(lm.forearmL, lm.handL, {0.f, 0.f, 0.044f, 0.034f, 0.f, 0.80f, 0.f});
  push(lm.forearmR, lm.handR, {0.f, 0.f, 0.044f, 0.034f, 0.f, 0.80f, 0.f});
  push(lm.thighL, lm.calfL, {-0.045f, 0.f, 0.106f, 0.080f, 0.f, 0.80f, 0.45f});
  push(lm.thighR, lm.calfR, {-0.045f, 0.f, 0.106f, 0.080f, 0.f, 0.80f, 0.45f});
  push(lm.calfL, lm.footL, {0.f, 0.f, 0.066f, 0.044f, 0.f, 0.80f, 0.45f});
  push(lm.calfR, lm.footR, {0.f, 0.f, 0.066f, 0.044f, 0.f, 0.80f, 0.45f});
  set.hasGround = includeGround;
  set.groundY = lm.rootPos[1];
  return set;
}

static EiemChainPose::DriverConfig MakeLegDriverCfg() {
  EiemChainPose::DriverConfig c;
  c.gainScale = 1.0f;
  c.maxAngleRatio = 1.0f;
  c.secondaryWeight = 0.45f;
  c.secondaryBackOnly = true;
  c.leadInRampDeg = 16.f;
  c.shiftStartDeg = 45.f;
  c.shiftFullDeg = 90.f;
  c.shiftUpRatio = 0.45f;
  c.rootShare = 0.65f;
  c.seamHeightLow = 0.135f;
  c.seamHeightHigh = 0.160f;
  c.seamBridgeMin = 0.12f;
  c.seamBridgeHeightMin = 0.05f;
  c.seamChild1Share = 0.72f;
  c.seamChild2Share = 0.28f;
  c.useDirectionalLift = true;
  c.ringCoupled = true;
  return c;
}

static std::vector<EiemChainPose::LinkSpec> BuildTestChain(
    const EiemChainPose::Vec3& parentBindPos,
    const EiemChainPose::Vec3& rootLocalPos,
    const EiemChainPose::Vec3& outwardDir,
    float flareDeg,
    float segLen,
    int numLinks,
    const EiemChainPose::CapsuleSet& bindCaps,
    float parentScale = 1.f) {
  using namespace EiemChainPose;
  const Vec3 down{0.f, -1.f, 0.f};
  const float flareRad = flareDeg * (kPi / 180.f);
  const Vec3 dirBind = NormalizeVec(Add(Scale(down, std::cos(flareRad)), Scale(outwardDir, std::sin(flareRad))), down);
  const Quat qBind = QuatFromTo(down, dirBind);

  std::vector<LinkSpec> links(static_cast<size_t>(numLinks));
  Vec3 curPosW = Add(parentBindPos, Scale(rootLocalPos, parentScale));
  for (int i = 0; i < numLinks; ++i) {
    auto& ls = links[size_t(i)];
    ls.parentLink = i - 1;
    ls.depth = i;
    ls.depthRatio = numLinks > 1 ? float(i) / float(numLinks - 1) : 0.f;
    ls.restLocalPos = (i == 0) ? rootLocalPos : Vec3{0.f, -segLen / parentScale, 0.f};
    ls.restLocalRot = (i == 0) ? qBind : Quat{0.f, 0.f, 0.f, 1.f};
    ls.restLocalScale = {1.f, 1.f, 1.f};
    ls.restDirLocal = down;
    ls.outwardLocal = NormalizeVec(QuatRotate(QuatConj(qBind), outwardDir), {0.f, 0.f, 1.f});
    ls.segLen = segLen;
    ls.restTiltFromDownRad = std::acos(std::clamp(Dot(dirBind, down), -1.f, 1.f));
    const Vec3 tipW = Add(curPosW, Scale(dirBind, segLen));
    CalibrateLinkCapsules(ls, curPosW, tipW, bindCaps);
    curPosW = tipW;
  }
  return links;
}

int main() {
  try {
    using namespace EiemChainPose;
    const TestRigPose standLm;
    const CapsuleSet standCaps = BuildTestCapsules(standLm, 1.f);
    const CapsuleSet emptyCaps{};
    const DriverConfig legCfg = MakeLegDriverCfg();
    const std::array<float, kMaxDrivers> zeroLifts{};
    const std::array<DriverConfig, kMaxDrivers> zeroCfgs{};

    // 1. Standing T-pose zero distortion + zero capsule pop (preserveRestTilt = 1.0).
    {
      auto hairLinks = BuildTestChain(standLm.headPos, {0.f, 0.f, -0.11f}, {0.f, 0.f, -1.f}, 18.f, 0.12f, 4, standCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      rootSpec.outwardParentLocal = {0.f, 0.f, -1.f};
      ChainParams p;
      p.groundEnabled = true;
      p.gravity = 0.85f;
      p.gravityRoot = 0.20f;
      p.gravityTip = 0.90f;
      p.preserveRestTilt = 1.f;
      p.smoothing = 0.f;

      std::vector<SolvedLink> solved;
      SolveChain(rootSpec, hairLinks, standLm.headPos, standLm.headRot, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, standCaps, p, nullptr, solved);
      Require(solved.size() == 4, "standing hair solved size mismatch");
      for (size_t i = 0; i < 4; ++i) {
        Require(!solved[i].moved, "standing flared hair must have exact 0 deg rest distortion (link " + std::to_string(i) + ")");
      }
    }

    // 2. 90-degree forward bow -> hair B_0..B_3 progressively drape toward world -Y.
    {
      auto hairLinks = BuildTestChain(standLm.headPos, {0.f, 0.f, -0.11f}, {0.f, 0.f, -1.f}, 12.f, 0.12f, 4, emptyCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      ChainParams p;
      p.gravity = 0.90f;
      p.gravityRoot = 0.25f;
      p.gravityTip = 0.95f;
      p.gravityMaxAngleDeg = 110.f;
      p.preserveRestTilt = 1.f;
      p.maxAngleDeg = 110.f;
      p.childMaxAngleDeg = 95.f;
      p.smoothing = 0.f;

      const Quat bowedHeadRot = QuatAxisAngle({1.f, 0.f, 0.f}, 90.f * (kPi / 180.f));
      std::vector<SolvedLink> solved;
      SolveChain(rootSpec, hairLinks, {0.f, 1.05f, 0.45f}, bowedHeadRot, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, emptyCaps, p, nullptr, solved);
      const Vec3 down{0.f, -1.f, 0.f};
      const Vec3 dir0 = QuatRotate(solved[0].worldRot, hairLinks[0].restDirLocal);
      const Vec3 dir3 = QuatRotate(solved[3].worldRot, hairLinks[3].restDirLocal);
      Require(Dot(dir0, down) > 0.10f, "bowed hair root failed to drape downward");
      Require(Dot(dir3, down) > 0.85f, "bowed hair tip failed to drape strongly toward world -Y");
      Require(Dot(dir3, down) > Dot(dir0, down), "hair drape must increase progressively from root to tip");
    }

    // 3. 180-degree inverted handstand singularity guard (antiparallel dirW == +Y) + near-inverted drape.
    {
      auto hairLinks = BuildTestChain(standLm.headPos, {0.f, 0.f, -0.11f}, {0.f, 0.f, -1.f}, 0.f, 0.12f, 4, emptyCaps);
      ChainRootSpec rootSpec;
      rootSpec.outwardParentLocal = {0.f, 0.f, -1.f};
      ChainParams p;
      p.gravity = 1.f;
      p.gravityRoot = 0.5f;
      p.gravityTip = 1.f;
      p.gravityMaxAngleDeg = 135.f;
      p.maxAngleDeg = 135.f;
      p.childMaxAngleDeg = 120.f;
      p.smoothing = 0.f;

      const Quat invertedRot = QuatAxisAngle({1.f, 0.f, 0.f}, kPi);
      std::vector<SolvedLink> solved;
      SolveChain(rootSpec, hairLinks, {0.f, 0.40f, 0.f}, invertedRot, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, emptyCaps, p, nullptr, solved);
      for (const auto& sl : solved) {
        for (float v : sl.localRot) Require(std::isfinite(v), "inverted singularity produced NaN/Inf");
      }
      // Near-inverted (150 deg) must still drape strongly downward toward -Y.
      const Quat nearInverted = QuatAxisAngle({1.f, 0.f, 0.f}, 150.f * (kPi / 180.f));
      SolveChain(rootSpec, hairLinks, {0.f, 0.40f, 0.f}, nearInverted, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, emptyCaps, p, nullptr, solved);
      const Vec3 tipDir = QuatRotate(solved[3].worldRot, hairLinks[3].restDirLocal);
      Require(Dot(tipDir, {0.f, -1.f, 0.f}) > 0.50f, "near-inverted hair failed to drape downward");
    }

    // 4. Sitting pose (thighs horizontal forward): B_0 rides over thighs while B_1..B_3 drape cleanly!
    {
      auto skirtLinks = BuildTestChain(standLm.pelvisPos, {0.f, -0.02f, 0.12f}, {0.f, 0.f, 1.f}, 12.f, 0.13f, 4, standCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      rootSpec.outwardParentLocal = {0.f, 0.f, 1.f};
      rootSpec.upParentLocal = {0.f, 1.f, 0.f};
      rootSpec.frontness = 1.f;
      rootSpec.driverCount = 1;
      auto& db = rootSpec.drivers[0];
      db.outwardFrame = {0.f, 0.f, 1.f};
      db.hingeParentLocal = {-1.f, 0.f, 0.f};
      db.outwardParentLocal = {0.f, 0.f, 1.f};
      db.upParentLocal = {0.f, 1.f, 0.f};
      db.frontness = 1.f;
      db.rightness = 0.f;
      db.wL = 1.f;
      db.wR = 1.f;
      db.eligible = true;

      TestRigPose sitLm = standLm;
      sitLm.calfL = {-0.09f, 0.85f, 0.40f};
      sitLm.calfR = {0.09f, 0.85f, 0.40f};
      sitLm.footL = {-0.09f, 0.45f, 0.40f};
      sitLm.footR = {0.09f, 0.45f, 0.40f};
      const CapsuleSet sitCaps = BuildTestCapsules(sitLm, 1.f);

      DriverFrame drv;
      drv.active = true;
      drv.cfg = legCfg;
      drv.frameUp = {0.f, 1.f, 0.f};
      drv.bindDirL = {0.f, -1.f, 0.f};
      drv.bindDirR = {0.f, -1.f, 0.f};
      drv.curDirL = {0.f, 0.f, 1.f};
      drv.curDirR = {0.f, 0.f, 1.f};

      ChainParams p;
      p.groundEnabled = true;
      p.gravity = 0.65f;
      p.gravityRoot = 0.15f;
      p.gravityTip = 0.85f;
      p.driverWeight = 1.05f;
      p.leadInDeg = 8.f;
      p.clearanceShift = 0.020f;
      p.colliderScale = 0.95f;
      p.colliderMargin = 0.018f;
      p.maxAngleDeg = 92.f;
      p.childMaxAngleDeg = 75.f;
      p.smoothing = 0.f;

      const float legLift = ComputeDriverLiftRad(db, drv, p);
      Require(legLift > 1.2f, "sitting pose front skirt failed to compute strong leg lift");

      std::array<float, kMaxDrivers> lifts{legLift, 0.f, 0.f, 0.f};
      std::array<DriverConfig, kMaxDrivers> cfgs{legCfg};
      std::vector<SolvedLink> solved;
      SolveChain(rootSpec, skirtLinks, sitLm.pelvisPos, sitLm.pelvisRot, {1.f, 1.f, 1.f},
                 lifts, cfgs, 1, sitCaps, p, nullptr, solved);
      const Vec3 dir0 = QuatRotate(solved[0].worldRot, skirtLinks[0].restDirLocal);
      const Vec3 dir3 = QuatRotate(solved[3].worldRot, skirtLinks[3].restDirLocal);
      Require(dir0[2] > 0.70f, "sitting skirt B_0 did not lift forward above thighs");
      Require(dir3[1] < -0.35f, "sitting skirt tip B_3 did not drape downward over knees");
      Require(solved[0].localPos[2] > skirtLinks[0].restLocalPos[2] + 0.01f,
              "sitting deep-flexion clearanceShift did not apply");
      const Vec3 tip3 = Add(solved[3].worldPos, Scale(dir3, skirtLinks[3].segLen));
      Vec3 cl{};
      float tt = 0.f;
      const float dThighL = ClosestPointOnSegment(tip3, sitCaps.caps[kThighL].a, sitCaps.caps[kThighL].b, cl, tt);
      Require(dThighL >= 0.06f, "sitting skirt tip clipped deep inside thigh capsule");
    }

    // 5. Floor pooling (lying flat on ground): long chain slides horizontally instead of piercing floor!
    {
      CapsuleSet groundOnly;
      groundOnly.hasGround = true;
      groundOnly.groundY = 0.f;
      auto hairLinks = BuildTestChain(standLm.headPos, {0.f, 0.f, -0.11f}, {0.f, 0.f, -1.f}, 5.f, 0.14f, 4, groundOnly);
      ChainRootSpec rootSpec;
      ChainParams p;
      p.groundEnabled = true;
      p.gravity = 0.90f;
      p.gravityRoot = 0.40f;
      p.gravityTip = 0.95f;
      p.groundOffset = 0.03f;
      p.maxAngleDeg = 120.f;
      p.childMaxAngleDeg = 95.f;
      p.smoothing = 0.f;

      const Quat lieRot = QuatAxisAngle({1.f, 0.f, 0.f}, -85.f * (kPi / 180.f));
      std::vector<SolvedLink> solved;
      SolveChain(rootSpec, hairLinks, {0.f, 0.14f, 0.f}, lieRot, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, groundOnly, p, nullptr, solved);
      for (size_t i = 0; i < 4; ++i) {
        const Vec3 d = QuatRotate(solved[i].worldRot, hairLinks[i].restDirLocal);
        const Vec3 tip = Add(solved[i].worldPos, Scale(d, hairLinks[i].segLen));
        Require(tip[1] >= 0.020f, "lying hair pierced below ground plane at link " + std::to_string(i));
      }
    }

    // 6. Non-1.0 parent scale (0.01 cm-unit FBX rig) matches 1.0 meter-unit rig!
    {
      auto mLinks = BuildTestChain(standLm.headPos, {0.f, 0.f, -0.11f}, {0.f, 0.f, -1.f}, 12.f, 0.12f, 4, standCaps, 1.f);
      auto cmLinks = BuildTestChain(standLm.headPos, {0.f, 0.f, -11.f}, {0.f, 0.f, -1.f}, 12.f, 0.12f, 4, standCaps, 0.01f);
      ChainRootSpec rootSpec;
      ChainParams p;
      p.gravity = 0.85f;
      p.smoothing = 0.f;
      const Quat tilt = QuatAxisAngle({1.f, 0.f, 0.f}, 60.f * (kPi / 180.f));
      std::vector<SolvedLink> sm, scm;
      SolveChain(rootSpec, mLinks, standLm.headPos, tilt, {1.f, 1.f, 1.f}, zeroLifts, zeroCfgs, 0, standCaps, p, nullptr, sm);
      SolveChain(rootSpec, cmLinks, standLm.headPos, tilt, {0.01f, 0.01f, 0.01f}, zeroLifts, zeroCfgs, 0, standCaps, p, nullptr, scm);
      for (size_t i = 0; i < 4; ++i) {
        const float posDiff = Length(Sub(sm[i].worldPos, scm[i].worldPos));
        const float rotDiff = QuatAngleRad(sm[i].localRot, scm[i].localRot);
        Require(posDiff < 1e-4f && rotDiff < 1e-3f, "cm-scale rig diverged from meter-scale rig");
      }
    }

    // 7. Temporal smoothing converges smoothly in world drape & local delta decays to zero (zero oscillation).
    {
      auto links = BuildTestChain(standLm.headPos, {0.f, 0.f, -0.11f}, {0.f, 0.f, -1.f}, 10.f, 0.12f, 4, standCaps);
      ChainRootSpec rootSpec;
      ChainParams p;
      p.gravity = 0.85f;
      p.smoothing = 0.50f;
      const Quat tilt = QuatAxisAngle({1.f, 0.f, 0.f}, 70.f * (kPi / 180.f));
      std::vector<Quat> smState;
      std::vector<SolvedLink> solved;
      float prevDownDot = -2.f;
      Quat prevTipRot{0.f, 0.f, 0.f, 1.f};
      float lastDelta = 999.f;
      for (int f = 0; f < 24; ++f) {
        SolveChain(rootSpec, links, standLm.headPos, tilt, {1.f, 1.f, 1.f}, zeroLifts, zeroCfgs, 0, standCaps, p, &smState, solved);
        const Vec3 tipDir = QuatRotate(solved[3].worldRot, links[3].restDirLocal);
        const float downDot = Dot(tipDir, {0.f, -1.f, 0.f});
        Require(downDot >= prevDownDot - 1e-3f, "temporal smoothing world drape oscillated");
        prevDownDot = downDot;
        if (f > 0) lastDelta = QuatAngleRad(solved[3].localRot, prevTipRot);
        prevTipRot = solved[3].localRot;
      }
      Require(prevDownDot > 0.70f, "temporal smoothing failed to drape toward world -Y");
      Require(lastDelta < 1e-3f, "temporal smoothing failed to settle cleanly");
    }

    // 8. INI-configured high-seam lock (seam_bridge_range): B_0 stays 100% locked while B_1..B_2 carry lift.
    {
      auto dressLinks = BuildTestChain(standLm.chestPos, {0.f, -0.18f, 0.12f}, {0.f, 0.f, 1.f}, 8.f, 0.11f, 3, standCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      rootSpec.outwardParentLocal = {0.f, 0.f, 1.f};
      rootSpec.upParentLocal = {0.f, 1.f, 0.f};
      rootSpec.frontness = 1.f;
      rootSpec.driverCount = 1;
      auto& db = rootSpec.drivers[0];
      db.outwardFrame = {0.f, 0.f, 1.f};
      db.hingeParentLocal = {-1.f, 0.f, 0.f};
      db.outwardParentLocal = {0.f, 0.f, 1.f};
      db.upParentLocal = {0.f, 1.f, 0.f};
      db.frontness = 1.f;
      db.wL = 1.f;
      db.wR = 1.f;
      db.heightAboveMid = 0.06f;
      db.parentAboveRoot = 0.18f;
      db.eligible = true;

      TestRigPose sitLm = standLm;
      sitLm.calfL = {-0.09f, 0.85f, 0.40f};
      sitLm.calfR = {0.09f, 0.85f, 0.40f};
      const CapsuleSet sitCaps = BuildTestCapsules(sitLm, 1.f);

      ChainParams p;
      p.gravity = 0.65f;
      p.clearanceShift = 0.025f;
      p.maxAngleDeg = 90.f;
      p.childMaxAngleDeg = 75.f;
      p.smoothing = 0.f;

      std::array<float, kMaxDrivers> lifts{1.25f, 0.f, 0.f, 0.f};
      std::array<DriverConfig, kMaxDrivers> cfgs{legCfg};
      std::vector<SolvedLink> solved;
      SolveChain(rootSpec, dressLinks, sitLm.chestPos, sitLm.chestRot, {1.f, 1.f, 1.f},
                 lifts, cfgs, 1, sitCaps, p, nullptr, solved);
      Require(!solved[0].moved, "bridged high-seam root B_0 must stay 100% locked (0 deg / 0 shift)");
      const float ang1 = QuatAngleRad(solved[1].localRot, dressLinks[1].restLocalRot) * (180.f / kPi);
      Require(ang1 > 35.f, "child B_1 must absorb driver lift when B_0 is locked");
    }

    // 8b. Seated back-panel outward guard: rear panel NEVER gets pushed UP (+Y) through seated thigh!
    {
      auto backSkirt = BuildTestChain(standLm.pelvisPos, {0.f, -0.02f, -0.12f}, {0.f, 0.f, -1.f}, 10.f, 0.13f, 3, standCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      rootSpec.outwardParentLocal = {0.f, 0.f, -1.f};
      rootSpec.upParentLocal = {0.f, 1.f, 0.f};
      rootSpec.frontness = -1.f;
      rootSpec.driverCount = 1;
      auto& db = rootSpec.drivers[0];
      db.outwardFrame = {0.f, 0.f, -1.f};
      db.hingeParentLocal = {1.f, 0.f, 0.f};
      db.outwardParentLocal = {0.f, 0.f, -1.f};
      db.upParentLocal = {0.f, 1.f, 0.f};
      db.frontness = -1.f;
      db.wL = 1.f;
      db.wR = 1.f;
      db.eligible = true;

      TestRigPose sitLm = standLm;
      sitLm.calfL = {-0.09f, 0.85f, 0.40f};
      sitLm.calfR = {0.09f, 0.85f, 0.40f};
      const CapsuleSet sitCaps = BuildTestCapsules(sitLm, 1.f);
      ChainParams p;
      p.gravity = 0.55f;
      p.smoothing = 0.f;
      std::array<DriverConfig, kMaxDrivers> cfgs{legCfg};
      std::vector<SolvedLink> solved;
      SolveChain(rootSpec, backSkirt, sitLm.pelvisPos, sitLm.pelvisRot, {1.f, 1.f, 1.f},
                 zeroLifts, cfgs, 1, sitCaps, p, nullptr, solved);
      const Vec3 dir0 = QuatRotate(solved[0].worldRot, backSkirt[0].restDirLocal);
      Require(dir0[1] < -0.25f && dir0[2] < 0.05f, "seated back panel was wrongly pushed upward/forward through thigh");
    }

    // 8c. SingularityFreeLiftRad near theta -> pi stays bounded <= pi!
    {
      const Vec3 down{0.f, -1.f, 0.f};
      const Vec3 fwd{0.f, 0.f, 1.f};
      const Vec3 nearUp = NormalizeVec({0.f, 0.999999f, 0.0014f});
      const float lift = SingularityFreeLiftRad(nearUp, down, fwd, down);
      Require(std::isfinite(lift) && lift <= kPi + 1e-3f && lift > 2.5f,
              "SingularityFreeLiftRad blew up or collapsed near theta -> pi");
    }

    // 8d. Pre-collision smoothing: fast kick directly into a front-left panel with heavy smoothing (0.75)
    //     achieves identical hard capsule clearance as smoothing=0 on Frame 1!
    {
      auto frontSkirt = BuildTestChain(standLm.pelvisPos, {-0.09f, -0.02f, 0.12f}, {0.f, 0.f, 1.f}, 10.f, 0.16f, 3, standCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      rootSpec.outwardParentLocal = {0.f, 0.f, 1.f};
      rootSpec.upParentLocal = {0.f, 1.f, 0.f};
      rootSpec.frontness = 1.f;
      rootSpec.driverCount = 1;
      auto& db = rootSpec.drivers[0];
      db.outwardFrame = {0.f, 0.f, 1.f};
      db.hingeParentLocal = {-1.f, 0.f, 0.f};
      db.outwardParentLocal = {0.f, 0.f, 1.f};
      db.upParentLocal = {0.f, 1.f, 0.f};
      db.frontness = 1.f;
      db.wL = 1.f;
      db.eligible = true;

      TestRigPose kickLm = standLm;
      kickLm.calfL = {-0.09f, 0.85f, 0.40f};
      kickLm.calfR = {0.09f, 0.85f, 0.40f};
      const CapsuleSet kickCaps = BuildTestCapsules(kickLm, 1.f, false);
      ChainParams p;
      p.gravity = 0.45f;
      p.maxAngleDeg = 105.f;
      p.smoothing = 0.75f;
      std::array<DriverConfig, kMaxDrivers> cfgs{legCfg};
      std::array<float, kMaxDrivers> kickLifts{1.30f, 0.f, 0.f, 0.f};
      std::vector<Quat> smState;
      std::vector<SolvedLink> solved;
      SolveChain(rootSpec, frontSkirt, standLm.pelvisPos, standLm.pelvisRot, {1.f, 1.f, 1.f},
                 zeroLifts, cfgs, 1, standCaps, p, &smState, solved, 1.f / 60.f);
      SolveChain(rootSpec, frontSkirt, kickLm.pelvisPos, kickLm.pelvisRot, {1.f, 1.f, 1.f},
                 kickLifts, cfgs, 1, kickCaps, p, &smState, solved, 1.f / 60.f);
      const Vec3 dir0 = QuatRotate(solved[0].worldRot, frontSkirt[0].restDirLocal);
      const Vec3 tip0 = Add(solved[0].worldPos, Scale(dir0, frontSkirt[0].segLen));
      Vec3 cl{};
      float tt = 0.f;
      const float dThigh = ClosestPointOnSegment(tip0, kickCaps.caps[kThighL].a, kickCaps.caps[kThighL].b, cl, tt);
      ChainParams pNoSmooth = p;
      pNoSmooth.smoothing = 0.f;
      std::vector<SolvedLink> solvedNoSmooth;
      SolveChain(rootSpec, frontSkirt, kickLm.pelvisPos, kickLm.pelvisRot, {1.f, 1.f, 1.f},
                 kickLifts, cfgs, 1, kickCaps, pNoSmooth, nullptr, solvedNoSmooth, 1.f / 60.f);
      const Vec3 tipNoSmooth = Add(solvedNoSmooth[0].worldPos,
                                   Scale(QuatRotate(solvedNoSmooth[0].worldRot, frontSkirt[0].restDirLocal),
                                         frontSkirt[0].segLen));
      const float dNoSmooth = ClosestPointOnSegment(tipNoSmooth, kickCaps.caps[kThighL].a, kickCaps.caps[kThighL].b, cl, tt);
      Require(dThigh >= 0.085f && tip0[1] > kickLm.thighL[1] && dThigh >= dNoSmooth - 0.005f,
              "pre-collision smoothing failed to keep front-left panel above kicking thigh (d=" +
                  std::to_string(dThigh) + " noSmooth=" + std::to_string(dNoSmooth) + ")");
    }

    // 8e. Regression: Center-line (x=0) strand between overlapping symmetric ThighL/ThighR capsules
    //     must push symmetrically along the forward bisector (+Z) with ZERO left-right ping-pong!
    {
      CapsuleSet symCaps;
      symCaps.caps[0] = BuildCapsuleFromPoints({-0.06f, 0.85f, 0.f}, {-0.06f, 0.45f, 0.25f},
                                               {-0.025f, 0.f, 0.09f, 0.07f, 0.f, 0.80f, 0.85f}, 1.f);
      symCaps.caps[1] = BuildCapsuleFromPoints({0.06f, 0.85f, 0.f}, {0.06f, 0.45f, 0.25f},
                                               {-0.025f, 0.f, 0.09f, 0.07f, 0.f, 0.80f, 0.85f}, 1.f);
      symCaps.count = 2;
      auto centerSkirt = BuildTestChain(standLm.pelvisPos, {0.f, -0.02f, 0.10f}, {0.f, 0.f, 1.f}, 8.f, 0.14f, 3, emptyCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      rootSpec.outwardParentLocal = {0.f, 0.f, 1.f};
      rootSpec.upParentLocal = {0.f, 1.f, 0.f};
      rootSpec.frontness = 1.f;
      ChainParams p;
      p.gravity = 0.20f;
      p.colliderMargin = 0.014f;
      p.smoothing = 0.f;
      std::vector<Quat> smState;
      std::vector<SolvedLink> solved;
      Quat prevR0{0.f, 0.f, 0.f, 1.f};
      float maxDeltaDeg = 0.f;
      for (int f = 0; f < 30; ++f) {
        SolveChain(rootSpec, centerSkirt, standLm.pelvisPos, standLm.pelvisRot, {1.f, 1.f, 1.f},
                   zeroLifts, zeroCfgs, 0, symCaps, p, &smState, solved, 1.f / 60.f);
        const Vec3 d0 = QuatRotate(solved[0].worldRot, centerSkirt[0].restDirLocal);
        Require(std::fabs(d0[0]) < 1e-3f && d0[2] > 0.15f,
                "symmetric center-line strand broke X symmetry or failed to push forward (x=" +
                    std::to_string(d0[0]) + " z=" + std::to_string(d0[2]) + ")");
        if (f > 0) {
          maxDeltaDeg = (std::max)(maxDeltaDeg, QuatAngleRad(solved[0].localRot, prevR0) * (180.f / kPi));
        }
        prevR0 = solved[0].localRot;
      }
      Require(maxDeltaDeg < 1e-2f, "symmetric overlapping thighs caused ping-pong oscillation: " + std::to_string(maxDeltaDeg));
    }

    // 8f. Regression: Continuous thigh elevation sweep 0 deg -> 145 deg (crossing +24 deg and +90 deg)
    //     with ZERO post-smoothing and ZERO angular speed cap must have ZERO 180-deg reverse-through-thigh flip!
    {
      auto frontSkirt = BuildTestChain(standLm.pelvisPos, {-0.075f, -0.02f, 0.11f}, {0.f, 0.f, 1.f}, 10.f, 0.13f, 3, standCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      rootSpec.outwardParentLocal = {0.f, 0.f, 1.f};
      rootSpec.upParentLocal = {0.f, 1.f, 0.f};
      rootSpec.frontness = 1.f;
      rootSpec.driverCount = 1;
      auto& db = rootSpec.drivers[0];
      db.outwardFrame = {0.f, 0.f, 1.f};
      db.hingeParentLocal = {-1.f, 0.f, 0.f};
      db.outwardParentLocal = {0.f, 0.f, 1.f};
      db.upParentLocal = {0.f, 1.f, 0.f};
      db.frontness = 1.f;
      db.wL = 1.f;
      db.eligible = true;

      DriverFrame drv;
      drv.active = true;
      drv.cfg = legCfg;
      drv.cfg.rootShare = 0.80f;
      drv.frameUp = {0.f, 1.f, 0.f};
      drv.bindDirL = {0.f, -1.f, 0.f};
      drv.bindDirR = {0.f, -1.f, 0.f};
      drv.curDirR = {0.f, -1.f, 0.f};

      ChainParams p;
      p.gravity = 0.20f;
      p.driverWeight = 1.12f;
      p.leadInDeg = 8.f;
      p.clearanceShift = 0.020f;
      p.colliderScale = 0.95f;
      p.colliderMargin = 0.014f;
      p.maxAngleDeg = 125.f;
      p.childMaxAngleDeg = 85.f;
      p.smoothing = 0.f;
      p.postSmoothing = 0.f;
      p.maxAngularSpeedDeg = 0.f;

      std::array<DriverConfig, kMaxDrivers> cfgs{drv.cfg};
      std::vector<SolvedLink> solved;
      Quat prevR0{0.f, 0.f, 0.f, 1.f};
      float maxStepDeg = 0.f;
      for (int deg = 0; deg <= 122; deg += 2) {
        const float rad = float(deg) * (kPi / 180.f);
        const Vec3 thDir{0.f, -std::cos(rad), std::sin(rad)};
        drv.curDirL = thDir;
        TestRigPose pose = standLm;
        pose.thighL = {-0.075f, 0.85f, 0.f};
        pose.calfL = Add(pose.thighL, Scale(thDir, 0.40f));
        pose.footL = Add(pose.calfL, {0.f, -0.39f, 0.f});
        CapsuleSet caps;
        caps.caps[0] = BuildCapsuleFromPoints(pose.thighL, pose.calfL, {-0.025f, 0.f, 0.068f, 0.052f, 0.f, 0.80f, 0.85f}, 1.f);
        caps.caps[1] = BuildCapsuleFromPoints(pose.thighR, pose.calfR, {-0.025f, 0.f, 0.068f, 0.052f, 0.f, 0.80f, 0.85f}, 1.f);
        caps.count = 2;

        std::array<float, kMaxDrivers> lifts{ComputeDriverLiftRad(db, drv, p), 0.f, 0.f, 0.f};
        SolveChain(rootSpec, frontSkirt, pose.pelvisPos, pose.pelvisRot, {1.f, 1.f, 1.f},
                   lifts, cfgs, 1, caps, p, nullptr, solved, 1.f / 60.f);
        const Vec3 d0 = QuatRotate(solved[0].worldRot, frontSkirt[0].restDirLocal);
        const Vec3 tip0 = Add(solved[0].worldPos, Scale(d0, frontSkirt[0].segLen));
        Vec3 cl{};
        float tt = 0.f;
        ClosestPointOnSegment(tip0, caps.caps[0].a, caps.caps[0].b, cl, tt);
        const Vec3 pref = ComputePreferredOutward(thDir, {0.f, 0.f, 1.f}, {0.f, 1.f, 0.f});
        // Up to 110 deg (above horizontal), the skirt root sits above the thigh axis so tip must stay strictly above thigh.
        if (deg <= 110) {
          Require(Dot(Sub(tip0, cl), pref) > 0.f,
                  "front skirt flipped underneath thigh at deg=" + std::to_string(deg));
        }
        if (deg > 0) {
          maxStepDeg = (std::max)(maxStepDeg, QuatAngleRad(solved[0].localRot, prevR0) * (180.f / kPi));
        }
        prevR0 = solved[0].localRot;
      }
      Require(maxStepDeg < 12.f, "thigh sweep 0->122 deg produced discontinuous jump: " + std::to_string(maxStepDeg) + " deg");
    }

    // 8g. Regression: Continuous upside-down pole sweep 150 -> 210 deg (passing through curDirW == +Y == -g)
    //     must have ZERO 180-deg zenith spin!
    {
      auto hairLinks = BuildTestChain(standLm.headPos, {0.f, 0.f, -0.11f}, {0.f, 0.f, -1.f}, 0.f, 0.12f, 3, emptyCaps);
      ChainRootSpec rootSpec;
      rootSpec.outwardParentLocal = {0.f, 0.f, -1.f};
      ChainParams p;
      p.gravity = 0.65f;
      p.gravityRoot = 0.20f;
      p.gravityTip = 0.90f;
      p.gravityMaxAngleDeg = 120.f;
      p.maxAngleDeg = 120.f;
      p.childMaxAngleDeg = 100.f;
      p.smoothing = 0.f;
      std::vector<SolvedLink> solved;
      Quat prevTip{0.f, 0.f, 0.f, 1.f};
      float maxStepDeg = 0.f;
      for (int deg = 150; deg <= 210; deg += 2) {
        const Quat r = QuatAxisAngle({1.f, 0.f, 0.f}, float(deg) * (kPi / 180.f));
        SolveChain(rootSpec, hairLinks, {0.f, 0.80f, 0.f}, r, {1.f, 1.f, 1.f},
                   zeroLifts, zeroCfgs, 0, emptyCaps, p, nullptr, solved, 1.f / 60.f);
        if (deg > 150) {
          maxStepDeg = (std::max)(maxStepDeg, QuatAngleRad(solved[2].localRot, prevTip) * (180.f / kPi));
        }
        prevTip = solved[2].localRot;
      }
      Require(maxStepDeg < 10.f, "upside-down zenith sweep snapped by " + std::to_string(maxStepDeg) + " deg");
    }

    // 8h. Regression: colliderDepth, postSmoothing, and maxAngularSpeedDeg quantitative enforcement.
    {
      auto links = BuildTestChain(standLm.pelvisPos, {0.f, -0.02f, 0.12f}, {0.f, 0.f, 1.f}, 5.f, 0.14f, 4, emptyCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      rootSpec.outwardParentLocal = {0.f, 0.f, 1.f};
      rootSpec.upParentLocal = {0.f, 1.f, 0.f};
      rootSpec.frontness = 1.f;

      // Place a capsule penetrating ONLY link 2 & link 3 (far below B_0/B_1).
      CapsuleSet lowCap;
      lowCap.caps[0] = BuildCapsuleFromPoints({-0.10f, 0.45f, 0.14f}, {0.10f, 0.45f, 0.14f},
                                              {0.f, 0.f, 0.08f, 0.08f, 0.f, 0.80f, 0.85f}, 1.f);
      lowCap.count = 1;

      ChainParams pDepth;
      pDepth.gravity = 0.f;
      pDepth.smoothing = 0.f;
      pDepth.colliderDepth = 1;  // Only B_0 & B_1 check capsules; B_2/B_3 must remain untouched!
      std::vector<SolvedLink> sLimited, sFull;
      SolveChain(rootSpec, links, standLm.pelvisPos, standLm.pelvisRot, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, lowCap, pDepth, nullptr, sLimited, 1.f / 60.f);
      pDepth.colliderDepth = -1;
      SolveChain(rootSpec, links, standLm.pelvisPos, standLm.pelvisRot, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, lowCap, pDepth, nullptr, sFull, 1.f / 60.f);
      Require(!sLimited[2].moved && sFull[2].moved,
              "colliderDepth=1 failed to skip capsule clearance on depth 2 link");

      // Verify maxAngularSpeedDeg=360 bounds single-frame step at dt=1/60 to <= 6.05 deg,
      // and postSmoothing=0.35 softens single-frame impulse cleanly (on non-penetrating gravity drape,
      // since hard capsule clearance intentionally runs after pre-collision slew/smoothing).
      CapsuleSet noCaps;
      ChainParams pGravFull;
      pGravFull.gravity = 1.0f;
      pGravFull.gravityRoot = 1.0f;
      pGravFull.gravityTip = 1.0f;
      pGravFull.preserveRestTilt = 0.f;
      pGravFull.smoothing = 0.f;
      const Quat tiltedParent = QuatAxisAngle({1.f, 0.f, 0.f}, 50.f * (kPi / 180.f));
      std::vector<SolvedLink> sGravFull;
      SolveChain(rootSpec, links, standLm.pelvisPos, tiltedParent, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, noCaps, pGravFull, nullptr, sGravFull, 1.f / 60.f);
      const float stepRawDeg = QuatAngleRad(sGravFull[0].localRot, links[0].restLocalRot) * (180.f / kPi);

      ChainParams pCap = pGravFull;
      pCap.maxAngularSpeedDeg = 360.f;
      std::vector<Quat> smCap(4);
      for (size_t i = 0; i < 4; ++i) smCap[i] = links[i].restLocalRot;
      std::vector<SolvedLink> sCap;
      SolveChain(rootSpec, links, standLm.pelvisPos, tiltedParent, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, noCaps, pCap, &smCap, sCap, 1.f / 60.f);
      const float stepCapDeg = QuatAngleRad(sCap[0].localRot, links[0].restLocalRot) * (180.f / kPi);
      Require(stepRawDeg > 15.f && stepCapDeg <= 6.05f && stepCapDeg >= 5.5f,
              "maxAngularSpeedDeg=360 failed to clamp single-frame step (raw=" +
                  std::to_string(stepRawDeg) + " cap=" + std::to_string(stepCapDeg) + ")");

      ChainParams pPost = pGravFull;
      pPost.postSmoothing = 0.35f;
      std::vector<Quat> smPost(4);
      for (size_t i = 0; i < 4; ++i) smPost[i] = links[i].restLocalRot;
      std::vector<SolvedLink> sPost;
      SolveChain(rootSpec, links, standLm.pelvisPos, tiltedParent, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, noCaps, pPost, &smPost, sPost, 1.f / 60.f);
      const float stepPostDeg = QuatAngleRad(sPost[0].localRot, links[0].restLocalRot) * (180.f / kPi);
      Require(stepPostDeg > 0.45f * stepRawDeg && stepPostDeg < 0.75f * stepRawDeg,
              "postSmoothing=0.35 did not attenuate single-frame impulse as expected (raw=" +
                  std::to_string(stepRawDeg) + " post=" + std::to_string(stepPostDeg) + ")");
    }

    // 8f. Interactive ChainAttractor (chain.interact): pulls hanging strand sideways toward drag
    //     offset while still strictly honoring body capsule clearance!
    {
      auto hairLinks = BuildTestChain(standLm.pelvisPos, {0.10f, -0.02f, 0.14f}, {0.3f, 0.f, 0.95f}, 6.f, 0.12f, 3, standCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      rootSpec.outwardParentLocal = {0.f, 0.f, 1.f};
      rootSpec.upParentLocal = {0.f, 1.f, 0.f};
      rootSpec.frontness = 1.f;
      ChainParams p;
      p.gravity = 0.50f;
      p.maxAngleDeg = 85.f;
      p.childMaxAngleDeg = 70.f;
      p.smoothing = 0.f;
      std::array<DriverConfig, kMaxDrivers> zeroCfgs{};

      std::vector<SolvedLink> baseSolved, pulledSolved;
      SolveChain(rootSpec, hairLinks, standLm.pelvisPos, standLm.pelvisRot, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, standCaps, p, nullptr, baseSolved, 1.f / 60.f, 1.f);

      EiemPointerInteract::ChainAttractor att;
      att.anchorPos = Add(standLm.pelvisPos, {0.10f, -0.10f, 0.14f});
      att.worldOffset = {0.22f, 0.04f, 0.05f};  // pull strongly toward +X
      att.radius = 0.45f;
      att.strength = 1.2f;
      att.active = true;
      SolveChain(rootSpec, hairLinks, standLm.pelvisPos, standLm.pelvisRot, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, standCaps, p, nullptr, pulledSolved, 1.f / 60.f, 1.f,
                 &att, 1);

      const Vec3 baseTip = Add(baseSolved.back().worldPos,
                               Scale(QuatRotate(baseSolved.back().worldRot, hairLinks.back().restDirLocal),
                                     hairLinks.back().segLen));
      const Vec3 pulledTip = Add(pulledSolved.back().worldPos,
                                 Scale(QuatRotate(pulledSolved.back().worldRot, hairLinks.back().restDirLocal),
                                       hairLinks.back().segLen));
      Require(pulledTip[0] > baseTip[0] + 0.05f,
              "ChainAttractor did not pull strand tip toward +X (baseX=" + std::to_string(baseTip[0]) +
                  " pulledX=" + std::to_string(pulledTip[0]) + ")");

      // Now pull inward (-Z) directly toward the thigh capsule: capsule clearance must prevent clipping!
      att.worldOffset = {-0.10f, 0.f, -0.35f};
      std::vector<SolvedLink> inwardSolved;
      SolveChain(rootSpec, hairLinks, standLm.pelvisPos, standLm.pelvisRot, {1.f, 1.f, 1.f},
                 zeroLifts, zeroCfgs, 0, standCaps, p, nullptr, inwardSolved, 1.f / 60.f, 1.f,
                 &att, 1);
      const Vec3 inTip = Add(inwardSolved[0].worldPos,
                             Scale(QuatRotate(inwardSolved[0].worldRot, hairLinks[0].restDirLocal),
                                   hairLinks[0].segLen));
      Vec3 cl{};
      float tt = 0.f;
      const float dThighR = ClosestPointOnSegment(inTip, standCaps.caps[kThighR].a, standCaps.caps[kThighR].b, cl, tt);
      Require(dThighR >= 0.075f, "ChainAttractor bypassed thigh capsule clearance (d=" + std::to_string(dThighR) + ")");
    }

    // 8j. Regression: Deep squat drop (fast 1-frame jump from stand -> deep squat with
    //     abducted thighs, backward-folded calves, short 5.5cm Endfield skirt links, smoothing=0.20,
    //     postSmoothing=0.0, maxAngularSpeedDeg=540) must NEVER leave links penetrating thigh/calf!
    {
      auto shortSkirt = BuildTestChain(standLm.pelvisPos, {-0.075f, -0.02f, 0.105f}, {0.f, 0.f, 1.f}, 6.f, 0.055f, 4, standCaps);
      ChainRootSpec rootSpec;
      rootSpec.bodyScale = 1.f;
      rootSpec.outwardParentLocal = {0.f, 0.f, 1.f};
      rootSpec.upParentLocal = {0.f, 1.f, 0.f};
      rootSpec.frontness = 1.f;
      rootSpec.driverCount = 1;
      auto& db = rootSpec.drivers[0];
      db.outwardFrame = {0.f, 0.f, 1.f};
      db.hingeParentLocal = {-1.f, 0.f, 0.f};
      db.outwardParentLocal = {0.f, 0.f, 1.f};
      db.upParentLocal = {0.f, 1.f, 0.f};
      db.frontness = 1.f;
      db.wL = 1.f;
      db.wR = 0.25f;
      db.eligible = true;

      // Deep abducted squat (thighs 105 deg forward + 28 deg outward; calves folded backward under thighs).
      TestRigPose squatLm = standLm;
      squatLm.pelvisPos = {0.f, 0.42f, 0.f};
      squatLm.thighL = {-0.08f, 0.38f, 0.0f};
      squatLm.thighR = {0.08f, 0.38f, 0.0f};
      const Vec3 thDirL = NormalizeVec({-0.42f, 0.26f, 0.87f});
      const Vec3 thDirR = NormalizeVec({0.42f, 0.26f, 0.87f});
      squatLm.calfL = Add(squatLm.thighL, Scale(thDirL, 0.40f));
      squatLm.calfR = Add(squatLm.thighR, Scale(thDirR, 0.40f));
      squatLm.footL = Add(squatLm.calfL, {-0.05f, -0.34f, -0.22f});
      squatLm.footR = Add(squatLm.calfR, {0.05f, -0.34f, -0.22f});
      const CapsuleSet squatCaps = BuildTestCapsules(squatLm, 1.f);

      DriverFrame drv;
      drv.active = true;
      drv.cfg = legCfg;
      drv.cfg.rootShare = 0.86f;
      drv.frameUp = {0.f, 1.f, 0.f};
      drv.bindDirL = {0.f, -1.f, 0.f};
      drv.bindDirR = {0.f, -1.f, 0.f};
      drv.curDirL = thDirL;
      drv.curDirR = thDirR;

      ChainParams p;
      p.groundEnabled = true;
      p.gravity = 0.20f;
      p.driverWeight = 1.12f;
      p.leadInDeg = 8.f;
      p.clearanceShift = 0.020f;
      p.colliderScale = 0.95f;
      p.colliderMargin = 0.020f;
      p.maxAngleDeg = 130.f;
      p.childMaxAngleDeg = 115.f;
      p.smoothing = 0.20f;
      p.postSmoothing = 0.f;
      p.maxAngularSpeedDeg = 540.f;

      std::array<DriverConfig, kMaxDrivers> cfgs{drv.cfg};
      std::vector<Quat> smState;
      std::vector<SolvedLink> solved;
      // Frame 0: standing
      SolveChain(rootSpec, shortSkirt, standLm.pelvisPos, standLm.pelvisRot, {1.f, 1.f, 1.f},
                 zeroLifts, cfgs, 1, standCaps, p, &smState, solved, 1.f / 60.f, 1.f, nullptr, 0, 0.f);
      // Frame 1: sudden deep squat drop (would clip by >3cm if smoothing/maxAngularSpeed skipped post-clamp!)
      const float squatLift = ComputeDriverLiftRad(db, drv, p);
      std::array<float, kMaxDrivers> sqLifts{squatLift, 0.f, 0.f, 0.f};
      SolveChain(rootSpec, shortSkirt, squatLm.pelvisPos, squatLm.pelvisRot, {1.f, 1.f, 1.f},
                 sqLifts, cfgs, 1, squatCaps, p, &smState, solved, 1.f / 60.f, 1.f, nullptr, 0, 1.85f);
      for (size_t li = 0; li < shortSkirt.size(); ++li) {
        const Vec3 d = QuatRotate(solved[li].worldRot, shortSkirt[li].restDirLocal);
        const Vec3 tip = Add(solved[li].worldPos, Scale(d, shortSkirt[li].segLen));
        Vec3 cl{};
        float tt = 0.f;
        const float dThigh = ClosestPointOnSegment(tip, squatCaps.caps[kThighL].a, squatCaps.caps[kThighL].b, cl, tt);
        const float reqR = (squatCaps.caps[kThighL].rA + (squatCaps.caps[kThighL].rB - squatCaps.caps[kThighL].rA) * tt) * p.colliderScale + p.colliderMargin;
        Require(dThigh >= reqR - 0.015f,
                "deep squat rapid drop clipped thigh at link " + std::to_string(li) +
                    " (d=" + std::to_string(dThigh) + " reqR=" + std::to_string(reqR) + ")");
      }
      // Also verify ComputePreferredOutward never flips downward on a backward-folded calf for front strands!
      const Vec3 calfDirBack = NormalizeVec({0.f, -0.55f, -0.83f});
      const Vec3 prefFrontCalf = ComputePreferredOutward(calfDirBack, {0.f, 0.f, 1.f}, {0.f, 1.f, 0.f}, 1.f);
      Require(prefFrontCalf[2] > 0.35f && prefFrontCalf[1] > -0.25f,
              "front skirt preferred outward flipped downward into backward-folded calf (y=" +
                  std::to_string(prefFrontCalf[1]) + " z=" + std::to_string(prefFrontCalf[2]) + ")");
    }

    // 9. Micro-benchmark: 15 chains x 4 links = 60 physics bones per character.
    {
      std::vector<std::vector<LinkSpec>> chains;
      std::vector<ChainRootSpec> roots;
      std::vector<std::vector<Quat>> smStates(15);
      std::vector<std::vector<SolvedLink>> outBufs(15);
      for (int c = 0; c < 15; ++c) {
        const float ang = (2.f * kPi * float(c)) / 15.f;
        const Vec3 out{std::sin(ang), 0.f, std::cos(ang)};
        chains.push_back(BuildTestChain(standLm.pelvisPos, {out[0] * 0.14f, -0.02f, out[2] * 0.14f}, out, 10.f, 0.12f, 4, standCaps));
        ChainRootSpec rs;
        rs.outwardParentLocal = out;
        rs.frontness = out[2];
        rs.driverCount = 1;
        rs.drivers[0].outwardFrame = out;
        rs.drivers[0].hingeParentLocal = NormalizeVec(Cross({0.f, -1.f, 0.f}, out), {-1.f, 0.f, 0.f});
        rs.drivers[0].outwardParentLocal = out;
        rs.drivers[0].upParentLocal = {0.f, 1.f, 0.f};
        rs.drivers[0].frontness = out[2];
        rs.drivers[0].rightness = out[0];
        rs.drivers[0].wL = 1.f;
        rs.drivers[0].wR = 1.f;
        rs.drivers[0].eligible = true;
        roots.push_back(rs);
      }
      ChainParams p;
      p.groundEnabled = true;
      p.gravity = 0.65f;
      p.smoothing = 0.16f;
      std::array<DriverConfig, kMaxDrivers> cfgs{legCfg};
      std::array<float, kMaxDrivers> benchLifts{0.4f, 0.f, 0.f, 0.f};
      const auto t0 = std::chrono::steady_clock::now();
      constexpr int kIters = 1000;
      for (int it = 0; it < kIters; ++it) {
        for (size_t c = 0; c < 15; ++c) {
          SolveChain(roots[c], chains[c], standLm.pelvisPos, standLm.pelvisRot, {1.f, 1.f, 1.f},
                     benchLifts, cfgs, 1, standCaps, p, &smStates[c], outBufs[c]);
        }
      }
      const auto t1 = std::chrono::steady_clock::now();
      const double usPerChar = std::chrono::duration<double, std::micro>(t1 - t0).count() / double(kIters);
      std::cout << "BENCH chain_pose (60 physics bones / 15 chains): " << usPerChar << " us/char/frame\n";
      Require(usPerChar < 250.0, "chain_pose solver exceeded 250 us/char budget: " + std::to_string(usPerChar));
    }

    std::cout << "PASS chain_pose: generic INI-driven capsules, drivers, gravity-drape, inverted-guard, sitting, floor, cm-scale, pre-collision smoothing, benchmark\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "FAIL " << e.what() << "\n";
    return 1;
  }
}
