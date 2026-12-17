#pragma once
namespace Entry {

namespace GameFaceAnimation {
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using Clip=EiemDirectory::ShapeAnimation;

constexpr const char* parts[]={"browCurveL","browCurveR","eyeCurveL","eyeCurveR","mouthCurve"};
size_t Part(const std::string& control) {
  if(control.rfind("mouth_",0)==0)return 4;
  const auto suffix=std::string_view(control).substr(control.size()>7?control.size()-7:0);
  const bool right=suffix=="_R_ctrl";
  return (control.rfind("brow_",0)==0?0:2)+size_t(right);
}

struct Keyframe {
  float time,value,inTangent,outTangent;
  int weightedMode=0;
  float inWeight=0,outWeight=0;
};

std::vector<Keyframe> LinearKeys(const std::vector<float>& samples,float duration) {
  Require(samples.size()>=2&&std::isfinite(duration)&&duration>0,"invalid facial animation duration or samples");
  std::vector<Keyframe> keys;
  for(size_t i=0;i<samples.size();++i){
    if(i>0&&i+1<samples.size()&&samples[i-1]==samples[i]&&samples[i]==samples[i+1])continue;
    const auto time=float(double(i)*duration/double(samples.size()-1));
    if(!keys.empty()){
      const auto slope=(samples[i]-keys.back().value)/(time-keys.back().time);
      Require(std::isfinite(slope),"facial keyframe interval or slope is invalid");
      keys.back().outTangent=slope;
      keys.push_back({time,samples[i],slope,0});
    } else keys.push_back({time,samples[i],0,0});
  }
  return keys;
}

struct Api {
  void *baseAnimator=nullptr,*faceAnimator=nullptr,*avatar=nullptr,*controlNames=nullptr,*ready=nullptr;
  void *mappings=nullptr,*mappingPart=nullptr,*getParts=nullptr,*setParts=nullptr;
  void *clipClass=nullptr,*curveDataClass=nullptr,*curveClass=nullptr,*keyClass=nullptr,*listClass=nullptr;
  void *clipCtor=nullptr,*clipName=nullptr,*duration=nullptr,*additive=nullptr,*overrideClip=nullptr,*pauseBlink=nullptr;
  void *curveDataCtor=nullptr,*control=nullptr,*curve=nullptr,*curveCtor=nullptr,*listCtor=nullptr,*listAdd=nullptr;
  void *play=nullptr,*stop=nullptr,*busy=nullptr;
  std::array<void*,5> lists{};
  FullResourceReload::NativeEnum tracker,transitionTracker,single;
} api;

void BindDirectFace(void** assemblies,size_t count,void* core);
void BindPresets(void** assemblies,size_t count);

struct ReadbackApi {
  struct NativeArray {
    size_t buffer=0,length=0,size=0;
    void Bind(void* core,const char* name) {
      using FullResourceReload::Field;
      const auto field=Field(core,name,nullptr);
      const auto type=il2cpp_class_from_type(il2cpp_field_get_type(field));
      Require(type&&std::string_view(il2cpp_class_get_name(type))=="NativeArray`1"&&
              std::string_view(il2cpp_class_get_namespace(type))=="Unity.Collections",
              "facial readback native array type differs");
      const auto base=il2cpp_field_get_offset(field);
      const auto pointer=Field(type,"m_Buffer",nullptr);
      Require(il2cpp_type_get_type(il2cpp_field_get_type(pointer))==0x0f,"facial array buffer is not a pointer");
      buffer=base+il2cpp_field_get_offset(pointer)-2*sizeof(void*);
      length=base+il2cpp_field_get_offset(Field(type,"m_Length","System.Int32"))-2*sizeof(void*);
    }
    int Length(void* core) const {
      int count=0;
      Require(CopyRaw(static_cast<char*>(core)+length,&count,sizeof(count))&&count>=0&&count<=16384,
              "facial readback native array count differs");
      return count;
    }
  } morphs,bonePoses;
  size_t morphHash=0,morphWeight=0;
  void *mappingBones=nullptr,*mappingHash=nullptr,*boneId=nullptr,*boneIndex=nullptr,*transforms=nullptr;
  void *rotation=nullptr,*position=nullptr,*evaluate=nullptr,*complete=nullptr,*weight=nullptr;
  void *crossFrame=nullptr,*enabled=nullptr;
} readbackApi;

void BindReadback(void** assemblies,size_t count,void* core) {
#if !defined(EIEM_DIAGNOSTICS)
  (void)assemblies; (void)count; (void)core;
  return;
#else
  try {
    if(!std::filesystem::is_regular_file(gameDirectory/"plugin/diagnostics/game-face-readback.txt"))return;
    auto mapping=FindClass("Beyond.Gameplay.Core","SkeletalMorphMappingData",assemblies,count);
    auto bone=FindClass("Beyond.Gameplay.Core","SkeletalMorphBoneData",assemblies,count);
    auto morph=FindClass("Beyond.Gameplay.Core","FMorphRuntimeData",assemblies,count);
    auto transform=FindClass("UnityEngine","Transform",assemblies,count);
    auto behaviour=FindClass("UnityEngine","Behaviour",assemblies,count);
    Require(mapping&&bone&&morph&&transform&&behaviour,"facial readback types unavailable");
    using FullResourceReload::Field;
    ReadbackApi next;
    next.mappingBones=Field(mapping,"bones","Beyond.Gameplay.Core.SkeletalMorphBoneData[]");
    next.mappingHash=Field(mapping,"nameHash","System.Int32");
    next.boneId=Field(bone,"boneID","System.Int32");
    next.transforms=Field(core,"m_allBonesTransforms","UnityEngine.Transform[]");
    next.boneIndex=Exact(core,"_FromAvatarBoneIDToRuntimeIdx",{"System.Int32"},"System.Int32",false);
    next.rotation=Exact(transform,"get_localRotation",{},"UnityEngine.Quaternion",false);
    next.position=Exact(transform,"get_localPosition",{},"UnityEngine.Vector3",false);
    next.evaluate=Exact(api.curveClass,"Evaluate",{"System.Single"},"System.Single",false);
    next.complete=Exact(core,"CompleteJob",{},"System.Void",false);
    next.weight=Exact(core,"get_applyWeight",{},"System.Single",false);
    next.crossFrame=Field(core,"m_enableCrossFrameTick","System.Boolean");
    next.enabled=Exact(behaviour,"get_isActiveAndEnabled",{},"System.Boolean",false);
    next.morphs.Bind(core,"m_allMorphs");
    next.bonePoses.Bind(core,"m_allBonePose");
    uint32_t alignment=0;
    next.morphs.size=il2cpp_class_value_size(morph,&alignment);
    next.morphHash=il2cpp_field_get_offset(Field(morph,"morphNameHash","System.Int32"))-2*sizeof(void*);
    next.morphWeight=il2cpp_field_get_offset(Field(morph,"weight","System.Single"))-2*sizeof(void*);
    Require(next.boneIndex&&next.rotation&&next.position&&next.evaluate&&next.complete&&next.weight&&next.enabled&&
            next.morphs.size>=sizeof(int)&&next.morphs.size<=64&&
            next.morphHash<=next.morphs.size-sizeof(int)&&next.morphWeight<=next.morphs.size-sizeof(float),
            "facial readback methods or layout unavailable");
    readbackApi=next;
  } catch(const std::exception& error){
    Log("[GAME-FACE-READBACK] setup=%s",error.what());
  }
#endif
}

bool Bind(void** assemblies,size_t count,void* core) {
  try {
    constexpr auto view="Beyond.Gameplay.View.SkeletalMorph";
    constexpr auto coreNs="Beyond.Gameplay.Core";
    constexpr auto clipName="Beyond.Gameplay.View.SkeletalMorph.SkeletalMorphAnimJsonData";
    constexpr auto curveName="Beyond.Gameplay.View.SkeletalMorph.SkeletalMorphCurveJsonData";
    constexpr auto listName="System.Collections.Generic.List<Beyond.Gameplay.View.SkeletalMorph.SkeletalMorphCurveJsonData>";
    constexpr auto trackerName="Beyond.Gameplay.Core.ESkeletalMorphTrackerType";
    constexpr auto modeName="Beyond.Gameplay.Core.ESkeletalMorphAnimPlayMode";
    constexpr auto partType="Beyond.Gameplay.Core.EMorphPartType";
    auto find=[&](const char* ns,const char* name){return FindClass(ns,name,assemblies,count);};
    Api next;
    auto avatar=find(coreNs,"SkeletalMorphAvatarData");
    auto mapping=find(coreNs,"SkeletalMorphMappingData");
    auto part=find(coreNs,"EMorphPartType");
    auto tracker=find(coreNs,"ESkeletalMorphTrackerType");
    auto mode=find(coreNs,"ESkeletalMorphAnimPlayMode");
    next.clipClass=find(view,"SkeletalMorphAnimJsonData");
    next.curveDataClass=find(view,"SkeletalMorphCurveJsonData");
    next.curveClass=find("UnityEngine","AnimationCurve");
    next.keyClass=find("UnityEngine","Keyframe");
    Require(core&&avatar&&tracker&&mode&&next.clipClass&&next.curveDataClass&&next.curveClass&&next.keyClass&&
            il2cpp_class_from_type&&il2cpp_field_set_value_object&&il2cpp_field_get_offset&&il2cpp_array_new,
            "native facial curve metadata is unavailable");
    next.baseAnimator=FullResourceReload::Field(core,"m_baseAnimator","UnityEngine.Animator");
    next.faceAnimator=FullResourceReload::Field(core,"m_animator","UnityEngine.Animator");
    next.avatar=FullResourceReload::Field(core,"morphData","Beyond.Gameplay.Core.SkeletalMorphAvatarData");
    next.controlNames=FullResourceReload::Field(avatar,"morphMappingNames","System.String[]");
    next.mappings=FullResourceReload::Field(avatar,"morphMappingCfgs","Beyond.Gameplay.Core.SkeletalMorphMappingData[]");
    next.mappingPart=FullResourceReload::Field(mapping,"partType",partType);
    next.getParts=Exact(core,"get_enablePartType",{},partType,false);
    next.setParts=Exact(core,"SetEnableMorphPartType",{partType},"System.Void",false);
    uint32_t partAlignment=0;
    Require(part&&il2cpp_class_value_size(part,&partAlignment)==sizeof(uint32_t)&&next.getParts&&next.setParts,
            "native facial part mask API is unavailable");
    next.ready=Exact(core,"get_IsInited",{},"System.Boolean",false);
    next.clipCtor=Exact(next.clipClass,".ctor",{},"System.Void",false);
    next.clipName=FullResourceReload::Field(next.clipClass,"name","System.String");
    next.duration=FullResourceReload::Field(next.clipClass,"duration","System.Single");
    next.additive=FullResourceReload::Field(next.clipClass,"isAdditiveClip","System.Boolean");
    next.overrideClip=FullResourceReload::Field(next.clipClass,"isOverride","System.Boolean");
    next.pauseBlink=FullResourceReload::Field(next.clipClass,"isPauseAutoBlink","System.Boolean");
    for(size_t i=0;i<next.lists.size();++i)next.lists[i]=FullResourceReload::Field(next.clipClass,parts[i],listName);
    next.listClass=il2cpp_class_from_type(il2cpp_field_get_type(next.lists.front()));
    Require(next.listClass,"native facial curve list type is unavailable");
    next.listCtor=Exact(next.listClass,".ctor",{"System.Int32"},"System.Void",false);
    next.listAdd=Exact(next.listClass,"Add",{curveName},"System.Void",false);
    next.curveDataCtor=Exact(next.curveDataClass,".ctor",{},"System.Void",false);
    next.control=FullResourceReload::Field(next.curveDataClass,"ctrlName","System.String");
    next.curve=FullResourceReload::Field(next.curveDataClass,"curve","UnityEngine.AnimationCurve");
    next.curveCtor=Exact(next.curveClass,".ctor",{"UnityEngine.Keyframe[]"},"System.Void",false);
    uint32_t alignment=0;
    Require(il2cpp_class_value_size(next.keyClass,&alignment)==sizeof(Keyframe),"Unity Keyframe size differs");
    const char* keyFields[]={"m_Time","m_Value","m_InTangent","m_OutTangent","m_WeightedMode","m_InWeight","m_OutWeight"};
    for(size_t i=0;i<std::size(keyFields);++i){
      auto field=FullResourceReload::Field(next.keyClass,keyFields[i],i==4?"System.Int32":"System.Single");
      Require(il2cpp_field_get_offset(field)==2*sizeof(void*)+i*sizeof(float),"Unity Keyframe layout differs");
    }
    next.play=Exact(core,"PlayAnim",{clipName,trackerName,"System.Single","System.Single","System.Single",modeName},"System.Void",false);
    next.stop=Exact(core,"StopAnim",{trackerName},"System.Void",false);
    next.busy=Exact(core,"IsPlayingMorphAnimation",{trackerName},"System.Boolean",false);
    next.tracker=FullResourceReload::Enum(tracker,"DefaultEx2");
    next.transitionTracker=FullResourceReload::Enum(tracker,"DefaultEx1");
    next.single=FullResourceReload::Enum(mode,"Single");
    Require(next.ready&&next.clipCtor&&next.curveCtor&&next.curveDataCtor&&next.listCtor&&next.listAdd&&next.play&&next.stop&&next.busy,
            "native facial curve methods are unavailable");
    api=std::move(next);
    BindDirectFace(assemblies,count,core);
    BindPresets(assemblies,count);
    BindReadback(assemblies,count,core);
    return true;
  } catch(const std::exception& error) {
    Log("[GAME-FACE-GAP] install=%s",error.what());
    return false;
  }
}

void* ReadReference(void* object,void* field) {
  void* value=nullptr;
  il2cpp_field_get_value(object,field,&value);
  return value;
}

// SkeletalMorphCore is a plain managed C# class (not UnityEngine.Object or
// UnityEngine.Component), so UnityApi::Alive() must never read +0x10 on it.
inline bool CoreReady(void* core) noexcept {
  if(!core)return false;
  if(!api.ready)return true;
  try {return Scalar<unsigned char>(api.ready,core)!=0;}
  catch(...) {return false;}
}

inline void* CoreAnimator(void* core) noexcept {
  if(!core)return nullptr;
  try {
    if(api.baseAnimator){
      if(auto a=ReadReference(core,api.baseAnimator);RuntimeShapes::Alive(a))return a;
    }
    if(api.faceAnimator){
      if(auto a=ReadReference(core,api.faceAnimator);RuntimeShapes::Alive(a))return a;
    }
  } catch(...) {}
  return nullptr;
}

using FaceVector=std::array<float,3>;
using EiemAuthorBoneAnimation::Rotation;
using EiemAuthorBoneAnimation::TransformSample;

struct FaceOffset {FaceVector position{},rotation{},scale{};};

Rotation MayaQuaternion(const FaceVector& rotation) {
  // Avatar rotations use Maya Euler angles in degrees. Match the Blender preview.
  constexpr float halfRadians=0.00872664626f;
  const auto x=rotation[0]*halfRadians;
  const auto y=-rotation[1]*halfRadians;
  const auto z=-rotation[2]*halfRadians;
  using EiemAuthorBoneAnimation::Multiply;
  return Multiply(Multiply({0,0,std::sin(z),std::cos(z)},{0,std::sin(y),0,std::cos(y)}),
                  {std::sin(x),0,0,std::cos(x)});
}

TransformSample ComposeFaceBone(const FaceOffset& base,const FaceOffset& offset) {
  const auto q=MayaQuaternion({base.rotation[0]+offset.rotation[0],
                               base.rotation[1]+offset.rotation[1],
                               base.rotation[2]+offset.rotation[2]});
  return {base.position[0]+offset.position[0],base.position[1]+offset.position[1],base.position[2]+offset.position[2],
          q[0],q[1],q[2],q[3],
          std::max(0.05f,base.scale[0]+offset.scale[0]),
          std::max(0.05f,base.scale[1]+offset.scale[1]),
          std::max(0.05f,base.scale[2]+offset.scale[2])};
}

TransformSample ComposeAdditiveFaceBone(const TransformSample& current,const FaceOffset& rest,const FaceOffset& offset) {
  using EiemAuthorBoneAnimation::Multiply;
  using EiemAuthorBoneAnimation::Normalize;
  const auto qRest=Normalize(MayaQuaternion(rest.rotation));
  const auto qRestInv=Rotation{-qRest[0],-qRest[1],-qRest[2],qRest[3]};
  const auto qTarget=Normalize(MayaQuaternion({rest.rotation[0]+offset.rotation[0],
                                               rest.rotation[1]+offset.rotation[1],
                                               rest.rotation[2]+offset.rotation[2]}));
  const auto qDelta=Multiply(qRestInv,qTarget);
  const auto qOut=Normalize(Multiply({current[3],current[4],current[5],current[6]},qDelta));
  return {current[0]+offset.position[0],current[1]+offset.position[1],current[2]+offset.position[2],
          qOut[0],qOut[1],qOut[2],qOut[3],
          std::max(0.05f,current[7]+offset.scale[0]),
          std::max(0.05f,current[8]+offset.scale[1]),
          std::max(0.05f,current[9]+offset.scale[2])};
}

bool SameFaceSample(const TransformSample& a,const TransformSample& b) {
  return std::equal(a.begin(),a.begin()+3,b.begin())&&
         RuntimeBones::SameRotation({a[3],a[4],a[5],a[6]},{b[3],b[4],b[5],b[6]})&&
         std::equal(a.begin()+7,a.end(),b.begin()+7);
}

struct DirectFaceApi {
  void *basePose=nullptr,*boneNames=nullptr,*mappingBones=nullptr,*boneId=nullptr,*boneHash=nullptr,*boneIndex=nullptr,*transforms=nullptr;
  void *position=nullptr,*rotation=nullptr,*scale=nullptr,*complete=nullptr;
  std::array<void*,3> offsetFields{};
} directFaceApi;

void BindDirectFace(void** assemblies,size_t count,void* core) {
  try {
    constexpr auto coreNs="Beyond.Gameplay.Core";
    constexpr auto boneArray="Beyond.Gameplay.Core.SkeletalMorphBoneData[]";
    auto avatar=FindClass(coreNs,"SkeletalMorphAvatarData",assemblies,count);
    auto mapping=FindClass(coreNs,"SkeletalMorphMappingData",assemblies,count);
    auto bone=FindClass(coreNs,"SkeletalMorphBoneData",assemblies,count);
    auto transform=FindClass("UnityEngine","Transform",assemblies,count);
    auto vector=FindClass("UnityEngine","Vector3",assemblies,count);
    Require(avatar&&mapping&&bone&&transform&&vector,"facial bone metadata unavailable");
    uint32_t alignment=0;
    Require(il2cpp_class_value_size(vector,&alignment)==sizeof(FaceVector),"facial Vector3 layout differs");
    using FullResourceReload::Field;
    DirectFaceApi next;
    next.basePose=Field(avatar,"basePoseConfig",boneArray);
    next.boneNames=Field(avatar,"allBoneNames","System.String[]");
    next.mappingBones=Field(mapping,"bones",boneArray);
    next.boneId=Field(bone,"boneID","System.Int32");
    next.boneHash=Field(bone,"boneNameHash","System.Int32");
    next.transforms=Field(core,"m_allBonesTransforms","UnityEngine.Transform[]");
    next.boneIndex=Exact(core,"_FromAvatarBoneIDToRuntimeIdx",{"System.Int32"},"System.Int32",false);
    next.complete=Exact(core,"CompleteJob",{},"System.Void",false);
    next.position=Exact(transform,"get_localPosition",{},"UnityEngine.Vector3",false);
    next.rotation=Exact(transform,"get_localRotation",{},"UnityEngine.Quaternion",false);
    next.scale=Exact(transform,"get_localScale",{},"UnityEngine.Vector3",false);
    const char* fields[]={"position","rotation","scale"};
    for(size_t i=0;i<std::size(fields);++i)next.offsetFields[i]=Field(bone,fields[i],"UnityEngine.Vector3");
    Require(next.boneIndex&&next.complete&&next.position&&next.rotation&&next.scale,"facial bone methods unavailable");
    directFaceApi=next;
  } catch(const std::exception& error) {Log("[GAME-FACE-GAP] direct bind=%s",error.what());}
}

struct DirectFacePose {
  struct Bone {
    Ref transform;
    FaceOffset rest;
    std::vector<std::pair<size_t,FaceOffset>> offsets;
    std::optional<TransformSample> before,applied;
  };
  std::map<int,Bone> bones;
  std::vector<size_t> tracks;
  std::vector<float> weights;

