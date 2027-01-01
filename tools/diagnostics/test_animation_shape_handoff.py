"""Exercise animation -> controller handoff and afterimage freezing with the real runtime functions."""
from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory

import test_snapshot_capture as snapshot

SRC = snapshot.ROOT / "src"


def fragment(header, start, end):
    text = (SRC / ("eiem_entry_" + header + ".h")).read_text(encoding="utf-8-sig")
    i = text.index(start)
    return text[i:text.index(end, i)]


ADAPTERS = r'''
#include <atomic>
#include <set>
namespace EiemControlProgram { constexpr float MaxShapeWeight=100; }
namespace EiemAnimationSamples { struct Data{}; }
namespace EiemSampledAnimation { double Sample(double v,double t){return v*t;} }
struct Clip {
  std::map<std::string,double> tracks;
  bool active=true;
  bool SamplesActive()const{return active;}
  double ScalarSamples(const std::string& var,const EiemAnimationSamples::Data*)const{return tracks.at(var);}
};
struct Package { std::map<std::string,Clip> shapeAnimations; };
namespace RuntimeControls {
  bool video=false;
  bool SuspendForVideoCg(){return video;}
  struct Player { std::string gameClip; };
  std::map<std::string,Player> animations;
  std::map<std::string,const Package*> controlOwners;
  std::map<std::string,double> values;
  const auto& EffectiveValues(const std::string&){return values;}
}
namespace RuntimeShapes {
  void* SourceMesh(void*){return &source;}
  bool IsCaptureScopeActive() noexcept {return scope!=nullptr;}
  using ::ReadBlendShapeWeight;
  void WriteBlendShapeWeight(void*,int,float);
}
namespace DisplayPose {
  bool OnUnityThread(){return true;}
  auto originalGetWeight=+[](void*,int i){return weights[i];};
  auto originalSetWeight=+[](void*,int i,float w){weights[i]=w;};
  struct Palette {
    struct Weight {float native,applied;};
    std::map<int,Weight> weights;
  };
  std::atomic<bool> hasWeightOverrides{false};
  std::map<void*,Palette*> installed;
  struct Binding {
    std::map<void*,Palette> palettes;
    void SetShape(void*,int,float);
  };
  // DISPLAY
}
float ReadBlendShapeWeight(void* r,int i){return DisplayPose::GetNativeWeight(r,i);}
void RuntimeShapes::WriteBlendShapeWeight(void* r,int i,float w){DisplayPose::SetNativeWeight(r,i,w);}
namespace RuntimeGameBones {
  // TARGETS
  struct Phase {double current=0,next=0,blend=0;};
  struct Rig {
    std::string package="mod";
    std::map<void*,ShapeTarget> shapes;
    bool authorOnly=false,displayMode=false;
    std::unique_ptr<DisplayPose::Binding> display;
  };
  std::map<void*,std::set<Rig*>> shapeOwners;
  bool OwnsShape(void*,int,bool=false);
  // OWNERSHIP
  // APPLY
}
namespace RuntimeShapes {
  void output(void* renderer,void* mesh,const Spec* spec){
    const auto it=bound.find(renderer);
    // OUTPUT
  }
}
'''

