#pragma once
namespace Entry {

namespace RuntimeGlobalBonePoses {
void RefreshRootCloth(void* rootGo) noexcept;
bool OwnsTransform(void* transform) noexcept;
}
namespace RuntimeCharacterSurface {
bool IsAllowedCharacterOrNpcHelper(void* hlp) noexcept;
}

namespace RuntimeGlobalCloth {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
namespace Models=FullResourceReload;

struct Profile {
  const EiemControlProgram::GlobalCloth* rule=nullptr;
  std::string package;
  EiemControlProgram::ClothProfile settings,previewSettings;
  float blend=0;
  size_t order=0;
};
struct Suffix { size_t profile; std::vector<std::string> parents; };
std::vector<Profile> profiles;
std::map<std::string,size_t> paths;
std::map<std::string,std::vector<Suffix>> suffixes;
size_t activeProfiles=0;

#ifndef EIEM_GLOBAL_CLOTH_TYPES_DEFINED
enum class OwnerKind { Helper, Standalone, Performance, World, Preview, Timeline };
#endif
struct Target {
  std::vector<size_t> profiles;
  Ref bone,parent,animator,object,root,animComp;
  bool preview=false;
  OwnerKind ownerKind=OwnerKind::Standalone;
  std::shared_ptr<const std::vector<Ref>> companionSkins;
};
#ifndef EIEM_GLOBAL_CLOTH_TYPES_DEFINED
struct ModelSource {
  Ref root,owner;
  std::string path;
  OwnerKind kind=OwnerKind::Standalone;
};
#endif
struct Root {
  ModelSource source;
  Ref animator;
  std::vector<Target> targets;
  bool awaitingAnimator=false;
};
struct TeamKey {
  void* animator=nullptr;
  std::string packageId,ruleId;
  bool preview=false;
  bool companion=false;
  size_t partition=0;
  bool operator<(const TeamKey& o) const noexcept {
    return std::tie(animator,packageId,ruleId,preview,companion,partition)<
           std::tie(o.animator,o.packageId,o.ruleId,o.preview,o.companion,o.partition);
  }
};
struct Binding {
  std::vector<Target> targets;
  std::vector<void*> boneKeys;
  std::vector<void*> retiringBoneKeys;
  std::unordered_set<void*> multiLinkBones;
  Ref animator,object,root,animComp;
  bool preview=false;
  OwnerKind ownerKind=OwnerKind::Standalone;
  const Profile* activeProfile=nullptr;
  Ref host,component;
  std::vector<Ref> colliderHosts;
  std::vector<EiemControlProgram::ClothColliderDef> activeColliders;
  int32_t activeColliderMode=1;
  std::vector<Ref> downstreamCloths;
  std::unordered_map<void*,int32_t> strippedDownstreamTeams;
  int downstreamCheckCountdown=0;
  bool hasMagicaDownstream=false;
  bool hasMultiLink=false;
  EiemControlProgram::ClothProfile settings;
  float blend=0;
  bool destroying=false,failed=false,ready=false,forceNormalMode=false,registeredInCharAnim=false;
  int pendingTeam=0;
  unsigned waitFrames=0;
  int waitStartFrame=-1;
  unsigned failCount=0;
  int retryAfterFrame=-1;
};
std::map<void*,Root> roots;
std::map<void*,ModelSource> performance;
std::map<void*,Ref> timelineActors;
std::map<void*,Target> matchedBones;
std::map<TeamKey,Binding> bindings;
std::unordered_map<void*,Binding*> boneToBinding;
struct PreviewBoneEntry {
  void* bone=nullptr;
  Binding* binding=nullptr;
  bool twistFix=true;
};
std::vector<PreviewBoneEntry> previewRotationBones;
std::vector<PreviewBoneEntry> magicaGuardedBones;
struct TrackedAuthoredCloth {
  Ref component,compGo,animator,root;
  OwnerKind ownerKind=OwnerKind::World;
  bool preview=false;
  unsigned waitFrames=0;
  unsigned notRunningFrames=0;
  uint8_t rebuildAttempts=0;
  int retryAfterFrame=-1;
  int nextActiveCheckFrame=-1;
  bool initialized=false;
  bool rebuilt=false;
  bool verified=false;
  bool wasActive=false;
};
std::map<void*,TrackedAuthoredCloth> trackedAuthoredCloths;
uint64_t seenAuthoredOwnerRev=~uint64_t(0),seenAuthoredCloneRev=~uint64_t(0);
uint64_t seenAuthoredTimelineRev=~uint64_t(0),seenAuthoredStageRev=~uint64_t(0);
uint64_t seenAuthoredControlsRev=~uint64_t(0),seenAuthoredSceneRev=~uint64_t(0);
uint64_t seenAuthoredNpcOverlayRev=~uint64_t(0);
uint64_t controls=~uint64_t(0),values=~uint64_t(0);
uint64_t owners=~uint64_t(0),clones=~uint64_t(0),companionVisibility=~uint64_t(0);
uint64_t timelineRevision=0,seenTimelineRevision=~uint64_t(0),seenStageSpawnRevision=~uint64_t(0);
uint64_t seenNpcOverlayRevision=~uint64_t(0);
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
  void *teleportMode=nullptr,*teleportDistance=nullptr,*teleportRotation=nullptr;
  int32_t teleportResetValue=1;
};
struct MotionLimitFields {
  void *constraint=nullptr,*enabled=nullptr,*distance=nullptr;
};
struct ColliderFields {
  void *constraint=nullptr,*mode=nullptr,*list=nullptr,*listAdd=nullptr;
  int32_t modePoint=1,modeEdge=2;
  Ref capsuleType,sphereType;
  void *capsuleCenter=nullptr,*capsuleSize=nullptr,*capsuleDir=nullptr;
  void *capsuleReverse=nullptr,*capsuleRadSep=nullptr,*capsuleAligned=nullptr;
  void *sphereCenter=nullptr,*sphereSize=nullptr;
  void *updateParams=nullptr;
  bool ready=false;
};
struct Api {
  void *gameObject=nullptr,*ctor=nullptr,*setActive=nullptr,*setParent=nullptr,*add=nullptr;
  void *dataClass=nullptr,*dataCtor=nullptr,*listAdd=nullptr,*setData=nullptr;
  void *disableAutoBuild=nullptr,*initProperties=nullptr,*build=nullptr;
  void *setParameterChange=nullptr;
  void *type=nullptr,*connection=nullptr,*mode=nullptr,*rootRotation=nullptr;
  int32_t modeUnscaled=2;
  void *gravity=nullptr,*damping=nullptr,*radius=nullptr,*curveValue=nullptr,*useCurve=nullptr;
  void *restoration=nullptr,*restorationEnabled=nullptr,*restorationStiffness=nullptr;
  void *poseRatio=nullptr,*simulate=nullptr,*blend=nullptr;
  void *team=nullptr,*teamManager=nullptr,*teamAnimators=nullptr,*tryGetTeamAnimator=nullptr;
  void *getBoneManager=nullptr,*getClothManager=nullptr,*completeMasterJob=nullptr,*boneFlagArrayField=nullptr;
  size_t flagBufOff=0,flagLenOff=0;
  uint8_t flagWorldRotWrite=0x02,flagLocalPosRotWrite=0x04,flagRestore=0x08;
  bool rootStripReady=false;
  void *charAnimBoneCloths=nullptr,*boneClothsAdd=nullptr,*boneClothsContains=nullptr,*boneClothsRemove=nullptr;
  void *getComponent=nullptr,*previewAnimator=nullptr,*performRoot=nullptr,*performAnimator=nullptr;
  void *helperType=nullptr;
  uint32_t characterType=0,mixedType=0;
  Ref previewType;
  AngleLimitFields angleLimit;
  InertiaFields inertia;
  MotionLimitFields motionLimit;
  ColliderFields collider;
} api;

using PerformInitFn=void(*)(void*,void*,void*);
PerformInitFn originalPerformInit=nullptr;

bool IsExcludedTransientPath(const std::string& p,bool excludeWidgets=true) noexcept {
  if(p.empty())return false;
  std::string lo=p;
  for(char& c:lo)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
  return lo.find("abilityentity_")!=std::string::npos||
         lo.find("/abilityentities/")!=std::string::npos||
         lo.find("/effects/")!=std::string::npos||
         lo.find("/fx/")!=std::string::npos||
         lo.find("p_fx")!=std::string::npos||
         lo.find("projectile")!=std::string::npos||
         (excludeWidgets&&lo.find("att_widget_")!=std::string::npos);
}

void PerformInit(void* self,void* path,void* info) {
  originalPerformInit(self,path,info);
  if(!api.performRoot||!RuntimeShapes::enabled||!RuntimeShapes::Main())return;
  if(RuntimeControls::globalCloths.empty()&&!RuntimeControls::renderRules.hasGlobalRendererRules)return;
  try {
    auto logical=Models::NormalizeAssetPath(String(path));
    // Short-lived combat/skill widgets (e.g. attachment/att_widget_*_postmodel) spawn repeatedly
    // mid-fight and would otherwise trigger BeyondBoneCloth team builds & global ownerRevision rescans;
    // still track them when a Mod explicitly defines global RendererRules so surface rules can match.
    if(IsExcludedTransientPath(logical,!RuntimeControls::renderRules.hasGlobalRendererRules))return;
    if(performance.size()>=64){
      for(auto it=performance.begin();it!=performance.end();)
        if(!it->second.owner.Get()||!Alive(it->second.root.Get()))it=performance.erase(it);
        else ++it;
    }
    void* root=nullptr;
    il2cpp_field_get_value(self,api.performRoot,&root);
    if(!Alive(root))return;
    performance.insert_or_assign(root,ModelSource{Ref::Make(root,true),Ref::Make(self,true),
                                               std::move(logical),OwnerKind::Performance});
    UnityApi::MarkEngagedObject(root);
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
    try {
      auto modeType=il2cpp_field_get_type(next.mode);
      auto modeClass=modeType?il2cpp_class_from_type(modeType):nullptr;
      if(modeClass){
        auto ev=Models::Enum(modeClass,"Unscaled");
        if(ev.width==4)next.modeUnscaled=int32_t(ev.bits);
      }
    }catch(...){}
    next.rootRotation=field("rootRotation","System.Single");
    next.gravity=field("gravity","System.Single");
    next.damping=field("damping","BeyondDynamicBone.CurveSerializeData");
    const auto referenceClass=[](void* field){
      const auto type=il2cpp_field_get_type(field);
      Require(type&&il2cpp_type_get_type(type)==0x12,"cloth configuration requires a reference field");
      return il2cpp_class_from_type(type);
    };
    Require(referenceClass(next.damping)==curve,"cloth damping type differs");
    try {
      auto rf=field("radius","BeyondDynamicBone.CurveSerializeData");
      if(rf&&referenceClass(rf)==curve)next.radius=rf;
    }catch(...){}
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
      try {
        inertia.teleportMode=Models::Field(constraint,"teleportMode",nullptr);
        inertia.teleportDistance=Models::Field(constraint,"teleportDistance","System.Single");
        inertia.teleportRotation=Models::Field(constraint,"teleportRotation","System.Single");
        auto tmType=il2cpp_field_get_type(inertia.teleportMode);
        auto tmClass=tmType?il2cpp_class_from_type(tmType):nullptr;
        if(tmClass){
          try {
            auto resetVal=Models::Enum(tmClass,"Reset");
            if(resetVal.width==4)inertia.teleportResetValue=int32_t(resetVal.bits);
          }catch(...){ inertia.teleportResetValue=1; }
        }
      }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] teleport metadata=%s",error.what());}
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
      ColliderFields col;
      col.constraint=field("colliderCollisionConstraint",nullptr);
      const auto constraint=referenceClass(col.constraint);
      col.mode=Models::Field(constraint,"mode",nullptr);
      if(auto modeType=il2cpp_field_get_type(col.mode);auto modeClass=modeType?il2cpp_class_from_type(modeType):nullptr){
        try { auto ev=Models::Enum(modeClass,"Point"); if(ev.width==4)col.modePoint=int32_t(ev.bits); } catch(...){}
        try { auto ev=Models::Enum(modeClass,"Edge"); if(ev.width==4)col.modeEdge=int32_t(ev.bits); } catch(...){}
      }
      col.list=Models::Field(constraint,"colliderList",nullptr);
      const auto listType=il2cpp_field_get_type(col.list);
      const auto listKind=listType?il2cpp_type_get_type(listType):0;
      Require(listType&&(listKind==0x12||listKind==0x15),"cloth colliderList requires a class or generic List field");
      const auto listClass=il2cpp_class_from_type(listType);
      Require(listClass,"cloth colliderList class absent");
      void* lit=nullptr;
      while(auto m=il2cpp_class_get_methods(listClass,&lit)){
        const char* mn=il2cpp_method_get_name(m);
        if(mn&&!std::strcmp(mn,"Add")&&il2cpp_method_get_param_count(m)==1){col.listAdd=m;break;}
      }
      auto capClass=find("BeyondDynamicBone","BeyondBoneCapsuleCollider");
      auto sphClass=find("BeyondDynamicBone","BeyondBoneSphereCollider");
      if(capClass){
        col.capsuleType=Models::Type(capClass);
        col.capsuleCenter=Models::Field(capClass,"center","UnityEngine.Vector3");
        col.capsuleSize=Models::Field(capClass,"size","UnityEngine.Vector3");
        col.capsuleDir=Models::Field(capClass,"direction",nullptr);
        col.capsuleReverse=Models::Field(capClass,"reverseDirection","System.Boolean");
        col.capsuleRadSep=Models::Field(capClass,"radiusSeparation","System.Boolean");
        col.capsuleAligned=Models::Field(capClass,"alignedOnCenter","System.Boolean");
        try { col.updateParams=Exact(capClass,"UpdateParameters",{},"System.Void",false); } catch(...){}
      }
      if(sphClass){
        col.sphereType=Models::Type(sphClass);
        col.sphereCenter=Models::Field(sphClass,"center","UnityEngine.Vector3");
        col.sphereSize=Models::Field(sphClass,"size","UnityEngine.Vector3");
        if(!col.updateParams)try { col.updateParams=Exact(sphClass,"UpdateParameters",{},"System.Void",false); } catch(...){}
      }
      col.ready=(col.constraint&&col.mode&&col.list&&col.listAdd&&
                 (col.capsuleType.Get()||col.sphereType.Get()));
      Log("[GLOBAL-CLOTH-COLLIDER-META] ready=%d cap=%d sph=%d mode=(%d,%d) updateParams=%d",
          int(col.ready),int(col.capsuleType.Get()!=nullptr),int(col.sphereType.Get()!=nullptr),
          col.modePoint,col.modeEdge,int(col.updateParams!=nullptr));
      next.collider=std::move(col);
    }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] collider metadata=%s",error.what());}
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
    try {
      const auto hlpCls=find("Beyond.Gameplay.View","EntityRenderHelper");
      const auto rhType=find("Beyond.Rendering","RenderHelperType");
      const auto chEnum=Models::Enum(rhType,"Character"),mxEnum=Models::Enum(rhType,"Mix");
      if(chEnum.width==4&&mxEnum.width==4){
        next.helperType=Models::Method(hlpCls,"GetRenderHelperType",{"System.Boolean"},"Beyond.Rendering.RenderHelperType",false);
        next.characterType=uint32_t(chEnum.bits);
        next.mixedType=uint32_t(mxEnum.bits);
      }
    }catch(...){}
    try {
      auto magica=find("BeyondDynamicBone","MagicaManager");
      auto boneMgr=find("BeyondDynamicBone","DynamicBoneTransformManager");
      auto clothMgr=find("BeyondDynamicBone","ClothManager");
      if(magica&&boneMgr&&clothMgr){
        next.getBoneManager=Models::Method(magica,"get_Bone",{},"BeyondDynamicBone.DynamicBoneTransformManager",true);
        next.getClothManager=Models::Method(magica,"get_Cloth",{},"BeyondDynamicBone.ClothManager",true);
        next.completeMasterJob=Exact(clothMgr,"CompleteMasterJob",{},"System.Void",false);
        next.boneFlagArrayField=Models::Field(boneMgr,"flagArray",nullptr);
        auto readFlagByte=[&](const char* name,uint8_t fallback) noexcept -> uint8_t {
          try {
            auto f=Models::Field(boneMgr,name,nullptr,true);
            if(!f||!il2cpp_field_static_get_value)return fallback;
            auto fc=il2cpp_class_from_type(il2cpp_field_get_type(f));
            uint32_t align=0;
            const size_t sz=fc?il2cpp_class_value_size(fc,&align):0;
            if(sz==1){uint8_t v=0;il2cpp_field_static_get_value(f,&v);return v;}
            if(sz==4){int32_t v=0;il2cpp_field_static_get_value(f,&v);return uint8_t(v);}
          }catch(...){}
          return fallback;
        };
        next.flagWorldRotWrite=readFlagByte("Flag_WorldRotWrite",0x02);
        next.flagLocalPosRotWrite=readFlagByte("Flag_LocalPosRotWrite",0x04);
        next.flagRestore=readFlagByte("Flag_Restore",0x08);
        auto faClass=il2cpp_class_from_type(il2cpp_field_get_type(next.boneFlagArrayField));
        if(faClass){
          auto naField=Models::Field(faClass,"nativeArray",nullptr);
          const size_t naOff=il2cpp_field_get_offset(naField);
          auto naClass=il2cpp_class_from_type(il2cpp_field_get_type(naField));
          if(naClass){
            constexpr size_t hdr=2*sizeof(void*);
            auto bufF=Models::Field(naClass,"m_Buffer",nullptr);
            auto lenF=Models::Field(naClass,"m_Length","System.Int32");
            const size_t bRaw=il2cpp_field_get_offset(bufF);
            const size_t lRaw=il2cpp_field_get_offset(lenF);
            if(bRaw>=hdr&&lRaw>=hdr){
              next.flagBufOff=naOff+(bRaw-hdr);
              next.flagLenOff=naOff+(lRaw-hdr);
              next.rootStripReady=(next.getBoneManager&&next.getClothManager&&next.completeMasterJob&&
                                   next.boneFlagArrayField&&next.flagWorldRotWrite!=0&&next.flagRestore!=0);
            }
          }
        }
      }
      Log("[GLOBAL-CLOTH-STRIP-META] ready=%d bufOff=0x%zx lenOff=0x%zx flags=(rot=0x%02x local=0x%02x restore=0x%02x)",
          int(next.rootStripReady),next.flagBufOff,next.flagLenOff,
          unsigned(next.flagWorldRotWrite),unsigned(next.flagLocalPosRotWrite),unsigned(next.flagRestore));
    }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] root strip metadata=%s",error.what());}
    try {
      auto charAnim=find("Beyond.Gameplay.View","CharacterAnimationComponent");
      if(charAnim){
        next.charAnimBoneCloths=Models::Field(charAnim,"m_boneCloths",nullptr);
        auto listClass=il2cpp_class_from_type(il2cpp_field_get_type(next.charAnimBoneCloths));
        if(listClass){
          void* it=nullptr;
          while(auto m=il2cpp_class_get_methods(listClass,&it)){
            const char* mn=il2cpp_method_get_name(m);
            if(!mn||il2cpp_method_get_param_count(m)!=1)continue;
            if(!std::strcmp(mn,"Add")&&!next.boneClothsAdd)next.boneClothsAdd=m;
            else if(!std::strcmp(mn,"Contains")&&!next.boneClothsContains)next.boneClothsContains=m;
            else if(!std::strcmp(mn,"Remove")&&!next.boneClothsRemove)next.boneClothsRemove=m;
          }
        }
      }
    }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] charAnim m_boneCloths=%s",error.what());}
    api=std::move(next);
  }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] metadata=%s",error.what());}
}