  static int Integer(void* object,void* field) {
    int value=0;
    il2cpp_field_get_value(object,field,&value);
    return value;
  }

  static FaceOffset Offset(void* object) {
    FaceOffset value;
    FaceVector* const fields[]={&value.position,&value.rotation,&value.scale};
    for(size_t i=0;i<std::size(fields);++i){
      il2cpp_field_get_value(object,directFaceApi.offsetFields[i],fields[i]);
      for(auto component:*fields[i])Require(std::isfinite(component),"non-finite facial bone data");
    }
    return value;
  }

  static TransformSample Current(void* transform) {
    return RuntimeBones::ReadLocalPose(transform,directFaceApi.position,directFaceApi.rotation,directFaceApi.scale);
  }

  void BindBones(void* avatar,const Clip& clip,const std::vector<const Clip::FaceTrack*>& selected,
                 const std::function<void*(int,size_t)>& resolve,bool display,bool holdNeutral) {
    const auto names=FullResourceReload::ReferenceArray(ReadReference(avatar,api.controlNames));
    const auto mappings=FullResourceReload::ReferenceArray(ReadReference(avatar,api.mappings),names.size());
    const auto neutral=FullResourceReload::ReferenceArray(ReadReference(avatar,directFaceApi.basePose));
    std::map<int,size_t> bases;
    for(size_t i=0;i<neutral.size();++i)if(neutral[i])bases.emplace(Integer(neutral[i],directFaceApi.boneId),i);
    const auto bindBone=[&](int id,size_t slot)->Bone*{
      auto found=bones.find(id);
      if(found!=bones.end())return &found->second;
      auto transform=resolve(id,slot);
      if(!RuntimeShapes::Alive(transform))return nullptr;
      return &bones.emplace(id,Bone{Ref::Make(transform,true),Offset(neutral[slot]),{},
                                    display?std::nullopt:std::optional{Current(transform)}, {}}).first->second;
    };
    if(holdNeutral)for(const auto& [id,base]:bases)if(id>=0)bindBone(id,base);
    std::map<std::string,void*> controls;
    for(size_t i=0;i<names.size();++i)if(names[i]&&mappings[i])controls.emplace(String(names[i]),mappings[i]);
    for(auto track:selected){
      auto mapping=controls.find(track->control);
      if(mapping==controls.end())continue;
      auto array=ReadReference(mapping->second,directFaceApi.mappingBones);
      if(!array)continue;
      const auto channel=tracks.size();
      tracks.push_back(size_t(track-clip.faceTracks.data()));
      for(auto row:FullResourceReload::ReferenceArray(array)){
        if(!row)continue;
        auto id=Integer(row,directFaceApi.boneId);
        auto base=bases.find(id);
        if(id<0||base==bases.end()||Integer(neutral[base->second],directFaceApi.boneHash)!=Integer(row,directFaceApi.boneHash))continue;
        const auto offset=Offset(row);
        // Game mouth poses can use a distant translation to hide helper bones.
        // Match upstream's geometric range check when directly moving the rig.
        if(std::any_of(offset.position.begin(),offset.position.end(),[](float value){return std::abs(value)>1.f;})||
           (offset.position==FaceVector{}&&offset.rotation==FaceVector{}&&offset.scale==FaceVector{}))continue;
        if(auto target=bindBone(id,base->second))target->offsets.emplace_back(channel,offset);
      }
    }
    weights.resize(tracks.size());
    if(!bones.empty())RuntimeBones::BindMethods();
  }

