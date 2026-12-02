#define EIEM_PANEL_TEST
#include "../../src/eiem_resource_entry.cpp"
#include <iostream>
#include <thread>
#include <future>
#include <wct.h>
#pragma comment(lib,"advapi32.lib")

namespace TestPanel {
using namespace Entry;
using namespace RuntimeControls;
using EiemControlPanel::Action;
UINT physical=0;
UINT physicalModifiers=0;
bool Sample(const EiemKeyChord& chord) { return physical==chord.vk&&physicalModifiers==chord.modifiers; }
size_t animationKeySamples=0;
bool CountAnimationKey(const EiemKeyChord& chord){++animationKeySamples;return Sample(chord);}
Package Make(const std::string& id,std::string character={}) {
  Package p;p.id=id;p.root=std::filesystem::temp_directory_path()/"eff-panel-fixture"/id;
  p.defaults={{"$switch",0},{"$shape",0}};p.controls["$shape"]={u8"体型",0,1};
  p.bindings={{"衣装切换","$switch","cycle",{VK_NUMPAD1,0},{0,1,2},1,u8"外套切换组"},
              {"increase","$shape","hold",{VK_UP,0},{1},1},
              {"set","$switch","press",{'P',0},{2},1}};
  if(character.empty()){character=id;std::transform(character.begin(),character.end(),character.begin(),[](unsigned char c){return char(std::tolower(c));});}
  p.targetIndex[Identity{"assets/beyond/arts/entity/actor/girl/"+character+"/models/body.asset","body"}]="body";
  return p;
}
std::shared_ptr<const std::vector<Package>> Graph(std::vector<Package> p) {
  return std::make_shared<const std::vector<Package>>(std::move(p));
}
void Install(std::vector<Package> packages,bool merge=false) {
  auto candidate=Prepare(Graph(std::move(packages)),EiemGlobalConfig{});
  if(merge) MergeLive(candidate,Sample);Swap(candidate);
}
void Queue(Action action,const std::string& mod,const std::string& name={},double value=0,
           std::shared_ptr<const EiemControlPanel::Snapshot> view={}) {
  if(!view) view=panel.Read();
  Require(panel.Submit({view->revision,view->scope,action,mod,name,value}),"panel queue full");
}
void Frame(bool focus=true,double delta=.25) {PanelCommands(focus,Sample);PollControls(focus,delta,Sample);}
void AnimationChecks(){
 auto p=Make("Anim");ShapeAnimation clip;clip.id="wing";clip.label="wing";clip.key={VK_F6,0};clip.duration=1;clip.speedVariable="$speed";clip.tracks["$shape"]={0,.5f,1};p.shapeAnimations.emplace(clip.id,clip);p.defaults["$speed"]=1;
 {auto valid=p;valid.persistent.insert("$speed");ValidateShapeAnimations(valid);
  auto bad=valid;bad.shapeAnimations.at("wing").speedVariable="$shape";bool rejected=false;try{ValidateShapeAnimations(bad);}catch(const std::exception&){rejected=true;}Require(rejected,"animation speed aliases shape");
  bad=valid;auto duplicate=clip;duplicate.id="other";bad.shapeAnimations.emplace(duplicate.id,duplicate);rejected=false;try{ValidateShapeAnimations(bad);}catch(const std::exception&){rejected=true;}Require(rejected,"animation speed aliases another group");}
 physical=0;panel.open=false;LoadControls(Graph({p}));physical=VK_F6;Frame(true,0);AdvanceAnimations(.25);Require(std::abs(ShapeValue("Anim","$shape")-.25)<1e-6,"animation play sample");Require(variables.at("Anim").at("$shape")==0,"animated output changed manual preferences");
 auto immutable=panel.Read();panel.open=true;Queue(Action::AnimationSpeed,"Anim","wing",2);Frame(true,0);Require(animations.at("Anim").clips.at("wing").time==.25,"speed reset phase");AdvanceAnimations(.125);Require(std::abs(ShapeValue("Anim","$shape")-.5)<1e-6,"speed rate differs");
 Queue(Action::AnimationPause,"Anim","wing");Frame(true,0);AdvanceAnimations(.5);Require(ShapeValue("Anim","$shape")==.5,"paused clip advances");
 Queue(Action::AnimationPlay,"Anim","wing");Frame(true,0);AdvanceAnimations(.25);Require(std::abs(ShapeValue("Anim","$shape"))<1e-6,"loop wrap");
 Queue(Action::Value,"Anim","$shape",.7);Frame(true,0);Require(!animations.at("Anim").clips.at("wing").playing&&ShapeValue("Anim","$shape")==.7,"manual slider handoff");
 Queue(Action::AnimationSpeed,"Anim","wing",0);Frame(true,0);Require(variables.at("Anim").at("$speed")==2,"zero speed accepted");
 Queue(Action::AnimationReset,"Anim","wing");Frame(true,0);Require(variables.at("Anim").at("$speed")==1,"default speed reset");
 Queue(Action::AnimationSeek,"Anim","wing",.25);
 Queue(Action::AnimationSeek,"Anim","wing",.75);
 Frame(true,0);AdvanceAnimations(.5);
 const auto seek=panel.Read()->animations.at(p.id).at(clip.id);
 Require(seek.playing&&seek.paused&&seek.time==.75&&ShapeValue(p.id,"$shape")==.75,
         "timeline did not preview the last queued pose and hold it");
 Queue(Action::AnimationPlay,"Anim","wing");Frame(true,0);AdvanceAnimations(.125);
 Require(ShapeValue(p.id,"$shape")==.875,"timeline did not resume from the preview pose");
 Queue(Action::AnimationStop,"Anim","wing");Frame(true,0);
 p.persistent.insert("$speed");auto fixtureRoot=std::filesystem::current_path()/"bin"/("eff-animation-speed-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));std::filesystem::create_directories(fixtureRoot);auto speedPackage=p;speedPackage.root=fixtureRoot;
 EiemVariables saved=p.defaults;saved["$speed"]=1.75;EiemEntryPreferences::Write(fixtureRoot/"state.ini",{{"$speed",1.75}},p.id);EiemEntryPreferences fresh;Require(fresh.Preview(speedPackage).at("$speed")==1.75,"animation speed restart persistence");std::filesystem::remove(fixtureRoot/"state.ini");std::filesystem::remove(fixtureRoot);
 auto stale=panel.Read();Install({p},true);Queue(Action::AnimationPlay,"Anim","wing",0,stale);Frame(true,0);Require(!animations.at("Anim").clips.at("wing").playing,"stale animation command survived reload");
 Require(!immutable->animations.at("Anim").at("wing").paused,"animation snapshot mutated");
 panel.open=false;physical=0;Frame(true,0);physical=VK_F6;Frame(true,0);Require(animations.at("Anim").clips.at("wing").playing,"animation restart");physical=VK_UP;Frame(true,.1);Require(!animations.at("Anim").clips.at("wing").playing,"manual key handoff");
 p.shapeAnimations.at("wing").loop=false;physical=0;LoadControls(Graph({p}));animations.at("Anim").Play(p.shapeAnimations.at("wing"));AdvanceAnimations(1.5);Require(!animations.at("Anim").clips.at("wing").playing,"once clip did not stop");
 Install({},true);panel.open=false;physical=0;
}
void CompiledAnimationChecks(){
 auto plain=Make("CompiledPlain"),animated=Make("CompiledAnim");
 ShapeAnimation clip;clip.id="wing";clip.key={VK_F6,0};clip.duration=1;clip.speedVariable="$speed";clip.tracks["$shape"]={0,.5f,1};
 animated.shapeAnimations.emplace(clip.id,clip);animated.defaults["$speed"]=1;
 auto graph=Graph({plain,animated});auto candidate=FullResourceReload::CompiledControls(graph,EiemResourceReloadPlan::Plan{},EiemGlobalConfig{});
 Require(candidate.animations.count(plain.id)&&candidate.animations.count(animated.id),"compiled reload omitted per-package animation players");
 Require(candidate.animations.at(animated.id).clips.count(clip.id)&&candidate.panelSnapshot->animations.at(animated.id).count(clip.id),"compiled reload omitted animation clips/UI snapshot");
 physical=VK_F6;panel.open=false;MergeLive(candidate,Sample);Swap(candidate);AdvanceAnimations(.25);
 Require(ShapeValue(plain.id,"$shape")==0&&!animations.at(animated.id).clips.at(clip.id).playing,"compiled reload lost manual shapes or triggered a held animation key");
 physical=0;Frame(true,0);physical=VK_F6;Frame(true,0);AdvanceAnimations(.25);
 Require(std::abs(ShapeValue(animated.id,"$shape")-.25)<1e-6,"compiled reload animation playback failed");
 Install({},true);panel.open=false;physical=0;
 std::cout<<"PASS compiled F10 controls preserve players for plain/animated packages, clips/UI, held-key edges and shape sampling\n";
}
void ShapePanelVisibilityChecks(){
 auto p=Make("ShapePanel");
 p.parts["Body"].shapes={{"Keyed","$shape"},{"Animation only","$animated"},{"Event","$event"}};
 p.parts["Body"].sourceShapes={{"Source","$source"}};
 auto program=std::make_shared<EiemControlProgram::Program>();
 using Instruction=EiemControlProgram::Instruction;
 program->events.push_back({"Event","Action","press",{VK_F7,0}});
 program->actions["Action"].code.push_back({Instruction::Call,"Nested"});
 program->actions["Nested"].code.push_back({Instruction::Assign,"$event"});
 p.program=program;
 Require(EiemControlPanel::ShapesWithoutKeys(p)==std::set<std::string>{"$animated","$source"},
         "Ins did not distinguish key-driven shape weights from animation-only channels");
}
void AnimationDefaultReloadChecks(){
 auto p=Make("AnimationDefaultReload");p.bindings.clear();p.defaults["$speed"]=1;p.persistent.insert("$speed");
 ShapeAnimation clip;clip.id="Rotate";clip.duration=4;clip.speedVariable="$speed";clip.loop=clip.autoplay=true;clip.tracks["$shape"]={0,1};p.shapeAnimations.emplace(clip.id,clip);
 physical=0;panel.open=true;Install({p});AdvanceAnimations(1);
 auto changed=p;changed.defaults["$speed"]=.5;changed.shapeAnimations.at(clip.id).speed=.5;
 Install({changed},true);Require(variables.at(p.id).at("$speed")==.5,"F10 retained the untouched old animation speed instead of the edited author default");
 Require(animations.at(p.id).clips.at(clip.id).time==1,"edited default speed reset compatible animation phase");
 AdvanceAnimations(1);Require(animations.at(p.id).clips.at(clip.id).time==1.5,"F10 did not apply the new speed to the preserved animation clock");
 Queue(Action::AnimationSpeed,p.id,clip.id,2);Frame(true,0);auto newer=changed;newer.defaults["$speed"]=.25;newer.shapeAnimations.at(clip.id).speed=.25;
 Install({newer},true);Require(variables.at(p.id).at("$speed")==2,"F10 lost an explicit runtime speed override");
 Install({});panel.open=false;
 std::cout<<"PASS animation F10 applies changed untouched defaults, retains runtime overrides and preserves phase\n";
}
void AnimationGroupReloadChecks(){
 auto p=Make("ActionReload");p.bindings.clear();p.defaults["$speed"]=1;p.persistent.insert("$speed");
 ShapeAnimation spin;spin.id="Spin";spin.duration=4;spin.speedVariable="$speed";spin.loop=spin.autoplay=true;spin.tracks["$shape"]={0,1};p.shapeAnimations.emplace(spin.id,spin);
 physical=0;panel.open=false;Install({p});AdvanceAnimations(1);animations.at(p.id).Pause(spin);
 auto expanded=p;auto extra=spin;extra.id="Extra";extra.autoplay=false;extra.speedVariable="$extra_speed";extra.tracks.clear();extra.tracks["$extra"]={1,0};expanded.defaults["$extra_speed"]=1;expanded.defaults["$extra"]=0;expanded.shapeAnimations.emplace(extra.id,extra);
 Install({expanded},true);
 auto state=animations.at(p.id).clips.at(spin.id);
 Require(state.playing&&state.paused&&state.time==1&&ShapeValue(p.id,"$shape")==.25,
   "adding another Action reset a retained paused Action and its evaluated output");
 animations.at(p.id).Play(expanded.shapeAnimations.at(spin.id));animations.at(p.id).Play(extra);AdvanceAnimations(.5);
 auto changed=expanded;changed.shapeAnimations.at(extra.id).tracks.at("$extra")={0,2};Install({changed},true);
 Require(animations.at(p.id).clips.at(spin.id).time==1.5&&!animations.at(p.id).clips.at(extra.id).playing,
   "editing one Action reset an unrelated timeline or retained stale changed samples");
 auto removed=p;Install({removed},true);Require(animations.at(p.id).clips.size()==1&&animations.at(p.id).clips.at(spin.id).time==1.5,
   "deleting an Action reset retained playback or copied obsolete group topology");
 animations.at(p.id).Stop(spin);Install({expanded},true);Require(!animations.at(p.id).clips.at(spin.id).playing,
   "F10 restarted a compatible Action explicitly stopped by the user");
 Install({});panel.open=false;
 std::cout<<"PASS per-Action F10: add/edit/delete preserve unrelated time/pause/output, changed samples reset, stopped remains stopped\n";
}
void InstalledAnimationKeyChecks(){
 auto p=Make("ZFY-test");p.authorId="ZFY";EiemComposedPackage::AssignInstalledIdentity(p);
 ShapeAnimation clip;clip.id="legacy-shape";clip.label="Existing shape animation";
 clip.key={VK_NUMPAD5,0};clip.duration=1.92;clip.loop=true;clip.speedVariable="$speed";
 clip.tracks["$shape"]={0,1,0};p.defaults["$speed"]=1;p.shapeAnimations.emplace(clip.id,clip);
 // Released packages contain a speed press binding on the same animation key.
 p.bindings.push_back({"KeyAnimationLegacy","$speed","press",{VK_NUMPAD5,0},{1},1,"Existing shape animation"});
 physical=0;panel.open=false;Install({p});Frame(true,0);
 physical=VK_NUMPAD5;Frame(true,0);AdvanceAnimations(.48);
 Require(animations.at(p.id).clips.at(clip.id).playing&&std::abs(ShapeValue(p.id,"$shape")-.5)<1e-6,
         "installed author animation did not start alongside its legacy speed binding");
 physical=0;Frame(true,0);panel.open=true;Queue(Action::AnimationPause,p.id,clip.id);Frame(true,0);AdvanceAnimations(.5);
 Require(animations.at(p.id).clips.at(clip.id).time==.48,"installed animation panel pause advanced time");
 Queue(Action::AnimationPlay,p.id,clip.id);Frame(true,0);AdvanceAnimations(1.92);
 Require(std::abs(animations.at(p.id).clips.at(clip.id).time-.48)<1e-6,"installed animation loop changed phase");
 Queue(Action::AnimationStop,p.id,clip.id);Frame(true,0);
 Require(!animations.at(p.id).clips.at(clip.id).playing&&ShapeValue(p.id,"$shape")==0,"installed animation stop did not restore manual value");
 panel.editingText=true;physical=VK_NUMPAD5;Frame(true,0);
 Require(!animations.at(p.id).clips.at(clip.id).playing,"animation shortcut fired during text input");
 panel.editingText=false;Frame(true,0);
 Require(!animations.at(p.id).clips.at(clip.id).playing,"leaving text input replayed a held shortcut");
 physical=0;Frame(true,0);physical=VK_NUMPAD5;Frame(true,0);
 Require(animations.at(p.id).clips.at(clip.id).playing,"open Ins blocked an animation shortcut outside text input");
 physical=0;Frame(true,0);physical=VK_NUMPAD5;Frame(true,0);
 Require(!animations.at(p.id).clips.at(clip.id).playing,"open Ins blocked the second press to stop playback");
 Require(EiemControlPanel::ModLabel(p).find("_INSTANCE_")==std::string::npos,"panel label contains installed hash");
 Install({},true);physical=0;panel.open=false;
 std::cout<<"PASS installed Mod ID: legacy Num5 speed binding, shared playback clock, Ins pause/resume/stop and readable label\n";
}
void SharedChannelAnimationChecks(){
 auto p=Make("Shared");p.controls["$other"]={"other",0,1};p.defaults["$other"]=.3;
 auto clip=[&](const std::string& id,const std::string& variable,UINT key){ShapeAnimation c;c.id=id;c.label=id;c.key={key,0};c.duration=1;c.speedVariable="$speed_"+id;c.tracks[variable]={0,.5f,1};p.defaults[c.speedVariable]=1;p.persistent.insert(c.speedVariable);p.shapeAnimations[id]=c;};
 clip("open","$shape",VK_F6);clip("close","$shape",VK_F7);clip("other","$other",VK_F8);
 p.shapeAnimations.at("close").tracks["$shape"]={1,.5f,0};ValidateShapeAnimations(p);
 physical=0;panel.open=false;LoadControls(Graph({p}));physical=VK_F6;Frame(true,0);AdvanceAnimations(.25);
 physical=0;Frame(true,0);physical=VK_F8;Frame(true,0);AdvanceAnimations(.1);
 Require(animations.at(p.id).clips.at("open").playing&&animations.at(p.id).clips.at("other").playing,"disjoint shape channels cannot play concurrently");
 panel.open=true;Queue(Action::AnimationPause,p.id,"open");Frame(true,0);Queue(Action::AnimationPlay,p.id,"close");Frame(true,0);
 auto& player=animations.at(p.id);Require(!player.clips.at("open").playing&&player.clips.at("close").playing&&player.clips.at("other").playing,"new animation failed to replace only its shared-channel conflicts");
 auto snapshot=panel.Read();Require(!snapshot->animations.at(p.id).at("open").playing&&snapshot->animations.at(p.id).at("close").playing,"replaced group UI state is stale");
 Require(ShapeValue(p.id,"$shape")==1,"replacement did not publish the new initial pose");
 Queue(Action::AnimationStop,p.id,"open");Frame(true,0);Require(ShapeValue(p.id,"$shape")==1,"stopping inactive group erased another group's output");
 AdvanceAnimations(.25);Require(std::abs(ShapeValue(p.id,"$shape")-.75)<1e-6,"shared-channel replacement sampling failed");
 Queue(Action::Value,p.id,"$shape",.4);Frame(true,0);Require(!player.clips.at("close").playing&&player.clips.at("other").playing&&ShapeValue(p.id,"$shape")==.4,"manual shape handoff stopped unrelated animation");
 Install({},true);panel.open=false;physical=0;
 std::cout<<"PASS shared-channel groups: validation, keys/Ins replacement including paused clips, disjoint playback, UI state and inactive stop/manual handoff\n";
}
void AnimationSchedulingChecks(){
 auto p=Make("IndexedAnim");p.bindings.clear();
 for(size_t i=0;i<2000;++i){ShapeAnimation clip;clip.id="clip_"+std::to_string(i);clip.duration=1;clip.speedVariable="$speed_"+std::to_string(i);auto variable="$channel_"+std::to_string(i);clip.tracks[variable]={0,1};
  p.defaults[variable]=0;p.controls[variable]={variable,0,1};p.defaults[clip.speedVariable]=1;p.persistent.insert(clip.speedVariable);if(i==0)clip.key={VK_F6,0};p.shapeAnimations.emplace(clip.id,clip);}
 ValidateShapeAnimations(p);std::vector<Package> packages;
 for(size_t i=0;i<64;++i){auto plain=Make("Plain_"+std::to_string(i));plain.bindings.clear();packages.push_back(std::move(plain));}packages.push_back(p);
 physical=VK_F6;panel.open=false;auto candidate=Prepare(Graph(std::move(packages)),EiemGlobalConfig{});
 Require(candidate.animationKeys.size()==1&&candidate.animationPackages==std::vector<size_t>{64},"prepared animation indexes scan keyless groups/plain packages");
 MergeLive(candidate,CountAnimationKey);Require(candidate.animationKeys.size()==1&&candidate.animationPackages.size()==1,"MergeLive duplicates prepared animation indexes");Swap(candidate);
 animationKeySamples=0;PollControls(true,0,CountAnimationKey);Require(animationKeySamples==1&&!animations.at(p.id).clips.at("clip_0").playing,"indexed keys resample keyless clips or synthesize held edge");
 physical=0;PollControls(true,0,CountAnimationKey);physical=VK_F6;PollControls(true,0,CountAnimationKey);AdvanceAnimations(.25);
 Require(animations.at(p.id).LastVisited()==1&&ShapeValue(p.id,"$channel_0")==.25,"indexed playback missed active group or sampled dormant groups");
 auto copied=animations;AdvanceAnimations(.25);Require(copied.at(p.id).clips.at("clip_0").time==.25,"published player copy shares active playback state");
 Install({},true);Require(animationKeys.empty()&&animationPackages.empty(),"removed Mod retained animation indexes");panel.open=false;physical=0;
 std::cout<<"PASS animation scheduling: 2000 groups/64 plain packages, prepared key/package indexes, MergeLive, held-key edges, active sampling, copy and removal\n";
}
void AnimationGroupSwitchChecks(){
 auto mod=Make("AnimationGroups"),other=Make("OtherAnimationGroups");
 mod.bindings.clear();other.bindings.clear();
 using Sample=EiemAuthorBoneAnimation::TransformSample;
 auto add=[&](Package& owner,const std::string& id,float offset,EiemKeyChord key){
  ShapeAnimation clip;clip.id=clip.label=id;clip.key=key;
  clip.duration=1;clip.speedVariable="$speed_"+id;
  owner.defaults[clip.speedVariable]=1;
  for(const auto* rig:{"Lead","Partner"})
   clip.boneTracks.push_back({rig,"Root",{Sample{offset,0,0,0,0,0,1,1,1,1},
                                         Sample{offset+1,0,0,0,0,0,1,1,1,1}}});
  owner.shapeAnimations.emplace(id,std::move(clip));
 };
 add(mod,"A",1,{VK_F6,0});
 add(mod,"B",3,{VK_F6,0});
 add(mod,"C",5,{VK_F6,MOD_SHIFT});
 add(other,"D",7,{VK_F7,0});
 physical=0;panel.open=false;Install({mod,other});
 auto check=[&](const char* group,double value){
  const auto& player=animations.at(mod.id);
  Require(panel.Read()->animationSelection.at(mod.id)==group,"animation dropdown selection diverged");
  Require(player.ActiveCount()==1&&player.boneOutput.size()==2,"animation groups overlapped or lost a rig");
  for(const auto* rig:{"Lead","Partner"})
   Require(player.boneOutput.at({rig,"Root"})[0]==value,"group did not switch every rig");
 };
 Require(animationKeys.size()==3,"duplicate chord was not indexed as one group cycle");
 auto press=[&](UINT key,UINT modifiers=0){physical=0;Frame(true,0);physical=key;physicalModifiers=modifiers;Frame(true,0);};
 press(VK_F7);press(VK_F6);check("A",1);
 Frame(true,0);check("A",1);
 press(VK_F6);check("B",3);
 AdvanceAnimations(.25);check("B",3.25);
 Install({mod,other},true);Frame(true,0);check("B",3.25);
 press(VK_F6);check("A",1);
 press(VK_F6,MOD_SHIFT);check("C",5);
 panel.open=true;Queue(Action::AnimationSelect,mod.id,"B");Frame(true,0);check("B",3);
 Queue(Action::AnimationStop,mod.id,"B");Frame(true,0);
 Require(animations.at(mod.id).boneOutput.empty()&&panel.Read()->animationSelection.at(mod.id)=="B",
         "stopping a group lost its selection or left bone output");
 Require(animations.at(other.id).clips.at("D").playing,"one Mod's group switch stopped another Mod");
 Install({});panel.open=false;physical=0;physicalModifiers=0;
 std::cout<<"PASS animation group switch: multi-rig output, shared and modified chords, dropdown, F10 and Mod isolation\n";
}
void ProgramChecks(){
 const std::string source=R"ini([Constants]
persist $speed=1
[ParameterMode]
variable=$mode
type=bool
default=true
public=true
[ParameterValue]
variable=$value
default=0.2
min=0
max=1
public=true
[ParameterActual]
variable=$actual
value=$value * 2
min=0
max=2
public=true
[ParameterPrivate]
variable=$private
default=0
[ParameterReset]
variable=$reset
type=int
default=2
persist=true
reload=reset
min=0
max=5
[ActionToggle]
public=true
code=
    $mode = !$mode
[ActionSample]
public=true
code=
    $value = $value + 0.1
[ActionFail]
public=true
code=
    $mode = false
    $value = 2
[ActionHold]
code=
    $private = $private + $dt
[EventToggle]
key=F7
action=ActionToggle
[EventRelease]
key=F8
trigger=release
action=ActionToggle
[EventHold]
key=F9
trigger=hold
action=ActionHold
[AnimationPulse]
samples=ResourceSamples
duration=1
speed_variable=$speed
speed=1
loop=true
autoplay=false
track.0=$value
[MaterialExample]
path=example.effres
[BindingValue]
target=material.float
material=MaterialExample
property=_Probe
value=$actual
[BindingAlpha]
target=material.color
material=MaterialExample
property=_BaseColor
channel=a
value=$value
[UISettings]
type=group
label=Settings
expanded=true
[UIMode]
type=checkbox
parent=UISettings
variable=$mode
)ini";
 auto ini=EiemDirectory::ParseIni(Bytes(source.begin(),source.end()));
 auto state=EiemAuthorControlsIni::Read(ini,[](const auto&){EiemAuthorControlsIni::Samples s;s.scalar={{0,1}};return s;},[](const auto&){return EiemAuthorResourceMetadata::Effect{};});
 Package p;p.id="Unified";p.root=std::filesystem::temp_directory_path()/"eff-panel-fixture"/p.id;EiemAuthorControlMetadata::Apply(state,p);
 ValidateShapeAnimations(p);physical=0;panel.open=false;LoadControls(Graph({p}));
 double property=0;Require(RuntimeMaterials::Channel(p.id,"$binding_BindingValue",property)&&std::abs(property-.4)<1e-6,"manual/derived material property not driven");
 physical=VK_F7;Frame(true,0);Require(variables.at(p.id).at("$mode")==0,"program key action");Frame(true,0);Require(variables.at(p.id).at("$mode")==0,"program press repeated");
 physical=0;Frame(true,0);panel.open=true;Queue(Action::InvokeAction,p.id,"ActionToggle");Frame(true,0);Require(variables.at(p.id).at("$mode")==1,"program UI action differs from key");
 Queue(Action::Value,p.id,"$actual",1);Queue(Action::Value,p.id,"$private",10);Frame(true,0);Require(variables.at(p.id).at("$actual")==0&&variables.at(p.id).at("$private")==0,"private/computed writes accepted");
 Queue(Action::InvokeAction,p.id,"ActionFail");Frame(true,0);Require(variables.at(p.id).at("$mode")==1&&variables.at(p.id).at("$value")==.2&&panel.Read()->errors.count(p.id),"failed action partially committed");
 Queue(Action::AnimationPlay,p.id,"Pulse");Frame(true,0);AdvanceAnimations(.5);
 Require(variables.at(p.id).at("$value")==.2&&ShapeValue(p.id,"$value")==.5&&panel.Read()->effective.at(p.id).at("$actual")==1,"set/effective values not distinct");
 auto oldView=panel.Read();Install({p},true);Require(animations.at(p.id).clips.at("Pulse").time==.5&&ShapeValue(p.id,"$value")==.5,"control-only reload restarted compatible timeline");
 Queue(Action::InvokeAction,p.id,"ActionToggle",0,oldView);Frame(true,0);Require(variables.at(p.id).at("$mode")==1,"stale program UI action crossed F10");
 Queue(Action::InvokeAction,p.id,"ActionSample");Frame(true,0);Require(std::abs(variables.at(p.id).at("$value")-.6)<1e-6&&!animations.at(p.id).clips.at("Pulse").playing,"action did not read animation sample or hand off ownership");
 Require(RuntimeMaterials::Channel(p.id,"$binding_BindingValue",property)&&std::abs(property-1.2)<1e-6,"property binding did not follow action");
 variables.at(p.id).at("$reset")=4;Install({p},true);Require(variables.at(p.id).at("$reset")==2&&std::abs(variables.at(p.id).at("$value")-.6)<1e-6,"parameter reset/preserve migration");
 auto changed=p;auto program=std::make_shared<EiemControlProgram::Program>(*p.program);program->parameters.at("$value").type=EiemControlProgram::Type::Integer;program->parameters.at("$value").initial=0;changed.program=program;changed.defaults["$value"]=0;
 Install({changed},true);Require(variables.at(p.id).at("$value")==0,"type changed parameter retained incompatible value");
 Install({p},true);panel.open=false;physical=VK_F8;Frame(true,0);physical=0;Frame(true,0);Require(variables.at(p.id).at("$mode")==0,"release action");
 physical=VK_F9;Frame(true,.25);Require(variables.at(p.id).at("$private")==.25,"hold action dt");
 physical=0;Frame(false,0);physical=VK_F7;Frame(false,0);Frame(true,0);Require(variables.at(p.id).at("$mode")==0,"focus synthesized program key edge");
 auto reserved=p;auto bad=std::make_shared<EiemControlProgram::Program>(*p.program);bad->events.front().key={VK_F10,0};reserved.program=bad;bool rejected=false;try{Prepare(Graph({reserved}),EiemGlobalConfig{});}catch(const std::exception&){rejected=true;}Require(rejected,"program event overlaps F10");
 auto recovering=p;auto formula=std::make_shared<EiemControlProgram::Program>(*p.program);formula->parameters.at("$actual").computed=EiemControlProgram::Expression("(1 - $value) / (1 - $value)",p.defaults,"recovering");recovering.program=formula;
 Install({recovering});panel.open=true;Queue(Action::Value,p.id,"$value",1);Frame(true,0);Require(panel.Read()->errors.count(p.id)&&ShapeValue(p.id,"$actual")==1,"failed expression did not retain last effective state");
 Queue(Action::Value,p.id,"$value",.4);Frame(true,0);Require(!panel.Read()->errors.count(p.id)&&ShapeValue(p.id,"$actual")==1,"corrected expression retained stale error");
 auto& alpha=p.materialTracks.at("$binding_BindingAlpha");
 Require(alpha.kind=="COLOR"&&alpha.component==3&&RuntimeMaterials::Channel(p.id,"$binding_BindingAlpha",property)&&property==.4,
         "panel command did not update the alpha channel in the same frame");
 Install({},true);panel.open=false;physical=0;
 std::cout<<"PASS unified INI program: shared key/UI actions, atomic failure, timeline effective values, material adapter, F10 migration/phase/stale commands, domains and focus\n";
}
Package ProgramPackage(const std::string& source,const std::string& id) {
 auto ini=EiemDirectory::ParseIni(Bytes(source.begin(),source.end()));
 auto state=EiemAuthorControlsIni::Read(ini,[](const auto&){EiemAuthorControlsIni::Samples s;s.scalar={{0,1}};return s;},[](const auto&){return EiemAuthorResourceMetadata::Effect{};});
 Package p;p.id=id;p.root=std::filesystem::temp_directory_path()/"eff-panel-fixture"/id;
 EiemAuthorControlMetadata::Apply(state,p);return p;
}
void UnifiedWriteChecks(){
 auto p=ProgramPackage("[ParameterX]\nvariable=$x\ndefault=0\nmin=0\nmax=1\n"
  "[ParameterSpeed]\nvariable=$speed\ndefault=1\nmin=0.1\nmax=2\npersist=true\npublic=true\n"
  "[AnimationPulse]\nsamples=ResourceSamples\nduration=1\nspeed_variable=$speed\nspeed=1\nloop=true\nautoplay=false\ntrack.0=$x\n","WriteDomains");
 physical=0;panel.open=true;Install({p});
 Queue(Action::AnimationSpeed,p.id,"Pulse",5);Frame(true,0);
 Require(variables.at(p.id).at("$speed")==1,"rejected animation speed changed live state");
 Queue(Action::AnimationSpeed,p.id,"Pulse",1.5);Frame(true,0);
 Require(variables.at(p.id).at("$speed")==1.5,"valid animation speed was rejected after domain failure");
 // Defend the runtime even when a legacy/in-memory caller did not pass the
 // author validator. Rejected input must not steal a playing track.
 p.bindings={{"LegacyInvalid","$x","press",{VK_F7,0},{2},1}};
 Install({p});Queue(Action::AnimationPlay,p.id,"Pulse");Frame(true,0);panel.open=false;physical=VK_F7;Frame(true,0);
 Require(variables.at(p.id).at("$x")==0&&animations.at(p.id).clips.at("Pulse").playing,"invalid legacy key changed state or animation ownership");
 auto computed=ProgramPackage("[ParameterX]\nvariable=$x\nvalue=1\n","ComputedWrite");
 computed.bindings={{"LegacyComputed","$x","press",{VK_F7,0},{2},1}};
 physical=0;Install({computed});physical=VK_F7;Frame(true,0);
 Require(variables.at(computed.id).at("$x")==0&&ShapeValue(computed.id,"$x")==1,"legacy key wrote a computed parameter");
 auto queued=ProgramPackage("[ParameterX]\nvariable=$x\ndefault=0.2\nmin=0\nmax=1\npublic=true\n"
   "[ActionIncrement]\npublic=true\ncode=$x=$x+0.1\n","QueuedWrite");
 physical=0;Install({queued});panel.open=true;EffectiveValues(queued.id);
 Queue(Action::Value,queued.id,"$x",.6);Queue(Action::InvokeAction,queued.id,"ActionIncrement");Frame(true,0);
 Require(std::abs(variables.at(queued.id).at("$x")-.7)<1e-9,"action read an effective value preceding the queued slider commit");
 Install({});panel.open=false;
 std::cout<<"PASS unified parameter writes: animation speed/legacy/computed domains, atomic ownership and ordered slider/action commits\n";
}
void ExternalControlChecks(){
 auto first=Make("ExternalA"),second=Make("ExternalB");
 first.authorId=second.authorId="ExternalAuthor";
 first.defaults["$internal"]=0;
 first.persistent.insert("$switch");
 const auto root=first.root.u8string();
 const auto invoke=Action::ExternalInvoke,value=Action::ExternalValue;
 physical=0;panel.open=false;Install({first,second});
 Require(!QueueExternalControl(invoke,"ExternalAuthor","set",nullptr,0),"ambiguous external Mod accepted");
 Require(QueueExternalControl(invoke,"ExternalAuthor","set",root.c_str(),0),"external binding with install root rejected");
 Frame();
 Require(variables.at(first.id).at("$switch")==2&&variables.at(second.id).at("$switch")==0,
         "external binding changed the wrong installed Mod");
 Require(QueueExternalControl(invoke,first.id.c_str(),"increase",nullptr,0),"external hold failed to queue");
 Require(QueueExternalControl(value,first.id.c_str(),"$internal",nullptr,1),"external private value failed to queue");
 Require(QueueExternalControl(value,first.id.c_str(),"$shape",nullptr,2),"external invalid value failed to queue");
 Frame();
 Require(variables.at(first.id).at("$shape")==0&&variables.at(first.id).at("$internal")==0,
         "external hold, private value, or out-of-range write changed state");
 Require(QueueExternalControl(value,first.id.c_str(),"$shape",nullptr,.5),"external value failed to queue");
 Install({first,second},true);Frame();
 Require(variables.at(first.id).at("$shape")==0,"external write survived a graph reload");
 panel.open=true;Queue(Action::Keyboard,first.id,{},0);Frame();panel.open=false;
 Require(QueueExternalControl(invoke,first.id.c_str(),u8"衣装切换",nullptr,0),"disabled external binding failed to queue");
 Require(QueueExternalControl(value,first.id.c_str(),"$shape",nullptr,.5),"external slider failed to queue");
 Frame();
 Require(variables.at(first.id).at("$switch")==2&&variables.at(first.id).at("$shape")==.5,
         "external controls did not honor the keyboard toggle and slider semantics");
 Install({});
 std::cout<<"PASS external controls: install root, graph revision, keyboard toggle, cycle/press and exposed value domains\n";
}
void EffectiveCacheChecks(){
 const std::string source="[ParameterX]\nvariable=$x\ndefault=0.2\npublic=true\n"
   "[ParameterDerived]\nvariable=$derived\nvalue=$x*2\n";
 auto a=ProgramPackage(source,"CacheA"),b=ProgramPackage(source,"CacheB");
 physical=0;Install({a,b});panel.open=true;EffectiveValues(a.id);EffectiveValues(b.id);
 auto countB=effectiveEvaluations[b.id];Queue(Action::Value,a.id,"$x",.6);Frame(true,0);
 Require(ShapeValue(a.id,"$derived")==1.2&&ShapeValue(b.id,"$derived")==.4,"per-Mod effective values changed another Mod");
 Require(effectiveEvaluations[b.id]==countB,"editing one Mod reevaluated an unchanged Mod");
 auto countA=effectiveEvaluations[a.id];ShapeValue(a.id,"$derived");ShapeValue(a.id,"$x");
 Require(effectiveEvaluations[a.id]==countA,"unchanged effective state was reevaluated");
 auto animated=ProgramPackage(source+"[Constants]\npersist $speed=1\n[AnimationPulse]\nsamples=ResourceSamples\nduration=1\nspeed_variable=$speed\nspeed=1\nloop=true\nautoplay=false\ntrack.0=$x\n",a.id);
 Install({animated,b});Queue(Action::AnimationPlay,a.id,"Pulse");Frame(true,0);countB=effectiveEvaluations[b.id];AdvanceAnimations(.25);
 Require(ShapeValue(a.id,"$derived")==.5&&ShapeValue(b.id,"$derived")==.4,"animation changed another Mod's effective values");
 Require(effectiveEvaluations[b.id]==countB,"advancing one Mod animation reevaluated an unchanged Mod");
 Install({});panel.open=false;
 std::cout<<"PASS effective values cache only invalidates the changed Mod for manual/animation writes and reuses repeated reads\n";
}
void AnimationFailureIsolationChecks(){
 auto bad=Make("BadSamples"),good=Make("GoodSamples");bad.bindings.clear();good.bindings.clear();
 ShapeAnimation clip;clip.id="Pulse";clip.duration=1;clip.loop=true;clip.autoplay=true;clip.speedVariable="$speed";clip.tracks["$shape"]={0,1};
 good.defaults["$speed"]=1;good.shapeAnimations.emplace(clip.id,clip);bad.defaults["$speed"]=1;
 size_t reads=0;auto source=std::make_shared<EiemAnimationSamples::Source>();source->identity="unreadable-samples";source->activity=std::make_shared<EiemAnimationSamples::Activity>();
 source->read=[&]()->EiemAnimationSamples::Data{++reads;throw std::runtime_error("sample file unavailable");};
 clip.sampleSource=source;clip.tracks["$shape"].clear();clip.scalarChannels["$shape"]=0;bad.shapeAnimations.emplace(clip.id,clip);
 physical=0;panel.open=true;Install({bad,good});Require(reads==0,"preparing inactive bad samples opened a file");
 EiemAnimationSamples::Owner owner(source->activity);bool escaped=false;
 try{AdvanceAnimations(.25);}catch(const std::exception&){escaped=true;}
 Require(!escaped&&ShapeValue(good.id,"$shape")==.25,"one Mod sample failure blocked another Mod animation");
 Require(panel.Read()->errors.count(bad.id)&&!panel.Read()->errors.count(good.id),"sample error did not remain local to its Mod");
 AdvanceAnimations(.25);Require(ShapeValue(good.id,"$shape")==.5&&reads==1,"bad samples retried I/O or stopped the following Mod on the next frame");
 Install({});panel.open=false;
 std::cout<<"PASS lazy sample failures remain local to one Mod, publish diagnostics and do not retry I/O or interrupt other timelines\n";
}
void ParameterReloadIdentityChecks(){
 const std::string source="[ParameterOriginal]\nvariable=$x\ndefault=0.2\nmin=0\nmax=1\npublic=true\n";
 auto original=ProgramPackage(source,"StableVariable");physical=0;panel.open=true;Install({original});
 auto renamed=ProgramPackage("[ParameterRenamed]\nvariable=$x\ndefault=0.3\nmin=0\nmax=1\npublic=true\n",original.id);
 Install({renamed},true);Require(variables.at(original.id).at("$x")==.3,"unchanged default parameter masked the author's new default");
 Queue(Action::Value,original.id,"$x",.7);Frame(true,0);
 Install({renamed},true);Require(variables.at(original.id).at("$x")==.7,"renaming a parameter section lost the stable variable value");
 auto narrowed=ProgramPackage("[ParameterRenamed]\nvariable=$x\ndefault=0.3\nmin=0\nmax=0.5\npublic=true\n",original.id);
 Install({narrowed},true);Require(variables.at(original.id).at("$x")==.3,"incompatible new range retained the old parameter value");
 auto reset=ProgramPackage("[ParameterRenamed]\nvariable=$x\ndefault=0.1\nmin=0\nmax=1\nreload=reset\npublic=true\n",original.id);
 Install({reset},true);Require(variables.at(original.id).at("$x")==.1,"reload reset retained a compatible value");
 auto computed=ProgramPackage("[ParameterX]\nvariable=$x\ndefault=0.6\nvalue=0.8\n",original.id);
 Install({computed});Install({renamed},true);Require(variables.at(original.id).at("$x")==.3,"computed-to-writable reload retained an obsolete base value");
 Install({});panel.open=false;
 std::cout<<"PASS F10 parameter identity follows stable variable, type/range compatibility and explicit reset\n";
}
void Checks() {
  AnimationChecks();
  ShapePanelVisibilityChecks();
  CompiledAnimationChecks();
  AnimationDefaultReloadChecks();
  AnimationGroupReloadChecks();
  AnimationGroupSwitchChecks();
  SharedChannelAnimationChecks();
  AnimationSchedulingChecks();
  ProgramChecks();
  UnifiedWriteChecks();
  ExternalControlChecks();
  EffectiveCacheChecks();
  AnimationFailureIsolationChecks();
  ParameterReloadIdentityChecks();
  EiemControlPanel::Shortcut shortcut;
  EiemKeyChord insert{VK_INSERT,0};
  Require(!shortcut.Press(insert,true,true),"startup held Insert synthesized toggle");
  shortcut.Press(insert,false,true);
  Require(shortcut.Press(insert,true,true) && !shortcut.Press(insert,true,true),"Insert repeats while held");
  shortcut.Press(insert,false,false);Require(!shortcut.Press(insert,true,false) && !shortcut.Press(insert,true,true),"focus synthesized Insert toggle");
  Require(!shortcut.Press({VK_HOME,0},true,true),"new GUI binding synthesized toggle");
  LoadControls(Graph({Make("A"),Make("B")}));Require(selectedCharacter=="a","default selection differs from old manager");
  auto immutable=panel.Read();
  physical=VK_NUMPAD1;Frame();Frame();
  Require(variables.at("A").at("$switch")==1 && variables.at("B").at("$switch")==1,"same key did not reach both enabled Mods or repeated");
  Require(immutable->values.at("A").at("$switch")==0,"published UI snapshot mutated");
  panel.open=true;Queue(Action::BrowseCharacter,{},"b");Frame();
  panel.open=false;Frame();Require(selectedCharacter=="b" && variables.at("B").at("$switch")==1,"selection manufactured held edge");
  physical=0;Frame();physical=VK_NUMPAD1;Frame();
  Require(variables.at("B").at("$switch")==2 && variables.at("A").at("$switch")==2,"panel selection limited physical keys to one Mod");
  panel.open=true;physical=0;Frame();physical=VK_NUMPAD1;Frame();
  Require(variables.at("B").at("$switch")==2,"panel physical shortcut not paused");
  Queue(Action::Invoke,"A",u8"衣装切换");Queue(Action::Invoke,"B",u8"衣装切换");Frame();
  Require(variables.at("A").at("$switch")==0 && variables.at("B").at("$switch")==0,"panel commands were not isolated by source Mod");
  Queue(Action::Invoke,"B","set");Frame();Require(variables.at("B").at("$switch")==2,"press button");
  auto oldScope=panel.Read();Queue(Action::BrowseCharacter,{},"a");Queue(Action::Value,"B","$shape",.9,oldScope);Frame();
  Require(selectedCharacter=="a" && variables.at("B").at("$shape")==0,"queued old selection command applied");
  Queue(Action::Value,"A","$shape",.7);Frame();Require(variables.at("A").at("$shape")==.7,"shape slider command");
  Queue(Action::Value,"A","$shape",2);Queue(Action::Value,"A","$switch",1);Frame();
  Require(variables.at("A").at("$shape")==.7,"invalid slider range accepted");
  Queue(Action::Value,"A","$shape",0);Frame();
  Queue(Action::Hold,"A","increase",1);physical=VK_UP;
  Frame();Frame();Require(variables.at("A").at("$shape")==.5,"GUI hold not using Unity delta or double-counted physical hold");
  Queue(Action::Hold,"A","increase",0);Frame();Require(variables.at("A").at("$shape")==.5,"released GUI hold stuck");
  Queue(Action::Hold,"A","increase",1);Frame(false);Frame();
  Require(variables.at("A").at("$shape")==.5,"lost focus applied queued hold");
  Queue(Action::Hold,"A","increase",1);Frame();panel.open=false;physical=0;Frame();panel.open=true;Frame();
  Require(variables.at("A").at("$shape")==.75 && uiHold.empty(),"closed/reopened panel resumed GUI hold");
  Queue(Action::Keyboard,"A",{},0);Frame();panel.open=false;physical=0;Frame();physical=VK_NUMPAD1;Frame();
  Require(variables.at("A").at("$switch")==0 && variables.at("B").at("$switch")==0,"per-Mod disable also stopped the other enabled Mod");
  panel.open=true;Queue(Action::Invoke,"A",u8"衣装切换");Frame();
  Require(variables.at("A").at("$switch")==1,"keyboard disable incorrectly disabled panel controls");
  Queue(Action::Keyboard,"A",{},1);Frame();
  auto beforeReload=panel.Read();Queue(Action::Value,"A","$shape",.9,beforeReload);
  auto a=Make("A");a.persistent={"$shape"};
  auto b=Make("B");Install({a,b},true);Frame();
  Require(selectedCharacter=="a" && keySwitchEnabled.at("A") && variables.at("A").at("$shape")==0,"reload accepted stale command");
  Queue(Action::Value,"A","$shape",.6);Frame();Install({a,b},true);
  Require(selectedCharacter=="a" && variables.at("A").at("$shape")==.6,"reload lost valid persistent shape/selection");
  auto oldAuthor=panel.Read();Queue(Action::Value,"A","$shape",.8,oldAuthor);
  auto otherAuthor=a;otherAuthor.root/=L"other-author";Install({otherAuthor,b},true);Frame();
  Require(variables.at("A").at("$shape")==0,"reused Mod ID inherited another author's values/commands");
  auto stale=panel.Read();Install({b},true);Queue(Action::Invoke,"A",u8"衣装切换",0,stale);Frame();
  Require(selectedCharacter=="b" && variables.at("B").at("$switch")==0,"removed selected Mod not reconciled");
  Install({},true);Frame();Require(selectedCharacter.empty(),"empty graph kept removed selection");
  Install({Make("A")},true);Frame();Require(selectedCharacter=="a","adding first character Mod left no keyboard target");
  Install({Make("A"),Make("B")},true);Frame();Require(selectedCharacter=="a","adding another character Mod changed existing keyboard target");
  Install({Make("B")},true);Frame();Require(selectedCharacter=="b","deleting current character Mod did not select remaining Mod");
  Install({},true);Frame();Require(selectedCharacter.empty()&&keys.empty()&&specs.empty()&&panel.Read()->graph->empty(),"deleting last Mod left live controls");
  Install({Make("B")},true);Frame();Require(selectedCharacter=="b","readding character Mod after empty set failed default selection");
  for(UINT vk:{UINT(VK_INSERT),UINT(VK_F10)}){
    auto reserved=Make("reserved");reserved.bindings.front().key={vk,MOD_CONTROL};bool rejected=false;
    try{Prepare(Graph({reserved}),EiemGlobalConfig{});}catch(const std::exception&){rejected=true;}
    Require(rejected,"Mod shortcut bypassed reserved global GUI/reload key");
  }
  auto f9=Make("f9-available");f9.bindings.front().key={VK_F9,MOD_CONTROL};bool f9Rejected=false;
  try{Prepare(Graph({f9}),EiemGlobalConfig{});}catch(const std::exception&){f9Rejected=true;}
  Require(!f9Rejected,"F9 remained reserved after all global reloads moved to F10");
  auto view=panel.Read();panel.open=true;Queue(Action::Keyboard,"B",{},0,view);Frame();
  Require(!keySwitchEnabled.at("B"),"checkbox did not disable its Mod");
  Install({Make("C"),Make("D")});view=panel.Read();
  Queue(Action::Keyboard,"C",{},0,view);Queue(Action::Keyboard,"D",{},0,view);Frame();
  Require(!keySwitchEnabled.at("C")&&!keySwitchEnabled.at("D"),"one checkbox invalidated another queued checkbox");
  Queue(Action::Keyboard,"C",{},1);Queue(Action::Keyboard,"D",{},1);Frame();
  Require(keySwitchEnabled.at("C")&&keySwitchEnabled.at("D"),"multiple Mods could not be enabled together");
  auto disabled=Make("FromIni");disabled.keySwitchEnabled=false;Install({disabled,Make("DefaultEnabled")});
  panel.open=false;physical=0;Frame();physical=VK_NUMPAD1;Frame();
  Require(variables.at("FromIni").at("$switch")==0&&variables.at("DefaultEnabled").at("$switch")==1,"INI flag/default did not control independent key routing");
  disabled.keySwitchEnabled=true;Install({disabled,Make("DefaultEnabled")},true);Frame();
  Require(keySwitchEnabled.at("FromIni")&&variables.at("FromIni").at("$switch")==0,"F10 ignored edited INI or synthesized a held press");
  // Store publication and UI submissions use only immutable data across threads.
  EiemControlPanel::Store bridge;std::atomic_bool done=false;
  std::thread producer([&]{for(int i=0;i<2000;++i){auto s=std::make_shared<EiemControlPanel::Snapshot>();s->revision=i;bridge.Publish(s);}done=true;});
  while(!done) {auto s=bridge.Read();if(s) bridge.Submit({s->revision,0,Action::BrowseCharacter,{},"a"});bridge.Drain();}
  producer.join();Require(bridge.Read()->revision==1999,"cross-thread snapshot publication");
  panel.open=false;physical=0;
  std::cout<<"PASS per-Mod INI/UI keyboard enable, simultaneous identical keys, independent checkbox queues, default/reload/removal, held edges, immutable snapshots, stale graph/scope rejection, GUI pause/buttons/sliders/hold, focus/close, persistence, reserved global keys, concurrent publication\n";
}
LRESULT CALLBACK GameProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {return DefWindowProcW(hwnd,msg,wp,lp);}
void CrossThreadWindowChecks(){
  EiemControlPanel::Store bridge;auto snapshot=std::make_shared<EiemControlPanel::Snapshot>();snapshot->graph=Graph({});bridge.Publish(snapshot);
  auto resume=CreateEventW(nullptr,TRUE,FALSE,nullptr);Require(resume!=nullptr,"owner resume event");
  std::atomic_bool stall=false,paused=false,stop=false;std::promise<HWND> ready;
  std::thread ownerThread([&]{
    WNDCLASSW wc{};wc.lpfnWndProc=GameProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"EFF_PanelCrossThreadOwner";RegisterClassW(&wc);
    auto owner=CreateWindowW(wc.lpszClassName,L"EFF panel cross-thread test",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,400,300,nullptr,nullptr,wc.hInstance,nullptr);
    ShowWindow(owner,SW_SHOW);SetForegroundWindow(owner);ready.set_value(owner);
    MSG message{};while(!stop){if(stall){paused=true;WaitForSingleObject(resume,INFINITE);stall=false;}while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}Sleep(1);}DestroyWindow(owner);
  });
  struct Cleanup{HANDLE resume;std::atomic_bool& stop;std::thread& thread;~Cleanup(){SetEvent(resume);stop=true;thread.join();CloseHandle(resume);}}cleanup{resume,stop,ownerThread};
  auto owner=ready.get_future().get();Require(owner!=nullptr,"cross-thread owner creation");bridge.gameWindow=owner;bridge.open=true;
  double closeMs=0;
  {EiemControlPanel::Window window(bridge);Require(window.Create(),"cross-thread panel creation");window.Tick(owner);SetForegroundWindow(window.Handle());
    Require(IsWindowVisible(window.Handle()),"cross-thread panel not visible");
    stall=true;while(!paused)Sleep(1);auto panelTid=GetCurrentThreadId();
    std::thread watchdog([&]{if(WaitForSingleObject(resume,500)==WAIT_TIMEOUT){
      auto session=OpenThreadWaitChainSession(0,nullptr);if(session){WAITCHAIN_NODE_INFO nodes[WCT_MAX_NODE_COUNT]{};DWORD count=WCT_MAX_NODE_COUNT;BOOL cycle=FALSE;
        if(GetThreadWaitChain(session,0,WCTP_GETINFO_ALL_FLAGS,panelTid,&count,nodes,&cycle)){std::cout<<"CLOSE-WAIT cycle="<<int(cycle);for(DWORD i=0;i<count;++i){std::cout<<" type="<<int(nodes[i].ObjectType);if(nodes[i].ObjectType==WctThreadType)std::cout<<" tid="<<nodes[i].ThreadObject.ThreadId;}std::cout<<std::endl;}CloseThreadWaitChainSession(session);}
      SetEvent(resume);
    }});
    auto start=std::chrono::steady_clock::now();SendMessageW(window.Handle(),WM_CLOSE,0,0);closeMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();SetEvent(resume);watchdog.join();
    Require(!bridge.open&&!IsWindowVisible(window.Handle()),"cross-thread close left panel open");
  }
  std::cout<<"CROSS-THREAD closeMs="<<closeMs<<" ownerPumpPaused=1"<<std::endl;
  Require(closeMs<250,"panel close waited for the game window thread");
  std::cout<<"PASS cross-thread close remains responsive while game window does not pump messages\n";
}
void SavedPreferencesChecks() {
  auto parent=std::filesystem::weakly_canonical(std::filesystem::temp_directory_path());
  auto folder=parent/("eff-preference-smoke-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
  Require(std::filesystem::create_directory(folder),"preference fixture already exists");
  struct Cleanup {std::filesystem::path folder,parent;~Cleanup(){if(folder.parent_path()==parent)std::filesystem::remove_all(folder);}} cleanup{folder,parent};
  auto p=Make("Saved");p.root=folder/"Saved";p.persistent={"$shape","$switch"};std::filesystem::create_directory(p.root);
  auto author=[&](const std::string& id){auto text="[Mod]\nformat=2\nid="+id+"\n";EiemResourceReloadPlan::Save(p.root/"mod.ini",Bytes(text.begin(),text.end()));};author(p.id);
  // Existing untagged [Values] files remain readable.
  EiemEntryPreferences::Write(p.root/"state.ini",{{"$shape",.6},{"$switch",2}});
  auto graph=Graph({p});auto candidate=Prepare(graph,EiemGlobalConfig{});
  auto compiled=FullResourceReload::CompiledControls(graph,EiemResourceReloadPlan::Plan{},EiemGlobalConfig{});
  Require(candidate.variables.at(p.id)==compiled.variables.at(p.id)&&candidate.variables.at(p.id).at("$shape")==.6&&candidate.panelSnapshot->values==candidate.variables,"new Mod did not restore disk values in both control preparation paths/UI");
  Install({},true);MergeLive(candidate,Sample);Swap(candidate);
  Require(variables.at(p.id).at("$shape")==.6,"hot addition discarded saved preferences");
  variables.at(p.id).at("$shape")=.9;preferences.Capture(p,variables.at(p.id));
  auto changed=p;changed.controls.at("$shape").maximum=.5;
  auto invalid=Prepare(Graph({changed}),EiemGlobalConfig{});MergeLive(invalid,Sample);
  Require(invalid.variables.at(p.id).at("$shape")==0&&preferences.Preview(p).at("$shape")==.9,"rejected/new-domain candidate changed live preference cache or retained invalid value");
  Install({},true);Install({p},true);
  Require(variables.at(p.id).at("$shape")==.9,"delete/readd lost queued preferences");preferences.Flush(Log,true);
  EiemEntryPreferences local;Require(local.Load(p).at("$shape")==.9,"saved runtime values not readable");
  local.Capture(p,{{"$shape",.7},{"$switch",2}});
  auto reused=p;reused.id="Replacement";author(reused.id);
  auto before=EiemDirectory::Read(p.root/"state.ini");local.Flush(Log,true);
  Require(EiemDirectory::Read(p.root/"state.ini")==before&&local.Preview(p).at("$shape")==.7,"old pending owner overwrote replacement author's state");
  auto replacement=Prepare(Graph({reused}),EiemGlobalConfig{});
  Require(replacement.variables.at(reused.id)==reused.defaults,"different Mod ID inherited queued/disk preferences");
  EiemEntryPreferences::Write(p.root/"state.ini",{{"$shape",.6},{"$switch",2}});
  auto previous=std::atomic_load(&published);std::atomic_store(&published,graph);
  auto legacyReplacement=Prepare(Graph({reused}),EiemGlobalConfig{});std::atomic_store(&published,previous);
  Require(legacyReplacement.variables.at(reused.id)==reused.defaults,"runtime ID change inherited untagged legacy values");
  local.Capture(reused,{{"$shape",.4},{"$switch",1}});local.Flush(Log,true);
  EiemEntryPreferences fresh;Require(fresh.Preview(reused).at("$shape")==.4,"replacement owner failed to save its own values");
  local.Capture(reused,{{"$shape",.5},{"$switch",1}});std::filesystem::remove_all(p.root);local.Flush(Log,true);
  Require(!std::filesystem::exists(p.root),"saving deleted Mod recreated its directory");
  Install({},true);
  std::cout<<"PASS hot addition/readdition saved values, legacy state, compiled controls/UI values, rejected candidate cache isolation, changed domains, reused directory ownership, deleted Mod save refusal\n";
}
void KeySettingsChecks(){
  auto folder=std::filesystem::current_path()/"bin"/("control-key-settings-smoke-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
  Require(std::filesystem::create_directory(folder),"key settings fixture already exists");
  struct Cleanup {std::filesystem::path folder;~Cleanup(){std::filesystem::remove_all(folder);}}cleanup{folder};
  auto p=Make("Keys");p.root=folder;const std::string original="\xEF\xBB\xBF; author comment\r\n[Mod]\r\nformat=2\r\nid=Keys\r\n\r\n[Constants]\r\npersist $outfit=0\r\n";
  EiemResourceReloadPlan::Save(folder/"mod.ini",Bytes(original.begin(),original.end()));
  const std::string compiled="unchanged compiled resource bytes";EiemResourceReloadPlan::Save(folder/"compiled.bin",Bytes(compiled.begin(),compiled.end()));
  EiemModKeySettings saves;Require(saves.Preview(p),"old INI default did not enable keys");saves.Capture(p,false);
  Require(!saves.Preview(p),"pending checkbox lost before disk flush");saves.Flush(Log,true);
  auto bytes=EiemDirectory::Read(folder/"mod.ini");auto off=EiemModKeySettings::Rewrite(bytes,p.id,false);
  Require(off==std::string(bytes.begin(),bytes.end())&&off==std::string(original).insert(original.find("[Mod]\r\n")+7,"key_switch_enabled=0\r\n"),"UI save rewrote comments/line endings or changed other declarations");
  auto on=EiemModKeySettings::Rewrite(bytes,p.id,true);Require(on==std::regex_replace(off,std::regex("key_switch_enabled=0"),"key_switch_enabled=1"),"UI enable changed more than the INI flag");
  Require(EiemDirectory::Read(folder/"compiled.bin")==Bytes(compiled.begin(),compiled.end()),"key checkbox rewrote compiled resources");
  p.keySwitchEnabled=false;Require(!saves.Preview(p),"INI disable not restored without cached UI state");
  auto prepared=Prepare(Graph({p}),EiemGlobalConfig{});auto fromCompiled=FullResourceReload::CompiledControls(Graph({p}),EiemResourceReloadPlan::Plan{},EiemGlobalConfig{});
  Require(!prepared.keySwitchEnabled.at(p.id)&&prepared.keySwitchEnabled==fromCompiled.keySwitchEnabled,"compiled and configuration controls disagree on the INI flag");
  saves.Capture(p,true);std::filesystem::remove(folder/"mod.ini");saves.Flush(Log,true);Require(!std::filesystem::exists(folder/"mod.ini"),"UI save recreated a removed Mod INI");
  bool rejected=false;try{EiemDirectory::KeySwitchEnabled("2");}catch(const std::exception&){rejected=true;}Require(rejected,"invalid INI key flag accepted");
  Require(EiemDirectory::KeySwitchEnabled("TRUE")&&!EiemDirectory::KeySwitchEnabled("0"),"INI key boolean parsing differs");
  std::cout<<"PASS per-Mod checkbox INI save, comments/BOM/CRLF preservation, restart/compiled control defaults, no resource rewrite, removed Mod save refusal\n";
}
void LuaLogicChecks(){
  auto target=Make("LuaTarget"),newTarget=Make("LuaNewTarget"),local=Make("LuaLocal");
  auto preferred=Make("LuaPreferred"),fallback=Make("LuaFallback"),broken=Make("LuaBroken");
  auto disabled=Make("LuaDisabled"),invalid=Make("LuaInvalid");
  std::string error;
  for(auto* p:{&target,&newTarget}){
    p->parts["PartOutfit"].visible=EiemExpressionParser("$switch == 1",error).Parse();
    p->bindings.resize(1);
  }
  const std::string profile=R"(mod.dissolve_profile("fade",{
    shader="fixture", keyword="DISSOLVE", progress="_Progress", hidden=1, visible=0, seconds=0.25
  })
  )";
  EiemLuaLogic::Script directional;
  Require(directional.Load(R"(mod.dissolve_profile("sweep",{
    shader="fixture", keyword="DISSOLVE", progress="_Progress", visible=0.5, hidden=0.5, seconds=0.25,
    cutoff={position="_Cutoff", direction="_Direction", axis={0,-2,0}, space="world", padding=0.1}
  })
  return {on_switch=function() mod.transition("sweep") end})","directional.lua"),
          "directional cutoff must allow a fixed noise threshold");
  const EiemVariables emptyValues;
  const EiemLuaLogic::Playback emptyPlayback;
  const EiemLuaLogic::ListShortcuts shortcuts=[]()->const std::vector<EiemLuaLogic::Shortcut>&{
    static const std::vector<EiemLuaLogic::Shortcut> empty;return empty;
  };
  auto applied=directional.Run({emptyValues,emptyValues,emptyPlayback,shortcuts},
                               {{target.id,target.id,"Toggle","cycle","Num1",true},{},0});
  Require(applied&&applied->dissolves.size()==1&&applied->dissolves.front()->cutoff.has_value(),
          "directional cutoff did not survive Lua event dispatch");
  const auto& cutoff=*applied->dissolves.front()->cutoff;
  Require(cutoff.axis==std::array<float,3>{0,-1,0}&&cutoff.position=="_Cutoff"&&
          cutoff.direction=="_Direction"&&cutoff.padding==.1f&&!cutoff.reverse&&cutoff.worldSpace,
          "Lua cutoff fields or normalized axis differ");
  for(const auto* invalidCutoff:{"position='_Progress', direction='_Direction', axis={0,1,0}",
                                "position='_Cutoff', direction='_Direction', axis={0,0,0}",
                                "position='_Cutoff', direction='_Direction', axis={0,1,0}, space='camera'",
                                "position='_Cutoff', direction='_Direction', axis={0,1,0}, padding=-0.2"}){
    EiemLuaLogic::Script rejected;
    const auto source=std::string("mod.dissolve_profile('bad',{shader='fixture',keyword='DISSOLVE',")+
      "progress='_Progress',hidden=1,visible=0,seconds=.25,cutoff={"+invalidCutoff+"}}) return {}";
    Require(!rejected.Load(source,"bad-cutoff.lua"),"invalid dissolve cutoff accepted");
  }
  const auto configure=[&](Package& owner,std::string script,bool global,int priority,bool enabled=true){
    auto& entry=owner.luaScripts.emplace_back();
    entry.id="Mod";entry.path="logic.lua";entry.global=global;entry.priority=priority;entry.enabled=enabled;
    entry.source=std::make_shared<const std::string>(std::move(script));
    owner.defaults["$count"]=0;owner.bindings.clear();
  };
  configure(local,R"(return { on_switch=function() error("foreign event") end,
    actions={ adjust=function()
      mod.set_shape("PartOwn","Smile",0.75)
      assert(mod.get_shape("PartOwn","Smile")==0.75)
      mod.play("Test")
    end } })",false,0);
  local.parts["PartOwn"].shapes["Smile"]="$shape";
  ShapeAnimation clip;clip.id="Test";clip.duration=1;clip.speedVariable="$speed";clip.tracks["$switch"]={0,1};
  local.defaults["$speed"]=1;local.shapeAnimations.emplace(clip.id,clip);
  local.luaScripts.front().keys.push_back({"LuaKeyAdjust","adjust","press",{VK_F8,0}});
  configure(preferred,profile+R"(return {on_switch=function(e)
    assert(e.source=="keyboard" and #e.parts==1 and e.parts[1].id=="PartOutfit")
    local found=false
    for _, binding in ipairs(mod.shortcuts()) do
      if binding.mod==e.mod and binding.id==e.id and binding.enabled then found=true end
    end
    assert(found)
    mod.set("$count",mod.get("$count")+1); mod.transition("fade")
  end })",true,10);
  configure(fallback,profile+R"(return {on_switch=function()
    mod.set("$count",mod.get("$count")+1); mod.transition("fade")
  end })",true,0);
  configure(broken,R"(return {on_switch=function()
    mod.set("$count",99); while true do end
  end })",true,100);
  configure(disabled,R"(return {on_switch=function() mod.set("$count",99) end})",true,100,false);
  configure(invalid,profile+R"(return {on_switch=function()
    mod.set("$count",99); mod.invoke("MissingAction"); mod.transition("fade")
  end })",true,50);
  panel.open=false;panel.modsHidden=false;physical=0;
  Install({fallback,target,local,preferred,broken,disabled,invalid});
  auto poll=[&](UINT key){physical=key;BeginLogicFrame();PollControls(true,0,Sample);};
  poll(VK_NUMPAD1);
  const auto& transitions=*partTransitions.at({target.id,"PartOutfit"}).profiles;
  Require(transitions.size()==2&&transitions[0]!=transitions[1],"ordered Lua transition candidates");
  Require(variables.at(preferred.id).at("$count")==1&&variables.at(fallback.id).at("$count")==1,
          "both healthy observers should receive committed switch");
  for(const auto* p:{&local,&broken,&disabled,&invalid})
    Require(variables.at(p->id).at("$count")==0,"out-of-scope, disabled, or failed observer wrote values");
  Require(!logicScripts.count({local.id,"Mod"})&&!logicScripts.count({disabled.id,"Mod"})&&!logicScripts.at({broken.id,"Mod"})->error.empty(),
          "script scope or failure isolation");
  Require(!logicScripts.at({invalid.id,"Mod"})->error.empty(),"rejected transaction left its Lua observer active");
  poll(VK_NUMPAD1);Require(partTransitions.empty(),"held cycle key dispatched twice");
  poll(VK_F8);Require(variables.at(local.id).at("$shape")==.75&&animations.at(local.id).clips.at(clip.id).playing,
                        "Lua action did not drive its own shape and animation");
  poll(0);keySwitchEnabled.at(target.id)=false;poll(VK_NUMPAD1);
  Require(partTransitions.empty()&&variables.at(target.id).at("$switch")==1,"disabled Mod key dispatched");
  physical=0;Install({preferred,newTarget},true);poll(0);Require(partTransitions.empty(),"generation migration dispatched");
  poll(VK_NUMPAD1);
  Require(partTransitions.count({newTarget.id,"PartOutfit"})&&variables.at(preferred.id).at("$count")==1,
          "global Lua observer did not see newly installed Mod");
  auto paged=Make("LuaPaged");
  configure(paged,R"(return {actions={check=function()
    local entries, next = mod.shortcuts(257)
    assert(#entries > 0 and #entries <= 256 and next == nil)
    mod.set("$count", #entries)
  end}})",false,0);
  paged.luaScripts.front().keys.push_back({"LuaKeyPage","check","press",{VK_F9,0}});
  std::vector<Package> many{target,paged};
  for(int i=0;i<90;++i){
    auto observer=Make("Observer"+std::to_string(i));
    configure(observer,R"(return { on_switch=function(e)
      e.parts[1].id = "local copy"
      mod.set("$count", mod.get("$count") + 1)
    end })",true,0);
    many.push_back(std::move(observer));
    auto bindings=Make("Bindings"+std::to_string(i));
    many.push_back(std::move(bindings));
  }
  auto last=Make("ObserverLast");
  configure(last,R"(return {on_switch=function(e)
    assert(e.parts[1].id == "PartOutfit")
    mod.set("$count", mod.get("$count") + 1)
  end})",true,-1);
  many.push_back(last);
  physical=0;Install(std::move(many));
  for(int i=0;i<12&&variables.at(last.id).at("$count")==0;++i){
    poll(0);physical=VK_NUMPAD1;BeginLogicFrame();observerBudget.calls=24;PollControls(true,0,Sample);
  }
  Require(variables.at(last.id).at("$count")>0,"cold observer budget permanently starved following scripts");
  poll(VK_F9);
  Require(variables.at(paged.id).at("$count")>0,"shortcut enumeration failed to paginate installed bindings");
  std::vector<Package> competing{target};
  for(int i=0;i<10;++i){
    auto observer=Make("Transition"+std::to_string(i));
    const std::string shader="fixture"+std::to_string(i);
    configure(observer,"mod.dissolve_profile('fade',{shader='"+shader+
      "',keyword='DISSOLVE',progress='_Progress',seconds=.25,hidden=1,visible=0})\n"
      "return {on_switch=function() mod.transition('fade') end}",true,10-i);
    competing.push_back(std::move(observer));
  }
  auto heldA=Make("LuaHeldA"),heldB=Make("LuaHeldB");
  for(auto* owner:{&heldA,&heldB}){
    configure(*owner,R"(return {actions={
      count=function() mod.set("$count",mod.get("$count")+1) end,
      other=function() mod.set("$other",mod.get("$other")+1) end
    }})",false,0);
    owner->defaults["$other"]=0;
    owner->luaScripts.front().keys.push_back({"LuaKeyCount","count","hold",{VK_F7,0}});
  }
  heldA.luaScripts.front().keys.push_back({"LuaKeyOther","other","hold",{VK_F7,0}});
  competing.push_back(heldA);competing.push_back(heldB);
  physical=0;Install(std::move(competing));
  poll(VK_NUMPAD1);
  const auto& candidates=*partTransitions.at({target.id,"PartOutfit"}).profiles;
  Require(candidates.size()==10&&candidates.front()->shader=="fixture0"&&candidates.back()->shader=="fixture9",
          "observer arbitration truncated compatible fallbacks or changed priority order");
  for(int frame=0;frame<5;++frame){
    physical=VK_F7;BeginLogicFrame();actionBudget.calls=1;PollControls(true,0,Sample);
  }
  Require(variables.at(heldA.id).at("$count")==1&&variables.at(heldA.id).at("$other")==1&&variables.at(heldB.id).at("$count")==1,
          "shared hold key permanently starved a Lua action under load");
  auto functions=Make("Functions");
  functions.functional=true;
  functions.targetIndex.clear();
  configure(functions,"return {on_switch=function() error('dissolve fixture') end}",true,0);
  configure(functions,R"(local previous
    return {on_environment=function()
      local intensity=mod.get("$snow_intensity")
      assert(previous ~= intensity)
      previous=intensity
      mod.set_environment("snow",intensity)
      mod.set_environment("wetness",0)
    end})",true,0);
  auto& weather=functions.luaScripts.back();
  weather.id="LuaScriptWeather";weather.environment=true;weather.path="weather.lua";
  functions.defaults["$snow_intensity"]=.5;
  physical=0;Install({functions,target});
  Require(characterGroups->count(EiemCharacterMods::Functions)==1,"functional Mod leaked into the weapon group");
  RefreshEnvironment();
  auto initial=characterSurface.load();
  Require(initial==EnvironmentBits({0.f,.5f}),"character surface overrides lost independent channels");
  poll(VK_NUMPAD1);
  RefreshEnvironment();
  Require(characterSurface==initial&&!logicScripts.at({functions.id,"Mod"})->error.empty()&&
       logicScripts.at({functions.id,weather.id})->error.empty(),"switch failure or unrelated parameter change affected character surface");
  variables.at(functions.id).at("$snow_intensity")=.8;Changed(functions.id);RefreshEnvironment();
  Require(characterSurface==EnvironmentBits({0.f,.8f}),"character surface did not follow parameter edits");
  panel.modsHidden=true;RefreshEnvironment();Require(characterSurface==0,"F11 retained character surface");
  panel.modsHidden=false;RefreshEnvironment();Require(characterSurface!=0,"F11 restore lost character surface");
  physical=0;Install({},true);
  Require(characterSurface==0,"removed surface Mod retained its override");
  std::cout<<"PASS Lua logic scope, action, conflicts, isolation, and installed generation\n";
}
void LuaMaterialChecks(){
  auto owner=Make("LuaMaterial"),other=Make("LuaOther");
  auto program=std::make_shared<EiemControlProgram::Program>();
  auto& parameter=program->parameters["$intensity"];
  parameter.variable="$intensity";parameter.minimum=0;parameter.maximum=1;
  EiemControlProgram::Binding binding;
  binding.id="BindingWet";binding.target="material.float";binding.material="MaterialBody";
  binding.property="_WetEffectIntensity";binding.variable="$binding_BindingWet";
  std::string error;
  binding.value=EiemExpressionParser("$intensity",error).Parse();
  program->bindings.push_back(binding);
  program->parameters[binding.variable].computed=binding.value;
  program->derivedOrder.push_back(binding.variable);
  owner.program=program;owner.defaults["$intensity"]=.2;owner.defaults[binding.variable]=0;
  owner.materialTracks[binding.variable]={binding.material,binding.property,"FLOAT",0};
  auto& entry=owner.luaScripts.emplace_back();
  entry.path="material.lua";entry.id="material";
  entry.source=std::make_shared<const std::string>(R"(return { actions = {
    update = function()
      assert(mod.get_material("BindingWet") == .2)
      mod.set_material("BindingWet", .4)
      assert(mod.get("$intensity") == .4 and mod.get_material("BindingWet") == .4)
      mod.tween_material("BindingWet", 1, 2)
    end,
    reject = function()
      mod.set_material("BindingWet", .9)
      mod.invoke("absent")
    end
  }})");
  entry.keys={{"LuaKeyMaterial","update","press",{VK_F8,0}},{"LuaKeyReject","reject","press",{VK_F9,0}}};
  auto& global=other.luaScripts.emplace_back();
  global.path="global.lua";global.id="global";global.environment=true;global.global=true;
  global.source=std::make_shared<const std::string>(R"(return {on_environment=function()
    mod.override_material{ shader="Fixture/Character", mesh="Body", property="_WetEffectIntensity", value=.75 }
  end})");
  panel.open=false;panel.modsHidden=false;physical=0;Install({owner,other});
  auto poll=[&](UINT key){physical=key;BeginLogicFrame();PollControls(true,0,Sample);};
  poll(VK_F8);
  Require(EffectiveValues(owner.id).at(binding.variable)==.4&&MaterialTweenValue(owner.id,binding.variable)==.4,
          "material write did not share the parameter or seed the transition");
  AdvanceMaterialTweens(1);
  Require(MaterialTweenValue(owner.id,binding.variable)==.7&&!MaterialTweenValue(other.id,binding.variable),
          "material tween did not interpolate or escaped its Mod");
  poll(VK_F9);
  Require(variables.at(owner.id).at("$intensity")==.4&&MaterialTweenValue(owner.id,binding.variable)==.7,
          "material transaction committed despite a failed action");
  std::set<std::string> changed;
  SubmitValues(owner,{{"$intensity",.6}},{},changed,"fixture slider");
  AdvanceMaterialTweens(1);
  Require(MaterialTweenValue(owner.id,binding.variable)==1,"material tween missed the endpoint");
  AdvanceMaterialTweens(.01);
  Require(!MaterialTweenValue(owner.id,binding.variable)&&EffectiveValues(owner.id).at(binding.variable)==.6,
          "material tween did not restore the latest slider value");
  RefreshEnvironment();
  const auto revisionBefore=materialOverrideRevision;
  Require(materialOverrides.size()==1&&materialOverrides.front().mesh=="Body"&&materialOverrides.front().values[0]==.75f,
          "global Lua did not publish the material selector");
  RefreshEnvironment();
  Require(materialOverrideRevision==revisionBefore,"unchanged global parameters dirtied all material bindings");
  panel.modsHidden=true;RefreshEnvironment();
  Require(materialOverrides.empty(),"F11 did not remove the global override");
  panel.modsHidden=false;RefreshEnvironment();Require(materialOverrides.size()==1,"F11 did not resume the global override");
  Install({owner},true);
  Require(materialOverrides.empty()&&materialTweens.empty(),"F10 retained temporary material state");
  Install({});physical=0;
  std::cout<<"PASS Lua material bindings, tween lifecycle, transaction isolation and global selectors\n";
}
void WeatherRenderingChecks(){
  using namespace RuntimeCharacterSurface;
  slot=2;component=0;wetShift=ChannelShift(24,8);snowShift=ChannelShift(32,8);
  bool rejected=false;
  try{ChannelShift(32,0);}catch(const std::exception&){rejected=true;}
  Require(rejected,"out-of-range character surface channel accepted");
  mainThread=GetCurrentThreadId();
  std::array<PerDraw,3> character{},scenery{};
  il2cpp_gchandle_get_target=[](uint32_t)->void*{return nullptr;};
  // A deterministic weak reference lets the native setter seam identify the character.
  static void* aliveRenderer=nullptr;aliveRenderer=&character;
  il2cpp_gchandle_get_target=[](uint32_t handle)->void*{return handle==1?aliveRenderer:nullptr;};
  RuntimeShapes::Ref reference;
  reference.handle=std::make_shared<uint32_t>(1);
  outputs.emplace(&character,Output{reference,0x2b352084});
  RuntimeCharacterSurface::read=[](void* renderer,int index,PerDraw* value){
    *value=(*static_cast<std::array<PerDraw,3>*>(renderer))[index];
  };
  originalWrite=[](void* renderer,int index,const PerDraw* value){
    (*static_cast<std::array<PerDraw,3>*>(renderer))[index]=*value;
  };
  overlay=Decode(EnvironmentBits({1.f,0.f}));
  const PerDraw native{0x2b352084,0x3f800000,0x40000000,0x40400000};
  Set(&character,slot,&native);
  Set(&character,1,&native);
  Set(&scenery,slot,&native);
  Require(character[slot]==PerDraw{0x00ff2084,native[1],native[2],native[3]}&&
          character[1]==native&&scenery[slot]==native,"character overlay changed unrelated render data");
  const PerDraw gameUpdate{0x9a76e502,native[1],native[2],0x40a00000};
  Set(&character,slot,&gameUpdate);
  auto snowOnly=Decode(EnvironmentBits({{},.5f}));
  Apply(&character,outputs.at(&character),snowOnly,overlay.mask);
  Require(character[slot]==PerDraw{0x8076e502,gameUpdate[1],gameUpdate[2],gameUpdate[3]},
          "releasing wetness did not restore the latest native value");
  Apply(&character,outputs.at(&character),{},snowOnly.mask);
  Require(character[slot]==gameUpdate,"disabling the overlay did not restore the latest native draw data");
  Require(IsCharacter("Assets/Beyond/DynamicAssets/Gameplay/Prefabs/UIModels/chr_0031_mifu_uimodel.prefab")&&
          IsCharacter("Assets/Beyond/DynamicAssets/Gameplay/Actors/PostModels/Characters/chr_0031_mifu_postmodel.prefab")&&
          !IsCharacter("Assets/Beyond/DynamicAssets/Gameplay/Prefabs/Effects/rain.prefab"),
          "character owner scope differs between detail page, world and effects");
  outputs.clear();overlay={};originalWrite=nullptr;RuntimeCharacterSurface::read=nullptr;
  il2cpp_gchandle_get_target=nullptr;
  std::cout<<"PASS character per-draw wetness and snow preserve and restore native values\n";
}
void CustomGuiChecks(){
  using Op=EiemCustomGui::Operation;
  Require(EiemKeyChordMatches({VK_INSERT,MOD_CONTROL},MOD_CONTROL)&&
          !EiemKeyChordMatches({VK_INSERT,MOD_CONTROL},0),"modifier shortcut matching is not exact");
  auto p=Make("CustomGui");
  p.customGui=EiemCustomGui::Declaration::Read(Settings{{"gui_script","ui/panel.lua"},{"gui_key","F8"}});
  Require(p.customGui.error.empty()&&p.customGui.key.vk==VK_F8,"custom GUI INI declaration");
  Require(!EiemCustomGui::Declaration::Read(Settings{{"gui_script","../outside.lua"}}).error.empty(),"GUI traversal accepted");
  const std::string original="[Mod]\r\nformat=3\r\nid=CustomGui\r\ngui_script=ui/panel.lua\r\n";
  auto rewritten=EiemModKeySettings::Rewrite(Bytes(original.begin(),original.end()),p.id,false,"gui_enabled");
  Require(rewritten==std::string(original).insert(7,"gui_enabled=0\r\n"),"GUI preference rewrote other INI declarations");
  auto program=std::make_shared<EiemControlProgram::Program>();
  EiemControlProgram::Action action;action.id="ActionCostume";
  EiemControlProgram::Instruction assign;assign.target="$shape";
  assign.expression=EiemControlProgram::Expression("$shape + 0.25",p.defaults,"GUI test");
  action.code.push_back(assign);program->actions.emplace(action.id,action);p.program=program;
  auto second=p;second.id="AnotherGui";second.root=p.root.parent_path()/second.id;
  panel.Close();Install({p,second});
  EiemControlPanel::GuiShortcuts shortcuts;
  auto poll=[&](bool focused=true){shortcuts.Poll(panel,{VK_INSERT,0},{VK_F10,0},focused,Sample);};
  physical=VK_F8;poll();
  Require(!panel.Visible(),"held shortcut manufactured an open edge");
  physical=0;poll();physical=VK_F8;poll();
  auto view=panel.Read();auto session=panel.GuiSession(p.id);
  Require(session&&panel.GuiSession(second.id)&&!panel.open,"custom shortcut requires the main panel");
  auto submit=[&](const auto& snapshot,uint64_t scope,EiemCustomGui::Requests requests){
    Require(panel.Submit({snapshot->revision,scope,Action::GuiRequests,p.id,{},0,std::move(requests)}),"GUI command queue");
  };
  submit(view,session,{{Op::Set,"$shape",.25},{Op::Invoke,action.id},{Op::Trigger,"衣装切换"}});
  Frame();
  Require(variables.at(p.id).at("$shape")==.5&&variables.at(p.id).at("$switch")==1&&
    variables.at(second.id).at("$switch")==0,"GUI command bypassed transaction order or Mod isolation");
  submit(view,session,{{Op::Set,"$shape",.75},{Op::Play,"missing"}});
  Frame();
  Require(variables.at(p.id).at("$shape")==.5,"GUI published a partial request batch");
  unsigned flooded=0;
  for(int i=0;i<150;++i)
    flooded+=panel.Submit({view->revision,session,Action::GuiRequests,p.id,{},0,{{Op::Trigger,"衣装切换"}}});
  Require(flooded>0&&flooded<128,"one author panel consumed the entire command queue");
  Require(panel.Submit({view->revision,panel.GuiSession(second.id),Action::GuiRequests,second.id,{},0,
    {{Op::Set,"$shape",.75}}}),"busy author panel blocked another Mod");
  panel.open=true;
  Queue(Action::Value,p.id,"$shape",.125);
  Frame();
  Require(variables.at(p.id).at("$shape")==.125&&variables.at(second.id).at("$shape")==.75,
    "queue recovery lost an accepted Ins or author command");
  submit(view,session,{{Op::Set,"$shape",.5}});Frame();
  Require(variables.at(p.id).at("$shape")==.5,"author commands did not resume after draining");
  panel.open=false;
  panel.CloseGui(p.id);Require(panel.ToggleGui(*view,p.id),"GUI reopen");
  submit(view,session,{{Op::Set,"$shape",.75}});Frame();
  Require(variables.at(p.id).at("$shape")==.5,"closed GUI command reached a new session");
  auto liveSession=panel.GuiSession(p.id);
  Install({p,second},true);
  submit(view,liveSession,{{Op::Set,"$shape",.75}});Frame();
  Require(variables.at(p.id).at("$shape")!=.75,"GUI command crossed F10");
  panel.open=true;Queue(Action::GuiEnabled,p.id,{},0);Frame();
  Require(!panel.GuiSession(p.id)&&!panel.Read()->customGuiEnabled.at(p.id),"Ins did not disable and close author GUI");
  Queue(Action::GuiEnabled,p.id,{},1);Queue(Action::Keyboard,p.id,{},0);Frame();
  physical=0;poll();physical=VK_F8;poll();
  Require(!panel.GuiSession(p.id),"disabled physical keys opened author GUI");
  auto chord=Make("ChordShortcut");
  chord.customGui=EiemCustomGui::Declaration::Read(Settings{{"gui_script","ui/panel.lua"},{"gui_key","Ctrl+Insert"}});
  panel.Close();Install({chord});EiemControlPanel::GuiShortcuts chordKeys;
  physical=VK_INSERT;physicalModifiers=0;
  chordKeys.Poll(panel,{VK_INSERT,0},{VK_F10,0},true,Sample);
  Require(!panel.GuiSession(chord.id),"Ctrl+Insert also matched bare Insert");
  physical=0;chordKeys.Poll(panel,{VK_INSERT,0},{VK_F10,0},true,Sample);
  physical=VK_INSERT;physicalModifiers=MOD_CONTROL;
  chordKeys.Poll(panel,{VK_INSERT,0},{VK_F10,0},true,Sample);
  Require(panel.GuiSession(chord.id),"modifier custom-GUI shortcut was blocked by the global key");
  panel.Close();
  auto number=Make("NumberShortcut");
  number.customGui=EiemCustomGui::Declaration::Read(Settings{{"gui_script","ui/panel.lua"},{"gui_key","2"}});
  Require(number.customGui.error.empty()&&number.customGui.key.vk=='2',"numeric custom-GUI shortcut did not parse");
  Install({number});EiemControlPanel::GuiShortcuts numberKeys;physicalModifiers=0;physical=0;
  numberKeys.Poll(panel,{VK_INSERT,0},{VK_F10,0},true,Sample);physical='2';
  numberKeys.Poll(panel,{VK_INSERT,0},{VK_F10,0},true,Sample);
  Require(panel.GuiSession(number.id),"numeric custom-GUI shortcut did not open");
  EiemKeyChord slash;
  Require(EiemParseKeyChord("/", &slash)&&slash.vk==VK_OEM_2&&EiemFormatKeyChord(slash)=="/",
    "slash shortcut did not round-trip");
  number.bindings.front().key=slash;
  Install({number},true);physical=0;Frame();physical=VK_OEM_2;Frame();
  Require(panel.GuiSession(number.id)&&variables.at(number.id).at("$switch")==1,
    "author-only panel blocked an enabled Mod's slash key");
  panel.editingText=true;physical=0;Frame();physical=VK_OEM_2;Frame();
  Require(variables.at(number.id).at("$switch")==1,"slash binding fired while entering text");
  panel.editingText=false;
  panel.Close();Install({});physical=0;physicalModifiers=0;
  std::cout<<"PASS custom GUI shortcut, controls, transaction rollback, session and F10 isolation\n";
}
void GuiPersistenceChecks(){
  const char* source=R"lua(return function()
    imgui.SetNextWindowPos(10,20,imgui.Cond.FirstUseEver)
    imgui.SetNextWindowSize(300,200,imgui.Cond.FirstUseEver)
    if imgui.Begin("Persistent geometry") then imgui.Text("panel") end
    imgui.End()
  end)lua";
  EiemVariables values,writes;std::string saved;
  auto prepare=[](){
    auto* context=ImGui::CreateContext();auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;io.DisplaySize={800,600};io.DeltaTime=1.f/60;
    io.Fonts->AddFontDefault();unsigned char* pixels=nullptr;int width=0,height=0;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);io.Fonts->SetTexID(1);
    return context;
  };
  {
    auto* context=prepare();EiemGuiState state;EiemLuaUi script("persistent/Mod",&state,1);
    Require(script.Load(source,"persistent.lua"),"persistent Lua panel failed to load");
    ImGui::NewFrame();Require(script.Draw(values,writes),"persistent Lua panel failed to draw");ImGui::Render();
    auto* window=ImGui::FindWindowByName(script.WindowLabel("Persistent geometry").c_str());
    Require(window&&!(window->Flags&ImGuiWindowFlags_NoSavedSettings),"custom window disabled ImGui geometry storage");
    window->Pos={120,90};window->Size={420,340};window->SizeFull={420,340};ImGui::MarkIniSettingsDirty(window);
    size_t bytes=0;const char* data=ImGui::SaveIniSettingsToMemory(&bytes);saved.assign(data,bytes);
    Require(saved.find("[Window][")!=std::string::npos&&saved.find("Size=420,340")!=std::string::npos,
      "custom window ID or geometry was not written to settings");
    ImGui::DestroyContext(context);
  }
  {
    auto* context=prepare();ImGui::LoadIniSettingsFromMemory(saved.data(),saved.size());
    EiemGuiState state;state.RememberLoadedWindowSettings();EiemLuaUi script("persistent/Mod",&state,2);
    Require(script.Load(source,"persistent.lua"),"restored Lua panel failed to load");
    ImGui::NewFrame();Require(script.Draw(values,writes),"restored Lua panel failed to draw");ImGui::Render();
    auto* window=ImGui::FindWindowByName(script.WindowLabel("Persistent geometry").c_str());
    Require(window&&window->Pos.x==120&&window->Pos.y==90&&window->SizeFull.x==420&&window->SizeFull.y==340,
      "custom window position or size did not survive a new ImGui context");
    ImGui::DestroyContext(context);
  }
  std::cout<<"PASS author window position and size persist across UI-context recreation\n";
}
void GraphicsRecoveryChecks(){
  Install({Make("GraphicsRecovery")});
  HWND owner=CreateWindowExW(0,L"STATIC",L"EFF graphics recovery fixture",WS_OVERLAPPEDWINDOW|WS_VISIBLE,50,50,800,600,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
  Require(owner!=nullptr,"graphics fixture owner missing");
  {
    EiemControlPanel::Store store;store.gameWindow=owner;store.Publish(panel.Read());store.open=true;
    bool attemptedComposition=false;
    store.diagnostic=[&](const std::string& message){
      if(message=="stage=composition-create")attemptedComposition=true;
    };
    EiemControlPanel::Window window(store);
    Require(window.Create(),"default panel graphics initialization failed");
    Require(!attemptedComposition,"first Ins open entered the DirectComposition initialization that faulted in the game");
    for(int i=0;i<8;++i){
      window.Tick();
      Require(IsWindowVisible(window.Handle()),"Ins failed to show on open");
      store.open=false;
      window.Tick();
      Require(!IsWindowVisible(window.Handle()),"Ins failed to hide on close");
      store.open=true;
    }
  }
  {
    EiemControlPanel::Store store;store.gameWindow=owner;store.Publish(panel.Read());store.open=true;
    unsigned deviceAttempts=0,firstPresents=0;
    bool warpReady=false;
    store.diagnostic=[&](const std::string& message){
      if(message=="stage=first-present-returned")++firstPresents;
      if(message=="stage=ready backend=hwnd driver=warp")warpReady=true;
    };
    store.graphicsFailure=[&](const char* stage){
      if(std::string(stage)=="device-create"&&++deviceAttempts==1)return E_FAIL;
      return S_OK;
    };
    EiemControlPanel::Window window(store);Require(window.Create(),"compatible backend was not selected");
    Require(deviceAttempts==2&&warpReady,"hardware failure did not select WARP");
    for(int i=0;i<3;++i)window.Tick();
    Require(firstPresents==1,"first-present diagnostics did not match the panel's visible transition");
  }
  EiemControlPanel::Store store;store.gameWindow=owner;store.Publish(panel.Read());store.open=true;
  std::atomic_bool failPresent{true},warpPresented{false};bool warpReady=false;
  store.diagnostic=[&](const std::string& message){
    if(message=="stage=ready backend=hwnd driver=warp")warpReady=true;
    if(message=="stage=first-present-returned"&&warpReady)warpPresented=true;
  };
  store.graphicsFailure=[&](const char* stage){return std::string(stage)=="present"&&failPresent.exchange(false)?DXGI_ERROR_DEVICE_REMOVED:S_OK;};
  std::thread worker([&]{EiemControlPanel::Window::Run(&store);});
  auto until=GetTickCount64()+15000;
  while(GetTickCount64()<until&&!warpPresented){MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}Sleep(10);}
  bool recovered=warpPresented&&!store.failed&&store.window&&store.open;
  store.stopping=true;worker.join();DestroyWindow(owner);
  Require(recovered,"device loss did not recreate the panel through compatible presentation");
  std::cout<<"PASS first Ins open and repeated toggles use HWND, hardware failure falls back to WARP, Present device loss recreates the open panel\n";
}
const unsigned char guiTestPng[]={
  0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a,0,0,0,0x0d,0x49,0x48,0x44,0x52,
  0,0,0,1,0,0,0,1,8,6,0,0,0,0x1f,0x15,0xc4,0x89,0,0,0,0x0d,0x49,0x44,0x41,0x54,
  0x78,0x9c,0x63,0xf8,0xcf,0xc0,0xf0,0x1f,0,5,0,1,0xff,0x89,0x99,0x3d,0x1d,
  0,0,0,0,0x49,0x45,0x4e,0x44,0xae,0x42,0x60,0x82};
