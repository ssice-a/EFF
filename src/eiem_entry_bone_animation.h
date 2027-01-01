#pragma once
namespace Entry {

namespace RuntimeGameBones {
namespace DisplayPose {
void* InstalledNativeBones(void* renderer) noexcept;
}
void Register(void*,const RuntimeControls::Spec&,const EiemAuthorBoneAnimation::Skeleton&,
              const std::vector<std::string>&,const std::set<std::string>&,bool,void* = nullptr);
void RegisterAnchors(void*,void*);
void RefreshAnchors(const std::set<std::string>&);
void RegisterModFaceOwner(void*,const std::string&) noexcept;
bool HasModFaceRenderer(void*) noexcept;
void Forget(void*) noexcept;
}

namespace RuntimeGlobalCloth {
void CompleteMasterJob() noexcept;
}

namespace RuntimeClothLayers {
void Register(void* renderer, const RuntimeControls::Spec& spec,
              const EiemAuthorBoneAnimation::Skeleton* skeleton,
              const std::vector<std::string>& palette,
              const std::shared_ptr<const EiemClothLayers::Document>& doc);
void Forget(void* renderer) noexcept;
void RefreshControls() noexcept;
}

namespace RuntimeBones {
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using EiemAuthorBoneAnimation::Rotation;
using EiemAuthorBoneAnimation::RotationRetarget;
using EiemAuthorBoneAnimation::TransformSample;
using EiemShapeAnimation::BoneTarget;

struct PoseSample {
  int frame=-1;
  unsigned sampled=0;
  void* source=nullptr;
  Rotation rotation{};
  std::array<float,3> position{},scale{};
};
struct LiveRotation {
  Ref source;
  RotationRetarget mapping;
  std::optional<Rotation> applied;
  std::optional<EiemControlProgram::BonePoseRule> pose;
  std::optional<TransformSample> poseApplied;
  Rotation sourceRest{};
  std::vector<double> inputs;
  uint64_t checkedRevision=UINT64_MAX;
  uint64_t checkedPointerRev=UINT64_MAX;
  bool reported=false;
  void* sourceIdentity=nullptr;
  std::shared_ptr<PoseSample> sample;
};

struct Bone {
  Ref transform;
  Ref anchorGo;
  void* anchorGoKey = nullptr;
  std::string package;
  BoneTarget target;
  TransformSample rest;
  std::optional<TransformSample> applied;
  size_t consumers = 0;
  bool failed = false;
  std::optional<LiveRotation> live;
};
struct DrivenGroup {
  Ref anchorGo;
  std::vector<std::pair<void*,Bone*>> poseBones;
  std::vector<std::pair<void*,Bone*>> liveRetargets;
};
std::map<void*,Bone> bones;
std::unordered_set<void*> ownedTransforms;
std::unordered_map<void*,Bone*> drivenByTransform;
std::unordered_map<void*,DrivenGroup> drivenByAnchor;
uint64_t ownershipRevision = 0;
std::map<void*,std::vector<void*>> renderers;
size_t liveCount = 0;
std::map<void*,Bone*> poseBones;
std::map<void*,std::weak_ptr<PoseSample>> poseSamples;
int lastPoseFrame=-1;
uint8_t lastPosePassMask=0;

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
bool OwnsTransformFast(void* tr) noexcept {
  return tr && ownedTransforms.count(tr) != 0;
}

#ifndef EIEM_RUNTIME_BONES_METHODS_DEFINED
struct Methods {
  void *parent = nullptr, *position = nullptr, *rotation = nullptr, *scale = nullptr;
  void *getRotation = nullptr;
  void *getPosition = nullptr, *getScale = nullptr;
  // Optional zero-boxing direct UnityEngine.Transform icalls (gracefully fall back to Call/Scalar if absent).
  void (*setLocalPosIcall)(void*, const float*) = nullptr;
  void (*setLocalRotIcall)(void*, const float*) = nullptr;
  void (*setLocalScaleIcall)(void*, const float*) = nullptr;
  void (*setLocalPosRotIcall)(void*, const float*, const float*) = nullptr;
  void (*getLocalPosIcall)(void*, float*) = nullptr;
  void (*getLocalRotIcall)(void*, float*) = nullptr;
  void (*getLocalScaleIcall)(void*, float*) = nullptr;
  void (*getWorldPosIcall)(void*, float*) = nullptr;
  void (*setWorldPosIcall)(void*, const float*) = nullptr;
  void (*getWorldRotIcall)(void*, float*) = nullptr;
  void (*setWorldRotIcall)(void*, const float*) = nullptr;
  void (*setWorldPosRotIcall)(void*, const float*, const float*) = nullptr;
  void* (*getParentIcall)(void*) = nullptr;
};
#endif
Methods methods;
void BindMethods() {
  if(methods.parent)return;
  auto klass=RuntimeShapes::api.transformClass;
  Methods next;
  next.parent=Exact(klass,"get_parent",{},"UnityEngine.Transform",false);
  next.position=Exact(klass,"set_localPosition",{"UnityEngine.Vector3"},"System.Void",false);
  next.rotation=Exact(klass,"set_localRotation",{"UnityEngine.Quaternion"},"System.Void",false);
  next.scale=Exact(klass,"set_localScale",{"UnityEngine.Vector3"},"System.Void",false);
  Require(next.parent&&next.position&&next.rotation&&next.scale,"author bone Transform API absent");
  if(il2cpp_resolve_icall){
    next.setLocalPosIcall=(void(*)(void*,const float*))il2cpp_resolve_icall("UnityEngine.Transform::set_localPosition_Injected(UnityEngine.Vector3&)");
    next.setLocalRotIcall=(void(*)(void*,const float*))il2cpp_resolve_icall("UnityEngine.Transform::set_localRotation_Injected(UnityEngine.Quaternion&)");
    next.setLocalScaleIcall=(void(*)(void*,const float*))il2cpp_resolve_icall("UnityEngine.Transform::set_localScale_Injected(UnityEngine.Vector3&)");
    next.setLocalPosRotIcall=(void(*)(void*,const float*,const float*))il2cpp_resolve_icall("UnityEngine.Transform::SetLocalPositionAndRotation_Injected(UnityEngine.Vector3&,UnityEngine.Quaternion&)");
    next.getLocalPosIcall=(void(*)(void*,float*))il2cpp_resolve_icall("UnityEngine.Transform::get_localPosition_Injected(UnityEngine.Vector3&)");
    next.getLocalRotIcall=(void(*)(void*,float*))il2cpp_resolve_icall("UnityEngine.Transform::get_localRotation_Injected(UnityEngine.Quaternion&)");
    next.getLocalScaleIcall=(void(*)(void*,float*))il2cpp_resolve_icall("UnityEngine.Transform::get_localScale_Injected(UnityEngine.Vector3&)");
    next.getWorldPosIcall=(void(*)(void*,float*))il2cpp_resolve_icall("UnityEngine.Transform::get_position_Injected(UnityEngine.Vector3&)");
    next.setWorldPosIcall=(void(*)(void*,const float*))il2cpp_resolve_icall("UnityEngine.Transform::set_position_Injected(UnityEngine.Vector3&)");
    next.getWorldRotIcall=(void(*)(void*,float*))il2cpp_resolve_icall("UnityEngine.Transform::get_rotation_Injected(UnityEngine.Quaternion&)");
    next.setWorldRotIcall=(void(*)(void*,const float*))il2cpp_resolve_icall("UnityEngine.Transform::set_rotation_Injected(UnityEngine.Quaternion&)");
    next.setWorldPosRotIcall=(void(*)(void*,const float*,const float*))il2cpp_resolve_icall("UnityEngine.Transform::SetPositionAndRotation_Injected(UnityEngine.Vector3&,UnityEngine.Quaternion&)");
    next.getParentIcall=(void*(*)(void*))il2cpp_resolve_icall("UnityEngine.Transform::GetParent()");
    Log("[BONE-TRANSFORM-FAST] setLPR=%d setLP=%d setLR=%d setLS=%d getLP=%d getLR=%d getLS=%d getWP=%d setWP=%d getWR=%d setWR=%d setWPR=%d parent=%d",
        int(next.setLocalPosRotIcall!=nullptr),int(next.setLocalPosIcall!=nullptr),int(next.setLocalRotIcall!=nullptr),
        int(next.setLocalScaleIcall!=nullptr),int(next.getLocalPosIcall!=nullptr),int(next.getLocalRotIcall!=nullptr),
        int(next.getLocalScaleIcall!=nullptr),int(next.getWorldPosIcall!=nullptr),int(next.setWorldPosIcall!=nullptr),
        int(next.getWorldRotIcall!=nullptr),int(next.setWorldRotIcall!=nullptr),int(next.setWorldPosRotIcall!=nullptr),
        int(next.getParentIcall!=nullptr));
  }
  methods=next;
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void WriteLocalPosRot(void* transform,const float* pos,const float* rot) {
  if(methods.setLocalPosRotIcall){
    methods.setLocalPosRotIcall(transform,pos,rot);
    return;
  }
  if(methods.setLocalPosIcall&&methods.setLocalRotIcall){
    methods.setLocalPosIcall(transform,pos);
    methods.setLocalRotIcall(transform,rot);
    return;
  }
  float pBuf[3]={pos[0],pos[1],pos[2]};
  float rBuf[4]={rot[0],rot[1],rot[2],rot[3]};
  void* args[]={pBuf};
  Call(methods.position,transform,args);
  args[0]=rBuf;Call(methods.rotation,transform,args);
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void WriteLocalPosRot(void* transform,const TransformSample& sample) {
  WriteLocalPosRot(transform,sample.data(),sample.data()+3);
}

inline void WriteLocalPosition(void* transform,const float* pos) {
  if(methods.setLocalPosIcall){methods.setLocalPosIcall(transform,pos);return;}
  float pBuf[3]={pos[0],pos[1],pos[2]};
  void* args[]={pBuf};
  Call(methods.position,transform,args);
}

inline void WriteLocalScale(void* transform,const float* scale) {
  if(methods.setLocalScaleIcall){methods.setLocalScaleIcall(transform,scale);return;}
  float sBuf[3]={scale[0],scale[1],scale[2]};
  void* args[]={sBuf};
  Call(methods.scale,transform,args);
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void Write(void* transform,const TransformSample& sample) {
  WriteLocalPosRot(transform,sample.data(),sample.data()+3);
  if(methods.getLocalScaleIcall&&methods.setLocalScaleIcall){
    float cur[3];
    methods.getLocalScaleIcall(transform,cur);
    if(std::abs(cur[0]-sample[7])>1e-5f||std::abs(cur[1]-sample[8])>1e-5f||std::abs(cur[2]-sample[9])>1e-5f)
      methods.setLocalScaleIcall(transform,sample.data()+7);
    return;
  }
  WriteLocalScale(transform,sample.data()+7);
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void WriteRotation(void* transform, Rotation rotation) {
  if(methods.setLocalRotIcall){methods.setLocalRotIcall(transform,rotation.data());return;}
  void* args[] = {rotation.data()};
  Call(methods.rotation, transform, args);
}

inline std::array<float,3> ReadLocalPos(void* transform,void* fallbackMethod=nullptr) {
  if(methods.getLocalPosIcall){
    std::array<float,3> out{};
    methods.getLocalPosIcall(transform,out.data());
    return out;
  }
  return RuntimeShapes::Scalar<std::array<float,3>>(fallbackMethod?fallbackMethod:methods.getPosition,transform);
}

inline Rotation ReadLocalRot(void* transform,void* fallbackMethod=nullptr) {
  if(methods.getLocalRotIcall){
    Rotation out{};
    methods.getLocalRotIcall(transform,out.data());
    return out;
  }
  return RuntimeShapes::Scalar<Rotation>(fallbackMethod?fallbackMethod:methods.getRotation,transform);
}

#if defined(EIEM_SPLIT_TU_BUILD)
std::array<float,3> ReadLocalScale(void* transform,void* fallbackMethod) {
#else
inline std::array<float,3> ReadLocalScale(void* transform,void* fallbackMethod=nullptr) {
#endif
  if(methods.getLocalScaleIcall){
    std::array<float,3> out{};
    methods.getLocalScaleIcall(transform,out.data());
    return out;
  }
  return RuntimeShapes::Scalar<std::array<float,3>>(fallbackMethod?fallbackMethod:methods.getScale,transform);
}

inline TransformSample ReadLocalPose(void* transform,void* fbPos,void* fbRot,void* fbScale) {
  TransformSample pose{};
  if(methods.getLocalPosIcall&&methods.getLocalRotIcall&&methods.getLocalScaleIcall){
    methods.getLocalPosIcall(transform,pose.data());
    methods.getLocalRotIcall(transform,pose.data()+3);
    methods.getLocalScaleIcall(transform,pose.data()+7);
    return pose;
  }
  const auto p=ReadLocalPos(transform,fbPos);
  const auto r=ReadLocalRot(transform,fbRot);
  const auto s=ReadLocalScale(transform,fbScale);
  std::copy(p.begin(),p.end(),pose.begin());
  std::copy(r.begin(),r.end(),pose.begin()+3);
  std::copy(s.begin(),s.end(),pose.begin()+7);
  return pose;
}

inline TransformSample Read(void* transform) {
  return ReadLocalPose(transform,methods.getPosition,methods.getRotation,methods.getScale);
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
std::array<float,3> ReadWorldPos(void* transform,void* fallbackMethod) {
  if(methods.getWorldPosIcall){
    std::array<float,3> out{};
    methods.getWorldPosIcall(transform,out.data());
    return out;
  }
  return RuntimeShapes::Scalar<std::array<float,3>>(fallbackMethod,transform);
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
Rotation ReadWorldRot(void* transform,void* fallbackMethod) {
  if(methods.getWorldRotIcall){
    Rotation out{};
    methods.getWorldRotIcall(transform,out.data());
    return out;
  }
  return RuntimeShapes::Scalar<Rotation>(fallbackMethod,transform);
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void WriteWorldPosRot(void* transform,const std::array<float,3>& pos,const Rotation& rot,
                             void* fbPos,void* fbRot) {
  if(methods.setWorldPosRotIcall){
    methods.setWorldPosRotIcall(transform,pos.data(),rot.data());
    return;
  }
  if(methods.setWorldPosIcall&&methods.setWorldRotIcall){
    methods.setWorldPosIcall(transform,pos.data());
    methods.setWorldRotIcall(transform,rot.data());
    return;
  }
  auto p=pos;auto r=rot;
  void* args[]={p.data()};Call(fbPos,transform,args);
  args[0]=r.data();Call(fbRot,transform,args);
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void WriteWorldRot(void* transform,const Rotation& rot,void* fbRot) {
  if(methods.setWorldRotIcall){methods.setWorldRotIcall(transform,rot.data());return;}
  auto r=rot;void* args[]={r.data()};Call(fbRot,transform,args);
}

#if defined(EIEM_SPLIT_TU_BUILD)
void* ReadParent(void* transform,void* fallbackMethod) {
#else
inline void* ReadParent(void* transform,void* fallbackMethod=nullptr) {
#endif
  if(methods.getParentIcall)return methods.getParentIcall(transform);
  return Call(fallbackMethod?fallbackMethod:methods.parent,transform);
}
void WritePose(Bone& bone,void* transform,const EiemControlProgram::BonePoseRule::Values& values,
               const Rotation* tracked=nullptr,bool forceWrite=false);

Rotation RestRotation(const Bone& bone) {
  return {bone.rest[3], bone.rest[4], bone.rest[5], bone.rest[6]};
}

bool SameRotation(const Rotation& a, const Rotation& b) {
  const auto sign = a[0]*b[0] + a[1]*b[1] + a[2]*b[2] + a[3]*b[3] < 0 ? -1.f : 1.f;
  for (size_t i = 0; i < a.size(); ++i)
    if (std::abs(a[i] - sign*b[i]) > 1e-6f) return false;
  return true;
}

void* SkeletonAnchor(void* target, const EiemAuthorBoneAnimation::Node& node) {
  size_t levels = node.path.empty() ? 0 : size_t(std::count(node.path.begin(), node.path.end(), '/')) + 1;
  while (levels--) {
    Require(RuntimeShapes::Alive(target), "retarget target ancestry retired: " + node.path);
    target = Call(methods.parent, target);
  }
  Require(RuntimeShapes::Alive(target), "retarget skeleton anchor absent: " + node.path);
  return target;
}

EiemAuthorBoneAnimation::RetargetRoutes ReadRoutes(void* anchor, const RuntimeControls::Spec& spec,
    const EiemAuthorBoneAnimation::Skeleton& skeleton) {
  const auto prefix = EiemAuthorBoneAnimation::RetargetRoutePrefix(EiemComposedPackage::Name(spec.package, spec.skeleton));
  const auto& api = FullResourceReload::api;
  Require(api.childCount && api.getChild, "retarget prefab child APIs absent");
  const auto count = RuntimeShapes::Scalar<int>(api.childCount, anchor);
  std::string encoded;
  for (int i = count; i-- > 0;) {
    void* args[] = {&i};
    auto child = Call(api.getChild, anchor, args);
    if (!RuntimeShapes::Alive(child)) continue;
    auto label = String(Call(RuntimeShapes::api.name, child));
    if (label.compare(0, prefix.size(), prefix) != 0) continue;
    Require(encoded.empty(), "multiple retarget bindings on one skeleton anchor");
    encoded = std::move(label);
  }
  if (encoded.empty()) return {};
  return EiemAuthorBoneAnimation::DecodeRetargetRoutes(std::string_view(encoded).substr(prefix.size()), skeleton);
}

Ref ResolveSource(void* anchor, const EiemAuthorBoneAnimation::LocalBoneRoute& route) {
  const auto& api = FullResourceReload::api;
  auto source = anchor;
  for (auto ordinal : route) {
    Require(ordinal < RuntimeShapes::Scalar<int>(api.childCount, source), "retarget source ordinal absent");
    void* args[] = {&ordinal};
    auto child = Call(api.getChild, source, args);
    Require(RuntimeShapes::Alive(child) && Call(methods.parent, child) == source,
            "retarget source outside its local hierarchy");
    source = child;
  }
  return Ref::Make(source, false);
}

void Forget(void* renderer) noexcept {
  RuntimeClothLayers::Forget(renderer);
  RuntimeGameBones::Forget(renderer);
  auto found=renderers.find(renderer);
  if(found==renderers.end())return;
  for(auto key:found->second){
    auto bone=bones.find(key);
    if(bone==bones.end())continue;
    if(--bone->second.consumers)continue;
    try{
      auto transform=bone->second.transform.Get();
      if(bone->second.live&&bone->second.live->poseApplied&&RuntimeShapes::Alive(transform))
        WritePose(bone->second,transform,EiemControlProgram::BonePoseRule::Rest);
      else if(bone->second.live && bone->second.live->applied && RuntimeShapes::Alive(transform))
        WriteRotation(transform, RestRotation(bone->second));
      else if(bone->second.applied&&RuntimeShapes::Alive(transform))Write(transform,bone->second.rest);
    }catch(const std::exception& error){
      Log("[BONE-ANIMATION-RELEASE-GAP] reason=%s",error.what());
    }
    if (bone->second.live) {
      auto& live=*bone->second.live;
      drivenByTransform.erase(key);
      if(auto gIt=drivenByAnchor.find(bone->second.anchorGoKey);gIt!=drivenByAnchor.end()){
        auto& vec=live.pose?gIt->second.poseBones:gIt->second.liveRetargets;
        vec.erase(std::remove_if(vec.begin(),vec.end(),[&](const auto& item){return item.first==key;}),vec.end());
        if(gIt->second.poseBones.empty()&&gIt->second.liveRetargets.empty())drivenByAnchor.erase(gIt);
      }
      if(live.pose){
        poseBones.erase(key);
        if(live.sample.use_count()==1)poseSamples.erase(live.sourceIdentity);
      }else --liveCount;
    }
    ownedTransforms.erase(key);
    ++ownershipRevision;
    bones.erase(bone);
  }
  renderers.erase(found);
}

void BindPalette(void* renderer,const RuntimeControls::Spec& spec,
                 const EiemAuthorBoneAnimation::Skeleton& skeleton,const std::vector<std::string>& palette,
                 const std::set<std::string>& animatedPaths,const EiemControlProgram::Program* program) {
    auto used=EiemAuthorBoneAnimation::AuthorBoneClosure(skeleton,{palette.begin(),palette.end()});
    std::map<std::string,size_t> indices;
    const auto driven = [&](size_t i) {
      return skeleton.retargets.count(i) || animatedPaths.count(skeleton.nodes[i].path);
    };
    bool hasAnimatedBone=false;
    for(size_t i=0;i<used.size();++i)if(used[i]){
      indices.emplace(skeleton.nodes[i].path,i);
      hasAnimatedBone=hasAnimatedBone||driven(i);
    }
    if(!hasAnimatedBone)return;
    BindMethods();
    void* nativeBones=RuntimeGameBones::DisplayPose::InstalledNativeBones(renderer);
    auto array=nativeBones?Ref::Make(nativeBones,false):Ref::Make(Call(RuntimeShapes::api.bones,renderer),false);
    auto expected=palette.size();
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
    size_t actual=0;
    if(ArrayLength(array.Get(),&actual)&&actual==expected+2) {
      auto attached=RuntimeShapes::SourceMesh(renderer);
      // MeshCloth extends the authored palette with skin-root and render
      // Transform slots. The original authored slot indices are preserved.
      if(RuntimeShapes::BindingMesh(renderer,attached)!=attached)expected=actual;
    }
#endif
    auto slots=FullResourceReload::ReferenceArray(array.Get(),expected);
    std::map<size_t,Ref> targets;
    for(size_t slot=0;slot<palette.size();++slot){
      auto index=indices.find(palette[slot]);
      if(index==indices.end())continue;
      auto transform=slots[slot];
      for(auto i=int32_t(index->second);i>=0;i=skeleton.nodes[size_t(i)].parent){
        const auto& node=skeleton.nodes[size_t(i)];
        Require(RuntimeShapes::Alive(transform),"author bone instance retired: "+node.path);
        if(!node.source&&!node.path.empty())
          Require(String(Call(RuntimeShapes::api.name,transform))==node.path.substr(node.path.find_last_of('/')+1),
                  "author bone instance path differs: "+node.path);
        if(node.source)break;
        auto existing=targets.find(size_t(i));
        if(existing!=targets.end()){
          Require(existing->second.Get()==transform,"author bone slot shares a different parent: "+node.path);
          break;
        }
        if(driven(size_t(i)))targets.emplace(size_t(i),Ref::Make(transform,false));
        if(node.parent>=0)transform=Call(methods.parent,transform);
      }
    }
    auto& keys=renderers[renderer];keys.reserve(targets.size());
    std::map<void*,EiemAuthorBoneAnimation::RetargetRoutes> routes;
    for(auto& entry:targets){
      const auto& node=skeleton.nodes[entry.first];
      auto transform=entry.second.Get();
      BoneTarget target{spec.skeleton,node.path};
      auto found=bones.find(transform);
      if(found==bones.end()){
        std::optional<LiveRotation> live;
        Ref anchorGo;
        void* anchorGoKey=nullptr;
        auto mapping = skeleton.retargets.find(entry.first);
        if (mapping != skeleton.retargets.end()) {
          try {
            const auto pose=skeleton.poseTargets.count(entry.first)!=0;
            if (!pose&&!methods.getRotation)
              methods.getRotation = Exact(RuntimeShapes::api.transformClass, "get_localRotation", {},
                                          "UnityEngine.Quaternion", false);
            Require(pose||methods.getRotation, "retarget local rotation API absent");
            auto anchor = SkeletonAnchor(transform, node);
            if (RuntimeShapes::api.rendererGameObject && RuntimeShapes::Alive(anchor)) {
              try {
                if (auto ago = Call(RuntimeShapes::api.rendererGameObject, anchor); RuntimeShapes::Alive(ago)) {
                  anchorGo = Ref::Make(ago, true);
                  anchorGoKey = ago;
                }
              } catch (...) {}
            }
            auto foundRoutes = routes.find(anchor);
            if(foundRoutes==routes.end())foundRoutes=routes.emplace(anchor,ReadRoutes(anchor,spec,skeleton)).first;
            auto route = foundRoutes->second.find(entry.first);
            Require(route!=foundRoutes->second.end(), "no unique native Mesh palette source in the assembled prefab");
            live.emplace(LiveRotation{ResolveSource(anchor,route->second),mapping->second,{}});
            if(pose){
              Require(program,"bone pose program absent");
              const auto rule=std::find_if(program->bonePoses.begin(),program->bonePoses.end(),[&](const auto& value){
                return value.skeleton==spec.skeleton&&value.target==node.path;
              });
              Require(rule!=program->bonePoses.end(),"bone pose binding absent");
              const auto klass=RuntimeShapes::api.transformClass;
              if(rule->planeTrack)Require(Call(methods.parent,live->source.Get())==Call(methods.parent,transform),
                "track plane source and target instances have different parents");
              if(rule->ReadsRotation()&&!methods.getRotation)
                methods.getRotation=Exact(klass,"get_localRotation",{},"UnityEngine.Quaternion",false);
              if(rule->ReadsPosition()&&!methods.getPosition)
                methods.getPosition=Exact(klass,"get_localPosition",{},"UnityEngine.Vector3",false);
              if((rule->reads&0x70)&&!methods.getScale)
                methods.getScale=Exact(klass,"get_localScale",{},"UnityEngine.Vector3",false);
              Require((!rule->ReadsRotation()||methods.getRotation)&&
                      (!rule->ReadsPosition()||methods.getPosition)&&
                      (!(rule->reads&0x70)||methods.getScale),"bone pose source Transform API absent");
              live->pose=*rule;
              live->sourceRest=EiemAuthorBoneAnimation::Normalize(skeleton.nodes[mapping->second.source].rotation);
              live->inputs.resize(rule->InputCount()+rule->parameters.size());
              live->sourceIdentity=live->source.Get();
              Require(RuntimeShapes::Alive(live->sourceIdentity),"bone pose source retired during binding");
              auto& cached=poseSamples[live->sourceIdentity];
              live->sample=cached.lock();
              if(!live->sample)cached=live->sample=std::make_shared<PoseSample>();
            }
          } catch (const std::exception& error) {
            Log("[BONE-RETARGET-BIND-GAP] package=%s part=%s target=%s reason=%s",
                spec.package.c_str(), spec.part.c_str(), node.path.c_str(), error.what());
            continue;
          }
        }
        TransformSample rest;
        std::copy(node.position.begin(),node.position.end(),rest.begin());
        std::copy(node.rotation.begin(),node.rotation.end(),rest.begin()+3);
        std::copy(node.scale.begin(),node.scale.end(),rest.begin()+7);
        found=bones.emplace(transform,Bone{std::move(entry.second),anchorGo,anchorGoKey,spec.package,std::move(target),rest,
                                          {},0,false,std::move(live)}).first;
        ownedTransforms.insert(transform);
        ++ownershipRevision;
        if (found->second.live) {
          drivenByTransform.emplace(transform,&found->second);
          auto& grp=drivenByAnchor[anchorGoKey];
          if(!grp.anchorGo.handle&&anchorGo.handle)grp.anchorGo=anchorGo;
          if(found->second.live->pose){
            poseBones.emplace(transform,&found->second);
            grp.poseBones.emplace_back(transform,&found->second);
          }else{
            ++liveCount;
            grp.liveRetargets.emplace_back(transform,&found->second);
          }
        }
      }else Require(found->second.package==spec.package&&found->second.target==target,
                    "author bone instance has competing Mod or Skeleton ownership: "+node.path);
      keys.push_back(transform);
      ++found->second.consumers;
    }
}

void Register(void* renderer,const RuntimeControls::Spec& spec) {
  if(RuntimeShapes::Alive(renderer)&&RuntimeControls::modFaceRules.count(spec.package)!=0){
    RuntimeGameBones::RegisterModFaceOwner(renderer,spec.package);
  }
  if(renderers.count(renderer))return;
  try{
    if(!RuntimeShapes::Alive(renderer)||RuntimeShapes::RendererKind(renderer)!=137)return;
    auto resources=DemandLoadingProbe::CurrentInstalledGeneration();
    if(!resources)return;
    auto author=resources->authors.find(spec.package);
    if(author==resources->authors.end())return;
    auto& catalog=*author->second->catalog;
    const EiemAuthorBoneAnimation::Skeleton emptySkeleton;
    auto skeleton=spec.skeleton.empty()?nullptr:catalog.GetSkeleton(spec.skeleton);
    const std::set<std::string> noPaths;
    const auto* paths = &noPaths;
    const auto* gamePaths = &noPaths;
    bool face=false;
    auto player = RuntimeControls::animations.find(spec.package);
    if (player != RuntimeControls::animations.end()) {
      auto found = player->second.bonePaths.find(spec.skeleton);
      if (found != player->second.bonePaths.end()) paths = &found->second;
      auto game = player->second.gameBonePaths.find(spec.skeleton);
      if (game != player->second.gameBonePaths.end()) gamePaths = &game->second;
      face=player->second.faceSkeletons.count(spec.skeleton)!=0;
    }
    const auto hasGameShapes=[&](const auto& controls){return player!=RuntimeControls::animations.end()&&
      std::any_of(controls.begin(),controls.end(),[&](const auto& shape){
        return player->second.gameShapeVariables.count(shape.second)!=0;
      });};
    const bool gameShapes=hasGameShapes(spec.controls)||hasGameShapes(spec.sourceShapes);
    const bool hasClothLayers=catalog.HasClothLayers(spec.skeleton);
    if(paths->empty()&&gamePaths->empty()&&!face&&!gameShapes&&spec.gameSkeleton.empty()&&
       !hasClothLayers&&(!skeleton||skeleton->retargets.empty()))return;
    const auto palette=skeleton?catalog.BonePalette(spec.part):std::vector<std::string>{};
    if(hasClothLayers)try {
      auto clothDoc=catalog.GetClothLayers(spec.skeleton);
      RuntimeClothLayers::Register(renderer,spec,skeleton.get(),palette,clothDoc);
    } catch(const std::exception& error) {
      Log("[CLOTH-LAYERS-LOAD-GAP] package=%s part=%s reason=%s",spec.package.c_str(),spec.part.c_str(),error.what());
    }
    if(!gamePaths->empty()||face||gameShapes||!spec.gameSkeleton.empty())try {
      RuntimeGameBones::Register(renderer,spec,skeleton?*skeleton:emptySkeleton,palette,*gamePaths,face);
    } catch(const std::exception& error) {
      RuntimeGameBones::Forget(renderer);
      Log("[GAME-ANIMATION-BIND-GAP] package=%s part=%s reason=%s",spec.package.c_str(),spec.part.c_str(),error.what());
    }
    if(skeleton&&(!paths->empty()||!skeleton->retargets.empty())){
      const auto owner=RuntimeControls::controlOwners.find(spec.package);
      BindPalette(renderer,spec,*skeleton,palette,*paths,
                  owner==RuntimeControls::controlOwners.end()?nullptr:owner->second->program.get());
    }
  }catch(const std::exception& error){
    Forget(renderer);
    Log("[BONE-ANIMATION-BIND-GAP] package=%s part=%s reason=%s",spec.package.c_str(),spec.part.c_str(),error.what());
  }
}

void RefreshControls(const std::set<std::string>& packages) {
  PhysicsRuntime::ClearStalePackageWeightPolicies(packages);
  RuntimeClothLayers::RefreshControls();
  // Always forget renderers whose package was removed or disabled by appearance toggle,
  // and re-register surviving renderers whose package changed on F10!
  std::vector<void*> deadRenderers;
  for(const auto& [r,keys]:renderers){
    if(!RuntimeShapes::Alive(r)){deadRenderers.push_back(r);continue;}
    for(void* k:keys){
      auto bIt=bones.find(k);
      if(bIt!=bones.end()&&(!RuntimeControls::controlOwners.count(bIt->second.package)||
         RuntimeControls::disabledAppearanceMods.count(bIt->second.package))){
        deadRenderers.push_back(r);
        break;
      }
    }
  }
  for(void* r:deadRenderers)Forget(r);

  for(auto& row:RuntimeShapes::bound){
    auto& binding=row.second;
    if(!binding.modelReady)continue;
    auto renderer=binding.renderer.Get();
    if(renderer!=row.first)continue;
    auto spec=RuntimeControls::FindPartSpec(binding.marker);
    if(!spec||RuntimeControls::disabledAppearanceMods.count(spec->package)){
      if(renderers.count(renderer)||RuntimeGameBones::HasModFaceRenderer(renderer))Forget(renderer);
      continue;
    }
    if(!packages.count(spec->package))continue;
    Forget(renderer);
    Register(renderer,*spec);
  }
  RuntimeGameBones::RefreshAnchors(packages);
}

void WritePose(Bone& bone,void* transform,const EiemControlProgram::BonePoseRule::Values& values,
               const Rotation* tracked,bool forceWrite) {
  auto& live=*bone.live;
  const auto& rule=*live.pose;
  auto next=bone.rest;
  const auto scalar=[](double value){
    Require(std::isfinite(value)&&std::abs(value)<=FLT_MAX,"bone pose exceeds Transform range");
    return float(value);
  };
  if(tracked) {
    std::copy(tracked->begin(),tracked->end(),next.begin()+3);
  }else if(values[0]!=0) {
    const auto rotation=EiemAuthorBoneAnimation::ParentRotationOffset(RestRotation(bone),rule.targetAxis,values[0]);
    std::copy(rotation.begin(),rotation.end(),next.begin()+3);
  }
  for(size_t i=0;i<3;++i){
    next[i]=scalar(double(next[i])+values[i+1]);
    next[i+7]=scalar(double(next[i+7])*values[i+4]);
    Require(next[i+7]!=0,"bone pose produces zero scale");
  }
  const auto previous=live.poseApplied.value_or(bone.rest);
  if(!forceWrite&&previous==next)return;
  live.poseApplied=next;
  const bool posChanged=forceWrite?(bool(rule.writes&0x0e)||!std::equal(next.begin(),next.begin()+3,previous.begin()))
                                  :!std::equal(next.begin(),next.begin()+3,previous.begin());
  const bool rotChanged=forceWrite?(bool(rule.planeTrack)||bool(rule.writes&1)||!std::equal(next.begin()+3,next.begin()+7,previous.begin()+3))
                                  :!std::equal(next.begin()+3,next.begin()+7,previous.begin()+3);
  const bool scaleChanged=forceWrite?(bool(rule.writes&0x70)||!std::equal(next.begin()+7,next.end(),previous.begin()+7))
                                    :!std::equal(next.begin()+7,next.end(),previous.begin()+7);
  if(posChanged&&rotChanged)WriteLocalPosRot(transform,next.data(),next.data()+3);
  else if(posChanged)WriteLocalPosition(transform,next.data());
  else if(rotChanged)WriteRotation(transform,{next[3],next[4],next[5],next[6]});
  if(scaleChanged)WriteLocalScale(transform,next.data()+7);
  if(next==bone.rest)live.poseApplied.reset();
  else if(!live.reported){
    live.reported=true;
    Log("[BONE-POSE-ACTIVE] package=%s rule=%s",bone.package.c_str(),rule.id.c_str());
  }
}

void ApplyBonePoses(int frame,bool postPass) noexcept {
  const uint8_t passBit=postPass?2u:1u;
  if(poseBones.empty()||(lastPoseFrame==frame&&(lastPosePassMask&passBit)))return;
  if(lastPoseFrame!=frame){lastPoseFrame=frame;lastPosePassMask=0;}
  lastPosePassMask|=passBit;
  const int sampleKey=(frame<<1)|int(postPass);
  const bool enabled=!RuntimeControls::panel.modsHidden&&!RuntimeControls::panel.stopping;
  bool completedClothJob=false;
  // Per-frame small package revision cache avoids repeated std::map<std::string> lookups when
  // dozens of author mods each drive 10-30 custom bones.
  struct PkgRevSlot { const std::string* pkg=nullptr; uint64_t rev=0; const EiemVariables* vals=nullptr; };
  std::array<PkgRevSlot,16> pkgCache{};
  size_t pkgCacheCount=0;
  auto lookupPkgRev=[&](const std::string& pkg,const EiemVariables*& outVals) -> uint64_t {
    for(size_t i=0;i<pkgCacheCount;++i){
      if(*pkgCache[i].pkg==pkg){outVals=pkgCache[i].vals;return pkgCache[i].rev;}
    }
    const uint64_t rev=RuntimeControls::StateRevision(pkg);
    outVals=nullptr;
    if(pkgCacheCount<pkgCache.size())pkgCache[pkgCacheCount++]={&pkg,rev,nullptr};
    return rev;
  };
  auto getEffective=[&](const std::string& pkg) -> const EiemVariables& {
    for(size_t i=0;i<pkgCacheCount;++i){
      if(*pkgCache[i].pkg==pkg){
        if(!pkgCache[i].vals)pkgCache[i].vals=&RuntimeControls::EffectiveValues(pkg);
        return *pkgCache[i].vals;
      }
    }
    return RuntimeControls::EffectiveValues(pkg);
  };
  for(const auto& [anchorKey,grp]:drivenByAnchor){
    if(grp.poseBones.empty())continue;
    // Skip entire inactive/pooled/hidden character in O(1) (~5ns icall) when mods are enabled,
    // and invalidate cached poseApplied so pool reactivation always writes fresh transforms.
    if(enabled&&anchorKey&&grp.anchorGo.handle){
      void* ago=grp.anchorGo.Get();
      if(RuntimeShapes::Alive(ago)&&!RuntimeShapes::ActiveInHierarchy(ago)){
        for(const auto& [id,bone]:grp.poseBones)if(bone&&bone->live)bone->live->poseApplied.reset();
        continue;
      }
    }
    for(const auto& [identity,bone]:grp.poseBones){
      if(bone->failed)continue;
      auto& live=*bone->live;
      auto target=bone->transform.Get();
      try {
        if(target!=identity||!RuntimeShapes::Alive(target)){
          bone->failed=true;
          continue;
        }
        if(!RuntimeControls::controlOwners.count(bone->package)||
           RuntimeControls::disabledAppearanceMods.count(bone->package)){
          if(live.poseApplied)WritePose(*bone,target,EiemControlProgram::BonePoseRule::Rest);
          continue;
        }
        const auto& rule=*live.pose;
        using Phase=EiemControlProgram::BonePosePhase;
        if(enabled){
          if(rule.phase==Phase::PreCloth&&postPass)continue;
          if(rule.phase==Phase::PostCloth&&!postPass)continue;
          if(postPass&&(rule.phase==Phase::PostCloth||rule.phase==Phase::Both)&&!completedClothJob){
            RuntimeGlobalCloth::CompleteMasterJob();
            completedClothJob=true;
          }
        }
        auto& sample=*live.sample;
        if(sample.frame!=sampleKey){
          sample.frame=sampleKey;
          sample.sampled=0;
          const auto source=enabled?live.source.Get():nullptr;
          sample.source=RuntimeShapes::Alive(source)?source:nullptr;
        }
        if(!sample.source){
          WritePose(*bone,target,EiemControlProgram::BonePoseRule::Rest);
          continue;
        }
        const bool forceWrite=postPass&&(rule.phase==Phase::PostCloth||rule.phase==Phase::Both);
        if(!rule.parameters.empty()){
          const EiemVariables* cachedVals=nullptr;
          const uint64_t pkgRev=lookupPkgRev(bone->package,cachedVals);
          const uint64_t ptrRev=(rule.pointerTokenMask==0u)?0u
                                :(rule.pointerTokenMask==1u)?RuntimePointer::MouseRevision()
                                :(rule.pointerTokenMask==2u)?RuntimePointer::InteractRevision()
                                                            :RuntimePointer::Revision();
          if(live.checkedRevision!=pkgRev||live.checkedPointerRev!=ptrRev){
            const auto& values=cachedVals?*cachedVals:getEffective(bone->package);
            const auto offset=rule.InputCount();
            for(size_t i=0;i<rule.parameters.size();++i){
              const auto& pName=rule.parameters[i];
              if(EiemPointerInteract::IsPointerOrInteractToken(pName))
                live.inputs[offset+i]=RuntimePointer::ReadToken(pName);
              else if(auto vIt=values.find(pName);vIt!=values.end())
                live.inputs[offset+i]=vIt->second;
            }
            live.checkedRevision=pkgRev;
            live.checkedPointerRev=ptrRev;
          }
        }
        size_t index=0;
        if(rule.ReadsRotation()){
          if(!(sample.sampled&1)){
            sample.rotation=ReadLocalRot(sample.source);
            sample.sampled|=1;
          }
          if(rule.reads&1)live.inputs[index++]=EiemAuthorBoneAnimation::SignedTwistDegrees(
            sample.rotation,live.sourceRest,rule.sourceAxis);
        }
        const auto read=[&](size_t first,bool isPos,std::array<float,3>& value){
          if(!(sample.sampled&(1u<<first))){
            value=isPos?ReadLocalPos(sample.source):ReadLocalScale(sample.source);
            for(auto component:value)Require(std::isfinite(component),"bone pose source is nonfinite");
            sample.sampled|=1u<<first;
          }
          for(size_t axis=0;axis<value.size();++axis)if(rule.reads&(1u<<(first+axis))){
            live.inputs[index++]=value[axis];
          }
        };
        if(rule.ReadsPosition())read(1,true,sample.position);
        if(rule.reads&0x70)read(4,false,sample.scale);
        const bool condTrue=rule.condition->EvaluateSlots(live.inputs);
        if(rule.planeTrack){
          const auto rest=RestRotation(*bone);
          const auto rotation=condTrue?rule.planeTrack->Apply(
            sample.rotation,sample.position,rest,{bone->rest[0],bone->rest[1],bone->rest[2]},
            rule.influence->EvaluateSlots(live.inputs)):rest;
          WritePose(*bone,target,EiemControlProgram::BonePoseRule::Rest,&rotation,condTrue&&forceWrite);
        }else if(!condTrue){
          WritePose(*bone,target,EiemControlProgram::BonePoseRule::Rest,nullptr,false);
        }else{
          WritePose(*bone,target,rule.Evaluate(live.inputs),nullptr,forceWrite);
        }
      }catch(const std::exception& error){
        try { if(RuntimeShapes::Alive(target))WritePose(*bone,target,EiemControlProgram::BonePoseRule::Rest); }catch(...){}
        bone->failed=true;
        Log("[BONE-POSE-WRITE-GAP] package=%s rule=%s reason=%s",
            bone->package.c_str(),live.pose->id.c_str(),error.what());
      }
    }
  }
}

bool HasExplicitPostClothPoseBones() noexcept {
  for (const auto& [id, bone] : poseBones) {
    if (!bone || bone->failed || !bone->live || !bone->live->pose) continue;
    const auto ph = bone->live->pose->phase;
    if (ph == EiemControlProgram::BonePosePhase::PostCloth || ph == EiemControlProgram::BonePosePhase::Both) {
      return true;
    }
  }
  return false;
}

void ApplyLiveToDisplay(const std::function<void*(void*)>& resolveTarget,
                        std::set<void*>& keyedSources,
                        std::vector<void*>* displayBoneCache = nullptr,
                        uint64_t* displayCacheRev = nullptr,
                        const std::function<void(const std::function<void(void*)>&)>& forEachDisplaySource = nullptr,
                        bool postClothPass = false) noexcept {
  if (drivenByTransform.empty() || !RuntimeShapes::managedAlive) return;
  try { BindMethods(); } catch (...) { return; }

  // Per-DisplayPose cached driven-bone subset: O(driven_bones_on_THIS_actor) per frame,
  // completely independent of how many other author mods are loaded in the scene!
  static thread_local std::vector<void*> fallbackSources;
  std::vector<void*>* activeSources = nullptr;
  if (displayBoneCache && displayCacheRev && forEachDisplaySource) {
    if (*displayCacheRev != ownershipRevision) {
      displayBoneCache->clear();
      forEachDisplaySource([&](void* src) {
        if (drivenByTransform.count(src)) displayBoneCache->push_back(src);
      });
      *displayCacheRev = ownershipRevision;
    }
    activeSources = displayBoneCache;
  } else {
    fallbackSources.clear();
    fallbackSources.reserve(drivenByTransform.size());
    for (const auto& [src, _bp] : drivenByTransform) fallbackSources.push_back(src);
    activeSources = &fallbackSources;
  }
  if (activeSources->empty()) return;

  // Per-character source Transform read cache: if 16 skirt/sleeve drivers share 1 source bone,
  // ReadLocalRot/Pos/Scale is invoked AT MOST ONCE instead of 16 times!
  struct DispSrcSample {
    void* tr = nullptr;
    unsigned sampled = 0;
    Rotation rot{};
    std::array<float, 3> pos{}, scale{};
  };
  std::array<DispSrcSample, 16> srcSamples{};
  size_t srcSampleCount = 0;
  auto getSrcSample = [&](void* dispSrc) -> DispSrcSample& {
    for (size_t i = 0; i < srcSampleCount; ++i) {
      if (srcSamples[i].tr == dispSrc) return srcSamples[i];
    }
    if (srcSampleCount < srcSamples.size()) {
      srcSamples[srcSampleCount] = {dispSrc, 0, {}, {}, {}};
      return srcSamples[srcSampleCount++];
    }
    srcSamples[0] = {dispSrc, 0, {}, {}, {}};
    return srcSamples[0];
  };

  for (void* sourceTarget : *activeSources) {
    auto bIt = drivenByTransform.find(sourceTarget);
    if (bIt == drivenByTransform.end()) continue;
    Bone* bonePtr = bIt->second;
    if (!bonePtr || bonePtr->failed || !bonePtr->live) continue;
    auto dispTarget = resolveTarget(sourceTarget);
    if (!RuntimeShapes::Alive(dispTarget)) continue;
    auto srcSource = bonePtr->live->source.Get();
    auto dispSource = RuntimeShapes::Alive(srcSource) ? resolveTarget(srcSource) : nullptr;
    if (!RuntimeShapes::Alive(dispSource)) continue;

    if (!bonePtr->live->pose) {
      if (!methods.getRotation && !methods.getLocalRotIcall) continue;
      if (!methods.rotation && !methods.setLocalRotIcall) continue;
      try {
        auto& sm = getSrcSample(dispSource);
        if (!(sm.sampled & 1)) { sm.rot = ReadLocalRot(dispSource); sm.sampled |= 1; }
        WriteRotation(dispTarget, EiemAuthorBoneAnimation::RetargetRotation(bonePtr->live->mapping, sm.rot));
        keyedSources.insert(sourceTarget);
      } catch (...) {}
      continue;
    }

    try {
      auto& live = *bonePtr->live;
      const auto& rule = *live.pose;
      using Phase = EiemControlProgram::BonePosePhase;
      if (!postClothPass && rule.phase == Phase::PostCloth) continue;
      if (postClothPass && rule.phase == Phase::PreCloth) continue;
      auto& inputs = live.inputs;
      if (!rule.parameters.empty()) {
        const uint64_t pkgRev = RuntimeControls::StateRevision(bonePtr->package);
        const uint64_t ptrRev = (rule.pointerTokenMask == 0u) ? 0u
                              : (rule.pointerTokenMask == 1u) ? RuntimePointer::MouseRevision()
                              : (rule.pointerTokenMask == 2u) ? RuntimePointer::InteractRevision()
                                                              : RuntimePointer::Revision();
        if (live.checkedRevision != pkgRev || live.checkedPointerRev != ptrRev) {
          const auto& values = RuntimeControls::EffectiveValues(bonePtr->package);
          const auto offset = rule.InputCount();
          for (size_t i = 0; i < rule.parameters.size(); ++i) {
            const auto& pName = rule.parameters[i];
            if (EiemPointerInteract::IsPointerOrInteractToken(pName))
              inputs[offset + i] = RuntimePointer::ReadToken(pName);
            else if (auto vIt = values.find(pName); vIt != values.end())
              inputs[offset + i] = vIt->second;
          }
          live.checkedRevision = pkgRev;
          live.checkedPointerRev = ptrRev;
        }
      }
      auto& sm = getSrcSample(dispSource);
      size_t idx = 0;
      if (rule.ReadsRotation()) {
        if (!methods.getRotation && !methods.getLocalRotIcall) continue;
        if (!(sm.sampled & 1)) { sm.rot = ReadLocalRot(dispSource); sm.sampled |= 1; }
        if (rule.reads & 1) {
          inputs[idx++] = EiemAuthorBoneAnimation::SignedTwistDegrees(
              sm.rot, live.sourceRest, rule.sourceAxis);
        }
      }
      if (rule.ReadsPosition()) {
        if (!methods.getPosition && !methods.getLocalPosIcall) continue;
        if (!(sm.sampled & 2)) { sm.pos = ReadLocalPos(dispSource); sm.sampled |= 2; }
        for (size_t a = 0; a < 3; ++a)
          if (rule.reads & (1u << (1 + a))) inputs[idx++] = sm.pos[a];
      }
      if (rule.reads & 0x70) {
        if (!methods.getScale && !methods.getLocalScaleIcall) continue;
        if (!(sm.sampled & 4)) { sm.scale = ReadLocalScale(dispSource); sm.sampled |= 4; }
        for (size_t a = 0; a < 3; ++a)
          if (rule.reads & (1u << (4 + a))) inputs[idx++] = sm.scale[a];
      }
      auto outPose = bonePtr->rest;
      if (rule.planeTrack) {
        const auto restRot = RestRotation(*bonePtr);
        const auto tracked = rule.condition->EvaluateSlots(inputs)
                                 ? rule.planeTrack->Apply(
                                       sm.rot, sm.pos, restRot,
                                       {bonePtr->rest[0], bonePtr->rest[1], bonePtr->rest[2]},
                                       rule.influence->EvaluateSlots(inputs))
                                 : restRot;
        std::copy(tracked.begin(), tracked.end(), outPose.begin() + 3);
      } else {
        const auto vals = rule.Evaluate(inputs);
        if (vals[0] != 0.0) {
          const auto rot = EiemAuthorBoneAnimation::ParentRotationOffset(
              RestRotation(*bonePtr), rule.targetAxis, vals[0]);
          std::copy(rot.begin(), rot.end(), outPose.begin() + 3);
        }
        bool valid = true;
        for (size_t a = 0; a < 3; ++a) {
          const double p = double(outPose[a]) + vals[a + 1];
          const double s = double(outPose[a + 7]) * vals[a + 4];
          if (!std::isfinite(p) || !std::isfinite(s) ||
              std::abs(p) > FLT_MAX || s == 0.0 || std::abs(s) > FLT_MAX) {
            valid = false;
            break;
          }
          outPose[a] = float(p);
          outPose[a + 7] = float(s);
        }
        if (!valid) continue;
      }
      if (rule.writes & 0x70) Write(dispTarget, outPose);
      else WriteLocalPosRot(dispTarget, outPose);
      keyedSources.insert(sourceTarget);
    } catch (...) {}
  }
}

void FrameRetargets(bool postPass) {
  // Run both PreCloth (before ClothManager.ClothUpdate) and Post-IK (in TailGameLoop.LateUpdate)
  // so retargeted bones never lag cloth by 1 frame and always reflect post-IK source poses.
  if (!liveCount || !RuntimeShapes::enabled || !RuntimeShapes::Main() ||
      !active.load(std::memory_order_relaxed) ||
      RuntimeControls::panel.modsHidden || RuntimeControls::panel.stopping) return;
  static int lastFrame = -1;
  static uint8_t lastPassMask = 0;
  const uint8_t passBit = postPass ? 2u : 1u;
  const int curFrame = RuntimeShapes::CurrentFrame();
  if (lastFrame == curFrame && (lastPassMask & passBit)) return;
  if (lastFrame != curFrame) { lastFrame = curFrame; lastPassMask = 0; }
  lastPassMask |= passBit;
  for (const auto& [anchorKey, grp] : drivenByAnchor) {
    if (grp.liveRetargets.empty()) continue;
    if (anchorKey && grp.anchorGo.handle) {
      void* ago = grp.anchorGo.Get();
      if (RuntimeShapes::Alive(ago) && !RuntimeShapes::ActiveInHierarchy(ago)) {
        for (const auto& [_id, bonePtr] : grp.liveRetargets)
          if (bonePtr && bonePtr->live) bonePtr->live->applied.reset();
        continue;
      }
    }
    std::array<std::pair<void*, Rotation>, 16> srcRotCache{};
    size_t srcRotCount = 0;
    for (const auto& [_identity, bonePtr] : grp.liveRetargets) {
      auto& bone = *bonePtr;
      if (!bone.live || bone.live->pose || bone.failed) continue;
      if (!RuntimeControls::controlOwners.count(bone.package) ||
          RuntimeControls::disabledAppearanceMods.count(bone.package)) {
        if (bone.live->applied) {
          auto transform = bone.transform.Get();
          if (RuntimeShapes::Alive(transform)) {
            try { WriteRotation(transform, RestRotation(bone)); } catch (...) {}
          }
          bone.live->applied.reset();
        }
        continue;
      }
      try {
        auto& live = *bone.live;
        auto source = live.source.Get();
        if (!RuntimeShapes::Alive(source)) {
          auto transform = bone.transform.Get();
          if (live.applied && RuntimeShapes::Alive(transform)) WriteRotation(transform, RestRotation(bone));
          live.applied.reset();
          bone.failed = true;
          continue;
        }
        Rotation current{};
        bool hit = false;
        for (size_t ci = 0; ci < srcRotCount; ++ci) {
          if (srcRotCache[ci].first == source) { current = srcRotCache[ci].second; hit = true; break; }
        }
        if (!hit) {
          current = ReadLocalRot(source);
          if (srcRotCount < srcRotCache.size()) srcRotCache[srcRotCount++] = {source, current};
        }
        const auto rotation = EiemAuthorBoneAnimation::RetargetRotation(live.mapping, current);
        if (SameRotation(rotation, live.applied.value_or(RestRotation(bone)))) continue;
        auto transform = bone.transform.Get();
        if (!RuntimeShapes::Alive(transform)) {
          live.applied.reset();
          bone.failed = true;
          continue;
        }
        const bool firstWrite = !live.applied;
        live.applied = rotation;
        WriteRotation(transform, rotation);
        if (firstWrite && settings.DetailedDiagnostics())
          Log("[BONE-RETARGET-ACTIVE] package=%s target=%s", bone.package.c_str(), bone.target.second.c_str());
      } catch (const std::exception& error) {
        bone.failed = true;
        Log("[BONE-RETARGET-WRITE-GAP] package=%s target=%s reason=%s",
            bone.package.c_str(), bone.target.second.c_str(), error.what());
      }
    }
  }
}

void Frame() {
  if(bones.empty()||!active.load(std::memory_order_relaxed)||RuntimeControls::panel.modsHidden||RuntimeControls::panel.stopping)return;
  static bool anyAppliedLastFrame=true;
  if(!anyAppliedLastFrame){
    bool anyBoneOutput=false;
    for(const auto& [pkg,player]:RuntimeControls::animations){
      if(!player.boneOutput.empty()){anyBoneOutput=true;break;}
    }
    if(!anyBoneOutput)return;
  }
  bool anyAppliedNow=false;
  for(auto& row:bones){
    auto& bone=row.second;
    if(bone.failed||bone.live)continue;
    const TransformSample* sample=nullptr;
    auto player=RuntimeControls::animations.find(bone.package);
    if(player!=RuntimeControls::animations.end()){
      auto output=player->second.boneOutput.find(bone.target);
      if(output!=player->second.boneOutput.end())sample=&output->second;
    }
    if(sample&&bone.applied&&*sample==*bone.applied){anyAppliedNow=true;continue;}
    if(!sample&&!bone.applied)continue;
    try{
      auto transform=bone.transform.Get();
      if(!RuntimeShapes::Alive(transform)){bone.applied.reset();bone.failed=true;continue;}
      if(sample){
        bone.applied=*sample;
        Write(transform,*sample);
        anyAppliedNow=true;
      }else{
        Write(transform,bone.rest);
        bone.applied.reset();
      }
    }catch(const std::exception& error){
      bone.failed=true;
      Log("[BONE-ANIMATION-WRITE-GAP] package=%s path=%s reason=%s",
          bone.package.c_str(),bone.target.second.c_str(),error.what());
    }
  }
  anyAppliedLastFrame=anyAppliedNow;
}
bool HasBone(void* tr) noexcept { return bones.count(tr) != 0; }
bool HasAnyBones() noexcept { return !bones.empty(); }
} // namespace RuntimeBones
} // namespace Entry
