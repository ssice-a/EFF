#include "../../src/eiem_camera_animation.h"
#include "../../src/eiem_audio_engine.h"
#include "../../src/eiem_global_settings.h"
#include "../../src/eiem_shape_animation_player.h"
#include "../../src/eiem_demand_author_resources.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
void Check(bool ok, const std::string& msg) {
  if (!ok) throw std::runtime_error("FAIL: " + msg);
}
bool Near(double a, double b, double eps = 1e-4) {
  return std::fabs(a - b) <= eps;
}

template <class Fn>
void ExpectThrow(Fn fn, const std::string& label) {
  bool threw = false;
  try {
    fn();
  } catch (const std::exception&) {
    threw = true;
  }
  Check(threw, "expected exception: " + label);
}

// Synthesize a valid RIFF PCM WAV file in memory (mono or stereo, 16-bit or 24-bit or float32).
std::vector<uint8_t> MakeWav(uint32_t sampleRate, uint16_t channels, uint16_t bitsPerSample,
                             bool isFloat, uint32_t frames) {
  const uint16_t bytesPerSample = bitsPerSample / 8;
  const uint32_t dataBytes = frames * channels * bytesPerSample;
  const uint32_t riffSize = 4 + (8 + 16) + (8 + dataBytes);
  std::vector<uint8_t> out;
  out.reserve(8 + riffSize);
  auto pushStr = [&](const char* s) { out.insert(out.end(), s, s + 4); };
  auto push16 = [&](uint16_t v) { out.push_back(uint8_t(v & 0xff)); out.push_back(uint8_t((v >> 8) & 0xff)); };
  auto push32 = [&](uint32_t v) {
    out.push_back(uint8_t(v & 0xff));
    out.push_back(uint8_t((v >> 8) & 0xff));
    out.push_back(uint8_t((v >> 16) & 0xff));
    out.push_back(uint8_t((v >> 24) & 0xff));
  };
  pushStr("RIFF");
  push32(riffSize);
  pushStr("WAVE");
  pushStr("fmt ");
  push32(16);
  push16(isFloat ? 3 : 1);
  push16(channels);
  push32(sampleRate);
  push32(sampleRate * channels * bytesPerSample);
  push16(uint16_t(channels * bytesPerSample));
  push16(bitsPerSample);
  pushStr("data");
  push32(dataBytes);
  for (uint32_t i = 0; i < frames; ++i) {
    const double t = double(i) / double(sampleRate);
    const float val = float(0.5 * std::sin(2.0 * 3.14159265358979323846 * 440.0 * t));
    for (uint16_t ch = 0; ch < channels; ++ch) {
      const float s = ch == 0 ? val : -val;
      if (isFloat) {
        uint32_t bits = 0;
        std::memcpy(&bits, &s, 4);
        push32(bits);
      } else if (bitsPerSample == 16) {
        int16_t iv = int16_t(std::lrintf(s * 32767.f));
        push16(uint16_t(iv));
      } else if (bitsPerSample == 24) {
        int32_t iv = int32_t(std::lrintf(s * 8388607.f));
        out.push_back(uint8_t(iv & 0xff));
        out.push_back(uint8_t((iv >> 8) & 0xff));
        out.push_back(uint8_t((iv >> 16) & 0xff));
      }
    }
  }
  return out;
}

EiemDirectory::Bytes EncodeAnimationSamplesV1(
    const std::vector<std::vector<float>>& scalars,
    const std::vector<std::vector<std::array<float, 10>>>& bones) {
  EiemRuntimeAuthorDirectory::Writer w;
  w.S("EFF_ANIMATION_SAMPLES/1");
  w.N(scalars.size());
  for (const auto& ch : scalars) {
    w.N(ch.size());
    for (float v : ch) w.D(double(v));
  }
  w.N(bones.size());
  for (const auto& ch : bones) {
    w.N(ch.size());
    for (const auto& s : ch) for (float v : s) w.D(double(v));
  }
  return std::move(w.b);
}

