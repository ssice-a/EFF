#pragma once
namespace EiemDirectory {
// Included inside EiemDirectory after Resource and its verified block helpers.
struct ShapeAnimation {
 struct NativeOutput {std::string hierarchy,file,asset,revision;std::function<std::shared_ptr<const EiemInputSpanView::View>()> open;};
 std::vector<NativeOutput> nativeOutputs;
 struct AudioTrack {
  enum class PlayMode : uint8_t { Sustain = 0, Single = 1, OneShot = 2 };
  enum class StoryPolicy : uint8_t { Allow = 0, Duck = 1, Pause = 2, Stop = 3 };
  enum class MenuPolicy : uint8_t { Allow = 0, Pause = 1, Stop = 2 };
  std::string resource;
  std::filesystem::path filePath;
  std::string fingerprint;
  float volume = 1.f;
  double offset = 0.0;
  bool muteGameBgm = false;
  // Generic standalone audio attributes (100% backward-compatible defaults)
  std::string channel = "timeline";  // "bgm" | "sfx" | "voice" | "timeline"
  PlayMode playMode = PlayMode::Sustain;
  float pitch = 1.f;
  float pitchJitter = 0.f;
  float fadeIn = 0.f;
  float fadeOut = 0.f;
  float cooldown = 0.f;
  uint8_t maxVoices = 4;
  std::string spatial = "2d";  // "2d" | "actor" | "stage" | "effect" | "world"
  float maxDistance = 0.f;     // 0 = inherit global audioMaxDist
  float duckBgm = 0.f;         // 0..1
  StoryPolicy inStory = StoryPolicy::Allow;
  MenuPolicy inMenu = MenuPolicy::Allow;
  bool global = false;
  bool explicitChannel = false;
  bool explicitDuration = false;
 };
 std::string id,label,speedVariable;EiemKeyChord key{};double duration=0,speed=1;bool loop=true,autoplay=false,gameClock=false,clipClock=false;
 bool DrivesGameRig()const noexcept{return gameClock||clipClock;}
 bool HasCamera()const noexcept{return camera.has_value();}
 bool HasAudio()const noexcept{return audio.has_value();}
 std::map<std::string,std::vector<float>> tracks;
 struct BoneTrack {std::string skeleton,path;std::vector<std::array<float,10>> samples;size_t channel=0;size_t node=SIZE_MAX;};
 std::vector<BoneTrack> boneTracks;
 struct TransformTrack {std::string hierarchy,path;std::vector<std::array<float,10>> samples;size_t channel=0;};
 std::vector<TransformTrack> transformTracks;
 std::shared_ptr<const EiemAnimationSamples::Source> sampleSource;
 std::map<std::string,size_t> scalarChannels;
 struct FaceTrack {std::string skeleton,control;std::vector<float> samples;size_t channel=0;};
 std::vector<FaceTrack> faceTracks;
 struct ParentBoneKey {
  double time=0.0;std::string bone;
  bool operator==(const ParentBoneKey& o)const noexcept{return time==o.time&&bone==o.bone;}
  bool operator!=(const ParentBoneKey& o)const noexcept{return !(*this==o);}
 };
 std::vector<ParentBoneKey> parentBoneSchedule;
 std::optional<EiemCameraAnimation::Track> camera;
 std::optional<AudioTrack> audio;
 bool ResolveParentBoneSegment(double clipTime,size_t sampleCount,std::string& outBone,
                               size_t& outMinIdx,size_t& outMaxIdx)const noexcept{
  if(parentBoneSchedule.empty())return false;
  size_t seg=0;
  for(size_t i=1;i<parentBoneSchedule.size();++i){
   if(clipTime+1e-5>=parentBoneSchedule[i].time)seg=i;
   else break;
  }
  outBone=parentBoneSchedule[seg].bone;
  if(sampleCount<2||!(duration>0.0)){
   outMinIdx=0;outMaxIdx=sampleCount?sampleCount-1:0;
   return true;
  }
  const size_t lastIdx=sampleCount-1;
  auto boundaryIdx=[&](double t) noexcept -> size_t {
   const double raw=(std::clamp(t,0.0,duration)/duration)*double(lastIdx);
   const auto r=static_cast<long long>(std::llround(raw));
   return r<=0?0:size_t(std::min<long long>(r,static_cast<long long>(lastIdx)));
  };
  outMinIdx=(seg==0)?0:boundaryIdx(parentBoneSchedule[seg].time);
  if(seg+1>=parentBoneSchedule.size()){
   outMaxIdx=lastIdx;
  }else{
   const size_t nextStart=boundaryIdx(parentBoneSchedule[seg+1].time);
   outMaxIdx=nextStart>outMinIdx?nextStart-1:outMinIdx;
  }
  return true;
 }
 bool SamplesActive()const noexcept{return !sampleSource||sampleSource->Active();}
 const std::vector<float>& ScalarSamples(const std::string& name,const EiemAnimationSamples::Data* data)const{return data?data->scalar.at(scalarChannels.at(name)):tracks.at(name);}
 const std::vector<float>& FaceSamples(const FaceTrack& track,const EiemAnimationSamples::Data* data)const{return data?data->scalar.at(track.channel):track.samples;}
 const std::vector<std::array<float,10>>& BoneSamples(const BoneTrack& track,const EiemAnimationSamples::Data* data)const{return data?data->bone.at(track.channel):track.samples;}
 const std::vector<std::array<float,10>>& TransformSamples(const TransformTrack& track,const EiemAnimationSamples::Data* data)const{return data?data->bone.at(track.channel):track.samples;}
 const std::vector<std::array<float,10>>& CameraTransforms(const EiemAnimationSamples::Data* data)const{return data?data->bone.at(camera->transformChannel):camera->transforms;}
 const std::vector<float>& CameraFovs(const EiemAnimationSamples::Data* data)const{return data?data->scalar.at(camera->fovChannel):camera->fovs;}
 const std::vector<float>* CameraNears(const EiemAnimationSamples::Data* data)const{
  if(!camera||!camera->HasNear())return nullptr;
  return data?&data->scalar.at(camera->nearChannel):&camera->nears;
 }
 const EiemCameraAnimation::CurveData* CameraCurve(const EiemAnimationSamples::Data* data)const{
  if(!camera||!camera->isCurve)return nullptr;
  if(data)return data->cameraCurve?&*data->cameraCurve:nullptr;
  return camera->curve?&*camera->curve:nullptr;
 }
};
inline std::pair<std::string,ShapeAnimation> DecodeShapeAnimation(const Resource& resource){
 Require(resource.kind==8&&resource.blocks.size()==1&&resource.blocks.count("@shape-animation"),"shape animation resource layout");
 const auto& block=resource.blocks.at("@shape-animation");size_t p=block.offset,end=p+block.size;
 auto number=[&](size_t n){Require(p<=end&&n<=end-p,"shape animation truncated");auto value=Le(resource.bytes,p,n);p+=n;return value;};
 auto strings=[&](){auto count=number(4);Require(count<=(end-p)/2,"shape animation string count");std::vector<std::string> result;for(uint64_t i=0;i<count;++i){auto n=number(2);Require(n<=end-p,"shape animation string range");result.push_back(Text(resource.bytes.data()+p,size_t(n)));p+=size_t(n);}return result;};
 auto names=strings();Require(names.size()==5&&Identifier(names[0])&&Identifier(names[1])&&EiemVariableName(names[4]),"shape animation names");ShapeAnimation result;result.id=names[1];result.label=names[2];result.speedVariable=names[4];
 if(!names[3].empty())Require(EiemParseKeyChord(names[3],&result.key),"shape animation shortcut invalid");
 auto scalar=[&](){auto bits=number(8);double value;std::memcpy(&value,&bits,8);Require(std::isfinite(value),"shape animation nonfinite timing");return value;};
 result.duration=scalar();result.speed=scalar();auto loop=number(1),autoPlay=number(1);Require(result.duration>0&&result.speed>0&&loop<=1&&autoPlay<=1,"shape animation playback domain");result.loop=loop!=0;result.autoplay=autoPlay!=0;
 auto count=number(4);Require(count&&count<=(end-p)/14,"shape animation track count");
 for(uint64_t i=0;i<count;++i){auto variable=strings();Require(variable.size()==1&&EiemVariableName(variable[0]),"shape animation track variable");auto samples=number(4);Require(samples>=2&&samples<=(end-p)/4,"shape animation sample range");std::vector<float> values;values.reserve(size_t(samples));for(uint64_t n=0;n<samples;++n){uint32_t bits=uint32_t(number(4));float value;std::memcpy(&value,&bits,4);Require(std::isfinite(value),"shape animation sample nonfinite");values.push_back(value);}Require(result.tracks.emplace(variable[0],std::move(values)).second,"shape animation duplicate track");}
 Require(p==end,"shape animation trailing bytes");return {names[0],std::move(result)};
}
} // namespace EiemDirectory