  void Build(void* core,void* avatar,const Clip& clip,const std::vector<const Clip::FaceTrack*>& selected,
             const std::set<void*>& authoredBones,const std::function<void*(void*)>& targetFor={},
             bool holdNeutral=false) {
    if(!directFaceApi.complete)return;
    Call(directFaceApi.complete,core);
    const auto transforms=FullResourceReload::ReferenceArray(ReadReference(core,directFaceApi.transforms));
    BindBones(avatar,clip,selected,[&](int id,size_t){
      void* args[]={&id};
      const auto slot=Scalar<int>(directFaceApi.boneIndex,core,args);
      auto transform=slot<0||size_t(slot)>=transforms.size()?nullptr:transforms[slot];
      if(!RuntimeShapes::Alive(transform)||authoredBones.count(transform))return static_cast<void*>(nullptr);
      return targetFor?targetFor(transform):transform;
    },bool(targetFor),holdNeutral);
    Log("[GAME-FACE-BONES] core=%p clip=%s controls=%zu bones=%zu",core,clip.id.c_str(),tracks.size(),bones.size());
  }

  void Apply(void* core,const Clip& clip,const EiemAnimationSamples::Data* data,double phase,
             bool display=false,double next=0,double blend=0,bool stableDisplayBase=false) {
    if(bones.empty())return;
    // Native jobs also own these transforms. Join them before writing our pose.
    if(!display)Call(directFaceApi.complete,core);
    for(size_t i=0;i<tracks.size();++i){
      const auto& samples=clip.FaceSamples(clip.faceTracks[tracks[i]],data);
      auto weight=EiemSampledAnimation::Sample(samples,phase);
      if(blend>0)weight+=(EiemSampledAnimation::Sample(samples,next)-weight)*blend;
      weights[i]=float(std::clamp(weight,0.0,1.0));
    }
    for(auto& [id,bone]:bones){
      if(stableDisplayBase&&bone.offsets.empty()&&bone.applied)continue;
      auto transform=bone.transform.Get();
      if(!RuntimeShapes::Alive(transform))continue;
      FaceOffset blended;
      for(const auto& [index,offset]:bone.offsets)for(size_t axis=0;axis<3;++axis){
        blended.position[axis]+=offset.position[axis]*weights[index];
        blended.rotation[axis]+=offset.rotation[axis]*weights[index];
        blended.scale[axis]+=offset.scale[axis]*weights[index];
      }
      const auto target=ComposeFaceBone(bone.rest,blended);
      bone.applied=target;
      RuntimeBones::Write(transform,target);
    }
  }

  void Restore(void* core) noexcept {
    if(!bones.empty()&&CoreReady(core))try {
      Call(directFaceApi.complete,core);
    }
    catch(const std::exception& error){
      Log("[GAME-FACE-GAP] complete direct pose=%s",error.what());
      *this={};
      return;
    }
    for(auto& [id,bone]:bones)if(bone.before&&bone.applied)try {
      auto transform=bone.transform.Get();
      if(!RuntimeShapes::Alive(transform))continue;
      const auto current=Current(transform);
      auto restored=current;
      const auto& applied=*bone.applied;
      const auto& before=*bone.before;
      if(std::equal(current.begin(),current.begin()+3,applied.begin()))
        std::copy_n(before.begin(),3,restored.begin());
      if(RuntimeBones::SameRotation({current[3],current[4],current[5],current[6]},
                                    {applied[3],applied[4],applied[5],applied[6]}))
        std::copy_n(before.begin()+3,4,restored.begin()+3);
      if(std::equal(current.begin()+7,current.end(),applied.begin()+7))
        std::copy_n(before.begin()+7,3,restored.begin()+7);
      if(restored!=current)RuntimeBones::Write(transform,restored);
    } catch(const std::exception& error){Log("[GAME-FACE-GAP] restore direct bone=%s",error.what());}
    *this={};
  }
};

struct FaceLayerState {
  bool pendingPreset=false;
  struct Entry {
    std::string control;
    float weight=0;
    EiemControlProgram::FaceRule::Mode mode=EiemControlProgram::FaceRule::Mode::Override;
    bool fromClip=false;
  };
  std::vector<Entry> entries;
  bool fullReplace=false;

  bool HasWork() const {return fullReplace||!entries.empty();}

  void BeginReplacePreset() {
    entries.clear();
    fullReplace=true;
  }

  void SetControl(const std::string& control,float weight,EiemControlProgram::FaceRule::Mode mode,
                  bool fromClip=false) {
    using Mode=EiemControlProgram::FaceRule::Mode;
    weight=std::clamp(weight,0.f,1.f);
    if(mode==Mode::Replace)fullReplace=true;
    if(mode==Mode::Additive&&weight<=0.f)return;
    entries.push_back({control,weight,mode,fromClip});
  }
};

struct DynamicDirectFacePose {
  struct Bone {
    Ref transform;
    FaceOffset rest;
    TransformSample restSample{};
    std::optional<TransformSample> before,applied;
    bool dirty=false;
  };
  struct ControlDelta {
    int boneId=-1;
    FaceOffset offset;
  };
  struct Control {
    uint32_t part=0;
    std::vector<ControlDelta> deltas;
  };
  struct DenseDelta {
    size_t boneIndex=0;
    FaceOffset offset;
  };
  struct CachedControlGroup {
    std::vector<size_t> trackIndices;
    std::vector<DenseDelta> deltas;
  };
  std::map<int,Bone> bones;
  std::map<uint32_t,std::vector<int>> partBones;
  std::map<std::string,Control> controls;
  std::set<int> dirtyBones;
  // Dense zero-allocation cache for direct clip facial playback (e.g. multi-actor Stage dancers).
  std::vector<std::pair<int,Bone*>> denseBones;
  std::map<int,size_t> boneIdToDense;
  const void* cachedClipPtr=nullptr;
  std::string cachedClipId;
  std::string boundExcludeClipId;
  uint64_t boundExcludeControlRev=~uint64_t(0);
  uint64_t cachedControlRev=~uint64_t(0);
  size_t cachedTrackCount=0;
  std::vector<CachedControlGroup> cachedControlGroups;
  std::vector<FaceOffset> scratchAcc;
  std::vector<uint8_t> scratchTouched;
  std::vector<uint8_t> boneHasScaleDelta;
  std::vector<uint8_t> bonePrevHadScale;

  void Clear() noexcept {
    bones.clear();
    partBones.clear();
    controls.clear();
    dirtyBones.clear();
    denseBones.clear();
    boneIdToDense.clear();
    cachedClipPtr=nullptr;
    cachedClipId.clear();
    boundExcludeClipId.clear();
    boundExcludeControlRev=~uint64_t(0);
    cachedControlRev=~uint64_t(0);
    cachedTrackCount=0;
    cachedControlGroups.clear();
    scratchAcc.clear();
    scratchTouched.clear();
    boneHasScaleDelta.clear();
    bonePrevHadScale.clear();
  }

  void Bind(void* avatar,const std::function<void*(int,size_t)>& resolve,bool strongBones=false) {
    Clear();
    if(!avatar)return;
    const auto names=FullResourceReload::ReferenceArray(ReadReference(avatar,api.controlNames));
    const auto mappings=FullResourceReload::ReferenceArray(ReadReference(avatar,api.mappings),names.size());
    const auto neutral=FullResourceReload::ReferenceArray(ReadReference(avatar,directFaceApi.basePose));
    std::map<int,size_t> bases;
    for(size_t i=0;i<neutral.size();++i)
      if(neutral[i])bases.emplace(DirectFacePose::Integer(neutral[i],directFaceApi.boneId),i);
    for(const auto& [id,slot]:bases){
      if(id<0)continue;
      auto transform=resolve(id,slot);
      if(!RuntimeShapes::Alive(transform))continue;
      const auto rest=DirectFacePose::Offset(neutral[slot]);
      bones.emplace(id,Bone{Ref::Make(transform,!strongBones),rest,ComposeFaceBone(rest,FaceOffset{}),{},{},false});
    }
    if(bones.empty())return;
    denseBones.reserve(bones.size());
    for(auto& [id,bone]:bones){
      boneIdToDense.emplace(id,denseBones.size());
      denseBones.emplace_back(id,&bone);
    }
    scratchAcc.resize(denseBones.size());
    scratchTouched.resize(denseBones.size());
    std::map<uint32_t,std::set<int>> uniquePartBones;
    for(size_t i=0;i<names.size();++i){
      if(!names[i]||!mappings[i])continue;
      auto controlName=String(names[i]);
      if(controlName.empty())continue;
      uint32_t part=0;
      if(api.mappingPart)il2cpp_field_get_value(mappings[i],api.mappingPart,&part);
      Control entry{part,{}};
      auto array=ReadReference(mappings[i],directFaceApi.mappingBones);
      if(array)for(auto row:FullResourceReload::ReferenceArray(array)){
        if(!row)continue;
        auto id=DirectFacePose::Integer(row,directFaceApi.boneId);
        auto base=bases.find(id);
        if(id<0||base==bases.end()||!bones.count(id)||
           DirectFacePose::Integer(neutral[base->second],directFaceApi.boneHash)!=
           DirectFacePose::Integer(row,directFaceApi.boneHash))continue;
        const auto offset=DirectFacePose::Offset(row);
        if(std::any_of(offset.position.begin(),offset.position.end(),[](float value){return std::abs(value)>1.f;})||
           (offset.position==FaceVector{}&&offset.rotation==FaceVector{}&&offset.scale==FaceVector{}))continue;
        entry.deltas.push_back({id,offset});
        if(part)uniquePartBones[part].insert(id);
      }
      controls.emplace(std::move(controlName),std::move(entry));
    }
    for(const auto& [part,ids]:uniquePartBones)
      partBones.emplace(part,std::vector<int>(ids.begin(),ids.end()));
    RuntimeBones::BindMethods();
  }

