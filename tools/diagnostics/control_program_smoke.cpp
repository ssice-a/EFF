#include "../../src/eiem_author_controls_ini.h"
#include <iostream>
using namespace EiemDirectory;
namespace P=EiemControlProgram;
std::vector<Section> Ini(const std::string& text){return ParseIni(Bytes(text.begin(),text.end()));}
std::shared_ptr<P::Program> Build(const std::string& text,EiemVariables& values){auto ini=Ini(text);std::set<std::string> saved;auto p=P::Declare(ini,values,saved);P::Compile(*p,ini,values,{"Spin"});return p;}
void Reject(const std::string& text){EiemVariables values;bool failed=false;try{Build(text,values);}catch(const std::exception&){failed=true;}Require(failed,"invalid program accepted");}
void RejectAuthor(const std::string& text){bool failed=false;try{
 EiemAuthorControlsIni::Read(Ini(text),[](const auto&){return EiemAuthorControlsIni::Samples{};},[](const auto&){return EiemAuthorResourceMetadata::Effect{};});
 }catch(const std::exception&){failed=true;}Require(failed,"invalid legacy key accepted by author entry");}
int main(){try{
 for(const auto* key:{"Q","F24","NUMPAD0","NUMPADENTER","MAINENTER","SEMICOLON","LEFTALT",
                      "Win+VK0xE4","Ctrl+MOUSE4","WHEELLEFT","PAD_CROSS","PAD_GUIDE","PAD_RS_UP",
                      "JOY_BUTTON256","JOY_AXIS32_NEG","JOY_HAT16_LEFT"}) {
   EiemKeyChord input,roundTrip;
   Require(EiemParseKeyChord(key,&input)&&EiemParseKeyChord(EiemFormatKeyChord(input),&roundTrip)&&
           input==roundTrip,std::string("cannot round-trip keyboard/device shortcut: ")+key);
 }
 for(const auto* key:{"CTRL","MOUSE4+PAD_A","WHEELUP+","PAD_Z","JOY_BUTTON0","JOY_BUTTON257",
                      "JOY_AXIS33_POS","JOY_HAT16_TOP","VK0","VK0x100","Ctrl+Control+A","A+ZZ"}) {
   EiemKeyChord input;Require(!EiemParseKeyChord(key,&input),std::string("accepted invalid shortcut: ")+key);
 }
 const std::string deviceKeys=R"ini([Mod]
format=3
id=InputTest
controls=ini
script_version=1
[ParameterStyle]
variable=$style
type=int
default=0
min=0
max=1
[KeyController]
key=PAD_LB
type=cycle
$style=0,1
[RuleWheel]
on=key.press(Ctrl+WHEELUP)
do=$style = 1
[RuleMouse]
on=key.release(MOUSE4)
do=$style = 0
[RuleAxis]
on=key.hold(JOY_AXIS2_NEG)
do=$style = 1
)ini";
 auto inputControls=EiemAuthorControlsIni::Read(Ini(deviceKeys),
   [](const auto&){return EiemAuthorControlsIni::Samples{};},
   [](const auto&){return EiemAuthorResourceMetadata::Effect{};});
 Require(inputControls.bindings.size()==1&&inputControls.program->events.size()==3,
         "input syntax differs across author entry points");
 Reject(deviceKeys+"\n[RuleWheelHold]\non=key.hold(WHEELUP)\ndo=$style = 0\n");
 Reject(deviceKeys+"\n[RuleWheelRelease]\non=key.release(WHEELUP)\ndo=$style = 0\n");
 const std::string source=R"ini([ParameterEnabled]
variable=$enabled
type=bool
default=true
public=true
[ParameterValue]
variable=$value
default=2
min=0
max=10
public=true
persist=true
[ParameterEffective]
variable=$result
value=$enabled * ($value + 1)
[ActionToggle]
label=Toggle
public=true
code=
    if $enabled
        $enabled = false
    else
        $enabled = true
        if $value < 4
            $value = $value + 2 * 1.5
        endif
        play Spin
    endif
[ActionStep]
code=
    $value = $value + $dt
    call ActionToggle
[EventToggle]
key=F7
action=ActionToggle
[UIRoot]
type=group
label=Controls
[UISwitch]
type=checkbox
parent=UIRoot
variable=$enabled
[UIButton]
type=button
parent=UIRoot
action=ActionToggle
)ini";
 EiemVariables values;auto p=Build(source,values);Require(P::Evaluate(*p,values).at("$result")==3,"derived evaluation");
 auto off=P::Execute(*p,"ActionToggle",values,0);Require(off.updates.size()==1&&off.updates.at("$enabled")==0&&off.commands.empty(),"if branch returned untouched state");
 auto disabled=values;disabled.at("$enabled")=off.updates.at("$enabled");
 auto on=P::Execute(*p,"ActionToggle",disabled,0);Require(on.updates.size()==2&&on.updates.at("$enabled")==1&&on.updates.at("$value")==5&&on.commands.size()==1,"else/nested branch");
 Require(values.at("$value")==2&&values.at("$enabled")==1,"execution mutated source");
 Require(p->rawSections.at("ActionToggle").find("$enabled = true")!=std::string::npos,"source lost");
  EiemVariables precise{{"$precise",.123456789}};
  auto inherited=Build("[ParameterPrecise]\nvariable=$precise\n",precise);
  Require(inherited->parameters.at("$precise").initial==.123456789,"implicit parameter default lost double precision");
  EiemVariables rangeValues;
  auto range=Build("[ParameterRange]\nvariable=$range\ndefault=0.123456789\nmin=0.123456789\nmax=0.234567891\n",rangeValues);
  const auto& bounds=range->parameters.at("$range");
  Require(bounds.softMin==bounds.minimum&&bounds.softMax==bounds.maximum,"implicit UI bounds lost double precision");
 std::string error;auto math=P::Expression("-2 * -3 + 8 / 2 - 5 % 2",{},"test");Require(math->Evaluate({})==9,"arithmetic precedence");
 Require(P::Expression("true || 1 / 0",{},"test")->Evaluate({})==1,"short circuit");
 auto step=P::Execute(*p,"ActionStep",values,.5);Require(step.updates.at("$value")==2.5,"duration/call");
 auto animated=values;animated.at("$value")=4;
 auto animatedStep=P::Execute(*p,"ActionStep",values,.5,&animated);
 Require(animatedStep.updates.at("$value")==4.5&&values.at("$value")==2&&animated.at("$value")==4,"action did not read animated input or mutated source");
 Reject("[RuleBad]\non=parameter.changed($missing)\ndo=play Spin\n");
 Reject("[RuleBad]\nscope=global\ntarget=game.character.renderers\ndo=target.per_draw.character_snow = 1\n");
 Reject("[RuleBad]\non=key.press(F7)\ndo=play Missing\n");
 Reject("[RuleBad]\ntarget=PartMissing.material_slots[0]\ndo=target.float._Alpha = 1\n");
 Reject("[ParameterX]\nvariable=$x\ntype=bool\ndefault=2\n");
 Reject("[ParameterX]\nvariable=$x\nvalue=$y\n[ParameterY]\nvariable=$y\nvalue=$x\n");
 Reject("[ActionA]\ncode=call ActionB\n[ActionB]\ncode=call ActionA\n");
 Reject("[UIA]\ntype=group\nparent=UIB\n[UIB]\ntype=group\nparent=UIA\n");
 Reject("[ActionBad]\ncode=if true\n    $missing = 1\n");
 Reject("[ParameterX]\nvariable=$x\nvalue=1\n[ActionBad]\ncode=$x=2\n");
 Reject("[UIX]\ntype=group\norder=0.5\n");
 const std::string scriptHeader="[Mod]\nformat=3\nid=Script\ncontrols=ini\nscript_version=1\n";
 const std::string script=scriptHeader+R"ini([ParameterStyle]
