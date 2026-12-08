#include "../../src/eiem_author_bone_animation.h"
#include "../../src/eiem_shape_animation_player.h"

#include <iostream>

using namespace EiemAuthorBoneAnimation;

void U8(std::vector<unsigned char>& out, uint8_t value) { out.push_back(value); }
void U16(std::vector<unsigned char>& out, uint16_t value) {
  out.push_back(static_cast<unsigned char>(value));
  out.push_back(static_cast<unsigned char>(value >> 8));
}
void U32(std::vector<unsigned char>& out, uint32_t value) {
  for (unsigned i = 0; i != 4; ++i) out.push_back(static_cast<unsigned char>(value >> (8 * i)));
}
void F32(std::vector<unsigned char>& out, float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, sizeof(bits));
  U32(out, bits);
}
void String(std::vector<unsigned char>& out, const std::string& value) {
  U16(out, static_cast<uint16_t>(value.size()));
  out.insert(out.end(), value.begin(), value.end());
}
void Sample(std::vector<unsigned char>& out, float y, float qz, float qw) {
  for (float value : {0.f, y, 0.f, 0.f, qz, 0.f, qw, 1.f, 1.f, 1.f}) F32(out, value);
}

std::vector<unsigned char> SkeletonBytes(bool withSourceFlags=false) {
  std::vector<unsigned char> out{'E','F','F','S','K','A','1',0};
  U32(out, withSourceFlags?2:1); U32(out, 2); String(out, "unity-y-up-left-handed");
  String(out, "WeaponRoot"); U32(out, 0xffffffffu);
  for (float value : {0.f,0.f,0.f,0.f,0.f,0.f,1.f,1.f,1.f,1.f}) F32(out, value);
  if(withSourceFlags) U8(out,1);
  String(out, "WeaponRoot/Tip"); U32(out, 0);
  for (float value : {0.f,0.f,1.f,0.f,0.f,0.f,1.f,1.f,1.f,1.f}) F32(out, value);
  if(withSourceFlags) U8(out,0);
  return out;
}

std::vector<unsigned char> ClipBytes() {
  std::vector<unsigned char> out{'E','F','F','B','A','N','1',0};
  U32(out, 1); String(out, "weapon_swing"); String(out, "weapon_rig");
  F32(out, 1.f); U32(out, 30); U8(out, 1); U32(out, 1);
  String(out, "WeaponRoot/Tip"); U32(out, 2);
  Sample(out, 0.f, 0.f, 1.f);
  Sample(out, .5f, .3826834f, .9238795f);
  return out;
}

void CheckRetarget() {
  const float half = std::sqrt(.5f);
  const Rotation turnX{half, 0, 0, half}, turnY{0, half, 0, half}, turnZ{0, 0, half, half};
  Skeleton rig;
  rig.nodes = {{"Root", -1}, {"Root/Short", 0, {}, turnZ},
               {"Root/Short/End", 1, {}, turnX},
               {"Root/Long", 0, {}, {0, 0, 0, 1}, {1, 1, 1}, false},
               {"Root/Long/End", 3, {0, 2, 0}, turnY, {1, 1, 1}, false}};
  SetRetargets(rig, {{"Root/Long/End", "Root/Short/End"}});
  const auto& mapping = rig.retargets.at(4);
  if (mapping.ancestor != 0 || mapping.sourceRelativePath != "Short/End")
    throw std::runtime_error("retarget did not preserve the instance-local relative source path");
  const RetargetRoutes routes{{4,{4,6,1}}};
  if (DecodeRetargetRoutes(EncodeRetargetRoutes("",routes),rig)!=routes)
    throw std::runtime_error("serialized native retarget route differs");
  for (const auto* bad : {"4=4,6,;", "4=4,-6,1,;", "0=4,6,1,;", "4=4,6,1,;4=4,6,1,;"}) {
    bool rejected=false;
    try { (void)DecodeRetargetRoutes(bad,rig); } catch (const std::exception&) { rejected=true; }
    if (!rejected) throw std::runtime_error("invalid local retarget route accepted");
  }
  const auto requireRotation = [](const Rotation& actual, const Rotation& expected) {
    for (size_t i = 0; i < 4; ++i)
      if (std::abs(actual[i] - expected[i]) > 1e-6)
        throw std::runtime_error("retarget rotation does not match the target bind basis");
  };
  requireRotation(RetargetRotation(mapping, turnX), turnY);
  // A source X rotation becomes a target Y rotation because the short
  // chain's parent is rotated +90 degrees around Z in the bind pose.
  requireRotation(RetargetRotation(mapping, Multiply(turnX, turnX)), {0, 1, 0, 0});
  for (const auto& source : {"Root/Missing", "Root/Long"}) {
    bool rejected = false;
    try { SetRetargets(rig, {{"Root/Long/End", source}}); }
    catch (const std::exception&) { rejected = true; }
    if (!rejected) throw std::runtime_error("invalid retarget source accepted");
  }
}

