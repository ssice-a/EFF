#include "../../src/eiem_author_controls_ini.h"
#include "../../src/eiem_shape_animation_player.h"
#include <fstream>
#include <iostream>
#include <sstream>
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
 const std::string scriptV1Header="[Mod]\nformat=3\nid=ScriptV1\ncontrols=ini\nscript_version=1\n";
 const std::string scriptHeader="[Mod]\nformat=3\nid=Script\ncontrols=ini\nscript_version=2\n";
 const auto formulas=scriptHeader+R"ini([ParameterGain]
variable=$gain
default=0.75
[ParameterResult]
variable=$result
default=0
[ParameterMix]
variable=$mix
value=clamp(lerp(-1, 2, $gain), min(0, 1), max(1, 0))
[ActionHelper]
code=
    let _gain = 0.25
    $result = $result + _gain
[ActionFormula]
code=
    let gain = $gain
    if gain > 0.5 && $mix == 1
        let sample = clamp(gain * 2, 0, 1)
        $result = sample
        call ActionHelper
    else
        let sample = max(gain, 0)
        $result = sample
    endif
    $result = $result + gain
[MaterialCoat]
path=coat.effres
[PartCoat]
mesh=MeshCoat
material=MaterialCoat
[RuleCoatOpacity]
target=PartCoat.material_slots[0]
do=
    let strength = clamp($gain, 0, 1)
    if strength > 0.5
        target.color._BaseColor.a = lerp(0.5, 1, strength)
    else
        target.color._BaseColor.a = strength * 0.5
    endif
[RuleCoatVisible]
target=PartCoat
when=$gain >= 0
do=
    let strength = max($gain, 0)
    target.visible = strength > 0.5
)ini";
 EiemVariables formulaValues;
 const auto formulaProgram=Build(formulas,formulaValues);
 const auto evaluated=P::Evaluate(*formulaProgram,formulaValues);
 Require(evaluated.at("$mix")==1&&evaluated.at("$binding_RuleCoatOpacity")==0.875&&
         evaluated.at("$binding_RuleCoatVisible")==1,"binding or nested expression lost indexed inputs");
 const auto result=P::Execute(*formulaProgram,"ActionFormula",formulaValues,0);
 Require(result.updates.size()==1&&result.updates.at("$result")==2,"callee changed caller local or branch output");
 auto materialRules=EiemAuthorControlsIni::Read(Ini(formulas),
   [](const auto&){return EiemAuthorControlsIni::Samples{};},
   [](const auto&){return EiemAuthorResourceMetadata::Effect{};});
 Require(materialRules.materialTracks.at("$binding_RuleCoatOpacity").property=="_BaseColor"&&
         materialRules.materialTracks.at("$binding_RuleCoatOpacity").component==3&&
         materialRules.parts.at("PartCoat").visible->Evaluate(materialRules.defaults)==1,
         "script binding did not reach the material or visibility adapter");
 formulaValues.at("$gain")=0.25;
 Require(P::Evaluate(*formulaProgram,formulaValues).at("$binding_RuleCoatOpacity")==0.125&&
         P::Execute(*formulaProgram,"ActionFormula",formulaValues,0).updates.at("$result")==0.5,
         "alternate formulas differ");
 const auto shortCircuit=P::Expression("max(false && (1 / 0), true || (1 / 0))",{},"test",true);
 shortCircuit->CompileSlots([](const EiemExpression&){return 0u;});
 Require(shortCircuit->EvaluateSlots({})==1,"indexed logical operators must short circuit");
 std::string deep="1";
 for(int i=0;i<24;++i)deep="1 + ("+deep+")";
 auto indexedDeep=P::Expression(deep,{},"test");
 indexedDeep->CompileSlots([](const EiemExpression&){return 0u;});
 Require(indexedDeep->EvaluateSlots({})==25,"deep expression lost stack operands");
 Reject(formulas+"[ActionLeak]\ncode=\n    if true\n        let inner = 1\n    endif\n    $result = inner\n");
 Reject(formulas+"[ActionShadow]\ncode=\n    let gain = 1\n    if true\n        let gain = 2\n    endif\n");
 Reject(formulas+"[RuleIncomplete]\ntarget=PartCoat.material_slots[0]\ndo=\n    if $gain > 0\n        target.float._Strength = $gain\n    endif\n");
 Reject(formulas+"[RuleTwoOutputs]\ntarget=PartCoat.material_slots[0]\ndo=\n    target.float._Strength = 1\n    target.float._Other = 2\n");
 for(const auto* invalid:{"min(1)","max(1,2,3)","clamp(0, 1, -1)","min(1,)","max((1,2),3)","unknown(1)"})
   Reject(scriptHeader+"[ParameterBad]\nvariable=$bad\nvalue="+invalid+"\n");
 const std::string poseAliases=scriptHeader+R"ini([SkeletonHumanoid]
