#pragma once
#include <atomic>
#include <cstdint>
#include "eiem_physics_component_identity.h"

#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
#include <chrono>
namespace MeshClothRuntimeProbe {
void ObserveWrite(void*,uint32_t,void*,double) noexcept;
}
#endif

namespace MeshClothWriteback {
struct Api {
  void *flags=nullptr, *skipWriting=nullptr, *renderer=nullptr, *originalMesh=nullptr;
  void *shapeIndex=nullptr, *manager=nullptr, *complete=nullptr;
  void *renderManager=nullptr, *rendererData=nullptr, *customMesh=nullptr;
  uint32_t pendingWeights=0;
} api;
using Write = void (*)(void*, void*);
Write originalWrite=nullptr;
std::atomic<bool> gapReported{false};

void* MarkerChannel() {
  static const auto channel=RuntimeShapes::Ref::Make(
      il2cpp_string_new(EiemPhysicsComponentIdentity::DynamicMeshChannel),false);
  return channel.Get();
}

void* OriginalMesh(void* renderer,void* attached) noexcept {
  using namespace RuntimeShapes;
  if(!api.rendererData||!renderer||!attached||
     GetCurrentThreadId()!=visibilityThread.load(std::memory_order_relaxed))return nullptr;
  try {
    void* channelArgs[]={MarkerChannel()};
    if(!channelArgs[0]||Scalar<int>(api.shapeIndex,attached,channelArgs)<0)return nullptr;
    const auto manager=Ref::Make(Call(api.renderManager),false);
    if(!manager.Get())return nullptr;
    auto id=FullResourceReload::Id(renderer);
    void* args[]={&id};
    const auto record=Ref::Make(Call(api.rendererData,manager.Get(),args),false);
    if(!record.Get())return nullptr;
    void *owner=nullptr,*custom=nullptr,*original=nullptr;
    il2cpp_field_get_value(record.Get(),api.renderer,&owner);
    il2cpp_field_get_value(record.Get(),api.customMesh,&custom);
    if(owner!=renderer||custom!=attached)return nullptr;
    il2cpp_field_get_value(record.Get(),api.originalMesh,&original);
    if(Alive(original)&&Scalar<int>(api.shapeIndex,original,channelArgs)>=0)return original;
  }catch(const std::exception& error) {
    static bool reported=false;
    if(!reported)Log("[MESH-CLOTH-PART-GAP] reason=%s",error.what());
    reported=true;
  }
  return nullptr;
}

void WriteMesh(void* self,void* methodInfo) {
  uint32_t flags=0;
  il2cpp_field_get_value(self,api.flags,&flags);
#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
  void* synchronizedRenderer=nullptr;
  double completionMs=0;
#endif
  try {
    if((flags&api.pendingWeights)==api.pendingWeights) {
      uint8_t skip=0;
      il2cpp_field_get_value(self,api.skipWriting,&skip);
      if(!skip&&RuntimeShapes::Main()) {
        void *renderer=nullptr,*mesh=nullptr;
        il2cpp_field_get_value(self,api.renderer,&renderer);
        il2cpp_field_get_value(self,api.originalMesh,&mesh);
        // RuntimeShapes' startup graph can omit the channels of a Part with
        // no authored shape controls. The original Mesh carries the reserved
        // EFF marker regardless of how the request built the Part identity.
        void* args[]={MarkerChannel()};
        if(RuntimeShapes::Alive(renderer)&&RuntimeShapes::Alive(mesh)&&args[0]&&
           RuntimeShapes::Scalar<int>(api.shapeIndex,mesh,args)>=0) {
          // The native weight job writes the Renderer slot for the moving
          // vertices. WriteMesh clears the pending flags even if that job
          // has yet to fill the buffer. Synchronize only those submissions.
          const auto manager=RuntimeShapes::Ref::Make(RuntimeShapes::Call(api.manager),false);
          Require(manager.Get(),"MeshCloth manager missing at weight submission");
#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
          const auto started=std::chrono::steady_clock::now();
#endif
          RuntimeShapes::Call(api.complete,manager.Get());
#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
          synchronizedRenderer=renderer;
          completionMs=std::chrono::duration<double,std::milli>(
              std::chrono::steady_clock::now()-started).count();
#endif
        }
      }
    }
  }catch(const std::exception& error) {
    if(!gapReported.exchange(true,std::memory_order_relaxed))
      Log("[MESH-CLOTH-WRITEBACK-GAP] reason=%s nativeWrite=continued",error.what());
  }
  originalWrite(self,methodInfo);
#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
  MeshClothRuntimeProbe::ObserveWrite(self,flags,synchronizedRenderer,completionMs);
#endif
}

#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
uint32_t Mask(void* renderData,const char* name) {
  const auto field=FullResourceReload::Field(renderData,name,"System.Int32",true);
  Require(il2cpp_field_get_flags(field)&0x40,"MeshCloth write flag is not a literal");
  int32_t index=-1;
  il2cpp_field_static_get_value(field,&index);
  Require(index>=0&&index<32,"MeshCloth write flag index differs");
  return uint32_t{1}<<index;
}

void Install(void** assemblies,size_t count) {
  try {
    Require(il2cpp_field_get_value&&il2cpp_field_static_get_value&&il2cpp_field_get_flags&&
            il2cpp_field_get_type&&il2cpp_class_from_type&&il2cpp_class_value_size&&il2cpp_string_new&&
            RuntimeShapes::api.main&&RuntimeShapes::api.alive,"MeshCloth weight synchronization APIs unavailable");
    const auto renderData=FindClass("BeyondDynamicBone","RenderData",assemblies,count);
    const auto managers=FindClass("BeyondDynamicBone","MagicaManager",assemblies,count);
    const auto clothManager=FindClass("BeyondDynamicBone","ClothManager",assemblies,count);
    const auto renderManager=FindClass("BeyondDynamicBone","RenderManager",assemblies,count);
    const auto mesh=FindClass("UnityEngine","Mesh",assemblies,count);
    Require(renderData&&managers&&clothManager&&renderManager&&mesh,"MeshCloth weight synchronization classes unavailable");

    Api next;
    next.flags=FullResourceReload::Field(renderData,"flag","Unity.Collections.BitField32");
    const auto flagClass=il2cpp_class_from_type(il2cpp_field_get_type(next.flags));
    uint32_t alignment=0;
    Require(flagClass&&il2cpp_class_value_size(flagClass,&alignment)==sizeof(uint32_t),
            "MeshCloth write flag layout differs");
    FullResourceReload::Field(flagClass,"Value","System.UInt32");
    const auto useCustom=Mask(renderData,"Flag_UseCustomMesh");
    const auto modify=Mask(renderData,"Flag_ModifyBoneWeight");
    const auto change=Mask(renderData,"Flag_ChangeBoneWeight");
    Require(useCustom!=modify&&modify!=change&&useCustom!=change,"MeshCloth write flags overlap");
    next.pendingWeights=useCustom|modify|change;
    next.skipWriting=FullResourceReload::Field(renderData,"isSkipWriting","System.Boolean");
    next.renderer=FullResourceReload::Field(renderData,"skinnedMeshRendere","UnityEngine.SkinnedMeshRenderer");
    next.originalMesh=FullResourceReload::Field(renderData,"originalMesh","UnityEngine.Mesh");
    next.customMesh=FullResourceReload::Field(renderData,"customMesh","UnityEngine.Mesh");
    next.shapeIndex=Exact(mesh,"GetBlendShapeIndex",{"System.String"},"System.Int32",false);
    next.manager=Exact(managers,"get_Cloth",{},"BeyondDynamicBone.ClothManager",true);
    next.renderManager=Exact(managers,"get_Render",{},"BeyondDynamicBone.RenderManager",true);
    next.rendererData=Exact(renderManager,"GetRendererData",{"System.Int32"},"BeyondDynamicBone.RenderData",false);
    next.complete=Exact(clothManager,"ForceCompleteAllJob",{},"System.Void",false);
    Require(next.shapeIndex&&next.manager&&next.complete&&next.renderManager&&next.rendererData,
            "MeshCloth native weight submission methods unavailable");
    api=next;
    Require(Entry::Install(renderData,"WriteMesh",{},"System.Void",false,
                           reinterpret_cast<void*>(WriteMesh),reinterpret_cast<void**>(&originalWrite)),
            "MeshCloth native weight write hook unavailable");
    Log("[MESH-CLOTH-WRITEBACK-READY] scope=originalMeshChannel pendingWeights=0x%x",api.pendingWeights);
  }catch(const std::exception& error) {
    Log("[MESH-CLOTH-WRITEBACK-GAP] phase=install reason=%s",error.what());
  }
}
#endif
} // namespace MeshClothWriteback