TEST = r'''
int main(){
  using namespace RuntimeGameBones;
  Package p;
  Clip& a=p.shapeAnimations["A"];
  a.tracks["key"]=1.0;
  p.shapeAnimations["B"].tracks["other"]=1.0;
  RuntimeControls::controlOwners["mod"]=&p;
  auto& clip=RuntimeControls::animations["mod"].gameClip;
  Mesh renderer;
  void* r=&renderer;
  Bind(r,&source,spec);
  Rig rig;
  auto& target=rig.shapes[r];
  target.renderer=Ref::Make(r,true);
  target.mesh=Ref::Make(&source,false);
  shapeOwners[r].insert(&rig);
  int failures=0;
  auto check=[&](bool ok,const char* msg){
    std::cout<<(ok?"PASS ":"FAIL ")<<msg<<" raw="<<weights[0]<<"\n";
    failures+=!ok;
  };
  auto capture=[&](CaptureScope& f){
    f.ready[r]=true;
    return static_cast<Mesh*>(SnapshotFor(r,&source,spec));
  };
  auto output=[&](double v){
    RuntimeControls::values["key"]=v;
    RuntimeShapes::output(r,&source,&spec);
  };
  auto start=[&](bool native){
    target.channels[0]=Shape{"key",0,0,false,1,size_t(native)};
    weights[0]=native?17.f:0.f;
    clip="A";
    ApplyShapes(rig,a,nullptr,{.25,.75,.5});
  };
  auto handoff=[&](const char* next,float wanted,const char* msg){
    start(false);
    output(.81);
    check(weights[0]==50 && target.channels.at(0).written,"active blended animation retains control");
    Mesh* frozen;
    std::vector<Snapshot> held;
    {
      CaptureScope previous;
      frozen=capture(previous);
      held.swap(previous.snapshots);
    }
    clip=next;
    output(double(wanted)/100);
    RestoreShapes(target); // tail drops the old animation plan
    if(!clip.empty())ApplyShapes(rig,p.shapeAnimations.at(clip),nullptr,{.5,0,0});
    {
      CaptureScope current;
      auto fresh=capture(current);
      check(weights[0]==wanted && fresh->g.positions[0][0]==1+wanted &&
            frozen->alive && frozen->g.positions[0][0]==51 && !target.channels.at(0).written,msg);
    }
    Retire(held);
  };
  handoff("",80,"stop -> manual 80, previous ghost frozen at 50");
  handoff("",50,"stop -> manual equals old applied value");
  handoff("B",20,"successor without this track -> manual 20");
  handoff("",0,"stop -> zero-weight fast path");
  start(true);
  clip.clear();
  output(.8);
  check(weights[0]==50 && target.channels.at(0).written,"source shape not taken by manual control");
  RestoreShapes(target);
  RuntimeControls::video=true;
  output(.8);
  check(weights[0]==17,"source shape restored and protected during video");
  RuntimeControls::video=false;
  rig.displayMode=true;
  rig.display=std::make_unique<DisplayPose::Binding>();
  DisplayPose::installed[r]=&rig.display->palettes[r];
  ApplyShapes(rig,a,nullptr,{.75,0,0});
  DisplayPose::SetNativeWeight(r,0,42);
  check(ReadBlendShapeWeight(r,0)==42 && weights[0]==75,"display preserves separate native value");
  {
    CaptureScope f;
    auto visible=capture(f);
    check(ReadBlendShapeWeight(r,0)==75 && visible->g.positions[0][0]==76,"ghost reads display weight");
  }
  check(ReadBlendShapeWeight(r,0)==42 && !liveSnapshots,"capture restores native getter and releases holders");
  PruneSnapshotPool(true);
  return failures?1:0;
}
'''


def code():
    bones = 'game_bone_animation'
    display = 'animation_display'
    # Route the existing fake mesh API through the real display getters and setters.
    capture = snapshot.capture_code()
    capture = capture.replace('float ReadBlendShapeWeight(void*,int i){return weights[i];}',
                              'float ReadBlendShapeWeight(void*,int);')
    capture = capture.replace('struct Spec {', 'struct Spec { std::string package="mod"; '
                              'std::map<std::string,std::string> controls{{"z","key"}};')
    adapters = ADAPTERS.replace('// DISPLAY', fragment(display, 'float GetNativeWeight(', 'bool SamePalette(')
                                + fragment(display, 'void Binding::SetShape(', 'void Binding::CopyUnkeyed('))
    adapters = adapters.replace('// TARGETS', fragment(bones, 'struct Shape {', 'struct Companion {'))
    adapters = adapters.replace('// OWNERSHIP', fragment(bones, 'void RestoreShape(', 'bool HasModFaceRenderer('))
    adapters = adapters.replace('// APPLY', fragment(bones, 'void ApplyShapes(', 'std::optional<double> StatePhase('))
    adapters = adapters.replace('// OUTPUT', fragment('runtime_shapes',
                                '    if (it->second.shapeCompatible && !spec->controls.empty()) {', '\n  };'))
    return capture + adapters + TEST


def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([vswhere, "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    vc = Path(vs) / 'VC/Auxiliary/Build/vcvars64.bat'
    with TemporaryDirectory() as temp:
        (Path(temp) / 'handoff.cpp').write_text(code(), encoding='utf-8')
        cmd = (f'call "{vc}" >nul && cl /nologo /EHsc /std:c++17 /O2 /MT /utf-8 '
               f'/I"{SRC}" handoff.cpp /Fehandoff.exe')
        subprocess.run('cmd /d /s /c "' + cmd + '"', cwd=temp, check=True)
        subprocess.run([Path(temp) / "handoff.exe"], cwd=temp, timeout=20, check=True)


if __name__ == "__main__":
    main()
