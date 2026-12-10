#pragma once

namespace RuntimeGlobalBonePoses {
void RefreshRootCloth(void* rootGo) noexcept;
}

namespace RuntimeGlobalCloth {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
namespace Models=FullResourceReload;

struct Profile {
  const EiemControlProgram::GlobalCloth* rule=nullptr;
  EiemControlProgram::ClothProfile settings,previewSettings;
  float blend=0;
  size_t order=0;
};
struct Suffix { size_t profile; std::vector<std::string> parents; };
std::vector<Profile> profiles;
std::map<std::string,size_t> paths;
std::map<std::string,std::vector<Suffix>> suffixes;
size_t activeProfiles=0;

struct Target {
  std::vector<size_t> profiles;
  Ref bone,parent,animator,object,root;
  bool preview=false;
  std::shared_ptr<const std::vector<Ref>> companionSkins;
};
enum class OwnerKind { Standalone, Performance, World, Preview, Timeline };
struct ModelSource {
  Ref root,owner;
  std::string path;
  OwnerKind kind=OwnerKind::Standalone;
};
struct Root {
  ModelSource source;
  Ref animator;
  std::vector<Target> targets;
  bool awaitingAnimator=false;
};
struct Binding {
  Target target;
  Ref host,component;
  EiemControlProgram::ClothProfile settings;
  float blend=0;
  bool destroying=false,failed=false,ready=false;
  int pendingTeam=0;
};
std::map<void*,Root> roots;
std::map<void*,ModelSource> performance;
std::map<void*,Ref> timelineActors;
std::map<void*,Binding> bindings;
std::vector<void*> previewRotationBones;
uint64_t controls=~uint64_t(0),values=~uint64_t(0);
uint64_t owners=~uint64_t(0),clones=~uint64_t(0),companionVisibility=~uint64_t(0);
uint64_t timelineRevision=0,seenTimelineRevision=~uint64_t(0),seenStageSpawnRevision=~uint64_t(0);
void* findTransform=nullptr;
bool pending=false,pendingOwners=false;

void SetTimelineActors(std::map<void*,Ref> next) {
  if(next.size()==timelineActors.size()&&std::equal(next.begin(),next.end(),timelineActors.begin(),
      [](const auto& a,const auto& b){return a.first==b.first&&a.second.Get()==b.second.Get();}))return;
  timelineActors.swap(next);
  ++timelineRevision;
}

struct AngleLimitFields {
  void *constraint=nullptr,*enabled=nullptr,*degrees=nullptr,*stiffness=nullptr;
};
struct InertiaFields {
  void *constraint=nullptr,*world=nullptr,*local=nullptr,*worldSmoothing=nullptr;
};
struct MotionLimitFields {
  void *constraint=nullptr,*enabled=nullptr,*distance=nullptr;
};
struct Api {
  void *gameObject=nullptr,*ctor=nullptr,*setActive=nullptr,*setParent=nullptr,*add=nullptr;
  void *dataClass=nullptr,*dataCtor=nullptr,*listAdd=nullptr,*setData=nullptr;
  void *disableAutoBuild=nullptr,*initProperties=nullptr,*build=nullptr;
  void *setParameterChange=nullptr;
  void *type=nullptr,*connection=nullptr,*mode=nullptr,*rootRotation=nullptr;
  void *gravity=nullptr,*damping=nullptr,*curveValue=nullptr,*useCurve=nullptr;
  void *restoration=nullptr,*restorationEnabled=nullptr,*restorationStiffness=nullptr;
  void *poseRatio=nullptr,*simulate=nullptr,*blend=nullptr;
  void *team=nullptr,*teamManager=nullptr,*teamAnimators=nullptr,*tryGetTeamAnimator=nullptr;
  void *getComponent=nullptr,*previewAnimator=nullptr,*performRoot=nullptr,*performAnimator=nullptr;
  Ref previewType;
  AngleLimitFields angleLimit;
  InertiaFields inertia;
  MotionLimitFields motionLimit;
} api;

using PerformInitFn=void(*)(void*,void*,void*);
PerformInitFn originalPerformInit=nullptr;

void PerformInit(void* self,void* path,void* info) {
  originalPerformInit(self,path,info);
  if(!api.performRoot||!RuntimeShapes::enabled||!RuntimeShapes::Main()||
     RuntimeControls::globalCloths.empty())return;
  try {
    auto logical=Models::NormalizeAssetPath(String(path));
    if(EiemCharacterMods::Character(logical).empty())return;
    void* root=nullptr;
    il2cpp_field_get_value(self,api.performRoot,&root);
    if(!Alive(root))return;
    performance.insert_or_assign(root,ModelSource{Ref::Make(root,true),Ref::Make(self,true),
                                               std::move(logical),OwnerKind::Performance});
    ++Models::ownerRevision;
  }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] performance=%s",error.what());}
}

