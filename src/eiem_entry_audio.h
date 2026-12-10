#pragma once

// Runtime adapter for author-authored [Audio...] clips (script_version=3).
// Drives Windows WASAPI + WAV/MediaFoundation players via EiemAudioEngine::Player,
// pushes IAudioClock hardware media time into timelines declaring master=<AudioId>,
// and optionally mutes game BGM via Beyond.Gameplay.Audio.AudioMusicSystem if available.
namespace RuntimeAudio {
using RuntimeShapes::Call;
using RuntimeShapes::Ref;

struct BgmApi {
  FullResourceReload::ObjectField audioManager;
  void* getMusic = nullptr;
  void* muteMusic = nullptr;
  void* unmuteMusic = nullptr;
  bool isUnityObject = false;
} bgmApi;
Ref mutedMusic;
bool bgmFailureLogged = false;

struct Stream {
  std::unique_ptr<EiemAudioEngine::Player> player;
  std::string fingerprint;
  std::filesystem::path filePath;
  bool started = false;
  bool lastPaused = false;
  double lastTimelineTime = -1.0;
  double lastSpeed = 1.0;
  float lastVolume = -1.f;
  bool lastMuted = false;
  std::string lastError;
};

using StreamKey = std::pair<std::string, std::string>;
std::map<StreamKey, Stream> streams;
std::vector<std::unique_ptr<EiemAudioEngine::Player>> retiring;

auto Retire(decltype(streams)::iterator it) {
  auto& player=it->second.player;
  if(player) {
    player->SetMuted(true);
    player->RequestShutdown();
    retiring.push_back(std::move(player));
  }
  return streams.erase(it);
}

bool Blocked() noexcept {
  return !active.load(std::memory_order_relaxed) ||
         RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed) ||
         RuntimeControls::panel.stopping.load(std::memory_order_relaxed) ||
         RuntimeControls::ProtectNativeAnimation() ||
         RuntimeStage::IsInLoadingOrTransition();
}

void SetGameBgmMuted(bool wantMuted) noexcept {
  if (!bgmApi.getMusic || !RuntimeShapes::managedAlive || !RuntimeShapes::Main()) return;
  if (!wantMuted && !mutedMusic.handle) return;
  static int lastVerifyFrame = -1000;
  const int curFrame = RuntimeShapes::lastFrame;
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
    if (!bgmFailureLogged) Log("[AUDIO-BGM-MUTE-GAP] muted=%d reason=%s", int(wantMuted), error.what());
    bgmFailureLogged = true;
  }
}

