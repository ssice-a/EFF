#pragma once
#include "eiem_resource_directory.h"
#include "eiem_sampled_animation.h"
#include "eiem_author_bone_animation.h"
#include <utility>
namespace EiemShapeAnimation {
using Playback=EiemSampledAnimation::Playback;
inline std::atomic<uint64_t> activationCounter{0};
using BoneTarget=std::pair<std::string,std::string>;
using TransformTarget=std::pair<std::string,std::string>;
struct Player {
 std::map<std::string,Playback> clips;
 std::map<std::string,double> output;
 std::map<BoneTarget,EiemAuthorBoneAnimation::TransformSample> boneOutput;
 std::map<TransformTarget,EiemAuthorBoneAnimation::TransformSample> transformOutput;
 std::map<std::string,std::set<std::string>> conflicts;
 std::map<std::string,std::set<std::string>> ownedTracks,trackOwners;
 std::map<std::string,std::set<TransformTarget>> ownedTransforms;
 std::map<std::string,std::set<std::string>> bonePaths;
 std::map<std::string,std::set<std::string>> gameBonePaths;
 std::set<std::string> gameShapeVariables;
 std::set<std::string> faceSkeletons;
 std::string faceClip;
 std::string gameClip;
 std::string cameraClip;
 struct CameraOutput {
  std::string clip;
  std::string stage;
  uint64_t activation=0;
  EiemCameraAnimation::Pose pose{};
  std::string space="stage";
  float heightRef=0.f;
  EiemCameraAnimation::HeightScaleMode heightScaleMode=EiemCameraAnimation::HeightScaleMode::Uniform;
  std::shared_ptr<const EiemAnimationSamples::Data> curveOwner;
  const EiemCameraAnimation::CurveData* curve=nullptr;
  double timeSec=0.0;
 };
 std::optional<CameraOutput> cameraOutput;
 std::string selectedGroup;
 std::string activeProfile;
 std::map<std::string,std::string> slotProfiles;
 std::map<std::string,std::string> slotGameClips;
 std::map<std::string,std::string> slotFaceClips;
 std::map<std::string,std::string> slotActiveClips;
 bool HasActivePlayback() const noexcept {
  return !active.empty()||!timelines.empty()||!gameClip.empty()||!slotActiveClips.empty();
 }
 bool IsIdle() const noexcept {
  return active.empty()&&timelines.empty()&&sampleLeases.empty()&&
         pausedSampleClips.empty()&&overlayLeases.empty()&&pendingBones.empty();
 }
private:
 // IDs, not pointers, survive candidate copies, swaps and F10 publication.
 std::set<std::string> active;
 size_t lastVisited=0;
 struct SampleLease {std::shared_ptr<const EiemAnimationSamples::Source> source;std::shared_ptr<const EiemAnimationSamples::Data> data;};
 std::map<std::string,SampleLease> sampleLeases;
 struct BoneCandidate {
  std::string clip;
  size_t track;
  std::shared_ptr<const EiemAnimationSamples::Source> source;
 };
 struct BoneSlot {BoneTarget target;std::vector<BoneCandidate> candidates;};
 struct BoneBinding {size_t slot,candidate,track;};
 struct BoneTopology {
  std::vector<BoneSlot> slots;
  std::map<std::string,std::vector<BoneBinding>> bindings;
 };
 // Transactional Player copies share immutable indexes and source descriptors,
 // never pointers into a Package or another Player's mutable playback state.
 std::shared_ptr<const BoneTopology> boneTopology;
 std::vector<std::vector<size_t>> bonePlayingCandidates;
 std::vector<size_t> boneWinners;
 std::vector<bool> boneDirty;
 std::vector<size_t> pendingBones;
 std::map<std::string,bool> samplesActive;
 std::set<std::string> pausedSampleClips;
 size_t lastBoneSamples=0;
 struct TimelineState {
  Playback clock;
  double duration=0;
  size_t members=0;
  bool externalSynced=false;
  bool seekPending=false;
  std::vector<std::string> resolvedClips;
  std::map<std::string,std::string> resolvedSlotClips;
 };
 std::map<std::string,TimelineState> timelines;
 std::map<std::string,std::string> timelineStages; // timelineId -> stageId (empty if non-stage)
 std::map<std::string,std::set<std::string>> clipTimelines; // clipId -> set of active timelineIds sharing it
 std::map<std::string,std::string> activeVariants;
 std::map<std::string,std::set<std::string>> clipSlots; // clipId -> set of ScopedSlotKeys using it
 std::map<std::string,std::string> scopedSlotActiveClips; // ScopedSlotKey -> clipId
 std::set<std::string> activeCameraClips;
 std::map<std::string,SampleLease> overlayLeases;

 static std::string ScopedSlotKey(const std::string& stageId,const std::string& slotId){
  return (!stageId.empty()&&!slotId.empty())?(stageId+"@"+slotId):slotId;
 }
 static std::string BareSlotId(const std::string& scopedKey){
  const auto at=scopedKey.find('@');
  return at==std::string::npos?scopedKey:scopedKey.substr(at+1);
 }
 void SyncBareSlotActive(const std::string& bareSlot){
  if(bareSlot.empty())return;
  for(auto it=scopedSlotActiveClips.rbegin();it!=scopedSlotActiveClips.rend();++it){
   if(BareSlotId(it->first)==bareSlot){
    slotActiveClips[bareSlot]=it->second;
    return;
   }
  }
  slotActiveClips.erase(bareSlot);
 }
 const std::string& ProfileForSlot(const std::string& slotId,const std::string& stageId={})const{
  if(!slotId.empty()){
   if(!stageId.empty()){
    if(auto it=slotProfiles.find(ScopedSlotKey(stageId,slotId));it!=slotProfiles.end())return it->second;
   }
   if(auto it=slotProfiles.find(slotId);it!=slotProfiles.end())return it->second;
  }
  return activeProfile;
 }
 static std::vector<std::string> MemberSlots(const EiemControlProgram::Program::Timeline& def,const std::string& rawMember){
  std::vector<std::string> result;
  for(const auto& [slotId,cid]:def.slotClips)if(cid==rawMember)result.push_back(slotId);
  return result;
 }
 void ResolveTimelineMembers(const EiemControlProgram::Program& prog,
                             const EiemControlProgram::Program::Timeline& def,
                             std::vector<std::string>& outClips,
                             std::map<std::string,std::string>& outSlotClips)const{
  outClips.clear();
  outSlotClips.clear();
  std::set<std::string> seen;
  for(const auto& [slotId,rawMember]:def.slotClips){
   auto resolved=prog.ResolvePlaybackId(rawMember,ProfileForSlot(slotId,def.stage));
   if(resolved.empty())continue;
   outSlotClips[slotId]=resolved;
   if(seen.insert(resolved).second)outClips.push_back(resolved);
  }
  for(const auto& rawMember:def.clips){
   if(!MemberSlots(def,rawMember).empty())continue;
   auto resolved=prog.ResolvePlaybackId(rawMember,activeProfile);
   if(resolved.empty())continue;
   if(seen.insert(resolved).second)outClips.push_back(resolved);
  }
 }

 double ClipSpeed(const EiemDirectory::ShapeAnimation& clip,const EiemVariables& values)const{
  return clip.speedVariable.empty()?clip.speed:values.at(clip.speedVariable);
 }
 double TimelineSpeed(const EiemDirectory::Package& p,const TimelineState& state,const EiemVariables& values)const{
  for(const auto& member:state.resolvedClips){
   const auto& clip=p.shapeAnimations.at(member);
   if(!clip.speedVariable.empty())return values.at(clip.speedVariable);
  }
  return 1.0;
 }