  void BuildForCore(void* core,void* avatar,const std::set<void*>& excluded={},
                    const std::function<void*(void*)>& targetFor={},bool strongBones=false) {
    if(!directFaceApi.complete||!core||!avatar)return;
    Call(directFaceApi.complete,core);
    const auto transforms=FullResourceReload::ReferenceArray(ReadReference(core,directFaceApi.transforms));
    Bind(avatar,[&](int id,size_t){
      void* args[]={&id};
      const auto slot=Scalar<int>(directFaceApi.boneIndex,core,args);
      auto transform=slot<0||size_t(slot)>=transforms.size()?nullptr:transforms[slot];
      if(!RuntimeShapes::Alive(transform)||excluded.count(transform))return static_cast<void*>(nullptr);
      return targetFor?targetFor(transform):transform;
    },strongBones);
  }

  void BuildForNamedTargets(void* avatar,const std::map<std::string,void*>& targets,
                            const std::set<void*>& excluded={},
                            const std::function<void*(void*)>& targetFor={},bool strongBones=false) {
    if(!directFaceApi.boneNames||!avatar)return;
    const auto names=FullResourceReload::ReferenceArray(ReadReference(avatar,directFaceApi.boneNames));
    const auto neutral=FullResourceReload::ReferenceArray(ReadReference(avatar,directFaceApi.basePose));
    Require(names.size()==neutral.size(),"facial Avatar bone names and base pose differ");
    Bind(avatar,[&](int,size_t slot){
      if(slot>=names.size()||!names[slot])return static_cast<void*>(nullptr);
      auto found=targets.find(String(names[slot]));
      if(found==targets.end()||!found->second||excluded.count(found->second))return static_cast<void*>(nullptr);
      return targetFor?targetFor(found->second):found->second;
    },strongBones);
  }

  const Control* FindPopulated(const std::string& key) const noexcept {
    auto it=controls.find(key);
    return (it!=controls.end()&&!it->second.deltas.empty())?&it->second:nullptr;
  }

  // Per-avatar runtime fallback for SkeletalMorph controls that are missing or 0-bone (NO-OP)
  // on a given character's Avatar (e.g. mouth_*_happy on lastrite/bounda/karin/pograni/antal,
  // eye_happy_m on mimino/lastrite-L, brow_offset_d/u on endminf). Preserves _L/_R side so
  // single-eyed/eyepatched characters never get driven on the covered eye.
  const Control* FindPopulatedOrFallback(const std::string& name) const {
    if(const auto* direct=FindPopulated(name))return direct;
    const size_t len=name.size();
    const bool endsCtrl=len>5&&name.compare(len-5,5,"_ctrl")==0;
    if(!endsCtrl)return nullptr;
    // 1. Mood-colored vowels: mouth_[aiueo]_{happy,sad,angry,surprised}_ctrl -> mouth_[aiueo]_normal_ctrl
    if(len>14&&name.compare(0,6,"mouth_")==0&&name[7]=='_'){
      const char v=name[6];
      if(v=='a'||v=='i'||v=='u'||v=='e'||v=='o'){
        const std::string_view mood(name.data()+8,len-13);
        if(mood=="happy"||mood=="sad"||mood=="angry"||mood=="surprised"){
          std::string fb="mouth_";
          fb.push_back(v);
          fb+="_normal_ctrl";
          if(const auto* c=FindPopulated(fb))return c;
        }
      }
    }
    // 2. Mouth emotion fallbacks
    if(name.compare(0,6,"mouth_")==0){
      struct MouthFallback { const char* from; const char* alts[5]; };
      static constexpr MouthFallback kMouthFallbacks[]={
        {"mouth_surprised_l_a_ctrl",     {"mouth_a_surprised_ctrl","mouth_a_normal_ctrl",nullptr,nullptr,nullptr}},
        {"mouth_surprised_l_b_ctrl",     {"mouth_a_surprised_ctrl","mouth_a_normal_ctrl",nullptr,nullptr,nullptr}},
        {"mouth_surprised_s_a_ctrl",     {"mouth_surprised_l_a_ctrl","mouth_a_surprised_ctrl","mouth_a_normal_ctrl",nullptr,nullptr}},
        {"mouth_surprised_s_b_ctrl",     {"mouth_surprised_l_b_ctrl","mouth_surprised_l_a_ctrl","mouth_a_surprised_ctrl","mouth_a_normal_ctrl",nullptr}},
        {"mouth_laugh_a_ctrl",           {"mouth_a_happy_ctrl","mouth_a_normal_ctrl",nullptr,nullptr,nullptr}},
        {"mouth_happy_m_ctrl",           {"mouth_happy_s_ctrl","mouth_happy_l_ctrl","mouth_favour_a_ctrl","mouth_relax_a_M_ctrl","mouth_fightidle_a_ctrl"}},
        {"mouth_happy_l_ctrl",           {"mouth_happy_m_ctrl","mouth_happy_s_ctrl","mouth_favour_a_ctrl","mouth_relax_a_M_ctrl",nullptr}},
        {"mouth_happy_s_ctrl",           {"mouth_happy_m_ctrl","mouth_favour_a_ctrl","mouth_relax_a_M_ctrl","mouth_fightidle_a_ctrl",nullptr}},
        {"mouth_sad_m_ctrl",             {"mouth_sad_s_ctrl","mouth_angry_s_ctrl","mouth_fightidle_a_ctrl","mouth_attack_a_ctrl",nullptr}},
        {"mouth_sad_s_ctrl",             {"mouth_sad_m_ctrl","mouth_angry_s_ctrl","mouth_fightidle_a_ctrl",nullptr,nullptr}},
        {"mouth_angry_m_ctrl",           {"mouth_angry_s_ctrl","mouth_attack_a_ctrl","mouth_fightidle_a_ctrl",nullptr,nullptr}},
        {"mouth_angry_l_ctrl",           {"mouth_angry_m_ctrl","mouth_angry_s_ctrl","mouth_attack_a_ctrl","mouth_fightidle_a_ctrl",nullptr}},
        {"mouth_thinkclosemouths_a_ctrl",{"mouth_bizui_a_M_ctrl","mouth_relax_a_M_ctrl","mouth_fightidle_a_ctrl",nullptr,nullptr}},
      };
      for(const auto& row:kMouthFallbacks){
        if(name!=row.from)continue;
        for(const char* alt:row.alts){
          if(!alt)break;
          if(const auto* c=FindPopulated(alt))return c;
        }
        break;
      }
      return nullptr;
    }
    // 3. Sided eye / brow fallbacks (strictly preserving _L_ctrl or _R_ctrl)
    const bool hasL=len>7&&name.compare(len-7,7,"_L_ctrl")==0;
    const bool hasR=!hasL&&len>7&&name.compare(len-7,7,"_R_ctrl")==0;
    if(!hasL&&!hasR)return nullptr;
    const char* sideSuffix=hasL?"_L_ctrl":"_R_ctrl";
    struct SidedFallback { const char* stem; const char* alts[6]; };
    if(name.compare(0,4,"eye_")==0&&len>11){
      const std::string_view stem(name.data()+4,len-11);
      static constexpr SidedFallback kEyeFallbacks[]={
        {"happy_m",      {"happysquint_a","happy_s","happy_l","relax_a","thinkcloseeyes_a",nullptr}},
        {"happy_l",      {"happy_m","happysquint_a","happy_s","relax_a","thinkcloseeyes_a",nullptr}},
        {"happy_s",      {"happy_m","happysquint_a","relax_a","thinkcloseeyes_a",nullptr,nullptr}},
        {"happysquint_a",{"happy_m","happy_s","relax_a","thinkcloseeyes_a",nullptr,nullptr}},
        {"pain_a",       {"sad_m","worried_a","thinkcloseeyes_a",nullptr,nullptr,nullptr}},
        {"relax_a",      {"happy_s","happy_m","thinkcloseeyes_a",nullptr,nullptr,nullptr}},
        {"favour_a",     {"happy_s","happy_m","relax_a","thinkcloseeyes_a",nullptr,nullptr}},
        {"surprised_l",  {"surprised_s","afraid_l","afraid_s",nullptr,nullptr,nullptr}},
        {"afraid_l",     {"afraid_s","worried_a","sad_s","relax_a",nullptr,nullptr}},
        {"sad_m",        {"worried_a","sad_s","shy_a","relax_a","thinkcloseeyes_a",nullptr}},
        {"sad_s",        {"shy_a","worried_a","relax_a","thinkcloseeyes_a",nullptr,nullptr}},
        {"shy_a",        {"sad_s","worried_a","relax_a","thinkcloseeyes_a",nullptr,nullptr}},
        {"despise_a",    {"serious_a","attack_a","fightidle_a",nullptr,nullptr,nullptr}},
      };
      for(const auto& row:kEyeFallbacks){
        if(stem!=row.stem)continue;
        for(const char* alt:row.alts){
          if(!alt)break;
          std::string cand="eye_";
          cand+=alt;
          cand+=sideSuffix;
          if(const auto* c=FindPopulated(cand))return c;
        }
        break;
      }
      return nullptr;
    }
    if(name.compare(0,5,"brow_")==0&&len>12){
      const std::string_view stem(name.data()+5,len-12);
      static constexpr SidedFallback kBrowFallbacks[]={
        {"offset_d",  {"serious_a","angry_s","angry_m","attack_a","fightidle_a",nullptr}},
        {"offset_u",  {"surprised_s","surprised_l","happy_s","happy_m","favour_a",nullptr}},
        {"worried_a", {"sad_m","sad_s","afraid_s","fightidle_a","attack_a",nullptr}},
        {"shy_a",     {"worried_a","sad_s","sad_m","relax_a",nullptr,nullptr}},
        {"angry_m",   {"angry_s","attack_a","serious_a","fightidle_a",nullptr,nullptr}},
        {"angry_l",   {"angry_m","angry_s","attack_a","fightidle_a",nullptr,nullptr}},
        {"serious_a", {"attack_a","angry_s","angry_m","fightidle_a",nullptr,nullptr}},
        {"afraid_l",  {"afraid_s","worried_a","sad_s","fightidle_a",nullptr,nullptr}},
        {"happy_m",   {"happy_s","favour_a","relax_a","offset_u",nullptr,nullptr}},
        {"attack_a",  {"angry_m","angry_s","serious_a","fightidle_a",nullptr,nullptr}},
        {"relax_a",   {"favour_a","happy_s","thinkcloseeyes_a","offset_u",nullptr,nullptr}},
      };
      for(const auto& row:kBrowFallbacks){
        if(stem!=row.stem)continue;
        for(const char* alt:row.alts){
          if(!alt)break;
          std::string cand="brow_";
          cand+=alt;
          cand+=sideSuffix;
          if(const auto* c=FindPopulated(cand))return c;
        }
        break;
      }
    }
    return nullptr;
  }

  void ResolveControls(const std::string& name,std::vector<const Control*>& out) const {
    if(const auto* direct=FindPopulatedOrFallback(name)){out.push_back(direct);return;}
    const bool sided=name.rfind("eye_",0)==0||name.rfind("brow_",0)==0;
    const bool endsCtrl=name.size()>5&&name.compare(name.size()-5,5,"_ctrl")==0;
    if(sided){
      const bool hasSide=name.size()>7&&(name.compare(name.size()-7,7,"_L_ctrl")==0||name.compare(name.size()-7,7,"_R_ctrl")==0);
      if(endsCtrl&&!hasSide){
        const auto stem=name.substr(0,name.size()-5);
        if(const auto* left=FindPopulatedOrFallback(stem+"_L_ctrl"))out.push_back(left);
        if(const auto* right=FindPopulatedOrFallback(stem+"_R_ctrl"))out.push_back(right);
        return;
      }
      if(!endsCtrl){
        if(const auto* exact=FindPopulatedOrFallback(name+"_ctrl")){out.push_back(exact);return;}
        if(const auto* left=FindPopulatedOrFallback(name+"_L_ctrl"))out.push_back(left);
        if(const auto* right=FindPopulatedOrFallback(name+"_R_ctrl"))out.push_back(right);
        return;
      }
    }else if(!endsCtrl&&name.rfind("mouth_",0)==0){
      if(const auto* exact=FindPopulatedOrFallback(name+"_ctrl"))out.push_back(exact);
    }
  }

