"""MSVC regression for transient material overrides, same-value reloads and scalar handoff."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def excerpt(t, begin, end):
    pos = t.index(begin)
    return t[pos:t.index(end, pos)]


MOCK = r'''
#include "eiem_renderer_compositor_core.h"
#include <atomic>
#include <array>
#include <cfloat>
#include <cmath>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <unordered_map>
using ULONGLONG=unsigned long long;
using std::string;
using Dict=std::map<string,double>;
std::atomic<bool> active{true};
int renderer, mesh, submissions=0, samplesRead=0;
bool enabled=true, external=false;
struct Ref {
  void* p=nullptr;
  void* Get()const{return p;}
  static Ref Make(void* p,bool){return {p};}
};
void Require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void Log(const char*,...){}
struct {bool DetailedDiagnostics(){return false;}} settings;
namespace EiemAnimationSamples{
  struct Activity{};
  struct Owner{explicit Owner(std::shared_ptr<Activity>){}};
}
namespace EiemControlRenderRules{
  struct Dissolve{string keyword,texture;float Value(float w)const{return w;}};
}
struct Source{std::shared_ptr<EiemAnimationSamples::Activity> activity;};
struct Clip{Dict tracks;std::shared_ptr<Source> sampleSource;};
struct Package{std::map<string,Clip> shapeAnimations;};
namespace UnityApi{bool Alive(void* p){return p!=nullptr;}}
namespace RuntimeShapes{
  bool ActualEnabled(void*){return enabled;}
  bool ActiveInHierarchy(void*){return enabled;}
  void* SourceMesh(void*){return &mesh;}
  bool OwnsMesh(void*,void* a,void* b){return a==b;}
}
namespace RendererCompositor{
  struct MaterialAnimLayer {
    Ref expectedSourceMaterial,dissolveTexture;
    EiemRender::FloatPropList animFloats,dissolveFloats;
    EiemRender::VecPropList animVecs,dissolveVecs;
    bool hasDissolve=false,dissolveWaitingForMask=false,dissolveRequiresBaseShader=false,dissolveVisible=false;
    int dissolveTexId=0;
    string dissolveKeyword;
    bool Empty()const{return animFloats.empty() && animVecs.empty() && !hasDissolve;}
  } live;
  void* CurrentLayer2BaseMaterial(void*){return nullptr;}
  bool HasExternalMaterialOverride(void*){return external;}
  bool SyncExternalOverrideIfRestored(void*){return false;}
  void SetMaterialAnimLayer(void*,const MaterialAnimLayer& v){live=v;++submissions;}
  void ClearMaterialAnimLayer(void*){live={};++submissions;}
}
namespace RuntimeControls{
  struct{bool modsHidden=false,stopping=false;}panel;
  struct Player{Dict output;};
  std::map<string,Player> animations;
  std::map<string,std::set<string>> continuousChannels;
  Dict effective,stage;
  uint64_t revision=1,state=1;
  uint64_t StateRevision(const string&){return state;}
  const Dict& EffectiveValues(const string&){++samplesRead;return effective;}
  std::optional<double> AnimationScalarSample(const string& p,const string& v){
    if(stage.count(v))return stage.at(v);
    const auto& out=animations.at(p).output;
    if(out.count(v))return out.at(v);
    return {};
  }
  // TWEEN
}
namespace M {
  // TYPES
  std::set<void*> dissolving;
  // SUBMIT
  // DEFINE
  void Forget(void*){throw std::runtime_error("unexpected forget");}
  void Observe(Bound& b){b.observed=true;}
  // CANCEL
  void Tick(int curFrame) {
    const bool assigned=true;
    for(auto& pair:bound){
      auto& b=pair.second;
      auto renderer=b.renderer.Get();
      // CHECK
    }
  }
}
'''

CASE = r'''
int main(){
  using namespace RuntimeControls;
  using RendererCompositor::live;
  int errors=0,frame=1;
  auto check=[&](bool valid,const char* name){
    std::cout<<(valid?"PASS ":"FAIL ")<<name<<"\n";
    errors+=!valid;
  };
  auto& b=M::bound[&renderer];
  b.package="P";b.renderer={&renderer};b.mesh={&mesh};
  auto& output=animations["P"].output;
  continuousChannels["P"].insert("alpha");
  effective["alpha"]=.75;
  auto define=[&](int id,int component,bool sampled=false){
    M::Property prop{"COLOR","base",id,{}};
    prop.channels[component]={"driver","alpha",sampled,{}};
    M::Define(b,Package{},{prop});
  };
  auto tick=[&](double dt=0.0){M::Tick(frame++);AdvanceMaterialTweens(dt);};
  auto value=[&](float v,int id=9,int c=3){
    if(live.animVecs.size()!=1)return false;
    auto& [pid,ov]=live.animVecs[0];
    return pid==id && ov.mask==(1<<c) && ov.colorMask==ov.mask && std::abs(ov.values[c]-v)<1.e-6f;
  };
  auto tween=[&](double from,double to){materialTweens["P"]["driver"]={from,to,1};};
  define(9,3);tick();
  int reads=samplesRead;
  tick();tick();
  check(value(.75f)&&reads==samplesRead && submissions==1,"steady cache avoids repeated work");
  tween(.75,.25);tick(.5);tick(.5);
  check(value(.5f),"intermediate alpha");
  tick();check(value(.25f),"endpoint visible once");
  tick();check(value(.75f),"expiry restores slider without revision");
  tween(.625,0);tick();materialTweens.clear();tick();
  check(value(.75f),"explicit clear restores slider");
  tween(.5,0);tick();enabled=false;tick();materialTweens.clear();tick();enabled=true;tick();
  check(value(.75f),"inactive LOD cannot retain stale alpha");
  tween(.125,0);tick();external=true;materialTweens.clear();
  const int prior=submissions;tick();
  check(submissions==prior,"external owner preserved");
  external=false;tick();check(value(.75f),"external release sees current value");
  ++state;tick();
  b.dissolve.emplace();b.dissolve->profile=std::make_shared<EiemControlRenderRules::Dissolve>();
  M::dissolving.insert(&renderer);
  tween(.125,0);
  M::SubmitLayer2(b,M::Current(b));M::CancelDissolve(&renderer);
  materialTweens.clear();tick();
  check(!live.hasDissolve&&value(.75f),"dissolve cancellation cannot certify transient sample");
  ++state;tick();++revision;
  define(17,0);tick();
  check(value(.75f,17,0),"F10 remaps same driver/value to a new id and mask");
  ++revision;++state;define(19,2);tick();
  check(value(.75f,19,2),"F10 remaps identical values even with revision bump");
  ++revision;++state;define(9,3,true);output["alpha"]=.25;stage["alpha"]=.5;tick();
  check(value(.5f),"sampled stage scalar overrides player sample");
  stage.clear();++state;tick();check(value(.25f),"sampled player output resumes");
  output.clear();++state;tick();check(live.Empty(),"sampled channel released when idle");
  continuousChannels.clear();++revision;++state;define(9,3);
  stage["alpha"]=.5;effective["alpha"]=.625;tick();
  check(value(.625f),"stage activates non-continuous computed channel");
  stage.clear();++state;tick();check(live.Empty(),"unsampled computed channel released");
  return errors?1:0;
}
'''


def source(material, controls):
    return (MOCK.replace('// TWEEN', excerpt(controls, 'struct MaterialTween {', 'uint32_t EnvironmentBits('))
            .replace('// TYPES', excerpt(material, 'using Components =', 'bool enabled = false;'))
            .replace('// SUBMIT', excerpt(material, 'bool Channel(', 'bool SampleCutoff('))
            .replace('// DEFINE', excerpt(material, 'void Define(', '// Only retire the binding'))
            .replace('// CANCEL', excerpt(material, 'void CancelDissolve(void* renderer) noexcept {',
                                           'std::optional<bool> DissolveVisibility('))
            .replace('// CHECK', excerpt(material, '      if ((b.dissolve && !b.dissolve->WaitingForMask())',
                                          '    } catch (const std::exception& e) { Failed(b, "frame", e);'))) + CASE


def main():
    vswhere = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio/Installer/vswhere.exe'
    install = subprocess.check_output([vswhere, '-latest', '-products', '*', '-requires',
                                       'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
                                       '-property', 'installationPath'], text=True).strip()
    vc = Path(install) / 'VC/Auxiliary/Build/vcvars64.bat'
    material = (ROOT / 'src/eiem_entry_material_animation.h').read_text(encoding='utf-8-sig')
    controls = (ROOT / 'src/eiem_entry_controls.h').read_text(encoding='utf-8-sig')
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'tween.exe'
        (Path(tmp) / 'tween.cpp').write_text(source(material, controls), encoding='utf8')
        cmd = (f'call "{vc}" >nul && cl /nologo /utf-8 /std:c++17 /O2 /EHsc /MT '
               f'/I"{ROOT / "src"}" tween.cpp /Fetween.exe')
        subprocess.run('cmd /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        raise SystemExit(subprocess.run([exe], cwd=tmp, timeout=20).returncode)


if __name__ == '__main__':
    main()