void TestCameraCore() {
  using namespace EiemCameraAnimation;
  // 4 frames: cut between frame 1 and frame 2 (cutFrames = {1}).
  std::vector<std::array<float, 10>> tr = {
      {0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
      {2.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
      {100.f, 5.f, -10.f, 0.f, 0.70710678f, 0.f, 0.70710678f, 1.f, 1.f, 1.f},
      {102.f, 5.f, -10.f, 0.f, 0.70710678f, 0.f, 0.70710678f, 1.f, 1.f, 1.f},
  };
  std::vector<float> fovs = {30.f, 30.f, 60.f, 60.f};
  std::vector<float> nears = {0.1f, 0.1f, 0.5f, 0.5f};
  std::vector<uint32_t> cuts = {1};
  ValidateSamples(tr, fovs, &nears, cuts);

  // Midpoint between frame 0 and 1 (phase = 0.5 / 3) interpolates smoothly.
  const auto p01 = Sample(tr, fovs, &nears, cuts, 0.5 / 3.0);
  Check(Near(p01.position[0], 1.0), "smooth camera interp x");
  Check(Near(p01.fov, 30.0), "smooth camera interp fov");
  Check(p01.hasNear && Near(p01.nearClip, 0.1), "smooth camera interp near");

  // Midpoint between frame 1 and 2 (phase = 1.5 / 3) MUST hold frame 1 (no smear!) and NOT yet flag landing cut.
  const auto pCut = Sample(tr, fovs, &nears, cuts, 1.5 / 3.0);
  Check(Near(pCut.position[0], 2.0), "cut frame holds pre-cut x");
  Check(Near(pCut.fov, 30.0), "cut frame holds pre-cut fov");
  Check(Near(pCut.nearClip, 0.1), "cut frame holds pre-cut near");
  Check(!pCut.cut, "pre-cut hold segment must not prematurely flag landing cut");

  // At frame 2 (phase = 2.0 / 3), snaps cleanly to post-cut pose AND flags cut=true on landing segment.
  const auto p2 = Sample(tr, fovs, &nears, cuts, 2.0 / 3.0);
  Check(Near(p2.position[0], 100.0), "post-cut x");
  Check(Near(p2.fov, 60.0), "post-cut fov");
  Check(p2.cut && p2.segmentIndex == 2, "post-cut landing segment flags cut=true");

  // Native VMD CurveData hard-cut landing check: [f=0, f=10 (cut), f=11, f=30]
  {
    CurveData curve;
    curve.fps = 30.f;
    curve.scale = 0.08f;
    curve.startFrame = 0.f;
    curve.endFrame = 30.f;
    std::array<uint8_t, 24> linBz{};
    for (int ch = 0; ch < 6; ++ch) {
      linBz[ch * 4 + 0] = 20; linBz[ch * 4 + 1] = 107;
      linBz[ch * 4 + 2] = 20; linBz[ch * 4 + 3] = 107;
    }
    curve.keys = {
        {0.f,  {0.f, 10.f, 0.f},  {0.f, 0.f, 0.f}, -40.f, 30.f, linBz, 0},
        {10.f, {0.f, 10.f, 0.f},  {0.f, 0.f, 0.f}, -40.f, 30.f, linBz, 2},
        {11.f, {20.f, 15.f, 0.f}, {0.f, 0.f, 0.f}, -20.f, 50.f, linBz, 0},
        {30.f, {20.f, 15.f, 0.f}, {0.f, 0.f, 0.f}, -20.f, 50.f, linBz, 0},
    };
    ValidateCurve(curve);
    const auto hold = SampleCurve(curve, 10.3 / 30.0);
    Check(Near(hold.fov, 30.0) && !hold.cut && hold.segmentIndex == 1, "curve cut hold keeps old shot");
    const auto land = SampleCurve(curve, 11.25 / 30.0);
    Check(Near(land.fov, 50.0) && land.cut && land.segmentIndex == 2, "curve cut landing fires at 11.25");

    // YOnly mode must keep horizontal X/Z at 1.0 while scaling BOTH target Y and orbit distance by heightScale,
    // plus UserAdjust { distanceScale, heightOffset } scales polar orbit distance and offsets vertical elevation.
    const auto yOnly = SampleCurve(curve, 12.0 / 30.0, 1.2f, HeightScaleMode::YOnly);
    // At k=2: target=(20,15,0), rot=(0,0,0) -> Ry(pi) looks along -Z, dist=-20 -> offset along +Z = +20*0.08*1.2 = +1.92
    // tgtU = (-20*0.08*1.0, +15*0.08*1.2, 0) = (-1.60, +1.44, 0); eye = (-1.60, +1.44, +1.92)
    Check(Near(yOnly.position[0], -1.60, 1e-4) && Near(yOnly.position[1], 1.44, 1e-4) && Near(yOnly.position[2], 1.92, 1e-4),
          "YOnly scales target Y and polar distance while preserving horizontal X/Z");
    const auto adj = SampleCurve(curve, 12.0 / 30.0, 1.2f, HeightScaleMode::YOnly, UserAdjust{1.25f, 0.15f});
    Check(Near(adj.position[0], -1.60, 1e-4) && Near(adj.position[1], 1.59, 1e-4) && Near(adj.position[2], 2.40, 1e-4),
          "UserAdjust applies polar distance multiplier and vertical elevation offset");
  }

  // SampleCameraOverlay must wrap time modulo clip.duration when clip.loop == true.
  {
    EiemDirectory::ShapeAnimation loopCam;
    loopCam.id = "LoopCam";
    loopCam.duration = 1.0;
    loopCam.loop = true;
    loopCam.camera = Track{};
    loopCam.camera->transforms = tr;
    loopCam.camera->fovs = fovs;
    loopCam.camera->cutFrames = cuts;
    EiemShapeAnimation::Player player;
    const auto wrapped = player.SampleCameraOverlay(loopCam, 1.5 / 3.0 + 2.0, 1, "Stage");
    Check(wrapped.has_value() && Near(wrapped->timeSec, 0.5, 1e-4) && Near(wrapped->pose.position[0], 2.0, 1e-3),
          "SampleCameraOverlay wraps looping clip time instead of clamping at end");
  }

  // World compose with 90 deg Y anchor rotation and 1.2 height scale.
  const std::array<float, 3> anchorPos{10.f, 2.f, 5.f};
  const std::array<float, 4> anchorRot{0.f, 0.70710678f, 0.f, 0.70710678f};  // +90 deg around Y
  Pose localPose{{0.f, 1.f, 2.f}, {0.f, 0.f, 0.f, 1.f}, 45.f, 0.2f, true};
  const auto world = ComposeWorldPose(localPose, anchorPos, anchorRot, 1.2f);
  // Rotate uniform-scaled (0, 1.2, 2.4) by +90 deg around Y -> (+2.4, 1.2, 0), plus (10, 2, 5) = (12.4, 3.2, 5)
  Check(Near(world.position[0], 12.4, 1e-3) && Near(world.position[1], 3.2, 1e-3) && Near(world.position[2], 5.0, 1e-3),
        "world compose pos with rot+heightScale");
  Check(Near(FocalLengthFromVerticalFov(30.f, 24.f), 44.7846f, 1e-2), "focal length from vfov");

  // Validation rejects out-of-range cut frame & invalid FOV.
  ExpectThrow([&] { std::vector<uint32_t> bad{3}; ValidateSamples(tr, fovs, &nears, bad); }, "cut at last frame");
  ExpectThrow([&] { std::vector<float> badFov = {0.f, 30.f, 60.f, 60.f}; ValidateSamples(tr, badFov, nullptr, cuts); }, "zero fov");
}

void TestAudioCore() {
  using namespace EiemAudioEngine;
  // WAV decode: 16-bit stereo, 24-bit mono, float32 stereo.
  {
    auto wav16 = MakeWav(48000, 2, 16, false, 4800);
    auto clip = DecodeWavBytes(wav16.data(), wav16.size());
    Check(clip->sampleRate == 48000 && clip->FrameCount() == 4800, "wav16 decode frames");
    Check(Near(clip->DurationSeconds(), 0.1, 1e-4), "wav16 duration");
  }
  {
    auto wav24 = MakeWav(44100, 1, 24, false, 2205);
    auto clip = DecodeWavBytes(wav24.data(), wav24.size());
    Check(clip->sampleRate == 44100 && clip->FrameCount() == 2205, "wav24 mono decode");
    Check(Near(clip->stereoPcm[10], clip->stereoPcm[11], 1e-5), "wav24 mono duplicated to stereo");
  }
  {
    auto wavF = MakeWav(48000, 2, 32, true, 1000);
    auto clip = DecodeWavBytes(wavF.data(), wavF.size());
    Check(clip->sampleRate == 48000 && clip->FrameCount() == 1000, "wav float32 decode");
    // Channel 1 was negated sine wave
    Check(Near(clip->stereoPcm[20], -clip->stereoPcm[21], 1e-5), "wav float32 stereo channels");
  }

  // Hermite resampling check on linear ramp.
  std::vector<float> ramp(200);
  for (size_t i = 0; i < 100; ++i) {
    ramp[i * 2] = float(i) / 100.f;
    ramp[i * 2 + 1] = 1.f - float(i) / 100.f;
  }
  float l = 0.f, r = 0.f;
  SampleStereoHermite(ramp.data(), 100, 25.5, l, r);
  Check(Near(l, 0.255, 1e-3) && Near(r, 0.745, 1e-3), "hermite resample ramp");

  // AudioTimelineMap coalescing, epoch isolation, and ring wrap (> 512 entries).
  AudioTimelineMap map;
  map.Append({0, 480, 0.0, 1.0 / 48000.0, 1});
  map.Append({480, 480, 0.01, 1.0 / 48000.0, 1});  // contiguous -> coalesced!
  auto pt = map.Lookup(720.0, 1);
  Check(pt.found && Near(pt.mediaSeconds, 0.015, 1e-6), "timeline lookup coalesced");
  auto wrongEpoch = map.Lookup(720.0, 2);
  Check(!wrongEpoch.found, "timeline epoch isolation");
  // Force ring wrap with 600 non-coalescing segments.
  for (uint64_t i = 0; i < 600; ++i) {
    map.Append({i * 100, 50, double(i) * 0.5, 1.0 / 48000.0, 2});
  }
  auto latest = map.Lookup(599 * 100 + 25.0, 2);
  Check(latest.found && Near(latest.mediaSeconds, 599 * 0.5 + 25.0 / 48000.0, 1e-5), "timeline ring wrap lookup");

  Check(RenderFrameCount(64, false, 0.0, 0.1875, 0.125) == 2, "short packet is bounded by EOF");
  Check(RenderFrameCount(64, false, 0.1875, 0.1875, 0.125) == 0, "EOF submits no silence");
  Check(RenderFrameCount(64, true, 0.1875, 0.1875, 0.125) == 64, "loop still fills the packet");

  const auto path = std::filesystem::temp_directory_path() /
      ("eff-audio-eof-" + std::to_string(GetCurrentProcessId()) + ".wav");
  const auto wav = MakeWav(48000, 2, 16, false, 2400);
  {
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(wav.data()), std::streamsize(wav.size()));
    Check(bool(f), "write short audio fixture");
  }
  {
    Player once;
    const auto waitFor = [](const auto& condition) {
      const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
      while (!condition() && std::chrono::steady_clock::now() < until) Sleep(1);
      return condition();
    };
    once.Start(path, 0, 0, false, 1, 0);
    const auto ended = [&] { return !once.Playing() && once.Finished(); };
    Check(waitFor(ended), "non-looping audio did not finish");
    double end = 0;
    Check(once.QueryMediaTime(end) && Near(end, 0.05, 1e-10), "drained audio lost its final clock");
    once.Pause();
    once.Seek(0.01);
    Check(waitFor([&] { return once.Playing() && once.Paused() && !once.Finished(); }),
          "seek did not reactivate a finished clip");
    once.Resume();
    Check(waitFor(ended), "replayed audio did not finish");
  }
  std::filesystem::remove(path);

  // Verify sub-quantum smooth monotonic clock interpolation at ~120Hz (no stuck duplicate frames or backward ticks).
  const auto smoothPath = std::filesystem::temp_directory_path() /
      ("eff-audio-smooth-" + std::to_string(GetCurrentProcessId()) + ".wav");
  const auto smoothWav = MakeWav(48000, 2, 16, false, 24000);  // 0.5s
  {
    std::ofstream f(smoothPath, std::ios::binary);
    f.write(reinterpret_cast<const char*>(smoothWav.data()), std::streamsize(smoothWav.size()));
    Check(bool(f), "write smooth audio fixture");
  }
  {
    Player smooth;
    smooth.Start(smoothPath, 0, 0, false, 1, 0);
    double prev = -1.0;
    int samples = 0, strictAdvances = 0;
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(400);
    while (std::chrono::steady_clock::now() < until && samples < 25) {
      double t = 0.0;
      if (smooth.QueryMediaTime(t)) {
        if (prev >= 0.0) {
          Check(t + 1e-9 >= prev, "smooth audio clock stepped backward");
          if (t > prev + 1e-5) ++strictAdvances;
        }
        prev = t;
        ++samples;
      }
      Sleep(8);
    }
    smooth.Stop();
    Check(samples >= 10 && strictAdvances >= 8,
          "smooth audio clock stalled on duplicate quantums instead of interpolating");
  }
  std::filesystem::remove(smoothPath);

  Player player;
  Check(player.WorkerExited(), "idle audio player reported a live worker");
  player.Start(L"missing-audio-cancellation-fixture.wav", 0, 0, false, 1, 1);
  player.SetMuted(true);
  player.RequestShutdown();
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
  while (!player.WorkerExited() && std::chrono::steady_clock::now() < deadline) Sleep(1);
  Check(player.WorkerExited(), "audio worker did not become safe to reap after cancellation");
}

void TestGlobalConfigV3() {
  std::istringstream in(
      "[Hotkeys]\nreload=F10\ngui=INSERT\ntoggle_mods=F11\n"
      "[Graphics]\ndisable_camera_fade=true\nallow_mod_camera=false\nmod_texture_max_size=0\n"
      "[Audio]\nvolume=0.75\nmute_unfocused=false\n");
  EiemGlobalConfig cfg;
  std::string err;
  Check(EiemParseGlobalConfig(in, &cfg, err), "parse eff.ini with [Audio] + allow_mod_camera: " + err);
  Check(!cfg.allowModCamera && Near(cfg.audioVolume, 0.75) && !cfg.audioMuteUnfocused, "eff.ini values");
}

void TestScriptVersion3AndPlayer() {
  const auto tempRoot = std::filesystem::temp_directory_path() / "eff_camera_audio_v3_smoke";
  std::error_code ec;
  std::filesystem::remove_all(tempRoot, ec);
  std::filesystem::create_directories(tempRoot / "assets");

  // Write sample .effanim (1 scalar fov channel + 1 camera transform channel, 4 frames) and .wav.
  std::vector<std::array<float, 10>> camTr = {
      {0.f, 1.f, -3.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
      {1.f, 1.f, -3.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
      {50.f, 2.f, 4.f, 0.f, 1.f, 0.f, 0.f, 1.f, 1.f, 1.f},
      {51.f, 2.f, 4.f, 0.f, 1.f, 0.f, 0.f, 1.f, 1.f, 1.f},
  };
  std::vector<float> camFov = {35.f, 35.f, 55.f, 55.f};
  auto effanim = EncodeAnimationSamplesV1({camFov}, {camTr});
  {
    std::ofstream f(tempRoot / "assets/cam.effanim", std::ios::binary);
    f.write(reinterpret_cast<const char*>(effanim.data()), std::streamsize(effanim.size()));
  }
  auto wav = MakeWav(48000, 2, 16, false, 48000);  // 1.0 s WAV
  {
    std::ofstream f(tempRoot / "assets/bgm.wav", std::ios::binary);
    f.write(reinterpret_cast<const char*>(wav.data()), std::streamsize(wav.size()));
  }

  const std::string iniV3 =
      "[Mod]\n"
      "format=3\n"
      "id=DemoDirectorV3\n"
      "type=logic\n"
      "controls=ini\n"
      "script_version=3\n"
      "\n"
      "[ResourceCamSamples]\n"
      "type=animation-samples\n"
      "path=assets/cam.effanim\n"
      "\n"
      "[ResourceBgm]\n"
      "type=audio\n"
      "path=assets/bgm.wav\n"
      "\n"
      "[ParameterScene]\n"
      "variable=$scene\n"
      "type=int\n"
      "default=0\n"
      "min=0\n"
      "max=2\n"
      "public=1\n"
      "\n"
      "[UIScenePicker]\n"
      "type=dropdown\n"
      "variable=$scene\n"
      "label=Action Group\n"
      "options=Idle|DanceA|DanceB\n"
      "\n"
      "[Constants]\n"
      "persist $cam_speed=1\n"
      "\n"
      "[AnimationCamA]\n"
      "label=Camera A\n"
      "duration=3.0\n"
      "speed_variable=$cam_speed\n"
      "speed=1\n"
      "loop=0\n"
      "autoplay=0\n"
      "samples=ResourceCamSamples\n"
      "camera.transform=0\n"
      "camera.fov=0\n"
      "camera.space=stage\n"
      "camera.height_ref=1.60\n"
      "camera.cuts=1\n"
      "\n"
      "[AudioBgm]\n"
      "label=Main BGM\n"
      "resource=ResourceBgm\n"
      "duration=3.0\n"
      "volume=0.8\n"
      "offset=0.0\n"
      "loop=0\n"
      "mute_game_bgm=1\n"
      "\n"
      "[TimelineShowA]\n"
      "clips=CamA,AudioBgm\n"
      "master=AudioBgm\n"
      "loop=0\n"
      "\n"
      "[ActionPlayShow]\n"
      "label=Play Show\n"
      "public=1\n"
      "code=\n"
      "    play TimelineShowA\n";

  {
    std::ofstream f(tempRoot / "mod.ini", std::ios::binary);
    f.write(iniV3.data(), std::streamsize(iniV3.size()));
  }

  // Open via EiemDemandAuthorResources::Catalog (exact runtime Format 3 loader!).
  EiemDemandAuthorResources::Catalog catalog(tempRoot);
  Check(catalog.Functional(), "logic Mod is functional");
  EiemDirectory::Package pkg;
  pkg.id = catalog.Directory().mod;
  pkg.root = tempRoot;
  pkg.defaults = catalog.Directory().runtime.defaults;
  pkg.program = catalog.Directory().runtime.program;
  pkg.shapeAnimations = catalog.Directory().runtime.animations;
  Check(pkg.program && pkg.program->scriptVersion == 3, "scriptVersion == 3");
  Check(pkg.program->ui.at("UIScenePicker").type == "dropdown", "dropdown parsed");
  Check(pkg.program->ui.at("UIScenePicker").options.size() == 3, "dropdown options count");
  Check(pkg.program->timelines.at("TimelineShowA").master == "AudioBgm", "timeline master parsed");
  Check(pkg.shapeAnimations.count("CamA") && pkg.shapeAnimations.at("CamA").HasCamera(), "CamA has camera");
  Check(pkg.shapeAnimations.count("AudioBgm") && pkg.shapeAnimations.at("AudioBgm").HasAudio(), "AudioBgm has audio");
  Check(pkg.shapeAnimations.at("AudioBgm").speedVariable.empty(), "AudioBgm empty speedVariable");

  // Play timeline, verify camera output + cut frame + SyncTimelineTime skipping wall-clock drift.
  EiemShapeAnimation::Player player;
  player.Prepare(pkg);
  player.PlayTimeline(pkg, "TimelineShowA");
  Check(player.cameraOutput.has_value(), "cameraOutput populated on PlayTimeline");
  Check(Near(player.cameraOutput->pose.position[0], 0.0), "t=0 camera x");
  Check(Near(player.cameraOutput->pose.fov, 35.0), "t=0 camera fov");

  // Sync timeline to t=1.5s (frame index 1.5, inside hard cut 1 -> 2, must hold frame 1!)
  Check(player.SyncTimelineTime(pkg, "TimelineShowA", 1.5), "SyncTimelineTime t=1.5");
  Check(Near(player.cameraOutput->pose.position[0], 1.0), "hard cut holds frame 1 x");
  Check(Near(player.cameraOutput->pose.fov, 35.0), "hard cut holds frame 1 fov");

  // Advance(dt=0.5) right after SyncTimelineTime must NOT double-advance!
  player.Advance(pkg, pkg.defaults, 0.5);
  Check(Near(player.TimelinePosition("TimelineShowA").first, 1.5), "Advance skipped after SyncTimelineTime");

  // Next Advance(dt=0.5) without SyncTimelineTime falls back cleanly to dt -> t=2.0 (post-cut frame 2!).
  player.Advance(pkg, pkg.defaults, 0.5);
  Check(Near(player.TimelinePosition("TimelineShowA").first, 2.0), "Advance fallback to t=2.0");
  Check(Near(player.cameraOutput->pose.position[0], 50.0), "post-cut frame 2 x");
  Check(Near(player.cameraOutput->pose.fov, 55.0), "post-cut frame 2 fov");

  // RetainCompatible across F10 reload keeps TimelineShowA running seamlessly!
  EiemShapeAnimation::Player reloaded;
  reloaded.Prepare(pkg);
  reloaded.RetainCompatible(pkg, pkg, player);
  Check(reloaded.TimelinePlaying("TimelineShowA") && reloaded.cameraOutput.has_value(), "RetainCompatible preserves camera timeline");

  // Stop clears camera output.
  player.StopTimeline(pkg, "TimelineShowA");
  Check(!player.cameraOutput.has_value(), "cameraOutput cleared on StopTimeline");

  // Verify script_version=2 rejects dropdown, [Audio...], camera.*, and master=.
  auto testRejectV2 = [&](const std::string& body, const std::string& label) {
    const auto badDir = tempRoot / ("bad_" + label);
    std::filesystem::create_directories(badDir / "assets");
    std::filesystem::copy_file(tempRoot / "assets/cam.effanim", badDir / "assets/cam.effanim",
                               std::filesystem::copy_options::overwrite_existing);
    std::filesystem::copy_file(tempRoot / "assets/bgm.wav", badDir / "assets/bgm.wav",
                               std::filesystem::copy_options::overwrite_existing);
    {
      std::ofstream f(badDir / "mod.ini", std::ios::binary);
      f.write(body.data(), std::streamsize(body.size()));
    }
    ExpectThrow([&] { EiemDemandAuthorResources::Catalog c(badDir); }, label);
  };

  testRejectV2(
      "[Mod]\nformat=3\nid=BadDrop\ntype=logic\ncontrols=ini\nscript_version=2\n"
      "[ParameterA]\nvariable=$a\ntype=int\ndefault=0\nmin=0\nmax=1\npublic=1\n"
      "[UIA]\ntype=dropdown\nvariable=$a\noptions=X|Y\n",
      "dropdown_v2");
  testRejectV2(
      "[Mod]\nformat=3\nid=BadAudio\ntype=logic\ncontrols=ini\nscript_version=2\n"
      "[ResourceBgm]\ntype=audio\npath=assets/bgm.wav\n"
      "[AudioBgm]\nresource=ResourceBgm\nduration=1.0\n",
      "audio_v2");
  testRejectV2(
      "[Mod]\nformat=3\nid=BadCam\ntype=logic\ncontrols=ini\nscript_version=2\n"
      "[ResourceCam]\ntype=animation-samples\npath=assets/cam.effanim\n"
      "[AnimationCam]\nduration=1.0\nsamples=ResourceCam\ncamera.transform=0\ncamera.fov=0\n",
      "camera_v2");
  testRejectV2(
      "[Mod]\nformat=3\nid=BadCamField\ntype=logic\ncontrols=ini\nscript_version=3\n"
      "[Constants]\n$s=1\n"
      "[ResourceCam]\ntype=animation-samples\npath=assets/cam.effanim\n"
      "[AnimationCam]\nduration=1.0\nspeed_variable=$s\nspeed=1\nloop=0\nautoplay=0\n"
      "samples=ResourceCam\ncamera.transform=0\ncamera.fov=0\ncamera.fvo=0\n",
      "camera_unknown_field");
  {
    // Global inherited camera.space=ActorSlotCenter (declared in global EFF_MMD_Core, not locally)
    // must be accepted and registered in program->externalActorSlots!
    const auto extCamDir = tempRoot / "ext_cam_slot";
    std::filesystem::create_directories(extCamDir / "assets");
    std::filesystem::copy_file(tempRoot / "assets/cam.effanim", extCamDir / "assets/cam.effanim",
                               std::filesystem::copy_options::overwrite_existing);
    const std::string extIni =
        "[Mod]\nformat=3\nid=ExtCamSlot\ntype=logic\ncontrols=ini\nscript_version=3\n"
        "[Constants]\npersist $s=1\n"
        "[ResourceCam]\ntype=animation-samples\npath=assets/cam.effanim\n"
        "[AnimationCam]\nduration=1.0\nspeed_variable=$s\nspeed=1\nloop=0\nautoplay=0\n"
        "samples=ResourceCam\ncamera.transform=0\ncamera.fov=0\ncamera.space=ActorSlotCenter\n";
    {
      std::ofstream f(extCamDir / "mod.ini", std::ios::binary);
      f.write(extIni.data(), std::streamsize(extIni.size()));
    }
    EiemDemandAuthorResources::Catalog extCat(extCamDir);
    Check(extCat.Directory().runtime.program &&
              extCat.Directory().runtime.program->externalActorSlots.count("ActorSlotCenter") == 1,
          "camera.space=ActorSlot* without local declaration registers externalActorSlots");
  }

  // Cleanup temp dir.
  std::filesystem::remove_all(tempRoot, ec);
}

void TestRigProfileCore() {
  using namespace EiemRigProfile;
  // Build synthetic humanoid skeletons for Loli, Girl, Lady, Male.
  auto makeSkeleton = [](float headY, float pelvisY, float shoulderHalfX, float thighY, float calfY, float footY) {
    return std::vector<std::pair<std::string, std::array<float, 3>>>{
        {"Root/Bip001/Bip001_Pelvis", {0.f, pelvisY, 0.f}},
        {"Root/Bip001/Bip001_Pelvis/Bip001_Spine/Bip001_Neck/Bip001_Head", {0.f, headY, 0.f}},
        {"Root/Bip001/Bip001_L_UpperArm", {-shoulderHalfX, pelvisY + 0.35f, 0.f}},
        {"Root/Bip001/Bip001_R_UpperArm", {shoulderHalfX, pelvisY + 0.35f, 0.f}},
        {"Root/Bip001/Bip001_L_Thigh", {-0.08f, thighY, 0.f}},
        {"Root/Bip001/Bip001_L_Calf", {-0.08f, calfY, 0.f}},
        {"Root/Bip001/Bip001_L_Foot", {-0.08f, footY, 0.f}},
        {"Root/Bip001/Bip001_R_Thigh", {0.08f, thighY, 0.f}},
        {"Root/Bip001/Bip001_R_Calf", {0.08f, calfY, 0.f}},
        {"Root/Bip001/Bip001_R_Foot", {0.08f, footY, 0.f}},
    };
  };

  const std::array<float, 3> root{10.f, 2.f, -5.f};
  auto offsetBones = [&](auto bones) {
    for (auto& [n, p] : bones) { p[0] += root[0]; p[1] += root[1]; p[2] += root[2]; }
    return bones;
  };
  const auto mLoli = ComputeMetricsFromBones(root, offsetBones(makeSkeleton(1.24f, 0.66f, 0.13f, 0.62f, 0.34f, 0.06f)), "chr_0010_loli");
  const auto mGirl = ComputeMetricsFromBones(root, offsetBones(makeSkeleton(1.48f, 0.84f, 0.16f, 0.80f, 0.44f, 0.07f)), "chr_0003_endminf");
  const auto mLady = ComputeMetricsFromBones(root, offsetBones(makeSkeleton(1.63f, 0.94f, 0.17f, 0.90f, 0.49f, 0.08f)), "chr_0005_chen");
  const auto mMale = ComputeMetricsFromBones(root, offsetBones(makeSkeleton(1.76f, 0.98f, 0.22f, 0.94f, 0.51f, 0.08f)), "", "AuthorMale");

  Check(mLoli.valid && Near(mLoli.height, 1.24, 1e-3) && Near(mLoli.shoulderWidth, 0.26, 1e-3) && Near(mLoli.legLength, 0.56, 1e-3),
        "loli metrics");
  Check(mLady.valid && Near(mLady.height, 1.63, 1e-3) && Near(mLady.hipHeight, 0.94, 1e-3), "lady metrics");
  Check(mMale.valid && Near(mMale.shoulderWidth, 0.44, 1e-3), "male metrics");

  std::vector<Rule> rules = {
      {"RigProfileMale", "Male", "", 30, 0, Parse("actor.author_id == \"AuthorMale\" || actor.height >= 1.72")},
      {"RigProfileSpecial", "Special", "", 25, 1, Parse("actor.code == \"chen\" && (actor.hip_height / actor.height) > 0.55")},
      {"RigProfileLoli", "Loli", "", 20, 2, Parse("actor.height > 0 && actor.height < 1.38")},
      {"RigProfileLady", "Lady", "", 20, 3, Parse("actor.height >= 1.58")},
      {"RigProfileGirl", "Girl", "", 10, 4, Parse("true")},
  };
  Check(Evaluate(rules, mMale) == "Male", "eval Male");
  Check(Evaluate(rules, mLady) == "Special", "eval Special code+ratio priority");
  Check(Evaluate(rules, mLoli) == "Loli", "eval Loli");
  Check(Evaluate(rules, mGirl) == "Girl", "eval Girl fallback");
  auto mOtherLady = mLady;
  mOtherLady.code = "chr_0099_other";
  Check(Evaluate(rules, mOtherLady) == "Lady", "eval generic Lady");

  ExpectThrow([] { Parse(""); }, "empty RigProfile condition");
  ExpectThrow([] { Parse("actor.unknown > 1"); }, "unknown RigProfile field");
  ExpectThrow([] { Parse("actor.code < 1.5"); }, "string vs number comparison");
  ExpectThrow([] { Parse("actor.height + 1.0"); }, "non-boolean RigProfile expression");
}

void TestMultiGroupVariantLazyMemory() {
  const auto tempRoot = std::filesystem::temp_directory_path() / "eff_stage2_variant_smoke";
  std::error_code ec;
  std::filesystem::remove_all(tempRoot, ec);
  std::filesystem::create_directories(tempRoot / "assets");

  auto writeCamAnim = [&](const std::string& filename, float startFov, float endFov) {
    std::vector<std::array<float, 10>> tr = {
        {0.f, 1.f, -2.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
        {1.f, 1.f, -2.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
        {2.f, 1.f, -2.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
    };
    std::vector<float> fov = {startFov, (startFov + endFov) * 0.5f, endFov};
    auto bytes = EncodeAnimationSamplesV1({fov}, {tr});
    std::ofstream f(tempRoot / "assets" / filename, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  };
  writeCamAnim("s1_girl.effanim", 30.f, 34.f);
  writeCamAnim("s1_loli.effanim", 40.f, 44.f);
  writeCamAnim("s1_lady.effanim", 50.f, 54.f);
  writeCamAnim("s2_girl.effanim", 60.f, 64.f);
  writeCamAnim("s2_loli.effanim", 70.f, 74.f);
  writeCamAnim("s2_lady.effanim", 80.f, 84.f);

  auto wav = MakeWav(48000, 2, 16, false, 48000);
  for (const auto* name : {"s1.wav", "s2.wav"}) {
    std::ofstream f(tempRoot / "assets" / name, std::ios::binary);
    f.write(reinterpret_cast<const char*>(wav.data()), std::streamsize(wav.size()));
  }

  const std::string ini =
      "[Mod]\nformat=3\nid=GrandStageStage2\ntype=logic\ncontrols=ini\nscript_version=3\n\n"
      "[RigProfileMale]\nwhen=actor.author_id == \"AuthorMale\" || actor.height >= 1.72\npriority=30\n"
      "[RigProfileLoli]\nwhen=actor.height > 0 && actor.height < 1.38\npriority=20\n"
      "[RigProfileLady]\nwhen=actor.height >= 1.58\npriority=20\n"
      "[RigProfileGirl]\nwhen=true\npriority=10\n\n"
      "[ResourceS1Girl]\ntype=animation-samples\npath=assets/s1_girl.effanim\n"
      "[ResourceS1Loli]\ntype=animation-samples\npath=assets/s1_loli.effanim\n"
      "[ResourceS1Lady]\ntype=animation-samples\npath=assets/s1_lady.effanim\n"
      "[ResourceS2Girl]\ntype=animation-samples\npath=assets/s2_girl.effanim\n"
      "[ResourceS2Loli]\ntype=animation-samples\npath=assets/s2_loli.effanim\n"
      "[ResourceS2Lady]\ntype=animation-samples\npath=assets/s2_lady.effanim\n"
      "[ResourceAudioS1]\ntype=audio\npath=assets/s1.wav\n"
      "[ResourceAudioS2]\ntype=audio\npath=assets/s2.wav\n\n"
      "[Constants]\n"
      "persist $spd1g=1\npersist $spd1l=1\npersist $spd1d=1\n"
      "persist $spd2g=1\npersist $spd2l=1\npersist $spd2d=1\n\n"
      "[AnimationS1Girl]\nduration=4.0\nspeed_variable=$spd1g\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceS1Girl\ncamera.transform=0\ncamera.fov=0\n"
      "[AnimationS1Loli]\nduration=4.0\nspeed_variable=$spd1l\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceS1Loli\ncamera.transform=0\ncamera.fov=0\n"
      "[AnimationS1Lady]\nduration=4.0\nspeed_variable=$spd1d\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceS1Lady\ncamera.transform=0\ncamera.fov=0\n"
      "[AnimationS2Girl]\nduration=4.0\nspeed_variable=$spd2g\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceS2Girl\ncamera.transform=0\ncamera.fov=0\n"
      "[AnimationS2Loli]\nduration=4.0\nspeed_variable=$spd2l\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceS2Loli\ncamera.transform=0\ncamera.fov=0\n"
      "[AnimationS2Lady]\nduration=4.0\nspeed_variable=$spd2d\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceS2Lady\ncamera.transform=0\ncamera.fov=0\n\n"
      "[AudioS1]\nresource=ResourceAudioS1\nduration=4.0\n"
      "[AudioS2]\nresource=ResourceAudioS2\nduration=4.0\n\n"
      "[VariantS1Cam]\ndefault=S1Girl\nprofile.loli=S1Loli\nprofile.lady=S1Lady\nprofile.girl=S1Girl\n"
      "[VariantS2Cam]\ndefault=S2Girl\nprofile.loli=S2Loli\nprofile.lady=S2Lady\nprofile.girl=S2Girl\n\n"
      "[TimelineScene01]\nlabel=Act 1\nclips=VariantS1Cam,AudioS1\nmaster=AudioS1\nloop=0\n"
      "[TimelineScene02]\nlabel=Act 2\nclips=VariantS2Cam,AudioS2\nmaster=AudioS2\nloop=0\n\n"
      "[ParameterScene]\nvariable=$scene\ntype=int\ndefault=0\nmin=0\nmax=1\npublic=1\n"
      "[RuleSelectScene]\non=parameter.changed($scene)\ndo=\n"
      "    stop TimelineScene01\n"
      "    stop TimelineScene02\n"
      "    if event.new == 0\n"
      "        play TimelineScene01\n"
      "    else\n"
      "        play TimelineScene02\n"
      "    endif\n\n"
      "[UIPanel]\ntype=group\nlabel=Multi-Action Console\nexpanded=true\n"
      "[UISceneSelect]\nparent=UIPanel\ntype=dropdown\nlabel=Action\nvariable=$scene\noptions=Act 1|Act 2\norder=1\n"
      "[UIBarDynamic]\nparent=UIPanel\ntype=timeline_bar\norder=2\n"
      "[UIBarPinned]\nparent=UIPanel\ntype=timeline_bar\ntimeline=TimelineScene01\nshow_profile=true\nshow_speed=true\norder=3\n";

  {
    std::ofstream f(tempRoot / "mod.ini", std::ios::binary);
    f.write(ini.data(), std::streamsize(ini.size()));
  }

  EiemDemandAuthorResources::Catalog catalog(tempRoot);
  Check(catalog.OpenAnimationSamples() == 0, "zero .effanim loaded at startup");

  EiemDirectory::Package pkg;
  pkg.id = catalog.Directory().mod;
  pkg.root = tempRoot;
  pkg.defaults = catalog.Directory().runtime.defaults;
  pkg.program = catalog.Directory().runtime.program;
  pkg.shapeAnimations = catalog.Directory().runtime.animations;
  Check(pkg.program->rigProfiles.size() == 4, "4 RigProfiles parsed");
  Check(pkg.program->rigProfiles[0].name == "Male", "highest priority RigProfile sorted first");
  Check(pkg.program->variants.size() == 2, "2 Variants parsed");
  Check(pkg.program->timelines.at("TimelineScene01").label == "Act 1", "Timeline label parsed");
  Check(pkg.program->ui.at("UIBarDynamic").type == "timeline_bar" && pkg.program->ui.at("UIBarDynamic").timeline.empty(), "dynamic timeline_bar parsed");
  Check(pkg.program->ui.at("UIBarPinned").timeline == "TimelineScene01", "pinned timeline_bar parsed");

  EiemShapeAnimation::Player player;
  player.Prepare(pkg);
  Check(catalog.OpenAnimationSamples() == 0 && player.LoadedSampleCount() == 0, "still zero .effanim loaded after Prepare");

  // Detect Loli rig and start Act 1 -> ONLY S1Loli .effanim opens!
  EiemRigProfile::Metrics mLoli; mLoli.height = 1.25; mLoli.valid = true;
  const auto pLoli = EiemRigProfile::Evaluate(pkg.program->rigProfiles, mLoli);
  Check(pLoli == "Loli", "evaluated Loli");
  player.SetActiveProfile(pkg, pLoli);
  player.PlayTimeline(pkg, "TimelineScene01");
  Check(player.LoadedSampleCount() == 1 && catalog.OpenAnimationSamples() == 1, "only S1Loli .effanim opened");
  Check(player.cameraOutput.has_value() && Near(player.cameraOutput->pose.fov, 40.0, 1e-3), "S1Loli fov at t=0");
  Check(player.clips.at("AudioS1").playing && !player.clips.at("S1Girl").playing && !player.clips.at("S1Lady").playing,
        "AudioS1 playing while unselected variants remain stopped");

  // Advance to t=2.0s (midpoint of 4.0s clip -> fov = 42.0 for Loli).
  player.Advance(pkg, pkg.defaults, 2.0);
  Check(Near(player.cameraOutput->pose.fov, 42.0, 1e-3), "S1Loli fov at t=2.0");

  // Hot-swap body type to Lady mid-playback: S1Loli freed, S1Lady opened at t=2.0s (fov = 52.0), AudioS1 uninterrupted!
  const uint64_t audioActivationBefore = player.clips.at("AudioS1").activation;
  EiemRigProfile::Metrics mLady; mLady.height = 1.62; mLady.valid = true;
  const auto pLady = EiemRigProfile::Evaluate(pkg.program->rigProfiles, mLady);
  Check(pLady == "Lady", "evaluated Lady");
  Check(player.SetActiveProfile(pkg, pLady), "SetActiveProfile returned true on swap");
  Check(player.TimelinePlaying("TimelineScene01") && Near(player.TimelinePosition("TimelineScene01").first, 2.0, 1e-3),
        "TimelineScene01 kept exact timestamp across variant swap");
  Check(player.clips.at("AudioS1").playing && player.clips.at("AudioS1").activation == audioActivationBefore,
        "shared AudioS1 remained uninterrupted across variant swap");
  Check(!player.clips.at("S1Loli").playing && player.clips.at("S1Lady").playing, "S1Loli stopped, S1Lady active");
  Check(player.LoadedSampleCount() == 1 && catalog.OpenAnimationSamples() == 1,
        "old S1Loli .effanim released and only S1Lady loaded");
  Check(player.cameraOutput.has_value() && Near(player.cameraOutput->pose.fov, 52.0, 1e-3),
        "S1Lady fov immediately sampled at t=2.0");

  // RetainCompatible across F10 reload keeps Lady profile & active variant timeline.
  EiemShapeAnimation::Player reloaded;
  reloaded.Prepare(pkg);
  reloaded.RetainCompatible(pkg, pkg, player);
  Check(reloaded.activeProfile == "Lady" && reloaded.TimelinePlaying("TimelineScene01") &&
        reloaded.clips.at("S1Lady").playing, "RetainCompatible preserves variant timeline");

  // Execute dropdown RuleSelectScene ($scene: 0 -> 1) -> stops Scene01, starts Scene02 (S2Lady)!
  EiemControlProgram::ParameterChange change{0.0, 1.0};
  auto exec = EiemControlProgram::Execute(*pkg.program, "RuleSelectScene", pkg.defaults, 0.0, nullptr, &change);
  for (const auto& [op, target] : exec.commands) {
    if (op == EiemControlProgram::Instruction::Stop) player.StopTimeline(pkg, target);
    else if (op == EiemControlProgram::Instruction::Play) player.PlayTimeline(pkg, target);
  }
  Check(!player.TimelinePlaying("TimelineScene01") && player.TimelinePlaying("TimelineScene02"),
        "dropdown rule switched from Act 1 to Act 2");
  Check(player.clips.at("S2Lady").playing && !player.clips.at("S1Lady").playing, "S2Lady active, S1Lady stopped");
  Check(player.LoadedSampleCount() == 1, "only S2Lady .effanim leased in player");
  Check(player.cameraOutput.has_value() && Near(player.cameraOutput->pose.fov, 80.0, 1e-3), "S2Lady fov at t=0");

  // Stop all timelines -> zero sample leases held!
  player.StopTimeline(pkg, "TimelineScene02");
  reloaded.StopTimeline(pkg, "TimelineScene01");
  Check(player.LoadedSampleCount() == 0 && catalog.OpenAnimationSamples() == 0,
        "stopping all timelines releases every .effanim payload");

  // Verify script_version=2 rejects RigProfile, Variant, timeline_bar, and Timeline label.
  auto testReject = [&](const std::string& body, const std::string& label) {
    const auto badDir = tempRoot / ("bad_" + label);
    std::filesystem::create_directories(badDir / "assets");
    std::filesystem::copy_file(tempRoot / "assets/s1_girl.effanim", badDir / "assets/s1_girl.effanim",
                               std::filesystem::copy_options::overwrite_existing);
    std::filesystem::copy_file(tempRoot / "assets/s1.wav", badDir / "assets/s1.wav",
                               std::filesystem::copy_options::overwrite_existing);
    {
      std::ofstream f(badDir / "mod.ini", std::ios::binary);
      f.write(body.data(), std::streamsize(body.size()));
    }
    ExpectThrow([&] { EiemDemandAuthorResources::Catalog c(badDir); }, label);
  };
  testReject("[Mod]\nformat=3\nid=BadRP\ntype=logic\ncontrols=ini\nscript_version=2\n"
             "[RigProfileA]\nwhen=true\n", "rig_profile_v2");
  testReject("[Mod]\nformat=3\nid=BadTB\ntype=logic\ncontrols=ini\nscript_version=2\n"
             "[UIBar]\ntype=timeline_bar\n", "timeline_bar_v2");
  testReject("[Mod]\nformat=3\nid=BadVarRef\ntype=logic\ncontrols=ini\nscript_version=3\n"
             "[RigProfileGirl]\nwhen=true\n"
             "[ResourceA]\ntype=audio\npath=assets/s1.wav\n[AudioA]\nresource=ResourceA\nduration=1\n"
             "[VariantA]\nprofile.undeclared=AudioA\n", "variant_undeclared_profile");

  std::filesystem::remove_all(tempRoot, ec);
}

void TestContactIkAndOverlayMath() {
  using namespace EiemContactIk;
  auto quatDot = [](const Quat& a, const Quat& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
  };
  // 1. Reachable 2-bone arm IK: root=(0,0,0), mid=(0,0.5,0), end=(0,1.0,0) -> target=(0.6,0.6,0)
  const Vec3 rootPos{0.f, 0.f, 0.f};
  const Vec3 midPos{0.f, 0.5f, 0.f};
  const Vec3 endPos{0.f, 1.0f, 0.f};
  const Quat id{0.f, 0.f, 0.f, 1.f};
  const Vec3 target{0.6f, 0.6f, 0.f};
  const Vec3 pole{0.f, 0.5f, -1.f};
  const auto res = SolveTwoBoneIK(rootPos, midPos, endPos, id, id, id, target, 1.f, &pole, false, id);
  Check(res.valid, "2-bone IK valid");
  const Vec3 solvedMid = Add(rootPos, QuatRotate(res.rootWorldRot, Vec3{0.f, 0.5f, 0.f}));
  const Vec3 solvedEnd = Add(solvedMid, QuatRotate(res.midWorldRot, Vec3{0.f, 0.5f, 0.f}));
  Check(Length(Sub(solvedEnd, target)) < 1e-3f, "2-bone IK reaches target accurately");
  Check(std::abs(Length(Sub(solvedMid, rootPos)) - 0.5f) < 1e-4f, "upper bone length preserved");
  Check(std::abs(Length(Sub(solvedEnd, solvedMid)) - 0.5f) < 1e-4f, "lower bone length preserved");
  Check(solvedMid[2] < -0.05f, "elbow/mid bends toward -Z pole hint");

  // 2. Over-extended unreachable target clamps cleanly without NaN.
  const Vec3 farTarget{5.f, 0.f, 0.f};
  const auto farRes = SolveTwoBoneIK(rootPos, midPos, endPos, id, id, id, farTarget, 1.f, &pole, true, YawQuat(90.f));
  Check(farRes.valid, "unreachable IK clamps cleanly");
  const Vec3 farMid = Add(rootPos, QuatRotate(farRes.rootWorldRot, Vec3{0.f, 0.5f, 0.f}));
  const Vec3 farEnd = Add(farMid, QuatRotate(farRes.midWorldRot, Vec3{0.f, 0.5f, 0.f}));
  Check(farEnd[0] > 0.99f && farEnd[0] <= 1.001f && std::isfinite(farEnd[0]), "unreachable IK stretches to max length");
  Check(std::abs(quatDot(farRes.endWorldRot, YawQuat(90.f))) > 0.999f, "matchRotation aligns effector orientation");

  // 3. Partial weight=0.5 blends smoothly between FK and IK.
  const auto halfRes = SolveTwoBoneIK(rootPos, midPos, endPos, id, id, id, target, 0.5f, &pole, false, id);
  Check(halfRes.valid && std::abs(quatDot(halfRes.rootWorldRot, id)) < 0.999f &&
        std::abs(quatDot(halfRes.rootWorldRot, res.rootWorldRot)) < 0.999f, "partial IK weight blends");

  // 4. Stage 4 ComposeOverlay Override & Additive modes.
  EiemAuthorBoneAnimation::TransformSample base{0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f};
  EiemAuthorBoneAnimation::TransformSample rest{0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f};
  const auto qYaw = YawQuat(60.f);
  EiemAuthorBoneAnimation::TransformSample ov{0.f, 2.f, 0.f, qYaw[0], qYaw[1], qYaw[2], qYaw[3], 1.f, 1.f, 1.f};
  const auto blendedOverride = ComposeOverlay(base, ov, BlendMode::Override, 0.5f, &rest);
  Check(Near(blendedOverride[1], 1.5, 1e-4), "override overlay blends position at weight 0.5");
  const auto q30 = YawQuat(30.f);
  Check(std::abs(quatDot({blendedOverride[3], blendedOverride[4], blendedOverride[5], blendedOverride[6]}, q30)) > 0.999f,
        "override overlay slerps rotation to 30 deg at weight 0.5");

  const auto blendedAdd = ComposeOverlay(base, ov, BlendMode::Additive, 0.5f, &rest);
  Check(Near(blendedAdd[1], 2.0, 1e-4), "additive overlay adds 0.5 * (ov - rest) to base position");
  Check(std::abs(quatDot({blendedAdd[3], blendedAdd[4], blendedAdd[5], blendedAdd[6]}, q30)) > 0.999f,
        "additive overlay composes delta rotation");
}

void TestStageConditionAndRules() {
  using namespace EiemStageCondition;
  const std::set<std::string> validSlots{"ActorSlotA", "ActorSlotB"};
  auto cond = Parse(
      "ActorSlotA.profile == \"Loli\" && ActorSlotB.profile == \"Male\" && "
      "ActorSlotA.height < 1.38 && abs(ActorSlotB.height - ActorSlotA.height) > 0.35 && ActorSlotA.active",
      validSlots);
  StageState st;
  EiemRigProfile::Metrics mA; mA.height = 1.24; mA.code = "chr_0010_loli"; mA.valid = true;
  EiemRigProfile::Metrics mB; mB.height = 1.82; mB.authorId = "Male"; mB.valid = true;
  st["ActorSlotA"] = {"Loli", mA, true};
  st["ActorSlotB"] = {"Male", mB, true};
  Check(cond->Evaluate(st), "StageCondition true for Loli + Male");
  st["ActorSlotA"].profile = "Lady";
  st["ActorSlotA"].metrics.height = 1.63;
  Check(!cond->Evaluate(st), "StageCondition false for Lady + Male");
  ExpectThrow([&] { Parse("ActorSlotMissing.profile == \"Loli\"", validSlots); }, "undeclared slot rejected");
  ExpectThrow([&] { Parse("ActorSlotA.unknown_prop > 0", validSlots); }, "unknown slot property rejected");
}

void TestStage345MultiActorLazyAndPrefabs() {
  const auto tempRoot = std::filesystem::temp_directory_path() / "eff_stage345_smoke_mod";
  std::error_code ec;
  std::filesystem::remove_all(tempRoot, ec);
  std::filesystem::create_directories(tempRoot / "assets");

  auto writeScalarAnim = [&](const std::string& relPath, float startVal, float endVal) {
    std::vector<float> curve = {startVal, (startVal + endVal) * 0.5f, endVal};
    auto encoded = EncodeAnimationSamplesV1({curve}, {});
    std::ofstream f(tempRoot / relPath, std::ios::binary);
    f.write(reinterpret_cast<const char*>(encoded.data()), std::streamsize(encoded.size()));
  };
  auto writeCamAnim = [&](const std::string& relPath, float fov) {
    std::vector<std::array<float, 10>> tr = {
        {0.f, 1.3f, 2.5f, 0.f, 1.f, 0.f, 0.f, 1.f, 1.f, 1.f},
        {0.f, 1.3f, 2.5f, 0.f, 1.f, 0.f, 0.f, 1.f, 1.f, 1.f},
        {0.f, 1.3f, 2.5f, 0.f, 1.f, 0.f, 0.f, 1.f, 1.f, 1.f},
    };
    std::vector<float> fovs = {fov, fov, fov};
    auto encoded = EncodeAnimationSamplesV1({fovs}, {tr});
    std::ofstream f(tempRoot / relPath, std::ios::binary);
    f.write(reinterpret_cast<const char*>(encoded.data()), std::streamsize(encoded.size()));
  };
  auto writeWav = [&](const std::string& relPath) {
    auto wav = MakeWav(48000, 2, 16, false, 48000);
    std::ofstream f(tempRoot / relPath, std::ios::binary);
    f.write(reinterpret_cast<const char*>(wav.data()), std::streamsize(wav.size()));
  };

  writeScalarAnim("assets/a_girl.effanim", 0.80f, 0.90f);
  writeScalarAnim("assets/a_loli.effanim", 0.65f, 0.75f);
  writeScalarAnim("assets/a_lady.effanim", 0.92f, 1.00f);
  writeScalarAnim("assets/a_male.effanim", 0.95f, 1.00f);
  writeScalarAnim("assets/b_girl.effanim", 0.20f, 0.30f);
  writeScalarAnim("assets/b_loli.effanim", 0.15f, 0.25f);
  writeScalarAnim("assets/b_lady.effanim", 0.35f, 0.45f);
  writeScalarAnim("assets/b_male.effanim", 0.40f, 0.50f);
  writeScalarAnim("assets/overlay_lift.effanim", 0.10f, 0.20f);
  writeCamAnim("assets/cam_duet.effanim", 42.0f);
  writeScalarAnim("assets/contact_w.effanim", 0.0f, 1.0f);
  writeWav("assets/duet.wav");
  {
    std::vector<unsigned char> bundle(64, 0x55);
    std::ofstream f(tempRoot / "assets/male.ab", std::ios::binary);
    f.write(reinterpret_cast<const char*>(bundle.data()), std::streamsize(bundle.size()));
  }

  const std::string ini =
      "[Mod]\nformat=3\nid=Stage345Demo\ntype=logic\ncontrols=ini\nscript_version=3\n\n"
      "[RigProfileMale]\nwhen=actor.author_id == \"Male\" || actor.height >= 1.72\npriority=30\n"
      "[RigProfileLoli]\nwhen=actor.height > 0 && actor.height < 1.38\npriority=20\n"
      "[RigProfileLady]\nwhen=actor.height >= 1.58\npriority=20\n"
      "[RigProfileGirl]\nwhen=true\npriority=10\n\n"
      "[ResourceActorMale]\ntype=actor-prefab\npath=assets/male.ab\n"
      "[ResourceAGirl]\ntype=animation-samples\npath=assets/a_girl.effanim\n"
      "[ResourceALoli]\ntype=animation-samples\npath=assets/a_loli.effanim\n"
      "[ResourceALady]\ntype=animation-samples\npath=assets/a_lady.effanim\n"
      "[ResourceAMale]\ntype=animation-samples\npath=assets/a_male.effanim\n"
      "[ResourceBGirl]\ntype=animation-samples\npath=assets/b_girl.effanim\n"
      "[ResourceBLoli]\ntype=animation-samples\npath=assets/b_loli.effanim\n"
      "[ResourceBLady]\ntype=animation-samples\npath=assets/b_lady.effanim\n"
      "[ResourceBMale]\ntype=animation-samples\npath=assets/b_male.effanim\n"
      "[ResourceOverlayLift]\ntype=animation-samples\npath=assets/overlay_lift.effanim\n"
      "[ResourceCamDuet]\ntype=animation-samples\npath=assets/cam_duet.effanim\n"
      "[ResourceContactW]\ntype=animation-samples\npath=assets/contact_w.effanim\n"
      "[ResourceAudioDuet]\ntype=audio\npath=assets/duet.wav\n\n"
      "[Constants]\n"
      "persist $slot_a_v=0\npersist $slot_b_v=0\npersist $ov_v=0\npersist $hand_contact_w=0\n"
      "persist $sp_ag=1\npersist $sp_al=1\npersist $sp_ad=1\npersist $sp_am=1\n"
      "persist $sp_bg=1\npersist $sp_bl=1\npersist $sp_bd=1\npersist $sp_bm=1\n"
      "persist $sp_ov=1\npersist $sp_cam=1\npersist $sp_cw=1\n\n"
      "[ParameterSlotAV]\nvariable=$slot_a_v\ntype=float\ndefault=0\nmin=0\nmax=1\n"
      "[ParameterSlotBV]\nvariable=$slot_b_v\ntype=float\ndefault=0\nmin=0\nmax=1\n"
      "[ParameterOvV]\nvariable=$ov_v\ntype=float\ndefault=0\nmin=0\nmax=1\n"
      "[ParameterContactW]\nvariable=$hand_contact_w\ntype=float\ndefault=0\nmin=0\nmax=1\n\n"
      "[ActorPrefabMale]\nlabel=Custom Male\nbundle=ResourceActorMale\nasset=MaleRig\n\n"
      "[ActorSlotA]\nlabel=Lead Operator\ndefault=game:chr_0005_chen\nallow_squad=true\nallow_game=true\nallow_author=Male\n"
      "game_prefab.chen=assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0005_chen_postmodel.prefab\n"
      "[ActorSlotB]\nlabel=Partner\ndefault=author:Male\nallow_squad=true\nallow_game=true\nallow_author=Male\noffset=0,0,0.9\nyaw=180\n\n"
      "[StageMain]\nlabel=Duet Stage\nanchor=latched\nslots=ActorSlotA,ActorSlotB\n\n"
      "[AnimationAGirl]\nduration=4.0\nspeed_variable=$sp_ag\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceAGirl\ntrack.0=$slot_a_v\n"
      "[AnimationALoli]\nduration=4.0\nspeed_variable=$sp_al\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceALoli\ntrack.0=$slot_a_v\n"
      "[AnimationALady]\nduration=4.0\nspeed_variable=$sp_ad\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceALady\ntrack.0=$slot_a_v\n"
      "[AnimationAMale]\nduration=4.0\nspeed_variable=$sp_am\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceAMale\ntrack.0=$slot_a_v\n"
      "[AnimationBGirl]\nduration=4.0\nspeed_variable=$sp_bg\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceBGirl\ntrack.0=$slot_b_v\n"
      "[AnimationBLoli]\nduration=4.0\nspeed_variable=$sp_bl\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceBLoli\ntrack.0=$slot_b_v\n"
      "[AnimationBLady]\nduration=4.0\nspeed_variable=$sp_bd\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceBLady\ntrack.0=$slot_b_v\n"
      "[AnimationBMale]\nduration=4.0\nspeed_variable=$sp_bm\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceBMale\ntrack.0=$slot_b_v\n"
      "[AnimationOverlayLift]\nduration=4.0\nspeed_variable=$sp_ov\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceOverlayLift\ntrack.0=$ov_v\n"
      "[AnimationCamDuet]\nduration=4.0\nspeed_variable=$sp_cam\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceCamDuet\ncamera.transform=0\ncamera.fov=0\ncamera.space=ActorSlotA\ncamera.height_ref=1.55\n"
      "[AnimationContactW]\nduration=4.0\nspeed_variable=$sp_cw\nspeed=1\nloop=0\nautoplay=0\nsamples=ResourceContactW\ntrack.0=$hand_contact_w\n"
      "[AudioDuet]\nresource=ResourceAudioDuet\nduration=4.0\n\n"
      "[VariantDuetA]\ndefault=AGirl\nprofile.loli=ALoli\nprofile.lady=ALady\nprofile.male=AMale\n"
      "[VariantDuetB]\ndefault=BGirl\nprofile.loli=BLoli\nprofile.lady=BLady\nprofile.male=BMale\n\n"
      "[TimelineDuet]\nlabel=Duet Dance\nstage=StageMain\nslot.ActorSlotA=VariantDuetA\nslot.ActorSlotB=VariantDuetB\n"
      "clips=CamDuet,ContactW,AudioDuet\nmaster=AudioDuet\nloop=0\n"
      "[TimelineUnison]\nlabel=Unison Dance\nstage=StageMain\nslot.ActorSlotA=VariantDuetA\nslot.ActorSlotB=VariantDuetA\n"
      "clips=AudioDuet\nmaster=AudioDuet\nloop=0\n\n"
      "[StageRuleLoliMale]\nwhen=ActorSlotA.profile == \"Loli\" && ActorSlotB.profile == \"Male\"\n"
      "slot=ActorSlotA\noffset=0,0,-0.12\nyaw=5\noverlay=OverlayLift\nblend=additive\nweight=0.8\npriority=20\n\n"
      "[ContactHoldHand]\nsource_slot=ActorSlotA\neffector=Bip001_R_Hand\ntarget_slot=ActorSlotB\ntarget_bone=Bip001_L_Hand\n"
      "offset=0,0.02,0\npole_offset=0.2,-0.3,-0.2\nweight=$hand_contact_w\nwhen=ActorSlotA.active && ActorSlotB.active\n"
      "match_rotation=true\npriority=10\n\n"
      "[ActionStopStage]\nlabel=Stop Stage\npublic=true\ncode=stop StageMain\n\n"
      "[UIRoot]\ntype=group\nlabel=Multi-Actor Stage\nexpanded=true\n"
      "[UIPickA]\nparent=UIRoot\ntype=actor_picker\nlabel=Lead\nslot=ActorSlotA\norder=1\n"
      "[UIPickB]\nparent=UIRoot\ntype=actor_picker\nlabel=Partner\nslot=ActorSlotB\norder=2\n"
      "[UIStageBar]\nparent=UIRoot\ntype=timeline_bar\nstage=StageMain\nshow_profile=true\nshow_speed=true\norder=3\n";
  {
    std::ofstream f(tempRoot / "mod.ini", std::ios::binary);
    f.write(ini.data(), std::streamsize(ini.size()));
  }

  EiemDemandAuthorResources::Catalog catalog(tempRoot);
  Check(catalog.OpenAnimationSamples() == 0, "Stage345: zero .effanim loaded at startup");

  EiemDirectory::Package pkg;
  pkg.id = catalog.Directory().mod;
  pkg.root = tempRoot;
  pkg.defaults = catalog.Directory().runtime.defaults;
  pkg.program = catalog.Directory().runtime.program;
  pkg.shapeAnimations = catalog.Directory().runtime.animations;

  Check(pkg.program->actorPrefabs.size() == 1 && pkg.program->actorPrefabs.count("ActorPrefabMale"), "ActorPrefabMale parsed");
  Check(pkg.program->actorSlots.size() == 2 && pkg.program->actorSlots.at("ActorSlotA").allowGame, "ActorSlots parsed with allow_game=true");
  Check(pkg.program->actorSlots.at("ActorSlotA").defaultSource == "game:chr_0005_chen", "off-squad game:<char_id> default parsed");
  Check(pkg.program->stages.size() == 1 && pkg.program->stages.at("StageMain").slots.size() == 2, "StageMain parsed");
  Check(pkg.program->stageRules.size() == 1 && pkg.program->stageRules[0].blend == EiemContactIk::BlendMode::Additive, "StageRule parsed");
  Check(pkg.program->contacts.size() == 1 && pkg.program->contacts[0].matchRotation, "Contact IK rule parsed");
  Check(pkg.program->ui.at("UIPickA").type == "actor_picker" && pkg.program->ui.at("UIPickA").slot == "ActorSlotA", "actor_picker UI parsed");
  Check(pkg.program->ui.at("UIStageBar").stage == "StageMain", "timeline_bar stage= parsed");
  Check(pkg.shapeAnimations.at("CamDuet").camera && pkg.shapeAnimations.at("CamDuet").camera->space == "ActorSlotA", "camera.space=ActorSlotA parsed");

  EiemShapeAnimation::Player player;
  player.Prepare(pkg);
  player.SetSlotProfile(pkg, "ActorSlotA", "Loli");
  player.SetSlotProfile(pkg, "ActorSlotB", "Male");
  player.PlayTimeline(pkg, "TimelineDuet");

  Check(player.ActiveStageTimeline(pkg, "StageMain") == "TimelineDuet", "TimelineDuet active on StageMain");
  Check(player.slotActiveClips.at("ActorSlotA") == "ALoli", "SlotA resolved to ALoli");
  Check(player.slotActiveClips.at("ActorSlotB") == "BMale", "SlotB resolved to BMale");
  Check(player.clips.at("ALoli").playing && player.clips.at("BMale").playing, "both actors play concurrently");
  Check(!player.clips.at("AGirl").playing && !player.clips.at("ALady").playing &&
        !player.clips.at("BGirl").playing && !player.clips.at("BLoli").playing, "unselected variants never play");
  Check(player.LoadedSampleCount() == 4 && catalog.OpenAnimationSamples() == 4,
        "only active ALoli + BMale + CamDuet + ContactW opened (4 of 11)");

  // Advance to midpoint t=2.0s: ContactW drives $hand_contact_w -> 0.5!
  player.Advance(pkg, pkg.defaults, 2.0);
  Check(Near(player.output.at("$hand_contact_w"), 0.5, 1e-3), "Contact IK weight curve sampled from .effanim");

  // Lazy overlay lease open + prune!
  Check(player.OverlaySamples(pkg.shapeAnimations.at("OverlayLift")) != nullptr, "OverlaySamples loads lazily");
  Check(catalog.OpenAnimationSamples() == 5, "overlay lease opened");
  player.PruneOverlayLeases({});
  Check(catalog.OpenAnimationSamples() == 4, "unused overlay lease released on prune");

  // Single-slot hot-swap: swap ActorSlotA from Loli -> Lady mid-playback!
  const uint64_t slotBAct = player.clips.at("BMale").activation;
  const uint64_t audioAct = player.clips.at("AudioDuet").activation;
  Check(player.SetSlotProfile(pkg, "ActorSlotA", "Lady"), "SlotA hot-swapped to Lady");
  Check(player.slotActiveClips.at("ActorSlotA") == "ALady" && player.clips.at("ALady").playing && !player.clips.at("ALoli").playing,
        "SlotA now playing ALady");
  Check(player.clips.at("BMale").playing && player.clips.at("BMale").activation == slotBAct,
        "SlotB uninterrupted during SlotA swap");
  Check(player.clips.at("AudioDuet").playing && player.clips.at("AudioDuet").activation == audioAct,
        "AudioDuet uninterrupted during SlotA swap");
  Check(Near(player.TimelinePosition("TimelineDuet").first, 2.0, 1e-3), "TimelineDuet kept exact timestamp");
  Check(player.LoadedSampleCount() == 4 && catalog.OpenAnimationSamples() == 4, "old ALoli freed, ALady opened");

  // Unison shared .effanim deduplication across two slots with the same profile!
  player.SetSlotProfile(pkg, "ActorSlotB", "Lady");
  player.PlayTimeline(pkg, "TimelineUnison");
  Check(player.slotActiveClips.at("ActorSlotA") == "ALady" && player.slotActiveClips.at("ActorSlotB") == "ALady",
        "both slots share ALady in TimelineUnison");
  Check(player.LoadedSampleCount() == 1 && catalog.OpenAnimationSamples() == 1,
        "shared unison .effanim deduplicated to 1 open sample");

  // Execute ActionStopStage -> stop StageMain -> releases every .effanim!
  auto execStop = EiemControlProgram::Execute(*pkg.program, "ActionStopStage", pkg.defaults, 0.0);
  Check(execStop.commands.size() == 1 && execStop.commands[0].first == EiemControlProgram::Instruction::Stop &&
        execStop.commands[0].second == "StageMain", "ActionStopStage emits stop StageMain");
  player.StopStage(pkg, "StageMain");
  Check(player.ActiveStageTimeline(pkg, "StageMain").empty(), "StageMain stopped");
  Check(player.LoadedSampleCount() == 0 && catalog.OpenAnimationSamples() == 0, "StopStage released all .effanim leases");

  // Verify script_version=3 generic Stage placement/gizmo fields & Action primitives!
  {
    const auto gDir = tempRoot / "generic_gizmo_actions";
    std::filesystem::create_directories(gDir / "assets");
    writeScalarAnim("generic_gizmo_actions/assets/clip.effanim", 0.f, 1.f);
    const std::string gIni =
        "[Mod]\nformat=3\nid=GenericGizmoTest\ntype=logic\ncontrols=ini\nscript_version=3\n"
        "[Constants]\npersist $s=1\npersist $v=0\n"
        "[ParameterV]\nvariable=$v\ntype=float\ndefault=0\nmin=0\nmax=1\n"
        "[ResourceS]\ntype=animation-samples\npath=assets/clip.effanim\n"
        "[AnimationSolo]\nduration=4.0\nspeed_variable=$s\nspeed=1\nloop=1\nautoplay=0\nsamples=ResourceS\ntrack.0=$v\n"
        "[ActorSlotSolo]\nlabel=Lead\ndefault=game:chr_0003_endminf\n"
        "[StageAuto]\nmode=free\nslots=ActorSlotSolo\ngizmo=true\ngizmo_axes=true\nauto_gizmo=auto\nplacement_preview=auto\nground_snap=true\n"
        "[StagePreview]\nmode=free\nslots=ActorSlotSolo\ngizmo=true\ngizmo_axes=true\nauto_gizmo=true\nplacement_preview=true\n"
        "[StageNoAxes]\nmode=free\nslots=ActorSlotSolo\ngizmo=true\ngizmo_axes=false\nauto_gizmo=true\nplacement_preview=false\n"
        "[ActorPoolTest]\nscope=global\nprefer=game:chr_0003_endminf,game:chr_0016_laevat\nexclude=endminm,chr_0002\npriority=10\n"
        "[TimelineSolo]\nstage=StageAuto\nslot.ActorSlotSolo=Solo\nloop=1\n"
        "[ContactChestTest]\nsource_slot=ActorSlotSolo\neffector=Bip001_R_Hand\ntarget_slot=ActorSlotSolo\ntarget_anchor=chest\ntimelines=TimelineSolo\nstages=StageAuto\n"
        "[ActionPlace]\ncode=place TimelineSolo\n"
        "[ActionGizmo]\ncode=gizmo StageAuto\n"
        "[ActionConfirm]\ncode=confirm_placement StageAuto\n"
        "[ActionSnap]\ncode=snap_ground StageAuto\n"
        "[RuleActiveConfirm]\non=key.press(END)\ndo=confirm_placement active\n"
        "[RuleActiveToggle]\non=key.press(HOME)\ndo=toggle_play active\n"
        "[RuleActivePrev]\non=key.press(PAGEUP)\ndo=prev_action active\n"
        "[RuleActiveNext]\non=key.press(PAGEDOWN)\ndo=next_action active\n";
    {
      std::ofstream f(gDir / "mod.ini", std::ios::binary);
      f.write(gIni.data(), std::streamsize(gIni.size()));
    }
    EiemDemandAuthorResources::Catalog gCat(gDir);
    Check(gCat.Directory().runtime.program != nullptr, "generic gizmo INI compiled");
    const auto& gp = *gCat.Directory().runtime.program;
    const auto& stAuto = gp.stages.at("StageAuto");
    Check(stAuto.gizmo && stAuto.gizmoAxes && stAuto.groundSnap, "StageAuto gizmo/axes/ground_snap parsed");
    Check(stAuto.EffectiveAutoGizmo(false) && !stAuto.EffectivePlacementPreview(false),
          "StageAuto auto_gizmo defaults true and placement_preview defaults false (play immediately) in Free mode");
    Check(!stAuto.EffectiveAutoGizmo(true) && !stAuto.EffectivePlacementPreview(true),
          "StageAuto auto_gizmo & placement_preview default false in Replace mode");
    const auto& stPrev = gp.stages.at("StagePreview");
    Check(stPrev.EffectiveAutoGizmo(false) && stPrev.EffectivePlacementPreview(false),
          "StagePreview explicit placement_preview=true respected");
    const auto& stNoAxes = gp.stages.at("StageNoAxes");
    Check(!stNoAxes.gizmoAxes && stNoAxes.EffectiveAutoGizmo(false) && !stNoAxes.EffectivePlacementPreview(false),
          "StageNoAxes explicit gizmo_axes=false / placement_preview=false respected");
    Check(gp.actorPools.size() == 1 && gp.actorPools[0].global &&
          gp.actorPools[0].prefer.size() == 2 && gp.actorPools[0].exclude.size() == 2,
          "ActorPoolTest parsed global prefer & exclude");
    Check(gp.contacts.size() == 1 &&
          gp.contacts[0].targetAnchor == EiemControlProgram::Program::ContactRule::AnchorKind::Chest &&
          gp.contacts[0].timelines.count("TimelineSolo") == 1 &&
          gp.contacts[0].stages.count("StageAuto") == 1,
          "ContactChestTest parsed chest anchor + timelines/stages scope");
    const auto& gd = gCat.Directory().runtime.defaults;
    auto ePlace = EiemControlProgram::Execute(gp, "ActionPlace", gd, 0.0);
    auto eGizmo = EiemControlProgram::Execute(gp, "ActionGizmo", gd, 0.0);
    auto eConf = EiemControlProgram::Execute(gp, "ActionConfirm", gd, 0.0);
    auto eSnap = EiemControlProgram::Execute(gp, "ActionSnap", gd, 0.0);
    auto eActConf = EiemControlProgram::Execute(gp, "RuleActiveConfirm", gd, 0.0);
    auto eActTog = EiemControlProgram::Execute(gp, "RuleActiveToggle", gd, 0.0);
    auto eActPrev = EiemControlProgram::Execute(gp, "RuleActivePrev", gd, 0.0);
    auto eActNext = EiemControlProgram::Execute(gp, "RuleActiveNext", gd, 0.0);
    Check(ePlace.commands.size() == 1 && ePlace.commands[0].first == EiemControlProgram::Instruction::Place && ePlace.commands[0].second == "TimelineSolo",
          "ActionPlace emits Place TimelineSolo");
    Check(eGizmo.commands.size() == 1 && eGizmo.commands[0].first == EiemControlProgram::Instruction::Gizmo && eGizmo.commands[0].second == "StageAuto",
          "ActionGizmo emits Gizmo StageAuto");
    Check(eConf.commands.size() == 1 && eConf.commands[0].first == EiemControlProgram::Instruction::ConfirmPlacement && eConf.commands[0].second == "StageAuto",
          "ActionConfirm emits ConfirmPlacement StageAuto");
    Check(eSnap.commands.size() == 1 && eSnap.commands[0].first == EiemControlProgram::Instruction::SnapGround && eSnap.commands[0].second == "StageAuto",
          "ActionSnap emits SnapGround StageAuto");
    Check(eActConf.commands.size() == 1 && eActConf.commands[0].first == EiemControlProgram::Instruction::ConfirmPlacement && eActConf.commands[0].second == "active",
          "RuleActiveConfirm emits ConfirmPlacement active");
    Check(eActTog.commands.size() == 1 && eActTog.commands[0].first == EiemControlProgram::Instruction::TogglePlay && eActTog.commands[0].second == "active",
          "RuleActiveToggle emits TogglePlay active");
    Check(eActPrev.commands.size() == 1 && eActPrev.commands[0].first == EiemControlProgram::Instruction::PrevAction && eActPrev.commands[0].second == "active",
          "RuleActivePrev emits PrevAction active");
    Check(eActNext.commands.size() == 1 && eActNext.commands[0].first == EiemControlProgram::Instruction::NextAction && eActNext.commands[0].second == "active",
          "RuleActiveNext emits NextAction active");
  }

  // Verify script_version=2 rejects Stage 3/4/5 sections and actor-prefab.
  auto testReject = [&](const std::string& body, const std::string& label) {
    const auto badDir = tempRoot / ("bad_" + label);
    std::filesystem::create_directories(badDir / "assets");
    std::filesystem::copy_file(tempRoot / "assets/male.ab", badDir / "assets/male.ab",
                               std::filesystem::copy_options::overwrite_existing);
    {
      std::ofstream f(badDir / "mod.ini", std::ios::binary);
      f.write(body.data(), std::streamsize(body.size()));
    }
    ExpectThrow([&] { EiemDemandAuthorResources::Catalog c(badDir); }, label);
  };
  testReject("[Mod]\nformat=3\nid=BadStage\ntype=logic\ncontrols=ini\nscript_version=2\n"
             "[ActorSlotA]\ndefault=squad:0\n", "actor_slot_v2");
  testReject("[Mod]\nformat=3\nid=BadPrefab\ntype=logic\ncontrols=ini\nscript_version=2\n"
             "[ResourceM]\ntype=actor-prefab\npath=assets/male.ab\n", "actor_prefab_v2");

  std::filesystem::remove_all(tempRoot, ec);
}

void TestGenericChainPoseAndStandaloneIni() {
  // 1. Validate real standalone EFF-Functions/Skirt-Auxiliary and EFF-Functions/MMD-Core INIs.
  const std::filesystem::path effFuncsRoot = std::filesystem::path("examples") / "EFF-Functions";
  if (std::filesystem::exists(effFuncsRoot / "Skirt-Auxiliary" / "mod.ini")) {
    EiemDemandAuthorResources::Catalog skirtCat(effFuncsRoot / "Skirt-Auxiliary");
    const auto& prog = *skirtCat.Directory().runtime.program;
    Check(prog.colliders.size() == 13, "Skirt-Auxiliary declares 13 body [Collider*] sections in INI");
    Check(prog.chainDrivers.size() == 2 && prog.chainDrivers.count("ChainDriverLegs") &&
              prog.chainDrivers.count("ChainDriverArms"),
          "Skirt-Auxiliary declares 2 [ChainDriver*] sections in INI");
    Check(prog.globalBonePoses.size() == 5, "Skirt-Auxiliary defines 5 global chain_pose rules");
    const auto& rule = prog.globalBonePoses.front();
    Check(rule.chainPose.has_value(), "Skirt-Auxiliary primary rule parsed do=solve chain_pose");
    const auto& cp = *rule.chainPose;
    Check(cp.driverIds.size() == 1 && cp.driverIds[0] == "ChainDriverLegs" && cp.colliderIds.size() == 8 && cp.groundEnabled,
          "Skirt-Auxiliary primary rule references INI-declared driver & collider groups");
    Check(prog.parameters.count("$skirt_follow_ratio") && prog.parameters.count("$skirt_lead_in") &&
              prog.parameters.count("$skirt_clearance_shift") && prog.parameters.count("$skirt_ring_coupling"),
          "Skirt-Auxiliary exposes driver tuning parameters in INI");
    for (const char* good : {"l_skirta_01_jnt", "clotch_qunzi_a_01_jnt_l", "clothes_skirt_l_a_01_jnt",
                             "dress_base_front_a_01_jnt", "bl_skirt_01", "starlit_skirt_l_a_01",
                             "qunbai02_01_l_a_01_jnt_ctrl", "yibai02_01_a_01", "eff_kilt_front_outer_aim"}) {
      Check(rule.MatchesTarget(std::string("bip001_pelvis/") + good, good), std::string("should match skirt bone: ") + good);
    }
    for (const char* bad : {"dress_sleeve_l_01", "skirt_collider_01", "dress_collar_01", "hair_skirt_01",
                            "dress_ribbon_01", "skirt_breast_l", "magica_skirt_proxy"}) {
      Check(!rule.MatchesTarget(std::string("bip001_spine/") + bad, bad), std::string("should exclude non-skirt bone: ") + bad);
    }
  }
  if (std::filesystem::exists(effFuncsRoot / "MMD-Core" / "mod.ini")) {
    EiemDemandAuthorResources::Catalog mmdCat(effFuncsRoot / "MMD-Core");
    const auto& prog = *mmdCat.Directory().runtime.program;
    Check(prog.globalBonePoses.empty(), "MMD-Core no longer owns skirt rules after split");
    Check(prog.stages.count("StageSolo") && prog.stages.count("StageQuartet") && prog.stages.count("StageSeptet"),
          "MMD-Core exposes 1..7 actor reusable stages");
    Check(prog.stages.at("StageSeptet").slots.size() == 7, "StageSeptet has 7 actor slots");
  }

  // 2. Verify generic singularity-free directional lift driver invariants (EiemChainPose).
  using namespace EiemChainPose;
  DriverConfig cfg;
  cfg.gainScale = 1.f;
  cfg.maxAngleRatio = 1.f;
  cfg.leadInRampDeg = 16.f;
  cfg.useDirectionalLift = true;
  cfg.ringCoupled = true;

  auto makeBind = [&](Vec3 outward, float frontness, float rightness) {
    ChainDriverBinding b;
    b.outwardFrame = NormalizeVec(outward);
    b.hingeParentLocal = NormalizeVec(Cross(Vec3{0.f, -1.f, 0.f}, b.outwardFrame));
    b.outwardParentLocal = b.outwardFrame;
    b.upParentLocal = {0.f, 1.f, 0.f};
    b.frontness = frontness;
    b.rightness = rightness;
    b.wL = std::clamp(1.0f - (std::max)(0.f, rightness) * 1.6f, 0.f, 1.f);
    b.wR = std::clamp(1.0f - (std::max)(0.f, -rightness) * 1.6f, 0.f, 1.f);
    b.eligible = true;
    return b;
  };
  const auto frontBind = makeBind({0.f, 0.f, 1.f}, 1.f, 0.f);
  const auto backBind = makeBind({0.f, 0.f, -1.f}, -1.f, 0.f);
  const auto sideBind = makeBind({-1.f, 0.f, 0.f}, 0.f, -1.f);

  ChainParams p;
  p.driverWeight = 1.12f;
  p.leadInDeg = 8.f;
  p.maxAngleDeg = 88.f;

  DriverFrame restFrame;
  restFrame.active = true;
  restFrame.cfg = cfg;
  Check(ComputeDriverLiftRad(frontBind, restFrame, p) == 0.f, "standing rest produces exact 0-deg lift");

  DriverFrame squatFrame = restFrame;
  squatFrame.curDirL = {0.f, 0.f, 1.f};
  const float frontSquat = ComputeDriverLiftRad(frontBind, squatFrame, p);
  Check(frontSquat > 74.f * (kPi / 180.f) && frontSquat < 88.f * (kPi / 180.f),
        "90-deg horizontal lift stays inside C1 soft-knee below 88 deg");
  Check(ComputeDriverLiftRad(backBind, squatFrame, p) == 0.f, "opposite side stays 0 on forward lift");
  DriverFrame wobblePlus = squatFrame;
  wobblePlus.curDirL = NormalizeVec({+0.002f, +0.001f, 1.f});
  DriverFrame wobbleMinus = squatFrame;
  wobbleMinus.curDirL = NormalizeVec({-0.002f, -0.001f, 1.f});
  const float sidePlus = ComputeDriverLiftRad(sideBind, wobblePlus, p);
  const float sideMinus = ComputeDriverLiftRad(sideBind, wobbleMinus, p);
  Check(sidePlus < 0.05f && sideMinus < 0.05f && std::fabs(sidePlus - sideMinus) < 0.05f,
        "side panel has ZERO atan2(0,0) flip near horizontal 90-deg lift");

  // 3. Verify Animation dynamic parent_bone outside-parent schedule parsing & segment-clamped sampling.
  {
    const auto tempRoot = std::filesystem::temp_directory_path() / "eff_parent_bone_smoke_mod";
    std::error_code ec;
    std::filesystem::remove_all(tempRoot, ec);
    std::filesystem::create_directories(tempRoot / "assets");
    // 5 samples at t=0, 1, 2, 3, 4s: segment 0 [0..1] at x=10, segment 1 [2..3] at x=20, segment 2 [4..4] at x=30
    std::vector<std::array<float, 10>> tr = {
        {10.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
        {10.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
        {20.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
        {20.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
        {30.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f},
    };
    auto encoded = EncodeAnimationSamplesV1({}, {tr});
    {
      std::ofstream f(tempRoot / "assets/fan.effanim", std::ios::binary);
      f.write(reinterpret_cast<const char*>(encoded.data()), std::streamsize(encoded.size()));
    }
    const std::string ini =
        "[Mod]\nformat=3\nid=ParentBoneDemo\ntype=logic\ncontrols=ini\nscript_version=3\n\n"
        "[Constants]\npersist $sp_fan=1\n\n"
        "[SkeletonRigFan]\ntype=skeleton\npath=assets/fan.effres\n"
        "[ResourceFan]\ntype=animation-samples\npath=assets/fan.effanim\n\n"
        "[AnimationFan]\nduration=4.0\nspeed_variable=$sp_fan\nspeed=1\nloop=0\nautoplay=0\n"
        "parent_bone.0=0:Bip001_R_Hand\nparent_bone.1=2.0:Bip001_L_Hand\nparent_bone.2=4.0:\n"
        "samples=ResourceFan\nbone.0.skeleton=RigFan\nbone.0.path=FanRoot\n";
    {
      std::ofstream f(tempRoot / "mod.ini", std::ios::binary);
      f.write(ini.data(), std::streamsize(ini.size()));
    }
    EiemDemandAuthorResources::Catalog catalog(tempRoot);
    const auto& clip = catalog.Directory().runtime.animations.at("Fan");
    Check(clip.parentBoneSchedule.size() == 3 &&
          clip.parentBoneSchedule[0].bone == "Bip001_R_Hand" &&
          clip.parentBoneSchedule[1].bone == "Bip001_L_Hand" &&
          clip.parentBoneSchedule[2].bone.empty(),
          "parent_bone schedule parsed cleanly");
    std::string activeBone;
    size_t minIdx = 0, maxIdx = 0;
    // Right before switch (t=1.5s, phase=1.5/4): MUST stay in R_Hand [0..1] and sample x=10 (NOT 15!)
    Check(clip.ResolveParentBoneSegment(1.5, tr.size(), activeBone, minIdx, maxIdx) &&
          activeBone == "Bip001_R_Hand" && minIdx == 0 && maxIdx == 1,
          "pre-switch segment stays strictly in R_Hand [0..1]");
    const auto sBefore = EiemAuthorBoneAnimation::SampleClamped(tr, 1.5 / 4.0, minIdx, maxIdx);
    Check(Near(sBefore[0], 10.0, 1e-4), "SampleClamped prevents cross-parent interpolation before handoff");
    // At switch (t=2.0s, phase=2.0/4): snaps instantaneously to L_Hand [2..3] at x=20
    Check(clip.ResolveParentBoneSegment(2.0, tr.size(), activeBone, minIdx, maxIdx) &&
          activeBone == "Bip001_L_Hand" && minIdx == 2 && maxIdx == 3,
          "at-switch segment snaps cleanly to L_Hand [2..3]");
    const auto sAfter = EiemAuthorBoneAnimation::SampleClamped(tr, 2.0 / 4.0, minIdx, maxIdx);
    Check(Near(sAfter[0], 20.0, 1e-4), "SampleClamped lands cleanly on new parent frame");
    // Final detach key at t=4.0s -> empty bone [4..4] at x=30
    Check(clip.ResolveParentBoneSegment(4.0, tr.size(), activeBone, minIdx, maxIdx) &&
          activeBone.empty() && minIdx == 4 && maxIdx == 4,
          "empty parent_bone detaches cleanly to parent_slot root");
    const auto sEnd = EiemAuthorBoneAnimation::SampleClamped(tr, 1.0, minIdx, maxIdx);
    Check(Near(sEnd[0], 30.0, 1e-4), "single-sample end segment samples cleanly");
    auto mutated = clip;
    mutated.parentBoneSchedule[1].time = 2.5;
    Check(EiemShapeAnimation::Player::Compatible(clip, clip) &&
          !EiemShapeAnimation::Player::Compatible(clip, mutated),
          "Player::Compatible detects parentBoneSchedule changes across F10 reload");
    std::filesystem::remove_all(tempRoot, ec);
  }
}
}  // namespace

int main() {
  try {
    TestCameraCore();
    TestAudioCore();
    TestGlobalConfigV3();
    TestScriptVersion3AndPlayer();
    TestRigProfileCore();
    TestMultiGroupVariantLazyMemory();
    TestContactIkAndOverlayMath();
    TestStageConditionAndRules();
    TestStage345MultiActorLazyAndPrefabs();
    TestGenericChainPoseAndStandaloneIni();
    std::cout << "PASS camera_audio_v3_smoke: Stages 1-5 + generic INI-driven chain_pose + standalone EFF-Functions INIs\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