 void SetPaused(const EiemDirectory::ShapeAnimation& clip,bool paused) {
  clips.at(clip.id).paused=paused;
  if(clip.gameClock)return;
  if(paused) {
   active.erase(clip.id);
   if(clip.sampleSource)pausedSampleClips.insert(clip.id);
  }else{
   if(!clipTimelines.count(clip.id))active.insert(clip.id);
   pausedSampleClips.erase(clip.id);
  }
 }
 void DetachTimeline(const std::string& id) {
  auto member=clipTimelines.find(id);
  if(member==clipTimelines.end())return;
  const auto tlIds=member->second;
  clipTimelines.erase(member);
  for(const auto& tlId:tlIds){
   auto timeline=timelines.find(tlId);
   if(timeline!=timelines.end()){
    auto& resolved=timeline->second.resolvedClips;
    resolved.erase(std::remove(resolved.begin(),resolved.end(),id),resolved.end());
    if(--timeline->second.members==0){timelines.erase(timeline);timelineStages.erase(tlId);}
   }
  }
 }
 void DetachClipFromTimeline(const std::string& clipId,const std::string& tlId) {
  auto it=clipTimelines.find(clipId);
  if(it==clipTimelines.end())return;
  it->second.erase(tlId);
  if(it->second.empty())clipTimelines.erase(it);
 }
 bool ClipInTimeline(const std::string& clipId,const std::string& tlId) const {
  auto it=clipTimelines.find(clipId);
  return it!=clipTimelines.end()&&it->second.count(tlId)!=0;
 }
 void SampleTimeline(const EiemDirectory::Package& p,const std::string& id,const TimelineState& timeline) {
  for(const auto& member:timeline.resolvedClips) {
   if(!ClipInTimeline(member,id))continue;
   const auto& clip=p.shapeAnimations.at(member);
   const auto time=timeline.clock.time;
   clips.at(member).time=(clip.loop&&clip.duration>0.0&&clip.duration<timeline.duration)?
     std::fmod(time,clip.duration):(clip.duration>0.0?std::min(time,clip.duration):time);
   Evaluate(clip);
  }
 }
 void SetTimelinePaused(const EiemDirectory::Package& p,const std::string& id,bool paused) {
  auto& timeline=timelines.at(id);
  timeline.clock.paused=paused;
  for(const auto& member:timeline.resolvedClips){
   if(!ClipInTimeline(member,id))continue;
   auto it=clipTimelines.find(member);
   const bool sharedActive=paused&&it!=clipTimelines.end()&&std::any_of(it->second.begin(),it->second.end(),[&](const std::string& other){
    return other!=id&&timelines.count(other)&&!timelines.at(other).clock.paused;
   });
   if(!sharedActive)SetPaused(p.shapeAnimations.at(member),paused);
  }
 }

