#define NOMINMAX
#include "../../src/eiem_author_controls_ini.h"
#include "../../src/eiem_shape_animation_player.h"
#include "../../src/eiem_demand_native_assembly.h"
#include <iostream>
using namespace EiemDirectory;
int main(int argc,char** argv){try{
 if(argc==2){auto catalog=std::make_shared<EiemDemandAuthorResources::Catalog>(std::filesystem::path(argv[1]));EiemDemandNativeAssembly::Author author(catalog);
  Require(author.package.effects.size()==1&&author.package.shapeAnimations.size()==1,"real effect package lost mount/animation declarations");
  auto& output=author.package.shapeAnimations.begin()->second.nativeOutputs.at(0);auto view=output.open();Bytes header(48);Require(view&&view->ReadAt(0,header.data(),header.size())==header.size()&&EiemEffectNative::Archive(header.data(),view->Size()),"real authored native Clip input differs");
  Require(author.package.effects.begin()->second.hierarchy&&author.package.effects.begin()->second.native->bundles.at(0).open,"real attachment hierarchy/native input unresolved");
  std::cout<<"PASS real Blender export -> production Catalog/assembly -> lazy immutable native Animation input\n";
 }
 const std::string text=R"ini([Mod]
format=3
id=Mounts
controls=ini
[Constants]
persist $speed=1
$fx=1
$shape=0
[ControlFx]
variable=$fx
label=Effect
min=0
max=1
[ControlShape]
variable=$shape
label=Shape
min=0
max=1
[HierarchyOrbit]
node.0.path=Pivot
node.0.label=Orbit
node.1.path=Pivot/Tip
node.1.position=0,1,0
[ResourceClip]
type=animation-clip
path=animations/spin.ab
[ResourceEffect]
type=effect
path=effects/ring.effres
[AnimationSpin]
duration=1
speed_variable=$speed
speed=1
loop=1
autoplay=1
key=NUMPAD5
native.0.hierarchy=Orbit
native.0.resource=ResourceClip
native.0.asset=assets/eff/animations/spin.anim
[EffectAttachmentRing]
mode=attach_mesh
variable=$fx
target.prefab=assets/game/weapon.prefab
target.path=assets/game/weapon.mesh
target.asset=Weapon
prefab=assets/eff/ring.prefab
root_name=Ring
bundles=ResourceEffect
root=0
particles=0
hierarchy=Orbit
node=Pivot/Tip
)ini";
 auto sections=ParseIni(Bytes(text.begin(),text.end()));
 auto read=[](const std::vector<Section>& sections){return EiemAuthorControlsIni::Read(sections,
   [](const std::string&){EiemAuthorControlsIni::Samples s;s.scalar={{0,1,0}};return s;},
   [](const std::string&){return EiemAuthorResourceMetadata::Effect{"ResourceEffect","effects/ring.effres",std::string(64,'A'),64};});};
 auto state=read(sections);Require(state.effects.at("Ring").hierarchy->nodes.size()==2,"hierarchy missing");
 auto signedScale=sections;for(auto& s:signedScale)if(s.id=="HierarchyOrbit")s.values["node.1.scale"]="-1,0,2";
 auto scaled=read(signedScale);Require(scaled.effects.at("Ring").hierarchy->nodes.at(1).scale==std::array<float,3>{-1,0,2},"signed/zero Transform scale rejected");
 Package p;p.id="Mounts";p.defaults=state.defaults;p.persistent=state.persistent;p.controls=state.controls;p.shapeAnimations=state.animations;
 EiemShapeAnimation::Player player;player.Prepare(p);const auto& clip=p.shapeAnimations.at("Spin");player.Advance(p,p.defaults,.25);Require(player.clips.at("Spin").time==.25,"native-only shared clock stopped");
 player.Pause(clip);player.Advance(p,p.defaults,.5);Require(player.clips.at("Spin").time==.25,"pause changed mount clock");player.Play(clip);player.Advance(p,p.defaults,1);Require(player.clips.at("Spin").time==.25,"native looping phase differs");
 {auto mixed=p;auto& m=mixed.shapeAnimations.at("Spin");auto source=std::make_shared<EiemAnimationSamples::Source>();
  source->activity=std::make_shared<EiemAnimationSamples::Activity>();unsigned reads=0;source->read=[&](){++reads;EiemAnimationSamples::Data data;data.scalar={{0,1}};return data;};
  m.sampleSource=source;m.tracks["$shape"]={};m.scalarChannels["$shape"]=0;
  EiemShapeAnimation::Player timeline;timeline.Prepare(mixed);timeline.Advance(mixed,mixed.defaults,.25);
  Require(timeline.clips.at("Spin").time==.25&&reads==0&&timeline.output.empty(),"inactive numeric targets froze a mixed native Action or loaded their samples");
  {EiemAnimationSamples::Owner owner(source->activity);timeline.Advance(mixed,mixed.defaults,.25);
   Require(timeline.clips.at("Spin").time==.5&&reads==1&&timeline.output.at("$shape")==.5,"late numeric target did not join the shared native phase");}
  timeline.Advance(mixed,mixed.defaults,.25);Require(timeline.clips.at("Spin").time==.75&&timeline.output.empty(),"numeric retirement froze the native output or retained samples");}
 auto other=clip;other.id="Other";other.speedVariable="$other";other.autoplay=false;p.defaults["$other"]=1;p.persistent.insert("$other");p.shapeAnimations["Other"]=other;player.Prepare(p);player.Play(other);Require(!player.clips.at("Spin").playing,"same hierarchy retained conflicting clip");
 auto rejected=[&](std::vector<Section> bad){bool fail=false;try{read(bad);}catch(const std::exception&){fail=true;}Require(fail,"invalid mount declaration accepted");};
 auto change=[&](const char* section,const char* key,const char* value){auto bad=sections;for(auto& s:bad)if(s.id==section)s.values[key]=value;return bad;};
 rejected(change("HierarchyOrbit","node.1.path","Missing/Tip"));rejected(change("HierarchyOrbit","node.1.rotation","0,0,0,0"));rejected(change("EffectAttachmentRing","node","Missing"));rejected(change("AnimationSpin","native.0.resource","Absent"));rejected(change("ResourceClip","path","../escape.ab"));
 auto mixed=sections;for(auto& s:mixed)if(s.id=="AnimationSpin"){s.values["samples"]="Samples";s.values["track.0"]="$shape";}
 auto mixedState=read(mixed);p.shapeAnimations=mixedState.animations;player.Prepare(p);player.Advance(p,p.defaults,.25);Require(player.output.at("$shape")==.5&&player.clips.at("Spin").time==.25,"mixed outputs use different clocks");
 auto unified=sections;unified.erase(std::remove_if(unified.begin(),unified.end(),[](const Section& section){return section.id=="ResourceClip";}),unified.end());
 for(auto& s:unified)if(s.id=="AnimationSpin"){for(auto i=s.values.begin();i!=s.values.end();)if(Begins(i->first,"native."))i=s.values.erase(i);else ++i;
  s.values["samples"]="Samples";s.values["track.0"]="$shape";s.values["transform.0.hierarchy"]="Orbit";s.values["transform.0.path"]="Pivot";}
 auto readUnified=EiemAuthorControlsIni::Read(unified,[](const std::string&){EiemAuthorControlsIni::Samples samples;samples.scalar={{0,1}};
  std::array<float,10> rest{0,0,0,0,0,0,1,1,1,1},raised{1,0,0,0,0,0,1,1,1,1};samples.bone={{rest,raised}};return samples;},
  [](const std::string&){return EiemAuthorResourceMetadata::Effect{"ResourceEffect","effects/ring.effres",std::string(64,'A'),64};});
 auto& unifiedClip=readUnified.animations.at("Spin");Require(unifiedClip.transformTracks.size()==1&&unifiedClip.transformTracks.front().hierarchy=="Orbit"&&unifiedClip.transformTracks.front().path=="Pivot","unified author Transform binding differs");
 Package unifiedPackage;unifiedPackage.id="Mounts";unifiedPackage.defaults=readUnified.defaults;unifiedPackage.persistent=readUnified.persistent;unifiedPackage.controls=readUnified.controls;unifiedPackage.shapeAnimations=readUnified.animations;
 EiemShapeAnimation::Player unifiedPlayer;unifiedPlayer.Prepare(unifiedPackage);unifiedPlayer.Advance(unifiedPackage,unifiedPackage.defaults,.25);
 auto pose=unifiedPlayer.transformOutput.at({"Orbit","Pivot"});Require(std::abs(pose[0]-.25f)<1e-6&&std::abs(unifiedPlayer.output.at("$shape")-.25)<1e-6,"sampled mount TRS and scalar animation do not share one clock");
 unifiedPlayer.Stop(unifiedPackage.shapeAnimations.at("Spin"));Require(unifiedPlayer.transformOutput.empty(),"stopped author Transform output was retained");
 unifiedPackage.shapeAnimations.at("Spin").clipClock=true;
 unifiedPlayer.Prepare(unifiedPackage);unifiedPlayer.Advance(unifiedPackage,unifiedPackage.defaults,.25);
 Require(std::abs(unifiedPlayer.transformOutput.at({"Orbit","Pivot"})[0]-.25f)<1e-6&&
         std::abs(unifiedPlayer.output.at("$shape")-.25)<1e-6,
         "game rig clip clock did not drive scalar and author Transform tracks");
 auto clipSections=unified;
 const std::string extra=R"ini([SkeletonRig]
[MaterialCloth]
[ControlGlow]
variable=$glow
label=Glow
min=0
max=1
[MaterialTrackGlow]
variable=$glow
material=MaterialCloth
property=_Glow
kind=FLOAT
component=0
)ini";
 auto extraSections=ParseIni(Bytes(extra.begin(),extra.end()));
 clipSections.insert(clipSections.end(),extraSections.begin(),extraSections.end());
 for(auto& s:clipSections){
  if(s.id=="Constants")s.values["$glow"]="0";
  if(s.id=="AnimationSpin"){
   s.values["clock"]="clip";s.values["track.0"]="$glow";
   s.values["bone.1.skeleton"]="Rig";s.values["bone.1.path"]="Root";
  }
 }
 auto clipState=EiemAuthorControlsIni::Read(clipSections,[](const std::string&){
  EiemAuthorControlsIni::Samples samples;samples.scalar={{0,1}};
  std::array<float,10> rest{0,0,0,0,0,0,1,1,1,1},raised{1,0,0,0,0,0,1,1,1,1};
  samples.bone={{rest,raised},{rest,raised}};return samples;
 },[](const std::string&){return EiemAuthorResourceMetadata::Effect{"ResourceEffect","effects/ring.effres",std::string(64,'A'),64};});
 const auto& parsedClip=clipState.animations.at("Spin");
 Require(parsedClip.clipClock&&parsedClip.boneTracks.size()==1&&parsedClip.transformTracks.size()==1&&
         clipState.materialAnimations.count("Spin"),"clip clock mixed INI bindings differ");
 auto gameSections=clipSections;
 for(auto& s:gameSections)if(s.id=="AnimationSpin")s.values["clock"]="game";
 bool gameRejected=false;
 try{EiemAuthorControlsIni::Read(gameSections,[](const std::string&){
  EiemAuthorControlsIni::Samples samples;samples.scalar={{0,1}};
  std::array<float,10> rest{0,0,0,0,0,0,1,1,1,1};samples.bone={{rest,rest},{rest,rest}};return samples;
 },[](const std::string&){return EiemAuthorResourceMetadata::Effect{"ResourceEffect","effects/ring.effres",std::string(64,'A'),64};});}
 catch(const std::exception&){gameRejected=true;}
 Require(gameRejected,"game instance clock accepted an unsynchronized author Transform");
 bool binaryRejected=false;try{EiemRuntimeAuthorDirectory::Writer w;EiemAuthorControlMetadata::Write(w,state);}catch(...){binaryRejected=true;}Require(binaryRejected,"binary controls silently lost native mount data");
 std::cout<<"PASS author mounts: INI hierarchy/provenance validation, legacy native Clip compatibility, shared compressed TRS/scalar clock, stop reset and no binary data loss\n";
 }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