EiemDirectory::Package LayeredPackage() {
  EiemDirectory::Package package;
  auto add = [&](const std::string& id, float offset,
                 std::initializer_list<const char*> paths) {
    EiemDirectory::ShapeAnimation clip;
    clip.id = id;
    clip.duration = 2;
    clip.speedVariable = "$speed_" + id;
    package.defaults[clip.speedVariable] = 1;
    for (const auto* path : paths)
      clip.boneTracks.push_back({"rig", path, {
        TransformSample{offset,0,0,0,0,0,1,1,1,1},
        TransformSample{offset+2,0,0,0,0,0,1,1,1,1}}});
    package.shapeAnimations.emplace(id, std::move(clip));
  };
  // IDs intentionally sort in the opposite order to initial playback.
  add("z_first", 0, {"Root/A", "Root/Shared"});
  add("a_last", 10, {"Root/Shared", "Root/B"});
  add("parent", 20, {"Root"});
  return package;
}

void CheckLayeredPlayback() {
  using EiemDirectory::Require;
  auto package = LayeredPackage();
  const auto& first = package.shapeAnimations.at("z_first");
  const auto& last = package.shapeAnimations.at("a_last");
  const auto& parent = package.shapeAnimations.at("parent");
  const EiemShapeAnimation::BoneTarget shared{"rig", "Root/Shared"};
  EiemShapeAnimation::Player player;
  auto value = [&](const char* path) { return player.boneOutput.at({"rig", path})[0]; };
  auto closeEnough = [](double actual, double expected) { return std::abs(actual-expected)<1e-5; };

  player.Prepare(package);
  player.Play(first);
  player.Advance(package, package.defaults, .25);
  player.Play(last);
  player.Advance(package, package.defaults, .25);
  Require(player.ActiveCount()==2 && player.boneOutput.size()==3 &&
          closeEnough(value("Root/A"), .5) && closeEnough(value("Root/Shared"), 10.25) &&
          closeEnough(value("Root/B"), 10.25), "per-bone concurrent clocks or last-started ownership failed");
  Require(player.LastBoneSamples()==3, "covered Bone track was interpolated");
  player.Play(parent);
  player.Advance(package, package.defaults, .125);
  Require(player.ActiveCount()==3 && closeEnough(value("Root"), 20.125) &&
          player.LastBoneSamples()==4, "parent path incorrectly conflicted with child tracks");

  player.Pause(last);
  auto activation = player.clips.at(last.id).activation;
  player.Advance(package, package.defaults, .25);
  Require(closeEnough(value("Root/Shared"), 10.375) && player.LastBoneSamples()==2,
          "paused winner advanced or repeatedly sampled");
  player.Pause(first);
  player.Play(first);
  Require(player.clips.at(first.id).activation<activation,
          "resuming an earlier animation changed its cover priority");
  player.Play(last);
  Require(player.clips.at(last.id).activation==activation, "resuming winner changed its cover priority");
  player.Stop(last);
  player.ResolveBoneOutputs(package);
  Require(closeEnough(value("Root/Shared"), .875) && !player.boneOutput.count({"rig", "Root/B"}),
          "stopping winner did not immediately restore the earlier animation's current pose");

  player.Play(last);
  player.Stop(first);
  player.ResolveBoneOutputs(package);
  Require(closeEnough(value("Root/Shared"), 10) && !player.boneOutput.count({"rig", "Root/A"}),
          "stopping a covered animation erased the winner");
  player.Prepare(package);
  player.Play(first);
  player.Play(last);
  player.Seek(first, .75);
  player.Seek(last, 1.25);
  player.Advance(package, package.defaults, .5);
  Require(closeEnough(value("Root/A"), .75) && closeEnough(value("Root/Shared"), 11.25) &&
          player.LastBoneSamples()==0, "seek/pause lost the overlapping held pose");
  player.Stop(last);
  player.ResolveBoneOutputs(package);
  Require(closeEnough(value("Root/Shared"), .75), "paused fallback was not sampled after its covering clip stopped");

  // A command transaction's mutable owners and outputs must stay isolated.
  player.Play(last);
  auto copy = player;
  copy.Stop(last);
  copy.ResolveBoneOutputs(package);
  Require(closeEnough(value("Root/Shared"), 10) && closeEnough(copy.boneOutput.at(shared)[0], .75),
          "copied Player mutated live output/ownership");
  std::swap(copy, player);
  Require(closeEnough(value("Root/Shared"), .75), "Player swap retained pointers into another playback state");

  // Finish in both map iteration orders, including both clips finishing.
  for (const auto* firstId : {"z_first", "a_last"}) {
    auto once = LayeredPackage();
    const std::string lastId = std::string(firstId)=="z_first" ? "a_last" : "z_first";
    auto& base = once.shapeAnimations.at(firstId);
    auto& overlay = once.shapeAnimations.at(lastId);
    overlay.loop = false;
    once.defaults[overlay.speedVariable] = 4;
    player.Prepare(once);
    player.Play(base);
    player.Play(overlay);
    player.Advance(once, once.defaults, .5);
    const auto expected = std::string(firstId)=="z_first" ? .5 : 10.5;
    Require(!player.clips.at(lastId).playing && closeEnough(player.boneOutput.at(shared)[0], expected),
            "natural completion restored an earlier-frame sample");
    auto& baseOnce = once.shapeAnimations.at(firstId);
    baseOnce.loop = false;
    player.Prepare(once);
    player.Play(baseOnce);
    player.Play(overlay);
    player.Advance(once, once.defaults, 2);
    Require(player.boneOutput.empty(), "simultaneous completion left a stale output");
  }

  // F10 preserves time, pause, relative activation and new topology ownership.
  player.Prepare(package);
  player.Play(first);
  player.Advance(package, package.defaults, .25);
  player.Play(last);
  player.Advance(package, package.defaults, .25);
  player.Pause(last);
  auto next = package;
  next.shapeAnimations.at(first.id).autoplay = true;
  next.shapeAnimations.at(last.id).autoplay = true;
  EiemShapeAnimation::Player reloaded;
  reloaded.Prepare(next);
  reloaded.RetainCompatible(next, package, player);
  Require(reloaded.clips.at(last.id).paused && reloaded.clips.at(first.id).time==.5 &&
          reloaded.clips.at(first.id).activation==player.clips.at(first.id).activation &&
          reloaded.clips.at(last.id).activation==player.clips.at(last.id).activation &&
          closeEnough(reloaded.boneOutput.at(shared)[0], 10.25), "F10 reversed same-bone ownership or restarted a clock");
  reloaded.Stop(next.shapeAnimations.at(last.id));
  reloaded.ResolveBoneOutputs(next);
  Require(closeEnough(reloaded.boneOutput.at(shared)[0], .5), "F10 fallback used old topology or a stale sample");

  // Shared scalar channels, shared native/author bones and two face clips conflict.
  for (unsigned mode = 0; mode<3; ++mode) {
    auto exclusive = LayeredPackage();
    auto& a = exclusive.shapeAnimations.at(first.id);
    auto& b = exclusive.shapeAnimations.at(last.id);
    if (mode==0) { a.tracks["$shape"]={0,1}; b.tracks["$shape"]={1,0}; }
    if (mode==1) b.clipClock=true;
    if (mode==2) {
      a.faceTracks.push_back({"rig", "blink", {0,1}});
      b.faceTracks.push_back({"rig", "smile", {0,1}});
    }
    player.Prepare(exclusive);
    player.Play(a);
    player.Pause(a);
    player.Play(b);
    player.ResolveBoneOutputs(exclusive);
    Require(!player.clips.at(a.id).playing && player.clips.at(b.id).playing,
            "scalar/game/face exclusivity changed");
  }
}

