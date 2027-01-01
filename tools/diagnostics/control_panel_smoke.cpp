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
  EiemControlPanel::Command cmd;
  cmd.revision=view->revision;cmd.scope=view->scope;cmd.action=action;
  cmd.package=mod;cmd.name=name;cmd.value=value;
  Require(panel.Submit(std::move(cmd)),"panel queue full");
}
void QueuePayload(Action action,EiemAnim::CommandPayload payload,const std::string& mod={},
                  const std::string& name={},double value=0,
                  std::shared_ptr<const EiemControlPanel::Snapshot> view={}) {
  if(!view) view=panel.Read();
  EiemControlPanel::Command cmd;
  cmd.revision=view->revision;cmd.scope=view->scope;cmd.action=action;
  cmd.package=mod;cmd.name=name;cmd.value=value;cmd.payload=std::move(payload);
  Require(panel.Submit(std::move(cmd)),"panel queue full");
}
void Frame(bool focus=true,double delta=.25) {PanelCommands(focus,Sample);PollControls(focus,delta,Sample);}
EiemControlPanel::Snapshot::Playback PanelRow(const std::string& id) {
  const auto view=panel.Read();
  return EiemControlPanel::PlaybackFor(*view,panel.ReadPlayback(view).get(),id);
}
void DeviceShortcutChecks(){
  auto p=Make("DeviceInput");
  const std::string ini=R"ini([RuleMouse]
on=key.release(MOUSE4)
do=$switch = 2
[RuleWheel]
on=key.press(WHEELUP)
do=$switch = ($switch + 1) % 3
[RuleAxis]
on=key.hold(PAD_LT)
do=$shape = $shape + $dt
)ini";
  auto sections=ParseIni(Bytes(ini.begin(),ini.end()));
  auto program=EiemControlProgram::Declare(sections,p.defaults,p.persistent);
  EiemControlProgram::Compile(*program,sections,p.defaults,{});
  p.program=program;
  Require(EiemParseKeyChord("PAD_LB",&p.bindings.front().key),"controller cycle syntax");
  const auto code=[](const char* name){EiemKeyChord key;Require(EiemParseKeyChord(name,&key),"test key");return key.vk;};
  physical=0;panel.open=false;Install({p},true);
  const auto style=[&]{return variables.at(p.id).at("$switch");};
  physical=code("PAD_LB");Frame();Frame();
  Require(style()==1,"held controller button repeated a cycle");
  physical=code("MOUSE4");Frame();Require(style()==1,"mouse release fired on press");
  physical=0;Frame();Require(style()==2,"mouse release ignored");
  physical=code("WHEELUP");Frame();Frame();
  Require(style()==1,"consecutive wheel pulses were collapsed into a held key");
  physical=code("PAD_LT");Frame(true,.25);Frame(true,.25);
  Require(ShapeValue(p.id,"$shape")==.5,"held analog trigger did not use frame delta");
  panel.open=true;Frame();Require(ShapeValue(p.id,"$shape")==.5,"controller bypassed panel input gating");
  panel.open=false;physical=code("PAD_LB");Frame(false);Frame(true);
  Require(style()==1,"returning to game with controller button held caused a new press");
  Require(EiemShortcutInput::AxisDown(.6,false)&&!EiemShortcutInput::AxisDown(.5,false)&&
          EiemShortcutInput::AxisDown(.5,true)&&!EiemShortcutInput::AxisDown(.44,true),
          "analog direction hysteresis differs");
  Require(EiemShortcutInput::HatDirections(GameInputSwitchUpLeft)==9,"hat diagonal lost a direction");
  EiemShortcutInput::WheelFrame wheel;
  wheel.Capture(false);
  ++EiemShortcutInput::wheelSequence[0];++EiemShortcutInput::wheelSequence[2];
  wheel.Capture(true);Require(wheel.directions==5,"wheel pulse direction was not published");
  wheel.Capture(true);Require(wheel.directions==0,"wheel pulse replayed");
  ++EiemShortcutInput::wheelSequence[1];wheel.Capture(false);wheel.Capture(true);
  Require(wheel.directions==0,"inactive wheel pulse replayed on focus return");
  Install({},true);physical=0;
  std::cout<<"PASS device shortcuts: cycle, release, hold, wheel pulses, analog, focus and panel gates\n";
}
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
 const auto seek=PanelRow(p.id).clips.at(clip.id);
 Require(seek.playing&&seek.paused&&seek.time==.75&&ShapeValue(p.id,"$shape")==.75,
         "timeline did not preview the last queued pose and hold it");
 Queue(Action::AnimationPlay,"Anim","wing");Frame(true,0);AdvanceAnimations(.125);
 Require(ShapeValue(p.id,"$shape")==.875,"timeline did not resume from the preview pose");
 Queue(Action::AnimationStop,"Anim","wing");Frame(true,0);
 p.persistent.insert("$speed");auto fixtureRoot=std::filesystem::current_path()/"bin"/("eff-animation-speed-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));std::filesystem::create_directories(fixtureRoot);auto speedPackage=p;speedPackage.root=fixtureRoot;
 EiemVariables saved=p.defaults;saved["$speed"]=1.75;EiemEntryPreferences::Write(fixtureRoot/"state.ini",{{"$speed",1.75}},p.id);EiemEntryPreferences fresh;Require(fresh.Preview(speedPackage).at("$speed")==1.75,"animation speed restart persistence");std::filesystem::remove(fixtureRoot/"state.ini");std::filesystem::remove(fixtureRoot);
 auto stale=panel.Read();Install({p},true);Queue(Action::AnimationPlay,"Anim","wing",0,stale);Frame(true,0);Require(!animations.at("Anim").clips.at("wing").playing,"stale animation command survived reload");
 Require(!immutable->playback.at("Anim").clips.at("wing").paused,"animation snapshot mutated");
 panel.open=false;physical=0;Frame(true,0);physical=VK_F6;Frame(true,0);Require(animations.at("Anim").clips.at("wing").playing,"animation restart");physical=VK_UP;Frame(true,.1);Require(!animations.at("Anim").clips.at("wing").playing,"manual key handoff");
 p.shapeAnimations.at("wing").loop=false;physical=0;LoadControls(Graph({p}));animations.at("Anim").Play(p.shapeAnimations.at("wing"));AdvanceAnimations(1.5);Require(!animations.at("Anim").clips.at("wing").playing,"once clip did not stop");
 Install({},true);panel.open=false;physical=0;
}
void CompiledAnimationChecks(){
 auto plain=Make("CompiledPlain"),animated=Make("CompiledAnim");
 ShapeAnimation clip;clip.id="wing";clip.key={VK_F6,0};clip.duration=1;clip.speedVariable="$speed";clip.tracks["$shape"]={0,.5f,1};
 animated.shapeAnimations.emplace(clip.id,clip);animated.defaults["$speed"]=1;
 auto graph=Graph({plain,animated});auto candidate=Prepare(graph,EiemGlobalConfig{});
 Require(candidate.animations.count(plain.id)&&candidate.animations.count(animated.id),"compiled reload omitted per-package animation players");
 Require(candidate.animations.at(animated.id).clips.count(clip.id)&&candidate.panelSnapshot->playback.at(animated.id).clips.count(clip.id),"compiled reload omitted animation clips/UI snapshot");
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
 const auto row=PanelRow(p.id);Require(!row.clips.at("open").playing&&row.clips.at("close").playing,"replaced group UI state is stale");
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
 auto check=[&](const char* group,double value,size_t active=1){
  const auto& player=animations.at(mod.id);
  Require(player.selectedGroup==group,"player selected animation group diverged");
  if(panel.Visible())
   Require(panel.Read()->animationSelection.at(mod.id)==group,"animation dropdown selection diverged");
  Require(player.ActiveCount()==active&&player.boneOutput.size()==2,"concurrent animation count or rig output differs");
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
 press(VK_F6,MOD_SHIFT);check("C",5,2);
 panel.open=true;Queue(Action::AnimationSelect,mod.id,"B");Frame(true,0);check("B",3,3);
 Queue(Action::AnimationStop,mod.id,"B");Frame(true,0);
 check("B",5,2);
 const auto activation=animations.at(mod.id).clips.at("A").activation;
 Queue(Action::AnimationSelect,mod.id,"A");Frame(true,0);check("A",5,2);
 Require(animations.at(mod.id).clips.at("A").activation==activation,
         "selecting an already playing clip restarted it or changed priority");
 Queue(Action::AnimationPause,mod.id,"A");Frame(true,0);check("A",5);
 Queue(Action::AnimationSeek,mod.id,"A",.5);Frame(true,0);check("A",5);
 Queue(Action::AnimationPlay,mod.id,"A");Frame(true,0);check("A",5,2);
 Require(animations.at(mod.id).clips.at("A").activation==activation,
         "panel resume took priority over a later-started clip");
 Queue(Action::AnimationStop,mod.id,"C");Frame(true,0);check("A",1.5);
 Queue(Action::AnimationPlay,mod.id,"C");Frame(true,0);check("C",5,2);
 using Instruction=EiemControlProgram::Instruction;
 std::set<std::string> changed;
 SubmitValues(mod,{},{{Instruction::Stop,"C"},{Instruction::Play,"missing"}},changed,"rollback");
 Require(programErrors.count(mod.id)&&!programErrors.at(mod.id).empty(),
         "invalid multi-clip command did not report an error");
 check("C",5,2);
 Require(animations.at(mod.id).clips.at("C").playing,"failed command transaction stopped live overlay");
 panel.open=false;press(VK_F6);check("B",3,2);
 Require(animations.at(mod.id).clips.at("C").playing,"shared-key cycle stopped an independent clip");
 press(VK_F6);check("A",1,2);
 press(VK_F6);check("B",3,2);
 Install({mod,other},true);Frame(true,0);check("B",3,2);
 panel.open=true;Queue(Action::AnimationStop,mod.id,"B");Frame(true,0);check("B",5);
 Queue(Action::AnimationStop,mod.id,"C");Frame(true,0);
 Require(animations.at(mod.id).boneOutput.empty(),"stopping the final clip left stale bone output");
 Require(animations.at(other.id).clips.at("D").playing,"one Mod's group switch stopped another Mod");
 Install({});panel.open=false;physical=0;physicalModifiers=0;
 std::cout<<"PASS animation group switch: multi-rig concurrency, shared-key cycles, selection, pause/seek/fallback, rollback, F10 and Mod isolation\n";
}
void SharedTimelineChecks(){
 auto mod=Make("SharedTimeline");
 mod.bindings.clear();
 auto add=[&](const std::string& id,const std::string& target,double duration,double speed,bool loop){
  ShapeAnimation clip;
  clip.id=clip.label=id;clip.duration=duration;clip.speedVariable="$speed_"+id;clip.loop=loop;
  clip.tracks[target]={0,1};
  mod.defaults[target]=0;mod.defaults[clip.speedVariable]=speed;
  mod.shapeAnimations.emplace(id,std::move(clip));
 };
 add("Body","$body",4,2,true);
 add("Prop","$prop",.5,.25,true);
 add("Other","$independent",8,1,false);
 auto program=std::make_shared<EiemControlProgram::Program>();
 program->scriptVersion=2;
 const std::string source=R"ini([TimelineEntry]
clips=Body, Prop
[ActionStart]
code=play TimelineEntry
)ini";
 const auto ini=ParseIni(Bytes(source.begin(),source.end()));
 EiemControlProgram::Compile(*program,ini,mod.defaults,{"Body","Prop","Other"});
 mod.program=program;
 panel.open=true;
 Install({mod});
 std::set<std::string> changed;
 using Op=EiemControlProgram::Instruction;
 SubmitValues(mod,{},{{Op::Play,"Other"}},changed,"independent");
 Require(RunAction(mod,"ActionStart",0,changed),"Timeline script did not start");
 AdvanceAnimations(.375);
 const auto check=[&](double time,double propTime,bool paused){
  const auto& player=animations.at(mod.id);
  Require(player.clips.at("Body").time==time&&player.clips.at("Prop").time==propTime&&
          player.clips.at("Body").paused==paused&&player.clips.at("Prop").paused==paused&&
          player.TimelineOf("Body")&&*player.TimelineOf("Body")=="TimelineEntry"&&
          player.clips.at("Other").playing,"shared Timeline lost members or used independent playheads");
 };
 check(.75,.25,false);
 Queue(Action::AnimationSeek,mod.id,"Body",4);Frame(true,0);
 check(4,0,true);
 Require(ShapeValue(mod.id,"$body")==1,"the Timeline end must preview the longest clip's final frame");
 Queue(Action::AnimationSelect,mod.id,"Prop");Frame(true,0);
 Queue(Action::AnimationSeek,mod.id,"Prop",1.75);Frame(true,0);
 check(1.75,.25,true);
 AdvanceAnimations(.5);check(1.75,.25,true);
 Install({mod},true);check(1.75,.25,true);
 Queue(Action::AnimationPlay,mod.id,"Prop");Frame(true,0);
 AdvanceAnimations(.125);check(2,0,false);
 SubmitValues(mod,{},{{Op::Stop,"Prop"}},changed,"stop member");
 AdvanceAnimations(.125);
 Require(animations.at(mod.id).clips.at("Body").time==2.25&&
         !animations.at(mod.id).clips.at("Prop").playing,"stopping one Timeline member stopped the rest");
 AdvanceAnimations(1);
 Require(!animations.at(mod.id).clips.at("Body").playing&&
         animations.at(mod.id).clips.at("Other").playing,"Timeline did not finish independently");
 Install({},true);panel.open=false;
 std::cout<<"PASS shared Timeline: script playback, mixed durations/speeds, Ins seek/resume, F10 and independent stop\n";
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
 Queue(Action::InvokeAction,p.id,"ActionFail");Frame(true,0);Require(variables.at(p.id).at("$mode")==1&&variables.at(p.id).at("$value")==.2&&!PanelRow(p.id).error.empty(),"failed action partially committed");
 Queue(Action::AnimationPlay,p.id,"Pulse");Frame(true,0);
 lastPanelPlayback=GetTickCount64()-50;AdvanceAnimations(.5);
 Require(variables.at(p.id).at("$value")==.2&&ShapeValue(p.id,"$value")==.5&&PanelRow(p.id).effective.at("$actual")==1,"set/effective values not distinct");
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
 Install({recovering});panel.open=true;Queue(Action::Value,p.id,"$value",1);Frame(true,0);Require(!PanelRow(p.id).error.empty()&&ShapeValue(p.id,"$actual")==1,"failed expression did not retain last effective state");
 Queue(Action::Value,p.id,"$value",.4);Frame(true,0);Require(PanelRow(p.id).error.empty()&&ShapeValue(p.id,"$actual")==1,"corrected expression retained stale error");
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
 Require(!PanelRow(bad.id).error.empty()&&PanelRow(good.id).error.empty(),"sample error did not remain local to its Mod");
 AdvanceAnimations(.25);Require(ShapeValue(good.id,"$shape")==.5&&reads==1,"bad samples retried I/O or stopped the following Mod on the next frame");
 Install({});panel.open=false;
 std::cout<<"PASS lazy sample failures remain local to one Mod, publish diagnostics and do not retry I/O or interrupt other timelines\n";
}
void PlaybackPublicationChecks(){
 auto animated=Make("PanelPlayback"),plain=Make("PanelIdle");
 ShapeAnimation clip;clip.id="Once";clip.duration=1;clip.loop=false;clip.autoplay=true;
 clip.speedVariable="$speed";clip.tracks["$shape"]={0,1};
 animated.defaults["$speed"]=1;animated.shapeAnimations.emplace(clip.id,clip);
 panel.open=true;Install({animated,plain});
 const auto base=panel.Read();
 lastPanelPlayback=GetTickCount64()-50;
 AdvanceAnimations(.25);
 const auto update=panel.ReadPlayback(base);
 Require(panel.Read()==base&&update&&update->rows.size()==1&&update->rows.count(animated.id),
         "animation sampling rebuilt the base snapshot or copied an idle Mod");
 Require(PanelRow(animated.id).effective.at("$shape")==.25&&PanelRow(animated.id).clips.at(clip.id).time==.25,
         "playback row omitted scalar output or playhead");
 lastPanelPlayback=GetTickCount64();
 AdvanceAnimations(.125);
 Require(panel.ReadPlayback(base)==update&&ShapeValue(animated.id,"$shape")==.375,
         "panel throttle changed game sampling or republished continuous playback");
 AdvanceAnimations(1);
 Require(!PanelRow(animated.id).clips.at(clip.id).playing&&panel.Read()==base,
         "natural stop did not publish immediately");
 Install({plain});
 Require(!panel.ReadPlayback(panel.Read())&&!panel.ReadPlayback(base),
         "old playback update survived graph publication");
 panel.open=false;
}
void AudioClockPublicationChecks(){
 auto mod=Make("PanelAudioClock");
 ShapeAnimation clip;clip.id="Once";clip.duration=1;clip.tracks["$shape"]={0,1};
 mod.shapeAnimations.emplace(clip.id,clip);
 auto program=std::make_shared<EiemControlProgram::Program>();
 program->timelines["TimelineAudioClock"].clips.push_back(clip.id);
 mod.program=program;
 panel.open=true;Install({mod});
 animations.at(mod.id).PlayTimeline(mod,"TimelineAudioClock");
 PublishPanel();
 auto base=panel.Read();
 Require(PanelRow(mod.id).clips.at(clip.id).playing,"audio clock test did not publish playback");
 lastPanelPlayback=GetTickCount64();
 const bool ended=SyncAudioTimeline(animationPackages.front(),"TimelineAudioClock",1.0);
 Require(ended&&animations.at(mod.id).IsIdle(),"terminal audio clock did not end the last timeline");
 PublishPanelPlayback(ended);
 AdvanceAnimations(.01);
 Require(panel.Read()==base&&!PanelRow(mod.id).clips.at(clip.id).playing,
         "terminal audio clock left an idle player marked as playing in Ins");
 Install({});panel.open=false;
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
  DeviceShortcutChecks();
  AnimationChecks();
  ShapePanelVisibilityChecks();
  CompiledAnimationChecks();
  AnimationDefaultReloadChecks();
  AnimationGroupReloadChecks();
  AnimationGroupSwitchChecks();
  SharedTimelineChecks();
  SharedChannelAnimationChecks();
  AnimationSchedulingChecks();
  ProgramChecks();
  UnifiedWriteChecks();
  ExternalControlChecks();
  EffectiveCacheChecks();
  AnimationFailureIsolationChecks();
  PlaybackPublicationChecks();
  AudioClockPublicationChecks();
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
  auto author=[&](const std::string& id){auto text="[Mod]\nformat=2\nid="+id+"\n";EiemEntryPreferences::WriteText(p.root/"mod.ini",text);};author(p.id);
  // Existing untagged [Values] files remain readable.
  EiemEntryPreferences::Write(p.root/"state.ini",{{"$shape",.6},{"$switch",2}});
  auto graph=Graph({p});auto candidate=Prepare(graph,EiemGlobalConfig{});
  Require(candidate.variables.at(p.id).at("$shape")==.6&&candidate.panelSnapshot->values==candidate.variables,"new Mod did not restore disk values in control preparation/UI");
  Install({},true);MergeLive(candidate,Sample);Swap(candidate);
  Require(variables.at(p.id).at("$shape")==.6,"hot addition discarded saved preferences");
  variables.at(p.id).at("$shape")=.9;preferences.Capture(p,variables.at(p.id));
  auto changed=p;changed.controls.at("$shape").maximum=.5;
  auto invalid=Prepare(Graph({changed}),EiemGlobalConfig{});MergeLive(invalid,Sample);
  Require(invalid.variables.at(p.id).at("$shape")==0&&preferences.Preview(p).at("$shape")==.9,"rejected/new-domain candidate changed live preference cache or retained invalid value");
  Require(invalid.variables.at(p.id).at("$switch")==2,"obsolete shape value discarded another valid saved setting");
  auto stagePackage=changed;stagePackage.root=folder/"StagePrefs";
  std::filesystem::create_directory(stagePackage.root);
  auto stageProgram=std::make_shared<EiemControlProgram::Program>();
  stageProgram->stages.try_emplace("StageSaved");
  stagePackage.program=stageProgram;
  EiemEntryPreferences::StageState stage;stage.mode="free";stage.audioVolume=.65;stage.draftSlots[{"StageSaved","ActorSlotLead"}]="squad:1";
  EiemEntryPreferences::WriteFull(stagePackage.root/"state.ini",{{"$shape",.9},{"$switch",2}},stage,p.id);
  EiemEntryPreferences stageStore;const auto stageSaved=stageStore.PreviewFull(stagePackage);
  Require(stageSaved.values.at("$shape")==0&&stageSaved.values.at("$switch")==2&&stageSaved.stage==stage,
          "previous value domain discarded valid sibling values or Stage preferences");
  Install({},true);Install({p},true);
  Require(variables.at(p.id).at("$shape")==.9,"delete/readd lost queued preferences");preferences.Flush(Log,true);
  EiemEntryPreferences local;Require(local.Load(p).at("$shape")==.9,"saved runtime values not readable");
  local.Capture(p,{{"$shape",.7},{"$switch",2}});
  auto reused=p;reused.id="Replacement";author(reused.id);
  auto before=EiemDirectory::Read(p.root/"state.ini");local.Flush(Log,true);
  Require(EiemDirectory::Read(p.root/"state.ini")==before&&local.Preview(p).at("$shape")==.9,
          "old pending owner overwrote replacement author's state or failed to drop stale dirty state");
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
void StageMultiGroupAudioAndDraftChecks() {
  auto parent=std::filesystem::weakly_canonical(std::filesystem::temp_directory_path());
  auto folder=parent/("eff-stage-multi-smoke-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
  Require(std::filesystem::create_directory(folder),"stage multi fixture already exists");
  struct Cleanup {std::filesystem::path folder,parent;~Cleanup(){if(folder.parent_path()==parent)std::filesystem::remove_all(folder);}} cleanup{folder,parent};

  auto p=Make("StageMulti");
  p.root=folder/"StageMulti";
  std::filesystem::create_directory(p.root);
  const std::string modIni="[Mod]\nformat=3\nid=StageMulti\ncontrols=ini\nscript_version=3\n";
  EiemEntryPreferences::WriteText(p.root/"mod.ini",modIni);
  p.defaults={{"$switch",0},{"$shape",0},{"$speed_a",1},{"$speed_b",1}};
  p.controls["$switch"]={u8"开关",0,2};
  p.persistent={"$switch","$shape","$speed_a","$speed_b"};
  ShapeAnimation clipA;clipA.id="DanceA";clipA.label="DanceA";clipA.duration=4.0;clipA.speedVariable="$speed_a";clipA.tracks["$shape"]={0,1};
  ShapeAnimation clipB;clipB.id="DanceB";clipB.label="DanceB";clipB.duration=4.0;clipB.speedVariable="$speed_b";clipB.tracks["$shape"]={1,0};
  p.shapeAnimations.emplace(clipA.id,clipA);
  p.shapeAnimations.emplace(clipB.id,clipB);
  auto prog=std::make_shared<EiemControlProgram::Program>();
  prog->scriptVersion=3;
  EiemControlProgram::Program::ActorSlot lead;lead.id="ActorSlotCenter";lead.defaultSource="squad:0";lead.allowSquad=true;lead.allowGame=true;
  EiemControlProgram::Program::ActorSlot comp;comp.id="ActorSlotLeft";comp.defaultSource="game:chr_0005_chen";comp.allowSquad=true;comp.allowGame=true;
  prog->actorSlots.emplace(lead.id,lead);
  prog->actorSlots.emplace(comp.id,comp);
  EiemControlProgram::Program::Stage stage;
  stage.id="StageMain";stage.mode=EiemControlProgram::Program::Stage::Mode::Free;
  stage.maxGroups=12;stage.slots={"ActorSlotCenter","ActorSlotLeft"};
  prog->stages.emplace(stage.id,stage);
  EiemControlProgram::Program::Timeline tlA;tlA.stage="StageMain";tlA.clips={"DanceA"};tlA.loop=true;
  EiemControlProgram::Program::Timeline tlB;tlB.stage="StageMain";tlB.clips={"DanceB"};tlB.loop=true;
  prog->timelines.emplace("TimelineA",tlA);
  prog->timelines.emplace("TimelineB",tlB);
  p.program=prog;

  Install({p},false);
  panel.open=true;
  using namespace EiemAnim;
  auto findSessionByIndex=[&](uint32_t displayIndex)->AnimSessionId{
    for(const auto& [sid,s]:stageEngine.sessions){
      if(s.package==p.id&&s.stage&&s.stage->displayIndex==displayIndex)return sid;
    }
    return {};
  };
  // 1. Pre-select draft cast before creating Session #1 -> persisted to state.ini under draft.!
  QueuePayload(Action::StageDraftSlotAssign,CmdStageDraftAssign{{p.id,"StageMain","ActorSlotCenter"},"game:chr_0017_yvonne"},p.id);
  QueuePayload(Action::StageDraftSlotAssign,CmdStageDraftAssign{{p.id,"StageMain","ActorSlotLeft"},"game:chr_0026_lastrite"},p.id);
  Frame();
  QueuePayload(Action::StageSessionCreate,CmdStageSessionCreate{{p.id,"StageMain"},"TimelineA",false},p.id);
  Frame();
  const auto s1=findSessionByIndex(1);
  Require(bool(s1)&&stageEngine.sessions.size()==1,
          "Free-mode Session #1 creation failed");
  Require(!stageEngine.sessions.at(s1).stage->pendingPlacement&&
          stageEngine.global.gizmoTarget==std::optional<AnimSessionId>{s1}&&
          !stageEngine.sessions.at(s1).clock.paused,
          "Free-mode Session #1 creation did not start live playback with 3D gizmo active");
  QueuePayload(Action::StagePlacementConfirm,CmdStageSessionToggle{s1,true},p.id);
  Frame();
  Require(!stageEngine.global.gizmoTarget.has_value()&&
          !stageEngine.sessions.at(s1).clock.paused,
          "StagePlacementConfirm did not close gizmo while keeping playback running");
  preferences.Flush(Log,true);
  {
    EiemEntryPreferences diskCheck;
    const auto saved=diskCheck.PreviewFull(p);
    Require(saved.stage.draftSlots.at({"StageMain","ActorSlotCenter"})=="game:chr_0017_yvonne"&&
            saved.stage.draftSlots.at({"StageMain","ActorSlotLeft"})=="game:chr_0026_lastrite",
            "Session #1 pre-selected initial cast was not persisted on creation");
  }
  // 2. Editing a numeric persistent variable via RuntimeControls::Capture MUST NOT wipe [Stage]!
  Queue(Action::Value,p.id,"$switch",1.0);
  Frame();
  preferences.Flush(Log,true);
  {
    EiemEntryPreferences diskCheck;
    const auto saved=diskCheck.PreviewFull(p);
    Require(std::fabs(saved.values.at("$switch")-1.0)<1e-6&&
            saved.stage.draftSlots.at({"StageMain","ActorSlotCenter"})=="game:chr_0017_yvonne",
            "saving numeric persistent variable wiped [Stage] preferences");
  }
  // 3. Pre-select draft cast for Session #2 (same timeline A) BEFORE creating: no live mutation until create!
  QueuePayload(Action::StageDraftSlotAssign,CmdStageDraftAssign{{p.id,"StageMain","ActorSlotCenter"},"game:chr_0013_aglina"},p.id);
  QueuePayload(Action::StageDraftSlotAssign,CmdStageDraftAssign{{p.id,"StageMain","ActorSlotLeft"},"game:chr_0005_chen"},p.id);
  Frame();
  Require(stageEngine.sessions.size()==1,
          "pre-selecting draft cast spawned an extra session prematurely");
  Require(stageEngine.sessions.at(s1).stage->slots.at("ActorSlotCenter").source=="game:chr_0017_yvonne",
          "pre-selecting draft cast mutated Session #1");
  QueuePayload(Action::StageSessionCreate,CmdStageSessionCreate{{p.id,"StageMain"},"TimelineA",false},p.id);
  Frame();
  const auto s2=findSessionByIndex(2);
  Require(bool(s2)&&stageEngine.sessions.size()==2,"Session #2 was not created");
  Require(!stageEngine.sessions.at(s2).stage->pendingPlacement&&
          stageEngine.global.gizmoTarget==std::optional<AnimSessionId>{s2},
          "Free-mode Session #2 did not auto-enable 3D gizmo while playing");
  // Exiting Gizmo (StageFreeMoveToggle=0) confirms placement cleanly!
  QueuePayload(Action::StageFreeMoveToggle,CmdStageSessionToggle{s2,false},p.id);
  Frame();
  Require(!stageEngine.global.gizmoTarget.has_value(),
          "StageFreeMoveToggle=0 did not close gizmo on Session #2");
  Require(stageEngine.sessions.at(s2).stage->slots.at("ActorSlotCenter").source=="game:chr_0013_aglina"&&
          stageEngine.sessions.at(s2).stage->slots.at("ActorSlotLeft").source=="game:chr_0005_chen",
          "Session #2 did not consume pre-selected draft cast verbatim");
  const auto nextDraftIt=stageEngine.draft.slots.find({p.id,"StageMain","ActorSlotCenter"});
  Require(nextDraftIt!=stageEngine.draft.slots.end()&&nextDraftIt->second.source=="game:chr_0013_aglina",
          "user-edited draft cast was not remembered after creating a playback group");
  // Verify edited draft cast persists cleanly to state.ini and reloads!
  {
    preferences.Flush(Log,true);
    const auto reloaded=EiemEntryPreferences::ReadFull(p.root/"state.ini",p.id);
    Require(reloaded.stage.draftSlots.count({"StageMain","ActorSlotCenter"})&&
            reloaded.stage.draftSlots.at({"StageMain","ActorSlotCenter"})=="game:chr_0013_aglina",
            "edited draft cast was not persisted to state.ini");
  }
  // Explicit user click on Refresh Cast (forceRefill=true) rotates to next distinct actor.
  QueuePayload(Action::StageDraftAutoFill,CmdStageDraftAutoFill{{p.id,"StageMain"},true},p.id);Frame();
  const auto refreshedDraftIt=stageEngine.draft.slots.find({p.id,"StageMain","ActorSlotCenter"});
  Require(refreshedDraftIt==stageEngine.draft.slots.end()||refreshedDraftIt->second.source!="game:chr_0013_aglina",
          "explicit StageDraftAutoFill(force=1) did not rotate cast");
  // Same-timeline Session #2 defaults muted to prevent echo, while Session #1 stays audible.
  Require(stageEngine.sessions.at(s1).audioEnabled&&!stageEngine.sessions.at(s2).audioEnabled,
          "same-timeline Session #2 did not default to muted while Session #1 stayed audible");
  // 4. Create Session #3 with DIFFERENT timeline B -> defaults unmuted!
  QueuePayload(Action::StageSessionCreate,CmdStageSessionCreate{{p.id,"StageMain"},"TimelineB",false},p.id);
  Frame();
  const auto s3=findSessionByIndex(3);
  Require(bool(s3)&&stageEngine.sessions.at(s3).audioEnabled,
          "different-timeline Session #3 did not default to audible");
  // Toggle per-session audio & volume independently on s2 and verify snapshot carries both!
  QueuePayload(Action::StageSessionAudioToggle,CmdStageSessionToggle{s2,true},p.id);
  QueuePayload(Action::StageSessionAudioVolume,CmdStageSessionVolume{s2,0.45},p.id);
  QueuePayload(Action::StageSessionAudioVolume,CmdStageSessionVolume{s1,1.35},p.id);
  Frame();
  const auto snap=panel.Read();
  Require(stageEngine.sessions.at(s2).audioEnabled&&
          std::fabs(stageEngine.sessions.at(s2).audioVolume-0.45)<1e-4&&
          std::fabs(stageEngine.sessions.at(s1).audioVolume-1.35)<1e-4&&
          snap->stageSessions.at(s2).audioEnabled&&
          std::fabs(snap->stageSessions.at(s2).audioVolume-0.45)<1e-4,
          "per-session independent audio toggle/volume mismatch");
  // 5. Create up to 12 concurrent sessions, verify 13th is capped by INI max_groups=12!
  for(int i=0;i<11;++i){
    QueuePayload(Action::StageSessionCreate,CmdStageSessionCreate{{p.id,"StageMain"},"TimelineB",false},p.id);
    Frame();
  }
  Require(stageEngine.CountSessionsForStage(p.id,"StageMain")==12,
          "max_groups=12 did not allow 12 concurrent sessions or failed to cap at 12");
  // 6. Verify max_groups=0 (unlimited in DLL) allows > 12 sessions (15 concurrent)!
  prog->stages.at("StageMain").maxGroups=0;
  Install({p},true);
  for(int i=0;i<3;++i){
    QueuePayload(Action::StageSessionCreate,CmdStageSessionCreate{{p.id,"StageMain"},"TimelineB",false},p.id);
    Frame();
  }
  Require(stageEngine.CountSessionsForStage(p.id,"StageMain")==15,
          "max_groups=0 unlimited stage failed to create 15 concurrent sessions");
  // 7. Verify UTF-8 BOM state.ini reads cleanly and AnimationStop cleans TimelineB sessions without zombies!
  {
    const auto stateFile=p.root/"state.ini";
    const auto orig=EiemDirectory::Read(stateFile);
    std::string withBom("\xEF\xBB\xBF",3);
    withBom.append(orig.begin(),orig.end());
    EiemEntryPreferences::WriteText(stateFile,withBom);
    const auto parsed=EiemEntryPreferences::ReadFull(stateFile,p.id,true);
    Require(!parsed.stage.draftSlots.empty()&&parsed.stage.mode==std::string("free"),
            "UTF-8 BOM state.ini failed to parse cleanly");
  }
  Queue(Action::AnimationStop,p.id,"TimelineB");
  Frame();
  Require(stageEngine.CountSessionsForStage(p.id,"StageMain")==2&&
          stageEngine.FindSession(s1)!=nullptr&&stageEngine.FindSession(s2)!=nullptr&&
          stageEngine.FindSession(s3)==nullptr,
          "AnimationStop on TimelineB left zombie TimelineB sessions or disturbed unrelated TimelineA sessions");
  // Add a TimelineB session alongside TimelineA, then stop StageMain and ensure ALL sessions clear.
  QueuePayload(Action::StageSessionCreate,CmdStageSessionCreate{{p.id,"StageMain"},"TimelineB",false},p.id);Frame();
  Require(stageEngine.CountSessionsForStage(p.id,"StageMain")==3,"setup sessions for stage stop");
  Queue(Action::AnimationStop,p.id,"StageMain");Frame();
  Require(stageEngine.sessions.empty(),
          "AnimationStop on StageMain left zombie stageEngine sessions");
  // 8. Verify Replace-Mode per-session FollowMainActor isolation:
  //    Switching the top mode selector to Free Mode for the NEXT group must NOT turn off
  //    FollowMainActorForSession on an already-running Replace Mode session!
  QueuePayload(Action::StageModeSet,CmdStageModeSet{StageMode::Replace},p.id,"StageMain",0.0);Frame();
  QueuePayload(Action::StageSessionCreate,CmdStageSessionCreate{{p.id,"StageMain"},"TimelineA",false},p.id);Frame();
  Require(stageEngine.sessions.size()==1,"Replace-mode session did not start");
  const auto repSid=stageEngine.sessions.begin()->first;
  Require(stageEngine.sessions.at(repSid).stage->mode==StageMode::Replace&&
          FollowMainActorForSession(stageEngine.sessions.at(repSid)),
          "Replace-mode session did not default to FollowMainActor=true");
  QueuePayload(Action::StageModeSet,CmdStageModeSet{StageMode::Free},p.id,"StageMain",1.0);Frame();
  Require(!StageIsReplaceMode(p.id)&&
          stageEngine.sessions.at(repSid).stage->mode==StageMode::Replace&&
          FollowMainActorForSession(stageEngine.sessions.at(repSid)),
          "switching top mode selector to Free Mode broke FollowMainActor on running Replace session");
  QueuePayload(Action::StageSessionCreate,CmdStageSessionCreate{{p.id,"StageMain"},"TimelineB",false},p.id);Frame();
  AnimSessionId freeSid{};
  for(const auto& [sid,_s]:stageEngine.sessions)if(sid!=repSid)freeSid=sid;
  Require(bool(freeSid)&&
          stageEngine.sessions.at(freeSid).stage->mode==StageMode::Free&&
          !FollowMainActorForSession(stageEngine.sessions.at(freeSid))&&
          FollowMainActorForSession(stageEngine.sessions.at(repSid)),
          "Free-mode and Replace-mode session follow isolation failed");
  Queue(Action::StageFollowToggle,p.id,{},0.0);Frame();
  Require(!FollowMainActorForSession(stageEngine.sessions.at(repSid)),
          "StageFollowToggle=0 was ignored while top mode selector was set to Free Mode");
  Queue(Action::StageFollowToggle,p.id,{},1.0);Frame();
  Require(FollowMainActorForSession(stageEngine.sessions.at(repSid)),
          "StageFollowToggle=1 did not restore FollowMainActor on running Replace session");
  Queue(Action::AnimationStop,p.id,"StageMain");Frame();
  // 8b. Verify Action::AppearanceAllCharacters dispatches disableAll=true (value=0) and false (value=1)!
  {
    std::vector<bool> calls;
    auto prevCb=panel.requestAllCharactersAppearance;
    panel.requestAllCharactersAppearance=[&](bool disableAll){calls.push_back(disableAll);return true;};
    Queue(Action::AppearanceAllCharacters,{},{},0.0);
    Queue(Action::AppearanceAllCharacters,{},{},1.0);
    Frame();
    panel.requestAllCharactersAppearance=std::move(prevCb);
    Require(calls.size()==2&&calls[0]==true&&calls[1]==false,
            "Action::AppearanceAllCharacters did not dispatch disableAll=true/false");
  }
  // 8c. Verify dynamic dual-mode GlobalBonePose idle gate:
  //     When $rig_global_always=0 and $rig_custom_anim_only=1, anyGlobalBonePoseRunsOutsideCustomAnim MUST be false;
  //     toggling $rig_global_always=1 MUST immediately flip it true, and toggling back to 0 MUST flip it false!
  {
    const auto dualIni=std::filesystem::path("examples/EFF-Functions/Skirt-Auxiliary/mod.ini");
    if(std::filesystem::is_regular_file(dualIni)){
      auto sections=ParseIni(EiemDirectory::Read(dualIni));
      Package skirtPkg;
      skirtPkg.id="EFF_Skirt_Auxiliary";
      skirtPkg.root=dualIni.parent_path();
      auto skirtProg=EiemControlProgram::Declare(sections,skirtPkg.defaults,skirtPkg.persistent);
      EiemControlProgram::Compile(*skirtProg,sections,skirtPkg.defaults,{});
      skirtPkg.program=skirtProg;
      Install({skirtPkg},true);
      Require(!anyGlobalBonePoseRunsOutsideCustomAnim,
              "Skirt-Auxiliary default ($rig_global_always=0) failed 2ns idle gate");
      Queue(Action::Value,skirtPkg.id,"$rig_global_always",1.0);
      Frame();
      Require(anyGlobalBonePoseRunsOutsideCustomAnim&&CharacterHasNonCustomGlobalBonePose("endminf"),
              "toggling $rig_global_always=1 did not enable global anti-clipping mode");
      Queue(Action::Value,skirtPkg.id,"$rig_global_always",0.0);
      Frame();
      Require(!anyGlobalBonePoseRunsOutsideCustomAnim,
              "toggling $rig_global_always=0 did not return to 2ns zero-overhead idle skip");
      Queue(Action::Value,skirtPkg.id,"$rig_authored_phys_always",1.0);
      Frame();
      Require(anyGlobalBonePoseRunsOutsideCustomAnim,
              "toggling $rig_authored_phys_always=1 did not enable authored-physics non-custom mode");
      Queue(Action::Value,skirtPkg.id,"$rig_authored_phys_always",0.0);
      Frame();
      Require(!anyGlobalBonePoseRunsOutsideCustomAnim,
              "toggling $rig_authored_phys_always=0 did not restore 2ns idle skip");
    }
  }
  // 9. Verify Route B pure sub-model [ActorPrefab] (static parts without skeleton) + cross-Mod
  //    scope=global author:<PrefabId> resolution & parent_slot parenting + stale game: rejection.
  {
    auto compileV3=[&](const std::string& id,const std::string& body){
      const std::string src="[Mod]\nformat=3\nid="+id+"\ntype=logic\ncontrols=ini\nscript_version=3\n"+body;
      auto ini=EiemDirectory::ParseIni(Bytes(src.begin(),src.end()));
      auto state=EiemAuthorControlsIni::Read(ini,
        [](const auto&){EiemAuthorControlsIni::Samples s;s.scalar={{0,1}};return s;},
        [](const auto&){return EiemAuthorResourceMetadata::Effect{};});
      Package pkg;pkg.id=id;pkg.root=std::filesystem::temp_directory_path()/"eff-panel-fixture"/id;
      EiemAuthorControlMetadata::Apply(state,pkg);
      return pkg;
    };
    auto propPkg=compileV3("GlobalPropProvider",
      "[MeshPropBed]\npath=meshes/bed.effres\n"
      "[PartPropBed]\nmesh=MeshPropBed\n"
      "[ActorPrefabPropBed]\nscope=global\nlabel=Bed SubModel\nparts=PartPropBed\n");
    auto consumerPkg=compileV3("PropConsumerStage",
      "[Constants]\npersist $pose_speed=1\n"
      "[ParameterDummy]\nvariable=$dummy\ndefault=0\n"
      "[ResourceSamplesPose]\ntype=animation-samples\npath=pose.effanim\n"
      "[AnimationPose]\nsamples=ResourceSamplesPose\nduration=1\nspeed_variable=$pose_speed\nspeed=1\nloop=true\nautoplay=false\ntrack.0=$dummy\n"
      "[ActorSlotLead]\nrole=actor\ndefault=squad:0\n"
      "[ActorSlotBed]\nrole=prop\ndefault=author:ActorPrefabPropBed\nparent_slot=ActorSlotLead\nallow_squad=false\nallow_game=false\n"
      "[StageWithBed]\nmode=replace\nslots=ActorSlotLead, ActorSlotBed\n"
      "[TimelineWithBed]\nstage=StageWithBed\nslot.ActorSlotLead=Pose\n");
    Require(propPkg.program->actorPrefabs.count("ActorPrefabPropBed")==1&&
            propPkg.program->actorPrefabs.at("ActorPrefabPropBed").skeleton.empty()&&
            propPkg.program->actorPrefabs.at("ActorPrefabPropBed").parts.size()==1,
            "static parts-only ActorPrefab did not compile without skeleton");
    Require(consumerPkg.program->externalActorPrefabs.count("ActorPrefabPropBed")==1&&
            consumerPkg.program->actorSlots.at("ActorSlotBed").parentSlot=="ActorSlotLead",
            "cross-Mod author:ActorPrefab reference or parent_slot was not recorded");
    std::vector<Package> bundle{propPkg,consumerPkg};
    ResolveGlobalStageTemplates(bundle);
    const auto& resolvedConsumer=*bundle[1].program;
    Require(resolvedConsumer.actorPrefabs.count("ActorPrefabPropBed")==1&&
            resolvedConsumer.actorPrefabs.at("ActorPrefabPropBed").sourcePackage=="GlobalPropProvider",
            "ResolveGlobalStageTemplates did not inject global ActorPrefab with sourcePackage");
    const auto& bedSlot=resolvedConsumer.actorSlots.at("ActorSlotBed");
    std::string norm;
    Require(IsValidStageSlotSource(bedSlot,"author:ActorPrefabPropBed",norm)&&norm=="author:ActorPrefabPropBed",
            "IsValidStageSlotSource rejected default author:ActorPrefab source");
    Require(IsValidStageSlotSource(bedSlot,"author:PropBed",norm)&&norm=="author:ActorPrefabPropBed",
            "IsValidStageSlotSource did not normalize short author: ref to defaultSource");
    Require(!IsValidStageSlotSource(bedSlot,"game:prop_invitingbed",norm),
            "IsValidStageSlotSource accepted stale game: source when allow_game=false");
  }
  panel.open=false;
  Install({},true);
  std::cout<<"PASS multi-group stage: Group-0-only persistence without wipe, pre-create draft cast, per-group independent audio, 12-group INI cap, unlimited DLL mode, UTF-8 BOM state.ini, clean AnimationStop, Replace-mode per-group follow isolation & global parts-only ActorPrefab resolution\n";
}
void KeySettingsChecks(){
  auto folder=std::filesystem::current_path()/"bin"/("control-key-settings-smoke-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
  Require(std::filesystem::create_directory(folder),"key settings fixture already exists");
  struct Cleanup {std::filesystem::path folder;~Cleanup(){std::filesystem::remove_all(folder);}}cleanup{folder};
  auto p=Make("Keys");p.root=folder;const std::string original="\xEF\xBB\xBF; author comment\r\n[Mod]\r\nformat=3\r\nid=Keys\r\n\r\n[Constants]\r\npersist $outfit=0\r\n";
  EiemEntryPreferences::WriteText(folder/"mod.ini",original);
  const std::string compiled="unchanged compiled resource bytes";EiemEntryPreferences::WriteText(folder/"compiled.bin",compiled);
  EiemEntryPreferences prefs;
  EiemModKeySettings saves(&prefs);Require(saves.Preview(p),"old INI default did not enable keys");saves.Capture(p,false);
  Require(!saves.Preview(p),"pending checkbox lost before disk flush");prefs.Flush(Log,true);
  // Runtime UI toggle must NEVER mutate author mod.ini; it persists in state.ini [Settings] instead.
  auto bytes=EiemDirectory::Read(folder/"mod.ini");
  Require(std::string(bytes.begin(),bytes.end())==original,"runtime UI toggle mutated read-only author mod.ini");
  Require(std::filesystem::exists(folder/"state.ini"),"runtime UI toggle did not persist to state.ini");
  EiemEntryPreferences freshPrefs;
  EiemModKeySettings freshSaves(&freshPrefs);
  Require(!freshSaves.Preview(p),"state.ini [Settings] key_switch_enabled=0 did not persist across restart");
  // Verify pure offline Rewrite() helper still preserves BOM/comments/CRLF.
  auto off=EiemModKeySettings::Rewrite(bytes,p.id,false);
  Require(off==std::string(original).insert(original.find("[Mod]\r\n")+7,"key_switch_enabled=0\r\n"),"offline Rewrite altered comments/line endings or other declarations");
  auto on=EiemModKeySettings::Rewrite(Bytes(off.begin(),off.end()),p.id,true);Require(on==std::regex_replace(off,std::regex("key_switch_enabled=0"),"key_switch_enabled=1"),"offline Rewrite enable changed more than the INI flag");
  Require(EiemDirectory::Read(folder/"compiled.bin")==Bytes(compiled.begin(),compiled.end()),"key checkbox rewrote compiled resources");
  p.keySwitchEnabled=false;
  EiemEntryPreferences cleanPrefs;EiemModKeySettings cleanSaves(&cleanPrefs);
  std::filesystem::remove(folder/"state.ini");
  Require(!cleanSaves.Preview(p),"INI disable not restored without cached UI state");
  auto prepared=Prepare(Graph({p}),EiemGlobalConfig{});
  Require(!prepared.keySwitchEnabled.at(p.id),"prepared controls did not respect mod.ini key_switch_enabled=0");
  saves.Capture(p,true);std::filesystem::remove(folder/"mod.ini");prefs.Flush(Log,true);Require(!std::filesystem::exists(folder/"mod.ini"),"UI save recreated a removed Mod INI");
  bool rejected=false;try{EiemDirectory::KeySwitchEnabled("2");}catch(const std::exception&){rejected=true;}Require(rejected,"invalid INI key flag accepted");
  Require(EiemDirectory::KeySwitchEnabled("TRUE")&&!EiemDirectory::KeySwitchEnabled("0"),"INI key boolean parsing differs");
  std::cout<<"PASS per-Mod checkbox state.ini [Settings] persistence (mod.ini strictly read-only), offline Rewrite BOM/CRLF preservation, restart defaults, no resource rewrite, removed Mod save refusal\n";
}
void GameUiChecks(){
  ImGui::CreateContext();
  struct Context {~Context(){ImGui::DestroyContext();}} context;
  auto& io=ImGui::GetIO();io.IniFilename=nullptr;
  unsigned char* pixels;int width,height;io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
  for(bool english:{false,true}){
    EiemControlPanel::Store isolated;
    EiemControlPanel::Window window(isolated);
    auto& channel=isolated.gameUi;
    auto data=std::make_shared<EiemGameUi::Report>();
    data->ready=true;
    data->uidFound=data->uidMasked=1;
    data->layers={{11,"HUD / Status",3,false,false,false},{12,"Menu / Status",1,false,false,false}};
    channel.Publish(data);
    io.DisplaySize={english?980.f:520.f,600.f};
    auto draw=[&]{
      ImGui::NewFrame();
      window.TestDrawGameUi(english);
      ImGui::Render();
      Require(ImGui::GetDrawData()->TotalVtxCount>0,"empty game UI frame");
    };
    draw();draw();
    auto click=[&](const std::string& name,const std::string& part="game-ui"){
      auto r=window.TestRect(Action::BrowseCharacter,part,name);
      Require(r.left>=0&&r.top>=0&&r.right<=io.DisplaySize.x&&r.bottom<=io.DisplaySize.y&&r.right>r.left,"game UI control out of frame");
      io.AddMousePosEvent((r.left+r.right)*.5f,(r.top+r.bottom)*.5f);
      draw();io.AddMouseButtonEvent(0,true);draw();io.AddMouseButtonEvent(0,false);draw();draw();
    };
    click("");
    Require(channel.inspecting&&channel.Read().hideUid&&!channel.Read().hideAll,"game UI default");
    click("12","game-ui-layer");
    Require(channel.Read().layers==std::set<uint64_t>{12},"game UI duplicate labels not isolated");
    click("all");Require(channel.Read().hideAll,"game UI hide all");
    click("all");Require(!channel.Read().hideAll&&channel.Read().layers.count(12),"game UI lost layer selection");
    click("all");click("restore");
    Require(!channel.Read().hideAll&&channel.Read().layers.empty()&&channel.Read().hideUid,"game UI restored UID by mistake");
    click("uid");Require(!channel.Read().hideUid,"game UI UID toggle");
    auto serial=channel.revision.load();
    click("refresh");Require(channel.revision.load()>serial,"game UI refresh request");
    click("");Require(!channel.inspecting,"game UI back");
    auto gpuDraw=[&]{ImGui::NewFrame();window.TestDrawGpuProbe();ImGui::Render();};
    gpuDraw();gpuDraw();
    auto gpuButton=window.TestRect(Action::BrowseCharacter,"gpu-probe","run");
    Require(gpuButton.left>=0&&gpuButton.right<=io.DisplaySize.x,"GPU probe button clipped");
    io.AddMousePosEvent((gpuButton.left+gpuButton.right)*.5f,(gpuButton.top+gpuButton.bottom)*.5f);
    gpuDraw();io.AddMouseButtonEvent(0,true);gpuDraw();io.AddMouseButtonEvent(0,false);gpuDraw();gpuDraw();
    Require(isolated.gpuProbe.state==EiemGpuProbe::State::Queued&&!isolated.gpuProbe.Request(),"GPU probe request");
    isolated.gpuProbe.backend=english?2:21;
    for(auto status:{EiemGpuProbe::State::Waiting,EiemGpuProbe::State::Passed,EiemGpuProbe::State::Mismatch,
                     EiemGpuProbe::State::Quarantined,EiemGpuProbe::State::Unsupported,EiemGpuProbe::State::Failed}){
      isolated.gpuProbe.state=status;gpuDraw();
      Require(!isolated.gpuProbe.Request(),"GPU probe once per process");
    }
    std::cout<<"PASS GPU probe request and results "<<(english?"EN":"ZH")<<"\n";
    std::cout<<"PASS game UI interactive widgets "<<(english?"EN":"ZH")<<", no Mod graph, UID, per-layer, all, restore, refresh and back\n";
  }
}
void ForceLodChecks(){
  // Exercise the real Stage ownership query, including a secondary instance.
  {
    int avatar=0,crowd=0,other=0;
    auto pinned=[](void* ptr){
      UnityApi::Ref ref;
      ref.handle=std::make_shared<uint32_t>(1);
      ref.pinned=ptr;
      return ref;
    };
    EiemAnim::StageSlotKey key{};
    key.slotId="lod-ownership-test";
    auto& primary=RuntimeStage::slots[key];
    primary.npcLodAvatar=pinned(&avatar);
    auto& mirror=primary.mirrorInstances[&crowd];
    mirror=std::make_unique<RuntimeStage::SlotInstance>();
    mirror->npcLodCrowd=pinned(&crowd);
    Require(RuntimeStage::OwnsNpcLod(&avatar)&&RuntimeStage::OwnsNpcLod(&crowd)&&
            !RuntimeStage::OwnsNpcLod(&other),"Stage LOD ownership did not cover primary and mirror");
    RuntimeStage::slots.erase(key);
    Require(!RuntimeStage::OwnsNpcLod(&avatar)&&!RuntimeStage::OwnsNpcLod(&crowd),
            "removed Stage actor still owns LOD");
    std::cout<<"PASS Stage primary and mirrored NPC LOD ownership\n";
  }
  // 1. Global config parsing for [Graphics] force_lod0 / force_lod0_cloth_face
  {
    std::istringstream in(
        "[Hotkeys]\nreload=F10\ngui=INSERT\ntoggle_mods=F11\n"
        "[Graphics]\nforce_lod0=character\nforce_lod0_cloth_face=false\n");
    EiemGlobalConfig cfg{};std::string err;
    Require(EiemParseGlobalConfig(in,&cfg,err),"eff.ini force_lod0 parse failed: "+err);
    Require(cfg.forceLodMode==EiemForceLod::Mode::Character&&!cfg.forceLodClothFace,
            "eff.ini force_lod0 values mismatch");
  }
  {
    std::istringstream bad(
        "[Hotkeys]\nreload=F10\ngui=INSERT\ntoggle_mods=F11\n"
        "[Graphics]\nforce_lod0=turbo\n");
    EiemGlobalConfig cfg{};std::string err;
    Require(!EiemParseGlobalConfig(bad,&cfg,err),"invalid force_lod0 mode should be rejected");
  }
  using Mode=EiemForceLod::Mode;
  struct Context {
    Context(){ImGui::CreateContext();ImGui::GetIO().IniFilename=nullptr;}
    ~Context(){ImGui::DestroyContext();}
  };
  // Partial eff_gui.ini overrides must work regardless of startup ordering.
  for(bool configFirst:{false,true}){
    Context context;
    EiemControlPanel::Store isolated;
    EiemControlPanel::Window window(isolated);
    window.TestRegisterInsSettings();
    auto& channel=isolated.forceLod;
    if(configFirst)channel.SeedFromConfig({Mode::Character,true});
    ImGui::LoadIniSettingsFromMemory("[EFF][Ins]\nForceLodClothFace=0\n\n");
    if(!configFirst)channel.SeedFromConfig({Mode::Character,true});
    Require(channel.Read()==EiemForceLod::Options{Mode::Character,false},"partial LOD preference on startup");
    channel.SeedFromConfig({Mode::All,true});
    Require(channel.Read()==EiemForceLod::Options{Mode::All,false},"cloth preference pinned mode on reload");
    const std::string saved=ImGui::SaveIniSettingsToMemory();
    Require(saved.find("ForceLodMode=")==std::string::npos&&saved.find("ForceLodClothFace=0")!=std::string::npos,
            "partial LOD preferences captured config-only mode");
  }
  // 2. Interactive Ins Settings widgets (ZH & EN, no Mod graph required)
  for(bool english:{false,true}){
    Context context;
    auto& io=ImGui::GetIO();
    unsigned char* pixels;int width,height;io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
    EiemControlPanel::Store isolated;
    EiemControlPanel::Window window(isolated);
    window.TestRegisterInsSettings();
    auto& channel=isolated.forceLod;
    auto st=std::make_shared<EiemForceLod::Status>();
    st->ready=true;st->hooksArmed=12;
    channel.Publish(st);
    io.DisplaySize={980.f,820.f};
    auto draw=[&]{
      ImGui::NewFrame();
      window.TestDrawGameUi(english);
      ImGui::Render();
      Require(ImGui::GetDrawData()->TotalVtxCount>0,"empty settings force-lod frame");
    };
    draw();draw();
    auto click=[&](const std::string& part,const std::string& name=""){
      auto r=window.TestRect(Action::BrowseCharacter,part,name);
      Require(r.left>=0&&r.top>=0&&r.right<=io.DisplaySize.x&&r.bottom<=io.DisplaySize.y&&r.right>r.left,
              "force-lod control out of frame: "+part+"/"+name);
      const float cx=(name=="force-lod-cloth")?(r.left+10.f):(r.left+r.right)*.5f;
      io.AddMousePosEvent(cx,(r.top+r.bottom)*.5f);
      draw();io.AddMouseButtonEvent(0,true);draw();io.AddMouseButtonEvent(0,false);draw();draw();
    };
    click("settings");
    Require(channel.Read().mode==EiemForceLod::Mode::Off&&channel.Read().keepFarClothFace,"force-lod default");
    click("settings","force-lod-char");
    Require(channel.Read().mode==EiemForceLod::Mode::Character&&channel.HasUiOverride(),"force-lod character pill");
    const std::string saved=ImGui::SaveIniSettingsToMemory();
    Require(saved.find("ForceLodMode=1")!=std::string::npos&&saved.find("ForceLodClothFace=")==std::string::npos,
            "changing LOD mode persisted an unrelated cloth setting");
    channel.SeedFromConfig({Mode::Off,false});
    Require(channel.Read()==EiemForceLod::Options{Mode::Character,false},"mode preference pinned cloth on reload");
    channel.SeedFromConfig({Mode::Off,true});
    click("settings","force-lod-all");
    Require(channel.Read().mode==EiemForceLod::Mode::All,"force-lod all pill");
    click("settings","force-lod-cloth");
    Require(!channel.Read().keepFarClothFace,"force-lod cloth/face checkbox off");
    click("settings","force-lod-off");
    Require(channel.Read().mode==EiemForceLod::Mode::Off,"force-lod off pill");
    channel.SeedFromConfig({Mode::All,true});
    Require(channel.Read()==EiemForceLod::Options{Mode::Off,false},"explicit settings lost during config reload");
    io.DisplaySize={980.f,1100.f};
    draw();draw();
    click("gpu-probe","run");
    Require(isolated.gpuProbe.state==EiemGpuProbe::State::Queued&&channel.Read()==EiemForceLod::Options{Mode::Off,false},
            "GPU probe and LOD controls collided");
    Require(channel.BeginTest(), "failed to lock LOD controls");
    click("settings","force-lod-char");
    click("settings","force-lod-cloth");
    Require(channel.Read()==EiemForceLod::Options{Mode::Off,false},"LOD settings changed during A/B");
    channel.EndTest();
    auto stats=std::make_shared<EiemPerf::PerfSnapshot>();
    stats->lodReady=true;stats->lodMode=1;stats->lodClothFace=true;
    stats->sampleLevel=EiemPerf::SampleLevel::Detailed;
    isolated.PublishPerf(stats);
    click("perf");
    const auto r=window.TestRect(Action::PerfAbStart,"perf");
    Require(r.right>r.left && r.bottom>r.top && r.bottom<=io.DisplaySize.y,"F11 comparison button absent");
    io.AddMousePosEvent((r.left+r.right)*.5f,(r.top+r.bottom)*.5f);
    draw();io.AddMouseButtonEvent(0,true);draw();io.AddMouseButtonEvent(0,false);draw();draw();
    auto actions=isolated.Drain();
    Require(std::count_if(actions.begin(),actions.end(),[](const auto& item){
      return item.action==Action::PerfAbStart;
    })==1 && channel.Read()==EiemForceLod::Options{Mode::Off,false},
            "F11 comparison did not issue one command or changed LOD settings");
    std::cout<<"PASS force-lod settings widgets "<<(english?"EN":"ZH")<<", partial preferences, GPU coexistence\n";
  }
}
void ShortcutVisibilityChecks(){
  // No weather/dissolve fixtures: this verifies physical dispatch, not transitions.
  auto make=[](const std::string& id){
    auto p=Make(id);
    p.parts["PartOutfit"].mesh="MeshOutfit";
    p.defaults["$speed"]=1;
    ShapeAnimation clip;clip.id="Pose";clip.duration=1;clip.speedVariable="$speed";clip.key={VK_F8,0};
    p.shapeAnimations.emplace(clip.id,clip);
    const std::string ini=R"ini([Mod]
controls=ini
script_version=2
[RulePress]
on=key.press(F7)
do=$switch = 2
[RuleRelease]
on=key.release(F6)
do=$shape = 0.75
)ini";
    auto sections=ParseIni(Bytes(ini.begin(),ini.end()));
    auto program=EiemControlProgram::Declare(sections,p.defaults,p.persistent);
    EiemControlProgram::Compile(*program,sections,p.defaults,{"Pose"});
    p.program=std::move(program);
    return p;
  };
  auto visible=make("Screen"),hidden=make("Background");
  auto global=Make("Standalone");global.targetIndex.clear();
  auto anchor=Make("Anchor");anchor.parts["PartAnchor"].gameSkeleton="Rig";
  physical=0;panel.open=false;panel.modsHidden=false;Install({visible,hidden,global,anchor});
  auto key=[](UINT vk){physical=vk;Frame(true,.1);physical=0;Frame(true,.1);};
  shortcutModelRendered=nullptr;
  key(VK_NUMPAD1);
  Require(variables.at(visible.id).at("$switch")==0&&variables.at(global.id).at("$switch")==1&&
          variables.at(anchor.id).at("$switch")==1,"missing view provider or global shortcut handling");
  shortcutModelRendered=[](const std::string& id){return id=="Screen";};
  key(VK_NUMPAD1);
  Require(variables.at(visible.id).at("$switch")==1&&variables.at(hidden.id).at("$switch")==0,
          "cycle changed a background Mod");
  key(VK_F7);key(VK_F6);key(VK_F8);
  Require(variables.at(visible.id).at("$switch")==2&&variables.at(hidden.id).at("$switch")==0&&
          variables.at(visible.id).at("$shape")==.75&&variables.at(hidden.id).at("$shape")==0,
          "script press/release did not respect current visibility");
  Require(animations.at(visible.id).clips.at("Pose").playing&&!animations.at(hidden.id).clips.at("Pose").playing,
          "animation hotkey did not respect current visibility");
  physical=VK_NUMPAD1;Frame(true,0);
  shortcutModelRendered=[](const std::string&){return true;};
  Frame(true,0);Require(variables.at(hidden.id).at("$switch")==0,"entering view replayed a held cycle");
  physical=0;Frame(true,0);
  shortcutModelRendered=nullptr;Install({});
  std::cout<<"PASS shortcut visibility: provider, cycle, script press/release, animation, anchor, standalone, no replay\n";
}
void IniRenderRulesChecks(){
  namespace R=EiemControlRenderRules;
  auto materialCatalog=std::make_shared<EiemDemandAuthorResources::Catalog>("examples/EFF-Functions/Material-Control");
  auto functions=EiemDemandNativeAssembly::Author(std::move(materialCatalog)).package;
  functions.root=std::filesystem::temp_directory_path()/"eff-panel-fixture"/functions.id;
  auto& dissolvePack=functions;
  auto physicsCatalog=std::make_shared<EiemDemandAuthorResources::Catalog>("examples/EFF-Functions/Secondary-Physics");
  auto physicsPack=EiemDemandNativeAssembly::Author(std::move(physicsCatalog)).package;
  physicsPack.root=std::filesystem::temp_directory_path()/"eff-panel-fixture"/physicsPack.id;
  auto model=Make("IniRenderTarget");
  std::string error;
  model.parts["PartOutfit"].mesh="MeshOutfit";
  model.parts["PartOutfit"].visible=EiemExpressionParser("$switch == 1",error).Parse();
  const std::string source=R"ini([Mod]
controls=ini
script_version=2
[RuleObserveOutfit]
on=parameter.changed($switch)
when=event.source == "keyboard" && event.old == 0 && event.new == 1
do=$shape = 0.5
[RulePanelOutfit]
on=parameter.changed($switch)
when=event.old == 1 && event.new == 2
do=play Entry
[RuleObserveShape]
on=parameter.changed($shape)
do=$shape = $shape + 0.125
[RulePlay]
on=key.press(F7)
when=$switch == 2
do=
    $shape = 0.25
    play Entry
)ini";
  const auto sections=ParseIni(Bytes(source.begin(),source.end()));
  model.defaults["$speed"]=1;
  ShapeAnimation clip;clip.id="Entry";clip.duration=1;clip.speedVariable="$speed";
  model.shapeAnimations.emplace(clip.id,clip);
  ShapeAnimation keyedClip;keyedClip.id="PoseKey";keyedClip.duration=1;keyedClip.speedVariable="$speed";
  keyedClip.key={VK_F8,0};
  model.shapeAnimations.emplace(keyedClip.id,keyedClip);
  auto program=EiemControlProgram::Declare(sections,model.defaults,model.persistent);
  EiemControlProgram::Compile(*program,sections,model.defaults,{"Entry","PoseKey"});
  model.program=std::move(program);
  auto offscreen=Make("OffscreenRuleTarget");
  offscreen.parts=model.parts;
  offscreen.defaults["$speed"]=1;
  offscreen.shapeAnimations.emplace(keyedClip.id,keyedClip);
  auto globalShortcut=Make("GlobalShortcut");
  globalShortcut.targetIndex.clear();
  globalShortcut.defaults["$speed"]=1;
  globalShortcut.shapeAnimations.emplace(keyedClip.id,keyedClip);
  auto anchorOnly=Make("AnchorOnlyMod");
  anchorOnly.parts["PartAnchor"].gameSkeleton="GameSkel";
  anchorOnly.defaults["$speed"]=1;
  anchorOnly.shapeAnimations.emplace(keyedClip.id,keyedClip);
  panel.modsHidden=false;panel.open=false;physical=0;
  Install({model,offscreen,globalShortcut,anchorOnly,functions,physicsPack});
  shortcutModelRendered=[](const std::string& id){return id=="IniRenderTarget";};
  physical=VK_NUMPAD1;Frame(true,0);
  Require(variables.at(offscreen.id).at("$switch")==0&&
          variables.at(globalShortcut.id).at("$switch")==1&&
          variables.at(anchorOnly.id).at("$switch")==1,
          "a shared shortcut changed an offscreen outfit or suppressed a standalone/anchor-only shortcut");
  shortcutModelRendered=[](const std::string&){return true;};
  Frame(true,0);
  Require(variables.at(offscreen.id).at("$switch")==0,"a model entering view replayed an already-held cycle key");
  // Animation hotkeys must also obey on-screen visibility for appearance Mods while allowing standalone & anchor-only Mods.
  shortcutModelRendered=[](const std::string& id){return id=="IniRenderTarget";};
  physical=VK_F8;Frame(true,0);
  Require(animations.at(model.id).clips.at("PoseKey").playing &&
          !animations.at(offscreen.id).clips.at("PoseKey").playing &&
          animations.at(globalShortcut.id).clips.at("PoseKey").playing &&
          animations.at(anchorOnly.id).clips.at("PoseKey").playing,
          "an animation hotkey fired on an offscreen outfit or blocked a standalone/anchor-only mod");
  const auto& transition=partTransitions.at({model.id,"PartOutfit"});
  Require(transition.visible&&transition.profiles->size()==4,"first native key did not use the global dissolve");
  Require(variables.at(model.id).at("$shape")==.625,"legacy key failed to dispatch Rule cascade or Rule repeated itself");
  const auto& profile=*transition.profiles->front();
  Require(profile.cutoff&&profile.cutoff->worldSpace&&profile.cutoff->axis[1]==-1.f&&
          profile.seconds==.88f&&profile.floats.at("_DissolveEmissiveEdge")==.08f,
          "configured sweep or Shader values differ");
  partTransitions.clear();
  physical=0;panel.open=true;Queue(Action::Invoke,model.id,model.bindings.front().id);Frame();
  Require(partTransitions.empty()&&variables.at(model.id).at("$switch")==2,
          "keyboard-only dissolve applied to a panel shortcut or suppressed the change");
  Require(animations.at(model.id).clips.at("Entry").playing,
          "Ins did not dispatch the same parameter event with its old/new values");
  Queue(Action::Value,model.id,"$shape",.125);Frame();
  Require(variables.at(model.id).at("$shape")==.25,"Ins input did not dispatch a parameter Rule");
  panel.open=false;physical=VK_F7;Frame(true,0);
  Require(animations.at(model.id).clips.at("Entry").playing,"conditional key Rule did not start the existing animation");
  // Retain the on-screen model provider through the post-F10 keyboard assertions.
  Install({model,functions,physicsPack},true);
  Require(variables.at(model.id).at("$shape")==0,"F10 dispatched an input event during state migration");
  panel.open=true;physical=0;
  RefreshCharacterSurface();
  Require(characterSurface==0,"disabled rule replaced native weather");
  Queue(Action::Value,functions.id,"$weather_override",1);
  Queue(Action::Value,functions.id,"$wetness_intensity",.25);
  Queue(Action::Value,functions.id,"$snow_intensity",.5);
  Frame();RefreshCharacterSurface();
  Require(characterSurface==EnvironmentBits({.25f,.5f}),"INI did not set both channels");
  Queue(Action::Value,functions.id,"$wetness_intensity",0);Frame();RefreshCharacterSurface();
  Require(characterSurface==EnvironmentBits({{},.5f}),"disabled wetness did not release just that channel");
  panel.modsHidden=true;RefreshCharacterSurface();
  Require(characterSurface==0,"F11 left the surface override enabled");
  panel.modsHidden=false;RefreshCharacterSurface();
  Require(characterSurface==EnvironmentBits({{},.5f}),"F11 restore lost the surface override");
  RefreshDissolveRules();
  const auto originalProfile=DissolvesFor(EventSource::Keyboard)->front();
  Queue(Action::Value,dissolvePack.id,"$dissolve_enabled",0);Frame();RefreshDissolveRules();RefreshCharacterSurface();
  Require(!DissolveProfileActive(originalProfile)&&!DissolvesFor(EventSource::Keyboard)&&
          characterSurface==EnvironmentBits({{},.5f})&&
          physicsPack.program->globalCloths.front().enabled->Evaluate(EffectiveValues(physicsPack.id)),
          "turning off dissolve affected another feature or left its transition active");
  Install({model,functions,physicsPack},true);
  Require(EffectiveValues(dissolvePack.id).at("$dissolve_enabled")==0,"F10 restored the default dissolve switch");
  physical=VK_NUMPAD1;panel.open=false;Frame(true,0);
  Require(partTransitions.empty()&&variables.at(model.id).at("$switch")==1,
          "turning off dissolve suppressed the ordinary outfit shortcut");
  physical=0;panel.open=true;Queue(Action::Value,dissolvePack.id,"$dissolve_enabled",1);Frame(true,0);
  physical=VK_NUMPAD1;panel.open=false;Frame(true,0);
  Require(variables.at(model.id).at("$switch")==2&&!partTransitions.at({model.id,"PartOutfit"}).visible,
          "reenabling dissolve did not restore the outfit transition");
  shortcutModelRendered=nullptr;
  Install({model});RefreshCharacterSurface();RefreshDissolveRules();
  Require(characterSurface==0&&!DissolvesFor(EventSource::Keyboard),"removed INI rules retained shader outputs");
  panel.open=false;
  std::cout<<"PASS INI rules: legacy key and Ins events, bounded cascades, animation action, F10 migration, directional dissolve, surface channels and F11\n";
}
void VisibilityEventSources(){
  auto model=Make("VisibilitySources");
  model.controls["$switch"]={"Style",0,2};
  std::string error;
  model.parts["PartOutfit"].visible=EiemExpressionParser("$shape >= 0.5",error).Parse();
  ShapeAnimation clip;clip.id="Outfit";clip.duration=1;clip.speedVariable="$speed";clip.tracks["$shape"]={0,1};
  model.defaults["$speed"]=1;
  model.shapeAnimations.emplace(clip.id,clip);
  const std::string modelIni=R"ini([Mod]
controls=ini
script_version=2
[RulePanel]
on=parameter.changed($shape)
when=event.source == "panel"
do=$switch = 1
)ini";
  auto sections=ParseIni(Bytes(modelIni.begin(),modelIni.end()));
  auto program=EiemControlProgram::Declare(sections,model.defaults,model.persistent);
  EiemControlProgram::Compile(*program,sections,model.defaults,{clip.id});
  model.program=std::move(program);
  auto catalog=std::make_shared<EiemDemandAuthorResources::Catalog>("examples/EFF-Functions/Material-Control");
  auto functions=EiemDemandNativeAssembly::Author(std::move(catalog)).package;
  const auto transition=functions.program->rawSections.at("TransitionOutfit");
  const auto makeRules=[&](const std::string& source){
    auto package=functions;
    package.defaults.clear();package.persistent.clear();
    const auto ini=std::string("[Mod]\ntype=logic\ncontrols=ini\nscript_version=2\n"
       "[RuleOutfit]\nscope=global\non=part.visibility.changed\ntarget=event.part.material_slots\nwhen=")+
       source+"target.shader == \"HGRP/CharacterNPR\"\ndo=transition TransitionOutfit\n"+transition;
    auto rules=ParseIni(Bytes(ini.begin(),ini.end()));
    auto compiled=EiemControlProgram::Declare(rules,package.defaults,package.persistent);
    EiemControlProgram::Compile(*compiled,rules,package.defaults,{});
    package.program=std::move(compiled);
    return package;
  };
  physical=0;panel.modsHidden=false;panel.open=true;
  const auto key=std::make_pair(model.id,std::string("PartOutfit"));
  auto panels=makeRules("event.source == \"panel\" && ");
  Install({model,panels});
  Queue(Action::Value,model.id,"$shape",1);Frame();
  Require(partTransitions.at(key).visible&&ShapeValue(model.id,"$switch")==1,
          "direct Ins change missed the visibility or parameter event");
  Queue(Action::ExternalValue,model.id,"$shape",0);Frame();
  Require(partTransitions.count(key)==0,"same-frame external reversal retained the panel transition");
  Queue(Action::ExternalValue,model.id,"$switch",0);Frame();
  Queue(Action::ExternalValue,model.id,"$shape",1);Frame();
  Require(partTransitions.empty()&&ShapeValue(model.id,"$switch")==0,
          "external write matched event.source panel");
  auto animation=makeRules("event.source == \"animation\" && ");
  Install({model,animation});
  Queue(Action::AnimationPlay,model.id,clip.id);Frame();
  AdvanceAnimations(.25);
  Require(partTransitions.empty(),"visibility event fired before crossing the condition");
  AdvanceAnimations(.5);
  Require(partTransitions.at(key).visible&&ShapeValue(model.id,"$switch")==0,
          "sampled visibility change was lost or generated a parameter change");
  auto any=makeRules("");
  Install({model,any},true);
  Require(partTransitions.empty(),"F10 emitted a visibility event during migration");
  Queue(Action::ExternalValue,model.id,"$shape",0);Frame();
  Require(!partTransitions.at(key).visible,"unfiltered v1 visibility rule missed the external write");
  panel.open=false;
  std::cout<<"PASS visibility events from direct Ins writes, animation and external controls, with source filtering and silent F10\n";
}
void WeatherRenderingChecks(){
  using namespace RuntimeCharacterSurface;
  namespace RC = Entry::RendererCompositor;
  RC::perDrawSlot=2;RC::perDrawComponent=0;RC::perDrawHooksEnabled=true;
  wetShift=ChannelShift(24,8);snowShift=ChannelShift(32,8);
  bool rejected=false;
  try{ChannelShift(32,0);}catch(const std::exception&){rejected=true;}
  Require(rejected,"out-of-range character surface channel accepted");
  Entry::UnityApi::mainThreadId.store(GetCurrentThreadId(),std::memory_order_relaxed);
  std::array<PerDraw,3> character{},scenery{};
  static void* aliveRenderer=nullptr;aliveRenderer=&character;
  il2cpp_gchandle_get_target=[](uint32_t handle)->void*{return handle==1?aliveRenderer:nullptr;};
  RC::readPerDraw=[](void* renderer,int index,PerDraw* value){
    *value=(*static_cast<std::array<PerDraw,3>*>(renderer))[index];
  };
  RC::originalSetPerDraw=[](void* renderer,int index,const PerDraw* value){
    (*static_cast<std::array<PerDraw,3>*>(renderer))[index]=*value;
  };
  const Patch wetOverlay=Decode(EnvironmentBits({1.f,0.f}));
  RC::RendererRecord rec;
  rec.renderer.handle=std::make_shared<uint32_t>(1);
  rec.rawPtr=&character;
  rec.native.perDrawWord=0x2b352084u;
  rec.native.perDrawCaptured=true;
  rec.layer1.active=true;
  rec.layer1.perDraw=wetOverlay;
  rec.hw.appliedPerDraw=wetOverlay;
  RC::records.emplace(&character,std::move(rec));
  RC::UpdateRecordCounters(RC::records.at(&character));
  const PerDraw native{0x2b352084,0x3f800000,0x40000000,0x40400000};
  RC::HookSetPerDraw(&character,RC::perDrawSlot,&native);
  RC::HookSetPerDraw(&character,1,&native);
  RC::HookSetPerDraw(&scenery,RC::perDrawSlot,&native);
  Require(character[RC::perDrawSlot]==PerDraw{0x00ff2084,native[1],native[2],native[3]}&&
          character[1]==native&&scenery[RC::perDrawSlot]==native,"character overlay changed unrelated render data");
  const PerDraw gameUpdate{0x9a76e502,native[1],native[2],0x40a00000};
  RC::HookSetPerDraw(&character,RC::perDrawSlot,&gameUpdate);
  auto snowOnly=Decode(EnvironmentBits({{},.5f}));
  auto& rState=RC::records.at(&character);
  auto rSnow=EiemRender::ComposePerDraw(character[RC::perDrawSlot][0],rState.native.perDrawWord,rState.hw.appliedPerDraw,snowOnly);
  character[RC::perDrawSlot][0]=rSnow.targetWord;
  rState.hw.appliedPerDraw=snowOnly;
  Require(character[RC::perDrawSlot]==PerDraw{0x8076e502,gameUpdate[1],gameUpdate[2],gameUpdate[3]},
          "releasing wetness did not restore the latest native value");
  auto rClear=EiemRender::ComposePerDraw(character[RC::perDrawSlot][0],rState.native.perDrawWord,rState.hw.appliedPerDraw,{});
  character[RC::perDrawSlot][0]=rClear.targetWord;
  rState.hw.appliedPerDraw={};
  Require(character[RC::perDrawSlot]==gameUpdate,"disabling the overlay did not restore the latest native draw data");
  Require(IsCharacter("Assets/Beyond/DynamicAssets/Gameplay/Prefabs/UIModels/chr_0031_mifu_uimodel.prefab")&&
          IsCharacter("Assets/Beyond/DynamicAssets/Gameplay/Actors/PostModels/Characters/chr_0031_mifu_postmodel.prefab")&&
          !IsCharacter("Assets/Beyond/DynamicAssets/Gameplay/Prefabs/Effects/rain.prefab"),
          "character owner scope differs between detail page, world and effects");
  RC::ClearRecordCounters(RC::records.at(&character));
  RC::records.clear();RC::perDrawHooksEnabled=false;RC::originalSetPerDraw=nullptr;RC::readPerDraw=nullptr;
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
  action.code.push_back(assign);program->actions.emplace(action.id,action);
  EiemControlProgram::PrepareExecutable(*program,p.defaults,{});p.program=program;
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
    unsigned attemptedSwapChains=0;
    store.diagnostic=[&](const std::string& message){
      if(message=="stage=composition-create")++attemptedSwapChains;
    };
    store.graphicsFailure=[&](const char* stage){
      if(std::string(stage)!="hwnd-swap")return S_OK;
      ++attemptedSwapChains;
      return DXGI_ERROR_UNSUPPORTED;
    };
    EiemControlPanel::Window window(store);
    Require(window.Create()&&attemptedSwapChains==0,"Ins depends on a DXGI swap chain in the game process");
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
    unsigned deviceAttempts=0,firstPaints=0;
    bool hardwareReady=false;
    store.diagnostic=[&](const std::string& message){
      if(message=="stage=first-paint-returned")++firstPaints;
      if(message=="stage=ready backend=gdi driver=hardware")hardwareReady=true;
    };
    store.graphicsFailure=[&](const char* stage){
      if(std::string(stage)=="device-create"&&++deviceAttempts==1)return E_FAIL;
      return S_OK;
    };
    EiemControlPanel::Window window(store);Require(window.Create(),"compatible backend was not selected");
    Require(deviceAttempts==2&&hardwareReady,"WARP failure did not select offscreen hardware rendering");
    for(int i=0;i<3;++i)window.Tick();
    Require(firstPaints==1,"first-paint diagnostics did not match the panel's visible transition");
  }
  EiemControlPanel::Store store;store.gameWindow=owner;store.Publish(panel.Read());store.open=true;
  std::atomic_bool failReadback{true},repainted{false},firstDriverWasWarp{false},sawInitialReady{false};
  store.diagnostic=[&](const std::string& message){
    if(!sawInitialReady&&message.rfind("stage=ready backend=gdi driver=",0)==0){
      sawInitialReady=true;
      firstDriverWasWarp=(message=="stage=ready backend=gdi driver=warp");
    }
    if(message=="stage=first-paint-returned")repainted=true;
  };
  store.graphicsFailure=[&](const char* stage){return std::string(stage)=="frame-readback"&&failReadback.exchange(false)?DXGI_ERROR_DEVICE_REMOVED:S_OK;};
  std::thread worker([&]{EiemControlPanel::Window::Run(&store);});
  auto until=GetTickCount64()+15000;
  while(GetTickCount64()<until&&!repainted){MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}Sleep(10);}
  bool recovered=repainted&&!failReadback&&!store.failed&&store.window&&store.open&&firstDriverWasWarp;
  store.stopping=true;worker.join();DestroyWindow(owner);
  Require(firstDriverWasWarp,"Window::Run must default to WARP for cross-GPU/AMD/Vulkan/overlay compatibility");
  Require(recovered,"device loss did not recreate the panel through compatible presentation");
  std::cout<<"PASS Ins opens without a DXGI swap chain, Window::Run defaults to WARP, WARP failure selects offscreen hardware, readback device loss recreates the open panel\n";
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
  Click(window.TestRect(Action::BrowseCharacter,"parameter-mod"));
  Click(window.TestRect(Action::BrowseCharacter,"parameter-mod","other"));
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
    Require(window.TestBufferSize()==std::make_pair(UINT(client.right),UINT(client.bottom)),"native drag did not resize the offscreen frame");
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
[ParameterAutomatic]
variable=$automatic
type=bool
default=false
public=true
[ParameterInternal]
variable=$internal
default=0
public=false
persist=true
[ActionToggle]
public=true
code=$mode = !$mode
[ActionReset]
public=true
code=
    $value = 0
    $internal = 1