  static void RestoreBoneTransform(Bone& bone) noexcept {
    if(!bone.before||!bone.applied)return;
    try {
      auto transform=bone.transform.Get();
      if(RuntimeShapes::Alive(transform)){
        const auto current=DirectFacePose::Current(transform);
        auto restored=current;
        const auto& applied=*bone.applied;
        const auto& before=*bone.before;
        if(std::equal(current.begin(),current.begin()+3,applied.begin()))
          std::copy_n(before.begin(),3,restored.begin());
        if(RuntimeBones::SameRotation({current[3],current[4],current[5],current[6]},
                                      {applied[3],applied[4],applied[5],applied[6]}))
          std::copy_n(before.begin()+3,4,restored.begin()+3);
        if(std::equal(current.begin()+7,current.end(),applied.begin()+7))
          std::copy_n(before.begin()+7,3,restored.begin()+7);
        if(restored!=current)RuntimeBones::Write(transform,restored);
      }
    }catch(const std::exception& error){Log("[GAME-FACE-GAP] restore direct bone=%s",error.what());}
    bone.before.reset();
    bone.applied.reset();
    bone.dirty=false;
  }

  void ApplyDirectClip(const Clip& clip,const EiemAnimationSamples::Data* data,double phase,uint64_t controlRev=0) {
    if(denseBones.empty())return;
    if(cachedClipPtr!=static_cast<const void*>(&clip)||
       cachedTrackCount!=clip.faceTracks.size()||cachedClipId!=clip.id||
       cachedControlRev!=controlRev){
      cachedClipPtr=static_cast<const void*>(&clip);
      cachedClipId=clip.id;
      cachedTrackCount=clip.faceTracks.size();
      cachedControlRev=controlRev;
      cachedControlGroups.clear();
      bonePrevHadScale.resize(denseBones.size(),uint8_t(0));
      for(size_t bi=0;bi<boneHasScaleDelta.size()&&bi<bonePrevHadScale.size();++bi)
        if(boneHasScaleDelta[bi])bonePrevHadScale[bi]=1;
      boneHasScaleDelta.assign(denseBones.size(),uint8_t(0));
      std::map<const Control*,size_t> ctrlToGroup;
      std::vector<const Control*> resolved;
      for(size_t tIdx=0;tIdx<clip.faceTracks.size();++tIdx){
        resolved.clear();
        ResolveControls(clip.faceTracks[tIdx].control,resolved);
        for(const auto* ctrl:resolved){
          auto [it,inserted]=ctrlToGroup.emplace(ctrl,cachedControlGroups.size());
          if(inserted){
            CachedControlGroup grp;
            grp.deltas.reserve(ctrl->deltas.size());
            for(const auto& delta:ctrl->deltas){
              if(auto dit=boneIdToDense.find(delta.boneId);dit!=boneIdToDense.end()){
                grp.deltas.push_back({dit->second,delta.offset});
                if(delta.offset.scale[0]!=0.f||delta.offset.scale[1]!=0.f||delta.offset.scale[2]!=0.f)
                  boneHasScaleDelta[dit->second]=1;
              }
            }
            if(grp.deltas.empty()){
              ctrlToGroup.erase(it);
              continue;
            }
            cachedControlGroups.push_back(std::move(grp));
          }
          cachedControlGroups[it->second].trackIndices.push_back(tIdx);
        }
      }
    }
    std::fill(scratchTouched.begin(),scratchTouched.end(),uint8_t(0));
    for(const auto& grp:cachedControlGroups){
      float wSum=0.f;
      for(size_t tIdx:grp.trackIndices){
        const double raw=EiemSampledAnimation::Sample(clip.FaceSamples(clip.faceTracks[tIdx],data),phase);
        if(std::isfinite(raw)&&raw>0.0)wSum+=float(raw);
      }
      const float w=std::clamp(wSum,0.f,1.f);
      if(w<=1e-5f)continue;
      for(const auto& d:grp.deltas){
        if(!scratchTouched[d.boneIndex]){
          scratchTouched[d.boneIndex]=1;
          scratchAcc[d.boneIndex]=FaceOffset{};
        }
        auto& dst=scratchAcc[d.boneIndex];
        for(size_t axis=0;axis<3;++axis){
          dst.position[axis]+=d.offset.position[axis]*w;
          dst.rotation[axis]+=d.offset.rotation[axis]*w;
          dst.scale[axis]+=d.offset.scale[axis]*w;
        }
      }
    }
    for(size_t bi=0;bi<denseBones.size();++bi){
      auto& bone=*denseBones[bi].second;
      auto transform=bone.transform.Get();
      if(!RuntimeShapes::Alive(transform))continue;
      const auto target=scratchTouched[bi]?ComposeFaceBone(bone.rest,scratchAcc[bi]):bone.restSample;
      if(bone.applied&&SameFaceSample(*bone.applied,target))continue;
      if(!bone.before)bone.before=bone.restSample;
      bone.applied=target;
      if(!bone.dirty){bone.dirty=true;dirtyBones.insert(denseBones[bi].first);}
      const bool needScale=(bi<boneHasScaleDelta.size()&&boneHasScaleDelta[bi])||
                           (bi<bonePrevHadScale.size()&&bonePrevHadScale[bi]);
      if(needScale){
        RuntimeBones::Write(transform,target);
        if(bi<bonePrevHadScale.size()&&!(bi<boneHasScaleDelta.size()&&boneHasScaleDelta[bi]))
          bonePrevHadScale[bi]=0;
      } else RuntimeBones::WriteLocalPosRot(transform,target);
    }
  }

  void Apply(void* core,const FaceLayerState& state,bool display=false,bool stableDisplayBase=false,bool displayPreservesPrevFrame=false) {
    if(bones.empty())return;
    if(!display&&core&&directFaceApi.complete)Call(directFaceApi.complete,core);
    using Mode=EiemControlProgram::FaceRule::Mode;
    static thread_local std::map<const Control*,float> activeOverrides,activeAdditives;
    static thread_local std::set<const Control*> clipOwnedOverrides;
    static thread_local std::vector<const Control*> resolved;
    activeOverrides.clear();
    activeAdditives.clear();
    clipOwnedOverrides.clear();
    uint32_t replacedParts=0;
    for(const auto& entry:state.entries){
      resolved.clear();
      ResolveControls(entry.control,resolved);
      for(const auto* ctrl:resolved){
        if(entry.mode==Mode::Additive){
          if(entry.weight<=0.f)continue;
          if(auto existing=activeOverrides.find(ctrl);existing!=activeOverrides.end())
            existing->second=std::clamp(existing->second+entry.weight,0.f,1.f);
          else
            activeAdditives[ctrl]=std::clamp(activeAdditives[ctrl]+entry.weight,0.f,1.f);
        }else{
          replacedParts|=ctrl->part;
          const float w=std::clamp(entry.weight,0.f,1.f);
          if(entry.fromClip&&clipOwnedOverrides.count(ctrl)){
            // Multiple clip channels falling back to the same target control (e.g. mouth_a_happy + mouth_a_normal)
            // sum smoothly and clamp to [0, 1] instead of alphabetically clobbering each other!
            activeOverrides[ctrl]=std::clamp(activeOverrides[ctrl]+w,0.f,1.f);
          }else{
            activeOverrides[ctrl]=w;
            if(entry.fromClip)clipOwnedOverrides.insert(ctrl);
            else clipOwnedOverrides.erase(ctrl);
          }
          activeAdditives.erase(ctrl);
        }
      }
    }
    static thread_local std::set<int> replacedBones;
    replacedBones.clear();
    if(state.fullReplace){
      for(const auto& [id,bone]:bones)replacedBones.insert(id);
    }else{
      if(replacedParts)for(const auto& [part,ids]:partBones)
        if((part&replacedParts)!=0)replacedBones.insert(ids.begin(),ids.end());
      for(const auto& [ctrl,weight]:activeOverrides)
        for(const auto& delta:ctrl->deltas)replacedBones.insert(delta.boneId);
    }
    static thread_local std::map<int,FaceOffset> overrideAcc,additiveAcc;
    overrideAcc.clear();
    additiveAcc.clear();
    const auto accumulate=[](FaceOffset& dst,const FaceOffset& src,float w){
      for(size_t axis=0;axis<3;++axis){
        dst.position[axis]+=src.position[axis]*w;
        dst.rotation[axis]+=src.rotation[axis]*w;
        dst.scale[axis]+=src.scale[axis]*w;
      }
    };
    for(const auto& [ctrl,weight]:activeOverrides){
      if(weight<=0.f)continue;
      for(const auto& delta:ctrl->deltas)accumulate(overrideAcc[delta.boneId],delta.offset,weight);
    }
    for(const auto& [ctrl,weight]:activeAdditives){
      for(const auto& delta:ctrl->deltas){
        if(replacedBones.count(delta.boneId))accumulate(overrideAcc[delta.boneId],delta.offset,weight);
        else accumulate(additiveAcc[delta.boneId],delta.offset,weight);
      }
    }
    if(!display&&!dirtyBones.empty()){
      for(auto it=dirtyBones.begin();it!=dirtyBones.end();){
        const int id=*it;
        if(replacedBones.count(id)||additiveAcc.count(id)){++it;continue;}
        if(auto found=bones.find(id);found!=bones.end())RestoreBoneTransform(found->second);
        it=dirtyBones.erase(it);
      }
    }else if(display&&displayPreservesPrevFrame&&!dirtyBones.empty()){
      for(auto it=dirtyBones.begin();it!=dirtyBones.end();){
        const int id=*it;
        if(replacedBones.count(id)||additiveAcc.count(id)){++it;continue;}
        if(auto found=bones.find(id);found!=bones.end()){
          auto& bone=found->second;
          auto transform=bone.transform.Get();
          if(RuntimeShapes::Alive(transform))try { RuntimeBones::Write(transform,ComposeFaceBone(bone.rest,FaceOffset{})); } catch(...){}
          bone.before.reset();bone.applied.reset();bone.dirty=false;
        }
        it=dirtyBones.erase(it);
      }
    }
    for(int id:replacedBones){
      auto found=bones.find(id);
      if(found==bones.end())continue;
      auto& bone=found->second;
      auto acc=overrideAcc.find(id);
      if(stableDisplayBase&&acc==overrideAcc.end()&&bone.applied)continue;
      auto transform=bone.transform.Get();
      if(!RuntimeShapes::Alive(transform))continue;
      const auto target=ComposeFaceBone(bone.rest,acc==overrideAcc.end()?FaceOffset{}:acc->second);
      if(!display){
        const auto current=DirectFacePose::Current(transform);
        if(!bone.applied||!SameFaceSample(current,*bone.applied))bone.before=current;
        if(bone.applied&&SameFaceSample(current,target)){if(!bone.dirty){bone.dirty=true;dirtyBones.insert(id);}continue;}
      }
      bone.applied=target;
      if(!bone.dirty){bone.dirty=true;dirtyBones.insert(id);}
      RuntimeBones::Write(transform,target);
    }
    for(const auto& [id,offset]:additiveAcc){
      auto found=bones.find(id);
      if(found==bones.end())continue;
      auto& bone=found->second;
      auto transform=bone.transform.Get();
      if(!RuntimeShapes::Alive(transform))continue;
      TransformSample basePose;
      if(display){
        basePose=displayPreservesPrevFrame?ComposeFaceBone(bone.rest,FaceOffset{}):DirectFacePose::Current(transform);
      }else{
        const auto current=DirectFacePose::Current(transform);
        if(!bone.before||!bone.applied||!SameFaceSample(current,*bone.applied))bone.before=current;
        basePose=*bone.before;
      }
      const auto target=ComposeAdditiveFaceBone(basePose,bone.rest,offset);
      bone.applied=target;
      if(!bone.dirty){bone.dirty=true;dirtyBones.insert(id);}
      RuntimeBones::Write(transform,target);
    }
  }