void Bind(void** assemblies,size_t count) noexcept {
  try {
    const auto find=[&](const char* ns,const char* name){return FindClass(ns,name,assemblies,count);};
    auto cloth=find("BeyondDynamicBone","BeyondBoneCloth");
    auto process=find("BeyondDynamicBone","ClothProcess");
    auto curve=find("BeyondDynamicBone","CurveSerializeData");
    auto transform=find("UnityEngine","Transform");
    Api next;
    next.gameObject=find("UnityEngine","GameObject");
    next.dataClass=find("BeyondDynamicBone","ClothSerializeData");
    auto method=[](void* type,const char* name,std::initializer_list<const char*> args,const char* result){
      auto value=Exact(type,name,args,result,false);
      Require(value,"global cloth method unavailable: "+std::string(name));
      return value;
    };
    next.ctor=method(next.gameObject,".ctor",{"System.String"},"System.Void");
    next.setActive=method(next.gameObject,"SetActive",{"System.Boolean"},"System.Void");
    next.setParent=method(transform,"SetParent",{"UnityEngine.Transform","System.Boolean"},"System.Void");
    next.add=method(next.gameObject,"AddComponent",{"System.Type"},"UnityEngine.Component");
    next.dataCtor=method(next.dataClass,".ctor",{},"System.Void");
    next.setData=method(cloth,"set_SerializeData",{"BeyondDynamicBone.ClothSerializeData"},"System.Void");
    next.disableAutoBuild=method(cloth,"DisableAutoBuild",{},"System.Void");
    next.initProperties=method(cloth,"InitAnimationProperty",{},"System.Void");
    next.build=method(cloth,"BuildAndRun",{},"System.Boolean");
    next.setParameterChange=method(cloth,"SetParameterChange",{},"System.Void");
    next.team=method(process,"get_TeamId",{},"System.Int32");
    next.teamManager=Models::Method(find("BeyondDynamicBone","MagicaManager"),
                                   "get_Team",{},"BeyondDynamicBone.TeamManager",true);
    next.teamAnimators=Models::Field(find("BeyondDynamicBone","TeamManager"),"teamId2Animator",nullptr);
    const auto registry=il2cpp_class_from_type(il2cpp_field_get_type(next.teamAnimators));
    next.tryGetTeamAnimator=method(registry,"TryGetValue",{"System.Int32","UnityEngine.Animator&"},"System.Boolean");
    next.getComponent=method(next.gameObject,"GetComponent",{"System.Type"},"UnityEngine.Component");
    try {
      const auto preview=find("Beyond.Gameplay.View","CharUIModelMono");
      next.previewAnimator=Models::Field(preview,"m_animator","UnityEngine.Animator");
      next.previewType=Models::Type(preview);
    }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] preview metadata=%s",error.what());}
    const auto& base=GameAnimationCloth::api;
    Require(base.type.Get()&&RuntimeGameBones::api.skinType.Get()&&il2cpp_object_new&&il2cpp_field_set_value,
            "global cloth native bindings unavailable");
    next.listAdd=method(il2cpp_class_from_type(il2cpp_field_get_type(base.roots)),
                        "Add",{"UnityEngine.Transform"},"System.Void");
    const auto field=[&](const char* name,const char* type){return Models::Field(next.dataClass,name,type);};
    const auto enumeration=[&](const char* name) {
      auto f=field(name,nullptr);
      auto type=il2cpp_field_get_type(f);
      uint32_t alignment=0;
      Require(il2cpp_type_get_type(type)==0x11&&
              il2cpp_class_value_size(il2cpp_class_from_type(type),&alignment)==sizeof(int32_t),
              "global cloth enum layout differs: "+std::string(name));
      return f;
    };
    next.type=enumeration("clothType");
    next.connection=enumeration("connectionMode");
    next.mode=enumeration("updateMode");
    next.rootRotation=field("rootRotation","System.Single");
    next.gravity=field("gravity","System.Single");
    next.damping=field("damping","BeyondDynamicBone.CurveSerializeData");
    const auto referenceClass=[](void* field){
      const auto type=il2cpp_field_get_type(field);
      Require(type&&il2cpp_type_get_type(type)==0x12,"cloth configuration requires a reference field");
      return il2cpp_class_from_type(type);
    };
    Require(referenceClass(next.damping)==curve,"cloth damping type differs");
    next.curveValue=Models::Field(curve,"value","System.Single");
    next.useCurve=Models::Field(curve,"useCurve","System.Boolean");
    next.restoration=field("angleRestorationConstraint",nullptr);
    const auto restoration=referenceClass(next.restoration);
    next.restorationEnabled=Models::Field(restoration,"useAngleRestoration","System.Boolean");
    next.restorationStiffness=Models::Field(restoration,"stiffness","BeyondDynamicBone.CurveSerializeData");
    Require(referenceClass(next.restorationStiffness)==curve,"cloth restoration stiffness type differs");
    next.poseRatio=field("animationPoseRatio","System.Single");
    next.simulate=field("clothSimulateWeight","System.Single");
    next.blend=field("blendWeight","System.Single");
    try {
      AngleLimitFields limit;
      limit.constraint=field("angleLimitConstraint",nullptr);
      const auto constraint=referenceClass(limit.constraint);
      limit.enabled=Models::Field(constraint,"useAngleLimit","System.Boolean");
      limit.degrees=Models::Field(constraint,"limitAngle","BeyondDynamicBone.CurveSerializeData");
      limit.stiffness=Models::Field(constraint,"stiffness","System.Single");
      Require(referenceClass(limit.degrees)==curve,"cloth angle limit curve type differs");
      next.angleLimit=limit;
    }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] angle limit metadata=%s",error.what());}
    try {
      InertiaFields inertia;
      inertia.constraint=field("inertiaConstraint",nullptr);
      const auto constraint=referenceClass(inertia.constraint);
      inertia.world=Models::Field(constraint,"worldInertia","System.Single");
      inertia.local=Models::Field(constraint,"localInertia","System.Single");
      inertia.worldSmoothing=Models::Field(constraint,"movementInertiaSmoothing","System.Single");
      next.inertia=inertia;
    }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] inertia metadata=%s",error.what());}
    try {
      MotionLimitFields motion;
      motion.constraint=field("motionConstraint",nullptr);
      const auto constraint=referenceClass(motion.constraint);
      motion.enabled=Models::Field(constraint,"useMaxDistance","System.Boolean");
      motion.distance=Models::Field(constraint,"maxDistance","BeyondDynamicBone.CurveSerializeData");
      Require(referenceClass(motion.distance)==curve,"cloth maximum distance curve type differs");
      next.motionLimit=motion;
    }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] maximum distance metadata=%s",error.what());}
    try {
      const auto object=find("Beyond.Gameplay.Core.CharInteractPerform","TmpObjectInst");
      const auto root=Models::Field(object,"go","UnityEngine.GameObject");
      const auto animator=method(object,"get_animator",{},"UnityEngine.Animator");
      if(Entry::Install(object,"Init",{"System.String"},"System.Void",false,
                        (void*)PerformInit,(void**)&originalPerformInit)){
        next.performRoot=root;
        next.performAnimator=animator;
      }
    }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] performance metadata=%s",error.what());}
    api=std::move(next);
  }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] metadata=%s",error.what());}
}

