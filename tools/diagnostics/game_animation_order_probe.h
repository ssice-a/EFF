#pragma once

// Opt-in baseline for a selected model. Observe dispatch order and sample a
// few solved transforms. All original Animator, IK and cloth calls still run.
namespace GameAnimationOrderProbe {
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;

enum class Event { GraphUpdated, IkBegin, IkEnd, GrounderEnd, ClothBegin, ClothEnd, Tail };
constexpr const char* eventNames[] = {"graph", "ik.begin", "ik.end", "grounder.end",
                                     "cloth.begin", "cloth.end", "tail"};
struct Dispatch { Event event; void* instance; };
std::array<Dispatch, 256> events{};
size_t eventCount = 0, dropped = 0;
std::string target;
std::atomic<bool> ready{false};
struct Watch;
Watch* BeforeIk(void* solver) noexcept;
void AfterIk(Watch* watch) noexcept;
using InstanceFn = void(*)(void*,void*);
InstanceFn originalGrounder = nullptr;

void Record(Event event, void* instance = nullptr) noexcept {
  if (GetCurrentThreadId() != RuntimeShapes::visibilityThread.load(std::memory_order_relaxed)) return;
  if (eventCount == events.size()) { ++dropped; return; }
  events[eventCount++] = {event,instance};
}
void GraphFinished(void* animator) noexcept {
  Record(Event::GraphUpdated,animator);
}
Watch* SolverBeginning(void* self) noexcept {
  Record(Event::IkBegin,self);
  return BeforeIk(self);
}
void SolverFinished(void* self,Watch* watched) noexcept {
  AfterIk(watched);
  Record(Event::IkEnd,self);
}
void Grounder(void* self, void* info) {
  originalGrounder(self,info);
  Record(Event::GrounderEnd,self);
}
void ClothBeginning() noexcept {Record(Event::ClothBegin);}
void ClothFinished() noexcept {Record(Event::ClothEnd);}

struct Api {
  Ref animator,ik,grounder,boneCloth;
  void *active = nullptr, *getComponent = nullptr, *initialized = nullptr, *state = nullptr, *stateHash = nullptr;
  void *phase = nullptr, *speed = nullptr, *speedMultiplier = nullptr, *transition = nullptr;
  void *layers = nullptr, *componentObject = nullptr;
  void *position = nullptr, *rotation = nullptr;
  void *simulateWeight = nullptr, *blendWeight = nullptr, *clothProcess = nullptr, *clothRunning = nullptr;
} api;

void Install(void** assemblies, size_t count) {
  try {
    std::ifstream selection(gameDirectory/"plugin/diagnostics/game-animation-order/target.txt",std::ios::binary);
    std::string token;
    if (!std::getline(selection,token)) return;
    if (!token.empty() && token.back()=='\r') token.pop_back();
    Require(!token.empty()&&token.size()<=80&&token.find_first_not_of(
      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==token.npos,
      "expected a character token from its logical prefab path");
    auto klass = [&](const char* ns, const char* name) { return FindClass(ns,name,assemblies,count); };
    auto animator = klass("UnityEngine","Animator");
    auto state = klass("UnityEngine","AnimatorStateInfo");
    auto gameObject = klass("UnityEngine","GameObject");
    auto component = klass("UnityEngine","Component");
    auto transform = klass("UnityEngine","Transform");
    auto ik = klass("RootMotion.FinalIK","BipedIK");
    auto grounder = klass("RootMotion.FinalIK","GrounderBipedIK");
    auto cloth = klass("BeyondDynamicBone","ClothManager");
    Require(animator&&state&&gameObject&&component&&transform&&ik&&grounder&&cloth,"Animator, IK or cloth class unavailable");
    auto type = [](void* value) { return Ref::Make(il2cpp_type_get_object(il2cpp_class_get_type(value)),false); };
    Api next;
    next.animator = type(animator); next.ik = type(ik); next.grounder = type(grounder);
    next.active = Exact(gameObject,"get_activeInHierarchy",{},"System.Boolean",false);
    next.getComponent = Exact(gameObject,"GetComponent",{"System.Type"},"UnityEngine.Component",false);
    next.initialized = Exact(animator,"get_isInitialized",{},"System.Boolean",false);
    next.layers = Exact(animator,"get_layerCount",{},"System.Int32",false);
    next.state = Exact(animator,"GetCurrentAnimatorStateInfo",{"System.Int32"},"UnityEngine.AnimatorStateInfo",false);
    next.stateHash = FullResourceReload::Field(state,"m_FullPath","System.Int32");
    next.phase = FullResourceReload::Field(state,"m_NormalizedTime","System.Single");
    next.speed = FullResourceReload::Field(state,"m_Speed","System.Single");
    next.speedMultiplier = FullResourceReload::Field(state,"m_SpeedMultiplier","System.Single");
    next.transition = Exact(animator,"IsInTransition",{"System.Int32"},"System.Boolean",false);
    next.componentObject = Exact(component,"get_gameObject",{},"UnityEngine.GameObject",false);
    next.position = Exact(transform,"get_position",{},"UnityEngine.Vector3",false);
    next.rotation = Exact(transform,"get_rotation",{},"UnityEngine.Quaternion",false);
    Require(next.animator.Get()&&next.ik.Get()&&next.grounder.Get()&&next.active&&next.getComponent&&next.initialized&&
            next.layers&&next.state&&next.stateHash&&next.phase&&next.transition&&next.componentObject,
            "Animator state readback unavailable");
    try {
      auto boneCloth=klass("BeyondDynamicBone","BeyondBoneCloth");
      auto process=klass("BeyondDynamicBone","ClothProcess");
      Require(boneCloth&&process,"native cloth types unavailable");
      next.simulateWeight=FullResourceReload::Field(boneCloth,"clothSimulateWeightProperty","System.Single");
      next.blendWeight=FullResourceReload::Field(boneCloth,"blendWeightProperty","System.Single");
      next.clothProcess=Exact(boneCloth,"get_Process",{},"BeyondDynamicBone.ClothProcess",false);
      next.clothRunning=Exact(process,"IsRunning",{},"System.Boolean",false);
      Require(next.clothProcess&&next.clothRunning,"native cloth running state unavailable");
      next.boneCloth=type(boneCloth);
    } catch(const std::exception& error) {
      Log("[GAME-ANIMATION-ORDER-PROBE] clothReadbackUnavailable=%s",error.what());
    }
    const bool grounderHook = Entry::Install(grounder,"OnPostSolverUpdate",{},"System.Void",false,
                                            (void*)Grounder,(void**)&originalGrounder);
    api = std::move(next);
    target = FullResourceReload::NormalizeAssetPath(std::move(token));
    ready.store(true,std::memory_order_release);
    Log("[GAME-ANIMATION-ORDER-PROBE] ready target=%s ik=%d grounder=%d cloth=%d graph=%d poseReadback=%d readOnly=1",
        target.c_str(),int(RuntimeGameBones::originalIk!=nullptr),int(grounderHook),
        int(RuntimeGameBones::originalCloth!=nullptr),int(RuntimeGameBones::originalGraph!=nullptr),int(api.position&&api.rotation));
  } catch (const std::exception& error) {
    Log("[GAME-ANIMATION-ORDER-PROBE] setupFailed=%s",error.what());
  }
}

struct Pose {
  std::array<float,3> position;
  std::array<float,4> rotation;
};
constexpr std::array<const char*,5> poseNames = {"pelvis","leftFoot","rightFoot","leftHand","rightHand"};
struct ClothBinding {
  Ref component;
  std::string name;
  bool authored;
};
struct Watch {
  Ref root,animator;
  std::vector<Ref> ik,grounder;
  std::array<Ref,poseNames.size()> poseBones;
  std::array<std::optional<Pose>,poseNames.size()> beforePose;
  std::vector<ClothBinding> cloth;
  std::string path;
  const char* context=nullptr;
  void* recordKey=nullptr;
  int rootId=0, lastHash=0;
  unsigned frames=0;
  ULONGLONG started=0,lastPose=0;
  ULONGLONG lastClipSample=0;
  unsigned clipSamples=0;
  bool lastTransition=false,failed=false;
};
Watch world,display;

std::optional<Pose> ReadPose(const Ref& bone) {
  auto transform=bone.Get();
  if(!RuntimeShapes::Alive(transform))return {};
  return Pose{Scalar<std::array<float,3>>(api.position,transform),Scalar<std::array<float,4>>(api.rotation,transform)};
}

Watch* BeforeIk(void* solver) noexcept {
  if(GetCurrentThreadId()!=RuntimeShapes::visibilityThread.load(std::memory_order_relaxed)||
     !ready.load(std::memory_order_acquire)||!api.position||!api.rotation)return nullptr;
  for(auto watch:{&world,&display}) {
    if(watch->ik.size()!=1||watch->ik.front().Get()!=solver||!watch->started)continue;
    const auto now=GetTickCount64();
    if(now-watch->started>=15000||now-watch->lastPose<1000)continue;
    watch->lastPose=now;
    try {
      bool available=false;
      for(size_t i=0;i<poseNames.size();++i) {
        watch->beforePose[i]=ReadPose(watch->poseBones[i]);
        available=available||watch->beforePose[i].has_value();
      }
      if(available)return watch;
    } catch(const std::exception& error) {
      watch->poseBones={};
      Log("[GAME-ANIMATION-ORDER-PROBE] view=%s root=%d ikPoseReadFailed=%s",watch->context,watch->rootId,error.what());
    }
  }
  return nullptr;
}

void AfterIk(Watch* watch) noexcept {
  if(!watch)return;
  try {
    for(size_t i=0;i<poseNames.size();++i) {
      const auto& before=watch->beforePose[i];
      if(!before)continue;
      auto after=ReadPose(watch->poseBones[i]);
      if(!after)continue;
      float distanceSquared=0,rotationDot=0;
      for(size_t axis=0;axis<3;++axis) {
        const auto delta=after->position[axis]-before->position[axis];
        distanceSquared+=delta*delta;
      }
      for(size_t axis=0;axis<4;++axis)rotationDot+=after->rotation[axis]*before->rotation[axis];
      auto angle=2*std::acos(std::clamp(std::abs(rotationDot),0.f,1.f));
      Log("[GAME-ANIMATION-ORDER-PROBE] view=%s root=%d ikBone=%s deltaPosition=%.7g deltaRadians=%.7g",
          watch->context,watch->rootId,poseNames[i],std::sqrt(distanceSquared),angle);
    }
  } catch(const std::exception& error) {
    watch->poseBones={};
    Log("[GAME-ANIMATION-ORDER-PROBE] view=%s root=%d ikPoseReadFailed=%s",watch->context,watch->rootId,error.what());
  }
}

std::vector<Ref> Components(void* root,void* type) {
  std::vector<Ref> result;
  unsigned char includeInactive=1;
  void* args[]={type,&includeInactive};
  auto list=Ref::Make(Call(FullResourceReload::api.components,root,args),false);
  for(auto value:FullResourceReload::ReferenceArray(list.Get()))
    if(RuntimeShapes::Alive(value))result.push_back(Ref::Make(value,true));
  return result;
}

void SampleCloth(Watch& watch) {
  try {
    for(const auto& binding:watch.cloth) {
      auto component=binding.component.Get();
      if(!RuntimeShapes::Alive(component))continue;
      auto process=Ref::Make(Call(api.clothProcess,component),false);
      if(!process.Get())continue;
      float simulate=0,blend=0;
      il2cpp_field_get_value(component,api.simulateWeight,&simulate);
      il2cpp_field_get_value(component,api.blendWeight,&blend);
      Log("[GAME-ANIMATION-ORDER-PROBE] view=%s root=%d cloth=%s authored=%d running=%d simulateInput=%.7g blendInput=%.7g",
          watch.context,watch.rootId,binding.name.c_str(),int(binding.authored),
          int(Scalar<unsigned char>(api.clothRunning,process.Get())!=0),simulate,blend);
    }
  } catch(const std::exception& error) {
    watch.cloth.clear();
    Log("[GAME-ANIMATION-ORDER-PROBE] view=%s root=%d clothReadFailed=%s",watch.context,watch.rootId,error.what());
  }
}

Ref GameAnimator(const FullResourceReload::LiveUIModel&,void*) { return {}; }
Ref GameAnimator(const FullResourceReload::LivePart& entry,void* root) {
  const auto& ownerApi=FullResourceReload::api;
  auto model=entry.model.Get();
  if(!model||!entry.ownershipError.empty()||!ownerApi.modelEntity||!ownerApi.animationCom||!ownerApi.animationAnimator)return {};
  auto entity=Ref::Make(Call(ownerApi.modelEntity,model),false);
  if(!entity.Get())return {};
  auto animation=Ref::Make(Call(ownerApi.animationCom,entity.Get()),false);
  if(!animation.Get())return {};
  auto animator=Ref::Make(Call(ownerApi.animationAnimator,animation.Get()),true);
  if(RuntimeShapes::Alive(animator.Get())&&FullResourceReload::RootContains(root,Call(api.componentObject,animator.Get())))
    return animator;
  return {};
}

template<typename Models>
void Select(Watch& watch,const Models& models,const char* context) {
  if(auto existing=models.find(watch.recordKey);existing!=models.end()) {
    auto root=watch.root.Get();
    if(existing->second.root.Get()==root&&RuntimeShapes::Alive(root)&&Scalar<unsigned char>(api.active,root)&&
       RuntimeShapes::Alive(watch.animator.Get()))return;
  }
  watch={};
  for(const auto& row:models) {
    const auto& entry=row.second;
    if(FullResourceReload::NormalizeAssetPath(entry.path).find(target)==std::string::npos)continue;
    auto root=entry.root.Get();
    if(!RuntimeShapes::Alive(root)||!Scalar<unsigned char>(api.active,root))continue;
    auto animator=GameAnimator(entry,root);
    if(!animator.Get()) {
      void* animatorArgs[]={api.animator.Get()};
      animator=Ref::Make(Call(api.getComponent,root,animatorArgs),true);
      if(!RuntimeShapes::Alive(animator.Get())) {
        auto animators=Components(root,api.animator.Get());
        if(animators.size()!=1)continue;
        animator=std::move(animators.front());
      }
    }
    watch.root=entry.root;
    watch.path=entry.path;
    watch.context=context;
    watch.recordKey=row.first;
    watch.animator=std::move(animator);
    watch.ik=Components(root,api.ik.Get());
    watch.grounder=Components(root,api.grounder.Get());
    watch.rootId=FullResourceReload::Id(root);
    if(api.boneCloth.Get())for(auto& component:Components(root,api.boneCloth.Get())) {
      auto name=String(Call(RuntimeShapes::api.name,component.Get()));
      const auto authored=EiemPhysicsComponentIdentity::IsGeneratedName(name);
      watch.cloth.push_back({std::move(component),std::move(name),authored});
    }
    size_t poseCount=0;
    if(watch.ik.size()==1&&api.position&&api.rotation)try {
      auto references=Ref::Make(FullResourceReload::ReadObject(watch.ik.front().Get(),"references","RootMotion.BipedReferences"),false);
      if(references.Get())for(size_t i=0;i<poseNames.size();++i) {
        auto bone=FullResourceReload::ReadObject(references.Get(),poseNames[i],"UnityEngine.Transform");
        if(!RuntimeShapes::Alive(bone)||!FullResourceReload::RootContains(root,Call(api.componentObject,bone)))continue;
        watch.poseBones[i]=Ref::Make(bone,true);
        ++poseCount;
      }
    } catch(const std::exception& error) {
      Log("[GAME-ANIMATION-ORDER-PROBE] view=%s root=%d ikPoseBindFailed=%s",context,watch.rootId,error.what());
    }
    Log("[GAME-ANIMATION-ORDER-PROBE] bind view=%s path=%s root=%d ik=%zu grounders=%zu ikPoseBones=%zu",
        context,watch.path.c_str(),watch.rootId,watch.ik.size(),watch.grounder.size(),poseCount);
    return;
  }
}

void Sample(Watch& watch,const char* context,int frame) {
  auto animator=watch.animator.Get();
  if(watch.failed||(watch.started&&GetTickCount64()-watch.started>=15000)||!RuntimeShapes::Alive(animator)||
     !Scalar<unsigned char>(api.initialized,animator)||Scalar<int>(api.layers,animator)<1)return;
  if(!watch.started)watch.started=GetTickCount64();
  auto owns=[](const std::vector<Ref>& components,void* instance) {
    return std::any_of(components.begin(),components.end(),[instance](const Ref& ref){return ref.Get()==instance;});
  };
  int layer=0;
  void* args[]={&layer};
  auto state=Ref::Make(Call(api.state,animator,args),false);
  Require(state.Get(),"Animator state readback returned no value");
  int hash=0;
  il2cpp_field_get_value(state.Get(),api.stateHash,&hash);
  bool transition=Scalar<unsigned char>(api.transition,animator,args)!=0;
  if(watch.frames%60==0||hash!=watch.lastHash||transition!=watch.lastTransition) {
    float phase=0,speed=0,speedMultiplier=0;
    il2cpp_field_get_value(state.Get(),api.phase,&phase);
    il2cpp_field_get_value(state.Get(),api.speed,&speed);
    il2cpp_field_get_value(state.Get(),api.speedMultiplier,&speedMultiplier);
    std::string order;
    for(size_t i=0;i<eventCount;++i) {
      const auto& dispatch=events[i];
      if(dispatch.event==Event::GraphUpdated&&dispatch.instance!=animator)continue;
      if((dispatch.event==Event::IkBegin||dispatch.event==Event::IkEnd)&&!owns(watch.ik,dispatch.instance))continue;
      if(dispatch.event==Event::GrounderEnd&&!owns(watch.grounder,dispatch.instance))continue;
      if(!order.empty())order+=',';
      order+=eventNames[static_cast<size_t>(dispatch.event)];
    }
    Log("[GAME-ANIMATION-ORDER-PROBE] view=%s root=%d frame=%d state=%d phase=%.7g speed=%.7g speedMultiplier=%.7g "
        "transition=%d dispatch=%s dropped=%zu",
        context,watch.rootId,frame,hash,phase,speed,speedMultiplier,int(transition),order.c_str(),dropped);
    watch.lastHash=hash;
    watch.lastTransition=transition;
  }
  if(watch.frames%120==0)SampleCloth(watch);
  ++watch.frames;
}

void SampleAuthoredClip(Watch& watch,const char* context) {
  auto animator=watch.animator.Get();
  auto group=RuntimeGameBones::rigs.find(animator);
  if(group==RuntimeGameBones::rigs.end()||!group->second.active){
    watch.clipSamples=0;
    watch.lastClipSample=0;
    return;
  }
  const auto& rig=*group->second.active;
  const auto now=GetTickCount64();
  if(!rig.clip||!rig.phase||rig.lastFrame!=RuntimeShapes::lastFrame||watch.clipSamples>=18||
     now-watch.lastClipSample<650||!api.position)return;
  watch.lastClipSample=now;
  ++watch.clipSamples;
  auto root=Call(RuntimeGameBones::api.componentTransform,animator);
  const auto worldRoot=Scalar<std::array<float,3>>(api.position,root);
  const auto rotation=Scalar<std::array<float,4>>(api.rotation,root);
  const double time=rig.phase->current*rig.clip->duration;
  Log("[GAME-ANIMATION-ORDER-PROBE] clip=%s view=%s root=%d frame=%d time=%.8f rootWorld=%.8g,%.8g,%.8g "
      "rootRotation=%.8g,%.8g,%.8g,%.8g animatorSuspended=%d",
      rig.clip->id.c_str(),context,watch.rootId,rig.lastFrame,time,worldRoot[0],worldRoot[1],worldRoot[2],
      rotation[0],rotation[1],rotation[2],rotation[3],int(group->second.ownsAnimatorDisable));

  std::map<void*,const RuntimeGameBones::Bone*> keyed;
  for(const auto& [track,bone]:rig.plan)if(bone->written)keyed.emplace(bone->transform.Get(),bone);
  auto generation=DemandLoadingProbe::CurrentInstalledGeneration();
  if(!generation||!generation->authors.count(rig.package))return;
  auto& catalog=*generation->authors.at(rig.package)->catalog;
  std::set<void*> sampled;
  for(const auto& [target,bone]:rig.bones){
    const auto& [skeleton,path]=target;
    const auto leaf=RuntimeGameBones::Segment(path);
    if(leaf!="Bip001_L_Hand"&&leaf!="Bip001_R_Hand")continue;
    const auto nodes=catalog.GetSkeleton(skeleton);
    auto node=std::find_if(nodes->nodes.begin(),nodes->nodes.end(),[&](const auto& row){return row.path==path;});
    if(node==nodes->nodes.end())continue;
    auto at=bone.transform.Get();
    for(auto index=int32_t(node-nodes->nodes.begin());index>=0&&RuntimeShapes::Alive(at)&&at!=root;
        index=nodes->nodes[size_t(index)].parent,at=Call(RuntimeBones::methods.parent,at)){
      if(!sampled.insert(at).second)break;
      const auto& expected=nodes->nodes[size_t(index)];
      const auto current=RuntimeGameBones::ReadPose(at);
      auto planned=keyed.find(at);
      EiemAuthorBoneAnimation::TransformSample reference;
      if(planned!=keyed.end())reference=planned->second->applied;
      else {
        std::copy(expected.position.begin(),expected.position.end(),reference.begin());
        std::copy(expected.rotation.begin(),expected.rotation.end(),reference.begin()+3);
        std::copy(expected.scale.begin(),expected.scale.end(),reference.begin()+7);
      }
      const auto world=Scalar<std::array<float,3>>(api.position,at);
      auto name=String(Call(RuntimeShapes::api.name,at));
      Log("[GAME-ANIMATION-ORDER-PROBE] clipPose frame=%d skeleton=%s path=%s resolved=%s keyed=%d "
          "world=%.8g,%.8g,%.8g local=%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g "
          "expected=%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g",
          rig.lastFrame,skeleton.c_str(),expected.path.c_str(),name.c_str(),int(planned!=keyed.end()),
          world[0],world[1],world[2],current[0],current[1],current[2],current[3],current[4],current[5],current[6],
          current[7],current[8],current[9],reference[0],reference[1],reference[2],reference[3],reference[4],
          reference[5],reference[6],reference[7],reference[8],reference[9]);
    }
  }
}

void Frame() {
  if(!ready.load(std::memory_order_acquire)||!RuntimeShapes::enabled||!RuntimeShapes::Main())return;
  Record(Event::Tail);
  auto observe=[](Watch& watch,const auto& models,const char* context) {
    try {
      Select(watch,models,context);
      Sample(watch,context,RuntimeShapes::lastFrame);
      SampleAuthoredClip(watch,context);
    } catch(const std::exception& error) {
      if(!watch.failed)Log("[GAME-ANIMATION-ORDER-PROBE] view=%s observationFailed=%s",context,error.what());
      watch.failed=true;
    }
  };
  observe(world,FullResourceReload::liveParts,"world");
  observe(display,FullResourceReload::liveUIModels,"display");
  eventCount=dropped=0;
}
}