void YieldToGame() noexcept {
  while(!streams.empty()) Retire(streams.begin());
  SetGameBgmMuted(false);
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

// Shared hardware clock reader for both primary and extra stage playback groups.
bool QueryMasterStreamTime(const StreamKey& key, double timelineDuration, bool loop,
                           double& mediaTimelineSec) noexcept {
  auto streamIt = streams.find(key);
  if (streamIt == streams.end() || !streamIt->second.started || !streamIt->second.player) return false;
  auto& entry = streamIt->second;
  if (entry.player->Paused()) return false;
  if (entry.player->Playing()) return entry.player->QueryMediaTime(mediaTimelineSec);
  // A shorter audio track hands back to the frame clock. A drained track at
  // the end of a non-looping timeline has one final authoritative position.
  return !loop && entry.player->Finished() && entry.player->QueryMediaTime(mediaTimelineSec) &&
         mediaTimelineSec >= timelineDuration;
}

// Called BEFORE RuntimeControls::AdvanceAnimations so timelines with master=<AudioId>
// lock directly to the WASAPI hardware IAudioClock instead of drifting on frame dt.
void SyncMasterClocks() noexcept {
  if(!retiring.empty()) retiring.erase(std::remove_if(retiring.begin(),retiring.end(),
    [](const auto& player){return player->WorkerExited();}),retiring.end());
  if (Blocked()) {
    YieldToGame();
    return;
  }
  if (streams.empty() || !RuntimeControls::controlGraph) return;
  bool stopped = false;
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
      if (defIt == p.program->timelines.end() || defIt->second.master.empty()) continue;
      const auto masterClip = p.program->ResolvePlaybackId(defIt->second.master, player.activeProfile);
      double mediaTimelineSec = 0.0;
      if (masterClip.empty() || !QueryMasterStreamTime({p.id, masterClip}, player.TimelinePosition(timelineId).second,
                                                       defIt->second.loop, mediaTimelineSec)) continue;
      try {
        stopped |= RuntimeControls::SyncAudioTimeline(index, timelineId, mediaTimelineSec);
      } catch (const std::exception& error) {
        Log("[AUDIO-SYNC-GAP] mod=%s timeline=%s reason=%s",
            p.id.c_str(), timelineId.c_str(), error.what());
      }
    }
    for (auto& [gKey, clock] : RuntimeStage::extraGroupClocks) {
      if (gKey.first != p.id || clock.timelineId.empty()) continue;
      if (clock.seekPending) {
        const std::string prefix = gKey.second + "|";
        for (auto& [sk, st] : streams) {
          if (sk.first == p.id && sk.second.rfind(prefix, 0) == 0 && st.started && st.player) {
            st.player->Seek(clock.time);
            st.lastTimelineTime = clock.time;
          }
        }
        clock.seekPending = false;
        clock.audioSynced = true;
        continue;
      }
      if (clock.paused) continue;
      auto defIt = p.program->timelines.find(clock.timelineId);
      if (defIt == p.program->timelines.end() || defIt->second.master.empty()) continue;
      const auto masterClip = p.program->ResolvePlaybackId(defIt->second.master, player.activeProfile);
      double mediaTimelineSec = 0.0;
      if (masterClip.empty() || !QueryMasterStreamTime({p.id, gKey.second + "|" + masterClip}, clock.duration,
                                                       defIt->second.loop, mediaTimelineSec)) continue;
      if (clock.duration > 0.0) {
        mediaTimelineSec = defIt->second.loop
            ? std::fmod(std::max(0.0, mediaTimelineSec), clock.duration)
            : std::clamp(mediaTimelineSec, 0.0, clock.duration);
      }
      clock.time = mediaTimelineSec;
      clock.audioSynced = true;
    }
  }
  if (stopped) {
    try { RuntimeControls::PublishPanelPlayback(true); }
    catch (const std::exception& error) { Log("[AUDIO-SYNC-GAP] panel=%s", error.what()); }
  }
}

float ComputeDistanceAttenuation(const std::array<float, 3>& camPos,
                                 const std::array<float, 3>& anchorPos,
                                 float maxDist) noexcept {
  const float dx = anchorPos[0] - camPos[0];
  const float dy = anchorPos[1] - camPos[1];
  const float dz = anchorPos[2] - camPos[2];
  const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
  constexpr float kNearDist = 3.0f;
  const float farDist = std::clamp(maxDist, 5.0f, 60.0f);
  if (dist <= kNearDist) return 1.0f;
  if (dist >= farDist) return 0.0f;
  const float u = (dist - kNearDist) / (farDist - kNearDist);
  const float rem = 1.0f - u;
  return rem * rem;
}

