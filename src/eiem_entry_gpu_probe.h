#pragma once
#include "eiem_gpu_probe.h"
#include <array>
#include <cstring>

// A diagnostic on Unity's active device, not a render pass or a Mod resource.
// This code touches only a private clone and three dedicated Raw buffers.
namespace Entry::RuntimeGpuProbe {
using EiemGpuProbe::Channel;
using EiemGpuProbe::State;
using UnityApi::Ref;
using UnityApi::Call;
using UnityApi::Scalar;

struct Api {
  void *shader=nullptr,*buffer=nullptr,*requestType=nullptr,*single=nullptr;
  void *device=nullptr,*compute=nullptr,*readback=nullptr,*load=nullptr,*clone=nullptr;
  void *findKernel=nullptr,*supported=nullptr,*groups=nullptr,*setInt=nullptr,*bind=nullptr,*dispatch=nullptr;
  void *ctor=nullptr,*valid=nullptr,*count=nullptr,*stride=nullptr,*upload=nullptr,*release=nullptr;
  void *request=nullptr,*done=nullptr,*error=nullptr,*layers=nullptr,*bytes=nullptr,*raw=nullptr;

  // Resolve lazily on the main thread. No scan or driver calls on startup.
  bool Resolve(const char*& step){
    step="exports";
    if(!il2cpp_domain_get||!il2cpp_domain_get_assemblies||!il2cpp_assembly_get_image||
       !il2cpp_object_new||!il2cpp_array_new||!il2cpp_object_unbox||!il2cpp_object_get_class||
       !il2cpp_class_value_size||!il2cpp_string_new||!il2cpp_class_get_type||!il2cpp_type_get_object||
       !il2cpp_gchandle_new||!il2cpp_gchandle_free||!il2cpp_runtime_invoke||!UnityApi::objectInstanceId||
       !UnityApi::objectDestroy)return false;
    size_t n=0;
    auto domain=il2cpp_domain_get();
    auto images=domain?il2cpp_domain_get_assemblies(domain,&n):nullptr;
    if(!images||!n)return false;
    auto klass=[&](const char* ns,const char* name)->void*{
      if(!il2cpp_class_from_name)return FindClass(ns,name,images,n);
      for(size_t i=0;i<n;++i){
        auto image=il2cpp_assembly_get_image(images[i]);
        if(image)if(auto c=il2cpp_class_from_name(image,ns,name))return c;
      }
      return nullptr;
    };
    auto info=klass("UnityEngine","SystemInfo");
    auto resources=klass("UnityEngine","Resources");
    shader=klass("UnityEngine","ComputeShader");
    buffer=klass("UnityEngine","ComputeBuffer");
    single=klass("System","Single");
    auto async=klass("UnityEngine.Rendering","AsyncGPUReadback");
    requestType=klass("UnityEngine.Rendering","AsyncGPUReadbackRequest");
    uint32_t align=0;
    step="types";
    if(!info||!resources||!shader||!buffer||!async||!single||!requestType||
       il2cpp_class_value_size(single,&align)!=4||il2cpp_class_value_size(requestType,&align)!=16)return false;
    step="SystemInfo";
    device=Exact(info,"get_graphicsDeviceType",{},"UnityEngine.Rendering.GraphicsDeviceType",true);
    compute=Exact(info,"get_supportsComputeShaders",{},"System.Boolean",true);
    readback=Exact(info,"get_supportsAsyncGPUReadback",{},"System.Boolean",true);
    if(!device||!compute||!readback)return false;
    step="ComputeShader";
    load=Exact(resources,"Load",{"System.String","System.Type"},"UnityEngine.Object",true);
    clone=Exact(UnityApi::objectClass,"Instantiate",{"UnityEngine.Object"},"UnityEngine.Object",true);
    findKernel=Exact(shader,"FindKernel",{"System.String"},"System.Int32",false);
    supported=Exact(shader,"IsSupported",{"System.Int32"},"System.Boolean",false);
    groups=Exact(shader,"GetKernelThreadGroupSizes",{"System.Int32","System.UInt32&","System.UInt32&","System.UInt32&"},"System.Void",false);
    setInt=Exact(shader,"SetInt",{"System.String","System.Int32"},"System.Void",false);
    bind=Exact(shader,"SetBuffer",{"System.Int32","System.String","UnityEngine.ComputeBuffer"},"System.Void",false);
    dispatch=Exact(shader,"Dispatch",{"System.Int32","System.Int32","System.Int32","System.Int32"},"System.Void",false);
    if(!load||!clone||!findKernel||!supported||!groups||!setInt||!bind||!dispatch)return false;
    step="ComputeBuffer";
    ctor=Exact(buffer,".ctor",{"System.Int32","System.Int32","UnityEngine.ComputeBufferType"},"System.Void",false);
    valid=Exact(buffer,"IsValid",{},"System.Boolean",false);
    count=Exact(buffer,"get_count",{},"System.Int32",false);
    stride=Exact(buffer,"get_stride",{},"System.Int32",false);
    upload=Exact(buffer,"SetData",{"System.Array"},"System.Void",false);
    release=Exact(buffer,"Release",{},"System.Void",false);
    if(!ctor||!valid||!count||!stride||!upload||!release)return false;
    step="AsyncGPUReadback.Request";
    for(auto callback:{"System.Action<UnityEngine.Rendering.AsyncGPUReadbackRequest>",
                       "System.Action`1<UnityEngine.Rendering.AsyncGPUReadbackRequest>"}){
      request=Exact(async,"Request",{"UnityEngine.ComputeBuffer",callback},
                    "UnityEngine.Rendering.AsyncGPUReadbackRequest",true);
      if(request)break;
    }
    if(!request)return false;
    step="AsyncGPUReadbackRequest";
    done=Exact(requestType,"get_done",{},"System.Boolean",false);
    error=Exact(requestType,"get_hasError",{},"System.Boolean",false);
    layers=Exact(requestType,"get_layerCount",{},"System.Int32",false);
    bytes=Exact(requestType,"get_layerDataSize",{},"System.Int32",false);
    raw=Exact(requestType,"GetDataRaw",{"System.Int32"},"System.IntPtr",false);
    return done&&error&&layers&&bytes&&raw;
  }
};

constexpr int kCount=256;
using Block=std::array<float,kCount>;
static_assert(sizeof(Block)==1024);
inline Block Expected(int slot) noexcept {
  if(slot==0)return {1.25f,-2.f,4.f,8.f,-16.f,32.f};
  if(slot==1)return {1.25f,-2.f,4.f};
  return {8.f,-16.f,32.f};
}
struct Slot {
  Ref buffer,request;
  bool created=false,complete=false;
};
class Service {
  Api api;
  Ref program;
  std::array<Slot,3> slots{};
  const char* step="start";
  int backend=0,kernel=-1;
  uint64_t started=0;
  bool submitted=false,mismatch=false,running=false;