type=skeleton
path=skeletons/humanoid.effres
[BoneThigh]
skeleton=SkeletonHumanoid
path=Root/Pelvis/Thigh
axis=2,0,0
[BoneGuide]
skeleton=SkeletonHumanoid
path=Root/Pelvis/Guide
axis=0,0,-1
[ParameterStrength]
variable=$strength
default=0.9
)ini";
 const std::string poseRule=R"ini([RuleLift]
source=BoneThigh
target=BoneGuide
when=source.angle >= 0
do=target.rotation_offset = (source.angle - 5) * $strength
limits=0,50
)ini";
 EiemVariables poseValues;
 auto pose=Build(poseAliases+poseRule,poseValues);
 Require(pose->bonePoses.size()==1&&pose->bindings.empty()&&pose->rawSections.count("BoneGuide"),
         "bone rule lost its declarations or created a material/Part binding");
 const auto& lift=pose->bonePoses.front();
 const auto withLocal=R"ini([RuleLift]
source=BoneThigh
target=BoneGuide
limits=0,50
do=
    let lift = max(0, source.angle)
    target.rotation_offset = clamp(lift * $strength, 0, 50)
)ini";
 EiemVariables localPoseValues;
 const auto localPose=Build(poseAliases+withLocal,localPoseValues);
 Require(localPose->bonePoses.front().Offset({-20,0.9})==0&&
         localPose->bonePoses.front().Offset({20,0.9})==18&&
         localPose->bonePoses.front().Offset({80,0.9})==50,
         "bone locals failed to preserve signed input and output limits");
 using namespace EiemAuthorBoneAnimation;
 const auto rest=ParentRotationOffset({0,0,0,1},{0,1,0},25);
 for(const auto& [angle,expected]:std::vector<std::pair<double,double>>{{-25,0},{0,0},{5,0},{20,13.5},{95,50}}){
   const auto current=ParentRotationOffset(rest,lift.sourceAxis,angle);
   for(const auto& q:{current,Rotation{-current[0],-current[1],-current[2],-current[3]}}){
     const double actual=SignedTwistDegrees(q,rest,lift.sourceAxis);
     std::vector<double> inputs{actual,poseValues.at(lift.parameters.at(0))};
     const auto degrees=lift.Offset(inputs);
     Require(std::abs(actual-angle)<.0001&&std::abs(degrees-expected)<.0001,"signed and clamped bone angle");
     const auto driven=ParentRotationOffset(rest,lift.targetAxis,degrees);
     Require(std::abs(SignedTwistDegrees(driven,rest,lift.targetAxis)-expected)<.0001,
             "bone rotation must use the original bind pose");
   }
 }
 const std::string poseScript=R"ini([RuleLift]
source=BoneThigh
target=BoneGuide
limits=0,50
do=
    if source.angle > 5
        if $strength > 0
            target.rotation_offset = (source.angle - 5) * $strength
        endif
    elseif source.angle == 0
        target.rotation_offset = 2
    else
        target.rotation_offset = 0
    endif
)ini";
 EiemVariables scriptPoseValues;
 auto scriptedPose=Build(poseAliases+poseScript,scriptPoseValues);
 const auto& drive=scriptedPose->bonePoses.front();
 Require(drive.parameters==std::vector<std::string>{"$strength"}&&
         drive.Offset({-20,0.9})==0&&drive.Offset({0,0.9})==2&&
         drive.Offset({20,0})==0&&drive.Offset({20,0.9})==13.5&&
         drive.Offset({95,0.9})==50,"branching bone pose lost inputs, zero fallback or limits");
 Reject(poseAliases+poseScript+"    $strength = 1\n");
 Reject(poseAliases+poseScript+"    play Entry\n");
 Reject(poseAliases+poseScript+"    if source.angle > 0\n");
 Reject(poseAliases+poseRule+"\n[RuleOther]\nsource=BoneThigh\ntarget=BoneGuide\nlimits=0,90\ndo=target.rotation_offset = 40\n");
 Reject(poseAliases+poseRule+"\nscope=global\n");
 Reject(poseAliases+poseRule+"\non=key.press(F7)\n");
 Reject(poseAliases+"\n[RuleBad]\nsource=BoneGuide\ntarget=BoneGuide\nlimits=0,40\ndo=target.rotation_offset = 40\n");
 Reject(poseAliases+"\n[BoneZero]\nskeleton=SkeletonHumanoid\npath=Root/Pelvis/Guide\naxis=0,0,0\n");
 Reject(poseAliases+"\n[ActionNoPose]\ncode=$strength = source.angle\n");
 EiemVariables transformInputs;
 auto transform=Build(poseAliases+R"ini([RuleTransform]
source=BoneThigh
target=BoneGuide
limits.position=-0.2,0.2
limits.scale=0.5,1.5
when=source.scale.z > 0
do=
    target.position_offset.z = source.position.y * $strength
    target.scale_multiplier.x = source.scale.z
)ini",transformInputs);
 const auto& write=transform->bonePoses.front();
 Require(write.InputCount()==2&&write.Evaluate({.4,2,.9})==
         EiemControlProgram::BonePoseRule::Values{0,0,0,.2,1.5,1,1}&&
         write.Evaluate({.4,0,.9})==EiemControlProgram::BonePoseRule::Rest,
         "bone Transform fields lost their slot order, limits or neutral pose");
 Reject(poseAliases+"\n[RuleNoLimits]\nsource=BoneThigh\ntarget=BoneGuide\ndo=target.position_offset.x = source.position.x\n");
 const auto planeRule=R"ini([RuleFloor]
