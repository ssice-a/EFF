// SPDX-License-Identifier: MIT
// Standalone C++17 test. No engine, asset tools or native plug-ins required.
#include "../../src/eiem_cloth_binding.h"
#include <iostream>
#include <limits>

namespace {
using namespace EiemClothLayers;
using Bytes = std::vector<unsigned char>;
using Routes = std::vector<DriverRoute>;
namespace Bind = EiemClothBinding;
using Poses = std::unordered_map<std::string, TRS10>;
using Masks = std::unordered_map<std::string, uint8_t>;
constexpr uint8_t T = 1, R = 2, S = 4, TR = T | R, TRS = TR | S;

void Check(bool ok, const char* what) {
  if (!ok) throw std::runtime_error(what);
}

void Near(float actual, float expected, const char* what) {
  Check(std::abs(actual - expected) < 1e-5f, what);
}

struct Slot {
  uint8_t id;
  float x;
  uint8_t flags = 0;
};

// Each test track translates a single bone by 0..x over two samples.
Bytes Fixture(const Routes& routes, std::vector<Slot> pose = {{0, 2}, {254, 8}, {9, 4}},
              std::vector<Slot> loop = {{3, 8, 1}, {2, 10, 1}}, uint32_t version = 2) {
  Bytes b{'E','F','F','C','L','0','1',0};
  auto u8 = [&](uint32_t v) { b.push_back(static_cast<uint8_t>(v)); };
  auto u16 = [&](uint32_t v) { u8(v); u8(v >> 8); };
  auto u32 = [&](uint32_t v) { u16(v); u16(v >> 16); };
  auto f32 = [&](float f) { uint32_t v; std::memcpy(&v, &f, 4); u32(v); };
  auto str = [&](const std::string& s) {
    u16(static_cast<uint32_t>(s.size()));
    b.insert(b.end(), s.begin(), s.end());
  };
  u32(version); u32(0); str("Rig");
  auto slots = [&](const std::vector<Slot>& list, bool cyclic) {
    u32(static_cast<uint32_t>(list.size()));
    for (const auto& s : list) {
      u8(s.id); u8(s.flags); u16(2);
      if (cyclic) f32(1);
      u32(1); str("Bone"); u8(1);
      for (float x : {0.f, s.x}) {
        auto delta = IdentityDelta();
        delta[0] = x;
        for (float f : delta) f32(f);
      }
    }
  };
  slots(pose, false);
  slots(loop, true);
  u32(0); // inherit links
  u32(1); str("policy"); u32(1); f32(.25f);
  if (version == 2) {
    u32(static_cast<uint32_t>(routes.size()));
    for (const auto& r : routes) {
      u8(r.kind); u8(r.slot); u16(r.group); u32(r.state);
      str(r.layer); str(r.parent); str(r.sample); str(r.weight);
    }
  }
  return b;
}

Document Read(const Bytes& b) { return Decode(b.data(), b.size()); }

void Reject(const Bytes& b, const char* what) {
  try { (void)Read(b); }
  catch (const std::runtime_error&) { return; }
  throw std::runtime_error(what);
}

void Expect(const Document& doc, const LiveAnimatorParams& p, float expected, const char* what) {
  std::unordered_map<std::string, TRS10> poses{{"Bone", IdentityDelta()}};
  EvaluateFrame(doc, p, poses);
  const auto actual = poses.at("Bone")[0];
  if (!(std::abs(actual - expected) < 1e-5f)) {
    std::cerr << what << " expected=" << expected << " actual=" << actual << '\n';
    throw std::runtime_error(what);
  }
}

Routes Sample() {
  // Same pose slot on two controller layers, two states sharing one loop slot.
  // The group children are deliberately interleaved in the route table.
  return {{0, 0, 400, 0, "Tilt", "Parent", "Axis", "Child"},
          {1, 3, 0, 0xff123456u, "Motion", "", "", ""},
          {0, 254, 400, 0, "Tilt", "", "Axis", ""},
          {1, 3, 0, 123, "Motion", "", "", ""},
          {0, 0, 400, 0, "Other", "", "Axis", ""}};
}

void Evaluate() {
  LiveAnimatorParams p;
  const auto v1 = Read(Fixture({}, {{0, 2}, {9, 4}}, {}, 1));
  Expect(v1, p, 3, "legacy slots");
  p.unavailablePoseMask = 1;
  Expect(v1, p, 2, "legacy missing parameter");
  p.unavailablePoseMask = 0;

  auto doc = Read(Fixture(Sample()));
  Check(doc.version == 2 && doc.weightPolicies.at(0).floorWeight == .25f &&
        doc.routes.size() == 5 && doc.routes[0].group == 400 && doc.routes[0].parent == "Parent" &&
        doc.routes[0].weight == "Child" && doc.routes[1].state == 0xff123456u, "wire format");
  p.loopClothLayerWeight = 1;
  p.phaseA = .25f;
  p.gaitA = 3;
  Expect(doc, p, 2, "missing drivers must not run legacy pose or gait");
  p.gaitA = 2;
  Expect(doc, p, 7, "unrouted legacy gait");
  p.gaitA = 3;
  p.unavailablePoseMask = (1u << 9) | 1u;
  p.drivers = {{1, 1}, {.25f, .25f, .5f, .5f}, {1, 1}, {.5f, .25f}, {1, .5f}};
  // Pose 0 and 254 blend to 5, the two loop states to 7, Other adds 1.
  Expect(doc, p, 13, "interleaved groups, transition and independent layer");
  p.disableClothOverride = .5f;
  Expect(doc, p, 10, "pose gate applied once");
  p.disableClothOverride = 1;
  Expect(doc, p, 7, "loop unaffected by pose gate");
  doc.poseSlots[1].flags = 1;
  Expect(doc, p, 15, "ignore override on one pose child");
  doc.driverGroups.clear();
  Expect(doc, p, 15, "in-memory document");
  p.disableClothOverride = 0;
  p.drivers = {{1, 4}};
  Expect(doc, p, 2, "clamped weight and missing values");
  const float nan = std::numeric_limits<float>::quiet_NaN();
  p.drivers = {{nan, 1, 1, nan}, {-.25f, .5f}};
  Expect(doc, p, 2, "non-finite branches ignored and negative loop phase wrapped");
}

struct Controller {
  Bind::Inputs inputs;
  std::map<int32_t, float> floats;
  std::map<int, Bind::Layer> layers;
  void Float(const char* name, int32_t id, float value) {
    inputs.Declare(name, id, 1);
    floats[id] = value;
  }
  LiveAnimatorParams Run(const Document& doc, const Bind::Plan& plan) const {
    LiveAnimatorParams p;
    // at() makes unexpected reads of undeclared parameters or absent layers fail.
    Bind::Sample(doc, plan, [&](int32_t id) { return floats.at(id); },
                 [&](int index, bool) { return layers.at(index); }, p);
    return p;
  }
};

void LegacyBinding() {
  auto doc = Read(Fixture({}, {{9, 4}, {2, 8}}, {}, 1));
  for (auto& slot : doc.poseSlots) {
    auto& t = slot.tracks.front();
    t.path = slot.slotId == 9 ? "LR" : "FB";
    std::swap(t.samples[0], t.samples[1]); // parameter zero is an authored endpoint
  }
  constexpr uint32_t both = (1u << 9) | (1u << 2);
  Controller c;
  c.inputs.Declare("C_ClothTiltLR", 1, 3); // int is not a float
  c.inputs.Declare("C_ClothTiltFB", 2, 4); // bool is not a float
  c.Float("C_ClothTiltFB_Straight", 3, 1.f);
  auto plan = Bind::Resolve(doc, c.inputs);
  Check(plan.missing == both && plan.targets.empty(), "unavailable legacy targets");
  Poses poses{{"LR", IdentityDelta()}, {"FB", IdentityDelta()}};
  Masks applied;
  EvaluateFrame(doc, c.Run(doc, plan), poses, nullptr, nullptr, &applied);
  Check(applied.empty(), "absent parameter wrote rest");
  c = {};
  c.Float("C_ClothTiltLR", -1, 0);
  c.Float("C_ClothTiltFB", 2, 0);
  plan = Bind::Resolve(doc, c.inputs);
  Check(plan.missing == (1u << 2) && plan.targets == std::set<std::string>{"LR"},
        "missing FB child must not suppress LR");
  c.Float("C_ClothTiltFB_Straight", 3, 1);
  plan = Bind::Resolve(doc, c.inputs);
  Check(plan.missing == 0 && plan.targets.size() == 2, "declared legacy inputs");
  EvaluateFrame(doc, c.Run(doc, plan), poses, nullptr, nullptr, &applied);
  Near(poses.at("LR")[0], 4, "LR zero endpoint");
  Near(poses.at("FB")[0], 8, "FB zero endpoint");
  Check(applied == Masks{{"LR", T}, {"FB", T}}, "endpoint write permission");
  c.floats[2] = std::numeric_limits<float>::quiet_NaN();
  applied.clear();
  EvaluateFrame(doc, c.Run(doc, plan), poses, nullptr, nullptr, &applied);
  Check(applied == Masks{{"LR", T}}, "failed FB sample still owns channel");
  c.inputs.Declare("Unrelated", -1, 3);
  Check(Bind::Resolve(doc, c.inputs).missing == (1u << 9), "ambiguous hash trusted");
}

void ControllerBinding() {
  auto doc = Read(Fixture(Sample()));
  doc.poseSlots[0].tracks[0].path = "Pose";
  doc.poseSlots[1].tracks[0].path = "Extended";
  doc.poseSlots[2].tracks[0].path = "Legacy";
  doc.loopSlots[0].tracks[0].path = "Motion";
  doc.loopSlots[1].tracks[0].path = "LegacyLoop";
  for (size_t i = 0; i < 2; ++i) {
    auto t = doc.poseSlots[i].tracks[0];
    t.path = "Shared";
    t.mask = i == 0 ? 1 : 2;
    doc.poseSlots[i].tracks.push_back(t);
  }
  Controller c;
  c.inputs.layers = {{"Tilt", 2}, {"Motion", 5}, {"LoopClothAddLayer", 7}};
  c.Float("Parent", 1, .8f);
  c.Float("Axis", 2, .75f);
  c.Float("Child", 3, .25f);
  c.Float("C_ClothTiltLR", 4, .3f);
  c.Float("DisableClothOverride", 5, .2f);
  c.Float("fWindStrength", 6, .4f);
  c.layers[2].weight = .5f;
  c.layers[5] = {.8f, .25f, {0xff123456u, 123, .25f}, {123, 123, .5f}};
  const auto plan = Bind::Resolve(doc, c.inputs);
  Check(plan.active == std::vector<size_t>{0, 1, 2, 3}, "wrong active routes");
  Check(plan.legacy == (1u << 9) && plan.legacyLoop == 7 && plan.wind == 6, "legacy inputs");
  Check(plan.targets == std::set<std::string>{"Pose","Extended","Legacy","Motion","LegacyLoop","Shared"},
        "target union or deduplication");
  auto p = c.Run(doc, plan);
  Near(p.drivers.at(0).u, .75f, "pose sample");
  Near(p.drivers.at(0).weight, .1f, "layer * parent * child weight");
  Near(p.drivers.at(2).weight, .5f, "optional child and parent");
  Near(p.drivers.at(1).weight, .6f, "current full hash");
  Near(p.drivers.at(1).u, .25f, "current phase");
  Near(p.drivers.at(3).nextWeight, .2f, "next full hash");
  Near(p.drivers.at(3).nextU, .5f, "next phase");
  Near(p.drivers.at(3).weight, 0, "short hash cannot match current");
  Near(p.windStrength, .4f, "legacy wind");
  Poses poses;
  for (const auto& t : plan.targets) poses.emplace(t, IdentityDelta());
  Masks applied;
  EvaluateFrame(doc, p, poses, nullptr, nullptr, &applied);
  Near(poses.at("Pose")[0], .12f, "pose gate on weighted parent");
  Near(poses.at("Extended")[0], 2.4f, "routed extended pose");
  Near(poses.at("Legacy")[0], .96f, "unrouted LR");
  Near(poses.at("Motion")[0], 4, "current and next blend");
  Check(applied == Masks{{"Pose", T}, {"Extended", T}, {"Motion", T}, {"Legacy", T}, {"Shared", TR}},
        "write masks for shared paths or inactive legacy loop");

  c.layers[5].current.full = 0;
  c.layers[5].next.full = 0;
  c.floats[3] = std::numeric_limits<float>::quiet_NaN();
  applied.clear();
  EvaluateFrame(doc, c.Run(doc, plan), poses, nullptr, nullptr, &applied);
  Check(applied == Masks{{"Extended", T}, {"Legacy", T}, {"Shared", R}},
        "missing state or failed child wrote inactive channels");

  Controller replacement;
  replacement.Float("Axis", 42, .8f);
  replacement.Float("C_ClothCloseOpen", 43, 1);
  replacement.Float("C_ClothLeanRev", 44, 1);
  replacement.inputs.layers["Wrong"] = 1;
  auto next = Bind::Resolve(doc, replacement.inputs);
  Check(next.active.empty() && next.targets.empty(), "wrong layer fell back to legacy slot");
  replacement.inputs.layers = {{"Other", 1}};
  replacement.layers[1].weight = .7f;
  next = Bind::Resolve(doc, replacement.inputs);
  Check(next.active == std::vector<size_t>{4} && next.targets == std::set<std::string>{"Pose","Shared"},
        "controller switch retained stale paths");
  p = replacement.Run(doc, next);
  Near(p.drivers[4].weight, .7f, "replacement layer");
  Near(p.drivers[4].u, .8f, "replacement parameter");
  Near(p.drivers[0].weight, 0, "previous layer still active");
  c.inputs.layers["Other"] = 9;
  const auto ambiguous = Bind::Resolve(doc, c.inputs);
  Check(!ambiguous.targets.count("Pose") && ambiguous.targets.count("Shared"),
        "ambiguous same-slot layers double-applied");
}

void ChannelMasks() {
  auto doc = Read(Fixture({}, {{9, 2}}, {{3, 1, 1}}, 1));
  auto& tracks = doc.poseSlots.front().tracks;
  tracks.push_back({"Empty", 2, {}});
  tracks.push_back({"Invalid", 8, {IdentityDelta()}});
  tracks.push_back({"Absent", 7, {IdentityDelta()}});
  doc.loopSlots.front().tracks[0].mask = 2;
  doc.inheritLinks = {{"Bone", "Source", 1, 4, 0}, {"Empty", "Source", 0, 1, 0},
                      {"Invalid", "Missing", 1, 1, 0}, {"Invalid", "Source", 1, 1, 1}};
  Poses poses{{"Bone", IdentityDelta()}, {"Empty", IdentityDelta()}, {"Invalid", IdentityDelta()}};
  Poses src{{"Source", IdentityDelta()}};
  Masks applied;
  LiveAnimatorParams p;
  p.cClothTiltLR = 0; // a valid identity delta must retain write permission
  p.gaitA = 3;
  p.loopClothLayerWeight = 1;
  EvaluateFrame(doc, p, poses, &src, &src, &applied);
  Check(applied == Masks{{"Bone", TRS}}, "union of legacy, loop and linked channels");
  p.loopClothLayerWeight = 0;
  applied.clear();
  EvaluateFrame(doc, p, poses, nullptr, nullptr, &applied);
  Check(applied == Masks{{"Bone", T}}, "missing source, zero loop or invalid track owned channel");
  p.disableClothOverride = 1;
  applied.clear();
  EvaluateFrame(doc, p, poses, &src, &src, &applied);
  Check(applied == Masks{{"Bone", S}, {"Invalid", T}}, "conditional link");
  src.at("Source")[0] = std::numeric_limits<float>::infinity();
  applied.clear();
  EvaluateFrame(doc, p, poses, &src, &src, &applied);
  Check(applied.empty(), "invalid live source claimed a write");
}

void Validation() {
  const auto routes = Sample();
  auto mutated = [&](size_t i, auto change) {
    auto rs = routes;
    change(rs.at(i));
    Reject(Fixture(rs), "malformed route accepted");
  };
  mutated(0, [](auto& r) { r.kind = 2; });
  mutated(0, [](auto& r) { r.slot = 10; });
  mutated(0, [](auto& r) { r.state = 99; });
  mutated(0, [](auto& r) { r.layer.clear(); });
  mutated(0, [](auto& r) { r.sample.clear(); });
  mutated(0, [](auto& r) { r.sample = "\xed\xa0\x80"; });
  mutated(0, [](auto& r) { r.parent = std::string(1, '\0'); });
  mutated(1, [](auto& r) { r.slot = 1; });
  mutated(1, [](auto& r) { r.state = 0; });
  mutated(1, [](auto& r) { r.weight = "Unexpected"; });
  mutated(1, [](auto& r) { r.state = 123; r.slot = 2; });
  mutated(1, [](auto& r) { r.state = 123; });
  mutated(4, [](auto& r) { r.layer = "Tilt"; r.group = 1; });
  auto duplicate = routes;
  duplicate.push_back(routes.front());
  Reject(Fixture(duplicate), "duplicate pose route");
  Reject(Fixture({routes.front()}), "unbound extended pose slot");
  Reject(Fixture({}, {{0, 1}}, {}), "empty route table");
  Reject(Fixture(routes, {{0, 1}, {254, 2}, {0, 3}}), "duplicate pose slot");
  Reject(Fixture(routes, {{0, 1}, {254, 2}}, {{3, 1}, {3, 2}}), "duplicate gait");
  Reject(Fixture(routes, {{0, 1}, {254, 2}, {255, 1}}), "reserved pose slot");
  Reject(Fixture({}, {{13, 1}}, {}, 1), "extended pose slot in v1");
  Reject(Fixture({}, {}, {}, 3), "unknown version");
  auto b = Fixture(routes);
  b.push_back(0);
  Reject(b, "trailing byte");
  b.resize(b.size() - 2);
  Reject(b, "truncated route");
}
} // namespace

int main() {
  try {
    Evaluate();
    Validation();
    LegacyBinding();
    ControllerBinding();
    ChannelMasks();
    std::cout << "CLOTH_CONTROLLER_SMOKE_PASS\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "FAIL " << e.what() << '\n';
    return 1;
  }
}