 void RefreshBoneOwners(const std::string& id) {
  const bool playing=clips.at(id).playing;
  for(const auto& binding:boneTopology->bindings.at(id)) {
   const auto& slot=boneTopology->slots[binding.slot];
   auto& candidates=bonePlayingCandidates[binding.slot];
   const auto found=std::find(candidates.begin(),candidates.end(),binding.candidate);
   if(playing&&found==candidates.end())candidates.push_back(binding.candidate);
   else if(!playing&&found!=candidates.end())candidates.erase(found);
   size_t winner=SIZE_MAX;
   uint64_t activation=0;
   // Dormant declarations never participate in playback ownership scans.
   for(size_t i:candidates) {
    const auto& candidate=slot.candidates[i];
    const auto& state=clips.at(candidate.clip);
    if(state.playing&&(!candidate.source||candidate.source->Active())&&
       (winner==SIZE_MAX||state.activation>activation)) {
     winner=i;
     activation=state.activation;
    }
   }
   if(boneWinners[binding.slot]==winner)continue;
   boneWinners[binding.slot]=winner;
   if(winner==SIZE_MAX) {
    boneOutput.erase(slot.target);
    boneDirty[binding.slot]=false;
   }else if(!boneDirty[binding.slot]) {
    pendingBones.push_back(binding.slot);
    boneDirty[binding.slot]=true;
   }
  }
 }
 void RefreshSampleActivity(const EiemDirectory::ShapeAnimation& clip) {
  auto& available=samplesActive.at(clip.id);
  if(available==clip.SamplesActive())return;
  available=clip.SamplesActive();
  RefreshBoneOwners(clip.id);
 }
 void SampleBone(size_t slot,const EiemDirectory::ShapeAnimation& clip,size_t track,
                 const EiemAnimationSamples::Data* data) {
  boneOutput[boneTopology->slots[slot].target]=EiemAuthorBoneAnimation::Sample(
    clip.BoneSamples(clip.boneTracks[track],data),clips.at(clip.id).time/clip.duration);
  boneDirty[slot]=false;
  ++lastBoneSamples;
 }
 void StopId(const std::string& id) {
  auto& state=clips.at(id);
  if(!state.playing)return;
  state.playing=state.paused=false;
  state.time=0;
  active.erase(id);
  DetachTimeline(id);
  for(auto it=activeVariants.begin();it!=activeVariants.end();)
   if(it->second==id)it=activeVariants.erase(it); else ++it;
  clipSlots.erase(id);
  activeCameraClips.erase(id);
  std::set<std::string> touchedBareSlots;
  for(auto it=scopedSlotActiveClips.begin();it!=scopedSlotActiveClips.end();)
   if(it->second==id){touchedBareSlots.insert(BareSlotId(it->first));it=scopedSlotActiveClips.erase(it);} else ++it;
  for(const auto& bare:touchedBareSlots)SyncBareSlotActive(bare);
  for(auto it=slotActiveClips.begin();it!=slotActiveClips.end();)
   if(it->second==id)it=slotActiveClips.erase(it); else ++it;
  for(auto it=slotGameClips.begin();it!=slotGameClips.end();)
   if(it->second==id)it=slotGameClips.erase(it); else ++it;
  for(auto it=slotFaceClips.begin();it!=slotFaceClips.end();)
   if(it->second==id)it=slotFaceClips.erase(it); else ++it;
  pausedSampleClips.erase(id);
  sampleLeases.erase(id);
  for(const auto& track:ownedTracks.at(id))output.erase(track);
  for(const auto& transform:ownedTransforms.at(id))transformOutput.erase(transform);
  RefreshBoneOwners(id);
  // Play may pass gameClip, faceClip or cameraClip itself as the ID.
  const bool clearGame=gameClip==id,clearFace=faceClip==id,clearCamera=cameraClip==id;
  if(clearGame){
   gameClip.clear();
   if(auto it=slotGameClips.find("");it!=slotGameClips.end())gameClip=it->second;
   else if(!slotGameClips.empty())gameClip=slotGameClips.begin()->second;
  }
  if(clearFace){
   faceClip.clear();
   if(auto it=slotFaceClips.find("");it!=slotFaceClips.end())faceClip=it->second;
   else if(!slotFaceClips.empty())faceClip=slotFaceClips.begin()->second;
  }
  if(clearCamera){
   cameraClip.clear();cameraOutput.reset();
   uint64_t bestAct=0;
   for(const auto& cid:activeCameraClips){
    auto cit=clips.find(cid);
    if(cit!=clips.end()&&cit->second.playing&&cit->second.activation>=bestAct){
     bestAct=cit->second.activation;
     cameraClip=cid;
    }
   }
  }
 }
public:
 static bool Compatible(const EiemDirectory::ShapeAnimation& x,const EiemDirectory::ShapeAnimation& y){
  if(x.duration!=y.duration||x.loop!=y.loop||x.gameClock!=y.gameClock||x.clipClock!=y.clipClock||x.speedVariable!=y.speedVariable||x.tracks!=y.tracks||x.boneTracks.size()!=y.boneTracks.size()||x.transformTracks.size()!=y.transformTracks.size()||x.faceTracks.size()!=y.faceTracks.size()||x.parentBoneSchedule!=y.parentBoneSchedule||x.scalarChannels!=y.scalarChannels||x.nativeOutputs.size()!=y.nativeOutputs.size()||x.HasCamera()!=y.HasCamera()||x.HasAudio()!=y.HasAudio())return false;
  for(size_t i=0;i<x.nativeOutputs.size();++i){const auto& u=x.nativeOutputs[i];const auto& v=y.nativeOutputs[i];if(u.hierarchy!=v.hierarchy||u.file!=v.file||u.asset!=v.asset||u.revision!=v.revision)return false;}
  if(bool(x.sampleSource)!=bool(y.sampleSource)||(x.sampleSource&&x.sampleSource->identity!=y.sampleSource->identity))return false;
  for(size_t i=0;i<x.boneTracks.size();++i){const auto& u=x.boneTracks[i];const auto& v=y.boneTracks[i];if(u.skeleton!=v.skeleton||u.path!=v.path||u.samples!=v.samples||u.channel!=v.channel||u.node!=v.node)return false;}
  for(size_t i=0;i<x.transformTracks.size();++i){const auto& u=x.transformTracks[i];const auto& v=y.transformTracks[i];if(u.hierarchy!=v.hierarchy||u.path!=v.path||u.samples!=v.samples||u.channel!=v.channel)return false;}
  for(size_t i=0;i<x.faceTracks.size();++i){const auto& u=x.faceTracks[i];const auto& v=y.faceTracks[i];if(u.skeleton!=v.skeleton||u.control!=v.control||u.samples!=v.samples||u.channel!=v.channel)return false;}
  if(x.HasCamera()){
   const auto& u=*x.camera;const auto& v=*y.camera;
   if(u.isCurve!=v.isCurve||u.transformChannel!=v.transformChannel||u.fovChannel!=v.fovChannel||u.nearChannel!=v.nearChannel||u.space!=v.space||u.heightRef!=v.heightRef||u.heightScaleMode!=v.heightScaleMode||u.cutFrames!=v.cutFrames||u.transforms!=v.transforms||u.fovs!=v.fovs||u.nears!=v.nears||u.curve!=v.curve)return false;
  }
  if(x.HasAudio()){
   const auto& u=*x.audio;const auto& v=*y.audio;
   if(u.resource!=v.resource||u.fingerprint!=v.fingerprint||u.volume!=v.volume||u.offset!=v.offset||u.muteGameBgm!=v.muteGameBgm)return false;
  }
  return true;
 }
 // The candidate has already built its new ownership/conflict indexes. Retain
 // only compatible playback, never copy the previous generation's topology or
 // sample leases. Retain the original activation order across generations.
 void RetainCompatible(const EiemDirectory::Package& next,const EiemDirectory::Package& previous,const Player& old){
  auto hasProfile=[&](const std::string& prof)->bool{
   if(prof.empty()||!next.program)return false;
   return std::any_of(next.program->rigProfiles.begin(),next.program->rigProfiles.end(),
                      [&](const auto& rp){return rp.name==prof;});
  };
  activeProfile=hasProfile(old.activeProfile)?old.activeProfile:std::string{};
  slotProfiles.clear();
  for(const auto& [sl,prof]:old.slotProfiles){
   if(hasProfile(prof))slotProfiles.emplace(sl,prof);
  }

  std::map<std::string,Playback> retained;
  for(const auto& row:next.shapeAnimations){auto before=previous.shapeAnimations.find(row.first);auto state=old.clips.find(row.first);
   if(before!=previous.shapeAnimations.end()&&state!=old.clips.end()&&Compatible(before->second,row.second)){retained.emplace(row.first,state->second);StopId(row.first);}}

  // Pre-validate surviving timelines BEFORE calling Play() on individual clips so editing 1 member
  // of a timeline never leaks sibling clips as orphaned standalone clips, and multi-rig slot clips pass
  // their scoped slot key to Play() so they never clobber each other via StopId(gameClip).
  struct ValidTimeline {
   std::string id;
   TimelineState before;
   std::string stageId;
   std::vector<std::string> expected;
   std::map<std::string,std::string> expectedSlots;
  };
  std::vector<ValidTimeline> validTimelines;
  std::set<std::string> survivingTimelineClips;
  std::map<std::string,std::string> clipPrimarySlot;
  if(next.program&&previous.program)for(const auto& [id,before]:old.timelines){
   auto definition=next.program->timelines.find(id);
   auto prevDef=previous.program->timelines.find(id);
   if(definition==next.program->timelines.end()||prevDef==previous.program->timelines.end()||
      definition->second.clips!=prevDef->second.clips||
      definition->second.loop!=prevDef->second.loop||
      definition->second.master!=prevDef->second.master||
      definition->second.stage!=prevDef->second.stage||
      definition->second.slotClips!=prevDef->second.slotClips)continue;
   std::vector<std::string> expected;
   std::map<std::string,std::string> expectedSlots;
   ResolveTimelineMembers(*next.program,definition->second,expected,expectedSlots);
   if(expected!=before.resolvedClips||expected.empty())continue;
   const bool allMembersRetained=std::all_of(expected.begin(),expected.end(),[&](const auto& member){
    auto rIt=retained.find(member);
    auto pgIt=old.clipTimelines.find(member);
    return rIt!=retained.end()&&rIt->second.playing&&
           pgIt!=old.clipTimelines.end()&&pgIt->second.count(id)!=0;
   });
   if(!allMembersRetained)continue;
   for(const auto& member:expected)survivingTimelineClips.insert(member);
   for(const auto& [slotId,cid]:expectedSlots){
    clipPrimarySlot.try_emplace(cid,ScopedSlotKey(definition->second.stage,slotId));
   }
   validTimelines.push_back({id,before,definition->second.stage,std::move(expected),std::move(expectedSlots)});
  }

  // Drop playing clips that belonged strictly to a non-surviving timeline so they cannot become orphans.
  for(auto& [cid,st]:retained){
   if(!st.playing)continue;
   auto oldTl=old.clipTimelines.find(cid);
   if(oldTl!=old.clipTimelines.end()&&!oldTl->second.empty()&&!survivingTimelineClips.count(cid)){
    st.playing=false;
    st.paused=false;
    st.time=0.0;
   }
  }

  std::vector<std::string> order;
  for(const auto& row:retained)order.push_back(row.first);
  std::stable_sort(order.begin(),order.end(),[&](const auto& a,const auto& b){
   return retained.at(a).activation<retained.at(b).activation;
  });
  for(const auto& id:order){const auto& clip=next.shapeAnimations.at(id);
   const auto& state=retained.at(id);
   if(state.playing){
    std::string slotKey;
    if(auto psIt=clipPrimarySlot.find(id);psIt!=clipPrimarySlot.end())slotKey=psIt->second;
    Play(clip,slotKey);
    clips.at(id)=state;
    if(state.paused){
     active.erase(id);
     if(clip.sampleSource&&!clip.gameClock)pausedSampleClips.insert(id);
    }
    RefreshBoneOwners(id);
    Evaluate(clip);
   }else clips.at(id)=state;
  }

  for(const auto& vt:validTimelines){
   auto timeline=vt.before;
   timeline.members=0;
   timeline.resolvedClips.clear();
   timeline.resolvedSlotClips=vt.expectedSlots;
   for(const auto& [slotId,cid]:vt.expectedSlots){
    const auto sk=ScopedSlotKey(vt.stageId,slotId);
    scopedSlotActiveClips[sk]=cid;
    slotActiveClips[slotId]=cid;
    clipSlots[cid].insert(sk);
    const auto& c=next.shapeAnimations.at(cid);
    if(c.DrivesGameRig())slotGameClips[sk]=cid;
    if(!c.faceTracks.empty())slotFaceClips[sk]=cid;
   }
   for(const auto& member:vt.expected){
    if(!clips.at(member).playing)continue;
    clipTimelines[member].insert(vt.id);
    active.erase(member);
    timeline.resolvedClips.push_back(member);
    ++timeline.members;
   }
   if(timeline.members){
    if(!vt.stageId.empty())timelineStages[vt.id]=vt.stageId;
    timelines.emplace(vt.id,timeline);
    if(!cameraClip.empty()&&clips.count(cameraClip)&&clips.at(cameraClip).playing){
     const auto& camClip=next.shapeAnimations.at(cameraClip);
     if(camClip.HasCamera()&&clipTimelines.count(cameraClip)&&clipTimelines.at(cameraClip).count(vt.id))
      Evaluate(camClip);
    }
   }
  }
  if(next.program)for(const auto& [varId,clipId]:old.activeVariants){
   if(next.program->variants.count(varId)&&next.program->ResolvePlaybackId(varId,activeProfile)==clipId&&
      retained.count(clipId)&&clips.at(clipId).playing)
    activeVariants.emplace(varId,clipId);
  }
  ResolveBoneOutputs(next);
  if(clips.count(old.selectedGroup))selectedGroup=old.selectedGroup;
 }
 size_t ActiveCount()const noexcept{return active.size();}
 size_t LoadedSampleCount()const noexcept{return sampleLeases.size()+overlayLeases.size();}
 const EiemAnimationSamples::Data* OverlaySamples(const EiemDirectory::ShapeAnimation& clip){
  if(!clip.sampleSource)return nullptr;
  auto& lease=overlayLeases[clip.id];
  if(lease.source!=clip.sampleSource){auto opened=clip.sampleSource->Open();lease={clip.sampleSource,std::move(opened)};}
  return lease.data.get();
 }
 std::optional<CameraOutput> SampleCameraOverlay(const EiemDirectory::ShapeAnimation& clip,double timeSec,
                                                 uint64_t activation,const std::string& stageId){
  if(!clip.HasCamera()||!clip.SamplesActive())return std::nullopt;
  const auto* sampledData=OverlaySamples(clip);
  const double clampedTime=clip.duration>0.0
   ?(clip.loop?std::fmod((std::max)(0.0,timeSec),clip.duration):std::clamp(timeSec,0.0,clip.duration))
   :0.0;
  const double phase=clip.duration>0.0?(clampedTime/clip.duration):0.0;
  CameraOutput out;
  out.clip=clip.id;
  out.stage=stageId;
  out.activation=activation;
  out.space=clip.camera->space;
  out.heightRef=clip.camera->heightRef;
  out.heightScaleMode=clip.camera->heightScaleMode;
  out.timeSec=clampedTime;
  if(clip.camera->isCurve){
   const auto* curve=clip.CameraCurve(sampledData);
   if(auto lit=overlayLeases.find(clip.id);lit!=overlayLeases.end())out.curveOwner=lit->second.data;
   out.curve=curve;
   out.pose=curve?EiemCameraAnimation::SampleCurve(*curve,clampedTime,1.f,clip.camera->heightScaleMode)
                 :EiemCameraAnimation::Pose{};
  }else{
   out.pose=EiemCameraAnimation::Sample(clip.CameraTransforms(sampledData),clip.CameraFovs(sampledData),
                                        clip.CameraNears(sampledData),clip.camera->cutFrames,phase);
  }
  return out;
 }
 bool SampleScalarsOverlay(const EiemDirectory::ShapeAnimation& clip,double timeSec,EiemVariables& out){
  if(clip.tracks.empty()||!clip.SamplesActive()||clip.duration<=0.0)return false;
  const auto* sampledData=OverlaySamples(clip);
  const double clampedTime=clip.loop
   ?std::fmod((std::max)(0.0,timeSec),clip.duration)
   :std::clamp(timeSec,0.0,clip.duration);
  const double phase=clampedTime/clip.duration;
  for(const auto& track:clip.tracks)
   out[track.first]=EiemSampledAnimation::Sample(clip.ScalarSamples(track.first,sampledData),phase);
  return true;
 }
 void PruneOverlayLeases(const std::set<std::string>& keep){
  for(auto it=overlayLeases.begin();it!=overlayLeases.end();)
   if(!keep.count(it->first))it=overlayLeases.erase(it); else ++it;
 }
 size_t LastVisited()const noexcept{return lastVisited;}
 size_t AdvancingClockCount()const noexcept{return active.size()+timelines.size();}
 bool MayChangeScalarOutputs()const noexcept{
  return !trackOwners.empty()&&(!active.empty()||!timelines.empty()||!sampleLeases.empty()||!pausedSampleClips.empty());
 }
 size_t LastBoneSamples()const noexcept{return lastBoneSamples;}
 std::string ResolveVariant(const EiemDirectory::Package& p,const std::string& id,const std::string& slotId={})const{
  return p.program?p.program->ResolvePlaybackId(id,ProfileForSlot(slotId)):id;
 }
 void PlayVariant(const EiemDirectory::Package& p,const std::string& id){
  const auto resolved=ResolveVariant(p,id);
  if(auto prev=activeVariants.find(id);prev!=activeVariants.end()&&prev->second!=resolved){
   const auto oldClip=prev->second;
   activeVariants.erase(prev);
   StopId(oldClip);
  }
  if(resolved.empty())return;
  Play(p.shapeAnimations.at(resolved));
  activeVariants[id]=resolved;
 }
 void PauseVariant(const EiemDirectory::Package& p,const std::string& id){
  auto it=activeVariants.find(id);
  const auto target=it!=activeVariants.end()?it->second:ResolveVariant(p,id);
  if(!target.empty())Pause(p.shapeAnimations.at(target));
 }
 void StopVariant(const EiemDirectory::Package& p,const std::string& id){
  auto it=activeVariants.find(id);
  const auto target=it!=activeVariants.end()?it->second:ResolveVariant(p,id);
  if(it!=activeVariants.end())activeVariants.erase(it);
  if(!target.empty())StopId(target);
 }
 bool RefreshActiveVariants(const EiemDirectory::Package& p){
  if(!p.program||p.program->variants.empty())return false;
  bool swapped=false;
  std::vector<std::string> tlIds;
  for(const auto& [id,state]:timelines)tlIds.push_back(id);
  for(const auto& id:tlIds){
   auto tlIt=timelines.find(id);
   if(tlIt==timelines.end())continue;
   const auto& def=p.program->timelines.at(id);
   std::vector<std::string> nextResolved;
   std::map<std::string,std::string> nextSlotClips;
   ResolveTimelineMembers(*p.program,def,nextResolved,nextSlotClips);
   if(nextResolved==tlIt->second.resolvedClips&&nextSlotClips==tlIt->second.resolvedSlotClips)continue;
   swapped=true;
   const auto oldResolved=tlIt->second.resolvedClips;
   const double savedTime=tlIt->second.clock.time;
   const bool savedPaused=tlIt->second.clock.paused;
   const bool savedExternal=tlIt->second.externalSynced;
   const bool wasSelected=std::find(oldResolved.begin(),oldResolved.end(),selectedGroup)!=oldResolved.end();
   const std::set<std::string> oldSet(oldResolved.begin(),oldResolved.end());
   const std::set<std::string> nextSet(nextResolved.begin(),nextResolved.end());
   for(const auto& [slotId,oldCid]:tlIt->second.resolvedSlotClips){
    auto nextIt=nextSlotClips.find(slotId);
    if(nextIt==nextSlotClips.end()||nextIt->second!=oldCid){
     const auto sk=ScopedSlotKey(def.stage,slotId);
     if(auto cs=clipSlots.find(oldCid);cs!=clipSlots.end()){
      cs->second.erase(sk);
      if(cs->second.empty())clipSlots.erase(cs);
     }
     if(auto sa=scopedSlotActiveClips.find(sk);sa!=scopedSlotActiveClips.end()&&sa->second==oldCid){
      scopedSlotActiveClips.erase(sa);
      SyncBareSlotActive(slotId);
     }
     if(auto sg=slotGameClips.find(sk);sg!=slotGameClips.end()&&sg->second==oldCid)slotGameClips.erase(sg);
     if(auto sf=slotFaceClips.find(sk);sf!=slotFaceClips.end()&&sf->second==oldCid)slotFaceClips.erase(sf);
    }
   }
   for(const auto& oldClip:oldResolved){
    if(nextSet.count(oldClip))continue;
    DetachClipFromTimeline(oldClip,id);
    if(!clipTimelines.count(oldClip))StopId(oldClip);
   }
   double nextDuration=0.0;
   for(const auto& nextClip:nextResolved){
    const auto& clip=p.shapeAnimations.at(nextClip);
    nextDuration=(std::max)(nextDuration,clip.duration);
    if(oldSet.count(nextClip))continue;
    std::string primarySlot;
    for(const auto& [slotId,cid]:nextSlotClips)if(cid==nextClip){primarySlot=ScopedSlotKey(def.stage,slotId);break;}
    if(!clipTimelines.count(nextClip)){
     StopId(nextClip);
     Play(clip,primarySlot);
     active.erase(nextClip);
     clips.at(nextClip).paused=savedPaused;
     if(savedPaused&&clip.sampleSource&&!clip.gameClock)pausedSampleClips.insert(nextClip);
    }else if(!primarySlot.empty()){
     clipSlots[nextClip].insert(primarySlot);
     scopedSlotActiveClips[primarySlot]=nextClip;
     slotActiveClips[BareSlotId(primarySlot)]=nextClip;
    }
    clipTimelines[nextClip].insert(id);
   }
   for(const auto& [slotId,cid]:nextSlotClips){
    const auto sk=ScopedSlotKey(def.stage,slotId);
    clipSlots[cid].insert(sk);
    scopedSlotActiveClips[sk]=cid;
    slotActiveClips[slotId]=cid;
    const auto& c=p.shapeAnimations.at(cid);
    if(c.DrivesGameRig())slotGameClips[sk]=cid;
    if(!c.faceTracks.empty())slotFaceClips[sk]=cid;
   }
   if(nextResolved.empty()){
    timelines.erase(id);
    timelineStages.erase(id);
    continue;
   }
   auto& tl=timelines.at(id);
   tl.resolvedClips=nextResolved;
   tl.resolvedSlotClips=nextSlotClips;
   tl.members=nextResolved.size();
   tl.duration=nextDuration;
   tl.clock.time=std::clamp(savedTime,0.0,nextDuration);
   tl.clock.paused=savedPaused;
   tl.externalSynced=savedExternal;
   SampleTimeline(p,id,tl);
   if(wasSelected)selectedGroup=nextResolved.front();
  }
  std::vector<std::pair<std::string,std::string>> standalone(activeVariants.begin(),activeVariants.end());
  for(const auto& [varId,oldClip]:standalone){
   if(!p.program->variants.count(varId))continue;
   const auto nextClip=p.program->ResolvePlaybackId(varId,activeProfile);
   if(nextClip==oldClip)continue;
   swapped=true;
   const auto oldState=clips.at(oldClip);
   const bool wasSelected=selectedGroup==oldClip;
   activeVariants.erase(varId);
   StopId(oldClip);
   if(nextClip.empty())continue;
   const auto& clip=p.shapeAnimations.at(nextClip);
   Play(clip);
   auto& nextState=clips.at(nextClip);
   nextState.time=clip.loop&&clip.duration>0?std::fmod(oldState.time,clip.duration):std::min(oldState.time,clip.duration);
   if(oldState.paused)SetPaused(clip,true);
   Evaluate(clip);
   activeVariants[varId]=nextClip;
   if(wasSelected)selectedGroup=nextClip;
  }
  if(swapped)ResolveBoneOutputs(p);
  return swapped;
 }
 // Switch the active RigProfile (globally or for one ActorSlot) and hot-swap
 // running variant members at the exact timestamp while freeing unused .effanim RAM.
 bool SetActiveProfile(const EiemDirectory::Package& p,const std::string& profile){
  if(activeProfile==profile)return false;
  activeProfile=profile;
  RefreshActiveVariants(p);
  return true;
 }
 bool SetSlotProfile(const EiemDirectory::Package& p,const std::string& slotId,const std::string& profile){
  if(slotId.empty())return SetActiveProfile(p,profile);
  auto it=slotProfiles.find(slotId);
  if(it!=slotProfiles.end()&&it->second==profile)return false;
  slotProfiles[slotId]=profile;
  RefreshActiveVariants(p);
  return true;
 }
 void StopStage(const EiemDirectory::Package& p,const std::string& stageId){
  if(!p.program)return;
  std::vector<std::string> targets;
  for(const auto& [id,state]:timelines){
   auto def=p.program->timelines.find(id);
   if(def!=p.program->timelines.end()&&def->second.stage==stageId)targets.push_back(id);
  }
  for(const auto& id:targets)StopTimeline(p,id);
  if(timelines.empty())overlayLeases.clear();
 }
 void PauseStage(const EiemDirectory::Package& p,const std::string& stageId){
  if(!p.program)return;
  for(const auto& [id,state]:timelines){
   auto def=p.program->timelines.find(id);
   if(def!=p.program->timelines.end()&&def->second.stage==stageId)PauseTimeline(p,id);
  }
 }
 std::string ActiveStageTimeline(const EiemDirectory::Package& p,const std::string& stageId)const{
  if(!p.program)return {};
  for(const auto& [id,state]:timelines){
   auto def=p.program->timelines.find(id);
   if(def!=p.program->timelines.end()&&def->second.stage==stageId)return id;
  }
  return {};
 }
 void Stop(const EiemDirectory::ShapeAnimation& clip){StopId(clip.id);}
 void Pause(const EiemDirectory::ShapeAnimation& clip){
  auto& state=clips.at(clip.id);
  if(!state.playing)return;
  SetPaused(clip,!state.paused);
 }
 void StopTimeline(const EiemDirectory::Package& p,std::string id) {
  auto it=timelines.find(id);
  if(it==timelines.end())return;
  const auto members=it->second.resolvedClips;
  const auto slotMap=it->second.resolvedSlotClips;
  std::string stageId;
  if(auto stIt=timelineStages.find(id);stIt!=timelineStages.end()){stageId=stIt->second;timelineStages.erase(stIt);}
  timelines.erase(it);
  for(const auto& [slotId,cid]:slotMap){
   const auto sk=ScopedSlotKey(stageId,slotId);
   if(auto cs=clipSlots.find(cid);cs!=clipSlots.end()){
    cs->second.erase(sk);
    if(cs->second.empty())clipSlots.erase(cs);
   }
   if(auto sa=scopedSlotActiveClips.find(sk);sa!=scopedSlotActiveClips.end()&&sa->second==cid){
    scopedSlotActiveClips.erase(sa);
    SyncBareSlotActive(slotId);
   }
   if(auto sg=slotGameClips.find(sk);sg!=slotGameClips.end()&&sg->second==cid)slotGameClips.erase(sg);
   if(auto sf=slotFaceClips.find(sk);sf!=slotFaceClips.end()&&sf->second==cid)slotFaceClips.erase(sf);
  }
  for(const auto& member:members){
   DetachClipFromTimeline(member,id);
   if(!clipTimelines.count(member))StopId(member);
  }
  if(!cameraClip.empty()&&!cameraOutput){
   if(auto cIt=p.shapeAnimations.find(cameraClip);cIt!=p.shapeAnimations.end())Evaluate(cIt->second);
  }
  if(timelines.empty())overlayLeases.clear();
 }
 void PlayTimeline(const EiemDirectory::Package& p,std::string id) {
  auto current=timelines.find(id);
  if(current!=timelines.end()&&current->second.clock.paused){
   SetTimelinePaused(p,id,false);
   return;
  }
  if(current!=timelines.end())StopTimeline(p,id);
  const auto& def=p.program->timelines.at(id);
  if(!def.stage.empty())StopStage(p,def.stage);
  TimelineState timeline;
  timeline.clock.playing=true;
  timeline.seekPending=true;
  ResolveTimelineMembers(*p.program,def,timeline.resolvedClips,timeline.resolvedSlotClips);
  if(timeline.resolvedClips.empty())return;
  if(!def.stage.empty())timelineStages[id]=def.stage;
  for(const auto& member:timeline.resolvedClips){
   const auto& clip=p.shapeAnimations.at(member);
   std::string primarySlot;
   for(const auto& [slotId,cid]:timeline.resolvedSlotClips)if(cid==member){primarySlot=ScopedSlotKey(def.stage,slotId);break;}
   if(!clipTimelines.count(member)){
    StopId(member);
    Play(clip,primarySlot);
    active.erase(member);
   }else if(!primarySlot.empty()){
    clipSlots[member].insert(primarySlot);
    scopedSlotActiveClips[primarySlot]=member;
    slotActiveClips[BareSlotId(primarySlot)]=member;
   }
   timeline.duration=(std::max)(timeline.duration,clip.duration);
  }
  for(const auto& [slotId,cid]:timeline.resolvedSlotClips){
   const auto sk=ScopedSlotKey(def.stage,slotId);
   clipSlots[cid].insert(sk);
   scopedSlotActiveClips[sk]=cid;
   slotActiveClips[slotId]=cid;
   const auto& c=p.shapeAnimations.at(cid);
   if(c.DrivesGameRig())slotGameClips[sk]=cid;
   if(!c.faceTracks.empty())slotFaceClips[sk]=cid;
  }
  timeline.members=timeline.resolvedClips.size();
  const auto first=timeline.resolvedClips.front();
  const auto resolvedCopy=timeline.resolvedClips;
  timelines.emplace(id,std::move(timeline));
  for(const auto& member:resolvedCopy)clipTimelines[member].insert(id);
  if(!cameraClip.empty()){
   for(const auto& member:resolvedCopy){
    if(member==cameraClip){
     if(cameraOutput&&cameraOutput->clip==member&&cameraOutput->stage.empty()&&!def.stage.empty())
      cameraOutput->stage=def.stage;
     break;
    }
   }
  }
  selectedGroup=first;
 }
 void PauseTimeline(const EiemDirectory::Package& p,const std::string& id) {
  if(auto timeline=timelines.find(id);timeline!=timelines.end())
   SetTimelinePaused(p,id,!timeline->second.clock.paused);
 }
 const std::string* TimelineOf(const std::string& clip) const {
  auto found=clipTimelines.find(clip);
  return found==clipTimelines.end()||found->second.empty()?nullptr:&*found->second.begin();
 }
 std::map<std::string,std::string> TimelineSlotClips(const std::string& id) const {
  auto it=timelines.find(id);
  return it==timelines.end()?std::map<std::string,std::string>{}:it->second.resolvedSlotClips;
 }
 const std::map<std::string,std::string>* TimelineSlotClipsRef(const std::string& id) const noexcept {
  auto it=timelines.find(id);
  return it==timelines.end()?nullptr:&it->second.resolvedSlotClips;
 }
 bool TimelinePlaying(const std::string& id) const {return timelines.count(id)!=0;}
 bool TimelinePaused(const std::string& id) const {
  auto it=timelines.find(id);
  return it!=timelines.end()&&it->second.clock.paused;
 }
 std::vector<std::string> TimelineResolvedClips(const std::string& id) const {
  auto it=timelines.find(id);
  return it==timelines.end()?std::vector<std::string>{}:it->second.resolvedClips;
 }
 const EiemDirectory::ShapeAnimation* TimelineLeaderClip(const EiemDirectory::Package& p,const std::string& id) const {
  if(auto it=timelines.find(id);it!=timelines.end()){
   for(const auto& member:it->second.resolvedClips){
    const auto& candidate=p.shapeAnimations.at(member);
    if(!candidate.speedVariable.empty())return &candidate;
   }
  }
  if(p.program){
   if(auto def=p.program->timelines.find(id);def!=p.program->timelines.end()){
    for(const auto& rawMember:def->second.clips){
     const auto resolved=p.program->ResolvePlaybackId(rawMember,activeProfile);
     if(!resolved.empty()){
      const auto& candidate=p.shapeAnimations.at(resolved);
      if(!candidate.speedVariable.empty())return &candidate;
     }
    }
   }
  }
  return nullptr;
 }
 void CopyActiveTimelines(std::set<std::string>& result) const {
  ForEachActiveTimeline([&](const std::string& id){result.insert(id);});
 }
 template<class F> void ForEachActiveTimeline(F&& visit) const {
  for(const auto& row:timelines)visit(row.first);
 }
 std::pair<double,double> TimelinePosition(const std::string& id) const {
  const auto& timeline=timelines.at(id);
  return {timeline.clock.time,timeline.duration};
 }
 void SeekTimeline(const EiemDirectory::Package& p,const std::string& id,double seconds) {
  auto& timeline=timelines.at(id);
  timeline.clock.time=std::clamp(seconds,0.,timeline.duration);
  timeline.externalSynced=false;
  timeline.seekPending=true;
  SetTimelinePaused(p,id,true);
  SampleTimeline(p,id,timeline);
 }
 bool ConsumeTimelineSeekPending(const std::string& id,double& outSeconds) noexcept {
  auto it=timelines.find(id);
  if(it==timelines.end()||!it->second.seekPending)return false;
  it->second.seekPending=false;
  outSeconds=it->second.clock.time;
  return true;
 }
 bool SyncTimelineTime(const EiemDirectory::Package& p,const std::string& id,double seconds) {
  if(!std::isfinite(seconds)||!p.program)return false;
  auto it=timelines.find(id);
  if(it==timelines.end()||it->second.clock.paused)return false;
  auto def=p.program->timelines.find(id);
  if(def==p.program->timelines.end())return false;
  auto& timeline=it->second;
  timeline.externalSynced=true;
  if(timeline.duration<=0)return false;
  if(seconds>=timeline.duration){
   if(def->second.loop){
    timeline.clock.time=std::fmod((std::max)(0.0,seconds),timeline.duration);
    SampleTimeline(p,id,timeline);
   }else{
    StopTimeline(p,id);
   }
   return true;
  }
  timeline.clock.time=(std::max)(0.0,seconds);
  SampleTimeline(p,id,timeline);
  return true;
 }
 bool Manual(const EiemDirectory::Package&,const std::string& variable){bool changed=false;auto owners=trackOwners.find(variable);if(owners==trackOwners.end())return false;
  for(const auto& id:owners->second)if(clips.at(id).playing){StopId(id);changed=true;}return changed;}
 const EiemAnimationSamples::Data* Samples(const EiemDirectory::ShapeAnimation& clip){
  if(!clip.sampleSource)return nullptr;
  auto& lease=sampleLeases[clip.id];
  if(lease.source!=clip.sampleSource){auto opened=clip.sampleSource->Open();lease={clip.sampleSource,std::move(opened)};}
  return lease.data.get();
 }
 // Resolve fallbacks after all commands or clocks in a frame have committed.
 // A covered clip keeps its clock but its hidden Bone tracks are not sampled.
 bool ResolveBoneOutputs(const EiemDirectory::Package& p) {
  bool changed=false;
  for(size_t slot:pendingBones) {
   if(!boneDirty[slot])continue;
   const auto& target=boneTopology->slots[slot];
   const auto& owner=target.candidates[boneWinners[slot]];
   const auto& clip=p.shapeAnimations.at(owner.clip);
   SampleBone(slot,clip,owner.track,Samples(clip));
   changed=true;
  }
  pendingBones.clear();
  return changed;
 }
 void Evaluate(const EiemDirectory::ShapeAnimation& clip){const auto& state=clips.at(clip.id);if(!state.playing)return;
  RefreshSampleActivity(clip);
  if(!clip.SamplesActive()){sampleLeases.erase(clip.id);for(const auto& name:ownedTracks.at(clip.id))output.erase(name);for(const auto& transform:ownedTransforms.at(clip.id))transformOutput.erase(transform);if(cameraClip==clip.id)cameraOutput.reset();return;}
  if(clip.gameClock)return;
  const EiemAnimationSamples::Data* data=nullptr;
  bool opened=false;
  const auto samples=[&](){if(!opened){data=Samples(clip);opened=true;}return data;};
  double phase=clip.duration>0.0?(state.time/clip.duration):0.0;
  for(const auto& track:clip.tracks)output[track.first]=EiemSampledAnimation::Sample(clip.ScalarSamples(track.first,samples()),phase);
  for(const auto& binding:boneTopology->bindings.at(clip.id))
   if(boneWinners[binding.slot]==binding.candidate)SampleBone(binding.slot,clip,binding.track,samples());
  for(const auto& track:clip.transformTracks)transformOutput[{track.hierarchy,track.path}]=EiemAuthorBoneAnimation::Sample(clip.TransformSamples(track,samples()),phase);
  if(clip.HasCamera()&&cameraClip==clip.id){
   std::string camStage;
   if(auto ct=clipTimelines.find(clip.id);ct!=clipTimelines.end()&&!ct->second.empty()){
    if(auto st=timelineStages.find(*ct->second.begin());st!=timelineStages.end())camStage=st->second;
   }
   const auto* sampledData=samples();
   if(clip.camera->isCurve){
    const auto* curve=clip.CameraCurve(sampledData);
    std::shared_ptr<const EiemAnimationSamples::Data> leaseOwner;
    if(auto lit=sampleLeases.find(clip.id);lit!=sampleLeases.end())leaseOwner=lit->second.data;
    CameraOutput out;
    out.clip=clip.id;
    out.stage=std::move(camStage);
    out.activation=state.activation;
    out.pose=curve?EiemCameraAnimation::SampleCurve(*curve,state.time,1.f,clip.camera->heightScaleMode):EiemCameraAnimation::Pose{};
    out.space=clip.camera->space;
    out.heightRef=clip.camera->heightRef;
    out.heightScaleMode=clip.camera->heightScaleMode;
    out.curveOwner=std::move(leaseOwner);
    out.curve=curve;
    out.timeSec=state.time;
    cameraOutput=std::move(out);
   }else{
    CameraOutput out;
    out.clip=clip.id;
    out.stage=std::move(camStage);
    out.activation=state.activation;
    out.pose=EiemCameraAnimation::Sample(clip.CameraTransforms(sampledData),clip.CameraFovs(sampledData),clip.CameraNears(sampledData),clip.camera->cutFrames,phase);
    out.space=clip.camera->space;
    out.heightRef=clip.camera->heightRef;
    out.heightScaleMode=clip.camera->heightScaleMode;
    out.timeSec=state.time;
    cameraOutput=std::move(out);
   }
  }}
 void Play(const EiemDirectory::ShapeAnimation& clip,const std::string& slotId={}){auto& state=clips.at(clip.id);selectedGroup=clip.id;
  DetachTimeline(clip.id);
  if(state.playing&&state.paused){
   state.paused=false;
   pausedSampleClips.erase(clip.id);
   if(clip.DrivesGameRig()||!clip.faceTracks.empty()||clip.HasCamera()){
    state.activation=++activationCounter;
    RefreshBoneOwners(clip.id);
    if(clip.HasCamera()&&cameraOutput&&cameraOutput->clip==clip.id)cameraOutput->activation=state.activation;
   }
   if(!clip.gameClock)active.insert(clip.id);
   return;
  }
  auto found=conflicts.find(clip.id);
  if(found!=conflicts.end())for(const auto& id:found->second){
   // Clips driving distinct ActorSlots in a multi-actor stage never conflict on bones.
   if(!slotId.empty()){
    auto cs=clipSlots.find(id);
    if(cs!=clipSlots.end()&&!cs->second.empty()&&!cs->second.count(slotId))continue;
   }
   StopId(id);
  }
  if(clip.DrivesGameRig()){
   if(slotId.empty()){
    if(!gameClip.empty()&&gameClip!=clip.id)StopId(gameClip);
    gameClip=clip.id;
    slotGameClips[""]=clip.id;
   }else{
    if(auto prev=slotGameClips.find(slotId);prev!=slotGameClips.end()&&prev->second!=clip.id){
     const auto oldId=prev->second;
     auto cs=clipSlots.find(oldId);
     if(cs==clipSlots.end()||cs->second.size()<=1)StopId(oldId);
    }
    slotGameClips[slotId]=clip.id;
    if(gameClip.empty())gameClip=clip.id;
   }
  }
  if(!clip.faceTracks.empty()){
   if(slotId.empty()){
    if(!faceClip.empty()&&faceClip!=clip.id)StopId(faceClip);
    faceClip=clip.id;
    slotFaceClips[""]=clip.id;
   }else{
    if(auto prev=slotFaceClips.find(slotId);prev!=slotFaceClips.end()&&prev->second!=clip.id){
     const auto oldId=prev->second;
     auto cs=clipSlots.find(oldId);
     if(cs==clipSlots.end()||cs->second.size()<=1)StopId(oldId);
    }
    slotFaceClips[slotId]=clip.id;
    if(faceClip.empty())faceClip=clip.id;
   }
  }
  if(clip.HasCamera()){
   if(!cameraClip.empty()&&cameraClip!=clip.id&&!clipTimelines.count(cameraClip))StopId(cameraClip);
   cameraClip=clip.id;
   activeCameraClips.insert(clip.id);
  }
  state.playing=true;state.paused=false;state.time=0;
  state.activation=++activationCounter;
  pausedSampleClips.erase(clip.id);
  samplesActive.at(clip.id)=clip.SamplesActive();
  RefreshBoneOwners(clip.id);
  if(!slotId.empty()){clipSlots[clip.id].insert(slotId);scopedSlotActiveClips[slotId]=clip.id;slotActiveClips[BareSlotId(slotId)]=clip.id;}
  if(!clip.gameClock){active.insert(clip.id);Evaluate(clip);}}
 void Seek(const EiemDirectory::ShapeAnimation& clip,double seconds){
  EiemDirectory::Require(!clip.gameClock&&std::isfinite(seconds),"animation cannot seek on this clock");
  auto& state=clips.at(clip.id);
  if(!state.playing)Play(clip);
  state.time=std::clamp(seconds,0.0,clip.duration);
  state.paused=true;
  active.erase(clip.id);
  if(clip.sampleSource)pausedSampleClips.insert(clip.id);
  Evaluate(clip);
 }
 bool Advance(const EiemDirectory::Package& p,const EiemVariables& values,double elapsed){lastVisited=0;lastBoneSamples=0;
  EiemDirectory::Require(std::isfinite(elapsed)&&elapsed>=0,"animation frame delta invalid");bool changed=false;
  for(auto it=sampleLeases.begin();it!=sampleLeases.end();){const auto id=it->first;++it;if(!p.shapeAnimations.at(id).SamplesActive()){Evaluate(p.shapeAnimations.at(id));changed=true;}}
  for(const auto& id:pausedSampleClips){const auto& clip=p.shapeAnimations.at(id);
   if(samplesActive.at(id)!=clip.SamplesActive()){Evaluate(clip);changed=true;}}
  if(elapsed==0)return ResolveBoneOutputs(p)||changed;
  for(auto it=timelines.begin();it!=timelines.end();){
   auto& [id,timeline]=*it++;
   if(timeline.clock.paused)continue;
   if(timeline.externalSynced){
    timeline.externalSynced=false;
    ++lastVisited;
    continue;
   }
   const auto& definition=p.program->timelines.at(id);
   size_t available=0;
   for(const auto& member:timeline.resolvedClips){
    if(!ClipInTimeline(member,id))continue;
    const auto& clip=p.shapeAnimations.at(member);
    if(clip.SamplesActive()||!clip.nativeOutputs.empty())++available;
    else Evaluate(clip);
   }
   if(!available)continue;
   lastVisited+=available;
   auto step=EiemSampledAnimation::Advance(timeline.clock,timeline.duration,definition.loop,
                                           TimelineSpeed(p,timeline,values),elapsed);
   if(step==EiemSampledAnimation::Step::Finished){StopTimeline(p,id);changed=true;}
   else if(step==EiemSampledAnimation::Step::Advanced)SampleTimeline(p,id,timeline);
  }
  for(auto it=active.begin();it!=active.end();){const auto& clip=p.shapeAnimations.at(*it++);
   // Numeric sample residency cannot stop another adapter's native output.
   // Evaluate still drops inactive samples without opening their resource.
   if(!clip.SamplesActive()&&clip.nativeOutputs.empty()){bool held=sampleLeases.count(clip.id)!=0;Evaluate(clip);changed|=held;continue;}++lastVisited;auto& state=clips.at(clip.id);
   if(clip.duration<=0.0&&clip.HasAudio()){
    if(!state.paused&&elapsed>0.0)state.time+=elapsed*ClipSpeed(clip,values);
    continue;
   }
   auto step=EiemSampledAnimation::Advance(state,clip.duration,clip.loop,ClipSpeed(clip,values),elapsed);
   if(step==EiemSampledAnimation::Step::Finished){Stop(clip);changed=true;}else if(step==EiemSampledAnimation::Step::Advanced)Evaluate(clip);
  }return ResolveBoneOutputs(p)||changed;}
 void Prepare(const EiemDirectory::Package& p){clips.clear();output.clear();boneOutput.clear();transformOutput.clear();conflicts.clear();ownedTracks.clear();trackOwners.clear();ownedTransforms.clear();bonePaths.clear();gameBonePaths.clear();gameShapeVariables.clear();faceSkeletons.clear();faceClip.clear();gameClip.clear();cameraClip.clear();cameraOutput.reset();selectedGroup.clear();active.clear();lastVisited=0;sampleLeases.clear();
  // Build conflicts once with the control graph, never by scanning Meshes or
  // testing group intersections in the per-frame interpolation path.
  auto topology=std::make_shared<BoneTopology>();
  std::map<BoneTarget,size_t> boneSlots;
  samplesActive.clear();pausedSampleClips.clear();pendingBones.clear();lastBoneSamples=0;
  timelines.clear();timelineStages.clear();clipTimelines.clear();activeVariants.clear();activeProfile.clear();
  slotProfiles.clear();slotGameClips.clear();slotFaceClips.clear();slotActiveClips.clear();scopedSlotActiveClips.clear();activeCameraClips.clear();clipSlots.clear();overlayLeases.clear();
  for(const auto& row:p.shapeAnimations){
   auto& bindings=topology->bindings[row.first];
   samplesActive.emplace(row.first,row.second.SamplesActive());
   if(row.second.DrivesGameRig())continue;
   for(size_t track=0;track<row.second.boneTracks.size();++track){
    const auto& bone=row.second.boneTracks[track];
    BoneTarget target{bone.skeleton,bone.path};
    auto index=boneSlots.emplace(target,topology->slots.size());
    if(index.second)topology->slots.push_back({std::move(target),{}});
    auto& slot=topology->slots[index.first->second];
    bindings.push_back({index.first->second,slot.candidates.size(),track});
    slot.candidates.push_back({row.first,track,row.second.sampleSource});
   }
  }
  bonePlayingCandidates.assign(topology->slots.size(),{});
  boneWinners.assign(topology->slots.size(),SIZE_MAX);
  boneDirty.assign(topology->slots.size(),false);
  boneTopology=std::move(topology);
  std::map<BoneTarget,std::set<std::string>> nativeBoneOwners,authorBoneOwners;
  std::map<TransformTarget,std::set<std::string>> transformOwners;
  for(const auto& [id,clip]:p.shapeAnimations){
   clips.emplace(id,Playback{});
   auto& tracks=ownedTracks[id];
   for(const auto& [name,samples]:clip.tracks){
    tracks.insert(name);
    trackOwners[name].insert(id);
    if(clip.DrivesGameRig())gameShapeVariables.insert(name);
   }
   auto& paths=clip.DrivesGameRig()?gameBonePaths:bonePaths;
   auto& boneOwners=clip.DrivesGameRig()?nativeBoneOwners:authorBoneOwners;
   for(const auto& track:clip.boneTracks){
    paths[track.skeleton].insert(track.path);
    boneOwners[{track.skeleton,track.path}].insert(id);
   }
   auto& transforms=ownedTransforms[id];
   for(const auto& track:clip.transformTracks){
    TransformTarget target{track.hierarchy,track.path};
    transforms.insert(target);
    transformOwners[target].insert(id);
   }
  }
  for(const auto& row:p.shapeAnimations)for(const auto& track:row.second.faceTracks){
   faceSkeletons.insert(track.skeleton);
  }
  for(const auto& row:trackOwners)for(const auto& id:row.second)for(const auto& other:row.second)if(id!=other)conflicts[id].insert(other);
  for(const auto& [target,owners]:nativeBoneOwners)if(auto author=authorBoneOwners.find(target);author!=authorBoneOwners.end())
   for(const auto& id:owners)for(const auto& other:author->second){conflicts[id].insert(other);conflicts[other].insert(id);}
  for(const auto& row:transformOwners)for(const auto& id:row.second)for(const auto& other:row.second)if(id!=other)conflicts[id].insert(other);
  std::map<std::string,std::set<std::string>> nativeOwners;for(const auto& row:p.shapeAnimations){for(const auto& nativeOut:row.second.nativeOutputs)nativeOwners[nativeOut.hierarchy].insert(row.first);for(const auto& track:row.second.transformTracks)nativeOwners[track.hierarchy].insert(row.first);}
  for(const auto& row:nativeOwners)for(const auto& id:row.second)for(const auto& other:row.second)if(id!=other)conflicts[id].insert(other);
  if(p.program)for(const auto& [id,timeline]:p.program->timelines) {
   for(size_t i=0;i<timeline.clips.size();++i){
    const auto slotsA=MemberSlots(timeline,timeline.clips[i]);
    const auto candidatesA=p.program->PlaybackCandidates(timeline.clips[i]);
    for(const auto& member:candidatesA){
     const auto& clip=p.shapeAnimations.at(member);
     EiemDirectory::Require(!clip.gameClock,id+": game-synchronized clip cannot use a shared Timeline: "+member);
     for(size_t j=i+1;j<timeline.clips.size();++j){
      const auto slotsB=MemberSlots(timeline,timeline.clips[j]);
      const bool distinctSlots=!slotsA.empty()&&!slotsB.empty()&&
        std::none_of(slotsA.begin(),slotsA.end(),[&](const auto& s){return std::find(slotsB.begin(),slotsB.end(),s)!=slotsB.end();});
      const auto candidatesB=p.program->PlaybackCandidates(timeline.clips[j]);
      for(const auto& other:candidatesB){
       const auto& peer=p.shapeAnimations.at(other);
       EiemDirectory::Require(!(clip.HasCamera()&&peer.HasCamera()),id+": clips require exclusive camera output: "+member+" / "+other);
       if(distinctSlots)continue; // Distinct ActorSlots drive separate character rigs!
       EiemDirectory::Require(member!=other,id+": timeline members share candidate clip: "+member);
       const auto conflict=conflicts.find(member);
       EiemDirectory::Require(!(clip.DrivesGameRig()&&peer.DrivesGameRig())&&
         !(!clip.faceTracks.empty()&&!peer.faceTracks.empty())&&
         (conflict==conflicts.end()||!conflict->second.count(other)),
         id+": clips require exclusive outputs: "+member+" / "+other);
      }
     }
    }
   }
  }
  for(const auto& row:p.shapeAnimations)if(row.second.autoplay)Play(row.second);
  ResolveBoneOutputs(p);}
 double Value(const EiemVariables& manual,const std::string& variable)const{auto found=output.find(variable);return found==output.end()?manual.at(variable):found->second;}
};
}
