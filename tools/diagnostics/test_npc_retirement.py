"""Exercise real NPC overlay selection, retirement, restore and surface cleanup in a CPU-only EXE."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def section(text, start, end):
    pos = text.index(start)
    return text[pos:text.index(end, pos)]


def probe():
    src = ROOT / "src"
    stage = (src / "eiem_entry_stage_spawn.h").read_text(encoding="utf-8-sig")
    surface = (src / "eiem_entry_character_surface.h").read_text(encoding="utf-8-sig")
    fixture = (ROOT / "tools/diagnostics/test_runtime_recovery.py").read_text(encoding="utf-8-sig")
    # Reuse the production smoke suite's Unity objects; inject setter spies only in doubles.
    doubles = section(fixture, "namespace NpcNativeCoverageTest {", "''' + span(spawn, 'struct ParsedEffMarker")
    doubles = doubles.replace("void *components =", "void *goTransform=nullptr; void *components =")
    doubles = doubles.replace("if (method == FullResourceReload::api.components)",
                              "if (Setter(method,self,args)) return nullptr; if (method == FullResourceReload::api.components)")
    apply = stage[stage.index("void ApplyNpcModOverlayEntryIfReady("):]
    # Skip disk I/O and native bone/mesh construction. Selection, snapshot, skip,
    # registration, exception recovery, restore, and metadata removal are production code.
    return (HARNESS
            .replace("// DOUBLES", doubles)
            .replace("// COVERAGE", section(stage, "struct ParsedEffMarker {", "// Safely releases any active Stage Replace"))
            .replace("// META", section(surface, "struct RootMeta {", "uint16_t activeGameStateMask"))
            .replace("// INDEX", section(surface, "void UnregisterRendererRuleOwners(void* renderer, RendererMeta& meta) noexcept {",
                                           "void RebuildRendererRuleMatches("))
            .replace("// OWNER", section(surface, "void ForgetSurfaceRenderer(", "void RestoreAllOutputs()"))
            .replace("// TYPES", section(stage, "struct NpcModTargetPlan {", "struct NpcModOverlayEntry {"))
            .replace("// RELEASE", section(stage, "void ReleaseStageDisplayAndSurfaceForOverlay(", "void PrepareNpcModOverlayEntry("))
            .replace("// APPLY_BEGIN", section(apply, "  bool released = false;", "    void* rootTr = FullResourceReload::api.goTransform"))
            .replace("// SNAPSHOT", section(apply, "    auto saveVanillaSmr =", "    auto assignRendererMaterial ="))
            .replace("// PLANS", section(apply, "    size_t appliedTargets = 0;", "        void* origTr = RuntimeGameBones::api.componentTransform"))
            .replace("// APPLY_END", section(apply, "    released = false;", "void ObserveNpcForModOverlay(")))


HARNESS = r'''
#define NOMINMAX
#include <iostream>
#include <unordered_set>
#include <unordered_map>
#include "eiem_native_random_access.h"
#include "eiem_control_program.h"
#include "eiem_material_switch_plan.h"
#include "eiem_rig_profile.h"
namespace RuntimeShapes {
struct Ref {
  void* handle=nullptr;
  static Ref Make(void* p,bool){return {p};}
  void* Get()const{return handle;}
};
}
void Log(const char*,...){}
int enableKey, forceKey, materialKey, enabledWrites=0, forceWrites=0;
bool enabled=true,forceOff=false,failForce=false;
bool Setter(void* method,void*,void** args){
  if(method==&enableKey){enabled=*(unsigned char*)args[0]!=0;++enabledWrites;return true;}
  if(method==&forceKey){
    if(failForce)throw std::runtime_error("simulated setter failure");
    forceOff=*(unsigned char*)args[0]!=0;++forceWrites;return true;
  }
  return false;
}
// DOUBLES
// COVERAGE
int displays=0,registrations=0,weather=0,destroyed=0;
uint64_t npcOverlayRevision=0;
bool throwAfterMutation=false,throwOnRegister=false;
using Trace=std::map<std::string,std::string>;
Trace calls;
namespace RuntimeShapes {
bool managedAlive=true;
bool ActualEnabled(void*){return enabled;}
size_t RegisterModel(void*){
  ++registrations;
  if(throwOnRegister)throw std::runtime_error("simulated registration failure");
  return 1;
}
void RetireRenderer(void* r,bool keep){if(keep)std::abort();calls[String(r)]+='S';}
}
namespace RuntimeMaterials {void Forget(void* r){calls[String(r)]+='M';}}
namespace RendererCompositor {
void RetireRenderer(void* r,bool suspend,bool keep){
  if(suspend||keep)std::abort();calls[String(r)]+='C';
}
void ClearSurfaceLayer(void* r){calls[String(r)]+='L';}
}
namespace FullResourceReload {bool RootContains(void*,void*){return false;}}
namespace UnityApi {
bool Main(){return true;}
bool IsDeadReleasingKey(void*){return false;}
bool Alive(void* r){return r!=nullptr;}
void *smrBonesGet=nullptr,*smrRootBoneGet=nullptr,*smrSkinningRootGet=nullptr;
void *rendererSharedMaterials=&mComponents,*rendererForceOffGet=&mVertCount;
}
namespace RuntimeCharacterSurface {
std::unordered_set<void*> activeLayer1Renderers;
std::unordered_map<void*,Ref> candidates;
// META
// INDEX
// OWNER
}
struct SlotInstance {
  Ref root;void* boundRootPtr=nullptr;bool display=true;
  void ReleaseDisplay(){display=false;++displays;}
};
std::map<int,SlotInstance> slots;
template<class F> void ForEachSlotInstance(SlotInstance& inst,F func){func(inst);}
struct FakeAsset {Ref object;};
struct FakeBundle {std::map<std::string,FakeAsset> assets;};
struct NpcModPartLoad {
  bool failed=false,additive=false;
  FakeBundle* meshBundle=nullptr;
  std::string meshAssetPath="mesh";
};
// TYPES
struct NpcModOverlayEntry {
  Ref root;
  bool applied=false,isStage=true,hadActiveMods=true;
  std::string charId="mixed";
  std::vector<NpcModTargetPlan> plans;
  std::map<void*,SavedVanillaSmr> savedSmrs;
  std::vector<Ref> createdSiblings;
};
struct {
  void *setRendererEnabled=&enableKey,*setForceRenderingOff=&forceKey,*setSharedMaterials=&materialKey;
  void *setObjectName=nullptr,*setSkinRootBone=nullptr,*setSkinningRoot=nullptr;
  void *setSkinBones=nullptr,*setSkinMesh=nullptr;
  void (*setSkinningRootIcall)(void*,void*)=nullptr;
} api;
void InvalidateStageSlotWeatherCache(void*){++weather;}
void RetireNpcOverlayPlans(NpcModOverlayEntry&,bool){}
void SetTransformParent(void*,void*,bool){}
void SafeDestroySpawnedObject(Ref&,bool,const char*,const std::string&){++destroyed;}
void* il2cpp_string_new(const char*){return nullptr;}
// RELEASE
void Apply(NpcModOverlayEntry& entry){
  if(entry.applied)return;
  void* rootGo=entry.root.Get();
  // APPLY_BEGIN
    // SNAPSHOT
    // PLANS
        if(throwAfterMutation)throw std::runtime_error("simulated native mutation failure");
      }
    }
    // APPLY_END

int run(){
  namespace S=RuntimeCharacterSurface;
  Obj root{ObjKind::Root,"storyRoot"},outside{ObjKind::Root,"outside"},parent{ObjKind::Tr,"root"};
  struct Part {
    Obj mesh,go,tr,smr;
    Part(std::string name,Obj& p)
        :mesh{ObjKind::Mesh,"p_"+name+"_lod0"},go{ObjKind::Go,name},
         tr{ObjKind::Tr,name,nullptr,nullptr,&p},smr{ObjKind::Smr,name,&go,&tr,nullptr,&mesh}{}
  };
  Part hair("hair",parent),body("body",parent),eye("eye",parent),ear("ear",parent),other("other",parent);
  Part coat("coat",parent),sib("sibling",parent);
  Obj anchor{ObjKind::Tr,EiemDirectory::RendererPartTag("","p_hair_lod0__EFF_PART_"+std::string(64,'a'))};
  hair.tr.children={&anchor};
  root.smrs={&hair.smr,&body.smr,&eye.smr,&ear.smr,&coat.smr};
  outside.smrs={&other.smr};
  FakeBundle bundle;bundle.assets["mesh"].object={&body.mesh};
  NpcModPartLoad ready{false,false,&bundle},failed{true,false,&bundle},additive{false,true,&bundle};
  auto plan=[](const char* target,std::vector<NpcModPartLoad> parts,bool skip=false){
    NpcModTargetPlan p;p.target.asset=std::string("p_")+target+"_lod0";p.parts=std::move(parts);p.skip=skip;
    return p;
  };
  NpcModOverlayEntry entry;
  int failures=0;
  auto check=[&](bool ok,const char* label){
    std::cout<<(ok?"PASS ":"FAIL ")<<label<<"\n";
    if(!ok)++failures;
  };
  auto seed=[&](Obj* owner,Obj* r){
    auto& rm=S::rootMetas[owner];rm.ref={owner};rm.renderers.push_back(r);
    auto& legacy=S::roots[owner];legacy.object={owner};legacy.renderers.push_back({r});
    auto& meta=S::rendererMetas[r];meta.ref={r};meta.root=owner;meta.matchedRuleOwners={"test"};
    S::renderersByRuleOwner["test"].insert(r);
    S::activeLayer1Renderers.insert(r);S::candidates[r]={r};
    S::dynamicRenderers.insert(r);S::gameStateRenderers.insert(r);S::mouseRenderers.insert(r);
    S::interactRenderers.insert(r);S::materialsDirty.insert(r);S::pendingShaderRenderers.insert(r);
  };
  auto reset=[&](){
    calls.clear();
    enabledWrites=forceWrites=displays=registrations=weather=destroyed=0;
    enabled=true;forceOff=failForce=throwAfterMutation=throwOnRegister=false;
    npcOverlayRevision=0;
    entry={};entry.root={&root};
    slots[1]=SlotInstance{Ref{&root}};
    S::rootMetas.clear();S::rendererMetas.clear();S::activeLayer1Renderers.clear();S::roots.clear();
    S::renderersByRuleOwner.clear();S::candidates.clear();S::dynamicRenderers.clear();S::gameStateRenderers.clear();
    S::mouseRenderers.clear();S::interactRenderers.clear();S::materialsDirty.clear();S::pendingShaderRenderers.clear();
    for(auto* owner:{&root,&outside})for(auto* r:owner->smrs)seed(owner,r);
  };
  reset();
  auto coverage=ClassifyNpcNativeCoverage(&root);
  check(coverage.nativeSmrs.size()==1 && coverage.nativeSmrs.count(&hair.smr) &&
        coverage.vanillaCandidates.size()==4,"one in-place native hair and four vanilla meshes");
  entry.plans={plan("hair",{ready}),plan("eye",{failed})};
  Apply(entry);
  check(calls.empty()&&!displays&&entry.savedSmrs.empty(),"fully covered and failed plans do not retire");
  reset();
  entry.plans={plan("hair",{ready}),plan("body",{ready}),plan("body",{ready}),plan("eye",{failed})};
  S::rootMetas[&body.smr].renderers={&body.smr};
  S::rootMetas[&root].renderers.push_back(&body.smr);
  S::roots[&root].renderers.push_back({&body.smr});
  Apply(entry);
  const Trace bodyOnly{{"body","LSMC"}};
  check(calls==bodyOnly&&entry.savedSmrs.size()==1,"mixed plan clears only body in Layer-Shapes-Materials-Compositor order");
  check(displays==1&&registrations==1&&weather==1&&npcOverlayRevision==1,"one display release and one model refresh");
  check(!S::rootMetas.count(&body.smr)&&S::rootMetas.at(&root).renderers.size()==4&&
        S::roots.at(&root).renderers.size()==4,"remove duplicate and fallback membership, keep other root members");
  check(!S::rendererMetas.count(&body.smr)&&!S::renderersByRuleOwner.at("test").count(&body.smr)&&
        !S::dynamicRenderers.count(&body.smr)&&!S::gameStateRenderers.count(&body.smr)&&
        !S::interactRenderers.count(&body.smr)&&!S::mouseRenderers.count(&body.smr)&&
        !S::materialsDirty.count(&body.smr)&&!S::pendingShaderRenderers.count(&body.smr)&&
        !S::candidates.count(&body.smr),"remove all affected renderer indices");
  check(S::rendererMetas.count(&hair.smr)&&S::activeLayer1Renderers.count(&ear.smr)&&
        S::activeLayer1Renderers.count(&eye.smr)&&S::activeLayer1Renderers.count(&other.smr),
        "native hair, unrelated eye/ear and outside root retain output");
  Apply(entry);
  check(calls==bodyOnly&&registrations==1,"repeat application cannot double bind");
  seed(&root,&body.smr);
  calls.clear();enabled=false;forceOff=true;
  RestoreNpcModOverlayEntry(entry);
  check(calls==bodyOnly&&registrations==2&&npcOverlayRevision==2,"restore only saved body and refresh once");
  check(!enabled&&forceOff&&!enabledWrites&&!forceWrites,"normal replacement leaves game visibility changes intact");
  reset();
  entry.plans={plan("body",{failed,ready}),plan("coat",{ready}),plan("eye",{failed}),plan("ear",{additive})};
  Apply(entry);
  check(calls==Trace{{"body","LSMC"},{"coat","LSMC"}}&&entry.savedSmrs.size()==2,
        "multi-target partial success excludes failed parts and read-only additive donors");
  reset();
  entry.plans={plan("body",{additive})};
  Apply(entry);
  check(calls.empty()&&entry.savedSmrs.empty()&&displays==1&&registrations==1,"additive-only refresh preserves its donor");
  seed(&root,&sib.smr);sib.go.smrs={&sib.smr};entry.createdSiblings={{&sib.go}};
  RestoreNpcModOverlayEntry(entry);
  check(calls==Trace{{"sibling","LSMC"}}&&destroyed==1,"restore retires only an additive sibling");
  reset();
  ReleaseStageDisplayAndSurfaceForOverlay(&root,{});
  check(calls.empty()&&S::activeLayer1Renderers.size()==6,"empty target set cannot clear the root");
  entry.plans={plan("body",{},true)};
  Apply(entry);
  check(!enabled&&forceOff&&enabledWrites==1&&forceWrites==1,"skip sets both visibility fields");
  RestoreNpcModOverlayEntry(entry);
  check(enabled&&!forceOff&&enabledWrites==2&&forceWrites==2,"skip restores both owned fields");
  reset();
  entry.plans={plan("body",{},true)};
  failForce=true;Apply(entry);failForce=false;forceOff=true;
  RestoreNpcModOverlayEntry(entry);
  check(enabled&&forceOff&&enabledWrites==2&&!forceWrites,"failed setter grants no restore ownership");
  reset();
  entry.plans={plan("body",{ready})};throwAfterMutation=true;throwOnRegister=true;
  Apply(entry);Apply(entry);
  check(entry.applied&&registrations==1&&weather==1&&npcOverlayRevision==1&&calls==bodyOnly,
        "partial failure requests one refresh even if registration throws");
  reset();
  entry.plans={plan("body",{ready})};Apply(entry);
  calls.clear();seed(&outside,&body.smr);
  S::OwnerReleasing(&root);
  check(calls==Trace{{"hair","L"},{"eye","L"},{"ear","L"},{"coat","L"}}&&
        S::activeLayer1Renderers.count(&body.smr)&&S::rootMetas.count(&outside),
        "full owner release still clears remaining root, not a rebound renderer");
  return failures?1:0;
}
}
int main(){return NpcNativeCoverageTest::run();}
'''


def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output(
        [vswhere, "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
         "-property", "installationPath"], text=True).strip()
    vc = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    with TemporaryDirectory() as tmp:
        (Path(tmp) / "npc.cpp").write_text(probe(), encoding="utf8")
        cmd = (f'call "{vc}" >nul && cl /nologo /utf-8 /EHsc /std:c++17 /MT '
               f'/I"{ROOT / "src"}" npc.cpp bcrypt.lib /Fenpc.exe')
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        return subprocess.run([Path(tmp) / "npc.exe"], cwd=tmp, timeout=30).returncode


if __name__ == "__main__":
    raise SystemExit(main())
