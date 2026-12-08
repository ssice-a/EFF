#pragma once
#include "../../deps/renderdoc/renderdoc_app.h"

// A disposable, two-bone fixture attached to a visible character. No source
// renderer, mesh, material, or Mod resource is edited.
namespace MeshClothDrawProbe {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
namespace Native=RuntimeGlobalCloth;
namespace Models=FullResourceReload;
using Vec3=std::array<float,3>;
using Vec2=std::array<float,2>;
using Vec4=std::array<float,4>;
using Matrix=std::array<float,16>;

constexpr int Rows=5, Columns=4, ClothVertices=Rows*Columns, Vertices=ClothVertices+3;
constexpr float Step=0.09f;
constexpr float ShapeFrameWeight=100.f;
enum class ShapeMode { None, Marker, Zero };
struct Weight {std::array<float,4> value; std::array<int32_t,4> bone;};
struct Patch {
 std::array<Vec3,Vertices> positions{},normals{};
 std::array<Vec2,Vertices> uv{};
 std::array<Vec4,Vertices> tangents{};
 std::array<uint8_t,Vertices> selection{};
 std::array<Weight,Vertices> weights{};
 std::array<int32_t,(Rows-1)*(Columns-1)*6+3> indices{};

 Patch() {
  for(int row=0;row<Rows;++row)for(int column=0;column<Columns;++column){
   const int i=row*Columns+column;
   positions[i]={(column-1.5f)*Step,-row*Step*0.35f,row*Step};
   selection[i]=row==0?1:2;
   uv[i]={0.35f+column*0.09f,0.35f+row*0.06f};
  }
  positions[ClothVertices]={0.19f,0.f,0.f};
  positions[ClothVertices+1]={0.32f,-0.10f,0.30f};
  positions[ClothVertices+2]={0.37f,0.f,0.f};
  for(int i=0;i<Vertices;++i){
   normals[i]={0.f,0.943858f,0.330350f};
   tangents[i]={1.f,0.f,0.f,1.f};
   const auto upper=i<ClothVertices?1.f-float(i/Columns)/(Rows-1):0.35f;
   weights[i]={{upper,1.f-upper,0.f,0.f},{0,1,0,0}};
  }
  auto out=indices.begin();
  for(int row=0;row<Rows-1;++row)for(int column=0;column<Columns-1;++column){
   const int a=row*Columns+column,b=a+Columns;
   const std::array<int32_t,6> face{a,b,a+1,a+1,b,b+1};
   out=std::copy(face.begin(),face.end(),out);
  }
  std::copy_n(std::array<int32_t,3>{ClothVertices,ClothVertices+1,ClothVertices+2}.begin(),3,out);
 }
};

void* Method(void* klass,const char* name,std::initializer_list<const char*> args,
             const char* returns,bool isStatic=false) {
 return Models::Method(klass,name,args,returns,isStatic);
}
template<class T> void Value(void* method,void* self,T value){
 void* args[]={&value};Call(method,self,args);
}
void Object(void* method,void* self,void* value){
 void* args[]={value};Call(method,self,args);
}
Ref New(void* klass){
 Require(klass,"cloth draw class missing");
 auto object=Ref::Make(il2cpp_object_new(klass),false);
 Require(object.Get(),"cloth draw object allocation failed");
 return object;
}
template<class T,size_t N> Ref Array(void* klass,const std::array<T,N>& values){
 uint32_t alignment=0;
 Require(klass&&il2cpp_class_value_size(klass,&alignment)==sizeof(T),"cloth draw array ABI differs");
 auto array=Ref::Make(il2cpp_array_new(klass,N),false);
 size_t length=0;
 Require(array.Get()&&ArrayLength(array.Get(),&length)&&length==N,"cloth draw array allocation failed");
 memcpy(static_cast<char*>(array.Get())+32,values.data(),sizeof(values));
 return array;
}
Ref ReadRef(void* owner,void* field){
 void* value=nullptr;
 il2cpp_field_get_value(owner,field,&value);
 return Ref::Make(value,false);
}
template<class T,size_t N>
void SelectionArray(void* owner,const char* name,const std::array<T,N>& values){
 auto field=Models::Field(il2cpp_object_get_class(owner),name,nullptr);
 auto type=il2cpp_field_get_type(field);
 Require(type&&il2cpp_type_get_type(type)==0x1d&&il2cpp_field_set_value_object,
         "cloth draw selection array contract differs");
 auto array=Array(il2cpp_class_get_element_class(il2cpp_class_from_type(type)),values);
 il2cpp_field_set_value_object(owner,field,array.Get());
 Require(ReadRef(owner,field).Get()==array.Get(),"cloth draw selection readback differs");
}
void Parent(void* transform,void* parent,bool keepWorld){
 uint8_t keep=keepWorld;
 void* args[]={parent,&keep};
 Call(Native::api.setParent,transform,args);
}
void Destroy(const Ref& object){
 if(Alive(object.Get()))Object(RuntimeShapes::api.destroy,nullptr,object.Get());
}

struct Target {Ref renderer,owner;};
Target FindTarget(const std::string& route,const std::string& part){
 Target target;
 for(const auto& [key,binding]:RuntimeShapes::bound){
  auto spec=RuntimeShapes::specs.find(binding.marker);
  if(spec==RuntimeShapes::specs.end()||spec->second.part!=part||binding.renderer.Get()!=key||
     !RuntimeShapes::RendererRendered(key)||RuntimeShapes::RendererKind(key)!=137||
     !RuntimeShapes::ActualEnabled(key))continue;
  auto owner=Call(RuntimeShapes::api.rendererGameObject,key);
  bool preview=false,world=false;
  for(const auto& entry:Models::liveUIModels)
   preview=preview||Models::RootContains(entry.second.root.Get(),owner);
  for(const auto& entry:Models::liveParts)
   world=world||Models::RootContains(entry.second.root.Get(),owner);
  if((route=="ui"&&!preview)||(route=="world"&&(preview||!world)))continue;
  Require(!target.renderer.Get(),"cloth draw target is ambiguous");
  target={Ref::Make(key,false),Ref::Make(owner,false)};
 }
 return target;
}

struct Run;
thread_local Run* observingRun=nullptr;
using WriteFn=void(*)(void*,void*);
WriteFn originalWrite=nullptr;
void WriteMesh(void*,void*);

struct Run {
 std::filesystem::path output;
 Patch patch;
 Ref host,clothHost,mesh,renderer,cloth,movingBone,record;
 void *transformPosition=nullptr,*setSharedMesh=nullptr,*getRender=nullptr,*getRecord=nullptr;
 void *getEntity=nullptr,*customMeshField=nullptr,*attributeCount=nullptr,*getAttribute=nullptr;
 int rendererId=0,lastFrame=-1,requestedFrame=-1,lastWaitingSample=-100;
 int baselineVisibleFrame=-1,captureWrites=0,writeObservations=0;
 unsigned runId=0,firstCapture=0;
 bool built=false,settled=false;
 ShapeMode shapeMode=ShapeMode::None;
 ULONGLONG deadline=0;
 RENDERDOC_API_1_6_0* capture=nullptr;
 enum class Phase { Baseline, Native, NativeCapture, Rebound, ReboundCapture, Restoring } phase=Phase::Baseline;

