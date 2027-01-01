"""Regression: keyword/shader changes must invalidate slot 0 even at constant opacity."""
from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def section(source, start, end):
    begin = source.index(start)
    return source[begin:source.index(end, begin)]


def probe(source_dir):
    source = (source_dir / "eiem_entry_renderer_compositor.h").read_text(encoding="utf-8-sig")
    layers = section(source, "struct SurfaceLayer {", "struct PooledCloneKey {")
    stage_c = section(source, "  // Stage C: Single Working MaterialPropertyBlock",
                      "    if (!composed.needsBlock)")
    submit = section(source, "inline void SetSurfaceLayer(", "inline void ClearSurfaceLayer(")
    return STUBS.replace("// LAYERS", layers).replace("// STAGE C", stage_c).replace("// SUBMIT", submit)


STUBS = r'''
#include "eiem_renderer_compositor_core.h"
#include <iostream>
#include <utility>
using EiemRender::PerDrawPatch;
struct Ref {void* handle{}; void* Get()const{return handle;}};
namespace UnityApi {
bool Alive(void* item){return item!=nullptr;}
bool rendererSharedMaterial=true;
int vfx;
void* GetSharedMaterial(void*){return &vfx;}
}
auto ToHandle(void* p){return reinterpret_cast<uintptr_t>(p);}
// LAYERS
struct RendererRecord {
  SurfaceLayer layer1;
  MaterialAnimLayer layer2;
  struct {bool externalMaterialOverride=false,gameReplacingSlot0=true; Ref slot0Material;} native;
  struct {bool usingPooledClone=false, pooledBakedLayer1Props=false; Ref clonedMaterial;} hw;
  struct {Ref switchMaterial;} layer0;
  uint32_t dirty=0;
} rec;
RendererRecord& GetOrCreateRecord(void*){return rec;}
RendererRecord* FindRecord(void*){return &rec;}
bool IsGameReplacingMaterial(void*,void*){return true;}
void CaptureNativeSlot0(RendererRecord&,void*){}
void MaybeEraseRecord(void*){}
EiemRender::ComposedProps installed;
int blockWrites=0,flushes=0;
void FlushRecord(RendererRecord& rec){
  // Same-shader VFX owns slot 0. No SetMaterial side effects can hide a missing dirty bit.
  ++flushes;
  // STAGE C
    installed=composed;
    ++blockWrites;
  }
  rec.dirty=0;
}
// SUBMIT
int main(){
  int failures=0;
  auto check=[&](bool ok,const char* message){
    std::cout<<(ok?"PASS ":"FAIL ")<<message<<"\n";
    if(!ok)++failures;
  };
  int renderer=0,shader=0;
  EiemRender::VecPropOverride color{};
  color.mask=color.colorMask=8;
  color.values[3]=.3f;
  SurfaceLayer surface;
  surface.floats={{7,.4f}};
  surface.vecs={{8,color}};
  auto apply=[&](){SetSurfaceLayer(&renderer,surface);};
  auto visible=[&](){
    return installed.needsBlock && installed.floats==surface.floats && installed.vecs==surface.vecs;
  };
  apply();
  check(visible(),"VFX accepts block-only rule");
  apply();
  check(flushes==1 && blockWrites==1,"constant opacity does not resubmit");
  surface.keywords={{"CUSTOM",true}};
  apply();
  check(!installed.needsBlock,"adding keyword withdraws block at unchanged opacity");
  // Re-establish a clean hardware baseline for the opposite transition.
  rec.dirty=EiemRender::DirtyPropertyBlock;
  FlushRecord(rec);
  surface.keywords.clear();
  apply();
  check(visible(),"removing keyword reinstates block at unchanged opacity");
  rec.dirty=EiemRender::DirtyPropertyBlock;
  FlushRecord(rec);
  surface.shaderName="Custom/Shader";
  apply();
  check(visible(),"unresolved shader still permits block");
  surface.resolvedShader.handle=&shader;
  apply();
  check(!installed.needsBlock,"late shader resolution withdraws block");
  rec.dirty=EiemRender::DirtyPropertyBlock;
  FlushRecord(rec);
  surface.resolvedShader={};
  apply();
  check(visible(),"shader loss restores opacity");
  // Under an animation, removing the surface must retain only its higher-priority components.
  rec.layer2.active=true;
  EiemRender::VecPropOverride red{};
  red.mask=1;red.values[0]=.9f;
  rec.layer2.animVecs={{8,red}};
  rec.dirty=EiemRender::DirtyPropertyBlock;
  FlushRecord(rec);
  check(installed.vecs.size()==1 && installed.vecs[0].second.mask==9,
        "surface alpha composes with animation red");
  surface.keywords={{"CUSTOM",true}};
  apply();
  check(installed.floats.empty() && installed.vecs==rec.layer2.animVecs,
        "shader transition removes only the surface components");
  rec.dirty=EiemRender::DirtyPropertyBlock;
  FlushRecord(rec);
  surface.keywords.clear();
  apply();
  check(installed.vecs.size()==1 && installed.vecs[0].second.mask==9 &&
        installed.vecs[0].second.values[3]==.3f && installed.vecs[0].second.values[0]==.9f,
        "animation red survives surface alpha restoration");
  surface={};apply();
  check(installed.vecs==rec.layer2.animVecs,"clearing surface preserves animation");
  return failures?1:0;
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
        (Path(temp) / "surface.cpp").write_text(probe(src), encoding="utf-8")
        cmd = (f'call "{vc}" >nul && cl /nologo /utf-8 /EHsc /O2 /std:c++17 /MT /I"{src}" '
               "surface.cpp /Fesurface.exe")
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=temp, check=True)
        result = subprocess.run([Path(temp) / "surface.exe"], cwd=temp, timeout=20)
        raise SystemExit(result.returncode)


if __name__ == "__main__":
    main()