void Frame(bool focused) noexcept {
  if (streams.empty() && RuntimeStage::extraGroupClocks.empty()) {
    bool anyPlaying = false;
    for (const auto& [pkgId, player] : RuntimeControls::animations) {
      if (player.HasActivePlayback()) { anyPlaying = true; break; }
    }
    if (!anyPlaying) { SetGameBgmMuted(false); return; }
  }
  if (Blocked()) {
    YieldToGame();
    return;
  }
  const auto config = settings.Get();
  const float masterVolume = std::clamp(config.audioVolume, 0.f, 2.f);
  const bool focusMuted = config.audioMuteUnfocused && !focused;
  const int mixMode = RuntimeControls::stageAudioMixMode;
  const float maxDist = float(std::clamp(RuntimeControls::stageAudioMaxDist, 5.0, 60.0));
  std::array<float, 3> camPos{0.f, 0.f, 0.f}, camFwd{0.f, 0.f, 1.f}, camRight{1.f, 0.f, 0.f};
  bool camQueried = false;
  bool hasCam = false;
  auto ensureCam = [&]() noexcept -> bool {
    if (!camQueried) {
      camQueried = true;
      hasCam = (mixMode == 1) && RuntimeStage::TryGetCameraTransform(camPos, camFwd, camRight);
    }
    return hasCam;
  };

  // Unified descriptor for both primary (Group 0) and extra stage playback groups.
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
    uint64_t activation = 0;
  };
  std::vector<DesiredStream> desired;

  if (RuntimeControls::controlGraph) {
    const bool uiModelActive = RuntimeStage::HasActiveUIModel();
    uint64_t fallbackOrder = 0;
    for (const auto& p : *RuntimeControls::controlGraph) {
      if (RuntimeStage::IsPackageWaitingForLead(p.id)) continue;
      if (uiModelActive && RuntimeStage::HasStagePackage(p.id) && !RuntimeStage::HasActiveUIPlayback(p.id)) continue;
      auto playerIt = RuntimeControls::animations.find(p.id);
      auto valuesIt = RuntimeControls::variables.find(p.id);
      if (playerIt == RuntimeControls::animations.end() || valuesIt == RuntimeControls::variables.end()) continue;
      const auto& player = playerIt->second;
      const auto& values = valuesIt->second;
      const bool pkgAudioOn = RuntimeControls::AudioEnabled(p.id);
      const float pkgAudioVol = float(RuntimeControls::AudioVolume(p.id));
      const bool baseMuted = focusMuted || !pkgAudioOn;

      float pkgSpatialAtten = 1.0f;
      bool pkgAttenComputed = false;
      auto getPkgSpatialAtten = [&]() noexcept -> float {
        if (!pkgAttenComputed) {
          pkgAttenComputed = true;
          if (mixMode == 1 && ensureCam()) {
            std::array<float, 3> anchorPos{};
            if (RuntimeStage::TryGetPackageNearestAnchorPos(p.id, camPos, anchorPos))
              pkgSpatialAtten = ComputeDistanceAttenuation(camPos, anchorPos, maxDist);
          }
        }
        return pkgSpatialAtten;
      };

      for (const auto& [clipId, clip] : p.shapeAnimations) {
        if (!clip.HasAudio()) continue;
        auto stateIt = player.clips.find(clipId);
        if (stateIt == player.clips.end() || !stateIt->second.playing) continue;
        const auto& playback = stateIt->second;
        const auto* timelineId = player.TimelineOf(clipId);
        std::string groupStageId;
        bool timelineLoop = false;
        if (timelineId && p.program) {
          if (auto tlIt = p.program->timelines.find(*timelineId); tlIt != p.program->timelines.end()) {
            groupStageId = tlIt->second.stage;
            timelineLoop = tlIt->second.loop;
          }
        }
        if (!groupStageId.empty()) {
          if (auto wIt = RuntimeControls::stageWaitingForLead.find({p.id, groupStageId});
              wIt != RuntimeControls::stageWaitingForLead.end() && wIt->second)
            continue;
        }
        const bool groupAudioOn = RuntimeControls::StageGroupAudioEnabled(p.id, groupStageId);
        const float groupAudioVol = float(RuntimeControls::StageGroupAudioVolume(p.id, groupStageId));
        const bool effectiveMuted = baseMuted || !groupAudioOn;
        float gAtten = 1.0f;
        if (mixMode == 1 && ensureCam()) {
          std::array<float, 3> gPos{};
          if (!groupStageId.empty() && RuntimeStage::TryGetStageGroupAnchorPos(p.id, groupStageId, gPos))
            gAtten = ComputeDistanceAttenuation(camPos, gPos, maxDist);
          else
            gAtten = getPkgSpatialAtten();
        }
        const bool isMaster =
            timelineId && p.program && p.program->timelines.count(*timelineId) &&
            p.program->ResolvePlaybackId(p.program->timelines.at(*timelineId).master, player.activeProfile) == clipId;
        uint64_t act = !groupStageId.empty() ? RuntimeControls::StageGroupActivation(p.id, groupStageId) : 0;
        if (act == 0) act = playback.activation;
        desired.push_back({
            {p.id, clipId}, p.id, {}, clipId, &(*clip.audio),
            playback.time, ResolveSpeed(p, player, clip, values), clip.loop || timelineLoop, playback.paused,
            isMaster, pkgAudioOn, groupAudioOn, effectiveMuted, pkgAudioVol, groupAudioVol, gAtten,
            act});
      }

      if (p.program) {
        for (const auto& [gKey, clock] : RuntimeStage::extraGroupClocks) {
          if (gKey.first != p.id || clock.timelineId.empty()) continue;
          if (auto wIt = RuntimeControls::stageWaitingForLead.find(gKey);
              wIt != RuntimeControls::stageWaitingForLead.end() && wIt->second)
            continue;
          auto tlIt = p.program->timelines.find(clock.timelineId);
          if (tlIt == p.program->timelines.end()) continue;
          const bool groupAudioOn = RuntimeControls::StageGroupAudioEnabled(p.id, gKey.second);
          const float groupAudioVol = float(RuntimeControls::StageGroupAudioVolume(p.id, gKey.second));
          const bool effectiveMuted = baseMuted || !groupAudioOn;
          float gAtten = 1.0f;
          if (mixMode == 1 && ensureCam()) {
            std::array<float, 3> gPos{};
            if (RuntimeStage::TryGetStageGroupAnchorPos(p.id, gKey.second, gPos))
              gAtten = ComputeDistanceAttenuation(camPos, gPos, maxDist);
          }
          uint64_t act = RuntimeControls::StageGroupActivation(p.id, gKey.second);
          if (act == 0) act = ++fallbackOrder;
          for (const auto& rawMember : tlIt->second.clips) {
            const auto clipId = p.program->ResolvePlaybackId(rawMember, player.activeProfile);
            if (clipId.empty()) continue;
            auto clipIt = p.shapeAnimations.find(clipId);
            if (clipIt == p.shapeAnimations.end() || !clipIt->second.HasAudio()) continue;
            const auto& clip = clipIt->second;
            const bool isMaster =
                !tlIt->second.master.empty() &&
                p.program->ResolvePlaybackId(tlIt->second.master, player.activeProfile) == clipId;
            desired.push_back({
                {p.id, gKey.second + "|" + clipId}, p.id, gKey.second, clipId, &(*clip.audio),
                clock.time, ResolveSpeed(p, player, clip, values, &clock.timelineId), tlIt->second.loop || clip.loop,
                clock.paused, isMaster, pkgAudioOn, groupAudioOn, effectiveMuted, pkgAudioVol, groupAudioVol, gAtten,
                act});
          }
        }
      }
    }
  }

  // Solo mode (mixMode == 2): single highest-activation unmuted playing stream across ALL groups.
  StreamKey soloKey{};
  uint64_t soloActivation = 0;
  if (mixMode == 2) {
    for (const auto& d : desired) {
      if (!d.pkgAudioOn || !d.groupAudioOn || d.paused) continue;
      if (soloKey.first.empty() || d.activation >= soloActivation) {
        soloActivation = d.activation;
        soloKey = d.key;
      }
    }
  }

  std::set<StreamKey> aliveKeys;
  bool wantMuteBgm = false;
  for (const auto& d : desired) {
    aliveKeys.insert(d.key);
    float mixAtten = d.spatialAtten;
    if (mixMode == 2 && !soloKey.first.empty() && d.key != soloKey) mixAtten = 0.0f;
    const double effectiveCursor = d.time + d.audio->offset;
    auto streamIt = streams.find(d.key);
    if (streamIt != streams.end() && streamIt->second.fingerprint != d.audio->fingerprint) {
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
      s.player = std::make_unique<EiemAudioEngine::Player>();
      s.fingerprint = d.audio->fingerprint;
      s.filePath = d.audio->filePath;
      s.lastVolume = targetVol;
      s.lastSpeed = d.speed;
      s.lastMuted = d.effectiveMuted;
      s.lastPaused = d.paused;
      s.lastTimelineTime = d.time;
      s.player->SetMuted(d.effectiveMuted);
      s.player->Start(d.audio->filePath, d.time, d.audio->offset, d.loop, d.speed, targetVol);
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
    if (std::fabs(s.lastVolume - targetVol) > 1e-4f) { s.player->SetVolume(targetVol); s.lastVolume = targetVol; }
    if (std::fabs(s.lastSpeed - d.speed) > 1e-4) { s.player->SetSpeed(d.speed); s.lastSpeed = d.speed; }
    if (s.lastPaused != d.paused) {
      if (d.paused) s.player->Pause();
      else s.player->Resume();
      s.lastPaused = d.paused;
    }
    if (d.paused) {
      if (std::fabs(d.time - s.lastTimelineTime) > 0.03) s.player->Seek(d.time);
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
}
}  // namespace RuntimeAudio