void GuiImageChecks() {
  namespace fs=std::filesystem;
  const auto root=fs::temp_directory_path()/("eff-gui-images-"+std::to_string(GetCurrentProcessId()));
  fs::create_directories(root);
  struct Cleanup {fs::path path;~Cleanup(){std::error_code error;fs::remove_all(path,error);}} cleanup{root};
  std::ofstream(root/"card.png",std::ios::binary).write(reinterpret_cast<const char*>(guiTestPng),sizeof(guiTestPng));
  auto saveDds=[&](const fs::path& path,unsigned width,unsigned height,unsigned mips,unsigned format) {
    auto bytes=EiemDdsTexture::Header(width,height,mips,format,false);
    bytes.resize(bytes.size()+EiemDdsTexture::MipBytes(width,height,mips,format),0x40);
    std::ofstream output(path,std::ios::binary);
    output.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
  };
  saveDds(root/"card.dds",8,12,4,25);
  saveDds(root/"invalid.dds",4,4,1,27);
  const auto dds=EiemGuiImageDecode::Decode(root,"card.dds");
  Require(dds.format==DXGI_FORMAT_BC7_UNORM&&dds.Bytes()==160&&dds.mips.size()==4&&
    dds.mips[0].pitch==32&&dds.mips[1].offset==244&&dds.mips[3].offset==292,"BC7 blocks and mip pitches differ");
  Microsoft::WRL::ComPtr<ID3D11Device> device;
  Require(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,nullptr)),
    "WARP device creation failed");
  ImGui::CreateContext();
  struct Context {~Context(){ImGui::DestroyContext();}} context;
  auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.DisplaySize={640,480};
  unsigned char* pixels;int width,height;io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
  EiemGuiImages gallery;
  auto frame=[&](size_t count,auto draw) {
    ImGui::NewFrame();gallery.BeginFrame(count);draw();gallery.EndFrame();ImGui::EndFrame();
  };
  auto load=[&](uint64_t session,const char* path){return gallery.Load(device.Get(),session,root,path);};
  auto waitFor=[&](size_t panels,auto draw) {
    const auto end=GetTickCount64()+8000;
    bool done=false;
    do {
      frame(panels,[&]{done=draw();});
      if(done)return;
      Sleep(1);
    } while(GetTickCount64()<end);
    Require(false,"GUI image loader did not finish");
  };
  auto until=[&](auto draw) {
    waitFor(2,draw);
  };
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> oldDds;
  frame(2,[&] {
    Require(!load(1,"card.dds").id&&!load(2,"card.dds").id&&!load(2,"card.png").id,"first request uploaded synchronously");
  });
  until([&] {
    auto first=load(1,"card.dds"),second=load(2,"card.dds"),png=load(2,"card.png"),invalid=load(1,"invalid.dds");
    if(!first.id||!second.id||!png.id||!invalid.error||!*invalid.error)return false;
    Require(first.id!=second.id&&first.width==8&&first.height==12,"panel did not isolate DDS texture or preserve source dimensions");
    oldDds=reinterpret_cast<ID3D11ShaderResourceView*>(first.id);
    D3D11_SHADER_RESOURCE_VIEW_DESC desc{};
    oldDds->GetDesc(&desc);
    Require(desc.Format==DXGI_FORMAT_BC7_UNORM&&desc.Texture2D.MipLevels==4,"D3D11 did not retain BC7 and mip levels");
    Require(png.width==1&&png.height==1&&!invalid.id,"PNG upload or invalid image placeholder failed");
    return true;
  });
  gallery.Release(1);
  saveDds(root/"card.dds",16,12,1,25);
  until([&] {
    auto reloaded=load(3,"card.dds");
    if(!reloaded.id)return false;
    Require(reloaded.width==16&&reloaded.id!=reinterpret_cast<ImTextureID>(oldDds.Get())&&load(2,"card.dds").width==8,
      "closing one panel did not isolate the other session or reload changed pixels");
    return true;
  });
  frame(1,[&]{load(4,"invalid.dds");});
  gallery.Clear();
  saveDds(root/"invalid.dds",4,4,1,25);
  until([&] { return load(4,"invalid.dds").id!=ImTextureID_Invalid; });
  gallery.Clear();
  saveDds(root/"wide.dds",3840,2160,12,25);
  saveDds(root/"button.dds",256,256,1,25);
  auto textureWidth=[](ImTextureID id) {
    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    reinterpret_cast<ID3D11ShaderResourceView*>(id)->GetResource(&resource);
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    Require(SUCCEEDED(resource.As(&texture)),"GUI SRV has no texture");
    D3D11_TEXTURE2D_DESC desc{};
    texture->GetDesc(&desc);
    return desc.Width;
  };
  auto background=[&](uint64_t session,ImVec2 size) {
    return gallery.Load(device.Get(),session,root,"wide.dds",size);
  };
  waitFor(8,[&] {
    bool ready=true;
    for(uint64_t session=1;session<=8;++session) {
      auto back=background(session,{800,450});
      auto button=load(session,"button.dds");
      if(back.id)Require(back.width==3840&&textureWidth(back.id)==960,"window-size mip or authored extent was lost");
      ready=ready&&back.id&&button.id;
    }
    return ready;
  });
  waitFor(8,[&] {
    auto tile=background(1,{800,450});
    auto large=background(1,{3840,2160});
    Require(tile.id==large.id,"same-frame requests used different SRVs");
    return large.id&&textureWidth(large.id)==3840&&load(1,"button.dds").id;
  });
  gallery.Clear();
  const size_t imageCount=520,pageSize=8;
  std::vector<std::string> names;
  for(size_t i=0;i<imageCount;++i) {
    names.push_back("tile"+std::to_string(i)+".dds");
    fs::copy_file(root/"invalid.dds",root/names.back());
  }
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> beforeEviction;
  for(size_t start=0;start<imageCount;start+=pageSize)waitFor(8,[&] {
    bool ready=true;
    for(size_t i=start;i<start+pageSize;++i) {
      const auto image=load(1,names[i].c_str());
      if(!i&&image.id)beforeEviction=reinterpret_cast<ID3D11ShaderResourceView*>(image.id);
      ready=ready&&image.id!=ImTextureID_Invalid;
    }
    // Keep a second Mod's image visible while the first Mod pages the gallery.
    const auto other=load(2,"card.dds");
    return ready&&other.id!=ImTextureID_Invalid;
  });
  frame(8,[&] {
    Require(!load(1,names.front().c_str()).id&&load(2,"card.dds").id,
      "gallery failed to evict its oldest texture or disturbed the other Mod");
  });
  waitFor(8,[&] {
    const auto reloaded=load(1,names.front().c_str());
    return reloaded.id&&reloaded.id!=reinterpret_cast<ImTextureID>(beforeEviction.Get())&&load(2,"card.dds").id;
  });
  std::cout<<"PASS async WIC/BC7, session isolation, eight 4K panels with buttons, same-frame SRV reuse and a 520-image gallery\n";
}
void WindowChecks(bool demo) {
  const std::string rendererMarker="Body__EFF_PART_0123456789abcdef";
  Require(EiemDirectory::RendererPartMarker(EiemDirectory::RendererPartTag("Body",rendererMarker))==rendererMarker,
          "renderer part marker did not round-trip");
  auto first=Make("lizhiyan"),other=Make("other","lizhiyan");other.defaults["$fx_petals"]=0;other.controls["$fx_petals"]={u8"花瓣特效",0,1};
  for(auto* package:{&first,&other}){
    Rule rule;rule.skip=true;
    rule.targets.emplace(0,package->targetIndex.begin()->first);
    package->rules.emplace("body",std::move(rule));
  }
  EffectAttachment effect;effect.id="petals";effect.label=u8"花瓣特效";effect.variable="$fx_petals";effect.targetPath=other.targetIndex.begin()->first.path;other.effects.emplace(effect.id,effect);
  Install({first,other,Make("unrelated")});
  WNDCLASSW wc{};wc.lpfnWndProc=GameProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"EFF_PanelTestOwner";
  RegisterClassW(&wc);HWND owner=CreateWindowW(wc.lpszClassName,L"EFF control panel test",WS_OVERLAPPEDWINDOW,
    CW_USEDEFAULT,CW_USEDEFAULT,800,760,nullptr,nullptr,wc.hInstance,nullptr);
  Require(owner!=nullptr,"test owner creation");ShowWindow(owner,SW_SHOW);SetForegroundWindow(owner);
  auto layoutPath=std::filesystem::current_path()/"bin"/("eff-layout-smoke-"+std::to_string(GetCurrentProcessId())+".ini");
  struct LayoutFixture {
    std::filesystem::path path;
    ~LayoutFixture(){std::error_code ignored;std::filesystem::remove(path,ignored);}
  } layoutFixture{layoutPath};
  std::ofstream(layoutPath)<<"[EFF][Ins]\nSize=604,640\n\n";
  panel.guiSettingsPath=layoutPath;
  panel.gameWindow=owner;panel.open=true;EiemControlPanel::Window window(panel);
  Require(window.Create(),"native control panel creation");window.Tick(owner);
  // Desktop foreground activation may be refused for a background test process.
  // Inject only the focus observation; the HWNDs/widgets/messages are real.
  auto Pump=[&]{MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}Frame();window.Tick(window.Handle());};
  for(int i=0;i<10;++i) {Pump();Sleep(20);}
  Require(IsWindowVisible(window.Handle()),"panel not shown");
  window.Tick(nullptr);Require(IsWindowVisible(window.Handle()),"open panel flickered off when foreground left game");window.Tick(owner);
  auto ClickAt=[&](int x,int y){window.TestMouse(x,y,false);Pump();window.TestMouse(x,y,true);Pump();window.TestMouse(x,y,false);Pump();Pump();};
  auto Click=[&](RECT rect){ClickAt((rect.left+rect.right)/2,(rect.top+rect.bottom)/2);};
  auto Tab=[&](const char* id){Click(window.TestRect(Action::BrowseCharacter,"tab",id));};
  auto hasTitle=[](HWND hwnd,const wchar_t* expected){
    wchar_t title[64]{};
    GetWindowTextW(hwnd,title,64);
    return wcscmp(title,expected)==0;
  };
  Require(hasTitle(window.Handle(),L"EFF Mod 控制"),"a legacy layout did not default to Chinese");
  panel.requestAppearance=[](const std::string& character,const std::string& mod,bool automatic){
    auto choices=std::make_shared<EiemCharacterMods::Choices>();
    if(!automatic)choices->emplace(character,mod);
    panel.PublishAppearance(choices);
    return true;
  };
  Pump();
  Click(window.TestRect(Action::Appearance,"other","lizhiyan"));
  Require(panel.Appearance()->at("lizhiyan")=="other","appearance radio selected the wrong character or instance");
  Click(window.TestRect(Action::Appearance,"","lizhiyan"));
  Require(panel.Appearance()->at("lizhiyan").empty(),"original appearance did not reach the runtime");
  Click(window.TestRect(Action::Appearance,"","automatic"));
  Require(panel.Appearance()->empty(),"automatic appearance did not clear the choice");
  panel.requestAppearance={};
  Tab("keys");
  Click(window.TestRect(Action::Keyboard,"lizhiyan"));Click(window.TestRect(Action::Keyboard,"other"));
  Require(!keySwitchEnabled.at("lizhiyan")&&!keySwitchEnabled.at("other"),"ImGui checkboxes were limited by panel selection");
  Click(window.TestRect(Action::Keyboard,"lizhiyan"));Click(window.TestRect(Action::Keyboard,"other"));
  Require(keySwitchEnabled.at("lizhiyan")&&keySwitchEnabled.at("other"),"ImGui could not enable multiple Mods");
  Click(window.TestRect(Action::BrowseCharacter,""));Click(window.TestRect(Action::BrowseCharacter,"unrelated"));
  Require(selectedCharacter=="unrelated","ImGui character selector not wired to runtime");
  Click(window.TestRect(Action::BrowseCharacter,""));Click(window.TestRect(Action::BrowseCharacter,"lizhiyan"));
  Require(selectedCharacter=="lizhiyan","ImGui could not restore character controls");
  Click(window.TestRect(Action::Invoke,"other",u8"外套切换组"));
  Require(variables.at("other").at("$switch")==1&&variables.at("lizhiyan").at("$switch")==0,"ImGui cycle button not isolated");
  Tab("parameters");
  auto before=variables.at("other").at("$shape");Click(window.TestRect(Action::Value,"other","$shape"));
  auto value=variables.at("other").at("$shape");Require(value>=0&&value<=1&&value!=before,"ImGui shape slider not wired");
  Click(window.TestRect(Action::Value,"other","$shape##number"));
  for(wchar_t ch:std::wstring(L"0.375"))SendMessageW(window.Handle(),WM_CHAR,ch,1);
  Pump();Pump();Require(variables.at("other").at("$shape")==.375,"slider number field did not apply typed value");
  Tab("appearance");
  auto fx=window.TestRect(Action::Value,"other","$fx_petals");RECT fxClient{};GetClientRect(window.Handle(),&fxClient);
  ClickAt(fxClient.right-110,(fx.top+fx.bottom)/2);Require(variables.at("other").at("$fx_petals")==0,"effect enable control still responds as a full-width slider");
  Click(fx);Require(variables.at("other").at("$fx_petals")==1,"effect checkbox failed to enable");Click(fx);
  Require(variables.at("other").at("$fx_petals")==0,"effect checkbox failed to disable");
  Tab("keys");
  auto handle=window.Handle();RECT initial{},client{};GetWindowRect(handle,&initial);GetClientRect(handle,&client);
  POINT corner{client.right-5,client.bottom-5};ClientToScreen(handle,&corner);
  Require(SendMessageW(handle,WM_NCHITTEST,0,MAKELPARAM(corner.x,corner.y))==HTBOTTOMRIGHT,"visible size grip does not start native resize");
  MINMAXINFO limits{};SendMessageW(handle,WM_GETMINMAXINFO,0,reinterpret_cast<LPARAM>(&limits));
  Require(limits.ptMinTrackSize.x>=420&&limits.ptMinTrackSize.y>=320,"panel can shrink below usable client size");
  Require((GetWindowLongPtrW(handle,GWL_STYLE)&(WS_THICKFRAME|WS_MAXIMIZEBOX))==(WS_THICKFRAME|WS_MAXIMIZEBOX),"native resize/maximize style missing");
  int frameWidth=(initial.right-initial.left)-client.right,frameHeight=(initial.bottom-initial.top)-client.bottom;
  int widths[]={420,900,604},heights[]={320,800,640};
  for(size_t i=0;i<3;++i){
    SetWindowPos(handle,nullptr,0,0,widths[i]+frameWidth,heights[i]+frameHeight,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    GetClientRect(handle,&client);window.TestCaptureBackgroundAlpha(UINT(client.right-3),4);
    // WM_TIMER must update the D3D target inside the native drag loop, without
    // another outer Tick. Focus is the same observation seam as the UI checks.
    SetForegroundWindow(handle);SendMessageW(handle,WM_ENTERSIZEMOVE,0,0);SendMessageW(handle,WM_TIMER,1,0);SendMessageW(handle,WM_EXITSIZEMOVE,0,0);
    if(GetForegroundWindow()!=handle)window.Tick(handle);
    GetClientRect(handle,&client);
    Require(window.TestBufferSize()==std::make_pair(UINT(client.right),UINT(client.bottom)),"native drag did not resize the swap-chain backbuffer");
    Require(window.TestBackgroundAlpha()==255,"resized INS background does not cover the enlarged client area opaquely");
    Pump();auto button=window.TestRect(Action::Invoke,"other",u8"外套切换组");
    Require(button.right<=client.right&&button.right-button.left>client.right-90,"button failed to follow resized client width");
    if(i==0)Require(window.TestScrollMax()>0,"small panel has no scrollable overflow");
    auto snapshot=panel.Read();Require(snapshot->character=="lizhiyan"&&snapshot->values.at("other").at("$switch")==1,"resize changed runtime control state");
  }
  auto resized=window.TestRect(Action::Invoke,"other",u8"外套切换组");Click(resized);
  Require(variables.at("other").at("$switch")==2,"resized cycle button lost its input mapping");
  std::cout<<"PASS native corner resize hit, minimum size, small/large/restored client and D3D buffers, responsive buttons and control state\n";
  const std::string uiSource=R"ini([ParameterMode]
variable=$mode
type=bool
default=true
public=true
[ParameterValue]
variable=$value
default=0.2
min=0
max=1
public=true
[ParameterActual]
variable=$actual
value=$value * 2
public=true
max=2
[ActionToggle]
public=true
code=$mode = !$mode
[ActionReset]
public=true
code=$value = 0
[UIRoot]
type=group
expanded=true
label=Settings
[UITabs]
type=tabs
parent=UIRoot
[UITab]
type=tab
parent=UITabs
label=Main
[UIMode]
type=checkbox
parent=UITab
variable=$mode
order=1
[UIValue]
type=slider
parent=UITab
variable=$value
order=2
[UIActual]
type=number
parent=UITab
variable=$actual
order=3
[UIInvalid]
type=text
parent=UITab
visible=1 / ($value - $value)
order=4
[UIRow]
type=row
parent=UITab
order=5
[UIButton]
type=button
parent=UIRow
action=ActionToggle
[UIReset]
type=button
parent=UIRow
action=ActionReset
)ini";
  auto declarations=EiemDirectory::ParseIni(Bytes(uiSource.begin(),uiSource.end()));
  auto programState=EiemAuthorControlsIni::Read(declarations,[](const auto&){return EiemAuthorControlsIni::Samples{};},[](const auto&){return EiemAuthorResourceMetadata::Effect{};});
  Package uiPackage;uiPackage.id="ProgramWindow";uiPackage.root=first.root.parent_path()/uiPackage.id;EiemAuthorControlMetadata::Apply(programState,uiPackage);Install({uiPackage});for(int i=0;i<3;++i)Pump();
  Tab("author");
  Click(window.TestRect(Action::Value,uiPackage.id,"$mode"));Require(variables.at(uiPackage.id).at("$mode")==0,"declarative checkbox did not edit variable");
  Click(window.TestRect(Action::Value,uiPackage.id,"$value"));Require(variables.at(uiPackage.id).at("$value")!=.2,"declarative slider did not edit variable");
  Click(window.TestRect(Action::Value,uiPackage.id,"$actual"));Require(variables.at(uiPackage.id).at("$actual")==0,"computed field was writable");
  Click(window.TestRect(Action::InvokeAction,uiPackage.id,"ActionToggle"));Require(variables.at(uiPackage.id).at("$mode")==1,"declarative button or UI expression recovery failed");
  auto toggle=window.TestRect(Action::InvokeAction,uiPackage.id,"ActionToggle"),reset=window.TestRect(Action::InvokeAction,uiPackage.id,"ActionReset");Require(toggle.right<reset.left&&toggle.top==reset.top&&reset.right<=client.right,"declarative row did not align controls within client");
  Click(reset);Require(variables.at(uiPackage.id).at("$value")==0,"row action did not edit variable");
  std::cout<<"PASS real declarative group/tabs, checkbox/slider, computed read-only field, action button and failing visible expression with balanced ImGui state\n";
  const std::string wideSource=R"ini([ParameterWide]
