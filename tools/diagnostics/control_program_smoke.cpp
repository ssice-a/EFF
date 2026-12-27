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
align=right
parent=UIRoot
action=ActionToggle
)ini";
 EiemVariables values;auto p=Build(source,values);Require(P::Evaluate(*p,values).at("$result")==3,"derived evaluation");
 Require(p->ui.at("UIButton").alignRight&&!p->ui.at("UISwitch").alignRight,"UI alignment and default");
 EiemVariables alignValues;
 auto aligned=Build("[ParameterFlag]\nvariable=$flag\ntype=bool\npublic=true\n[UIFlag]\nvariable=$flag\nalign=right\n",alignValues);
 Require(aligned->ui.at("UIFlag").alignRight,"inferred checkbox alignment");
 Reject("[UIX]\ntype=text\nalign=right\n");
 Reject("[ParameterFlag]\nvariable=$flag\ntype=bool\npublic=true\n[UIFlag]\nvariable=$flag\nalign=center\n");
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
 const auto materialControlBytes=Read(std::filesystem::path("examples/EFF-Functions/Material-Control/mod.ini"));
 const auto physicsBytes=Read(std::filesystem::path("examples/EFF-Functions/Secondary-Physics/mod.ini"));
 const auto mmdCoreBytes=Read(std::filesystem::path("examples/EFF-Functions/MMD-Core/mod.ini"));
 const auto skirtAuxBytes=Read(std::filesystem::path("examples/EFF-Functions/Skirt-Auxiliary/mod.ini"));
 EiemVariables materialControlValues,globalValues,mmdCoreValues,skirtAuxValues;
 const auto materialControlText=std::string(materialControlBytes.begin(),materialControlBytes.end());
 const auto exampleText=std::string(physicsBytes.begin(),physicsBytes.end());
 const auto mmdCoreText=std::string(mmdCoreBytes.begin(),mmdCoreBytes.end());
 const auto skirtAuxText=std::string(skirtAuxBytes.begin(),skirtAuxBytes.end());
 const auto materialControlProg=Build(materialControlText,materialControlValues);
 const auto global=Build(exampleText,globalValues);
 const auto mmdCore=Build(mmdCoreText,mmdCoreValues);
 const auto skirtAux=Build(skirtAuxText,skirtAuxValues);
 Require(materialControlProg->dissolves.size()==1&&materialControlProg->rendererRules.size()==5&&global->globalCloths.size()==1,
         "modular EFF-Functions packs must compile Material-Control (dissolve + 3 weather + 2 batched body streak rules) and secondary physics");
 // Verify Material-Control unified renderer rules: zero live-target per-frame dynamic rules, structural _SDFLIGHTMAP/_SHADOW_LUT_TEX split, batched do= blocks, and $include_enemies default=false
 {
   for(const auto& r:materialControlProg->rendererRules){
     Require(!r.whereExpr||!r.whereExpr->usesDynamic,"Material-Control where= expressions must remain 100% structural (no per-frame dynamic reads)");
     Require(!r.whenExpr||!r.whenExpr->usesLiveTarget,"Material-Control when= must not trigger per-frame target material readbacks");
   }
   auto wetIt=std::find_if(materialControlProg->rendererRules.begin(),materialControlProg->rendererRules.end(),
     [](const auto& r){return r.id=="RuleCharacterWetness";});
   Require(wetIt!=materialControlProg->rendererRules.end(),"Material-Control must define RuleCharacterWetness");
   const auto& wetRule=*wetIt;
   Require(wetRule.whereExpr&&!wetRule.legacyCharacterDefault,"Material-Control must use explicit INI where= selector");
   const std::string enemyType="Enemy", charType="Character", abilityType="AbilityEntity", projType="Projectile";
   auto evalWhere=[&](const std::string& entType,bool isStage,bool hasProp,const char* shaderName,const EiemVariables& vars,bool allHasProp=true){
     struct Stub { bool hasProp, allHasProp; const char* shader; } st{hasProp,hasProp&&allHasProp,shaderName};
     EiemRendererQuery::EvalContext ctx;
     ctx.vars=&vars;ctx.user=&st;ctx.entityType=&entType;ctx.isStageSpawn=isStage;
     ctx.hasProperty=[](void* u,const std::string& p){return p=="_DisableRainEffectOnMaterial"&&static_cast<Stub*>(u)->hasProp;};
     ctx.allHasProperty=[](void* u,const std::string& p){return p=="_DisableRainEffectOnMaterial"&&static_cast<Stub*>(u)->allHasProp;};
     ctx.hasShader=[](void* u,const std::string& pat){return EiemRendererQuery::WildcardMatch(pat,static_cast<Stub*>(u)->shader);};
     return wetRule.whereExpr->EvalBool(ctx);
   };
   Require(materialControlValues.at("$include_enemies")==0.0,"$include_enemies must default to false");
   Require(evalWhere(charType,false,true,"HGRP/CharacterNPR",materialControlValues),"player character with weather prop must match");
   Require(!evalWhere(charType,false,true,"HGRP/CharacterNPR",materialControlValues,false),"partial-slot renderer without all_has_property must be excluded");
   Require(!evalWhere(enemyType,false,true,"HGRP/CharacterNPR",materialControlValues),"enemy must be excluded by default ($include_enemies=false)");
   Require(!evalWhere(abilityType,false,true,"HGRP/CharacterNPR",materialControlValues),"AbilityEntity must be excluded by where=");
   Require(!evalWhere(projType,false,true,"HGRP/CharacterNPR",materialControlValues),"Projectile must be excluded by where=");
   Require(evalWhere(charType,true,true,"HGRP/CharacterNPR",materialControlValues),"stage spawn with weather prop must share the exact same weather branch");
   Require(!evalWhere(charType,false,true,"HGRP/Lit",materialControlValues),"Lit shader renderer must be excluded by where=");
   Require(!evalWhere(charType,false,true,"HGRP/VFXBaseV2",materialControlValues),"VFX shader renderer must be excluded by where=");
   auto withEnemy=materialControlValues; withEnemy["$include_enemies"]=1;
   Require(evalWhere(enemyType,false,true,"HGRP/CharacterNPR",withEnemy),"$include_enemies=1 must include Enemy via INI");
   Require(evalWhere(charType,false,true,"HGRP/CharacterNPR",withEnemy),"$include_enemies=1 must still include Character");
   Require(!evalWhere(abilityType,false,true,"HGRP/CharacterNPR",withEnemy),"AbilityEntity must stay excluded even when $include_enemies=1");
   auto bodyIt=std::find_if(materialControlProg->rendererRules.begin(),materialControlProg->rendererRules.end(),
     [](const auto& r){return r.id=="RuleBodyRainFlow";});
   auto hasAct=[](const EiemControlRenderRules::RendererRule& r,EiemControlRenderRules::RendererRule::ActionKind k,
                  const std::string& prop,const std::string& sv={}){
     return std::any_of(r.actions.begin(),r.actions.end(),[&](const auto& a){
       return a.kind==k&&(prop.empty()||a.property==prop)&&(sv.empty()||a.stringValue==sv);
     });
   };
   using AK=EiemControlRenderRules::RendererRule::ActionKind;
   auto evalAct=[](const EiemControlRenderRules::RendererRule& r,AK k,const std::string& prop,unsigned comp,
                   const EiemVariables& vars,double& out){
     for(const auto& a:r.actions){
       if(a.kind==k&&a.property==prop&&a.component==comp&&a.valueExpr){
         EiemRendererQuery::EvalContext c;c.vars=&vars;
         out=a.valueExpr->EvalNumber(c);
         return true;
       }
     }
     return false;
   };
   Require(bodyIt!=materialControlProg->rendererRules.end()&&bodyIt->actions.size()==30&&
           hasAct(*bodyIt,AK::MaterialShader,"","HGRP/CharacterNPR")&&
           hasAct(*bodyIt,AK::MaterialKeyword,"_SILK_STOCKINGS")&&
           hasAct(*bodyIt,AK::MaterialKeyword,"_SHADOW_LUT_TEX")&&
           hasAct(*bodyIt,AK::MaterialKeyword,"_METALLICSPECGLOSSMAP")&&
           hasAct(*bodyIt,AK::MaterialKeyword,"_SPEC_RAMP_ON")&&
           hasAct(*bodyIt,AK::MaterialKeyword,"_STYLIZED_FRESNEL")&&
           hasAct(*bodyIt,AK::MaterialFloat,"_ShadowColorBrightness")&&
           hasAct(*bodyIt,AK::MaterialFloat,"_ShadowColorSaturation")&&
           hasAct(*bodyIt,AK::MaterialFloat,"_Metallic")&&
           hasAct(*bodyIt,AK::MaterialFloat,"_Specular")&&
           hasAct(*bodyIt,AK::MaterialFloat,"_EmissionBrightness")&&
           hasAct(*bodyIt,AK::MaterialFloat,"_EnableStylizedFresnel")&&
           hasAct(*bodyIt,AK::MaterialVectorComp,"_BaseColor")&&
           hasAct(*bodyIt,AK::MaterialColorComp,"_SilkStockingsColor"),
           "Material-Control must compile single batched blob-695 _SILK_STOCKINGS dielectric body streak rule (LUT path) with 30 actions");
   auto bodyAltIt=std::find_if(materialControlProg->rendererRules.begin(),materialControlProg->rendererRules.end(),
     [](const auto& r){return r.id=="RuleBodyAltRainSilk";});
   Require(bodyAltIt!=materialControlProg->rendererRules.end()&&bodyAltIt->actions.size()==28&&
           hasAct(*bodyAltIt,AK::MaterialShader,"","HGRP/CharacterNPR")&&
           hasAct(*bodyAltIt,AK::MaterialKeyword,"_SILK_STOCKINGS")&&
           hasAct(*bodyAltIt,AK::MaterialKeyword,"_METALLICSPECGLOSSMAP")&&
           hasAct(*bodyAltIt,AK::MaterialKeyword,"_SPEC_RAMP_ON")&&
           hasAct(*bodyAltIt,AK::MaterialKeyword,"_STYLIZED_FRESNEL")&&
           hasAct(*bodyAltIt,AK::MaterialFloat,"_ShadowColorBrightness")&&
           hasAct(*bodyAltIt,AK::MaterialFloat,"_Metallic")&&
           hasAct(*bodyAltIt,AK::MaterialFloat,"_Specular")&&
           hasAct(*bodyAltIt,AK::MaterialFloat,"_EmissionBrightness")&&
           hasAct(*bodyAltIt,AK::MaterialFloat,"_EnableStylizedFresnel")&&
           hasAct(*bodyAltIt,AK::MaterialVectorComp,"_BaseColor")&&
           hasAct(*bodyAltIt,AK::MaterialColorComp,"_SilkStockingsColor"),
           "Material-Control must compile single batched blob-695 _SILK_STOCKINGS dielectric body streak rule (non-LUT path) with 28 actions");
   // Verify pure dielectric water-film curve across $body_streak_level = 0, 1, 2 (eliminates metallic HDR skin bright spots).
   for(int lvl=0;lvl<=2;++lvl){
     auto lv=materialControlValues;lv["$body_streak_level"]=double(lvl);
     double met=-1,spec=-1,baseR=-1,baseA=-1,emiss=-1,fres=-1,specMap=-1,specRamp=-1;
     Require(evalAct(*bodyIt,AK::MaterialFloat,"_Metallic",0,lv,met)&&std::abs(met-0.0)<1e-6&&
             evalAct(*bodyIt,AK::MaterialFloat,"_Specular",0,lv,spec)&&std::abs(spec-(0.45+lvl*0.30))<1e-6&&
             evalAct(*bodyIt,AK::MaterialVectorComp,"_BaseColor",0,lv,baseR)&&std::abs(baseR-(0.98-lvl*0.01))<1e-6&&
             evalAct(*bodyIt,AK::MaterialVectorComp,"_BaseColor",3,lv,baseA)&&std::abs(baseA-0.0)<1e-6&&
             evalAct(*bodyIt,AK::MaterialFloat,"_EmissionBrightness",0,lv,emiss)&&std::abs(emiss-0.0)<1e-6&&
             evalAct(*bodyIt,AK::MaterialFloat,"_EnableStylizedFresnel",0,lv,fres)&&std::abs(fres-0.0)<1e-6&&
             evalAct(*bodyIt,AK::MaterialKeyword,"_METALLICSPECGLOSSMAP",0,lv,specMap)&&std::abs(specMap-0.0)<1e-6&&
             evalAct(*bodyIt,AK::MaterialKeyword,"_SPEC_RAMP_ON",0,lv,specRamp)&&std::abs(specRamp-0.0)<1e-6,
             "RuleBodyRainFlow must evaluate pure dielectric water-film parameters across levels 0..2");
   }
   struct KwStub { bool sdf, lut; bool inCutscene; bool raining; };
   auto evalBodyRule=[&](const auto& rule,bool hasSdf,bool hasLut,const std::string& src="part",const std::string& code="chr_0003_endminf",const std::string& entType="Character",int layer=0){
     KwStub st{hasSdf,hasLut,false,true};
     EiemRendererQuery::EvalContext ctx;
     const std::string skinShader="HGRP/CharacterNPR_Skin";
     ctx.vars=&materialControlValues;ctx.entityType=&entType;ctx.entityCode=&code;ctx.source=&src;ctx.shader=&skinShader;ctx.layer=layer;ctx.user=&st;
     ctx.hasProperty=[](void*,const std::string& p){return p=="_DisableRainEffectOnMaterial";};
     ctx.allHasProperty=[](void*,const std::string& p){return p=="_DisableRainEffectOnMaterial";};
     ctx.hasKeyword=[](void* u,const std::string& kw){
       const auto* s=static_cast<const KwStub*>(u);
       if(kw=="_SDFLIGHTMAP")return s->sdf;
       if(kw=="_SHADOW_LUT_TEX")return s->lut;
       return false;
     };
     return rule.whereExpr->EvalBool(ctx);
   };
   auto evalBodyWhen=[&](const auto& rule,bool inCutscene,bool raining){
     KwStub st{false,true,inCutscene,raining};
     EiemRendererQuery::EvalContext ctx;
     ctx.vars=&materialControlValues;ctx.user=&st;
     ctx.readGameState=[](void* u,EiemRendererQuery::GameStateKind k)->double{
       const auto* s=static_cast<const KwStub*>(u);
       if(k==EiemRendererQuery::GameStateKind::InCutscene)return s->inCutscene?1.0:0.0;
       if(k==EiemRendererQuery::GameStateKind::WeatherRaining)return s->raining?1.0:0.0;
       return 0.0;
     };
     return rule.whenExpr->EvalBool(ctx);
   };
   Require(evalBodyRule(*bodyIt,false,true),"Body with _SHADOW_LUT_TEX must match blob-695 LUT-replacement rule");
   Require(!evalBodyRule(*bodyIt,false,true,"part","chr_0017_yvonne","AbilityEntity"),"AbilityEntity must be excluded from blob-695 Cloth swap");
   Require(!evalBodyRule(*bodyIt,false,true,"ui"),"UI model Body must be excluded from blob-695 Cloth swap");
   Require(!evalBodyRule(*bodyIt,false,true,"part","chr_0003_endminf","Character",13),"Layer 13 CharUI Body must be excluded from blob-695 Cloth swap");
   Require(!evalBodyRule(*bodyIt,false,true,"timeline"),"Timeline cutscene Body must be excluded from blob-695 Cloth swap");
   Require(!evalBodyRule(*bodyIt,false,true,"performance"),"Performance cutscene Body must be excluded from blob-695 Cloth swap");
   Require(!evalBodyRule(*bodyIt,false,true,"helper","chr_0003_endminf_uimodel(Clone)"),"Helper-spawned uimodel Body must be excluded from blob-695 Cloth swap");
   Require(!evalBodyRule(*bodyIt,true,true),"Face with _SDFLIGHTMAP must be excluded from blob-695 LUT rule");
   Require(!evalBodyRule(*bodyIt,false,false),"Body without _SHADOW_LUT_TEX must not match blob-695 LUT rule");
   Require(evalBodyRule(*bodyAltIt,false,false),"Body without _SHADOW_LUT_TEX must match blob-695 alt rule");
   Require(!evalBodyRule(*bodyAltIt,false,false,"ui"),"UI model Body without LUT must be excluded from blob-695 Cloth swap");
   Require(!evalBodyRule(*bodyAltIt,false,false,"part","chr_0003_endminf","Character",13),"Layer 13 CharUI Body without LUT must be excluded from blob-695 Cloth swap");
   Require(!evalBodyRule(*bodyAltIt,false,false,"timeline"),"Timeline cutscene Body without LUT must be excluded from blob-695 Cloth swap");
   Require(!evalBodyRule(*bodyAltIt,false,false,"performance"),"Performance cutscene Body without LUT must be excluded from blob-695 Cloth swap");
   Require(!evalBodyRule(*bodyAltIt,false,true),"Body with _SHADOW_LUT_TEX must not match blob-695 alt rule");
   Require(!evalBodyRule(*bodyAltIt,true,false),"Face with _SDFLIGHTMAP must be excluded from blob-695 alt rule");
   Require(evalBodyWhen(*bodyIt,false,true)&&!evalBodyWhen(*bodyIt,true,true)&&
           evalBodyWhen(*bodyAltIt,false,true)&&!evalBodyWhen(*bodyAltIt,true,true),
           "Body blob-695 rules must suspend during cutscenes (!game.in_cutscene)");
   // Verify semicolon-separated batch do=, 3/4-component color/vector with nested clamp(), and arity rejection.
   {
     EiemVariables batchVals;
     const auto batchProg=Build(
       "[Mod]\nformat=3\nid=BatchMatTest\ntype=logic\ncontrols=ini\nscript_version=3\n"
       "[ParameterGain]\nvariable=$gain\ntype=float\ndefault=0.5\n"
       "[RuleBatch]\nscope=global\ntarget=game.renderers\nwhere=target.shader == \"HGRP/Test\"\n"
       "do=target.material.float._A = clamp($gain, 0, 1); target.material.color._Col = clamp($gain, 0, 1), 0.25, 0.5; "
       "target.material.vector._Vec = 1, 2, clamp($gain * 4, 0, 3), 4\n",batchVals);
     Require(batchProg->rendererRules.size()==1&&batchProg->rendererRules[0].actions.size()==8,
             "semicolon + 3/4-component color/vector batch expansion mismatch");
     const auto& acts=batchProg->rendererRules[0].actions;
     EiemRendererQuery::EvalContext bctx;bctx.vars=&batchVals;
     Require(acts[0].kind==AK::MaterialFloat&&acts[0].property=="_A"&&std::abs(acts[0].valueExpr->EvalNumber(bctx)-0.5)<1e-6&&
             acts[1].kind==AK::MaterialColorComp&&acts[1].component==0&&std::abs(acts[1].valueExpr->EvalNumber(bctx)-0.5)<1e-6&&
             acts[2].kind==AK::MaterialColorComp&&acts[2].component==1&&std::abs(acts[2].valueExpr->EvalNumber(bctx)-0.25)<1e-6&&
             acts[3].kind==AK::MaterialColorComp&&acts[3].component==2&&std::abs(acts[3].valueExpr->EvalNumber(bctx)-0.5)<1e-6&&
             acts[4].kind==AK::MaterialVectorComp&&acts[4].component==0&&std::abs(acts[4].valueExpr->EvalNumber(bctx)-1.0)<1e-6&&
             acts[6].kind==AK::MaterialVectorComp&&acts[6].component==2&&std::abs(acts[6].valueExpr->EvalNumber(bctx)-2.0)<1e-6&&
             acts[7].kind==AK::MaterialVectorComp&&acts[7].component==3&&std::abs(acts[7].valueExpr->EvalNumber(bctx)-4.0)<1e-6,
             "batched color/vector action evaluation mismatch");
     Reject("[Mod]\nformat=3\nid=BadArity2\ntype=logic\ncontrols=ini\nscript_version=3\n"
            "[RuleBad]\nscope=global\ntarget=game.renderers\ndo=target.material.color._Col = 1, 2\n");
     Reject("[Mod]\nformat=3\nid=BadArity5\ntype=logic\ncontrols=ini\nscript_version=3\n"
            "[RuleBad]\nscope=global\ntarget=game.renderers\ndo=target.material.vector._Vec = 1, 2, 3, 4, 5\n");
   }
 }
 Require(mmdCore->rigProfiles.size()==4&&mmdCore->actorSlots.size()==9&&mmdCore->stages.size()==7&&
         mmdCore->globalBonePoses.empty(),
         "modular EFF-Functions/MMD-Core pack must compile global rig profiles and 1-7 actor slots/stages cleanly");
 Require(skirtAux->globalBonePoses.size()==5&&skirtAux->globalBonePoses.front().chainPose.has_value(),
         "standalone EFF-Functions/Skirt-Auxiliary pack must compile global chain_pose solver rules");
 for(const auto& [sid,st]:mmdCore->stages)
   Require(st.global&&st.mode==P::Program::Stage::Mode::Replace,"MMD-Core global stages must default to replace mode");
 const auto& dissolve=materialControlProg->dissolves.front();
 const auto& dissolveParameter=materialControlProg->parameters.at("$dissolve_enabled");
 Require(dissolve.enabled&&dissolve.enabled->Evaluate(materialControlValues)==1&&
         dissolveParameter.persistent&&dissolveParameter.type==P::Type::Boolean,
         "Material-Control pack must expose persistent dissolve switch");
 auto invalidDissolve=materialControlText;
 const std::string dissolveCondition="enabled=$dissolve_enabled";
 invalidDissolve.replace(invalidDissolve.find(dissolveCondition),dissolveCondition.size(),"enabled=$missing");
 Reject(invalidDissolve);
 auto previousDissolve=materialControlText;
 previousDissolve.replace(previousDissolve.find(dissolveCondition),dissolveCondition.size(),"");
 EiemVariables previousDissolveValues;
 Require(!Build(previousDissolve,previousDissolveValues)->dissolves.front().enabled,
         "a transition with no enable condition must stay unconditional");
 const auto& route=global->globalCloths.front();
 Require(route.id=="RuleSecondaryPhysics"&&route.paths.size()==30&&
         std::count(route.paths.begin(),route.paths.end(),"**/Bip001_Spine2/xiong_L_0_skin_jnt")==1&&
         std::count(route.paths.begin(),route.paths.end(),"**/Bip001_Spine2/breast_L_01_jnt/breast_L_02_jnt")==1,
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
       Require(skirtProg->colliders.size()==13,"Skirt-Auxiliary must declare all 13 body [Collider*] sections in INI");
       Require(skirtProg->chainDrivers.size()==2&&skirtProg->chainDrivers.count("ChainDriverLegs")&&
               skirtProg->chainDrivers.count("ChainDriverArms"),
               "Skirt-Auxiliary must declare ChainDriverLegs and ChainDriverArms in INI");
       Require(skirtProg->globalBonePoses.size()==5,"Skirt-Auxiliary universal chain_pose rule count mismatch");
       const auto& r0=skirtProg->globalBonePoses.front();
       Require(r0.chainPose.has_value(),"Skirt-Auxiliary primary rule must compile do=solve chain_pose");
       Require(r0.chainPose->maxDepth==10&&r0.chainPose->colliderDepth==-1&&
               r0.chainPose->postClothClamp&&
               r0.chainPose->driverIds.size()==1&&r0.chainPose->driverIds[0]=="ChainDriverLegs"&&
               r0.chainPose->colliderIds.size()==8&&r0.chainPose->groundEnabled&&
               r0.chainPose->anchorBones.size()==4&&!r0.chainPose->scaleRefA.empty()&&
               r0.chainPose->gravity&&r0.chainPose->driverWeight&&r0.chainPose->ringCoupling&&
               r0.chainPose->postSmoothing&&r0.chainPose->maxAngularSpeed,
               "Skirt-Auxiliary primary chain_pose config mismatch");
       Require(r0.ReadsStoryActive()&&r0.ReadsCustomAnimation()&&r0.priority<0,
               "Skirt-Auxiliary rule must gate on custom_animation/story_active and use negative fallback priority");
       Require(skirtVals.at("$rig_global_always")==0.0&&skirtVals.at("$rig_custom_anim_only")==1.0&&
               skirtVals.at("$rig_authored_phys_always")==0.0,
               "Skirt-Auxiliary dual-mode defaults must be custom-anim-only (zero open-world overhead)");
       bool hasHair=false,hasCoat=false,hasSleeve=false,hasPelvisFallback=false;
       for(const auto& r:skirtProg->globalBonePoses){
         Require(r.chainPose.has_value(),"all Skirt-Auxiliary rules must use chain_pose");
         Require(r.ReadsCustomAnimation()&&r.ReadsStoryActive()&&r.priority<0,
                 "all Skirt-Auxiliary fallback rules must gate on custom_animation/story_active and use negative priority ("+r.id+")");
         if(r.id=="RuleHairChainGlobal"){
           hasHair=true;
           Require(r.chainPose->clothOnly&&r.chainPose->anchorBones.size()==2&&
                   r.chainPose->driverIds.empty()&&r.chainPose->colliderIds.size()==4&&
                   r.chainPose->colliderDepth==2&&r.chainPose->minLinks==4&&r.ReadsTargetInClothChain(),
                   "RuleHairChainGlobal config mismatch");
         }else if(r.id=="RuleCoatCapeChainGlobal"){
           hasCoat=true;
           Require(r.chainPose->clothOnly&&r.chainPose->driverIds.size()==1&&
                   r.chainPose->driverIds[0]=="ChainDriverLegs"&&
                   r.chainPose->colliderIds.size()==8&&r.chainPose->colliderDepth==-1&&
                   r.chainPose->postClothClamp&&
                   r.ReadsTargetInClothChain(),
                   "RuleCoatCapeChainGlobal config mismatch");
         }else if(r.id=="RuleSleeveRibbonTailGlobal"){
           hasSleeve=true;
           Require(r.chainPose->clothOnly&&r.chainPose->driverIds.empty()&&
                   r.chainPose->colliderIds.size()==4&&r.chainPose->colliderDepth==2&&
                   r.chainPose->allowUnanchored&&r.ReadsTargetInClothChain(),
                   "RuleSleeveRibbonTailGlobal config mismatch");
         }else if(r.id=="RulePelvisClothFallback"){
           hasPelvisFallback=true;
           Require(r.chainPose->clothOnly&&r.chainPose->anchorBones.size()==3&&
                   r.chainPose->colliderIds.size()==8&&r.chainPose->colliderDepth==-1&&
                   r.chainPose->postClothClamp&&
                   r.ReadsTargetInClothChain(),"RulePelvisClothFallback config mismatch");
         }
         Require(r.condition!=nullptr&&r.ReadsStoryActive(),"Skirt-Auxiliary rule missing story_active gate");
         auto buildSlots=[&](bool storyActive,bool customAnim,bool authoredPhys,bool inCloth){
           std::vector<double> slots(r.InputCount()+r.parameters.size(),0.0);
           size_t sc=0;
           for(size_t bit=0;bit<EiemControlProgram::GlobalBoneInputs.size();++bit){
             if(!(r.reads&(1u<<bit))) continue;
             if(bit==9) slots[sc]=customAnim?1.0:0.0;
             else if(bit==10) slots[sc]=authoredPhys?1.0:0.0;
             else if(bit==11) slots[sc]=storyActive?1.0:0.0;
             else if(bit==12) slots[sc]=inCloth?1.0:0.0;
             ++sc;
           }
           for(size_t pi=0;pi<r.parameters.size();++pi){
             if(auto it=skirtVals.find(r.parameters[pi]);it!=skirtVals.end()) slots[sc+pi]=it->second;
           }
           return slots;
         };
         auto evalRule=[&](bool storyActive,bool customAnim,bool authoredPhys,bool inCloth)->double{
           return r.condition->EvaluateSlots(buildSlots(storyActive,customAnim,authoredPhys,inCloth));
         };
         Require(evalRule(true,true,true,true)==0.0,"Skirt-Auxiliary rule fired during story_active=1 ("+r.id+")");
         Require(evalRule(false,true,false,true)==1.0,"Skirt-Auxiliary rule failed to fire during custom_animation=1 ("+r.id+")");
         Require(evalRule(false,false,false,true)==0.0,"Skirt-Auxiliary rule fired outside custom_animation by default ("+r.id+")");
         Require(evalRule(false,false,true,true)==0.0,"Skirt-Auxiliary rule fired outside custom_animation even on authored_physics by default ("+r.id+")");
         // Verify global mode ($rig_global_always=1) fires outside custom_animation while still yielding to story_active=1!
         {
           auto globalSlots=buildSlots(false,false,false,true);
           for(size_t pi=0;pi<r.parameters.size();++pi)
             if(r.parameters[pi]=="$rig_global_always") globalSlots[r.InputCount()+pi]=1.0;
           Require(r.condition->EvaluateSlots(globalSlots)==1.0,"Skirt-Auxiliary global mode failed to fire outside custom_animation ("+r.id+")");
           auto storyGlobalSlots=buildSlots(true,false,false,true);
           for(size_t pi=0;pi<r.parameters.size();++pi)
             if(r.parameters[pi]=="$rig_global_always") storyGlobalSlots[r.InputCount()+pi]=1.0;
           Require(r.condition->EvaluateSlots(storyGlobalSlots)==0.0,"Skirt-Auxiliary global mode failed to yield during story_active=1 ("+r.id+")");
         }
         // Verify authored-physics mode ($rig_authored_phys_always=1) fires ONLY when authored_physics=1 outside custom_animation!
         {
           auto authOff=buildSlots(false,false,false,true);
           auto authOn=buildSlots(false,false,true,true);
           for(size_t pi=0;pi<r.parameters.size();++pi){
             if(r.parameters[pi]=="$rig_authored_phys_always"){
               authOff[r.InputCount()+pi]=1.0;
               authOn[r.InputCount()+pi]=1.0;
             }
           }
           Require(r.condition->EvaluateSlots(authOff)==0.0,"Skirt-Auxiliary authored_phys mode fired on vanilla bone ("+r.id+")");
           Require(r.condition->EvaluateSlots(authOn)==1.0,"Skirt-Auxiliary authored_phys mode failed on authored_physics bone ("+r.id+")");
         }
         // Regression test: postSmoothing & maxAngularSpeed slot compilation must succeed!
         const auto evalSlots=buildSlots(false,true,false,true);
         if(r.chainPose->postSmoothing){
           const double ps=r.chainPose->postSmoothing->EvaluateSlots(evalSlots);
           Require(ps>=0.0&&ps<=0.85,"postSmoothing slot evaluation out of range ("+r.id+")");
         }
         if(r.chainPose->maxAngularSpeed){
           const double mas=r.chainPose->maxAngularSpeed->EvaluateSlots(evalSlots);
           Require(mas>=180.0&&mas<=1200.0,"maxAngularSpeed slot evaluation out of range ("+r.id+")");
         }
       }
       Require(hasHair&&hasCoat&&hasSleeve&&hasPelvisFallback,
               "Skirt-Auxiliary missing one of Hair/Coat/Sleeve/PelvisFallback chain_pose rules");
     }
     // Verify sound AST detection of requiresCustomAnimation, exactTarget, and author-over-fallback priority.
     {
       EiemVariables astVals;
       const auto astProg=Build(
           "[Mod]\nformat=3\nid=AstGateTest\ntype=logic\ncontrols=ini\nscript_version=3\n"
           "[ParameterOn]\nvariable=$on\ntype=bool\ndefault=true\n"
           "[ParameterWorld]\nvariable=$world\ntype=bool\ndefault=false\n"
           "[RuleCustomAnd]\nscope=global\ntarget=game.character.bone_pose\nmatch.character=chr_0016_laevat\n"
           "match.source=bip001_l_thigh\nmatch.target=skirt_l_01\nlimits=-30,30\n"
           "when=$on && runtime.custom_animation && !runtime.story_active\n"
           "do=target.rotation_offset = clamp(source.angle, -30, 30)\n"
           "[RuleStageOnly]\nscope=global\ntarget=game.character.bone_pose\nmatch.source=bip001_l_thigh\n"
           "match.target=*skirt*\nlimits=-30,30\n"
           "when=runtime.stage_active != 0 && $on\n"
           "do=target.rotation_offset = clamp(source.angle, -30, 30)\n"
           "[RuleWorldOr]\nscope=global\ntarget=game.character.bone_pose\nmatch.source=bip001_l_thigh\n"
           "match.target=skirt_r_01\nlimits=-30,30\n"
           "when=$on && (runtime.custom_animation || $world)\n"
           "do=target.rotation_offset = clamp(source.angle, -30, 30)\n"
           "[RuleNotCustom]\nscope=global\ntarget=game.character.bone_pose\nmatch.source=bip001_l_thigh\n"
           "match.target=skirt_b_01\nlimits=-30,30\n"
           "when=!runtime.custom_animation\n"
           "do=target.rotation_offset = clamp(source.angle, -30, 30)\n",
           astVals);
       Require(astProg->globalBonePoses.size()==4,"AST gate test rule count mismatch");
       for(const auto& r:astProg->globalBonePoses){
         if(r.id=="RuleCustomAnd") Require(r.requiresCustomAnimation&&r.exactTarget&&r.priority==0,"RuleCustomAnd flags mismatch");
         else if(r.id=="RuleStageOnly") Require(r.requiresCustomAnimation&&!r.exactTarget,"RuleStageOnly flags mismatch");
         else if(r.id=="RuleWorldOr") Require(!r.requiresCustomAnimation&&r.exactTarget,"RuleWorldOr must NOT require custom anim");
         else if(r.id=="RuleNotCustom") Require(!r.requiresCustomAnimation,"RuleNotCustom must NOT require custom anim");
       }
     }
     Reject("[Mod]\nformat=3\nid=BadCol1\ntype=logic\ncontrols=ini\nscript_version=3\n[ColliderBad]\nbone_a=a\n");
     Reject("[Mod]\nformat=3\nid=BadCol2\ntype=logic\ncontrols=ini\nscript_version=3\n[ColliderBad]\nbone_a=a\nbone_b=b\nradius_a=-1\n");
     Reject("[Mod]\nformat=3\nid=BadDrv1\ntype=logic\ncontrols=ini\nscript_version=3\n[ChainDriverBad]\nframe_root=a\n");
     Reject("[Mod]\nformat=3\nid=BadCh1\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*\nchain.max_depth=0\ndo=solve chain_pose\n");
     Reject("[Mod]\nformat=3\nid=BadCh2\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*\nchain.max_depth=13\ndo=solve chain_pose\n");
     Reject("[Mod]\nformat=3\nid=BadCh3\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*\nchain.drivers=UndeclaredDriver\ndo=solve chain_pose\n");
     Reject("[Mod]\nformat=3\nid=BadCh4\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*\nchain.colliders=UndeclaredGroup\ndo=solve chain_pose\n");
     Reject("[Mod]\nformat=3\nid=BadCh5\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*\nchain.scale_ref=only_two, bones\ndo=solve chain_pose\n");
     Reject("[Mod]\nformat=3\nid=BadCh6\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*\nwhen=source.angle > 5\ndo=solve chain_pose\n");
     Reject("[Mod]\nformat=3\nid=BadCh7\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*\nchain.gravity=0.5\ndo=solve skirt_capsule\n");
     Reject("[Mod]\nformat=3\nid=BadCh8\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*\nchain.collider_depth=-2\ndo=solve chain_pose\n");
     Reject("[Mod]\nformat=3\nid=BadCh9\ntype=logic\ncontrols=ini\nscript_version=3\n[RuleC]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*\nchain.collider_depth=1.5\ndo=solve chain_pose\n");

     // Verify Generic Standalone Audio Service (Stage 3): optional duration, AudioBank, inline play/stop/stop_channel,
     // local part.visibility.changed(PartX) with event.visible, continuous target=Audio*, UI audio_controls.
     {
       const std::string audioIni=
         "[Mod]\nformat=3\nid=GenericAudioTest\ncontrols=ini\nscript_version=3\n\n"
         "[ParameterCoat]\nvariable=$coat\ntype=bool\ndefault=true\npublic=true\n\n"
         "[PartCoat]\nmesh=MeshCoat\nvisible=$coat\n\n"
         "[ResourceHit1]\ntype=audio\npath=audio/hit1.wav\n\n"
         "[ResourceHit2]\ntype=audio\npath=audio/hit2.wav\n\n"
         "[ResourceCombatBgm]\ntype=audio\npath=audio/combat.ogg\n\n"
         "[AudioHit1]\nresource=ResourceHit1\nchannel=sfx\nplay_mode=oneshot\nvolume=0.85\npitch=1.05\n"
         "pitch_jitter=0.08\ncooldown=0.1\nmax_voices=6\nspatial=actor\nmax_distance=25\nin_story=duck\nin_menu=pause\n\n"
         "[AudioHit2]\nresource=ResourceHit2\nchannel=sfx\nplay_mode=oneshot\n\n"
         "[AudioCombatBgm]\nresource=ResourceCombatBgm\nchannel=bgm\nplay_mode=sustain\nloop=true\nfade_in=0.5\nfade_out=1.0\nduck_bgm=0.6\n\n"
         "[AudioBankHits]\nclips=AudioHit1,AudioHit2\nmode=random_no_repeat\nchannel=sfx\n\n"
         "[ActionPlayHit]\nlabel=Hit\npublic=true\ncode=\n"
         "    play AudioHit1 volume=0.8 pitch=1.1\n"
         "    play AudioBankHits\n"
         "    stop AudioCombatBgm fade=0.25\n"
         "    stop_channel sfx fade=0.1\n\n"
         "[RuleCoatVis]\non=part.visibility.changed(PartCoat)\ndo=\n"
         "    if event.visible\n"
         "        play AudioHit1\n"
         "    else\n"
         "        play AudioHit2\n"
         "    endif\n\n"
         "[RuleCombatMusic]\ntarget=AudioCombatBgm\nwhen=game.in_combat\ndo=\n"
         "    target.playing = true\n"
         "    target.volume = 0.75\n"
         "    target.pitch = 1.0\n"
         "    target.muted = false\n\n"
         "[UIAudio]\ntype=audio_controls\nlabel=Sound\n";
       auto parsed=EiemAuthorControlsIni::Read(
           Ini(audioIni),
           [](const auto&){return EiemAuthorControlsIni::Samples{};},
           [](const auto&){return EiemAuthorResourceMetadata::Effect{};},
           {},
           [](const std::string& res){return std::pair<std::filesystem::path,std::string>{std::filesystem::u8path(res),"fp_"+res};});
       Require(parsed.animations.count("AudioHit1")&&parsed.animations.count("AudioHit2")&&parsed.animations.count("AudioCombatBgm"),
               "GenericAudioTest missing parsed [Audio*] clips");
       const auto& hit1=parsed.animations.at("AudioHit1");
       Require(hit1.HasAudio()&&!hit1.audio->explicitDuration&&hit1.audio->channel=="sfx"&&
               hit1.audio->playMode==ShapeAnimation::AudioTrack::PlayMode::OneShot&&
               std::abs(hit1.audio->pitch-1.05f)<1e-4f&&std::abs(hit1.audio->pitchJitter-0.08f)<1e-4f&&
               std::abs(hit1.audio->cooldown-0.1f)<1e-4f&&hit1.audio->maxVoices==6&&
               hit1.audio->spatial=="actor"&&std::abs(hit1.audio->maxDistance-25.f)<1e-4f&&
               hit1.audio->inStory==ShapeAnimation::AudioTrack::StoryPolicy::Duck&&
               hit1.audio->inMenu==ShapeAnimation::AudioTrack::MenuPolicy::Pause,
               "AudioHit1 generic audio attributes mismatch");
       const auto& bgm=parsed.animations.at("AudioCombatBgm");
       Require(bgm.HasAudio()&&bgm.audio->channel=="bgm"&&
               std::abs(bgm.audio->fadeIn-0.5f)<1e-4f&&std::abs(bgm.audio->fadeOut-1.0f)<1e-4f&&
               std::abs(bgm.audio->duckBgm-0.6f)<1e-4f,"AudioCombatBgm fade/duck attributes mismatch");
       Require(parsed.program!=nullptr,"GenericAudioTest missing compiled program");
       Require(parsed.program->audioBanks.count("AudioBankHits")==1,"AudioBankHits not compiled");
       const auto& bank=parsed.program->audioBanks.at("AudioBankHits");
       Require(bank.clips.size()==2&&bank.mode==P::Program::AudioBank::Mode::RandomNoRepeat&&bank.channel=="sfx",
               "AudioBankHits fields mismatch");
       Require(parsed.program->partVisibilityEvents.count("PartCoat")==1,"local part.visibility.changed(PartCoat) not compiled");
       Require(parsed.program->audioRules.size()==1&&parsed.program->audioRules[0].targetAudio=="AudioCombatBgm"&&
               parsed.program->audioRules[0].whenExpr!=nullptr&&parsed.program->audioRules[0].playingExpr!=nullptr&&
               parsed.program->audioRules[0].volumeExpr!=nullptr&&parsed.program->audioRules[0].pitchExpr!=nullptr&&
               parsed.program->audioRules[0].mutedExpr!=nullptr,"continuous target=Audio* rule mismatch");
       Require(parsed.program->ui.at("UIAudio").type=="audio_controls","UI audio_controls type mismatch");
       const auto& actPlay=parsed.program->actions.at("ActionPlayHit");
       Require(actPlay.code.size()==4&&
               actPlay.code[0].op==P::Instruction::Play&&actPlay.code[0].target=="AudioHit1?volume=0.8&pitch=1.1"&&
               actPlay.code[1].op==P::Instruction::Play&&actPlay.code[1].target=="AudioBankHits"&&
               actPlay.code[2].op==P::Instruction::Stop&&actPlay.code[2].target=="AudioCombatBgm?fade=0.25"&&
               actPlay.code[3].op==P::Instruction::StopChannel&&actPlay.code[3].target=="sfx?fade=0.1",
               "Action inline play/stop/stop_channel instruction mismatch");
       const auto execPlay=P::Execute(*parsed.program,"ActionPlayHit",parsed.defaults,0);
       Require(execPlay.commands.size()==4&&
               execPlay.commands[0].first==P::Instruction::Play&&execPlay.commands[0].second=="AudioHit1?volume=0.8&pitch=1.1"&&
               execPlay.commands[1].first==P::Instruction::Play&&execPlay.commands[1].second=="AudioBankHits"&&
               execPlay.commands[2].first==P::Instruction::Stop&&execPlay.commands[2].second=="AudioCombatBgm?fade=0.25"&&
               execPlay.commands[3].first==P::Instruction::StopChannel&&execPlay.commands[3].second=="sfx?fade=0.1",
               "ActionPlayHit Execute commands mismatch");
       const auto& coatEv=parsed.program->partVisibilityEvents.at("PartCoat")[0];
       const P::ParameterChange visOn{0.0,1.0},visOff{1.0,0.0};
       const auto resOn=P::Execute(*parsed.program,coatEv.action,parsed.defaults,0,nullptr,&visOn);
       const auto resOff=P::Execute(*parsed.program,coatEv.action,parsed.defaults,0,nullptr,&visOff);
       Require(resOn.commands.size()==1&&resOn.commands[0].first==P::Instruction::Play&&resOn.commands[0].second=="AudioHit1"&&
               resOff.commands.size()==1&&resOff.commands[0].first==P::Instruction::Play&&resOff.commands[0].second=="AudioHit2",
               "local part.visibility.changed event.visible branching mismatch");
       RejectAuthor("[Mod]\nformat=3\nid=BadAud1\ncontrols=ini\nscript_version=3\n[ResourceA]\ntype=audio\npath=a.wav\n[AudioX]\nresource=ResourceA\nchannel=bogus\n");
       RejectAuthor("[Mod]\nformat=3\nid=BadAud2\ncontrols=ini\nscript_version=3\n[ResourceA]\ntype=audio\npath=a.wav\n[AudioX]\nresource=ResourceA\nplay_mode=bogus\n");
       RejectAuthor("[Mod]\nformat=3\nid=BadAud3\ncontrols=ini\nscript_version=3\n[AudioBankX]\nclips=AudioMissing\n");
       // Audit fix: [Audio*] scope=global requires type=logic
       RejectAuthor("[Mod]\nformat=3\nid=BadAudGlobal\ncontrols=ini\nscript_version=3\n[ResourceA]\ntype=audio\npath=a.wav\n[AudioX]\nscope=global\nresource=ResourceA\n");
     }

     // Audit fixes + Phase 1 & Phase 2: abs/sqrt/smoothstep, multiline ActorPool, AudioRule priority,
     // mouse.*, [Interact*], [Spring*], on=interact.*, do=pull, do=look_at, chain.interact, and pure math.
     {
       // 1) Pure C++ math builtins in EiemExpression & EiemRendererQuery
       {
         auto eAbs = P::Expression("abs(-3.5) + sqrt(16) + smoothstep(0, 10, 5)", {}, "mathTest", true);
         const double v = eAbs->Evaluate({});
         Require(std::abs(v - (3.5 + 4.0 + 0.5)) < 1e-6, "abs/sqrt/smoothstep expression value mismatch");
         auto rq = EiemRendererQuery::Parse("abs(-2) + sqrt(9) + smoothstep(0, 1, 0.5) + mouse.u + interact.HeadPat.ratio", {});
         Require(rq->usesPointer && rq->usesDynamic, "EiemRendererQuery pointer flags mismatch");
         EiemRendererQuery::EvalContext rctx;
         rctx.readMouse = [](void*, EiemPointerInteract::MouseField f) {
           return f == EiemPointerInteract::MouseField::U ? 0.25 : 0.0;
         };
         rctx.readInteract = [](void*, const std::string& h, EiemPointerInteract::InteractField f) {
           return (h == "HeadPat" && f == EiemPointerInteract::InteractField::Ratio) ? 0.75 : 0.0;
         };
         const double rv = rq->EvalNumber(rctx);
         Require(std::abs(rv - (2.0 + 3.0 + 0.5 + 0.25 + 0.75)) < 1e-6, "EiemRendererQuery pointer+math eval mismatch");
       }
       // 2) Pure C++ Ray-Sphere / Ray-Capsule / Ray-Plane / Spring1D / Spring3D
       {
         float hitT = 0.f, segT = 0.f;
         EiemPointerInteract::Vec3 hitW{};
         Require(EiemPointerInteract::RaySphereIntersect({0.f, 0.f, -2.f}, {0.f, 0.f, 1.f},
                                                         {0.f, 0.f, 0.f}, 0.5f, hitT, hitW),
                 "RaySphereIntersect missed direct hit");
         Require(std::abs(hitT - 1.5f) < 1e-4f, "RaySphereIntersect hitT mismatch");
         Require(!EiemPointerInteract::RaySphereIntersect({0.f, 2.f, -2.f}, {0.f, 0.f, 1.f},
                                                          {0.f, 0.f, 0.f}, 0.5f, hitT, hitW),
                 "RaySphereIntersect false positive");
         Require(EiemPointerInteract::RayCapsuleIntersect({0.f, 0.25f, -2.f}, {0.f, 0.f, 1.f},
                                                          {0.f, 0.f, 0.f}, {0.f, 0.5f, 0.f},
                                                          0.2f, 0.2f,
                                                          hitT, segT, hitW),
                 "RayCapsuleIntersect missed midpoint");
         Require(std::abs(segT - 0.5f) < 1e-3f && std::abs(hitT - 1.8f) < 1e-3f,
                 "RayCapsuleIntersect segT/hitT mismatch");
         EiemPointerInteract::Vec3 planeHit{};
         Require(EiemPointerInteract::IntersectRayPlane({0.f, 0.f, -2.f}, {0.f, 0.f, 1.f},
                                                        {0.f, 0.f, 1.f}, {0.f, 0.f, -1.f}, planeHit),
                 "IntersectRayPlane failed");
         Require(std::abs(planeHit[2] - 1.f) < 1e-4f, "IntersectRayPlane z mismatch");

         double sv = 0.0, svel = 0.0;
         for (int i = 0; i < 120; ++i)
           EiemPointerInteract::StepSpring1D(sv, svel, 1.0, 140.0, 20.0, 1.0 / 60.0, -2.0, 2.0);
         Require(std::abs(sv - 1.0) < 0.02 && std::abs(svel) < 0.05, "StepSpring1D failed to settle");

         EiemPointerInteract::Vec3 v3{0.f, 0.f, 0.f}, vel3{0.f, 0.f, 0.f};
         for (int i = 0; i < 120; ++i)
           EiemPointerInteract::StepSpring3D(v3, vel3, {0.2f, -0.1f, 0.15f}, 140.f, 20.f, 1.f / 60.f, 1.f);
         Require(std::abs(v3[0] - 0.2f) < 0.01f && std::abs(v3[1] + 0.1f) < 0.01f && std::abs(v3[2] - 0.15f) < 0.01f,
                 "StepSpring3D failed to settle");
       }
       // 3) Full INI compilation for [Interact*], [Spring*], on=interact.*, target.shape.*,
       //    do=pull, do=look_at, chain.interact, multiline [ActorPool*], and AudioRule priority sorting
       {
         const std::string interactIni =
           "[Mod]\nformat=3\nid=MouseInteractTest\ntype=logic\ncontrols=ini\nscript_version=3\n\n"
           "[ParameterEnabled]\nvariable=$enabled\ntype=bool\ndefault=true\npublic=true\n\n"
           "[ParameterPatCount]\nvariable=$pat_count\ntype=int\ndefault=0\nmin=0\nmax=999\n\n"
           "[ParameterLastStroke]\nvariable=$last_stroke\ntype=float\ndefault=0\nmin=0\nmax=100\n\n"
           "[ParameterTilt]\nvariable=$tilt\ntype=float\nmin=-1\nmax=1\nvalue=clamp(interact.HeadPat.x * 2 + mouse.u * 0, -1, 1)\n\n"
           "[SpringBlush]\nvariable=$blush\ninput=smoothstep(0.05, 0.6, interact.HeadPat.stroke)\nstiffness=90\ndamping=14\nmin=0\nmax=1\npublic=true\nlabel=Blush\n\n"
           "[ActorPoolGirls]\n"
           "prefer=\n"
           "    game:chen\n"
           "    game:pelica\n"
           "exclude=\n"
           "    endminm\n\n"
           "[ResourceA]\ntype=audio\npath=a.wav\n"
           "[AudioPat]\nresource=ResourceA\nchannel=sfx\nplay_mode=oneshot\n\n"
           "[RuleAudioLow]\ntarget=AudioPat\npriority=5\nwhen=interact.HeadPat.dragging\ndo=target.playing = true; target.volume = 0.4\n\n"
           "[RuleAudioHigh]\ntarget=AudioPat\npriority=25\nwhen=interact.HeadPat.dragging\ndo=target.playing = true; target.volume = 0.9\n\n"
           "[InteractHeadPat]\n"
           "scope=global\n"
           "match.character=chen, pelica\n"
           "bone=Bip001_Head\n"
           "offset=0, 0.08, 0\n"
           "radius=0.14\n"
           "button=left\n"
           "modifiers=alt\n"
           "require_cursor=true\n"
           "capture=drag\n"
           "drag_space=actor\n"
           "max_distance=0.25\n"
           "spring_stiffness=150\n"
           "spring_damping=18\n"
           "stroke_decay=0.8\n"
           "priority=12\n"
           "enabled=$enabled\n\n"
           "[InteractHair]\n"
           "scope=global\n"
           "bone_a=hair_l_01\n"
           "bone_b=hair_l_03\n"
           "radius=0.10\n"
           "radius_b=0.06\n\n"
           "[RulePatPress]\n"
           "on=interact.press(HeadPat)\n"
           "do=\n"
           "    $pat_count = $pat_count + 1\n"
           "    $last_stroke = event.stroke\n\n"
           "[RulePatDrag]\n"
           "on=interact.drag(HeadPat)\n"
           "do=$last_stroke = event.stroke\n\n"
           "[RulePatRelease]\n"
           "on=interact.release(HeadPat)\n"
           "do=$last_stroke = event.distance\n\n"
           "[RuleHeadPull]\n"
           "scope=global\n"
           "target=game.character.bone_pose\n"
           "match.target=Bip001_Head\n"
           "pull.chain_root=Bip001_Neck\n"
           "pull.mode=rotate\n"
           "pull.max_angle=28\n"
           "when=$enabled\n"
           "do=pull interact.HeadPat weight=0.85 scale=1.2\n\n"
           "[RuleEyeLook]\n"
           "scope=global\n"
           "target=game.character.bone_pose\n"
           "match.target=Bip001_Head\n"
           "look.smoothing=0.20\n"
           "look.distance=2.0\n"
           "when=$enabled\n"
           "do=look_at mouse weight=0.6 max_angle=20\n\n"
           "[RuleHairChain]\n"
           "scope=global\n"
           "target=game.character.bone_pose\n"
           "match.target=*hair*\n"
           "chain.interact=Hair, HeadPat\n"
           "chain.interact_radius=0.35\n"
           "chain.interact_strength=1.2\n"
           "do=solve chain_pose\n\n"
           "[RuleTouchShader]\n"
           "scope=global\n"
           "target=game.renderers\n"
           "where=target.has_property(\"_BaseColor\")\n"
           "when=interact.HeadPat.dragging\n"
           "do=target.material.vector._TouchPos = interact.HeadPat.world_x, interact.HeadPat.world_y, interact.HeadPat.world_z, interact.HeadPat.ratio\n\n"
           "[RuleFaceBlush]\n"
           "scope=global\n"
           "target=game.character.face\n"
           "when=$blush > 0.01\n"
           "do=target.face.eye_happy_m_ctrl = $blush\n";

         auto parsed = EiemAuthorControlsIni::Read(
             Ini(interactIni),
             [](const auto&) { return EiemAuthorControlsIni::Samples{}; },
             [](const auto&) { return EiemAuthorResourceMetadata::Effect{}; },
             {},
             [](const std::string& res) { return std::pair<std::filesystem::path, std::string>{std::filesystem::u8path(res), "fp_" + res}; });
         Require(parsed.program != nullptr, "MouseInteractTest missing compiled program");
         const auto& prog = *parsed.program;
         Require(prog.usesPointer, "MouseInteractTest usesPointer must be true");
         Require(prog.interacts.size() == 2, "MouseInteractTest interacts count mismatch");
         Require(prog.springs.size() == 1 && prog.springs[0].variable == "$blush" &&
                 prog.parameters.at("$blush").springDriven && prog.parameters.at("$blush").IsReadOnly(),
                 "SpringBlush parameter/read-only mismatch");
         Require(prog.interactEvents.size() == 3, "MouseInteractTest interactEvents count mismatch");
         // Verify AudioRule priority sorting (highest priority first)
         Require(prog.audioRules.size() == 2 && prog.audioRules[0].id == "RuleAudioHigh" && prog.audioRules[1].id == "RuleAudioLow",
                 "AudioRule priority sorting mismatch");
         // Verify multiline ActorPool prefer/exclude
         Require(prog.actorPools.size() == 1 &&
                 prog.actorPools[0].id == "ActorPoolGirls" &&
                 prog.actorPools[0].prefer.size() == 2 &&
                 prog.actorPools[0].exclude.size() == 1,
                 "ActorPool multiline prefer/exclude mismatch");
         // Verify GlobalBonePoseRule pullPose, lookAtPose, chain.interact
         bool sawPull = false, sawLook = false, sawChainInteract = false;
         for (const auto& r : prog.globalBonePoses) {
           if (r.id == "RuleHeadPull") {
             sawPull = r.pullPose.has_value() && r.pullPose->interactName == "HeadPat" &&
                       r.pullPose->chainRootPattern == "bip001_neck" && std::abs(r.pullPose->maxAngleDeg - 28.f) < 1e-4f;
           } else if (r.id == "RuleEyeLook") {
             sawLook = r.lookAtPose.has_value() && r.lookAtPose->targetMouse &&
                       std::abs(r.lookAtPose->maxAngleDeg - 20.f) < 1e-4f && std::abs(r.lookAtPose->refDistance - 2.0f) < 1e-4f;
           } else if (r.id == "RuleHairChain") {
             sawChainInteract = r.chainPose.has_value() && r.chainPose->interactHandles.size() == 2 &&
                                std::abs(r.chainPose->interactRadius - 0.35f) < 1e-4f;
           }
         }
         Require(sawPull && sawLook && sawChainInteract, "pullPose/lookAtPose/chain.interact compile mismatch");
         // Verify RendererRule pointer detection
         Require(prog.rendererRules.size() == 1 && prog.rendererRules[0].UsesPointer() && prog.rendererRules[0].actions.size() == 4,
                 "RuleTouchShader pointer renderer rule mismatch");

         // Verify Evaluate & Execute with PointerLookupFn + InteractEventPayload
         auto ptrCb = [](void*, const std::string& tok) -> double {
           if (tok == "interact.HeadPat.x") return 0.35;
           if (tok == "mouse.u") return 0.5;
           return 0.0;
         };
         const auto evVals = P::Evaluate(prog, parsed.defaults, ptrCb, nullptr);
         Require(std::abs(evVals.at("$tilt") - 0.70) < 1e-6, "Evaluate with pointer lookup mismatch");
         P::InteractEventPayload pay{};
         pay.stroke = 1.75;
         pay.distance = 0.22;
         const auto pressRes = P::Execute(prog, prog.interactEvents[0].action, parsed.defaults, 0, &evVals, nullptr, ptrCb, nullptr, &pay);
         Require(pressRes.updates.at("$pat_count") == 1.0 && std::abs(pressRes.updates.at("$last_stroke") - 1.75) < 1e-6,
                 "on=interact.press Execute payload mismatch");

         // Verify target.shape.* with interact.* routes to bindings (not rendererRules)
         {
           const std::string shapeIni =
             "[Mod]\nformat=3\nid=ShapeInteract\ncontrols=ini\nscript_version=3\n"
             "[PartFace]\nmesh=MeshFace\n"
             "[InteractCheek]\nbone=Bip001_Head\n"
             "[RuleSmileShape]\ntarget=PartFace\ndo=target.shape.Smile = interact.Cheek.ratio\n";
           auto sIni = Ini(shapeIni);
           EiemVariables shapeVars;
           std::set<std::string> shapeSaved;
           auto shapeProg = P::Declare(sIni, shapeVars, shapeSaved);
           P::Compile(*shapeProg, sIni, shapeVars, {});
           Require(shapeProg->rendererRules.empty() && shapeProg->bindings.size() == 1 && shapeProg->usesPointer,
                   "target.shape.* with interact.* misrouted away from bindings");
         }

         // Rejections: writing to [Spring*] variable, bad button, bad drag_space, hyphen in [Interact*]
         Reject("[Mod]\nformat=3\nid=BadSprWrite\ncontrols=ini\nscript_version=3\n"
                "[SpringA]\nvariable=$s\ninput=0\n"
                "[RuleBad]\non=key.press(F7)\ndo=$s = 1\n");
         Reject("[Mod]\nformat=3\nid=BadIntBtn\ncontrols=ini\nscript_version=3\n"
                "[InteractX]\nbone=Bip001_Head\nbutton=bogus\n");
         Reject("[Mod]\nformat=3\nid=BadIntSpace\ncontrols=ini\nscript_version=3\n"
                "[InteractX]\nbone=Bip001_Head\ndrag_space=world\n");
         Reject("[Mod]\nformat=3\nid=BadIntHyphen\ncontrols=ini\nscript_version=3\n"
                "[InteractHead-Pat]\nbone=Bip001_Head\n");
         Reject("[Mod]\nformat=3\nid=BadSpringBothInit\ncontrols=ini\nscript_version=3\n"
                "[SpringA]\nvariable=$s\ninput=0\ndefault=0\ninitial=0.5\n");
         Reject("[Mod]\nformat=3\nid=BadChain9Handles\ntype=logic\ncontrols=ini\nscript_version=3\n"
                "[RuleHair]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*hair*\n"
                "chain.interact=H1,H2,H3,H4,H5,H6,H7,H8,H9\ndo=solve chain_pose\n");

         // New physics & constraint regressions:
         //  - [Spring*] initial= alias + high-k/high-c L-stable integration
         //  - [ClothProfile] radius= + runtime Evaluate(..., clampRuntime=true)
         //  - scope=mod target=game.character.bone_pose without type=logic
         //  - whitespace-safe inline expressions in do=pull & do=look_at + pull.weight/look.weight/look.max_angle
         {
           double extremeV = 0.0, extremeVel = 0.0;
           for (int i = 0; i < 60; ++i)
             EiemPointerInteract::StepSpring1D(extremeV, extremeVel, 1.0, 5000.f, 500.f, 0.1, -2.0, 2.0);
           Require(std::isfinite(extremeV) && std::isfinite(extremeVel) && std::abs(extremeV - 1.0) < 0.01,
                   "StepSpring1D exploded under high stiffness/damping/dt");
           double nanV = 0.5, nanVel = 0.1;
           EiemPointerInteract::StepSpring1D(nanV, nanVel, std::numeric_limits<double>::quiet_NaN(), 120.f, 14.f, 0.016, -1.0, 1.0);
           Require(std::isfinite(nanV) && std::isfinite(nanVel),
                   "StepSpring1D poisoned state on NaN target");
           EiemPointerInteract::Vec3 ext3{0.f, 0.f, 0.f}, extVel3{0.f, 0.f, 0.f};
           for (int i = 0; i < 60; ++i)
             EiemPointerInteract::StepSpring3D(ext3, extVel3, {0.3f, -0.2f, 0.1f}, 5000.f, 500.f, 0.1, 1.f);
           Require(std::isfinite(ext3[0]) && std::abs(ext3[0] - 0.3f) < 0.01f,
                   "StepSpring3D exploded under high stiffness/damping/dt");

           const auto radProfile = P::ReadClothProfile({{"damping", "$d"}, {"radius", "0.025"}}, {{"$d", 0.2}}, "ClothProfileRadius");
           const auto radEval = radProfile.Evaluate({{"$d", 0.2}});
           Require(radEval.radius.has_value() && std::abs(*radEval.radius - 0.025f) < 1e-5f,
                   "ClothProfile radius field not parsed");
           const auto clampedEval = radProfile.Evaluate({{"$d", 1.8}}, false, true);
           Require(std::abs(clampedEval.damping - 1.0f) < 1e-5f,
                   "ClothProfile runtime clamping failed");
           const auto chainProfile = P::ReadClothProfile({{"chain", "true"}, {"chain_depth", "8"}}, {}, "ClothProfileChain");
           Require(chainProfile.chain && chainProfile.chainDepth == 8,
                   "ClothProfile chain/chain_depth not parsed");
           const auto depthOnlyProfile = P::ReadClothProfile({{"chain_depth", "4"}}, {}, "ClothProfileDepthOnly");
           Require(depthOnlyProfile.chain && depthOnlyProfile.chainDepth == 4,
                   "ClothProfile chain_depth>0 must implicitly enable chain");
           const auto defaultChainProfile = P::ReadClothProfile({{"damping", "0.2"}}, {}, "ClothProfileSingle");
           Require(!defaultChainProfile.chain && defaultChainProfile.chainDepth == 0,
                   "ClothProfile chain must default to false");
           Reject(exampleText + "\n[ClothProfileBadChain]\nchain=maybe\n");
           Reject(exampleText + "\n[ClothProfileBadDepthNeg]\nchain_depth=-1\n");
           Reject(exampleText + "\n[ClothProfileBadDepthBig]\nchain_depth=33\n");
           Reject(exampleText + "\n[ClothProfileBadDepthFrac]\nchain_depth=2.5\n");
           Reject(exampleText + "\n[ClothProfileChainConflict]\nchain=false\nchain_depth=4\n");

           const std::string modScopedIni =
             "[Mod]\nformat=3\nid=ModScopedInteractive\ncontrols=ini\nscript_version=3\n\n"
             "[ParameterW]\nvariable=$w\ntype=float\ndefault=0.75\nmin=0\nmax=2\n\n"
             "[SpringSoft]\nvariable=$soft\ninput=interact.Tail.ratio\ninitial=0.25\nmin=0\nmax=1\n\n"
             "[InteractTail]\nbone=tail_01\nradius=0.12\n\n"
             "[RulePullTail]\n"
             "target=game.character.bone_pose\n"
             "match.target=tail_02\n"
             "pull.weight=0.5\n"
             "do=pull interact.Tail weight=clamp($w, 0, 1) scale=$soft * 0.5 + 0.5 mode=both max_translate=0.12\n\n"
             "[RuleLookTail]\n"
             "target=game.character.bone_pose\n"
             "match.target=Bip001_Head\n"
             "look.weight=0.4\n"
             "look.max_angle=32\n"
             "do=look_at mouse weight=clamp($w * 0.8, 0, 1)\n";
           auto mIni = Ini(modScopedIni);
           EiemVariables mVars;
           std::set<std::string> mSaved;
           auto mProg = P::Declare(mIni, mVars, mSaved);
           P::Compile(*mProg, mIni, mVars, {});
           Require(std::abs(mProg->parameters.at("$soft").initial - 0.25) < 1e-6,
                   "Spring initial= alias failed");
           Require(mProg->usesMouseTokens && mProg->usesInteractTokens,
                   "usesMouseTokens/usesInteractTokens not populated on pull/look_at/Spring");
           Require(mProg->globalBonePoses.size() == 2 &&
                   !mProg->globalBonePoses[0].global && !mProg->globalBonePoses[1].global,
                   "scope=mod target=game.character.bone_pose failed");
           // Reject invalid source.* reads and mismatched pull.*/look.* fields on GlobalBonePose rules.
           Reject(modScopedIni +
                  "\n[RulePullBadSource]\ntarget=game.character.bone_pose\nmatch.target=tail_02\n"
                  "when=source.angle > 0\ndo=pull interact.Tail\n");
           Reject(modScopedIni +
                  "\n[RuleRegularBadPullField]\ntarget=game.character.bone_pose\nmatch.source=Bip001_Spine\n"
                  "match.target=tail_02\npull.weight=0.5\nlimits=-30,30\ndo=target.rotation_offset = 5\n");
           bool okPullExpr = false, okLookExpr = false;
           for (const auto& r : mProg->globalBonePoses) {
             if (r.id == "RulePullTail" && r.pullPose) {
               okPullExpr = (r.pullPose->mode == P::GlobalBonePoseRule::PullPoseConfig::Mode::Both) &&
                            std::abs(r.pullPose->maxTranslate - 0.12f) < 1e-5f;
             } else if (r.id == "RuleLookTail" && r.lookAtPose) {
               okLookExpr = std::abs(r.lookAtPose->maxAngleDeg - 32.f) < 1e-5f;
             }
           }
           Require(okPullExpr && okLookExpr,
                   "whitespace-safe do=pull / do=look_at inline options or look.max_angle failed");

           // Verify phase= API (auto / pre_cloth / pre / post_cloth / post / both) on BOTH local
           // BonePoseRule and GlobalBonePoseRule (single-bone, pull, look_at, solve chain_pose),
           // and reject invalid values or contradictory phase=pre_cloth + chain.post_cloth_clamp=true.
           {
             const std::string localPhaseIni =
               "[Mod]\nformat=3\nid=LocalPhaseTest\ncontrols=ini\nscript_version=3\n"
               "[SkeletonRig]\ntype=skeleton\npath=rig.effres\n"
               "[BoneSrc]\nskeleton=SkeletonRig\npath=Root/Thigh\naxis=0,1,0\n"
               "[BoneDstAuto]\nskeleton=SkeletonRig\npath=Root/GuideAuto\naxis=0,1,0\n"
               "[BoneDstPre]\nskeleton=SkeletonRig\npath=Root/GuidePre\naxis=0,1,0\n"
               "[BoneDstPost]\nskeleton=SkeletonRig\npath=Root/GuidePost\naxis=0,1,0\n"
               "[BoneDstBoth]\nskeleton=SkeletonRig\npath=Root/GuideBoth\naxis=0,1,0\n"
               "[RuleAuto]\nsource=BoneSrc\ntarget=BoneDstAuto\nlimits=-30,30\ndo=target.rotation_offset = source.angle\n"
               "[RulePre]\nsource=BoneSrc\ntarget=BoneDstPre\nphase=pre\nlimits=-30,30\ndo=target.rotation_offset = source.angle\n"
               "[RulePost]\nsource=BoneSrc\ntarget=BoneDstPost\nphase=POST_CLOTH\nlimits=-30,30\ndo=target.rotation_offset = source.angle\n"
               "[RuleBoth]\nsource=BoneSrc\ntarget=BoneDstBoth\nphase=both\nlimits=-30,30\ndo=target.rotation_offset = source.angle\n";
             auto lpIni = Ini(localPhaseIni);
             EiemVariables lpVars;
             std::set<std::string> lpSaved;
             auto lpProg = P::Declare(lpIni, lpVars, lpSaved);
             P::Compile(*lpProg, lpIni, lpVars, {});
             Require(lpProg->bonePoses.size() == 4, "LocalPhaseTest bonePoses count mismatch");
             for (const auto& bp : lpProg->bonePoses) {
               if (bp.id == "RuleAuto") Require(bp.phase == P::BonePosePhase::Auto, "RuleAuto phase mismatch");
               else if (bp.id == "RulePre") Require(bp.phase == P::BonePosePhase::PreCloth, "RulePre phase mismatch");
               else if (bp.id == "RulePost") Require(bp.phase == P::BonePosePhase::PostCloth, "RulePost phase mismatch");
               else if (bp.id == "RuleBoth") Require(bp.phase == P::BonePosePhase::Both, "RuleBoth phase mismatch");
             }

             const std::string globalPhaseIni =
               "[Mod]\nformat=3\nid=GlobalPhaseTest\ntype=logic\ncontrols=ini\nscript_version=3\n"
               "[InteractHead]\nscope=global\nbone=Bip001_Head\nradius=0.14\n"
               "[RuleGPre]\nscope=global\ntarget=game.character.bone_pose\nmatch.source=Bip001_L_Thigh\nmatch.target=skirt_a\nphase=pre_cloth\nlimits=-30,30\ndo=target.rotation_offset = source.angle\n"
               "[RuleGPost]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=Bip001_Head\nphase=post\ndo=look_at mouse weight=0.5\n"
               "[RuleGPullBoth]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=Bip001_Head\nphase=both\ndo=pull interact.Head weight=0.8\n"
               "[RuleGChainPost]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*skirt*\nphase=post_cloth\ndo=solve chain_pose\n"
               "[RuleGChainBothClamp]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*coat*\nphase=both\nchain.post_cloth_clamp=true\ndo=solve chain_pose\n";
             EiemVariables gpVars;
             const auto gpProg = Build(globalPhaseIni, gpVars);
             Require(gpProg->globalBonePoses.size() == 5, "GlobalPhaseTest rule count mismatch");
             for (const auto& r : gpProg->globalBonePoses) {
               if (r.id == "RuleGPre") Require(r.phase == P::BonePosePhase::PreCloth, "RuleGPre phase mismatch");
               else if (r.id == "RuleGPost") Require(r.phase == P::BonePosePhase::PostCloth, "RuleGPost phase mismatch");
               else if (r.id == "RuleGPullBoth") Require(r.phase == P::BonePosePhase::Both, "RuleGPullBoth phase mismatch");
               else if (r.id == "RuleGChainPost") Require(r.phase == P::BonePosePhase::PostCloth, "RuleGChainPost phase mismatch");
               else if (r.id == "RuleGChainBothClamp") Require(r.phase == P::BonePosePhase::Both && r.chainPose->postClothClamp, "RuleGChainBothClamp phase mismatch");
             }

             Reject(globalPhaseIni +
                    "\n[RuleBadPhase]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=Bip001_Head\n"
                    "phase=mid_cloth\ndo=look_at mouse\n");
             Reject(globalPhaseIni +
                    "\n[RulePreClampConflict]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*skirt*\n"
                    "phase=pre_cloth\nchain.post_cloth_clamp=true\ndo=solve chain_pose\n");
             Reject(globalPhaseIni +
                    "\n[RulePreAliasClampConflict]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=*skirt*\n"
                    "phase=pre\nchain.post_cloth_clamp=true\ndo=solve chain_pose\n");
             bool badLocalPhaseRejected = false;
             try {
               const std::string badLpText = localPhaseIni +
                   "\n[BoneDstBad]\nskeleton=SkeletonRig\npath=Root/GuideBad\naxis=0,1,0\n"
                   "[RuleBadLocalPhase]\nsource=BoneSrc\ntarget=BoneDstBad\nphase=invalid\nlimits=-30,30\ndo=target.rotation_offset = source.angle\n";
               auto badLpIni = Ini(badLpText);
               EiemVariables badVars;
               std::set<std::string> badSaved;
               auto badProg = P::Declare(badLpIni, badVars, badSaved);
               P::Compile(*badProg, badLpIni, badVars, {});
             } catch (const std::exception&) {
               badLocalPhaseRejected = true;
             }
             Require(badLocalPhaseRejected, "Local BonePoseRule accepted invalid phase=");
           }

           // Verify upgraded [Interact*] trigger rules: arbitrary key=/trigger= (MOUSE4/MOUSE5/keyboard),
           // smart cursor_mode defaults, modifier_match (auto/exact/loose), allow_in (world/ui/story/all),
           // block_over_ui (false/true/auto), max_hit_distance, drag_sensitivity, when= with game.*/mouse.*,
           // plus mouse.xmb1/xmb2/over_ui and game.in_world in EiemRendererQuery.
           {
             const std::string interactTriggerIni =
               "[Mod]\nformat=3\nid=InteractTriggerTest\ntype=logic\ncontrols=ini\nscript_version=3\n"
               "[ParameterEnable]\nvariable=$en\ndefault=1\nmin=0\nmax=1\n"
               "[InteractLegacyLmb]\nscope=global\nbone=Bip001_Head\n"
               "[InteractLegacyRmb]\nscope=global\nbone=Bip001_Head\nbutton=right\n"
               "[InteractLegacyMmb]\nscope=global\nbone=Bip001_Head\nbutton=middle\n"
               "[InteractSide1Btn]\nscope=global\nbone=Bip001_Head\nbutton=side1\n"
               "[InteractSide2Key]\nscope=global\nbone=Bip001_Head\nkey=Ctrl+MOUSE5\ncursor_mode=crosshair\n"
               "modifier_match=exact\nallow_in=world, story\nblock_over_ui=auto\n"
               "max_hit_distance=8.5\ndrag_sensitivity=1.75\n"
               "enabled=$en\nwhen=game.in_world && !game.in_combat && !mouse.xmb1\n"
               "[InteractKeyG]\nscope=global\nbone=Bip001_Head\ntrigger=Shift+G\nallow_in=all\n"
               "when=!mouse.over_ui && !interact.Side2Key.dragging\n"
               "[InteractSelfMod]\nscope=global\nbone=Bip001_Head\nkey=LEFTALT\nmodifier_match=exact\n"
               "[InteractLoose]\nscope=global\nbone=Bip001_Head\nkey=SIDE1\nmodifier_match=loose\nblock_over_ui=true\n"
               "[RuleWorldOverUi]\nscope=global\ntarget=game.renderers\nwhere=target.name == \"Body\"\n"
               "when=game.in_world && !mouse.over_ui && (mouse.xmb1 || mouse.xmb2)\ndo=target.visible = false\n";
             EiemVariables itVars;
             const auto itProg = Build(interactTriggerIni, itVars);
             Require(itProg->interacts.size() == 8, "InteractTriggerTest handle count mismatch");

             const auto& lmb = itProg->interacts.at("InteractLegacyLmb");
             Require(lmb.triggerVk == EiemPointerInteract::kVkLButton &&
                     lmb.cursorMode == EiemPointerInteract::CursorMode::Cursor && lmb.requireCursor &&
                     lmb.modifierMatch == EiemPointerInteract::ModifierMatch::Auto &&
                     lmb.allowScenes == (EiemPointerInteract::kSceneWorld | EiemPointerInteract::kSceneUi) &&
                     lmb.blockOverUi == EiemPointerInteract::BlockOverUi::False && !lmb.usesOverUi &&
                     std::abs(lmb.maxHitDistance - 12.0f) < 1e-5f &&
                     std::abs(lmb.dragSensitivity - 1.0f) < 1e-5f,
                     "InteractLegacyLmb defaults mismatch");
             Require(lmb.AllowsScene(false, false) && lmb.AllowsScene(true, false) && !lmb.AllowsScene(false, true),
                     "InteractLegacyLmb default allowScenes mismatch");
             Require(lmb.MatchesModifiers(0u, true, true) &&
                     lmb.MatchesModifiers(EiemPointerInteract::kModAlt, true, true) &&
                     !lmb.MatchesModifiers(EiemPointerInteract::kModAlt, false, true) &&
                     !lmb.MatchesModifiers(EiemPointerInteract::kModCtrl, true, true) &&
                     !lmb.MatchesModifiers(EiemPointerInteract::kModShift, true, true),
                     "InteractLegacyLmb Auto modifier_match semantics failed");

             const auto& rmb = itProg->interacts.at("InteractLegacyRmb");
             Require(rmb.triggerVk == EiemPointerInteract::kVkRButton &&
                     rmb.cursorMode == EiemPointerInteract::CursorMode::Cursor && rmb.requireCursor,
                     "InteractLegacyRmb smart cursor_mode default mismatch");

             const auto& mmb = itProg->interacts.at("InteractLegacyMmb");
             Require(mmb.triggerVk == EiemPointerInteract::kVkMButton &&
                     mmb.cursorMode == EiemPointerInteract::CursorMode::Any && !mmb.requireCursor,
                     "InteractLegacyMmb smart cursor_mode default mismatch");

             const auto& s1 = itProg->interacts.at("InteractSide1Btn");
             Require(s1.triggerVk == EiemPointerInteract::kVkXButton1 &&
                     s1.button == EiemPointerInteract::InteractButton::X1 &&
                     s1.MouseCaptureBit() == 8u &&
                     s1.cursorMode == EiemPointerInteract::CursorMode::Any && !s1.requireCursor,
                     "InteractSide1Btn parsing failed");

             const auto& s2 = itProg->interacts.at("InteractSide2Key");
             Require(s2.triggerVk == EiemPointerInteract::kVkXButton2 &&
                     s2.button == EiemPointerInteract::InteractButton::X2 &&
                     s2.MouseCaptureBit() == 16u &&
                     s2.modifiers == EiemPointerInteract::kModCtrl &&
                     s2.cursorMode == EiemPointerInteract::CursorMode::Crosshair &&
                     !s2.AllowsCursorState(true) && s2.AllowsCursorState(false) &&
                     s2.modifierMatch == EiemPointerInteract::ModifierMatch::Exact &&
                     s2.allowScenes == (EiemPointerInteract::kSceneWorld | EiemPointerInteract::kSceneStory) &&
                     s2.AllowsScene(false, false) && !s2.AllowsScene(true, false) && s2.AllowsScene(false, true) &&
                     s2.blockOverUi == EiemPointerInteract::BlockOverUi::Auto && s2.usesOverUi && s2.condUsesVars &&
                     std::abs(s2.maxHitDistance - 8.5f) < 1e-5f &&
                     std::abs(s2.dragSensitivity - 1.75f) < 1e-5f &&
                     s2.enabled != nullptr && s2.when != nullptr,
                     "InteractSide2Key parsing failed");
             Require(s2.MatchesModifiers(EiemPointerInteract::kModCtrl, false, true) &&
                     !s2.MatchesModifiers(EiemPointerInteract::kModCtrl | EiemPointerInteract::kModAlt, true, true),
                     "Exact modifier_match allowed extraneous Alt");

             const auto& kg = itProg->interacts.at("InteractKeyG");
             Require(kg.triggerVk == uint32_t('G') && !kg.IsMouseTrigger() && kg.MouseCaptureBit() == 0u &&
                     kg.modifiers == EiemPointerInteract::kModShift &&
                     kg.cursorMode == EiemPointerInteract::CursorMode::Any &&
                     kg.allowScenes == EiemPointerInteract::kSceneAll && kg.usesOverUi && !kg.condUsesVars &&
                     kg.when != nullptr,
                     "InteractKeyG parsing failed");

             // Verify pointerTokenMask on GlobalBonePoseRule (0=none, 1=mouse, 2=interact, 3=both)
             {
               const std::string maskIni =
                 "[Mod]\nformat=3\nid=BonePoseMaskTest\ntype=logic\ncontrols=ini\nscript_version=3\n"
                 "[ParameterA]\nvariable=$a\ndefault=1\nmin=0\nmax=1\n"
                 "[InteractH]\nscope=global\nbone=Bip001_Head\n"
                 "[RuleVarOnly]\nscope=global\ntarget=game.character.bone_pose\nmatch.source=Bip001_Spine\nmatch.target=skirt\n"
                 "when=$a > 0\nlimits=-30,30\ndo=target.rotation_offset = source.angle * $a\n"
                 "[RuleMouseOnly]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=Bip001_Head\n"
                 "do=look_at mouse weight=clamp(mouse.u, 0, 1)\n"
                 "[RuleInteractOnly]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=Bip001_Head\n"
                 "do=pull interact.H weight=clamp(interact.H.ratio, 0, 1)\n"
                 "[RuleBothPtr]\nscope=global\ntarget=game.character.bone_pose\nmatch.target=Bip001_Head\n"
                 "when=mouse.cursor_visible\ndo=pull interact.H weight=clamp(interact.H.ratio, 0, 1)\n";
               EiemVariables mkVars;
               const auto mkProg = Build(maskIni, mkVars);
               Require(mkProg->globalBonePoses.size() == 4, "BonePoseMaskTest rule count mismatch");
               for (const auto& r : mkProg->globalBonePoses) {
                 if (r.id == "RuleVarOnly") Require(r.pointerTokenMask == 0u, "RuleVarOnly should have pointerTokenMask==0");
                 else if (r.id == "RuleMouseOnly") Require(r.pointerTokenMask == 1u, "RuleMouseOnly should have pointerTokenMask==1");
                 else if (r.id == "RuleInteractOnly") Require(r.pointerTokenMask == 2u, "RuleInteractOnly should have pointerTokenMask==2");
                 else if (r.id == "RuleBothPtr") Require(r.pointerTokenMask == 3u, "RuleBothPtr should have pointerTokenMask==3");
               }
             }

             const auto& sm = itProg->interacts.at("InteractSelfMod");
             Require(sm.triggerVk == 0xA4u &&
                     sm.MatchesModifiers(EiemPointerInteract::kModAlt, false, false) &&
                     !sm.MatchesModifiers(EiemPointerInteract::kModAlt | EiemPointerInteract::kModCtrl, false, false),
                     "Self-modifier stripping for LEFTALT failed");

             const auto& ls = itProg->interacts.at("InteractLoose");
             Require(ls.triggerVk == EiemPointerInteract::kVkXButton1 &&
                     ls.modifierMatch == EiemPointerInteract::ModifierMatch::Loose &&
                     ls.blockOverUi == EiemPointerInteract::BlockOverUi::True && ls.usesOverUi &&
                     ls.MatchesModifiers(EiemPointerInteract::kModCtrl | EiemPointerInteract::kModShift, false, false),
                     "InteractLoose parsing/matching failed");

             Require(itProg->rendererRules.size() == 1 &&
                     itProg->rendererRules[0].UsesMouseOverUi() &&
                     itProg->rendererRules[0].UsesGameState() &&
                     (itProg->rendererRules[0].whenExpr->gameStateMask &
                      uint16_t(1u << int(EiemRendererQuery::GameStateKind::InWorld))) != 0u,
                     "game.in_world / mouse.over_ui / mouse.xmb1/2 renderer query metadata failed");
             {
               EiemPointerInteract::MouseState ms{};
               ms.xmb1 = true;
               ms.xmb2 = false;
               ms.overUi = false;
               EiemRendererQuery::EvalContext ctx{};
               ctx.vars = &itVars;
               ctx.user = &ms;
               ctx.readGameState = [](void*, EiemRendererQuery::GameStateKind k) -> double {
                 return k == EiemRendererQuery::GameStateKind::InWorld ? 1.0 : 0.0;
               };
               ctx.readMouse = [](void* u, EiemPointerInteract::MouseField f) -> double {
                 return EiemPointerInteract::ReadMouseField(*static_cast<const EiemPointerInteract::MouseState*>(u), f);
               };
               Require(itProg->rendererRules[0].whenExpr->EvalBool(ctx), "game.in_world && !mouse.over_ui && mouse.xmb1 eval failed");
               ms.overUi = true;
               Require(!itProg->rendererRules[0].whenExpr->EvalBool(ctx), "mouse.over_ui should evaluate to true");
             }

             // Reject invalid / conflicting trigger rule combinations
             Reject(interactTriggerIni + "\n[InteractConflict1]\nscope=global\nbone=Bip001_Head\nkey=MOUSE4\nbutton=left\n");
             Reject(interactTriggerIni + "\n[InteractConflict2]\nscope=global\nbone=Bip001_Head\nkey=MOUSE4\nmodifiers=ctrl\n");
             Reject(interactTriggerIni + "\n[InteractConflict3]\nscope=global\nbone=Bip001_Head\nkey=G\ntrigger=H\n");
             Reject(interactTriggerIni + "\n[InteractConflict4]\nscope=global\nbone=Bip001_Head\ncursor_mode=any\nrequire_cursor=true\n");
             Reject(interactTriggerIni + "\n[InteractWheelBad]\nscope=global\nbone=Bip001_Head\nkey=WHEELUP\n");
             Reject(interactTriggerIni + "\n[InteractPadBad]\nscope=global\nbone=Bip001_Head\nkey=PAD_A\n");
             Reject(interactTriggerIni + "\n[InteractBadCursor]\nscope=global\nbone=Bip001_Head\ncursor_mode=free\n");
             Reject(interactTriggerIni + "\n[InteractBadModMatch]\nscope=global\nbone=Bip001_Head\nmodifier_match=fuzzy\n");
             Reject(interactTriggerIni + "\n[InteractBadScene]\nscope=global\nbone=Bip001_Head\nallow_in=dungeon\n");
             Reject(interactTriggerIni + "\n[InteractBadOverUi]\nscope=global\nbone=Bip001_Head\nblock_over_ui=always\n");
             Reject(interactTriggerIni + "\n[InteractBadHitDist]\nscope=global\nbone=Bip001_Head\nmax_hit_distance=0.05\n");
             Reject(interactTriggerIni + "\n[InteractBadSens]\nscope=global\nbone=Bip001_Head\ndrag_sensitivity=9.0\n");
           }
           // Regression tests for cursor classification (software cursor vs CursorLockMode.Locked)
           // and exact near-plane-clipped AABB screen-visibility math.
           {
             using EiemPointerInteract::ClassifyPointerCursor;
             using EiemPointerInteract::IsWorldAabbOnScreen;
             using EiemPointerInteract::Vec3;

             // 1) Hardware OS cursor unlocked over game viewport
             const auto cHw = ClassifyPointerCursor(true, 0, 1, true, true, true, false, false, 640, 420, 2, -1, 1920, 1080);
             Require(!cHw.cursorLocked && cHw.cursorVisible && cHw.overViewport && !cHw.useCenterRay,
                     "Hardware cursor classification mismatch");

             // 2) Custom UGUI software cursor (Win32 CURSOR_SHOWING==0, Unity lockState==None) off-center or in UI
             const auto cSwOff = ClassifyPointerCursor(false, 0, 0, true, true, true, false, false, 420, 310, 0, 0, 1920, 1080);
             Require(!cSwOff.cursorLocked && cSwOff.cursorVisible && cSwOff.overViewport && !cSwOff.useCenterRay,
                     "Unlocked off-center software cursor misclassified as crosshair");
             const auto cSwUi = ClassifyPointerCursor(false, 0, 0, true, true, true, false, true, 960, 540, 0, 0, 1920, 1080);
             Require(!cSwUi.cursorLocked && cSwUi.cursorVisible && cSwUi.overViewport && !cSwUi.useCenterRay,
                     "UI preview software cursor misclassified as crosshair");

             // 3) True Unity CursorLockMode.Locked (1) crosshair mode
             const auto cLock = ClassifyPointerCursor(false, 1, 0, true, true, false, false, false, 960, 540, 0, 0, 1920, 1080);
             Require(cLock.cursorLocked && !cLock.cursorVisible && cLock.crosshairActive && cLock.overViewport && cLock.useCenterRay,
                     "CursorLockMode.Locked classification mismatch");
             const auto cLockBlocked = ClassifyPointerCursor(false, 1, 0, true, true, false, true, false, 960, 540, 0, 0, 1920, 1080);
             Require(cLockBlocked.cursorLocked && !cLockBlocked.crosshairActive && !cLockBlocked.overViewport,
                     "Locked cursor must respect foreground EFF panel");

             // 4) Unlocked hidden cursor hovering EFF overlay must not be over viewport
             const auto cOverlay = ClassifyPointerCursor(false, 0, 0, true, true, false, false, true, 400, 300, 0, 0, 1920, 1080);
             Require(!cOverlay.cursorLocked && !cOverlay.overViewport && !cOverlay.crosshairActive,
                     "Overlay-occluded software cursor leaked into viewport");

             // 5) Unlocked dead-center hidden cursor in open world (manual SetCursorPos fallback),
             //    and stationary software-cursor latch preventing 9x9 center dead-zone flicker.
             const auto cPin = ClassifyPointerCursor(false, 0, 0, true, true, true, false, false, 960, 540, 0, 0, 1920, 1080);
             Require(!cPin.cursorLocked && !cPin.cursorVisible && cPin.crosshairActive && cPin.overViewport && !cPin.useCenterRay,
                     "Center-pinned unlocked hidden cursor classification mismatch");
             const auto cSwCenterHold = ClassifyPointerCursor(false, 0, 0, true, true, true, false, false, 960, 540, 0, 0, 1920, 1080, true);
             Require(!cSwCenterHold.cursorLocked && cSwCenterHold.cursorVisible && !cSwCenterHold.crosshairActive && cSwCenterHold.overViewport,
                     "Stationary software cursor paused at viewport center flickered to crosshair");
             const auto cSwCenterLocked = ClassifyPointerCursor(false, 1, 0, true, true, false, false, false, 960, 540, 0, 0, 1920, 1080, true);
             Require(cSwCenterLocked.cursorLocked && !cSwCenterLocked.cursorVisible && cSwCenterLocked.crosshairActive,
                     "Locked cursor failed to override latched prevSoftwareCursor");

             // 6) Exact near-plane-clipped 3D AABB vs 2D screen viewport tests
             const Vec3 camPos{0.f, 1.5f, 0.f};
             const int vpW = 1920, vpH = 1080;
             const float fy = float(vpH) * 0.5f;  // 90 deg vertical FOV
             const float fx = fy;
             auto project = [&](const Vec3& p, Vec3& outSp) noexcept -> bool {
               const float z = p[2] - camPos[2];
               if (std::fabs(z) < 1e-5f) {
                 outSp = {float(vpW) * 0.5f, float(vpH) * 0.5f, z};
                 return true;
               }
               const float invZ = 1.f / z;
               outSp = {
                   float(vpW) * 0.5f + (p[0] - camPos[0]) * fx * invZ,
                   float(vpH) * 0.5f + (p[1] - camPos[1]) * fy * invZ,
                   z,
               };
               return true;
             };
             Require(IsWorldAabbOnScreen({-0.4f, 0.f, 2.6f}, {0.4f, 1.7f, 3.4f}, vpW, vpH, 180.f, &camPos, project),
                     "Character directly in front of camera rejected");
             Require(!IsWorldAabbOnScreen({-0.4f, 0.f, -3.4f}, {0.4f, 1.7f, -2.6f}, vpW, vpH, 180.f, &camPos, project),
                     "Character behind camera (shadow-cascade false positive) accepted");
             Require(!IsWorldAabbOnScreen({8.0f, 0.f, 2.0f}, {8.8f, 1.7f, 2.8f}, vpW, vpH, 180.f, &camPos, project),
                     "Character off-screen right accepted");
             Require(IsWorldAabbOnScreen({-6.0f, 0.f, 3.0f}, {-4.8f, 1.7f, 3.8f}, vpW, vpH, 180.f, &camPos, project),
                     "Character partially clipping left screen edge rejected");
             Require(IsWorldAabbOnScreen({-0.4f, 0.6f, -0.4f}, {0.4f, 2.2f, 0.4f}, vpW, vpH, 180.f, &camPos, project),
                     "Camera inside close-up character AABB rejected");
             Require(IsWorldAabbOnScreen({-0.5f, 0.2f, -0.2f}, {0.5f, 2.8f, 0.6f}, vpW, vpH, 180.f, nullptr, project),
                     "Close-up character straddling near plane rejected");
             Require(!IsWorldAabbOnScreen({-0.4f, 0.f, 200.f}, {0.4f, 1.7f, 201.f}, vpW, vpH, 180.f, &camPos, project),
                     "Character beyond maxViewDist accepted");

             // 7) Open-world zero-intercept & unmodified primary-mouse crosshair protection
             {
               EiemPointerInteract::InteractDef lmbDef{};
               lmbDef.triggerVk = EiemPointerInteract::kVkLButton;
               lmbDef.modifiers = 0u;
               lmbDef.capture = EiemPointerInteract::CaptureMode::Drag;
               Require(!lmbDef.AllowsOpenWorldCrosshairTrigger(),
                       "Unmodified LMB must not trigger in locked open-world crosshair");
               Require(!lmbDef.AllowsGameInputCapture(false, false) &&
                       !lmbDef.AllowsGameInputCapture(false, true) &&
                       lmbDef.AllowsGameInputCapture(true, false),
                       "Game input capture must be restricted to UI Preview only");

               EiemPointerInteract::InteractDef rmbDef = lmbDef;
               rmbDef.triggerVk = EiemPointerInteract::kVkRButton;
               Require(!rmbDef.AllowsOpenWorldCrosshairTrigger(),
                       "Unmodified RMB must not trigger in locked open-world crosshair");

               EiemPointerInteract::InteractDef ctrlLmbDef = lmbDef;
               ctrlLmbDef.modifiers = EiemPointerInteract::kModCtrl;
               Require(ctrlLmbDef.AllowsOpenWorldCrosshairTrigger() &&
                       !ctrlLmbDef.AllowsGameInputCapture(false, false),
                       "Ctrl+LMB should work in crosshair without swallowing open-world input");

               EiemPointerInteract::InteractDef sideDef = lmbDef;
               sideDef.triggerVk = EiemPointerInteract::kVkXButton1;
               Require(sideDef.AllowsOpenWorldCrosshairTrigger() &&
                       !sideDef.AllowsGameInputCapture(false, false),
                       "MOUSE4 should work in crosshair without swallowing open-world input");

               EiemPointerInteract::InteractDef noneCapDef = lmbDef;
               noneCapDef.capture = EiemPointerInteract::CaptureMode::None;
               Require(!noneCapDef.AllowsGameInputCapture(true, false),
                       "capture=none must never capture even in UI Preview");
             }
           }
         }
       }
     }
   }
 }
 bool failed=false;try{auto bad=P::Expression("1 / 0",{},"test");bad->Evaluate({});}catch(const std::exception&){failed=true;}Require(failed,"division zero accepted");
 std::cout<<"PASS control program: ordered actions, arithmetic, typed parameters, UI, cycles, material binding, face rules, timeline pairing, source preservation, pointer/interact/spring/pull/look_at\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
