#pragma once

namespace RuntimeGameBones {
void Register(void*,const RuntimeControls::Spec&,const EiemAuthorBoneAnimation::Skeleton&,
              const std::vector<std::string>&,const std::set<std::string>&,bool,void* = nullptr);
void RegisterAnchors(void*,void*);
void RefreshAnchors(const std::set<std::string>&);
void Forget(void*) noexcept;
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
  bool reported=false;
  void* sourceIdentity=nullptr;
  std::shared_ptr<PoseSample> sample;
};

struct Bone {
  Ref transform;
  std::string package;
  BoneTarget target;
  TransformSample rest;
  std::optional<TransformSample> applied;
  size_t consumers = 0;
  bool failed = false;
  std::optional<LiveRotation> live;
};
std::map<void*,Bone> bones;
std::map<void*,std::vector<void*>> renderers;
size_t liveCount = 0;
std::map<void*,Bone*> poseBones;
std::map<void*,std::weak_ptr<PoseSample>> poseSamples;
int lastPoseFrame=-1;

struct Methods {
  void *parent = nullptr, *position = nullptr, *rotation = nullptr, *scale = nullptr;
  void *getRotation = nullptr;
  void *getPosition = nullptr, *getScale = nullptr;
};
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
  methods=next;
}

void Write(void* transform,const TransformSample& sample) {
  auto values=sample;
  void* args[]={values.data()};
  Call(methods.position,transform,args);
  args[0]=values.data()+3;Call(methods.rotation,transform,args);
  args[0]=values.data()+7;Call(methods.scale,transform,args);
}

void WriteRotation(void* transform, Rotation rotation) {
  void* args[] = {rotation.data()};
  Call(methods.rotation, transform, args);
}
void WritePose(Bone& bone,void* transform,const EiemControlProgram::BonePoseRule::Values& values,
               const Rotation* tracked=nullptr);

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
  RuntimeGameBones::Forget(renderer);
  auto found=renderers.find(renderer);
  if(found==renderers.end())return;
  for(auto key:found->second){
    auto bone=bones.find(key);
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
      if(live.pose){
        poseBones.erase(key);
        if(live.sample.use_count()==1)poseSamples.erase(live.sourceIdentity);
      }else --liveCount;
    }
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
    auto array=Ref::Make(Call(RuntimeShapes::api.bones,renderer),false);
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
        auto mapping = skeleton.retargets.find(entry.first);
        if (mapping != skeleton.retargets.end()) {
          try {
            const auto pose=skeleton.poseTargets.count(entry.first)!=0;
            if (!pose&&!methods.getRotation)
              methods.getRotation = Exact(RuntimeShapes::api.transformClass, "get_localRotation", {},
                                          "UnityEngine.Quaternion", false);
            Require(pose||methods.getRotation, "retarget local rotation API absent");
            auto anchor = SkeletonAnchor(transform, node);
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
        found=bones.emplace(transform,Bone{std::move(entry.second),spec.package,std::move(target),rest,
                                          {},0,false,std::move(live)}).first;
        if (found->second.live) {
          if(found->second.live->pose)poseBones.emplace(transform,&found->second);
          else ++liveCount;
        }
      }else Require(found->second.package==spec.package&&found->second.target==target,
                    "author bone instance has competing Mod or Skeleton ownership: "+node.path);
      keys.push_back(transform);
      ++found->second.consumers;
    }
}

void Register(void* renderer,const RuntimeControls::Spec& spec) {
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
    if(paths->empty()&&gamePaths->empty()&&!face&&!gameShapes&&spec.gameSkeleton.empty()&&
       (!skeleton||skeleton->retargets.empty()))return;
    const auto palette=skeleton?catalog.BonePalette(spec.part):std::vector<std::string>{};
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
  if(packages.empty())return;
  for(auto& row:RuntimeShapes::bound){
    auto& binding=row.second;
    if(!binding.modelReady)continue;
    auto spec=RuntimeControls::FindPartSpec(binding.marker);
    if(!spec||!packages.count(spec->package))continue;
    auto renderer=binding.renderer.Get();
    if(renderer!=row.first)continue;
    Forget(renderer);
    Register(renderer,*spec);
  }
  RuntimeGameBones::RefreshAnchors(packages);
}

void ApplyLiveRotation(Bone& bone) {
  auto& live = *bone.live;
  auto source = live.source.Get();
  if (!RuntimeShapes::Alive(source)) {
    auto transform = bone.transform.Get();
    if (live.applied && RuntimeShapes::Alive(transform)) WriteRotation(transform, RestRotation(bone));
    live.applied.reset();
    bone.failed = true;
    return;
  }
  const auto current = RuntimeShapes::Scalar<Rotation>(methods.getRotation, source);
  const auto rotation = EiemAuthorBoneAnimation::RetargetRotation(live.mapping, current);
  if (SameRotation(rotation, live.applied.value_or(RestRotation(bone)))) return;
  auto transform = bone.transform.Get();
  if (!RuntimeShapes::Alive(transform)) {
    live.applied.reset();
    bone.failed = true;
    return;
  }
  const bool firstWrite = !live.applied;
  live.applied = rotation;
  WriteRotation(transform, rotation);
  if (firstWrite)
    Log("[BONE-RETARGET-ACTIVE] package=%s target=%s", bone.package.c_str(), bone.target.second.c_str());
}

