"""Run the real one-shot GPU service against a strict in-memory Unity double (MSVC)."""
from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
CPP = r'''
#include <array>
#include <atomic>
#include <cstring>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
using std::string;
namespace Entry {
using Block=std::array<float,256>;
struct FakeArray { char header[32]; Block data; };
struct Context {
 int backend=21,dispatches=0,requests=0,allocated=0,released=0,destroyed=0,polls=0,checked=0;
 int shared=0,copy=0,buffers[3]{},req[3]{},poll[3]{},got[3]{};
 bool main=true,flag=false;
 string fault;
 FakeArray array{};
 Block data[3]{};
 std::map<string,int> param;
 std::map<string,void*> bound;
} c;
std::map<string,int> ids;
void* key(const string& name){return &ids[name];}
void Require(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
void check(bool b,const char* msg){if(!b){std::cout<<"FAIL "<<msg<<std::endl;std::exit(1);}}
void Log(const char*,...){}
void* FindClass(const char*,const char* name,void**,size_t){return key(name);}
void* Exact(void*,const char* m,std::initializer_list<const char*>,const char*,bool){
 return c.fault==string("no-")+m?nullptr:key(m);
}
void* il2cpp_domain_get_stub(){return key("domain");}
void** il2cpp_domain_get_assemblies_stub(void*,size_t* n){static void* a=key("a");*n=1;return &a;}
void* il2cpp_assembly_get_image_stub(void*){return key("image");}
void* il2cpp_class_from_name_stub(void*,const char*,const char* name){return key(name);}
void* il2cpp_object_new_stub(void* t){check(t==key("ComputeBuffer")&&c.allocated<3,"owned buffer");return &c.buffers[c.allocated++];}
void* il2cpp_array_new_stub(void* t,size_t n){check(t==key("Single")&&n==256,"typed array");return &c.array;}
int il2cpp_class_value_size_stub(void* t,uint32_t*){return t==key("Single")?4:16;}
void* il2cpp_object_unbox_stub(void* p){return p;}
void* il2cpp_object_get_class_stub(void* p){
 if(p==&c.shared||p==&c.copy)return key("ComputeShader");
 for(auto& v:c.req)if(p==&v)return key(c.fault=="wrong-type"?"bad":"AsyncGPUReadbackRequest");
 return nullptr;
}
auto il2cpp_domain_get=&il2cpp_domain_get_stub;
auto il2cpp_domain_get_assemblies=&il2cpp_domain_get_assemblies_stub;
auto il2cpp_assembly_get_image=&il2cpp_assembly_get_image_stub;
auto il2cpp_class_from_name=&il2cpp_class_from_name_stub;
auto il2cpp_object_new=&il2cpp_object_new_stub;
auto il2cpp_array_new=&il2cpp_array_new_stub;
auto il2cpp_class_value_size=&il2cpp_class_value_size_stub;
auto il2cpp_object_unbox=&il2cpp_object_unbox_stub;
auto il2cpp_object_get_class=&il2cpp_object_get_class_stub;
int il2cpp_string_new=1,il2cpp_class_get_type=1,il2cpp_type_get_object=1;
int il2cpp_gchandle_new=1,il2cpp_gchandle_free=1,il2cpp_runtime_invoke=1;
bool ArrayLength(void* p,size_t* n){*n=256;return p==&c.array;}
bool CopyRaw(const void* from,void* to,size_t size){
 if(!from||!to||size!=1024)return false;
 std::memcpy(to,from,size);return true;
}
int indexOf(void* p,int* row){
 for(int i=0;i<3;i++)if(&row[i]==p)return i;
 check(false,"invalid buffer/request identity");return -1;
}
namespace UnityApi {
std::atomic_bool managedAlive{true};
bool OnMainThreadFast(){return c.main;}
void *objectClass=key("Object"),*objectInstanceId=key("ID"),*objectDestroy=key("Destroy");
struct Ref {
 void* p=nullptr;
 void* Get()const{return p;}
 static Ref Make(void* p,bool){return {p};}
};
Ref MakeSystemType(void* cls){return {cls};}
bool Alive(void* p){check(!p||p==&c.shared||p==&c.copy,"Alive restricted to Unity objects");return p!=nullptr;}
string Name(void*){return "MeshWriter";}
void SetDontUnloadFlag(void* p,bool b){check(p==&c.copy,"never mutate shared object");c.flag=b;}
void* InternString(const string& s){return key(s);}
string text(void* p){for(auto& row:ids)if(&row.second==p)return row.first;return "";}
int number(void* p){return *static_cast<int*>(p);}
void* Call(void* f,void* self=nullptr,void** args=nullptr){
 if(f==key("Load")){
  check(!self&&args[0]==key("meshwriter")&&args[1]==key("ComputeShader"),"typed resources load");
  return c.fault=="asset"?nullptr:&c.shared;
 }
 if(f==key("Instantiate")){
  check(args[0]==&c.shared,"asset source");return c.fault=="same"?&c.shared:&c.copy;
 }
 if(f==objectDestroy){check(args[0]==&c.copy,"only destroy clone");++c.destroyed;return nullptr;}
 if(f==key("GetKernelThreadGroupSizes")){
  check(self==&c.copy,"group query on clone");
  for(int i=1;i<=3;++i)*static_cast<uint32_t*>(args[i])=i==1?(c.fault=="groups"?32:64):1;
 }else if(f==key(".ctor")){
  check(number(args[0])==256&&number(args[1])==4&&number(args[2])==1,"raw layout");
  if(c.fault=="ctor"&&c.allocated==2)throw std::runtime_error("ctor");
 }else if(f==key("SetData")){
  int i=indexOf(self,c.buffers);check(args[0]==&c.array,"upload type");
  c.data[i]=c.array.data;
 }else if(f==key("SetInt")){
  check(self==&c.copy,"private SetInt");c.param[text(args[0])]=number(args[1]);
 }else if(f==key("SetBuffer")){
  check(self==&c.copy&&number(args[0])==7,"private SetBuffer");c.bound[text(args[1])]=args[2];
 }else if(f==key("Dispatch")){
  check(self==&c.copy&&c.flag&&number(args[0])==7&&number(args[1])==1&&number(args[2])==1&&number(args[3])==1,"one dispatch");
  check(c.param==std::map<string,int>{{"VertexCount",1},{"VertexCount2",1},{"VertexStride",12},
    {"VertexStride2",12},{"ChunkStart",0},{"ChunkStart2",1},{"HGBufferOffsetA",0},
    {"VertexBufferOffset",0},{"VertexBufferOffset2",0}},"all parameters");
  check(c.bound==std::map<string,void*>{{"Positions",&c.buffers[0]},{"VertexBuffer",&c.buffers[1]},
    {"VertexBuffer2",&c.buffers[2]}},"three bindings");
  check(c.data[0]==Block{1.25f,-2,4,8,-16,32}&&c.data[1]==Block{}&&c.data[2]==Block{},"uploads and guards");
  ++c.dispatches;
  if(c.fault=="submit")throw std::runtime_error("submit");
  for(int i=0;i<3;++i){c.data[1][i]=c.data[0][i];c.data[2][i]=c.data[0][i+3];}
  if(c.fault=="bad-tail")c.data[2][255]=1;
  if(c.fault=="bad-head")c.data[1][0]=12;
  if(c.fault=="bad-input")c.data[0][0]=0;
 }else if(f==key("Request")){
  check(!self&&c.dispatches==1&&!args[1]&&c.requests==indexOf(args[0],c.buffers),"async request after dispatch");
  if(c.fault=="request"&&c.requests==1)return nullptr;
  return &c.req[c.requests++];
 }else if(f==key("Release")){
  check(!c.dispatches||c.checked==3,"do not free pending buffers");
  if(c.fault=="release"&&self==&c.buffers[0])throw std::runtime_error("release");
  check(!c.buffers[indexOf(self,c.buffers)]++,"no double release");++c.released;
 }else check(false,"unknown Call");
 return nullptr;
}
template<class T>T Scalar(void* f,void* self=nullptr,void** args=nullptr){
 if constexpr(std::is_pointer_v<T>){
  int i=indexOf(self,c.req);
  check(f==key("GetDataRaw")&&!number(args[0])&&!c.got[i]++&&c.poll[i]==i+1,"read immediately, once");
  ++c.checked;return c.fault=="null-data"?nullptr:c.data[i].data();
 }else{
  if(f==key("get_graphicsDeviceType"))return T(c.backend);
  if(f==key("get_supportsComputeShaders"))return T(c.fault!="compute");
  if(f==key("get_supportsAsyncGPUReadback"))return T(c.fault!="readback");
  if(f==objectInstanceId)return T(self==&c.shared||c.fault=="alias"?1:2);
  if(f==key("FindKernel")){check(args[0]==key("MeshPositionUpdate"),"kernel");return T(7);}
  if(f==key("IsSupported"))return T(c.fault!="unsupported");
  if(f==key("IsValid"))return T(1);
  if(f==key("get_count"))return T(256);
  if(f==key("get_stride"))return T(4);
  int i=indexOf(self,c.req);
  if(f==key("get_done")){check(!c.got[i],"expired readback not polled");++c.polls;return T(++c.poll[i]>i&&c.fault!="timeout");}
  if(f==key("get_hasError"))return T(c.fault=="error");
  if(f==key("get_layerCount"))return T(c.fault=="layers"?2:1);
  if(f==key("get_layerDataSize"))return T(c.fault=="size"?2048:1024);
  check(false,"unknown Scalar");return T{};
 }
}
}
}
#include "eiem_entry_gpu_probe.h"
using namespace Entry;
using namespace EiemGpuProbe;
void run(string fault,State target,int backend=21){
 c=Context{};c.backend=backend;c.fault=fault;
 RuntimeGpuProbe::Service svc;
 Channel ch;
 auto tick=[&](int t,bool loading=false,bool stop=false){return svc.Tick(ch,t,loading,stop);};
 check(!tick(0)&&ch.Request()&&!ch.Request(),"opt in only");
 c.main=false;check(!tick(1),"thread guard");c.main=true;
 check(!tick(2,true)&&!c.allocated,"transition before allocation");
 check(tick(3),"status notification");
 if(ch.state==State::Waiting){
  check(ch.backend==backend&&c.dispatches==1&&c.requests==3&&!c.released,"single in-flight job");
  if(fault=="switch")c.backend=2;
  if(fault=="dead")UnityApi::managedAlive=false;
  for(int frame=0;frame<5&&ch.Pending();++frame)tick(fault=="timeout"?16000:4+frame,true,fault=="stop");
  UnityApi::managedAlive=true;
 }
 check(ch.state==target&&!ch.Request()&&!tick(20000),"terminal result and one-shot lock");
 if(target==State::Passed||target==State::Mismatch)
  check(c.checked==3&&c.released==3&&c.destroyed==1,"exact cleanup after staggered completion");
 if(target==State::Quarantined&&fault!="release")check(!c.released&&!c.destroyed,"uncertain submission retained");
 if(target==State::Failed||target==State::Unsupported)check(!c.dispatches&&c.released==c.allocated,"reject before submit");
 std::cout<<"PASS "<<backend<<" "<<(fault.empty()?"roundtrip":fault)<<"\n";
}
int main(){
 run("",State::Passed,2);run("",State::Passed);run("other-api",State::Unsupported,18);
 for(auto t:{"compute","readback","no-Request","no-SetInt","no-GetDataRaw"})run(t,State::Unsupported);
 for(auto t:{"asset","same","alias","groups","unsupported","ctor"})run(t,State::Failed);
 for(auto t:{"submit","request","wrong-type","error","layers","size","null-data","switch","dead","timeout","stop","release"})run(t,State::Quarantined);
 for(auto t:{"bad-tail","bad-head","bad-input"})run(t,State::Mismatch);
}
'''


def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([vswhere, "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    vcvars = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    with TemporaryDirectory() as tmp:
        code = Path(tmp) / "probe.cpp"
        code.write_text(CPP, encoding="utf8")
        cmd = (f'call "{vcvars}" >nul && cl /nologo /utf-8 /EHsc /std:c++17 /MT '
               f'/I"{ROOT / "src"}" probe.cpp /Feprobe.exe')
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        subprocess.run([code.with_suffix(".exe")], cwd=tmp, check=True)


if __name__ == "__main__":
    main()