void InvalidateAnimationCloth(const Target& target) {
  auto animator=target.animator.Get();
  RuntimeStage::InvalidateClothForAnimator(animator);
  if(auto rootGo=target.root.Get();Alive(rootGo))RuntimeGlobalBonePoses::RefreshRootCloth(rootGo);
  else if(auto obj=target.object.Get();Alive(obj))RuntimeGlobalBonePoses::RefreshRootCloth(obj);
  auto group=RuntimeGameBones::rigs.find(animator);
  if(group==RuntimeGameBones::rigs.end()||group->second.animator.Get()!=animator)return;
  for(auto& [package,rig]:group->second.packages){
    for(auto& chain:rig.cloth)RuntimeGameBones::RestoreCloth(chain);
    rig.cloth.clear();
    rig.clothBound=false;
    rig.planDirty=true;
  }
}

void Active(void* object,unsigned char enabled) {
  void* args[]={&enabled};
  Call(api.setActive,object,args);
}

void Retire(Binding& binding) {
  const auto host=binding.host.Get();
  if(binding.destroying||!Alive(host))return;
  // Invalidate the animation view only after the host is inactive. Unity
  // owns the component shutdown and any outstanding solver/build jobs.
  Active(host,0);
  void* args[]={host};
  Call(RuntimeShapes::api.destroy,nullptr,args);
  binding.destroying=true;
  InvalidateAnimationCloth(binding.target);
}

void Reset(Binding& binding) {
  binding.host={};
  binding.component={};
  binding.destroying=false;
  binding.ready=false;
  binding.pendingTeam=0;
}

template<class T> void Set(void* object,void* field,T value) {
  il2cpp_field_set_value(object,field,&value);
}

Ref ReadConfigObject(void* object,void* field) {
  void* value=nullptr;
  il2cpp_field_get_value(object,field,&value);
  Require(value,"native cloth configuration is incomplete");
  return Ref::Make(value,false);
}

void WriteCurveValue(void* curve,float value) {
  Set(curve,api.curveValue,value);
  Set(curve,api.useCurve,uint8_t(0));
}

void WriteSettings(void* data,const EiemControlProgram::ClothProfile& configuration) {
  auto damping=ReadConfigObject(data,api.damping);
  Ref restoration,restorationStiffness;
  if(configuration.angleRestoration){
    restoration=ReadConfigObject(data,api.restoration);
    restorationStiffness=ReadConfigObject(restoration.Get(),api.restorationStiffness);
  }
  Ref angleLimit,limitDegrees;
  if(configuration.angleLimit){
    angleLimit=ReadConfigObject(data,api.angleLimit.constraint);
    limitDegrees=ReadConfigObject(angleLimit.Get(),api.angleLimit.degrees);
  }
  Ref motionLimit,distance;
  if(configuration.maxDistance){
    motionLimit=ReadConfigObject(data,api.motionLimit.constraint);
    distance=ReadConfigObject(motionLimit.Get(),api.motionLimit.distance);
  }
  const auto& inertia=configuration.inertia;
  auto inertiaData=inertia.HasOverrides()?ReadConfigObject(data,api.inertia.constraint):Ref{};
  Set(data,api.gravity,configuration.gravity);
  Set(data,api.poseRatio,configuration.animationPoseRatio);
  WriteCurveValue(damping.Get(),configuration.damping);
  if(configuration.angleRestoration){
    Set(restoration.Get(),api.restorationEnabled,uint8_t(1));
    WriteCurveValue(restorationStiffness.Get(),*configuration.angleRestoration);
  }
  if(configuration.angleLimit){
    Set(angleLimit.Get(),api.angleLimit.enabled,uint8_t(1));
    Set(angleLimit.Get(),api.angleLimit.stiffness,configuration.angleLimit->stiffness);
    WriteCurveValue(limitDegrees.Get(),configuration.angleLimit->degrees);
  }
  if(configuration.maxDistance){
    Set(motionLimit.Get(),api.motionLimit.enabled,uint8_t(1));
    WriteCurveValue(distance.Get(),*configuration.maxDistance);
  }
  if(inertia.world)Set(inertiaData.Get(),api.inertia.world,*inertia.world);
  if(inertia.local)Set(inertiaData.Get(),api.inertia.local,*inertia.local);
  if(inertia.worldSmoothing)Set(inertiaData.Get(),api.inertia.worldSmoothing,*inertia.worldSmoothing);
}

void AppendChildren(void* parent,void* keep,const Ref& list) {
  const auto count=Scalar<int>(Models::api.childCount,parent);
  for(int i=0;i<count;++i){
    void* index[]={&i};
    auto child=Call(Models::api.getChild,parent,index);
    if(child&&child!=keep){void* args[]={child};Call(api.listAdd,list.Get(),args);}
  }
}

const EiemControlProgram::ClothProfile& Settings(const Target& target,const Profile& profile) {
  return target.preview?profile.previewSettings:profile.settings;
}

