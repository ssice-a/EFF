#pragma once
#include <atomic>
#include <cstdint>
#include <vector>
#include "eiem_physics_component_identity.h"

// MeshCloth imports posed/skinned vertices before building its proxy. Supply
// roles by original vertex index so native code generates selection positions
// in that same space, including coincident vertices with separate indices.
namespace MeshClothSelection {
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using Build = bool (*)(void*, void*);
struct ListFields {
  void *klass=nullptr, *items=nullptr, *size=nullptr, *element=nullptr;
};
struct Api {
  void *cloth=nullptr, *name=nullptr, *data=nullptr, *data2=nullptr;
  void *sources=nullptr, *selection=nullptr, *attributes=nullptr, *indexed=nullptr;
  void *mesh=nullptr, *vertexCount=nullptr, *skinClass=nullptr, *attributeClass=nullptr;
  void *listCtor=nullptr, *listAdd=nullptr;
  ListFields sourceList, attributeList;
} api;
Build originalBuild=nullptr;
std::atomic<bool> gapReported{false};

ListFields BindList(void* field) {
  const auto type=il2cpp_field_get_type(field);
  Require(type&&il2cpp_type_get_type(type)==0x15,"MeshCloth list type differs");
  ListFields result;
  result.klass=il2cpp_class_from_type(type);
  result.items=FullResourceReload::Field(result.klass,"_items",nullptr);
  result.size=FullResourceReload::Field(result.klass,"_size","System.Int32");
  const auto itemsType=il2cpp_field_get_type(result.items);
  Require(itemsType&&il2cpp_type_get_type(itemsType)==0x1d,"MeshCloth list backing array differs");
  result.element=il2cpp_class_get_element_class(il2cpp_class_from_type(itemsType));
  Require(result.element,"MeshCloth list element type unavailable");
  return result;
}

Ref ReadReference(void* owner,void* field) {
  Require(owner,"MeshCloth reference owner missing");
  void* value=nullptr;
  il2cpp_field_get_value(owner,field,&value);
  return Ref::Make(value,false);
}

std::vector<void*> Sources(void* data,Ref& storage) {
  const auto list=ReadReference(data,api.sources);
  Require(list.Get(),"MeshCloth source Renderers missing");
  int32_t size=0;
  il2cpp_field_get_value(list.Get(),api.sourceList.size,&size);
  storage=ReadReference(list.Get(),api.sourceList.items);
  auto sources=FullResourceReload::ReferenceArray(storage.Get());
  Require(size>0&&size_t(size)<=sources.size(),"MeshCloth source Renderer list coverage differs");
  sources.resize(size_t(size));
  return sources;
}

size_t Prepare(void* cloth) {
  const auto data=Ref::Make(Call(api.data,cloth),false);
  const auto data2=Ref::Make(Call(api.data2,cloth),false);
  Require(data.Get()&&data2.Get(),"MeshCloth serialized data missing");
  const auto selection=ReadReference(data2.Get(),api.selection);
  const auto attributes=ReadReference(selection.Get(),api.attributes);
  size_t count=0;
  Require(ArrayLength(attributes.Get(),&count)&&count>0,"MeshCloth indexed roles missing");
  std::vector<uint8_t> roles(count);
  Require(CopyRaw(static_cast<char*>(attributes.Get())+32,roles.data(),roles.size()),
          "MeshCloth indexed roles unreadable");
  bool fixed=false,moving=false;
  for(const auto role:roles) {
    Require(role<=2,"MeshCloth indexed role differs");
    fixed|=role==1;
    moving|=role==2;
  }
  Require(fixed&&moving,"MeshCloth indexed selection lacks fixed or moving vertices");

  Ref sourceStorage;
  const auto sources=Sources(data.Get(),sourceStorage);
  std::vector<size_t> sizes;
  sizes.reserve(sources.size());
  size_t covered=0;
  for(const auto renderer:sources) {
    Require(RuntimeShapes::Alive(renderer)&&il2cpp_object_get_class(renderer)==api.skinClass,
            "MeshCloth source is not a live SkinnedMeshRenderer");
    const auto mesh=Ref::Make(Call(api.mesh,renderer),false);
    Require(RuntimeShapes::Alive(mesh.Get()),"MeshCloth source Mesh missing");
    const auto vertices=Scalar<int32_t>(api.vertexCount,mesh.Get());
    Require(vertices>0&&size_t(vertices)<=roles.size()-covered,
            "MeshCloth source vertex count exceeds indexed roles");
    sizes.push_back(size_t(vertices));
    covered+=size_t(vertices);
  }
  Require(covered==roles.size(),"MeshCloth indexed roles do not cover source Meshes");

  // Construct the complete native List<VertexAttribute[]> under strong handles.
  // Publish it only after all sources, roles and allocations have succeeded.
  const auto list=Ref::Make(il2cpp_object_new(api.attributeList.klass),false);
  Require(list.Get(),"MeshCloth indexed list allocation failed");
  Call(api.listCtor,list.Get());
  size_t offset=0;
  for(const auto size:sizes) {
    const auto array=Ref::Make(il2cpp_array_new(api.attributeClass,size),false);
    size_t allocated=0;
    Require(ArrayLength(array.Get(),&allocated)&&allocated==size,
            "MeshCloth indexed array allocation failed");
    memcpy(static_cast<char*>(array.Get())+32,roles.data()+offset,size);
    void* args[]={array.Get()};
    Call(api.listAdd,list.Get(),args);
    offset+=size;
  }
  il2cpp_field_set_value_object(data2.Get(),api.indexed,list.Get());
  return covered;
}

bool StartRuntimeBuild(void* self,void* methodInfo) {
#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
  Ref observed;
#endif
  try {
    const auto cloth=Ref::Make(Call(api.cloth,self),false);
    if(cloth.Get()) {
      const auto name=String(Call(api.name,cloth.Get()));
      if(EiemPhysicsComponentIdentity::IsIndexedMeshClothName(name)) {
#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
        observed=cloth;
#endif
        const auto vertices=Prepare(cloth.Get());
        Log("[MESH-CLOTH-SELECTION] component=%s indexedVertices=%zu coordinates=native-import",name.c_str(),vertices);
      }
    }
  }catch(const std::exception& error) {
    if(!gapReported.exchange(true,std::memory_order_relaxed))
      Log("[MESH-CLOTH-SELECTION-GAP] reason=%s nativeBuild=continued",error.what());
  }
  const auto accepted=originalBuild&&originalBuild(self,methodInfo);
#if defined(EIEM_MESH_CLOTH_RUNTIME_PROBE)
  if(observed.Get())MeshClothRuntimeProbe::Built(observed.Get(),self,accepted);
#endif
  return accepted;
}

void Install(void** assemblies,size_t count) {
  try {
    Require(il2cpp_field_get_value&&il2cpp_field_get_type&&il2cpp_class_from_type&&
            il2cpp_class_get_element_class&&il2cpp_class_value_size&&il2cpp_object_get_class&&
            il2cpp_field_set_value_object&&il2cpp_object_new&&il2cpp_array_new&&
            il2cpp_gchandle_new&&il2cpp_gchandle_get_target&&il2cpp_gchandle_free,
            "MeshCloth indexed managed APIs unavailable");
    const auto cloth=FindClass("BeyondDynamicBone","BeyondBoneCloth",assemblies,count);
    const auto process=FindClass("BeyondDynamicBone","ClothProcess",assemblies,count);
    const auto data=FindClass("BeyondDynamicBone","ClothSerializeData",assemblies,count);
    const auto data2=FindClass("BeyondDynamicBone","ClothSerializeData2",assemblies,count);
    const auto selection=FindClass("BeyondDynamicBone","SelectionData",assemblies,count);
    const auto object=FindClass("UnityEngine","Object",assemblies,count);
    const auto renderer=FindClass("UnityEngine","Renderer",assemblies,count);
    const auto mesh=FindClass("UnityEngine","Mesh",assemblies,count);
    Api next;
    next.skinClass=FindClass("UnityEngine","SkinnedMeshRenderer",assemblies,count);
    next.attributeClass=FindClass("BeyondDynamicBone","VertexAttribute",assemblies,count);
    Require(cloth&&process&&data&&data2&&selection&&object&&renderer&&mesh&&next.skinClass&&next.attributeClass,
            "MeshCloth indexed classes unavailable");
    next.cloth=Exact(process,"get_cloth",{},"BeyondDynamicBone.BeyondBoneCloth",false);
    next.name=Exact(object,"get_name",{},"System.String",false);
    next.data=Exact(cloth,"get_SerializeData",{},"BeyondDynamicBone.ClothSerializeData",false);
    next.data2=Exact(cloth,"GetSerializeData2",{},"BeyondDynamicBone.ClothSerializeData2",false);
    next.mesh=Exact(next.skinClass,"get_sharedMesh",{},"UnityEngine.Mesh",false);
    next.vertexCount=Exact(mesh,"get_vertexCount",{},"System.Int32",false);
    Require(next.cloth&&next.name&&next.data&&next.data2&&next.mesh&&next.vertexCount,
            "MeshCloth indexed methods unavailable");
    next.sources=FullResourceReload::Field(data,"sourceRenderers",nullptr);
    next.selection=FullResourceReload::Field(data2,"selectionData","BeyondDynamicBone.SelectionData");
    next.attributes=FullResourceReload::Field(selection,"attributes","BeyondDynamicBone.VertexAttribute[]");
    next.indexed=FullResourceReload::Field(data2,"vertexAttributeList",nullptr);
    uint32_t alignment=0;
    Require(il2cpp_class_value_size(next.attributeClass,&alignment)==sizeof(uint8_t),
            "MeshCloth indexed VertexAttribute layout differs");
    FullResourceReload::Field(next.attributeClass,"Value","System.Byte");
    next.sourceList=BindList(next.sources);
    Require(next.sourceList.element==renderer||next.sourceList.element==next.skinClass,
            "MeshCloth source Renderer element type differs");
    next.attributeList=BindList(next.indexed);
    Require(il2cpp_class_get_element_class(next.attributeList.element)==next.attributeClass&&
            il2cpp_class_from_type(il2cpp_field_get_type(next.attributes))==next.attributeList.element,
            "MeshCloth indexed array element type differs");
    next.listCtor=Exact(next.attributeList.klass,".ctor",{},"System.Void",false);
    next.listAdd=Exact(next.attributeList.klass,"Add",{"BeyondDynamicBone.VertexAttribute[]"},"System.Void",false);
    Require(next.listCtor&&next.listAdd,"MeshCloth indexed list methods unavailable");
    api=next;
    Require(Entry::Install(process,"StartRuntimeBuild",{},"System.Boolean",false,
                           reinterpret_cast<void*>(StartRuntimeBuild),reinterpret_cast<void**>(&originalBuild)),
            "MeshCloth native runtime build hook unavailable");
    Log("[MESH-CLOTH-SELECTION-READY] roles=original-vertex-order positions=native-import stage=StartRuntimeBuild");
  }catch(const std::exception& error) {
    Log("[MESH-CLOTH-SELECTION-GAP] phase=install reason=%s",error.what());
  }
}
}  // namespace MeshClothSelection
