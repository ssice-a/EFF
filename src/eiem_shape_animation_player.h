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
 std::string selectedGroup;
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
 };
 std::map<std::string,TimelineState> timelines;
 std::map<std::string,std::string> membership;

 void SetPaused(const EiemDirectory::ShapeAnimation& clip,bool paused) {
  clips.at(clip.id).paused=paused;
  if(clip.gameClock)return;
  if(paused) {
   active.erase(clip.id);
   if(clip.sampleSource)pausedSampleClips.insert(clip.id);
  }else{
   if(!membership.count(clip.id))active.insert(clip.id);
   pausedSampleClips.erase(clip.id);
  }
 }
 void DetachTimeline(const std::string& id) {
  auto member=membership.find(id);
  if(member==membership.end())return;
  auto timeline=timelines.find(member->second);
  if(--timeline->second.members==0)timelines.erase(timeline);
  membership.erase(member);
 }
 void SampleTimeline(const EiemDirectory::Package& p,const std::string& id,const TimelineState& timeline) {
  for(const auto& member:p.program->timelines.at(id).clips) {
   auto group=membership.find(member);
   if(group==membership.end()||group->second!=id)continue;
   const auto& clip=p.shapeAnimations.at(member);
   const auto time=timeline.clock.time;
   clips.at(member).time=clip.loop&&clip.duration<timeline.duration?
     std::fmod(time,clip.duration):std::min(time,clip.duration);
   Evaluate(clip);
  }
 }
 void SetTimelinePaused(const EiemDirectory::Package& p,const std::string& id,bool paused) {
  timelines.at(id).clock.paused=paused;
  for(const auto& member:p.program->timelines.at(id).clips){
   auto group=membership.find(member);
   if(group!=membership.end()&&group->second==id)SetPaused(p.shapeAnimations.at(member),paused);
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
  pausedSampleClips.erase(id);
  sampleLeases.erase(id);
  for(const auto& track:ownedTracks.at(id))output.erase(track);
  for(const auto& transform:ownedTransforms.at(id))transformOutput.erase(transform);
  RefreshBoneOwners(id);
  // Play may pass gameClip or faceClip itself as the ID.
  const bool clearGame=gameClip==id,clearFace=faceClip==id;
  if(clearGame)gameClip.clear();
  if(clearFace)faceClip.clear();
 }
public:
 static bool Compatible(const EiemDirectory::ShapeAnimation& x,const EiemDirectory::ShapeAnimation& y){
  if(x.duration!=y.duration||x.loop!=y.loop||x.gameClock!=y.gameClock||x.clipClock!=y.clipClock||x.speedVariable!=y.speedVariable||x.tracks!=y.tracks||x.boneTracks.size()!=y.boneTracks.size()||x.transformTracks.size()!=y.transformTracks.size()||x.faceTracks.size()!=y.faceTracks.size()||x.scalarChannels!=y.scalarChannels||x.nativeOutputs.size()!=y.nativeOutputs.size())return false;
  for(size_t i=0;i<x.nativeOutputs.size();++i){const auto& u=x.nativeOutputs[i];const auto& v=y.nativeOutputs[i];if(u.hierarchy!=v.hierarchy||u.file!=v.file||u.asset!=v.asset||u.revision!=v.revision)return false;}
  if(bool(x.sampleSource)!=bool(y.sampleSource)||(x.sampleSource&&x.sampleSource->identity!=y.sampleSource->identity))return false;
  for(size_t i=0;i<x.boneTracks.size();++i){const auto& u=x.boneTracks[i];const auto& v=y.boneTracks[i];if(u.skeleton!=v.skeleton||u.path!=v.path||u.samples!=v.samples||u.channel!=v.channel||u.node!=v.node)return false;}
  for(size_t i=0;i<x.transformTracks.size();++i){const auto& u=x.transformTracks[i];const auto& v=y.transformTracks[i];if(u.hierarchy!=v.hierarchy||u.path!=v.path||u.samples!=v.samples||u.channel!=v.channel)return false;}
  for(size_t i=0;i<x.faceTracks.size();++i){const auto& u=x.faceTracks[i];const auto& v=y.faceTracks[i];if(u.skeleton!=v.skeleton||u.control!=v.control||u.samples!=v.samples||u.channel!=v.channel)return false;}
  return true;
 }
 // The candidate has already built its new ownership/conflict indexes. Retain
 // only compatible playback, never copy the previous generation's topology or
 // sample leases. Retain the original activation order across generations.
 void RetainCompatible(const EiemDirectory::Package& next,const EiemDirectory::Package& previous,const Player& old){
  std::map<std::string,Playback> retained;
  for(const auto& row:next.shapeAnimations){auto before=previous.shapeAnimations.find(row.first);auto state=old.clips.find(row.first);
   if(before!=previous.shapeAnimations.end()&&state!=old.clips.end()&&Compatible(before->second,row.second)){retained.emplace(row.first,state->second);StopId(row.first);}}
  std::vector<std::string> order;
  for(const auto& row:retained)order.push_back(row.first);
  std::stable_sort(order.begin(),order.end(),[&](const auto& a,const auto& b){
   return retained.at(a).activation<retained.at(b).activation;
  });
  for(const auto& id:order){const auto& clip=next.shapeAnimations.at(id);
   const auto& state=retained.at(id);
   if(state.playing){
    Play(clip);
    clips.at(id)=state;
    if(state.paused){
     active.erase(id);
     if(clip.sampleSource&&!clip.gameClock)pausedSampleClips.insert(id);
    }
    RefreshBoneOwners(id);
    Evaluate(clip);
   }else clips.at(id)=state;
  }
  if(next.program&&previous.program)for(const auto& [id,before]:old.timelines) {
   auto definition=next.program->timelines.find(id);
   const auto& previousDefinition=previous.program->timelines.at(id);
   if(definition==next.program->timelines.end()||definition->second.clips!=previousDefinition.clips||
      definition->second.loop!=previousDefinition.loop||
      !std::all_of(definition->second.clips.begin(),definition->second.clips.end(),
                   [&](const auto& member){return retained.count(member)!=0;}))continue;
   auto timeline=before;
   timeline.members=0;
   for(const auto& member:definition->second.clips){
    auto previousGroup=old.membership.find(member);
    if(previousGroup==old.membership.end()||previousGroup->second!=id||!clips.at(member).playing)continue;
    membership.emplace(member,id);
    active.erase(member);
    ++timeline.members;
   }
   if(timeline.members)timelines.emplace(id,timeline);
  }
  ResolveBoneOutputs(next);
  if(clips.count(old.selectedGroup))selectedGroup=old.selectedGroup;
 }
 size_t ActiveCount()const noexcept{return active.size();}
 size_t LastVisited()const noexcept{return lastVisited;}
 bool MayChangeScalarOutputs()const noexcept{
  return !trackOwners.empty()&&(!active.empty()||!timelines.empty()||!sampleLeases.empty()||!pausedSampleClips.empty());
 }
 size_t LastBoneSamples()const noexcept{return lastBoneSamples;}
 void Stop(const EiemDirectory::ShapeAnimation& clip){StopId(clip.id);}
 void Pause(const EiemDirectory::ShapeAnimation& clip){
  auto& state=clips.at(clip.id);
  if(!state.playing)return;
  SetPaused(clip,!state.paused);
 }
 void StopTimeline(const EiemDirectory::Package& p,std::string id) {
  for(const auto& member:p.program->timelines.at(id).clips){
   auto group=membership.find(member);
   if(group!=membership.end()&&group->second==id)StopId(member);
  }
 }
 void PlayTimeline(const EiemDirectory::Package& p,std::string id) {
  auto current=timelines.find(id);
  if(current!=timelines.end()&&current->second.clock.paused){
   SetTimelinePaused(p,id,false);
   return;
  }
  const auto& members=p.program->timelines.at(id).clips;
  TimelineState timeline;
  timeline.clock.playing=true;
  for(const auto& member:members){
   const auto& clip=p.shapeAnimations.at(member);
   StopId(member);
   Play(clip);
   active.erase(member);
   timeline.duration=(std::max)(timeline.duration,clip.duration);
  }
  timeline.members=members.size();
  timelines.emplace(id,timeline);
  for(const auto& member:members)membership.emplace(member,id);
  selectedGroup=members.front();
 }
 void PauseTimeline(const EiemDirectory::Package& p,const std::string& id) {
  if(auto timeline=timelines.find(id);timeline!=timelines.end())
   SetTimelinePaused(p,id,!timeline->second.clock.paused);
 }
 const std::string* TimelineOf(const std::string& clip) const {
  auto found=membership.find(clip);
  return found==membership.end()?nullptr:&found->second;
 }
 bool TimelinePlaying(const std::string& id) const {return timelines.count(id)!=0;}
 void CopyActiveTimelines(std::set<std::string>& result) const {
  for(const auto& [id,state]:timelines)result.insert(id);
 }
 std::pair<double,double> TimelinePosition(const std::string& id) const {
  const auto& timeline=timelines.at(id);
  return {timeline.clock.time,timeline.duration};
 }
 void SeekTimeline(const EiemDirectory::Package& p,const std::string& id,double seconds) {
  auto& timeline=timelines.at(id);
  timeline.clock.time=std::clamp(seconds,0.,timeline.duration);
  SetTimelinePaused(p,id,true);
  SampleTimeline(p,id,timeline);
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
  if(!clip.SamplesActive()){sampleLeases.erase(clip.id);for(const auto& name:ownedTracks.at(clip.id))output.erase(name);for(const auto& transform:ownedTransforms.at(clip.id))transformOutput.erase(transform);return;}
  if(clip.gameClock)return;
  const EiemAnimationSamples::Data* data=nullptr;
  bool opened=false;
  const auto samples=[&](){if(!opened){data=Samples(clip);opened=true;}return data;};
  double phase=state.time/clip.duration;
  for(const auto& track:clip.tracks)output[track.first]=EiemSampledAnimation::Sample(clip.ScalarSamples(track.first,samples()),phase);
  for(const auto& binding:boneTopology->bindings.at(clip.id))
   if(boneWinners[binding.slot]==binding.candidate)SampleBone(binding.slot,clip,binding.track,samples());
  for(const auto& track:clip.transformTracks)transformOutput[{track.hierarchy,track.path}]=EiemAuthorBoneAnimation::Sample(clip.TransformSamples(track,samples()),phase);}
 void Play(const EiemDirectory::ShapeAnimation& clip){auto& state=clips.at(clip.id);selectedGroup=clip.id;
  DetachTimeline(clip.id);
  if(state.playing&&state.paused){
   state.paused=false;
   pausedSampleClips.erase(clip.id);
   if(clip.DrivesGameRig()||!clip.faceTracks.empty()){
    state.activation=++activationCounter;
    RefreshBoneOwners(clip.id);
   }
   if(!clip.gameClock)active.insert(clip.id);
   return;
  }
  auto found=conflicts.find(clip.id);if(found!=conflicts.end())for(const auto& id:found->second)StopId(id);
  if(clip.DrivesGameRig()&&!gameClip.empty()&&gameClip!=clip.id)StopId(gameClip);
  if(!clip.faceTracks.empty()){if(!faceClip.empty()&&faceClip!=clip.id)StopId(faceClip);faceClip=clip.id;}
  state.playing=true;state.paused=false;state.time=0;
  state.activation=++activationCounter;
  pausedSampleClips.erase(clip.id);
  samplesActive.at(clip.id)=clip.SamplesActive();
  RefreshBoneOwners(clip.id);
  if(clip.DrivesGameRig())gameClip=clip.id;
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
   const auto& definition=p.program->timelines.at(id);
   size_t available=0;
   for(const auto& member:definition.clips){
    auto group=membership.find(member);
    if(group==membership.end()||group->second!=id)continue;
    const auto& clip=p.shapeAnimations.at(member);
    if(clip.SamplesActive()||!clip.nativeOutputs.empty())++available;
    else Evaluate(clip);
   }
   if(!available)continue;
   lastVisited+=available;
   const auto& leader=p.shapeAnimations.at(definition.clips.front());
   auto step=EiemSampledAnimation::Advance(timeline.clock,timeline.duration,definition.loop,
                                           values.at(leader.speedVariable),elapsed);
   if(step==EiemSampledAnimation::Step::Finished){StopTimeline(p,id);changed=true;}
   else if(step==EiemSampledAnimation::Step::Advanced)SampleTimeline(p,id,timeline);
  }
  for(auto it=active.begin();it!=active.end();){const auto& clip=p.shapeAnimations.at(*it++);
   // Numeric sample residency cannot stop another adapter's native output.
   // Evaluate still drops inactive samples without opening their resource.
   if(!clip.SamplesActive()&&clip.nativeOutputs.empty()){bool held=sampleLeases.count(clip.id)!=0;Evaluate(clip);changed|=held;continue;}++lastVisited;auto& state=clips.at(clip.id);
   auto step=EiemSampledAnimation::Advance(state,clip.duration,clip.loop,values.at(clip.speedVariable),elapsed);
   if(step==EiemSampledAnimation::Step::Finished){Stop(clip);changed=true;}else if(step==EiemSampledAnimation::Step::Advanced)Evaluate(clip);
  }return ResolveBoneOutputs(p)||changed;}
 void Prepare(const EiemDirectory::Package& p){clips.clear();output.clear();boneOutput.clear();transformOutput.clear();conflicts.clear();ownedTracks.clear();trackOwners.clear();ownedTransforms.clear();bonePaths.clear();gameBonePaths.clear();gameShapeVariables.clear();faceSkeletons.clear();faceClip.clear();gameClip.clear();selectedGroup.clear();active.clear();lastVisited=0;sampleLeases.clear();
  // Build conflicts once with the control graph, never by scanning Meshes or
  // testing group intersections in the per-frame interpolation path.
  auto topology=std::make_shared<BoneTopology>();
  std::map<BoneTarget,size_t> boneSlots;
  samplesActive.clear();pausedSampleClips.clear();pendingBones.clear();lastBoneSamples=0;
  timelines.clear();membership.clear();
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
  std::map<std::string,std::set<std::string>> nativeOwners;for(const auto& row:p.shapeAnimations){for(const auto& output:row.second.nativeOutputs)nativeOwners[output.hierarchy].insert(row.first);for(const auto& track:row.second.transformTracks)nativeOwners[track.hierarchy].insert(row.first);}
  for(const auto& row:nativeOwners)for(const auto& id:row.second)for(const auto& other:row.second)if(id!=other)conflicts[id].insert(other);
  if(p.program)for(const auto& [id,timeline]:p.program->timelines) {
   for(const auto& member:timeline.clips){
    const auto& clip=p.shapeAnimations.at(member);
    EiemDirectory::Require(!clip.gameClock,id+": game-synchronized clip cannot use a shared Timeline: "+member);
    for(const auto& other:timeline.clips)if(member!=other){
     const auto conflict=conflicts.find(member);
     const auto& peer=p.shapeAnimations.at(other);
     EiemDirectory::Require(!(clip.DrivesGameRig()&&peer.DrivesGameRig())&&
       !(!clip.faceTracks.empty()&&!peer.faceTracks.empty())&&
       (conflict==conflicts.end()||!conflict->second.count(other)),
       id+": clips require exclusive outputs: "+member+" / "+other);
    }
   }
  }
  for(const auto& row:p.shapeAnimations)if(row.second.autoplay)Play(row.second);
  ResolveBoneOutputs(p);}
 double Value(const EiemVariables& manual,const std::string& variable)const{auto found=output.find(variable);return found==output.end()?manual.at(variable):found->second;}
};
}
