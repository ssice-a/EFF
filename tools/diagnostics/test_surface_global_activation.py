"""MSVC EXE regression: package-local updates must wake and retire global renderer rules."""
from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def section(text, start, stop):
    first = text.index(start)
    return text[first:text.index(stop, first)]


def probe(src):
    surface = (src / "eiem_entry_character_surface.h").read_text(encoding="utf-8-sig")
    controls = (src / "eiem_entry_controls.h").read_text(encoding="utf-8-sig")
    # Exercise the production gate, indices, evaluator, reconciliation and package fast path.
    # Replace Unity root enumeration with one always-bound mod and one world-only renderer.
    frame = section(surface, "void Frame(int frame, double dt)", "    if (!materialsDirty.empty())")
    frame += section(surface, "    // Fast path: 2a-pkg)", "    // Fast path: 2b)") + "  }\n}\n"
    rules = section(surface, "void HoistRuleOwnerVars(", "  // Build helper lookup by root")
    gate = "bool AnyGlobalRulePotentiallyActive() noexcept {"
    assert rules.count(gate) == 1
    rules = rules.replace(gate, gate + "\n  ++gateChecks;")
    return (HARNESS
            .replace("// DIRTY", section(controls, "void MarkDirtyRendererRulePackage(", "void Changed("))
            .replace("// METADATA", section(surface, "std::unordered_set<void*> activeLayer1Renderers;", "void CopyPerDraw("))
            .replace("// FLAGS", section(surface, "void RefreshRendererRuleFlags()", "void SampleGameState("))
            .replace("// DESIRED", section(surface, "struct DesiredVecState {", "void ApplyDesiredToRenderer("))
            .replace("// RULES", rules)
            .replace("// EVAL MODE", section(surface, "  const bool needFullEval =", "  for (void* root : orderedOwnerRoots)"))
            .replace("// TRACK IDENTITY", section(surface, "if (touched && !", "changedRenderers.insert(r);")
                     + "changedRenderers.insert(r);")
            .replace("// RETIRE", section(surface, "  // Prune retired roots", "// ---------- Legacy characterSurface Path"))
            .replace("// FRAME", frame))


