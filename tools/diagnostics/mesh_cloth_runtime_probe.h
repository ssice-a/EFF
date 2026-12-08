#pragma once
#include "../../deps/renderdoc/renderdoc_app.h"

// Observe the preview's own components and native RenderData writes.
namespace MeshClothRuntimeProbe {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using FullResourceReload::Field;
void* Method(void* klass,const char* name,std::initializer_list<const char*> args,
             const char* result,bool isStatic=false) {
  return FullResourceReload::Method(klass,name,args,result,isStatic);
}
using Float3=std::array<float,3>;
using Point=std::array<double,3>;
struct Range { int32_t start,length; };
struct Target { Ref cloth,process; };
std::vector<Target> targets;
struct Buffer {
  const char* data;
  int32_t length,allocator;
};
struct ArrayView {
  Buffer buffer;
  size_t stride;
  void* element;
  const char* At(int index) const {
    Require(buffer.data&&index>=0&&index<buffer.length,"cloth probe index outside native array");
    return buffer.data+size_t(index)*stride;
  }
  template<class T> T Read(int index) const {
    T value{};
    Require(sizeof(T)==stride&&CopyRaw(At(index),&value,sizeof(value)),"cloth probe element ABI/read failed");
    return value;
  }
  void Check(Range span) const {
    Require(span.start>=0&&span.length>0&&span.length<=65536&&span.start<=buffer.length&&
            span.length<=buffer.length-span.start,"cloth probe range outside native array");
  }
};

void* Member(void* owner,const char* name,const char* type=nullptr) {
  Require(owner,"cloth probe field owner missing");
  return Field(il2cpp_object_get_class(owner),name,type);
}
Ref Object(void* owner,const char* name,const char* type=nullptr) {
  void* value=nullptr;
  il2cpp_field_get_value(owner,Member(owner,name,type),&value);
  return Ref::Make(value,false);
}
size_t Size(void* type) {
  uint32_t alignment=0;
  return il2cpp_class_value_size(il2cpp_class_from_type(type),&alignment);
}
template<class T> T Value(void* owner,const char* name,const char* type=nullptr) {
  T value{};
  const auto field=Member(owner,name,type);
  Require(Size(il2cpp_field_get_type(field))==sizeof(T),"cloth probe field size differs");
  il2cpp_field_get_value(owner,field,&value);
  return value;
}
template<class T> T Item(const ArrayView& view,int index,const char* name,const char* type=nullptr) {
  T value{};
  const auto field=Field(view.element,name,type);
  const auto offset=il2cpp_field_get_offset(field)-16;
  Require(offset>=0&&size_t(offset)+sizeof(T)<=view.stride&&Size(il2cpp_field_get_type(field))==sizeof(T)&&
          CopyRaw(view.At(index)+offset,&value,sizeof(T)),"cloth probe record field ABI/read failed");
  return value;
}
ArrayView NativeArray(void* owner,const char* name,const char* elementName) {
  const auto storage=Object(owner,name);
  const auto field=Member(storage.Get(),"nativeArray");
  const auto type=il2cpp_field_get_type(field);
  const auto klass=il2cpp_class_from_type(type);
  const auto signature=StartupDependencies::TypeName(type);
  Require(signature.find("Unity.Collections.NativeArray")==0&&
          (!elementName||signature.find(elementName)!=std::string::npos)&&
          Size(type)==sizeof(Buffer),"cloth probe unexpected native array type: "+signature);
  const auto pointer=il2cpp_field_get_offset(Field(klass,"m_Buffer",nullptr));
  Require(il2cpp_field_get_offset(Field(klass,"m_Length","System.Int32"))==pointer+offsetof(Buffer,length)&&
          il2cpp_field_get_offset(Field(klass,"m_AllocatorLabel","Unity.Collections.Allocator"))==pointer+offsetof(Buffer,allocator),
          "cloth probe native array offsets differ");
  auto get=il2cpp_class_get_methods;
  Require(get,"cloth probe generic array methods unavailable");
  void* iter=nullptr;
  void* elementType=nullptr;
  while(auto method=get(klass,&iter)) {
    if(!strcmp(il2cpp_method_get_name(method),"get_Item")&&il2cpp_method_get_param_count(method)==1) {
      elementType=il2cpp_method_get_return_type(method);
      break;
    }
  }
  Require(elementType,"cloth probe native array element type missing");
  ArrayView result{{},Size(elementType),il2cpp_class_from_type(elementType)};
  Require(result.stride>0&&result.stride<=8192,"cloth probe native element stride differs");
  il2cpp_field_get_value(storage.Get(),field,&result.buffer);
  return result;
}
std::vector<Ref> List(void* owner,const char* name) {
  const auto list=Object(owner,name);
  if(!list.Get())return {};
  const auto used=Value<int32_t>(list.Get(),"_size","System.Int32");
  if(!used)return {};
  const auto storage=Object(list.Get(),"_items");
  const auto objects=FullResourceReload::ReferenceArray(storage.Get());
  Require(used>0&&used<=64&&size_t(used)<=objects.size(),"cloth probe list coverage differs");
  std::vector<Ref> result;
  for(int i=0;i<used;++i)result.push_back(Ref::Make(objects[size_t(i)],false));
  return result;
}
int Id(void* object) {return Alive(object)?FullResourceReload::Id(object):0;}
struct BoneWeight {std::array<float,4> weights;std::array<int,4> slots;};
void Built(void* cloth,void* process,bool accepted) noexcept {
  try {
    if(!RuntimeShapes::Main()||!Alive(cloth))return;
    const auto name=String(Call(RuntimeShapes::api.name,cloth));
    Log("[MESH-CLOTH-TRACE] build component=%d accepted=%d name=%s",Id(cloth),int(accepted),name.c_str());
    targets.erase(std::remove_if(targets.begin(),targets.end(),[&](const Target& target) {
      return !Alive(target.cloth.Get())||target.cloth.Get()==cloth;
    }),targets.end());
    if(targets.size()<64)targets.push_back({Ref::Make(cloth,true),Ref::Make(process,true)});
  }catch(const std::exception& error){Log("[MESH-CLOTH-TRACE] build-gap reason=%s",error.what());}
}

struct Api {
  void *cloth=nullptr,*teams=nullptr,*simulation=nullptr,*colliders=nullptr,*mapping=nullptr,*render=nullptr;
  void *job=nullptr,*jobComplete=nullptr,*record=nullptr,*behaviorEnabled=nullptr,*forward=nullptr,*vertices=nullptr;
  void *weights=nullptr,*bake=nullptr,*meshClass=nullptr,*meshCtor=nullptr,*shapeCount=nullptr,*triangles=nullptr;
  void *colliderIndex=nullptr;
  uint32_t positionFlag=0,weightFlag=0;
  uint8_t colliderFlags=0,moveFlag=0,disableCollisionFlag=0;
  bool bound=false;
} api;
using WriteFn=void(*)(void*,void*);
WriteFn originalPreRendering=nullptr;
void Sample(void* cloth,const char* stage);
void PreRendering(void* self,void* info) {
  originalPreRendering(self,info);
  Sample(nullptr,"after-cloth-render-write");
}
struct WriteState {int frame;uint32_t before,after;};
std::map<int,WriteState> writes;
std::set<int> watched;
bool automaticSample=false;
struct DrawCapture {
  RENDERDOC_API_1_6_0* api=nullptr;
  std::filesystem::path directory;
  uint32_t first=0;
  ULONGLONG deadline=0;
  int requestedFrame=-1;
  int framesSampled=0;
  int lastSampled=-1;

