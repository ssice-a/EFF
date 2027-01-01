"""MSVC regression: lazy transform projection and byte-identical skinned Part palettes."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
PROBE = r'''
#include "renderer_probe.h"
#include <cassert>
#include <iostream>
using namespace EiemNativeInput;
namespace EiemNativeInput {
void RunConsumerProbe(){
  Package mod;
  AssetIndex graph;
  std::vector<BuiltMeshPart> meshes;
  SerializedLayout layout;
  Type tr;
  tr.classId=4;
  tr.nodes={{"Transform","Base",false,{1,2,3,4,5,6}},
    {"int","m_GameObject"},{"int","m_Father"},{"int","m_Children"},
    {"Vector3f","m_LocalPosition",false,{7,8,9}},
    {"Quaternionf","m_LocalRotation",false,{7,8,9,10}},
    {"Vector3f","m_LocalScale",false,{7,8,9}},
    {"float","x"},{"float","y"},{"float","z"},{"float","w"}};
  layout.types.push_back(tr);
  auto t=EmptyValue(tr,0);
  SetFloat(tr,t.children[3].children[0],2);
  SetFloat(tr,t.children[4].children[3],1);
  for(auto& f:t.children[5].children)SetFloat(tr,f,1);
  const auto raw=EncodeValue(tr,t);
  constexpr int n=256;
  for(int i=1;i<=n;++i)layout.objects.emplace(i,Object{i,0,raw.size(),0});
  size_t links=0,poses=0;
  const std::set<std::string> hierarchy{"m_GameObject","m_Father","m_Children"};
  const std::set<std::string> local{"m_LocalPosition","m_LocalRotation","m_LocalScale"};
  RendererMemberBuilder b(layout,"cab",mod,graph,meshes,[&](int64_t id,const auto& fields){
    assert(fields==hierarchy||fields==local);
    if(fields==hierarchy)++links;else ++poses;
    return ObjectFields(raw,layout,id,fields);
  },[&](int64_t){return t;});
  for(int i=1;i<=n;++i){
    assert(b.InspectHierarchy(i).children.size()==3);
    b.InspectHierarchy(i);
    b.parents[i]=i-1;
  }
  assert(links==n&&poses==0);
  assert(b.WorldMatrix(3)[3]==6&&b.WorldMatrix(2)[3]==4&&poses==3);
  SetFloat(tr,b.Tree(1).children[3].children[0],5);
  assert(b.WorldMatrix(3)[3]==9&&poses==3);
  Type sk;
  sk.classId=137;
  sk.nodes={{"SkinnedMeshRenderer","Base",false,{1,2}},{"bool","m_Enabled"},
    {"Array","m_Bones",false,{3,4}},{"int","size"},
    {"PPtr<Transform>","data",false,{5,6}},{"int","m_FileID"},{"SInt64","m_PathID"}};
  auto source=EmptyValue(sk,0);
  SetInteger(sk,source.children[0],1);
  auto fill=[&](Value& renderer,int count){
    auto& a=Child(sk,renderer,"m_Bones");
    a.children.clear();
    a.count=count;
    a.children.reserve(count);
    for(int i=count;i>0;--i){
      auto p=ArrayElement(sk,a);
      SetReference(sk,p,{"cab",i},layout,"cab");
      a.children.push_back(std::move(p));
    }
  };
  fill(source,n);
  const auto before=EncodeValue(sk,source);
  auto donor=source;
  auto bones=b.TakeTemplateBones(sk,donor);
  assert(bones.size()==n&&donor.children[1].children.empty());
  for(int i=0;i<n;++i)assert(bones[i]==n-i);
  for(int count:{0,1,32,n}){
    auto old=source,fresh=donor;
    fill(old,count);fill(fresh,count);
    assert(EncodeValue(sk,old)==EncodeValue(sk,fresh));
  }
  auto bad=source;
  SetReference(sk,bad.children[1].children.back(),{"cab",999},layout,"cab");
  bool rejected=false;
  try{b.TakeTemplateBones(sk,bad);}catch(const std::runtime_error&){rejected=true;}
  assert(rejected&&bad.children[1].children.size()==n&&EncodeValue(sk,source)==before);
  std::cout<<"PASS transforms="<<links<<" common_pose_reads=0 fallback_reads="<<poses
           <<" palette_entries_per_clone="<<bones.size()<<"->0 identical_encodings=4 invalid_pointer=rejected\n";
}
}
int main(){ RunConsumerProbe(); }
'''


def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([str(vswhere), "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    vc = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    with tempfile.TemporaryDirectory() as tmp:
        workspace = Path(tmp)
        header = (ROOT / "src/eiem_renderer_input_builder.h").read_text(encoding="utf-8")
        # Expose internals only in this throwaway executable, not the shipped API.
        marker = "class RendererMemberBuilder {"
        assert header.count(marker) == 1
        (workspace / "renderer_probe.h").write_text(header.replace(marker, marker + "\n  friend void RunConsumerProbe();"), encoding="utf-8")
        (workspace / "probe.cpp").write_text(PROBE, encoding="utf-8")
        cmd = (f'call "{vc}" >nul && cl /nologo /utf-8 /EHsc /std:c++17 /O2 /MT '
               f'/I"{ROOT / "src"}" probe.cpp bcrypt.lib /Feprobe.exe')
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        subprocess.run([str(workspace / "probe.exe")], cwd=tmp, check=True, timeout=30)


if __name__ == "__main__":
    main()