variable=$style
type=int
default=0
[ParameterGlow]
variable=$glow
type=bool
default=false
[RuleOnStyle]
on=parameter.changed($style)
when=event.old != event.new
do=
    if event.new == 2
        if event.old == 0
            play Spin
        endif
        $glow = true
    elseif event.new == 1
        pause Spin
    else
        stop Spin
        $glow = false
    endif
)ini";
 EiemVariables scriptValues;
 auto v1=Build(script,scriptValues);
 scriptValues["$style"]=1;
 P::ParameterChange changed{0,2};
 auto v1Result=P::Execute(*v1,"RuleOnStyle",scriptValues,0,nullptr,&changed);
 Require(v1Result.updates.at("$glow")==1&&v1Result.commands==
         std::vector<std::pair<P::Instruction::Op,std::string>>{{P::Instruction::Play,"Spin"}},
         "parameter event did not preserve the submitted old/new values");
 changed={2,1};
 v1Result=P::Execute(*v1,"RuleOnStyle",scriptValues,0,nullptr,&changed);
 Require(v1Result.updates.empty()&&v1Result.commands.front().first==P::Instruction::Pause,
         "elseif ran another branch or missed its command");
 changed={1,0};
 v1Result=P::Execute(*v1,"RuleOnStyle",scriptValues,0,nullptr,&changed);
 Require(v1Result.updates.at("$glow")==0&&v1Result.commands.front().first==P::Instruction::Stop,
         "last else branch did not run");
 Reject("[Mod]\ncontrols=ini\nscript_version=2\n");
 Reject(scriptHeader+"[RuleBad]\non=key.press(F7)\nwhen=event.new == 2\ndo=play Spin\n");
 Reject(scriptHeader+"[ActionBad]\ncode=if event.old == 1\n    play Spin\n    endif\n");
  RejectAuthor("[ParameterX]\nvariable=$x\nvalue=1\n[KeyLegacy]\nkey=F7\ntype=press\n$x=2\n");
  RejectAuthor("[ParameterX]\nvariable=$x\ntype=bool\n[KeyLegacy]\nkey=F7\ntype=press\n$x=2\n");
  RejectAuthor("[ParameterX]\nvariable=$x\ntype=int\n[KeyLegacy]\nkey=F7\ntype=hold\n$x=1\n");
 std::string expansion=source+"[ActionRepeat0]\ncode=$enabled = false\n";
 for(size_t i=1;i<=17;++i)expansion+="[ActionRepeat"+std::to_string(i)+"]\ncode=\n    call ActionRepeat"+std::to_string(i-1)+"\n    call ActionRepeat"+std::to_string(i-1)+"\n";
 EiemVariables expansionValues;auto expansionProgram=Build(expansion,expansionValues);bool limited=false;try{P::Execute(*expansionProgram,"ActionRepeat17",expansionValues,0);}catch(const std::exception& e){limited=std::string(e.what()).find("budget")!=std::string::npos;}
 Require(limited&&expansionValues.at("$enabled")==1,"action expansion exceeded budget or partially committed");
 const auto material=source+"[MaterialExample]\npath=example.effres\n[BindingValue]\ntarget=material.float\nmaterial=MaterialExample\nproperty=_Example\nvalue=$result\n";
 auto materialSource=material;auto play=materialSource.find("        play Spin");materialSource.erase(play,std::string("        play Spin\n").size());
 auto state=EiemAuthorControlsIni::Read(Ini(materialSource),[](const auto&){return EiemAuthorControlsIni::Samples{};},[](const auto&){return EiemAuthorResourceMetadata::Effect{};});
 Require(state.program&&state.materialTracks.size()==1&&state.materialTracks.begin()->second.property=="_Example","author adapter");
 const auto scoped=materialSource+R"ini([PartCoat]
