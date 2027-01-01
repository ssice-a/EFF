"""Exercise the real capture, source read, pooling and retire paths with a CPU-only mesh API."""
from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
HEADER = (ROOT / "src/eiem_entry_runtime_shapes.h").read_text(encoding="utf-8-sig")


def section(start, end):
    at = HEADER.index(start)
    return HEADER[at:HEADER.index(end, at)]


MOCK = r'''
#include "eiem_shape_snapshot.h"
#include <deque>
#include <memory>
#include <iostream>
#include <limits>
using namespace EiemShapeSnapshot;
namespace EiemLoadPerformance {
enum K { CaptureSnapshot, CaptureRetire };
struct Scope { bool hit=false; explicit Scope(K){} };
}
namespace EiemFrameTrace { enum class Kind{Snapshot}; struct Span{explicit Span(Kind){}}; }
namespace EiemCaptureSkin { using Palette=int; }
void Require(bool ok,const char* why){Check(ok,why);}
void Log(const char*,...){}
struct Ref{
  void* p;
  void* Get()const{return p;}
  static Ref Make(void* p,bool){return {p};}
};
struct Spec { unsigned vertices=1; std::vector<std::string> channels{"z","a"}; } spec;
struct Bound {bool shapeCompatible=true;std::map<std::string,int> indices{{"z",0},{"a",1}};};
std::map<void*,Bound> bound;
void Bind(void* r,void*,const Spec&){bound.try_emplace(r);}
struct Mesh{
  Geometry g{{{1,0,0}},{{0,1,0}},{{0,0,1,-1}}};
  int shapes=2;
  bool alive=true;
  int skin=37, indices=52;
} source;
std::deque<Mesh> pool;
std::deque<std::vector<Vec3>> arrays;
float weights[2]{};
std::vector<float> curve[2]={{100},{100}}, displacement[2]={{100},{100}};
int frameQueries[2]{};
int clones=0, destroyed=0, palettes=0, writes=0, bounds=0, readbacks=0, deltas=0;
bool rejectClear=false, readable=true;
unsigned packageGeneration=1, snapshotPoolGeneration=0,snapshotSequence=0;
size_t liveSnapshots=0;
int lastFrame=0;
bool Alive(void* m){return m && static_cast<Mesh*>(m)->alive;}
void DestroySnapshotMesh(void* m){
  Require(m!=&source && Alive(m),"invalid destroy");
  static_cast<Mesh*>(m)->alive=false;
  ++destroyed;
}
float ReadBlendShapeWeight(void*,int i){return weights[i];}
int CapturePaletteFor(void*,void*){return ++palettes;}
void Clear(void* m){if(!rejectClear) static_cast<Mesh*>(m)->shapes=0;}
struct Api{
  int readable=1,vertexCount=2,shapeCount=3,frameCount=4,frameWeight=5,clear=6,instantiate=7;
  int recalculateBounds=8,vertices=9,normals=10,tangents=11,frameVertices=12;
  void (*clearIcall)(void*)=Clear;
} api;
template<typename T>T Scalar(int field,void* p,void** args=nullptr){
  auto& m=*static_cast<Mesh*>(p);
  if(field==api.readable)return T(readable);
  if(field==api.vertexCount)return T(m.g.positions.size());
  if(field==api.shapeCount)return T(m.shapes);
  if(field==api.frameWeight)return T(curve[*static_cast<int*>(args[0])].at(*static_cast<int*>(args[1])));
  if(field==api.frameCount){
    const auto i=*static_cast<int*>(args[0]);
    ++frameQueries[i];
    return T(curve[i].size());
  }
  throw std::runtime_error("unexpected scalar");
}
void* VectorArray(size_t n){arrays.emplace_back(n);return &arrays.back();}
template<class T>std::vector<T> Array(void* a,size_t n){
  auto& values=*static_cast<std::vector<T>*>(a);
  Require(values.size()==n,"array length");return values;
}
void* Call(int op,void* p,void** args=nullptr){
  if(op==api.instantiate){++clones;pool.push_back(*static_cast<Mesh*>(args[0]));return &pool.back();}
  auto& m=*static_cast<Mesh*>(p);
  if(op==api.clear) Clear(p);
  else if(op==api.recalculateBounds) ++bounds;
  else if(op==api.frameVertices){
    ++deltas;
    const auto i=*static_cast<int*>(args[0]);
    (*static_cast<std::vector<Vec3>*>(args[2]))[0][i]=displacement[i].at(*static_cast<int*>(args[1]));
  }else{
    ++readbacks;
    if(op==api.vertices)return &m.g.positions;
    if(op==api.normals)return &m.g.normals;
    if(op==api.tangents)return &m.g.tangents;
    throw std::runtime_error("unexpected mesh call");
  }
  return nullptr;
}
void SetChannel(void* m,int i,int dim,const void* p,int size){
  Require(m!=&source && size==1 && dim==(i==2?4:3),"wrong upload");
  ++writes;
  auto& g=static_cast<Mesh*>(m)->g;
  if(i==2)g.tangents[0]=*static_cast<const Vec4*>(p);
  else (i?g.normals:g.positions)[0]=*static_cast<const Vec3*>(p);
}
// TYPES
CaptureScope* scope=nullptr;
std::vector<std::shared_ptr<CachedSnapshotEntry>> snapshotPool;
std::map<void*,Cached> cached;
void PruneCached(void*){}
// FUNCTIONS
'''

