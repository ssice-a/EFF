#include <array>
#include <atomic>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "../../src/eiem_physics_component_identity.h"

namespace Fixture {
enum Field { Flags, SkipWriting, Renderer, OriginalMesh, CustomMesh };
constexpr uint32_t Custom=1, PositionChanged=2, WeightChanged=4, ModifyWeights=8;
constexpr uint32_t WeightSubmission=Custom|WeightChanged|ModifyWeights;
constexpr int Center=14;

struct Record {
  uint32_t flags=WeightSubmission|PositionChanged;
  uint8_t skipWriting=0;
  int renderer=1;
  struct Mesh {
    std::string name="request-local __EFF_SHAPE_ marker";
    std::vector<std::string> channels{EiemPhysicsComponentIdentity::DynamicMeshChannel};
  } mesh,custom;
  std::array<int,6> working{5,5,5,6,6,6}, uploaded=working;
};
int fields[5]{},manager,managerMethod,completeMethod,shapeIndexMethod,methodInfo;
int renderManagerMethod,rendererDataMethod;
Record* currentRecord=nullptr;
int waits=0,writes=0,shapeReads=0;
bool mainThread=true;
std::vector<Record*> pending;

void Require(bool condition,const char* message) {
  if(!condition)throw std::runtime_error(message);
}

void ReadField(void* self,void* field,void* result) {
  auto& record=*static_cast<Record*>(self);
  if(field==&fields[Flags])*static_cast<uint32_t*>(result)=record.flags;
  else if(field==&fields[SkipWriting])*static_cast<uint8_t*>(result)=record.skipWriting;
  else if(field==&fields[Renderer])*static_cast<void**>(result)=&record.renderer;
  else if(field==&fields[OriginalMesh])*static_cast<void**>(result)=&record.mesh;
  else if(field==&fields[CustomMesh])*static_cast<void**>(result)=&record.custom;
  else throw std::runtime_error("unexpected field");
}

void NativeWrite(void* self,void* method) {
  Require(method==&methodInfo,"native MethodInfo changed");
  auto& record=*static_cast<Record*>(self);
  ++writes;
  if(record.skipWriting||!(record.flags&Custom))return;
  if(record.flags&WeightChanged){
    record.uploaded=record.working;
    record.flags&=~ModifyWeights;
  }
  record.flags&=~(WeightChanged|PositionChanged);
}
}

using Fixture::Require;
auto il2cpp_field_get_value=&Fixture::ReadField;
void* il2cpp_string_new(const char* text) {
  static std::string name;
  name=text;
  return &name;
}
template<class... Args> void Log(const char*,Args...) {}
unsigned GetCurrentThreadId(){return Fixture::mainThread?1:2;}
namespace FullResourceReload {int Id(void*){return 17;}}
namespace RuntimeShapes {
std::atomic<unsigned> visibilityThread{1};
struct Ref {
  void* value;
  void* Get() const {return value;}
  static Ref Make(void* value,bool) {return {value};}
};
bool Main(){return Fixture::mainThread;}
bool Alive(void* object){return object!=nullptr;}
template<typename T> T Scalar(void* method,void* self,void** args) {
  using namespace Fixture;
  Require(method==&shapeIndexMethod&&self&&args&&args[0],"missing original Mesh channel query");
  const auto& mesh=*static_cast<Record::Mesh*>(self);
  const auto& expected=*static_cast<std::string*>(args[0]);
  Require(expected==EiemPhysicsComponentIdentity::DynamicMeshChannel,"wrong Mesh channel");
  ++shapeReads;
  for(size_t index=0;index<mesh.channels.size();++index)
    if(mesh.channels[index]==expected)return T(index);
  return T(-1);
}
void* Call(void* method,void* self=nullptr,void** args=nullptr) {
  using namespace Fixture;
  if(method==&managerMethod)return &manager;
  if(method==&renderManagerMethod)return &manager;
  if(method==&rendererDataMethod){
    Require(self==&manager&&args&&*static_cast<int*>(args[0])==17,"incorrect native Renderer data lookup");
    return currentRecord;
  }
  Require(method==&completeMethod&&self==&manager,"unexpected native job completion call");
  if(!pending.empty())++waits;
  for(auto record:pending){
    // Two mapping jobs write disjoint regions of the same native weight buffer.
    record->working[1]=Center;
    record->working[4]=Center;
  }
  pending.clear();
  return nullptr;
}
}