  static void* Text(const char* s){
    auto value=UnityApi::InternString(s);
    Require(value!=nullptr,"GPU probe string");
    return value;
  }
  void PrepareProgram(){
    step="Resources.Load";
    auto type=UnityApi::MakeSystemType(api.shader);
    Require(type.Get()!=nullptr,"GPU probe type");
    void* loadArgs[]={Text("meshwriter"),type.Get()};
    auto asset=Ref::Make(Call(api.load,nullptr,loadArgs),false);
    auto src=asset.Get();
    Require(UnityApi::Alive(src)&&il2cpp_object_get_class(src)==api.shader&&
            UnityApi::Name(src)=="MeshWriter","GPU probe asset");
    step="Instantiate";
    void* cloneArgs[]={src};
    auto copy=Ref::Make(Call(api.clone,nullptr,cloneArgs),false);
    auto dst=copy.Get();
    Require(UnityApi::Alive(dst)&&src!=dst&&il2cpp_object_get_class(dst)==api.shader&&
            Scalar<int>(UnityApi::objectInstanceId,src)!=Scalar<int>(UnityApi::objectInstanceId,dst),
            "GPU probe private clone");
    program=std::move(copy); // only now may this object be bound or destroyed
    UnityApi::SetDontUnloadFlag(dst,true); // private and explicitly destroyed
    step="MeshPositionUpdate";
    void* name[]={Text("MeshPositionUpdate")};
    kernel=Scalar<int>(api.findKernel,dst,name);
    void* id[]={&kernel};
    Require(kernel>=0&&Scalar<unsigned char>(api.supported,dst,id),"GPU probe kernel");
    uint32_t x=0,y=0,z=0;
    void* dims[]={&kernel,&x,&y,&z};
    Call(api.groups,dst,dims);
    Require(x==64&&y==1&&z==1,"GPU probe group size");
  }
  void PrepareBuffers(){
    step="buffers";
    for(int i=0;i<3;++i){
      auto& s=slots[i];
      s.buffer=Ref::Make(il2cpp_object_new(api.buffer),false);
      auto b=s.buffer.Get();
      Require(b!=nullptr,"GPU probe allocation");
      int count=kCount,stride=4,raw=1; // ComputeBufferType.Raw
      void* ctor[]={&count,&stride,&raw};
      Call(api.ctor,b,ctor);
      s.created=true;
      Require(Scalar<unsigned char>(api.valid,b)&&Scalar<int>(api.count,b)==kCount&&
              Scalar<int>(api.stride,b)==4,"GPU probe layout");
      auto array=Ref::Make(il2cpp_array_new(api.single,kCount),false);
      size_t length=0;
      auto data=i==0?Expected(0):Block{};
      Require(ArrayLength(array.Get(),&length)&&length==kCount&&
              CopyRaw(data.data(),static_cast<char*>(array.Get())+32,sizeof(Block)),"GPU probe upload");
      void* args[]={array.Get()};
      Call(api.upload,b,args);
    }
    step="properties";
    struct Value { const char* name; int value; };
    // ChunkStart is in float3 vertices. Strides and offsets are in bytes.
    for(auto v:{Value{"VertexCount",1},Value{"VertexCount2",1},Value{"VertexStride",12},
                Value{"VertexStride2",12},Value{"ChunkStart",0},Value{"ChunkStart2",1},
                Value{"VertexBufferOffset",0},Value{"VertexBufferOffset2",0},Value{"HGBufferOffsetA",0}}){
      void* args[]={Text(v.name),&v.value};
      Call(api.setInt,program.Get(),args);
    }
    const char* names[]={"Positions","VertexBuffer","VertexBuffer2"};
    for(int i=0;i<3;++i){
      void* args[]={&kernel,Text(names[i]),slots[i].buffer.Get()};
      Call(api.bind,program.Get(),args);
    }
  }
  void Submit(){
    step="dispatch";
    int one=1;
    void* args[]={&kernel,&one,&one,&one};
    submitted=true; // an exception here is NOT evidence of cancellation
    Call(api.dispatch,program.Get(),args);
    step="request";
    for(auto& s:slots){
      void* read[]={s.buffer.Get(),nullptr};
      s.request=Ref::Make(Call(api.request,nullptr,read),false);
      Require(s.request.Get()&&il2cpp_object_get_class(s.request.Get())==api.requestType,
              "GPU probe request identity");
    }
  }
  bool Poll(){
    bool complete=true;
    for(int i=0;i<3;++i){
      auto& s=slots[i];
      if(s.complete)continue;
      step="readback";
      auto box=s.request.Get();
      Require(box&&il2cpp_object_get_class(box)==api.requestType,"GPU probe request lost");
      auto req=il2cpp_object_unbox(box); // value type, not a UnityEngine.Object
      Require(req!=nullptr,"GPU probe request box");
      if(!Scalar<unsigned char>(api.done,req)){complete=false;continue;}
      Require(!Scalar<unsigned char>(api.error,req),"GPU probe request error");
      step="layout";
      Require(Scalar<int>(api.layers,req)==1&&Scalar<int>(api.bytes,req)==int(sizeof(Block)),
              "GPU probe result dimensions");
      // Results can expire next frame. Consume each as soon as it finishes.
      int layer=0;
      void* args[]={&layer};
      Block actual{};
      auto ptr=Scalar<void*>(api.raw,req,args);
      Require(CopyRaw(ptr,actual.data(),sizeof(actual)),"GPU probe result copy");
      auto want=Expected(i);
      if(std::memcmp(actual.data(),want.data(),sizeof(actual))!=0){
        mismatch=true;
        Log("[GPU-PROBE] mismatch slot=%d",i);
      }
      s.complete=true;s.request={};
    }
    return complete;
  }
  bool Release() noexcept {
    // Only before dispatch, or after every private last-use readback. No
    // other command stream, Mod, material or camera receives these objects.
    bool ok=true;
    if(program.Get())try {
      if(UnityApi::Alive(program.Get())){
        void* args[]={program.Get()};
        Call(UnityApi::objectDestroy,nullptr,args);
      }
      program={};
    }catch(...){ok=false;}
    for(auto& s:slots)if(s.buffer.Get())try {
      // A managed constructor can fail after creating its native buffer.
      if(s.created||Scalar<unsigned char>(api.valid,s.buffer.Get()))Call(api.release,s.buffer.Get());
      s.created=false;s.buffer={};
    }catch(...){ok=false;}
    return ok;
  }
  bool Report(Channel& ch,State result,const char* reason) noexcept {
    const char* status=result==State::Passed?"PASS":result==State::Waiting?"submitted":
                       result==State::Quarantined?"quarantined":result==State::Unsupported?"unsupported":"FAIL";
    ch.backend.store(backend,std::memory_order_relaxed);
    ch.detail.store(reason,std::memory_order_relaxed);
    ch.state.store(result,std::memory_order_release);
    Log("[GPU-PROBE] backend=%s device=%d status=%s step=%s",EiemGpuProbe::Backend(backend),backend,status,reason);
    return true;
  }
public:
  bool Tick(Channel& ch,uint64_t now,bool loading,bool stopping) noexcept {
    if(running||!ch.Pending()||!UnityApi::OnMainThreadFast())return false;
    running=true;
    struct Guard {bool& flag; ~Guard(){flag=false;}} guard{running};
    if(stopping||!UnityApi::managedAlive.load(std::memory_order_relaxed))
      return Report(ch,submitted?State::Quarantined:State::Failed,"stopped");
    try {
      if(!submitted){
        if(loading)return false;
        if(!api.Resolve(step))return Report(ch,State::Unsupported,step);
        step="capabilities";
        backend=Scalar<int>(api.device);
        if((backend!=2&&backend!=21)||!Scalar<unsigned char>(api.compute)||
           !Scalar<unsigned char>(api.readback))return Report(ch,State::Unsupported,step);
        PrepareProgram();
        PrepareBuffers();
        started=now;
        Submit();
        return Report(ch,State::Waiting,"MeshPositionUpdate");
      }
      step="device";
      if(Scalar<int>(api.device)!=backend)
        return Report(ch,State::Quarantined,"device-changed");
      if(!Poll()){
        if(now-started>=15000)return Report(ch,State::Quarantined,"timeout");
        return false;
      }
      if(!Release())return Report(ch,State::Quarantined,"release");
      return Report(ch,mismatch?State::Mismatch:State::Passed,mismatch?"data":"3x1024B");
    }catch(...){
      // Bounded to one attempt/process. If submission is ambiguous, keep the
      // handles rather than freeing buffers possibly still owned by the GPU.
      if(submitted||!Release())return Report(ch,State::Quarantined,step);
      return Report(ch,State::Failed,step);
    }
  }
};
inline Service service;
} // namespace Entry::RuntimeGpuProbe
