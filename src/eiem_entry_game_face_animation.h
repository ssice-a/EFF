#pragma once

namespace GameFaceAnimation {
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using Clip=EiemDirectory::ShapeAnimation;

constexpr const char* parts[]={"browCurveL","browCurveR","eyeCurveL","eyeCurveR","mouthCurve"};
size_t Part(const std::string& control) {
  if(control.rfind("mouth_",0)==0)return 4;
  const auto suffix=std::string_view(control).substr(control.size()>7?control.size()-7:0);
  const bool left=suffix=="_L_ctrl",right=suffix=="_R_ctrl";
  Require(left||right,"facial control does not identify a side");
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

using FaceVector=std::array<float,3>;
using EiemAuthorBoneAnimation::Rotation;
using EiemAuthorBoneAnimation::TransformSample;

struct FaceOffset {FaceVector position{},rotation{},scale{};};

TransformSample ComposeFaceBone(const FaceOffset& base,const FaceOffset& offset) {
  // Avatar rotations use Maya Euler angles in degrees. Match the Blender preview.
  constexpr float halfRadians=0.00872664626f;
  const auto x=(base.rotation[0]+offset.rotation[0])*halfRadians;
  const auto y=-(base.rotation[1]+offset.rotation[1])*halfRadians;
  const auto z=-(base.rotation[2]+offset.rotation[2])*halfRadians;
  using EiemAuthorBoneAnimation::Multiply;
  const auto q=Multiply(Multiply({0,0,std::sin(z),std::cos(z)},{0,std::sin(y),0,std::cos(y)}),
                        {std::sin(x),0,0,std::cos(x)});
  return {base.position[0]+offset.position[0],base.position[1]+offset.position[1],base.position[2]+offset.position[2],
          q[0],q[1],q[2],q[3],
          base.scale[0]+offset.scale[0],base.scale[1]+offset.scale[1],base.scale[2]+offset.scale[2]};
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
    const auto p=Scalar<FaceVector>(directFaceApi.position,transform);
    const auto r=Scalar<Rotation>(directFaceApi.rotation,transform);
    const auto s=Scalar<FaceVector>(directFaceApi.scale,transform);
    return {p[0],p[1],p[2],r[0],r[1],r[2],r[3],s[0],s[1],s[2]};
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
    if(!bones.empty()&&core)try {
      if(Scalar<unsigned char>(api.ready,core))Call(directFaceApi.complete,core);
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
      if(core&&Scalar<unsigned char>(api.ready,core)){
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
} // namespace GameFaceAnimation