void Start(Binding& binding,const Profile& profile) {
  using GameAnimationCloth::api;
  auto& native=RuntimeGlobalCloth::api;
  auto bone=binding.target.bone.Get(),parent=binding.target.parent.Get();
  auto animator=binding.target.animator.Get(),object=binding.target.object.Get();
  Require(Alive(bone)&&Alive(parent)&&Alive(animator)&&Alive(object)&&Call(Models::api.parent,bone)==parent,
          "native cloth target retired or reparented");
  auto data=Ref::Make(il2cpp_object_new(native.dataClass),false);
  Require(data.Get(),"cannot allocate native cloth configuration");
  Call(native.dataCtor,data.Get());
  auto rootList=ReadConfigObject(data.Get(),api.roots);
  auto ignoreList=ReadConfigObject(data.Get(),api.ignored);
  Require(rootList.Get()!=ignoreList.Get(),"native cloth root and exclusion lists are shared");
  void* rootArgs[]={parent};
  Call(native.listAdd,rootList.Get(),rootArgs);
  // Native BoneCloth expands each root into its whole subtree. Explicitly
  // exclude siblings and the target's children to give it one output bone.
  AppendChildren(parent,bone,ignoreList);
  AppendChildren(bone,nullptr,ignoreList);
  Set(data.Get(),native.type,int32_t(1));        // BoneCloth
  Set(data.Get(),native.connection,int32_t(0));  // Line
  const bool spawnedStage=RuntimeStage::IsAnimatorSpawned(animator);
  Set(data.Get(),native.mode,int32_t(spawnedStage?0:10));       // Normal for spawned stand-ins, AnimatorLinkage for live rigs
  Set(data.Get(),native.rootRotation,0.f);
  const auto& settings=Settings(binding.target,profile);
  WriteSettings(data.Get(),settings);
  Set(data.Get(),native.simulate,1.f);
  // The native team can build with zero blend. Enable bone output once
  // TeamManager confirms this instance owns the team.
  Set(data.Get(),native.blend,0.f);

  const auto name=EiemPhysicsComponentIdentity::Name("GlobalCloth","00000000000000000000000000000000");
  auto label=Ref::Make(il2cpp_string_new(name.c_str()),false);
  binding.host=Ref::Make(il2cpp_object_new(native.gameObject),false);
  Require(label.Get()&&binding.host.Get(),"cannot allocate native cloth host");
  auto host=binding.host.Get();
  void* ctor[]={label.Get()};
  Call(native.ctor,host,ctor);
  Active(host,0);
  unsigned char keepWorld=0;
  void* parentArgs[]={Call(Models::api.goTransform,object),&keepWorld};
  Require(Alive(parentArgs[0]),"Animator host Transform retired");
  Call(native.setParent,Call(Models::api.goTransform,host),parentArgs);
  void* add[]={api.type.Get()};
  binding.component=Ref::Make(Call(native.add,host,add),false);
  auto component=binding.component.Get();
  Require(Alive(component),"native cloth AddComponent failed");
  Call(native.disableAutoBuild,component);
  void* dataArgs[]={data.Get()};
  Call(native.setData,component,dataArgs);
  Require(Call(api.data,component)==data.Get(),"native cloth configuration readback differs");
  Call(native.initProperties,component);
  Active(host,1);
  Require(Scalar<unsigned char>(native.build,component),"native cloth BuildAndRun rejected the chain");
  binding.settings=settings;
  binding.blend=0.f;
  InvalidateAnimationCloth(binding.target);
  Log("[GLOBAL-CLOTH-BUILD] rule=%s animator=%p bone=%p component=%p",
      profile.rule->id.c_str(),animator,bone,component);
}

void RefreshProfiles() {
  std::fill(profiles.begin(),profiles.end(),Profile{});
  activeProfiles=0;
  for(size_t order=0;order<RuntimeControls::globalCloths.size();++order){
    const auto& [owner,rule]=RuntimeControls::globalCloths[order];
    try {
      const auto& state=RuntimeControls::EffectiveValues(owner->id);
      if(!rule->enabled->Evaluate(state))continue;
      const auto blend=rule->blend->Evaluate(state);
      Require(std::isfinite(blend)&&blend>=0&&blend<=1,"global cloth blend must be in [0, 1]");
      if(blend==0)continue;
      const auto configuration=rule->settings.Evaluate(state);
      const auto preview=rule->settings.HasPreviewOverrides()?rule->settings.Evaluate(state,true):configuration;
      Require(!configuration.angleLimit||api.angleLimit.constraint,"native cloth angle limit unavailable");
      Require(!(configuration.inertia.HasOverrides()||preview.inertia.HasOverrides())||api.inertia.constraint,
              "native cloth inertia unavailable");
      Require(!(configuration.maxDistance||preview.maxDistance)||api.motionLimit.constraint,
              "native cloth maximum distance unavailable");
      for(const auto& path:rule->paths){
        auto& profile=profiles[paths.at(path)];
        if(profile.rule)continue;
        profile={rule,configuration,preview,float(blend),order};
        ++activeProfiles;
      }
    }catch(const std::exception& error){
      Log("[GLOBAL-CLOTH-GAP] mod=%s rule=%s reason=%s",owner->id.c_str(),rule->id.c_str(),error.what());
    }
  }
}

void IndexPaths() {
  paths.clear();
  suffixes.clear();
  for(const auto& [owner,rule]:RuntimeControls::globalCloths)
    for(const auto& path:rule->paths){
      const auto [entry,inserted]=paths.try_emplace(path,paths.size());
      if(!inserted||path.compare(0,3,"**/")!=0)continue;
      auto end=path.rfind('/');
      auto& suffix=suffixes[path.substr(end+1)].emplace_back(Suffix{entry->second,{}});
      while(end>2){
        const auto start=path.rfind('/',end-1);
        suffix.parents.push_back(path.substr(start+1,end-start-1));
        end=start;
      }
    }
  profiles.resize(paths.size());
}

using Matches=std::map<void*,std::vector<size_t>>;