CASE = r'''
int main(){
  int r=0;
  auto capture=[&](){
    CaptureScope f; f.ready[&r]=true;
    int prior=palettes;
    auto m=static_cast<Mesh*>(SnapshotFor(&r,&source,spec));
    Require(SnapshotFor(&r,&source,spec)==m && f.snapshots.size()==1 &&
            f.capturePalettes.at(&r)==prior+1 && palettes==prior+1,"palette or duplicate");
    Require(m!=&source && m->shapes==0 && m->skin==37 && m->indices==52,"clone contract");
    ++lastFrame;return m;
  };
  auto rejects=[&](){
    try{capture();}catch(const std::runtime_error&){return true;}
    return false;
  };
  auto zero=capture();
  weights[0]=-0.f;
  Require(capture()==zero && clones==1 && readbacks==0 && deltas==0 &&
          writes==0 && bounds==0 && cached.empty() && liveSnapshots==0,"zero fast path");
  std::cout<<"PASS zero and -0: 0 vertex reads, 0 delta reads, 0 writes, 0 bounds updates, fresh palettes\n";
  weights[1]=0.0004f;
  auto tiny=capture();
  Require(tiny!=zero && tiny->g.positions[0][1]>0 && capture()==tiny &&
          readbacks==3 && deltas==1 && frameQueries[0]==0 && writes==3 && bounds==1,"tiny positive");
  weights[1]=-0.0004f;
  Require(capture()->g.positions[0][1]<0 && readbacks==3 && deltas==1 && writes==6,"tiny negative");
  weights[0]=28.4584f;
  auto nonzero=capture();
  Require(deltas==2 && frameQueries[0]==1 && frameQueries[1]==1,"channel activation");
  auto expected=Evaluate(cached.at(&source).base,cached.at(&source).channels,
                         {{"z",weights[0]},{"a",weights[1]}});
  Require(nonzero->g.positions==expected.positions && nonzero->g.normals==expected.normals &&
          nonzero->g.tangents==expected.tangents && snapshotPool.size()<=2,"deformed mesh");
  std::cout<<"PASS tiny signed and multi-channel weights: exact key and validated CPU geometry\n";
  const int prev=clones;
  for(float bad:{NAN,INFINITY,-INFINITY}){weights[0]=bad;Require(rejects(),"nonfinite accepted");}
  weights[0]=weights[1]=0;
  readable=false;Require(rejects(),"unreadable accepted");readable=true;
  std::swap(spec.channels[0],spec.channels[1]);Require(rejects(),"layout mismatch");
  std::swap(spec.channels[0],spec.channels[1]);Require(clones==prev,"bad input cloned");
  rejectClear=true;Require(rejects() && !pool.back().alive && !liveSnapshots,"failed clone leak");
  rejectClear=false;
  std::cout<<"PASS nonfinite, unreadable, layout mismatch and failed clone cleanup\n";
  api.clear=0;
  Mesh* held=nullptr;
  {
    CaptureScope f;f.ready[&r]=true;held=static_cast<Mesh*>(SnapshotFor(&r,&source,spec));
    Require(held->shapes==0 && capture()==held,"concurrent holder");
    ++packageGeneration;
    weights[0]=1;
    Require(capture()!=held && held->alive && readbacks==6 && deltas==3,"generation isolation");
  }
  Require(!held->alive && liveSnapshots==0 && source.shapes==2 &&
          source.g.positions[0][0]==1 && source.g.positions[0][1]==0,"source or holder corrupted");
  // New generation: only one of two animated channels is active. Compare
  // sparse reads against the complete, eagerly validated evaluator.
  ++packageGeneration;
  curve[0]={-25,25,50,100};
  displacement[0]={-2,1,3,4};
  Channel eager{"z",{}};
  for(size_t i=0;i<curve[0].size();++i){
    Frame f; f.weight=curve[0][i]; f.positions={{{displacement[0][i],0,0}}};
    f.normals.resize(1); f.tangents.resize(1);
    eager.frames.push_back(f);
  }
  int before=deltas;
  auto sample=[&](float w){
    weights[0]=w;
    auto m=capture();
    auto e=Evaluate(source.g,{eager},{{"z",w}});
    Require(m->g.positions==e.positions && m->g.normals==e.normals &&
            m->g.tangents==e.tangents,"animated frame interpolation differs");
  };
  sample(25);Require(deltas==before+1,"exact knot must read one delta");
  sample(37);Require(deltas==before+2,"adjacent segment should load one new delta");
  sample(42);Require(deltas==before+2,"same segment reused");
  for(float w:{-50.f,-10.f,0.f,10.f,50.f,75.f,110.f,37.f})sample(w);
  Require(deltas==before+4 && frameQueries[1]==1,"inactive channel read or duplicate read");
  std::cout<<"PASS animated signed curve, interpolation, extrapolation, zero crossing and sparse reuse\n";
  // Simulate pressure without allocating a 128 MiB test buffer.
  auto& data=cached.at(&source);
  data.approxBytes=Cached::MaxBytes;
  weights[1]=10;
  auto extra=capture();
  Require(extra->g.positions[0][1]==10 && data.approxBytes<=Cached::MaxBytes &&
          data.residentFrames.size()==4 && data.channels[0].frames[1].positions.empty(),
          "FIFO must release dense arrays, not lose the weight descriptor");
  weights[1]=0;sample(30);
  Require(data.approxBytes<=Cached::MaxBytes,"reloaded segment crossed budget");
  ++packageGeneration;
  auto reads=deltas;
  curve[0].resize(257);
  Require(rejects() && deltas==reads,"oversized curve allocated arrays");
  curve[0]={25,25};
  Require(rejects() && deltas==reads,"duplicate knots accepted");
  curve[0]={25,50};
  displacement[0]={NAN,3};
  Require(rejects() && cached.at(&source).residentFrames.empty(),"failed delta published");
  displacement[0]={1,3};sample(30);
  std::cout<<"PASS cache pressure, count preflight, invalid weights, atomic retry\n";
  source.alive=false;PruneSnapshotPool(false);
  Require(snapshotPool.empty() && destroyed==clones,"dead source cleanup");
  std::cout<<"PASS nested holders, generation refresh, source immutability, release "<<destroyed<<"/"<<clones<<"\n";
}
'''