variable=$wide
default=0
min=-1e308
max=1e308
public=true
ui.type=slider
)ini";
  auto wideDeclarations=EiemDirectory::ParseIni(Bytes(wideSource.begin(),wideSource.end()));
  auto wideState=EiemAuthorControlsIni::Read(wideDeclarations,[](const auto&){return EiemAuthorControlsIni::Samples{};},[](const auto&){return EiemAuthorResourceMetadata::Effect{};});
  Package widePackage;widePackage.id="WideRange";widePackage.root=first.root.parent_path()/widePackage.id;
  EiemAuthorControlMetadata::Apply(wideState,widePackage);Install({widePackage});Pump();
  Tab("parameters");
  Click(window.TestRect(Action::Value,widePackage.id,"$wide##number"));
  for(wchar_t ch:std::wstring(L"1e307"))SendMessageW(window.Handle(),WM_CHAR,ch,1);
  Pump();Pump();Require(variables.at(widePackage.id).at("$wide")==1e307,"wide slider's number field lost the authored domain");
  std::cout<<"PASS valid wide INI range opens the panel and accepts values outside ImGui's slider range\n";
  auto scripted=Make("ImagePanel","lizhiyan");
  scripted.customGui=EiemCustomGui::Declaration::Read(Settings{{"gui_script","panel.lua"}});
  for(const char* coordinate:{"$x","$y"}) {
    scripted.defaults[coordinate]=0;
    scripted.controls[coordinate]={coordinate,0,4096};
  }
  std::filesystem::create_directories(scripted.root);
  auto scriptPath=scripted.root/"panel.lua",imagePath=scripted.root/"card.png";
  std::ofstream(imagePath,std::ios::binary).write(reinterpret_cast<const char*>(guiTestPng),sizeof(guiTestPng));
  auto companion=Make("CompanionPanel","lizhiyan");
  companion.customGui=scripted.customGui;
  companion.defaults["$x"]=0;companion.controls["$x"]={"x",0,4096};
  companion.defaults["$y"]=0;companion.controls["$y"]={"y",0,4096};
  std::filesystem::create_directories(companion.root);
  auto companionPath=companion.root/"panel.lua";
  std::ofstream(companionPath)<<R"lua(return function()
    imgui.SetNextWindowPos(290,80)
    imgui.SetNextWindowSize(245,170)
    if imgui.Begin("Companion panel") then
      if imgui.Button("Advance") then mod.trigger("衣装切换") end
      local x,y = imgui.GetItemRectMin()
      local r,b = imgui.GetItemRectMax()
      mod.set("$x",(x+r)/2);mod.set("$y",(y+b)/2)
      if imgui.BeginTabBar("Pages") then
        if imgui.BeginTabItem("Controls") then imgui.EndTabItem() end
        imgui.EndTabBar()
      end
    end
    imgui.End()
  end)lua";
  auto writePanel=[&](const char* value){
    std::ofstream(scriptPath)<<"return function() "
      "imgui.SetNextWindowPos(30,80); imgui.SetNextWindowSize(230,250); "
      "if imgui.Begin('Image panel "<<value<<"') then "
      "if imgui.BeginTable('Columns',2) then imgui.EndTable() end "
      "if imgui.BeginTabBar('Pages') then "
      "if imgui.BeginTabItem('Images') then imgui.EndTabItem() end "
      "imgui.EndTabBar() end "
      "local expanded=imgui.BeginCombo('Options','Options'); "
      "if expanded then imgui.Selectable('Option'); imgui.EndCombo() else "
      "local x,y=imgui.GetItemRectMin(); local r,b=imgui.GetItemRectMax(); "
      "mod.set('$x',(x+r)/2);mod.set('$y',(y+b)/2) end "
      "imgui.Image('card.png',64,64); imgui.ImageButton('card','card.png',64,64); "
      "if mod.get('$shape')~="<<value<<" then mod.set('$shape',"<<value<<") end "
      "end imgui.End() end";
  };
  writePanel("0.45");
  Install({scripted,companion});panel.open=true;
  Require(panel.ToggleGui(*panel.Read(),companion.id),"companion author window did not open");
  Require(panel.ToggleGui(*panel.Read(),scripted.id),"native custom window did not open");
  Pump();Pump();
  Require(variables.at(scripted.id).at("$shape")==.45,"native PNG decode/upload or GUI command failed");
  EiemLuaUi labels(scripted.id);
  const auto oldPanel=labels.WindowLabel("Image panel 0.45");
  auto* oldWindow=ImGui::FindWindowByName(oldPanel.c_str());
  Require(oldWindow,"author window not drawn");
  const auto oldTable=oldWindow->GetID("Columns"),oldTabs=oldWindow->GetID("Pages");
  Require(ImGui::TableFindByID(oldTable)&&ImGui::TabBarFindByID(oldTabs),"author GUI records not created");
  const auto& scriptedValues=variables.at(scripted.id);
  ClickAt(int(scriptedValues.at("$x")),int(scriptedValues.at("$y")));
  Require(!ImGui::GetCurrentContext()->OpenPopupStack.empty(),"author combo did not open");
  writePanel("0.65");Install({scripted,companion},true);Pump();Pump();
  Require(variables.at(scripted.id).at("$shape")==.65,"F10 did not reload the open Lua panel");
  Require(!ImGui::FindWindowByName(oldPanel.c_str()),"F10 retained the old author window");
  Require(!ImGui::TableFindByID(oldTable)&&!ImGui::TabBarFindByID(oldTabs),"F10 retained the old table or tabs");
  Require(ImGui::GetCurrentContext()->OpenPopupStack.empty(),"F10 retained an open author popup");
  const auto companionLabel=EiemLuaUi(companion.id).WindowLabel("Companion panel");
  auto* companionWindow=ImGui::FindWindowByName(companionLabel.c_str());
  Require(companionWindow,"F10 did not reopen the other author panel");
  panel.CloseGui(scripted.id);Pump();
  Require(ImGui::FindWindowByName(companionLabel.c_str())==companionWindow,"closing one author panel replaced another");
  Require(!ImGui::FindWindowByName(labels.WindowLabel("Image panel 0.65").c_str()),"close retained the author window");
  const auto& companionValues=variables.at(companion.id);
  ClickAt(int(companionValues.at("$x")),int(companionValues.at("$y")));
  Require(variables.at(companion.id).at("$switch")==1,"closing one author panel interrupted another panel's input");
  Tab("keys");
  Click(window.TestRect(Action::Keyboard,companion.id));
  Require(!keySwitchEnabled.at(companion.id),"closing one author panel interrupted Ins");

  Require(panel.ToggleGui(*panel.Read(),scripted.id),"author panel did not reopen for saturation test");
  unsigned queueNotices=0;
  panel.diagnostic=[&](const std::string& message){
    if(message.find("reason=command-queue-full")!=std::string::npos)++queueNotices;
  };
  panel.open=false;
  for(int i=0;i<145;++i)window.Tick(window.Handle());
  Require(!(GetWindowLongPtrW(window.Handle(),GWL_STYLE)&WS_CAPTION),"author-only GUI retained the host frame");
  HRGN authorRegion=CreateRectRgn(0,0,1,1);
  const int regionType=GetWindowRgn(window.Handle(),authorRegion);
  const bool fitted=regionType!=ERROR&&PtInRegion(authorRegion,50,100)&&!PtInRegion(authorRegion,590,620);
  DeleteObject(authorRegion);
  Require(fitted,"author-only host region did not fit the visible Lua windows");
  auto* notice=ImGui::FindWindowByName("##EFF command queue");
  Require(queueNotices==2&&notice&&notice->LastFrameActive==ImGui::GetFrameCount(),
    "author-only panel did not report rejected batches once per Mod");
  panel.diagnostic={};
  panel.CloseGui(scripted.id);
  panel.open=false;panel.CloseGui(companion.id);Pump();
  Require(!IsWindowVisible(window.Handle()),"closing last author panel did not hide the host");
  Require(!ImGui::FindWindowByName(companionLabel.c_str()),"closing the last author panel retained its ImGui window");
  std::filesystem::remove(companionPath);std::filesystem::remove(companion.root);
  std::filesystem::remove(imagePath);std::filesystem::remove(scriptPath);std::filesystem::remove(scripted.root);
  std::cout<<"PASS native Lua windows, image widgets, F10 and close reclaim ImGui state with other panels interactive\n";
  std::cout<<"PASS stalled game thread surfaces rejected commands in author-only mode without log spam\n";
  panel.open=true;Pump();
  Require((GetWindowLongPtrW(window.Handle(),GWL_STYLE)&WS_CAPTION)==WS_CAPTION,
    "opening Ins did not restore the main control-panel frame");
  Click(window.TestRect(Action::BrowseCharacter,"settings"));
  Click(window.TestRect(Action::BrowseCharacter,"settings","en"));
  Require(hasTitle(window.Handle(),L"EFF Mod Controls"),"English did not apply immediately");
  Click(window.TestRect(Action::BrowseCharacter,"settings"));
  auto* mainWindow=ImGui::FindWindowByName("EFF controls");
  auto* tabs=ImGui::TabBarFindByID(mainWindow->GetID("##character-tabs"));
  Require(tabs&&std::any_of(tabs->Tabs.begin(),tabs->Tabs.end(),[&](auto& tab){
    return strcmp(ImGui::TabBarGetTabName(tabs,&tab),"Appearance###appearance")==0;
  }),"the Ins tabs did not switch to English");
  Install({first,other,Make("unrelated")});Pump();
  Click(window.TestRect(Action::BrowseCharacter,""));Click(window.TestRect(Action::BrowseCharacter,"unrelated"));
  Tab("parameters");
  auto savedSnapshot=std::make_shared<EiemControlPanel::Snapshot>(*panel.Read());
  Require(savedSnapshot->character=="unrelated","persistence fixture selected the wrong character");
  panel.open=false;Pump();
  {
    EiemControlPanel::Store fresh;fresh.guiSettingsPath=layoutPath;fresh.gameWindow=owner;fresh.open=true;
    auto initial=std::make_shared<EiemControlPanel::Snapshot>(*savedSnapshot);initial->character="lizhiyan";
    fresh.Publish(initial);
    EiemControlPanel::Window restored(fresh);
    Require(restored.Create(),"could not create panel for page persistence");
    restored.Tick(owner);
    auto commands=fresh.Drain();
    Require(std::any_of(commands.begin(),commands.end(),[](const auto& command){
      return command.action==Action::BrowseCharacter&&command.name=="unrelated";
    }),"saved character was not requested after recreation");
    fresh.Publish(savedSnapshot);
    for(int i=0;i<4;++i)restored.Tick(owner);
    auto* restoredMain=ImGui::FindWindowByName("EFF controls");
    auto* restoredTabs=restoredMain?ImGui::TabBarFindByID(restoredMain->GetID("##character-tabs")):nullptr;
    Require(restoredTabs&&std::any_of(restoredTabs->Tabs.begin(),restoredTabs->Tabs.end(),[&](auto& tab){
      return tab.ID==restoredTabs->SelectedTabId&&strcmp(ImGui::TabBarGetTabName(restoredTabs,&tab),"Parameters###parameters")==0;
    }),
            "saved character tab was not restored after recreation");
    fresh.open=false;restored.Tick(owner);
  }
  panel.open=true;Pump();
  const auto revision=panel.Read()->revision;
  Install({});
  Pump();
  Click(window.TestRect(Action::BrowseCharacter,"settings"));
  Click(window.TestRect(Action::BrowseCharacter,"settings","zh-CN"));
  Require(hasTitle(window.Handle(),L"EFF Mod 控制"),"Chinese could not be selected with no enabled Mods");
  Require(panel.Read()->revision!=revision,"empty-Mod fixture did not replace the Mod list");
  Click(window.TestRect(Action::BrowseCharacter,"settings","en"));
  if(demo) {auto until=GetTickCount64()+60000;while(GetTickCount64()<until && panel.open){Pump();Sleep(16);}}
  SendMessageW(window.Handle(),WM_CLOSE,0,0);Pump();
  Require(!panel.open && !IsWindowVisible(window.Handle()),"close did not hide control panel");
  SetWindowPos(handle,nullptr,0,0,510+frameWidth,480+frameHeight,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
  panel.open=true;Pump();panel.open=false;Pump();
  {
    EiemControlPanel::Store fresh;fresh.guiSettingsPath=layoutPath;fresh.gameWindow=owner;
    EiemControlPanel::Window restored(fresh);
    Require(restored.Create(),"could not recreate persisted native window");
    RECT restoredClient{};GetClientRect(restored.Handle(),&restoredClient);
    Require(restoredClient.right==510&&restoredClient.bottom==480,"Ins client size did not survive host recreation");
    Require(hasTitle(restored.Handle(),L"EFF Mod Controls"),"Ins language did not survive host recreation");
  }
  panel.guiSettingsPath.clear();
  DestroyWindow(owner);panel.gameWindow=nullptr;
  std::cout<<"PASS real ImGui/D3D HWND, independent checkboxes, character dropdown, cycle button, shape slider and close; injected foreground/mouse observation\n";
  std::cout<<"PASS Ins language settings switch both ways, work with no Mods, and persist alongside window size\n";
}
}
int main(int argc,char** argv) {
  using EiemDirectory::Require;
  std::cout.setf(std::ios::unitbuf);
  _set_error_mode(_OUT_TO_STDERR);_set_abort_behavior(0,_WRITE_ABORT_MSG|_CALL_REPORTFAULT);
  if(argc==3&&std::string(argv[1])=="--animation-package")try{auto p=EiemDirectory::Load(std::filesystem::u8path(argv[2]));Require(p.shapeAnimations.size()==1,"Python animation package lost clips");const auto& clip=p.shapeAnimations.begin()->second;Require(clip.label==u8"翅膀运动"&&clip.key.vk==VK_F6&&clip.duration==1&&clip.tracks.size()==1,"Python/C++ animation fields differ");EiemOfflinePackage::Writer writer;EiemOfflinePackage::WriteAuthor(writer,p);EiemOfflinePackage::Reader reader{writer.b};auto roundtrip=EiemOfflinePackage::ReadAuthor(reader,p.root.parent_path());Require(reader.p==writer.b.size()&&roundtrip.shapeAnimations.size()==1&&roundtrip.shapeAnimations.begin()->second.tracks==clip.tracks,"compiled author animation roundtrip");std::cout<<"PASS Python/C++ animation package and offline author roundtrip\n";return 0;}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
  try {if(argc>1&&std::string(argv[1])=="--lua-logic"){TestPanel::LuaLogicChecks();TestPanel::LuaMaterialChecks();TestPanel::WeatherRenderingChecks();return 0;}if(argc>1&&std::string(argv[1])=="--graphics-recovery"){TestPanel::GraphicsRecoveryChecks();return 0;}if(argc>1&&std::string(argv[1])=="--cross-thread-window"){TestPanel::CrossThreadWindowChecks();return 0;}if(argc>1&&std::string(argv[1])=="--gui-images"){TestPanel::GuiImageChecks();return 0;}if(argc>1&&std::string(argv[1])=="--custom-gui"){TestPanel::CustomGuiChecks();return 0;}if(argc>1&&std::string(argv[1])=="--gui-persistence"){TestPanel::GuiPersistenceChecks();return 0;}TestPanel::InstalledAnimationKeyChecks();TestPanel::Checks();TestPanel::SavedPreferencesChecks();TestPanel::KeySettingsChecks();TestPanel::LuaLogicChecks();TestPanel::LuaMaterialChecks();TestPanel::WeatherRenderingChecks();TestPanel::CustomGuiChecks();TestPanel::GuiPersistenceChecks();TestPanel::GuiImageChecks();if(argc>1) TestPanel::WindowChecks(std::string(argv[1])=="--demo");return 0;}
  catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