[EventToggle]
key=F7
action=ActionToggle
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
visible=$mode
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
  Tab("parameters");
  Require(!window.TestHasItem(Action::BrowseCharacter,"tab","author"),"removed author tab is still visible");
  Click(window.TestRect(Action::Value,uiPackage.id,"$actual"));Require(variables.at(uiPackage.id).at("$actual")==0,"computed field was writable");
  Click(window.TestRect(Action::Value,uiPackage.id,"$mode"));Require(variables.at(uiPackage.id).at("$mode")==0,"declarative checkbox did not edit variable");
  Click(window.TestRect(Action::Value,uiPackage.id,"$value"));Require(variables.at(uiPackage.id).at("$value")!=.2,"declarative slider did not edit variable");
  Require(!window.TestHasItem(Action::Value,uiPackage.id,"$actual"),"conditionally hidden layout field also appeared in the automatic list");
  Require(!window.TestHasItem(Action::Value,uiPackage.id,"$internal"),"persistent internal parameter appeared in the panel");
  Click(window.TestRect(Action::Value,uiPackage.id,"$automatic"));Require(variables.at(uiPackage.id).at("$automatic")==1,"unplaced public parameter was not editable");
  Click(window.TestRect(Action::InvokeAction,uiPackage.id,"ActionToggle"));Require(variables.at(uiPackage.id).at("$mode")==1,"declarative button or UI expression recovery failed");
  auto toggle=window.TestRect(Action::InvokeAction,uiPackage.id,"ActionToggle"),reset=window.TestRect(Action::InvokeAction,uiPackage.id,"ActionReset");Require(toggle.right<reset.left&&toggle.top==reset.top&&reset.right<=client.right,"declarative row did not align controls within client");
  Click(reset);Require(variables.at(uiPackage.id).at("$value")==0&&variables.at(uiPackage.id).at("$internal")==1,"row action did not edit its public and internal values");
  Tab("keys");
  Click(window.TestRect(Action::InvokeAction,uiPackage.id,"ActionToggle"));
  Require(variables.at(uiPackage.id).at("$mode")==0,"shortcut button did not run the same action as the author layout");
  std::cout<<"PASS declarative and automatic parameters share one page; hidden state and shortcut action verified\n";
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
  Install({scripted,companion});panel.open=true;Pump();
  Tab("parameters");
  Click(window.TestRect(Action::BrowseCharacter,"parameter-mod"));
  Click(window.TestRect(Action::BrowseCharacter,"parameter-mod",scripted.id));
  Click(window.TestRect(Action::BrowseCharacter,scripted.id,"author-window"));
  Require(window.TestHasItem(Action::GuiEnabled,scripted.id)&&!window.TestHasItem(Action::GuiEnabled,companion.id),
          "author window settings are not scoped to the selected Mod");
  Click(window.TestRect(Action::BrowseCharacter,scripted.id,"toggle-author-window"));
  Require(panel.ToggleGui(*panel.Read(),companion.id),"companion author window did not open");
  Require(panel.GuiSession(scripted.id),"selected Mod's author window did not open from Ins");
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
    const auto bytes=EiemDirectory::Read(layoutPath);
    std::string legacy(bytes.begin(),bytes.end());
    const auto tab=legacy.find("Tab=parameters\n");
    Require(tab!=std::string::npos,"parameter tab was not saved");
    legacy.replace(tab,strlen("Tab=parameters"),"Tab=author");
    std::ofstream(layoutPath,std::ios::binary|std::ios::trunc)<<legacy;
  }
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
            "old author tab did not restore to Parameters for the saved character");
    fresh.open=false;restored.Tick(owner);
  }
  panel.open=true;Pump();
  {
    // Verify Perf tab activates Level-2 sampling, renders cleanly with live snapshot, and returns to Level-0 when closed.
    Require(panel.perfSampleLevel.load()==0,"perf sampling must stay Level-0 while Perf tab and Mini HUD are closed");
    auto perfSnap=std::make_shared<EiemPerf::PerfSnapshot>();
    perfSnap->version=1;perfSnap->timestampMs=10000;perfSnap->currentFps=60.f;perfSnap->avgFrameMs=16.6f;
    perfSnap->p1LowFps=54.f;perfSnap->effAvgMs=0.45f;perfSnap->effSharePct=2.7f;perfSnap->vramAvailable=true;
    perfSnap->vramUsedMb=4096.f;perfSnap->vramBudgetMb=8192.f;perfSnap->historyCount=60;perfSnap->historyWriteIdx=60;
    for(uint32_t i=0;i<60;++i){perfSnap->historyFrameMs[i]=16.6f;perfSnap->historyEffMs[i]=0.45f;}
    EiemPerf::ClassifyVerdict(*perfSnap);
    panel.PublishPerf(perfSnap);
    Click(window.TestRect(Action::BrowseCharacter,"perf"));
    Require(panel.perfSampleLevel.load()==2,"opening Perf tab did not activate Level-2 sampling");
    Click(window.TestRect(Action::BrowseCharacter,"perf"));
    Require(panel.perfSampleLevel.load()==0,"closing Perf tab did not restore Level-0 zero-idle sampling");
  }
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
void ModAttributionChecks() {
  using namespace EiemPerf;
  using Mode = EiemForceLod::Mode;
  using Opt = EiemForceLod::Options;
  namespace R = Entry::RuntimePerf;
  auto& channel = Entry::RuntimeControls::panel.forceLod;
  const auto saved = channel.Read();
  const auto published = channel.View();
  const auto requests = Entry::toggleModsRequests.exchange(0);
  namespace G = Entry::DemandGenerationReload;
  using Target = G::ComparisonTarget;
  const auto savedTarget = G::comparisonTarget.exchange(Target::None);
  auto dequeue = [] { return G::comparisonTarget.exchange(Target::None); };
  auto idle = [] { return G::comparisonTarget.load()==Target::None && !Entry::toggleModsRequests.load(); };
  auto applied = [&](bool native = false) {
    auto status = std::make_shared<EiemForceLod::Status>();
    const auto effective = channel.Effective();
    status->appliedMode = native ? Mode::Off : effective.mode;
    status->appliedKeepFarClothFace = status->appliedMode != Mode::Off && effective.keepFarClothFace;
    status->ready = true;
    channel.Publish(status);
  };
  R::MonitorState trial;
  auto step = [&](ULONGLONG t, bool hidden, bool loading = false, float ms = 25.f) {
    R::StepAbTest(trial, t, ms, .1f, hidden, loading, false);
  };
  auto sampleOn = [&] {
    step(1100,false);
    Require(trial.abOn.frameMs.empty(), "counted the transition frame");
    for (unsigned i=0; i<=30; ++i) step(1450+i*100,false);
    Require(trial.ab.phase==AbPhase::WaitingHide && G::comparisonTarget.load()==Target::Hidden,
            "on sample did not request one F11 hide");
  };
  auto sampleOff = [&](ULONGLONG start) {
    for (unsigned i=1; i<=30; ++i) step(start+i*100,true,false,16.f);
    Require(trial.ab.phase==AbPhase::WaitingRestore && G::comparisonTarget.load()==Target::Visible,
            "native sample did not request one F11 restore");
  };

  channel.Write({Mode::Off, true}, false);
  applied();
  R::StartAbTest(trial, 1000, true, false);
  Require(trial.ab.phase == AbPhase::Cancelled && !channel.Frozen(), "test started with Mods hidden");
  R::StartAbTest(trial, 1000, false, false);
  Require(channel.Frozen() && trial.ab.lodMode == 0 && trial.ab.phase == AbPhase::SamplingOn,
          "F11 comparison required LOD0");
  R::CancelAbTest(trial, "cancel", "cancel", false);
  Require(!channel.Frozen() && idle(), "cancel before hiding toggled Mods");
  R::StartAbTest(trial,1000,false,false);
  sampleOn();
  dequeue();
  step(4600,true);step(5050,true);
  sampleOff(5050);
  dequeue();
  step(8100,false);
  Require(trial.ab.phase==AbPhase::Done && channel.Read()==Opt{Mode::Off,true} && !channel.Frozen(),
          "native-to-native F11 comparison did not finish");

  const Opt enabled{Mode::All,true};
  channel.Write(enabled, false);
  const auto revision = channel.revision.load();
  auto first = [&] {
    applied();
    R::StartAbTest(trial, 1000, false, false);
    Require(channel.Frozen() && trial.ab.phase == AbPhase::SamplingOn &&
            trial.ab.lodMode == 2 && trial.ab.lodClothFace, "F11 missed initial LOD");
    Require(!channel.WriteOverrides({Mode::Off,false},true,true) && channel.Read() == enabled,
            "comparison accepted an interactive edit");
    sampleOn();
    Require(channel.Read()==enabled && channel.Effective()==enabled, "F11 hide changed LOD preference");
  };
  first();
  step(4600,false);
  Require(trial.ab.phase == AbPhase::WaitingHide, "off sample began before F11 acknowledgement");
  dequeue();
  // EndFrame can see a visibility change before Tick publishes the new LOD.
  step(4800,true);step(5300,true);
  Require(trial.ab.phase==AbPhase::WaitingHide && trial.abOff.frameMs.empty(),
          "hidden sample started while LOD0 was still applied");
  applied(true);
  step(5400,true);
  applied();
  step(5800,true);
  applied(true);
  step(5900,true);step(6349,true);
  Require(trial.ab.phase==AbPhase::WaitingHide, "non-contiguous LOD acknowledgements counted as settled");
  step(6350,true);
  Require(trial.ab.phase==AbPhase::SamplingOff && channel.Effective()==enabled &&
          channel.View()->appliedMode==Mode::Off, "native sample lost the saved LOD preference");
  sampleOff(6350);
  step(9400,true);
  Require(channel.Frozen(), "test completed before restoration");
  dequeue();
  step(9450,false);
  Require(trial.ab.phase==AbPhase::WaitingRestore && channel.Frozen(),
          "test completed before original LOD was restored");
  applied();
  step(9500,false);
  Require(trial.ab.phase==AbPhase::Done && !channel.Frozen() && !trial.ab.originalModsHidden &&
          trial.ab.onFrames==31 && trial.ab.offFrames==30 && trial.ab.fpsGainPct>50 &&
          channel.revision.load()==revision && channel.Effective()==enabled && idle(),
          "F11 sample counts, restoration or frozen LOD wrong");
  PerfSnapshot result{};
  result.lodMode=2;result.lodClothFace=true;result.lodReady=true;result.abTest=trial.ab;
  result.culpritModId="stale";result.culpritModLabel="stale";
  ClassifyVerdict(result);
  Require(result.verdict==VerdictKind::Mixed && result.culpritModId.empty() && result.culpritModLabel.empty(),
          "combined Mod and LOD comparison blamed an individual Mod");
  const auto txt=FormatReportText(result,"test");
  const auto json=FormatReportJson(result,"test");
  Require(txt.find("LOD0")!=std::string::npos && json.find("\"kind\": \"mods\"")!=std::string::npos &&
          json.find("\"lodMode\": 2")!=std::string::npos && json.find("\"offLodMode\": 0")!=std::string::npos,
          "F11 comparison missing initial or native LOD context");
  result.abTest.fpsGainPct=1;result.abTest.offAvgFrameMs=result.abTest.onAvgFrameMs;
  ClassifyVerdict(result);
  Require(result.verdict==VerdictKind::Mixed,"combined test blamed the base game");
  std::cout<<"PASS F11 native LOD handoff, continuous settling, restoration and reports\n";

  ++Entry::toggleModsRequests;
  R::StartAbTest(trial,1000,false,false);
  Require(!channel.Frozen() && Entry::toggleModsRequests.exchange(0)==1, "A/B consumed a queued F11");
  first();
  {
    G::PrepareScope preparing;
    Require(dequeue()==Target::Hidden && G::IsReloadInFlight(), "lost a dequeued hide");
    R::CancelAbTest(trial,"cancel","cancel",false);
    Require(!channel.Frozen() && dequeue()==Target::Visible && idle(), "cancel missed the worker gap");
    R::StartAbTest(trial,1000,false,false);
    Require(!channel.Frozen(), "A/B restarted before candidate publication");
  }
  std::cout<<"PASS F11 manual queue, A/B dequeue gap and idempotent restore\n";
  first();
  R::CancelAbTest(trial,"cancel","cancel",false);
  Require(!channel.Frozen() && dequeue()==Target::Visible && channel.Effective()==enabled,
          "cancel did not compensate pending hide");
  first();
  step(15000,false);
  Require(trial.ab.phase==AbPhase::Cancelled && !channel.Frozen() && dequeue()==Target::Visible,
          "timeout did not compensate pending hide");
  first();
  dequeue();
  step(15000,true);
  Require(trial.ab.phase==AbPhase::Cancelled && !channel.Frozen() && dequeue()==Target::Visible,
          "native LOD timeout did not restore hidden Mods");
  first();
  dequeue();
  step(4600,true,true);
  Require(trial.ab.phase==AbPhase::Cancelled && dequeue()==Target::Visible,
          "loading did not restore hidden Mods");
  R::StartAbTest(trial,1000,false,false);
  applied(true);
  step(1100,true);
  Require(trial.ab.phase==AbPhase::Cancelled && idle(),
          "manual F11 was undone");
  auto hidden = [&] {
    first();
    dequeue();
    applied(true);
    step(4600,true);step(5050,true);
    Require(trial.ab.phase==AbPhase::SamplingOff, "missing native sample");
  };
  hidden();
  applied();
  step(5100,false);
  Require(trial.ab.phase==AbPhase::Cancelled && idle(),
          "manual restoration was undone");
  hidden();
  applied();
  step(5100,true);
  Require(trial.ab.phase==AbPhase::Cancelled && dequeue()==Target::Visible,
          "native sample accepted an unexpected LOD override");
  // A worker can consume the visible request and reject its candidate.
  hidden();
  sampleOff(5050);
  Require(dequeue()==Target::Visible, "missing initial visibility target");
  step(8799,true);
  Require(idle(), "restore retried before backoff");
  step(8800,true);
  Require(dequeue()==Target::Visible && channel.Frozen(), "rejected restore was not retried");
  step(10299,true);
  Require(idle(), "restore retry was unbounded");
  step(10300,true);
  Require(dequeue()==Target::Visible, "second rejected restore was not retried");
  step(11900,true);step(18051,true);
  Require(idle() && !channel.Frozen() && trial.ab.phase==AbPhase::Cancelled, "restore exceeded retry limit");

  hidden();
  sampleOff(5050);
  dequeue();
  G::hasDeferredRetries=true;
  step(9000,true);
  Require(idle() && channel.Frozen(), "restore duplicated a deferred request");
  applied();
  step(9200,false);
  Require(trial.ab.phase==AbPhase::WaitingRestore && channel.Frozen(), "deferred restore reported success");
  G::hasDeferredRetries=false;
  step(9300,false);
  Require(trial.ab.phase==AbPhase::Done && idle() && !channel.Frozen(), "restored deferred request never settled");

  hidden();
  sampleOff(5050);
  dequeue();
  ++Entry::toggleModsRequests;
  step(8950,true);
  Require(Entry::toggleModsRequests.exchange(0)==1 && idle() && trial.ab.phase==AbPhase::Cancelled && !channel.Frozen(),
          "retry overwrote a queued manual F11");
  hidden();
  sampleOff(5050);
  dequeue();
  step(8200,false);
  step(8950,true);
  Require(idle() && trial.ab.phase==AbPhase::Cancelled && !channel.Frozen(), "retry undid a later manual F11");
  hidden();
  sampleOff(5050);
  dequeue();
  step(19000,true);
  Require(dequeue()==Target::Visible && idle() && !channel.Frozen(), "timeout did not compensate a lost restore");
  Require(!R::SuspendedInterval(5105.1f,false,false,true) && R::SuspendedInterval(5105.1f,false,false,false) &&
          R::SuspendedInterval(5105.1f,true,false,true) && R::SuspendedInterval(5105.1f,false,true,true) &&
          !R::SuspendedInterval(120.f,false,false,false), "long-frame and suspension classification");
  std::cout<<"PASS F11 bounded restore retries, deferred work, manual priority and suspension classification\n";
  hidden();
  sampleOff(5050);
  dequeue();
  step(19000,false);
  Require(trial.ab.phase==AbPhase::Cancelled && !channel.Frozen() && idle(),
          "LOD restore timeout sent a second F11 toggle");
  hidden();
  sampleOff(5050);
  R::CancelAbTest(trial,"cancel","cancel",true);
  Require(!channel.Frozen() && dequeue()==Target::Visible && channel.revision.load()==revision,
          "cancel duplicated restore or changed LOD");
  first();
  channel.Write({Mode::Character,false},false);
  Require(channel.Effective()==enabled && !channel.TestUnchanged(), "config drift changed the sample");
  step(4600,false);
  Require(!channel.Frozen() && channel.Effective()==Opt{Mode::Character,false} &&
          channel.revision.load()==revision+1 && dequeue()==Target::Visible,
          "ignored config after cancel or failed to compensate F11");
  Require(idle(), "comparison leaked a manual F11 or comparison target");
  G::comparisonTarget.store(savedTarget);
  Entry::toggleModsRequests.store(requests);
  channel.Write(saved,false);
  channel.Publish(published);
  std::cout<<"PASS F11 timeout, cancellation, manual override, loading and config drift\n";

  Entry::RuntimeShapes::LodWakeWindow wake;
  Require(!wake.Consume(),"unnecessary renderer walk at startup");
  wake.Observe(Mode::Character);
  Require(wake.Consume(),"missed synchronous LOD switch");
  wake.Observe(Mode::Character);
  Require(wake.Consume() && !wake.Consume(),"failed to bound deferred visibility refresh");
  wake.Observe(Mode::Off);
  Require(wake.Consume(),"missed native LOD restoration");
  Require(!Entry::EntryForceLod::CanAssistNpcUpdates(),"unknown scene or time allowed NPC simulation");
  std::cout<<"PASS LOD visibility wake scheduling and missing scene guard\n";
}