source=BoneThigh
target=BoneGuide
plane.direction=0,0,-1
plane.point=0,0,-0.33
plane.offset=-0.1
plane.influence=clamp(source.angle / 10, 0, 1)
plane.rotation_limits=0,77,-8,8,-8,8
do=track plane
)ini";
 EiemVariables floorValues;
 const auto floorProgram=Build(poseAliases+planeRule,floorValues);
 const auto& floor=floorProgram->bonePoses.front();
 const Rotation neutral{0,0,0,1};
 const Axis pivot{0,0.12f,0};
 const auto applyFloor=[&](double angle){
   const auto source=ParentRotationOffset(neutral,{1,0,0},angle);
   return floor.planeTrack->Apply(source,{},neutral,pivot,floor.influence->EvaluateSlots({angle}));
 };
 Require(floor.planeTrack&&floor.ReadsRotation()&&floor.ReadsPosition()&&floor.InputCount()==1&&
         applyFloor(-45)==neutral&&applyFloor(0)==neutral&&
         SignedTwistDegrees(applyFloor(45),neutral,{1,0,0})>5&&
         SignedTwistDegrees(applyFloor(90),neutral,{1,0,0})<=77.001,
         "one-way plane constraint must track, limit, and reset");
 using EiemAuthorBoneAnimation::PlaneTrack;
 const PlaneTrack hinge{{0,0,1},{-1,0,0},{0,0,-.3292071f},.092f,{{{0,89},{0,0},{0,0}}}};
 const Rotation thighBind{.0010514192f,.9999978f,.0018385395f,.000002253655f};
 const Rotation guideBind{-.0027014201f,-.6714042f,-.0024472002f,.7410824f};
 const Axis thighPosition{0,0,-.0758f},guidePosition{.072927684f,.118842036f,-.17f},localHinge{1,0,0};
 const auto forwardLift=[&](double angle){
   const auto thigh=ParentRotationOffset(thighBind,hinge.axis,angle);
   const auto guide=hinge.Apply(thigh,thighPosition,guideBind,guidePosition,std::clamp(angle/10,0.,1.));
   const auto local=Multiply(Conjugate(guideBind),guide);
   return SignedTwistDegrees(local,neutral,localHinge);
 };
 Require(std::abs(forwardLift(-20))<.001&&forwardLift(20)>15&&forwardLift(20)<30,
         "plane hinge must retain one-way lift and clearance at ordinary leg angles");
 for(int angle=74;angle<=112;++angle)
   Require(std::abs(forwardLift(angle)-89)<.01,"plane hinge lost forward clearance across a sprint pose");
 Reject(poseAliases+planeRule+"limits=0,50\n");
 auto differentParent=poseAliases;
 differentParent.replace(differentParent.find("Root/Pelvis/Guide"),17,"Root/Other/Guide");
 Reject(differentParent+planeRule);
 const std::string script=scriptV1Header+R"ini([ParameterStyle]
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
 Reject("[Mod]\ncontrols=ini\nscript_version=4\n");
 Reject(scriptV1Header+"[RuleBad]\non=key.press(F7)\nwhen=event.new == 2\ndo=play Spin\n");
 Reject(scriptV1Header+"[ActionBad]\ncode=if event.old == 1\n    play Spin\n    endif\n");
 // script_version=1 stays compatible with v2.0.25 and rejects v2-only syntax.
 Reject(scriptV1Header+"[ParameterA]\nvariable=$a\nvalue=clamp(1, 0, 2)\n");
 Reject(scriptV1Header+"[ParameterA]\nvariable=$a\ndefault=0\n[ActionBad]\ncode=\n    let x = 1\n    $a = x\n");
 Reject(scriptV1Header+"[SkeletonRig]\ntype=skeleton\npath=rig.effres\n[BoneA]\nskeleton=SkeletonRig\npath=Root/A\n");
 Reject(scriptV1Header+"[TimelineBad]\nclips=Spin,Spin\n");
 Reject(scriptV1Header+"[ParameterA]\nvariable=$a\ndefault=0\n[RuleBad]\non=parameter.changed($a)\nwhen=event.source == \"panel\"\ndo=$a = 1\n");
 // Guard condition and body cannot interfere via unmatched else/endif; keywords cannot be let names.
 Reject(scriptHeader+"[ParameterA]\nvariable=$a\ndefault=0\n[RuleHijack]\non=key.press(F7)\nwhen=$a == 1\ndo=\n    else\n    $a = 2\n");
 Reject(scriptHeader+"[ParameterA]\nvariable=$a\ndefault=0\n[RuleHijackEnd]\non=key.press(F7)\nwhen=$a == 1\ndo=\n    endif\n    $a = 2\n    if $a == 0\n");
 Reject(scriptHeader+"[ParameterA]\nvariable=$a\ndefault=0\n[ActionBadLocal]\ncode=\n    let if = 1\n    $a = 1\n");
 Reject(scriptHeader+"[ParameterA]\nvariable=$a\ndefault=0\n[RuleEv]\non=parameter.changed($a)\ndo=$a = event.new\n[EventBad]\nkey=F7\naction=RuleEv\n");
 // Tab whitespace after statement keywords and builtin math in UI/Part visible under v2.
 {
   EiemVariables tabValues;
   auto tabProg=Build(scriptHeader+"[ParameterA]\nvariable=$a\ndefault=0\nmin=0\nmax=2\npublic=true\n"
     "[ActionTab]\ncode=\n\tlet\tx = clamp($a, 0, 1)\n\tif\tx == 0\n\t\t$a = 1\n\tendif\n"
     "[UIA]\ntype=slider\nvariable=$a\nvisible=min($a, 1) >= 0\n",tabValues);
   Require(P::Execute(*tabProg,"ActionTab",tabValues,0).updates.at("$a")==1,"Tab-separated v2 script failed");
 }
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
 const std::string sampledMaterial=R"ini([Mod]
