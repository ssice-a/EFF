"""Run the production cloth weight callbacks through a control-only F10 using IL2CPP doubles."""
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "src"


def section(text, start, end):
    pos = text.index(start)
    return text[pos:text.index(end, pos)]


def function(text, signature):
    return section(text, signature, "\n}") + "\n}\n"


def build_case():
    def source(name):
        return (SRC / f"eiem_{name}.h").read_text(encoding="utf-8")

    physics = source("entry_physics_runtime")
    bones = source("entry_bone_animation")
    layers = source("entry_cloth_layers")
    catalog = source("demand_author_resources")
    callbacks = (
        section(physics, "using WeightSetter =", "void LockStageWeight(")
        + function(physics, "bool InterceptStageWeight(")
        + section(physics, "void SetHasModPhysicsGroups(", "void Install(void** assemblies")
    )
    classification = (
        section(catalog, "  std::set<std::string> ControlOnlyFiles()const{", "  std::string ResourceDeclarations()const{")
        + section(catalog, "  bool HasPhysicsResources()const{",
                  "  std::shared_ptr<const EiemClothLayers::Document> GetClothLayers(")
    )
    # The fixture has authored physics but no pose/loop bones. Stop at the
    # production early returns and fail if the fixture reaches any pose code.
    cloth = (
        function(layers, "inline void RefreshControls() noexcept {")
        + function(layers, "inline void Forget(void* renderer) noexcept {")
        + section(layers, "inline void Register(void* renderer, const RuntimeControls::Spec& spec,",
                  "  if (!api.ready || !RuntimeShapes::Alive(renderer) || !skeleton) return;")
    )
    registration = (
        section(bones, "void Forget(void* renderer) noexcept {", "  for(auto key:found->second){")
        + "  std::abort();\n}\n"
        + function(bones, "void Register(void* renderer,const RuntimeControls::Spec& spec) {")
        + function(bones, "void RefreshControls(const std::set<std::string>& packages) {")
    )
    return (CASE.replace("// PHYSICS", callbacks)
            .replace("// CATALOG", classification)
            .replace("// CLOTH", cloth)
            .replace("// BONES", registration))