void CheckLayeredResidency() {
  using namespace EiemAnimationSamples;
  using EiemDirectory::Require;
  auto package = LayeredPackage();
  package.shapeAnimations.erase("parent");
  size_t reads = 0;
  for (auto& row : package.shapeAnimations) {
    auto source = std::make_shared<Source>();
    source->identity = row.first;
    source->activity = std::make_shared<Activity>();
    Data payload;
    for (auto& track : row.second.boneTracks) {
      track.channel = payload.bone.size();
      payload.bone.push_back(std::move(track.samples));
    }
    source->read = [&, payload] { ++reads; return payload; };
    row.second.sampleSource = source;
  }
  const auto& first = package.shapeAnimations.at("z_first");
  const auto& last = package.shapeAnimations.at("a_last");
  const EiemShapeAnimation::BoneTarget shared{"rig", "Root/Shared"};
  EiemShapeAnimation::Player player;
  player.Prepare(package);
  player.Play(first);
  player.Play(last);
  Require(reads==0 && player.boneOutput.empty(), "inactive layered Play opened sample payloads");
  auto firstOwner = std::make_unique<Owner>(first.sampleSource->activity);
  auto lastOwner = std::make_unique<Owner>(last.sampleSource->activity);
  player.Advance(package, package.defaults, .25);
  Require(reads==2 && player.boneOutput.at(shared)[0]==10.25f && player.LastBoneSamples()==3,
          "active layered samples did not load once or sampled covered bones");
  player.Pause(last);
  lastOwner.reset();
  player.Advance(package, package.defaults, .25);
  Require(!last.sampleSource->Loaded() && player.boneOutput.at(shared)[0]==.5f,
          "inactive paused winner retained samples or prevented fallback");
  lastOwner = std::make_unique<Owner>(last.sampleSource->activity);
  player.Advance(package, package.defaults, .25);
  Require(reads==3 && player.boneOutput.at(shared)[0]==10.25f,
          "paused winner did not recover its held pose when its owner returned");
  firstOwner.reset();
  // Stop between frames must consult current activity before opening a fallback.
  player.Stop(last);
  player.ResolveBoneOutputs(package);
  Require(player.boneOutput.count(shared)==0 && reads==3,
          "stopping winner sampled a fallback whose last game owner had retired");
  player.Advance(package, package.defaults, .1);
  Require(!first.sampleSource->Loaded() && !last.sampleSource->Loaded() && player.boneOutput.empty(),
          "retired layered animations leaked sample leases or output");
  firstOwner = std::make_unique<Owner>(first.sampleSource->activity);
  player.Advance(package, package.defaults, .25);
  Require(reads==4 && player.boneOutput.at(shared)[0]==1.f,
          "covered/inactive clip failed to resume with its frozen resource clock");
}