#include "../../src/probes/eiem_entry_mesh_cloth_writeback.h"

int main() {
  using namespace Fixture;
  using MeshClothWriteback::WriteMesh;
  MeshClothWriteback::originalWrite=NativeWrite;
  MeshClothWriteback::api={&fields[Flags],&fields[SkipWriting],&fields[Renderer],
      &fields[OriginalMesh],&shapeIndexMethod,&managerMethod,&completeMethod,
      &renderManagerMethod,&rendererDataMethod,&fields[CustomMesh],WeightSubmission};
  try {
    Record color,shadow;
    pending={&color,&shadow};
    WriteMesh(&color,&methodInfo);
    WriteMesh(&shadow,&methodInfo);
    const std::array<int,6> expected{5,Center,5,6,Center,6};
    Require(color.uploaded==expected&&shadow.uploaded==expected,
            "the native write consumed pending flags before both mappings reached the Mesh");
    Require(waits==1&&writes==2&&shapeReads==2,"a shared native job should wait once");

    color.flags|=PositionChanged;
    WriteMesh(&color,&methodInfo);
    Require(waits==1&&writes==3&&shapeReads==2&&color.uploaded==expected,
            "steady-state position writes should pass through without a wait");

    Record hidden;
    hidden.skipWriting=1;
    pending={&hidden};
    WriteMesh(&hidden,&methodInfo);
    Require(waits==1&&shapeReads==2&&hidden.flags==(WeightSubmission|PositionChanged),
            "a culled Renderer should keep its pending flags without waiting");
    hidden.skipWriting=0;
    WriteMesh(&hidden,&methodInfo);
    Require(waits==2&&hidden.uploaded==expected,"the first eligible write should publish both mappings");

    Record native,ordinary,unscheduled,withoutCustom,worker;
    pending={&native,&ordinary,&unscheduled,&withoutCustom,&worker};
    native.mesh.name="native mesh";
    native.mesh.channels.clear();
    WriteMesh(&native,&methodInfo);
    ordinary.mesh.channels={"ordinary-shape"};
    WriteMesh(&ordinary,&methodInfo);
    unscheduled.flags=Custom|ModifyWeights;
    WriteMesh(&unscheduled,&methodInfo);
    withoutCustom.flags=WeightChanged|ModifyWeights;
    WriteMesh(&withoutCustom,&methodInfo);
    mainThread=false;
    WriteMesh(&worker,&methodInfo);
    Require(waits==2&&pending.size()==5&&writes==10&&shapeReads==5&&unscheduled.flags==(Custom|ModifyWeights),
            "native, ordinary, unscheduled and off-thread writes must keep the native path");
    const auto original=MeshClothWriteback::OriginalMesh;
    currentRecord=&color;
    Require(!original(&color.renderer,&color.custom),"worker should not inspect native RenderData");
    mainThread=true;
    Require(original(&color.renderer,&color.custom)==&color.mesh,"custom Mesh lost exact original Part");
    Require(!original(&shadow.renderer,&color.custom),"custom Mesh matched a different Renderer");
    Require(!original(&color.renderer,&shadow.custom),"stale RenderData matched a newly attached Mesh");
    color.mesh.channels.clear();
    Require(!original(&color.renderer,&color.custom),"native Mesh acquired author ownership");
    std::cout<<"PASS native MeshCloth weight submission, shared mappings, culling and steady state\n";
    return 0;
  }catch(const std::exception& error){
    std::cerr<<"FAIL "<<error.what()<<'\n';
    return 1;
  }
}