controls=ini
script_version=2
[MaterialCoat]
path=materials/coat.effres
[ParameterPulse]
variable=$pulse
default=0
min=0
max=1
[Constants]
persist $speed=1
[AnimationPulse]
duration=1
speed_variable=$speed
speed=1
loop=false
autoplay=false
clock=clip
samples=ResourceSamples
track.0=$pulse
[RulePulse]
target=MaterialCoat
when=animation.sampled($pulse)
do=target.float._Emission = $pulse
[RuleTint]
target=MaterialCoat
do=target.color._Tint.r = 0.75
[RulePlay]
on=key.press(F7)
do=play Pulse
)ini";
 const auto readSampled=[](const std::string& text){return EiemAuthorControlsIni::Read(Ini(text),[](const auto&){
   EiemAuthorControlsIni::Samples samples;samples.scalar={{0,1}};return samples;
 },[](const auto&){return EiemAuthorResourceMetadata::Effect{};});};
 auto sampled=readSampled(sampledMaterial);
 Require(sampled.materialTracks.at("$binding_RulePulse").sampleVariable=="$pulse"&&sampled.materialAnimations.count("Pulse")&&
         sampled.materialTracks.at("$binding_RuleTint").sampleVariable.empty()&&
         !P::MaterialBinding(sampled.program.get(),"RulePulse"),"sampled and persistent Material Rules must stay distinct");
 auto fanOut=readSampled(sampledMaterial+
   "[MaterialTrim]\npath=materials/trim.effres\n"
   "[RuleTrim]\ntarget=MaterialTrim\nwhen=animation.sampled($pulse)\n"
   "do=target.float._Emission = $pulse\n");
 Require(fanOut.materialTracks.size()==3&&fanOut.materialAnimations.count("Pulse"),
         "one animation channel must drive all of its declared material targets");
 const std::string overflow=R"ini([Mod]