  void Begin(unsigned run) {
    const auto module=GetModuleHandleW(L"gfxtrace.dll");
    if(!module){
      Log("[MESH-CLOTH-TRACE] capture unavailable: GfxTrace is not loaded");
      return;
    }
    const auto get=reinterpret_cast<pRENDERDOC_GetAPI>(GetProcAddress(module,"RENDERDOC_GetAPI"));
    RENDERDOC_API_1_6_0* capture=nullptr;
    Require(get&&get(eRENDERDOC_API_Version_1_6_0,reinterpret_cast<void**>(&capture))==1&&capture&&
            capture->IsFrameCapturing&&capture->SetCaptureFilePathTemplate&&capture->TriggerMultiFrameCapture&&
            capture->GetNumCaptures,"cloth trace capture API unavailable");
    Require(!capture->IsFrameCapturing(),"cloth trace another capture is active");
    directory=gameDirectory/L"plugin/diagnostics/mesh-cloth-runtime-draw"/
              (std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64())+"-"+std::to_string(run));
    std::filesystem::create_directories(directory);
    const auto prefix=(directory/"cloth").u8string();
    capture->SetCaptureFilePathTemplate(prefix.c_str());
    first=capture->GetNumCaptures();
    deadline=GetTickCount64()+45000;
    api=capture;
  }

  void Request(int frame) {
    if(!api||requestedFrame>=0)return;
    requestedFrame=frame;
    api->TriggerMultiFrameCapture(2);
    Log("[MESH-CLOTH-TRACE] capture request frame=%d count=2 directory=%s",frame,directory.u8string().c_str());
  }

  bool Sampling(int frame) {
    if(!api||framesSampled>=6)return false;
    if(lastSampled==frame)return false;
    if(requestedFrame>=0&&api->GetNumCaptures()-first>=2&&!api->IsFrameCapturing())return false;
    return true;
  }

  bool Pending(ULONGLONG now) const {
    return api&&requestedFrame>=0&&now<deadline&&
           (api->IsFrameCapturing()||api->GetNumCaptures()-first<2);
  }
} drawCapture;