  void RestoreDisplayRest() noexcept {
    if(dirtyBones.empty())return;
    for(int id:dirtyBones)if(auto found=bones.find(id);found!=bones.end()){
      auto& bone=found->second;
      auto transform=bone.transform.Get();
      if(RuntimeShapes::Alive(transform))try { RuntimeBones::Write(transform,ComposeFaceBone(bone.rest,FaceOffset{})); } catch(...){}
      bone.before.reset();bone.applied.reset();bone.dirty=false;
    }
    dirtyBones.clear();
  }

  void Restore(void* core) noexcept {
    if(dirtyBones.empty())return;
    if(directFaceApi.complete&&CoreReady(core))try {
      Call(directFaceApi.complete,core);
    }catch(const std::exception& error){
      Log("[GAME-FACE-GAP] complete dynamic pose=%s",error.what());
      for(int id:dirtyBones)if(auto found=bones.find(id);found!=bones.end())found->second.dirty=false;
      dirtyBones.clear();
      return;
    }
    for(int id:dirtyBones)if(auto found=bones.find(id);found!=bones.end())RestoreBoneTransform(found->second);
    dirtyBones.clear();
  }
};

struct NativeFacePresets {
  struct ListAccess {
    void *field=nullptr,*items=nullptr,*size=nullptr;
    bool valueType=false;
    size_t elemSize=0,nameOffset=0,valueOffset=0;
    void *nameField=nullptr,*valueField=nullptr;
  };
  struct PresetData {
    bool isAnim=false;
    float duration=0;
    std::vector<std::pair<std::string,float>> staticControls;
    std::vector<std::pair<std::string,Ref>> curves;
  };
  struct Request {
    FullResourceReload::Lease lease;
    PresetData data;
    std::chrono::steady_clock::time_point started=std::chrono::steady_clock::now();
    bool ready=false,failed=false,retiring=false;
    int used=-1;
  };
  Ref emotionType,poseType,animType,scriptableType;
  void *exists=nullptr,*emotionPose=nullptr,*posePose=nullptr,*animDuration=nullptr,*curveEvaluate=nullptr;
  std::array<ListAccess,6> poseLists{},curveLists{};
  bool installed=false;
  std::map<std::string,Request> requests;

  static void* FindAnyClass(const char* name,void** assemblies,size_t count) {
    if(auto found=FindClass("Beyond.Gameplay.Core",name,assemblies,count))return found;
    if(auto found=FindClass("Beyond.Gameplay.View.SkeletalMorph",name,assemblies,count))return found;
    return FindClass("Beyond.Gameplay",name,assemblies,count);
  }

  static void* OptionalField(void* klass,const char* name) {
    for(unsigned d=0;klass&&d<32;++d,klass=il2cpp_class_get_parent(klass)){
      void* it=nullptr;
      while(auto f=il2cpp_class_get_fields(klass,&it)){
        auto n=il2cpp_field_get_name(f);
        if(n&&!std::strcmp(n,name)&&!(il2cpp_field_get_flags(f)&0x10))return f;
      }
    }
    return nullptr;
  }

  static ListAccess BindList(void* ownerClass,const char* fieldName,const char* valueFieldName,bool expectFloat) {
    ListAccess access;
    auto field=OptionalField(ownerClass,fieldName);
    if(!field)return access;
    auto listClass=il2cpp_class_from_type(il2cpp_field_get_type(field));
    if(!listClass)return access;
    void* elementClass=nullptr;
    if(auto items=OptionalField(listClass,"_items")){
      auto size=OptionalField(listClass,"_size");
      if(!size)return access;
      auto arrayClass=il2cpp_class_from_type(il2cpp_field_get_type(items));
      elementClass=arrayClass?il2cpp_class_get_element_class(arrayClass):nullptr;
      access.items=items;
      access.size=size;
    }else{
      elementClass=il2cpp_class_get_element_class(listClass);
    }
    if(!elementClass)return access;
    auto nameField=OptionalField(elementClass,"_ctrlName");
    if(!nameField)nameField=OptionalField(elementClass,"ctrlName");
    auto valField=OptionalField(elementClass,valueFieldName);
    if(!valField&&valueFieldName[0]=='_')valField=OptionalField(elementClass,valueFieldName+1);
    if(!nameField||!valField)return access;
    access.field=field;
    access.nameField=nameField;
    access.valueField=valField;
    access.valueType=FullResourceReload::InheritsClass(elementClass,"System","ValueType");
    if(access.valueType){
      uint32_t alignment=0;
      access.elemSize=il2cpp_class_value_size(elementClass,&alignment);
      access.nameOffset=il2cpp_field_get_offset(nameField)-2*sizeof(void*);
      access.valueOffset=il2cpp_field_get_offset(valField)-2*sizeof(void*);
      if(access.elemSize<sizeof(void*)||access.nameOffset+sizeof(void*)>access.elemSize||
         access.valueOffset+(expectFloat?sizeof(float):sizeof(void*))>access.elemSize)return {};
    }
    return access;
  }

  template<class Visitor>
  static void ForEachItem(void* owner,const ListAccess& access,const Visitor& visit) {
    if(!owner||!access.field)return;
    auto container=Ref::Make(ReadReference(owner,access.field),false);
    if(!container.Get())return;
    void* array=container.Get();
    size_t count=0;
    if(access.items){
      int listSize=0;
      il2cpp_field_get_value(container.Get(),access.size,&listSize);
      if(listSize<=0)return;
      auto backing=Ref::Make(ReadReference(container.Get(),access.items),false);
      if(!backing.Get())return;
      size_t capacity=0;
      if(!ArrayLength(backing.Get(),&capacity)||size_t(listSize)>capacity)return;
      count=size_t(listSize);
      array=backing.Get();
      if(access.valueType){
        const auto* bytes=static_cast<const char*>(array)+32;
        for(size_t i=0;i<count;++i){
          const auto* row=bytes+i*access.elemSize;
          void* namePtr=nullptr;
          if(!CopyRaw(row+access.nameOffset,&namePtr,sizeof(namePtr))||!namePtr)continue;
          visit(String(namePtr),row+access.valueOffset,true);
        }
      }else{
        for(size_t i=0;i<count;++i){
          void* item=nullptr;
          if(!CopyRaw(static_cast<const char*>(array)+32+i*sizeof(void*),&item,sizeof(item))||!item)continue;
          auto nameObj=ReadReference(item,access.nameField);
          if(!nameObj)continue;
          visit(String(nameObj),item,false);
        }
      }
      return;
    }
    if(!ArrayLength(array,&count)||!count)return;
    if(access.valueType){
      const auto* bytes=static_cast<const char*>(array)+32;
      for(size_t i=0;i<count;++i){
        const auto* row=bytes+i*access.elemSize;
        void* namePtr=nullptr;
        if(!CopyRaw(row+access.nameOffset,&namePtr,sizeof(namePtr))||!namePtr)continue;
        visit(String(namePtr),row+access.valueOffset,true);
      }
    }else{
      for(auto item:FullResourceReload::ReferenceArray(array)){
        if(!item)continue;
        auto nameObj=ReadReference(item,access.nameField);
        if(!nameObj)continue;
        visit(String(nameObj),item,false);
      }
    }
  }

  void Bind(void** assemblies,size_t count) {
    try {
      namespace R=FullResourceReload;
      auto manager=FindClass("Beyond.Resource","ResourceManager",assemblies,count);
      if(!manager||!R::api.load||!R::api.get||!R::api.done||!R::api.dispose)return;
      exists=Exact(manager,"CheckExists",{"System.String","Beyond.Resource.RootCategory"},"System.Boolean",true);
      if(!exists)return;
      auto scriptable=FindClass("UnityEngine","ScriptableObject",assemblies,count);
      if(scriptable)scriptableType=R::Type(scriptable);
      auto emotion=FindAnyClass("SkeletalMorphEmotionSO",assemblies,count);
      auto poseSo=FindAnyClass("SkeletalMorphPoseSO",assemblies,count);
      auto animSo=FindAnyClass("SkeletalMorphAnimSO",assemblies,count);
      void* poseClass=nullptr;
      if(emotion){
        emotionType=R::Type(emotion);
        emotionPose=OptionalField(emotion,"_pose");
        if(emotionPose)poseClass=il2cpp_class_from_type(il2cpp_field_get_type(emotionPose));
      }
      if(poseSo){
        poseType=R::Type(poseSo);
        posePose=OptionalField(poseSo,"_pose");
        if(!poseClass&&posePose)poseClass=il2cpp_class_from_type(il2cpp_field_get_type(posePose));
      }
      constexpr const char* poseNames[]={"_browValueL","_browValueR","_eyeValueL","_eyeValueR","_mouthValue","_otherValue"};
      if(poseClass)for(size_t i=0;i<poseLists.size();++i)
        poseLists[i]=BindList(poseClass,poseNames[i],"_value",true);
      constexpr const char* curveNames[]={"_browCurveL","_browCurveR","_eyeCurveL","_eyeCurveR","_mouthCurve","_otherCurve"};
      if(animSo&&api.curveClass){
        animType=R::Type(animSo);
        animDuration=OptionalField(animSo,"_duration");
        curveEvaluate=Exact(api.curveClass,"Evaluate",{"System.Single"},"System.Single",false);
        for(size_t i=0;i<curveLists.size();++i)
          curveLists[i]=BindList(animSo,curveNames[i],"_curve",false);
      }
      installed=bool(emotionPose||posePose||(animType.Get()&&curveEvaluate));
      Log("[GAME-FACE-PRESET-READY] emotion=%d pose=%d anim=%d",
          int(emotionPose!=nullptr),int(posePose!=nullptr),int(animType.Get()&&curveEvaluate));
    }catch(const std::exception& error){Log("[GAME-FACE-PRESET-GAP] install=%s",error.what());}
  }