void PerfDiagnosticsChecks() {
  ModAttributionChecks();
  using namespace EiemPerf;
  // 1. Healthy baseline
  {
    PerfSnapshot s{};
    s.currentFps=60.f;s.avgFrameMs=16.6f;s.p99FrameMs=19.f;s.p1LowFps=52.6f;
    s.effAvgMs=0.40f;s.effSharePct=2.4f;s.historyCount=120;
    s.vramAvailable=true;s.vramUsedMb=4000.f;s.vramBudgetMb=8192.f;
    ClassifyVerdict(s);
    Require(s.verdict==VerdictKind::Healthy,"healthy perf snapshot misclassified");
  }
  // 2. High EFF CPU
  {
    PerfSnapshot s{};
    s.currentFps=42.f;s.avgFrameMs=23.8f;s.effAvgMs=4.2f;s.effSharePct=17.6f;
    s.bucketAvgMs[size_t(Bucket::ClothPhysics)]=3.1f;
    ClassifyVerdict(s);
    Require(s.verdict==VerdictKind::ModCpuHeavy,"high EFF CPU not attributed to ModCpuHeavy");
    Require(s.verdictDetailEn.find("Cloth")!=std::string::npos,"hotspot bucket missing in ModCpuHeavy detail");
  }
  // 3. VRAM Over-Budget Paging Risk
  {
    PerfSnapshot s{};
    s.currentFps=30.f;s.avgFrameMs=33.f;s.effAvgMs=0.5f;s.effSharePct=1.5f;
    s.vramAvailable=true;s.vramUsedMb=7900.f;s.vramBudgetMb=8192.f;
    ModPerfRow heavy{};heavy.id="heavy8k";heavy.label="Heavy 8K Outfit";heavy.activeInScene=true;
    heavy.estimatedVramBytes=600ULL<<20;heavy.textures8K=4;heavy.impactScore=900.f;
    s.mods.push_back(heavy);s.totalActiveModVramBytes=heavy.estimatedVramBytes;
    ClassifyVerdict(s);
    Require(s.vramOverBudget&&s.verdict==VerdictKind::ModGpuVramHeavy,"VRAM over-budget not attributed to ModGpuVramHeavy");
    Require(s.culpritModId=="heavy8k","heavy active culprit Mod not identified");
  }
  // 3b. Normal open-world Unity cache fill (97% current, desired > budget, low non-stream & small Mods)
  // MUST NOT trigger a false-positive ModGpuVramHeavy alarm!
  {
    PerfSnapshot s{};
    s.currentFps=72.f;s.avgFrameMs=13.9f;s.p1LowFps=58.f;s.effAvgMs=0.4f;s.historyCount=120;
    s.vramAvailable=true;s.vramUsedMb=5200.f;s.vramBudgetMb=15360.f;
    s.texStreamAvailable=true;s.texStreamActive=true;s.texNonStreamAvailable=true;
    s.texCurrentMb=2480.f;s.texDesiredMb=3100.f;s.texTargetMb=2520.f;s.texNonStreamMb=1100.f;s.texBudgetMb=2560.f;
    s.totalActiveModVramBytes=80ULL<<20;
    ClassifyVerdict(s);
    Require(!s.texStreamOverBudget&&s.verdict==VerdictKind::Healthy,"normal open-world Unity streaming cache fill triggered false alarm");
  }
  // 3c. True Unity streaming pool starvation (non-streaming pinned >= 85% budget) with tiny Mods must NOT blame Mods
  {
    PerfSnapshot s{};
    s.currentFps=68.f;s.avgFrameMs=14.7f;s.p1LowFps=55.f;s.effAvgMs=0.4f;s.historyCount=120;
    s.vramAvailable=true;s.vramUsedMb=5200.f;s.vramBudgetMb=15360.f;
    s.texStreamAvailable=true;s.texStreamActive=true;s.texNonStreamAvailable=true;
    s.texCurrentMb=2550.f;s.texDesiredMb=3200.f;s.texTargetMb=2550.f;s.texNonStreamMb=2300.f;s.texBudgetMb=2560.f;
    s.totalActiveModVramBytes=60ULL<<20;
    ClassifyVerdict(s);
    Require(s.texStreamOverBudget&&s.verdict!=VerdictKind::ModGpuVramHeavy,"base-game texture pool starvation falsely blamed tiny Mods");
  }
  // 3d. True Unity streaming pool starvation with heavy active Mods (>256MB) DOES attribute ModGpuVramHeavy
  {
    PerfSnapshot s{};
    s.currentFps=60.f;s.avgFrameMs=16.6f;s.effAvgMs=0.4f;
    s.vramAvailable=true;s.vramUsedMb=4096.f;s.vramBudgetMb=8192.f;
    s.texStreamAvailable=true;s.texStreamActive=true;s.texNonStreamAvailable=true;
    s.texCurrentMb=2040.f;s.texDesiredMb=2650.f;s.texTargetMb=2250.f;s.texNonStreamMb=1850.f;s.texBudgetMb=2048.f;
    s.totalActiveModVramBytes=550ULL<<20;
    ClassifyVerdict(s);
    Require(s.texStreamOverBudget&&s.verdict==VerdictKind::ModGpuVramHeavy,"true Unity texture pool starvation with heavy Mods not detected");
    const std::string txt=FormatReportText(s,"2.0.39");
    Require(txt.find("Unity Texture Streaming")!=std::string::npos,"Unity texture streaming missing from text report");
  }
  // 4. Recent Mod On-Demand Load Hitch
  {
    PerfSnapshot s{};
    s.timestampMs=20000;s.currentFps=60.f;s.avgFrameMs=16.7f;s.effAvgMs=0.4f;
    DemandLoadEvent ev{};ev.timestampMs=15000;ev.prepareMs=285.f;ev.modsSummary="heavy_skin";
    s.demandLoads.push_back(ev);
    ClassifyVerdict(s);
    Require(s.verdict==VerdictKind::ModLoadHitch,"recent Mod demand spike not attributed to ModLoadHitch");
  }
  // 5. Low EFF CPU + Low FPS -> Base Game / GPU Bottleneck
  {
    PerfSnapshot s{};
    s.historyCount=120;s.currentFps=35.f;s.avgFrameMs=28.5f;s.p99FrameMs=45.f;s.p1LowFps=22.f;
    s.effAvgMs=0.35f;s.effSharePct=1.2f;
    ClassifyVerdict(s);
    Require(s.verdict==VerdictKind::GameBottleneck,"low-EFF low-FPS scenario not attributed to GameBottleneck");
  }
  // 6. Causal 3s A/B Overrides (CPU, GPU/VRAM, and Base Game)
  {
    PerfSnapshot cpu{};cpu.abTest.phase=AbPhase::Done;cpu.abTest.onFrames=120;cpu.abTest.offFrames=150;
    cpu.abTest.onFps=40.f;cpu.abTest.offFps=52.f;cpu.abTest.fpsGainPct=30.f;
    cpu.abTest.onEffMs=4.5f;cpu.abTest.offEffMs=0.1f;cpu.abTest.effSavedMs=4.4f;
    ClassifyVerdict(cpu);
    Require(cpu.verdict==VerdictKind::ModCpuHeavy,"A/B CPU causal override failed");

    PerfSnapshot gpu{};gpu.abTest.phase=AbPhase::Done;gpu.abTest.onFrames=120;gpu.abTest.offFrames=160;
    gpu.abTest.onFps=40.f;gpu.abTest.offFps=55.f;gpu.abTest.fpsGainPct=37.5f;
    gpu.abTest.onEffMs=0.4f;gpu.abTest.offEffMs=0.05f;gpu.abTest.effSavedMs=0.35f;gpu.abTest.vramSavedMb=820.f;
    ClassifyVerdict(gpu);
    Require(gpu.verdict==VerdictKind::ModGpuVramHeavy,"A/B GPU/VRAM causal override failed");

    PerfSnapshot game{};game.abTest.phase=AbPhase::Done;game.abTest.onFrames=100;game.abTest.offFrames=102;
    game.abTest.onFps=34.f;game.abTest.offFps=34.8f;game.abTest.fpsGainPct=2.3f;
    game.abTest.onEffMs=0.3f;game.abTest.offEffMs=0.05f;game.abTest.effSavedMs=0.25f;
    ClassifyVerdict(game);
    Require(game.verdict==VerdictKind::GameBottleneck,"A/B base-game causal override failed");

    const std::string txt=FormatReportText(gpu,"2.0.39");
    const std::string js=FormatReportJson(gpu,"2.0.39");
    Require(txt.find("EFF Performance & Stutter Diagnostic Report")!=std::string::npos&&
            txt.find("3-Second A/B Attribution Test")!=std::string::npos,"perf text report incomplete");
    Require(js.find("\"effVersion\": \"2.0.39\"")!=std::string::npos&&
            js.find("\"buckets\"")!=std::string::npos,"perf json report incomplete");
  }
  std::cout<<"PASS PerfDiagnosticsChecks (4-quadrant verdicts, A/B causal overrides, TXT/JSON report export)\n";
}
}
int main(int argc,char** argv) {
  using EiemDirectory::Require;
  std::cout.setf(std::ios::unitbuf);
  _set_error_mode(_OUT_TO_STDERR);_set_abort_behavior(0,_WRITE_ABORT_MSG|_CALL_REPORTFAULT);
  if(argc==3&&std::string(argv[1])=="--animation-package")try{auto p=EiemDirectory::Load(std::filesystem::u8path(argv[2]));Require(p.shapeAnimations.size()==1,"Python animation package lost clips");const auto& clip=p.shapeAnimations.begin()->second;Require(clip.label==u8"翅膀运动"&&clip.key.vk==VK_F6&&clip.duration==1&&clip.tracks.size()==1,"Python/C++ animation fields differ");std::cout<<"PASS Python/C++ animation package\n";return 0;}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
  try {if(argc>1&&std::string(argv[1])=="--game-ui"){TestPanel::GameUiChecks();return 0;}if(argc>1&&std::string(argv[1])=="--force-lod"){TestPanel::ForceLodChecks();return 0;}if(argc>1&&std::string(argv[1])=="--shortcut-visibility"){TestPanel::ShortcutVisibilityChecks();return 0;}if(argc>1&&std::string(argv[1])=="--ini-render-rules"){TestPanel::IniRenderRulesChecks();TestPanel::VisibilityEventSources();TestPanel::WeatherRenderingChecks();return 0;}if(argc>1&&std::string(argv[1])=="--graphics-recovery"){TestPanel::GraphicsRecoveryChecks();return 0;}if(argc>1&&std::string(argv[1])=="--cross-thread-window"){TestPanel::CrossThreadWindowChecks();return 0;}if(argc>1&&std::string(argv[1])=="--gui-images"){TestPanel::GuiImageChecks();return 0;}if(argc>1&&std::string(argv[1])=="--custom-gui"){TestPanel::CustomGuiChecks();return 0;}if(argc>1&&std::string(argv[1])=="--gui-persistence"){TestPanel::GuiPersistenceChecks();return 0;}if(argc>1&&std::string(argv[1])=="--perf"){TestPanel::PerfDiagnosticsChecks();return 0;}TestPanel::PerfDiagnosticsChecks();TestPanel::InstalledAnimationKeyChecks();TestPanel::Checks();TestPanel::GameUiChecks();TestPanel::ForceLodChecks();TestPanel::ShortcutVisibilityChecks();TestPanel::SavedPreferencesChecks();TestPanel::StageMultiGroupAudioAndDraftChecks();TestPanel::KeySettingsChecks();TestPanel::IniRenderRulesChecks();TestPanel::VisibilityEventSources();TestPanel::WeatherRenderingChecks();TestPanel::CustomGuiChecks();TestPanel::GuiPersistenceChecks();TestPanel::GuiImageChecks();if(argc>1) TestPanel::WindowChecks(std::string(argv[1])=="--demo");return 0;}
  catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