HARNESS = r'''
#include "eiem_control_render_rules.h"
#include <iostream>
#include <unordered_set>
using Rule = EiemControlRenderRules::RendererRule;
struct Package { std::string id; } spring{"spring"}, local{"local"};
int worldMesh, localMesh, gateChecks=0, scans=0, clears=0;
std::unordered_map<void*,int> writes;
std::unordered_map<void*,float> opacity;
int newMesh;
bool switchOwner=false;
bool addMesh=false;
std::unordered_set<void*> visible;
struct Ref {void* ptr{}; void* Get()const{return ptr;}};
struct Patch {uint32_t mask=0,bits=0;};
std::atomic_bool active{true};
int wetShift=0,snowShift=8,rainShift=16,wetLocalShift=24;
void Log(const char*,...){}
namespace UnityApi { bool Alive(void* r){return r!=nullptr;} }
namespace RuntimeShapes { using UnityApi::Alive; std::atomic<uint64_t> boundRevision{0}; }
namespace RuntimeStory { uint64_t ActorRevision(){return 0;} }
namespace RuntimePointer { uint64_t mouse=0,interact=0;
uint64_t MouseRevision(){return mouse;} uint64_t InteractRevision(){return interact;} }
namespace RuntimeStage { uint64_t spawnRevision=0; uint64_t NpcOverlayRevision(){return 0;} }
namespace FullResourceReload { uint64_t ownerRevision=0,materialCloneRevision=0; }
namespace RendererCompositor {
bool perDrawHooksEnabled=true;
std::atomic_bool watchMaterialChanges{false};
std::atomic_uint activePerDrawCount{0},activeMatCount{0},activeVisCount{0};
void ClearSurfaceLayer(void* r){visible.erase(r); ++clears;}
}
namespace RuntimeControls {
struct Route {Package* owner; Rule* rule;};
struct {
  std::vector<Route> rendererRules;
  bool hasGlobalRendererRules=true,hasModLocalRendererRules=true,hasGameStateRendererRules=false;
  bool hasPointerRendererRules=true,hasMouseRendererRules=true,hasInteractRendererRules=true,hasDynamicRendererRules=true;
  std::set<std::string> rendererRuleOwners{"spring","local"},surfaceOwners,conditionalDissolveOwners;
  std::unordered_set<std::string> dirtyRuleValuePackages;
  uint64_t dirtyRuleValuePkgRevision=0;
} renderRules;
struct {bool modsHidden=false,stopping=false;} panel;
bool nativeSceneLoading=false,surfaceDirty=false,dissolveRulesDirty=false;
std::map<std::string,uint64_t> stateRevisions,shapeStateRevisions;
std::set<std::string> globalClothOwners,globalBonePoseOwners,faceRuleOwners;
uint64_t valueRevision=0,shapeValueRevision=0,globalClothRevision=0,globalBonePoseRevision=0,faceRuleRevision=0;
uint64_t rendererRulesRevision=1,rendererRuleValuesRevision=1;
void RefreshGlobalBonePoseNonCustomFlags(){}
EiemVariables values{{"$alpha",0.0}}, localValues{{"$alpha",.3}};
const EiemVariables& EffectiveValues(const std::string& id){return id=="spring"?values:localValues;}
// DIRTY
}
// METADATA
// FLAGS
// DESIRED
void SampleGameState(int,double){}
void RestoreAllOutputs(){std::abort();}
bool IsLitShaderName(const std::string&){return false;}
int PropertyId(const std::string&){return 1;}
std::pair<bool,bool> QueryRendererHasProperty(void*,RendererMeta&,const char*){return {true,true};}
double CbReadGameState(void*,EiemRendererQuery::GameStateKind){return 0;}
struct EvalUserData {void* r; RendererMeta* meta; const RootMeta* root; const std::string* id;};
EiemRendererQuery::EvalContext MakeEvalContext(EvalUserData& u,const EiemVariables* vars){
  EiemRendererQuery::EvalContext ctx;
  ctx.vars=vars;
  ctx.name=&u.meta->name;
  ctx.readGameState=CbReadGameState;
  return ctx;
}
void ApplyDesiredToRenderer(void* r,const Ref&,const DesiredRendererState& state){
  ++writes[r];
  if (!state.floats.empty()) opacity[r]=state.floats.begin()->second;
  else opacity.erase(r);
  if(state.visible.value_or(false)) visible.insert(r); else visible.erase(r);
  if(state.visible.has_value() || !state.floats.empty()) activeLayer1Renderers.insert(r);
  else if(activeLayer1Renderers.erase(r)) RendererCompositor::ClearSurfaceLayer(r);
}
// RULES
  ++scans;
  std::unordered_set<void*> nextOwners,aliveRenderers,changedRenderers;
  // EVAL MODE
  auto track=[&](void* r,const char* id){
    nextOwners.insert(r);
    aliveRenderers.insert(r);
    const bool touched=!rendererMetas.count(r) || rendererMetas.at(r).modPackage!=id;
    // TRACK IDENTITY
    rootMetas[r].ref.ptr=r;
    auto& meta=rendererMetas[r];
    meta.ref.ptr=meta.root=r;
    meta.modPackage=meta.name=id;
  };
  track(&localMesh,"local");
  if(addMesh) track(&newMesh,switchOwner?"other":"local");
  if(scanGlobalOwners) track(&worldMesh,"world");
// RETIRE
// FRAME
int main(){
  using namespace RuntimeControls;
  int failed=0;
  auto check=[&](bool ok,const char* test){
    std::cout<<(ok?"PASS ":"FAIL ")<<test<<"\n";
    if(!ok) ++failed;
  };
  Rule global,mod;
  global.whenExpr=EiemRendererQuery::Parse("$alpha > 0.5",values);
  global.action=Rule::ActionKind::Visible;
  global.valueExpr=EiemRendererQuery::Parse("1",values);
  mod.global=false;
  mod.action=Rule::ActionKind::MaterialFloat;
  mod.property="_Opacity";
  mod.valueExpr=EiemRendererQuery::Parse("$alpha",localValues);
  renderRules.rendererRules={{&spring,&global},{&local,&mod}};
  int frame=0;
  auto tick=[&]{writes.clear();Frame(++frame,0.016);};
  auto change=[&](double value){
    values["$alpha"]=value;
    ChangedFromSpring(spring.id);
    tick();
  };
  auto consumed=[&]{return renderRules.dirtyRuleValuePackages.empty() &&
      appliedDirtyPkgRevision==renderRules.dirtyRuleValuePkgRevision;};
  tick();
  check(!globalScanActive && scans==1 && rendererMetas.size()==1 && visible.empty(),"initial false: local only");
  int gates=gateChecks;
  ChangedFromSpring(local.id);
  tick();
  check(gateChecks==gates && scans==1 && writes[&localMesh]==1,"unrelated package skips global gate");
  change(.2);
  check(!globalScanActive && scans==1 && consumed(),"below threshold does not rescan");
  change(.8);
  check(globalScanActive && visible.size()==2 && scans==2,"spring false to true discovers world");
  check(renderersByRuleOwner.at(spring.id).size()==2 && writes[&worldMesh]==1 && writes[&localMesh]==1 &&
        consumed(),"first activation indexes and evaluates each target once");
  change(.9);
  check(scans==2 && writes[&worldMesh]==1 && writes[&localMesh]==1,"stable true uses targeted updates");
  gates=gateChecks;
  tick();
  check(gates==gateChecks && writes.empty(),"idle frame does no rule work");
  // Establish the active baseline independently of the rising edge on old builds.
  ++rendererRuleValuesRevision;
  tick();
  pendingShaderRenderers.insert(&worldMesh);
  int prevScans=scans;
  change(.1);
  check(!globalScanActive && scans==prevScans+1 && rendererMetas.size()==1 && rootMetas.size()==1,
        "spring true to false retires world");
  check(clears==1 && visible.empty() && activeLayer1Renderers.count(&localMesh) && writes[&localMesh]==1,
        "world restored once, local material preserved");
  check(!pendingShaderRenderers.count(&worldMesh) && !renderersByRuleOwner.at(spring.id).count(&worldMesh) &&
        consumed(),"no stale owner or shader retries");
  values["$alpha"]=.7;
  MarkDirtyRendererRulePackage(spring.id);
  nativeSceneLoading=true; tick();
  check(!globalScanActive && !consumed(),"loading defers activation without consuming dirtiness");
  nativeSceneLoading=false; tick();
  check(globalScanActive && visible.size()==2 && consumed(),"derived value activates after loading");
  values["$alpha"]=0;
  MarkDirtyRendererRulePackage(spring.id);
  tick();
  check(!globalScanActive && visible.empty() && clears==2 && consumed(),"derived value deactivates");
  addMesh=true;
  ++RuntimeShapes::boundRevision;
  localValues["$alpha"]=.7;
  ChangedFromSpring(local.id);
  tick();
  check(opacity[&localMesh]==.7f && opacity[&newMesh]==.7f && writes[&localMesh]==1 &&
        writes[&newMesh]==1 && consumed(),"bound change updates old and new opacity exactly once");
  ++RuntimeShapes::boundRevision;
  tick();
  check(writes.empty(),"unrelated owner change does not update static targets");
  change(.7);
  ++RuntimeStage::spawnRevision;
  localValues["$alpha"]=.2;
  ChangedFromSpring(local.id);
  tick();
  check(opacity[&localMesh]==.2f && writes[&newMesh]==1 && !writes.count(&worldMesh),
        "stage spawn updates dirty local package, not unrelated world");
  // Seed the same event indices maintained by RebuildRendererRuleMatches.
  auto event=[&](auto& set,uint64_t& revision){
    set.insert(&localMesh);
    ++revision;
    ++RuntimeStage::spawnRevision;
    tick();
    return writes.size()==1 && writes[&localMesh]==1;
  };
  check(event(gameStateRenderers,gameStateRevision),"owner change preserves game-state event");
  check(event(mouseRenderers,RuntimePointer::mouse),"owner change preserves mouse event");
  check(event(interactRenderers,RuntimePointer::interact),"owner change preserves interact event");
  ++gameStateRevision;
  ++RuntimePointer::mouse;
  ++RuntimePointer::interact;
  ++RuntimeStage::spawnRevision;
  localValues["$alpha"]=.4;
  ChangedFromSpring(local.id);
  tick();
  check(writes.size()==2 && writes[&localMesh]==1 && opacity[&localMesh]==.4f &&
        appliedMouseRevision==RuntimePointer::mouse && appliedInteractRevision==RuntimePointer::interact &&
        appliedGameStateRevision==gameStateRevision && consumed(),"overlapping events coalesce and consume once");
  ++RuntimeStage::spawnRevision;
  tick();
  check(writes.empty(),"events are not replayed on next owner change");
  // The same renderer has switched packages in the exact frame the slider changes.
  auto rebind=[&](bool other,double alpha) {
    switchOwner=other;
    ++RuntimeShapes::boundRevision;
    localValues["$alpha"]=alpha;
    ++rendererRuleValuesRevision;
    tick();
  };
  rebind(true,.61);
  check(!opacity.count(&newMesh) && opacity[&localMesh]==.61f && writes[&newMesh]==1 &&
        !renderersByRuleOwner.at(local.id).count(&newMesh),"slider plus rebind drops old package and opacity");
  rebind(false,.62);
  check(opacity[&newMesh]==.62f && writes[&newMesh]==1 && renderersByRuleOwner.at(local.id).count(&newMesh),
        "slider plus return restores current local rule and new value");
  global.whenExpr=EiemRendererQuery::Parse("game.frame > $alpha",values);
  ++rendererRulesRevision;
  tick();
  gates=gateChecks;
  change(.5);
  check(globalScanActive && gateChecks==gates,"per-frame condition never gates by package");
  // One owner can use a local structural filter and a global value action together.
  Rule mixed=mod;
  mixed.global=true;
  mixed.whereExpr=EiemRendererQuery::Parse("target.name == \"world\"",localValues);
  mod.whereExpr=EiemRendererQuery::Parse("$alpha > 0.5",localValues);
  renderRules.rendererRules.push_back({&local,&mixed});
  ++rendererRulesRevision;
  tick();
  localValues["$alpha"]=.85;
  ChangedFromSpring(local.id);
  tick();
  check(writes.size()==3 && writes[&localMesh]==1 && writes[&worldMesh]==1 &&
        opacity[&localMesh]==.85f && opacity[&worldMesh]==.85f,"mixed local where and global values update together");
  localValues["$alpha"]=.15;
  ChangedFromSpring(local.id);
  ++RuntimeStage::spawnRevision;
  tick();
  check(!opacity.count(&localMesh) && opacity[&worldMesh]==.15f && writes[&worldMesh]==1 &&
        writes[&localMesh]==1,"spawn rebuilds structural matches before targeted values");
  return failed?1:0;
}
'''


def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output(
        [vswhere, "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
         "-property", "installationPath"], text=True).strip()
    vc = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    src = ROOT / "src"
    with TemporaryDirectory() as temp:
        (Path(temp) / "activation.cpp").write_text(probe(src), encoding="utf-8")
        cmd = (f'call "{vc}" >nul && cl /nologo /utf-8 /EHsc /O2 /std:c++17 /MT /I"{src}" '
               "activation.cpp /Feactivation.exe")
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=temp, check=True)
        result = subprocess.run([Path(temp) / "activation.exe"], cwd=temp, timeout=20)
        raise SystemExit(result.returncode)


if __name__ == "__main__":
    main()