  void Start(Request& request,const std::string& expression) {
    namespace R=FullResourceReload;
    auto normalized=R::NormalizeAssetPath(expression);
    std::vector<std::pair<std::string,void*>> candidates;
    const auto withAsset=[](std::string p){
      if(p.size()<6||p.compare(p.size()-6,6,".asset")!=0)p+=".asset";
      return p;
    };
    const std::string base="assets/beyond/dynamicassets/gamedata/skeletalmorph/skeletalmorphanim/";
    if(normalized.find('/')!=std::string::npos){
      auto path=withAsset(normalized);
      if(path.rfind("assets/",0)==0)candidates.emplace_back(path,scriptableType.Get());
      else{
        candidates.emplace_back(base+path,scriptableType.Get());
        candidates.emplace_back("assets/beyond/dynamicassets/gamedata/skeletalmorph/"+path,scriptableType.Get());
      }
    }else{
      const auto assetFile=withAsset(normalized);
      if(emotionType.Get())candidates.emplace_back(base+"emotion/"+assetFile,emotionType.Get());
      if(poseType.Get())candidates.emplace_back(base+"pose/"+assetFile,poseType.Get());
      if(animType.Get())candidates.emplace_back(base+"morphanimation/"+assetFile,animType.Get());
    }
    std::string selected;
    void* targetType=nullptr;
    for(const auto& [path,type]:candidates){
      if(!type)continue;
      auto name=Ref::Make(il2cpp_string_new(path.c_str()),false);
      void* args[]={name.Get(),R::api.rootCategory.Data()};
      if(!Scalar<unsigned char>(exists,nullptr,args))continue;
      selected=path;
      targetType=type;
      break;
    }
    Require(!selected.empty(),"native facial preset absent from current resource catalog: "+expression);
    request.lease.pathHash=R::Path(selected);
    void* args[]={R::Self(request.lease.pathHash,R::api.pathClass),targetType,R::api.rootCategory.Data(),R::api.priority.Data()};
    request.lease.handle=Ref::Make(Call(R::api.load,nullptr,args),false);
    Require(request.lease.handle.Get(),"native facial preset request unavailable: "+selected);
    Log("[GAME-FACE-PRESET] requested expr=%s path=%s",expression.c_str(),selected.c_str());
  }

  void ExtractPose(void* poseObj,PresetData& out) const {
    if(!poseObj)return;
    for(const auto& access:poseLists){
      ForEachItem(poseObj,access,[&](std::string name,const void* source,bool isValue){
        float value=0;
        if(isValue){if(!CopyRaw(source,&value,sizeof(value)))return;}
        else il2cpp_field_get_value(const_cast<void*>(source),access.valueField,&value);
        if(!name.empty()&&std::isfinite(value))out.staticControls.emplace_back(std::move(name),value);
      });
    }
  }

  void ExtractAnim(void* animObj,PresetData& out) const {
    out.isAnim=true;
    float duration=0;
    if(animDuration)il2cpp_field_get_value(animObj,animDuration,&duration);
    out.duration=(std::isfinite(duration)&&duration>0.f)?duration:0.f;
    for(const auto& access:curveLists){
      ForEachItem(animObj,access,[&](std::string name,const void* source,bool isValue){
        void* curvePtr=nullptr;
        if(isValue){if(!CopyRaw(source,&curvePtr,sizeof(curvePtr)))return;}
        else curvePtr=ReadReference(const_cast<void*>(source),access.valueField);
        if(!name.empty()&&curvePtr)out.curves.emplace_back(std::move(name),Ref::Make(curvePtr,false));
      });
    }
  }

  void Poll(Request& request,bool use) {
    namespace R=FullResourceReload;
    auto& lease=request.lease;
    if(lease.done||!lease.handle.Get())return;
    const auto self=R::Self(lease.handle,R::api.handleClass);
    if(!Scalar<unsigned char>(R::api.done,self))return;
    lease.done=true;
    if(!use)return;
    Require(!Scalar<unsigned char>(R::api.error,self),"native facial preset request failed");
    auto asset=Ref::Make(Call(R::api.get,self),false);
    Require(RuntimeShapes::Alive(asset.Get()),"native facial preset asset is null");
    auto klass=il2cpp_object_get_class(asset.Get());
    const auto className=klass&&il2cpp_class_get_name(klass)?std::string_view(il2cpp_class_get_name(klass)):std::string_view{};
    if(emotionPose&&(className=="SkeletalMorphEmotionSO"||R::InheritsClass(klass,"Beyond.Gameplay.Core","SkeletalMorphEmotionSO"))){
      ExtractPose(ReadReference(asset.Get(),emotionPose),request.data);
      request.ready=true;
      return;
    }
    if(posePose&&(className=="SkeletalMorphPoseSO"||R::InheritsClass(klass,"Beyond.Gameplay.Core","SkeletalMorphPoseSO"))){
      ExtractPose(ReadReference(asset.Get(),posePose),request.data);
      request.ready=true;
      return;
    }
    if(curveEvaluate&&(className=="SkeletalMorphAnimSO"||R::InheritsClass(klass,"Beyond.Gameplay.Core","SkeletalMorphAnimSO"))){
      ExtractAnim(asset.Get(),request.data);
      request.started=std::chrono::steady_clock::now();
      request.ready=true;
      return;
    }
    throw std::runtime_error("unsupported native facial preset asset type");
  }

  void Evaluate(const std::string& expression,float scale,int frame,
                FaceLayerState& state,EiemControlProgram::FaceRule::Mode mode) noexcept {
    if(expression.empty())return;
    auto [entry,inserted]=requests.try_emplace(expression);
    auto& request=entry->second;
    if(request.retiring)return;
    if(request.failed)return;
    request.used=frame;
    if(inserted&&!request.ready){
      if(!installed){request.failed=true;return;}
      try{Start(request,expression);}
      catch(const std::exception& error){
        request.failed=true;
        Log("[GAME-FACE-PRESET-GAP] expr=%s reason=%s",expression.c_str(),error.what());
        return;
      }
    }
    if(!request.ready){
      try{Poll(request,true);}
      catch(const std::exception& error){
        request.failed=true;
        if(request.lease.done){try{FullResourceReload::Dispose(request.lease);}catch(...){} request.lease={};}
        Log("[GAME-FACE-PRESET-GAP] expr=%s poll=%s",expression.c_str(),error.what());
        return;
      }
    }
    if(!request.ready){state.pendingPreset=true;return;}
    if(mode==EiemControlProgram::FaceRule::Mode::Replace)state.BeginReplacePreset();
    scale=std::clamp(scale,0.f,1.f);
    if(!request.data.isAnim){
      for(const auto& [ctrl,val]:request.data.staticControls)
        state.SetControl(ctrl,val*scale,mode);
      return;
    }
    if(!curveEvaluate)return;
    const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-request.started).count();
    float time=request.data.duration>0.f?float(std::fmod(std::max(0.0,elapsed),double(request.data.duration))):0.f;
    for(const auto& [ctrl,curve]:request.data.curves){
      auto curvePtr=curve.Get();
      if(!curvePtr)continue;
      try {
        void* args[]={&time};
        const auto val=Scalar<float>(curveEvaluate,curvePtr,args);
        if(std::isfinite(val))state.SetControl(ctrl,val*scale,mode);
      }catch(const std::exception&){break;}
    }
  }

  void RetireUnused(int frame,bool forceAll=false) noexcept {
    for(auto it=requests.begin();it!=requests.end();){
      auto item=it++;
      auto& request=item->second;
      if(!forceAll&&!request.retiring&&frame>=request.used&&frame-request.used<=60)continue;
      request.retiring=true;
      try {
        Poll(request,false);
        // Never dispose or erase an in-flight lease before done; keep retiring
        // it on subsequent ticks so FAssetProxyHandle never leaks.
        if(request.lease.handle.Get()&&!request.lease.done)continue;
        FullResourceReload::Dispose(request.lease);
        requests.erase(item);
      }catch(const std::exception& error){
        Log("[GAME-FACE-PRESET-GAP] release=%s",error.what());
        if(!request.lease.handle.Get()||request.lease.done)requests.erase(item);
      }
    }
  }
} presets;

void BindPresets(void** assemblies,size_t count) {presets.Bind(assemblies,count);}

struct PoseParts {
  void* core;
  std::optional<uint32_t> original;

  explicit PoseParts(void* object):core(object){}
  PoseParts(const PoseParts&)=delete;
  PoseParts& operator=(const PoseParts&)=delete;

  void Enable(uint32_t parts) {
    if(!parts)return;
    // Update copies this mask into the face jobs when it schedules them.
    auto before=Scalar<uint32_t>(api.getParts,core);
    auto enabled=before|parts;
    if(enabled==before)return;
    void* args[]={&enabled};
    Call(api.setParts,core,args);
    original=before;
  }

  ~PoseParts() {
    if(original)try {
      void* args[]={&*original};
      Call(api.setParts,core,args);
    } catch(const std::exception& error){Log("[GAME-FACE-GAP] restore part mask=%s",error.what());}
  }
};

struct Readback {
  struct Bone {Ref transform;int id;};
  struct Control {
    std::string name;
    std::vector<Bone> bones;
    Ref curve;
    int hash;
  };
  std::vector<Control> controls;
  int samples=0;
  float lastReport=-1;
  bool tailPending=false;
  float time=0;

  void Bind(void* core,void* avatar,void* names,const Clip::FaceTrack& authored) {
    if(!readbackApi.boneIndex||!names)return;
    try {
      const auto labels=FullResourceReload::ReferenceArray(names);
      const auto mappings=FullResourceReload::ReferenceArray(ReadReference(avatar,api.mappings),labels.size());
      const auto transforms=FullResourceReload::ReferenceArray(ReadReference(core,readbackApi.transforms));
      for(size_t i=0;i<labels.size();++i){
        if(!labels[i]||String(labels[i])!=authored.control||!mappings[i])continue;
        int hash=0;
        il2cpp_field_get_value(mappings[i],readbackApi.mappingHash,&hash);
        Control control{authored.control,{}, {},hash};
        auto bones=FullResourceReload::ReferenceArray(ReadReference(mappings[i],readbackApi.mappingBones));
        for(auto bone:bones){
          if(!bone)continue;
          int id=-1;
          il2cpp_field_get_value(bone,readbackApi.boneId,&id);
          if(id<0)continue;
          void* args[]={&id};
          const auto slot=Scalar<int>(readbackApi.boneIndex,core,args);
          if(slot<0||size_t(slot)>=transforms.size()||!RuntimeShapes::Alive(transforms[slot]))continue;
          control.bones.push_back({Ref::Make(transforms[slot],true),id});
          if(control.bones.size()==3)break;
        }
        controls.push_back(std::move(control));
        break;
      }
    } catch(const std::exception& error){
      Log("[GAME-FACE-READBACK] bind=%s",error.what());
    }
  }

  void Attach(const std::string& name,const Ref& curve) {
    for(auto& control:controls)if(control.name==name)control.curve=curve;
  }

  bool Begin(float current) {
    if(controls.empty()||samples>=10||std::abs(current-lastReport)<0.48f)return false;
    ++samples;
    time=lastReport=current;
    return true;
  }