void WritePose(Bone& bone,void* transform,const EiemControlProgram::BonePoseRule::Values& values,
               const Rotation* tracked) {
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
  if(previous==next)return;
  live.poseApplied=next;
  const auto write=[&](size_t start,size_t count,void* method){
    if(std::equal(next.begin()+start,next.begin()+start+count,previous.begin()+start))return;
    void* args[]={next.data()+start};
    Call(method,transform,args);
  };
  write(0,3,methods.position);
  write(3,4,methods.rotation);
  write(7,3,methods.scale);
  if(next==bone.rest)live.poseApplied.reset();
  else if(!live.reported){
    live.reported=true;
    Log("[BONE-POSE-ACTIVE] package=%s rule=%s",bone.package.c_str(),rule.id.c_str());
  }
}

void ApplyBonePoses(int frame) noexcept {
  if(poseBones.empty()||lastPoseFrame==frame)return;
  lastPoseFrame=frame;
  const bool enabled=!RuntimeControls::panel.modsHidden&&!RuntimeControls::panel.stopping;
  for(const auto& [identity,bone]:poseBones){
    if(bone->failed)continue;
    auto& live=*bone->live;
    auto target=bone->transform.Get();
    try {
      if(target!=identity||!RuntimeShapes::Alive(target)){
        bone->failed=true;
        continue;
      }
      auto& sample=*live.sample;
      if(sample.frame!=frame){
        sample.frame=frame;
        sample.sampled=0;
        const auto source=enabled?live.source.Get():nullptr;
        sample.source=RuntimeShapes::Alive(source)?source:nullptr;
      }
      if(!sample.source){
        WritePose(*bone,target,EiemControlProgram::BonePoseRule::Rest);
        continue;
      }
      const auto& rule=*live.pose;
      if(!rule.parameters.empty()&&live.checkedRevision!=RuntimeControls::valueRevision){
        const auto& values=RuntimeControls::EffectiveValues(bone->package);
        const auto offset=rule.InputCount();
        for(size_t i=0;i<rule.parameters.size();++i)live.inputs[offset+i]=values.at(rule.parameters[i]);
        live.checkedRevision=RuntimeControls::valueRevision;
      }
      size_t index=0;
      if(rule.ReadsRotation()){
        if(!(sample.sampled&1)){
          sample.rotation=RuntimeShapes::Scalar<Rotation>(methods.getRotation,sample.source);
          sample.sampled|=1;
        }
        if(rule.reads&1)live.inputs[index++]=EiemAuthorBoneAnimation::SignedTwistDegrees(
          sample.rotation,live.sourceRest,rule.sourceAxis);
      }
      const auto read=[&](size_t first,void* method,std::array<float,3>& value){
        if(!(sample.sampled&(1u<<first))){
          value=RuntimeShapes::Scalar<std::array<float,3>>(method,sample.source);
          for(auto component:value)Require(std::isfinite(component),"bone pose source is nonfinite");
          sample.sampled|=1u<<first;
        }
        for(size_t axis=0;axis<value.size();++axis)if(rule.reads&(1u<<(first+axis))){
          live.inputs[index++]=value[axis];
        }
      };
      if(rule.ReadsPosition())read(1,methods.getPosition,sample.position);
      if(rule.reads&0x70)read(4,methods.getScale,sample.scale);
      if(rule.planeTrack){
        const auto rest=RestRotation(*bone);
        const auto rotation=rule.condition->EvaluateSlots(live.inputs)?rule.planeTrack->Apply(
          sample.rotation,sample.position,rest,{bone->rest[0],bone->rest[1],bone->rest[2]},
          rule.influence->EvaluateSlots(live.inputs)):rest;
        WritePose(*bone,target,EiemControlProgram::BonePoseRule::Rest,&rotation);
      }else WritePose(*bone,target,rule.Evaluate(live.inputs));
    }catch(const std::exception& error){
      try { if(RuntimeShapes::Alive(target))WritePose(*bone,target,EiemControlProgram::BonePoseRule::Rest); }catch(...){}
      bone->failed=true;
      Log("[BONE-POSE-WRITE-GAP] package=%s rule=%s reason=%s",
          bone->package.c_str(),live.pose->id.c_str(),error.what());
    }
  }
}

void FrameRetargets() {
  // Update can already have run from the model tick. The source must be read
  // after the game's LateUpdate even when the shared clip clock has advanced.
  if (!liveCount || !RuntimeShapes::enabled || !RuntimeShapes::Main()) return;
  static int lastFrame = -1;
  if (lastFrame == RuntimeShapes::lastFrame) return;
  lastFrame = RuntimeShapes::lastFrame;
  for (auto& [transform, bone] : bones) {
    if (!bone.live || bone.live->pose || bone.failed) continue;
    try { ApplyLiveRotation(bone); }
    catch (const std::exception& error) {
      bone.failed = true;
      Log("[BONE-RETARGET-WRITE-GAP] package=%s target=%s reason=%s",
          bone.package.c_str(), bone.target.second.c_str(), error.what());
    }
  }
}

void Frame() {
  for(auto& row:bones){
    auto& bone=row.second;
    if(bone.failed||bone.live)continue;
    const TransformSample* sample=nullptr;
    auto player=RuntimeControls::animations.find(bone.package);
    if(player!=RuntimeControls::animations.end()){
      auto output=player->second.boneOutput.find(bone.target);
      if(output!=player->second.boneOutput.end())sample=&output->second;
    }
    if(sample&&bone.applied&&*sample==*bone.applied)continue;
    if(!sample&&!bone.applied)continue;
    try{
      auto transform=bone.transform.Get();
      if(!RuntimeShapes::Alive(transform)){bone.applied.reset();bone.failed=true;continue;}
      if(sample){
        bone.applied=*sample;
        Write(transform,*sample);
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
}
} // namespace RuntimeBones