visible=1
material=MaterialExample
[PartSleeve]
visible=1
material=MaterialExample
[RuleCoat]
target=PartCoat.material_slots[0]
do=target.color._BaseColor.a = $value / 10
[RuleSleeve]
target=PartSleeve.material_slots[0]
do=target.color._BaseColor.a = 0.5
)ini";
 auto scopedState=EiemAuthorControlsIni::Read(Ini(scoped),[](const auto&){return EiemAuthorControlsIni::Samples{};},[](const auto&){return EiemAuthorResourceMetadata::Effect{};});
 Require(scopedState.materialTracks.at("$binding_RuleCoat").part=="PartCoat"&&
         scopedState.materialTracks.at("$binding_RuleSleeve").part=="PartSleeve","Rule material scope was lost on a shared Material");
 RejectAuthor(scoped+"[BindingConflict]\ntarget=material.color\nmaterial=MaterialExample\nproperty=_BaseColor\nchannel=a\nvalue=1\n");
 const auto example=Read(std::filesystem::path("examples/EFF-Functions/mod.ini"));
 EiemVariables globalValues;
 const auto exampleText=std::string(example.begin(),example.end());
 const auto global=Build(exampleText,globalValues);
 Require(global->globalCloths.size()==1&&global->dissolves.size()==1&&global->surfaces.size()==2,
         "combined Mod must compile chest cloth with the material rules");
 const auto& dissolve=global->dissolves.front();
 const auto& dissolveParameter=global->parameters.at("$dissolve_enabled");
 Require(dissolve.enabled&&dissolve.enabled->Evaluate(globalValues)==1&&
         dissolveParameter.persistent&&dissolveParameter.type==P::Type::Boolean&&
         global->children.at("UIEffectToggles")==std::vector<std::string>{
           "UIDissolveEnabled","UIWeatherOverride","UIMotionEnabled"},
         "combined Mod must expose independent, persistent feature switches");
 auto invalidDissolve=exampleText;
 const std::string dissolveCondition="enabled=$dissolve_enabled";
 invalidDissolve.replace(invalidDissolve.find(dissolveCondition),dissolveCondition.size(),"enabled=$missing");
 Reject(invalidDissolve);
 auto previousDissolve=exampleText;
 previousDissolve.replace(previousDissolve.find(dissolveCondition),dissolveCondition.size(),"");
 EiemVariables previousDissolveValues;
 Require(!Build(previousDissolve,previousDissolveValues)->dissolves.front().enabled,
         "a transition with no enable condition must stay unconditional");
 const auto& route=global->globalCloths.front();
 Require(route.id=="RuleSecondaryPhysics"&&route.paths.size()==12&&
         std::count(route.paths.begin(),route.paths.end(),"**/Bip001_Spine2/xiong_L_0_skin_jnt")==1,
         "bone hierarchy suffix lost");
 auto commentedExample=exampleText;
 const auto secondSelector=commentedExample.find("    **/Bip001_Spine2/xiong_R_0_skin_jnt,");
 Require(secondSelector!=std::string::npos,"multiline cloth selector fixture absent");
 commentedExample.insert(secondSelector,"    ; Right side selector\n    # Keep both sides\n");
 EiemVariables commentedValues;
 const auto commentedRules=Build(commentedExample,commentedValues);
 Require(commentedRules->globalCloths.size()==1&&commentedRules->globalCloths.front().paths==route.paths,
         "indented INI comments changed multiline bone selectors");
 const auto initialCloth=route.settings.Evaluate(globalValues);
 const auto previewCloth=route.settings.Evaluate(globalValues,true);
 Require(route.enabled->Evaluate(globalValues)==1&&route.blend->Evaluate(globalValues)==.82&&
         initialCloth.damping==.18f&&initialCloth.angleRestoration==.24f&&initialCloth.animationPoseRatio==1&&
         initialCloth.angleLimit==P::ClothAngleLimit{12,.55f}&&
         initialCloth.inertia==P::ClothInertia{0.f,.9f,.72f}&&
         previewCloth.inertia==P::ClothInertia{.40f,.9f,.72f}&&
         !initialCloth.maxDistance&&previewCloth.maxDistance==.012f&&
         global->rawSections.count("ClothProfileSecondary")&&!global->ui.count("UIGlutePhysics")&&
         !global->parameters.count("$glute_physics"),"combined Mod chest settings or visible controls differ");
 for(const auto* name:{"$cloth_damping","$cloth_restoration","$cloth_blend",
                      "$cloth_world_inertia","$cloth_preview_world_inertia",
                      "$cloth_local_inertia","$cloth_world_inertia_smoothing"}){
   const auto& parameter=global->parameters.at(name);
   Require(parameter.exposed&&parameter.persistent&&parameter.uiType=="slider"&&
           parameter.softMin==0&&parameter.softMax==1,"native cloth slider metadata lost");
 }
 const auto& angle=global->parameters.at("$cloth_max_angle");
 Require(angle.exposed&&angle.persistent&&angle.uiType=="slider"&&angle.minimum==0&&angle.maximum==180&&
         angle.softMax==45,"native angle limit slider metadata lost");
 globalValues.at("$cloth_damping")=.06;
 globalValues.at("$cloth_restoration")=.35;
 globalValues.at("$cloth_blend")=.8;
 globalValues.at("$cloth_max_angle")=8.5;
 globalValues.at("$cloth_world_inertia")=.12;
 globalValues.at("$cloth_preview_world_inertia")=.5;
 globalValues.at("$cloth_local_inertia")=.75;
 globalValues.at("$cloth_world_inertia_smoothing")=.4;
 const auto editedCloth=route.settings.Evaluate(globalValues);
 Require(editedCloth.damping==.06f&&editedCloth.angleRestoration==.35f&&route.blend->Evaluate(globalValues)==.8&&
         editedCloth.angleLimit==P::ClothAngleLimit{8.5f,.55f}&&editedCloth.inertia==P::ClothInertia{.12f,.75f,.4f}&&
         route.settings.Evaluate(globalValues,true).inertia==P::ClothInertia{.5f,.75f,.4f},
         "edited parameters did not reach the native cloth rule");
 const auto legacyCloth=P::ReadClothProfile({{"damping","0.3"}},{},"ClothProfileLegacy").Evaluate({});
 Require(legacyCloth.damping==.3f&&!legacyCloth.angleRestoration&&!legacyCloth.angleLimit&&!legacyCloth.inertia.HasOverrides(),
         "constant-only cloth profile changed");
 const auto defaultLimit=P::ReadClothProfile({{"angle_limit","10"}},{},"ClothProfileLimit").Evaluate({});
 Require(defaultLimit.angleLimit==P::ClothAngleLimit{10,.5f},"native angle limit default stiffness changed");
 const auto editedInertia=P::ReadClothProfile({{"world_inertia","0"},{"local_inertia","$cloth_blend"},
                      {"world_inertia_smoothing","0.65"}},globalValues,"ClothProfileInertia").Evaluate(globalValues);
 Require(editedInertia.inertia==P::ClothInertia{0.f,.8f,.65f},"cloth inertia expression did not follow the slider");
 const auto sharedInertia=P::ReadClothProfile({{"world_inertia","0.2"}},{},"ClothProfileShared");
 Require(sharedInertia.Evaluate({},true)==sharedInertia.Evaluate({}),
         "preview without an override did not inherit the scene profile");
 const auto previewDistance=P::ReadClothProfile({{"preview_max_distance","$distance"}},
                                                {{"$distance",.012}},"ClothProfilePreview");
 Require(!previewDistance.Evaluate({{"$distance",.012}}).maxDistance&&
         previewDistance.Evaluate({{"$distance",.012}},true).maxDistance==.012f,
         "preview distance must not cap the world simulation");
 Require(P::ReadClothProfile({{"max_distance","0"}}, {}, "ClothProfileZero")
             .Evaluate({},true).maxDistance==0.f,"zero must be a valid native distance limit");
 const auto badGlobal=[&](const std::string& match,const std::string& command="simulate ClothProfileSecondary"){
   return exampleText+"\n[RuleBadCloth]\nscope=global\ntarget=game.character.bones\nmatch="+match+
     "\ndo="+command+"\n";
 };
 Reject(badGlobal("spine/*"));
 Reject(badGlobal("**/bone"));
 Reject(badGlobal("**/spine/*"));
 Reject(badGlobal("source/**/spine/bone"));
 Reject(badGlobal("spine/bone, spine/bone"));
 Reject(badGlobal("spine/bone,"));
 Reject(badGlobal("bone"));
 Reject(badGlobal("spine/bone","motion BoneMotionSpring"));
 Reject(badGlobal("spine/bone","simulate ClothProfileMissing"));
 Reject(exampleText+"\n[ClothProfileBad]\ndamping=1.5\n");
 Reject(exampleText+"\n[ClothProfileBad]\nangle_restoration=-0.1\n");
 Reject(exampleText+"\n[ClothProfileBad]\nangle_limit=-1\n");
 Reject(exampleText+"\n[ClothProfileBad]\nangle_limit=181\n");
 Reject(exampleText+"\n[ClothProfileBad]\nangle_limit_stiffness=0.5\n");
 Reject(exampleText+"\n[ClothProfileBad]\nangle_limit=12\nangle_limit_stiffness=2\n");
 Reject(exampleText+"\n[ClothProfileBad]\nworld_inertia=-0.1\n");
 Reject(exampleText+"\n[ClothProfileBad]\npreview_world_inertia=1.1\n");
 Reject(exampleText+"\n[ClothProfileBad]\nlocal_inertia=1.1\n");
 Reject(exampleText+"\n[ClothProfileBad]\nworld_inertia_smoothing=1.1\n");
 Reject(exampleText+"\n[ClothProfileBad]\nmax_distance=-0.1\n");
 Reject(exampleText+"\n[ClothProfileBad]\npreview_max_distance=5.1\n");
 Reject(exampleText+"\n[ClothProfileBad]\ndamping=$missing\n");
 Reject(exampleText+"\n[ClothProfileBad]\nfrequency=3\n");
 bool failed=false;try{auto bad=P::Expression("1 / 0",{},"test");bad->Evaluate({});}catch(const std::exception&){failed=true;}Require(failed,"division zero accepted");
 std::cout<<"PASS control program: ordered actions, arithmetic, typed parameters, UI, cycles, material binding, source preservation\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