int main() {
  try {
    CheckRetarget();
    CheckLayeredPlayback();
    CheckLayeredResidency();
    const auto skeletonBytes = SkeletonBytes();
    const auto skeleton = DecodeSkeleton(skeletonBytes.data(), skeletonBytes.size());
    const auto ownedBytes=SkeletonBytes(true);
    const auto owned=DecodeSkeleton(ownedBytes.data(),ownedBytes.size());
    if(!skeleton.nodes[1].source||!owned.nodes[0].source||owned.nodes[1].source)
      throw std::runtime_error("Skeleton ownership flags differ");
    const auto clipBytes = ClipBytes();
    const auto clip = DecodeClip(clipBytes.data(), clipBytes.size(), skeleton, "weapon_rig");
    const auto middle = Sample(clip.tracks.front(), .5);
    if (clip.id != "weapon_swing" || clip.tracks.size() != 1 ||
        std::abs(middle[1] - .25f) > 1e-6f ||
        std::abs(middle[4] - .1950903f) > 1e-5f ||
        std::abs(middle[6] - .9807853f) > 1e-5f)
      throw std::runtime_error("BoneAnimation interpolation differs");

    auto signedScaleBytes = ClipBytes();
    const float signedScale[] = {-1.f, 0.f, 1.f};
    std::memcpy(signedScaleBytes.data() + signedScaleBytes.size() - 80 + 28,
                signedScale, sizeof(signedScale));
    const auto signedScaleClip = DecodeClip(signedScaleBytes.data(), signedScaleBytes.size(), skeleton, "weapon_rig");
    if (signedScaleClip.tracks.front().samples.front()[7] != -1.f ||
        signedScaleClip.tracks.front().samples.front()[8] != 0.f)
      throw std::runtime_error("legacy BoneAnimation signed scale changed");

    bool rejected = false;
    try { (void)DecodeClip(clipBytes.data(), clipBytes.size(), skeleton, "other_rig"); }
    catch (const std::exception&) { rejected = true; }
    if (!rejected) throw std::runtime_error("mismatched Skeleton reference accepted");

    auto broken = ClipBytes();
    const std::string path = "WeaponRoot/Tip";
    auto found = std::search(broken.begin(), broken.end(), path.begin(), path.end());
    if (found == broken.end()) throw std::runtime_error("smoke fixture path absent");
    std::copy(path.begin(), path.end(), found);
    broken[static_cast<size_t>(found - broken.begin()) + path.size() - 1] = 'X';
    rejected = false;
    try { (void)DecodeClip(broken.data(), broken.size(), skeleton, "weapon_rig"); }
    catch (const std::exception&) { rejected = true; }
    if (!rejected) throw std::runtime_error("unknown bone track accepted");

    EiemDirectory::Package package;
    EiemDirectory::ShapeAnimation mixed;
    mixed.id = "weapon_swing";
    mixed.speedVariable = "swing_speed";
    mixed.duration = 1;
    mixed.tracks.emplace("shape_channel", std::vector<float>{0.f, 1.f});
    EiemDirectory::ShapeAnimation::BoneTrack bone;
    bone.skeleton = "weapon_rig";
    bone.path = "WeaponRoot/Tip";
    bone.samples = clip.tracks.front().samples;
    mixed.boneTracks.push_back(bone);
    package.shapeAnimations.emplace(mixed.id, mixed);

    EiemShapeAnimation::Player player;
    player.Prepare(package);
    player.Play(package.shapeAnimations.at(mixed.id));
    const EiemVariables values{{"swing_speed", 1.0}};
    player.Advance(package, values, .5);
    const auto target = EiemShapeAnimation::BoneTarget{"weapon_rig", "WeaponRoot/Tip"};
    if (std::abs(player.Value(EiemVariables{{"shape_channel", 0.0}}, "shape_channel") - .5) > 1e-6 ||
        std::abs(player.boneOutput.at(target)[1] - .25f) > 1e-6f)
      throw std::runtime_error("Shape and Bone tracks did not share the clip clock");
    player.Pause(package.shapeAnimations.at(mixed.id));
    player.Advance(package, values, .25);
    if (std::abs(player.boneOutput.at(target)[1] - .25f) > 1e-6f)
      throw std::runtime_error("paused Bone track advanced");
    player.Stop(package.shapeAnimations.at(mixed.id));
    if (player.boneOutput.count(target))
      throw std::runtime_error("stopped Bone track retained an output sample");

    auto competing = mixed;
    competing.id = "weapon_idle";
    competing.tracks.clear();
    competing.tracks.emplace("other_channel", std::vector<float>{1.f, 0.f});
    competing.boneTracks.front().path="WeaponRoot";
    competing.boneTracks.front().samples = {
      TransformSample{0.f, .75f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
      TransformSample{0.f, .75f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f}};
    package.shapeAnimations.emplace(competing.id, competing);
    player.Prepare(package);
    player.Play(package.shapeAnimations.at(mixed.id));
    player.Play(package.shapeAnimations.at(competing.id));
    if (!player.clips.at(mixed.id).playing || !player.output.count("shape_channel") ||
        !player.boneOutput.count(target)||
        std::abs(player.boneOutput.at({"weapon_rig","WeaponRoot"})[1] - .75f) > 1e-6f)
      throw std::runtime_error("Action on disjoint bones stopped the same Skeleton's previous clip");

    std::cout << "AUTHOR_BONE_ANIMATION_OK nodes=" << skeleton.nodes.size()
              << " tracks=" << clip.tracks.size() << " midpointY=" << middle[1]
              << " sharedClock=1 pauseStop=1 layeredPlayback=1 residency=1\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "FAIL " << error.what() << '\n';
    return 1;
  }
}