void RebuildBoneIndex() noexcept {
  boneToBinding.clear();
  for(auto& [key,binding]:bindings){
    for(void* b:binding.boneKeys)boneToBinding[b]=&binding;
  }
}

void InvalidateAnimationCloth(void* animator) {
  if(!animator)return;
  RuntimeStage::InvalidateClothForAnimator(animator);
  auto group=RuntimeGameBones::rigs.find(animator);
  if(group==RuntimeGameBones::rigs.end()||group->second.animator.Get()!=animator)return;
  for(auto& [package,rig]:group->second.packages){
    for(auto& chain:rig.cloth){
      GameAnimationCloth::RestoreStageOverride(chain);
      RuntimeGameBones::RestoreCloth(chain);
    }
    rig.cloth.clear();
    rig.clothBound=false;
    rig.planDirty=true;
  }
}

void Active(void* object,unsigned char enabled) {
  void* args[]={&enabled};
  Call(api.setActive,object,args);
}

void RegisterWithCharAnim(Binding& binding) noexcept {
  if(binding.registeredInCharAnim||!api.charAnimBoneCloths||!api.boneClothsAdd||!api.boneClothsContains)return;
  auto anim=binding.animComp.Get();
  auto comp=binding.component.Get();
  if(!anim||!Alive(comp)||!Alive(binding.animator.Get()))return;
  try {
    if(Models::api.animationValid&&!Scalar<unsigned char>(Models::api.animationValid,anim))return;
    void* list=nullptr;
    il2cpp_field_get_value(anim,api.charAnimBoneCloths,&list);
    if(!list)return;
    void* args[]={comp};
    if(!Scalar<unsigned char>(api.boneClothsContains,list,args)){
      Call(api.boneClothsAdd,list,args);
      binding.registeredInCharAnim=true;
    }
  }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] register m_boneCloths=%s",error.what());}
  catch(...){}
}

void UnregisterFromCharAnim(Binding& binding) noexcept {
  if(!binding.registeredInCharAnim)return;
  binding.registeredInCharAnim=false;
  if(!api.charAnimBoneCloths||!api.boneClothsRemove)return;
  auto anim=binding.animComp.Get();
  auto comp=binding.component.Get();
  if(!anim||!comp)return;
  try {
    void* list=nullptr;
    il2cpp_field_get_value(anim,api.charAnimBoneCloths,&list);
    if(!list)return;
    void* args[]={comp};
    Call(api.boneClothsRemove,list,args);
  }catch(...){}
}

// Proxy_BoneClothApplayTransformFlagJob marks the fixed rootBone (e.g. Bip001_Spine2)
// with Flag_WorldRotWrite | Flag_Restore. Because Endfield runs UseAnimatorTransform=0,
// RestoreTransformJob and WriteTransformJob would overwrite Bip001_Spine2 every frame
// and snap the entire upper body to the mid-animation pose captured when Start() ran.
// Stripping those two bits from non-moving entries in this team's proxyTransformChunk
// makes Bip001_Spine2 strictly read-only while leaving moving breast bones untouched.
void StripFixedRootWriteFlags(int32_t team,const char* ruleId) noexcept {
  if(team<=0||!api.rootStripReady||!GameAnimationCloth::api.hasTdProxyChunk)return;
  try {
    auto clothMgr=Call(api.getClothManager,nullptr);
    if(clothMgr)Call(api.completeMasterJob,clothMgr);
    auto* td=static_cast<unsigned char*>(GameAnimationCloth::GetTeamDataPtrById(team));
    if(!td)return;
    int32_t startIndex=0,dataLength=0;
    std::memcpy(&startIndex,td+GameAnimationCloth::api.tdProxyStartOff,sizeof(startIndex));
    std::memcpy(&dataLength,td+GameAnimationCloth::api.tdProxyLenOff,sizeof(dataLength));
    if(startIndex<0||dataLength<=0||dataLength>4096)return;
    auto boneMgr=Call(api.getBoneManager,nullptr);
    if(!boneMgr)return;
    void* flagArrObj=nullptr;
    il2cpp_field_get_value(boneMgr,api.boneFlagArrayField,&flagArrObj);
    if(!flagArrObj)return;
    uint8_t* buf=nullptr;
    int32_t len=0;
    if(!CopyRaw(static_cast<const char*>(flagArrObj)+api.flagBufOff,&buf,sizeof(buf)))return;
    if(!CopyRaw(static_cast<const char*>(flagArrObj)+api.flagLenOff,&len,sizeof(len)))return;
    if(!buf||len<=0||startIndex+dataLength>len)return;
    const uint8_t stripMask=uint8_t(api.flagWorldRotWrite|api.flagRestore);
    int stripped=0;
    for(int32_t i=startIndex;i<startIndex+dataLength;++i){
      const uint8_t f=buf[i];
      if((f&api.flagWorldRotWrite)&&!(f&api.flagLocalPosRotWrite)){
        buf[i]=uint8_t(f&~stripMask);
        ++stripped;
      }
    }
    Log("[GLOBAL-CLOTH-ROOT-STRIP] rule=%s team=%d chunk=(%d,%d) stripped=%d",
        ruleId?ruleId:"",team,startIndex,dataLength,stripped);
  }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] root strip=%s",error.what());}
  catch(...){}
}

bool StripFixedRootWriteFlagsForComponent(void* component,const char* tag,int32_t* ioLastStrippedTeam) noexcept {
  if(!Alive(component)||!api.rootStripReady||!GameAnimationCloth::api.process||
     !GameAnimationCloth::api.running||!api.team)return false;
  try {
    auto proc=Ref::Make(Call(GameAnimationCloth::api.process,component),false);
    if(!proc.Get()||!Scalar<unsigned char>(GameAnimationCloth::api.running,proc.Get()))return false;
    const int32_t team=Scalar<int32_t>(api.team,proc.Get());
    if(team<=0)return false;
    if(ioLastStrippedTeam&&*ioLastStrippedTeam==team)return true;
    StripFixedRootWriteFlags(team,tag);
    if(ioLastStrippedTeam)*ioLastStrippedTeam=team;
    return true;
  }catch(...){return false;}
}

void SyncDownstreamFixedRoots(Binding& binding) noexcept {
  if(binding.downstreamCloths.empty()||!api.rootStripReady)return;
  for(const auto& ref:binding.downstreamCloths){
    void* dComp=ref.Get();
    if(!Alive(dComp))continue;
    int32_t prev=0;
    auto it=binding.strippedDownstreamTeams.find(dComp);
    if(it!=binding.strippedDownstreamTeams.end())prev=it->second;
    if(StripFixedRootWriteFlagsForComponent(dComp,"downstream",&prev)&&prev>0){
      binding.strippedDownstreamTeams[dComp]=prev;
    }
  }
}

void CompleteMasterJob() noexcept {
  if(api.getClothManager&&api.completeMasterJob){
    try {
      if(auto clothMgr=Call(api.getClothManager,nullptr))Call(api.completeMasterJob,clothMgr);
    }catch(...){}
  }
  GameAnimationCloth::CompleteMagicaMasterJob();
}

void DestroyColliderHosts(Binding& binding) noexcept {
  for(auto& ref:binding.colliderHosts){
    try {
      if(auto h=ref.Get();Alive(h)){
        Active(h,0);
        void* args[]={h};
        Call(RuntimeShapes::api.destroy,nullptr,args);
      }
    }catch(...){}
  }
  binding.colliderHosts.clear();
}

void Retire(Binding& binding) {
  UnregisterFromCharAnim(binding);
  DestroyColliderHosts(binding);
  const auto host=binding.host.Get();
  if(binding.destroying||!Alive(host))return;
  // Invalidate the animation view only after the host is inactive. Unity
  // owns the component shutdown and any outstanding solver/build jobs.
  Active(host,0);
  void* args[]={host};
  Call(RuntimeShapes::api.destroy,nullptr,args);
  binding.destroying=true;
  InvalidateAnimationCloth(binding.animator.Get());
}

void Reset(Binding& binding) {
  UnregisterFromCharAnim(binding);
  DestroyColliderHosts(binding);
  if(auto comp=binding.component.Get()){
    GameAnimationCloth::UnregisterGlobalClothComponent(comp);
    PhysicsRuntime::UnregisterGlobalClothComponent(comp);
  }
  binding.host={};
  binding.component={};
  binding.downstreamCloths.clear();
  binding.strippedDownstreamTeams.clear();
  binding.downstreamCheckCountdown=0;
  binding.hasMagicaDownstream=false;
  binding.hasMultiLink=false;
  binding.multiLinkBones.clear();
  binding.retiringBoneKeys.clear();
  binding.destroying=false;
  binding.ready=false;
  binding.pendingTeam=0;
  binding.waitFrames=0;
  binding.waitStartFrame=-1;
}

