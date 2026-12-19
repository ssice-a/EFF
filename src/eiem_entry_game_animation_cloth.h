#pragma once
#include <type_traits>
namespace Entry {

namespace GameAnimationCloth {
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;

struct Api {
  Ref type;
  void *data=nullptr,*process=nullptr,*running=nullptr,*apply=nullptr;
  void *roots=nullptr,*ignored=nullptr,*simulate=nullptr,*blend=nullptr;
  void *listArray=nullptr,*listSize=nullptr;
  void *updateMode=nullptr,*cullingSettings=nullptr,*cameraCullingMode=nullptr,*cameraCullingMethod=nullptr;
  int32_t modeUnscaled=2;
  void *distanceCullingLength=nullptr,*distanceCullingUse=nullptr,*distanceCullingValue=nullptr,*useDistanceCulling=nullptr;
  void *dataSimulate=nullptr,*dataBlend=nullptr,*resetWhenWeightLow=nullptr;
  void *lodProp=nullptr,*abilityLodProp=nullptr,*dataLod=nullptr,*dataAbilityLod=nullptr;
  void *initProperties=nullptr,*setParameterChange=nullptr,*buildAndRun=nullptr,*disableAutoBuild=nullptr,*setSkipWriting=nullptr;
  void *isCamCulled=nullptr,*isLodCulled=nullptr,*isDistCulled=nullptr,*isSkipWriting=nullptr;
  void *isProcessEnable=nullptr,*getTeamId=nullptr,*startUse=nullptr,*endUse=nullptr,*getUpdateMode=nullptr;
  void *teamManager=nullptr,*teamSetEnable=nullptr,*containsTeamData=nullptr,*getTeamDataRef=nullptr;
  size_t tdFlagOff=0,tdSimOff=0,tdFadeOff=0,tdBlendOff=0,tdResetSimOff=0;
  size_t tdProxyStartOff=0,tdProxyLenOff=0;
  uint64_t tdCullMask=0;
  bool teamDataReady=false,hasTdResetSim=false,hasTdProxyChunk=false;
  void *behaviourActive=nullptr,*setBehaviourEnabled=nullptr;
} api;

#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED
enum class Backend {Beyond,Magica};
#endif

struct MagicaApi {
  struct BoneType {Ref type;void* transforms=nullptr;};
  std::vector<BoneType> boneTypes;
  void *clothData=nullptr,*selection=nullptr,*vertices=nullptr,*listArray=nullptr,*listSize=nullptr;
  void *indexArray=nullptr,*indexSize=nullptr;
  void *teamActive=nullptr,*blend=nullptr,*simulate=nullptr,*apply=nullptr,*compute=nullptr,*complete=nullptr;
  bool managerIsUnityObject=false;
} magicaApi;
Ref lastMagicaManager;

void RecordMagicaManager(void* mgr) noexcept {
  if(!mgr)return;
  if(lastMagicaManager.Get()==mgr)return;
  lastMagicaManager=Ref::Make(mgr,true);
}

void CompleteMagicaMasterJob() noexcept {
  if(!RuntimeShapes::managedAlive||!magicaApi.compute||!magicaApi.complete)return;
  void* mgr=lastMagicaManager.Get();
  if(!mgr)return;
  if(magicaApi.managerIsUnityObject&&!RuntimeShapes::Alive(mgr)){
    lastMagicaManager={};
    return;
  }
  try {
    if(auto compute=Call(magicaApi.compute,mgr))Call(magicaApi.complete,compute);
  }catch(...){}
}

void BindMagica(void** assemblies,size_t count) {
  try {
    auto find=[&](const char* name){return FindClass("MagicaCloth",name,assemblies,count);};
    auto method=[&](void* klass,const char* name,const char* type,bool staticMethod=false) {
      auto value=Exact(klass,name,{},type,staticMethod);
      Require(value,"Magica cloth method missing: "+std::string(name));
      return value;
    };
    auto base=find("BaseCloth"),team=find("PhysicsTeam"),data=find("ClothData");
    auto manager=find("MagicaPhysicsManager"),compute=find("PhysicsManagerCompute");
    Require(base&&team&&data&&manager&&compute,"Magica cloth classes missing");
    MagicaApi next;
    next.clothData=method(base,"get_ClothData","MagicaCloth.ClothData");
    next.teamActive=method(team,"IsActive","System.Boolean");
    next.blend=FullResourceReload::Field(team,"userBlendWeight","System.Single");
    next.simulate=FullResourceReload::Field(team,"userPhysicsBlendWeight","System.Single");
    next.apply=method(base,"UpdateBlend","System.Void");
    next.compute=method(manager,"get_Compute","MagicaCloth.PhysicsManagerCompute");
    next.complete=method(compute,"CompleteJob","System.Void");
    next.managerIsUnityObject=FullResourceReload::InheritsClass(manager,"UnityEngine","Object");
    next.selection=FullResourceReload::Field(data,"selectionData",nullptr);
    next.vertices=FullResourceReload::Field(data,"useVertexList",nullptr);
    auto indexType=il2cpp_field_get_type(next.selection);
    auto indexClass=il2cpp_class_from_type(indexType);
    Require(indexClass&&indexClass==il2cpp_class_from_type(il2cpp_field_get_type(next.vertices)),
            "Magica cloth index types differ");
    if(il2cpp_type_get_type(indexType)==0x15){
      next.indexArray=FullResourceReload::Field(indexClass,"_items","System.Int32[]");
      next.indexSize=FullResourceReload::Field(indexClass,"_size","System.Int32");
    }else {
      FullResourceReload::Field(data,"selectionData","System.Int32[]");
    }
    for(const char* name:{"MagicaBoneCloth","MagicaBoneSpring"})if(auto klass=find(name)){
      auto transformField=FullResourceReload::Field(klass,"useTransformList",nullptr);
      auto listType=il2cpp_field_get_type(transformField);
      Require(listType&&il2cpp_type_get_type(listType)==0x15,"Magica cloth Transform list type differs");
      auto list=il2cpp_class_from_type(listType);
      auto items=FullResourceReload::Field(list,"_items","UnityEngine.Transform[]");
      auto size=FullResourceReload::Field(list,"_size","System.Int32");
      Require(!next.listArray||(next.listArray==items&&next.listSize==size),"Magica bone lists differ");
      next.listArray=items;next.listSize=size;
      auto type=Ref::Make(il2cpp_type_get_object(il2cpp_class_get_type(klass)),false);
      Require(type.Get(),"Magica cloth component type missing");
      next.boneTypes.push_back({std::move(type),transformField});
    }
    Require(!next.boneTypes.empty(),"Magica bone components missing");
    magicaApi=std::move(next);
  }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] Magica bind=%s",error.what());}
}

void Bind(void** assemblies,size_t count) {
  try {
    auto cloth=FindClass("BeyondDynamicBone","BeyondBoneCloth",assemblies,count);
    auto data=FindClass("BeyondDynamicBone","ClothSerializeData",assemblies,count);
    auto process=FindClass("BeyondDynamicBone","ClothProcess",assemblies,count);
    Api next;
    next.data=Exact(cloth,"get_SerializeData",{},"BeyondDynamicBone.ClothSerializeData",false);
    next.process=Exact(cloth,"get_Process",{},"BeyondDynamicBone.ClothProcess",false);
    next.running=Exact(process,"IsRunning",{},"System.Boolean",false);
    next.apply=Exact(cloth,"OnDidApplyAnimationProperties",{},"System.Void",false);
    Require(next.data&&next.process&&next.running&&next.apply&&il2cpp_field_set_value,
            "cloth animation input APIs missing");
    next.roots=FullResourceReload::Field(data,"rootBones",nullptr);
    next.ignored=FullResourceReload::Field(data,"ignoreFromRootBones",nullptr);
    auto listType=il2cpp_field_get_type(next.roots);
    Require(listType&&il2cpp_type_get_type(listType)==0x15&&
            il2cpp_class_from_type(listType)==il2cpp_class_from_type(il2cpp_field_get_type(next.ignored)),
            "cloth root and exclusion lists differ");
    auto list=il2cpp_class_from_type(listType);
    next.listArray=FullResourceReload::Field(list,"_items","UnityEngine.Transform[]");
    next.listSize=FullResourceReload::Field(list,"_size","System.Int32");
    next.simulate=FullResourceReload::Field(cloth,"clothSimulateWeightProperty","System.Single");
    next.blend=FullResourceReload::Field(cloth,"blendWeightProperty","System.Single");
    next.type=Ref::Make(il2cpp_type_get_object(il2cpp_class_get_type(cloth)),false);
    Require(next.type.Get(),"cloth component type missing");
    // Optional fields/methods for standalone spawned stand-in cloth activation (non-fatal if absent).
    auto bindInt32Enum=[](void* klass,const char* name) noexcept -> void* {
      try {
        auto f=FullResourceReload::Field(klass,name,nullptr);
        auto t=f?il2cpp_field_get_type(f):nullptr;
        uint32_t align=0;
        if(t&&il2cpp_type_get_type(t)==0x11&&
           il2cpp_class_value_size(il2cpp_class_from_type(t),&align)==sizeof(int32_t))return f;
      }catch(...){}
      return nullptr;
    };
    try { next.initProperties=Exact(cloth,"InitAnimationProperty",{},"System.Void",false); } catch(...){}
    try { next.setParameterChange=Exact(cloth,"SetParameterChange",{},"System.Void",false); } catch(...){}
    try { next.buildAndRun=Exact(cloth,"BuildAndRun",{},"System.Boolean",false); } catch(...){}
    try { next.disableAutoBuild=Exact(cloth,"DisableAutoBuild",{},"System.Void",false); } catch(...){}
    try { next.setSkipWriting=Exact(cloth,"SetSkipWriting",{"System.Boolean"},"System.Void",false); } catch(...){}
    try { next.isCamCulled=Exact(process,"IsCameraCullingInvisible",{},"System.Boolean",false); } catch(...){}
    try { next.isLodCulled=Exact(process,"IsLodCulled",{},"System.Boolean",false); } catch(...){}
    try { next.isDistCulled=Exact(process,"IsDistanceCullingInvisible",{},"System.Boolean",false); } catch(...){}
    try { next.isSkipWriting=Exact(process,"IsSkipWriting",{},"System.Boolean",false); } catch(...){}
    try { next.isProcessEnable=Exact(process,"get_IsEnable",{},"System.Boolean",false); } catch(...){}
    try { next.getTeamId=Exact(process,"get_TeamId",{},"System.Int32",false); } catch(...){}
    try { next.startUse=Exact(process,"StartUse",{},"System.Void",false); } catch(...){}
    try { next.endUse=Exact(process,"EndUse",{},"System.Void",false); } catch(...){}
    try {
      void* it=nullptr;
      while(auto m=il2cpp_class_get_methods(process,&it)){
        const char* mn=il2cpp_method_get_name(m);
        if(mn&&!std::strcmp(mn,"GetClothUpdateMode")&&il2cpp_method_get_param_count(m)==0){next.getUpdateMode=m;break;}
      }
    } catch(...){}
    try {
      auto magica=FindClass("BeyondDynamicBone","MagicaManager",assemblies,count);
      auto teamMgr=FindClass("BeyondDynamicBone","TeamManager",assemblies,count);
      if(magica&&teamMgr){
        next.teamManager=Exact(magica,"get_Team",{},"BeyondDynamicBone.TeamManager",true);
        next.teamSetEnable=Exact(teamMgr,"SetEnable",{"System.Int32","System.Boolean"},"System.Void",false);
        next.containsTeamData=Exact(teamMgr,"ContainsTeamData",{"System.Int32"},"System.Boolean",false);
        void* it=nullptr;
        while(auto m=il2cpp_class_get_methods(teamMgr,&it)){
          const char* mn=il2cpp_method_get_name(m);
          if(mn&&!std::strcmp(mn,"GetTeamDataRef")&&il2cpp_method_get_param_count(m)==1){next.getTeamDataRef=m;break;}
        }
        auto readFlagMask=[&](const char* name) noexcept -> uint64_t {
          try {
            auto f=FullResourceReload::Field(teamMgr,name,nullptr,true);
            if(!f||!il2cpp_field_static_get_value)return 0;
            auto ft=il2cpp_field_get_type(f);
            auto fc=ft?il2cpp_class_from_type(ft):nullptr;
            uint32_t align=0;
            const size_t sz=fc?il2cpp_class_value_size(fc,&align):0;
            if(sz==1){uint8_t b=0;il2cpp_field_static_get_value(f,&b);return b<64?(1ULL<<b):0;}
            if(sz==4){int32_t b=0;il2cpp_field_static_get_value(f,&b);return (b>=0&&b<64)?(1ULL<<b):0;}
            if(sz==8){uint64_t v=0;il2cpp_field_static_get_value(f,&v);return v<64?(1ULL<<v):v;}
          }catch(...){}
          return 0;
        };
        next.tdCullMask=readFlagMask("Flag_CameraCullingInvisible")|
                        readFlagMask("Flag_SkipWriting")|
                        readFlagMask("Flag_DistanceCullingInvisible")|
                        readFlagMask("Flag_Lod_LodOut")|
                        readFlagMask("Flag_Lod_Culled");
        void* tdClass=nullptr;
        if(il2cpp_class_get_nested_types){
          void* nit=nullptr;
          while(auto nested=il2cpp_class_get_nested_types(teamMgr,&nit)){
            const char* nn=il2cpp_class_get_name(nested);
            if(nn&&!std::strcmp(nn,"TeamData")){tdClass=nested;break;}
          }
        }
        if(!tdClass&&next.getTeamDataRef&&il2cpp_method_get_return_type){
          if(auto rt=il2cpp_method_get_return_type(next.getTeamDataRef))
            tdClass=il2cpp_class_from_type(rt);
        }
        if(!tdClass)tdClass=FindClass("BeyondDynamicBone","TeamData",assemblies,count);
        if(tdClass){
          uint32_t align=0;
          const size_t tdSize=il2cpp_class_value_size(tdClass,&align);
          constexpr size_t hdr=2*sizeof(void*);
          auto tdOff=[&](const char* name,size_t elemSize,size_t& out) noexcept -> bool {
            try {
              auto f=FullResourceReload::Field(tdClass,name,nullptr);
              const size_t raw=il2cpp_field_get_offset(f);
              if(raw>=hdr&&(raw-hdr)+elemSize<=tdSize){out=raw-hdr;return true;}
            }catch(...){}
            return false;
          };
          if(tdOff("flag",sizeof(uint64_t),next.tdFlagOff)&&
             tdOff("clothSimulateWeight",sizeof(float),next.tdSimOff)&&
             tdOff("clothLodFadeWeight",sizeof(float),next.tdFadeOff)&&
             tdOff("blendWeight",sizeof(float),next.tdBlendOff)&&
             next.containsTeamData&&next.getTeamDataRef){
            next.teamDataReady=true;
            next.hasTdResetSim=tdOff("resetSimulationToAnimationPose",sizeof(int32_t),next.tdResetSimOff);
            try {
              auto pcField=FullResourceReload::Field(tdClass,"proxyTransformChunk",nullptr);
              const size_t pcRaw=il2cpp_field_get_offset(pcField);
              auto pcClass=il2cpp_class_from_type(il2cpp_field_get_type(pcField));
              if(pcClass&&pcRaw>=hdr){
                const size_t pcBase=pcRaw-hdr;
                auto startF=FullResourceReload::Field(pcClass,"startIndex","System.Int32");
                auto lenF=FullResourceReload::Field(pcClass,"dataLength","System.Int32");
                const size_t sRaw=il2cpp_field_get_offset(startF);
                const size_t lRaw=il2cpp_field_get_offset(lenF);
                if(sRaw>=hdr&&lRaw>=hdr&&
                   pcBase+(sRaw-hdr)+sizeof(int32_t)<=tdSize&&
                   pcBase+(lRaw-hdr)+sizeof(int32_t)<=tdSize){
                  next.tdProxyStartOff=pcBase+(sRaw-hdr);
                  next.tdProxyLenOff=pcBase+(lRaw-hdr);
                  next.hasTdProxyChunk=true;
                }
              }
            }catch(...){}
          }
          Log("[GAME-ANIMATION-CLOTH-TEAMDATA] ready=%d size=%zu flagOff=0x%zx simOff=0x%zx fadeOff=0x%zx blendOff=0x%zx resetOff=0x%zx proxyChunk=(%d,0x%zx,0x%zx) cullMask=0x%llx",
              int(next.teamDataReady),tdSize,next.tdFlagOff,next.tdSimOff,next.tdFadeOff,next.tdBlendOff,
              next.hasTdResetSim?next.tdResetSimOff:size_t(0),
              int(next.hasTdProxyChunk),next.tdProxyStartOff,next.tdProxyLenOff,
              static_cast<unsigned long long>(next.tdCullMask));
        }
      }
    } catch(...){}
    try {
      if(auto behaviour=FindClass("UnityEngine","Behaviour",assemblies,count)){
        next.behaviourActive=Exact(behaviour,"get_isActiveAndEnabled",{},"System.Boolean",false);
        next.setBehaviourEnabled=Exact(behaviour,"set_enabled",{"System.Boolean"},"System.Void",false);
      }
    } catch(...){}
    next.updateMode=bindInt32Enum(data,"updateMode");
    if(next.updateMode){
      try {
        auto mt=il2cpp_field_get_type(next.updateMode);
        auto mc=mt?il2cpp_class_from_type(mt):nullptr;
        if(mc){
          auto ev=FullResourceReload::Enum(mc,"Unscaled");
          if(ev.width==4)next.modeUnscaled=int32_t(ev.bits);
        }
      }catch(...){}
    }
    try { next.dataSimulate=FullResourceReload::Field(data,"clothSimulateWeight","System.Single"); } catch(...){}
    try { next.dataBlend=FullResourceReload::Field(data,"blendWeight","System.Single"); } catch(...){}
    try { next.resetWhenWeightLow=FullResourceReload::Field(data,"resetSimulationToAnimationPoseWhenWeightLow","System.Boolean"); } catch(...){}
    try { next.lodProp=FullResourceReload::Field(cloth,"clothAnimatorLODThresholdProperty","System.Int32"); } catch(...){}
    try { next.abilityLodProp=FullResourceReload::Field(cloth,"clothAnimatorAbilityLODThresholdProperty","System.Int32"); } catch(...){}
    try { next.dataLod=FullResourceReload::Field(data,"clothAnimatorLODThreshold","System.Int32"); } catch(...){}
    try { next.dataAbilityLod=FullResourceReload::Field(data,"clothAnimatorAbilityLODThreshold","System.Int32"); } catch(...){}
    try {
      auto cullField=FullResourceReload::Field(data,"cullingSettings",nullptr);
      auto cullType=cullField?il2cpp_field_get_type(cullField):nullptr;
      if(cullType&&il2cpp_type_get_type(cullType)==0x12){
        auto cullClass=il2cpp_class_from_type(cullType);
        next.cullingSettings=cullField;
        next.cameraCullingMode=bindInt32Enum(cullClass,"cameraCullingMode");
        next.cameraCullingMethod=bindInt32Enum(cullClass,"cameraCullingMethod");
        try {
          auto dlField=FullResourceReload::Field(cullClass,"distanceCullingLength",nullptr);
          auto dlType=dlField?il2cpp_field_get_type(dlField):nullptr;
          if(dlType&&il2cpp_type_get_type(dlType)==0x12){
            auto dlClass=il2cpp_class_from_type(dlType);
            next.distanceCullingLength=dlField;
            try { next.distanceCullingUse=FullResourceReload::Field(dlClass,"use","System.Boolean"); } catch(...){}
            try { next.distanceCullingValue=FullResourceReload::Field(dlClass,"value","System.Single"); } catch(...){}
          }else if(dlField){
            try { next.distanceCullingLength=FullResourceReload::Field(cullClass,"distanceCullingLength","System.Single"); } catch(...){}
          }
        } catch(...){}
        try { next.useDistanceCulling=FullResourceReload::Field(cullClass,"useDistanceCulling","System.Boolean"); } catch(...){}
      }
    }catch(...){}
    api=std::move(next);
  } catch(const std::exception& error) {
    Log("[GAME-ANIMATION-CLOTH-GAP] bind=%s",error.what());
  }
}

#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED
struct Weights {float simulate,blend;};
struct StageOverride {
  Weights weights{1.f,1.f};
  int32_t lodThreshold=0;
  int32_t abilityLodThreshold=0;
  uint8_t resetWhenWeightLow=0;
  bool hasLod=false;
  bool hasAbilityLod=false;
  bool hasResetLow=false;
  bool lockedWeight=false;
  bool runningSynced=false;
  bool buildRetried=false;
  bool rebuiltForNormal=false;
  int notRunningFrames=0;
  int verifyCountdown=0;
  int propCheckCountdown=0;
  Ref cachedProcess;
  int32_t cachedTeamId=-1;
};
struct Chain {
  Ref component;
  std::vector<Ref> roots,ignored;
  std::optional<Weights> restore;
  bool eligible=false;
  bool authored=false;
  bool affected=false;
  bool isGlobalCloth=false;
  Backend backend=Backend::Beyond;
  std::vector<Ref> moving;
  std::optional<StageOverride> stageOverride;
};
#endif

std::vector<Ref> ReadTransforms(void* data,void* field,void* sizeField,void* arrayField,bool keepSlots=false) {
  void* list=nullptr;
  il2cpp_field_get_value(data,field,&list);
  if(!list)return {};
  auto listRef=Ref::Make(list,false);
  void* array=nullptr;
  int count=0;
  il2cpp_field_get_value(listRef.Get(),sizeField,&count);
  il2cpp_field_get_value(listRef.Get(),arrayField,&array);
  Require(count>=0,"cloth Transform list size differs");
  if(!count)return {};
  auto arrayRef=Ref::Make(array,false);
  const auto slots=FullResourceReload::ReferenceArray(arrayRef.Get());
  Require(size_t(count)<=slots.size(),"cloth Transform list exceeds its backing array");
  std::vector<Ref> result;
  result.reserve(size_t(count));
  for(int i=0;i<count;++i){
    auto slot=slots[size_t(i)];
    if(RuntimeShapes::Alive(slot))result.push_back(Ref::Make(slot,true));
    else if(keepSlots)result.emplace_back();
  }
  return result;
}

std::vector<int> ReadMagicaIndices(void* data,void* field) {
  void* array=nullptr;
  il2cpp_field_get_value(data,field,&array);
  auto ref=Ref::Make(array,false);
  int used=0;
  if(ref.Get()&&magicaApi.indexArray){
    il2cpp_field_get_value(ref.Get(),magicaApi.indexSize,&used);
    il2cpp_field_get_value(ref.Get(),magicaApi.indexArray,&array);
  }
  auto storage=Ref::Make(array,false);
  size_t count=0;
  Require(ArrayLength(storage.Get(),&count),"Magica cloth topology array unavailable");
  if(magicaApi.indexArray){
    Require(used>=0&&size_t(used)<=count,"Magica cloth topology list size differs");
    count=size_t(used);
  }
  std::vector<int> values(count);
  Require(!count||CopyRaw((char*)storage.Get()+32,values.data(),count*sizeof(int)),"Magica cloth topology array unreadable");
  return values;
}

bool Descendant(void* target,void* ancestor) {
  if(!target||!ancestor||target==ancestor)return false;
  if(RuntimeBones::methods.getParentIcall){
    void* cur=RuntimeBones::methods.getParentIcall(target);
    for(int depth=0;cur&&depth<64;++depth){
      if(cur==ancestor)return true;
      cur=RuntimeBones::methods.getParentIcall(cur);
    }
    return false;
  }
  void* args[]={ancestor};
  return Scalar<unsigned char>(FullResourceReload::api.isChild,target,args)!=0;
}

#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED
bool IsGlobalClothComponent(void* component) noexcept;
using FindAnimator = std::function<bool(void*)>;
std::vector<Chain> Collect(void* owner,void* ownerTransform,const FindAnimator& findAnimator,bool nativeMagica=false) {
#else
std::vector<Chain> Collect(void* owner,void* ownerTransform,const FindAnimator& findAnimator,bool nativeMagica) {
#endif
  std::vector<Chain> result;
  unsigned char includeInactive=1;
  const auto owned=[&](const Ref& ref) {
    auto bone=ref.Get();
    return bone&&(bone==ownerTransform||Descendant(bone,ownerTransform))&&findAnimator(bone);
  };
  if(auto type=api.type.Get()){
    void* args[]={type,&includeInactive};
    auto components=Ref::Make(Call(FullResourceReload::api.components,owner,args),false);
    for(auto component:FullResourceReload::ReferenceArray(components.Get())) {
      if(!RuntimeShapes::Alive(component))continue;
      auto data=Ref::Make(Call(api.data,component),false);
      if(!data.Get())continue;
      auto roots=ReadTransforms(data.Get(),api.roots,api.listSize,api.listArray);
      if(roots.empty()||!std::all_of(roots.begin(),roots.end(),owned))continue;
      auto ignored=ReadTransforms(data.Get(),api.ignored,api.listSize,api.listArray);
      Chain chain;
      chain.component=Ref::Make(component,true);
      chain.roots=std::move(roots);
      chain.ignored=std::move(ignored);
      chain.authored=PhysicsRuntime::IsAuthoredGroup(component);
      chain.isGlobalCloth=IsGlobalClothComponent(component);
      result.push_back(std::move(chain));
    }
  }
  if(nativeMagica)for(const auto& entry:magicaApi.boneTypes){
    void* args[]={entry.type.Get(),&includeInactive};
    auto components=Ref::Make(Call(FullResourceReload::api.components,owner,args),false);
    for(auto component:FullResourceReload::ReferenceArray(components.Get()))try{
      if(!RuntimeShapes::Alive(component))continue;
      auto data=Ref::Make(Call(magicaApi.clothData,component),false);
      if(!RuntimeShapes::Alive(data.Get()))continue;
      auto bones=ReadTransforms(component,entry.transforms,magicaApi.listSize,magicaApi.listArray,true);
      const auto vertices=ReadMagicaIndices(data.Get(),magicaApi.vertices);
      const auto selection=ReadMagicaIndices(data.Get(),magicaApi.selection);
      Require(vertices.size()==selection.size(),"Magica cloth vertex and selection counts differ");
      Chain chain;chain.component=Ref::Make(component,true);chain.backend=Backend::Magica;
      bool matches=true;
      for(size_t i=0;i<vertices.size();++i){
        if(selection[i]!=1&&selection[i]!=2)continue;
        const auto vertex=vertices[i];
        if(vertex<0||size_t(vertex)>=bones.size()||!owned(bones[vertex])){matches=false;break;}
        (selection[i]==1?chain.moving:chain.roots).push_back(Ref::Make(bones[vertex].Get(),true));
      }
      if(matches&&!chain.moving.empty())result.push_back(std::move(chain));
    }catch(const std::exception& error){
      static unsigned reports=0;
      if(reports<4){++reports;Log("[GAME-ANIMATION-CLOTH-GAP] Magica topology=%s",error.what());}
    }
  }
  return result;
}

bool MayMove(const Chain& chain,void* bone) {
  if(chain.backend==Backend::Magica)
    return std::any_of(chain.moving.begin(),chain.moving.end(),[&](const Ref& ref){return ref.Get()==bone;});
  const auto root=std::any_of(chain.roots.begin(),chain.roots.end(),[&](const Ref& value){return value.Get()==bone;});
  if(root)return false;
  for(const auto& ignored:chain.ignored)
    if(ignored.Get()==bone||Descendant(bone,ignored.Get()))return false;
  return std::any_of(chain.roots.begin(),chain.roots.end(),[&](const Ref& value){return Descendant(bone,value.Get());});
}

inline bool DisableDistanceCulling(void* culling) noexcept {
  if(!culling)return false;
  bool changed=false;
  try {
    if(api.useDistanceCulling){
      uint8_t useDist=0;
      il2cpp_field_get_value(culling,api.useDistanceCulling,&useDist);
      if(useDist!=0){
        uint8_t off=0;
        il2cpp_field_set_value(culling,api.useDistanceCulling,&off);
        changed=true;
      }
    }
    if(api.distanceCullingLength){
      if(api.distanceCullingUse||api.distanceCullingValue){
        void* slider=nullptr;
        il2cpp_field_get_value(culling,api.distanceCullingLength,&slider);
        if(slider){
          if(api.distanceCullingUse){
            uint8_t u=0;
            il2cpp_field_get_value(slider,api.distanceCullingUse,&u);
            if(u!=0){
              uint8_t off=0;
              il2cpp_field_set_value(slider,api.distanceCullingUse,&off);
              changed=true;
            }
          }
        }
      }else{
        float dl=0.f;
        il2cpp_field_get_value(culling,api.distanceCullingLength,&dl);
        if(dl>0.f){
          float zero=0.f;
          il2cpp_field_set_value(culling,api.distanceCullingLength,&zero);
          changed=true;
        }
      }
    }
  }catch(...){}
  return changed;
}

#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED
bool IsClothRoot(const Chain& chain,void* bone,bool includeMagica=false) {
#else
bool IsClothRoot(const Chain& chain,void* bone,bool includeMagica) {
#endif
  if(!includeMagica&&chain.backend!=Backend::Beyond)return false;
  for(const auto& ignored:chain.ignored)
    if(ignored.Get()==bone||Descendant(bone,ignored.Get()))return false;
  return std::any_of(chain.roots.begin(),chain.roots.end(),[&](const Ref& value){return value.Get()==bone;});
}

bool ReadsPose(const Chain& chain,void* bone) {
  if(chain.backend==Backend::Magica&&std::any_of(chain.moving.begin(),chain.moving.end(),
      [&](const Ref& moving){return Descendant(moving.Get(),bone);}))return true;
  return MayMove(chain,bone)||std::any_of(chain.roots.begin(),chain.roots.end(),[&](const Ref& root){
    return root.Get()==bone||Descendant(root.Get(),bone);
  });
}

Weights Read(void* component,Backend backend=Backend::Beyond) {
  Weights weights{};
  il2cpp_field_get_value(component,backend==Backend::Magica?magicaApi.simulate:api.simulate,&weights.simulate);
  il2cpp_field_get_value(component,backend==Backend::Magica?magicaApi.blend:api.blend,&weights.blend);
  return weights;
}

void Write(void* component,Weights weights,Backend backend=Backend::Beyond) {
  il2cpp_field_set_value(component,backend==Backend::Magica?magicaApi.simulate:api.simulate,&weights.simulate);
  il2cpp_field_set_value(component,backend==Backend::Magica?magicaApi.blend:api.blend,&weights.blend);
  if(backend==Backend::Beyond){
    // Dirty cached shadow fields so OnDidApplyAnimationProperties commits to SerializeData & SetParameterChange.
    PhysicsRuntime::ForceDirtyShadowProperties(component);
    if(PhysicsRuntime::originalApplyAnimProps){
      PhysicsRuntime::CallOriginalApplyAnimProps(component);
      return;
    }
  }
  // The native property handler commits both values and dirties the solver's
  // parameters through the same path used by animated cloth properties.
  Call(backend==Backend::Magica?magicaApi.apply:api.apply,component);
}

#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED
void Restore(const Ref& reference,Weights previous,Backend backend=Backend::Beyond) {
#else
void Restore(const Ref& reference,Weights previous,Backend backend) {
#endif
  auto component=reference.Get();
  if(!RuntimeShapes::Alive(component))return;
  const auto current=Read(component,backend);
  const Weights next{current.simulate==1.f?previous.simulate:current.simulate,
                     current.blend==1.f?previous.blend:current.blend};
  if(next.simulate!=current.simulate||next.blend!=current.blend)Write(component,next,backend);
}

void Restore(Chain& chain) {
  if(auto previous=std::exchange(chain.restore,std::nullopt))Restore(chain.component,*previous,chain.backend);
}

bool Running(const Chain& chain) {
  auto component=chain.component.Get();
  if(!RuntimeShapes::Alive(component))return false;
  if(chain.backend==Backend::Magica)return Scalar<unsigned char>(magicaApi.teamActive,component)!=0;
  auto process=Ref::Make(Call(api.process,component),false);
  return process.Get()&&Scalar<unsigned char>(api.running,process.Get());
}

void Update(Chain& chain) {
  if(!chain.eligible||!Running(chain)){Restore(chain);return;}
  auto component=chain.component.Get();
  const auto current=Read(component,chain.backend);
  if(!std::isfinite(current.simulate)||!std::isfinite(current.blend))return;
  if(current.simulate==1.f&&current.blend==1.f)return;
  auto previous=chain.restore.value_or(current);
  if(current.simulate!=1.f)previous.simulate=current.simulate;
  if(current.blend!=1.f)previous.blend=current.blend;
  chain.restore=previous;
  Write(component,{1.f,1.f},chain.backend);
}

#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED
struct ChainDiag {
  bool running=false;
  bool processEnabled=true;
  bool behaviourEnabled=true;
  bool camCulled=false;
  bool lodCulled=false;
  bool distCulled=false;
  bool skipWrite=false;
  bool hasTeamData=false;
  int32_t updateMode=-1;
  float simulate=1.f;
  float blend=1.f;
  float tdSimulate=-1.f;
  float tdLodFade=-1.f;
  float tdBlend=-1.f;
  uint64_t tdFlag=0;
};
#endif

inline void* CachedTeamManagerForFrame() noexcept {
  static int cachedFrame=-1;
  static void* cachedTm=nullptr;
  const int curFrame=RuntimeShapes::lastFrame;
  if(cachedFrame==curFrame&&cachedTm)return cachedTm;
  cachedFrame=curFrame;
  cachedTm=nullptr;
  if(!api.teamManager)return nullptr;
  try { cachedTm=Call(api.teamManager,nullptr); } catch(...) { cachedTm=nullptr; }
  return cachedTm;
}

inline void* GetTeamDataPtrById(int32_t tid) noexcept {
  if(tid<=0||!api.teamDataReady||!api.teamManager||!api.containsTeamData||!api.getTeamDataRef)
    return nullptr;
  try {
    auto tm=CachedTeamManagerForFrame();
    if(!tm)return nullptr;
    auto containsFn=reinterpret_cast<unsigned char(*)(void*,int32_t,void*)>(((MInfo*)api.containsTeamData)->mp);
    if(containsFn){
      if(!containsFn(tm,tid,api.containsTeamData))return nullptr;
    }else{
      void* cArgs[]={&tid};
      if(!Scalar<unsigned char>(api.containsTeamData,tm,cArgs))return nullptr;
    }
    auto fn=reinterpret_cast<void*(*)(void*,int32_t,void*)>(((MInfo*)api.getTeamDataRef)->mp);
    return fn?fn(tm,tid,api.getTeamDataRef):nullptr;
  }catch(...){return nullptr;}
}

inline void* GetTeamDataPtr(void* process) noexcept {
  if(!process||!api.teamDataReady||!api.getTeamId||!api.teamManager||!api.containsTeamData||!api.getTeamDataRef)
    return nullptr;
  try {
    int32_t tid=Scalar<int32_t>(api.getTeamId,process);
    return GetTeamDataPtrById(tid);
  }catch(...){return nullptr;}
}

inline bool SyncTeamDataPtr(unsigned char* td,float wantSim,float wantBlend,bool* driftedOut=nullptr) noexcept {
  if(!td)return false;
  uint64_t flag=0;
  float curSim=0.f,curFade=0.f,curBlend=0.f;
  std::memcpy(&flag,td+api.tdFlagOff,sizeof(flag));
  std::memcpy(&curSim,td+api.tdSimOff,sizeof(curSim));
  std::memcpy(&curFade,td+api.tdFadeOff,sizeof(curFade));
  std::memcpy(&curBlend,td+api.tdBlendOff,sizeof(curBlend));
  bool drifted=false;
  if(api.tdCullMask&&(flag&api.tdCullMask)!=0){
    flag&=~api.tdCullMask;
    std::memcpy(td+api.tdFlagOff,&flag,sizeof(flag));
    drifted=true;
  }
  if(!std::isfinite(curFade)||curFade<0.999f){
    float one=1.f;
    std::memcpy(td+api.tdFadeOff,&one,sizeof(one));
    drifted=true;
  }
  if(!std::isfinite(curSim)||curSim<wantSim-0.001f){
    std::memcpy(td+api.tdSimOff,&wantSim,sizeof(wantSim));
    drifted=true;
  }
  if(!std::isfinite(curBlend)||curBlend<wantBlend-0.01f){
    std::memcpy(td+api.tdBlendOff,&wantBlend,sizeof(wantBlend));
    drifted=true;
  }
  if(api.hasTdResetSim){
    int32_t resetVal=0;
    std::memcpy(&resetVal,td+api.tdResetSimOff,sizeof(resetVal));
    if(resetVal!=0){
      resetVal=0;
      std::memcpy(td+api.tdResetSimOff,&resetVal,sizeof(resetVal));
      drifted=true;
    }
  }
  if(driftedOut)*driftedOut=drifted;
  return true;
}

// Team indices are recycled. Retain weak identities for the deferred write,
// and validate both links again after the solver dependency has completed.
struct PendingTeamDataSync {
  void* key;  // Compared only. Dereference the weak handles at commit.
  Ref component,process;
  int32_t teamId;
  float simulate=1.f;
  float blend=1.f;
};
inline std::vector<PendingTeamDataSync> pendingTeamDataSyncs;

// These three zero-argument getters have exact signatures checked in Bind.
// Avoid boxing IDs and booleans on every active chain, as in GetTeamDataPtrById.
template<class T>
inline T ClothGetter(void* method,void* owner) {
  auto fn=reinterpret_cast<T(*)(void*,void*)>(static_cast<MInfo*>(method)->mp);
  if(fn)return fn(owner,method);
  if constexpr(std::is_same_v<T,void*>)return Call(method,owner);
  else return Scalar<T>(method,owner);
}

inline int32_t LiveTeam(void* component,void*& process) noexcept {
  try{
    if(!api.process||!api.running||!api.getTeamId||!RuntimeShapes::Alive(component))return -1;
    process=ClothGetter<void*>(api.process,component);
    if(!process||!ClothGetter<unsigned char>(api.running,process))return -1;
    return ClothGetter<int32_t>(api.getTeamId,process);
  }catch(...){return -1;}
}

inline void CancelTeamDataSync(void* component) noexcept {
  auto& queue=pendingTeamDataSyncs;
  queue.erase(std::remove_if(queue.begin(),queue.end(),[&](const auto& item){
    return component ? item.key==component : !item.component.Get();
  }),queue.end());
}

inline void FlushPendingTeamDataSyncs() noexcept {
  if(pendingTeamDataSyncs.empty())return;
  for(const auto& item:pendingTeamDataSyncs){
    void* process=nullptr;
    if(LiveTeam(item.component.Get(),process)!=item.teamId||process!=item.process.Get())continue;
    if(auto td=static_cast<unsigned char*>(GetTeamDataPtrById(item.teamId)))
      SyncTeamDataPtr(td,item.simulate,item.blend,nullptr);
  }
  pendingTeamDataSyncs.clear();
}

inline bool QueueTeamDataSync(const Ref& owner,float blend,StageOverride* ov=nullptr,float simulate=1.f) {
  auto component=owner.Get();
  void* process=nullptr;
  const auto id=LiveTeam(component,process);
  if(id<=0)return false;
  Ref weak;
  if(ov){
    if(ov->cachedProcess.Get()!=process)ov->cachedProcess=Ref::Make(process,true);
    ov->cachedTeamId=id;
    weak=ov->cachedProcess;
  }else weak=Ref::Make(process,true);
  PendingTeamDataSync next{component,owner,weak,id,simulate,blend};
  for(auto& item:pendingTeamDataSyncs){
    if(item.key==component){item=std::move(next);return true;}
  }
  pendingTeamDataSyncs.push_back(std::move(next));
  return true;
}

inline bool SyncTeamDataDirect(void* process,float wantSim,float wantBlend,bool* driftedOut=nullptr) noexcept {
  return SyncTeamDataPtr(static_cast<unsigned char*>(GetTeamDataPtr(process)),wantSim,wantBlend,driftedOut);
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
ChainDiag InspectChain(const Chain& chain) noexcept {
  ChainDiag d;
  auto comp=chain.component.Get();
  if(!RuntimeShapes::Alive(comp))return d;
  try {
    const auto w=Read(comp,chain.backend);
    d.simulate=w.simulate;
    d.blend=w.blend;
    d.running=Running(chain);
    if(api.behaviourActive)d.behaviourEnabled=Scalar<unsigned char>(api.behaviourActive,comp)!=0;
    if(chain.backend==Backend::Beyond){
      auto process=Ref::Make(Call(api.process,comp),false);
      if(process.Get()){
        if(api.isProcessEnable)d.processEnabled=Scalar<unsigned char>(api.isProcessEnable,process.Get())!=0;
        if(api.isCamCulled)d.camCulled=Scalar<unsigned char>(api.isCamCulled,process.Get())!=0;
        if(api.isLodCulled)d.lodCulled=Scalar<unsigned char>(api.isLodCulled,process.Get())!=0;
        if(api.isDistCulled)d.distCulled=Scalar<unsigned char>(api.isDistCulled,process.Get())!=0;
        if(api.isSkipWriting)d.skipWrite=Scalar<unsigned char>(api.isSkipWriting,process.Get())!=0;
        if(api.getUpdateMode)d.updateMode=Scalar<int32_t>(api.getUpdateMode,process.Get());
        if(auto td=static_cast<unsigned char*>(GetTeamDataPtr(process.Get()))){
          d.hasTeamData=true;
          std::memcpy(&d.tdFlag,td+api.tdFlagOff,sizeof(d.tdFlag));
          std::memcpy(&d.tdSimulate,td+api.tdSimOff,sizeof(d.tdSimulate));
          std::memcpy(&d.tdLodFade,td+api.tdFadeOff,sizeof(d.tdLodFade));
          std::memcpy(&d.tdBlend,td+api.tdBlendOff,sizeof(d.tdBlend));
        }
      }
    }
  }catch(...){}
  return d;
}

inline void SetSkipWriting(void* comp,bool skip) noexcept {
  if(!api.setSkipWriting||!RuntimeShapes::Alive(comp))return;
  try {
    unsigned char v=skip?1:0;
    void* args[]={&v};
    Call(api.setSkipWriting,comp,args);
  }catch(...){}
}

#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED
struct StandInConfigResult {
  size_t total=0;
  size_t vanilla=0;
  size_t modeChanged=0;
  size_t cullChanged=0;
  size_t lodChanged=0;
  size_t rebuilt=0;
  size_t runningAlready=0;
};
#endif

// Configures or rebuilds a stand-in / preview BeyondBoneCloth component with targetUpdateMode.
// When the ClothProcess is already running (Flag_Build 0x20 set), BeyondBoneCloth.BuildAndRun()
// always returns false; patching SerializeData and calling SetParameterChange() natively instructs
// TeamManager.AlwaysTeamUpdate to commit TeamData.originalUpdateMode and TeamData.updateMode
// in-place without disabling or tearing down the running team.
inline bool RebuildStandInClothComponent(void* component,bool authored,StandInConfigResult* stats=nullptr,
                                         int32_t targetUpdateMode=0) noexcept {
  if(!RuntimeShapes::Alive(component))return false;
  constexpr int32_t kStandInLodThreshold=999;
  try {
    bool alreadyRunning=false;
    if(api.process&&api.running){
      try {
        auto proc=Ref::Make(Call(api.process,component),false);
        alreadyRunning=proc.Get()&&Scalar<unsigned char>(api.running,proc.Get())!=0;
      }catch(...){}
    }

    // 1. Only disable/EndUse when the ClothProcess is not running yet (initial build path).
    if(!alreadyRunning){
      if(api.setBehaviourEnabled){
        unsigned char off=0;
        void* offArgs[]={&off};
        try{Call(api.setBehaviourEnabled,component,offArgs);}catch(...){}
      }
      if(api.endUse){
        try{
          auto proc=Ref::Make(Call(api.process,component),false);
          if(proc.Get())Call(api.endUse,proc.Get());
        }catch(...){}
      }
    }

    // 2. Patch SerializeData with targetUpdateMode, culling=Off, LOD=999, and safe weights.
    float targetBlend=1.f;
    auto data=Ref::Make(Call(api.data,component),false);
    if(data.Get()){
      if(api.updateMode){
        int32_t mode=0;
        il2cpp_field_get_value(data.Get(),api.updateMode,&mode);
        if(mode!=targetUpdateMode){
          int32_t desiredMode=targetUpdateMode;
          il2cpp_field_set_value(data.Get(),api.updateMode,&desiredMode);
          if(stats)++stats->modeChanged;
        }
      }
      if(api.cullingSettings){
        void* culling=nullptr;
        il2cpp_field_get_value(data.Get(),api.cullingSettings,&culling);
        if(culling){
          if(api.cameraCullingMode){
            int32_t cullMode=0;
            il2cpp_field_get_value(culling,api.cameraCullingMode,&cullMode);
            if(cullMode!=0){
              int32_t off=0;
              il2cpp_field_set_value(culling,api.cameraCullingMode,&off);
              if(stats)++stats->cullChanged;
            }
          }
          // ClothProcess.UpdateCullingAnimatorAndRenderers only binds interlockingAnimator (+0x3c8)
          // when cameraCullingMode==30 || cameraCullingMethod==0 (AutomaticRenderer) || updateMode==10!
          // Setting cameraCullingMethod=0 guarantees interlockingAnimator is non-null under updateMode=Normal(0),
          // preventing CameraCullingPostProcess from raising Flag_Lod_LodOut and fading clothLodFadeWeight to 0.
          if(api.cameraCullingMethod){
            int32_t method=0;
            il2cpp_field_get_value(culling,api.cameraCullingMethod,&method);
            if(method!=0){
              int32_t autoRenderer=0;
              il2cpp_field_set_value(culling,api.cameraCullingMethod,&autoRenderer);
              if(stats)++stats->cullChanged;
            }
          }
          if(DisableDistanceCulling(culling)&&stats)++stats->cullChanged;
        }
      }
      if(api.dataLod){
        int32_t lod=0;
        il2cpp_field_get_value(data.Get(),api.dataLod,&lod);
        if(lod<kStandInLodThreshold){
          int32_t hi=kStandInLodThreshold;
          il2cpp_field_set_value(data.Get(),api.dataLod,&hi);
          if(stats)++stats->lodChanged;
        }
      }
      if(api.dataAbilityLod){
        int32_t alod=0;
        il2cpp_field_get_value(data.Get(),api.dataAbilityLod,&alod);
        if(alod<kStandInLodThreshold){
          int32_t hi=kStandInLodThreshold;
          il2cpp_field_set_value(data.Get(),api.dataAbilityLod,&hi);
        }
      }
      if(api.resetWhenWeightLow){
        uint8_t off=0;
        il2cpp_field_set_value(data.Get(),api.resetWhenWeightLow,&off);
      }
      const float targetSim=authored?PhysicsRuntime::AuthoredSerializedWeight(component):1.f;
      if(api.dataSimulate){
        float simVal=targetSim;
        il2cpp_field_set_value(data.Get(),api.dataSimulate,&simVal);
      }
      if(api.dataBlend){
        if(authored){
          float curBlend=1.f;
          il2cpp_field_get_value(data.Get(),api.dataBlend,&curBlend);
          targetBlend=(std::isfinite(curBlend)&&curBlend>=0.f)?std::clamp(curBlend,0.f,1.f):1.f;
        }
        il2cpp_field_set_value(data.Get(),api.dataBlend,&targetBlend);
      }
    }
    if(api.lodProp){
      int32_t hi=kStandInLodThreshold;
      il2cpp_field_set_value(component,api.lodProp,&hi);
    }
    if(api.abilityLodProp){
      int32_t hi=kStandInLodThreshold;
      il2cpp_field_set_value(component,api.abilityLodProp,&hi);
    }
    bool built=false;
    if(!alreadyRunning){
      if(api.disableAutoBuild)try{Call(api.disableAutoBuild,component);}catch(...){}
      if(api.initProperties)try{Call(api.initProperties,component);}catch(...){}
      if(api.lodProp){
        int32_t hi=kStandInLodThreshold;
        il2cpp_field_set_value(component,api.lodProp,&hi);
      }
      if(api.abilityLodProp){
        int32_t hi=kStandInLodThreshold;
        il2cpp_field_set_value(component,api.abilityLodProp,&hi);
      }

      // 3. Re-enable and explicitly BuildAndRun with targetUpdateMode!
      if(api.setBehaviourEnabled){
        unsigned char on=1;
        void* onArgs[]={&on};
        try{Call(api.setBehaviourEnabled,component,onArgs);}catch(...){}
      }
      if(api.buildAndRun){
        try{built=Scalar<unsigned char>(api.buildAndRun,component)!=0;}catch(...){}
      }
    }else{
      // Already running: keep Behaviour enabled and commit updated mode/culling/LOD in-place via SetParameterChange.
      if(api.behaviourActive&&api.setBehaviourEnabled&&!Scalar<unsigned char>(api.behaviourActive,component)){
        unsigned char on=1;
        void* onArgs[]={&on};
        try{Call(api.setBehaviourEnabled,component,onArgs);}catch(...){}
      }
    }
    const float postSim=authored?PhysicsRuntime::AuthoredSerializedWeight(component):1.f;
    PhysicsRuntime::ForceSetWeightIgnorePlaying(component,postSim);
    try{Write(component,{postSim,targetBlend},Backend::Beyond);}catch(...){}
    SetSkipWriting(component,false);
    bool paramApplied=false;
    if(api.setParameterChange)try{Call(api.setParameterChange,component);paramApplied=true;}catch(...){}
    if(!built&&paramApplied){
      if(alreadyRunning){
        built=true;
      }else if(api.process&&api.running){
        try{
          auto proc=Ref::Make(Call(api.process,component),false);
          built=proc.Get()&&Scalar<unsigned char>(api.running,proc.Get())!=0;
        }catch(...){}
      }
    }
    if(api.teamDataReady)try{
      QueueTeamDataSync(Ref::Make(component,true),targetBlend,nullptr,postSim);
    }catch(...){}
    if(built&&stats)++stats->rebuilt;
    return built;
  }catch(...){
    return false;
  }
}

inline std::unordered_set<void*> globalClothComponents;

inline void RegisterGlobalClothComponent(void* component) noexcept {
  if (component) globalClothComponents.insert(component);
}

inline void UnregisterGlobalClothComponent(void* component) noexcept {
  if (component) globalClothComponents.erase(component);
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
int32_t UnscaledUpdateMode() noexcept { return api.modeUnscaled; }

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
bool IsGlobalClothComponent(void* component) noexcept {
  if (!component) return false;
  if (globalClothComponents.count(component)) return true;
  if (FullResourceReload::api.componentGo && RuntimeShapes::api.name) {
    try {
      void* go = Call(FullResourceReload::api.componentGo, component);
      if (RuntimeShapes::Alive(go)) {
        const auto nm = String(Call(RuntimeShapes::api.name, go));
        if (nm.rfind("__EFF_GlobalCloth_", 0) == 0) return true;
      }
    } catch (...) {}
  }
  return false;
}

// Keep stage-owned BeyondBoneCloth chains (both vanilla AND authored extra skeletons)
// pinned at full simulation weight and un-culled LOD continuously across Cross-Frame jobs,
// restoring original fields only when the stage stops.
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED
void ApplyStageOverride(Chain& chain,bool isSpawned,int32_t targetUpdateMode=0) {
#else
void ApplyStageOverride(Chain& chain,bool isSpawned,int32_t targetUpdateMode) {
#endif
  if(chain.backend!=Backend::Beyond){
    if(chain.eligible)Update(chain);
    return;
  }
  auto comp=chain.component.Get();
  if(!RuntimeShapes::Alive(comp)||chain.isGlobalCloth||globalClothComponents.count(comp))return;
  const bool forceSimWeight=isSpawned||chain.eligible;
  const bool forceFullBlend=(!chain.authored)&&forceSimWeight;
  const float wantSim=chain.authored?PhysicsRuntime::AuthoredSerializedWeight(comp):1.f;
  const float minWantSim=chain.authored?std::max(0.f,wantSim-0.01f):0.999f;
  constexpr int32_t kStageLodThreshold=999;

  if(!chain.stageOverride){
    StageOverride ov;
    ov.weights=Read(comp,Backend::Beyond);
    if(api.lodProp){
      il2cpp_field_get_value(comp,api.lodProp,&ov.lodThreshold);
      ov.hasLod=true;
    }
    if(api.abilityLodProp){
      il2cpp_field_get_value(comp,api.abilityLodProp,&ov.abilityLodThreshold);
      ov.hasAbilityLod=true;
    }
    auto data=Ref::Make(Call(api.data,comp),false);
    if(data.Get()&&api.resetWhenWeightLow){
      il2cpp_field_get_value(data.Get(),api.resetWhenWeightLow,&ov.resetWhenWeightLow);
      ov.hasResetLow=true;
    }
    const float initWantBlend=forceFullBlend?1.f:((std::isfinite(ov.weights.blend)&&ov.weights.blend>=0.f)?std::clamp(ov.weights.blend,0.f,1.f):1.f);
    if(forceSimWeight){
      PhysicsRuntime::LockStageWeight(comp,std::isfinite(ov.weights.simulate)?ov.weights.simulate:1.f,initWantBlend,wantSim);
      ov.lockedWeight=true;
    }
    chain.stageOverride=ov;
  }

  auto& ov=*chain.stageOverride;
  const float wantBlend=forceFullBlend?1.f:((std::isfinite(ov.weights.blend)&&ov.weights.blend>=0.f)?std::clamp(ov.weights.blend,0.f,1.f):1.f);
  const float minWantBlend=forceFullBlend?0.999f:std::min(wantBlend,0.999f)*0.95f;
  // Reuse weak handles, never the cached team index as proof of ownership.
  if(ov.runningSynced){
    const bool dueVerify=(ov.verifyCountdown<=0);
    if(!dueVerify)--ov.verifyCountdown;
    bool drifted=false;
    if(dueVerify||--ov.propCheckCountdown<=0){
      ov.propCheckCountdown=8;
      if(api.lodProp){
        int32_t cur=0;
        il2cpp_field_get_value(comp,api.lodProp,&cur);
        if(cur<kStageLodThreshold)drifted=true;
      }
      if(!drifted&&api.abilityLodProp){
        int32_t cur=0;
        il2cpp_field_get_value(comp,api.abilityLodProp,&cur);
        if(cur<kStageLodThreshold)drifted=true;
      }
      if(!drifted&&forceSimWeight){
        const auto cur=Read(comp,Backend::Beyond);
        if(!std::isfinite(cur.simulate)||cur.simulate<minWantSim||
           !std::isfinite(cur.blend)||cur.blend<minWantBlend)
          drifted=true;
      }
    }
    if(!drifted&&forceSimWeight&&api.teamDataReady&&api.getTeamId){
      if(!QueueTeamDataSync(chain.component,wantBlend,&ov,wantSim)){
        ov.runningSynced=false;
        drifted=true;
      }
    }
    if(!drifted){
      if(dueVerify){
        static uint32_t fastVerifyStagger=0;
        ov.verifyCountdown=120+int((fastVerifyStagger++*17u)%60u);
      }
      return;
    }
  }

  const bool running=Running(chain);
  if(!running){
    ov.runningSynced=false;
    ov.verifyCountdown=0;
    ov.propCheckCountdown=0;
    ov.cachedTeamId=-1;
    ov.cachedProcess={};
    ++ov.notRunningFrames;
    if(isSpawned&&!ov.rebuiltForNormal&&ov.notRunningFrames==15){
      ov.rebuiltForNormal=true;
      ov.buildRetried=true;
      const bool ok=RebuildStandInClothComponent(comp,chain.authored,nullptr,targetUpdateMode);
      Log("[STAGE-CLOTH-RETRY] component=%p authored=%d mode=%d rebuildOk=%d",comp,int(chain.authored),int(targetUpdateMode),int(ok));
    }
    return;
  }

  // If a spawned stand-in ClothProcess uses AnimatorLinkage (10) (or Normal (0) while UI Showcase requires Unscaled),
  // switch it ONCE in-place to targetUpdateMode so BeyondDynamicBone steps with real dt instead of 0!
  // Note: GetClothUpdateMode() maps AnimatorLinkage(10) to {0,1,2}, so inspect SerializeData.updateMode too.
  if(isSpawned&&!ov.rebuiltForNormal&&(api.updateMode||api.getUpdateMode)){
    try{
      int32_t rawMode=-1,effMode=-1;
      auto data=Ref::Make(Call(api.data,comp),false);
      if(data.Get()&&api.updateMode)il2cpp_field_get_value(data.Get(),api.updateMode,&rawMode);
      auto proc=Ref::Make(Call(api.process,comp),false);
      if(proc.Get()&&api.getUpdateMode)effMode=Scalar<int32_t>(api.getUpdateMode,proc.Get());
      if(rawMode>=0||effMode>=0){
        ov.rebuiltForNormal=true;
        const bool isLinkage=(rawMode==10);
        const bool modeMismatch=(targetUpdateMode!=0)&&
            ((rawMode>=0&&rawMode!=targetUpdateMode)||(effMode>=0&&effMode!=targetUpdateMode));
        if(isLinkage||modeMismatch){
          const bool ok=RebuildStandInClothComponent(comp,chain.authored,nullptr,targetUpdateMode);
          ov.runningSynced=false;
          ov.verifyCountdown=0;
          Log("[STAGE-CLOTH-REBUILD] component=%p authored=%d prevRaw=%d prevEff=%d targetMode=%d ok=%d",
              comp,int(chain.authored),int(rawMode),int(effMode),int(targetUpdateMode),int(ok));
          return;
        }
      }
    }catch(...){}
  }

  bool dirty=false;
  const bool firstRunningSync=!ov.runningSynced;
  static uint32_t verifyStagger=0;
  ov.verifyCountdown=120+int((verifyStagger++*17u)%60u);
  auto data=Ref::Make(Call(api.data,comp),false);

  if(api.lodProp){
    int32_t cur=0;
    il2cpp_field_get_value(comp,api.lodProp,&cur);
    if(cur<kStageLodThreshold){
      int32_t hi=kStageLodThreshold;
      il2cpp_field_set_value(comp,api.lodProp,&hi);
      if(data.Get()&&api.dataLod)il2cpp_field_set_value(data.Get(),api.dataLod,&hi);
      dirty=true;
    }
  }
  if(api.abilityLodProp){
    int32_t cur=0;
    il2cpp_field_get_value(comp,api.abilityLodProp,&cur);
    if(cur<kStageLodThreshold){
      int32_t hi=kStageLodThreshold;
      il2cpp_field_set_value(comp,api.abilityLodProp,&hi);
      if(data.Get()&&api.dataAbilityLod)il2cpp_field_set_value(data.Get(),api.dataAbilityLod,&hi);
      dirty=true;
    }
  }

  if(isSpawned&&data.Get()){
    if(api.updateMode){
      int32_t mode=0;
      il2cpp_field_get_value(data.Get(),api.updateMode,&mode);
      if(mode==10||(targetUpdateMode!=0&&mode!=targetUpdateMode)){
        int32_t desiredMode=targetUpdateMode;
        il2cpp_field_set_value(data.Get(),api.updateMode,&desiredMode);
        dirty=true;
      }
    }
    if(api.cullingSettings){
      void* culling=nullptr;
      il2cpp_field_get_value(data.Get(),api.cullingSettings,&culling);
      if(culling){
        if(api.cameraCullingMode){
          int32_t cm=0;
          il2cpp_field_get_value(culling,api.cameraCullingMode,&cm);
          if(cm!=0){
            int32_t off=0;
            il2cpp_field_set_value(culling,api.cameraCullingMode,&off);
            dirty=true;
          }
        }
        if(api.cameraCullingMethod){
          int32_t m=0;
          il2cpp_field_get_value(culling,api.cameraCullingMethod,&m);
          if(m!=0){
            int32_t autoRenderer=0;
            il2cpp_field_set_value(culling,api.cameraCullingMethod,&autoRenderer);
            dirty=true;
          }
        }
        if(DisableDistanceCulling(culling))dirty=true;
      }
    }
  }

  if(forceSimWeight){
    if(data.Get()&&api.resetWhenWeightLow){
      uint8_t cur=0;
      il2cpp_field_get_value(data.Get(),api.resetWhenWeightLow,&cur);
      if(cur!=0){
        uint8_t off=0;
        il2cpp_field_set_value(data.Get(),api.resetWhenWeightLow,&off);
        dirty=true;
      }
    }
    const auto cur=Read(comp,Backend::Beyond);
    if(firstRunningSync||!std::isfinite(cur.simulate)||cur.simulate<minWantSim){
      if(!PhysicsRuntime::ForceSetWeightIgnorePlaying(comp,wantSim)){
        float s=wantSim;
        il2cpp_field_set_value(comp,api.simulate,&s);
      }
      if(data.Get()&&api.dataSimulate){
        float s=wantSim;
        il2cpp_field_set_value(data.Get(),api.dataSimulate,&s);
      }
      dirty=true;
    }
    if(firstRunningSync||!std::isfinite(cur.blend)||cur.blend<wantBlend-0.01f){
      float b=wantBlend;
      il2cpp_field_set_value(comp,api.blend,&b);
      if(data.Get()&&api.dataBlend)il2cpp_field_set_value(data.Get(),api.dataBlend,&b);
      dirty=true;
    }
  }

  if(firstRunningSync||dirty){
    if(isSpawned){
      if(api.behaviourActive&&api.setBehaviourEnabled&&!Scalar<unsigned char>(api.behaviourActive,comp)){
        unsigned char on=1;
        void* enArgs[]={&on};
        try{Call(api.setBehaviourEnabled,comp,enArgs);}catch(...){}
      }
      if(api.isProcessEnable){
        auto proc=Ref::Make(Call(api.process,comp),false);
        if(proc.Get()&&!Scalar<unsigned char>(api.isProcessEnable,proc.Get())){
          if(api.startUse)try{Call(api.startUse,proc.Get());}catch(...){}
          if(api.getTeamId&&api.teamManager&&api.teamSetEnable){
            try{
              int32_t tid=Scalar<int32_t>(api.getTeamId,proc.Get());
              if(tid>0){
                if(auto tm=Call(api.teamManager,nullptr)){
                  unsigned char on=1;
                  void* tArgs[]={&tid,&on};
                  Call(api.teamSetEnable,tm,tArgs);
                }
              }
            }catch(...){}
          }
        }
      }
      SetSkipWriting(comp,false);
    }
    // Always dirty shadow fields before OnDidApplyAnimationProperties so SerializeData + SetParameterChange commit!
    PhysicsRuntime::ForceDirtyShadowProperties(comp);
    if(PhysicsRuntime::originalApplyAnimProps)PhysicsRuntime::CallOriginalApplyAnimProps(comp);
    else try{Call(api.apply,comp);}catch(...){}
    if(api.setParameterChange)try{Call(api.setParameterChange,comp);}catch(...){}
    if(forceSimWeight&&api.teamDataReady&&api.getTeamId)
      QueueTeamDataSync(chain.component,wantBlend,&ov,wantSim);
    ov.runningSynced=true;
    ov.propCheckCountdown=8;
  }
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void RestoreStageOverride(Chain& chain) noexcept {
  if(chain.backend!=Backend::Beyond){
    try{Restore(chain);}catch(...){}
    return;
  }
  auto saved=std::exchange(chain.stageOverride,std::nullopt);
  if(!saved)return;
  auto comp=chain.component.Get();
  CancelTeamDataSync(comp);
  std::optional<float> latestGameWeight;
  if(saved->lockedWeight)latestGameWeight=PhysicsRuntime::UnlockStageWeight(comp);
  if(!RuntimeShapes::Alive(comp))return;
  try {
    auto data=Ref::Make(Call(api.data,comp),false);
    if(saved->hasLod&&api.lodProp){
      int32_t v=saved->lodThreshold;
      il2cpp_field_set_value(comp,api.lodProp,&v);
      if(data.Get()&&api.dataLod)il2cpp_field_set_value(data.Get(),api.dataLod,&v);
    }
    if(saved->hasAbilityLod&&api.abilityLodProp){
      int32_t v=saved->abilityLodThreshold;
      il2cpp_field_set_value(comp,api.abilityLodProp,&v);
      if(data.Get()&&api.dataAbilityLod)il2cpp_field_set_value(data.Get(),api.dataAbilityLod,&v);
    }
    if(saved->hasResetLow&&data.Get()&&api.resetWhenWeightLow){
      uint8_t v=saved->resetWhenWeightLow;
      il2cpp_field_set_value(data.Get(),api.resetWhenWeightLow,&v);
    }
    if(saved->lockedWeight){
      float restoreSim=latestGameWeight.value_or(saved->weights.simulate);
      if(chain.authored){
        restoreSim=PhysicsRuntime::AuthoredSerializedWeight(comp);
      }
      if(std::isfinite(restoreSim)){
        if(!PhysicsRuntime::ForceSetWeightIgnorePlaying(comp,restoreSim))
          il2cpp_field_set_value(comp,api.simulate,&restoreSim);
        if(data.Get()&&api.dataSimulate)il2cpp_field_set_value(data.Get(),api.dataSimulate,&restoreSim);
      }
      if(std::isfinite(saved->weights.blend)){
        float b=saved->weights.blend;
        il2cpp_field_set_value(comp,api.blend,&b);
        if(data.Get()&&api.dataBlend)il2cpp_field_set_value(data.Get(),api.dataBlend,&b);
      }
    }
    PhysicsRuntime::ForceDirtyShadowProperties(comp);
    if(PhysicsRuntime::originalApplyAnimProps)PhysicsRuntime::CallOriginalApplyAnimProps(comp);
    else try{Call(api.apply,comp);}catch(...){}
    if(api.setParameterChange)try{Call(api.setParameterChange,comp);}catch(...){}
  }catch(...){}
}

// Spawned stand-in character prefabs (and extra generated skeletons) have no gameplay
// Entity/LOD/AnimatorController. Rebuild every BeyondBoneCloth (vanilla + authored __EFF_*)
// cleanly with updateMode=Normal (0), culling=Off, LOD=999, and full simulation weight!
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED
StandInConfigResult ConfigureStandInCloth(void* owner,bool enableCloth=true,int32_t targetUpdateMode=0) noexcept {
#else
StandInConfigResult ConfigureStandInCloth(void* owner,bool enableCloth,int32_t targetUpdateMode) noexcept {
#endif
  StandInConfigResult stats;
  if(!RuntimeShapes::Alive(owner)||!api.type.Get()||!FullResourceReload::api.components)return stats;
  try {
    unsigned char includeInactive=1;
    void* args[]={api.type.Get(),&includeInactive};
    auto components=Ref::Make(Call(FullResourceReload::api.components,owner,args),false);
    for(auto component:FullResourceReload::ReferenceArray(components.Get())){
      if(!RuntimeShapes::Alive(component)||IsGlobalClothComponent(component))continue;
      ++stats.total;
      const bool authored=PhysicsRuntime::IsAuthoredGroup(component);
      if(!authored)++stats.vanilla;
      if(!enableCloth){
        if(api.setBehaviourEnabled){
          unsigned char off=0;
          void* offArgs[]={&off};
          try{Call(api.setBehaviourEnabled,component,offArgs);}catch(...){}
        }
        continue;
      }
      // Do not wake cloth components on inactive/hidden costume variants.
      if(FullResourceReload::api.componentGo&&RuntimeShapes::api.activeInHierarchy){
        try {
          void* compGo=Call(FullResourceReload::api.componentGo,component);
          if(RuntimeShapes::Alive(compGo)&&!RuntimeShapes::ActiveInHierarchy(compGo))continue;
        }catch(...){}
      }
      RebuildStandInClothComponent(component,authored,&stats,targetUpdateMode);
      auto process=Ref::Make(Call(api.process,component),false);
      if(process.Get()&&Scalar<unsigned char>(api.running,process.Get()))++stats.runningAlready;
    }
  }catch(const std::exception& error){
    Log("[STAGE-CLOTH-GAP] configure stand-in=%s",error.what());
  }
  return stats;
}

// Only the native Transform jobs borrow the authored pose. Timeline, Animator,
// IK and ClothUpdate's managed callbacks continue to use the original bones.
struct JobHandle {
  uint64_t group;
  uint32_t type;
};
using TransformJob=JobHandle(*)(void*,JobHandle,void*);
using ReadSchedule=void(*)(void*,void*,int,JobHandle*);
using WriteSchedule=void(*)(void*,void*,JobHandle*);
TransformJob originalRead=nullptr;
TransformJob originalWrite=nullptr,originalWriteBuffered=nullptr;
using MagicaRead=void(*)(void*,void*);
using MagicaWrite=void(*)(void*,int,void*);
MagicaRead originalMagicaRead=nullptr;
MagicaWrite originalMagicaWrite=nullptr;
ReadSchedule originalScheduleRead=nullptr;
WriteSchedule originalScheduleWrite=nullptr;
void (*complete)(JobHandle*)=nullptr;
void* animatorBufferFlag=nullptr;
bool projectionReady=false,transformJobsReady=false,magicaProjectionReady=false;

#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED
struct Input {
  Ref transform;
  EiemAuthorBoneAnimation::TransformSample pose;
};

struct Projection {
  std::vector<Input> inputs;
  std::map<void*,EiemAuthorBoneAnimation::TransformSample> outputs;
  std::unordered_set<void*> writtenOutputs;
  std::map<void*,EiemAuthorBoneAnimation::TransformSample> segmentInputs;
  struct WeightOverride {Ref component;Weights weights;Backend backend;};
  std::vector<WeightOverride> weights;
  void* array=nullptr;
  bool reading=false,writing=false,failed=false;
  bool wrote=false;
  Backend backend=Backend::Beyond;
  void* magicaManager=nullptr;
  void CompleteMagicaJobs() const;
  ~Projection();
};
#endif

void Projection::CompleteMagicaJobs() const {
  if(magicaManager)
    if(auto compute=Call(magicaApi.compute,magicaManager))Call(magicaApi.complete,compute);
}

Projection::~Projection(){
  if(!weights.empty())try {CompleteMagicaJobs();}
  catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] complete Magica jobs=%s",error.what());}
  for(const auto& [component,previous,backend]:weights)try {Restore(component,previous,backend);}
  catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] release display weights=%s",error.what());}
}
thread_local Projection* projection=nullptr;
thread_local Projection* magicaProjection=nullptr;

struct JobScope {
  bool& flag;
  const bool previous;
  explicit JobScope(bool& value):flag(value),previous(std::exchange(value,true)){}
  ~JobScope(){flag=previous;}
};

struct ProjectedTransforms {
  struct Saved {
    void* transform=nullptr;
    EiemAuthorBoneAnimation::TransformSample pose{};
    bool scaleChanged=false;
  };
  static std::vector<Saved>& Scratch() noexcept {
    static thread_local std::vector<Saved> buf;
    return buf;
  }
  size_t base=0;
  size_t applied=0;

  template<class ReadPose>
  void Apply(const Projection& active,bool writing,const ReadPose& readPose) {
    auto& restore=Scratch();
    base=restore.size();
    const auto& inputs=active.inputs;
    if(restore.capacity()<base+inputs.size())restore.reserve(base+inputs.size());
    for(const auto& input:inputs){
      auto transform=input.transform.Get();
      if(!RuntimeShapes::Alive(transform))continue;
      const auto current=readPose(transform);
      const bool differs=(current!=input.pose);
      if(!differs&&(!writing||!active.outputs.count(transform)))continue;
      const bool scaleDiffers=current[7]!=input.pose[7]||current[8]!=input.pose[8]||current[9]!=input.pose[9];
      restore.push_back({transform,current,scaleDiffers});
      ++applied;
      if(differs){
        if(scaleDiffers)RuntimeBones::Write(transform,input.pose);
        else RuntimeBones::WriteLocalPosRot(transform,input.pose);
      }
    }
  }

  ~ProjectedTransforms(){
    auto& restore=Scratch();
    while(applied)try{
      const auto& saved=restore[base+(--applied)];
      if(RuntimeShapes::Alive(saved.transform)){
        if(saved.scaleChanged)RuntimeBones::Write(saved.transform,saved.pose);
        else RuntimeBones::WriteLocalPosRot(saved.transform,saved.pose);
      }
    }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] restore display pose=%s",error.what());}
    restore.resize(base);
  }
};

EiemAuthorBoneAnimation::TransformSample ReadNativePose(void* transform);

void PreserveSegmentTwist(const EiemAuthorBoneAnimation::TransformSample& animated,
                          EiemAuthorBoneAnimation::TransformSample& solved) {
  using namespace EiemAuthorBoneAnimation;
  const Rotation animation{animated[3],animated[4],animated[5],animated[6]};
  const Rotation native{solved[3],solved[4],solved[5],solved[6]};
  if(RuntimeBones::SameRotation(animation,native))return;
  const auto fromLength=std::hypot(double(animated[0]),double(animated[1]),double(animated[2]));
  const auto toLength=std::hypot(double(solved[0]),double(solved[1]),double(solved[2]));
  auto rotation=animation;
  if(std::isfinite(fromLength)&&std::isfinite(toLength)&&fromLength>=1e-6&&toLength>=1e-6){
    const std::array<double,3> from{animated[0]/fromLength,animated[1]/fromLength,animated[2]/fromLength};
    const std::array<double,3> to{solved[0]/toLength,solved[1]/toLength,solved[2]/toLength};
    const auto dot=from[0]*to[0]+from[1]*to[1]+from[2]*to[2];
    // A half turn has no unique swing axis for a single segment.
    if(dot>=-0.9999){
      const auto swing=Normalize({float(from[1]*to[2]-from[2]*to[1]),
                                  float(from[2]*to[0]-from[0]*to[2]),
                                  float(from[0]*to[1]-from[1]*to[0]),float(1+dot)});
      rotation=Normalize(Multiply(swing,animation));
    }
  }
  std::copy(rotation.begin(),rotation.end(),solved.begin()+3);
}

void Complete(JobHandle& handle) {
  if(handle.group)complete(&handle);
  handle={};
}

template<class Schedule>
bool ScheduleWithPose(Projection& active,JobHandle* dependency,JobHandle& result,bool writing,const Schedule& schedule) {
  if(active.inputs.empty()&&(!writing||active.outputs.empty())){
    schedule();
    return true;
  }
  // Before applying any Transform changes, finish a job that may still read
  // from the same TransformAccessArray. Complete this job before restoring
  // the pose, so the native worker can never observe a half-restored rig.
  Complete(*dependency);
  if(active.backend==Backend::Beyond)FlushPendingTeamDataSyncs();
  ProjectedTransforms temporary;
  try {temporary.Apply(active,writing,ReadNativePose);}
  catch(const std::exception& error){
    active.failed=true;
    static unsigned reports=0;
    if(reports<4){++reports;Log("[GAME-ANIMATION-CLOTH-GAP] project display pose=%s",error.what());}
    return false;
  }
  std::vector<std::pair<void*,EiemAuthorBoneAnimation::TransformSample>> preOutputs;
  if(writing&&!active.outputs.empty()){
    preOutputs.reserve(active.outputs.size());
    for(const auto& [transform,_pose]:active.outputs){
      if(RuntimeShapes::Alive(transform)){
        try{preOutputs.emplace_back(transform,ReadNativePose(transform));}catch(...){}
      }
    }
  }
  schedule();
  Complete(result);
  if(writing){
    size_t preIdx=0;
    for(auto& [transform,pose]:active.outputs)try {
      if(!RuntimeShapes::Alive(transform))continue;
      const EiemAuthorBoneAnimation::TransformSample* prePtr=nullptr;
      while(preIdx<preOutputs.size()&&preOutputs[preIdx].first<transform)++preIdx;
      if(preIdx<preOutputs.size()&&preOutputs[preIdx].first==transform)prePtr=&preOutputs[preIdx].second;
      auto solved=ReadNativePose(transform);
      const bool unchanged=prePtr&&(*prePtr==solved);
      if(unchanged&&active.writtenOutputs.count(transform))continue;
      if(auto input=active.segmentInputs.find(transform);input!=active.segmentInputs.end())
        PreserveSegmentTwist(input->second,solved);
      pose=solved;
      if(!unchanged)active.writtenOutputs.insert(transform);
    }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] read solved pose=%s",error.what());}
  }
  return true;
}

JobHandle ReadTransform(void* manager,JobHandle dependency,void* method) {
  if(!pendingTeamDataSyncs.empty()){
    Complete(dependency);
    FlushPendingTeamDataSyncs();
  }
  if(!projection||projection->reading)return originalRead(manager,dependency,method);
  JobScope read(projection->reading);
  return originalRead(manager,dependency,method);
}

bool (*needSpawnWriteSample)() noexcept=nullptr;
void (*onSpawnWriteSample)() noexcept=nullptr;

JobHandle WriteManagedTransform(TransformJob write,void* manager,JobHandle dependency,void* method) {
  if(!projection||projection->writing){
    auto handle=write(manager,dependency,method);
    if(!projection&&needSpawnWriteSample&&onSpawnWriteSample&&needSpawnWriteSample()){
      Complete(handle);
      onSpawnWriteSample();
    }
    return handle;
  }
  JobScope scope(projection->writing);
  auto handle=write(manager,dependency,method);
  if(needSpawnWriteSample&&onSpawnWriteSample&&needSpawnWriteSample()){
    Complete(handle);
    onSpawnWriteSample();
  }
  return handle;
}

JobHandle WriteTransform(void* manager,JobHandle dependency,void* method) {
  return WriteManagedTransform(originalWrite,manager,dependency,method);
}

JobHandle WriteBufferedTransform(void* manager,JobHandle dependency,void* method) {
  return WriteManagedTransform(originalWriteBuffered,manager,dependency,method);
}

void ReadMagicaTransform(void* manager,void* method) {
  if(!magicaProjection)return originalMagicaRead(manager,method);
  JobScope scope(magicaProjection->reading);
  originalMagicaRead(manager,method);
}

void WriteMagicaTransform(void* manager,int buffer,void* method) {
  if(!magicaProjection)return originalMagicaWrite(manager,buffer,method);
  JobScope scope(magicaProjection->writing);
  originalMagicaWrite(manager,buffer,method);
}

void ScheduleRead(void* params,void* array,int batch,JobHandle* result) {
  auto schedule=[&]{originalScheduleRead(params,array,batch,result);};
  if(magicaProjection&&!magicaProjection->failed&&magicaProjection->reading&&array&&
     ScheduleWithPose(*magicaProjection,static_cast<JobHandle*>(params),*result,false,schedule))return;
  if(projection&&!projection->failed&&projection->reading&&array&&
     ScheduleWithPose(*projection,static_cast<JobHandle*>(params),*result,false,schedule)){
    projection->array=array;
    return;
  }
  schedule();
}

void ScheduleWrite(void* params,void* array,JobHandle* result) {
  auto schedule=[&]{originalScheduleWrite(params,array,result);};
  // MagicaCloth uses the regular Transform scheduler for its read job too.
  if(auto active=magicaProjection;active&&!active->failed&&array&&(active->reading||active->writing)){
    if(ScheduleWithPose(*active,static_cast<JobHandle*>(params),*result,active->writing,schedule)){
      active->wrote|=active->writing;
      return;
    }
  }
  // Cross-frame cloth can write the previous buffer before it reads the new
  // inputs. The native write scope identifies that job even on the first call.
  if(projection&&!projection->failed&&array&&!projection->reading&&
     (projection->writing||projection->array==array)){
    projection->array=nullptr;
    if(ScheduleWithPose(*projection,static_cast<JobHandle*>(params),*result,true,schedule)){
      projection->wrote=true;
      return;
    }
  }
  schedule();
}

bool CanProject() {
  if(!projectionReady)return false;
  unsigned char animatorBuffer=0;
  il2cpp_field_static_get_value(animatorBufferFlag,&animatorBuffer);
  return !animatorBuffer;
}

bool InstallMagicaJobs(void** assemblies,size_t count) {
  if(!transformJobsReady||magicaApi.boneTypes.empty())return false;
  auto bone=FindClass("MagicaCloth","PhysicsManagerBoneData",assemblies,count);
  return Entry::Install(bone,"ReadBoneFromTransform",{},"System.Void",false,
                        (void*)ReadMagicaTransform,(void**)&originalMagicaRead)&&
         Entry::Install(bone,"WriteBoneToTransform",{"System.Int32"},"System.Void",false,
                        (void*)WriteMagicaTransform,(void**)&originalMagicaWrite);
}

void InstallProjection(void** assemblies,size_t count) {
  try {
    Require(il2cpp_class_get_nested_types&&il2cpp_field_static_get_value&&il2cpp_resolve_icall,
            "cloth Transform job metadata unavailable");
    auto job=FindClass("Unity.Jobs","JobHandle",assemblies,count);
    auto utility=FindClass("Unity.Jobs.LowLevel.Unsafe","JobsUtility",assemblies,count);
    auto manager=FindClass("BeyondDynamicBone","DynamicBoneTransformManager",assemblies,count);
    auto magica=FindClass("BeyondDynamicBone","MagicaManager",assemblies,count);
    Require(job&&utility,"cloth Transform job classes unavailable");
    uint32_t alignment=0;
    constexpr auto objectHeader=2*sizeof(void*);
    const auto offset=[](void* klass,const char* name,const char* type){
      return il2cpp_field_get_offset(FullResourceReload::Field(klass,name,type));
    };
    const auto group=FullResourceReload::Field(job,"jobGroup",nullptr);
    uint32_t groupAlignment=0;
    Require(il2cpp_class_value_size(job,&alignment)==sizeof(JobHandle)&&alignment==alignof(JobHandle)&&
            il2cpp_field_get_offset(group)==objectHeader&&
            il2cpp_class_value_size(il2cpp_class_from_type(il2cpp_field_get_type(group)),&groupAlignment)==sizeof(uint64_t)&&
            offset(job,"jobType",nullptr)==objectHeader+offsetof(JobHandle,type),
            "cloth JobHandle layout differs");
    void* iterator=nullptr;
    void* parameters=nullptr;
    while(auto nested=il2cpp_class_get_nested_types(utility,&iterator))
      if(!strcmp(il2cpp_class_get_name(nested),"JobScheduleParameters")){parameters=nested;break;}
    Require(parameters&&il2cpp_class_value_size(parameters,&alignment)>=sizeof(JobHandle)&&
            offset(parameters,"Dependency","Unity.Jobs.JobHandle")==objectHeader,"cloth job dependency layout differs");
    complete=reinterpret_cast<decltype(complete)>(
        il2cpp_resolve_icall("Unity.Jobs.JobHandle::ScheduleBatchedJobsAndComplete(Unity.Jobs.JobHandle&)"));
    auto read=il2cpp_resolve_icall(
        "Unity.Jobs.LowLevel.Unsafe.JobsUtility::ScheduleParallelForTransformReadOnly_Injected(Unity.Jobs.LowLevel.Unsafe.JobsUtility/JobScheduleParameters&,System.IntPtr,System.Int32,Unity.Jobs.JobHandle&)");
    auto write=il2cpp_resolve_icall(
        "Unity.Jobs.LowLevel.Unsafe.JobsUtility::ScheduleParallelForTransform_Injected(Unity.Jobs.LowLevel.Unsafe.JobsUtility/JobScheduleParameters&,System.IntPtr,Unity.Jobs.JobHandle&)");
    Require(complete&&read&&write&&
            Entry::InstallAddress(read,"ScheduleParallelForTransformReadOnly_Injected",(void*)ScheduleRead,(void**)&originalScheduleRead)&&
            Entry::InstallAddress(write,"ScheduleParallelForTransform_Injected",(void*)ScheduleWrite,(void**)&originalScheduleWrite),
            "cloth Transform scheduling hooks unavailable");
    transformJobsReady=true;
    if(!manager||!magica)return;
    animatorBufferFlag=FullResourceReload::Field(magica,"UseAnimatorTransform","System.Boolean",true);
    projectionReady=Entry::Install(manager,"ReadTransform",{"Unity.Jobs.JobHandle"},"Unity.Jobs.JobHandle",false,
                                  (void*)ReadTransform,(void**)&originalRead);
    if(!projectionReady)return;
    Entry::Install(manager,"WriteTransform",{"Unity.Jobs.JobHandle"},"Unity.Jobs.JobHandle",false,
                   (void*)WriteTransform,(void**)&originalWrite);
    Entry::Install(manager,"WriteDoubleBufferTransform",{"Unity.Jobs.JobHandle"},"Unity.Jobs.JobHandle",false,
                   (void*)WriteBufferedTransform,(void**)&originalWriteBuffered);
    Log("[GAME-ANIMATION-CLOTH-READY] displayPose=1 jobs=TransformAccessArray nativeWrite=%d bufferedWrite=%d",
        int(originalWrite!=nullptr),int(originalWriteBuffered!=nullptr));
  }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] install display pose=%s",error.what());}
}
} // namespace GameAnimationCloth
} // namespace Entry
