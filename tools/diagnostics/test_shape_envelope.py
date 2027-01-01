"""Compare serialized sparse shape bounds to EFF's actual CPU snapshot interpolation."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
PROBE = r'''
#include "eiem_renderer_input_builder.h"
#include "eiem_shape_snapshot.h"
#include <cassert>
#include <iostream>
using namespace EiemNativeInput;
namespace Snapshot=EiemShapeSnapshot;
using Point=std::pair<unsigned,float>;
using Frame=std::pair<float,std::vector<Point>>;
using Curve=std::vector<Frame>;

struct Fixture {
  Type type;
  Value shapes;
  std::vector<Snapshot::Channel> dense;
  Fixture() {
    type.nodes={
      {"Shapes","m_Shapes",false,{1,2,3,4}},
      {"Array","vertices",false,{5,6}}, {"Array","shapes",false,{5,7}},
      {"Array","fullWeights",false,{5,8}}, {"Array","channels",false,{5,9}}, {"int","size"},
      {"ShapeVertex","data",false,{10,11}}, {"ShapeFrame","data",false,{12,13}},
      {"float","data"}, {"ShapeChannel","data",false,{14,15}},
      {"Vector3f","vertex",false,{16,17,18}}, {"UInt32","index"},
      {"UInt32","firstVertex"}, {"UInt32","vertexCount"},
      {"UInt32","frameIndex"}, {"UInt32","frameCount"},
      {"float","x"},{"float","y"},{"float","z"}};
    shapes=EmptyValue(type,0);
  }
  Value& append(Value& array){
    array.children.push_back(ArrayElement(type,array));
    array.count=array.children.size();
    return array.children.back();
  }
  void add(const Curve& curve) {
    auto& points=shapes.children[0];auto& frames=shapes.children[1];
    auto& weights=shapes.children[2];auto& channel=append(shapes.children[3]);
    SetInteger(type,channel.children[0],frames.count);
    SetInteger(type,channel.children[1],curve.size());
    Snapshot::Channel c{std::to_string(dense.size())};
    for(auto& [weight,changes]:curve){
      auto& f=append(frames);
      SetInteger(type,f.children[0],points.count);
      SetInteger(type,f.children[1],changes.size());
      const auto at=weights.raw.size();
      weights.raw.resize(at+4);++weights.count;
      memcpy(weights.raw.data()+at,&weight,4);
      Snapshot::Frame frame{weight};
      frame.positions.resize(3);frame.normals.resize(3);frame.tangents.resize(3);
      for(auto [index,d]:changes){
        auto& p=append(points);
        SetVector(type,p.children[0],{d,-d,2*d});
        SetInteger(type,p.children[1],index);
        if(index<3)frame.positions[index]={d,-d,2*d};
      }
      c.frames.push_back(frame);
    }
    dense.push_back(c);
  }
  MeshEnvelope bounds(){
    MeshEnvelope e;e.lower.resize(3);e.upper.resize(3);
    auto decoded=DecodeValue(type,0,EncodeValue(type,shapes));
    ExtendShapeEnvelope(type,decoded,e);
    return e;
  }
  MeshEnvelope compare(){
    auto e=bounds();
    Snapshot::Geometry base;base.positions.resize(3);base.normals.resize(3);base.tangents.resize(3);
    MeshEnvelope observed;observed.lower.resize(3);observed.upper.resize(3);
    std::map<std::string,float> weights;
    std::function<void(size_t)> visit=[&](size_t i){
      if(i<dense.size()){
        std::set<float> knots{0,25,50,75,100};
        for(auto& f:dense[i].frames)knots.insert(f.weight);
        for(auto w:knots){weights[dense[i].name]=w;visit(i+1);}
        return;
      }
      auto out=Snapshot::Evaluate(base,dense,weights);
      for(int v=0;v<3;++v)for(int k=0;k<3;++k){
        double d=out.positions[v][k];
        observed.lower[v][k]=std::min(observed.lower[v][k],d);
        observed.upper[v][k]=std::max(observed.upper[v][k],d);
      }
    };
    visit(0);
    assert(observed.lower==e.lower&&observed.upper==e.upper);
    return e;
  }
};
int main(){
  for(float w:{100.f,25.f,150.f,-50.f}){
    Fixture a;a.add({{w,{{0,1.f}}}});
    auto e=a.compare();
    if(w==100)assert(e.lower[0][0]==0&&e.upper[0][0]==1);
  }
  std::cout<<"PASS single 100, 25, 150, -50; signed axes and sparse untouched vertices\n";
  Fixture b;
  b.add({{25.f,{{0,1.f},{1,3.f}}},{50.f,{{0,3.f},{2,1.f}}}});
  auto e=b.compare();
  assert(e.upper[0][0]==7&&e.lower[1][0]==-6&&e.upper[2][0]==3);
  b.add({{-50.f,{{0,-1.f}}},{0.f,{{0,0.f}}},{100.f,{{0,2.f}}}});
  e=b.compare();assert(e.lower[0][0]==-1&&e.upper[0][0]==9);
  std::cout<<"PASS 25:1,50:3 -> 100:7; missing entries either side; simultaneous channels\n";
  for(auto curve:std::vector<Curve>{
       {{-100.f,{{0,3.f}}},{-25.f,{{0,1.f}}}},{{-25.f,{{0,1.f}}},{0.f,{}}},
       {{-25.f,{{0,1.f}}},{50.f,{{0,3.f}}}},{{50.f,{{0,3.f}}},{150.f,{{0,-2.f}}}}}){
    Fixture a;a.add(curve);a.compare();
  }
  std::cout<<"PASS implicit/explicit zero, negative-only and crossing curves, authored interval\n";
  int invalid=0;
  for(auto curve:std::vector<Curve>{
       {},{{0.f,{}}},{{0.f,{{0,1.f}}},{100.f,{}}},{{25.f,{}},{25.f,{}}},{{100.f,{}},{50.f,{}}},
       {{NAN,{}}},{{INFINITY,{}}},{{100.f,{{3,1.f}}}},{{100.f,{{1,1.f},{1,2.f}}}}}){
    Fixture a;a.add(curve);
    try{a.bounds();}catch(const std::runtime_error&){++invalid;}
  }
  assert(invalid==9);
  std::cout<<"PASS rejected malformed channels, weights and sparse vertices="<<invalid<<"\n";
}
'''


def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([str(vswhere), "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    vc = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    with tempfile.TemporaryDirectory() as tmp:
        directory = Path(tmp)
        (directory / "probe.cpp").write_text(PROBE, encoding="utf-8")
        cmd = (f'call "{vc}" >nul && cl /nologo /utf-8 /EHsc /std:c++17 /O2 /MT '
               f'/I"{ROOT / "src"}" probe.cpp bcrypt.lib /Feprobe.exe')
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        subprocess.run([str(directory / "probe.exe")], cwd=tmp, check=True, timeout=30)


if __name__ == "__main__":
    main()