  void Sample(void* core,const char* stage,bool solved) noexcept {
    try {
      std::map<int,float> weights;
      if(solved){
        using RuntimeShapes::Alive;
        Call(readbackApi.complete,core);
        const auto& array=readbackApi.morphs;
        const auto count=array.Length(core);
        void* buffer=nullptr;
        Require(CopyRaw(static_cast<char*>(core)+array.buffer,&buffer,sizeof(buffer))&&(!count||buffer),
                "facial readback native morph buffer missing");
        std::vector<unsigned char> values(size_t(count)*array.size);
        Require(!count||CopyRaw(buffer,values.data(),values.size()),"facial readback native morph buffer unreadable");
        for(int i=0;i<count;++i){
          auto row=values.data()+size_t(i)*array.size;
          int hash;
          float weight;
          std::memcpy(&hash,row+readbackApi.morphHash,sizeof(hash));
          std::memcpy(&weight,row+readbackApi.morphWeight,sizeof(weight));
          weights.try_emplace(hash,weight);
        }
        unsigned char crossFrame=0;
        il2cpp_field_get_value(core,readbackApi.crossFrame,&crossFrame);
        size_t bones=0;
        ArrayLength(ReadReference(core,readbackApi.transforms),&bones);
        const auto base=ReadReference(core,api.baseAnimator);
        const auto face=ReadReference(core,api.faceAnimator);
        const auto active=[&](void* animator){return Alive(animator)&&Scalar<unsigned char>(readbackApi.enabled,animator);};
        void* args[]={api.tracker.Data()};
        Log("[GAME-FACE-READBACK] core=%p stage=%s time=%.3f applyWeight=%.4f trackerActive=%d crossFrame=%d partMask=0x%X morphs=%d transformCount=%zu poseCount=%d baseAnimator=%p baseActive=%d faceAnimator=%p faceActive=%d",
            core,stage,time,Scalar<float>(readbackApi.weight,core),int(Scalar<unsigned char>(api.busy,core,args)),
            int(crossFrame),Scalar<uint32_t>(api.getParts,core),count,bones,
            readbackApi.bonePoses.Length(core),base,int(active(base)),face,int(active(face)));
      }
      for(const auto& control:controls){
        if(solved){
          void* args[]={&time};
          const auto curve=control.curve.Get();
          const auto weight=weights.find(control.hash);
          Log("[GAME-FACE-READBACK] core=%p stage=%s time=%.3f control=%s curve=%.5f nativeWeight=%.5f",
              core,stage,time,control.name.c_str(),curve?Scalar<float>(readbackApi.evaluate,curve,args):-2.f,
              weight==weights.end()?-2.f:weight->second);
        }
        for(const auto& bone:control.bones){
          auto transform=bone.transform.Get();
          if(!RuntimeShapes::Alive(transform))continue;
          const auto position=Scalar<std::array<float,3>>(readbackApi.position,transform);
          const auto rotation=Scalar<std::array<float,4>>(readbackApi.rotation,transform);
          Log("[GAME-FACE-READBACK] core=%p stage=%s time=%.3f control=%s bone=%d transform=%p pos=%.5f,%.5f,%.5f rot=%.5f,%.5f,%.5f,%.5f",
              core,stage,time,control.name.c_str(),bone.id,transform,position[0],position[1],position[2],
              rotation[0],rotation[1],rotation[2],rotation[3]);
        }
      }
    } catch(const std::exception& error){
      controls.clear();
      Log("[GAME-FACE-READBACK] stage=%s sample=%s",stage,error.what());
    }
  }
};

Ref NewObject(void* klass) {
  auto object=Ref::Make(il2cpp_object_new(klass),false);
  Require(object.Get(),"native facial curve allocation failed");
  return object;
}

Ref Curve(const std::vector<float>& samples,float duration) {
  auto keys=LinearKeys(samples,duration);
  auto array=Ref::Make(il2cpp_array_new(api.keyClass,keys.size()),false);
  Require(array.Get(),"native facial keyframe array allocation failed");
  std::memcpy(static_cast<char*>(array.Get())+32,keys.data(),keys.size()*sizeof(Keyframe));
  auto curve=NewObject(api.curveClass);
  void* args[]={array.Get()};
  Call(api.curveCtor,curve.Get(),args);
  return curve;
}

struct TrackPlayback {
  std::optional<std::pair<float,float>> applied;
  bool blocked=false;

  bool Available(void* core,FullResourceReload::NativeEnum& track) {
    void* args[]={track.Data()};
    return applied.has_value()||!Scalar<unsigned char>(api.busy,core,args);
  }

  bool Apply(void* core,void* clip,FullResourceReload::NativeEnum& track,float time,float weight) {
    if(applied==std::make_pair(time,weight))return false;
    float speed=0;
    void* args[]={clip,track.Data(),&weight,&time,&speed,api.single.Data()};
    Call(api.play,core,args);
    applied=std::make_pair(time,weight);
    blocked=false;
    return true;
  }

  void Stop(void* core,FullResourceReload::NativeEnum& track) noexcept {
    if(applied)try {
      if(CoreReady(core)){
        void* args[]={track.Data()};
        Call(api.stop,core,args);
      }
    } catch(const std::exception& error){Log("[GAME-FACE-GAP] stop=%s",error.what());}
    applied.reset();
    blocked=false;
  }
};

struct Pose {
  Ref core,avatar,clip;
  std::map<std::string,Ref> cachedClips;
  TrackPlayback base,transition;
  Readback readback;
  DirectFacePose direct;
  uint32_t partsMask=0;
  bool directEnabled=false;

  void Restore() noexcept {
    auto object=core.Get();
    direct.Restore(object);
    directEnabled=false;
    base.Stop(object,api.tracker);
    transition.Stop(object,api.transitionTracker);
    clip={};
    readback={};
    partsMask=0;
  }

  void Build(void* object,void* source,const Clip& authored,const EiemAnimationSamples::Data* data,
             const std::vector<const Clip::FaceTrack*>& tracks,bool useDirect,const std::set<void*>& authoredBones) {
    if(core.Get()!=object||avatar.Get()!=source){
      cachedClips.clear();
      core=Ref::Make(object,true);
      avatar=Ref::Make(source,true);
    }
    auto names=Ref::Make(ReadReference(source,api.controlNames),false);
    std::map<std::string,uint32_t> available;
    if(names.Get()){
      const auto labels=FullResourceReload::ReferenceArray(names.Get());
      const auto mappings=FullResourceReload::ReferenceArray(ReadReference(source,api.mappings),labels.size());
      for(size_t i=0;i<labels.size();++i){
        if(!labels[i]||!mappings[i])continue;
        uint32_t part=0;
        il2cpp_field_get_value(mappings[i],api.mappingPart,&part);
        available.try_emplace(String(labels[i]),part);
      }
    }
    std::array<std::vector<const Clip::FaceTrack*>,5> matched;
    auto duration=float(authored.duration);
    std::string key=authored.id;
    auto append=[&](const void* bytes,size_t size){key.append(static_cast<const char*>(bytes),size);};
    append(&duration,sizeof(duration));
    key.push_back(char(authored.clipClock));
    if(authored.sampleSource)key+=authored.sampleSource->identity;
    size_t count=0;
    std::set<std::string> controls;
    for(auto track:tracks) {
      const auto mapping=available.find(track->control);
      if(mapping==available.end())continue;
      Require(controls.insert(track->control).second,"multiple tracks target the same native facial control");
      matched[Part(track->control)].push_back(track);
      partsMask|=mapping->second;
      key.push_back('\0');
      key+=track->control;
      append(&track->channel,sizeof(track->channel));
      if(!authored.sampleSource)append(track->samples.data(),track->samples.size()*sizeof(float));
      ++count;
    }
    Log("[GAME-FACE-BIND] core=%p clip=%s matched=%zu authored=%zu avatarControls=%zu parts=0x%X",
        object,authored.id.c_str(),count,tracks.size(),available.size(),partsMask);
    directEnabled=useDirect;
    if(count==0)return;
    if(useDirect)try {direct.Build(object,source,authored,tracks,authoredBones);}
    catch(const std::exception& error){direct={};Log("[GAME-FACE-GAP] direct pose=%s",error.what());}
    if(readbackApi.boneIndex){
      const char* watched[]={"eye_thinkcloseeyes_a_L_ctrl","eye_thinkcloseeyes_a_R_ctrl","mouth_a_normal_ctrl"};
      for(auto name:watched)for(auto track:tracks)
        if(track->control==name)readback.Bind(object,source,names.Get(),*track);
    }
    if(auto found=cachedClips.find(key);found!=cachedClips.end()&&readback.controls.empty()){clip=found->second;return;}

    auto native=NewObject(api.clipClass);
    Call(api.clipCtor,native.Get());
    auto label=Ref::Make(il2cpp_string_new(authored.id.c_str()),false);
    Require(label.Get(),"could not allocate facial curve label");
    il2cpp_field_set_value_object(native.Get(),api.clipName,label.Get());
    il2cpp_field_set_value(native.Get(),api.duration,&duration);
    unsigned char additive=!authored.clipClock,overrideClip=authored.clipClock,pauseBlink=authored.clipClock;
    il2cpp_field_set_value(native.Get(),api.additive,&additive);
    il2cpp_field_set_value(native.Get(),api.overrideClip,&overrideClip);
    il2cpp_field_set_value(native.Get(),api.pauseBlink,&pauseBlink);
    for(size_t i=0;i<matched.size();++i)if(!matched[i].empty()){
      auto list=NewObject(api.listClass);
      int capacity=int(matched[i].size());
      void* capacityArgs[]={&capacity};
      Call(api.listCtor,list.Get(),capacityArgs);
      for(auto track:matched[i]){
        auto curve=Curve(authored.FaceSamples(*track,data),duration);
        readback.Attach(track->control,curve);
        auto value=NewObject(api.curveDataClass);
        Call(api.curveDataCtor,value.Get());
        auto name=Ref::Make(il2cpp_string_new(track->control.c_str()),false);
        Require(name.Get(),"could not allocate facial control label");
        il2cpp_field_set_value_object(value.Get(),api.control,name.Get());
        il2cpp_field_set_value_object(value.Get(),api.curve,curve.Get());
        void* args[]={value.Get()};
        Call(api.listAdd,list.Get(),args);
      }
      il2cpp_field_set_value_object(native.Get(),api.lists[i],list.Get());
    }
    constexpr size_t kMaxCachedFaceClips=16;
    while(cachedClips.size()>=kMaxCachedFaceClips){
      auto victim=cachedClips.begin();
      if(victim->first==key&&cachedClips.size()>1)++victim;
      cachedClips.erase(victim);
    }
    clip=cachedClips.insert_or_assign(std::move(key),std::move(native)).first->second;
  }

  void Apply(void* object,const Clip& authored,double phase,double next,double blend) {
    if(!clip.Get())return;
    if(!base.Available(object,api.tracker)){
      if(!base.blocked)Log("[GAME-FACE-GAP] clip=%s tracker=DefaultEx2 is occupied",authored.id.c_str());
      base.blocked=true;
      return;
    }
    const auto duration=float(authored.duration);
    const auto time=[&](double value){
      return std::min(float(std::clamp(value,0.0,1.0)*duration),std::nextafter(duration,0.0f));
    };
    const bool first=!base.applied;
    const auto crossfade=blend>0&&transition.Available(object,api.transitionTracker);
    if(crossfade)transition.Apply(object,clip.Get(),api.transitionTracker,time(next),float(blend));
    else transition.Stop(object,api.transitionTracker);
    base.Apply(object,clip.Get(),api.tracker,time(phase),crossfade?1.0f-float(blend):1.0f);
    if(first)Log("[GAME-FACE-PLAY] core=%p clip=%s time=%.3f",object,authored.id.c_str(),time(phase));
  }
};

#ifndef EIEM_DIRECT_FACE_BOX_DEFINED
struct DirectFacePoseBox {
  std::shared_ptr<DynamicDirectFacePose> impl;
  void Clear() noexcept;
  bool HasDirty() const noexcept;
  void Restore(void* core) noexcept;
};
#define EIEM_DIRECT_FACE_BOX_DEFINED 1
#endif
void DirectFacePoseBox::Clear() noexcept {
  if(impl)impl->Clear();
}
bool DirectFacePoseBox::HasDirty() const noexcept {
  return impl&&!impl->dirtyBones.empty();
}
void DirectFacePoseBox::Restore(void* core) noexcept {
  if(impl)impl->Restore(core);
}
} // namespace GameFaceAnimation
} // namespace Entry