void OwnerReleasing(void* rootGo) noexcept {
  if(!rootGo||!RuntimeShapes::Main())return;
  if(roots.empty()&&performance.empty()&&bindings.empty()&&trackedAuthoredCloths.empty())return;
  roots.erase(rootGo);
  performance.erase(rootGo);
  auto containsSafe=[&](void* child) noexcept -> bool {
    if(!child)return false;
    if(child==rootGo)return true;
    try { return Models::RootContains(rootGo,child); } catch(...){ return false; }
  };
  for(auto it=roots.begin();it!=roots.end();){
    void* r=it->second.source.root.Get();
    if(!r||containsSafe(r))it=roots.erase(it);
    else ++it;
  }
  for(auto it=performance.begin();it!=performance.end();){
    void* r=it->second.root.Get();
    if(!r||containsSafe(r))it=performance.erase(it);
    else ++it;
  }
  for(auto it=matchedBones.begin();it!=matchedBones.end();){
    auto bRoot=it->second.root.Get();
    if(!Alive(bRoot)||containsSafe(bRoot))it=matchedBones.erase(it);
    else ++it;
  }
  bool prunedAuthored=false;
  for(auto it=trackedAuthoredCloths.begin();it!=trackedAuthoredCloths.end();){
    auto cRoot=it->second.root.Get();
    if(!Alive(it->second.component.Get())||!Alive(cRoot)||containsSafe(cRoot)){
      it=trackedAuthoredCloths.erase(it);
      prunedAuthored=true;
    }else ++it;
  }
  if(prunedAuthored)seenAuthoredOwnerRev=~uint64_t(0);
  for(auto& [key,binding]:bindings){
    auto bRoot=binding.root.Get();
    if(!Alive(bRoot)||containsSafe(bRoot)){
      try { Retire(binding); } catch(...){}
      if(!Alive(binding.host.Get()))Reset(binding);
      binding.targets.clear();
      binding.boneKeys.clear();
      binding.activeProfile=nullptr;
      previewRotationBones.erase(
          std::remove_if(previewRotationBones.begin(),previewRotationBones.end(),
                         [&](const PreviewBoneEntry& e){return e.binding==&binding;}),
          previewRotationBones.end());
      magicaGuardedBones.erase(
          std::remove_if(magicaGuardedBones.begin(),magicaGuardedBones.end(),
                         [&](const PreviewBoneEntry& e){return e.binding==&binding;}),
          magicaGuardedBones.end());
      pending=true;
    }
  }
  RebuildBoneIndex();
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
  Ref radiusCurve;
  if(configuration.radius&&api.radius){
    radiusCurve=ReadConfigObject(data,api.radius);
  }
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
  if(radiusCurve.Get())WriteCurveValue(radiusCurve.Get(),*configuration.radius);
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

void AppendChildrenExcept(void* parent,const std::set<void*>& keep,const Ref& list) {
  const auto count=Scalar<int>(Models::api.childCount,parent);
  for(int i=0;i<count;++i){
    void* index[]={&i};
    auto child=Call(Models::api.getChild,parent,index);
    if(child&&!keep.count(child)){void* args[]={child};Call(api.listAdd,list.Get(),args);}
  }
}

const EiemControlProgram::ClothProfile& Settings(const Binding& binding,const Profile& profile) {
  return binding.preview?profile.previewSettings:profile.settings;
}

std::array<float,4> EulerDegToQuat(const std::array<float,3>& deg) noexcept {
  constexpr double kHalfRad=3.14159265358979323846/360.0;
  const double hx=double(deg[0])*kHalfRad,hy=double(deg[1])*kHalfRad,hz=double(deg[2])*kHalfRad;
  const double sx=std::sin(hx),cx=std::cos(hx),sy=std::sin(hy),cy=std::cos(hy),sz=std::sin(hz),cz=std::cos(hz);
  return {float(cy*sx*cz+sy*cx*sz),float(sy*cx*cz-cy*sx*sz),
          float(cy*cx*sz-sy*sx*cz),float(cy*cx*cz+sy*sx*sz)};
}

std::array<float,4> QuatFromToY(float dx,float dy,float dz) noexcept {
  const float len=std::sqrt(dx*dx+dy*dy+dz*dz);
  if(len<1e-6f)return {0.f,0.f,0.f,1.f};
  dx/=len;dy/=len;dz/=len;
  if(dy>0.9999f)return {0.f,0.f,0.f,1.f};
  if(dy<-0.9999f)return {1.f,0.f,0.f,0.f};
  float qx=dz,qy=0.f,qz=-dx,qw=1.f+dy;
  const float ql=std::sqrt(qx*qx+qy*qy+qz*qz+qw*qw);
  return {qx/ql,qy/ql,qz/ql,qw/ql};
}

// Transform the world-space segment as a vector. Translation cancels
// between the endpoints. The inverse basis includes scale and shear.
std::array<float,3> ColliderLocalSegment(const Matrix4x4& inverse,
                                         const std::array<float,3>& delta) noexcept {
  std::array<float,3> local{};
  for(size_t row=0;row<3;++row)
    local[row]=inverse.m[row]*delta[0]+inverse.m[row+4]*delta[1]+inverse.m[row+8]*delta[2];
  return local;
}

void* MatchColliderBone(const std::vector<std::pair<void*,std::string>>& hierarchy,const std::string& pattern) noexcept {
  if(pattern.empty())return nullptr;
  std::string pat=pattern;
  if(pat.compare(0,3,"**/")==0)pat=pat.substr(3);
  if(pat.empty())return nullptr;
  for(const auto& [tr,rel]:hierarchy){
    if(rel==pat)return tr;
    if(rel.size()>pat.size()&&rel[rel.size()-pat.size()-1]=='/'&&
       rel.compare(rel.size()-pat.size(),pat.size(),pat)==0)return tr;
  }
  return nullptr;
}

size_t AttachNativeColliders(Binding& binding,const Profile& profile,void* data,void* animatorRoot) {
  DestroyColliderHosts(binding);
  auto& native=RuntimeGlobalCloth::api;
  const auto& defs=profile.rule->colliders;
  if(defs.empty()||!native.collider.ready||!Alive(animatorRoot))return 0;
  std::vector<std::pair<void*,std::string>> hierarchy;
  std::vector<std::pair<void*,std::string>> queue;
  queue.reserve(256);
  hierarchy.reserve(256);
  queue.emplace_back(animatorRoot,"");
  for(size_t i=0;i<queue.size()&&hierarchy.size()<2048;++i){
    auto [node,prefix]=queue[i];
    const int cc=Scalar<int>(Models::api.childCount,node);
    for(int c=0;c<cc;++c){
      void* idx[]={&c};
      void* child=Call(Models::api.getChild,node,idx);
      if(!Alive(child))continue;
      std::string nm=String(Call(RuntimeShapes::api.name,child));
      std::transform(nm.begin(),nm.end(),nm.begin(),[](unsigned char ch){return char(std::tolower(ch));});
      std::string rel=prefix.empty()?std::move(nm):(prefix+"/"+nm);
      hierarchy.emplace_back(child,rel);
      queue.emplace_back(child,std::move(rel));
    }
  }
  auto constraint=ReadConfigObject(data,native.collider.constraint);
  auto colliderList=ReadConfigObject(constraint.Get(),native.collider.list);
  RuntimeBones::BindMethods();
  size_t attached=0;
  for(const auto& def:defs){
    void* trA=MatchColliderBone(hierarchy,def.bone);
    if(!trA&&!def.fallbackA.empty())trA=MatchColliderBone(hierarchy,def.fallbackA);
    if(!Alive(trA))continue;
    const bool isSphere=(!def.twoBone&&def.shape==EiemControlProgram::ClothColliderDef::Shape::Sphere);
    void* compType=isSphere?native.collider.sphereType.Get():native.collider.capsuleType.Get();
    if(!compType)continue;
    std::array<float,3> localPos{0.f,0.f,0.f};
    std::array<float,4> localRot{0.f,0.f,0.f,1.f};
    std::array<float,3> center=def.offset;
    float radius=def.radius,endRadius=def.endRadius,span=def.span;
    int32_t direction=def.direction;
    bool alignedOnCenter=def.alignedOnCenter;
    bool reverseDir=def.reverseDirection;
    if(def.twoBone){
      if((!RuntimeShapes::api.worldToLocalIcall&&!RuntimeShapes::api.worldToLocal)||
         (!RuntimeBones::methods.getWorldPosIcall&&!RuntimeGameBones::api.worldPosition))continue;
      void* trB=MatchColliderBone(hierarchy,def.boneB);
      if(!trB&&!def.fallbackB.empty())trB=MatchColliderBone(hierarchy,def.fallbackB);
      if(!Alive(trB)||trB==trA)continue;
      const auto pA=RuntimeBones::ReadWorldPos(trA,RuntimeGameBones::api.worldPosition);
      const auto pB=RuntimeBones::ReadWorldPos(trB,RuntimeGameBones::api.worldPosition);
      Matrix4x4 inverse{};
      if(RuntimeShapes::api.worldToLocalIcall)RuntimeShapes::api.worldToLocalIcall(trA,&inverse);
      else inverse=Scalar<Matrix4x4>(RuntimeShapes::api.worldToLocal,trA);
      const std::array<float,3> wDiff{pB[0]-pA[0],pB[1]-pA[1],pB[2]-pA[2]};
      const auto lDiff=ColliderLocalSegment(inverse,wDiff);
      const float segLen=std::sqrt(lDiff[0]*lDiff[0]+lDiff[1]*lDiff[1]+lDiff[2]*lDiff[2]);
      if(!std::isfinite(segLen)||segLen<1e-4f)continue;
      const float inv=1.f/segLen;
      const float dx=lDiff[0]*inv,dy=lDiff[1]*inv,dz=lDiff[2]*inv;
      const float t0=-def.extendA,t1=segLen+def.extendB;
      const float effSpan=std::max(0.f,t1-t0);
      const float mid=0.5f*(t0+t1);
      localPos={dx*mid,dy*mid,dz*mid};
      localRot=QuatFromToY(dx,dy,dz);
      center={0.f,0.f,0.f};
      span=effSpan;
      direction=1;
      alignedOnCenter=true;
      reverseDir=false;
    }else if(def.rotation[0]!=0.f||def.rotation[1]!=0.f||def.rotation[2]!=0.f){
      localRot=EulerDegToQuat(def.rotation);
    }
    const std::string hostName="__EFF_GlobalClothCollider_"+def.id;
    auto label=Ref::Make(il2cpp_string_new(hostName.c_str()),false);
    auto colHost=Ref::Make(il2cpp_object_new(native.gameObject),false);
    if(!label.Get()||!colHost.Get())continue;
    void* ctorArgs[]={label.Get()};
    Call(native.ctor,colHost.Get(),ctorArgs);
    Active(colHost.Get(),0);
    unsigned char keepWorld=0;
    void* colTr=Call(Models::api.goTransform,colHost.Get());
    void* pArgs[]={trA,&keepWorld};
    Call(native.setParent,colTr,pArgs);
    RuntimeBones::WriteLocalPosRot(colTr,localPos.data(),localRot.data());
    void* addArgs[]={compType};
    auto colComp=Ref::Make(Call(native.add,colHost.Get(),addArgs),false);
    if(!Alive(colComp.Get())){
      void* dArgs[]={colHost.Get()};
      Call(RuntimeShapes::api.destroy,nullptr,dArgs);
      continue;
    }
    if(isSphere){
      const std::array<float,3> sz{radius,0.f,0.f};
      Set(colComp.Get(),native.collider.sphereCenter,center);
      Set(colComp.Get(),native.collider.sphereSize,sz);
    }else{
      const std::array<float,3> sz{radius,endRadius,span+radius+endRadius};
      Set(colComp.Get(),native.collider.capsuleCenter,center);
      Set(colComp.Get(),native.collider.capsuleSize,sz);
      Set(colComp.Get(),native.collider.capsuleDir,direction);
      Set(colComp.Get(),native.collider.capsuleReverse,uint8_t(reverseDir?1:0));
      Set(colComp.Get(),native.collider.capsuleRadSep,uint8_t(std::fabs(radius-endRadius)>1e-5f?1:0));
      Set(colComp.Get(),native.collider.capsuleAligned,uint8_t(alignedOnCenter?1:0));
    }
    if(native.collider.updateParams){
      try { Call(native.collider.updateParams,colComp.Get()); } catch(...){}
    }
    Active(colHost.Get(),1);
    void* listArgs[]={colComp.Get()};
    Call(native.collider.listAdd,colliderList.Get(),listArgs);
    binding.colliderHosts.push_back(Ref::Make(colHost.Get(),true));
    ++attached;
  }
  if(attached>0){
    const int32_t modeVal=(profile.rule->colliderMode==2)?native.collider.modeEdge:native.collider.modePoint;
    Set(constraint.Get(),native.collider.mode,modeVal);
  }
  return attached;
}

void Start(Binding& binding,const Profile& profile) {
  using GameAnimationCloth::api;
  auto& native=RuntimeGlobalCloth::api;
  auto animator=binding.animator.Get(),object=binding.object.Get();
  Require(Alive(animator)&&Alive(object)&&!binding.targets.empty(),
          "native cloth team retired or empty");
  std::vector<void*> liveBones;
  liveBones.reserve(binding.targets.size());
  for(const auto& target:binding.targets){
    auto bone=target.bone.Get(),parent=target.parent.Get();
    Require(Alive(bone)&&Alive(parent)&&Call(Models::api.parent,bone)==parent,
            "native cloth target retired or reparented");
    liveBones.push_back(bone);
  }
  const std::set<void*> liveSet(liveBones.begin(),liveBones.end());
  std::vector<void*> uniqueParents;
  std::unordered_set<void*> multiLinkBones;
  bool hasMultiLink=false;
  for(const auto& target:binding.targets){
    auto bone=target.bone.Get(),parent=target.parent.Get();
    if(liveSet.count(parent)){
      hasMultiLink=true;
      multiLinkBones.insert(parent);
      multiLinkBones.insert(bone);
      continue;
    }
    if(std::find(uniqueParents.begin(),uniqueParents.end(),parent)==uniqueParents.end()){
      uniqueParents.push_back(parent);
    }
  }
  Require(!uniqueParents.empty(),"native cloth chain has no external fixed root");
  auto data=Ref::Make(il2cpp_object_new(native.dataClass),false);
  Require(data.Get(),"cannot allocate native cloth configuration");
  Call(native.dataCtor,data.Get());
  auto rootList=ReadConfigObject(data.Get(),api.roots);
  auto ignoreList=ReadConfigObject(data.Get(),api.ignored);
  Require(rootList.Get()!=ignoreList.Get(),"native cloth root and exclusion lists are shared");
  // Unified tree-partition builder: only external parents (not in liveSet) become
  // fixed roots; pass liveSet (never uniqueParents) to AppendChildrenExcept so an
  // external parent can never be pulled into moving cloth. Direct parent->child
  // external roots are already split across TeamKey::partition.
  for(void* parent:uniqueParents){
    void* rootArgs[]={parent};
    Call(native.listAdd,rootList.Get(),rootArgs);
    AppendChildrenExcept(parent,liveSet,ignoreList);
  }
  for(void* bone:liveBones){
    AppendChildrenExcept(bone,liveSet,ignoreList);
  }
  Set(data.Get(),native.type,int32_t(1));        // BoneCloth
  Set(data.Get(),native.connection,int32_t(0));  // Line
  // All 38 Endfield uimodel Animators use Normal (scaled) updateMode, so AnimatorLinkage(10)
  // stalls whenever Time.timeScale==0 in UI. Always run Preview GlobalCloth in Unscaled(2).
  const bool useUnscaled=binding.preview;
  const bool useIndependentClock=useUnscaled||binding.forceNormalMode||RuntimeStage::IsAnimatorSpawned(animator)||
      binding.ownerKind==OwnerKind::Timeline||binding.ownerKind==OwnerKind::Performance;
  const int32_t targetMode=useUnscaled?native.modeUnscaled:(useIndependentClock?0:10);
  Set(data.Get(),native.mode,targetMode);
  Set(data.Get(),native.rootRotation,0.f);
  const auto& settings=Settings(binding,profile);
  WriteSettings(data.Get(),settings);
  // Prevent AbilityLOD / AnimatorLOD / camera-culling from turning off secondary physics
  // during combat skills, tight ultimate camera cuts, and Timeline-driven cutscenes.
  constexpr int32_t kGlobalClothLodThreshold=999;
  if(api.dataLod)Set(data.Get(),api.dataLod,kGlobalClothLodThreshold);
  if(api.dataAbilityLod)Set(data.Get(),api.dataAbilityLod,kGlobalClothLodThreshold);
  if(api.cullingSettings){
    try {
      void* culling=nullptr;
      il2cpp_field_get_value(data.Get(),api.cullingSettings,&culling);
      if(culling){
        if(api.cameraCullingMode)Set(culling,api.cameraCullingMode,int32_t(0));
        if(api.cameraCullingMethod)Set(culling,api.cameraCullingMethod,int32_t(0));
        GameAnimationCloth::DisableDistanceCulling(culling);
      }
    }catch(...){}
  }
  // Enable native teleport reset and a safe max-distance clamp so open-world teleports
  // and squad swaps never stretch bones, while allowing fast combat dashes & ult turns.
  if(native.inertia.constraint&&native.inertia.teleportMode&&
     native.inertia.teleportDistance&&native.inertia.teleportRotation){
    try {
      auto inertiaObj=ReadConfigObject(data.Get(),native.inertia.constraint);
      Set(inertiaObj.Get(),native.inertia.teleportMode,native.inertia.teleportResetValue);
      Set(inertiaObj.Get(),native.inertia.teleportDistance,1.5f);
      Set(inertiaObj.Get(),native.inertia.teleportRotation,135.f);
    }catch(...){}
  }
  if(api.resetWhenWeightLow)Set(data.Get(),api.resetWhenWeightLow,uint8_t(0));
  if(!settings.maxDistance&&!hasMultiLink&&native.motionLimit.constraint&&
     native.motionLimit.enabled&&native.motionLimit.distance){
    try {
      auto ml=ReadConfigObject(data.Get(),native.motionLimit.constraint);
      auto md=ReadConfigObject(ml.Get(),native.motionLimit.distance);
      Set(ml.Get(),native.motionLimit.enabled,uint8_t(1));
      WriteCurveValue(md.Get(),0.06f);
    }catch(...){}
  }
  Set(data.Get(),native.simulate,1.f);
  // The native team can build with zero blend. Enable bone output once
  // TeamManager confirms this instance owns the team.
  Set(data.Get(),native.blend,0.f);
  size_t attachedColliders=0;
  if(!profile.rule->colliders.empty()){
    try {
      void* animTr=Call(Models::api.goTransform,object);
      attachedColliders=AttachNativeColliders(binding,profile,data.Get(),animTr);
    }catch(const std::exception& error){
      Log("[GLOBAL-CLOTH-GAP] rule=%s colliders=%s",profile.rule->id.c_str(),error.what());
    }
  }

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
  GameAnimationCloth::RegisterGlobalClothComponent(component);
  PhysicsRuntime::RegisterGlobalClothComponent(component);
  Call(native.disableAutoBuild,component);
  void* dataArgs[]={data.Get()};
  Call(native.setData,component,dataArgs);
  Require(Call(api.data,component)==data.Get(),"native cloth configuration readback differs");
  if(api.lodProp)Set(component,api.lodProp,kGlobalClothLodThreshold);
  if(api.abilityLodProp)Set(component,api.abilityLodProp,kGlobalClothLodThreshold);
  Call(native.initProperties,component);
  Active(host,1);
  Require(Scalar<unsigned char>(native.build,component),"native cloth BuildAndRun rejected the chain");
  // Do NOT register GlobalCloth into CharacterAnimationComponent.m_boneCloths:
  // combat skills & ultimates sweep m_boneCloths with SetClothSimulateWeight(0) to freeze
  // capes/skirts, while GlobalCloth handles teleports natively via teleportMode=Reset.
  binding.settings=settings;
  binding.activeColliders=profile.rule->colliders;
  binding.activeColliderMode=profile.rule->colliderMode;
  binding.blend=0.f;
  binding.downstreamCloths.clear();
  binding.strippedDownstreamTeams.clear();
  binding.downstreamCheckCountdown=0;
  binding.hasMagicaDownstream=false;
  binding.hasMultiLink=hasMultiLink;
  binding.multiLinkBones=std::move(multiLinkBones);
  if(auto rootGo=binding.root.Get();Alive(rootGo)&&Models::api.goTransform){
    try {
      void* rootTr=Call(Models::api.goTransform,rootGo);
      if(Alive(rootTr)){
        const auto allChains=GameAnimationCloth::Collect(rootGo,rootTr,[](void*){return true;},true);
        for(const auto& ch:allChains){
          void* chComp=ch.component.Get();
          if(!Alive(chComp)||chComp==component||ch.isGlobalCloth)continue;
          const bool rootedUnderBreast=std::any_of(ch.roots.begin(),ch.roots.end(),[&](const Ref& rRef){
            void* r=rRef.Get();
            if(!r)return false;
            return std::any_of(liveBones.begin(),liveBones.end(),[&](void* b){
              return r==b||GameAnimationCloth::Descendant(r,b);
            });
          });
          if(ch.backend==GameAnimationCloth::Backend::Beyond){
            if(rootedUnderBreast)binding.downstreamCloths.push_back(Ref::Make(chComp,true));
          }else{
            const bool magicaHitsDownstream=rootedUnderBreast||
                std::any_of(ch.moving.begin(),ch.moving.end(),[&](const Ref& mRef){
                  void* m=mRef.Get();
                  if(!m)return false;
                  return std::any_of(liveBones.begin(),liveBones.end(),[&](void* b){
                    return m==b||GameAnimationCloth::Descendant(m,b);
                  });
                });
            if(magicaHitsDownstream)binding.hasMagicaDownstream=true;
          }
        }
      }
    }catch(...){}
  }
  InvalidateAnimationCloth(animator);
  Log("[GLOBAL-CLOTH-BUILD] rule=%s animator=%p bones=%zu colliders=%zu component=%p",
      profile.rule->id.c_str(),animator,liveBones.size(),attachedColliders,component);
}

void RefreshProfiles(bool stageActive,bool customAnimActive,bool storyActive) {
  std::fill(profiles.begin(),profiles.end(),Profile{});
  activeProfiles=0;
  for(size_t order=0;order<RuntimeControls::globalCloths.size();++order){
    const auto& [owner,rule]=RuntimeControls::globalCloths[order];
    try {
      if(rule->requiresCustomAnimation&&!customAnimActive)continue;
      const auto& state=RuntimeControls::EffectiveValues(owner->id);
      if(rule->usesRuntimeVars){
        auto augmented=state;
        augmented["runtime.stage_active"]=stageActive?1.0:0.0;
        augmented["runtime.custom_animation"]=customAnimActive?1.0:0.0;
        augmented["runtime.story_active"]=storyActive?1.0:0.0;
        if(!rule->enabled->Evaluate(augmented))continue;
      }else{
        if(!rule->enabled->Evaluate(state))continue;
      }
      const auto rawBlend=rule->blend->Evaluate(state);
      Require(std::isfinite(rawBlend),"global cloth blend must be finite");
      const double blend=std::clamp(rawBlend,0.0,1.0);
      if(blend==0)continue;
      const auto configuration=rule->settings.Evaluate(state,false,true);
      const auto preview=rule->settings.HasPreviewOverrides()?rule->settings.Evaluate(state,true,true):configuration;
      Require(!configuration.angleLimit||api.angleLimit.constraint,"native cloth angle limit unavailable");
      Require(!(configuration.inertia.HasOverrides()||preview.inertia.HasOverrides())||api.inertia.constraint,
              "native cloth inertia unavailable");
      Require(!(configuration.maxDistance||preview.maxDistance)||api.motionLimit.constraint,
              "native cloth maximum distance unavailable");
      for(const auto& path:rule->paths){
        auto& profile=profiles[paths.at(path)];
        if(profile.rule)continue;
        profile={rule,owner?owner->id:std::string{},configuration,preview,float(blend),order};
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
  if(auto ownerAnim=source.owner.Get();Alive(ownerAnim)&&RuntimeStage::IsAnimatorSpawned(ownerAnim))
    return ownerAnim;
  if(source.kind==OwnerKind::Preview){
    if(auto component=GetComponent(root,api.previewType);Alive(component)){
      void* animator=nullptr;
      il2cpp_field_get_value(component,api.previewAnimator,&animator);
      if(Alive(animator))return animator;
    }
  }
  // Standalone prefabs can own an Animator directly or on a child transform
  // (e.g. spawned game:<char_id> stand-ins). Do not walk upward into the scene.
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
  Ref animCompRef;
  if(owner.source.kind==OwnerKind::World){
    try {
      auto model=owner.source.owner.Get();
      if(model&&Call(Models::api.getModel,model)==root){
        auto entity=Call(Models::api.modelEntity,model);
        if(entity&&!Scalar<unsigned char>(Models::api.released,entity)){
          auto anim=Call(Models::api.animationCom,entity);
          if(anim&&Models::Inherits(anim,"Beyond.Gameplay.View","CharacterAnimationComponent"))
            animCompRef=Ref::Make(anim,true);
        }
      }
    }catch(...){}
  }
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
      if(!Alive(parent)||(parent!=animatorRoot&&!GameAnimationCloth::Descendant(parent,animatorRoot)))continue;
      for(auto profile:matches)++usage[profile];
      candidates.push_back({std::move(matches),Ref::Make(bone,true),Ref::Make(parent,true),
                            owner.animator,objectRef,owner.source.root,animCompRef,preview,owner.source.kind,companions});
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
  // Skip only bones actively moved by another cloth chain. When a breast bone
  // serves as a fixed root (or ancestor of a fixed root) for downstream native
  // cape/ribbon chains (e.g. Lizhiyan's MBC_Lizhiyan_Cloth_Coat_*), GlobalCloth
  // drives the breast bone while SyncDownstreamFixedRoots strips fixed-root write
  // flags from the downstream teams so they follow the breast without conflict.
  const auto chains=GameAnimationCloth::Collect(root,transform,[](void*){return true;},true);
  for(auto& target:candidates){
    if(target.profiles.empty())continue;
    const auto bone=target.bone.Get();
    const auto ownIt=boneToBinding.find(bone);
    void* ownComp=(ownIt!=boneToBinding.end()&&ownIt->second)?ownIt->second->component.Get():nullptr;
    if(RuntimeBones::bones.count(bone)||std::any_of(chains.begin(),chains.end(),[&](const auto& chain){
      if(ownComp&&ownComp==chain.component.Get())return false;
      return GameAnimationCloth::MayMove(chain,bone);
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

void Reconcile(bool lifecycleChanged,bool overlayChanged=false) {
  std::map<void*,ModelSource> live;
  const auto add=[&](const Ref& ref,const std::string& path,OwnerKind kind,const Ref& owner=Ref{}){
    auto object=ref.Get();
    if(!Alive(object))return;
    auto logical=Models::NormalizeAssetPath(path);
    auto found=live.find(object);
    Ref effectiveOwner=owner;
    if(found!=live.end()){
      if(found->second.kind>=kind){
        if(found->second.path.empty()&&!logical.empty())found->second.path=std::move(logical);
        if(!found->second.owner.Get()&&owner.Get())found->second.owner=owner;
        return;
      }
      if(logical.empty()&&!found->second.path.empty())logical=found->second.path;
      if(!effectiveOwner.Get()&&found->second.owner.Get())effectiveOwner=found->second.owner;
    }
    live.insert_or_assign(object,ModelSource{ref,std::move(effectiveOwner),std::move(logical),kind});
  };
  for(const auto& [key,clone]:Models::liveControlledClones)
    if(!IsExcludedTransientPath(clone.path))add(clone.root,clone.path,OwnerKind::Standalone);
  for(const auto& [key,clone]:Models::liveMaterialClones)
    if(!IsExcludedTransientPath(clone.path))add(clone.root,clone.path,OwnerKind::Standalone);
  for(const auto& [key,model]:Models::liveHelperModels){
    if(model.classified&&!model.IsClothOrPoseCandidate())continue;
    auto hlp=model.helper.Get();
    auto hRoot=model.root.Get();
    if(!Alive(hlp)||!Alive(hRoot))continue;
    if(!model.classified){
      if(PrefabOwnerRegistry::classifyHelperFn&&
         PrefabOwnerRegistry::classifyHelperFn(hlp,model.cachedRenderType,model.cachedEntityType)){
        model.classified=true;
        if(!model.IsClothOrPoseCandidate())continue;
      }else if(!RuntimeCharacterSurface::IsAllowedCharacterOrNpcHelper(hlp)){
        continue;
      }
    }
    auto existingRoot=roots.find(hRoot);
    if(existingRoot==roots.end()){
      if(RuntimeShapes::api.name){
        try {
          const auto rootName=String(Call(RuntimeShapes::api.name,hRoot));
          if(IsExcludedTransientPath(rootName))continue;
        }catch(...){}
      }
    }
    if(existingRoot==roots.end()||existingRoot->second.source.kind==OwnerKind::Helper){
      bool insidePartOrUi=false;
      for(const auto& [pk,part]:Models::liveParts)
        if(part.root.Get()&&Models::RootContains(part.root.Get(),hRoot)){insidePartOrUi=true;break;}
      if(!insidePartOrUi){
        for(const auto& [uk,ui]:Models::liveUIModels)
          if(ui.root.Get()&&Models::RootContains(ui.root.Get(),hRoot)){insidePartOrUi=true;break;}
      }
      if(insidePartOrUi)continue;
    }
    add(model.root,{},OwnerKind::Helper,model.helper);
  }
  for(auto it=performance.begin();it!=performance.end();){
    auto& source=it->second;
    if(!source.owner.Get()||!Alive(source.root.Get()))it=performance.erase(it);
    else {
      if(!IsExcludedTransientPath(source.path))add(source.root,source.path,source.kind,source.owner);
      ++it;
    }
  }
  for(const auto& [key,part]:Models::liveParts)if(part.part.Get())
    add(part.root,part.path,part.model.handle?OwnerKind::World:OwnerKind::Standalone,part.model);
  for(const auto& [key,model]:Models::liveUIModels)if(model.loader.Get())
    add(model.root,model.path,OwnerKind::Preview,model.loader);
  {
    const OwnerKind stageKind=RuntimeStage::HasActiveUIModel()?OwnerKind::Preview:OwnerKind::Standalone;
    struct StageClothCtx { decltype(add)& fn; OwnerKind kind; } ctx{add,stageKind};
    RuntimeStage::ForEachSpawnedSlotClothSource([](void* p, const Ref& root, const Ref& animator, const std::string& stagePath) {
      auto* c=static_cast<StageClothCtx*>(p);
      c->fn(root, stagePath, c->kind, animator);
    }, &ctx);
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
    const bool recheckLifecycle=lifecycleChanged&&(source.kind!=OwnerKind::Helper||found->second.awaitingAnimator);
    const bool recheckOverlay=overlayChanged&&(source.kind==OwnerKind::Standalone||source.kind==OwnerKind::Helper);
    if(newSource||recheckLifecycle||recheckOverlay||found->second.awaitingAnimator){
      try {
        const auto animator=Ref::Make(InstanceAnimator(source),false);
        if(newSource||recheckOverlay||found->second.animator.Get()!=animator.Get()){
          found=roots.insert_or_assign(object,Root{source}).first;
          Discover(found->second,animator);
          if(!found->second.targets.empty())UnityApi::MarkEngagedObject(object);
        }
        found->second.awaitingAnimator=!Alive(animator.Get())&&
            source.kind!=OwnerKind::Standalone&&source.kind!=OwnerKind::Helper;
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
          if(currentCompanion!=nextCompanion?!nextCompanion:
             (target.ownerKind!=match->second->ownerKind?target.ownerKind>match->second->ownerKind:target.preview))
            match->second=&target;
        }
      }
  }
  matchedBones.clear();
  for(const auto& [bone,target]:matched)matchedBones.emplace(bone,*target);
  for(auto it=roots.begin();it!=roots.end();)
    if(live.count(it->first))++it;else it=roots.erase(it);
}

void SyncTeamsFromMatched(bool enabled) {
  struct DesiredTeam {
    std::vector<Target> targets;
    std::vector<void*> boneKeys;
    Ref animator,object,root,animComp;
    bool preview=false;
    OwnerKind ownerKind=OwnerKind::Standalone;
    const Profile* profile=nullptr;
  };
  std::map<TeamKey,DesiredTeam> desired;
  if(enabled){
    for(const auto& [bone,target]:matchedBones){
      if(target.bone.Get()!=bone||!Alive(bone)||!Alive(target.parent.Get())||
         !Alive(target.animator.Get())||!Alive(target.object.Get())||RuntimeBones::bones.count(bone))continue;
      const Profile* winner=nullptr;
      for(auto index:target.profiles){
        if(index>=profiles.size())continue;
        const auto& candidate=profiles[index];
        if(candidate.rule&&(!winner||candidate.order<winner->order))winner=&candidate;
      }
      if(!winner||!winner->rule)continue;
      const TeamKey tkey{target.animator.Get(),winner->package,winner->rule->id,target.preview,bool(target.companionSkins)};
      auto& grp=desired[tkey];
      if(!grp.profile){
        grp.animator=target.animator;
        grp.object=target.object;
        grp.root=target.root;
        grp.animComp=target.animComp;
        grp.preview=target.preview;
        grp.ownerKind=target.ownerKind;
        grp.profile=winner;
      }
      grp.targets.push_back(target);
      grp.boneKeys.push_back(bone);
    }
    // Expand continuous multi-link bone chains for rules with chain=true / chain_depth>0,
    // stopping cleanly before any child already claimed by another rule, RuntimeBones,
    // another native/authored cloth chain, or non-bone helper/collider GameObjects.
    const bool anyChainRule=std::any_of(desired.begin(),desired.end(),[](const auto& kv){
      return kv.second.profile&&kv.second.profile->rule&&kv.second.profile->rule->chain;
    });
    if(anyChainRule&&Models::api.childCount&&Models::api.getChild){
      std::set<void*> globalClaimed;
      for(const auto& [k,g]:desired)globalClaimed.insert(g.boneKeys.begin(),g.boneKeys.end());
      std::map<void*,std::vector<GameAnimationCloth::Chain>> rootChains;
      auto getRootChains=[&](void* rootGo)->const std::vector<GameAnimationCloth::Chain>& {
        auto it=rootChains.find(rootGo);
        if(it!=rootChains.end())return it->second;
        std::vector<GameAnimationCloth::Chain> list;
        try {
          if(Alive(rootGo)&&Models::api.goTransform){
            void* rootTr=Call(Models::api.goTransform,rootGo);
            if(Alive(rootTr))list=GameAnimationCloth::Collect(rootGo,rootTr,[](void*){return true;},true);
          }
        }catch(...){}
        return rootChains.emplace(rootGo,std::move(list)).first->second;
      };
      auto isNonBoneHelper=[&](void* tr)->bool {
        if(RuntimeGlobalBonePoses::OwnsTransform(tr))return true;
        if(Models::api.componentGo){
          try {
            if(void* go=Call(Models::api.componentGo,tr);Alive(go)){
              if(GetComponent(go,RuntimeGameBones::api.animatorType))return true;
              if(GetComponent(go,RuntimeGameBones::api.skinType))return true;
            }
          }catch(...){}
        }
        if(!RuntimeShapes::api.name)return false;
        try {
          std::string nm=String(Call(RuntimeShapes::api.name,tr));
          if(nm.empty())return true;
          std::transform(nm.begin(),nm.end(),nm.begin(),[](unsigned char c){return char(std::tolower(c));});
          if(nm.rfind("__eff_",0)==0||nm.rfind("mc_",0)==0||nm.rfind("mbc_",0)==0||
             nm.rfind("mount_",0)==0||nm.rfind("slot_",0)==0||nm.rfind("attach_",0)==0||
             nm.rfind("fx_",0)==0||nm.rfind("wep_",0)==0||nm.rfind("vb_",0)==0||nm.rfind("ik_",0)==0)return true;
          if(nm.find("collider")!=std::string::npos||nm.find("magica")!=std::string::npos||
             nm.find("camera")!=std::string::npos||nm.find("light")!=std::string::npos||
             nm.find("vfx")!=std::string::npos||nm.find("effect")!=std::string::npos||
             nm.find("weapon")!=std::string::npos||nm.find("lookat")!=std::string::npos||
             nm.find("helper")!=std::string::npos)return true;
        }catch(...){}
        return false;
      };
      for(auto& [tkey,grp]:desired){
        if(!grp.profile||!grp.profile->rule||!grp.profile->rule->chain)continue;
        const int32_t maxExtra=(grp.profile->rule->chainDepth>0)?grp.profile->rule->chainDepth:16;
        constexpr size_t kMaxTeamBones=128;
        void* rootGo=grp.root.Get();
        const auto& chains=getRootChains(rootGo);
        auto ownedByOtherCloth=[&](void* tr)->bool {
          for(const auto& ch:chains){
            // Active GlobalCloth bones are already tracked in globalClaimed; skip retiring
            // GlobalCloth components so F10 rule/package renames are not blocked.
            if(ch.isGlobalCloth)continue;
            if(GameAnimationCloth::MayMove(ch,tr))return true;
            for(const auto& r:ch.roots)if(r.Get()==tr)return true;
          }
          return false;
        };
        struct QueueItem { void* bone; int32_t depth; Target proto; };
        std::vector<QueueItem> queue;
        queue.reserve(grp.targets.size()*4);
        for(const auto& t:grp.targets){
          if(void* b=t.bone.Get();Alive(b))queue.push_back({b,0,t});
        }
        for(size_t qi=0;qi<queue.size()&&grp.boneKeys.size()<kMaxTeamBones;++qi){
          auto item=queue[qi];
          if(item.depth>=maxExtra)continue;
          const int cc=Scalar<int>(Models::api.childCount,item.bone);
          for(int c=0;c<cc&&grp.boneKeys.size()<kMaxTeamBones;++c){
            void* idx[]={&c};
            void* child=Call(Models::api.getChild,item.bone,idx);
            if(!Alive(child)||globalClaimed.count(child)||RuntimeBones::bones.count(child))continue;
            if(isNonBoneHelper(child)||ownedByOtherCloth(child))continue;
            Target derived=item.proto;
            derived.bone=Ref::Make(child,true);
            derived.parent=Ref::Make(item.bone,true);
            globalClaimed.insert(child);
            grp.boneKeys.push_back(child);
            grp.targets.push_back(derived);
            queue.push_back({child,item.depth+1,std::move(derived)});
          }
        }
      }
    }
    // Split any DesiredTeam whose external fixed parents contain a direct parent->child pair
    // (e.g. Spine1 and Spine2) into separate partitions so Start() never places another rootBone
    // inside ignoreFromRootBones.
    std::vector<std::pair<TeamKey,DesiredTeam>> extraPartitions;
    for(auto& [tkey,grp]:desired){
      std::set<void*> liveSet(grp.boneKeys.begin(),grp.boneKeys.end());
      std::map<void*,void*> boneParent;
      std::set<void*> extParents;
      for(const auto& t:grp.targets){
        void* b=t.bone.Get(),*p=t.parent.Get();
        boneParent[b]=p;
        if(!liveSet.count(p))extParents.insert(p);
      }
      if(extParents.size()<2)continue;
      bool hasDirectNested=false;
      for(void* p:extParents){
        try {
          void* gp=Call(Models::api.parent,p);
          if(gp&&extParents.count(gp)){hasDirectNested=true;break;}
        }catch(...){}
      }
      if(!hasDirectNested)continue;
      std::map<void*,size_t> parentPart;
      std::function<size_t(void*)> assignPart=[&](void* p)->size_t {
        if(auto it=parentPart.find(p);it!=parentPart.end())return it->second;
        size_t part=0;
        try {
          void* gp=Call(Models::api.parent,p);
          if(gp&&extParents.count(gp))part=assignPart(gp)+1;
        }catch(...){}
        return parentPart.emplace(p,part).first->second;
      };
      for(void* p:extParents)assignPart(p);
      auto rootOf=[&](void* b)->void* {
        void* cur=b;
        for(int guard=0;guard<256;++guard){
          auto it=boneParent.find(cur);
          if(it==boneParent.end())return nullptr;
          if(!liveSet.count(it->second))return it->second;
          cur=it->second;
        }
        return nullptr;
      };
      std::map<size_t,DesiredTeam> split;
      for(const auto& t:grp.targets){
        void* extP=rootOf(t.bone.Get());
        const size_t part=extP?parentPart[extP]:0;
        auto& dst=split[part];
        if(!dst.profile){
          dst.animator=grp.animator;dst.object=grp.object;dst.root=grp.root;
          dst.animComp=grp.animComp;dst.preview=grp.preview;
          dst.ownerKind=grp.ownerKind;dst.profile=grp.profile;
        }
        dst.targets.push_back(t);
        dst.boneKeys.push_back(t.bone.Get());
      }
      if(auto z=split.find(0);z!=split.end()){
        grp=std::move(z->second);
        split.erase(z);
      }
      for(auto& [part,sub]:split){
        TeamKey nextKey=tkey;
        nextKey.partition=part;
        extraPartitions.emplace_back(std::move(nextKey),std::move(sub));
      }
    }
    for(auto& [k,v]:extraPartitions)desired.emplace(std::move(k),std::move(v));
  }
  for(auto& [tkey,binding]:bindings){
    auto found=desired.find(tkey);
    if(found!=desired.end()){
      auto& grp=found->second;
      std::sort(grp.boneKeys.begin(),grp.boneKeys.end());
      const bool collidersChanged=grp.profile&&grp.profile->rule&&
          (binding.activeColliders!=grp.profile->rule->colliders||
           binding.activeColliderMode!=grp.profile->rule->colliderMode);
      const bool topologyChanged=
          binding.boneKeys!=grp.boneKeys||
          binding.animator.Get()!=grp.animator.Get()||
          binding.object.Get()!=grp.object.Get()||
          collidersChanged;
      if(topologyChanged){
        if(binding.host.handle||binding.destroying){
          binding.retiringBoneKeys.insert(
              binding.retiringBoneKeys.end(),binding.boneKeys.begin(),binding.boneKeys.end());
        }
        Retire(binding);
        binding.failed=false;
        binding.failCount=0;
        binding.retryAfterFrame=-1;
        binding.forceNormalMode=false;
        binding.waitFrames=0;
        binding.waitStartFrame=-1;
      }
      binding.targets=std::move(grp.targets);
      binding.boneKeys=std::move(grp.boneKeys);
      binding.animator=grp.animator;
      binding.object=grp.object;
      binding.root=grp.root;
      if(grp.animComp.Get())binding.animComp=grp.animComp;
      binding.preview=grp.preview;
      binding.ownerKind=grp.ownerKind;
      binding.activeProfile=grp.profile;
      desired.erase(found);
    }else{
      binding.activeProfile=nullptr;
    }
  }
  for(auto& [tkey,grp]:desired){
    std::sort(grp.boneKeys.begin(),grp.boneKeys.end());
    Binding b;
    b.targets=std::move(grp.targets);
    b.boneKeys=std::move(grp.boneKeys);
    b.animator=grp.animator;
    b.object=grp.object;
    b.root=grp.root;
    b.animComp=grp.animComp;
    b.preview=grp.preview;
    b.ownerKind=grp.ownerKind;
    b.activeProfile=grp.profile;
    UnityApi::MarkEngagedObject(b.root.Get());
    UnityApi::MarkEngagedObject(b.object.Get());
    bindings.emplace(tkey,std::move(b));
  }
  RebuildBoneIndex();
}

bool Update(Binding& binding,const Profile* profile,int& buildsRemaining) {
  if(binding.host.handle&&!Alive(binding.host.Get()))Reset(binding);
  if(binding.destroying)return true;
  if(binding.failed){
    if(binding.failCount<3&&RuntimeShapes::lastFrame>=binding.retryAfterFrame){
      binding.failed=false;
    }else{
      Retire(binding);
      return binding.destroying||binding.failCount<3;
    }
  }
  if(!profile||binding.targets.empty()){
    Retire(binding);
    return binding.destroying;
  }
  const auto& settings=Settings(binding,*profile);
  // Omitted overrides have to recover the native constructor defaults.
  if(binding.host.Get()&&
      (binding.settings.radius.has_value()!=settings.radius.has_value()||
       binding.settings.angleRestoration.has_value()!=settings.angleRestoration.has_value()||
       binding.settings.angleLimit.has_value()!=settings.angleLimit.has_value()||
       binding.settings.maxDistance.has_value()!=settings.maxDistance.has_value()||
       binding.settings.inertia.DropsOverride(settings.inertia))){
    Retire(binding);
    return binding.destroying;
  }
  const auto animator=binding.animator.Get();
  if(!binding.ready&&!Scalar<unsigned char>(RuntimeGameBones::api.active,animator))return true;
  if(!binding.host.Get()){
    if(buildsRemaining<=0)return true;
    --buildsRemaining;
    Start(binding,*profile);
  }
  auto component=binding.component.Get();
  if(!binding.ready){
    auto process=Ref::Make(Call(GameAnimationCloth::api.process,component),false);
    if(!process.Get()||!Scalar<unsigned char>(GameAnimationCloth::api.running,process.Get()))return true;
    auto team=Scalar<int>(api.team,process.Get());
    if(team<=0)return true;
    if(!binding.preview&&!binding.forceNormalMode&&!RuntimeStage::IsAnimatorSpawned(animator)&&
       binding.ownerKind!=OwnerKind::Timeline&&binding.ownerKind!=OwnerKind::Performance){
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
        const unsigned limit=(binding.ownerKind==OwnerKind::World)?45u:12u;
        if(binding.waitStartFrame<0)binding.waitStartFrame=RuntimeShapes::lastFrame;
        ++binding.waitFrames;
        if(binding.waitFrames>=limit){
          binding.forceNormalMode=true;
          binding.waitFrames=0;
          binding.waitStartFrame=-1;
          Log("[GLOBAL-CLOTH-FALLBACK] rule=%s team=%d animator=%d kind=%d reason=unregistered -> Normal",
              profile->rule->id.c_str(),team,Models::Id(animator),int(binding.ownerKind));
          Retire(binding);
        }
        return true;
      }
      if(registeredAnimator!=animator){
        binding.forceNormalMode=true;
        binding.waitFrames=0;
        binding.waitStartFrame=-1;
        Log("[GLOBAL-CLOTH-FALLBACK] rule=%s team=%d expectedAnimator=%d registered=%d -> Normal",
            profile->rule->id.c_str(),team,Models::Id(animator),Models::Id(registeredAnimator));
        Retire(binding);
        return true;
      }
    }
    StripFixedRootWriteFlags(team,profile->rule->id.c_str());
    SyncDownstreamFixedRoots(binding);
    binding.downstreamCheckCountdown=15;
    binding.ready=true;
    binding.pendingTeam=0;
    binding.waitFrames=0;
    binding.waitStartFrame=-1;
    binding.failCount=0;
    Log("[GLOBAL-CLOTH-READY] rule=%s component=%p team=%d animator=%d bones=%zu charAnim=%d downstream=%zu",
        profile->rule->id.c_str(),component,team,Models::Id(animator),binding.boneKeys.size(),
        int(binding.registeredInCharAnim),binding.downstreamCloths.size());
  }else if(!binding.downstreamCloths.empty()&&--binding.downstreamCheckCountdown<=0){
    SyncDownstreamFixedRoots(binding);
    binding.downstreamCheckCountdown=
        (binding.strippedDownstreamTeams.size()>=binding.downstreamCloths.size())?120:15;
  }
  const bool settingsChanged=!(binding.settings==settings);
  const bool blendChanged=binding.blend!=profile->blend;
  if(settingsChanged||blendChanged){
    Require(Alive(component),"native cloth component retired");
    if(!RuntimeShapes::ActiveInHierarchy(binding.host.Get()))return true;
    if(settingsChanged){
      const auto data=Ref::Make(Call(GameAnimationCloth::api.data,component),false);
      Require(data.Get(),"native cloth configuration retired");
      WriteSettings(data.Get(),settings);
      Set(data.Get(),api.blend,profile->blend);
      // Keep the owned component's animated properties and their native
      // cached values in sync with the serialized settings.
      Call(api.initProperties,component);
    }
    if(blendChanged){
      GameAnimationCloth::Write(component,{1.f,profile->blend});
      PhysicsRuntime::SetGlobalClothBlend(component,profile->blend);
    }
    if(settingsChanged)Call(api.setParameterChange,component);
    binding.settings=settings;
    binding.blend=profile->blend;
  }
  return false;
}

bool CorrectsPreviewRotation(const Binding& binding) {
  return binding.ready&&!binding.destroying&&!binding.failed&&binding.blend>0.f;
}

bool PreservesProjectedTwist(void* bone,void* animator,void* component) {
  auto it=boneToBinding.find(bone);
  if(it==boneToBinding.end()||!it->second)return false;
  const auto& binding=*it->second;
  return !binding.multiLinkBones.count(bone)&&CorrectsPreviewRotation(binding)&&
         binding.animator.Get()==animator&&binding.component.Get()==component;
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
    Binding* binding;
    Ref component;
    EiemAuthorBoneAnimation::TransformSample animated;
  };
  static thread_local std::vector<Pose> poses;
  poses.clear();
  try {
    poses.reserve(previewRotationBones.size());
    for(const auto& entry:previewRotationBones){
      if(!entry.twistFix)continue;
      void* bone=entry.bone;
      Binding* bindingPtr=entry.binding;
      if(auto projection=GameAnimationCloth::projection;projection&&projection->segmentInputs.count(bone))continue;
      if(!bindingPtr||!CorrectsPreviewRotation(*bindingPtr))continue;
      const auto& binding=*bindingPtr;
      const auto animator=binding.animator.Get();
      const auto host=binding.host.Get();
      if(!Alive(bone)||!Alive(animator)||
         !Alive(binding.component.Get())||!Alive(host)||
         !RuntimeShapes::ActiveInHierarchy(host))continue;
      poses.push_back({bone,bindingPtr,binding.component,RuntimeGameBones::ReadPose(bone)});
    }
  }catch(const std::exception& error){
    static unsigned failures=0;
    if(failures++<3)Log("[GLOBAL-CLOTH-GAP] preview input=%s",error.what());
  }
  update(self,info);
  if(!poses.empty())CompleteMasterJob();
  for(const auto& pose:poses)try {
    const auto component=pose.component.Get();
    if(!pose.binding||!CorrectsPreviewRotation(*pose.binding)||
       pose.binding->component.Get()!=component||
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

void EnsureAuthoredClothSafety(void* comp) noexcept {
  // Strictly for EFF-authored BeyondBoneCloth (__EFF_*); vanilla game cloth never enters here.
  try {
    constexpr int32_t kAuthoredLodThreshold=999;
    auto data=Ref::Make(Call(GameAnimationCloth::api.data,comp),false);
    bool paramChanged=false;
    if(data.Get()){
      if(GameAnimationCloth::api.cullingSettings){
        void* culling=nullptr;
        il2cpp_field_get_value(data.Get(),GameAnimationCloth::api.cullingSettings,&culling);
        if(culling){
          if(GameAnimationCloth::api.cameraCullingMode){
            int32_t cm=0;
            il2cpp_field_get_value(culling,GameAnimationCloth::api.cameraCullingMode,&cm);
            if(cm!=0){
              int32_t off=0;
              il2cpp_field_set_value(culling,GameAnimationCloth::api.cameraCullingMode,&off);
              paramChanged=true;
            }
          }
          if(GameAnimationCloth::api.cameraCullingMethod){
            int32_t method=0;
            il2cpp_field_get_value(culling,GameAnimationCloth::api.cameraCullingMethod,&method);
            if(method!=0){
              int32_t autoRenderer=0;
              il2cpp_field_set_value(culling,GameAnimationCloth::api.cameraCullingMethod,&autoRenderer);
              paramChanged=true;
            }
          }
          if(GameAnimationCloth::DisableDistanceCulling(culling))paramChanged=true;
        }
      }
      if(GameAnimationCloth::api.dataLod){
        int32_t lod=0;
        il2cpp_field_get_value(data.Get(),GameAnimationCloth::api.dataLod,&lod);
        if(lod<kAuthoredLodThreshold){
          int32_t hi=kAuthoredLodThreshold;
          il2cpp_field_set_value(data.Get(),GameAnimationCloth::api.dataLod,&hi);
          paramChanged=true;
        }
      }
      if(GameAnimationCloth::api.dataAbilityLod){
        int32_t alod=0;
        il2cpp_field_get_value(data.Get(),GameAnimationCloth::api.dataAbilityLod,&alod);
        if(alod<kAuthoredLodThreshold){
          int32_t hi=kAuthoredLodThreshold;
          il2cpp_field_set_value(data.Get(),GameAnimationCloth::api.dataAbilityLod,&hi);
          paramChanged=true;
        }
      }
      if(GameAnimationCloth::api.resetWhenWeightLow){
        uint8_t curReset=0;
        il2cpp_field_get_value(data.Get(),GameAnimationCloth::api.resetWhenWeightLow,&curReset);
        if(curReset!=0){
          uint8_t off=0;
          il2cpp_field_set_value(data.Get(),GameAnimationCloth::api.resetWhenWeightLow,&off);
          paramChanged=true;
        }
      }
      // Older donor templates (e.g. aglina_postmodel) leave inertiaConstraint.teleportMode=0 (None)
      // with unused Magica defaults (teleportDistance=0.5m, teleportRotation=90deg).
      // When upgrading teleportMode=0 -> Reset, enforce conservative thresholds (>= 3.0m, >= 180deg)
      // so dashes, sprints, and rapid camera/body turns never trigger false teleport resets.
      if(api.inertia.constraint&&api.inertia.teleportMode&&
         api.inertia.teleportDistance&&api.inertia.teleportRotation){
        auto inertiaObj=ReadConfigObject(data.Get(),api.inertia.constraint);
        if(inertiaObj.Get()){
          int32_t tpMode=0;
          il2cpp_field_get_value(inertiaObj.Get(),api.inertia.teleportMode,&tpMode);
          if(tpMode==0){
            Set(inertiaObj.Get(),api.inertia.teleportMode,api.inertia.teleportResetValue);
            float dist=0.f,rot=0.f;
            il2cpp_field_get_value(inertiaObj.Get(),api.inertia.teleportDistance,&dist);
            il2cpp_field_get_value(inertiaObj.Get(),api.inertia.teleportRotation,&rot);
            if(!std::isfinite(dist)||dist<3.0f)Set(inertiaObj.Get(),api.inertia.teleportDistance,3.0f);
            if(!std::isfinite(rot)||rot<180.f)Set(inertiaObj.Get(),api.inertia.teleportRotation,180.f);
            paramChanged=true;
          }
        }
      }
    }
    if(GameAnimationCloth::api.lodProp){
      int32_t lod=0;
      il2cpp_field_get_value(comp,GameAnimationCloth::api.lodProp,&lod);
      if(lod<kAuthoredLodThreshold){
        int32_t hi=kAuthoredLodThreshold;
        il2cpp_field_set_value(comp,GameAnimationCloth::api.lodProp,&hi);
        paramChanged=true;
      }
    }
    if(GameAnimationCloth::api.abilityLodProp){
      int32_t alod=0;
      il2cpp_field_get_value(comp,GameAnimationCloth::api.abilityLodProp,&alod);
      if(alod<kAuthoredLodThreshold){
        int32_t hi=kAuthoredLodThreshold;
        il2cpp_field_set_value(comp,GameAnimationCloth::api.abilityLodProp,&hi);
        paramChanged=true;
      }
    }
    // Sync clothSimulateWeightProperty if serialized weight differs from top-level property
    // (e.g. Format 3 exports without backfilled *Property fields or donor curve drift).
    if(PhysicsRuntime::simField&&il2cpp_field_get_value){
      const float targetSim=PhysicsRuntime::AuthoredSerializedWeight(comp);
      float curSim=0.f;
      il2cpp_field_get_value(comp,PhysicsRuntime::simField,&curSim);
      if(std::isfinite(targetSim)&&targetSim>0.f&&
         (!std::isfinite(curSim)||std::fabs(curSim-targetSim)>1e-4f)){
        PhysicsRuntime::ForceSetWeightIgnorePlaying(comp,targetSim);
        paramChanged=true;
      }
    }
    if(paramChanged&&api.setParameterChange){
      try { Call(api.setParameterChange,comp); } catch(...){}
    }
  }catch(...){}
}

void MaintainAuthoredPhysics(bool enabled) noexcept {
  if(!enabled||!PhysicsRuntime::hasModPhysicsGroups.load(std::memory_order_acquire)){
    if(!trackedAuthoredCloths.empty()){
      trackedAuthoredCloths.clear();
      seenAuthoredOwnerRev=seenAuthoredCloneRev=seenAuthoredTimelineRev=
          seenAuthoredStageRev=seenAuthoredControlsRev=seenAuthoredSceneRev=seenAuthoredNpcOverlayRev=~uint64_t(0);
    }
    return;
  }
  if(RuntimeControls::nativeSceneLoading||RuntimeStage::IsInLoadingOrTransition())return;
  try {
    const uint64_t stageRev=RuntimeStage::spawnRevision;
    const uint64_t sceneRev=RuntimeStage::SceneTransitionRevision();
    const uint64_t npcOvRev=RuntimeStage::NpcOverlayRevision();
    const bool sceneChanged=seenAuthoredSceneRev!=sceneRev;
    const bool revChanged=seenAuthoredOwnerRev!=Models::ownerRevision||
        seenAuthoredCloneRev!=Models::materialCloneRevision||
        seenAuthoredTimelineRev!=timelineRevision||
        seenAuthoredStageRev!=stageRev||
        seenAuthoredControlsRev!=RuntimeControls::revision||
        sceneChanged||
        seenAuthoredNpcOverlayRev!=npcOvRev;
    if(revChanged&&Models::api.goTransform){
      seenAuthoredOwnerRev=Models::ownerRevision;
      seenAuthoredCloneRev=Models::materialCloneRevision;
      seenAuthoredTimelineRev=timelineRevision;
      seenAuthoredStageRev=stageRev;
      seenAuthoredControlsRev=RuntimeControls::revision;
      seenAuthoredSceneRev=sceneRev;
      seenAuthoredNpcOverlayRev=npcOvRev;
      std::set<void*> seen;
      std::set<void*> scannedRoots;
      auto scanRoot=[&](const Ref& rootRef,const Ref& ownerRef,const std::string& path,OwnerKind kind){
        void* rootGo=rootRef.Get();
        if(!Alive(rootGo)||!scannedRoots.insert(rootGo).second)return;
        void* rootTr=Call(Models::api.goTransform,rootGo);
        if(!Alive(rootTr))return;
        void* anim=nullptr;
        try {
          anim=InstanceAnimator(ModelSource{rootRef,ownerRef,path,kind});
        }catch(...){}
        const bool isPreview=(kind==OwnerKind::Preview);
        const auto chains=GameAnimationCloth::Collect(rootGo,rootTr,[](void*){return true;},false);
        for(const auto& ch:chains){
          // Strictly authored Mod BeyondBoneCloth (__EFF_*); never touch vanilla game physics!
          if(!ch.authored||ch.isGlobalCloth)continue;
          void* comp=ch.component.Get();
          if(!Alive(comp))continue;
          seen.insert(comp);
          auto it=trackedAuthoredCloths.find(comp);
          if(it==trackedAuthoredCloths.end()||it->second.component.Get()!=comp){
            Ref compGoRef;
            if(Models::api.componentGo){
              try {
                if(void* cgo=Call(Models::api.componentGo,comp);Alive(cgo))compGoRef=Ref::Make(cgo,true);
              }catch(...){}
            }
            trackedAuthoredCloths.insert_or_assign(
                comp,TrackedAuthoredCloth{Ref::Make(comp,true),std::move(compGoRef),
                                          anim?Ref::Make(anim,true):Ref{},rootRef,
                                          kind,isPreview,0,0,0,-1,-1,false,false,false,false});
          }else{
            if(anim)it->second.animator=Ref::Make(anim,true);
            it->second.root=rootRef;
            if(!Alive(it->second.compGo.Get())&&Models::api.componentGo){
              try {
                if(void* cgo=Call(Models::api.componentGo,comp);Alive(cgo))it->second.compGo=Ref::Make(cgo,true);
              }catch(...){}
            }
            if(it->second.ownerKind!=kind||it->second.preview!=isPreview){
              it->second.ownerKind=kind;
              it->second.preview=isPreview;
              it->second.rebuilt=false;
              it->second.verified=false;
              it->second.rebuildAttempts=0;
              it->second.retryAfterFrame=-1;
              it->second.nextActiveCheckFrame=-1;
            }else if(sceneChanged){
              it->second.verified=false;
              it->second.waitFrames=0;
              it->second.notRunningFrames=0;
              it->second.nextActiveCheckFrame=-1;
            }
          }
        }
      };
      // Scan highest-priority owners first so roots owned by multiple tables keep their true OwnerKind.
      for(const auto& [k,ui]:Models::liveUIModels)
        if(ui.loader.Get())scanRoot(ui.root,ui.loader,ui.path,OwnerKind::Preview);
      for(const auto& [k,tlAnim]:timelineActors){
        void* a=tlAnim.Get();
        if(!Alive(a))continue;
        void* go=Call(Models::api.componentGo,a);
        if(Alive(go))scanRoot(Ref::Make(go,true),tlAnim,{},OwnerKind::Timeline);
      }
      for(const auto& [k,perf]:performance)
        if(perf.root.Get()&&!IsExcludedTransientPath(perf.path))scanRoot(perf.root,perf.owner,perf.path,OwnerKind::Performance);
      {
        const OwnerKind stageKind=RuntimeStage::HasActiveUIModel()?OwnerKind::Preview:OwnerKind::Standalone;
        struct StageAuthCtx { decltype(scanRoot)& fn; OwnerKind kind; } ctx{scanRoot,stageKind};
        RuntimeStage::ForEachSpawnedSlotClothSource([](void* p,const Ref& root,const Ref& animator,const std::string& stagePath){
          auto* c=static_cast<StageAuthCtx*>(p);
          c->fn(root,animator,stagePath,c->kind);
        },&ctx);
      }
      for(const auto& [k,part]:Models::liveParts)
        if(part.part.Get())scanRoot(part.root,part.model,part.path,OwnerKind::World);
      for(const auto& [k,clone]:Models::liveControlledClones)
        if(clone.root.Get())scanRoot(clone.root,{},clone.path,OwnerKind::Standalone);
      for(const auto& [k,clone]:Models::liveMaterialClones)
        if(clone.root.Get())scanRoot(clone.root,{},clone.path,OwnerKind::Standalone);
      for(const auto& [k,hlp]:Models::liveHelperModels){
        if(hlp.classified&&!hlp.IsClothOrPoseCandidate())continue;
        void* hPtr=hlp.helper.Get();
        if(!hPtr||!hlp.root.Get())continue;
        if(!hlp.classified){
          if(PrefabOwnerRegistry::classifyHelperFn&&
             PrefabOwnerRegistry::classifyHelperFn(hPtr,hlp.cachedRenderType,hlp.cachedEntityType)){
            hlp.classified=true;
            if(!hlp.IsClothOrPoseCandidate())continue;
          }else if(!RuntimeCharacterSurface::IsAllowedCharacterOrNpcHelper(hPtr)){
            continue;
          }
        }
        scanRoot(hlp.root,hlp.helper,{},OwnerKind::Helper);
      }
      for(auto it=trackedAuthoredCloths.begin();it!=trackedAuthoredCloths.end();){
        void* comp=it->second.component.Get();
        if(!Alive(comp)||!seen.count(comp))it=trackedAuthoredCloths.erase(it);
        else ++it;
      }
    }
    if(trackedAuthoredCloths.empty())return;
    const int curFrame=RuntimeShapes::lastFrame;
    for(auto it=trackedAuthoredCloths.begin();it!=trackedAuthoredCloths.end();){
      void* comp=it->second.component.Get();
      if(!Alive(comp)){it=trackedAuthoredCloths.erase(it);continue;}
      auto& entry=it->second;
      const bool settled=entry.initialized&&(entry.rebuilt||entry.verified||entry.rebuildAttempts>=3);
      if(settled&&entry.wasActive&&curFrame<entry.nextActiveCheckFrame){++it;continue;}
      void* compGo=entry.compGo.Get();
      if(!Alive(compGo)&&Models::api.componentGo){
        try {
          compGo=Call(Models::api.componentGo,comp);
          if(Alive(compGo))entry.compGo=Ref::Make(compGo,true);
        }catch(...){}
      }
      const bool isActive=Alive(compGo)&&RuntimeShapes::ActiveInHierarchy(compGo);
      if(!isActive){
        entry.wasActive=false;
        if(settled)entry.nextActiveCheckFrame=curFrame+15;
        ++it;
        continue;
      }
      if(settled){
        if(!entry.wasActive){
          // Pooled character/UI model just reactivated — re-verify once without forcing rebuild.
          entry.wasActive=true;
          entry.verified=false;
          entry.waitFrames=0;
          entry.notRunningFrames=0;
          entry.nextActiveCheckFrame=curFrame+15;
          if(entry.rebuilt||entry.rebuildAttempts>=3){++it;continue;}
        }else{
          // Periodic 15-frame (4Hz) health check on active verified cloth: catches short <15f
          // deactivation/reactivation toggles or combat LOD stops without per-frame invoke churn.
          if(entry.verified&&!entry.rebuilt&&entry.rebuildAttempts<3&&
             GameAnimationCloth::api.process&&GameAnimationCloth::api.running){
            bool stillRunning=true;
            try {
              auto proc=Ref::Make(Call(GameAnimationCloth::api.process,comp),false);
              stillRunning=proc.Get()&&Scalar<unsigned char>(GameAnimationCloth::api.running,proc.Get())!=0;
            }catch(...){}
            if(!stillRunning){
              entry.verified=false;
              entry.waitFrames=0;
              entry.notRunningFrames=1;
              entry.nextActiveCheckFrame=-1;
            }else{
              entry.nextActiveCheckFrame=curFrame+15;
              ++it;
              continue;
            }
          }else{
            entry.nextActiveCheckFrame=curFrame+15;
            ++it;
            continue;
          }
        }
      }
      entry.wasActive=true;
      if(!entry.initialized&&GameAnimationCloth::api.process&&GameAnimationCloth::api.running){
        try {
          auto proc=Ref::Make(Call(GameAnimationCloth::api.process,comp),false);
          if(proc.Get()&&Scalar<unsigned char>(GameAnimationCloth::api.running,proc.Get())){
            EnsureAuthoredClothSafety(comp);
            entry.initialized=true;
          }
        }catch(...){}
      }
      if(!entry.rebuilt&&!entry.verified&&entry.rebuildAttempts<3&&curFrame>=entry.retryAfterFrame&&
         GameAnimationCloth::api.process&&GameAnimationCloth::api.running){
        void* anim=entry.animator.Get();
        auto proc=Ref::Make(Call(GameAnimationCloth::api.process,comp),false);
        const bool running=proc.Get()&&Scalar<unsigned char>(GameAnimationCloth::api.running,proc.Get())!=0;
        int32_t rawMode=-1,effMode=-1;
        try {
          if(GameAnimationCloth::api.data&&GameAnimationCloth::api.updateMode){
            auto data=Ref::Make(Call(GameAnimationCloth::api.data,comp),false);
            if(data.Get())il2cpp_field_get_value(data.Get(),GameAnimationCloth::api.updateMode,&rawMode);
          }
          if(proc.Get()&&GameAnimationCloth::api.getUpdateMode){
            effMode=Scalar<int32_t>(GameAnimationCloth::api.getUpdateMode,proc.Get());
          }
          if(effMode<0)effMode=rawMode;
          if(rawMode<0)rawMode=effMode;
        }catch(...){}
        bool needRebuild=false;
        bool healthyNow=false;
        int32_t targetMode=entry.preview?api.modeUnscaled:0;
        const char* reason="";
        if(!running){
          if(++entry.notRunningFrames>=15){
            needRebuild=true;
            reason="not-running";
          }
        }else{
          entry.notRunningFrames=0;
          if(entry.preview){
            if(rawMode!=api.modeUnscaled||effMode!=api.modeUnscaled){
              needRebuild=true;
              reason="preview-to-unscaled";
            }else{
              healthyNow=true;
            }
          }else if(rawMode==10&&
                   (entry.ownerKind==OwnerKind::Timeline||entry.ownerKind==OwnerKind::Performance||
                    (Alive(anim)&&RuntimeStage::IsAnimatorSpawned(anim)))){
            needRebuild=true;
            reason="independent-owner-linkage";
          }else if(rawMode!=10){
            healthyNow=true;
          }
          if(!needRebuild&&rawMode==10){
            if(api.team&&api.teamManager&&api.teamAnimators&&api.tryGetTeamAnimator){
              try {
                const int32_t team=Scalar<int32_t>(api.team,proc.Get());
                if(team>0){
                  auto mgr=Ref::Make(Call(api.teamManager),false);
                  void* reg=nullptr;
                  if(mgr.Get())il2cpp_field_get_value(mgr.Get(),api.teamAnimators,&reg);
                  void* regAnim=nullptr;
                  void* lookup[]={const_cast<int32_t*>(&team),&regAnim};
                  const bool registered=reg&&Scalar<unsigned char>(api.tryGetTeamAnimator,reg,lookup)&&Alive(regAnim);
                  const unsigned limit=(entry.ownerKind==OwnerKind::World)?45u:12u;
                  if(!registered||(Alive(anim)&&regAnim!=anim)){
                    if(++entry.waitFrames>=limit){
                      needRebuild=true;
                      reason="unregistered-animator";
                    }
                  }else{
                    entry.waitFrames=0;
                    healthyNow=true;
                  }
                }else{
                  // team <= 0 under rawMode==10: do not prematurely mark verified; back off 15f
                  // so late registration can complete cleanly without 60Hz churn.
                  entry.retryAfterFrame=curFrame+15;
                }
              }catch(...){}
            }else{
              healthyNow=true;
            }
          }
        }
        if(needRebuild){
          const bool ok=GameAnimationCloth::RebuildStandInClothComponent(comp,true,nullptr,targetMode);
          EnsureAuthoredClothSafety(comp);
          entry.initialized=true;
          if(ok){
            entry.rebuilt=true;
            entry.verified=true;
            entry.notRunningFrames=0;
            entry.nextActiveCheckFrame=curFrame+15;
          }else{
            ++entry.rebuildAttempts;
            entry.retryAfterFrame=curFrame+30;
          }
          Log("[AUTHORED-CLOTH-FALLBACK] component=%p kind=%d reason=%s rawMode=%d effMode=%d->%d ok=%d attempt=%u",
              comp,int(entry.ownerKind),reason,rawMode,effMode,targetMode,int(ok),unsigned(entry.rebuildAttempts));
        }else if(healthyNow&&entry.initialized){
          entry.verified=true;
          entry.nextActiveCheckFrame=curFrame+15;
        }
      }
      ++it;
    }
  }catch(...){}
}

struct TrackedOutlineMat {
  Ref ref;
  std::vector<std::pair<std::string, bool>> origPasses;
};
std::unordered_map<void*, TrackedOutlineMat> trackedOutlineMats;
std::unordered_map<void*, Ref> scannedOutlineRootsCache;
int nextOutlineScanFrame = -1;
int nextOutlinePruneFrame = -1;
std::unordered_map<std::string, std::vector<std::string>> outlinePassCache;
bool lastDisableOutline = false;
uint64_t seenOutOwnerRev = ~uint64_t(0);
uint64_t seenOutCloneRev = ~uint64_t(0);
uint64_t seenOutTimelineRev = ~uint64_t(0);
uint64_t seenOutStageRev = ~uint64_t(0);
uint64_t seenOutControlsRev = ~uint64_t(0);
uint64_t seenOutSceneRev = ~uint64_t(0);

bool SetMatPassEnabledSafe(void* mat, const std::string& passName, bool enabled) noexcept {
  if (!Alive(mat) || passName.empty()) return false;
  try {
    void* passStr = UnityApi::InternString(passName);
    if (!passStr) return false;
    if (UnityApi::matSetPassEnabledIcall) {
      UnityApi::matSetPassEnabledIcall(mat, passStr, enabled);
      return true;
    }
    if (UnityApi::matSetPassEnabled) {
      unsigned char en = enabled ? 1 : 0;
      void* args[] = {passStr, &en};
      Call(UnityApi::matSetPassEnabled, mat, args);
      return true;
    }
    return false;
  } catch (...) {
    return false;
  }
}

bool GetMatPassEnabledSafe(void* mat, const std::string& passName, bool fallback) noexcept {
  if (!Alive(mat) || passName.empty()) return fallback;
  try {
    void* passStr = UnityApi::InternString(passName);
    if (!passStr) return fallback;
    if (UnityApi::matGetPassEnabledIcall) {
      return UnityApi::matGetPassEnabledIcall(mat, passStr);
    }
    if (UnityApi::matGetPassEnabled) {
      void* args[] = {passStr};
      return Scalar<unsigned char>(UnityApi::matGetPassEnabled, mat, args) != 0;
    }
    return fallback;
  } catch (...) {
    return fallback;
  }
}

int GetMatPassCountSafe(void* mat) noexcept {
  if (!Alive(mat)) return 0;
  try {
    if (UnityApi::matPassCountIcall) return UnityApi::matPassCountIcall(mat);
    if (UnityApi::matPassCount) return Scalar<int>(UnityApi::matPassCount, mat);
  } catch (...) {}
  return 0;
}

std::string GetMatPassNameSafe(void* mat, int index) noexcept {
  if (!Alive(mat)) return {};
  try {
    if (UnityApi::matGetPassNameIcall) {
      void* s = UnityApi::matGetPassNameIcall(mat, index);
      return s ? String(s) : std::string{};
    }
    if (UnityApi::matGetPassName) {
      void* args[] = {&index};
      return String(Call(UnityApi::matGetPassName, mat, args));
    }
  } catch (...) {}
  return {};
}

int FindMatPassSafe(void* mat, const std::string& passName) noexcept {
  if (!Alive(mat) || !UnityApi::matFindPass || passName.empty()) return -1;
  try {
    void* passStr = UnityApi::InternString(passName);
    if (!passStr) return -1;
    void* args[] = {passStr};
    return Scalar<int>(UnityApi::matFindPass, mat, args);
  } catch (...) {}
  return -1;
}

void RestoreOutlineMat(const TrackedOutlineMat& entry) noexcept {
  void* mat = entry.ref.Get();
  if (!Alive(mat)) return;
  for (const auto& [passName, origEn] : entry.origPasses) {
    SetMatPassEnabledSafe(mat, passName, origEn);
  }
}

const std::vector<std::string>& DiscoverOutlinePasses(void* mat, const std::string& shaderName) noexcept {
  auto it = outlinePassCache.find(shaderName);
  if (it != outlinePassCache.end()) return it->second;
  // Verified Endfield HGRP/CharacterNPR* outline passes: skip enumeration overhead on known shaders.
  if (shaderName == "HGRP/CharacterNPR" || shaderName == "HGRP/CharacterNPR_Skin" ||
      shaderName == "HGRP/CharacterNPR_Hair") {
    static const std::vector<std::string> kKnown = {"CharacterOutline", "DepthOnlyOutline"};
    auto [ins, _] = outlinePassCache.emplace(shaderName, kKnown);
    return ins->second;
  }
  if (shaderName == "HGRP/CharacterNPR_Eye" || shaderName == "HGRP/CharacterNPR_OverlayShadow") {
    auto [ins, _] = outlinePassCache.emplace(shaderName, std::vector<std::string>{});
    return ins->second;
  }
  std::vector<std::string> found;
  std::string allList;
  std::string hitList;
  const bool canEnum = (UnityApi::matPassCount || UnityApi::matPassCountIcall) &&
                       (UnityApi::matGetPassName || UnityApi::matGetPassNameIcall);
  if (canEnum) {
    int count = GetMatPassCountSafe(mat);
    if (count > 0 && count <= 64) {
      for (int i = 0; i < count; ++i) {
        std::string pn = GetMatPassNameSafe(mat, i);
        if (!allList.empty()) allList += ',';
        allList += pn;
        std::string low = pn;
        for (char& c : low) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (low.find("outline") != std::string::npos) {
          found.push_back(pn);
          if (!hitList.empty()) hitList += ',';
          hitList += pn;
        }
      }
    }
  } else {
    static const char* const kCandidates[] = {
        "CharacterOutline", "DepthOnlyOutline", "Outline", "CharacterNPROutline",
        "ForwardOutline", "OUTLINE", "OutlinePass", "OutlineForward"
    };
    for (const char* cname : kCandidates) {
      if (FindMatPassSafe(mat, cname) >= 0) {
        found.emplace_back(cname);
        if (!hitList.empty()) hitList += ',';
        hitList += cname;
      }
    }
  }
  Log("[DISABLE-OUTLINE-PASSES] shader=%s enum=%d passes=[%s] outline=[%s]",
      shaderName.c_str(), int(canEnum), allList.c_str(), hitList.c_str());
  auto [ins, _] = outlinePassCache.emplace(shaderName, std::move(found));
  return ins->second;
}

void MaintainDisableOutline(bool modsActive) noexcept {
  const bool wantOff = modsActive && Entry::settings.DisableOutline();
  if (!wantOff && trackedOutlineMats.empty()) {
    lastDisableOutline = false;
    return;
  }
  const bool canSetPass = (UnityApi::matSetPassEnabled != nullptr) || (UnityApi::matSetPassEnabledIcall != nullptr);
  const bool canEnum = (UnityApi::matPassCount || UnityApi::matPassCountIcall) &&
                       (UnityApi::matGetPassName || UnityApi::matGetPassNameIcall);
  if (!canSetPass || (!canEnum && !UnityApi::matFindPass) ||
      !UnityApi::rendererSharedMaterials || !UnityApi::goGetComponentsInChildren ||
      !UnityApi::rendererType.Get()) {
    return;
  }
  if (RuntimeControls::nativeSceneLoading) return;
  try {
    if (!wantOff) {
      size_t restored = 0;
      for (auto& [ptr, entry] : trackedOutlineMats) {
        if (Alive(entry.ref.Get())) {
          RestoreOutlineMat(entry);
          ++restored;
        }
      }
      trackedOutlineMats.clear();
      scannedOutlineRootsCache.clear();
      nextOutlineScanFrame = -1;
      nextOutlinePruneFrame = -1;
      seenOutOwnerRev = seenOutCloneRev = seenOutTimelineRev =
          seenOutStageRev = seenOutControlsRev = seenOutSceneRev = ~uint64_t(0);
      lastDisableOutline = false;
      if (restored) Log("[DISABLE-OUTLINE] restored=%zu", restored);
      return;
    }

    const int curFrame = RuntimeShapes::lastFrame;
    const uint64_t stageRev = RuntimeStage::spawnRevision;
    const uint64_t sceneRev = RuntimeStage::SceneTransitionRevision();
    const bool sceneOrMode = !lastDisableOutline || (seenOutSceneRev != sceneRev);
    const bool revChanged =
        sceneOrMode ||
        seenOutOwnerRev != Models::ownerRevision ||
        seenOutCloneRev != Models::materialCloneRevision ||
        seenOutTimelineRev != timelineRevision ||
        seenOutStageRev != stageRev ||
        seenOutControlsRev != RuntimeControls::revision;
    if (!revChanged) return;
    if (!sceneOrMode && curFrame < nextOutlineScanFrame) return;
    nextOutlineScanFrame = curFrame + 60; // Throttle open-world owner churn to ~1 Hz

    seenOutOwnerRev = Models::ownerRevision;
    seenOutCloneRev = Models::materialCloneRevision;
    seenOutTimelineRev = timelineRevision;
    seenOutStageRev = stageRev;
    seenOutControlsRev = RuntimeControls::revision;
    seenOutSceneRev = sceneRev;
    const bool modeChanged = !lastDisableOutline;
    lastDisableOutline = true;

    static std::unordered_set<void*> scannedRoots;
    static std::unordered_set<void*> seenMats;
    scannedRoots.clear();
    seenMats.clear();
    size_t newlyApplied = 0;
    auto processMat = [&](void* mat) {
      if (!Alive(mat) || !seenMats.insert(mat).second) return;
      auto it = trackedOutlineMats.find(mat);
      if (it != trackedOutlineMats.end() && it->second.ref.Get() == mat && !modeChanged) return;
      try {
        void* sh = UnityApi::matShaderGet ? Call(UnityApi::matShaderGet, mat) : nullptr;
        if (!Alive(sh) || !UnityApi::objectName) return;
        const std::string sn = UnityApi::Name(sh);
        if (sn.rfind("HGRP/CharacterNPR", 0) != 0 || sn.find("VFX") != std::string::npos) return;
        const auto& outlinePasses = DiscoverOutlinePasses(mat, sn);
        if (outlinePasses.empty()) return;
        TrackedOutlineMat entry;
        entry.ref = Ref::Make(mat, true);
        for (const auto& passName : outlinePasses) {
          const bool origEn = GetMatPassEnabledSafe(mat, passName, true);
          if (SetMatPassEnabledSafe(mat, passName, false)) {
            entry.origPasses.emplace_back(passName, origEn);
          }
        }
        if (!entry.origPasses.empty()) {
          trackedOutlineMats.insert_or_assign(mat, std::move(entry));
          ++newlyApplied;
        }
      } catch (...) {}
    };

    auto scanRoot = [&](const Ref& rootRef) {
      void* rootGo = rootRef.Get();
      if (!rootGo || !scannedRoots.insert(rootGo).second) return;
      if (!modeChanged) {
        auto cit = scannedOutlineRootsCache.find(rootGo);
        if (cit != scannedOutlineRootsCache.end() && cit->second.Get() == rootGo) return;
      }
      if (!Alive(rootGo)) return;
      scannedOutlineRootsCache.insert_or_assign(rootGo, Ref::Make(rootGo, true));
      UnityApi::ForEachRenderer(rootGo, [&](void* r) {
        if (!Alive(r)) return;
        Ref matsArr;
        try {
          matsArr = Ref::Make(Call(UnityApi::rendererSharedMaterials, r), false);
        } catch (...) {
          return;
        }
        size_t count = 0;
        if (!matsArr.Get() || !ArrayLength(matsArr.Get(), &count)) return;
        for (size_t i = 0; i < count; ++i) {
          void* m = nullptr;
          if (CopyRaw(reinterpret_cast<const char*>(matsArr.Get()) + 32 + i * sizeof(void*), &m, sizeof(m))) {
            processMat(m);
          }
        }
      });
    };

    for (const auto& [k, ui] : Models::liveUIModels)
      if (ui.loader.Get()) scanRoot(ui.root);
    for (const auto& [k, tlAnim] : timelineActors) {
      void* a = tlAnim.Get();
      if (!Alive(a) || !Models::api.componentGo) continue;
      void* go = Call(Models::api.componentGo, a);
      if (Alive(go)) scanRoot(Ref::Make(go, true));
    }
    for (const auto& [k, perf] : performance)
      if (perf.root.Get()) scanRoot(perf.root);
    {
      struct OutStageCtx { decltype(scanRoot)& fn; } ctx{scanRoot};
      RuntimeStage::ForEachSpawnedSlotClothSource([](void* p, const Ref& root, const Ref&, const std::string&) {
        static_cast<OutStageCtx*>(p)->fn(root);
      }, &ctx);
    }
    for (const auto& [k, part] : Models::liveParts)
      if (part.part.Get()) scanRoot(part.root);
    for (const auto& [k, clone] : Models::liveControlledClones)
      if (clone.root.Get()) scanRoot(clone.root);
    for (const auto& [k, clone] : Models::liveMaterialClones)
      if (clone.root.Get()) scanRoot(clone.root);
    for (const auto& [k, hlp] : Models::liveHelperModels) {
      if (hlp.helper.Get() && hlp.root.Get() &&
          RuntimeCharacterSurface::IsAllowedCharacterOrNpcHelper(hlp.helper.Get())) {
        scanRoot(hlp.root);
      }
    }

    if (sceneOrMode || curFrame >= nextOutlinePruneFrame) {
      nextOutlinePruneFrame = curFrame + 300;
      for (auto it = scannedOutlineRootsCache.begin(); it != scannedOutlineRootsCache.end();) {
        void* go = it->second.Get();
        if (!Alive(go) || !scannedRoots.count(go)) it = scannedOutlineRootsCache.erase(it);
        else ++it;
      }
      for (auto it = trackedOutlineMats.begin(); it != trackedOutlineMats.end();) {
        if (!Alive(it->second.ref.Get())) it = trackedOutlineMats.erase(it);
        else ++it;
      }
    }
    if (modeChanged || newlyApplied > 0) {
      Log("[DISABLE-OUTLINE] tracked=%zu newlyApplied=%zu", trackedOutlineMats.size(), newlyApplied);
    }
  } catch (...) {}
}

void Frame() noexcept {
  const bool modsActiveNow=active.load(std::memory_order_relaxed)&&
      !RuntimeControls::panel.modsHidden&&!RuntimeControls::panel.stopping;
  if(RuntimeShapes::enabled&&RuntimeShapes::Main()){
    static int lastOutlineFrame=-1;
    const auto outFrame=RuntimeShapes::lastFrame;
    if(lastOutlineFrame!=outFrame){
      lastOutlineFrame=outFrame;
      MaintainDisableOutline(modsActiveNow);
    }
  }
  const bool hasAuthoredModPhys=PhysicsRuntime::hasModPhysicsGroups.load(std::memory_order_acquire);
  if(!api.gameObject||(bindings.empty()&&RuntimeControls::globalCloths.empty()&&
     !hasAuthoredModPhys&&trackedAuthoredCloths.empty()))return;
  try {
    if(!RuntimeShapes::enabled||!RuntimeShapes::Main())return;
    static int lastFrame=-1;
    static bool lastEnabled=false;
    const auto frame=RuntimeShapes::lastFrame;
    if(lastFrame==frame)return;
    lastFrame=frame;
    const bool enabled=active.load(std::memory_order_relaxed)&&
        !RuntimeControls::panel.modsHidden&&!RuntimeControls::panel.stopping;
    MaintainAuthoredPhysics(enabled);
    if(bindings.empty()&&RuntimeControls::globalCloths.empty())return;
    bool refresh=enabled!=lastEnabled;
    lastEnabled=enabled;
    if(controls!=RuntimeControls::revision){
      controls=RuntimeControls::revision;
      roots.clear();
      matchedBones.clear();
      for(auto& [key,binding]:bindings){
        binding.activeProfile=nullptr;
        binding.failed=false;
        binding.failCount=0;
        binding.retryAfterFrame=-1;
      }
      owners=values=~uint64_t(0);
      IndexPaths();
      refresh=true;
    }
    static bool lastStageActive=false,lastCustomAnimActive=false,lastStoryActive=false;
    const bool stageActive=RuntimeStage::HasAnyActiveStage();
    const bool customAnimActive=stageActive||RuntimeGameBones::HasAnyCustomAnimated();
    const bool storyActive=RuntimeControls::ProtectNativeAnimation();
    const bool runtimeFlagsChanged=(stageActive!=lastStageActive||customAnimActive!=lastCustomAnimActive||storyActive!=lastStoryActive);
    lastStageActive=stageActive;
    lastCustomAnimActive=customAnimActive;
    lastStoryActive=storyActive;
    if(values!=RuntimeControls::globalClothRevision||runtimeFlagsChanged){
      values=RuntimeControls::globalClothRevision;
      RefreshProfiles(stageActive,customAnimActive,storyActive);
      refresh=true;
    }
    static uint64_t seenSceneRev=~uint64_t(0);
    const uint64_t curSceneRev=RuntimeStage::SceneTransitionRevision();
    const bool sceneChanged=(seenSceneRev!=curSceneRev);
    seenSceneRev=curSceneRev;
    // host is parented directly under the Animator GameObject, so Unity propagates
    // hierarchy activation synchronously on frame 0 without manual SetActive polling.
    if(sceneChanged&&(!bindings.empty()||!roots.empty()||!performance.empty())){
      for(auto it=roots.begin();it!=roots.end();)
        if(!Alive(it->second.source.root.Get()))it=roots.erase(it);else ++it;
      for(auto it=performance.begin();it!=performance.end();)
        if(!it->second.owner.Get()||!Alive(it->second.root.Get()))it=performance.erase(it);else ++it;
      for(const auto& [k,b]:bindings){
        if(!Alive(b.animator.Get())||!Alive(b.root.Get())||
           (b.host.handle&&!Alive(b.host.Get()))){
          refresh=true;
          break;
        }
      }
    }
    const bool sceneLoading=RuntimeControls::nativeSceneLoading;
    if(sceneLoading&&bindings.empty())return;
    const uint64_t curNpcOverlayRev=RuntimeStage::NpcOverlayRevision();
    const bool overlayChanged=seenNpcOverlayRevision!=curNpcOverlayRev;
    const bool lifecycleChanged=owners!=Models::ownerRevision||clones!=Models::materialCloneRevision||
                                seenTimelineRevision!=timelineRevision||
                                seenStageSpawnRevision!=RuntimeStage::spawnRevision||overlayChanged||sceneChanged;
    const bool companionChanged=companionVisibility!=RuntimeShapes::companionVisibilityRevision;
    if(!sceneLoading&&((enabled&&activeProfiles)||!bindings.empty())&&
       (lifecycleChanged||companionChanged||(enabled&&pendingOwners&&frame%8==0))){
      Reconcile(lifecycleChanged,overlayChanged);
      owners=Models::ownerRevision;
      clones=Models::materialCloneRevision;
      seenTimelineRevision=timelineRevision;
      seenStageSpawnRevision=RuntimeStage::spawnRevision;
      seenNpcOverlayRevision=curNpcOverlayRev;
      companionVisibility=RuntimeShapes::companionVisibilityRevision;
      refresh=true;
    }
    if(refresh)SyncTeamsFromMatched(enabled);
    bool urgentPending=false;
    if(!refresh&&pending){
      for(const auto& [k,b]:bindings){
        if(b.destroying||(!b.ready&&!b.failed)){urgentPending=true;break;}
      }
    }
    if(!refresh&&!urgentPending&&(!pending||frame%8!=0)){
      if(enabled&&frame%15==0){
        for(auto& [k,b]:bindings){
          if(b.ready&&!b.destroying&&!b.downstreamCloths.empty()){
            SyncDownstreamFixedRoots(b);
          }
        }
      }
      return;
    }
    pending=false;
    previewRotationBones.clear();
    magicaGuardedBones.clear();
    int buildsRemaining=sceneLoading?0:4;
    bool erasedAny=false;
    // Two-pass ordering (fixes P1-13 on F10 rule/package rename):
    // Pass 1 retires disabled/orphaned bindings first and records bones still owned by destroying hosts.
    // Pass 2 updates active bindings, deferring fresh builds whose bones overlap a retiring host until next frame.
    std::unordered_set<void*> retiringBones;
    for(auto it=bindings.begin();it!=bindings.end();){
      auto& [key,binding]=*it;
      const Profile* profile=enabled?binding.activeProfile:nullptr;
      if(profile&&(!Alive(binding.animator.Get())||!Alive(binding.object.Get())||binding.targets.empty()))
        profile=nullptr;
      if(profile){
        if(binding.destroying){
          for(void* b:binding.retiringBoneKeys)retiringBones.insert(b);
        }
        ++it;
        continue;
      }
      try {
        pending|=Update(binding,nullptr,buildsRemaining);
      }catch(const std::exception& error){
        binding.failed=true;
        ++binding.failCount;
        binding.retryAfterFrame=frame+60;
        pending=true;
        Log("[GLOBAL-CLOTH-GAP] animator=%p attempt=%u reason=%s",binding.animator.Get(),binding.failCount,error.what());
      }
      if(!binding.destroying&&!Alive(binding.host.Get())){
        Reset(binding);
        it=bindings.erase(it);
        erasedAny=true;
      }else{
        for(void* b:binding.boneKeys)retiringBones.insert(b);
        for(void* b:binding.retiringBoneKeys)retiringBones.insert(b);
        ++it;
      }
    }
    for(auto& [key,binding]:bindings){
      const Profile* profile=enabled?binding.activeProfile:nullptr;
      if(!profile||!Alive(binding.animator.Get())||!Alive(binding.object.Get())||binding.targets.empty())
        continue;
      if(!binding.ready&&!binding.host.handle&&!retiringBones.empty()){
        bool overlapsRetiring=false;
        for(void* b:binding.boneKeys){
          if(retiringBones.count(b)){overlapsRetiring=true;break;}
        }
        if(overlapsRetiring){pending=true;continue;}
      }
      try {
        pending|=Update(binding,profile,buildsRemaining);
      }catch(const std::exception& error){
        binding.failed=true;
        ++binding.failCount;
        binding.retryAfterFrame=frame+60;
        pending=true;
        Log("[GLOBAL-CLOTH-GAP] animator=%p attempt=%u reason=%s",binding.animator.Get(),binding.failCount,error.what());
      }
      if(CorrectsPreviewRotation(binding)){
        if(binding.preview){
          for(void* b:binding.boneKeys){
            if(!binding.multiLinkBones.count(b))previewRotationBones.push_back({b,&binding,true});
          }
        }
        if(binding.hasMagicaDownstream){
          for(void* b:binding.boneKeys)magicaGuardedBones.push_back({b,&binding,false});
        }
      }
    }
    if(erasedAny)RebuildBoneIndex();
  }catch(const std::exception& error){Log("[GLOBAL-CLOTH-GAP] update=%s",error.what());}
}
void PruneDeadState() noexcept {
  if(!RuntimeShapes::enabled||!RuntimeShapes::Main()||
     (roots.empty()&&performance.empty()&&bindings.empty()&&trackedAuthoredCloths.empty()))return;
  try{
    for(auto it=trackedAuthoredCloths.begin();it!=trackedAuthoredCloths.end();)
      if(!Alive(it->second.component.Get()))it=trackedAuthoredCloths.erase(it);else ++it;
    for(auto it=roots.begin();it!=roots.end();)
      if(!Alive(it->second.source.root.Get()))it=roots.erase(it);else ++it;
    for(auto it=performance.begin();it!=performance.end();)
      if(!it->second.owner.Get()||!Alive(it->second.root.Get()))it=performance.erase(it);else ++it;
    for(const auto& [k,b]:bindings){
      if(!Alive(b.animator.Get())||!Alive(b.root.Get())||
         (b.host.handle&&!Alive(b.host.Get()))){
        pending=true;
        break;
      }
    }
  }catch(...){}
}
bool IsDrivenBone(void* bone) noexcept {
  if(!bone)return false;
  auto it=boneToBinding.find(bone);
  if(it==boneToBinding.end()||!it->second)return false;
  const auto& b=*it->second;
  return b.ready&&!b.destroying&&!b.failed&&b.blend>0.f;
}
void TelemetryCounts(size_t& outRoots, size_t& outBindings) noexcept {
  outRoots = roots.size();
  outBindings = bindings.size();
}

void RunMagicaWithPreviewGuard(void* manager,void* info,void (*update)(void*,void*)) noexcept {
  if(!RuntimeGameBones::OnMainThread()||magicaGuardedBones.empty()||
     !active.load(std::memory_order_relaxed)||
     RuntimeControls::panel.modsHidden||RuntimeControls::panel.stopping){
    update(manager,info);
    return;
  }
  struct Saved {
    void* bone;
    EiemAuthorBoneAnimation::TransformSample pose;
  };
  static thread_local std::vector<Saved> saved;
  saved.clear();
  // Ensure BeyondDynamicBone's async job has finished writing solved poses lazily only when
  // at least one guarded host is actually active on this frame.
  bool completedMasterJob=false;
  try {
    for(const auto& entry:magicaGuardedBones){
      void* bone=entry.bone;
      Binding* bindingPtr=entry.binding;
      if(!bindingPtr||!bindingPtr->hasMagicaDownstream||!CorrectsPreviewRotation(*bindingPtr))continue;
      const auto host=bindingPtr->host.Get();
      if(!Alive(bone)||!Alive(host)||!RuntimeShapes::ActiveInHierarchy(host))continue;
      if(!completedMasterJob){
        CompleteMasterJob();
        completedMasterJob=true;
      }
      saved.push_back({bone,RuntimeGameBones::ReadPose(bone)});
    }
  }catch(...){ saved.clear(); }
  update(manager,info);
  if(saved.empty())return;
  try {
    if(manager&&GameAnimationCloth::magicaApi.compute&&GameAnimationCloth::magicaApi.complete){
      if(auto comp=Call(GameAnimationCloth::magicaApi.compute,manager))
        Call(GameAnimationCloth::magicaApi.complete,comp);
    }
    RuntimeBones::BindMethods();
    for(const auto& entry:saved){
      if(!Alive(entry.bone))continue;
      const auto cur=RuntimeGameBones::ReadPose(entry.bone);
      const EiemAuthorBoneAnimation::Rotation curRot{cur[3],cur[4],cur[5],cur[6]};
      const EiemAuthorBoneAnimation::Rotation expRot{entry.pose[3],entry.pose[4],entry.pose[5],entry.pose[6]};
      const bool posDiff=std::fabs(cur[0]-entry.pose[0])>1e-5f||
                         std::fabs(cur[1]-entry.pose[1])>1e-5f||
                         std::fabs(cur[2]-entry.pose[2])>1e-5f;
      if(posDiff||!RuntimeBones::SameRotation(curRot,expRot)){
        RuntimeBones::WriteLocalPosRot(entry.bone,entry.pose);
      }
    }
  }catch(...){}
}
} // namespace RuntimeGlobalCloth
} // namespace Entry
