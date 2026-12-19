"""Compile real EFF recovery paths with in-memory Unity doubles (Windows, MSVC)."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def read(name):
    return (ROOT / "src" / ("eiem_entry_" + name + ".h")).read_text(encoding="utf8")


def span(text, first, end):
    start = text.index(first)
    return text[start:text.index(end, start)]


def program():
    physics = read("physics_runtime")
    game = read("game_animation_cloth")
    glob = read("global_cloth")
    bone = read("game_bone_animation")
    renderer = read("renderer_compositor")
    pipeline = read("display_actor_pipeline")
    poses = read("global_bone_pose")
    return r'''
#include <algorithm>
#include <map>
#include <set>
#include <functional>
#include <utility>
#include <vector>
#include <optional>
#include <iostream>
#include <cmath>
#include <cassert>
#include <stdexcept>
#include <cstring>
#include <cstdint>
#include "eiem_renderer_compositor_core.h"
struct MInfo { void* mp=nullptr; };
struct Mock {
    std::string name="MC_Native";
    float sim=1.f, blend=1.f, shadowSim=1.f, shadowBlend=1.f, serializedSim=.65f;
    int lod=9,ability=9,commit=0;
};
namespace RuntimeShapes {
struct Ref {
    void* handle=nullptr;
    static Ref Make(void* p,bool){return {p};}
    void* Get()const{return handle;}
};
bool Alive(void* p){return p!=nullptr;}
void* Call(void*,void* p){return p;}
}
std::string String(void* p){return static_cast<Mock*>(p)->name;}
void Log(const char*,...){}
auto il2cpp_field_get_value=+[](void* p,void* field,void* x){memcpy(x,(char*)p+(uintptr_t)field,4);};
auto il2cpp_field_set_value=+[](void* p,void* field,void* x){memcpy((char*)p+(uintptr_t)field,x,4);};
void set(void* p,float value,void*){auto& m=*(Mock*)p;m.sim=m.shadowSim=value;}
void commit(void* p,void*){auto& m=*(Mock*)p;m.shadowSim=m.sim;m.shadowBlend=m.blend;++m.commit;}
''' + span(physics,'#include <array>','void Install(void** assemblies') + r'''
}
}
using namespace Entry;
namespace EiemAuthorBoneAnimation {using TransformSample=std::array<float,10>;}
using EiemAuthorBoneAnimation::TransformSample;
namespace RuntimeBones {
void Write(void* dst,const TransformSample& pose){*(TransformSample*)dst=pose;}
void WriteLocalPosRot(void* dst,const TransformSample& pose){
    std::copy_n(pose.begin(),7,((TransformSample*)dst)->begin());
}
void WriteLocalPosRot(void* dst,const float* pos,const float* rot){
    std::copy_n(pos,3,((TransformSample*)dst)->begin());
    std::copy_n(rot,4,((TransformSample*)dst)->begin()+3);
}
std::set<void*> bones;
}
namespace G {
using RuntimeShapes::Ref;
enum class Backend{Beyond,Magica};
struct Api{
    void *compute=nullptr,*complete=nullptr;
    void *teamActive=nullptr,*running=nullptr,*getUpdateMode=nullptr,*updateMode=nullptr,*cullingSettings=nullptr,
         *cameraCullingMode=nullptr,*cameraCullingMethod=nullptr,*useDistanceCulling=nullptr,
         *distanceCullingLength=nullptr,*distanceCullingUse=nullptr,*distanceCullingValue=nullptr,
         *behaviourActive=nullptr,*setBehaviourEnabled=nullptr,
         *isProcessEnable=nullptr,*startUse=nullptr,*teamManager=nullptr,*teamSetEnable=nullptr;
    void *simulate=nullptr,*blend=nullptr,*lodProp=nullptr,*abilityLodProp=nullptr,
         *data=nullptr,*dataLod=nullptr,*dataAbilityLod=nullptr,*resetWhenWeightLow=nullptr,
         *dataSimulate=nullptr,*dataBlend=nullptr,*apply=nullptr,*setParameterChange=nullptr,
         *process=nullptr,*getTeamId=nullptr;
    bool teamDataReady=true,hasTdResetSim=true;
    size_t tdFlagOff=0,tdSimOff=8,tdFadeOff=12,tdBlendOff=16,tdResetSimOff=20;
    uint64_t tdCullMask=0x100;
} api,magicaApi;
int liveProcess=0,liveId=2,queries=0;
int replacement=0;
void* process=&liveProcess;
MInfo procMethod,teamMethod,runningMethod;
bool running=true;
std::string events;
void* Call(void* f,void* p,void** = nullptr){
    if(f&&f==magicaApi.compute)return p;
    if(f&&f==magicaApi.complete)events+='C';
    if(f&&f==magicaApi.apply)events+='W';
    if(f&&f==api.process){++queries;return process;}
    return nullptr;
}
template<class T>T Scalar(void*,void*){return T(sizeof(T)==1?int(running):liveId);}
unsigned char teams[3][24]{};
void* GetTeamDataPtrById(int id){return (id==1||id==2)?teams[id]:nullptr;}
''' + span(game,'struct Weights {','\n#endif') + span(game,'Weights Read(void* component','\n#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED') + r'''
''' + span(game,'#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED\nvoid Restore(const Ref& reference','bool Running(const Chain&') + r'''
''' + span(game,'bool Running(const Chain&','#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED') + span(game,'inline bool SyncTeamDataPtr(','inline bool SyncTeamDataDirect(') + r'''
std::unordered_set<void*> globalClothComponents;
bool RebuildStandInClothComponent(void*,bool,void* = nullptr,int32_t = 0){return false;}
void SetSkipWriting(void*,bool){}
inline bool DisableDistanceCulling(void* culling) noexcept;
''' + span(game,'#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED\nvoid ApplyStageOverride(Chain&','// Spawned stand-in character') + r'''
bool IsGlobalClothComponent(void*){return false;}
bool CanProject(){return false;}
void* mockParent=nullptr;
void* mockChild=nullptr;
bool Descendant(void* child,void* parent){return child==mockChild&&parent==mockParent;}
''' + span(game,'bool MayMove(const Chain&','Weights Read(') + span(game,'struct JobHandle {','void PreserveSegmentTwist(') + r'''
TransformSample ReadNativePose(void* p){return *(TransformSample*)p;}
void PreserveSegmentTwist(const TransformSample&,TransformSample&){}
''' + span(game,'void Complete(JobHandle&','JobHandle ReadTransform(') + span(game,'void ReadMagicaTransform(','bool CanProject()') + r'''
float td(int id){float v;memcpy(&v,teams[id]+api.tdSimOff,4);return v;}
}
#include <map>
namespace GameAnimationCloth=G;
namespace RuntimeStage{void InvalidateClothForAnimator(void*){}}
namespace RuntimeGameBones {
struct Rig {std::vector<G::Chain> cloth;bool clothBound=true,planDirty=false;};
struct Group { G::Ref animator; std::map<std::string,Rig> packages; };
std::map<void*,Group> rigs;
''' + span(bone,'void RestoreCloth(GameAnimationCloth::Chain&','void RestoreBoneSafely(') + r'''
}
''' + span(glob,'void InvalidateAnimationCloth(void* animator) {','void Active(void* object,') + r'''

namespace RuntimeGlobalCloth {
bool PreservesProjectedTwist(void*,void*,void*){return false;}
bool IsDrivenBone(void*){return false;}
}
namespace RuntimeGlobalBonePoses {bool IsDisplayDrivenChainRoot(void*,void*){return false;}}
namespace RuntimeGameBones {
using RuntimeShapes::Ref;
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
struct {void* componentTransform=nullptr;} api;
namespace DisplayPose {
struct Binding {
    struct Node {Ref source,display;};
    std::map<void*,Node> nodes;
    bool Current()const{return true;}
    void* Target(void* p)const{return nodes.at(p).display.Get();}
};
}
TransformSample ReadPose(void* p){return *(TransformSample*)p;}
''' + span(bone,'template<class PushKeyed>\nvoid ProjectDisplayCloth(', 'void PrepareClothProjection(') + r'''
}
struct DisplayActorConfig{bool applyStageClothOverride=true, holdBeyondExternally=true;};
''' + span(pipeline,'void PrepareDisplayClothProjection(', '// Pass 6b:') + r'''
void check(bool,const char*);
namespace OverlayTest {
using RuntimeShapes::Ref;
using RuntimeGameBones::ProjectDisplayCloth;
struct Clip{bool clipClock=false;};
struct Bone{Ref transform;bool source=true;};
struct Rig {
    bool nativePose=true;
    std::optional<int> phase=7;
    std::optional<RuntimeGameBones::DisplayPose::Binding> storage;
    struct View {RuntimeGameBones::DisplayPose::Binding* ptr;
        auto get(){return ptr;}auto operator->(){return ptr;}operator bool()const{return ptr!=nullptr;}} display;
    Ref animator;
    int lastDisplayFrame=10,package=0;
    Clip* clip;
    std::vector<G::Chain> cloth;
    std::map<void*,std::vector<size_t>> displayClothBones,displayClothOutputs;
    std::map<void*,TransformSample> lastSourcePoses;
    std::vector<std::pair<int*,Bone*>> plan;
};
namespace RuntimeStage {bool OwnsLiveAnimator(void*){return false;}}
namespace RuntimeShapes {int CurrentFrame(){return 11;}}
namespace RuntimeControls {
struct Player{int* Samples(const Clip&){return nullptr;}};
std::map<int,Player> animations{{0,{}}};
}
namespace AnimPipeline {
enum class ActorRole{SingleActorLive};
struct DisplayActorConfig: ::DisplayActorConfig {ActorRole role;bool replaceBody,stageActive;};
namespace CanonicalPosePipeline {using ::PrepareDisplayClothProjection;}
}
TransformSample SamplePose(const Clip&,int*,const Bone&,const int*,int phase){
    TransformSample p{};p[0]=float(phase);return p;
}
''' + span(bone,'void PrepareClothProjection(Rig&','int PrepareClothFrame(') + r'''
void run(){
    Clip clip;Rig rig;rig.clip=&clip;
    rig.display.ptr=&rig.storage.emplace();
    TransformSample source{},target{},parent{};
    Bone bone{{&source}};int track;
    rig.plan={{&track,&bone}};
    rig.display->nodes[&source]={{&source},{&target}};
    rig.display->nodes[&parent]={{&parent},{&target}};
    rig.lastSourcePoses[&source][0]=2;
    rig.lastSourcePoses[&parent][0]=5;
    Mock comp;
    auto& chain=rig.cloth.emplace_back();chain.backend=G::Backend::Magica;
    chain.component={&comp};chain.affected=true;
    for(bool beforeTail:{true,false}){
        if(!beforeTail)rig.lastDisplayFrame=11;
        G::Projection next;next.backend=G::Backend::Magica;
        std::set<void*> seen;std::optional<bool> project;
        PrepareClothProjection(rig,next,project,seen);
        std::map<void*,float> poses;
        for(auto& input:next.inputs)poses.emplace(input.transform.Get(),input.pose[0]);
        check(next.inputs.size()==2&&poses[&source]==(beforeTail?7.f:2.f)&&poses[&parent]==5,
              beforeTail?"Animator uses current phase plus retained ancestors before Tail":"Animator uses composed snapshot after Tail");
    }
}
}
void keyedOwnership(){
    struct Bone{RuntimeShapes::Ref transform;bool source=true;};
    struct {RuntimeGameBones::DisplayPose::Binding* display;std::vector<std::pair<int*,Bone*>> plan;}rig;
    RuntimeGameBones::DisplayPose::Binding ui;
    int trackId,clip=0,data=0,phase=0;
    TransformSample parent{},tip{},parentDisp{},tipDisp{};
    Bone a{{&parent}},b{{&tip}};
    rig.display=&ui;
    rig.plan={{nullptr,&a},{&trackId,&b}};
    ui.nodes[&parent]={{&parent},{&parentDisp}};ui.nodes[&tip]={{&tip},{&tipDisp}};
    auto SamplePose=[](int,int* t,Bone&,int,int){TransformSample p{};p[0]=t?3:2;return p;};
    ''' + span(bone,'  std::set<void*> effectiveKeyed;', '  // Passes 3 + 4 + 5') + r'''
    check(parentDisp[0]==2&&tipDisp[0]==3&&effectiveKeyed==std::set<void*>{&tip},
          "bind ancestor feeds pose without claiming a keyed moving bone");
}
void uiProjection(){
    using namespace G;
    Mock ui;ui.sim=.01f;ui.blend=.4f;
    int a,b,c;
    magicaApi.compute=&a;magicaApi.complete=&b;magicaApi.apply=&c;
    magicaApi.simulate=G::api.simulate;magicaApi.blend=G::api.blend;
    TransformSample src{},disp{},animated{};src[0]=1;animated[0]=2;disp[7]=3;
    RuntimeGameBones::DisplayPose::Binding display;
    display.nodes[&src]={{&src},{&disp}};
    std::vector<Chain> cloth(1);auto& chain=cloth.front();
    chain.backend=Backend::Magica;chain.component={&ui};chain.affected=chain.eligible=true;
    chain.moving.push_back({&src});
    std::map<void*,std::vector<size_t>> moves{{&src,{0}}};
    std::map<void*,TransformSample> snapshot{{&src,animated}},retained;
    auto prepare=[&](Projection& next){
        next.backend=Backend::Magica;next.magicaManager=&ui;
        std::set<void*> seen;std::optional<bool> project;
        PrepareDisplayClothProjection(nullptr,&display,{},cloth,moves,{},snapshot,next,project,seen);
    };
    magicaProjectionReady=false;
    {Projection next;prepare(next);check(events.empty()&&next.inputs.empty(),"unavailable UI jobs leave weights untouched");}
    Restore(chain);events.clear();
    magicaProjectionReady=true;
    {
        Projection next;prepare(next);
        check(events=="CW"&&next.weights.size()==1&&ui.sim==1&&ui.blend==1&&!chain.restore,
              "UI projection completes jobs before borrowing both weights");
        check(next.inputs.size()==1&&next.outputs.count(&src),"Magica projects without Beyond");
        magicaProjection=&next;
        static std::vector<uint64_t> finished;
        finished.clear();
        complete=+[](JobHandle* handle){finished.push_back(handle->group);};
        originalScheduleWrite=+[](void* args,void* p,JobHandle* result){
            auto& pose=*(TransformSample*)p;
            check(!static_cast<JobHandle*>(args)->group&&pose[0]==2,"native UI job sees animation input after dependency");
            if(magicaProjection->writing)pose[0]=4;
            result->group=magicaProjection->writing?4:2;
        };
        originalMagicaRead=+[](void* p,void*){JobHandle dep{1,0},job{};ScheduleWrite(&dep,p,&job);};
        originalMagicaWrite=+[](void* p,int,void*){JobHandle dep{3,0},job{};ScheduleWrite(&dep,p,&job);};
        ReadMagicaTransform(&src,nullptr);WriteMagicaTransform(&src,0,nullptr);magicaProjection=nullptr;
        check(finished==std::vector<uint64_t>{1,2,3,4},"finish each nonempty input and output job exactly once");
        complete=nullptr;
        check(src[0]==1&&next.wrote&&next.writtenOutputs.count(&src),"restores source after UI write job");
        const auto n=RuntimeGameBones::CopyDisplayClothOutputs(&display,true,next.outputs,retained,moves);
        check(n==1&&disp[0]==4&&disp[7]==3&&retained.at(&src)[0]==4,"UI solved bone displayed without scale loss");
    }
    check(events=="CWCW"&&ui.sim==.01f&&ui.blend==.4f,"UI job completes before native weight restore");
    Restore(chain);events.clear();
    chain.eligible=false;
    {Projection next;prepare(next);check(events.empty()&&next.weights.empty(),"keyed UI chain keeps game weights");}
    chain.eligible=true;running=false;
    {Projection next;prepare(next);check(events.empty()&&next.inputs.empty(),"inactive UI team untouched");}
    running=true;
}

namespace NativeTest {
using RuntimeShapes::Ref;
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
struct Target {
    Ref target,bone;
    bool authoredPhysics=false,inClothChain=false,clothMoving=false,failed=false,ownedByAuthorMod=false;
    bool anyApplied=false,hasApplied=false;
    uint8_t clothBackends=0;
    std::optional<TransformSample> applied;
    std::array<float,3> lastWrittenPos{};
    std::array<float,4> lastWrittenRot{0.f,0.f,0.f,1.f};
    std::vector<Target> chain;
};
struct Strand {bool anyAuthoredPhysics=false,anyInClothChain=false,ownedByAuthorMod=false;std::vector<Target> links;};
struct Rule {bool strandFlagsReady=false,failed=false,anyApplied=true;std::vector<Strand> strands;};
struct RootCache {
    std::vector<Target> bindings,interactiveBindings;
    std::vector<Rule> chainRules;
    size_t lastClothBoneCount=0;
    bool HasAny()const{return true;}
};
namespace FullResourceReload {struct {void *goTransform=(void*)1,*childCount=nullptr,*getChild=nullptr;}api;}
bool IsRuntimeGlobalClothComponent(void*){return false;}
template<class T>T Scalar(void*,void*){return T{};}
void* Call(void*,void*,void**){return nullptr;}
}
namespace RuntimeBones {bool OwnsTransformFast(void*){return false;}}
namespace G {template<class F>std::vector<Chain> Collect(void*,void*,F,bool){return {};}}
namespace NativeTest {
''' + span(poses, 'constexpr uint8_t ClothBackendBit(', 'void BindRoot(') + r'''
void replay(RootCache& cache,bool isMagica){
    ''' + span(poses[poses.index('  if (!postPose && preRanThisFrame) {'):],
               '      for (auto& b : cache.bindings) {', '\n    }\n    if (allSolvedThisFrame) return;') + r'''
}
void run(){
    TransformSample ui{},world{},fixed{},input{};input[0]=1;
    G::mockParent=&fixed;G::mockChild=&world;
    std::vector<G::Chain> chains(2);chains[0].roots.push_back({&fixed});
    chains[1].backend=G::Backend::Magica;chains[1].moving.push_back({&ui});
    RootCache cache;
    auto& strand=cache.chainRules.emplace_back().strands.emplace_back();
    for(auto* bone:{&ui,&world,&fixed}){
        Target t;t.target=t.bone={bone};t.applied=input;
        cache.bindings.push_back(t);strand.links.push_back(t);
    }
    ClassifyRootCloth(&cache,cache,&chains);
    for(bool links:{false,true}){
        cache.chainRules[0].anyApplied=links;
        for(auto& b:cache.bindings)b.failed=links;
        ui[0]=4;world[0]=3;fixed[0]=0;
        replay(cache,false);
        check(ui[0]==4&&world[0]==1&&fixed[0]==1,links?"chain keeps Magica output before Beyond":"binding keeps Magica output before Beyond");
        ui[0]=4;world[0]=3;fixed[0]=5;
        replay(cache,true);
        check(ui[0]==1&&world[0]==3&&fixed[0]==5,links?"chain keeps Beyond output before Magica":"binding keeps Beyond output before Magica");
    }
    TransformSample uiRoot{};
    chains[1].roots.push_back({&uiRoot});
    Target uiRootTarget;uiRootTarget.target=uiRootTarget.bone={&uiRoot};uiRootTarget.applied=input;
    cache.bindings.push_back(uiRootTarget);
    Target ibUi;ibUi.anyApplied=true;
    Target ibNode;ibNode.bone={&ui};ibNode.hasApplied=true;ibNode.lastWrittenPos={2.f,0.f,0.f};
    ibUi.chain.push_back(ibNode);
    cache.interactiveBindings.push_back(ibUi);
    ClassifyRootCloth(&cache,cache,&chains);
    check(cache.bindings.back().inClothChain&&(cache.bindings.back().clothBackends&2u)!=0,
          "Magica fixed root classified inClothChain with Magica backend bit");
    ui[0]=9;
    replay(cache,true);
    check(ui[0]==2.f,"interactiveBindings replay for second solver backend");
    G::mockParent=G::mockChild=nullptr;
}
}
namespace MatTest {
using EiemRender::VecPropOverride;
namespace UnityApi {
struct Vec4Aligned { float v[4]; };
bool Alive(void* a){return a!=nullptr;}
void get(void* p,int,Vec4Aligned* dst){*dst=*static_cast<Vec4Aligned*>(p);}
auto matGetColorIcall=get, matGetVectorIcall=get;
void *matGetColor=nullptr,*matGetVector=nullptr,*matSetColor=nullptr;
void SetMatVector(void* p,int,Vec4Aligned value){*static_cast<Vec4Aligned*>(p)=value;}
}
template<class T>T Scalar(void*,void*,void**){throw std::runtime_error("unexpected fallback");}
void Call(void*,void* p,void** args){std::memcpy(p,args[1],sizeof(UnityApi::Vec4Aligned));}

''' + span(renderer,'inline void WriteVecOverrideToMaterial(','inline void ApplyKeywordsDiff(') + r'''
bool alpha(){
    UnityApi::Vec4Aligned base{{.1f,.2f,.3f,1.f}},live{{.7f,.8f,.9f,1.f}};
    void *curSlot0=&live,*baseMatPtr=&base;
    VecPropOverride ov{};ov.mask=8;ov.colorMask=8;ov.values[3]=.4f;
    ''' + span(renderer,'void* readBase = ','for (const auto& [id, val] : direct.floats)') + r'''
    WriteVecOverrideToMaterial(curSlot0,readBase,1,ov);
    return live.v[0]==.7f&&live.v[1]==.8f&&live.v[2]==.9f&&live.v[3]==.4f&&base.v[3]==1;
}
}
namespace SlotTest {
using RuntimeShapes::Ref;
using EiemRender::PerDrawPatch;
''' + span(renderer,'struct SurfaceLayer {','// Layer 2 (Highest)') + r'''
struct Record {
    struct {
        bool externalMaterialOverride=false, gameReplacingSlot0=true;
        Ref slot0Material,slot0Shader;
        std::string slot0BaseName;
    } native;
    struct { Ref switchMaterial,switchShader,originalMaterial;std::string switchBaseName;
        bool active=false,tracksVisibility=false,isOutgoingClone=false,hasSwitchCapability=false;
    } layer0;
    SurfaceLayer layer1;
    struct { bool active=false;Ref expectedSourceMaterial,expectedSourceShader;std::string expectedSourceBaseName;
        std::optional<bool> dissolveVisible;
    } layer2;
    struct { Ref clonedMaterial;bool suppressed=false,blockInstalled=false,usingPooledClone=false;PerDrawPatch appliedPerDraw; } hw;
    void* rawPtr=nullptr;
    bool countedVis=false,countedMat=false,countedBlock=false,countedPerDraw=false,retiredIntentOnly=false;
    uint32_t dirty=0;
    bool helperInitDetached=false,retiring=false;
} record;
int src,selected,overlay,unrelated,deadMat,flushes=0,syncs=0,rawAssigns=0;
void* current=&overlay;
namespace UnityApi {
bool rendererSharedMaterial=true;
void* GetSharedMaterial(void*){return current;}
bool Alive(void* p){return p!=nullptr&&p!=&deadMat;}
std::string Name(void*){return {};}
}
void AssignSlot0MaterialRaw(void*,void* m){current=m;++rawAssigns;}
std::atomic<bool> watchMaterialChanges{false};
namespace RuntimeCharacterSurface {int notified=0;void OnMaterialsChanged(void*){++notified;}}
Record* FindRecord(void*){return &record;}
bool MatchesMaterialFamily(void* p,void* ref,void*,const std::string&){return p==ref;}
bool IsGameReplacingMaterial(void*,void* p){return p==&overlay;}
bool SameMaterialShader(void*,void*,void*){return true;}
void CaptureNativeSlot0(Record& rec,void* mat){rec.native.slot0Material={mat};}
void CaptureShaderInfo(void*,Ref&,std::string&){}
std::string StripMaterialInstanceSuffix(std::string s){return s;}
void SyncGameRendererInfoSourceSlot0(void*,void* m){if(m==&selected)++syncs;}
std::unordered_set<void*> pendingMaterialRestores;
namespace RuntimeShapes {int notified=0;void OnExternalSlotChanged(void*){++notified;}}
using RendererRecord=Record;
std::atomic<uint32_t> activeVisCount{},activeMatCount{},activeBlockCount{},activePerDrawCount{};
void SyncPerDrawKey(void*,bool){}
namespace UnityApi {void MarkDetachableHelperComponent(void*){}}
''' + span(renderer,'inline void SyncCounter(', 'inline void SyncPerDrawKey(') + span(renderer,'inline void UpdateRecordCounters(', 'inline void ClearRecordCounters(') + r'''
void FlushRecord(Record& rec){++flushes;UpdateRecordCounters(rec);rec.dirty=0;}
Record& GetOrCreateRecord(void* r){record.rawPtr=r;return record;}
void MaybeEraseRecord(void*){}
''' + span(renderer,'inline void SetSurfaceLayer(', 'inline void ClearSurfaceLayer(') + r'''
''' + span(renderer,'inline bool SyncExternalOverrideIfRestored(', 'inline bool HasInstalledBlock(') + r'''
}
int failures=0;
void check(bool ok,const char* label){
    std::cout<<(ok?"PASS ":"FAIL ")<<label<<"\n";
    if(!ok)++failures;
}
int main(){
 std::cout<<std::unitbuf;
 using namespace PhysicsRuntime;
 enabled=true;SetHasModPhysicsGroups(true);
 simField=G::api.simulate=(void*)offsetof(Mock,sim);blendField=G::api.blend=(void*)offsetof(Mock,blend);
 shadowSimField=(void*)offsetof(Mock,shadowSim);shadowBlendField=(void*)offsetof(Mock,shadowBlend);
 lodField=G::api.lodProp=(void*)offsetof(Mock,lod);abilityLodField=G::api.abilityLodProp=(void*)offsetof(Mock,ability);
 originalSetWeight=originalSetWeightIgnorePlaying=set;originalApplyAnimProps=commit;

 G::api.process=&G::procMethod;G::api.getTeamId=&G::teamMethod;G::api.running=&G::runningMethod;
 Mock native,auth,global;
 SetWeight(&native,0,nullptr);check(native.sim==0,"native reset");
 SetWeightIgnorePlaying(&native,1,nullptr);check(native.sim==1,"native resume");
 Mock stage[7];
 for(int i=0;i<7;++i){
    Mock& m=stage[i];G::Chain chain{};chain.component={&m};chain.eligible=true;
    if(i==5)m.sim=.4f;
    G::ApplyStageOverride(chain,false);
    if(i<4){m.sim=0;OnDidApplyAnimationPropertiesHook(&m,nullptr);}
    if(i==0){m.sim=1;OnDidApplyAnimationPropertiesHook(&m,nullptr);}
    if(i==1)SetWeight(&m,1,nullptr);
    if(i==2){m.sim=.95f;OnDidApplyAnimationPropertiesHook(&m,nullptr);}
    if(i==4){SetWeight(&m,0,nullptr);OnDidApplyAnimationPropertiesHook(&m,nullptr);}
    if(i==5)OnDidApplyAnimationPropertiesHook(&m,nullptr);
    if(i==6){m.sim=0;OnDidApplyAnimationPropertiesHook(&m,nullptr);CallOriginalApplyAnimProps(&m);}
    G::RestoreStageOverride(chain);
 }
 check(stage[0].sim==1,"Animator 0 then 1");
 check(stage[1].sim==1&&stage[2].sim==.95f,"setter and partial recovery");
 check(stage[3].sim==0&&stage[4].sim==0&&stage[6].sim==0,"ongoing freeze and internal callback");
 check(stage[5].sim==.4f,"unchanged pin preserves pre-stage weight");
 G::FlushPendingTeamDataSyncs();
 check(G::td(2)==0,"released chain cancels deferred writes");
 Mock actor,live,other;
 auto& group=RuntimeGameBones::rigs[&actor];group.animator={&actor};
 auto& pkg=group.packages["demo"];
 auto& tracked=pkg.cloth.emplace_back();tracked.component={&live};tracked.eligible=true;
 G::ApplyStageOverride(tracked,false);
 LockStageWeight(&other,1.f);
 InvalidateAnimationCloth(&actor);
 SetWeight(&live,0.f,nullptr);
 check(pkg.cloth.empty()&&!stageLocks.count(&live)&&live.sim==0&&live.lod==9,"invalidation restores live chain");
 check(stageLocks.count(&other)==1,"unrelated actor stays locked");
 ClearStageLocks();
 auth.name="__EFF_PKG_12345678123456781234567812345678";
 auth.sim=.65f;SetWeight(&auth,0,nullptr);OnDidApplyAnimationPropertiesHook(&auth,nullptr);
 check(auth.sim==.65f,"authored group ignores game zero weight (UI overview -1 / skill / cutscene)");
 SetWeightIgnorePlaying(&auth,0,nullptr);
 check(auth.sim==.65f,"authored group ignores SetClothSimulateWeightIgnorePlaying(0)");
 auth.sim=0;OnDidApplyAnimationPropertiesHook(&auth,nullptr);
 check(auth.sim==.65f,"Animator property zero restored to authored serialized weight");
 SetWeight(&auth,.8f,nullptr);
 check(auth.sim==.65f,"authored group ignores positive game setter");
 SetWeight(&native,.01f,nullptr);
 check(native.sim==.01f,"vanilla attack curve passes through untouched");
 SetWeight(&native,0.f,nullptr);
 check(native.sim==0.f,"vanilla zero weight passes through untouched");
 for(int i=0;i<90;++i)SetWeight(&auth,.01f,nullptr);
 check(auth.sim==.65f,"sustained attack curve ignored on authored group");
 G::Chain modChain{};modChain.component={&auth};modChain.eligible=true;modChain.authored=true;
 G::ApplyStageOverride(modChain,false);SetWeight(&auth,.01f,nullptr);G::RestoreStageOverride(modChain);
 check(auth.sim==.65f,"stage exit during attack restores authored weight");
 G::ApplyStageOverride(modChain,false);SetWeight(&auth,0,nullptr);G::RestoreStageOverride(modChain);
 check(auth.sim==.65f,"stage exit during game zero curve restores authored serialized weight");
 bool attackOk=true;
 for(int cycle=0;cycle<200;++cycle){
   SetWeight(&auth,0,nullptr);
   if(cycle%2){auth.sim=.01f;OnDidApplyAnimationPropertiesHook(&auth,nullptr);}
   else SetWeightIgnorePlaying(&auth,.01f,nullptr);
   for(int frame=0;frame<30;++frame)SetWeight(&auth,.01f,nullptr);
   attackOk=attackOk&&auth.sim==.65f;
 }
 check(attackOk,"200 zero/low game weight cycles never zero authored weight");
 {
   Mock serAuth;
   serAuth.name="__EFF_PKG_87654321876543218765432187654321";
   serAuth.sim=.01f;serAuth.serializedSim=.72f;serAuth.blend=.02f;
   int dummyGetter=1;
   dataGetter=&dummyGetter;
   dataSimField=(void*)offsetof(Mock,serializedSim);
   OnDidApplyAnimationPropertiesHook(&serAuth,nullptr);
   check(std::fabs(serAuth.sim-.72f)<1e-5f,"serializedData weight wins over transient 0.01f Animator property on first classification");
   G::Chain lowBlendChain{};lowBlendChain.component={&serAuth};lowBlendChain.eligible=true;lowBlendChain.authored=true;
   G::ApplyStageOverride(lowBlendChain,false);
   OnDidApplyAnimationPropertiesHook(&serAuth,nullptr);
   check(std::fabs(serAuth.blend-.02f)<1e-5f,"authored low blendWeight (0.02) preserved during Stage override");
   G::RestoreStageOverride(lowBlendChain);
   SetWeight(&serAuth,0.f,nullptr);
   OnDidApplyAnimationPropertiesHook(&serAuth,nullptr);
   check(std::fabs(serAuth.sim-.72f)<1e-5f,"interrupted skill or UI overview zero-weight never freezes authored group");
   dataGetter=nullptr;dataSimField=nullptr;
 }
 RegisterGlobalClothComponent(&global);
 global.blend=0;OnDidApplyAnimationPropertiesHook(&global,nullptr);
 check(global.blend==0,"global pending team stays muted");
 SetGlobalClothBlend(&global,.8f);
 global.sim=0;global.blend=0;OnDidApplyAnimationPropertiesHook(&global,nullptr);
 check(global.sim==1&&global.blend==.8f,"ready global restores blend");
 UnregisterGlobalClothComponent(&global);
 global.blend=.2f;OnDidApplyAnimationPropertiesHook(&global,nullptr);
 check(global.blend==.2f,"retired global no longer pinned");
 G::pendingTeamDataSyncs.clear();memset(G::teams,0,sizeof(G::teams));
 Mock stand;G::Chain chain{};chain.component={&stand};chain.eligible=true;
 auto apply=[&](){G::ApplyStageOverride(chain,false);};
 auto flush=[](){G::FlushPendingTeamDataSyncs();};
 G::liveId=1;apply();G::liveId=2;flush();
 check(G::td(1)==0&&G::td(2)==0,"queue rejects recycled id at commit");
 memset(G::teams,0,sizeof(G::teams));
 for(int i=0;i<400;i++){apply();flush();}
 check(G::td(1)==0&&G::td(2)==1,"400 frames track new team");
 memset(G::teams,0,sizeof(G::teams));
 apply();G::process=&G::replacement;flush();
 check(G::td(2)==0,"same id different process rejected at commit");
 apply();flush();check(G::td(2)==1,"new process gets next sync");
 memset(G::teams,0,sizeof(G::teams));
 apply();G::running=false;flush();check(G::td(2)==0,"stopped process receives no sync");
 G::running=true;apply();G::RestoreStageOverride(chain);flush();
 check(G::td(2)==0,"unlock before solver cancels sync");
 G::procMethod.mp=(void*)+[](void*,void*)->void*{return G::process;};
 G::runningMethod.mp=(void*)+[](void*,void*)->unsigned char{return G::running;};
 G::teamMethod.mp=(void*)+[](void*,void*)->int{return G::liveId;};
 apply();flush();check(G::td(2)==1,"direct getters sync live team");
 G::RestoreStageOverride(chain);
 NativeTest::run();
 keyedOwnership();
 uiProjection();
 OverlayTest::run();
 check(MatTest::alpha(),"VFX clone alpha preserves live RGB");
 {
    using namespace SlotTest;
    record.layer0.originalMaterial={&src};record.layer0.switchMaterial={&selected};
    record.native.slot0Material={&src};
    SyncExternalOverrideIfRestored(&record);
    check(!flushes&&record.native.gameReplacingSlot0,"active VFX owns slot");
    current=&unrelated;SyncExternalOverrideIfRestored(&record);
    check(!flushes,"unrelated material not replaced");
    record.rawPtr=&record;
    UpdateRecordCounters(record);
    current=&src;CheckPendingMaterialRestores(7);
    check(!flushes,"pending restore respects frame interval");
    CheckPendingMaterialRestores(8);
    check(SlotTest::RuntimeShapes::notified==1&&pendingMaterialRestores.empty(),"pending restore notifies once");
    check(flushes==1&&syncs==1&&!record.native.gameReplacingSlot0,"silent restore rebinds switch and source");
    SyncExternalOverrideIfRestored(&record);
    check(flushes==1,"no repeated rebind");
    record.layer0={};
    record.layer1.active=true;
    record.layer1.keywords.emplace_back("TEST_SURFACE",true);
    for(bool external : {false,true}){
        const int before=flushes;
        current=external?&unrelated:&overlay;
        record.native.externalMaterialOverride=external;
        record.native.gameReplacingSlot0=!external;
        UpdateRecordCounters(record);
        CheckPendingMaterialRestores(16);
        check(flushes==before,"surface keeps live VFX and unrelated material");
        current=&src;
        CheckPendingMaterialRestores(24);
        CheckPendingMaterialRestores(32);
        check(flushes==before+1&&!record.native.externalMaterialOverride&&!record.native.gameReplacingSlot0&&
              pendingMaterialRestores.empty()&&syncs==1,external?"surface resumes after external slot":"surface resumes after same-shader dash");
    }
    record.native.externalMaterialOverride=true;
    record.layer1={};
    record.layer1.active=true;
    record.layer1.visible=true;
    UpdateRecordCounters(record);
    check(pendingMaterialRestores.empty(),"visibility alone does not schedule material queries");
    record.layer1.perDraw.mask=1;
    UpdateRecordCounters(record);
    CheckPendingMaterialRestores(40);
    check(!record.native.externalMaterialOverride&&pendingMaterialRestores.empty(),"per-draw resumes after silent restore");
    SetSurfaceLayer(&record,{});
    record.native={};
    record.native.gameReplacingSlot0=false;
    SurfaceLayer block;
    block.floats.emplace_back(42,.7f);
    SetSurfaceLayer(&record,block);
    check(record.countedMat&&record.native.slot0Material.Get()==&src,"block alone tracks its native material");
    current=&unrelated;
    record.native.externalMaterialOverride=true;
    UpdateRecordCounters(record);
    block.floats.front().second=.4f;
    SetSurfaceLayer(&record,block);
    check(record.native.slot0Material.Get()==&src&&pendingMaterialRestores.count(&record),"block changes keep the pre-dash base");
    current=&src;
    CheckPendingMaterialRestores(48);
    check(!record.native.externalMaterialOverride&&pendingMaterialRestores.empty(),"property block resumes after silent restore");
    record.native.externalMaterialOverride=true;
    UpdateRecordCounters(record);
    SetSurfaceLayer(&record,{});
    check(!record.countedMat&&pendingMaterialRestores.empty(),"removing surface cancels pending restore");
    current=&overlay;
    record.native.externalMaterialOverride=false;
    record.native.slot0Material={};
    SetSurfaceLayer(&record,block);
    check(!record.native.slot0Material.Get(),"never capture live dash material as native base");
    // Verify dash vanish (cur == nullptr) yields while destroyed material pointer self-heals.
    record.layer0={};
    record.layer0.originalMaterial={&src};record.layer0.switchMaterial={&selected};
    record.native.slot0Material={&src};
    record.native.externalMaterialOverride=true;
    record.native.gameReplacingSlot0=false;
    watchMaterialChanges=true;
    RuntimeCharacterSurface::notified=0;
    const int beforeVanishFlushes=flushes, beforeVanishAssigns=rawAssigns;
    current=nullptr;
    check(!SyncExternalOverrideIfRestored(&record)&&flushes==beforeVanishFlushes&&rawAssigns==beforeVanishAssigns&&
          RuntimeCharacterSurface::notified==0,"empty sharedMaterials=[] vanish stays yielded");
    current=&deadMat;
    check(SyncExternalOverrideIfRestored(&record)&&current==&selected&&rawAssigns==beforeVanishAssigns+1&&
          !record.native.externalMaterialOverride&&RuntimeCharacterSurface::notified==1,
          "destroyed material pointer self-heals to switch material and notifies surface");
    watchMaterialChanges=false;
 }
 return failures?1:0;
}
'''

def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([vswhere, "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    vcvars = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    with TemporaryDirectory() as tmp:
        path = Path(tmp)
        (path / "check.cpp").write_text(program(), encoding="utf8")
        cmd = (f'call "{vcvars}" >nul && cl /nologo /utf-8 /EHsc /std:c++17 /MT '
               f'/I"{ROOT / "src"}" check.cpp /Fecheck.exe')
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        return subprocess.call([path / "check.exe"], cwd=tmp)


if __name__ == "__main__":
    raise SystemExit(main())