void ObserveWrite(void* self,uint32_t before,void* synchronizedRenderer,double completionMs) noexcept {
  const bool watching=GetCurrentThreadId()==RuntimeShapes::visibilityThread.load(std::memory_order_relaxed)&&
      (before&(api.positionFlag|api.weightFlag))&&!watched.empty();
  if(!synchronizedRenderer&&!watching)return;
  try {
    auto renderer=synchronizedRenderer;
    if(!renderer)il2cpp_field_get_value(self,MeshClothWriteback::api.renderer,&renderer);
    const auto id=Id(renderer);
    uint32_t after=0;
    il2cpp_field_get_value(self,MeshClothWriteback::api.flags,&after);
    if(watching&&watched.count(id))writes[id]={Scalar<int>(RuntimeShapes::api.frame),before,after};
    if(!synchronizedRenderer)return;
    Log("[MESH-CLOTH-WRITEBACK] renderer=%d phase=weight-job-completed before=0x%x after=0x%x completionMs=%.3f",
        id,before,after,completionMs);
    static std::set<int> verified;
    if(!id||verified.size()>=24||verified.count(id))return;
    const auto mesh=Object(self,"customMesh","UnityEngine.Mesh");
    if(!Alive(mesh.Get())||!RuntimeShapes::api.boneWeights||!RuntimeShapes::api.bindPoses)return;
    const auto setup=Object(self,"setupData","BeyondDynamicBone.RenderSetupData");
    const auto center=Value<int32_t>(setup.Get(),"renderTransformIndex","System.Int32");
    const auto weights=Ref::Make(Call(RuntimeShapes::api.boneWeights,mesh.Get()),false);
    const auto binds=Ref::Make(Call(RuntimeShapes::api.bindPoses,mesh.Get()),false);
    size_t count=0,bindCount=0;
    if(!ArrayLength(weights.Get(),&count)||!ArrayLength(binds.Get(),&bindCount)||
       center<0||size_t(center)>=bindCount||count>65536)return;
    const auto values=RuntimeShapes::Array<BoneWeight>(weights.Get(),count);
    const auto centered=std::count_if(values.begin(),values.end(),[center](const BoneWeight& value) {
      return value.weights[0]==1.f&&value.slots[0]==center;
    });
    verified.insert(id);
    automaticSample=true;
    Log("[MESH-CLOTH-WRITEBACK] renderer=%d phase=weight-readback vertices=%zu rendererSlot=%d centerWeighted=%zu",
        id,count,center,size_t(centered));
  }catch(const std::exception& error){Log("[MESH-CLOTH-TRACE] write-gap reason=%s",error.what());}
}
template<class T> T Mask(void* klass,const char* name) {
  const auto field=Field(klass,name,nullptr,true);
  Require((il2cpp_field_get_flags(field)&0x40)&&Size(il2cpp_field_get_type(field))==sizeof(T),
          "cloth probe flag literal width differs: "+std::string(name));
  T value=0;
  il2cpp_field_static_get_value(field,&value);
  Require(value&&!(value&(value-1)),"cloth probe flag literal is not a bit mask: "+std::string(name));
  return value;
}
void Bind() {
  size_t count=0;
  auto assemblies=il2cpp_domain_get_assemblies(il2cpp_domain_get(),&count);
  const auto beyond=[&](const char* name){return FindClass("BeyondDynamicBone",name,assemblies,count);};
  const auto engine=[&](const char* name){return FindClass("UnityEngine",name,assemblies,count);};
  const auto manager=beyond("MagicaManager"),cloth=beyond("ClothManager");
  api.cloth=Method(manager,"get_Cloth",{},"BeyondDynamicBone.ClothManager",true);
  api.teams=Method(manager,"get_Team",{},"BeyondDynamicBone.TeamManager",true);
  api.simulation=Method(manager,"get_Simulation",{},"BeyondDynamicBone.SimulationManager",true);
  api.colliders=Method(manager,"get_Collider",{},"BeyondDynamicBone.ColliderManager",true);
  api.mapping=Method(manager,"get_VMesh",{},"BeyondDynamicBone.VirtualMeshManager",true);
  api.render=Method(manager,"get_Render",{},"BeyondDynamicBone.RenderManager",true);
  api.job=Field(cloth,"masterJob","Unity.Jobs.JobHandle");
  Require(Size(il2cpp_field_get_type(api.job))==16,"cloth probe job handle size differs");
  api.jobComplete=Method(FindClass("Unity.Jobs","JobHandle",assemblies,count),"get_IsCompleted",{},"System.Boolean");
  api.record=Method(beyond("RenderManager"),"GetRendererData",{"System.Int32"},"BeyondDynamicBone.RenderData");
  api.behaviorEnabled=Method(engine("Behaviour"),"get_isActiveAndEnabled",{},"System.Boolean");
  api.forward=Method(engine("Transform"),"get_forward",{},"UnityEngine.Vector3");
  api.meshClass=engine("Mesh");
  api.meshCtor=Method(api.meshClass,".ctor",{},"System.Void");
  api.vertices=Method(api.meshClass,"get_vertices",{},"UnityEngine.Vector3[]");
  api.weights=Method(api.meshClass,"get_boneWeights",{},"UnityEngine.BoneWeight[]");
  api.triangles=Method(api.meshClass,"get_triangles",{},"System.Int32[]");
  api.shapeCount=Method(api.meshClass,"get_blendShapeCount",{},"System.Int32");
  api.bake=Method(engine("SkinnedMeshRenderer"),"BakeMesh",{"UnityEngine.Mesh","System.Boolean"},"System.Void");
  const auto renderData=beyond("RenderData");
  api.positionFlag=MeshClothWriteback::Mask(renderData,"Flag_ChangePositionNormal");
  api.weightFlag=MeshClothWriteback::Mask(renderData,"Flag_ChangeBoneWeight");
  const auto colliderManager=beyond("ColliderManager"),attribute=beyond("VertexAttribute");
  api.colliderFlags=Mask<uint8_t>(colliderManager,"Flag_Valid")|Mask<uint8_t>(colliderManager,"Flag_Enable");
  api.moveFlag=Mask<uint8_t>(attribute,"Flag_Move");
  api.disableCollisionFlag=Mask<uint8_t>(attribute,"Flag_DisableCollision");
  api.colliderIndex=Method(beyond("ClothProcess"),"GetColliderIndex",{"BeyondDynamicBone.ColliderComponent"},"System.Int32");
  const bool postWrite=Entry::Install(beyond("RenderManager"),"PreRenderingUpdate",{},"System.Void",false,
                                      (void*)PreRendering,(void**)&originalPreRendering);
  api.bound=true;
  Log("[MESH-CLOTH-TRACE] bindings postRenderWrite=%d writePosition=0x%x writeWeight=0x%x enabledCollider=0x%x move=0x%x disableCollision=0x%x",
      int(postWrite),api.positionFlag,api.weightFlag,unsigned(api.colliderFlags),
      unsigned(api.moveFlag),unsigned(api.disableCollisionFlag));
}