Matches MatchSkinBones(const std::vector<void*>& skins,void* transform,const Matches& exact) {
  std::set<void*> visited;
  Matches used;
  std::map<void*,std::string> names;
  std::map<void*,void*> parents;
  const auto name=[&](void* node)->const std::string& {
    auto [entry,inserted]=names.try_emplace(node);
    if(inserted)entry->second=String(Call(RuntimeShapes::api.name,node));
    return entry->second;
  };
  const auto parent=[&](void* node){
    if(suffixes.empty())return Call(Models::api.parent,node);
    auto [entry,inserted]=parents.try_emplace(node);
    if(inserted)entry->second=Call(Models::api.parent,node);
    return entry->second;
  };
  for(auto skin:skins) {
    const auto& displayPalettes=RuntimeGameBones::DisplayPose::installed;
    const auto display=displayPalettes.find(skin);
    auto palette=display!=displayPalettes.end()&&display->second->installed&&display->second->renderer.Get()==skin?
      display->second->native:Ref::Make(Call(RuntimeShapes::api.bones,skin),false);
    if(!palette.Get())continue;
    for(auto bone:Models::ReferenceArray(palette.Get())) {
      for(auto node=bone;node&&node!=transform&&visited.insert(node).second;node=parent(node)) {
        if(auto literal=exact.find(node);literal!=exact.end())used.emplace(node,literal->second);
        if(suffixes.empty()){
          if(used.size()==exact.size())return used;
          continue;
        }
        auto tail=suffixes.find(name(node));
        if(tail==suffixes.end())continue;
        for(const auto& selector:tail->second){
          auto ancestor=node;
          const auto matches=std::all_of(selector.parents.begin(),selector.parents.end(),[&](const auto& segment){
            ancestor=parent(ancestor);
            return ancestor&&ancestor!=transform&&name(ancestor)==segment;
          });
          if(matches&&GameAnimationCloth::Descendant(node,transform))used[node].push_back(selector.profile);
        }
      }
    }
  }
  return used;
}

void* GetComponent(void* root,const Ref& type) {
  void* args[]={type.Get()};
  return args[0]?Call(api.getComponent,root,args):nullptr;
}

void* InstanceAnimator(const ModelSource& source) {
  auto root=source.root.Get();
  if(source.kind==OwnerKind::Timeline)return source.owner.Get();
  if(source.kind==OwnerKind::World){
    auto model=source.owner.Get();
    if(!model||Call(Models::api.getModel,model)!=root)return nullptr;
    auto entity=Call(Models::api.modelEntity,model);
    if(!entity||Scalar<unsigned char>(Models::api.released,entity))return nullptr;
    auto animation=Call(Models::api.animationCom,entity);
    return animation&&Scalar<unsigned char>(Models::api.animationValid,animation)?
      Call(Models::api.animationAnimator,animation):nullptr;
  }
  if(source.kind==OwnerKind::Performance){
    auto owner=source.owner.Get();
    return owner?Call(api.performAnimator,owner):nullptr;
  }
  if(source.kind==OwnerKind::Preview){
    if(auto component=GetComponent(root,api.previewType);Alive(component)){
      void* animator=nullptr;
      il2cpp_field_get_value(component,api.previewAnimator,&animator);
      return animator;
    }
  }
  // Standalone prefabs can own an Animator directly or on a child transform
  // (e.g. spawned game:<char_id> stand-ins). Do not walk upward into the scene.
  if(auto ownerAnim=source.owner.Get();Alive(ownerAnim)&&RuntimeStage::IsAnimatorSpawned(ownerAnim))
    return ownerAnim;
  if(auto direct=GetComponent(root,RuntimeGameBones::api.animatorType);Alive(direct))return direct;
  if(Models::api.components&&RuntimeGameBones::api.animatorType.Get()){
    unsigned char inactive=1;
    void* args[]={RuntimeGameBones::api.animatorType.Get(),&inactive};
    auto arr=Ref::Make(Call(Models::api.components,root,args),false);
    auto items=Models::ReferenceArray(arr.Get());
    if(!items.empty()&&Alive(items.front()))return items.front();
  }
  return nullptr;
}

void Discover(Root& owner,const Ref& animator) {
  const auto& game=RuntimeGameBones::api;
  Require(game.animatorType.Get()&&game.skinType.Get()&&GameAnimationCloth::api.type.Get(),
          "Animator, skin or cloth bindings unavailable");
  auto root=owner.source.root.Get();
  auto transform=Call(Models::api.goTransform,root);
  if(!Alive(transform))return;
  if(!Alive(animator.Get()))return;
  const auto animatorRoot=Call(game.componentTransform,animator.Get());
  auto object=Call(Models::api.componentGo,animator.Get());
  if(!Alive(animatorRoot)||!Alive(object))return;
  owner.animator=Ref::Make(animator.Get(),true);
  const auto objectRef=Ref::Make(object,true);
  Matches exact;
  for(const auto& [path,profile]:paths){
    if(path.compare(0,3,"**/")==0)continue;
    if(!findTransform)findTransform=Exact(RuntimeShapes::api.transformClass,"Find",{"System.String"},"UnityEngine.Transform",false);
    Require(findTransform,"Transform.Find metadata absent");
    auto name=Ref::Make(il2cpp_string_new(path.c_str()),false);
    void* args[]={name.Get()};
    auto bone=Call(findTransform,transform,args);
    if(Alive(bone))exact[bone].push_back(profile);
  }
  if(exact.empty()&&suffixes.empty())return;
  struct CompanionRig {
    std::vector<void*> skins;
    std::shared_ptr<std::vector<Ref>> renderers=std::make_shared<std::vector<Ref>>();
  };
  std::vector<void*> nativeSkins;
  std::map<std::pair<std::string_view,std::string_view>,CompanionRig> companionRigs;
  unsigned char inactive=1;
  void* args[]={game.skinType.Get(),&inactive};
  const auto skins=Ref::Make(Call(Models::api.components,root,args),false);
  for(auto skin:Models::ReferenceArray(skins.Get())){
    if(!Alive(skin))continue;
    if(owner.source.kind==OwnerKind::Timeline&&RuntimeGameBones::SkinAnimator(skin)!=animator.Get())continue;
    const auto binding=RuntimeShapes::bound.find(skin);
    if(binding==RuntimeShapes::bound.end()||binding->second.renderer.Get()!=skin||!binding->second.animationCompanion){
      nativeSkins.push_back(skin);
      continue;
    }
    const auto spec=RuntimeControls::specs.find(binding->second.marker);
    if(spec==RuntimeControls::specs.end()||spec->second.skeleton.empty())continue;
    auto& rig=companionRigs[{spec->second.package,spec->second.skeleton}];
    rig.skins.push_back(skin);
    rig.renderers->push_back(binding->second.renderer);
  }
  const bool preview=owner.source.kind==OwnerKind::Preview;
  std::vector<Target> candidates;
  const auto native=MatchSkinBones(nativeSkins,transform,exact);
  const auto addCandidates=[&](Matches used,std::shared_ptr<const std::vector<Ref>> companions){
    std::map<size_t,size_t> usage;
    const auto first=candidates.size();
    if(companions)for(const auto& [bone,matches]:native)used.erase(bone);
    for(auto& [bone,matches]:used){
      if(!Alive(bone))continue;
      auto parent=Call(Models::api.parent,bone);
      if(!Alive(parent)||!GameAnimationCloth::Descendant(parent,animatorRoot))continue;
      for(auto profile:matches)++usage[profile];
      candidates.push_back({std::move(matches),Ref::Make(bone,true),Ref::Make(parent,true),
                            owner.animator,objectRef,owner.source.root,preview,companions});
    }
    for(size_t i=first;i<candidates.size();++i){
      auto& matches=candidates[i].profiles;
      matches.erase(std::remove_if(matches.begin(),matches.end(),[&](size_t profile){
        return usage.at(profile)!=1;
      }),matches.end());
    }
  };
  addCandidates(native,{});
  for(const auto& [key,rig]:companionRigs)
    addCandidates(MatchSkinBones(rig.skins,transform,exact),rig.renderers);
  if(candidates.empty())return;
  // A chain can start running after the model-ready callback. Skip its
  // possible output bones even when the solver is currently idle.
  const auto chains=GameAnimationCloth::Collect(root,transform,[](void*){return true;},true);
  for(auto& target:candidates){
    if(target.profiles.empty())continue;
    const auto bone=target.bone.Get();
    const auto own=bindings.find(bone);
    if(RuntimeBones::bones.count(bone)||std::any_of(chains.begin(),chains.end(),[&](const auto& chain){
      return (own==bindings.end()||own->second.component.Get()!=chain.component.Get())&&
        GameAnimationCloth::MayMove(chain,bone);
    }))continue;
    owner.targets.push_back(std::move(target));
  }
  if(!owner.targets.empty())
    Log("[GLOBAL-CLOTH-BIND] path=%s root=%p animator=%p source=%d bones=%zu",
        owner.source.path.c_str(),root,animator.Get(),int(owner.source.kind),owner.targets.size());
}

