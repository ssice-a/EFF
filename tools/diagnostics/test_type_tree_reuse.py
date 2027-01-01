"""Compile a synthetic native SerializedFile reader test; no game or DLL needed."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
CASE = r'''
#include "eiem_native_input.h"
#include <chrono>
#include <iostream>
#include <thread>
using namespace EiemNativeInput;
static void expect(bool ok,const char* label){
  if(!ok)throw std::runtime_error(label);
  std::cout<<"PASS "<<label<<std::endl;
}
void put(Bytes& b,size_t at,size_t n,size_t v,bool big=false){
  for(size_t i=0;i<n;++i)b.at(at+(big?n-1-i:i))=static_cast<unsigned char>(v>>(8*i));
}
// 48 byte header, metadata preamble, one class 43 record, dependency and empty object table.
constexpr size_t record=58, node=record+31;
Bytes sample(size_t count) {
  Bytes b(node+32*count);
  b[53]=1;put(b,54,4,1);b[record]=43;
  put(b,record+23,4,count);
  const char names[]="int\0Root\0";
  b.insert(b.end(),names,names+sizeof names);
  for(size_t i=0;i<count;++i){
    const auto start=node+32*i;
    b[start+2]=i?1:0;
    put(b,start+4,4,i?0:4);put(b,start+8,4,b.size()-(node+32*count));
    auto name="child_"+std::to_string(i);b.insert(b.end(),name.begin(),name.end());b.push_back(0);
  }
  put(b,record+27,4,b.size()-(node+32*count));
  auto deps=b.size();b.resize(b.size()+20);b[deps]=1;b[deps+4]=7;
  put(b,20,4,b.size()-48,true);put(b,24,8,b.size(),true);put(b,32,8,b.size(),true);
  return b;
}
bool rejected(const Bytes& b){
  try{(void)ParseSerialized(b);return false;}catch(const std::runtime_error&){return true;}
}
double bench(Bytes b,bool cold){
  using Clock=std::chrono::steady_clock;
  constexpr size_t rounds=800;
  size_t sum=0;
  const auto start=Clock::now();
  for(size_t i=0;i<rounds;++i){
    if(cold)b[b.size()-16]=static_cast<unsigned char>(i);
    sum+=ParseSerialized(b).types[0].nodes.size();
  }
  if(sum!=rounds*150)throw std::runtime_error("bench");
  return std::chrono::duration<double,std::micro>(Clock::now()-start).count()/rounds;
}
int main(){
  const auto b=sample(150);
  auto t=ParseSerialized(b).types.at(0);
  const auto n=t.nativeRecord.size();
  expect(bool(SerializedTypeCache().Find(t,b.data()+record,n)),"bounded cache admission");
  auto hit=ParseSerialized(b).types.at(0);
  expect(t.nodes.size()==150&&hit.nodes.front().fixedWidth==596&&hit.nodes.front().uniqueFields&&
         hit.nodes.front().children==t.nodes.front().children&&hit.nativeRecord==t.nativeRecord,"schema data preserved");
  hit.nodes[1].name="changed";
  expect(ParseSerialized(b).types.front().nodes[1].name=="child_1","independent mutable output");
  auto diff=b;diff[node+32+20]=0;diff[node+32+21]=64;
  expect(ParseSerialized(diff).types[0].nodes[1].align,"same hash, changed flags");
  diff=b;diff[b.size()-16]=8;
  expect(ParseSerialized(diff).types[0].nativeRecord.back()==0&&ParseSerialized(diff).types[0].nativeRecord[n-4]==8,
         "same hash, changed dependencies");
  ParseSerialized(b);
  diff=b;diff[node+34]=8;expect(rejected(diff),"invalid level after successful hit");
  diff=b;put(diff,node+40,4,0x7fffffff);expect(rejected(diff),"invalid string reference");
  diff=b;put(diff,b.size()-20,4,200);expect(rejected(diff),"invalid dependency bounds");
  diff=b;put(diff,b.size()-12,4,99);expect(rejected(diff),"object table still validated");
  auto large=ParseSerialized(sample(1900)).types[0];
  expect(!SerializedTypeCache().Find(large,large.nativeRecord.data(),large.nativeRecord.size()),"over-budget bypass");
  std::atomic<bool> ok{true};
  auto task=[&](unsigned char v){auto p=b;p[p.size()-16]=v;
    for(int i=0;i<75;++i)if(ParseSerialized(p).types.front().nativeRecord[n-4]!=v)ok=false;};
  std::thread first(task,3),second(task,8);first.join();second.join();
  expect(ok.load(),"parallel colliding schemas");
  double warm[5],cold[5];
  for(int i=0;i<5;++i){cold[i]=bench(b,true);warm[i]=bench(b,false);}
  std::sort(warm,warm+5);std::sort(cold,cold+5);
  std::cout<<"BENCH synthetic 150-node tree median us: changing="<<cold[2]<<" reused="<<warm[2]<<std::endl;
}
'''


def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output(
        [vswhere, "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
         "-property", "installationPath"], text=True).strip()
    vc = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    with TemporaryDirectory() as tmp:
        p = Path(tmp)
        (p / "test.cpp").write_text(CASE, encoding="utf8")
        cmd = (f'call "{vc}" >nul && cl /nologo /utf-8 /EHsc /O2 /std:c++17 /MT /I"{ROOT / "src"}" '
               'test.cpp /Fecheck.exe')
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=p, check=True)
        subprocess.run([p / "check.exe"], cwd=p, check=True, timeout=45)


if __name__ == "__main__":
    main()