def capture_code():
    types = (section('struct Cached {', '#ifndef EIEM_RUNTIME_SHAPES_TYPES_DEFINED') +
             section('struct CachedSnapshotEntry {', 'struct Group {'))
    functions = (section('void PruneSnapshotPool(bool', 'void RetireAllRenderers()') +
                 section('void Retire(std::vector<Snapshot>&', 'CaptureScope::~CaptureScope()') +
                 section('CaptureScope::~CaptureScope()', '\n}') + '\n}\n' +
                 section('Cached& Read(void* mesh', 'void SetChannel(') +
                 section('void* SnapshotFor(', 'void* GetMesh(void* renderer)'))
    return MOCK.replace('// TYPES', types).replace('// FUNCTIONS', functions)


def main():
    case = capture_code() + CASE
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([vswhere, "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    vc = Path(vs) / 'VC/Auxiliary/Build/vcvars64.bat'
    with TemporaryDirectory() as temp:
        (Path(temp) / 'capture.cpp').write_text(case, encoding='utf-8')
        cmd = (f'call "{vc}" >nul && cl /nologo /EHsc /std:c++17 /O2 /MT /utf-8 '
               f'/I"{ROOT / "src"}" capture.cpp /Fecapture.exe')
        subprocess.run('cmd /d /s /c "' + cmd + '"', cwd=temp, check=True)
        subprocess.run([Path(temp) / "capture.exe"], cwd=temp, timeout=20, check=True)


if __name__ == "__main__":
    main()