bool CompanionActive(const Target& target) {
  if(!target.companionSkins)return true;
  for(const auto& reference:*target.companionSkins){
    const auto skin=reference.Get();
    if(!skin)continue;
    const auto found=RuntimeShapes::bound.find(skin);
    if(found==RuntimeShapes::bound.end())continue;
    const auto& binding=found->second;
    if(binding.renderer.Get()==skin&&binding.animationCompanion&&binding.nativeEnabled&&
       RuntimeShapes::AllowsVisibility(binding,skin)&&Alive(skin))return true;
  }
  return false;
}

void Reconcile(bool lifecycleChanged) {
  std::map<void*,ModelSource> live;
  const auto add=[&](const Ref& ref,const std::string& path,OwnerKind kind,const Ref& owner=Ref{}){
    auto object=ref.Get();
    if(!Alive(object))return;
    auto found=live.find(object);
    if(found!=live.end()&&found->second.kind>=kind)return;
    auto logical=Models::NormalizeAssetPath(path);
    if(!EiemCharacterMods::Character(logical).empty())
      live.insert_or_assign(object,ModelSource{ref,owner,std::move(logical),kind});
  };
  for(const auto& [key,clone]:Models::liveControlledClones)add(clone.root,clone.path,OwnerKind::Standalone);
  for(const auto& [key,clone]:Models::liveMaterialClones)add(clone.root,clone.path,OwnerKind::Standalone);
  for(auto it=performance.begin();it!=performance.end();){
    auto& source=it->second;
    if(!source.owner.Get()||!Alive(source.root.Get()))it=performance.erase(it);
    else {add(source.root,source.path,source.kind,source.owner);++it;}
  }
  for(const auto& [key,part]:Models::liveParts)if(part.part.Get())
    add(part.root,part.path,part.model.handle?OwnerKind::World:OwnerKind::Standalone,part.model);
  for(const auto& [key,model]:Models::liveUIModels)if(model.loader.Get())
    add(model.root,model.path,OwnerKind::Preview,model.loader);
  for(const auto& [key,inst]:RuntimeStage::slots){
    if(!inst.active||!inst.isSpawned||!Alive(inst.root.Get()))continue;
    std::string stagePath;
    if(inst.gameSpawn&&!inst.gameSpawn->logicalPath.empty())stagePath=inst.gameSpawn->logicalPath;
    else if(!inst.metrics.code.empty())
      stagePath="assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0000_"+inst.metrics.code+"_postmodel.prefab";
    else if(!inst.metrics.authorId.empty()){
      std::string safeAuthor;
      for(unsigned char ch:inst.metrics.authorId){
        if(std::isalnum(ch))safeAuthor.push_back(char(std::tolower(ch)));
      }
      if(!safeAuthor.empty())
        stagePath="assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0000_"+safeAuthor+"_postmodel.prefab";
    }
    if(!stagePath.empty())add(inst.root,stagePath,OwnerKind::Standalone,inst.animator);
  }
  for(const auto& [key,reference]:timelineActors){
    auto animator=reference.Get();
    if(key!=animator||!Alive(animator))continue;
    auto object=Call(Models::api.componentGo,animator);
    if(Alive(object)&&!live.count(object))
      live.emplace(object,ModelSource{Ref::Make(object,true),reference,{},OwnerKind::Timeline});
  }

  pendingOwners=false;
  std::map<void*,const Target*> matched;
  for(const auto& [object,source]:live){
    auto found=roots.find(object);
    const bool newSource=found==roots.end()||found->second.source.kind!=source.kind||
       found->second.source.root.Get()!=object||found->second.source.owner.Get()!=source.owner.Get()||
       found->second.source.path!=source.path;
    if(newSource||lifecycleChanged||found->second.awaitingAnimator){
      try {
        const auto animator=Ref::Make(InstanceAnimator(source),false);
        if(newSource||found->second.animator.Get()!=animator.Get()){
          found=roots.insert_or_assign(object,Root{source}).first;
          Discover(found->second,animator);
        }
        found->second.awaitingAnimator=!Alive(animator.Get())&&source.kind!=OwnerKind::Standalone;
      }catch(const std::exception& error){
        if(newSource)found=roots.insert_or_assign(object,Root{source}).first;
        found->second.awaitingAnimator=false;
        Log("[GLOBAL-CLOTH-GAP] path=%s bind=%s",source.path.c_str(),error.what());
      }
    }
    pendingOwners|=found->second.awaitingAnimator;
    for(const auto& target:found->second.targets)
      if(auto bone=target.bone.Get();bone&&CompanionActive(target)){
        auto [match,inserted]=matched.try_emplace(bone,&target);
        if(!inserted){
          const bool currentCompanion=bool(match->second->companionSkins);
          const bool nextCompanion=bool(target.companionSkins);
          if(currentCompanion!=nextCompanion?!nextCompanion:target.preview)match->second=&target;
        }
      }
  }
  for(auto& [bone,binding]:bindings){
    if(auto found=matched.find(bone);found!=matched.end()){
      if(binding.target.bone.Get()!=bone||binding.target.animator.Get()!=found->second->animator.Get()||
         binding.target.parent.Get()!=found->second->parent.Get()){
        Retire(binding);
        binding.failed=false;
      }
      binding.target=*found->second;
      matched.erase(found);
    }else binding.target.profiles.clear();
  }
  for(const auto& [bone,target]:matched)bindings.try_emplace(bone,Binding{*target});
  for(auto it=roots.begin();it!=roots.end();)
    if(live.count(it->first))++it;else it=roots.erase(it);
}