controls=ini
script_version=2
[ParameterFold]
variable=$fold
min=-1
max=1
[PartCoat]
mesh=MeshCoat
[RuleFold]
target=PartCoat
do=target.shape.Fold = $fold * 1e37
)ini";
 auto shapes=readSampled(overflow);
 auto shapeValues=shapes.defaults;
 shapeValues["$fold"]=-1;
 bool shapeRejected=false;
 try{P::Evaluate(*shapes.program,shapeValues);}catch(const std::exception& e){
   shapeRejected=std::string(e.what()).find("RuleFold")!=std::string::npos;
 }
 Require(shapeRejected,"shape Rule may overflow Unity's percent weight");
 auto noSamples=sampledMaterial;
 noSamples.erase(noSamples.find("[AnimationPulse]"),noSamples.find("[RulePulse]")-noSamples.find("[AnimationPulse]"));
 noSamples.erase(noSamples.find("[RulePlay]"));
 bool unsampled=false;try{readSampled(noSamples);}catch(const std::exception& e){unsampled=std::string(e.what()).find("no Animation samples")!=std::string::npos;}
 Require(unsampled,"a sampled material Rule without matching animation must fail validation");
 const auto dissolveBytes=Read(std::filesystem::path("examples/EFF-Functions/Outfit-Dissolve/mod.ini"));
 const auto weatherBytes=Read(std::filesystem::path("examples/EFF-Functions/Character-Weather/mod.ini"));
 const auto physicsBytes=Read(std::filesystem::path("examples/EFF-Functions/Secondary-Physics/mod.ini"));
 const auto mmdCoreBytes=Read(std::filesystem::path("examples/EFF-Functions/MMD-Core/mod.ini"));
 const auto skirtAuxBytes=Read(std::filesystem::path("examples/EFF-Functions/Skirt-Auxiliary/mod.ini"));
 EiemVariables dissolveValues,weatherValues,globalValues,mmdCoreValues,skirtAuxValues;
 const auto dissolveText=std::string(dissolveBytes.begin(),dissolveBytes.end());
 const auto weatherText=std::string(weatherBytes.begin(),weatherBytes.end());
 const auto exampleText=std::string(physicsBytes.begin(),physicsBytes.end());
 const auto mmdCoreText=std::string(mmdCoreBytes.begin(),mmdCoreBytes.end());
 const auto skirtAuxText=std::string(skirtAuxBytes.begin(),skirtAuxBytes.end());
 const auto dissolveProg=Build(dissolveText,dissolveValues);
 const auto weatherProg=Build(weatherText,weatherValues);
 const auto global=Build(exampleText,globalValues);
 const auto mmdCore=Build(mmdCoreText,mmdCoreValues);
 const auto skirtAux=Build(skirtAuxText,skirtAuxValues);
 Require(dissolveProg->dissolves.size()==1&&weatherProg->surfaces.size()==2&&global->globalCloths.size()==1,
         "modular EFF-Functions packs must compile dissolve, weather, and secondary physics independently");
 Require(mmdCore->rigProfiles.size()==4&&mmdCore->actorSlots.size()==9&&mmdCore->stages.size()==7&&
         mmdCore->globalBonePoses.empty(),
         "modular EFF-Functions/MMD-Core pack must compile global rig profiles and 1-7 actor slots/stages cleanly");
 Require(skirtAux->globalBonePoses.size()==1&&skirtAux->globalBonePoses.front().skirtCapsule.has_value(),
         "standalone EFF-Functions/Skirt-Auxiliary pack must compile global skirt_capsule solver rule");
 for(const auto& [sid,st]:mmdCore->stages)
   Require(st.global&&st.mode==P::Program::Stage::Mode::Replace,"MMD-Core global stages must default to replace mode");
 const auto& dissolve=dissolveProg->dissolves.front();
 const auto& dissolveParameter=dissolveProg->parameters.at("$dissolve_enabled");
 Require(dissolve.enabled&&dissolve.enabled->Evaluate(dissolveValues)==1&&
         dissolveParameter.persistent&&dissolveParameter.type==P::Type::Boolean,
         "Outfit-Dissolve pack must expose persistent dissolve switch");
 auto invalidDissolve=dissolveText;
 const std::string dissolveCondition="enabled=$dissolve_enabled";
 invalidDissolve.replace(invalidDissolve.find(dissolveCondition),dissolveCondition.size(),"enabled=$missing");
 Reject(invalidDissolve);
 auto previousDissolve=dissolveText;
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
 {
   EiemVariables faceValues;
   const std::string faceLogicIni=
     "[Mod]\nformat=3\nid=FaceLogic\ntype=logic\ncontrols=ini\nscript_version=2\n\n"
     "[ParameterSmile]\nvariable=$smile\ntype=float\ndefault=0.8\nmin=0\nmax=1\npublic=true\n\n"
     "[ParameterPreset]\nvariable=$use_preset\ntype=bool\ndefault=true\npublic=true\n\n"
     "[RuleEyeSmile]\nscope=global\ntarget=game.character.face\nmatch=endminf, chr_0005_chen\nmode=override\npriority=10\n"
     "when=$smile > 0\ndo=\n    let s = clamp($smile, 0, 1)\n    target.face.eye_happy_m_ctrl = s\n\n"
     "[RulePresetHappy]\nscope=global\ntarget=game.character.face\nmatch=*\nmode=replace\npriority=20\n"
     "when=$use_preset\ndo=expression emotion_happy_01 0.75\n\n"
     "[RuleAdditiveMouth]\nscope=global\ntarget=game.character.face\nmode=additive\npriority=5\n"
     "do=target.face.mouth_a_normal_ctrl = 0.4\n";
   const auto faceProg=Build(faceLogicIni,faceValues);
   Require(faceProg->faceRules.size()==3,"global face rules failed to compile");
   const auto findRule=[&](const std::string& id)->const P::FaceRule&{
     for(const auto& r:faceProg->faceRules)if(r.id==id)return r;
     throw std::runtime_error("missing face rule: "+id);
   };
   const auto& eyeRule=findRule("RuleEyeSmile");
   Require(eyeRule.global&&eyeRule.kind==P::FaceRule::Kind::Control&&eyeRule.mode==P::FaceRule::Mode::Override&&
           eyeRule.control=="eye_happy_m_ctrl"&&eyeRule.priority==10&&
           eyeRule.MatchesCharacter("endminf")&&eyeRule.MatchesCharacter("chr_0003_endminf")&&
           eyeRule.MatchesCharacter("chen")&&!eyeRule.MatchesCharacter("mifu")&&
           std::abs(eyeRule.value.Evaluate(faceValues)-0.8)<1e-6,"global control face rule mismatch");
   const auto& presetRule=findRule("RulePresetHappy");
   Require(presetRule.global&&presetRule.kind==P::FaceRule::Kind::Expression&&presetRule.mode==P::FaceRule::Mode::Replace&&
           presetRule.expression=="emotion_happy_01"&&presetRule.priority==20&&
           presetRule.MatchesCharacter("anychar")&&std::abs(presetRule.value.Evaluate(faceValues)-0.75)<1e-6,
           "global expression face rule mismatch");
   const auto& addRule=findRule("RuleAdditiveMouth");
   Require(addRule.mode==P::FaceRule::Mode::Additive&&addRule.control=="mouth_a_normal_ctrl"&&
           std::abs(addRule.value.Evaluate(faceValues)-0.4)<1e-6,"additive face rule mismatch");
   EiemVariables modFaceValues;
   const std::string modFaceIni=
     "[Mod]\nformat=3\nid=FaceMod\ncontrols=ini\nscript_version=2\n\n"
     "[ParameterHappy]\nvariable=$happy\ntype=float\ndefault=0.5\nmin=0\nmax=1\n\n"
     "[RuleModFace]\ntarget=game.character.face\nmode=override\ndo=target.face.mouth_happy_m_ctrl = $happy\n\n"
     "[RuleModPreset]\ntarget=game.character.face\ndo=expression assets/beyond/dynamicassets/gamedata/skeletalmorph/skeletalmorphanim/pose/pose_smile.asset\n";
   const auto modFace=Build(modFaceIni,modFaceValues);
   Require(modFace->faceRules.size()==2&&!modFace->faceRules[0].global&&!modFace->faceRules[1].global,
           "mod-scoped face rules failed to compile");
   // Reject invalid face rule forms
   Reject("[Mod]\nformat=3\nid=BadFaceV1\ntype=logic\ncontrols=ini\nscript_version=1\n\n"
          "[RuleF]\nscope=global\ntarget=game.character.face\ndo=target.face.eye_happy_m_ctrl = 1\n");
   Reject("[Mod]\nformat=3\nid=BadFaceScope\ncontrols=ini\nscript_version=2\n\n"
          "[RuleF]\nscope=global\ntarget=game.character.face\ndo=target.face.eye_happy_m_ctrl = 1\n");
   Reject("[Mod]\nformat=3\nid=BadFaceModMatch\ncontrols=ini\nscript_version=2\n\n"
          "[RuleF]\ntarget=game.character.face\nmatch=endminf\ndo=target.face.eye_happy_m_ctrl = 1\n");
   Reject("[Mod]\nformat=3\nid=BadFaceCtrl\ncontrols=ini\nscript_version=2\n\n"
          "[RuleF]\ntarget=game.character.face\ndo=target.face.invalid_ctrl = 1\n");
   Reject("[Mod]\nformat=3\nid=BadFaceMode\ncontrols=ini\nscript_version=2\n\n"
          "[RuleF]\ntarget=game.character.face\nmode=multiply\ndo=target.face.eye_happy_m_ctrl = 1\n");
   Reject("[Mod]\nformat=3\nid=BadFaceExpr\ncontrols=ini\nscript_version=2\n\n"
          "[RuleF]\ntarget=game.character.face\ndo=expression ../escape\n");
   Reject("[Mod]\nformat=3\nid=BadFaceEvent\ncontrols=ini\nscript_version=2\n\n"
          "[RuleF]\non=key.press(F7)\ntarget=game.character.face\ndo=target.face.eye_happy_m_ctrl = 1\n");
   // Verify [Timeline] allows pairing 1 DrivesGameRig body clip + 1 faceTracks-only clip
   EiemDirectory::Package timelinePkg;
   timelinePkg.id="TimelineFacePair";
   auto tlProg=std::make_shared<P::Program>();
   tlProg->scriptVersion=2;
   auto makeClip=[](const std::string& id,bool body,bool face){
     EiemDirectory::ShapeAnimation c;
     c.id=id;c.duration=1.0;c.speed=1.0;c.speedVariable="$sp_"+id;c.loop=false;
     if(body){c.clipClock=true;c.boneTracks.push_back({"Skel","Root/Head",{{0,0,0,0,0,0,1,1,1,1},{0,0,0,0,0,0,1,1,1,1}},0});}
     if(face){c.faceTracks.push_back({"Skel","eye_happy_m_L_ctrl",{0.f,1.f},0});}
     return c;
   };
   timelinePkg.shapeAnimations.emplace("Body",makeClip("Body",true,false));
   timelinePkg.shapeAnimations.emplace("Face",makeClip("Face",false,true));
   timelinePkg.shapeAnimations.emplace("Face2",makeClip("Face2",false,true));
   tlProg->timelines.emplace("TimelinePair",P::Program::Timeline{{"Body","Face"},false});
   timelinePkg.program=tlProg;
   EiemShapeAnimation::Player player;
   player.Prepare(timelinePkg);
   player.PlayTimeline(timelinePkg,"TimelinePair");
   Require(player.clips.at("Body").playing&&player.clips.at("Face").playing&&
           player.gameClip=="Body"&&player.faceClip=="Face","Timeline failed to pair body and face clips");
   auto tlProgBad=std::make_shared<P::Program>(*tlProg);
   tlProgBad->timelines.emplace("TimelineTwoFaces",P::Program::Timeline{{"Face","Face2"},false});
   timelinePkg.program=tlProgBad;
   bool rejectedTwoFaces=false;
   try{EiemShapeAnimation::Player badPlayer;badPlayer.Prepare(timelinePkg);}catch(const std::exception&){rejectedTwoFaces=true;}
   Require(rejectedTwoFaces,"Timeline accepted two competing faceTracks clips");

   // Verify runtime.story_active in global bone_pose rules, composable Stage policies, and INI scope=actions host panel.
   {
     EiemVariables v3Vals;
     const std::string v3Ini=
       "[Mod]\nformat=3\nid=LogicHostTest\ntype=logic\ncontrols=ini\nscript_version=3\n\n"
       "[ParameterOn]\nvariable=$on\ntype=bool\ndefault=true\npublic=true\n\n"
       "[ActorSlotLead]\nscope=global\ndefault=squad:0\n\n"
       "[StagePolicyDefault]\nscope=global\nmode=replace\nslots=ActorSlotLead\n\n"
       "[StagePolicyCustom]\nscope=global\nmode=replace\nmissing_lead=spawn\nin_story=yield\nallow_transform=true\nmax_groups=3\nslots=ActorSlotLead\n\n"
       "[RuleSkirtStory]\nscope=global\ntarget=game.character.bone_pose\nmatch.source=Bip001_R_Thigh\nmatch.target=EFF_Skirt_*\n"
       "when=$on && (!runtime.story_active && runtime.custom_animation)\nlimits=0,90\ndo=\n    target.rotation_offset = max(0, source.angle)\n\n"
       "[UIHost]\ntype=group\nscope=actions\nlabel=Actions Host\nexpanded=true\norder=0\n\n"
       "[UIPick]\ntype=action_selector\nparent=UIHost\norder=0\n\n"
       "[UIMode]\ntype=stage_mode_picker\nparent=UIHost\norder=1\n\n"
       "[UIGroups]\ntype=stage_groups\nparent=UIHost\nshow_camera=false\nshow_audio=false\nshow_mix=false\nshow_follow=false\norder=2\n\n"
       "[UICam]\ntype=stage_camera_toggle\nparent=UIHost\norder=3\n\n"
       "[UIFol]\ntype=stage_follow_toggle\nparent=UIHost\norder=4\n\n"
       "[UIAud]\ntype=stage_audio_controls\nparent=UIHost\norder=5\n\n"
       "[UIMix]\ntype=stage_audio_mix\nparent=UIHost\norder=6\n";
     const auto v3=Build(v3Ini,v3Vals);
     Require(v3->hasActionsHostUi,"hasActionsHostUi not set for scope=actions host");
     Require(v3->ui.at("UIHost").scope=="actions","UIHost scope mismatch");
     const auto& ug=v3->ui.at("UIGroups");
     Require(!ug.showCamera&&!ug.showAudio&&!ug.showMix&&!ug.showFollow&&ug.showProfile&&ug.showSpeed,
             "stage_groups display flags mismatch");
     const auto& stDef=v3->stages.at("StagePolicyDefault");
     Require(!stDef.explicitMissingLead&&!stDef.explicitInStory&&!stDef.explicitAllowTransform&&stDef.maxGroups==0,
             "default stage policy flags mismatch");
     Require(stDef.EffectiveMissingLead(true)==P::Program::Stage::MissingLead::Wait&&
             stDef.EffectiveMissingLead(false)==P::Program::Stage::MissingLead::Spawn&&
             stDef.EffectiveInStory(true)==P::Program::Stage::StoryPolicy::KeepLive&&
             stDef.EffectiveInStory(false)==P::Program::Stage::StoryPolicy::Yield&&
             !stDef.EffectiveAllowTransform(true)&&stDef.EffectiveAllowTransform(false),
             "default stage policy resolution mismatch");
     const auto& stCust=v3->stages.at("StagePolicyCustom");
     Require(stCust.explicitMissingLead&&stCust.explicitInStory&&stCust.explicitAllowTransform&&stCust.maxGroups==3,
             "explicit stage policy flags mismatch");
     Require(stCust.EffectiveMissingLead(true)==P::Program::Stage::MissingLead::Spawn&&
             stCust.EffectiveInStory(true)==P::Program::Stage::StoryPolicy::Yield&&
             stCust.EffectiveAllowTransform(true),
             "explicit stage policy override resolution mismatch");
     Require(v3->globalBonePoses.size()==1&&v3->globalBonePoses[0].ReadsStoryActive()&&
             v3->globalBonePoses[0].ReadsCustomAnimation(),
             "global bone pose rule did not record runtime.story_active");
     // Reject invalid composable stage policies & invalid scope=actions declarations.
     Reject("[Mod]\nformat=3\nid=BadSt1\ncontrols=ini\nscript_version=3\n[ActorSlotA]\ndefault=squad:0\n[StageA]\nslots=ActorSlotA\nmissing_lead=bogus\n");
     Reject("[Mod]\nformat=3\nid=BadSt2\ncontrols=ini\nscript_version=3\n[ActorSlotA]\ndefault=squad:0\n[StageA]\nslots=ActorSlotA\nin_story=bogus\n");
     // Verify max_groups=0 (unlimited) and large INI values (12, 64) are accepted, while negative / fractional are rejected.
     {
       EiemVariables mgVals;
       const auto mgProg=Build(
           "[Mod]\nformat=3\nid=MaxGrpOk\ncontrols=ini\nscript_version=3\n"
           "[ActorSlotA]\ndefault=squad:0\n"
           "[StageUnlimited]\nslots=ActorSlotA\nmax_groups=0\n"
           "[StageTwelve]\nslots=ActorSlotA\nmax_groups=12\n"
           "[StageMany]\nslots=ActorSlotA\nmax_groups=64\n",mgVals);
       Require(mgProg->stages.at("StageUnlimited").maxGroups==0&&
               mgProg->stages.at("StageTwelve").maxGroups==12&&
               mgProg->stages.at("StageMany").maxGroups==64,
               "unbounded/custom Stage max_groups parsing mismatch");
     }
     Reject("[Mod]\nformat=3\nid=BadSt3\ncontrols=ini\nscript_version=3\n[ActorSlotA]\ndefault=squad:0\n[StageA]\nslots=ActorSlotA\nmax_groups=-1\n");
     Reject("[Mod]\nformat=3\nid=BadSt4\ncontrols=ini\nscript_version=3\n[ActorSlotA]\ndefault=squad:0\n[StageA]\nslots=ActorSlotA\nmax_groups=1.5\n");
     Reject("[Mod]\nformat=3\nid=BadUiScopeNonLogic\ncontrols=ini\nscript_version=3\n[UIHost]\ntype=group\nscope=actions\n");
     Reject("[Mod]\nformat=3\nid=BadUiScopeChild\ntype=logic\ncontrols=ini\nscript_version=3\n[UIRoot]\ntype=group\n[UIChild]\ntype=group\nparent=UIRoot\nscope=actions\n");

     // Verify real examples/EFF-Functions/MMD-Core/mod.ini and Skirt-Auxiliary/mod.ini parse cleanly!
     std::ifstream mmdFile("examples/EFF-Functions/MMD-Core/mod.ini",std::ios::binary);
     if(mmdFile){
       std::ostringstream ss;ss<<mmdFile.rdbuf();
       EiemVariables mmdVals;
       const auto mmdProg=Build(ss.str(),mmdVals);
       Require(mmdProg->hasActionsHostUi,"MMD-Core missing scope=actions host UI");
       Require(mmdProg->globalBonePoses.empty(),"MMD-Core must not retain split skirt rules");
       Require(mmdProg->stages.at("StageMain").maxGroups==12,"MMD-Core StageMain maxGroups mismatch");
       Require(mmdProg->stages.at("StageSeptet").slots.size()==7,"MMD-Core StageSeptet 7-slot count mismatch");
     }
     std::ifstream skirtFile("examples/EFF-Functions/Skirt-Auxiliary/mod.ini",std::ios::binary);
     if(skirtFile){
       std::ostringstream ss;ss<<skirtFile.rdbuf();
       EiemVariables skirtVals;
       const auto skirtProg=Build(ss.str(),skirtVals);
       Require(skirtProg->hasActionsHostUi,"Skirt-Auxiliary missing scope=actions quick panel");
       Require(skirtProg->globalBonePoses.size()==1,"Skirt-Auxiliary rule count mismatch");
       const auto& r=skirtProg->globalBonePoses.front();
       Require(r.skirtCapsule.has_value(),"Skirt-Auxiliary must compile do=solve skirt_capsule");
       Require(r.skirtCapsule->followRatio&&r.skirtCapsule->leadIn&&r.skirtCapsule->clearanceShift&&
               r.skirtCapsule->ringCoupling&&r.skirtCapsule->chainDepth==1,
               "Skirt-Auxiliary must compile gly-style fixed-root skirt driver expressions");
       Require(r.ReadsStoryActive()&&r.ReadsCustomAnimation()&&r.ReadsTargetAuthoredPhysics(),
               "Skirt-Auxiliary rule missing story/custom/authored runtime inputs");
     }
     Reject("[Mod]\nformat=3\nid=BadCap1\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*skirt*\ncapsule.chain_depth=0\ndo=solve skirt_capsule\n");
     Reject("[Mod]\nformat=3\nid=BadCap2\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*skirt*\ncapsule.chain_depth=9\ndo=solve skirt_capsule\n");
     Reject("[Mod]\nformat=3\nid=BadCap3\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*skirt*\nwhen=source.angle > 5\ndo=solve skirt_capsule\n");
   }
 }
 bool failed=false;try{auto bad=P::Expression("1 / 0",{},"test");bad->Evaluate({});}catch(const std::exception&){failed=true;}Require(failed,"division zero accepted");
 std::cout<<"PASS control program: ordered actions, arithmetic, typed parameters, UI, cycles, material binding, face rules, timeline pairing, source preservation\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
