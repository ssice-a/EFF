"""Exercise real stage clocks, effective scalar cache and both material sample paths (EXE only)."""
from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def function(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}", start) + 2] + "\n"


def build_case():
    def source(name):
        return (ROOT / "src" / name).read_text(encoding="utf-8")

    controls = source("eiem_entry_controls.h")
    stage = source("eiem_entry_stage.h")
    material = source("eiem_entry_material_animation.h")
    smoke = Path(__file__).with_name("anim_timeline_engine_smoke.cpp").read_text(encoding="utf-8")
    effective = function(controls, "const EiemVariables& EffectiveValues(const std::string& package){")
    return (
        HEADER
        + smoke[smoke.index("void Check("):smoke.index("void TestSessionsAndSyncMasterPromotion()")]
        + GLOBALS
        + effective.replace("RuntimePointer::LookupCallback", "nullptr")
        + function(controls, "std::optional<double> AnimationScalarSample(")
        + "}\n"
        + function(stage, "void StageScalarGateChanged(")
        + function(stage, "void ClearPendingPlacementOnSurvivingSessions(")
        + material[material.index("using Samples = "):material.index("struct Dissolve {")]
        + BOUND
        + function(material, "bool Channel(")
        + function(material, "Samples Current(")
        + TEST
    )


HEADER = r"""
#define NOMINMAX
#define EIEM_PANEL_TEST
#include <windows.h>
#include <iostream>
#include <optional>
#include <cfloat>
#include "eiem_anim_timeline_engine.h"
"""

GLOBALS = r"""
namespace RuntimeControls {
std::map<std::string,EiemShapeAnimation::Player> animations;
std::map<std::string,const EiemDirectory::Package*> controlOwners;
std::map<std::string,EiemVariables> variables, effectiveValues;
std::map<std::string,uint64_t> stateRevisions, effectiveRevisions, effectiveEvaluations;
std::map<std::string,std::string> effectiveErrors;
std::map<std::string,std::set<std::string>> continuousChannels;
EiemAnim::AnimTimelineEngine stageEngine;
const uint64_t revision = 1;
void Changed(const std::string& pkg){ ++stateRevisions[pkg]; }
void Log(const char*, ...){}
std::optional<double> MaterialTweenValue(const std::string&,const std::string&){return {};}
"""

BOUND = r"""
bool active = true;
struct Bound {
  std::string package;
  uint64_t definitionRevision = RuntimeControls::revision;
  bool suspended = false;
  std::vector<Property> properties;
};
"""

TEST = r"""
int main(){
  using namespace RuntimeControls;
  using namespace EiemAnim;
  auto pkg = MakeStagePackage("StageAlpha");
  const auto& id = pkg.id;
  controlOwners[id] = &pkg;
  variables[id] = pkg.defaults;
  variables[id]["$scalar"] = 0.8;
  auto& player = animations[id];
  player.Prepare(pkg);
  auto& eng = stageEngine;
  Bound bound{id};
  Property property;
  property.channels[0] = {"raw","$scalar",true};
  property.channels[1] = {"gated","$scalar",false};
  property.channels[2] = {"default","$speed_a",true};
  bound.properties.push_back(property);
  auto check = [&](std::optional<double> expected, const char* message){
    auto result = Current(bound);
    Check(result.size() == (expected ? 2 : 0), message);
    if (expected) {
      Check(std::abs(result.at("raw") - *expected) < 1e-6, message);
      Check(std::abs(result.at("gated") - *expected) < 1e-6, message);
    }
    Check(effectiveErrors.empty(),"control evaluation exception");
  };
  Changed(id);
  check({}, "manual value cannot activate animation");
  continuousChannels[id].insert("$scalar");
  auto manual = Current(bound);
  Check(manual.size()==1 && manual.at("gated")==0.8,"continuous slider remains independent of sampled");
  continuousChannels.clear();
  player.output["$scalar"] = 0.6;
  Changed(id);
  check(0.6,"ordinary playback");
  AnimTimelineEngine::CreateStageOptions opts;
  opts.mode = StageMode::Free;
  opts.timelineId = "TimelineA";
  opts.pendingPlacement = true;
  auto a = eng.CreateStageSession(pkg,"StageMain",opts,&player,
      {"game:chr_0003_endminf","game:chr_0017_yvonne"});
  Check(bool(a),"create first group");
  Changed(id);
  check(0.6,"pending falls through to ordinary playback");
  ClearPendingPlacementOnSurvivingSessions();
  check(0.0,"valid zero sample overrides player");
  auto rev = stateRevisions.at(id);
  auto count = effectiveEvaluations.at(id);
  ClearPendingPlacementOnSurvivingSessions();
  for(int n=0;n<100;++n) check(0.0,"steady repeated bindings");
  Check(rev==stateRevisions.at(id) && count==effectiveEvaluations.at(id),"duplicate dirty or resample");
  Check(eng.SetPaused(a,true) && eng.Seek(a,1.0),"pause and seek");
  Changed(id);
  check(0.25,"paused seek is visible immediately");
  std::set<std::string> dirty;
  bool tick=false, done=false;
  eng.AdvanceStageSessions(0.5,controlOwners,animations,effectiveValues,revision,false,false,tick,done,dirty);
  Check(dirty.empty(),"paused session advanced");
  auto& waiting = eng.sessions.at(a).stage->waitingForLead;
  waiting=true;
  StageScalarGateChanged(id);
  check(0.6,"waiting drops stage sample while paused");
  player.output.clear();
  Changed(id);
  check({},"waiting and player stopped");
  waiting=false;
  StageScalarGateChanged(id);
  check(0.25,"lead restored while paused");
  opts.timelineId = "TimelineB";
  opts.pendingPlacement = false;
  auto b = eng.CreateStageSession(pkg,"StageMain",opts,&player,
      {"game:chr_0005_chen","game:chr_0013_aglina"});
  Check(bool(b),"create second group");
  Changed(id);
  check(1.0,"top activation wins");
  eng.TouchActivation(a);
  Changed(id);
  check(0.25,"priority reorder while clocks do not advance");
  Check(eng.RemoveStageSession(a),"remove first group");
  Changed(id);
  check(1.0,"lower activation restored");
  eng.MergeLive({pkg},controlOwners);
  Check(eng.stageScalarSamples.empty(),"reload must drop old samples");
  Changed(id);
  check(1.0,"reload rebuilds active samples");
  eng.StopAllStageSessions();
  Changed(id);
  check({},"cleared stage has no samples");
  Check(eng.stageScalarSamples.empty(),"clear stage drops cache");
  Check(EffectiveValues(id).at("$scalar")==0.8,"manual value preserved");
  Check(!AnimationScalarSample("unknown","$scalar"),"unknown package");
  std::cout<<"PASS stage: sampled + gated, slider, player, zero, paused seek, waiting, pending, "
              "activation, removal, reload, stop, 100 repeated bindings without resampling\n";
}
"""


def main():
    case = build_case()
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([vswhere, "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    vc = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    with TemporaryDirectory() as temp:
        (Path(temp) / "stage.cpp").write_text(case, encoding="utf-8")
        cmd = (f'call "{vc}" >nul && cl /nologo /EHsc /std:c++17 /MT /utf-8 '
               f'/I"{ROOT / "src"}" stage.cpp /Festage.exe /link bcrypt.lib user32.lib')
        print(cmd, flush=True)
        subprocess.run('cmd /d /s /c "' + cmd + '"', cwd=temp, check=True)
        subprocess.run([Path(temp) / "stage.exe"], cwd=temp, timeout=20, check=True)


if __name__ == "__main__":
    main()