bool Update(Binding& binding,const Profile* profile) {
  if(binding.host.handle&&!Alive(binding.host.Get()))Reset(binding);
  if(binding.destroying)return true;
  if(binding.failed){
    Retire(binding);
    return binding.destroying;
  }
  if(!profile){
    Retire(binding);
    return binding.destroying;
  }
  const auto& settings=Settings(binding.target,*profile);
  // Omitted overrides have to recover the native constructor defaults.
  if(binding.host.Get()&&
      (binding.settings.angleRestoration.has_value()!=settings.angleRestoration.has_value()||
       binding.settings.angleLimit.has_value()!=settings.angleLimit.has_value()||
       binding.settings.maxDistance.has_value()!=settings.maxDistance.has_value()||
       binding.settings.inertia.DropsOverride(settings.inertia))){
    Retire(binding);
    return binding.destroying;
  }
  const auto animator=binding.target.animator.Get();
  if(!binding.ready&&!Scalar<unsigned char>(RuntimeGameBones::api.active,animator))return true;
  if(!binding.host.Get()){
    Start(binding,*profile);
  }
  auto component=binding.component.Get();
  if(!binding.ready){
    auto process=Ref::Make(Call(GameAnimationCloth::api.process,component),false);
    if(!process.Get()||!Scalar<unsigned char>(GameAnimationCloth::api.running,process.Get()))return true;
    auto team=Scalar<int>(api.team,process.Get());
    if(team<=0)return true;
    if(!RuntimeStage::IsAnimatorSpawned(animator)){
      auto manager=Ref::Make(Call(api.teamManager),false);
      if(!manager.Get())return true;
      void* registry=nullptr;
      il2cpp_field_get_value(manager.Get(),api.teamAnimators,&registry);
      if(!registry)return true;
      void* registeredAnimator=nullptr;
      void* lookup[]={&team,&registeredAnimator};
      if(!Scalar<unsigned char>(api.tryGetTeamAnimator,registry,lookup)||!Alive(registeredAnimator)){
        if(binding.pendingTeam!=team){
          binding.pendingTeam=team;
          Log("[GLOBAL-CLOTH-WAIT] rule=%s team=%d expectedAnimator=%d",
              profile->rule->id.c_str(),team,Models::Id(animator));
        }
        return true;
      }
      if(registeredAnimator!=animator)
        throw std::runtime_error("native cloth team "+std::to_string(team)+" Animator mismatch: expected "+
          std::to_string(Models::Id(animator))+", registered "+std::to_string(Models::Id(registeredAnimator)));
    }
    binding.ready=true;
    binding.pendingTeam=0;
    Log("[GLOBAL-CLOTH-READY] rule=%s component=%p team=%d animator=%d",
        profile->rule->id.c_str(),component,team,Models::Id(animator));
  }
  const bool settingsChanged=!(binding.settings==settings);
  const bool blendChanged=binding.blend!=profile->blend;
  if(settingsChanged||blendChanged){
    Require(Alive(component),"native cloth component retired");
    if(!Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy,binding.host.Get()))return true;
    if(settingsChanged){
      const auto data=Ref::Make(Call(GameAnimationCloth::api.data,component),false);
      Require(data.Get(),"native cloth configuration retired");
      WriteSettings(data.Get(),settings);
      Set(data.Get(),api.blend,profile->blend);
      // Keep the owned component's animated properties and their native
      // cached values in sync with the serialized settings.
      Call(api.initProperties,component);
    }
    if(blendChanged)GameAnimationCloth::Write(component,{1.f,profile->blend});
    if(settingsChanged)Call(api.setParameterChange,component);
    binding.settings=settings;
    binding.blend=profile->blend;
  }
  return false;
}

bool CorrectsPreviewRotation(const Binding& binding) {
  return binding.target.preview&&binding.ready&&
         !binding.destroying&&!binding.failed&&binding.blend>0.f;
}

bool PreservesProjectedTwist(void* bone,void* animator,void* component) {
  auto it=bindings.find(bone);
  if(it==bindings.end())return false;
  const auto& binding=it->second;
  return CorrectsPreviewRotation(binding)&&binding.target.bone.Get()==bone&&
         binding.target.animator.Get()==animator&&binding.component.Get()==component;
}