 Ref Host(const char* name,void* parent=nullptr){
  auto object=New(Native::api.gameObject);
  auto label=Ref::Make(il2cpp_string_new(name),false);
  Object(Native::api.ctor,object.Get(),label.Get());
  Native::Active(object.Get(),0);
  if(parent)Parent(Call(Models::api.goTransform,object.Get()),parent,false);
  return object;
 }
 Ref Add(void* object,const Ref& type){
  void* args[]={type.Get()};
  auto component=Ref::Make(Call(Native::api.add,object,args),false);
  Require(Alive(component.Get()),"cloth draw component creation failed");
  return component;
 }
 void Start(const Target& target,const std::string& route,unsigned sequence,
            const std::filesystem::path& directory,void** assemblies,size_t count,ShapeMode mode){
  const auto engine=[&](const char* name){return FindClass("UnityEngine",name,assemblies,count);};
  const auto beyond=[&](const char* name){return FindClass("BeyondDynamicBone",name,assemblies,count);};
  const auto system=[&](const char* name){return FindClass("System",name,assemblies,count);};
  const auto& native=Native::api;
  Require(native.gameObject&&native.build&&GameAnimationCloth::api.type.Get()&&
          GameAnimationCloth::api.process&&Models::api.goTransform,"cloth draw runtime unavailable");
  Require(Scalar<uint8_t>(Method(beyond("MagicaManager"),"IsPlaying",{},"System.Boolean",true)),
          "cloth draw solver is inactive");
  auto module=GetModuleHandleW(L"gfxtrace.dll");
  auto get=module?reinterpret_cast<pRENDERDOC_GetAPI>(GetProcAddress(module,"RENDERDOC_GetAPI")):nullptr;
  Require(get&&get(eRENDERDOC_API_Version_1_6_0,reinterpret_cast<void**>(&capture))==1&&capture&&
          capture->TriggerMultiFrameCapture&&capture->SetCaptureFilePathTemplate,"cloth draw capture API unavailable");
  Require(!capture->IsFrameCapturing(),"cloth draw capture is already active");

  runId=sequence;
  shapeMode=mode;
  output=directory/(std::to_string(GetCurrentProcessId())+"-"+std::to_string(runId)+"-"+route);
  std::filesystem::create_directories(output);
  const auto meshClass=engine("Mesh"),skin=engine("SkinnedMeshRenderer"),transform=engine("Transform");
  const auto rendererClass=engine("Renderer");
  const auto ownerTransform=Ref::Make(Call(Models::api.goTransform,target.owner.Get()),false);
  auto material=Ref::Make(Call(Method(rendererClass,"get_sharedMaterial",{},"UnityEngine.Material"),
                            target.renderer.Get()),false);
  Require(Alive(ownerTransform.Get())&&Alive(material.Get()),"cloth draw character has no usable material");
  auto renderData=beyond("RenderData");
  getRender=Method(beyond("MagicaManager"),"get_Render",{},"BeyondDynamicBone.RenderManager",true);
  getRecord=Method(beyond("RenderManager"),"GetRendererData",{"System.Int32"},"BeyondDynamicBone.RenderData");
  customMeshField=Models::Field(renderData,"customMesh","UnityEngine.Mesh");
  getEntity=Exact(rendererClass,"get_entityID",{},"System.UInt64",false);
  attributeCount=Method(meshClass,"get_vertexAttributeCount",{},"System.Int32");
  getAttribute=Method(meshClass,"GetVertexAttribute",{"System.Int32"},"UnityEngine.Rendering.VertexAttributeDescriptor");
  if(!originalWrite)Require(Entry::Install(renderData,"WriteMesh",{},"System.Void",false,
                             (void*)WriteMesh,(void**)&originalWrite),"cloth draw write observation unavailable");

  mesh=New(meshClass);
  Call(Method(meshClass,".ctor",{},"System.Void"),mesh.Get());
  const auto assign=[&](const char* setter,const char* type,const Ref& array){
   Object(Method(meshClass,setter,{type},"System.Void"),mesh.Get(),array.Get());
  };
  assign("set_vertices","UnityEngine.Vector3[]",Array(engine("Vector3"),patch.positions));
  assign("set_normals","UnityEngine.Vector3[]",Array(engine("Vector3"),patch.normals));
  assign("set_tangents","UnityEngine.Vector4[]",Array(engine("Vector4"),patch.tangents));
  assign("set_uv","UnityEngine.Vector2[]",Array(engine("Vector2"),patch.uv));
  const Matrix identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  assign("set_bindposes","UnityEngine.Matrix4x4[]",Array(engine("Matrix4x4"),std::array<Matrix,2>{identity,identity}));
  assign("set_boneWeights","UnityEngine.BoneWeight[]",Array(engine("BoneWeight"),patch.weights));
  auto indices=Array(system("Int32"),patch.indices);
  int triangles=0,submesh=0,baseVertex=0;
  uint8_t bounds=1;
  void* indexArgs[]={indices.Get(),&triangles,&submesh,&bounds,&baseVertex};
  Call(Method(meshClass,"SetIndices",{"System.Int32[]","UnityEngine.MeshTopology","System.Int32",
              "System.Boolean","System.Int32"},"System.Void"),mesh.Get(),indexArgs);
  if(shapeMode!=ShapeMode::None){
   // Use the same channel in both trials. Only the Renderer weight differs.
   std::array<Vec3,Vertices> delta{};
   delta[ClothVertices+1]={0.f,0.04f,0.f};
   const auto vectors=engine("Vector3");
   const auto positions=Array(vectors,delta);
   const auto zero=Array(vectors,std::array<Vec3,Vertices>{});
   const auto name=Ref::Make(il2cpp_string_new("EFF cloth draw reference"),false);
   auto weight=ShapeFrameWeight;
   void* args[]={name.Get(),&weight,positions.Get(),zero.Get(),zero.Get()};
   Call(Method(meshClass,"AddBlendShapeFrame",{"System.String","System.Single","UnityEngine.Vector3[]",
               "UnityEngine.Vector3[]","UnityEngine.Vector3[]"},"System.Void"),mesh.Get(),args);
  }

  host=Host("EFF two-bone cloth draw");
  const auto hostTransform=Ref::Make(Call(Models::api.goTransform,host.Get()),false);
  struct Bounds {Vec3 center,extents;};
  auto boundsMethod=Method(rendererClass,"get_bounds",{},"UnityEngine.Bounds");
  const auto targetBounds=Scalar<Bounds>(boundsMethod,target.renderer.Get());
  Vec3 position=targetBounds.center;
  position[0]+=targetBounds.extents[0]+0.08f;
  Value(Method(transform,"set_position",{"UnityEngine.Vector3"},"System.Void"),hostTransform.Get(),position);
  Parent(hostTransform.Get(),ownerTransform.Get(),true);
  const auto layer=Scalar<int>(Method(native.gameObject,"get_layer",{},"System.Int32"),target.owner.Get());
  Value(Method(native.gameObject,"set_layer",{"System.Int32"},"System.Void"),host.Get(),layer);
  const auto boneHost=Host("EFF cloth draw movable bone",hostTransform.Get());
  movingBone=Ref::Make(Call(Models::api.goTransform,boneHost.Get()),false);
  Native::Active(boneHost.Get(),1);
  transformPosition=Method(transform,"set_localPosition",{"UnityEngine.Vector3"},"System.Void");

  renderer=Add(host.Get(),Models::Type(skin));
  auto bones=Ref::Make(il2cpp_array_new(transform,2),false);
  Require(bones.Get(),"cloth draw palette allocation failed");
  auto setValue=Method(system("Array"),"SetValue",{"System.Object","System.Int32"},"System.Void");
  const std::array<void*,2> palette{hostTransform.Get(),movingBone.Get()};
  for(int i=0;i<2;++i){
   void* args[]={palette[i],&i};Call(setValue,bones.Get(),args);
  }
  Object(Method(skin,"set_bones",{"UnityEngine.Transform[]"},"System.Void"),renderer.Get(),bones.Get());
  Object(Method(skin,"set_rootBone",{"UnityEngine.Transform"},"System.Void"),renderer.Get(),hostTransform.Get());
  setSharedMesh=Method(skin,"set_sharedMesh",{"UnityEngine.Mesh"},"System.Void");
  Object(setSharedMesh,renderer.Get(),mesh.Get());
  Object(Method(rendererClass,"set_sharedMaterial",{"UnityEngine.Material"},"System.Void"),
         renderer.Get(),material.Get());
  Value(Method(skin,"set_updateWhenOffscreen",{"System.Boolean"},"System.Void"),renderer.Get(),uint8_t(1));
  auto setBounds=Exact(rendererClass,"set_localBounds",{"UnityEngine.Bounds"},"System.Void",false);
  if(!setBounds)setBounds=Method(rendererClass,"set_localBounds_Injected",{"UnityEngine.Bounds&"},"System.Void");
  Value(setBounds,renderer.Get(),Bounds{{0.f,0.f,0.f},{0.6f,0.6f,0.6f}});
  rendererId=Models::Id(renderer.Get());
  ConfirmShape(mesh,"assembly",true);

  clothHost=Host("EFF cloth draw component",hostTransform.Get());
  cloth=Add(clothHost.Get(),GameAnimationCloth::api.type);
  Call(native.disableAutoBuild,cloth.Get());
  auto data=New(native.dataClass);
  Call(native.dataCtor,data.Get());
  auto renderers=Native::ReadConfigObject(data.Get(),Models::Field(native.dataClass,"sourceRenderers",nullptr));
  Object(Method(il2cpp_object_get_class(renderers.Get()),"Add",{"UnityEngine.Renderer"},"System.Void"),
         renderers.Get(),renderer.Get());
  Native::Set(data.Get(),native.type,int32_t(0)); // MeshCloth
  Native::Set(data.Get(),native.mode,int32_t(0)); // Normal
  Native::Set(data.Get(),Models::Field(native.dataClass,"paintMode",nullptr),int32_t(0)); // Manual
  Native::Set(data.Get(),native.gravity,9.8f);
  Native::Set(data.Get(),native.simulate,1.f);
  Native::Set(data.Get(),native.blend,1.f);
  Object(native.setData,cloth.Get(),data.Get());
  const auto component=beyond("BeyondBoneCloth"),selectionClass=beyond("SelectionData");
  auto secondary=Ref::Make(Call(Method(component,"GetSerializeData2",{},"BeyondDynamicBone.ClothSerializeData2"),
                                cloth.Get()),false);
  Require(secondary.Get(),"cloth draw secondary configuration unavailable");
  auto selection=New(selectionClass);
  Call(Method(selectionClass,".ctor",{},"System.Void"),selection.Get());
  SelectionArray(selection.Get(),"positions",patch.positions);
  SelectionArray(selection.Get(),"attributes",patch.selection);
  Native::Set(selection.Get(),Models::Field(selectionClass,"maxConnectionDistance","System.Single"),Step*1.15f);
  Native::Set(selection.Get(),Models::Field(selectionClass,"userEdit","System.Boolean"),uint8_t(1));
  Require(Scalar<uint8_t>(Method(selectionClass,"IsValid",{},"System.Boolean"),selection.Get()),"cloth draw selection rejected");
  const auto selectionField=Models::Field(il2cpp_object_get_class(secondary.Get()),"selectionData",nullptr);
  il2cpp_field_set_value_object(secondary.Get(),selectionField,selection.Get());
  Require(ReadRef(secondary.Get(),selectionField).Get()==selection.Get(),"cloth draw selection field differs");
  Call(native.initProperties,cloth.Get());

  std::ofstream topology(output/"topology.txt");
  for(auto index:patch.indices)topology<<index<<' ';
  topology<<'\n';
  topology.close();
  Require(bool(topology),"cloth draw topology output failed");
  Native::Active(host.Get(),1);
  deadline=GetTickCount64()+30000;
  Log("[CLOTH-DRAW-PROBE] run=%u phase=fixture route=%s shape=%d target=%d renderer=%d sourceMesh=%d indices=%zu directory=%s",
      runId,route.c_str(),int(shapeMode),Models::Id(target.renderer.Get()),rendererId,Models::Id(mesh.Get()),
      patch.indices.size(),output.u8string().c_str());
 }
 void ConfirmShape(const Ref& current,const char* stage,bool apply=false){
  if(shapeMode==ShapeMode::None)return;
  const int count=Scalar<int>(RuntimeShapes::api.shapeCount,current.Get());
  Require(count==1,"cloth draw Mesh lost the reference shape");
  int index=0;
  void* readArgs[]={&index};
  float value=Scalar<float>(RuntimeShapes::api.getWeight,renderer.Get(),readArgs);
  auto expected=shapeMode==ShapeMode::Marker?ShapeFrameWeight:0.f;
  if(apply&&value!=expected){
   void* writeArgs[]={&index,&expected};
   Call(RuntimeShapes::api.setWeight,renderer.Get(),writeArgs);
   value=Scalar<float>(RuntimeShapes::api.getWeight,renderer.Get(),readArgs);
  }
  Require(value==expected,"cloth draw reference shape weight differs");
  Log("[CLOTH-DRAW-PROBE] run=%u phase=shape stage=%s mesh=%d weight=%.7g",
      runId,stage,Models::Id(current.Get()),value);
 }
 void DescribeLayout(const Ref& current,const char* stage){
  const auto attributes=Scalar<int>(attributeCount,current.Get());
  Require(attributes>0&&attributes<=14,"cloth draw vertex layout size differs");
  for(int i=0;i<attributes;++i){
   void* args[]={&i};
   const auto descriptor=Scalar<std::array<int32_t,4>>(getAttribute,current.Get(),args);
   Log("[CLOTH-DRAW-PROBE] run=%u phase=layout stage=%s channel=%d format=%d dimension=%d stream=%d",
       runId,stage,descriptor[0],descriptor[1],descriptor[2],descriptor[3]);
  }
 }
 void StartCapture(const char* stage,unsigned frames,int frame){
  const auto prefix=(output/stage).u8string();
  capture->SetCaptureFilePathTemplate(prefix.c_str());
  firstCapture=capture->GetNumCaptures();
  requestedFrame=frame;
  captureWrites=0;
  capture->TriggerMultiFrameCapture(frames);
  Log("[CLOTH-DRAW-PROBE] run=%u phase=request stage=%s frame=%d frames=%u captureIndex=%u",
      runId,stage,frame,frames,firstCapture);
 }
 float Snapshot(const char* stage,int frame,float minimumOffset=0.f){
  const auto current=Ref::Make(RuntimeShapes::SourceMesh(renderer.Get()),false);
  Require(Alive(current.Get()),"cloth draw Renderer has no Mesh");
  auto points=RuntimeShapes::Array<Vec3>(Call(RuntimeShapes::api.vertices,current.Get()),Vertices);
  float offset=0.f;
  for(int i=Columns;i<ClothVertices;++i){
   for(int axis=0;axis<3;++axis)Require(std::isfinite(points[i][axis]),"cloth draw non-finite positions");
   offset=std::max(offset,std::abs(points[i][1]-patch.positions[i][1]));
  }
  if(offset<minimumOffset&&frame-lastWaitingSample<30)return offset;
  lastWaitingSample=frame;
  const auto custom=record.Get()?ReadRef(record.Get(),customMeshField):Ref{};
  const int currentId=Models::Id(current.Get());
  const auto entity=getEntity?Scalar<uint64_t>(getEntity,renderer.Get()):0;
  Log("[CLOTH-DRAW-PROBE] run=%u phase=%s frame=%d renderer=%d entity=%016llx mesh=%d custom=%d offset=%.7g",
      runId,stage,frame,rendererId,static_cast<unsigned long long>(entity),currentId,
      Alive(custom.Get())?Models::Id(custom.Get()):0,offset);
  if(samples.size()<36)samples.push_back({stage,frame,std::move(points)});
  return offset;
 }
 struct Sample {const char* stage;int frame;std::vector<Vec3> points;};
 std::vector<Sample> samples;
 void SaveSamples(){
  std::ofstream vertices(output/"vertices.csv");
  vertices.precision(9);
  for(const auto& sample:samples)for(size_t i=0;i<sample.points.size();++i){
   const auto& point=sample.points[i];
   vertices<<sample.stage<<','<<sample.frame<<','<<i<<','<<point[0]<<','<<point[1]<<','<<point[2]<<'\n';
  }
  vertices.close();
  Require(bool(vertices),"cloth draw vertex output failed");
 }
 void AfterWrite(void* written){
  if(written!=record.Get()||captureWrites>=5)return;
  const char* stage=nullptr;
  if(phase==Phase::NativeCapture)stage="native-write";
  if(phase==Phase::Rebound||phase==Phase::ReboundCapture)stage="rebound-write";
  if(!stage)return;
  ++captureWrites;
  ++writeObservations;
  Snapshot(stage,Scalar<int>(RuntimeShapes::api.frame));
 }
 void Retire(){
  observingRun=nullptr;
  if(Alive(clothHost.Get()))Native::Active(clothHost.Get(),0);
  Destroy(clothHost);
  phase=Phase::Restoring;
  deadline=GetTickCount64()+3000;
 }
 void Dispose() noexcept {
  observingRun=nullptr;
  try{if(Alive(clothHost.Get()))Native::Active(clothHost.Get(),0);}
  catch(const std::exception& error){Log("[CLOTH-DRAW-PROBE] deactivate=%s",error.what());}
  for(const auto* object:{&clothHost,&host,&mesh})try{Destroy(*object);}
   catch(const std::exception& error){Log("[CLOTH-DRAW-PROBE] cleanup=%s",error.what());}
 }
 bool Poll(int frame){
  if(frame==lastFrame)return false;
  lastFrame=frame;
  if(phase==Phase::Restoring){
   const bool hasRenderer=Alive(renderer.Get());
   if(hasRenderer&&Alive(clothHost.Get())&&GetTickCount64()<deadline)return false;
   const bool restored=hasRenderer&&RuntimeShapes::SourceMesh(renderer.Get())==mesh.Get();
   Log("[CLOTH-DRAW-PROBE] run=%u phase=restored rendererAlive=%d originalMesh=%d writes=%d",
       runId,int(hasRenderer),int(restored),writeObservations);
   SaveSamples();
   Dispose();
   return true;
  }
  Require(Alive(renderer.Get())&&Alive(cloth.Get()),"cloth draw character left the scene");
  Require(GetTickCount64()<deadline,"cloth draw frame or native deformation timed out");
  if(phase==Phase::Baseline){
   if(requestedFrame<0){
    if(!RuntimeShapes::RendererRendered(renderer.Get())){
     baselineVisibleFrame=-1;
     return false;
    }
    if(baselineVisibleFrame<0)baselineVisibleFrame=frame;
    if(frame-baselineVisibleFrame<12)return false;
    ConfirmShape(mesh,"baseline");
    DescribeLayout(mesh,"baseline");
    Snapshot("baseline",frame);
    StartCapture("baseline",1,frame);
    return false;
   }
   if(capture->GetNumCaptures()<=firstCapture)return false;
   Native::Active(clothHost.Get(),1);
   Require(Scalar<uint8_t>(Native::api.build,cloth.Get()),"cloth draw BuildAndRun rejected the patch");
   built=true;
   phase=Phase::Native;
   return false;
  }
  if(phase==Phase::Native){
   if(!record.Get()){
    int id=rendererId;
    void* args[]={&id};
    auto manager=Ref::Make(Call(getRender),false);
    if(manager.Get())record=Ref::Make(Call(getRecord,manager.Get(),args),false);
   }
   auto process=Ref::Make(Call(GameAnimationCloth::api.process,cloth.Get()),false);
   if(!record.Get()||!process.Get()||!Scalar<uint8_t>(GameAnimationCloth::api.running,process.Get())||
      RuntimeShapes::SourceMesh(renderer.Get())==mesh.Get())return false;
   if(!settled){
    if(Snapshot("native-ready",frame,0.004f)<0.004f)return false;
    ConfirmShape(Ref::Make(RuntimeShapes::SourceMesh(renderer.Get()),false),"native",true);
    DescribeLayout(Ref::Make(RuntimeShapes::SourceMesh(renderer.Get()),false),"native");
    settled=true;
    // Move a single bone so the active cloth and the excluded triangle have
    // different reference trajectories during the consecutive captures.
    Value(transformPosition,movingBone.Get(),Vec3{0.16f,0.08f,0.f});
    return false;
   }
   Snapshot("native-before-capture",frame);
   phase=Phase::NativeCapture;
   StartCapture("native",2,frame);
   return false;
  }
  if(phase==Phase::NativeCapture){
   if(capture->IsFrameCapturing()||capture->GetNumCaptures()-firstCapture<2)return false;
   if(shapeMode!=ShapeMode::None){
    ConfirmShape(Ref::Make(RuntimeShapes::SourceMesh(renderer.Get()),false),"native-tail");
    Retire();
    return false;
   }
   const auto custom=ReadRef(record.Get(),customMeshField);
   Require(Alive(custom.Get())&&mesh.Get()!=custom.Get()&&
           RuntimeShapes::SourceMesh(renderer.Get())==custom.Get(),"cloth draw custom Mesh changed before rebind");
   Snapshot("rebind-input",frame);
   Object(setSharedMesh,renderer.Get(),custom.Get());
   Require(RuntimeShapes::SourceMesh(renderer.Get())==custom.Get(),"cloth draw rebind did not retain the custom Mesh");
   Snapshot("rebind-output",frame);
   // The write immediately after the rebind must have a different input pose.
   // The following captures can then distinguish a one-time copy from live updates.
   Value(transformPosition,movingBone.Get(),Vec3{-0.12f,-0.06f,0.f});
   phase=Phase::Rebound;
   requestedFrame=frame;
   captureWrites=0;
   return false;
  }
  if(phase==Phase::Rebound){
   if(frame-requestedFrame<4||captureWrites==0)return false;
   Snapshot("rebound-before-capture",frame);
   Value(transformPosition,movingBone.Get(),Vec3{0.09f,0.14f,0.f});
   phase=Phase::ReboundCapture;
   StartCapture("rebound",2,frame);
   return false;
  }
  if(capture->IsFrameCapturing()||capture->GetNumCaptures()-firstCapture<2)return false;
  Snapshot("rebound-tail",frame);
  Retire();
  return false;
 }
};

void WriteMesh(void* record,void* info){
 originalWrite(record,info);
 if(observingRun)try{observingRun->AfterWrite(record);}
 catch(const std::exception& error){Log("[CLOTH-DRAW-PROBE] write observation=%s",error.what());}
}

void Frame(){
 static std::unique_ptr<Run> run;
 static bool wasDown=false;
 static unsigned sequence=0;
 try {
  const bool down=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_F8)&0x8000);
  const bool triggered=down&&!wasDown;
  wasDown=down;
  if(run){
   if(run->Poll(Scalar<int>(RuntimeShapes::api.frame)))run.reset();
   return;
  }
  if(!triggered)return;
  DWORD foreground=0;
  GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
  if(foreground!=GetCurrentProcessId())return;
  const auto directory=gameDirectory/L"plugin/diagnostics/mesh-cloth-draw";
  std::ifstream command(directory/"run.txt");
  if(!command)return;
  std::string route,part,mode;
  Require(bool(command>>route>>part)&&(route=="ui"||route=="world"),"expected ui|world and an exact Part name");
  ShapeMode shape=ShapeMode::None;
  if(command>>mode){
   Require(mode=="shape"||mode=="shape-zero","expected shape or shape-zero");
   shape=mode=="shape"?ShapeMode::Marker:ShapeMode::Zero;
  }
  const auto target=FindTarget(route,part);
  Require(target.renderer.Get(),"cloth draw found no visible character Part on the requested route");
  size_t count=0;
  auto assemblies=il2cpp_domain_get_assemblies(il2cpp_domain_get(),&count);
  run=std::make_unique<Run>();
  run->Start(target,route,++sequence,directory,assemblies,count,shape);
  observingRun=run.get();
 }catch(const std::exception& error){
  Log("[CLOTH-DRAW-PROBE] run=%u phase=stop reason=%s",sequence,error.what());
  if(run&&run->built&&run->phase!=Run::Phase::Restoring)try{run->Retire();return;}
   catch(const std::exception& cleanup){Log("[CLOTH-DRAW-PROBE] retire=%s",cleanup.what());}
  if(run){run->Dispose();run.reset();}
 }
}
} // namespace MeshClothDrawProbe
