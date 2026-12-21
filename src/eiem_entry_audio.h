#pragma once
namespace Entry {
#if !defined(EIEM_SPLIT_TU_BUILD)
namespace RuntimeCharacterSurface {
double ReadGameStateQuery(EiemRendererQuery::GameStateKind kind) noexcept;
}
#endif

// Unified Generic Audio Service (script_version=3):
// - Backed by the single event-driven WASAPI software Mixer (EiemAudioEngine::Mixer)
//   with 4 buses (Bgm/Sfx/Voice/Timeline), hybrid LRU/streaming cache, and 500ms stall watchdog.
// - Synchronizes timelines declaring master=<AudioId> via hardware IAudioClock.
// - Provides generic standalone audio for [Action*], keys, part.visibility.changed,
//   [AudioBank*], [EffectAttachment*] (audio.spawn/loop/stop), continuous game-state
//   [Rule*] target=Audio*, and Lua GUI (mod.play_audio / mod.stop_audio / mod.stop_channel).
// - Integrates with Beyond.GameSetting volumes, UnityEngine.Time.timeScale, real-time story
//   per-clip policies (in_story), and Video CG hard suspend.
namespace RuntimeAudio {
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;

struct BgmApi {
  FullResourceReload::ObjectField audioManager;
  void* getMusic = nullptr;
  void* muteMusic = nullptr;
  void* unmuteMusic = nullptr;
  bool isUnityObject = false;
} bgmApi;
Ref mutedMusic;
bool bgmFailureLogged = false;

struct GameAudioSettingsApi {
  void* getGlobal = nullptr;
  void* getMusic = nullptr;
  void* getSfx = nullptr;
  void* getVoice = nullptr;
  void* getSuspendUnfocused = nullptr;
  void* getTimeScale = nullptr;
  bool globalIsInt = false, musicIsInt = false, sfxIsInt = false, voiceIsInt = false;
  int observedIntScale = 10;  // Endfield default 0..10; auto-promotes to 100 if any >10 observed
  float globalVol = 1.0f;
  float musicVol = 1.0f;
  float sfxVol = 1.0f;
  float voiceVol = 1.0f;
  bool gamePaused = false;
  int lastPollFrame = -1000;
} gameSettings;

inline EiemAudioEngine::AudioBus ParseBusName(const std::string& ch) noexcept {
  if (ch == "bgm") return EiemAudioEngine::AudioBus::Bgm;
  if (ch == "sfx") return EiemAudioEngine::AudioBus::Sfx;
  if (ch == "voice") return EiemAudioEngine::AudioBus::Voice;
  return EiemAudioEngine::AudioBus::Timeline;
}

inline float ReadGameVolumeMethod(void* method, bool isInt, int& observedScale) noexcept {
  if (!method) return 1.0f;
  try {
    if (isInt) {
      const int v = Scalar<int>(method);
      if (v > 10 && observedScale < 100) observedScale = 100;
      if (v <= 0) return 0.0f;
      return std::clamp(float(v) / float((std::max)(1, observedScale)), 0.0f, 1.0f);
    }
    const float f = Scalar<float>(method);
    if (!std::isfinite(f)) return 1.0f;
    if (f > 1.5f) return std::clamp(f / 100.0f, 0.0f, 1.0f);
    return std::clamp(f, 0.0f, 1.0f);
  } catch (...) {
    return 1.0f;
  }
}

void RefreshGameAudioSettings() noexcept {
  if (!RuntimeShapes::managedAlive || !RuntimeShapes::Main()) return;
  const int curFrame = RuntimeShapes::lastFrame;
  if (curFrame >= 0 && curFrame - gameSettings.lastPollFrame < 30 && gameSettings.lastPollFrame >= 0) return;
  gameSettings.lastPollFrame = curFrame;
  if (gameSettings.getGlobal)
    gameSettings.globalVol = ReadGameVolumeMethod(gameSettings.getGlobal, gameSettings.globalIsInt, gameSettings.observedIntScale);
  if (gameSettings.getMusic)
    gameSettings.musicVol = ReadGameVolumeMethod(gameSettings.getMusic, gameSettings.musicIsInt, gameSettings.observedIntScale);
  if (gameSettings.getSfx)
    gameSettings.sfxVol = ReadGameVolumeMethod(gameSettings.getSfx, gameSettings.sfxIsInt, gameSettings.observedIntScale);
  if (gameSettings.getVoice)
    gameSettings.voiceVol = ReadGameVolumeMethod(gameSettings.getVoice, gameSettings.voiceIsInt, gameSettings.observedIntScale);
  if (gameSettings.getTimeScale) {
    try {
      const float ts = Scalar<float>(gameSettings.getTimeScale);
      gameSettings.gamePaused = std::isfinite(ts) && ts <= 0.001f;
    } catch (...) {
      gameSettings.gamePaused = false;
    }
  }
}

// ---- Timeline / Stage Master-Synchronized Streams ----
struct Stream {
  std::unique_ptr<EiemAudioEngine::Player> player;
  std::string fingerprint;
  std::filesystem::path filePath;
  double offset = 0.0;
  bool loop = false;
  bool started = false;
  bool lastPaused = false;
  double lastTimelineTime = -1.0;
  uint64_t lastActivation = 0;
  double lastSpeed = 1.0;
  float lastVolume = -1.f;
  float lastPan = 0.f;
  bool lastMuted = false;
  std::string lastError;
};

struct StreamKey {
  EiemAnim::AnimSessionId session{};  // 0 = non-stage package clip; >=1 = StageGroup AnimSession
  std::string pkgId;
  std::string clipId;
  bool empty() const noexcept { return !session && pkgId.empty() && clipId.empty(); }
  bool operator<(const StreamKey& o) const noexcept {
    return std::tie(session, pkgId, clipId) < std::tie(o.session, o.pkgId, o.clipId);
  }
  bool operator==(const StreamKey& o) const noexcept {
    return session == o.session && pkgId == o.pkgId && clipId == o.clipId;
  }
  bool operator!=(const StreamKey& o) const noexcept { return !(*this == o); }
};
std::map<StreamKey, Stream> streams;
std::vector<std::unique_ptr<EiemAudioEngine::Player>> retiring;

// ---- Generic Standalone / Effect / Rule Voices ----
struct StandaloneVoice {
  EiemAudioEngine::VoiceId voiceId = 0;
  std::string pkgId;
  std::string clipId;
  std::string channel;
  std::string spatial;
  float baseVolume = 1.0f;
  float volMult = 1.0f;
  float maxDistance = 0.0f;
  float fadeOut = 0.0f;
  float duckBgm = 0.0f;
  bool muteGameBgm = false;
  bool ruleMuted = false;
  bool hasWorldPos = false;
  std::array<float, 3> worldPos{0.f, 0.f, 0.f};
  EiemDirectory::ShapeAnimation::AudioTrack::StoryPolicy inStory =
      EiemDirectory::ShapeAnimation::AudioTrack::StoryPolicy::Allow;
  EiemDirectory::ShapeAnimation::AudioTrack::MenuPolicy inMenu =
      EiemDirectory::ShapeAnimation::AudioTrack::MenuPolicy::Allow;
  bool pausedByPolicy = false;
  uint64_t effectKey = 0;  // non-zero for effect-owned loops
  bool isRuleOwned = false;
  ULONGLONG startedAt = 0;
};
std::vector<StandaloneVoice> standaloneVoices;
std::map<std::pair<std::string, std::string>, ULONGLONG> clipCooldownUntil;
struct BankCursor {
  size_t seqIndex = 0;
  size_t lastPicked = SIZE_MAX;
};
std::map<std::pair<std::string, std::string>, BankCursor> bankCursors;
uint32_t audioRngState = 0x6C8E9CF5u;

inline uint32_t FastRand() noexcept {
  uint32_t x = audioRngState ? audioRngState : 0x6C8E9CF5u;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  audioRngState = x;
  return x;
}

auto Retire(decltype(streams)::iterator it) {
  auto& player = it->second.player;
  if (player) {
    player->SetMuted(true);
    player->RequestShutdown();
    retiring.push_back(std::move(player));
  }
  return streams.erase(it);
}

// Hard block: Video CG, loading transition, F11 Hide, shutdown.
// Real-time story does NOT hard-block audio (per-clip in_story policy governs it).
bool HardBlocked() noexcept {
  return !active.load(std::memory_order_relaxed) ||
         RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed) ||
         RuntimeControls::panel.stopping.load(std::memory_order_relaxed) ||
         RuntimeControls::SuspendForVideoCg() ||
         RuntimeStage::IsInLoadingOrTransition();
}

void SetGameBgmMuted(bool wantMuted) noexcept {
  if (!bgmApi.getMusic || !RuntimeShapes::managedAlive || !RuntimeShapes::Main()) return;
  if (!wantMuted && !mutedMusic.handle) return;
  static int lastVerifyFrame = -1000;
  static uint64_t lastVerifySceneRev = ~uint64_t(0);
  const int curFrame = RuntimeShapes::lastFrame;
  const uint64_t curSceneRev = RuntimeStage::SceneTransitionRevision();
  if (curSceneRev != lastVerifySceneRev) {
    lastVerifySceneRev = curSceneRev;
    lastVerifyFrame = -1000;
  }
  auto musicAlive = [](void* ptr) noexcept {
    return bgmApi.isUnityObject ? RuntimeShapes::Alive(ptr) : (ptr != nullptr);
  };
  if (wantMuted && mutedMusic.handle && musicAlive(mutedMusic.Get()) &&
      curFrame >= 0 && curFrame - lastVerifyFrame < 30) {
    return;
  }
  try {
    void* currentMusic = nullptr;
    if (wantMuted) {
      if (!bgmApi.audioManager.isStatic && !FullResourceReload::api.instance) return;
      if (auto manager = FullResourceReload::ReadManager(bgmApi.audioManager))
        currentMusic = Call(bgmApi.getMusic, manager);
      lastVerifyFrame = curFrame;
    } else {
      lastVerifyFrame = -1000;
    }
    auto previous = mutedMusic.Get();
    if (!musicAlive(previous)) {
      mutedMusic = {};
      previous = nullptr;
    }
    if (currentMusic == previous) return;
    auto music = Ref::Make(currentMusic, false);
    auto token = Ref::Make(il2cpp_string_new("EFF.Audio"), false);
    Require(token.Get(), "audio mute token unavailable");
    void* args[] = {token.Get()};
    if (previous) {
      Call(bgmApi.unmuteMusic, previous, args);
      mutedMusic = {};
    }
    if (musicAlive(music.Get())) {
      Call(bgmApi.muteMusic, music.Get(), args);
      mutedMusic = std::move(music);
    }
    bgmFailureLogged = false;
  } catch (const std::exception& error) {
    lastVerifyFrame = -1000;
    if (!wantMuted) mutedMusic = {};
    if (!bgmFailureLogged) Log("[AUDIO-BGM-MUTE-GAP] muted=%d reason=%s", int(wantMuted), error.what());
    bgmFailureLogged = true;
  }
}

void YieldToGame() noexcept {
  while (!streams.empty()) Retire(streams.begin());
  if (!standaloneVoices.empty()) {
    auto& mixer = EiemAudioEngine::Mixer::Instance();
    for (const auto& sv : standaloneVoices) {
      if (sv.voiceId) mixer.DestroyVoice(sv.voiceId);
    }
    standaloneVoices.clear();
  }
  SetGameBgmMuted(false);
}

void ComputeSpatialAttenPan(const std::array<float, 3>& camPos,
                            const std::array<float, 3>& camRight,
                            const std::array<float, 3>& anchorPos,
                            float maxDist, float& outAtten, float& outPan) noexcept {
  const float dx = anchorPos[0] - camPos[0];
  const float dy = anchorPos[1] - camPos[1];
  const float dz = anchorPos[2] - camPos[2];
  const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
  constexpr float kNearDist = 3.0f;
  const float farDist = std::clamp(maxDist, 2.0f, 100.0f);
  if (dist <= kNearDist) outAtten = 1.0f;
  else if (dist >= farDist) outAtten = 0.0f;
  else {
    const float u = (dist - kNearDist) / (std::max)(0.5f, farDist - kNearDist);
    const float rem = 1.0f - u;
    outAtten = rem * rem;
  }
  if (dist > 0.5f) {
    const float invD = 1.0f / dist;
    const float rightDot = (dx * camRight[0] + dy * camRight[1] + dz * camRight[2]) * invD;
    const float panStrength = std::clamp((dist - 0.5f) / 1.5f, 0.0f, 1.0f);
    outPan = std::clamp(rightDot * 0.85f * panStrength, -0.85f, 0.85f);
  } else {
    outPan = 0.0f;
  }
}

// Lookup AudioTrack or AudioBank in package (with fallback to global scope packages).
bool ResolveAudioClip(const std::string& pkgId, const std::string& targetId,
                      std::string& outOwnerPkg, std::string& outClipId,
                      const EiemDirectory::ShapeAnimation*& outClip,
                      std::string& outBankChannel) noexcept {
  outClip = nullptr;
  outBankChannel.clear();
  if (!RuntimeControls::controlGraph) return false;
  auto resolveInPkg = [&](const Package& p) -> bool {
    if (RuntimeControls::disabledAppearanceMods.count(p.id)) return false;
    if (p.program) {
      if (auto bit = p.program->audioBanks.find(targetId); bit != p.program->audioBanks.end()) {
        const auto& bank = bit->second;
        if (bank.clips.empty()) return false;
        auto& cursor = bankCursors[{p.id, bank.id}];
        size_t pick = 0;
        if (bank.clips.size() == 1) {
          pick = 0;
        } else if (bank.mode == EiemControlProgram::Program::AudioBank::Mode::Sequence) {
          pick = cursor.seqIndex % bank.clips.size();
          cursor.seqIndex = (cursor.seqIndex + 1) % bank.clips.size();
        } else if (bank.mode == EiemControlProgram::Program::AudioBank::Mode::RandomNoRepeat) {
          pick = size_t(FastRand()) % (bank.clips.size() - 1);
          if (pick >= cursor.lastPicked) ++pick;
        } else {
          pick = size_t(FastRand()) % bank.clips.size();
        }
        cursor.lastPicked = pick;
        const auto& chosen = bank.clips[pick];
        auto cit = p.shapeAnimations.find(chosen);
        if (cit == p.shapeAnimations.end() || !cit->second.HasAudio()) return false;
        outOwnerPkg = p.id;
        outClipId = chosen;
        outClip = &cit->second;
        outBankChannel = bank.channel;
        return true;
      }
    }
    if (auto cit = p.shapeAnimations.find(targetId); cit != p.shapeAnimations.end() && cit->second.HasAudio()) {
      outOwnerPkg = p.id;
      outClipId = targetId;
      outClip = &cit->second;
      return true;
    }
    return false;
  };
  if (auto oIt = RuntimeControls::controlOwners.find(pkgId);
      oIt != RuntimeControls::controlOwners.end() && oIt->second) {
    if (resolveInPkg(*oIt->second)) return true;
  }
  // Fallback to global-scoped Audio / AudioBank in logic mods.
  for (const auto& p : *RuntimeControls::controlGraph) {
    if (p.id == pkgId || RuntimeControls::disabledAppearanceMods.count(p.id)) continue;
    if (p.program) {
      if (auto bit = p.program->audioBanks.find(targetId); bit != p.program->audioBanks.end() && bit->second.global) {
        if (resolveInPkg(p)) return true;
      }
    }
    if (auto cit = p.shapeAnimations.find(targetId);
        cit != p.shapeAnimations.end() && cit->second.HasAudio() && cit->second.audio->global) {
      if (resolveInPkg(p)) return true;
    }
  }
  return false;
}

void StartStandaloneVoiceInternal(const std::string& ownerPkg, const std::string& clipId,
                                  const EiemDirectory::ShapeAnimation& clip,
                                  const std::string& channelOverride,
                                  float volMult, float pitchMult,
                                  const std::array<float, 3>* worldPos,
                                  uint64_t effectKey, bool isRuleOwned, bool forceLoop) noexcept {
  if (!clip.HasAudio() || HardBlocked()) return;
  const auto& aud = *clip.audio;
  if (aud.filePath.empty()) return;
  RefreshGameAudioSettings();
  const bool inStory = RuntimeControls::storyOwnsAnimation && !RuntimeControls::videoCgActive;
  if (inStory && aud.inStory == EiemDirectory::ShapeAnimation::AudioTrack::StoryPolicy::Stop) return;
  if (gameSettings.gamePaused && aud.inMenu == EiemDirectory::ShapeAnimation::AudioTrack::MenuPolicy::Stop) return;

  const ULONGLONG now = GetTickCount64();
  if (!effectKey && !isRuleOwned && aud.cooldown > 1e-4f) {
    const auto cdKey = std::make_pair(ownerPkg, clipId);
    if (auto it = clipCooldownUntil.find(cdKey); it != clipCooldownUntil.end() && now < it->second) return;
    clipCooldownUntil[cdKey] = now + ULONGLONG(aud.cooldown * 1000.0f);
  }

  auto& mixer = EiemAudioEngine::Mixer::Instance();
  // Enforce Single mode or max_voices cap for this (ownerPkg, clipId).
  const size_t limit = (aud.playMode == EiemDirectory::ShapeAnimation::AudioTrack::PlayMode::Single || isRuleOwned)
                           ? size_t(1)
                           : size_t((std::max)(uint8_t(1), aud.maxVoices));
  std::vector<size_t> matching;
  for (size_t i = 0; i < standaloneVoices.size(); ++i) {
    const auto& sv = standaloneVoices[i];
    if (sv.pkgId == ownerPkg && sv.clipId == clipId && sv.effectKey == effectKey && sv.isRuleOwned == isRuleOwned) {
      if (mixer.IsVoiceActive(sv.voiceId)) matching.push_back(i);
    }
  }
  while (matching.size() >= limit) {
    const size_t idx = matching.front();
    mixer.StopVoice(standaloneVoices[idx].voiceId, (std::min)(0.05f, standaloneVoices[idx].fadeOut));
    standaloneVoices.erase(standaloneVoices.begin() + ptrdiff_t(idx));
    matching.erase(matching.begin());
    for (auto& m : matching) if (m > idx) --m;
  }

  const std::string effChannel = !channelOverride.empty() ? channelOverride : aud.channel;
  const float pkgVol = RuntimeControls::AudioEnabled(ownerPkg) ? float(RuntimeControls::AudioVolume(ownerPkg)) : 0.0f;
  const float cfgMaster = std::clamp(settings.Get().audioVolume, 0.f, 2.f);
  float jitter = 1.0f;
  if (aud.pitchJitter > 1e-4f) {
    const float u = float(FastRand() & 0xFFFFu) / 32767.5f - 1.0f;  // [-1, 1]
    jitter = std::clamp(1.0f + u * aud.pitchJitter, 0.5f, 2.0f);
  }
  const double speed = std::clamp(double(aud.pitch) * double(pitchMult) * double(jitter), 0.25, 4.0);

  float atten = 1.0f, pan = 0.0f;
  const bool wantSpatial = (aud.spatial != "2d");
  if (wantSpatial && worldPos) {
    std::array<float, 3> camPos{}, camFwd{}, camRight{1.f, 0.f, 0.f};
    if (RuntimeStage::TryGetCameraTransform(camPos, camFwd, camRight)) {
      const float md = aud.maxDistance > 0.f ? aud.maxDistance : float(RuntimeControls::stageEngine.global.audioMaxDist);
      ComputeSpatialAttenPan(camPos, camRight, *worldPos, md, atten, pan);
    }
  }
  const float storyMul = (inStory && aud.inStory == EiemDirectory::ShapeAnimation::AudioTrack::StoryPolicy::Duck) ? 0.35f : 1.0f;
  const float finalVol = std::clamp(aud.volume * volMult * pkgVol * cfgMaster * atten * storyMul, 0.f, 2.f);

  EiemAudioEngine::VoiceStartParams vp;
  vp.path = aud.filePath;
  vp.bus = ParseBusName(effChannel);
  vp.startTime = 0.0;
  vp.offset = aud.offset;
  vp.speed = speed;
  vp.volume = finalVol;
  vp.pan = pan;
  vp.fadeInSec = aud.fadeIn;
  vp.fadeOutSec = aud.fadeOut;
  vp.loop = forceLoop || clip.loop || (aud.playMode == EiemDirectory::ShapeAnimation::AudioTrack::PlayMode::Sustain && isRuleOwned);
  vp.trackClock = false;

  const auto vid = mixer.StartVoice(vp);
  StandaloneVoice sv;
  sv.voiceId = vid;
  sv.pkgId = ownerPkg;
  sv.clipId = clipId;
  sv.channel = effChannel;
  sv.spatial = aud.spatial;
  sv.baseVolume = aud.volume;
  sv.volMult = volMult;
  sv.maxDistance = aud.maxDistance;
  sv.fadeOut = aud.fadeOut;
  sv.duckBgm = aud.duckBgm;
  sv.muteGameBgm = aud.muteGameBgm;
  if (worldPos) { sv.hasWorldPos = true; sv.worldPos = *worldPos; }
  sv.inStory = aud.inStory;
  sv.inMenu = aud.inMenu;
  sv.effectKey = effectKey;
  sv.isRuleOwned = isRuleOwned;
  sv.startedAt = now;
  standaloneVoices.push_back(std::move(sv));
}

void TriggerAudio(const std::string& pkgId, const std::string& targetId,
                  float volMult, float pitchMult,
                  const std::array<float, 3>* worldPos) noexcept {
  if (targetId.empty() || HardBlocked()) return;
  std::string ownerPkg, clipId, bankCh;
  const EiemDirectory::ShapeAnimation* clip = nullptr;
  if (!ResolveAudioClip(pkgId, targetId, ownerPkg, clipId, clip, bankCh) || !clip) return;
  StartStandaloneVoiceInternal(ownerPkg, clipId, *clip, bankCh, volMult, pitchMult, worldPos, 0, false, false);
}

void StopAudioTarget(const std::string& pkgId, const std::string& targetId, float fadeOutSec) noexcept {
  if (targetId.empty()) return;
  auto& mixer = EiemAudioEngine::Mixer::Instance();
  std::string resolvedPkg = pkgId;
  std::set<std::string> targets{targetId};
  bool foundLocal = false;
  if (auto oIt = RuntimeControls::controlOwners.find(pkgId);
      oIt != RuntimeControls::controlOwners.end() && oIt->second) {
    const auto& p = *oIt->second;
    if (p.program) {
      if (auto bit = p.program->audioBanks.find(targetId); bit != p.program->audioBanks.end()) {
        targets.insert(bit->second.clips.begin(), bit->second.clips.end());
        foundLocal = true;
      }
    }
    if (p.shapeAnimations.count(targetId)) foundLocal = true;
  }
  if (!foundLocal && RuntimeControls::controlGraph) {
    for (const auto& p : *RuntimeControls::controlGraph) {
      if (p.id == pkgId || RuntimeControls::disabledAppearanceMods.count(p.id)) continue;
      if (p.program) {
        if (auto bit = p.program->audioBanks.find(targetId);
            bit != p.program->audioBanks.end() && bit->second.global) {
          resolvedPkg = p.id;
          targets.insert(bit->second.clips.begin(), bit->second.clips.end());
          break;
        }
      }
      if (auto cit = p.shapeAnimations.find(targetId);
          cit != p.shapeAnimations.end() && cit->second.HasAudio() && cit->second.audio->global) {
        resolvedPkg = p.id;
        break;
      }
    }
  }
  for (auto it = standaloneVoices.begin(); it != standaloneVoices.end();) {
    if (it->pkgId == resolvedPkg && targets.count(it->clipId)) {
      const float fd = fadeOutSec >= 0.f ? fadeOutSec : it->fadeOut;
      mixer.StopVoice(it->voiceId, fd);
      it = standaloneVoices.erase(it);
    } else {
      ++it;
    }
  }
}

void StopAudioChannel(const std::string& channel, float fadeOutSec) noexcept {
  auto& mixer = EiemAudioEngine::Mixer::Instance();
  const float fd = (std::max)(0.f, fadeOutSec);
  if (channel == "all") {
    mixer.StopAll(fd);
    standaloneVoices.clear();
    return;
  }
  mixer.StopBus(ParseBusName(channel), fd);
  for (auto it = standaloneVoices.begin(); it != standaloneVoices.end();) {
    if (it->channel == channel) it = standaloneVoices.erase(it);
    else ++it;
  }
}

void StartEffectLoop(uint64_t effectKey, const std::string& pkgId, const std::string& targetId,
                     const std::array<float, 3>* worldPos) noexcept {
  if (!effectKey || targetId.empty() || HardBlocked()) return;
  StopEffectLoop(effectKey);
  std::string ownerPkg, clipId, bankCh;
  const EiemDirectory::ShapeAnimation* clip = nullptr;
  if (!ResolveAudioClip(pkgId, targetId, ownerPkg, clipId, clip, bankCh) || !clip) return;
  StartStandaloneVoiceInternal(ownerPkg, clipId, *clip, bankCh, 1.f, 1.f, worldPos, effectKey, false, true);
}

void UpdateEffectLoopPos(uint64_t effectKey, const std::array<float, 3>& worldPos) noexcept {
  if (!effectKey) return;
  for (auto& sv : standaloneVoices) {
    if (sv.effectKey == effectKey) {
      sv.hasWorldPos = true;
      sv.worldPos = worldPos;
      return;
    }
  }
}

void StopEffectLoop(uint64_t effectKey) noexcept {
  if (!effectKey) return;
  auto& mixer = EiemAudioEngine::Mixer::Instance();
  for (auto it = standaloneVoices.begin(); it != standaloneVoices.end();) {
    if (it->effectKey == effectKey) {
      mixer.StopVoice(it->voiceId, it->fadeOut > 0.f ? it->fadeOut : 0.12f);
      it = standaloneVoices.erase(it);
    } else {
      ++it;
    }
  }
}

double ResolveSpeed(const Package& p, const EiemShapeAnimation::Player& player,
                    const ShapeAnimation& clip, const EiemVariables& values,
                    const std::string* explicitTimelineId = nullptr) noexcept {
  try {
    const std::string* timelineId = explicitTimelineId ? explicitTimelineId : player.TimelineOf(clip.id);
    if (timelineId && !timelineId->empty() && p.program) {
      if (const auto* leader = player.TimelineLeaderClip(p, *timelineId)) {
        auto found = values.find(leader->speedVariable);
        if (found != values.end() && std::isfinite(found->second) && found->second > 0.0)
          return found->second;
      }
    }
    if (!clip.speedVariable.empty()) {
      auto found = values.find(clip.speedVariable);
      if (found != values.end() && std::isfinite(found->second) && found->second > 0.0)
        return found->second;
    }
  } catch (...) {}
  return clip.speed > 0.0 ? clip.speed : 1.0;
}

bool QueryMasterStreamTime(const StreamKey& key, double timelineDuration, bool loop,
                           double& mediaTimelineSec) noexcept {
  auto streamIt = streams.find(key);
  if (streamIt == streams.end() || !streamIt->second.started || !streamIt->second.player) return false;
  auto& entry = streamIt->second;
  if (entry.player->Paused()) return false;
  if (entry.player->Playing()) return entry.player->QueryMediaTime(mediaTimelineSec);
  return !loop && entry.player->Finished() && entry.player->QueryMediaTime(mediaTimelineSec) &&
         mediaTimelineSec >= timelineDuration;
}

void SyncMasterClocks() noexcept {
  EiemAudioEngine::Mixer::Instance().TouchHeartbeat();
  if (!retiring.empty()) {
    retiring.erase(std::remove_if(retiring.begin(), retiring.end(),
        [](const auto& player) { return player->WorkerExited(); }), retiring.end());
  }
  if (HardBlocked()) {
    YieldToGame();
    return;
  }
  if (streams.empty() || !RuntimeControls::controlGraph) return;
  bool stopped = false;
  // 1. Non-stage timelines owned by EiemShapeAnimation::Player.
  for (auto index : RuntimeControls::animationPackages) {
    const auto& p = RuntimeControls::controlGraph->at(index);
    if (!p.program || p.program->timelines.empty()) continue;
    auto playerIt = RuntimeControls::animations.find(p.id);
    if (playerIt == RuntimeControls::animations.end()) continue;
    auto& player = playerIt->second;
    static thread_local std::vector<std::string> activeTimelines;
    activeTimelines.clear();
    player.ForEachActiveTimeline([&](const std::string& id) { activeTimelines.push_back(id); });
    for (const auto& timelineId : activeTimelines) {
      auto defIt = p.program->timelines.find(timelineId);
      if (defIt == p.program->timelines.end() || !defIt->second.stage.empty() || defIt->second.master.empty()) continue;
      const auto masterClip = p.program->ResolvePlaybackId(defIt->second.master, player.activeProfile);
      const StreamKey key{{}, p.id, masterClip};
      double pendingSeekSec = 0.0;
      if (player.ConsumeTimelineSeekPending(timelineId, pendingSeekSec)) {
        if (!masterClip.empty()) {
          if (auto stIt = streams.find(key);
              stIt != streams.end() && stIt->second.started && stIt->second.player) {
            stIt->second.player->Seek(pendingSeekSec);
            stIt->second.lastTimelineTime = pendingSeekSec;
          }
        }
        continue;
      }
      double mediaTimelineSec = 0.0;
      if (masterClip.empty() || !QueryMasterStreamTime(key, player.TimelinePosition(timelineId).second,
                                                       defIt->second.loop, mediaTimelineSec)) continue;
      try {
        stopped |= RuntimeControls::SyncAudioTimeline(index, timelineId, mediaTimelineSec);
        if (auto stIt = streams.find(key); stIt != streams.end())
          stIt->second.lastTimelineTime = mediaTimelineSec;
      } catch (const std::exception& error) {
        Log("[AUDIO-SYNC-GAP] mod=%s timeline=%s reason=%s",
            p.id.c_str(), timelineId.c_str(), error.what());
      }
    }
  }
  // 2. Unified StageGroup AnimSessions.
  for (auto& [sid, session] : RuntimeControls::stageEngine.sessions) {
    if (session.kind != EiemAnim::SessionKind::StageGroup || !session.stage) continue;
    if (session.syncMaster.has_value() || session.timelineId.empty()) continue;
    if (session.clock.seekPending) {
      for (auto& [sk, st] : streams) {
        if (sk.session == sid && st.started && st.player) {
          st.player->Seek(session.clock.time);
          st.lastTimelineTime = session.clock.time;
        }
      }
      session.clock.seekPending = false;
      session.clock.audioSynced = true;
      continue;
    }
    if (session.clock.paused || session.stage->waitingForLead || session.stage->pendingPlacement) continue;
    auto oIt = RuntimeControls::controlOwners.find(session.package);
    if (oIt == RuntimeControls::controlOwners.end() || !oIt->second || !oIt->second->program) continue;
    const auto& p = *oIt->second;
    auto defIt = p.program->timelines.find(session.timelineId);
    if (defIt == p.program->timelines.end() || defIt->second.master.empty()) continue;
    std::string activeProfile;
    if (auto pIt = RuntimeControls::animations.find(p.id); pIt != RuntimeControls::animations.end())
      activeProfile = pIt->second.activeProfile;
    const auto masterClip = p.program->ResolvePlaybackId(defIt->second.master, activeProfile);
    if (masterClip.empty()) continue;
    const StreamKey mKey{sid, p.id, masterClip};
    double mediaTimelineSec = 0.0;
    if (!QueryMasterStreamTime(mKey, session.clock.duration, defIt->second.loop, mediaTimelineSec)) continue;
    if (session.clock.duration > 0.0) {
      mediaTimelineSec = defIt->second.loop
                             ? std::fmod((std::max)(0.0, mediaTimelineSec), session.clock.duration)
                             : std::clamp(mediaTimelineSec, 0.0, session.clock.duration);
    }
    session.clock.time = mediaTimelineSec;
    session.clock.audioSynced = true;
    if (auto stIt = streams.find(mKey); stIt != streams.end())
      stIt->second.lastTimelineTime = mediaTimelineSec;
  }
  if (stopped) {
    try { RuntimeControls::PublishPanelPlayback(true); }
    catch (const std::exception& error) { Log("[AUDIO-SYNC-GAP] panel=%s", error.what()); }
  }
}

void EvaluateAudioRules(bool focusMuted, float masterVolume, bool inStory,
                        bool hasCam, const std::array<float, 3>& camPos,
                        const std::array<float, 3>& camRight, float globalMaxDist,
                        bool& wantMuteBgm) noexcept {
  if (!RuntimeControls::controlGraph) return;
  auto& mixer = EiemAudioEngine::Mixer::Instance();
  std::set<std::pair<std::string, std::string>> desiredRuleTargets;

  for (const auto& p : *RuntimeControls::controlGraph) {
    if (!p.program || p.program->audioRules.empty()) continue;
    if (RuntimeControls::disabledAppearanceMods.count(p.id)) continue;
    const auto& vars = RuntimeControls::EffectiveValues(p.id);
    EiemRendererQuery::EvalContext ctx;
    ctx.vars = &vars;
    ctx.readGameState = [](void*, EiemRendererQuery::GameStateKind k) -> double {
      return RuntimeCharacterSurface::ReadGameStateQuery(k);
    };
    ctx.readMouse = [](void*, EiemPointerInteract::MouseField f) -> double {
      return RuntimePointer::ReadMouseField(f);
    };
    ctx.readInteract = [](void*, const std::string& h, EiemPointerInteract::InteractField f) -> double {
      return RuntimePointer::ReadInteractField(h, f);
    };
    struct RuleAccum {
      bool hasPlay = false, wantPlay = false;
      bool hasVol = false; float vol = 1.f;
      bool hasPitch = false; float pitch = 1.f;
      bool hasMuted = false, muted = false;
    };
    std::map<std::string, RuleAccum> evals;
    for (const auto& rule : p.program->audioRules) {
      try {
        if (rule.whenExpr && !rule.whenExpr->EvalBool(ctx)) continue;
        auto& acc = evals[rule.targetAudio];
        if (rule.playingExpr) { acc.hasPlay = true; acc.wantPlay = rule.playingExpr->EvalBool(ctx); }
        if (rule.volumeExpr) { acc.hasVol = true; acc.vol = float(std::clamp(rule.volumeExpr->EvalNumber(ctx), 0.0, 2.0)); }
        if (rule.pitchExpr) { acc.hasPitch = true; acc.pitch = float(std::clamp(rule.pitchExpr->EvalNumber(ctx), 0.25, 4.0)); }
        if (rule.mutedExpr) { acc.hasMuted = true; acc.muted = rule.mutedExpr->EvalBool(ctx); }
      } catch (...) {}
    }
    const bool pkgOn = RuntimeControls::AudioEnabled(p.id);
    const float pkgVol = float(RuntimeControls::AudioVolume(p.id));
    for (const auto& [clipId, acc] : evals) {
      auto cit = p.shapeAnimations.find(clipId);
      if (cit == p.shapeAnimations.end() || !cit->second.HasAudio()) continue;
      if (!acc.hasPlay || !acc.wantPlay) continue;
      desiredRuleTargets.insert({p.id, clipId});
      auto it = std::find_if(standaloneVoices.begin(), standaloneVoices.end(), [&](const StandaloneVoice& sv) {
        return sv.isRuleOwned && sv.pkgId == p.id && sv.clipId == clipId;
      });
      if (it == standaloneVoices.end() || !mixer.IsVoiceActive(it->voiceId)) {
        if (it != standaloneVoices.end()) standaloneVoices.erase(it);
        StartStandaloneVoiceInternal(p.id, clipId, cit->second, {}, acc.hasVol ? acc.vol : 1.f,
                                     acc.hasPitch ? acc.pitch : 1.f, nullptr, 0, true, cit->second.loop);
        if (!standaloneVoices.empty() && standaloneVoices.back().isRuleOwned &&
            standaloneVoices.back().pkgId == p.id && standaloneVoices.back().clipId == clipId) {
          standaloneVoices.back().ruleMuted = (acc.hasMuted && acc.muted);
        }
      } else {
        using SP = EiemDirectory::ShapeAnimation::AudioTrack::StoryPolicy;
        it->volMult = acc.hasVol ? acc.vol : 1.f;
        it->ruleMuted = (acc.hasMuted && acc.muted);
        float atten = 1.0f, pan = 0.0f;
        if (it->spatial != "2d" && hasCam) {
          std::array<float, 3> pos{};
          bool hasPos = it->hasWorldPos;
          if (hasPos) pos = it->worldPos;
          else hasPos = RuntimeStage::TryGetPackageNearestAnchorPos(it->pkgId, camPos, pos);
          if (hasPos) {
            const float md = it->maxDistance > 0.f ? it->maxDistance : globalMaxDist;
            ComputeSpatialAttenPan(camPos, camRight, pos, md, atten, pan);
          }
        }
        const float storyMul = (inStory && it->inStory == SP::Duck) ? 0.35f : 1.0f;
        const float targetV = std::clamp(it->baseVolume * it->volMult * pkgVol * masterVolume * atten * storyMul, 0.f, 2.f);
        mixer.SetVoiceVolume(it->voiceId, targetV, pan);
        if (acc.hasPitch) mixer.SetVoiceSpeed(it->voiceId, double(cit->second.audio->pitch) * double(acc.pitch));
        mixer.SetVoiceMuted(it->voiceId, focusMuted || !pkgOn || it->ruleMuted);
        if (it->muteGameBgm && !focusMuted && pkgOn && !it->ruleMuted && targetV > 1e-3f)
          wantMuteBgm = true;
      }
    }
  }
  for (auto it = standaloneVoices.begin(); it != standaloneVoices.end();) {
    if (it->isRuleOwned && !desiredRuleTargets.count({it->pkgId, it->clipId})) {
      mixer.StopVoice(it->voiceId, it->fadeOut > 0.f ? it->fadeOut : 0.25f);
      it = standaloneVoices.erase(it);
    } else {
      ++it;
    }
  }
}

void Frame(bool focused) noexcept {
  auto& mixer = EiemAudioEngine::Mixer::Instance();
  mixer.TouchHeartbeat();
  auto& eng = RuntimeControls::stageEngine;
  static uint64_t cachedAudioRulesRev = ~uint64_t(0);
  static bool cachedAnyAudioRules = false;
  if (cachedAudioRulesRev != RuntimeControls::revision) {
    cachedAudioRulesRev = RuntimeControls::revision;
    cachedAnyAudioRules = false;
    if (RuntimeControls::controlGraph) {
      for (const auto& p : *RuntimeControls::controlGraph) {
        if (p.program && !p.program->audioRules.empty()) { cachedAnyAudioRules = true; break; }
      }
    }
  }
  const bool anyAudioRules = cachedAnyAudioRules;
  bool anyPlaying = false;
  if (streams.empty() && standaloneVoices.empty() && !eng.HasAnyStageSessions()) {
    for (const auto& [pkgId, player] : RuntimeControls::animations) {
      if (player.HasActivePlayback()) { anyPlaying = true; break; }
    }
    if (!anyPlaying && !anyAudioRules) { SetGameBgmMuted(false); return; }
  }
  if (HardBlocked()) {
    YieldToGame();
    return;
  }

  if (!streams.empty() || !standaloneVoices.empty() || eng.HasAnyStageSessions() || anyPlaying) {
    RefreshGameAudioSettings();
  }
  const auto config = settings.Get();
  const float masterVolume = std::clamp(config.audioVolume, 0.f, 2.f);
  const bool focusMuted = config.audioMuteUnfocused && !focused;
  const bool inStory = RuntimeControls::storyOwnsAnimation && !RuntimeControls::videoCgActive;
  const int mixMode = eng.global.audioMixMode;
  const float maxDist = float(std::clamp(eng.global.audioMaxDist, 5.0, 60.0));
  std::array<float, 3> camPos{0.f, 0.f, 0.f}, camFwd{0.f, 0.f, 1.f}, camRight{1.f, 0.f, 0.f};
  bool camQueried = false;
  bool hasCam = false;
  auto ensureCam = [&]() noexcept -> bool {
    if (!camQueried) {
      camQueried = true;
      hasCam = RuntimeStage::TryGetCameraTransform(camPos, camFwd, camRight);
    }
    return hasCam;
  };

  bool wantMuteBgm = false;
  float maxDuckBgm = 0.0f;

  // Evaluate continuous game-state [Rule*] target=Audio* rules (also sweep when rule-owned
  // voices still exist after the last audio-rule Mod was removed or disabled on F10!).
  if (anyAudioRules || !standaloneVoices.empty()) {
    EvaluateAudioRules(focusMuted, masterVolume, inStory,
                       (mixMode == 1) && ensureCam(), camPos, camRight, maxDist, wantMuteBgm);
  }

  // Reconcile active standalone / effect / rule voices (spatial panning, policy pause/duck, dead pruning).
  for (auto it = standaloneVoices.begin(); it != standaloneVoices.end();) {
    auto& sv = *it;
    if (!mixer.IsVoiceActive(sv.voiceId)) {
      it = standaloneVoices.erase(it);
      continue;
    }
    if (!sv.pkgId.empty() &&
        (!RuntimeControls::controlOwners.count(sv.pkgId) ||
         RuntimeControls::disabledAppearanceMods.count(sv.pkgId))) {
      mixer.StopVoice(sv.voiceId, (std::min)(0.15f, sv.fadeOut > 0.f ? sv.fadeOut : 0.15f));
      it = standaloneVoices.erase(it);
      continue;
    }
    using SP = EiemDirectory::ShapeAnimation::AudioTrack::StoryPolicy;
    using MP = EiemDirectory::ShapeAnimation::AudioTrack::MenuPolicy;
    if ((inStory && sv.inStory == SP::Stop) || (gameSettings.gamePaused && sv.inMenu == MP::Stop)) {
      mixer.StopVoice(sv.voiceId, (std::min)(0.15f, sv.fadeOut));
      it = standaloneVoices.erase(it);
      continue;
    }
    const bool wantPause = (inStory && sv.inStory == SP::Pause) ||
                           (gameSettings.gamePaused && sv.inMenu == MP::Pause);
    if (wantPause != sv.pausedByPolicy) {
      if (wantPause) mixer.PauseVoice(sv.voiceId);
      else mixer.ResumeVoice(sv.voiceId);
      sv.pausedByPolicy = wantPause;
    }
    const bool pkgOn = RuntimeControls::AudioEnabled(sv.pkgId);
    const float pkgVol = float(RuntimeControls::AudioVolume(sv.pkgId));
    float atten = 1.0f, pan = 0.0f;
    if (sv.spatial != "2d" && ensureCam()) {
      std::array<float, 3> pos{};
      bool hasPos = sv.hasWorldPos;
      if (hasPos) pos = sv.worldPos;
      else hasPos = RuntimeStage::TryGetPackageNearestAnchorPos(sv.pkgId, camPos, pos);
      if (hasPos) {
        const float md = sv.maxDistance > 0.f ? sv.maxDistance : maxDist;
        ComputeSpatialAttenPan(camPos, camRight, pos, md, atten, pan);
      }
    }
    const float storyMul = (inStory && sv.inStory == SP::Duck) ? 0.35f : 1.0f;
    const float vol = std::clamp(sv.baseVolume * sv.volMult * pkgVol * masterVolume * atten * storyMul, 0.f, 2.f);
    if (!sv.isRuleOwned) {
      mixer.SetVoiceVolume(sv.voiceId, vol, pan);
      mixer.SetVoiceMuted(sv.voiceId, focusMuted || !pkgOn);
    }
    if (!wantPause && !focusMuted && pkgOn && !sv.ruleMuted && vol > 1e-3f) {
      if (sv.duckBgm > maxDuckBgm) maxDuckBgm = sv.duckBgm;
      if (sv.muteGameBgm) wantMuteBgm = true;
    }
    ++it;
  }

  // Apply Beyond.GameSetting bus multipliers + smooth duck_bgm factor!
  const float duckGain = std::clamp(1.0f - maxDuckBgm, 0.1f, 1.0f);
  const float gVol = gameSettings.globalVol;
  mixer.SetBusGain(EiemAudioEngine::AudioBus::Bgm, gVol * gameSettings.musicVol * duckGain);
  mixer.SetBusGain(EiemAudioEngine::AudioBus::Timeline, gVol * gameSettings.musicVol * duckGain);
  mixer.SetBusGain(EiemAudioEngine::AudioBus::Sfx, gVol * gameSettings.sfxVol);
  mixer.SetBusGain(EiemAudioEngine::AudioBus::Voice, gVol * gameSettings.voiceVol);

  // Unified descriptor for StageGroup & non-stage Timeline/Sustain clips.
  struct DesiredStream {
    StreamKey key;
    std::string pkgId;
    std::string groupTag;
    std::string clipId;
    const EiemDirectory::ShapeAnimation::AudioTrack* audio = nullptr;
    double time = 0.0;
    double speed = 1.0;
    bool loop = false;
    bool paused = false;
    bool isMaster = false;
    bool pkgAudioOn = true;
    bool groupAudioOn = true;
    bool effectiveMuted = false;
    float pkgAudioVol = 1.0f;
    float groupAudioVol = 1.0f;
    float spatialAtten = 1.0f;
    float spatialPan = 0.0f;
    uint64_t activation = 0;
    uint64_t soloPriority = 0;
  };
  std::vector<DesiredStream> desired;

  if (RuntimeControls::controlGraph) {
    const bool uiModelActive = RuntimeStage::HasActiveUIModel();
    uint64_t fallbackOrder = 0;
    // 1. Non-stage audio clips owned by EiemShapeAnimation::Player.
    for (const auto& p : *RuntimeControls::controlGraph) {
      if (RuntimeControls::disabledAppearanceMods.count(p.id)) continue;
      auto playerIt = RuntimeControls::animations.find(p.id);
      auto valuesIt = RuntimeControls::variables.find(p.id);
      if (playerIt == RuntimeControls::animations.end() || valuesIt == RuntimeControls::variables.end()) continue;
      const auto& player = playerIt->second;
      if (player.clips.empty()) continue;
      const auto& values = valuesIt->second;
      const bool pkgAudioOn = RuntimeControls::AudioEnabled(p.id);
      const float pkgAudioVol = float(RuntimeControls::AudioVolume(p.id));
      const bool baseMuted = focusMuted || !pkgAudioOn;

      float pkgSpatialAtten = 1.0f, pkgSpatialPan = 0.0f;
      bool pkgAttenComputed = false;
      auto getPkgSpatial = [&]() noexcept {
        if (!pkgAttenComputed) {
          pkgAttenComputed = true;
          if (mixMode == 1 && ensureCam()) {
            std::array<float, 3> anchorPos{};
            if (RuntimeStage::TryGetPackageNearestAnchorPos(p.id, camPos, anchorPos))
              ComputeSpatialAttenPan(camPos, camRight, anchorPos, maxDist, pkgSpatialAtten, pkgSpatialPan);
          }
        }
      };

      for (const auto& [clipId, clip] : p.shapeAnimations) {
        if (!clip.HasAudio()) continue;
        auto stateIt = player.clips.find(clipId);
        if (stateIt == player.clips.end() || !stateIt->second.playing) continue;
        const auto& playback = stateIt->second;
        const auto* timelineId = player.TimelineOf(clipId);
        bool timelineLoop = false;
        if (timelineId && p.program) {
          if (auto tlIt = p.program->timelines.find(*timelineId); tlIt != p.program->timelines.end()) {
            if (!tlIt->second.stage.empty()) continue;
            timelineLoop = tlIt->second.loop;
          }
        }
        using SP = EiemDirectory::ShapeAnimation::AudioTrack::StoryPolicy;
        using MP = EiemDirectory::ShapeAnimation::AudioTrack::MenuPolicy;
        if ((inStory && clip.audio->inStory == SP::Stop) ||
            (gameSettings.gamePaused && clip.audio->inMenu == MP::Stop)) continue;
        const bool policyPaused = playback.paused ||
                                  (inStory && clip.audio->inStory == SP::Pause) ||
                                  (gameSettings.gamePaused && clip.audio->inMenu == MP::Pause);
        float gAtten = 1.0f, gPan = 0.0f;
        if (mixMode == 1 || clip.audio->spatial != "2d") {
          getPkgSpatial();
          gAtten = pkgSpatialAtten;
          gPan = pkgSpatialPan;
        }
        if (inStory && clip.audio->inStory == SP::Duck) gAtten *= 0.35f;
        const bool isMaster =
            timelineId && p.program && p.program->timelines.count(*timelineId) &&
            p.program->ResolvePlaybackId(p.program->timelines.at(*timelineId).master, player.activeProfile) == clipId;
        desired.push_back({
            StreamKey{{}, p.id, clipId}, p.id, {}, clipId, &(*clip.audio),
            playback.time, ResolveSpeed(p, player, clip, values) * double(clip.audio->pitch),
            clip.loop || timelineLoop, policyPaused,
            isMaster, pkgAudioOn, true, baseMuted, pkgAudioVol, 1.0f, gAtten, gPan,
            playback.activation, playback.activation});
      }
    }

    // 2. Unified StageGroup AnimSessions.
    for (const auto& [sid, session] : eng.sessions) {
      if (session.kind != EiemAnim::SessionKind::StageGroup || !session.stage) continue;
      if (session.syncMaster.has_value() || session.timelineId.empty()) continue;
      if (session.stage->waitingForLead || session.stage->pendingPlacement) continue;
      if (uiModelActive && !RuntimeStage::HasActiveUIPlayback(session.package)) continue;
      auto oIt = RuntimeControls::controlOwners.find(session.package);
      if (oIt == RuntimeControls::controlOwners.end() || !oIt->second || !oIt->second->program) continue;
      const auto& p = *oIt->second;
      auto playerIt = RuntimeControls::animations.find(p.id);
      auto valuesIt = RuntimeControls::variables.find(p.id);
      if (playerIt == RuntimeControls::animations.end() || valuesIt == RuntimeControls::variables.end()) continue;
      const auto& player = playerIt->second;
      const auto& values = valuesIt->second;
      auto tlIt = p.program->timelines.find(session.timelineId);
      if (tlIt == p.program->timelines.end()) continue;

      const bool pkgAudioOn = RuntimeControls::AudioEnabled(p.id);
      const float pkgAudioVol = float(RuntimeControls::AudioVolume(p.id));
      const bool groupAudioOn = session.audioEnabled;
      const float groupAudioVol = float(std::clamp(session.audioVolume, 0.0, 2.0));
      const bool effectiveMuted = focusMuted || !pkgAudioOn || !groupAudioOn;
      float gAtten = 1.0f, gPan = 0.0f;
      if (mixMode == 1 && ensureCam()) {
        std::array<float, 3> gPos{};
        if (RuntimeStage::TryGetSessionAnchorPos(sid, gPos))
          ComputeSpatialAttenPan(camPos, camRight, gPos, maxDist, gAtten, gPan);
      }
      const uint64_t soloPrio = session.activationOrder ? session.activationOrder : ++fallbackOrder;
      const std::string groupTag = "session#" + std::to_string(sid.value);
      for (const auto& rawMember : tlIt->second.clips) {
        const auto clipId = p.program->ResolvePlaybackId(rawMember, player.activeProfile);
        if (clipId.empty()) continue;
        auto clipIt = p.shapeAnimations.find(clipId);
        if (clipIt == p.shapeAnimations.end() || !clipIt->second.HasAudio()) continue;
        const auto& clip = clipIt->second;
        using SP = EiemDirectory::ShapeAnimation::AudioTrack::StoryPolicy;
        using MP = EiemDirectory::ShapeAnimation::AudioTrack::MenuPolicy;
        if ((inStory && clip.audio->inStory == SP::Stop) ||
            (gameSettings.gamePaused && clip.audio->inMenu == MP::Stop)) continue;
        const bool policyPaused = session.clock.paused ||
                                  (inStory && clip.audio->inStory == SP::Pause) ||
                                  (gameSettings.gamePaused && clip.audio->inMenu == MP::Pause);
        float cAtten = gAtten;
        if (inStory && clip.audio->inStory == SP::Duck) cAtten *= 0.35f;
        const bool isMaster =
            !tlIt->second.master.empty() &&
            p.program->ResolvePlaybackId(tlIt->second.master, player.activeProfile) == clipId;
        const double groupSpeed =
            (session.clock.hasCustomSpeed ? session.clock.speed
                                          : ResolveSpeed(p, player, clip, values, &session.timelineId)) *
            double(clip.audio->pitch);
        const bool timelineLongerThanAudio =
            session.clock.duration > 0.0 && clip.duration > 0.0 &&
            session.clock.duration > clip.duration + 0.05;
        const bool audioLoop = timelineLongerThanAudio ? false : (tlIt->second.loop || clip.loop);
        desired.push_back({
            StreamKey{sid, p.id, clipId}, p.id, groupTag, clipId, &(*clip.audio),
            session.clock.time, groupSpeed, audioLoop,
            policyPaused, isMaster, pkgAudioOn, groupAudioOn, effectiveMuted,
            pkgAudioVol, groupAudioVol, cAtten, gPan, session.clock.resetGeneration, soloPrio});
      }
    }
  }

  StreamKey soloKey{};
  uint64_t soloActivation = 0;
  if (mixMode == 2) {
    for (const auto& d : desired) {
      if (!d.pkgAudioOn || !d.groupAudioOn || d.paused) continue;
      if (soloKey.empty() || d.soloPriority >= soloActivation) {
        soloActivation = d.soloPriority;
        soloKey = d.key;
      }
    }
  }

  std::set<StreamKey> aliveKeys;
  for (const auto& d : desired) {
    aliveKeys.insert(d.key);
    float mixAtten = d.spatialAtten;
    if (mixMode == 2 && !soloKey.empty() && d.key != soloKey) mixAtten = 0.0f;
    const double effectiveCursor = d.time + d.audio->offset;
    auto streamIt = streams.find(d.key);
    if (streamIt != streams.end() &&
        (streamIt->second.fingerprint != d.audio->fingerprint ||
         std::fabs(streamIt->second.offset - d.audio->offset) > 1e-4 ||
         streamIt->second.loop != d.loop)) {
      Retire(streamIt);
      streamIt = streams.end();
    }
    if (effectiveCursor < 0.0) {
      if (streamIt != streams.end() && streamIt->second.started) {
        auto& s = streamIt->second;
        if (!s.lastPaused || s.lastTimelineTime + d.audio->offset >= 0.0) {
          s.player->Pause();
          s.player->Seek(d.time);
          s.lastPaused = true;
        }
        s.lastTimelineTime = d.time;
      }
      continue;
    }
    const float targetVol = std::clamp(d.audio->volume * masterVolume * d.pkgAudioVol * d.groupAudioVol * mixAtten, 0.f, 2.f);
    if (streamIt == streams.end()) {
      Stream s;
      s.player = std::make_unique<EiemAudioEngine::Player>(ParseBusName(d.audio->channel));
      s.fingerprint = d.audio->fingerprint;
      s.filePath = d.audio->filePath;
      s.offset = d.audio->offset;
      s.loop = d.loop;
      s.lastVolume = targetVol;
      s.lastPan = d.spatialPan;
      s.lastSpeed = d.speed;
      s.lastMuted = d.effectiveMuted;
      s.lastPaused = d.paused;
      s.lastTimelineTime = d.time;
      s.lastActivation = d.activation;
      s.player->SetMuted(d.effectiveMuted);
      s.player->Start(d.audio->filePath, d.time, d.audio->offset, d.loop, d.speed, targetVol, d.audio->fadeIn, d.spatialPan);
      if (d.paused) s.player->Pause();
      s.started = true;
      streams.emplace(d.key, std::move(s));
      continue;
    }

    auto& s = streamIt->second;
    if (auto err = s.player->Error(); !err.empty() && err != s.lastError) {
      s.lastError = err;
      Log("[AUDIO-PLAYBACK-GAP] mod=%s group=%s clip=%s reason=%s",
          d.pkgId.c_str(), d.groupTag.empty() ? "primary" : d.groupTag.c_str(), d.clipId.c_str(), err.c_str());
    }
    if (s.lastMuted != d.effectiveMuted) { s.player->SetMuted(d.effectiveMuted); s.lastMuted = d.effectiveMuted; }
    if (std::fabs(s.lastVolume - targetVol) > 1e-4f || std::fabs(s.lastPan - d.spatialPan) > 1e-3f) {
      s.player->SetVolumeAndPan(targetVol, d.spatialPan);
      s.lastVolume = targetVol;
      s.lastPan = d.spatialPan;
    }
    if (std::fabs(s.lastSpeed - d.speed) > 1e-4) { s.player->SetSpeed(d.speed); s.lastSpeed = d.speed; }
    if (s.lastPaused != d.paused) {
      if (d.paused) s.player->Pause();
      else s.player->Resume();
      s.lastPaused = d.paused;
    }
    const bool activationChanged = (s.lastActivation != 0 && s.lastActivation != d.activation);
    s.lastActivation = d.activation;
    if (d.paused) {
      if (activationChanged || std::fabs(d.time - s.lastTimelineTime) > 0.03) s.player->Seek(d.time);
    } else if (activationChanged || (d.isMaster && d.time + 0.25 < s.lastTimelineTime)) {
      s.player->Seek(d.time);
    } else if (!d.isMaster &&
               (!s.player->Finished() || (d.time < s.lastTimelineTime && effectiveCursor < s.player->Duration()))) {
      double actualSec = 0.0;
      if (s.player->QueryMediaTime(actualSec) && std::fabs(actualSec - d.time) > 0.15)
        s.player->Seek(d.time);
    }
    s.lastTimelineTime = d.time;
    wantMuteBgm |= d.audio->muteGameBgm && !d.paused && !d.effectiveMuted && targetVol > 1e-3f &&
                   s.player->Playing() && s.player->OutputRunning() && !s.player->Paused();
  }

  for (auto it = streams.begin(); it != streams.end();) {
    if (!aliveKeys.count(it->first)) it = Retire(it);
    else ++it;
  }
  SetGameBgmMuted(wantMuteBgm);
}

void InstallOptional(void** assemblies, size_t count) noexcept {
  // Enable the 500ms main-thread stall auto-mute watchdog in the live game runtime.
  EiemAudioEngine::Mixer::Instance().SetWatchdogEnabled(true);

  try {
    auto instance = FindClass("Beyond.Gameplay", "GameInstance", assemblies, count);
    auto manager = FindClass("Beyond.Gameplay.Audio", "AudioManager", assemblies, count);
    auto music = FindClass("Beyond.Gameplay.Audio", "AudioMusicSystem", assemblies, count);
    Require(instance && manager && music, "game audio classes unavailable");
    BgmApi next;
    next.audioManager = FullResourceReload::BindObjectField(instance, "audioManager", "Beyond.Gameplay.Audio.AudioManager");
    Require(next.audioManager.isStatic || FullResourceReload::api.instance, "GameInstance getter unavailable");
    next.getMusic = Exact(manager, "get_music", {}, "Beyond.Gameplay.Audio.AudioMusicSystem", false);
    next.muteMusic = Exact(music, "MuteMusic", {"System.String"}, "System.Void", false);
    next.unmuteMusic = Exact(music, "UnmuteMusic", {"System.String"}, "System.Void", false);
    Require(next.getMusic && next.muteMusic && next.unmuteMusic, "exact instance audio methods unavailable");
    next.isUnityObject = FullResourceReload::InheritsClass(music, "UnityEngine", "Object");
    bgmApi = next;
    Log("[AUDIO-BGM-MUTE-READY] static=0 unityObj=%d", int(next.isUnityObject));
  } catch (const std::exception& error) {
    Log("[AUDIO-BGM-MUTE] unavailable reason=%s", error.what());
  }

  // Optional Beyond.GameSetting volume & UnityEngine.Time.timeScale observers.
  try {
    auto bindVol = [](void* cls, const char* name, bool& isInt) -> void* {
      if (auto m = Exact(cls, name, {}, "System.Int32", true)) { isInt = true; return m; }
      if (auto m = Exact(cls, name, {}, "System.Single", true)) { isInt = false; return m; }
      return nullptr;
    };
    if (auto gs = FindClass("Beyond", "GameSetting", assemblies, count)) {
      gameSettings.getGlobal = bindVol(gs, "get_audioGlobalVolume", gameSettings.globalIsInt);
      gameSettings.getMusic = bindVol(gs, "get_audioMusicVolume", gameSettings.musicIsInt);
      gameSettings.getSfx = bindVol(gs, "get_audioSfxVolume", gameSettings.sfxIsInt);
      gameSettings.getVoice = bindVol(gs, "get_audioVoiceVolume", gameSettings.voiceIsInt);
      gameSettings.getSuspendUnfocused = Exact(gs, "get_audioSuspendUnfocused", {}, "System.Boolean", true);
    }
    if (auto timeCls = FindClass("UnityEngine", "Time", assemblies, count)) {
      gameSettings.getTimeScale = Exact(timeCls, "get_timeScale", {}, "System.Single", true);
    }
    Log("[AUDIO-GAME-SETTING-READY] global=%d music=%d sfx=%d voice=%d timeScale=%d",
        int(gameSettings.getGlobal != nullptr), int(gameSettings.getMusic != nullptr),
        int(gameSettings.getSfx != nullptr), int(gameSettings.getVoice != nullptr),
        int(gameSettings.getTimeScale != nullptr));
  } catch (...) {}
}
}  // namespace RuntimeAudio
} // namespace Entry