Point Sub(Point a,Point b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
double Dot(Point a,Point b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
double Length(Point a){return std::sqrt(Dot(a,a));}
Point Widen(Float3 point){return {point[0],point[1],point[2]};}
struct Capsule {
  int id,slot;
  Point a,b;
  std::array<float,2> radius;
  bool enabled;
  double Gap(Point point) const {
    const auto axis=Sub(b,a), offset=Sub(point,a);
    const auto length=Dot(axis,axis);
    const auto t=length>1e-12?std::clamp(Dot(offset,axis)/length,0.,1.):0.;
    return Length(Sub(offset,{t*axis[0],t*axis[1],t*axis[2]}))-
           (radius[0]+t*(radius[1]-radius[0]));
  }
};
std::vector<Capsule> Capsules(int frame,int id,void* process,int teamId,void* colliders,
                              Range slots,int count,const std::vector<Ref>& configured) {
  Require(count<=slots.length&&slots.length<=64,"cloth probe collider slots differ");
  const auto work=NativeArray(colliders,"workDataArray","WorkData");
  const auto ids=NativeArray(colliders,"teamIdArray",nullptr);
  const auto flags=NativeArray(colliders,"flagArray",nullptr);
  Require(ids.stride==sizeof(uint16_t)&&flags.stride==sizeof(uint8_t),
          "cloth probe collider team or flag ABI differs");
  work.Check(slots);ids.Check(slots);flags.Check(slots);
  std::vector<Capsule> capsules;
  for(const auto& ref:configured) {
    auto component=ref.Get();
    if(!Alive(component))continue;
    void* arguments[]={component};
    const auto index=Scalar<int>(api.colliderIndex,process,arguments);
    Require(index>=0&&index<slots.length,"cloth probe collider index outside team range");
    const auto slot=slots.start+index;
    const auto owner=ids.Read<uint16_t>(slot);
    const auto flag=flags.Read<uint8_t>(slot);
    const auto ends=Item<std::array<Point,2>>(work,slot,"nextPos","Unity.Mathematics.double3x2");
    const auto radius=Item<std::array<float,2>>(work,slot,"radius","Unity.Mathematics.float2");
    const auto transform=Ref::Make(Call(RuntimeShapes::api.transform,component),false);
    const auto parent=transform.Get()?Ref::Make(Call(FullResourceReload::api.parent,transform.Get()),false):Ref{};
    const auto name=parent.Get()?String(Call(RuntimeShapes::api.name,parent.Get())):"";
    const bool usable=owner==teamId&&(flag&api.colliderFlags)==api.colliderFlags;
    capsules.push_back({Id(component),slot,ends[0],ends[1],radius,usable});
    Log("[MESH-CLOTH-TRACE] capsule frame=%d component=%d team=%d slot=%d declaredCollider=%d parent=%s owner=%u enabled=%d flags=0x%x radius=%.6f,%.6f a=%.9f,%.9f,%.9f b=%.9f,%.9f,%.9f",
        frame,id,teamId,slot,Id(component),name.c_str(),unsigned(owner),int(usable),unsigned(flag),radius[0],radius[1],
        ends[0][0],ends[0][1],ends[0][2],ends[1][0],ends[1][1],ends[1][2]);
  }
  return capsules;
}
std::vector<Capsule> Collision(int frame,int id,const char* route,void* process,const ArrayView& team,int teamId,
               void* simulation,void* colliders,void* mapping,Point forward) {
  const auto range=[&](const char* field){return Item<Range>(team,teamId,field,"BeyondDynamicBone.DataChunk");};
  const auto particles=range("particleChunk"), proxy=range("proxyCommonChunk"), slots=range("colliderChunk");
  const auto count=Item<int32_t>(team,teamId,"colliderCount","System.Int32");
  const auto updates=Item<int32_t>(team,teamId,"updateCount","System.Int32");
  const auto time=Item<float>(team,teamId,"time","System.Single");
  const auto blend=Item<float>(team,teamId,"blendWeight","System.Single");
  const auto simulate=Item<float>(team,teamId,"clothSimulateWeight","System.Single");
  const auto relative=Item<int32_t>(team,teamId,"useRelativeTransform","System.Int32");
  const auto configured=List(process,"colliderList");
  Log("[MESH-CLOTH-TRACE] team frame=%d route=%s component=%d team=%d updates=%d time=%.5f blend=%.4f simulate=%.4f relative=%d particles=%d requestedColliders=%zu nativeColliders=%d slots=%d forward=%.5f,%.5f,%.5f",
      frame,route,id,teamId,updates,time,blend,simulate,relative,particles.length,configured.size(),count,slots.length,
      forward[0],forward[1],forward[2]);
  if(particles.length<=0)return {};
  Require(proxy.length==particles.length,"cloth probe particle/proxy count differs");
  const auto positions=[&](const char* name){return NativeArray(simulation,name,"double3");};
  const auto base=positions("basePosArray"),solved=positions("dispPosArray"),next=positions("nextPosArray");
  const auto normals=NativeArray(simulation,"collisionNormalArray","float3");
  const auto roles=NativeArray(mapping,"attributes","VertexAttribute");
  for(const auto* view:{&base,&solved,&next,&normals})view->Check(particles);
  roles.Check(proxy);

  std::vector<Capsule> capsules;
  if(count>0)try {
    capsules=Capsules(frame,id,process,teamId,colliders,slots,count,configured);
  }catch(const std::exception& error){
    Log("[MESH-CLOTH-TRACE] collider-gap frame=%d component=%d reason=%s",frame,id,error.what());
  }
  unsigned moving=0,contacts=0,collisionDisabled=0,nonFinite=0;
  double maxMotion=0,maxSolveMotion=0,sumContactForward=0;
  struct Clearance { unsigned solved=0,display=0,displayOnly=0; double minSolved=0,minDisplay=0; };
  std::vector<Clearance> clearance(capsules.size());
  for(int i=0;i<particles.length;++i) {
    const auto role=roles.Read<uint8_t>(proxy.start+i);
    if(!(role&api.moveFlag))continue;
    ++moving;
    const int slot=particles.start+i;
    const auto animated=base.Read<Point>(slot),shown=solved.Read<Point>(slot),step=next.Read<Point>(slot);
    const auto normal=Widen(normals.Read<Float3>(slot));
    const auto displacement=Sub(shown,animated);
    const auto distance=Length(displacement);
    if(!std::isfinite(distance)||!std::isfinite(Length(Sub(step,animated)))||!std::isfinite(Length(normal))) {
      ++nonFinite;
      continue;
    }
    const bool contact=Length(normal)>1e-5;
    contacts+=contact;
    if(contact)sumContactForward+=Dot(forward,normal);
    collisionDisabled+=!!(role&api.disableCollisionFlag);
    maxMotion=std::max(maxMotion,distance);
    maxSolveMotion=std::max(maxSolveMotion,Length(Sub(step,animated)));
    for(size_t c=0;c<capsules.size();++c)if(capsules[c].enabled) {
      const auto& capsule=capsules[c];
      const auto gap=capsule.Gap(step);
      const auto displayGap=capsule.Gap(shown);
      auto& summary=clearance[c];
      summary.solved+=gap<0;
      summary.display+=displayGap<0;
      summary.displayOnly+=displayGap<0&&gap>=0;
      summary.minSolved=std::min(summary.minSolved,gap);
      summary.minDisplay=std::min(summary.minDisplay,displayGap);
      if(!contact&&i%13!=0)continue;
      const auto originalGap=capsule.Gap(animated);
      if(gap>0.08&&originalGap>0.08)continue;
      const auto baseForward=Dot(forward,Sub(animated,capsule.a));
      const auto solvedForward=Dot(forward,Sub(step,capsule.a));
      Log("[MESH-CLOTH-TRACE] particle frame=%d component=%d team=%d point=%d colliderCandidate=%d slot=%d contact=%d baseGap=%.7f solveGap=%.7f displayGap=%.7f baseForward=%.7f solvedForward=%.7f forwardMotion=%.7f normalForward=%.7f motion=%.7f normal=%.5f,%.5f,%.5f base=%.9f,%.9f,%.9f solve=%.9f,%.9f,%.9f display=%.9f,%.9f,%.9f",
          frame,id,teamId,i,capsule.id,capsule.slot,int(contact),originalGap,gap,displayGap,baseForward,
          solvedForward,Dot(forward,displacement),Dot(forward,normal),distance,normal[0],normal[1],normal[2],
          animated[0],animated[1],animated[2],step[0],step[1],step[2],shown[0],shown[1],shown[2]);
    }
  }
  for(size_t c=0;c<capsules.size();++c)if(capsules[c].enabled) {
    const auto& row=clearance[c];
    Log("[MESH-CLOTH-TRACE] clearance frame=%d component=%d collider=%d moving=%u solvedInside=%u displayInside=%u displayOnly=%u minSolved=%.7f minDisplay=%.7f",
        frame,id,capsules[c].id,moving,row.solved,row.display,row.displayOnly,row.minSolved,row.minDisplay);
  }
  Log("[MESH-CLOTH-TRACE] particles frame=%d component=%d team=%d movable=%u collisionDisabled=%u nonFinite=%u withContactNormal=%u meanContactForward=%.7f maxSolveDelta=%.7f maxDisplayDelta=%.7f",
      frame,id,teamId,moving,collisionDisabled,nonFinite,contacts,contacts?sumContactForward/contacts:0.,
      maxSolveMotion,maxMotion);
  return capsules;
}

template<class T> std::vector<T> ReadMeshArray(void* method,void* mesh,size_t count) {
  const auto value=Ref::Make(Call(method,mesh),false);
  return RuntimeShapes::Array<T>(value.Get(),count);
}
using Matrix=std::array<float,16>;
Float3 Transform(const Matrix& matrix,Float3 point) {
  Float3 result{};
  for(size_t axis=0;axis<3;++axis)
    result[axis]=matrix[axis]*point[0]+matrix[axis+4]*point[1]+matrix[axis+8]*point[2]+matrix[axis+12];
  return result;
}
std::optional<Float3> Skin(Float3 point,const BoneWeight& weight,const std::vector<Matrix>& poses,
                           const std::vector<std::optional<Matrix>>& bones,const Matrix& inverse) {
  Float3 result{};
  float sum=0;
  for(size_t i=0;i<4;++i) {
    if(weight.weights[i]==0)continue;
    const auto bone=size_t(weight.slots[i]);
    if(bone>=poses.size()||bone>=bones.size()||!bones[bone])return {};
    const auto world=Transform(*bones[bone],Transform(poses[bone],point));
    for(size_t axis=0;axis<3;++axis)result[axis]+=world[axis]*weight.weights[i];
    sum+=weight.weights[i];
  }
  if(std::abs(sum-1.f)>.001f)return {};
  return Transform(inverse,result);
}
bool Geometry(int frame,const char* route,int component,void* process,void* renderer,void* render,
              void* mapping,const std::vector<Capsule>& capsules,bool captureSample) {
  auto id=Id(renderer);
  void* args[]={&id};
  const auto record=Ref::Make(Call(api.record,render,args),false);
  if(!record.Get()){
    Log("[MESH-CLOTH-TRACE] renderer frame=%d component=%d renderer=%d record=missing",frame,component,id);
    return false;
  }
  const auto original=Object(record.Get(),"originalMesh","UnityEngine.Mesh");
  const auto custom=Object(record.Get(),"customMesh","UnityEngine.Mesh");
  const auto attached=RuntimeShapes::SourceMesh(renderer);
  const auto setup=Object(record.Get(),"setupData","BeyondDynamicBone.RenderSetupData");
  const auto center=Value<int32_t>(setup.Get(),"renderTransformIndex","System.Int32");
  const auto skinRoot=Value<int32_t>(setup.Get(),"skinRootBoneIndex","System.Int32");
  const auto flag=Value<uint32_t>(record.Get(),"flag","Unity.Collections.BitField32");
  const auto skip=Value<uint8_t>(record.Get(),"isSkipWriting","System.Boolean");
  const auto last=writes.find(id);
  Log("[MESH-CLOTH-TRACE] renderer frame=%d component=%d renderer=%d visible=%d enabled=%d original=%d custom=%d attached=%d shapes=%d center=%d skinRoot=%d skip=%d flags=0x%x lastWriteFrame=%d writeBefore=0x%x writeAfter=0x%x",
      frame,component,id,int(RuntimeShapes::RendererRendered(renderer)),int(RuntimeShapes::ActualEnabled(renderer)),
      Id(original.Get()),Id(custom.Get()),Id(attached),Alive(attached)?Scalar<int>(api.shapeCount,attached):-1,
      center,skinRoot,int(skip),flag,last==writes.end()?-1:last->second.frame,
      last==writes.end()?0:last->second.before,last==writes.end()?0:last->second.after);
  bool capturedGeometry=false;
  for(const auto& info:List(process,"renderMeshInfoList")) {
    if(Value<int32_t>(info.Get(),"renderHandle","System.Int32")!=id)continue;
    const auto span=Value<Range>(info.Get(),"mappingChunk","BeyondDynamicBone.DataChunk");
    const auto container=Object(info.Get(),"renderMeshContainer","BeyondDynamicBone.VirtualMeshContainer");
    const auto mesh=Object(container.Get(),"shareVirtualMesh","BeyondDynamicBone.VirtualMesh");
    Log("[MESH-CLOTH-TRACE] mapping frame=%d component=%d renderer=%d id=%d start=%d length=%d",
        frame,component,id,mesh.Get()?Value<int32_t>(mesh.Get(),"mappingId","System.Int32"):-1,span.start,span.length);
    if(!Alive(custom.Get())||attached!=custom.Get()||span.length<=0||!RuntimeShapes::RendererRendered(renderer))continue;
    const auto roles=NativeArray(mapping,"mappingAttributes","VertexAttribute");
    const auto indices=NativeArray(mapping,"mappingReferenceIndices","Int32");
    const auto positions=NativeArray(mapping,"mappingPositions","float3");
    for(const auto* view:{&roles,&indices,&positions})view->Check(span);
    const auto count=Scalar<int>(RuntimeShapes::api.vertexCount,custom.Get());
    const auto originalCount=Scalar<int>(RuntimeShapes::api.vertexCount,original.Get());
    Require(count>0&&count<=65536&&count==originalCount,"cloth probe source and custom Mesh counts differ");
    const auto rest=ReadMeshArray<Float3>(api.vertices,original.Get(),size_t(count));
    const auto written=ReadMeshArray<Float3>(api.vertices,custom.Get(),size_t(count));
    const auto originalWeights=ReadMeshArray<BoneWeight>(api.weights,original.Get(),size_t(count));
    const auto weights=ReadMeshArray<BoneWeight>(api.weights,custom.Get(),size_t(count));
    const auto poses=[&](void* mesh) {
      const auto array=Ref::Make(Call(RuntimeShapes::api.bindPoses,mesh),false);
      size_t length=0;
      Require(ArrayLength(array.Get(),&length)&&length<=1024,"cloth probe bind pose count differs");
      return RuntimeShapes::Array<Matrix>(array.Get(),length);
    };
    const auto origBinds=poses(original.Get()),binds=poses(custom.Get());
    const auto bones=Ref::Make(Call(RuntimeShapes::api.bones,renderer),false);
    std::vector<std::optional<Matrix>> palette;
    for(auto bone:FullResourceReload::ReferenceArray(bones.Get()))
      palette.push_back(Alive(bone)?std::optional<Matrix>(Scalar<Matrix>(RuntimeShapes::api.localToWorld,bone)):std::nullopt);
    const auto transform=Ref::Make(Call(RuntimeShapes::api.transform,renderer),false);
    const auto inverse=Scalar<Matrix>(RuntimeShapes::api.worldToLocal,transform.Get());
    const auto bakeMesh=Ref::Make(il2cpp_object_new(api.meshClass),false);
    Require(bakeMesh.Get(),"cloth probe BakeMesh allocation failed");
    Call(api.meshCtor,bakeMesh.Get());
    std::vector<Float3> baked;
    const auto destroy=[&] {
      void* destroyArgs[]={bakeMesh.Get()};
      Call(RuntimeShapes::api.destroy,nullptr,destroyArgs);
    };
    try {
      uint8_t scale=0;
      void* bakeArgs[]={bakeMesh.Get(),&scale};
      Call(api.bake,renderer,bakeArgs);
      baked=ReadMeshArray<Float3>(api.vertices,bakeMesh.Get(),size_t(count));
    }catch(...) {destroy();throw;}
    destroy();
    unsigned moving=0,centerWeighted=0,badPalette=0;
    double maxWriteError=0,maxBakeError=0,maxMotion=0;
    std::vector<std::optional<Float3>> baselineByVertex(count);
    std::vector<size_t> movingVertices;
    for(int i=span.start;i<span.start+span.length;++i) {
      const auto role=roles.Read<uint8_t>(i);
      const auto vertex=indices.Read<int32_t>(i);
      Require(vertex>=0&&vertex<count,"cloth probe mapping points outside Mesh");
      const auto index=size_t(vertex);
      const auto baseline=Skin(rest[index],originalWeights[index],origBinds,palette,inverse);
      if(baseline)baselineByVertex[index]=*baseline;
      if(!(role&api.moveFlag))continue;
      movingVertices.push_back(index);
      const auto mapped=positions.Read<Float3>(i);
      const auto writeError=Length(Sub(Widen(mapped),Widen(written[index])));
      const auto output=Skin(written[index],weights[index],binds,palette,inverse);
      const bool valid=bool(baseline)&&bool(output);
      const auto bakeError=valid?Length(Sub(Widen(baked[index]),Widen(*output))):-1.;
      const auto motion=valid?Length(Sub(Widen(baked[index]),Widen(*baseline))):-1.;
      ++moving;
      centerWeighted+=weights[index].slots[0]==center&&weights[index].weights[0]==1.f;
      badPalette+=!valid;
      maxWriteError=std::max(maxWriteError,writeError);
      maxBakeError=std::max(maxBakeError,bakeError);
      maxMotion=std::max(maxMotion,motion);
      if(moving%17==1)
        Log("[MESH-CLOTH-TRACE] vertex frame=%d component=%d renderer=%d index=%d bone=%d weight=%.4f mapped=%.7f,%.7f,%.7f written=%.7f,%.7f,%.7f baked=%.7f,%.7f,%.7f bakeError=%.7f motion=%.7f",
            frame,component,id,vertex,weights[index].slots[0],weights[index].weights[0],
            mapped[0],mapped[1],mapped[2],written[index][0],written[index][1],written[index][2],
            baked[index][0],baked[index][1],baked[index][2],bakeError,motion);
    }
    Log("[MESH-CLOTH-TRACE] geometry frame=%d component=%d renderer=%d moving=%u centerWeighted=%u invalidPalette=%u bones=%zu originalBinds=%zu customBinds=%zu mappingVsMesh=%.7f paletteVsBake=%.7f bakedMotion=%.7f",
        frame,component,id,moving,centerWeighted,badPalette,palette.size(),origBinds.size(),binds.size(),
        maxWriteError,maxBakeError,maxMotion);
    if(!capsules.empty()&&center>=0&&size_t(center)<palette.size()&&size_t(center)<binds.size()&&palette[size_t(center)]) {
      const auto toWorld=Scalar<Matrix>(RuntimeShapes::api.localToWorld,transform.Get());
      for(const auto& capsule:capsules)if(capsule.enabled) {
        unsigned bakedInside=0,writtenInside=0,bakeOnly=0;
        double minBaked=0,minWritten=0;
        for(size_t vertex:movingVertices) {
          const auto writtenWorld=Transform(*palette[size_t(center)],Transform(binds[size_t(center)],written[vertex]));
          const auto writtenGap=capsule.Gap(Widen(writtenWorld));
          const auto bakedGap=capsule.Gap(Widen(Transform(toWorld,baked[vertex])));
          writtenInside+=writtenGap<-.0005;
          bakedInside+=bakedGap<-.0005;
          bakeOnly+=writtenGap>=-.0005&&bakedGap<-.0005;
          minWritten=std::min(minWritten,writtenGap);
          minBaked=std::min(minBaked,bakedGap);
        }
        Log("[MESH-CLOTH-TRACE] mesh-clearance frame=%d component=%d renderer=%d collider=%d writtenInside=%u bakedInside=%u bakeOnly=%u minWritten=%.7f minBaked=%.7f",
            frame,component,id,capsule.id,writtenInside,bakedInside,bakeOnly,minWritten,minBaked);
      }
    }
    const auto topology=Ref::Make(Call(api.triangles,original.Get()),false);
    size_t indexCount=0;
    Require(ArrayLength(topology.Get(),&indexCount)&&indexCount<=262144&&indexCount%3==0,
            "cloth probe mesh topology differs");
    const auto triangles=RuntimeShapes::Array<int32_t>(topology.Get(),indexCount);
    if(captureSample) {
      const auto name=String(Call(RuntimeShapes::api.name,renderer));
      const auto tag=std::string(route)+"_"+std::to_string(id);
      std::ofstream output(drawCapture.directory/(std::to_string(frame)+"_"+tag+
                           "_"+std::to_string(component)+".csv"));
      output.precision(9);
      output<<"index,restX,restY,restZ,writtenX,writtenY,writtenZ,bakedX,bakedY,bakedZ,baseX,baseY,baseZ\n";
      for(size_t i=0;i<size_t(count);++i) {
        output<<i;
        for(float value:rest[i])output<<','<<value;
        for(float value:written[i])output<<','<<value;
        for(float value:baked[i])output<<','<<value;
        const auto ordinary=Skin(rest[i],originalWeights[i],origBinds,palette,inverse);
        if(ordinary)for(float value:*ordinary)output<<','<<value;
        else output<<",,,";
        output<<'\n';
      }
      output.close();
      std::ofstream indicesFile(drawCapture.directory/(tag+".indices"));
      for(const auto index:triangles)indicesFile<<index<<'\n';
      indicesFile.close();
      Require(bool(output)&&bool(indicesFile),"cloth trace draw data could not be saved");
      capturedGeometry=true;
      Log("[MESH-CLOTH-TRACE] capture geometry frame=%d route=%s renderer=%d component=%d vertices=%d indices=%zu name=%s",
          frame,route,id,component,count,indexCount,name.c_str());
    }
    double maxStretch=1.;
    unsigned stretched=0;
    int32_t worstA=-1,worstB=-1;
    for(size_t triangle=0;triangle<indexCount;triangle+=3)for(size_t edge=0;edge<3;++edge) {
      const auto a=triangles[triangle+edge],b=triangles[triangle+(edge+1)%3];
      Require(a>=0&&a<count&&b>=0&&b<count,"cloth probe triangle vertex out of range");
      if(!baselineByVertex[a]||!baselineByVertex[b])continue;
      const auto before=Length(Sub(Widen(*baselineByVertex[a]),Widen(*baselineByVertex[b])));
      if(before<.001)continue;
      const auto ratio=Length(Sub(Widen(baked[a]),Widen(baked[b])))/before;
      stretched+=ratio>2.;
      if(ratio>maxStretch){maxStretch=ratio;worstA=a;worstB=b;}
    }
    Log("[MESH-CLOTH-TRACE] stretch frame=%d component=%d renderer=%d stretchedEdges=%u maxRatio=%.5f vertexA=%d vertexB=%d",
        frame,component,id,stretched,maxStretch,worstA,worstB);
  }
  return capturedGeometry;
}

ULONGLONG until=0,next=0;
ULONGLONG autoUntil=0,nextVisibilityCheck=0;
unsigned runs=0;
unsigned automaticRuns=0;
bool automaticRun=false;

bool HasVisibleTarget() {
  for(const auto& target:targets) {
    const auto cloth=target.cloth.Get();
    if(!Alive(cloth)||!Scalar<uint8_t>(api.behaviorEnabled,cloth))continue;
    const auto data=Ref::Make(Call(GameAnimationCloth::api.data,cloth),false);
    if(!data.Get())continue;
    for(const auto& source:List(data.Get(),"sourceRenderers"))
      if(RuntimeShapes::RendererRendered(source.Get())&&RuntimeShapes::ActualEnabled(source.Get()))return true;
  }
  return false;
}

void ReadBonePoses(int frame,const char* route,void* renderer) {
  const auto consumers=RuntimeBones::renderers.find(renderer);
  size_t foundPoses=0;
  if(consumers!=RuntimeBones::renderers.end())for(const auto transform:consumers->second) {
    const auto found=RuntimeBones::poseBones.find(transform);
    if(found==RuntimeBones::poseBones.end())continue;
    const auto& bone=*found->second;
    const auto& live=*bone.live;
    const auto source=live.source.Get();
    if(!Alive(transform)||!Alive(source))continue;
    ++foundPoses;
    const auto& rule=*live.pose;
    const auto rest=RuntimeBones::RestRotation(bone);
    const auto applied=live.applied.value_or(rest);
    const auto actual=Scalar<RuntimeBones::Rotation>(RuntimeBones::methods.getRotation,transform);
    const auto sourceNow=Scalar<RuntimeBones::Rotation>(RuntimeBones::methods.getRotation,source);
    const auto degrees=EiemAuthorBoneAnimation::SignedTwistDegrees;
    Log("[MESH-CLOTH-TRACE] pose frame=%d route=%s renderer=%d rule=%s source=%d target=%d failed=%d input=%.3f sourceNow=%.3f applied=%.3f readback=%.3f matches=%d",
        frame,route,Id(renderer),rule.id.c_str(),Id(source),Id(transform),int(bone.failed),live.inputs[0],
        degrees(sourceNow,live.sourceRest,rule.sourceAxis),degrees(applied,rest,rule.targetAxis),
        degrees(actual,rest,rule.targetAxis),int(RuntimeBones::SameRotation(applied,actual)));
  }
  if(!foundPoses) {
    const auto owner=Ref::Make(Call(RuntimeShapes::api.rendererGameObject,renderer),false);
    const auto name=Alive(owner.Get())?String(Call(RuntimeShapes::api.name,owner.Get())):"";
    Log("[MESH-CLOTH-TRACE] pose frame=%d route=%s renderer=%d poseBindings=0 owner=%s",
        frame,route,Id(renderer),name.c_str());
  }
}

void Frame() {
  static bool held=false;
  if(!RuntimeShapes::api.frame||!RuntimeShapes::api.main||(runs>=3&&!until)||!RuntimeShapes::Main())return;
  const auto now=GetTickCount64();
  const bool down=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_F8)&0x8000);
  const bool requested=down&&!held&&runs<3;
  bool autoRequested=false;
  if(automaticSample&&automaticRuns<2&&!until) {
    if(!autoUntil)autoUntil=now+90000;
    if(now>=autoUntil) {
      automaticSample=false;
      autoUntil=0;
      Log("[MESH-CLOTH-TRACE] automatic sample expired before any Renderer became visible");
    }else if(now>=nextVisibilityCheck)try {
      nextVisibilityCheck=now+200;
      if(!api.bound)Bind();
      autoRequested=HasVisibleTarget();
    }catch(const std::exception& error) {
      automaticSample=false;
      autoUntil=0;
      Log("[MESH-CLOTH-TRACE] visibility-gap reason=%s",error.what());
    }
  }
  if((requested||autoRequested)&&!until&&!targets.empty()) {
    automaticSample=false;
    autoUntil=0;
    automaticRun=!requested;
    if(requested)++runs;
    else ++automaticRuns;
    until=now+(requested?5500:9000);
    next=0;
    Log("[MESH-CLOTH-TRACE] begin run=%u automatic=%d components=%zu",runs,int(!requested),targets.size());
    try {
      if(!api.bound)Bind();
    }catch(const std::exception& error){
      until=0;
      Log("[MESH-CLOTH-TRACE] binding-gap reason=%s",error.what());
    }
    if(until&&requested)try{
      drawCapture={};
      drawCapture.Begin(runs);
    }catch(const std::exception& error){
      Log("[MESH-CLOTH-TRACE] capture-gap reason=%s",error.what());
    }
  }
  held=down;
  if(!until)return;
  if(now>=until&&!drawCapture.Pending(now)) {
    until=0;
    writes.clear();
    watched.clear();
    if(drawCapture.api)
      Log("[MESH-CLOTH-TRACE] capture end requestedFrame=%d saved=%u unitySamples=%d",
          drawCapture.requestedFrame,drawCapture.api->GetNumCaptures()-drawCapture.first,drawCapture.framesSampled);
    drawCapture={};
    Log("[MESH-CLOTH-TRACE] end run=%u",runs);
    return;
  }
  if(!originalPreRendering)Sample(nullptr,"late-update-fallback");
}

