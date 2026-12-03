#include "../../src/eiem_resource_entry.cpp"
#include <iostream>
namespace Test {
using namespace Entry;
unsigned captures=0,releases=0,resets=0,ticks=0,frameTicks=0,inits=0,getters=0;
unsigned shapeCounts=0,filterSets=0,matrixRequests=0;
int shapeResult=2,matrixSize=0;
bool matrixResult=false;
void *lastSelf=nullptr,*lastRoot=nullptr,*lastInfo=nullptr;
void *captureSelf=nullptr,*captureInfo=nullptr;
int lastMask=0;
bool observeScope=false;
std::function<void()> captureWork;
unsigned char mainThread=1;
struct ArrayHeader {void *klass=nullptr,*monitor=nullptr,*bounds=nullptr;uint64_t count=2;};
template<class T> struct PaletteArray {ArrayHeader header;T values[2]{};};
PaletteArray<void*> boneArray;
PaletteArray<void*> companionBoneArray;
PaletteArray<Matrix4x4> poseArray;
std::map<void*,Matrix4x4> worlds;
Matrix4x4 rendererInverse{},transformInverse{},captureInverse{};
void* skinningRoot=(void*)0xB0;
std::map<uint32_t,void*> handles;
uint32_t nextHandle=0;
int frame=7;float elapsed=.25f,weight=0;unsigned weightWrites=0;
void* controlledMesh=nullptr;
struct MeshFacts {int vertices=0,shapes=0;std::vector<unsigned char> name;std::vector<std::vector<unsigned char>> channels;};
std::map<void*,MeshFacts> meshes;
std::map<void*,void*> renderMeshes;
std::map<void*,unsigned char> renderEnabled;
unsigned enabledWrites=0,meshReads=0,enabledReads=0,modelReads=0;
unsigned char enabledReadResult=0;
unsigned cachedAliveReads=0;
struct ClothFixture {
  enum Method { Construct=0x490, SetActive, SetParent, AddComponent, Configure, AddLink,
    SetData, GetData, DisableAutoBuild, InitProperties, Build, Process, Running, Team,
    Destroy, Apply, ChildCount, GetChild, SetParameterChange, AnimatorActive,
    TeamManager, TryGetTeamAnimator, GetComponent, InstanceId, ModelRoot, ModelEntity,
    EntityReleased, AnimationComponent, AnimationValid, AnimationAnimator, PerformAnimator,
    PosePosition=0x480, PoseRotation, PoseScale, SetPoseRotation };
  enum Field { Roots=0x4B0, Excluded, DampingData, ClothType, Connection, Mode, RootRotation,
    Gravity, CurveValue, UsesCurve, PoseRatio, Simulate, Blend, ComponentSimulate, ComponentBlend,
    TeamAnimators, RestorationData, RestorationEnabled, StiffnessData,
    AngleLimitData, AngleLimitEnabled, LimitAngleData, AngleLimitStiffness,
    InertiaData, WorldInertia, LocalInertia, WorldInertiaSmoothing, PreviewAnimator,
    MotionLimitData, MotionLimitEnabled, MaxDistanceData };
  void *host=nullptr,*component=nullptr,*data=(void*)0x4C2,*team=(void*)0x4C3;
  unsigned builds=0,destroys=0,updates=0,parameterChanges=0;
  unsigned clothTicks=0,rotationWrites=0;
  EiemAuthorBoneAnimation::TransformSample bonePose{};
  bool nativeActive=false,destroyed=false,disabledAutoBuild=false,configured=false,started=false;
  bool animatorActive=true;
  int teamId=12;
  void* teamAnimator=(void*)0x444;
  unsigned teamReads=0,previewReads=0,worldReads=0,performReads=0;
  bool restorationEnabled=false;
  bool angleLimitEnabled=false,angleUsesCurve=true;
  bool motionLimitEnabled=false,distanceUsesCurve=true;
  float blend=0,damping=0,stiffness=0;
  float angleLimit=0,angleLimitStiffness=0;
  float maxDistance=.3f;
  float worldInertia=1,localInertia=1,worldInertiaSmoothing=.4f;
  float animatedWorldInertia=1,animatedLocalInertia=1,animatedDamping=0;
  std::vector<void*> anchors,excluded;
} clothFixture;
constexpr auto motionPath="ReorganizedRig/Spine/Accessory";
std::string motionLookup;
std::map<void*,void*> motionParents;
std::map<void*,std::vector<unsigned char>> motionNames;
struct RendererArray {ArrayHeader header;void* values[128]{};} modelRenderers[2];
RendererArray motionSkins,motionCloth;
unsigned controllerModel=0,helperCompletions=0,helperListReads=0;
bool helperHasList=true;
void MotionNode(void* node,void* parent,const std::wstring& name){
  motionParents[node]=parent;
  auto& managed=motionNames[node];
  int length=int(name.size());
  managed.resize(20+name.size()*sizeof(wchar_t));
  std::memcpy(managed.data()+16,&length,4);
  std::memcpy(managed.data()+20,name.data(),name.size()*sizeof(wchar_t));
}
void HelperInit(void* self,void* info) {
  Require(self==(void*)0x321 && info==(void*)0x326,"helper completion changed original arguments");
  ++helperCompletions;
}
bool EnabledGetter(void* renderer){return renderEnabled.at(renderer)!=0;}
void Enabled(void* renderer,bool value) {renderEnabled[renderer]=value;++enabledWrites;}
void MakeMesh(void* mesh,const RuntimeShapes::Spec& spec) {
  MeshFacts facts;facts.vertices=int(spec.vertices);facts.shapes=int(spec.channels.size());
  facts.name.resize(20+spec.marker.size()*2);int length=int(spec.marker.size());
  std::memcpy(facts.name.data()+16,&length,4);
  for(size_t i=0;i<spec.marker.size();++i) {wchar_t c=spec.marker[i];std::memcpy(facts.name.data()+20+i*2,&c,2);}
  for(const auto& channel:spec.channels){std::vector<unsigned char> text(20+channel.size()*2);int count=int(channel.size());std::memcpy(text.data()+16,&count,4);for(size_t i=0;i<channel.size();++i){wchar_t c=channel[i];std::memcpy(text.data()+20+i*2,&c,2);}facts.channels.push_back(std::move(text));}
  meshes[mesh]=std::move(facts);
}
void* Invoke(void* method,void* self,void** args,void** exception) {
  *exception=nullptr;
  if(method==(void*)1&&args&&RuntimeShapes::cached.count(args[0]))++cachedAliveReads;
  if (method==(void*)0x210) return self==(void*)0x45B?&companionBoneArray:&boneArray;
  if (method==(void*)0x211) return &poseArray;
  if (method==(void*)0x212) return (void*)0xA0;
  if (method==(void*)0x213) return (void*)0xA0;
  if (method==(void*)0x214) {Require(worlds.count(self)!=0,"fixture missing Transform matrix");return &worlds.at(self);}
  if (method==(void*)0x215) return self==(void*)0xB0?&captureInverse:
    self==(void*)0xA0?&transformInverse:&rendererInverse;
  if (method==(void*)0x216) return skinningRoot;
  if (method==(void*)0x301) return &frame;
  if (method==(void*)0x302) return &elapsed;
  if (method==(void*)0x303) {++meshReads;return renderMeshes.count(self)?renderMeshes.at(self):controlledMesh;}
  if (method==(void*)0x306) return meshes.at(self).name.data();
  if (method==(void*)0x307) return &meshes.at(self).vertices;
  if (method==(void*)0x308) {++enabledReads;enabledReadResult=RuntimeShapes::originalEnabledGetter?RuntimeShapes::GetEnabled(self):renderEnabled.at(self);return &enabledReadResult;}
  if (method==(void*)0x309) return &meshes.at(self).shapes;
  if (method==(void*)0x318) return meshes.at(self).channels.at(*(int*)args[0]).data();
  if(method==(void*)1&&args&&args[0]==clothFixture.host&&clothFixture.destroyed){
    static unsigned char dead=0;
    return &dead;
  }
  if(uintptr_t(method)>=ClothFixture::PosePosition&&uintptr_t(method)<=ClothFixture::PerformAnimator){
    auto& fixture=clothFixture;
    switch(uintptr_t(method)){
    case ClothFixture::Construct:
      Require(self==fixture.host&&!fixture.nativeActive,"cloth host construction mismatch");
      return nullptr;
    case ClothFixture::SetActive:
      fixture.nativeActive=*static_cast<unsigned char*>(args[0])!=0;
      Require(!fixture.nativeActive||(fixture.configured&&fixture.disabledAutoBuild),
              "cloth host activated before native config");
      return nullptr;
    case ClothFixture::SetParent:
      Require(!fixture.nativeActive&&args[0]==(void*)0x443,"cloth host is not below its Animator");
      return nullptr;
    case ClothFixture::AddComponent:
      Require(!fixture.nativeActive&&args[0]==(void*)0x447,"cloth AddComponent ran on an active host or wrong type");
      fixture.component=reinterpret_cast<void*>(uintptr_t(0x4E1)+fixture.destroys);
      return fixture.component;
    case ClothFixture::Configure:
      fixture.anchors.clear();fixture.excluded.clear();
      fixture.angleLimitEnabled=false;
      fixture.angleUsesCurve=true;
      fixture.motionLimitEnabled=false;
      fixture.distanceUsesCurve=true;
      fixture.maxDistance=.3f;
      fixture.worldInertia=fixture.localInertia=1;
      fixture.worldInertiaSmoothing=.4f;
      Require(self==fixture.data,"native cloth configuration constructor mismatch");
      return nullptr;
    case ClothFixture::AddLink:
      (self==(void*)0x4C4?fixture.anchors:fixture.excluded).push_back(args[0]);
      return nullptr;
    case ClothFixture::DisableAutoBuild:
      fixture.disabledAutoBuild=true;
      return nullptr;
    case ClothFixture::SetData:
      Require(args[0]==fixture.data&&!fixture.nativeActive&&fixture.disabledAutoBuild,
              "native data was assigned after host activation");
      fixture.configured=true;
      return nullptr;
    case ClothFixture::GetData:
      return fixture.configured?fixture.data:nullptr;
    case ClothFixture::InitProperties:
      Require(fixture.configured,"native weights initialized before configuration");
      fixture.animatedWorldInertia=fixture.worldInertia;
      fixture.animatedLocalInertia=fixture.localInertia;
      fixture.animatedDamping=fixture.damping;
      return nullptr;
    case ClothFixture::Build:
      Require(fixture.nativeActive&&fixture.anchors==std::vector<void*>{(void*)0x441}&&
              fixture.excluded==std::vector<void*>{(void*)0x453,(void*)0x454}&&
              fixture.restorationEnabled,"native solve got unrelated bone branches or missing restoration");
      ++fixture.builds;
      return &mainThread;
    case ClothFixture::Process: return fixture.team;
    case ClothFixture::Running: {
      static unsigned char running;running=fixture.started;
      return &running;
    }
    case ClothFixture::Team: {
      return &fixture.teamId;
    }
    case ClothFixture::Destroy:
      Require(!fixture.nativeActive&&args[0]==fixture.host,"native host destroyed before being deactivated");
      ++fixture.destroys;
      return nullptr;
    case ClothFixture::Apply:
      ++fixture.updates;
      return nullptr;
    case ClothFixture::SetParameterChange:
      Require(self==fixture.component&&fixture.started&&fixture.nativeActive,
              "cloth settings were committed outside the active native team");
      ++fixture.parameterChanges;
      return nullptr;
    case ClothFixture::ChildCount: {
      static int count;count=self==(void*)0x441?2:self==(void*)0x440?1:0;
      return &count;
    }
    case ClothFixture::GetChild:
      return self==(void*)0x441?(*static_cast<int*>(args[0])==0?(void*)0x440:(void*)0x453):(void*)0x454;
    case ClothFixture::AnimatorActive: {
      static unsigned char active;active=fixture.animatorActive;
      return &active;
    }
    case ClothFixture::TeamManager: return (void*)0x4C0;
    case ClothFixture::TryGetTeamAnimator: {
      Require(self==(void*)0x4C1&&*static_cast<int*>(args[0])==fixture.teamId,
              "native lookup did not use the assigned team ID");
      ++fixture.teamReads;
      *static_cast<void**>(args[1])=fixture.teamAnimator;
      static unsigned char found;found=fixture.teamAnimator!=nullptr;
      return &found;
    }
    case ClothFixture::GetComponent:
      Require(self==(void*)0x442,"Animator lookup left its game instance");
      return args[0]==(void*)0x455?(void*)0x456:(void*)0x444;
    case ClothFixture::InstanceId: {
      static int id;id=int(uintptr_t(self));return &id;
    }
    case ClothFixture::ModelRoot:
      Require(self==(void*)0x457,"world lookup ignored the recorded model owner");
      return (void*)0x442;
    case ClothFixture::ModelEntity: return (void*)0x458;
    case ClothFixture::EntityReleased: {
      static unsigned char released=0;return &released;
    }
    case ClothFixture::AnimationComponent: return (void*)0x459;
    case ClothFixture::AnimationValid: return &mainThread;
    case ClothFixture::AnimationAnimator: ++fixture.worldReads;return (void*)0x444;
    case ClothFixture::PerformAnimator:
      Require(self==(void*)0x45A,"performance lookup ignored the recorded object");
      ++fixture.performReads;
      return (void*)0x444;
    case ClothFixture::PosePosition: return fixture.bonePose.data();
    case ClothFixture::PoseRotation: return fixture.bonePose.data()+3;
    case ClothFixture::PoseScale: return fixture.bonePose.data()+7;
    case ClothFixture::SetPoseRotation:
      Require(self==(void*)0x440,"preview cloth wrote to the wrong Transform");
      std::copy_n(static_cast<float*>(args[0]),4,fixture.bonePose.begin()+3);
      ++fixture.rotationWrites;
      return nullptr;
    }
  }
  if (method==(void*)0x413) return motionLookup==motionPath?(void*)0x440:nullptr;
  if (method==(void*)0x414) return (void*)0x443;
  if (method==(void*)0x415) return motionParents.count(self)?motionParents.at(self):
    self==(void*)0x440?(void*)0x441:(void*)0x443;
  if (method==(void*)0x416) Require(false,"global cloth guessed an Animator by walking bone ancestors");
  if (method==(void*)0x417) return (void*)0x442;
  if (method==(void*)0x418) return args[0]==(void*)0x445?&motionSkins:&motionCloth;
  if (method==(void*)0x419) return motionNames.at(self).data();
  if (method==(void*)0x41A) {
    static unsigned char descendant;
    auto node=self;
    while(motionParents.count(node)&&(node=motionParents.at(node))&&node!=args[0]){}
    descendant=node==args[0];
    return &descendant;
  }
  if (method==(void*)0x310) {++modelReads;Require((self==(void*)0x312||self==(void*)0x313)&&args&&args[0]==(void*)0x311&&*(unsigned char*)args[1]==1,"controls queried outside the completed model or omitted inactive children");return &modelRenderers[self==(void*)0x313?1:0];}
  if (method==(void*)0x304) return &weight;
  if (method==(void*)0x305) {weight=*(float*)args[1];++weightWrites;return nullptr;}
  return method==(void*)2?lastRoot:&mainThread;
}
void* Class(void* object) {return object==&boneArray?(void*)0x201:(void*)0x202;}
void* Element(void* klass) {return klass==(void*)0x201?(void*)0x203:(void*)0x204;}
int32_t ValueSize(void* klass,uint32_t* alignment) {
  *alignment=4;return klass==(void*)0x204?64:72; // Transform references are NOT value-sized 8 bytes.
}
uint32_t NewHandle(void* object,bool) {handles[++nextHandle]=object;return nextHandle;}
void* HandleTarget(uint32_t handle) {Require(handles.count(handle)!=0,"fixture queried an expired managed handle");return handles.at(handle);}
void FreeHandle(uint32_t handle) {handles.erase(handle);}
void* Unbox(void* object) { return object; }
void* Capture(void* self,void* root,int mask,void* info) {
  ++captures;lastSelf=self;lastRoot=root;lastMask=mask;lastInfo=info;
  captureSelf=self;captureInfo=info;
  if(captureWork)captureWork();
  if(observeScope) {
    Require(RuntimeShapes::scope!=nullptr,"capture TLS scope absent");
    RuntimeShapes::Finished(self,false);
    Require(!RuntimeShapes::scope->ready.at(self),"false native readiness forced true");
    RuntimeShapes::Finished(self,true);
    Require(RuntimeShapes::scope->ready.at(self),"true native readiness lost");
  }
  return (void*)0x1040;
}
void Release(void* self,void* entity,void* info) { ++releases;lastSelf=self;lastRoot=entity;lastInfo=info; }
void Reset(void* self,void* info) { ++resets;lastSelf=self;lastInfo=info; }
void Tick(void* self,void* info) { ++ticks;lastSelf=self;lastInfo=info; }
void FrameTick(void* self,void* info) { ++frameTicks;lastSelf=self;lastInfo=info; }
UINT downKey=0,downModifiers=0;
bool KeyDown(const EiemKeyChord& key) {return key.vk==downKey && (downModifiers&key.modifiers)==key.modifiers;}
void Init(void* self,void* roots,void*,void*,bool,void* info) { ++inits;lastSelf=self;lastRoot=roots;lastInfo=info; }
void* Getter(void* self) { ++getters;lastSelf=self;return renderMeshes.count(self)?renderMeshes.at(self):controlledMesh?controlledMesh:(void*)0xCC00; }
int ShapeCount(void* self) { ++shapeCounts;lastSelf=self;return shapeResult; }
void FilterSetter(void* self,void* mesh) { ++filterSets;lastSelf=self;lastRoot=mesh; }
bool Matrices(void* self,void* pointer,int size) {
  ++matrixRequests;lastSelf=self;lastRoot=pointer;matrixSize=size;return matrixResult;
}
#if defined(EIEM_DIAGNOSTICS)
unsigned gpuTriggers=0,gpuFiles=0;
void RENDERDOC_CC TriggerGpu() { ++gpuTriggers; }
uint32_t RENDERDOC_CC GpuCount() { return gpuFiles; }
uint32_t RENDERDOC_CC GpuActive() { return 0; }
void RENDERDOC_CC GpuPrefix(const char*) {}
uint32_t RENDERDOC_CC GpuSaved(uint32_t index,char* path,uint32_t* length,uint64_t* timestamp) {
  if (index!=0 || !gpuFiles) return 0;
  const char file[]="missing-fixture-frame.rdc";
  if (path) std::memcpy(path,file,sizeof(file));
  if (length) *length=sizeof(file);
  if (timestamp) *timestamp=1234;
  return 1;
}
#endif

void TimelineClothRegression(const char* worldPath) {
  using namespace RuntimeGlobalCloth;
  namespace Story=RuntimeStory;
  namespace Models=FullResourceReload;
  enum : uintptr_t {
    World=0x700,CutsceneField,DialogTimelineField,DialogField,Manager,GetHandle,Handle,Stopped,
    Ready,GetDirector,GetRoot,Director,RootMarker,RootObject,DirectorType,GetAsset,Asset,
    TrackCount,TrackAt,TrackBinding,TrackA,TrackB,PropTrack,ActorB,AnimatorB,RigB,BoneB,SpineB,SkinB,
    NestedDirector,NestedAsset
  };
  static PaletteArray<void*> directors,skinsB,paletteB;
  static unsigned char ready=0,stopped=0;
  static bool boundB=true;
  static unsigned reads=0;
  directors.header.count=2;
  directors.values[0]=(void*)Director;
  directors.values[1]=(void*)NestedDirector;
  skinsB.header.count=paletteB.header.count=1;
  skinsB.values[0]=(void*)SkinB;
  paletteB.values[0]=(void*)BoneB;
  motionSkins.values[1]=(void*)SkinB;
  boneArray.header.count=1;
  MotionNode((void*)RigB,(void*)0x443,L"NestedRig");
  MotionNode((void*)SpineB,(void*)RigB,L"Spine");
  MotionNode((void*)BoneB,(void*)SpineB,L"Accessory");

  roots.clear();
  bindings.clear();
  Models::liveControlledClones.clear();
  ++Models::ownerRevision;
  clothFixture.animatorActive=false;
  Story::api.cutscene={(void*)CutsceneField,false};
  Story::api.dialogTimeline={(void*)DialogTimelineField,false};
  Story::api.dialog={(void*)DialogField,false};
  Story::api.mainHandle=Story::api.dialogHandle=(void*)GetHandle;
  Story::timelineClothApi={(void*)Ready,(void*)Stopped,(void*)GetDirector,(void*)GetRoot,(void*)GetAsset,
                          (void*)TrackCount,(void*)TrackAt,(void*)TrackBinding,Ref::Make((void*)DirectorType,false)};
  Story::originalAnimationTrackBinding=[](void* self,void* descriptor,void* id,void* track,void* director,void* info){
    Require(self==(void*)Manager&&!descriptor&&!id&&track==(void*)TrackB&&director==(void*)NestedDirector&&!info,
            "the animation track binding hook changed native arguments");
  };
  il2cpp_field_get_value=[](void* self,void* field,void* out){
    if(field==(void*)Stopped){Require(self==(void*)Handle,"read stop outside the Timeline");*static_cast<unsigned char*>(out)=stopped;return;}
    Require(self==(void*)World,"read the Timeline manager outside the world");
    *static_cast<void**>(out)=field==(void*)CutsceneField?(void*)Manager:nullptr;
  };
  il2cpp_object_get_class=[](void* object)->void*{return object;};
  il2cpp_class_get_parent=[](void*)->void*{return nullptr;};
  il2cpp_class_get_namespace=[](void* klass){return klass==(void*)RootMarker?"UnityEngine":"UnityEngine.Timeline";};
  il2cpp_class_get_name=[](void* klass){
    if(klass==(void*)RootMarker)return "Component";
    if(klass==(void*)Asset||klass==(void*)NestedAsset)return "TimelineAsset";
    return klass==(void*)PropTrack?"ActivationTrack":"AnimationTrack";
  };
  il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void* {
    if(method==(void*)GetHandle)return (void*)Handle;
    if(method==(void*)Ready)return &ready;
    if(method==(void*)GetDirector)return (void*)Director;
    if(method==(void*)GetRoot)return (void*)RootMarker;
    if(method==(void*)GetAsset){++reads;return self==(void*)NestedDirector?(void*)NestedAsset:(void*)Asset;}
    if(method==(void*)TrackCount){static int mainCount=3,nestedCount=1;return self==(void*)NestedAsset?&nestedCount:&mainCount;}
    if(method==(void*)TrackAt){
      void* tracks[]={(void*)TrackA,(void*)PropTrack,(void*)TrackA};
      return self==(void*)NestedAsset?(void*)TrackB:tracks[*static_cast<int*>(args[0])];
    }
    if(method==(void*)TrackBinding){
      const auto director=self==(void*)TrackB?NestedDirector:Director;
      Require(args[0]==(void*)director&&self!=(void*)PropTrack,"queried a non-animation track or wrong Director");
      return self==(void*)TrackA?(void*)0x444:boundB?(void*)AnimatorB:nullptr;
    }
    if(method==(void*)0x417){
      if(self==(void*)RootMarker)return (void*)RootObject;
      if(self==(void*)AnimatorB)return (void*)ActorB;
    }
    if(method==(void*)0x418){
      if(args[0]==(void*)DirectorType){Require(self==(void*)RootObject,"scanned directors outside the current Timeline");return &directors;}
      if(self==(void*)ActorB&&args[0]==(void*)0x445)return &skinsB;
    }
    if(method==(void*)0x414&&(self==(void*)ActorB||self==(void*)AnimatorB))return (void*)RigB;
    if(method==(void*)0x210&&self==(void*)SkinB)return &paletteB;
    if(method==(void*)0x416){
      Require((self==(void*)0x443||self==(void*)RigB)&&args[0]==(void*)0x446,"Timeline inferred Animator outside its skin hierarchy");
      return self==(void*)RigB?(void*)AnimatorB:(void*)0x444;
    }
    if(method==(void*)0x412)return self==(void*)SkinB?(void*)RigB:(void*)0x443;
    return Invoke(method,self,args,exception);
  };
  RuntimeShapes::api.rootBone=(void*)0x412;
  const auto frame=[] {Story::RefreshTimelineCloth((void*)World);RuntimeShapes::lastFrame+=8;Frame();};
  frame();
  Require(timelineActors.empty()&&reads==0,"Timeline cloth read animation bindings before native bind completion");
  ready=1;
  frame();
  Require(timelineActors.size()==2&&reads==2&&roots.size()==2&&bindings.size()==2&&
          bindings.at((void*)0x440).target.animator.Get()==(void*)0x444&&
          bindings.at((void*)BoneB).target.animator.Get()==(void*)AnimatorB,
          "embedded actors did not bind independently to their own skin bones");
  frame();
  Require(reads==2,"steady Timeline playback repeated the output scan");
  boundB=false;
  Story::AnimationTrackBinding((void*)Manager,nullptr,nullptr,(void*)TrackB,(void*)NestedDirector,nullptr);
  frame();
  Require(timelineActors.size()==1&&reads==4&&bindings.size()==1,"deferred track replacement retained an unbound actor");
  ++RuntimeControls::revision;
  frame();
  Require(reads==4&&bindings.size()==1,"F10 dropped the still bound actor or rescanned the Timeline");
  ready=0;
  frame();
  Require(timelineActors.empty()&&bindings.empty()&&reads==4,"an incomplete rebind retained stale Timeline actors");
  ready=1;
  frame();
  Require(timelineActors.size()==1&&bindings.size()==1&&reads==6,"the Timeline did not recover after a rebind");
  Models::liveParts[(void*)0x449]={Ref::Make((void*)0x449,true),Ref::Make((void*)0x442,true),worldPath};
  Models::liveParts.at((void*)0x449).model=Ref::Make((void*)0x457,true);
  ++Models::ownerRevision;
  stopped=1;
  frame();
  Require(timelineActors.empty()&&Story::timelineClothHandles.empty()&&bindings.size()==1&&
          roots.at((void*)0x442).source.kind==OwnerKind::World,"Timeline stop removed a still-live world actor");
  Models::liveParts.clear();
  ++Models::ownerRevision;
  frame();
  Require(bindings.empty()&&roots.empty(),"released actors remained in global cloth");
  Story::timelineClothApi={};
}

void GlobalClothRegression() {
  using RuntimeShapes::Ref;
  using namespace RuntimeGlobalCloth;
  using namespace EiemControlProgram;
  using F=ClothFixture;
  struct Cleanup {
    ~Cleanup(){
      roots.clear();
      performance.clear();
      bindings.clear();
      api.previewType={};
      RuntimeControls::globalCloths.clear();
      FullResourceReload::liveParts.clear();
      FullResourceReload::liveUIModels.clear();
      FullResourceReload::liveControlledClones.clear();
      FullResourceReload::liveMaterialClones.clear();
      RuntimeGameBones::api.animatorType={};
      RuntimeGameBones::api.skinType={};
      GameAnimationCloth::api.type={};
      RuntimeShapes::bound.erase((void*)0x45B);
      RuntimeControls::specs.erase("cloth-companion-fixture");
    }
  } cleanup;
  il2cpp_runtime_invoke=Invoke;
  il2cpp_object_unbox=Unbox;
  il2cpp_gchandle_new=NewHandle;
  il2cpp_gchandle_get_target=HandleTarget;
  il2cpp_gchandle_free=FreeHandle;
  il2cpp_object_new=[](void* klass)->void*{
    if(klass==(void*)0x4D1)return clothFixture.data;
    clothFixture.destroyed=false;
    clothFixture.configured=false;
    clothFixture.disabledAutoBuild=false;
    clothFixture.started=false;
    clothFixture.host=reinterpret_cast<void*>(uintptr_t(0x4E0)+clothFixture.destroys);
    return clothFixture.host;
  };
  il2cpp_field_get_value=[](void* self,void* field,void* out){
    switch(uintptr_t(field)){
      case F::Roots: *static_cast<void**>(out)=(void*)0x4C4;return;
      case F::Excluded: *static_cast<void**>(out)=(void*)0x4C5;return;
      case F::DampingData: *static_cast<void**>(out)=(void*)0x4C6;return;
      case F::RestorationData: *static_cast<void**>(out)=(void*)0x4C7;return;
      case F::StiffnessData: *static_cast<void**>(out)=(void*)0x4C8;return;
      case F::AngleLimitData: *static_cast<void**>(out)=(void*)0x4C9;return;
      case F::LimitAngleData: *static_cast<void**>(out)=(void*)0x4CA;return;
      case F::InertiaData: *static_cast<void**>(out)=(void*)0x4CB;return;
      case F::MotionLimitData: *static_cast<void**>(out)=(void*)0x4CC;return;
      case F::MaxDistanceData: *static_cast<void**>(out)=(void*)0x4CD;return;
      case F::ComponentSimulate: *static_cast<float*>(out)=1;return;
      case F::ComponentBlend: *static_cast<float*>(out)=clothFixture.blend;return;
      case F::TeamAnimators:
        Require(self==(void*)0x4C0,"team registry was read outside its manager");
        *static_cast<void**>(out)=(void*)0x4C1;return;
      case F::PreviewAnimator:
        Require(self==(void*)0x456,"preview lookup ignored the game controller");
        ++clothFixture.previewReads;
        *static_cast<void**>(out)=(void*)0x444;return;
    }
    Require(false,"unexpected native cloth field read");
  };
  il2cpp_field_set_value=[](void* object,void* field,void* value){
    switch(uintptr_t(field)){
      case F::ClothType: Require(*static_cast<int*>(value)==1,"expected native BoneCloth");break;
      case F::Connection: Require(*static_cast<int*>(value)==0,"expected native Line connection");break;
      case F::Mode: Require(*static_cast<int*>(value)==10,"expected native AnimatorLinkage");break;
      case F::RootRotation: Require(*static_cast<float*>(value)==0,"cloth may rotate its fixed parent");break;
      case F::CurveValue:
        if(object==(void*)0x4C6)clothFixture.damping=*static_cast<float*>(value);
        else if(object==(void*)0x4C8)clothFixture.stiffness=*static_cast<float*>(value);
        else if(object==(void*)0x4CA)clothFixture.angleLimit=*static_cast<float*>(value);
        else if(object==(void*)0x4CD)clothFixture.maxDistance=*static_cast<float*>(value);
        else Require(false,"unexpected native curve object");
        break;
      case F::UsesCurve:
        if(object==(void*)0x4CA)clothFixture.angleUsesCurve=*static_cast<uint8_t*>(value)!=0;
        if(object==(void*)0x4CD)clothFixture.distanceUsesCurve=*static_cast<uint8_t*>(value)!=0;
        break;
      case F::RestorationEnabled: clothFixture.restorationEnabled=*static_cast<uint8_t*>(value)!=0;break;
      case F::AngleLimitEnabled:
        Require(object==(void*)0x4C9,"angle limit enabled on wrong object");
        clothFixture.angleLimitEnabled=*static_cast<uint8_t*>(value)!=0;
        break;
      case F::AngleLimitStiffness:
        Require(object==(void*)0x4C9,"angle limit stiffness written to wrong object");
        clothFixture.angleLimitStiffness=*static_cast<float*>(value);
        break;
      case F::MotionLimitEnabled:
        Require(object==(void*)0x4CC,"motion limit enabled on wrong object");
        clothFixture.motionLimitEnabled=*static_cast<uint8_t*>(value)!=0;
        break;
      case F::WorldInertia: case F::LocalInertia: case F::WorldInertiaSmoothing:
        Require(object==(void*)0x4CB,"inertia written to wrong object");
        if(uintptr_t(field)==F::WorldInertia)clothFixture.worldInertia=*static_cast<float*>(value);
        else if(uintptr_t(field)==F::LocalInertia)clothFixture.localInertia=*static_cast<float*>(value);
        else clothFixture.worldInertiaSmoothing=*static_cast<float*>(value);
        break;
      case F::Blend: case F::ComponentBlend: clothFixture.blend=*static_cast<float*>(value);break;
    }
  };
  RuntimeShapes::Ref::weakHandle=NewHandle;
  il2cpp_string_new=[](const char* value)->void*{motionLookup=value;return &motionLookup;};
  RuntimeShapes::api.main=RuntimeShapes::api.alive=RuntimeShapes::api.activeInHierarchy=(void*)1;
  RuntimeShapes::api.bones=(void*)0x210;
  RuntimeShapes::api.name=(void*)0x419;
  RuntimeShapes::api.destroy=(void*)F::Destroy;
  RuntimeShapes::enabled=true;
  findTransform=(void*)0x413;
  FullResourceReload::api.goTransform=(void*)0x414;
  FullResourceReload::api.parent=(void*)0x415;
  FullResourceReload::api.isChild=(void*)0x41A;
  FullResourceReload::api.componentGo=(void*)0x417;
  FullResourceReload::api.components=(void*)0x418;
  FullResourceReload::api.childCount=(void*)F::ChildCount;
  FullResourceReload::api.getChild=(void*)F::GetChild;
  FullResourceReload::api.instanceId=(void*)F::InstanceId;
  FullResourceReload::api.getModel=(void*)F::ModelRoot;
  FullResourceReload::api.modelEntity=(void*)F::ModelEntity;
  FullResourceReload::api.released=(void*)F::EntityReleased;
  FullResourceReload::api.animationCom=(void*)F::AnimationComponent;
  FullResourceReload::api.animationValid=(void*)F::AnimationValid;
  FullResourceReload::api.animationAnimator=(void*)F::AnimationAnimator;
  RuntimeGameBones::api.animatorType=Ref::Make((void*)0x446,true);
  RuntimeGameBones::api.skinType=Ref::Make((void*)0x445,true);
  RuntimeGameBones::api.parentComponent=(void*)0x416;
  RuntimeGameBones::api.componentTransform=(void*)0x414;
  RuntimeGameBones::api.active=(void*)F::AnimatorActive;
  GameAnimationCloth::api={Ref::Make((void*)0x447,true),(void*)F::GetData,(void*)F::Process,
    (void*)F::Running,(void*)F::Apply,(void*)F::Roots,(void*)F::Excluded,
    (void*)F::ComponentSimulate,(void*)F::ComponentBlend};
  api={(void*)0x4D0,(void*)F::Construct,(void*)F::SetActive,(void*)F::SetParent,(void*)F::AddComponent,
       (void*)0x4D1,(void*)F::Configure,(void*)F::AddLink,(void*)F::SetData,
       (void*)F::DisableAutoBuild,(void*)F::InitProperties,(void*)F::Build,(void*)F::SetParameterChange,
       (void*)F::ClothType,(void*)F::Connection,(void*)F::Mode,(void*)F::RootRotation,
       (void*)F::Gravity,(void*)F::DampingData,(void*)F::CurveValue,(void*)F::UsesCurve,
       (void*)F::RestorationData,(void*)F::RestorationEnabled,(void*)F::StiffnessData,
       (void*)F::PoseRatio,(void*)F::Simulate,(void*)F::Blend,(void*)F::Team,(void*)F::TeamManager,
       (void*)F::TeamAnimators,(void*)F::TryGetTeamAnimator,(void*)F::GetComponent,
       (void*)F::PreviewAnimator,nullptr,(void*)F::PerformAnimator,Ref::Make((void*)0x455,true),
       {(void*)F::AngleLimitData,(void*)F::AngleLimitEnabled,(void*)F::LimitAngleData,(void*)F::AngleLimitStiffness},
       {(void*)F::InertiaData,(void*)F::WorldInertia,(void*)F::LocalInertia,(void*)F::WorldInertiaSmoothing},
       {(void*)F::MotionLimitData,(void*)F::MotionLimitEnabled,(void*)F::MaxDistanceData}};
  motionSkins.header.count=2;
  boneArray.header.count=companionBoneArray.header.count=1;
  motionSkins.values[0]=(void*)0x448;
  motionSkins.values[1]=(void*)0x45B;
  boneArray.values[0]=(void*)0x440;
  companionBoneArray.values[0]=(void*)0x45C;
  motionCloth.header.count=0;
  MotionNode((void*)0x440,(void*)0x441,L"Accessory");
  MotionNode((void*)0x441,(void*)0x450,L"Spine");
  MotionNode((void*)0x450,(void*)0x443,L"ReorganizedRig");
  MotionNode((void*)0x45C,(void*)0x45D,L"Accessory");
  MotionNode((void*)0x45D,(void*)0x45E,L"Spine");
  MotionNode((void*)0x45E,(void*)0x443,L"CompanionRig");
  auto& companion=RuntimeShapes::bound[(void*)0x45B];
  companion.renderer=Ref::Make((void*)0x45B,true);
  companion.animationCompanion=true;
  companion.marker="cloth-companion-fixture";
  auto& companionSpec=RuntimeControls::specs[companion.marker];
  companionSpec.package="fixture";
  companionSpec.skeleton="companion";

  Package package;
  package.id="fixture";
  auto& state=RuntimeControls::variables[package.id];
  state={{"$enabled",1},{"$blend",.75},{"$damping",.04},{"$restoration",.22},{"$maxAngle",12},
         {"$worldInertia",0},{"$previewWorldInertia",.35},{"$localInertia",.65},{"$worldInertiaSmoothing",.65},
         {"$previewMaxDistance",.012}};
  const auto profile=ReadClothProfile({{"damping","$damping"},{"angle_restoration","$restoration"},
                                     {"angle_limit","$maxAngle"},{"angle_limit_stiffness","0.5"},
                                     {"world_inertia","$worldInertia"},{"local_inertia","$localInertia"},
                                     {"preview_world_inertia","$previewWorldInertia"},
                                     {"world_inertia_smoothing","$worldInertiaSmoothing"},
                                     {"preview_max_distance","$previewMaxDistance"}},state,"fixture");
  GlobalCloth rule{profile,Expression("$enabled",state,"fixture"),Expression("$blend",state,"fixture"),
                   {"**/Spine/Accessory","**/WrongSpine/Accessory"},1,"RuleCloth"};
  auto exactRule=rule;
  exactRule.paths={motionPath,"ReorganizedRig/Spine/Missing"};
  exactRule.settings.damping=Expression("0.4",state,"fixture");
  exactRule.priority=0;
  RuntimeControls::globalCloths={{&package,&rule},{&package,&exactRule}};
  RuntimeControls::globalClothOwners={package.id};
  const auto owner=Ref::Make((void*)0x442,true);
  const char* logical="assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0001_fixture_postmodel.prefab";
  const char* preview="assets/beyond/dynamicassets/gameplay/prefabs/uimodels/chr_0001_fixture_uimodel.prefab";
  FullResourceReload::liveUIModels[owner.Get()]={Ref::Make((void*)0x44B,true),owner,{},{},preview,{}};
  auto& part=FullResourceReload::liveParts[(void*)0x449];
  part={Ref::Make((void*)0x449,true),owner,logical};
  part.model=Ref::Make((void*)0x457,true);
  Require(InstanceAnimator(ModelSource{owner,part.model,logical,OwnerKind::World})==(void*)0x444&&clothFixture.worldReads==1,
          "world did not resolve its owning animation component");
  Require(InstanceAnimator(ModelSource{owner,Ref::Make((void*)0x45A,true),logical,OwnerKind::Performance})==(void*)0x444&&
          clothFixture.performReads==1,"performance did not resolve its game object's Animator");
  FullResourceReload::liveControlledClones[owner.Get()]={owner,logical};
  auto unrelated=Ref::Make((void*)0x44A,true);
  FullResourceReload::liveMaterialClones[unrelated.Get()]={unrelated,"assets/beyond/arts/effects/fixture.prefab"};

  RuntimeShapes::lastFrame=0;
  const auto frame=[] {RuntimeShapes::lastFrame+=8;RuntimeGlobalCloth::Frame();};
  frame();
  Frame();
  Require(roots.size()==1&&bindings.size()==1&&clothFixture.builds==1&&!bindings.begin()->second.ready&&clothFixture.previewReads==1&&
          clothFixture.damping==.04f&&clothFixture.stiffness==.22f&&bindings.begin()->second.target.profiles.size()==2,
          "cloth failed to match native palette, deduplicate owners, or honor priority");
  Require(clothFixture.angleLimitEnabled&&!clothFixture.angleUsesCurve&&
          clothFixture.angleLimit==12&&clothFixture.angleLimitStiffness==.5f,
          "native cloth angle constraint did not receive the initial profile");
  Require(clothFixture.worldInertia==.35f&&clothFixture.localInertia==.65f&&clothFixture.worldInertiaSmoothing==.65f,
          "preview did not receive its separate native inertia");
  Require(clothFixture.motionLimitEnabled&&!clothFixture.distanceUsesCurve&&clothFixture.maxDistance==.012f,
          "preview did not activate the native maximum distance constraint");
  Require(roots.begin()->second.targets.size()==2&&!bindings.count((void*)0x45C),
          "hidden companion competed for the character bone or scheduled its own solver");
  clothFixture.animatorActive=false;
  companion.animationVisible=true;
  ++RuntimeShapes::companionVisibilityRevision;
  frame();
  Require(bindings.count((void*)0x440)&&bindings.count((void*)0x45C)&&clothFixture.builds==1,
          "a playing companion did not resolve in its own skeleton");
  companion.animationVisible=false;
  ++RuntimeShapes::companionVisibilityRevision;
  frame();
  Require(bindings.size()==1&&bindings.count((void*)0x440)&&clothFixture.destroys==0,
          "stopping the companion disturbed the character's solver");
  clothFixture.started=true;
  clothFixture.animatorActive=false;
  clothFixture.teamAnimator=nullptr;
  frame();
  Require(!bindings.begin()->second.ready&&!bindings.begin()->second.failed&&clothFixture.destroys==0,
          "a deactivated preview poisoned its pending native team");
  clothFixture.animatorActive=true;
  clothFixture.teamAnimator=(void*)0x444;
  clothFixture.teamId=0;
  frame();
  Require(!bindings.begin()->second.ready&&!bindings.begin()->second.failed,
          "an unregistered native team was treated as ready");
  clothFixture.teamId=12;
  frame();
  Require(bindings.begin()->second.ready&&clothFixture.updates==1&&clothFixture.blend==.75f,
          "native running team did not activate its verified output");
  RuntimeShapes::visibilityThread=GetCurrentThreadId();
  RuntimeGameBones::api.position=(void*)F::PosePosition;
  RuntimeGameBones::api.rotation=(void*)F::PoseRotation;
  RuntimeGameBones::api.scale=(void*)F::PoseScale;
  RuntimeBones::methods.parent=(void*)0x415;
  RuntimeBones::methods.rotation=(void*)F::SetPoseRotation;
  RuntimeGameBones::originalCloth=[](void* self,void* info){
    Require(self==(void*)0x4820&&info==(void*)0x4821,"native cloth dispatch changed its arguments");
    ++clothFixture.clothTicks;
    clothFixture.bonePose={0,.008f,0,.7071068f,0,0,.7071068f,1,1,1};
  };
  const auto animated=EiemAuthorBoneAnimation::TransformSample{.008f,0,0,.5f,0,0,.8660254f,1,1,1};
  const auto tickCloth=[&]{
    clothFixture.bonePose=animated;
    RuntimeGameBones::UpdateCloth((void*)0x4820,(void*)0x4821);
  };
  tickCloth();
  const auto& pose=clothFixture.bonePose;
  Require(clothFixture.clothTicks==1&&clothFixture.rotationWrites==1&&pose[0]==0&&pose[1]==.008f&&
          RuntimeBones::SameRotation({pose[3],pose[4],pose[5],pose[6]},
                                     {.3535534f,.3535534f,.6123724f,.6123724f}),
          "preview output lost the animation twist, native swing, or solved position");
  state["$blend"]=.25;
  RuntimeControls::Changed(package.id);
  frame();
  Require(clothFixture.updates==2&&clothFixture.blend==.25f&&clothFixture.builds==1,
          "cloth blend should update the native component in place");
  state["$damping"]=.06;
  state["$restoration"]=.35;
  state["$previewMaxDistance"]=.009;
  RuntimeControls::Changed(package.id);
  frame();
  Require(clothFixture.parameterChanges==1&&clothFixture.damping==.06f&&clothFixture.stiffness==.35f&&
          clothFixture.motionLimitEnabled&&clothFixture.maxDistance==.009f&&
          clothFixture.builds==1&&clothFixture.destroys==0,"cloth tuning should update the same native team");
  state["$maxAngle"]=8.5;
  RuntimeControls::Changed(package.id);
  frame();
  Require(clothFixture.parameterChanges==2&&clothFixture.angleLimit==8.5f&&
          clothFixture.builds==1&&clothFixture.destroys==0,"angle-only edit should update the existing native team");
  state["$worldInertia"]=.12;
  RuntimeControls::Changed(package.id);
  frame();
  Require(clothFixture.parameterChanges==2&&clothFixture.worldInertia==.35f,
          "editing scene inertia changed the preview");
  state["$previewWorldInertia"]=.42;
  state["$localInertia"]=.5;
  state["$worldInertiaSmoothing"]=.4;
  RuntimeControls::Changed(package.id);
  frame();
  Require(clothFixture.parameterChanges==3&&clothFixture.worldInertia==.42f&&
          clothFixture.localInertia==.5f&&clothFixture.worldInertiaSmoothing==.4f&&
          clothFixture.builds==1&&clothFixture.destroys==0,"inertia-only edit should update the existing native team");
  Require(clothFixture.animatedWorldInertia==.42f&&clothFixture.animatedLocalInertia==.5f&&
          clothFixture.animatedDamping==.06f,"live tuning left stale native animation properties");
  ++RuntimeControls::revision;
  frame();
  Require(clothFixture.builds==1&&clothFixture.destroys==0&&clothFixture.parameterChanges==3,
          "unchanged F10 modified native cloth");

  RuntimeControls::panel.modsHidden=true;
  frame();
  Require(clothFixture.destroys==1&&!clothFixture.nativeActive&&bindings.begin()->second.destroying,
          "F11 left the native cloth running");
  tickCloth();
  Require(clothFixture.clothTicks==2&&clothFixture.rotationWrites==1,
          "hidden Mods still applied the preview correction");
  RuntimeControls::panel.modsHidden=false;
  frame();
  Require(clothFixture.builds==1,"native cloth was duplicated while old host was pending destruction");
  clothFixture.destroyed=true;
  frame();
  Require(clothFixture.builds==2&&clothFixture.nativeActive,"F11 could not re-enable the native cloth");

  FullResourceReload::liveParts.clear();
  FullResourceReload::liveUIModels.clear();
  FullResourceReload::liveControlledClones.clear();
  ++FullResourceReload::ownerRevision;
  frame();
  Require(clothFixture.destroys==2&&roots.empty(),"retired model retained its native cloth host");
  clothFixture.destroyed=true;
  frame();
  Require(bindings.empty(),"native cloth identity remained after Unity destroyed its host");

  FullResourceReload::liveControlledClones[owner.Get()]={owner,logical};
  ++FullResourceReload::ownerRevision;
  MotionNode((void*)0x451,(void*)0x452,L"Accessory");
  MotionNode((void*)0x452,(void*)0x443,L"Spine");
  boneArray.header.count=2;
  boneArray.values[1]=(void*)0x451;
  frame();
  Require(bindings.size()==1&&bindings.begin()->second.target.profiles.size()==1&&clothFixture.damping==.4f&&
          clothFixture.worldInertia==.12f&&!clothFixture.motionLimitEnabled&&clothFixture.maxDistance==.3f,
          "scene rules did not retain their own settings and unique exact selector");

  exactRule.settings.angleLimit={};
  exactRule.settings.angleLimitStiffness={};
  ++RuntimeControls::revision;
  frame();
  Require(clothFixture.destroys==3&&clothFixture.builds==3,
          "removing angle limit must retire the configured native host");
  clothFixture.destroyed=true;
  frame();
  Require(clothFixture.builds==4&&!clothFixture.angleLimitEnabled&&clothFixture.angleUsesCurve,
          "reloaded profile did not restore the native angle defaults");

  exactRule.settings.worldInertia={};
  ++RuntimeControls::revision;
  frame();
  Require(clothFixture.destroys==4&&clothFixture.builds==4,
          "removing a single inertia override must retire the configured native host");
  clothFixture.destroyed=true;
  frame();
  Require(clothFixture.builds==5&&clothFixture.worldInertia==1&&clothFixture.localInertia==.5f&&
          clothFixture.worldInertiaSmoothing==.4f,
          "inertia reload must restore only the omitted field to its native default");

  clothFixture.teamAnimator=nullptr;
  clothFixture.started=true;
  frame();
  frame();
  Require(clothFixture.destroys==4&&clothFixture.builds==5&&bindings.begin()->second.pendingTeam==12&&
          !bindings.begin()->second.ready&&clothFixture.nativeActive&&clothFixture.blend==0.f,
          "a running team with pending registration must keep its original native host");
  clothFixture.teamAnimator=(void*)0x444;
  frame();
  Require(bindings.begin()->second.ready&&clothFixture.builds==5&&clothFixture.destroys==4,
          "the original team did not become ready after registration");
  const auto reads=clothFixture.teamReads;
  frame();
  Require(clothFixture.teamReads==reads,"ready cloth kept querying the team registry");

  auto& binding=bindings.begin()->second;
  binding.ready=false;
  clothFixture.teamAnimator=(void*)0x499;
  ++FullResourceReload::ownerRevision;
  frame();
  Require(binding.failed&&!binding.ready&&clothFixture.destroys==4,
          "a team from a different instance was accepted");
  frame();
  Require(clothFixture.destroys==5,"mismatched team did not retire its host");
  TimelineClothRegression(logical);
}
}
int main(int argc,char** argv) {
  using namespace Entry;
  const char* stage="capture callbacks";
  try {
    if(argc==2&&std::string_view(argv[1])=="--global-cloth"){
      stage="global cloth";
      Test::GlobalClothRegression();
      std::cout<<"PASS global cloth: native lifecycle, live tuning, F10/F11, embedded Timeline actor isolation, rebinding and retirement\n";
      return 0;
    }
    RuntimeShapes::originalCapture=Test::Capture;RuntimeShapes::originalRelease=Test::Release;
    RuntimeShapes::originalReset=Test::Reset;RuntimeShapes::originalTick=Test::Tick;
    RuntimeShapes::originalFrameTick=Test::FrameTick;
    RuntimeShapes::originalInit=Test::Init;RuntimeShapes::originalMeshGetter=Test::Getter;
    RuntimeShapes::originalShapeCount=Test::ShapeCount;RuntimeShapes::originalFilterSetter=Test::FilterSetter;
    RuntimeShapes::originalMatrixRequest=Test::Matrices;
    void *self=(void*)0xA1,*root=(void*)0xB2,*info=(void*)0xC3;
    RuntimeShapes::enabled=false;
    Require(RuntimeShapes::Capture(self,root,0x11223344,info)==(void*)0x1040 && Test::captures==1 &&
            Test::lastSelf==self && Test::lastRoot==root && Test::lastInfo==info && Test::lastMask==0x11223344,
            "disabled capture changes native call/ABI/result");
    Require(RuntimeShapes::GetMesh(self)==(void*)0xCC00 && Test::getters==1,"disabled Mesh getter changes result");
#if defined(EIEM_DIAGNOSTICS)
    Require(RuntimeShapes::ShapeCount(root)==2 && Test::shapeCounts==1,"disabled gate probe changes count");
    RuntimeShapes::SetFilterMesh(self,root);
    Require(Test::filterSets==1 && Test::lastSelf==self && Test::lastRoot==root,"disabled assignment probe changes arguments");
#endif
    Require(!RuntimeShapes::RequestMatrices(self,root,144) && Test::matrixRequests==1 && Test::matrixSize==144,
            "disabled matrix probe changes false result/ABI");
    RuntimeShapes::enabled=true; RuntimeShapes::api.main=nullptr;
    Require(RuntimeShapes::Capture(self,root,-7,info)==(void*)0x1040 && Test::captures==2,
            "failed main-thread API drops/repeats original capture");
    il2cpp_runtime_invoke=Test::Invoke; il2cpp_object_unbox=Test::Unbox; RuntimeShapes::api.main=(void*)1;
    Test::observeScope=true;
    Require(RuntimeShapes::scope==nullptr,"capture TLS leaked before call");
    Require(RuntimeShapes::Capture(self,root,-7,info)==(void*)0x1040 && Test::captures==3 &&
            RuntimeShapes::scope==nullptr && RuntimeShapes::groups.empty(),"capture scope/return/empty ownership");
    RuntimeShapes::GetMesh(self);Require(Test::getters==2,"outside-capture getter called twice");
    { RuntimeShapes::CaptureScope outer;
      auto saved=RuntimeShapes::scope;
      RuntimeShapes::Capture(self,root,2,info);
      Require(RuntimeShapes::scope==saved && Test::captures==4,"nested capture TLS restoration");
      RuntimeShapes::building=true;
      Require(RuntimeShapes::GetMesh(self)==(void*)0xCC00 && Test::getters==3,"snapshot builder getter recursion");
      RuntimeShapes::building=false;
    }
    RuntimeShapes::Release(self,root,info); RuntimeShapes::Reset(self,info);
    RuntimeShapes::Tick(self,info); // Missing frame API is caught after the native tick.
    RuntimeShapes::FrameTick(self,info);
    RuntimeShapes::Init(self,nullptr,nullptr,nullptr,false,info);
    Require(Test::releases==1 && Test::resets==1 && Test::ticks==1 && Test::frameTicks==1 && Test::inits==1 && Test::lastSelf==self && Test::lastInfo==info,
            "native lifecycle callbacks dropped/repeated");
#if defined(EIEM_DIAGNOSTICS)
    RuntimeShapes::traceBoundaries=true;RuntimeShapes::api.name=nullptr;RuntimeShapes::api.filterMesh=(void*)2;
    { RuntimeShapes::CaptureScope observed;
      observed.supplied[self]=root;
      // A positive count must still be returned verbatim: the probe does not
      // bypass the game gate or pretend that an authored Mesh has no shapes.
      Require(RuntimeShapes::ShapeCount(root)==2 && Test::shapeCounts==2 && Test::lastSelf==root,
              "active gate probe overrides a positive native count");
      Test::shapeResult=0;
      Require(RuntimeShapes::ShapeCount(root)==0 && Test::shapeCounts==3,"active gate probe overrides zero count");
      RuntimeShapes::SetFilterMesh(self,root);
      Require(Test::filterSets==2 && Test::lastRoot==root,"active assignment repeats/changes native setter");
      Require(!RuntimeShapes::RequestMatrices(self,root,256) && Test::matrixRequests==2,
              "active matrix probe forces success");
      Test::matrixResult=true;
      Require(RuntimeShapes::RequestMatrices(self,root,512) && Test::matrixRequests==3 &&
              Test::lastSelf==self && Test::lastRoot==root && Test::matrixSize==512,
              "active matrix probe changes true result/ABI");
    }
    auto samples=RuntimeShapes::boundarySamples;
    RuntimeShapes::ShapeCount(root);RuntimeShapes::SetFilterMesh(self,root);RuntimeShapes::RequestMatrices(self,root,1024);
    Require(Test::shapeCounts==4 && Test::filterSets==3 && Test::matrixRequests==4 && RuntimeShapes::boundarySamples==samples,
            "outside-Capture boundary probes modify/count unrelated native calls");
    RuntimeShapes::traceBoundaries=false;
#endif
    stage="public matrix reader";
    // Exercise the actual public API reader as well as the request adapter.
    // Two Mesh-local slots use distinct transforms and bind poses; reference
    // array layout must not be confused with Transform's object value size.
    {
      using namespace EiemSkinProbe;
      auto api=RuntimeShapes::api;
      il2cpp_object_get_class=Test::Class;il2cpp_class_get_element_class=Test::Element;
      il2cpp_class_value_size=Test::ValueSize;il2cpp_gchandle_new=Test::NewHandle;
      il2cpp_gchandle_get_target=Test::HandleTarget;il2cpp_gchandle_free=Test::FreeHandle;RuntimeShapes::Ref::weakHandle=Test::NewHandle;
      RuntimeShapes::api.bones=(void*)0x210;RuntimeShapes::api.bindPoses=(void*)0x211;
      RuntimeShapes::api.rootBone=(void*)0x212;RuntimeShapes::api.transform=(void*)0x213;
      RuntimeShapes::api.localToWorld=(void*)0x214;RuntimeShapes::api.worldToLocal=(void*)0x215;
      RuntimeShapes::api.skinningRoot=(void*)0x216;
      RuntimeShapes::api.alive=(void*)1;RuntimeShapes::api.transformClass=(void*)0x203;
      auto unity=[](const Matrix& matrix) {Matrix4x4 out{};std::memcpy(out.m,matrix.m,sizeof(out.m));return out;};
      Test::boneArray.values[0]=(void*)0xA2;Test::boneArray.values[1]=(void*)0xA1;
      Test::worlds[(void*)0xA0]=unity(Translation(10,20,30));
      Test::worlds[(void*)0xA1]=unity(Translation(12,20,30));
      Test::worlds[(void*)0xA2]=unity(Translation(10,24,30));
      Test::captureInverse=unity(Translation(-10,-20,-30));
      // Both source Renderer and its Transform can be a quarter turn from
      // the native capture parent. The inspected game parents the snapshot
      // under skinningRoot; it falls back to rootBone when absent.
      const auto quarterTurn=Matrix{{1,0,0,0,0,0,1,0,0,-1,0,0,0,0,0,1}};
      Test::transformInverse=unity(Multiply(quarterTurn,Translation(-10,-20,-30)));
      Test::rendererInverse=Test::transformInverse;
      Test::poseArray.values[0]=unity(Translation(0,-2,0));Test::poseArray.values[1]=unity(Translation(-1,0,0));
      auto palette=RuntimeShapes::CapturePaletteFor(self,root);
      Require(palette.size()==3 && palette[0][3]==10 && palette[1][7]==2 && palette[2][3]==1 && Test::handles.empty(),
              "body afterimage ignores native skinningRoot and uses rotated Renderer frame");
      Test::skinningRoot=nullptr;
      auto fallback=RuntimeShapes::CapturePaletteFor(self,root);
      Require(fallback[1][7]==0 && fallback[1][11]==2 && fallback[2][3]==1,
              "capture fallback does not use actual rootBone parent frame");
      Test::skinningRoot=(void*)0xB0;
      bool rejected=false;Test::poseArray.header.count=1;
      try {RuntimeShapes::CapturePaletteFor(self,root);}catch(...){rejected=true;}
      Require(rejected && Test::handles.empty(),"public palette reader accepts different bind-pose count");
      Test::poseArray.header.count=2;RuntimeShapes::api=api;
    }
    // Real v21 failure pattern: native Request returns false, but Capture
    // already assigned the shape-free Mesh. A zero palette collapses its
    // entire post-VS mesh. Only a complete instance/slot-specific palette
    // permits synchronous success; never override an accepted native job.
    {
      using namespace EiemSkinProbe;
      RuntimeShapes::CaptureScope capture;
      capture.ready[self]=true;capture.supplied[self]=root;
      const auto inv=Translation(-10,-20,-30);
      auto palette=EiemCaptureSkin::Build(Translation(10,20,30),inv,
        {Translation(12,20,30),Translation(10,24,30)},
        {Translation(-1,0,0),Translation(0,-2,0)});
      Require(palette.size()==3 && palette[0][3]==10 && palette[1][3]==1 && palette[2][7]==2,
              "capture matrix local space/root/slot ordering");
      capture.capturePalettes[self]=palette;
      std::array<unsigned char,160> buffer{};buffer.fill(0xA5);
      Test::matrixResult=false;auto calls=Test::matrixRequests;
      Require(RuntimeShapes::RequestMatrices(self,buffer.data()+8,144),
              "refused native shaped request leaves zero afterimage palette");
      Require(Test::matrixRequests==calls+1 && Test::lastSelf==self && Test::lastRoot==buffer.data()+8 &&
              Test::matrixSize==144 && std::memcmp(buffer.data()+8,palette.data(),144)==0,
              "capture fallback ABI/palette payload differs");
      Require(buffer.front()==0xA5 && buffer.back()==0xA5,"capture fallback wrote outside caller payload");
      buffer.fill(0xA5);
      Require(!RuntimeShapes::RequestMatrices(self,buffer.data()+8,143) &&
              !RuntimeShapes::RequestMatrices(self,nullptr,144),"capture fallback accepts wrong extent/null");
      Require(std::all_of(buffer.begin(),buffer.end(),[](auto x){return x==0xA5;}),"invalid capture request modifies buffer");
      Test::matrixResult=true;
      Require(RuntimeShapes::RequestMatrices(self,buffer.data()+8,144) &&
              std::all_of(buffer.begin(),buffer.end(),[](auto x){return x==0xA5;}),"capture fallback overwrites pending native job");
      Test::matrixResult=false;
      capture.ready[self]=false;
      Require(!RuntimeShapes::RequestMatrices(self,buffer.data()+8,144),"capture fallback bypasses pending native request");
      Require(!RuntimeShapes::RequestMatrices(root,buffer.data()+8,144),"capture fallback changes unrelated renderer");
      bool rejected=false;
      try {EiemCaptureSkin::Build(EiemSkinProbe::Identity(),inv,{EiemSkinProbe::Identity()},
             {EiemSkinProbe::Identity(),EiemSkinProbe::Identity()});}catch(...){rejected=true;}
      Require(rejected,"capture palette shares a different Mesh slot count");
      auto invalid=palette;invalid[1][0]=std::numeric_limits<float>::quiet_NaN();
      Require(!EiemCaptureSkin::Deliver(invalid,buffer.data()+8,144),"capture fallback delivers nonfinite palette");
      const auto rotated=Matrix{{0,1,0,0,-1,0,0,0,0,0,1,0,5,6,7,1}};
      const auto rows=EiemCaptureSkin::RowMatrix(rotated);
      Require(rows==EiemCaptureSkin::Rows{0,-1,0,5,1,0,0,6,0,0,1,7},"capture matrix row/column conversion");
    }
    stage="frame input sampling";
    // Input sampling continues on regular frames without any Capture call.
    // Check time-based holds, release/focus behavior and cycle edges through
    // the actual polling function used by Update.
    {
      Package inputOwner;
      inputOwner.id="fixture";
      inputOwner.defaults={{"shape",0},{"switch",0}};
      inputOwner.bindings={
        {"increase","shape","hold",{VK_UP,0},{1},1},
        {"decrease","shape","hold",{VK_DOWN,0},{0},1},
        {"cycle","switch","cycle",{VK_NUMPAD1,0},{0,1,2},1}};
      inputOwner.keySwitchEnabled=true;
      RuntimeShapes::LoadControls(std::make_shared<const std::vector<Package>>(std::vector<Package>{inputOwner}));
      Test::downKey=VK_UP;
      for (int frame=0;frame<4;++frame) RuntimeShapes::PollControls(true,.25,Test::KeyDown);
      Require(RuntimeShapes::variables["fixture"]["shape"]==1,"regular hold does not reach target");
      Test::downKey=VK_DOWN;RuntimeShapes::PollControls(false,.5,Test::KeyDown);
      Require(RuntimeShapes::variables["fixture"]["shape"]==1,"unfocused input changes shape");
      RuntimeShapes::PollControls(true,.5,Test::KeyDown);
      Require(RuntimeShapes::variables["fixture"]["shape"]==.5,"hold decrease lost elapsed time");
      Test::downKey=VK_NUMPAD1;RuntimeShapes::PollControls(true,.25,Test::KeyDown);
      RuntimeShapes::PollControls(true,.25,Test::KeyDown);
      Require(RuntimeShapes::variables["fixture"]["switch"]==1,"cycle repeats while key is held");
      RuntimeShapes::PollControls(false,.25,Test::KeyDown);RuntimeShapes::PollControls(true,.25,Test::KeyDown);
      Require(RuntimeShapes::variables["fixture"]["switch"]==1,"focus return manufactures a held-key press");
      Test::downKey=0;RuntimeShapes::PollControls(false,.25,Test::KeyDown);
      Test::downKey=VK_NUMPAD1;RuntimeShapes::PollControls(true,.25,Test::KeyDown);
      Require(RuntimeShapes::variables["fixture"]["switch"]==2,"cycle loses physical release edge");
      Test::downKey=0;
      RuntimeShapes::LoadControls(std::make_shared<const std::vector<Package>>());
    }
    // Exercise the regular frame hook through Update and the actual weight
    // writer/readback. No Capture or capture-controller Tick occurs here.
    {
      const auto api=RuntimeShapes::api;const auto variables=RuntimeShapes::variables;
      const auto keys=RuntimeShapes::keys;const auto held=RuntimeShapes::held;
      const auto bound=RuntimeShapes::bound;const auto specs=RuntimeShapes::specs;
      const auto animations=RuntimeControls::animations;
      const auto lastFrame=RuntimeShapes::lastFrame;
      const auto packageGeneration=RuntimeShapes::packageGeneration;
      const auto boundCount=RuntimeShapes::boundCount.load();
      RuntimeShapes::bound.clear();RuntimeShapes::specs.clear();RuntimeShapes::keys.clear();
      RuntimeShapes::variables={{"fixture",{{"shape",.75}}}};
      Package animationOwner;animationOwner.id="fixture";RuntimeControls::animations[animationOwner.id].Prepare(animationOwner);
      RuntimeShapes::specs["marker"]={"fixture","part","marker","",1,{"bend"},{{"bend","shape"}},{},{}};
      RuntimeShapes::bound[self]={RuntimeShapes::Ref::Make(self,false),RuntimeShapes::Ref::Make(root,false),"marker",{{"bend",0}}};
      RuntimeShapes::api.frame=(void*)0x301;RuntimeShapes::api.elapsed=(void*)0x302;
      RuntimeShapes::api.mesh=(void*)0x303;RuntimeShapes::api.getWeight=(void*)0x304;
      RuntimeShapes::api.setWeight=(void*)0x305;RuntimeShapes::api.alive=(void*)1;
      RuntimeShapes::lastFrame=-1;RuntimeShapes::packageGeneration=generation.load();
      Test::controlledMesh=root;Test::weight=0;Test::weightWrites=0;
      auto nativeTicks=Test::frameTicks;
      RuntimeShapes::FrameTick(self,info);
      Require(Test::frameTicks==nativeTicks+1 && Test::lastSelf==self && Test::lastInfo==info &&
              Test::weightWrites==1 && Test::weight==75,"regular frame fails to apply/read back shape weight without Capture");
      RuntimeShapes::variables["fixture"]["shape"]=.25;
      RuntimeShapes::FrameTick(self,info);
      Require(Test::weightWrites==1 && Test::weight==75,"same Unity frame updates controls twice");
      ++Test::frame;RuntimeShapes::FrameTick(self,info);
      Require(Test::weightWrites==2 && Test::weight==25,"next regular frame fails to update shape");
      RuntimeShapes::bound=bound;RuntimeShapes::specs=specs;RuntimeShapes::api=api;
      RuntimeShapes::variables=variables;RuntimeShapes::keys=keys;RuntimeShapes::held=held;
      RuntimeControls::animations=animations;
      RuntimeShapes::lastFrame=lastFrame;RuntimeShapes::packageGeneration=packageGeneration;
      RuntimeShapes::boundCount.store(boundCount);
      Require(Test::handles.empty(),"regular frame test leaks managed handles");
    }
    stage="idle visibility query budget";
    {
      const auto api=RuntimeShapes::api;const auto bound=RuntimeShapes::bound;const auto specs=RuntimeShapes::specs;
      const auto keys=RuntimeShapes::keys;const auto variables=RuntimeShapes::variables;const auto cached=RuntimeShapes::cached;auto lastFrame=RuntimeShapes::lastFrame;auto packageGeneration=RuntimeShapes::packageGeneration;
      RuntimeShapes::bound.clear();RuntimeShapes::specs.clear();RuntimeShapes::keys.clear();
      RuntimeShapes::variables={{"fixture",{{"idle",1}}}};
      RuntimeShapes::Spec spec;spec.marker="idle";spec.package="fixture";spec.visible=std::make_shared<EiemExpression>();spec.visible->op=EiemExpression::Number;spec.visible->number=1;RuntimeShapes::specs.emplace(spec.marker,spec);
      RuntimeShapes::api.frame=(void*)0x301;RuntimeShapes::api.elapsed=(void*)0x302;RuntimeShapes::api.mesh=(void*)0x303;RuntimeShapes::api.getEnabled=(void*)0x308;RuntimeShapes::api.alive=(void*)1;
      RuntimeShapes::packageGeneration=generation.load();RuntimeShapes::lastFrame=-1;
      for(uintptr_t i=0;i<128;++i){auto renderer=(void*)(0x10000+i*16),mesh=(void*)(0x30000+i*16);Test::renderMeshes[renderer]=mesh;Test::renderEnabled[renderer]=1;
        RuntimeShapes::Bound binding;binding.renderer=RuntimeShapes::Ref::Make(renderer,false);binding.mesh=RuntimeShapes::Ref::Make(mesh,false);binding.marker="idle";binding.modelReady=true;binding.nativeEnabled=true;binding.tracksNativeEnabled=true;binding.visibilityRevision=RuntimeControls::valueRevision;RuntimeShapes::bound.emplace(renderer,std::move(binding));}
      for(uintptr_t i=0;i<128;++i){auto mesh=(void*)(0x50000+i*16);RuntimeShapes::Cached value;value.mesh=RuntimeShapes::Ref::Make(mesh,true);RuntimeShapes::cached.emplace(mesh,std::move(value));}
      Test::cachedAliveReads=0;Test::getters=Test::enabledReads=0;for(int i=0;i<64;++i){++Test::frame;RuntimeShapes::Update();}
      Require(Test::cachedAliveReads==0,"idle frames inspect every captured source Mesh cache");
      Require(Test::getters==128&&Test::enabledReads==0,"idle visibility query budget differs: meshes="+std::to_string(Test::getters)+" enabled="+std::to_string(Test::enabledReads));
      ++RuntimeControls::valueRevision;++Test::frame;RuntimeShapes::Update();Require(Test::enabledReads==128,"new author state did not reach every Renderer on the next frame");
      RuntimeShapes::bound=bound;RuntimeShapes::cached=cached;RuntimeShapes::specs=specs;RuntimeShapes::keys=keys;RuntimeShapes::variables=variables;RuntimeShapes::api=api;RuntimeShapes::lastFrame=lastFrame;RuntimeShapes::packageGeneration=packageGeneration;RuntimeShapes::boundCount=unsigned(bound.size());Test::renderMeshes.clear();Test::renderEnabled.clear();
      Require(Test::handles.empty(),"idle visibility test leaks managed handles");
    }
    stage="three-state switch across game snapshot and model reuse";
    {
      const auto api=RuntimeShapes::api;const auto specs=RuntimeShapes::specs;
      const auto variables=RuntimeShapes::variables;const auto bound=RuntimeShapes::bound;
      const auto retired=RuntimeShapes::retiredNativeIntents;const auto setter=RuntimeShapes::originalEnabledSetter;
      const auto getter=RuntimeShapes::originalEnabledGetter;const auto revision=RuntimeControls::valueRevision;
      const auto rendererMask=RuntimeShapes::originalRendererMask;
      RuntimeShapes::bound.clear();RuntimeShapes::retiredNativeIntents.clear();RuntimeShapes::specs.clear();
      RuntimeShapes::variables={{"fixture",{{"$switch",0}}}};
      RuntimeShapes::api.mesh=(void*)0x303;RuntimeShapes::api.name=(void*)0x306;
      RuntimeShapes::api.getEnabled=(void*)0x308;RuntimeShapes::api.alive=(void*)1;
      RuntimeShapes::originalEnabledSetter=Test::Enabled;RuntimeShapes::originalEnabledGetter=Test::EnabledGetter;
      RuntimeShapes::originalRendererMask=[](void* self,void*,int mask,void* info) {
        Require(self==Test::captureSelf&&info==Test::captureInfo,"capture mask changed native context");
        return mask!=0;
      };
      void* renderers[2][2]={{(void*)0x71000,(void*)0x71010},{(void*)0x72000,(void*)0x72010}};
      for(int part=0;part<2;++part) {
        RuntimeShapes::Spec spec;spec.marker="snapshot-part-"+std::to_string(part);spec.part=spec.marker;spec.package="fixture";
        std::string expression=part==0?"$switch == 0":"$switch != 2",error;
        spec.visible=EiemExpressionParser(expression,error).Parse();Require(bool(spec.visible),"snapshot fixture expression");
        RuntimeShapes::specs.emplace(spec.marker,spec);auto mesh=(void*)(uintptr_t(0x73000)+part*16);Test::MakeMesh(mesh,spec);
        for(int instance=0;instance<2;++instance) {
          auto renderer=renderers[instance][part];Test::renderMeshes[renderer]=mesh;Test::renderEnabled[renderer]=1;
          RuntimeShapes::RegisterRenderer(renderer,mesh,true);
        }
      }
      auto state=[&](int value,int instance) {
        RuntimeShapes::variables.at("fixture").at("$switch")=value;RuntimeControls::Changed("fixture");
        unsigned signature=0;for(int part=0;part<2;++part){auto renderer=renderers[instance][part];auto& b=RuntimeShapes::bound.at(renderer);
          RuntimeShapes::ApplyVisibility(renderer,b,RuntimeShapes::specs.at(b.marker));
          if(Test::renderEnabled.at(renderer))signature|=1u<<part;
        }return signature;
      };
      Require(state(0,0)==3&&state(1,0)==2&&state(2,0)==0,"initial world switch does not have three distinct combinations");
      state(1,0);state(1,1);
      // Snapshot outside any completion callback, disable for the ultimate,
      // then reuse the world model and replay the game's captured flags.
      bool snapshot[2];for(int part=0;part<2;++part)snapshot[part]=RuntimeShapes::GetEnabled(renderers[0][part]);
      for(int part=0;part<2;++part){auto renderer=renderers[0][part];RuntimeShapes::SetEnabled(renderer,false);RuntimeShapes::RetireRenderer(renderer);}
      for(int part=0;part<2;++part){auto renderer=renderers[0][part];RuntimeShapes::RegisterRenderer(renderer,Test::renderMeshes.at(renderer),false);RuntimeShapes::SetEnabled(renderer,snapshot[part]);RuntimeShapes::RegisterRenderer(renderer,Test::renderMeshes.at(renderer),true);}
      for(int value=0;value<3;++value){auto world=state(value,0),ui=state(value,1);
        Require(world==ui,"ultimate snapshot/replay collapsed the world switch while UI retained three combinations: state="+std::to_string(value)+" world="+std::to_string(world)+" UI="+std::to_string(ui));}
      RuntimeShapes::SetEnabled(renderers[0][0],false);state(0,0);
      Require(!Test::renderEnabled.at(renderers[0][0])&&!RuntimeShapes::GetEnabled(renderers[0][0]),"author switch overrode a genuine native disable");
      RuntimeShapes::SetEnabled(renderers[0][0],true);state(1,0);
      Require(!Test::renderEnabled.at(renderers[0][0])&&RuntimeShapes::GetEnabled(renderers[0][0]),"native enable bypassed the author's hidden state or lost its own intent");
      // Native Capture selects a complete LOD only when every enabled,
      // active Renderer is visible and its skin matrices are ready. Reproduce
      // that caller sequence (GameAssembly Capture, 0x55a331e..0x55a339e): an
      // author-hidden garment must not reject the visible body in that LOD.
      stage="native LOD afterimage selection with author-hidden garments";
      state(1,1);
      for(int instance=0;instance<2;++instance) {
        std::vector<void*> selected;
        auto collect=[&](void* culled=nullptr) {
          selected.clear();
          for(auto renderer:renderers[instance])if(RuntimeShapes::GetEnabled(renderer)) {
            bool visible=Test::renderEnabled.at(renderer)!=0&&renderer!=culled;
            if(!visible)return;
            RuntimeShapes::Finished(renderer,true);
          }
          for(auto renderer:renderers[instance])
            if(RuntimeShapes::PassRendererMask(self,renderer,Test::lastMask,info)&&RuntimeShapes::GetEnabled(renderer))
              selected.push_back(renderer);
        };
        Test::captureWork=[&]{collect();};
        auto beforeCaptures=Test::captures;
        Require(RuntimeShapes::Capture(self,root,-1,info)==(void*)0x1040&&Test::captures==beforeCaptures+1,
                "LOD capture changed native arguments/result or invocation count");
        Require(selected==std::vector<void*>{renderers[instance][1]},
                "author-hidden garment rejected the whole visible afterimage LOD");
        Require(RuntimeShapes::scope==nullptr&&RuntimeShapes::GetEnabled(renderers[instance][0]),
                "capture's actual visibility escaped into native model snapshot/replay");
        Test::captureWork=[&]{collect(renderers[instance][1]);};
        RuntimeShapes::Capture(self,root,-1,info);
        Require(selected.empty(),"capture forced a genuinely culled Renderer visible");
        stage="scoped Part afterimage participation";
        state(0,instance);
        auto& policy=RuntimeShapes::specs.at("snapshot-part-0").afterimage;
        const auto writes=Test::enabledWrites;
        Test::captureWork=[&]{collect();};
        policy=false;
        RuntimeShapes::Capture(self,root,-1,info);
        Require(selected==std::vector<void*>{renderers[instance][1]}&&
                RuntimeShapes::ActualEnabled(renderers[instance][0])&&Test::enabledWrites==writes,
                "afterimage=false altered visibility or failed to exclude just one Part");
        Require(RuntimeShapes::PassRendererMask(self,renderers[instance][0],-1,info),
                "Part afterimage policy applied outside capture");
        auto changed=renderers[instance][0];auto priorMesh=Test::renderMeshes.at(changed);
        Test::renderMeshes[changed]=(void*)0x73080;
        RuntimeShapes::Capture(self,root,-1,info);
        Require(selected.size()==2,"stale Part binding filtered a different mesh");
        Test::renderMeshes[changed]=priorMesh;
        policy=true;
        RuntimeShapes::Capture(self,root,0,info);
        Require(selected.empty(),"Part afterimage policy bypassed a native mask rejection");
        RuntimeShapes::Capture(self,root,-1,info);
        Require(selected.size()==2,"updated Part policy did not apply to the existing Renderer");
        state(1,instance);
        Test::captureWork={};
      }
      stage="three-state switch across game snapshot and model reuse";
      auto hidden=renderers[0][0],mesh=Test::renderMeshes.at(hidden);
      RuntimeShapes::RetireRenderer(hidden);
      Require(RuntimeShapes::GetEnabled(hidden)&&!RuntimeShapes::ActualEnabled(hidden),"pooled author-hidden Renderer lost its native intent view");
      RuntimeShapes::SetEnabled(hidden,false);Require(!RuntimeShapes::GetEnabled(hidden),"pooled Renderer lost a native disable");
      RuntimeShapes::SetEnabled(hidden,true);RuntimeShapes::RegisterRenderer(hidden,mesh,true);state(1,0);
      state(0,0);state(1,0);
      Require(!RuntimeShapes::ActualEnabled(hidden)&&RuntimeShapes::GetEnabled(hidden),"visibility readback contaminated native intent");
      Test::renderMeshes[hidden]=(void*)0x73080;
      Require(RuntimeShapes::GetEnabled(hidden),"Mesh handoff exposed the previous author's visibility");
      RuntimeShapes::SetEnabled(hidden,false);
      Test::Enabled(hidden,true);
      Require(RuntimeShapes::GetEnabled(hidden),"stale Mesh binding shadowed the replacement's native flag");
      RuntimeShapes::SetEnabled(hidden,false);
      RuntimeShapes::RetireRenderer(hidden);
      Test::Enabled(hidden,true);
      Require(RuntimeShapes::GetEnabled(hidden),"retired Mesh intent shadowed the replacement's native flag");
      Test::renderMeshes[hidden]=mesh;
      Require(!RuntimeShapes::GetEnabled(hidden),"returning Mesh lost the native disable");
      RuntimeShapes::RegisterRenderer(hidden,mesh,true);
      RuntimeShapes::SetEnabled(hidden,true);
      state(1,0);
      bool otherThread=true;std::thread reader([&]{otherThread=RuntimeShapes::GetEnabled(hidden);});reader.join();
      Require(!otherThread,"off-thread getter read main-thread-owned visibility bindings");
      auto unrelated=(void*)0x74000;Test::renderEnabled[unrelated]=0;
      Require(!RuntimeShapes::GetEnabled(unrelated),"unbound getter changed actual native state");
      RuntimeShapes::enabled=false;Require(!RuntimeShapes::GetEnabled(renderers[0][0]),"disabled runtime still virtualizes visibility");RuntimeShapes::enabled=true;
      RuntimeShapes::bound=bound;RuntimeShapes::retiredNativeIntents=retired;RuntimeShapes::specs=specs;RuntimeShapes::variables=variables;
      RuntimeShapes::api=api;RuntimeShapes::originalEnabledSetter=setter;RuntimeShapes::originalEnabledGetter=getter;
      RuntimeShapes::originalRendererMask=rendererMask;
      RuntimeControls::valueRevision=revision;RuntimeShapes::boundCount=unsigned(bound.size());
      Test::renderMeshes.clear();Test::renderEnabled.clear();Test::meshes.clear();
      Require(Test::handles.empty(),"model snapshot regression leaks managed handles");
      std::cout<<"PASS three-state world/UI snapshot replay, ultimate model reuse, real native disable and unrelated Renderer\n";
    }
    // Integration against the actual author package: model completion,
    // provenance registration, every switch declaration, per-instance writes,
    // native enable arbitration, physical edges and preference round-trip.
    stage="real Mod fixture";
    if (argc==2) {
      // Use the production Format 3 author reader. EiemDirectory::Load is the
      // old EFFRES-container reader and cannot open current author files.
      auto authorCatalog=std::make_shared<EiemDemandAuthorResources::Catalog>(std::filesystem::u8path(argv[1]));
      auto package=EiemDemandNativeAssembly::Author(authorCatalog).package;
      const auto fixtureFiles=authorCatalog->FileFingerprints();
      auto temp=std::filesystem::absolute("diagnostics/resource-directory-entry-20261003/v25-part-key-controls/state-fixture-"+std::to_string(GetCurrentProcessId()));
      std::filesystem::create_directories(temp);auto authorRoot=package.root;
      for(const auto& resource:fixtureFiles) {
        auto path=temp/std::filesystem::u8path(resource.first);std::filesystem::create_directories(path.parent_path());
        std::filesystem::copy_file(authorRoot/std::filesystem::u8path(resource.first),path,std::filesystem::copy_options::overwrite_existing);
      }
      package.root=temp;
      // Exercise the physical bindings independently of the user's persisted
      // permission to enable them. Never change the installed Mod's INI.
      package.keySwitchEnabled=true;
      package.defaults["$press_test"]=0;
      package.bindings.push_back({"pressFixture","$press_test","press",{'K',MOD_CONTROL},{7},1});
      // Some author packages show every garment by default. Select a declared
      // cycle state in this isolated fixture so helper completion really tests
      // author hiding as well as a genuine native disable; never edit the Mod.
      auto initialValues=package.defaults;size_t hiddenCount=0;
      for(const auto& key:package.bindings)if(key.type=="cycle")for(auto value:key.values) {
        auto values=package.defaults;values[key.variable]=value;size_t hidden=0;
        for(const auto& part:package.parts)if(part.second.visible&&part.second.visible->Evaluate(values)==0)++hidden;
        if(hidden>hiddenCount){initialValues=std::move(values);hiddenCount=hidden;}
      }
      Require(hiddenCount>1,"author fixture needs two switchable hidden parts alongside a native disable");
      package.defaults=std::move(initialValues);
      auto graph=std::make_shared<const std::vector<Package>>(std::vector<Package>{package});
      const auto savedApi=RuntimeShapes::api;const auto savedSpecs=RuntimeShapes::specs;
      const auto savedVariables=RuntimeShapes::variables;const auto savedKeys=RuntimeShapes::keys;
      const auto savedHeld=RuntimeShapes::held;const auto savedGraph=RuntimeShapes::controlGraph;
      const auto savedSetter=RuntimeShapes::originalEnabledSetter;
      RuntimeShapes::LoadControls(graph);
      for(const auto& rule:package.rules)if(!rule.second.skip)for(const auto& target:rule.second.targets)for(const auto& part:rule.second.parts){
        const auto& stable=RuntimeControls::specs.at(RuntimePartName(package,part,target.second));
        const auto& legacy=RuntimeControls::specs.at(LegacyRuntimePartName(package,part,target.second));
        Require(stable.package==legacy.package&&stable.part==legacy.part&&stable.channels==legacy.channels&&stable.controls==legacy.controls&&stable.material==legacy.material,"legacy and stable Mesh controls differ");
      }
      Require(RuntimeShapes::keys.at(package.id).size()==package.bindings.size(),"non-shape package bindings omitted");
      RuntimeShapes::api.name=(void*)0x306;RuntimeShapes::api.mesh=(void*)0x303;
      RuntimeShapes::api.vertexCount=(void*)0x307;RuntimeShapes::api.getEnabled=(void*)0x308;
      RuntimeShapes::api.shapeCount=(void*)0x309;RuntimeShapes::api.modelRenderers=(void*)0x310;
      RuntimeShapes::api.shapeName=(void*)0x318;
      RuntimeShapes::api.getWeight=(void*)0x304;RuntimeShapes::api.setWeight=(void*)0x305;
      RuntimeShapes::api.rendererType=(void*)0x311;RuntimeShapes::api.alive=(void*)1;
      RuntimeShapes::originalEnabledSetter=Test::Enabled;
      std::set<std::string> parts;std::map<std::string,void*> firstRenderer;
      Test::modelRenderers[0].header.count=Test::modelRenderers[1].header.count=0;uintptr_t identity=0x10000;
      for (const auto& row:RuntimeShapes::specs) {
        const auto& spec=row.second;
        if (!spec.visible || !RuntimeVisibility(*spec.visible) || !parts.insert(spec.part).second) continue;
        auto mesh=(void*)identity++;Test::MakeMesh(mesh,spec);
        for(int instance=0;instance<2;++instance) {
          auto renderer=(void*)identity++;Test::renderMeshes[renderer]=mesh;Test::renderEnabled[renderer]=1;
          auto& model=Test::modelRenderers[instance];Require(model.header.count<128,"fixture model renderer extent");model.values[model.header.count++]=renderer;
          if (!instance) firstRenderer[spec.part]=renderer;
        }
      }
      // EntityMaterialController.Init can run before the model part captures
      // its Renderer enabled baseline. Authored defaults must not contaminate
      // that native snapshot or later SetRendererVisible will replay them as
      // native disable requests and permanently suppress hidden parts.
      auto initializeController=[&](unsigned instance=0) {
      Test::controllerModel=instance;
      const auto savedClass=il2cpp_object_get_class;
      const auto savedFields=il2cpp_class_get_fields;
      const auto savedParent=il2cpp_class_get_parent;
      const auto savedFieldName=il2cpp_field_get_name,savedClassName=il2cpp_class_get_name,savedNamespace=il2cpp_class_get_namespace;
      const auto savedFieldValue=il2cpp_field_get_value;
      il2cpp_object_get_class=[](void* object)->void*{return Test::renderMeshes.count(object)?(void*)0x314:(void*)0x315;};
      il2cpp_class_get_fields=[](void*,void** iterator)->void*{auto index=uintptr_t(*iterator);if(index>=2)return nullptr;*iterator=(void*)(index+1);return(void*)(index+1);};
      il2cpp_field_get_name=[](void* field)->const char*{return field==(void*)1?"_items":"_size";};
      il2cpp_field_get_value=[](void*,void* field,void* output){if(field==(void*)1)*(void**)output=&Test::modelRenderers[Test::controllerModel];else *(int*)output=int(Test::modelRenderers[Test::controllerModel].header.count);};
      il2cpp_class_get_parent=[](void*)->void*{return nullptr;};
      il2cpp_class_get_name=[](void* klass)->const char*{return klass==(void*)0x314?"SkinnedMeshRenderer":"fixture";};
      il2cpp_class_get_namespace=[](void* klass)->const char*{return klass==(void*)0x314?"UnityEngine":"fixture";};
      RuntimeShapes::Init((void*)0x316,(void*)0x317,nullptr,nullptr,false,nullptr);
      il2cpp_object_get_class=savedClass;il2cpp_class_get_fields=savedFields;il2cpp_class_get_parent=savedParent;
      il2cpp_field_get_name=savedFieldName;il2cpp_class_get_name=savedClassName;il2cpp_class_get_namespace=savedNamespace;il2cpp_field_get_value=savedFieldValue;
      };
      initializeController();
      Require(RuntimeShapes::bound.size()==parts.size(),"material initialization did not register provisional controls");
      for(const auto& binding:RuntimeShapes::bound){
        Require(Test::renderEnabled.at(binding.first),"material Init hid an author part before the game's initial Renderer snapshot");
        const auto& spec=RuntimeShapes::specs.at(binding.second.marker);
        RuntimeShapes::ApplyVisibility(binding.first,RuntimeShapes::bound.at(binding.first),spec);
        Require(Test::renderEnabled.at(binding.first),"a frame before model completion contaminated the native Renderer snapshot");
        RuntimeShapes::SetEnabled(binding.first,false);
        Require(!Test::renderEnabled.at(binding.first),"pending model lost a real native disable request");
        RuntimeShapes::SetEnabled(binding.first,true);
        Require(Test::renderEnabled.at(binding.first),"pending model filtered a native enable before baseline capture");
      }
      auto pendingControls=RuntimeControls::Prepare(graph,settings.Get());
      RuntimeControls::MergeLive(pendingControls,Test::KeyDown);
      RuntimeControls::Swap(pendingControls);
      for(const auto& binding:RuntimeShapes::bound)
        Require(Test::renderEnabled.at(binding.first),"controls-only reload contaminated an unfinished model's enabled snapshot");
      // Native code can call the resolved Unity setter directly. Completion
      // must capture the resulting flag, even when our setter hook did not run.
      auto pendingDisabled=Test::modelRenderers[0].values[0];
      Test::Enabled(pendingDisabled,false);
      const auto nativeSnapshot=Test::renderEnabled;
      RuntimeShapes::RegisterModel((void*)0x312);
      Require(!parts.empty() && RuntimeShapes::bound.size()==parts.size(),"first model control registration incomplete");
      for(const auto& binding:RuntimeShapes::bound) {
        Require(binding.second.modelReady && binding.second.nativeEnabled==bool(nativeSnapshot.at(binding.first)),
                "model completion did not capture the game's final native enabled state");
        RuntimeShapes::SetEnabled(binding.first,nativeSnapshot.at(binding.first)!=0);
      }
      Require(!Test::renderEnabled.at(pendingDisabled),"completed model overrode a real native disable");
      RuntimeShapes::SetEnabled(pendingDisabled,true);
      // Repeated material init/model callbacks must preserve native intent,
      // rather than read an authored hidden flag back as native disabled.
      const auto completedFlags=Test::renderEnabled;
      std::map<void*,bool> completedIntent;
      for(const auto& binding:RuntimeShapes::bound) completedIntent[binding.first]=binding.second.nativeEnabled;
      initializeController();RuntimeShapes::RegisterModel((void*)0x312);
      Require(Test::renderEnabled==completedFlags,"late material Init changed completed control visibility");
      for(const auto& binding:RuntimeShapes::bound)
        Require(binding.second.modelReady && binding.second.nativeEnabled==completedIntent.at(binding.first),
                "repeated initialization treated authored visibility as native disabled");
      // NPCs have helper/material initialization, without any view-part or
      // dynamic-scene model completion. Use the shared helper's own list.
      initializeController(1);
      for(size_t i=0;i<Test::modelRenderers[1].header.count;++i)
        Require(!RuntimeShapes::bound.at(Test::modelRenderers[1].values[i]).modelReady,"NPC material Init prematurely completed the model");
      const auto helperOriginal=RuntimeShapes::originalHelperInit;
      const auto helperField=RuntimeShapes::helperRenderersField;
      const auto getterOriginal=RuntimeShapes::originalEnabledGetter;
      RuntimeShapes::originalHelperInit=Test::HelperInit;RuntimeShapes::helperRenderersField=(void*)3;
      RuntimeShapes::originalEnabledGetter=Test::EnabledGetter;
      const auto helperClass=il2cpp_object_get_class;
      const auto helperFields=il2cpp_class_get_fields;
      const auto helperFieldName=il2cpp_field_get_name;
      const auto helperFieldValue=il2cpp_field_get_value;
      const auto helperClassName=il2cpp_class_get_name,helperNamespace=il2cpp_class_get_namespace;
      const auto helperParent=il2cpp_class_get_parent;
      il2cpp_object_get_class=[](void* object)->void*{return Test::renderMeshes.count(object)?(void*)0x314:(void*)0x315;};
      il2cpp_class_get_name=[](void* klass)->const char*{return klass==(void*)0x314?"SkinnedMeshRenderer":"fixture";};
      il2cpp_class_get_namespace=[](void* klass)->const char*{return klass==(void*)0x314?"UnityEngine":"fixture";};
      il2cpp_class_get_parent=[](void*)->void*{return nullptr;};
      il2cpp_class_get_fields=[](void*,void** iterator)->void*{auto index=uintptr_t(*iterator);if(index>=2)return nullptr;*iterator=(void*)(index+1);return(void*)(index+1);};
      il2cpp_field_get_name=[](void* field)->const char*{return field==(void*)1?"_items":"_size";};
      il2cpp_field_get_value=[](void* receiver,void* field,void* output){
        if(field==(void*)3){++Test::helperListReads;Require(receiver==(void*)0x321,"NPC Renderer list read from a different helper");*(void**)output=Test::helperHasList?&Test::modelRenderers[1]:nullptr;}
        else if(field==(void*)1)*(void**)output=&Test::modelRenderers[1];
        else *(int*)output=int(Test::modelRenderers[1].header.count);
      };
      const auto modelReads=Test::modelReads;
      auto completeHelper=[&]{RuntimeShapes::HelperInitialized((void*)0x321,(void*)0x326);};
      Test::helperHasList=false;completeHelper();
      for(size_t i=0;i<Test::modelRenderers[1].header.count;++i)
        Require(!RuntimeShapes::bound.at(Test::modelRenderers[1].values[i]).modelReady,"helper without a Renderer list activated provisional controls");
      Test::helperHasList=true;
      auto helperDisabled=Test::modelRenderers[1].values[0];Test::Enabled(helperDisabled,false);
      const auto helperSnapshot=Test::renderEnabled;
      // Helper completion applies author controls without contaminating later
      // game snapshots, regardless of the caller that initiated the helper.
      completeHelper();
      Require(Test::helperCompletions==2,"helper original was skipped or called more than once");
      void* authoredHidden=nullptr;
      for(size_t i=0;i<Test::modelRenderers[1].header.count;++i){auto renderer=Test::modelRenderers[1].values[i];
        const auto& binding=RuntimeShapes::bound.at(renderer);
        Require(binding.modelReady,"NPC controls remain pending after the game's helper initialization");
        Require(binding.nativeEnabled==bool(helperSnapshot.at(renderer)),"helper completion lost native enabled intent");
        const auto& spec=RuntimeShapes::specs.at(binding.marker);
        Require(bool(Test::renderEnabled.at(renderer))==(binding.nativeEnabled&&spec.visible->Evaluate(RuntimeShapes::variables.at(spec.package))!=0),"NPC defaults not applied at helper completion");
        if(binding.nativeEnabled&&!Test::renderEnabled.at(renderer))authoredHidden=renderer;
      }
      Require(authoredHidden,"fixture must include an authored hidden part for native snapshot regression");
      Require(RuntimeShapes::GetEnabled(authoredHidden),"game read captured author hiding instead of native intent");
      Require(!RuntimeShapes::ActualEnabled(authoredHidden),"DLL read did not observe the author's actual hidden state");
      Require(!RuntimeShapes::GetEnabled(helperDisabled),"game read bypassed a genuine native disable");
      RuntimeShapes::SetEnabled(helperDisabled,true);
      const auto helperFlags=Test::renderEnabled;
      std::map<void*,bool> helperIntent;for(const auto& row:RuntimeShapes::bound)helperIntent[row.first]=row.second.nativeEnabled;
      completeHelper();
      Require(Test::renderEnabled==helperFlags,"reused helper completion changed authored visibility");
      for(const auto& row:RuntimeShapes::bound)Require(row.second.nativeEnabled==helperIntent.at(row.first),"reused helper captured authored hiding as native intent");
      Require(Test::modelReads==modelReads,"helper registration scanned model children instead of using the game's cached list");
      auto listReads=Test::helperListReads;RuntimeShapes::registrationPaused=true;completeHelper();RuntimeShapes::registrationPaused=false;
      Require(Test::helperListReads==listReads,"paused helper registration still queried renderers");
      Test::mainThread=0;completeHelper();Test::mainThread=1;
      Require(Test::helperListReads==listReads,"helper registration queried Unity objects outside the main thread");
      RuntimeShapes::enabled=false;completeHelper();RuntimeShapes::enabled=true;
      Require(Test::helperListReads==listReads&&Test::helperCompletions==6,"disabled helper registration skipped the original or queried a model");
      il2cpp_object_get_class=helperClass;il2cpp_class_get_fields=helperFields;
      il2cpp_field_get_name=helperFieldName;il2cpp_field_get_value=helperFieldValue;
      il2cpp_class_get_name=helperClassName;il2cpp_class_get_namespace=helperNamespace;il2cpp_class_get_parent=helperParent;
      RuntimeShapes::originalHelperInit=helperOriginal;RuntimeShapes::helperRenderersField=helperField;RuntimeShapes::originalEnabledGetter=getterOriginal;
      Require(RuntimeShapes::bound.size()==parts.size()*2,"later model control registration incomplete");
      // A target can carry visibility controls even when the authored shape
      // channel layout no longer matches the game's current Mesh. Shape
      // animation must be skipped without dropping the independent Renderer
      // visibility binding.
      const RuntimeControls::Spec* mismatchSpec=nullptr;
      for(const auto& row:RuntimeShapes::specs)
        if(row.second.visible&&!row.second.channels.empty()){mismatchSpec=&row.second;break;}
      Require(mismatchSpec,"fixture has no shaped visibility target");
      auto mismatchMesh=(void*)identity++;Test::MakeMesh(mismatchMesh,*mismatchSpec);
      ++Test::meshes[mismatchMesh].vertices;
      auto mismatchRenderer=(void*)identity++;
      Test::renderMeshes[mismatchRenderer]=mismatchMesh;Test::renderEnabled[mismatchRenderer]=1;
      RuntimeShapes::RegisterRenderer(mismatchRenderer,mismatchMesh,true);
      Require(RuntimeShapes::bound.count(mismatchRenderer),"layout mismatch dropped visibility binding");
      auto& mismatchBinding=RuntimeShapes::bound.at(mismatchRenderer);
      Require(mismatchBinding.modelReady&&!mismatchBinding.shapeCompatible,
              "layout mismatch was treated as a valid shape binding");
      RuntimeShapes::ApplyVisibility(mismatchRenderer,mismatchBinding,*mismatchSpec);
      Require(bool(Test::renderEnabled.at(mismatchRenderer))==
              (mismatchBinding.nativeEnabled&&mismatchSpec->visible->Evaluate(RuntimeControls::variables.at(mismatchSpec->package))!=0),
              "layout mismatch did not preserve visibility evaluation");
      RuntimeShapes::bound.erase(mismatchRenderer);
      auto apply=[&] {
        for(auto& binding:RuntimeShapes::bound) RuntimeShapes::ApplyVisibility(binding.first,binding.second,RuntimeShapes::specs.at(binding.second.marker));
      };
      auto verify=[&] {
        for(const auto& binding:RuntimeShapes::bound) {
          const auto& spec=RuntimeShapes::specs.at(binding.second.marker);
          bool expected=binding.second.nativeEnabled && spec.visible->Evaluate(RuntimeShapes::variables.at(spec.package))!=0;
          Require(bool(Test::renderEnabled.at(binding.first))==expected,"key state differs from actual per-part public Renderer flag");
        }
      };
      auto press=[&](UINT key,UINT modifiers=0) {
        Test::downKey=0;RuntimeShapes::PollControls(true,.016,Test::KeyDown);
        Test::downKey=key;Test::downModifiers=modifiers;RuntimeShapes::PollControls(true,.016,Test::KeyDown);apply();verify();
      };
      for (const auto& key:package.bindings) if(key.type=="cycle") {
        for(size_t step=0;step<key.values.size();++step) {
          auto before=RuntimeShapes::variables.at(package.id).at(key.variable);
          auto at=std::find(key.values.begin(),key.values.end(),before);
          auto expected=++at==key.values.end()?key.values.front():*at;
          press(key.key.vk,key.key.modifiers);
          Require(RuntimeShapes::variables.at(package.id).at(key.variable)==expected,"declared cycle ordering lost");
          for(int repeat=0;repeat<4;++repeat) RuntimeShapes::PollControls(true,.016,Test::KeyDown);
          Require(RuntimeShapes::variables.at(package.id).at(key.variable)==expected,"held cycle repeats");
        }
      }
      press('K');Require(RuntimeShapes::variables.at(package.id).at("$press_test")==0,"modifier-free chord fires");
      press('K',MOD_CONTROL);Require(RuntimeShapes::variables.at(package.id).at("$press_test")==7,"press chord target omitted");
      // Use the actual author's expressions and key domains. The fixture
      // must not assume this user's lian still belongs to NUMPAD5.
      void* renderer=nullptr;const Binding* visibilityKey=nullptr;const RuntimeControls::Spec* visibilitySpec=nullptr;
      for(const auto& part:firstRenderer)for(const auto& binding:RuntimeShapes::bound)if(binding.first==part.second){
        const auto& spec=RuntimeControls::specs.at(binding.second.marker);
        for(const auto& key:package.bindings)if(key.type=="cycle"){
          auto values=RuntimeControls::variables.at(package.id);bool on=false,off=false;
          for(auto value:key.values){values[key.variable]=value;bool visible=spec.visible->Evaluate(values)!=0;on|=visible;off|=!visible;}
          if(on&&off&&!renderer){renderer=part.second;visibilityKey=&key;visibilitySpec=&spec;}
        }
      }
      Require(renderer&&visibilityKey&&visibilitySpec,"author fixture has no switchable visible part");
      auto switchVisible=[&](bool target){for(size_t step=0;step<=visibilityKey->values.size();++step){
        if((visibilitySpec->visible->Evaluate(RuntimeControls::variables.at(package.id))!=0)==target)return;
        press(visibilityKey->key.vk,visibilityKey->key.modifiers);
      }throw std::runtime_error("author visibility target absent from cycle");};
      switchVisible(false);
      Require(!Test::renderEnabled.at(renderer),"author key does not hide its declared part");
      RuntimeShapes::SetEnabled(renderer,true);Require(!Test::renderEnabled.at(renderer),"native enable bypasses hidden author state");
      RuntimeShapes::SetEnabled(renderer,false);switchVisible(true);
      Require(!Test::renderEnabled.at(renderer),"author switch re-enables native-disabled Renderer");
      RuntimeShapes::SetEnabled(renderer,true);Require(Test::renderEnabled.at(renderer),"native enable not restored for visible author part");
      switchVisible(false);
      auto recycledMesh=Test::renderMeshes.at(renderer);
      auto nativeIntent=RuntimeShapes::bound.at(renderer).nativeEnabled;
      RuntimeShapes::RetireRenderer(renderer);
      RuntimeShapes::SetEnabled(renderer,false);
      RuntimeShapes::SetEnabled(renderer,nativeIntent);
      RuntimeShapes::RegisterRenderer(renderer,recycledMesh,true);
      Require(RuntimeShapes::bound.at(renderer).nativeEnabled==nativeIntent,
              "reused Renderer lost its native enabled intent after model release");
      switchVisible(true);
      Require(Test::renderEnabled.at(renderer),
              "reused Renderer could not show a part after returning from a released model");
      switchVisible(false);
      auto newRenderer=(void*)identity++;Test::renderMeshes[newRenderer]=Test::renderMeshes.at(renderer);Test::renderEnabled[newRenderer]=1;
      RuntimeShapes::RegisterRenderer(newRenderer,Test::renderMeshes.at(newRenderer));
      Require(!Test::renderEnabled.at(newRenderer),"new instance does not inherit current switch state");
      // Other native Renderer instances never enter the author filter.
      auto unrelated=(void*)identity++;RuntimeShapes::SetEnabled(unrelated,true);
      Require(Test::renderEnabled.at(unrelated),"unrelated native Renderer modified");
      RuntimeShapes::preferences.Flush(Log,true);
      EiemEntryPreferences disk;auto restored=disk.Load(package);
      auto reloaded=EiemDemandNativeAssembly::Author(std::make_shared<EiemDemandAuthorResources::Catalog>(temp)).package;
      Require(EiemNativeInput::PackageDigest(reloaded)==EiemNativeInput::PackageDigest(package),"state.ini changes/rejects author package digest");
      // A refresh of the unchanged package retains live key state and bindings.
      auto oldPublished=std::atomic_load(&published);auto oldGeneration=generation.load();
      auto oldPackageGeneration=RuntimeShapes::packageGeneration,oldChecked=RuntimeShapes::checkedGeneration;
      std::atomic_store(&published,graph);generation=oldGeneration+1;
      RuntimeShapes::packageGeneration=oldGeneration;RuntimeShapes::checkedGeneration=oldGeneration;
      auto currentValues=RuntimeShapes::variables.at(package.id);
      Require(RuntimeShapes::CurrentGeneration() && RuntimeShapes::variables.at(package.id)==currentValues,"unchanged refresh disables/resets switch state");
      std::atomic_store(&published,oldPublished);generation=oldGeneration;
      RuntimeShapes::packageGeneration=oldPackageGeneration;RuntimeShapes::checkedGeneration=oldChecked;
      for(const auto& key:package.persistent)
        Require(restored.at(key)==RuntimeShapes::variables.at(package.id).at(key),"persisted state failed restart round-trip");
      bool rejected=false;try {EiemEntryPreferences::Validate(package,{{"$switch_83e2d51e4c704061",9}});}catch(...){rejected=true;}
      Require(rejected,"invalid persisted multi-state domain accepted");
      RuntimeShapes::bound.clear();RuntimeShapes::retiredNativeIntents.clear();RuntimeShapes::api=savedApi;RuntimeShapes::specs=savedSpecs;
      RuntimeShapes::variables=savedVariables;RuntimeShapes::keys=savedKeys;RuntimeShapes::held=savedHeld;
      RuntimeShapes::controlGraph=savedGraph;RuntimeShapes::originalEnabledSetter=savedSetter;RuntimeShapes::boundCount=0;
      Test::renderMeshes.clear();Test::meshes.clear();Test::renderEnabled.clear();
      Require(Test::handles.empty(),"controlled Renderer lifecycle leaks managed handles");
      std::filesystem::remove(temp/"state.ini");std::filesystem::remove(temp/"mod.ini");
      std::set<std::filesystem::path> folders;
      for(const auto& resource:fixtureFiles) {auto path=temp/std::filesystem::u8path(resource.first);std::filesystem::remove(path);
        for(auto folder=path.parent_path();folder!=temp;folder=folder.parent_path())folders.insert(folder);}
      for(auto folder=folders.rbegin();folder!=folders.rend();++folder) std::filesystem::remove(*folder);
      std::filesystem::remove(temp);
      std::cout<<"PASS actual package key integration: material Init/frame/controls reload preserve native baseline until model completion; native-disable/repeated-init preserved; "<<parts.size()<<" controlled parts, "<<parts.size()*2<<" initial instances, all declared cycles, no held repeat, modifier/press, public visibility readback, native enabled intent, late-instance state, unrelated Renderer, persistent restart round-trip/domain rejection\n";
    }
#if defined(EIEM_DIAGNOSTICS)
    RENDERDOC_API_1_6_0 gpu{};
    gpu.TriggerCapture=Test::TriggerGpu;gpu.GetNumCaptures=Test::GpuCount;gpu.GetCapture=Test::GpuSaved;
    gpu.SetCaptureFilePathTemplate=Test::GpuPrefix;gpu.IsFrameCapturing=Test::GpuActive;
    RuntimeShapes::gpuCaptureApi=&gpu;RuntimeShapes::gpuCaptureEnabled=true;
    RuntimeShapes::RequestGpuCapture(0);
    Require(!Test::gpuTriggers && !RuntimeShapes::gpuCaptureTriggered,"GPU capture triggered without native snapshot assignment");
    RuntimeShapes::RequestGpuCapture(1);RuntimeShapes::RequestGpuCapture(9);
    Require(Test::gpuTriggers==1 && RuntimeShapes::gpuCaptureTriggered,"GPU probe captures repeatedly instead of once");
    RuntimeShapes::PollGpuCapture();Require(!RuntimeShapes::gpuCaptureReported,"GPU save claimed before API completion");
    Test::gpuFiles=1;RuntimeShapes::PollGpuCapture();RuntimeShapes::PollGpuCapture();
    Require(RuntimeShapes::gpuCaptureReported && Test::gpuTriggers==1,"GPU save completion/one-shot state lost");
    RuntimeShapes::gpuCaptureEnabled=false;RuntimeShapes::gpuCaptureApi=nullptr;
#endif
    std::cout<<"PASS runtime shape bridge: native Capture ABI, readiness/TLS/lifecycle preserved; refused shaped matrix request receives complete synchronous palette; native skinningRoot frame correct despite rotated source Renderer; rootBone fallback; per-Mesh slots/row layout/extent; regular frame applies/readbacks shape without Capture; per-frame deduplication; hold/focus/cycle sampling; native pending jobs untouched\n";
    return 0;
  } catch(const std::exception& e) { std::cerr<<"FAIL "<<stage<<": "<<e.what()<<'\n';return 1; }
}