CASE = r"""
#define NOMINMAX
#include <windows.h>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <memory>
#include <atomic>
#include <unordered_set>
#include <limits>
#include "eiem_physics_component_identity.h"
#include "eiem_cloth_layers.h"
#include "eiem_demand_generation_diff.h"

void check(bool ok,const char* message) {
  if(!ok) throw std::runtime_error(message);
}
struct Object {
  std::string name;
  float authored=.8f, animator=.8f;
  int writes=0;
  float forwarded=-1;
  bool live=true;
};
void setter(void* obj,float x,void*) { auto& v=*(Object*)obj; ++v.writes; v.forwarded=x; }
void Log(const char*,...) {}
char nameToken,serializedToken;
int nameCalls=0;
std::string String(void* object){return ((Object*)object)->name;}
void readField(void* obj,void* field,void* dst) {
  auto& v=*(Object*)obj;
  *(float*)dst = field==&serializedToken?v.authored:v.animator;
}
void writeField(void* obj,void*,void* src){
  ((Object*)obj)->animator=*(float*)src;
}
auto il2cpp_field_get_value=&readField;
auto il2cpp_field_set_value=&writeField;
namespace RuntimeShapes {
  struct Ref {
    void* obj=nullptr;
    static Ref Make(void* ptr,bool){return {ptr};}
    void* Get()const{return obj&&((Object*)obj)->live?obj:nullptr;}
  };
  struct Binding {bool modelReady=true;Ref renderer;std::string marker;};
  std::map<void*,Binding> bound;
  void* Call(void* method,void* obj){if(method==&nameToken) ++nameCalls;return obj;}
  bool Alive(void* obj){return obj&&((Object*)obj)->live;}
  int RendererKind(void*){return 137;}
}
namespace PhysicsRuntime {
// PHYSICS
}
namespace RuntimeControls {
 struct Spec { std::string package="policy_pack",skeleton="rig",part="part",gameSkeleton;
   std::map<std::string,std::string> controls,sourceShapes; } spec;
 struct Anim {std::map<std::string,std::set<std::string>> bonePaths,gameBonePaths;
              std::set<std::string> faceSkeletons,gameShapeVariables;};
 std::map<std::string,Anim> animations;
 struct Owner { std::shared_ptr<int> program; } owner;
 std::map<std::string,Owner*> controlOwners{{spec.package,&owner}};
 std::set<std::string> disabledAppearanceMods,modFaceRules;
 const Spec* FindPartSpec(const std::string&){return &spec;}
}
namespace EiemAuthorBoneAnimation {struct Skeleton{std::vector<int> retargets;};}
struct Catalog {
 struct Resource{int kind; std::string path,type;};
 struct Manifest{struct{std::string script;}customGui;std::map<std::string,Resource>resources;}manifest_;
 std::map<std::string,std::string> clothLayerPaths_;
 std::shared_ptr<EiemClothLayers::Document> doc=std::make_shared<EiemClothLayers::Document>();
 auto GetClothLayers(const std::string&){return doc;}
 auto GetSkeleton(const std::string&){return std::make_shared<EiemAuthorBoneAnimation::Skeleton>();}
 std::vector<std::string> BonePalette(const std::string&){return {};}
// CATALOG
};
namespace DemandLoadingProbe {
 struct Author {Catalog* catalog;};
 struct Generation {std::map<std::string,Author*> authors;} state;
 auto CurrentInstalledGeneration() {return &state;}
}
namespace RuntimeGameBones {
 void Forget(void*){}
 bool HasModFaceRenderer(void*){return false;}
 void RefreshAnchors(const std::set<std::string>&){}
 template<class...Args> void Register(Args&&...){throw std::runtime_error("unexpected game bones");}
 void RegisterModFaceOwner(void*,const std::string&){}
}
namespace RuntimeClothLayers {
 struct Instance{RuntimeShapes::Ref renderer;std::string package;};
 std::map<void*,Instance> instances;
 std::atomic<bool> hasActiveInstances{false};
 void ReleaseWrites(Instance&){std::abort();}
// CLOTH
 throw std::runtime_error("unexpected pose binding");
}
}
namespace RuntimeBones {
 struct Bone{std::string package;};
 std::map<void*,Bone> bones;
 std::map<void*,std::vector<void*>> renderers;
 template<class...Args> void BindPalette(Args&&...){throw std::runtime_error("unexpected palette");}
// BONES
}
using namespace PhysicsRuntime;
namespace Diff=EiemDemandGenerationDiff;
using Mode=EiemClothLayers::WeightPolicyMode;
Diff::Mod fingerprint(const Catalog& cat,bool withPolicy){
  Diff::Mod mod;
  // Runtime-only cloth data does not change baked resource declarations.
  mod.root="same";mod.resourceDeclarations="unchanged-native-assets";
  mod.files={{"mod.ini",withPolicy?"A":"B"},{"body.physics","same"}};
  if(withPolicy) mod.files["cloth.bin"]="policy";
  mod.controlOnlyFiles=cat.ControlOnlyFiles();
  Diff::Target t;t.path="p";t.asset="body";t.rule="replace";mod.targets.insert(t);
  return mod;
}
void run(const std::string& test) {
  bool peer=test=="peer",fresh=test=="fresh",floor=test=="floor",explicitReg=test=="explicit";
  const auto& spec=RuntimeControls::spec;
  auto pkg=spec.package;
  auto name=EiemPhysicsComponentIdentity::Name(pkg,"0123456789abcdef0123456789abcdef");
  Object renderer{"renderer"},first{name},second{name};
  enabled=true;getName=&nameToken;dataGetter=&serializedToken;
  dataSimField=&serializedToken;simField=&nameToken;
  originalSetWeight=setter;originalSetWeightIgnorePlaying=setter;
  Catalog oldCat,nextCat;
  nextCat.manifest_.resources["physics"]={6,"body.physics","physics"};
  oldCat.manifest_.resources=nextCat.manifest_.resources;
  oldCat.manifest_.resources["cloth"]={13,"cloth.bin","cloth-layers"};
  oldCat.clothLayerPaths_[spec.skeleton]="cloth.bin";
  oldCat.doc->weightPolicies.push_back({"",floor?Mode::FollowWithFloor:Mode::FollowVanilla,.35f});
  auto previous=fingerprint(oldCat,true),next=fingerprint(nextCat,false);
  auto delta=Diff::Compare({{pkg,previous}},{{pkg,next}});
  check(delta.changed && delta.packages.count(pkg) && delta.controlOnlyPackages.count(pkg) &&
        delta.targets.empty(),"not control-only");
  DemandLoadingProbe::Author author{&oldCat};
  DemandLoadingProbe::state.authors[pkg]=&author;
  RuntimeShapes::bound[&renderer]={true,{&renderer},"marker"};
  SetHasModPhysicsGroups(oldCat.HasPhysicsResources());
  RuntimeBones::Register(&renderer,spec);
  check(hasWeightPolicies&&packageWeightPolicies.count(pkg),"register policy failed");
  if(peer)RegisterPackageWeightPolicies("unrelated",oldCat.doc->weightPolicies);
  if(explicitReg)RegisterAuthoredComponent(&first);
  SetWeight(&first,0.f,nullptr);
  check(first.writes==1&&std::abs(first.forwarded-(floor?.35f:0.f))<1e-6f,"initial policy not active");
  // Reload only the runtime cloth file; the same native physics component survives.
  author.catalog=&nextCat;
  SetHasModPhysicsGroups(nextCat.HasPhysicsResources());
  RuntimeBones::RefreshControls(delta.packages);
  if(fresh)first.live=false;
  PruneExpired();
  check(hasModPhysicsGroups&&!packageWeightPolicies.count(pkg),"physics or policy removal unexpected");
  check(bool(components.count(&first))==!fresh,"unexpected cache retention");
  Object& live=fresh?second:first;
  // Re-register a blank-name cache entry to isolate policy refresh from
  // cold component classification, which legitimately needs a Unity name.
  if(test=="empty")RegisterAuthoredComponent(&live);
  nameCalls=0;
  auto prior=live.writes;
  live.animator=0;
  if(floor)OnDidApplyAnimationPropertiesHook(&live,nullptr);
  SetWeight(&live,0.f,nullptr);
  SetWeightIgnorePlaying(&live,0.f,nullptr);
  if(!floor)OnDidApplyAnimationPropertiesHook(&live,nullptr);
  check(live.writes==prior,"deleted weight policy still forwards native setters");
  check(std::abs(live.animator-live.authored)<1e-6f,"animator did not recover the serialized weight");
  check(components.at(&live).weightMode==Mode::KeepAuthored,"cached policy still active");
  if(test=="empty")check(nameCalls==0,"empty policy registry called Unity GetName");
}
int main(int argc,char** argv) {
  if(argc!=2)return 2;
  try{
    run(argv[1]);
    std::cout<<"PASS physics policy reload: "<<argv[1]<<"\n";
    return 0;
  }catch(const std::exception& e){
    std::cerr<<"FAIL "<<argv[1]<<": "<<e.what()<<"\n";
    return 1;
  }
}
"""


def compile_case(directory):
    flags = ["cl", "/nologo", "/utf-8", "/std:c++17", "/EHsc", "/MT",
             f"/I{SRC}", "policy.cpp", "/Fepolicy.exe"]
    if shutil.which("cl") and os.environ.get("INCLUDE"):
        command = flags
    else:
        vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
        vs = subprocess.check_output([vswhere, "-latest", "-products", "*", "-requires",
                                      "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                      "-property", "installationPath"], text=True).strip()
        vc = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
        command = f'cmd /d /s /c "call "{vc}" >nul && {subprocess.list2cmdline(flags)}"'
    print(command, flush=True)
    subprocess.run(command, cwd=directory, check=True, timeout=120,
                   env=dict(os.environ, TEMP=str(directory), TMP=str(directory)))


def main():
    with TemporaryDirectory(prefix="eff-physics-policy-") as temp:
        directory = Path(temp)
        (directory / "policy.cpp").write_text(build_case(), encoding="utf-8")
        compile_case(directory)
        # Separate processes isolate all production statics between scenarios.
        for case in ("last", "floor", "peer", "fresh", "explicit", "empty"):
            subprocess.run([directory / "policy.exe", case], cwd=directory, check=True, timeout=15)


if __name__ == "__main__":
    main()