void Sample(void* clothObject,const char* stage) {
  if(!until||GetCurrentThreadId()!=RuntimeShapes::visibilityThread.load(std::memory_order_relaxed))return;
  const auto now=GetTickCount64();
  if(now>=until&&(!drawCapture.Pending(now)||drawCapture.framesSampled>=6))return;
  if(now<next&&(!drawCapture.api||drawCapture.framesSampled>=6||
     drawCapture.api->GetNumCaptures()-drawCapture.first>=2))return;
  if(now>=next)next=now+(automaticRun?750:330);
  try {
    const auto cloth=Ref::Make(clothObject?clothObject:Call(api.cloth),false);
    const auto frame=Scalar<int>(RuntimeShapes::api.frame);
    const auto captureSample=drawCapture.Sampling(frame);
    alignas(16) std::array<unsigned char,16> job{};
    Require(cloth.Get(),"cloth probe manager missing");
    il2cpp_field_get_value(cloth.Get(),api.job,job.data());
    if(!Scalar<uint8_t>(api.jobComplete,job.data())){
      Log("[MESH-CLOTH-TRACE] busy frame=%d stage=%s",frame,stage);
      return;
    }
    const auto teams=Ref::Make(Call(api.teams),false),simulation=Ref::Make(Call(api.simulation),false);
    const auto colliders=Ref::Make(Call(api.colliders),false),mapping=Ref::Make(Call(api.mapping),false);
    const auto render=Ref::Make(Call(api.render),false);
    const auto teamArray=NativeArray(teams.Get(),"teamDataArray","TeamData");
    std::set<int> activeRenderers;
    std::set<int> sampledPoses;
    bool capturedGeometry=false;
    for(const auto& target:targets)try {
      const auto component=target.cloth.Get(),process=target.process.Get();
      if(!Alive(component)||!process||!Scalar<uint8_t>(api.behaviorEnabled,component))continue;
      const auto processClass=il2cpp_object_get_class(process);
      const auto test=[&](const char* name) {
        return int(Scalar<uint8_t>(Method(processClass,name,{},"System.Boolean"),process));
      };
      const auto team=Scalar<int>(RuntimeGlobalCloth::api.team,process);
      const auto config=Ref::Make(Call(GameAnimationCloth::api.data,component),false);
      const auto sources=List(config.Get(),"sourceRenderers");
      if(sources.empty()||!Alive(sources.front().Get()))continue;
      const auto visible=[](const Ref& source) {
        return RuntimeShapes::RendererRendered(source.Get())&&RuntimeShapes::ActualEnabled(source.Get());
      };
      if(automaticRun&&!std::any_of(sources.begin(),sources.end(),visible))continue;
      const auto id=Id(component);
      const auto owner=Ref::Make(Call(RuntimeShapes::api.rendererGameObject,sources.front().Get()),false);
      void* model=nullptr;
      const char* route="other";
      for(const auto& row:FullResourceReload::liveUIModels)if(FullResourceReload::RootContains(row.second.root.Get(),owner.Get())) {
        model=row.second.root.Get(); route="ui";break;
      }
      if(!model)for(const auto& row:FullResourceReload::liveParts)if(FullResourceReload::RootContains(row.second.root.Get(),owner.Get())) {
        model=row.second.root.Get();route="world";break;
      }
      const auto transform=model?Ref::Make(Call(FullResourceReload::api.goTransform,model),false):
          Ref::Make(Call(RuntimeShapes::api.transform,component),false);
      const auto f=Widen(Scalar<Float3>(api.forward,transform.Get()));
      const auto running=test("IsRunning");
      const auto camera=test("IsCameraCullingInvisible"),distance=test("IsDistanceCullingInvisible"),lod=test("IsLodCulled");
      Log("[MESH-CLOTH-TRACE] process frame=%d stage=%s route=%s component=%d team=%d running=%d valid=%d camera=%d distance=%d lod=%d sources=%zu",
          frame,stage,route,id,team,running,test("IsValid"),camera,distance,lod,sources.size());
      std::vector<Capsule> capsules;
      if(running&&team>0&&team<teamArray.buffer.length)try {
        capsules=Collision(frame,id,route,process,teamArray,team,simulation.Get(),colliders.Get(),mapping.Get(),f);
      }catch(const std::exception& error){
        Log("[MESH-CLOTH-TRACE] simulation-gap component=%d reason=%s",id,error.what());
      }
      for(const auto& source:sources)if(Alive(source.Get())&&(!automaticRun||visible(source))){
        activeRenderers.insert(Id(source.Get()));
        const bool firstPoseRead=sampledPoses.insert(Id(source.Get())).second;
        try {
          if(firstPoseRead)ReadBonePoses(frame,route,source.Get());
          if(Geometry(frame,route,id,process,source.Get(),render.Get(),mapping.Get(),capsules,captureSample))
            capturedGeometry=true;
        }
        catch(const std::exception& error){Log("[MESH-CLOTH-TRACE] geometry-gap component=%d reason=%s",id,error.what());}
      }
    }catch(const std::exception& error){
      Log("[MESH-CLOTH-TRACE] process-gap reason=%s",error.what());
    }
    watched=std::move(activeRenderers);
    if(capturedGeometry){
      ++drawCapture.framesSampled;
      drawCapture.lastSampled=frame;
      drawCapture.Request(frame);
    }
  }catch(const std::exception& error){
    until=0;
    watched.clear();
    writes.clear();
    Log("[MESH-CLOTH-TRACE] sample-gap reason=%s",error.what());
  }
}
} // namespace MeshClothRuntimeProbe