void UpdateNative(void* self,void* info,void (*update)(void*,void*)) {
  static thread_local bool correcting=false;
  if(!RuntimeGameBones::OnMainThread()||previewRotationBones.empty()||
     correcting||!active.load(std::memory_order_relaxed)||
     RuntimeControls::panel.modsHidden||RuntimeControls::panel.stopping){
    update(self,info);
    return;
  }
  struct Guard {
    bool& flag;
    explicit Guard(bool& flag):flag(flag){flag=true;}
    ~Guard(){flag=false;}
  } guard(correcting);
  struct Pose {
    void* bone;
    Ref component;
    EiemAuthorBoneAnimation::TransformSample animated;
  };
  std::vector<Pose> poses;
  try {
    poses.reserve(previewRotationBones.size());
    for(auto bone:previewRotationBones){
      if(auto projection=GameAnimationCloth::projection;projection&&projection->segmentInputs.count(bone))continue;
      const auto it=bindings.find(bone);
      if(it==bindings.end()||!CorrectsPreviewRotation(it->second))continue;
      const auto& binding=it->second;
      const auto animator=binding.target.animator.Get();
      const auto host=binding.host.Get();
      if(binding.target.bone.Get()!=bone||!Alive(bone)||!Alive(animator)||
         !Alive(binding.component.Get())||!Alive(host)||
         !Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy,host))continue;
      poses.push_back({bone,binding.component,RuntimeGameBones::ReadPose(bone)});
    }
  }catch(const std::exception& error){
    static unsigned failures=0;
    if(failures++<3)Log("[GLOBAL-CLOTH-GAP] preview input=%s",error.what());
  }
  update(self,info);
  for(const auto& pose:poses)try {
    const auto it=bindings.find(pose.bone);
    const auto component=pose.component.Get();
    if(it==bindings.end()||!CorrectsPreviewRotation(it->second)||
       it->second.target.bone.Get()!=pose.bone||it->second.component.Get()!=component||
       !Alive(component)||!Alive(pose.bone))continue;
    auto solved=RuntimeGameBones::ReadPose(pose.bone);
    const EiemAuthorBoneAnimation::Rotation native{solved[3],solved[4],solved[5],solved[6]};
    GameAnimationCloth::PreserveSegmentTwist(pose.animated,solved);
    const EiemAuthorBoneAnimation::Rotation corrected{solved[3],solved[4],solved[5],solved[6]};
    if(RuntimeBones::SameRotation(native,corrected))continue;
    RuntimeBones::BindMethods();
    RuntimeBones::WriteRotation(pose.bone,corrected);
  }catch(const std::exception& error){
    static unsigned failures=0;
    if(failures++<3)Log("[GLOBAL-CLOTH-GAP] preview output=%s",error.what());
  }
}

void Frame() noexcept {
  if(!api.gameObject||(bindings.empty()&&RuntimeControls::globalCloths.empty()))return;
  try {
    if(!RuntimeShapes::enabled||!RuntimeShapes::Main())return;
    static int lastFrame=-1;
    static bool lastEnabled=false;
    const auto frame=RuntimeShapes::lastFrame;
    if(lastFrame==frame)return;
    lastFrame=frame;
    const bool enabled=active.load(std::memory_order_relaxed)&&
        !RuntimeControls::panel.modsHidden&&!RuntimeControls::panel.stopping;
    bool refresh=enabled!=lastEnabled;
    lastEnabled=enabled;
    if(controls!=RuntimeControls::revision){
      controls=RuntimeControls::revision;
      roots.clear();
      for(auto& [bone,binding]:bindings){
        binding.target.profiles.clear();
        binding.failed=false;
      }
      owners=values=~uint64_t(0);
      IndexPaths();
      refresh=true;
    }
    if(values!=RuntimeControls::globalClothRevision){
      values=RuntimeControls::globalClothRevision;
      RefreshProfiles();
      refresh=true;
    }
    const bool lifecycleChanged=owners!=Models::ownerRevision||clones!=Models::materialCloneRevision||
                                seenTimelineRevision!=timelineRevision||
                                seenStageSpawnRevision!=RuntimeStage::spawnRevision;
    const bool companionChanged=companionVisibility!=RuntimeShapes::companionVisibilityRevision;
    if(((enabled&&activeProfiles)||!bindings.empty())&&
       (lifecycleChanged||companionChanged||(enabled&&pendingOwners&&frame%8==0))){
      Reconcile(lifecycleChanged);
      owners=Models::ownerRevision;
      clones=Models::materialCloneRevision;
      seenTimelineRevision=timelineRevision;
      seenStageSpawnRevision=RuntimeStage::spawnRevision;
      companionVisibility=RuntimeShapes::companionVisibilityRevision;
      refresh=true;
    }
    if(!refresh&&(!pending||frame%8!=0))return;
    pending=false;
    previewRotationBones.clear();
    for(auto it=bindings.begin();it!=bindings.end();){
      auto& [key,binding]=*it;
      const auto bone=binding.target.bone.Get();
      const Profile* profile=nullptr;
      if(enabled&&bone==key&&Alive(bone)&&Alive(binding.target.animator.Get())&&
         Alive(binding.target.object.Get())&&!RuntimeBones::bones.count(bone)){
        for(auto index:binding.target.profiles){
          const auto& candidate=profiles.at(index);
          if(candidate.rule&&(!profile||candidate.order<profile->order))profile=&candidate;
        }
      }
      try {
        pending|=Update(binding,profile);
      }catch(const std::exception& error){
        binding.failed=true;
        pending=true;
        Log("[GLOBAL-CLOTH-GAP] bone=%p reason=%s",bone,error.what());
      }
      if(profile&&CorrectsPreviewRotation(binding))previewRotationBones.push_back(key);
      if(!profile&&!binding.destroying&&!Alive(binding.host.Get())&&
         (binding.target.profiles.empty()||bone!=key||!Alive(bone)))it=bindings.erase(it);
      else ++it;
    }
  }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] update=%s",error.what());}
}
} // namespace RuntimeGlobalCloth
