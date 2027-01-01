"""Compile real EFF recovery paths with in-memory Unity doubles (Windows, MSVC)."""
import os
import re
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def read(name):
    return (ROOT / "src" / ("eiem_entry_" + name + ".h")).read_text(encoding="utf8")


def span(text, first, end):
    start = text.index(first)
    return text[start:text.index(end, start)]


def check_pointer_contracts():
    """These source checks must not prevent the compiled recovery suite from running."""
    pointer = read("pointer")
    frame = span(pointer, "void Frame(bool focused", "void Release() noexcept")
    # Handles may be rebuilt early. Root enumeration and bone scans must remain lazy.
    ray = re.search(r"if\s*\(\s*cur\.hasRay\s*&&\s*!state\.preEligibleScratch\.empty\(\)", frame)
    sync = re.search(r"if\s*\(\s*eligibleCount\s*>\s*0\s*\)\s*\{\s*SyncRootsIfNeeded\(\)", frame)
    assert ray and sync and ray.start() < sync.start() < frame.find("ResolveRootBones("), (
        "RuntimePointer must gate root enumeration and bone resolution on a ray and eligible handles"
    )
    bones = span(pointer, "inline void ResolveRootBones(", "\n}")
    for which in ("A", "B"):
        assert re.search(rf"bone{which}Tr\s*=\s*Ref::Make\(\s*bone{which}\s*,\s*true\s*\)", bones), (
            f"RuntimePointer cached bone {which} must use a weak handle"
        )
    transition = span(frame, "if (sceneChanged || loadingNow)", "\n  }")
    assert re.search(r"SetPointerCapture\(\s*gameHwnd\s*,\s*false\s*,\s*0u\s*,\s*0u\s*\)", transition), (
        "RuntimePointer must release capture on loading/scene transition"
    )


def program():
    physics = read("physics_runtime")
    game = read("game_animation_cloth")
    glob = read("global_cloth")
    bone = read("game_bone_animation")
    bone_anim = read("bone_animation")
    renderer = read("renderer_compositor")
    pipeline = read("display_actor_pipeline")
    poses = read("global_bone_pose")
    spawn = read("stage_spawn")
    probe = read("demand_loading_probe")
    shared_inputs = read("demand_shared_inputs")
    story = read("story")
    full_reload = read("full_resource_reload")
    registry = read("prefab_owner_registry")
    stage = read("stage")
    shapes = read("runtime_shapes")
    surface = read("character_surface")
    rquery = (ROOT / "src" / "eiem_renderer_query.h").read_text(encoding="utf8")
    maintain_authored = span(glob, "void MaintainAuthoredPhysics(", "void Frame() noexcept")
    assert "StripFixedRootWriteFlagsForComponent" not in maintain_authored, (
        "MaintainAuthoredPhysics must NOT strip FIXED root write flags from standalone type=physics chains (#29 follow-up)"
    )
    assert "entry.verified=true;" in maintain_authored and "const bool settled=entry.initialized&&(entry.rebuilt||entry.verified||entry.rebuildAttempts>=3);" in maintain_authored, (
        "MaintainAuthoredPhysics must verify healthy running authored cloth once and skip per-frame invoke storm"
    )
    has_active_ui = span(stage, "bool HasActiveUIModel() noexcept {", "} } // namespace Entry::RuntimeStage")
    assert "RefreshActorRegistry" not in has_active_ui, (
        "HasActiveUIModel() must NOT call RefreshActorRegistry() (prevents 60Hz YieldToGame/++spawnRevision storm)"
    )
    yield_stage = span(stage, "void YieldToGame() noexcept {", "void EnableOffscreenSkinning(")
    assert "sceneTransitionActive = false;" not in yield_stage and "hasActiveSceneHandle = false;" not in yield_stage and \
           "hasLastCameraPos = false;" not in yield_stage and "if (hadSlotsOrAnimators) {" in yield_stage, (
        "YieldToGame() must NOT clear scene/camera transition monitor fields or bump ++spawnRevision when slots are empty"
    )
    assert "nativeDependencyProxyFilter.MayContainPtr(" in span(shared_inputs, "NativeDependencySelection(", "struct NativeDependencyQueryScope") and \
           "nativeDependencyProxyFilter.MayContainPtr(" in span(shared_inputs, "void SharedUnloadDependencies(", "bool SharedDependencies(") and \
           "nativeDependencyProxyFilter.MayContainPtr(" in span(shared_inputs, "bool SharedDependenciesReady(", "bool SharedProxyInput("), (
        "Native dependency hooks must filter unmatched BundleProxy pointers via lock-free nativeDependencyProxyFilter"
    )
    assert "DependenciesAndAppendShared(" in shared_inputs and "fastManifestBuiltGen" in probe and "api.proxyPackField" in probe, (
        "Demand loading must fuse Dependencies+AppendShared scans, allow Bloom reject at depth 0, and avoid boxing AssetInfoPack"
    )
    helper_scope = span(renderer, "struct HelperInitScope {", "// ---- All 7 Unity Renderer Hooks")
    assert helper_scope.index("FindRecord(r)") < helper_scope.index("UnityApi::Alive(r)") and "HasAnyDetachableHelperRoots()" in helper_scope, (
        "HelperInitScope must check FindRecord before Alive and gate componentGo on tracked/detachable helpers"
    )
    apply_outputs = span(shapes, "void ApplyOutputs(", "void SweepDeadRuntimeState(")
    assert "for (auto& [renderer, binding] : bound) runLazyPass1On(renderer, binding);" not in apply_outputs and \
           "deferredInactiveRenderers.empty() && (frame & 7) == 0" in apply_outputs, (
        "RuntimeShapes::ApplyOutputs must not run duplicate runLazyPass1On and must throttle deferredInactiveRenderers"
    )
    assert "anyRuleUsesLayer" in surface and "RefreshRendererRuleFlags()" in span(surface, "void Frame(int frame", "void Install(") and "usesLayer" in rquery, (
        "RuntimeCharacterSurface must refresh anyRuleUsesLayer unconditionally in Frame/ReconcileUnified/SampleGameState"
    )
    assert "if (!Alive(comp)) return nullptr;" in read("unity_api"), (
        "UnityApi::ComponentGo must check Alive(comp) before invoking raw icall"
    )
    assert "RuntimeShapes::CurrentFrame()" in span(bone, "void UpdateCloth(", "void UpdateMagicaCloth(" if "void UpdateMagicaCloth(" in bone[bone.index("void UpdateCloth("):] else "void Tail("), (
        "UpdateCloth fast-path must use live RuntimeShapes::CurrentFrame(), never stale lastFrame"
    )
    assert "lastPruneTick" in physics and "IsAuthoredGroupImpl(" in physics, (
        "PhysicsRuntime must throttle 4096-entry pruning and coalesce authored weight lookup under one lock"
    )
    shared_tree_fn = span(shared_inputs, "bool SharedTreeInput(", "void ObserveTreeEntry(")
    assert "if(manifestOut)*manifestOut=manifest;" not in shared_tree_fn.split("auto* route=activeSharedTreeMetadata;")[0], (
        "SharedTreeInput must NOT set *manifestOut before confirming a graph match (Bloom false-positive leak)"
    )
    assert "if(manifestOut&&activeSharedTreeMetadata)*manifestOut=manifest;" in shared_tree_fn, (
        "SharedTreeInput must preserve *manifestOut for native intermediaries inside activeSharedTreeMetadata"
    )
    shared_get_fn = span(shared_inputs, "void* SharedGetOrCreate(", "void ReportSharedDependencyWait(")
    assert "SharedDependencyRetainScope::current&&SharedDependencyRetainScope::current->bound" in shared_get_fn, (
        "SharedGetOrCreate fast-path must require bound retain scope"
    )
    world_enter_fn = span(story, "void WorldPreInitEnterScene(", "void (*originalWorldRelease)")
    assert "nextIdleCheck=0;" in world_enter_fn and "NativeSceneLoading(world)" in world_enter_fn, (
        "WorldPreInitEnterScene must reset nextIdleCheck and query live NativeSceneLoading(world)"
    )
    bind_mat_fn = span(renderer, "inline void BindMaterialController(", "inline bool MatchesMaterialFamily(")
    assert "(FindRecord(r) || isTracked(r)) && UnityApi::Alive(r)" in bind_mat_fn, (
        "BindMaterialController must check pure-C++ tracked maps before calling UnityApi::Alive"
    )
    pump_npc_fn = span(spawn, "void PumpNpcModOverlays() noexcept {", "if (npcModOverlays.empty())")
    assert "overlayCheckedGenSerial" in pump_npc_fn and "effectiveWorldRevChanged = !loadingNow && worldRevChanged" in pump_npc_fn, (
        "PumpNpcModOverlays must skip worldRev scan during loading and check each NPC at most once per generation"
    )
    obs_npc_fn = span(spawn, "void ObserveNpcForModOverlay(", "void ReleaseNpcModOverlay(")
    assert "overlayEmptySmrRetries" in obs_npc_fn, (
        "ObserveNpcForModOverlay must retry boundedly when matched NPC SMRs have not mounted yet"
    )
    helper_ready_fn = span(full_reload, "void HelperReady(void* helper,bool hasModRenderers){", "void HelperReleased(")
    assert "if((rootChanged&&(oldRelevant||newRelevant))||(!rootChanged&&oldRelevant!=newRelevant))++ownerRevision;" in helper_ready_fn, (
        "HelperReady must skip ownerRevision for excluded props while still notifying on relevant add/remove/transition"
    )
    resource_get_fn = span(full_reload, "void* ResourceGet(", "void Install(")
    assert resource_get_fn.index("try{") < resource_get_fn.index("Call(api.handlePath,self)"), (
        "ResourceGet must keep Call(api.handlePath, self) inside try/catch"
    )
    dual_replay = span(poses, "if (!postPose && preRanThisFrame) {", "void* activeInteractRoot =")
    assert dual_replay.count("BonePosePhase::PostCloth") >= 3, (
        "Dual-backend PreCloth replay must skip phase=post_cloth in bindings, chainRules, and interactiveBindings"
    )
    inter_fn = span(poses, "void ApplyInteractiveBindings(", "void Apply(int frame, bool postPose, bool isMagica)")
    assert "ib.lastSolveFrame == frame" in inter_fn and "ib.lastSolveFrame = frame;" in inter_fn, (
        "ApplyInteractiveBindings must track ib.lastSolveFrame so phase=post_cloth never skips on non-cloth bones"
    )
    chain_fn = span(poses, "void ApplyChainRules(", "void ApplyInteractiveBindings(")
    assert "const float solveDt = (display && postClothOnly && phase == Phase::Both) ? 0.f : dt;" in chain_fn, (
        "ClampDisplayPostCloth must not double-step dt on phase=both DisplayPose chain rules"
    )
    assert "(postPose && allowPostClothOverride && (solved.moved || prevSlot.has_value()))" in chain_fn, (
        "ApplyChainRules must force-write explicit phase=post_cloth/both even when lk.inClothChain is false"
    )
    apply_fn = span(poses, "void Apply(int frame, bool postPose, bool isMagica)", "void ApplyToDisplay(")
    assert "anyExplicitBothSecondPass" in apply_fn, (
        "Distant skipPostClothClampForDist must not suppress explicit phase=both chain rules"
    )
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
#include <cfloat>
#include <cassert>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <cstring>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <mutex>
#include <atomic>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "eiem_native_random_access.h"
#include "eiem_control_program.h"
#include "eiem_renderer_compositor_core.h"
#include "eiem_material_switch_plan.h"
#include "eiem_rig_profile.h"
struct MInfo { void* mp=nullptr; };
struct Mock {
    std::string name="MC_Native";
    float sim=1.f, blend=1.f, shadowSim=1.f, shadowBlend=1.f, serializedSim=.65f;
    int lod=9,ability=9,commit=0;
    int32_t rawUpdateMode=0;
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
int liveProcess=0,liveId=2,queries=0,rebuildCalls=0,lastRebuildTarget=-1;
int replacement=0;
void* process=&liveProcess;
MInfo procMethod,teamMethod,runningMethod,dataMethod,getModeMethod;
bool running=true;
int32_t effUpdateMode=0;
std::string events;
void* Call(void* f,void* p,void** = nullptr){
    if(f&&f==magicaApi.compute)return p;
    if(f&&f==magicaApi.complete)events+='C';
    if(f&&f==magicaApi.apply)events+='W';
    if(f&&f==api.process){++queries;return process;}
    if(f&&f==api.data)return p;
    return nullptr;
}
template<class T>T Scalar(void* f,void*){
    if(f&&f==api.getUpdateMode)return T(effUpdateMode);
    return T(sizeof(T)==1?int(running):liveId);
}
unsigned char teams[3][24]{};
void* GetTeamDataPtrById(int id){return (id==1||id==2)?teams[id]:nullptr;}
''' + span(game,'struct Weights {','\n#endif') + span(game,'Weights Read(void* component','\n#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED') + r'''
''' + span(game,'#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED\nvoid Restore(const Ref& reference','bool Running(const Chain&') + r'''
''' + span(game,'bool Running(const Chain&','#ifndef EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED') + span(game,'inline bool SyncTeamDataPtr(','inline bool SyncTeamDataDirect(') + r'''
std::unordered_set<void*> globalClothComponents;
bool RebuildStandInClothComponent(void*,bool,void* = nullptr,int32_t targetMode = 0){
    ++rebuildCalls;lastRebuildTarget=targetMode;return true;
}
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
struct RuleMeta { EiemControlProgram::BonePosePhase phase = EiemControlProgram::BonePosePhase::Auto; };
static const RuleMeta defaultAutoRule{};
static const RuleMeta postClothRule{EiemControlProgram::BonePosePhase::PostCloth};
struct Target {
    Ref target,bone;
    const RuleMeta* rule=&defaultAutoRule;
    bool authoredPhysics=false,inClothChain=false,clothMoving=false,failed=false,ownedByAuthorMod=false;
    bool anyApplied=false,hasApplied=false;
    uint8_t clothBackends=0;
    std::optional<TransformSample> applied;
    std::array<float,3> lastWrittenPos{};
    std::array<float,4> lastWrittenRot{0.f,0.f,0.f,1.f};
    std::vector<Target> chain;
};
struct Strand {bool anyAuthoredPhysics=false,anyInClothChain=false,ownedByAuthorMod=false;std::vector<Target> links;};
struct Rule {const RuleMeta* rule=&defaultAutoRule;bool strandFlagsReady=false,failed=false,anyApplied=true;std::vector<Strand> strands;};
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
    // Verify phase=post_cloth rules are NEVER replayed before the second cloth solver!
    for(auto& b:cache.bindings){b.failed=false;b.rule=&postClothRule;}
    cache.chainRules[0].anyApplied=true;
    cache.chainRules[0].rule=&postClothRule;
    cache.interactiveBindings[0].rule=&postClothRule;
    ui[0]=7;world[0]=8;fixed[0]=6;
    replay(cache,false);
    replay(cache,true);
    check(ui[0]==7&&world[0]==8&&fixed[0]==6,
          "dual-backend PreCloth replay skips phase=post_cloth for bindings, chainRules, and interactiveBindings");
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
float (*matGetFloatIcall)(void*,int)=nullptr;
void* matGetFloat=nullptr;
void SetMatFloat(void*,int,float){throw std::runtime_error("unexpected scalar");}
void *matGetColor=nullptr,*matGetVector=nullptr,*matSetColor=nullptr;
void SetMatVector(void* p,int,Vec4Aligned value){*static_cast<Vec4Aligned*>(p)=value;}
}
template<class T>T Scalar(void*,void*,void**){throw std::runtime_error("unexpected fallback");}
void Call(void*,void* p,void** args){std::memcpy(p,args[1],sizeof(UnityApi::Vec4Aligned));}

using RuntimeShapes::Ref;
namespace EiemLoadPerformance {
enum class Operation { MaterialValueWrite };
void Add(Operation){}
}
''' + span(renderer,'struct MaterialAnimLayer {', 'struct PooledCloneKey {') + r'''
''' + span(renderer,'struct VfxWrites {', 'struct AppliedHardwareState {') + r'''
''' + span(renderer,'inline bool ReadVfxValue(', 'inline void ReleaseVfxWrites(') + r'''
bool alpha(){
    UnityApi::Vec4Aligned live{{.7f,.8f,.9f,1.f}};
    VecPropOverride ov{};ov.mask=8;ov.colorMask=8;ov.values[3]=.4f;
    VfxWrites state;
    MaterialAnimLayer layer;
    layer.animVecs.emplace_back(1,ov);
    ReconcileVfxWrites(state,&live,&layer);
    if(live.v[0]!=.7f||live.v[1]!=.8f||live.v[2]!=.9f||live.v[3]!=.4f)return false;
    live.v[1]=.2f;
    ReconcileVfxWrites(state,&live,nullptr);
    return live.v[0]==.7f&&live.v[1]==.2f&&live.v[2]==.9f&&live.v[3]==1&&state.properties.empty();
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
        Ref lastRejectedExternalMat;
        void* lastRejectedExternalSwitchMat=nullptr;
        void* lastRejectedExternalNativeMat=nullptr;
        void* lastRejectedExternalOrigMat=nullptr;
        void* lastRejectedExternalL2Mat=nullptr;
        bool lastRejectedExternalL2=false;
    } native;
    struct { Ref switchMaterial,switchShader,originalMaterial;std::string switchBaseName;
        bool active=false,tracksVisibility=false,isOutgoingClone=false,hasSwitchCapability=false;
    } layer0;
    SurfaceLayer layer1;
    struct { bool active=false;Ref expectedSourceMaterial,expectedSourceShader;std::string expectedSourceBaseName;
        std::optional<bool> dissolveVisible;
    } layer2;
    struct { Ref clonedMaterial;bool suppressed=false,blockInstalled=false,usingPooledClone=false;PerDrawPatch appliedPerDraw;
        struct BorrowedVfx { Ref material; };
        std::unique_ptr<BorrowedVfx> vfx;
    } hw;
    void* rawPtr=nullptr;
    bool countedVis=false,countedMat=false,countedBlock=false,countedPerDraw=false,retiredIntentOnly=false;
    uint32_t dirty=0;
    bool helperInitDetached=false,retiring=false;
} record;
int src,selected,overlay,unrelated,deadMat,flushes=0,syncs=0,rawAssigns=0,familyChecks=0;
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
bool MatchesMaterialFamily(void* p,void* ref,void*,const std::string&){++familyChecks;return p==ref;}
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
void SyncSuppressedKey(void*,bool){}
bool WatchesHiddenOutput(const Record& r){return r.hw.suppressed;}
namespace UnityApi {void MarkDetachableHelperComponent(void*){}}
''' + span(renderer,'inline void SyncCounter(', 'inline void SyncIndexedKey(') + span(renderer,'inline void UpdateRecordCounters(', 'inline void ClearRecordCounters(') + r'''
void FlushRecord(Record& rec){++flushes;UpdateRecordCounters(rec);rec.dirty=0;}
Record& GetOrCreateRecord(void* r){record.rawPtr=r;return record;}
void MaybeEraseRecord(void*){}
''' + span(renderer,'inline void SetSurfaceLayer(', 'inline void ClearSurfaceLayer(') + r'''
''' + span(renderer,'inline bool CompatibleGameClone(', 'inline void CaptureNativeSlot0(') + span(renderer,'inline bool SyncExternalOverrideIfRestored(', 'inline void RecheckSuppressedVisibility(') + r'''
}
namespace ClothRebuildModeTest {
using RuntimeShapes::Ref;
struct FakeData {
    int32_t _pad = 0;  // keep every field offsetof(...) non-null!
    int32_t updateMode = 10;
    int32_t dataLod = 1;
    int32_t dataAbilityLod = 1;
    uint8_t resetWhenWeightLow = 1;
    float dataSimulate = 0.75f;
    float dataBlend = 0.85f;
};
struct FakeProc {
    bool flagBuild = false;
    bool running = false;
    int32_t teamUpdateMode = -1;
};
struct FakeComp {
    int32_t _pad = 0;  // keep every field offsetof(...) non-null!
    FakeData data;
    FakeProc proc;
    int32_t lodProp = 1;
    int32_t abilityLodProp = 1;
    bool behaviourEnabled = true;
    bool canBuild = true;
    int disableCalls = 0;
    int enableCalls = 0;
    int endUseCalls = 0;
    int disableAutoBuildCalls = 0;
    int initPropCalls = 0;
    int buildAndRunCalls = 0;
    int paramChangeCalls = 0;
    float writtenSim = -1.f;
    float writtenBlend = -1.f;
};
enum class Backend { Beyond, Magica };
struct Weights { float simulate = 1.f, blend = 1.f; };
struct StandInConfigResult {
    size_t total = 0, vanilla = 0, modeChanged = 0, cullChanged = 0, lodChanged = 0, rebuilt = 0, runningAlready = 0;
};
int mProcess, mRunning, mSetEnabled, mEndUse, mData, mDisableAuto, mInitProp, mBuildAndRun, mBehaviourActive, mSetParam;
struct {
    void *process = &mProcess, *running = &mRunning, *setBehaviourEnabled = &mSetEnabled, *endUse = &mEndUse;
    void *data = &mData, *updateMode = (void*)offsetof(FakeData, updateMode);
    void *cullingSettings = nullptr, *cameraCullingMode = nullptr, *cameraCullingMethod = nullptr;
    void *dataLod = (void*)offsetof(FakeData, dataLod), *dataAbilityLod = (void*)offsetof(FakeData, dataAbilityLod);
    void *resetWhenWeightLow = (void*)offsetof(FakeData, resetWhenWeightLow);
    void *dataSimulate = (void*)offsetof(FakeData, dataSimulate), *dataBlend = (void*)offsetof(FakeData, dataBlend);
    void *lodProp = (void*)offsetof(FakeComp, lodProp), *abilityLodProp = (void*)offsetof(FakeComp, abilityLodProp);
    void *disableAutoBuild = &mDisableAuto, *initProperties = &mInitProp, *buildAndRun = &mBuildAndRun;
    void *behaviourActive = &mBehaviourActive, *setParameterChange = &mSetParam;
    bool teamDataReady = false;
} api;
inline void il2cpp_field_get_value(void* obj, void* field, void* out) {
    if (field == api.resetWhenWeightLow) {
        memcpy(out, (char*)obj + (uintptr_t)field, 1);
    } else {
        memcpy(out, (char*)obj + (uintptr_t)field, 4);
    }
}
inline void il2cpp_field_set_value(void* obj, void* field, void* in) {
    if (field == api.resetWhenWeightLow) {
        memcpy((char*)obj + (uintptr_t)field, in, 1);
    } else {
        memcpy((char*)obj + (uintptr_t)field, in, 4);
    }
}
void* Call(void* method, void* self, void** args = nullptr) {
    if (method == api.process) return &static_cast<FakeComp*>(self)->proc;
    if (method == api.data) return &static_cast<FakeComp*>(self)->data;
    if (method == api.setBehaviourEnabled) {
        auto* c = static_cast<FakeComp*>(self);
        const bool on = *(unsigned char*)args[0] != 0;
        c->behaviourEnabled = on;
        if (on) {
            ++c->enableCalls;
            if (c->proc.flagBuild) c->proc.running = true;  // Unity OnEnable -> StartUse on already-built proc
        } else {
            ++c->disableCalls;
            c->proc.running = false;
        }
        return nullptr;
    }
    if (method == api.endUse) {
        auto* p = static_cast<FakeProc*>(self);
        p->running = false;  // Clears Flag_UpdateUse (0x8000), NEVER clears Flag_Build (0x20)
        auto* c = reinterpret_cast<FakeComp*>(reinterpret_cast<char*>(p) - offsetof(FakeComp, proc));
        ++c->endUseCalls;
        return nullptr;
    }
    if (method == api.disableAutoBuild) { ++static_cast<FakeComp*>(self)->disableAutoBuildCalls; return nullptr; }
    if (method == api.initProperties) { ++static_cast<FakeComp*>(self)->initPropCalls; return nullptr; }
    if (method == api.setParameterChange) {
        auto* c = static_cast<FakeComp*>(self);
        ++c->paramChangeCalls;
        c->proc.teamUpdateMode = c->data.updateMode;
        return nullptr;
    }
    return nullptr;
}
template<class T> T Scalar(void* method, void* self) {
    if (method == api.running) return T(static_cast<FakeProc*>(self)->running ? 1 : 0);
    if (method == api.behaviourActive) return T(static_cast<FakeComp*>(self)->behaviourEnabled ? 1 : 0);
    if (method == api.buildAndRun) {
        auto* c = static_cast<FakeComp*>(self);
        ++c->buildAndRunCalls;
        // Mirrors GameAssembly.dll BeyondBoneCloth::BuildAndRun (0x76e5be2):
        // returns false whenever Flag_Build (0x20) is already set!
        if (c->proc.flagBuild || !c->canBuild) return T(0);
        c->proc.flagBuild = true;
        c->proc.running = true;
        c->proc.teamUpdateMode = c->data.updateMode;
        return T(1);
    }
    return T(0);
}
bool DisableDistanceCulling(void*) noexcept { return false; }
namespace PhysicsRuntime {
float AuthoredSerializedWeight(void* comp) { return static_cast<FakeComp*>(comp)->data.dataSimulate; }
void ForceSetWeightIgnorePlaying(void*, float) {}
}
void Write(void* comp, Weights w, Backend) {
    static_cast<FakeComp*>(comp)->writtenSim = w.simulate;
    static_cast<FakeComp*>(comp)->writtenBlend = w.blend;
}
void SetSkipWriting(void*, bool) {}
void QueueTeamDataSync(Ref, float, void*, float) {}
''' + span(game, 'inline bool RebuildStandInClothComponent(', 'inline std::unordered_set<void*> globalClothComponents;') + r'''
void run() {
    // Case 1: Already running (UIModels preview-to-unscaled 10 -> 2).
    {
        FakeComp c;
        c.proc.flagBuild = true;
        c.proc.running = true;
        c.data.updateMode = 10;
        StandInConfigResult stats{};
        const bool ok = RebuildStandInClothComponent(&c, true, &stats, 2);
        check(ok && c.data.updateMode == 2 && c.proc.teamUpdateMode == 2 &&
              c.disableCalls == 0 && c.endUseCalls == 0 && c.buildAndRunCalls == 0 &&
              c.paramChangeCalls == 1 && stats.modeChanged == 1 && stats.rebuilt == 1 &&
              std::fabs(c.writtenBlend - 0.85f) < 1e-5f,
              "RebuildStandInClothComponent switches running cloth updateMode 10->2 in-place via SetParameterChange (ok=1)");
    }
    // Case 2: Fresh unbuilt stand-in (0 -> BuildAndRun).
    {
        FakeComp c;
        c.proc.flagBuild = false;
        c.proc.running = false;
        c.data.updateMode = 10;
        const bool ok = RebuildStandInClothComponent(&c, false, nullptr, 0);
        check(ok && c.proc.flagBuild && c.proc.running && c.data.updateMode == 0 &&
              c.proc.teamUpdateMode == 0 && c.buildAndRunCalls == 1 && c.paramChangeCalls == 1,
              "RebuildStandInClothComponent builds fresh unbuilt cloth via BuildAndRun");
    }
    // Case 3: Previously built but disabled (Flag_Build=1, Running=0) -> OnEnable StartUse + SetParameterChange succeeds.
    {
        FakeComp c;
        c.proc.flagBuild = true;
        c.proc.running = false;
        c.behaviourEnabled = false;
        c.data.updateMode = 10;
        const bool ok = RebuildStandInClothComponent(&c, true, nullptr, 2);
        check(ok && c.proc.running && c.data.updateMode == 2 && c.proc.teamUpdateMode == 2 &&
              c.buildAndRunCalls == 1 && c.paramChangeCalls == 1,
              "RebuildStandInClothComponent recovers disabled already-built cloth (ok=1)");
    }
    // Case 4: Truly broken/unbuildable cloth still returns false so caller retries.
    {
        FakeComp c;
        c.proc.flagBuild = false;
        c.proc.running = false;
        c.canBuild = false;
        const bool ok = RebuildStandInClothComponent(&c, true, nullptr, 2);
        check(!ok && !c.proc.running,
              "RebuildStandInClothComponent returns ok=0 for unbuildable cloth");
    }
    // Case 5: ApplyStageOverride detects raw SerializeData.updateMode==10 even when GetClothUpdateMode returns 0 (Normal).
    {
        G::api.data = &G::dataMethod;
        G::api.updateMode = (void*)offsetof(Mock, rawUpdateMode);
        G::api.getUpdateMode = &G::getModeMethod;
        G::effUpdateMode = 0;  // GameAssembly.dll GetClothUpdateMode maps 10 -> 0/1/2, NEVER returning 10!
        G::rebuildCalls = 0;
        G::lastRebuildTarget = -1;
        Mock m;
        m.rawUpdateMode = 10;
        G::Chain ch{}; ch.component = {&m}; ch.eligible = true; ch.authored = true;
        G::ApplyStageOverride(ch, true, 0);
        check(G::rebuildCalls == 1 && G::lastRebuildTarget == 0,
              "ApplyStageOverride detects rawMode==10 even when GetClothUpdateMode returns 0");
        G::RestoreStageOverride(ch);
        G::api.data = nullptr; G::api.updateMode = nullptr; G::api.getUpdateMode = nullptr;
    }
}
}
namespace AuthoredClothSafetyTest {
using RuntimeShapes::Ref;
struct FakeInertia {
    int32_t _pad = 0;  // keep every field offsetof(...) non-null!
    int32_t teleportMode = 0;
    float teleportDistance = 0.5f;
    float teleportRotation = 90.f;
};
struct FakeData {
    int32_t _pad = 0;  // keep every field offsetof(...) non-null!
    int32_t dataLod = 999;
    int32_t dataAbilityLod = 999;
    FakeInertia* inertia = nullptr;
    uint8_t resetWhenWeightLow = 0;  // offset >= 24, distinct from all FakeInertia field offsets
};
struct FakeComp {
    int32_t _pad = 0;  // keep every field offsetof(...) non-null!
    FakeData data;
    int32_t lodProp = 999;
    int32_t abilityLodProp = 999;
    int paramChangeCalls = 0;
};
int mData, mSetParam;
namespace GameAnimationCloth {
struct {
    void *data = &mData;
    void *cullingSettings = nullptr, *cameraCullingMode = nullptr, *cameraCullingMethod = nullptr;
    void *dataLod = (void*)offsetof(FakeData, dataLod), *dataAbilityLod = (void*)offsetof(FakeData, dataAbilityLod);
    void *resetWhenWeightLow = (void*)offsetof(FakeData, resetWhenWeightLow);
    void *lodProp = (void*)offsetof(FakeComp, lodProp), *abilityLodProp = (void*)offsetof(FakeComp, abilityLodProp);
} api;
bool DisableDistanceCulling(void*) noexcept { return false; }
}
namespace PhysicsRuntime {
void* simField = nullptr;
float AuthoredSerializedWeight(void*) { return 1.f; }
void ForceSetWeightIgnorePlaying(void*, float) {}
}
struct {
    struct {
        void* constraint = (void*)offsetof(FakeData, inertia);
        void* teleportMode = (void*)offsetof(FakeInertia, teleportMode);
        void* teleportDistance = (void*)offsetof(FakeInertia, teleportDistance);
        void* teleportRotation = (void*)offsetof(FakeInertia, teleportRotation);
        int32_t teleportResetValue = 1;
    } inertia;
    void* setParameterChange = &mSetParam;
} api;
auto il2cpp_field_get_value = +[](void* obj, void* field, void* out) {
    if (field == GameAnimationCloth::api.resetWhenWeightLow) {
        memcpy(out, (char*)obj + (uintptr_t)field, 1);
    } else {
        memcpy(out, (char*)obj + (uintptr_t)field, 4);
    }
};
auto il2cpp_field_set_value = +[](void* obj, void* field, void* in) {
    if (field == GameAnimationCloth::api.resetWhenWeightLow) {
        memcpy((char*)obj + (uintptr_t)field, in, 1);
    } else {
        memcpy((char*)obj + (uintptr_t)field, in, 4);
    }
};
Ref ReadConfigObject(void* obj, void* field) {
    void* ptr = nullptr;
    memcpy(&ptr, (char*)obj + (uintptr_t)field, sizeof(void*));
    return Ref::Make(ptr, false);
}
template<class T> void Set(void* obj, void* field, T val) {
    memcpy((char*)obj + (uintptr_t)field, &val, sizeof(T));
}
void* Call(void* method, void* self) {
    if (method == GameAnimationCloth::api.data) return &static_cast<FakeComp*>(self)->data;
    if (method == api.setParameterChange) { ++static_cast<FakeComp*>(self)->paramChangeCalls; return nullptr; }
    return nullptr;
}
''' + span(glob, 'void EnsureAuthoredClothSafety(', 'void MaintainAuthoredPhysics(') + r'''
void run() {
    // 1. Donor defaults (teleportMode=0, dist=0.5m, rot=90deg) -> Reset with >=3.0m & >=180deg.
    {
        FakeInertia in{0, 0, 0.5f, 90.f};
        FakeComp c; c.data.inertia = &in;
        EnsureAuthoredClothSafety(&c);
        check(in.teleportMode == 1 && std::fabs(in.teleportDistance - 3.0f) < 1e-5f &&
              std::fabs(in.teleportRotation - 180.f) < 1e-5f && c.paramChangeCalls == 1,
              "EnsureAuthoredClothSafety raises Magica 0.5m/90deg defaults to >=3.0m/180deg when enabling Reset");
    }
    // 2. Explicit author teleportMode=1 with tight custom thresholds -> untouched.
    {
        FakeInertia in{0, 1, 0.8f, 60.f};
        FakeComp c; c.data.inertia = &in;
        EnsureAuthoredClothSafety(&c);
        check(in.teleportMode == 1 && std::fabs(in.teleportDistance - 0.8f) < 1e-5f &&
              std::fabs(in.teleportRotation - 60.f) < 1e-5f && c.paramChangeCalls == 0,
              "EnsureAuthoredClothSafety preserves explicit author teleportMode!=0 thresholds");
    }
    // 3. Large donor thresholds with teleportMode=0 -> preserved above floor.
    {
        FakeInertia in{0, 0, 5.5f, 270.f};
        FakeComp c; c.data.inertia = &in;
        EnsureAuthoredClothSafety(&c);
        check(in.teleportMode == 1 && std::fabs(in.teleportDistance - 5.5f) < 1e-5f &&
              std::fabs(in.teleportRotation - 270.f) < 1e-5f && c.paramChangeCalls == 1,
              "EnsureAuthoredClothSafety keeps donor thresholds already >= 3.0m/180deg");
    }
    // 4. Non-finite/negative donor thresholds -> clamped to safe defaults.
    {
        FakeInertia in{0, 0, NAN, -5.f};
        FakeComp c; c.data.inertia = &in;
        EnsureAuthoredClothSafety(&c);
        check(in.teleportMode == 1 && std::fabs(in.teleportDistance - 3.0f) < 1e-5f &&
              std::fabs(in.teleportRotation - 180.f) < 1e-5f,
              "EnsureAuthoredClothSafety clamps NaN/negative teleport thresholds");
    }
}
}
namespace NpcNativeCoverageTest {
enum class ObjKind { Root, Go, Tr, Smr, Mesh };
struct Obj {
    ObjKind kind;
    std::string name;
    Obj* go = nullptr;
    Obj* tr = nullptr;
    Obj* parentTr = nullptr;
    Obj* mesh = nullptr;
    int vertices = 0;
    std::vector<Obj*> children;
    std::vector<Obj*> smrs;
};
using Ref = ::RuntimeShapes::Ref;
bool Alive(void* p) { return p != nullptr; }
std::string String(void* p) { return p ? static_cast<Obj*>(p)->name : std::string{}; }
namespace RuntimeControls {
struct Spec {
    EiemDirectory::Identity target;
    unsigned vertices = 0;
    bool additive = false;
    bool animationAnchor = false;
    bool materialSwitch = false;
};
std::map<std::string, Spec> specs;
const Spec* FindPartSpec(const std::string& marker) {
    if (auto it = specs.find(marker); it != specs.end()) return &it->second;
    size_t baseSize = 0;
    if (EiemMaterialSwitch::MarkerScope(marker, baseSize)) {
        const auto* found = FindPartSpec(marker.substr(0, baseSize));
        return (found && found->materialSwitch) ? found : nullptr;
    }
    uint64_t lazyScope = 0;
    if (EiemMaterialSwitch::HasLazyMarker(marker, baseSize, lazyScope)) {
        return FindPartSpec(marker.substr(0, baseSize));
    }
    return nullptr;
}
}
int mComponents, mParent, mComponentGo, mChildCount, mGetChild, mSkinType, mCompTr, mName, mVertCount;
namespace FullResourceReload {
struct {
    void *components = &mComponents, *parent = &mParent, *componentGo = &mComponentGo;
    void *childCount = &mChildCount, *getChild = &mGetChild;
} api;
std::vector<void*> ReferenceArray(void* arr) {
    std::vector<void*> out;
    if (!arr) return out;
    for (Obj* s : static_cast<Obj*>(arr)->smrs) out.push_back(s);
    return out;
}
}
namespace RuntimeGameBones {
struct {
    Ref skinType{&mSkinType};
    void* componentTransform = &mCompTr;
} api;
}
namespace RuntimeShapes {
struct {
    void *name = &mName, *vertexCount = &mVertCount;
} api;
void* SourceMesh(void* smr) { return smr ? static_cast<Obj*>(smr)->mesh : nullptr; }
}
void* Call(void* method, void* self, void** args = nullptr) {
    auto* o = static_cast<Obj*>(self);
    if (!o) return nullptr;
    if (method == FullResourceReload::api.components) return o;
    if (method == RuntimeShapes::api.name) return o;
    if (method == RuntimeGameBones::api.componentTransform) return o->tr;
    if (method == FullResourceReload::api.parent) return o->parentTr;
    if (method == FullResourceReload::api.componentGo) return o->go;
    if (method == FullResourceReload::api.getChild) {
        const int idx = *(int*)args[0];
        return (idx >= 0 && size_t(idx) < o->children.size()) ? o->children[size_t(idx)] : nullptr;
    }
    return nullptr;
}
template<class T> T Scalar(void* method, void* self) {
    auto* o = static_cast<Obj*>(self);
    if (method == FullResourceReload::api.childCount) return T(o->children.size());
    if (method == RuntimeShapes::api.vertexCount) return T(o->vertices);
    return T(0);
}
''' + span(spawn, 'struct ParsedEffMarker {', '// Safely releases any active Stage Replace') + r'''
void run() {
    const std::string hex64(64, 'a');
    RuntimeControls::specs.clear();
    const std::string animAnchorMarker = "p_body_lod0__EFF_PART_" + std::string(64, 'b');
    RuntimeControls::specs[animAnchorMarker] = {{"", "p_body_lod0"}, 0, false, true, false};
    const std::string switchMarker = "p_dress_lod0__EFF_PART_" + std::string(64, 'c') + "__EFF_SWITCH";
    RuntimeControls::specs[switchMarker] = {{"", "p_dress_lod0"}, 1234, false, false, true};
    const std::string coatMarker = "p_coat_lod0__EFF_PART_" + std::string(64, 'd');
    RuntimeControls::specs[coatMarker] = {{"", "p_coat_lod0"}, 4321, false, false, false};

    // Marker parser checks (static, shape+Instance, switch+scope, outgoing, lazy, animationAnchor, vanilla).
    {
        auto pVanilla = ParseEffNativeMarker("p_hair_lod0");
        check(!pVanilla.isNativeMarker, "ParseEffNativeMarker ignores vanilla mesh name");
        auto pStatic = ParseEffNativeMarker("p_hair_lod0__EFF_PART_" + hex64);
        check(pStatic.isNativeMarker && !pStatic.isAnimationAnchor && pStatic.normTargetAsset == "p_hair_lod0",
              "ParseEffNativeMarker parses static uncontrolled __EFF_PART_ marker");
        auto pInst = ParseEffNativeMarker("p_hair_lod0__EFF_SHAPE_" + hex64 + " (Instance)");
        check(pInst.isNativeMarker && !pInst.isAnimationAnchor && pInst.normTargetAsset == "p_hair_lod0",
              "ParseEffNativeMarker strips Unity (Instance) suffix");
        auto pSwitch = ParseEffNativeMarker(switchMarker + "_77");
        check(pSwitch.isNativeMarker && !pSwitch.isAnimationAnchor && pSwitch.normTargetAsset == "p_dress_lod0",
              "ParseEffNativeMarker recognizes scoped __EFF_SWITCH_<scope>");
        auto pOutgoing = ParseEffNativeMarker(switchMarker + "_77__EFF_OUTGOING");
        check(pOutgoing.isNativeMarker && !pOutgoing.isAnimationAnchor && pOutgoing.normTargetAsset == "p_dress_lod0",
              "ParseEffNativeMarker recognizes __EFF_OUTGOING");
        auto pLazy = ParseEffNativeMarker("p_hair_lod0__EFF_PART_" + hex64 + "__EFF_LAZY_42");
        check(pLazy.isNativeMarker && !pLazy.isAnimationAnchor && pLazy.normTargetAsset == "p_hair_lod0",
              "ParseEffNativeMarker recognizes scoped __EFF_LAZY_<scope>");
        auto pAnim = ParseEffNativeMarker(animAnchorMarker);
        check(pAnim.isNativeMarker && pAnim.isAnimationAnchor && pAnim.normTargetAsset == "p_body_lod0",
              "ParseEffNativeMarker identifies animationAnchor so it does not block overlay");
    }

    // Build mock cutscene NPC hierarchy covering all 7 coverage scenarios simultaneously:
    Obj root{ObjKind::Root, "npc_root"}, rootTr{ObjKind::Tr, "npc_root"};

    // (1) Single-part in-place native hair (keeps vanilla Mesh.name & GO.name, only AddPartAnchor child, NOT in specs).
    Obj hairMesh{ObjKind::Mesh, "p_hair_lod0"}, hairGo{ObjKind::Go, "p_hair_lod0"}, hairTr{ObjKind::Tr, "p_hair_lod0"};
    Obj hairAnchor{ObjKind::Tr, EiemDirectory::RendererPartTag("", "p_hair_lod0__EFF_PART_" + hex64)};
    hairTr.parentTr = &rootTr; hairTr.children.push_back(&hairAnchor);
    Obj hairSmr{ObjKind::Smr, "hairSmr", &hairGo, &hairTr, nullptr, &hairMesh};

    // (2) MaterialSwitch primary + inactive __EFF_OUTGOING child.
    Obj dressMesh{ObjKind::Mesh, "p_dress_lod0"}, dressGo{ObjKind::Go, "p_dress_lod0"}, dressTr{ObjKind::Tr, "p_dress_lod0"};
    Obj dressAnchor{ObjKind::Tr, EiemDirectory::RendererPartTag("", switchMarker + "_77")};
    Obj dressOutGo{ObjKind::Go, EiemDirectory::RendererPartTag("", switchMarker + "_77__EFF_OUTGOING")};
    Obj dressOutTr{ObjKind::Tr, dressOutGo.name}; dressOutTr.parentTr = &dressTr;
    dressTr.parentTr = &rootTr; dressTr.children = {&dressAnchor, &dressOutTr};
    Obj dressSmr{ObjKind::Smr, "dressSmr", &dressGo, &dressTr, nullptr, &dressMesh};
    Obj dressOutSmr{ObjKind::Smr, "dressOutSmr", &dressOutGo, &dressOutTr, nullptr, &dressMesh};

    // (3) Vanilla body with ONLY an animationAnchor child -> MUST stay in vanillaCandidates!
    Obj bodyMesh{ObjKind::Mesh, "p_body_lod0"}, bodyGo{ObjKind::Go, "p_body_lod0"}, bodyTr{ObjKind::Tr, "p_body_lod0"};
    Obj bodyAnimAnchor{ObjKind::Tr, EiemDirectory::RendererPartTag("p_body_lod0", animAnchorMarker)};
    // Also attach an unrelated native child SMR for p_hat_lod0 under bodyTr -> MUST NOT falsely mark bodySmr native!
    Obj hatMesh{ObjKind::Mesh, "p_hat_lod0__EFF_PART_" + hex64};
    Obj hatGo{ObjKind::Go, EiemDirectory::RendererPartTag("p_hat_lod0", "p_hat_lod0__EFF_PART_" + hex64)};
    Obj hatTr{ObjKind::Tr, hatGo.name}; hatTr.parentTr = &bodyTr;
    bodyTr.parentTr = &rootTr; bodyTr.children = {&bodyAnimAnchor, &hatTr};
    Obj bodySmr{ObjKind::Smr, "bodySmr", &bodyGo, &bodyTr, nullptr, &bodyMesh};
    Obj hatSmr{ObjKind::Smr, "hatSmr", &hatGo, &hatTr, nullptr, &hatMesh};

    // (4) Detached primary coat SMR whose AddPartAnchor was stripped, with reparented sibling under same parentTr.
    Obj coatMesh{ObjKind::Mesh, "p_coat_lod0", nullptr, nullptr, nullptr, nullptr, 4321};
    Obj coatGo{ObjKind::Go, "p_coat_lod0"}, coatTr{ObjKind::Tr, "p_coat_lod0"}; coatTr.parentTr = &rootTr;
    Obj coatSmr{ObjKind::Smr, "coatSmr", &coatGo, &coatTr, nullptr, &coatMesh};
    Obj coatSibMesh{ObjKind::Mesh, "p_coat_lod0__EFF_PART_" + std::string(64, 'e')};
    Obj coatSibGo{ObjKind::Go, EiemDirectory::RendererPartTag("p_coat_lod0", "p_coat_lod0__EFF_PART_" + std::string(64, 'e'))};
    Obj coatSibTr{ObjKind::Tr, coatSibGo.name}; coatSibTr.parentTr = &rootTr;
    Obj coatSibSmr{ObjKind::Smr, "coatSibSmr", &coatSibGo, &coatSibTr, nullptr, &coatSibMesh};

    // (5) Pure uncovered vanilla glove SMR on the same mixed NPC.
    Obj gloveMesh{ObjKind::Mesh, "p_glove_lod0"}, gloveGo{ObjKind::Go, "p_glove_lod0"}, gloveTr{ObjKind::Tr, "p_glove_lod0"};
    gloveTr.parentTr = &rootTr;
    Obj gloveSmr{ObjKind::Smr, "gloveSmr", &gloveGo, &gloveTr, nullptr, &gloveMesh};

    root.smrs = {&hairSmr, &dressSmr, &dressOutSmr, &bodySmr, &hatSmr, &coatSmr, &coatSibSmr, &gloveSmr};
    const auto cov = ClassifyNpcNativeCoverage(&root);

    check(cov.nativeSmrs.count(&hairSmr) == 1,
          "ClassifyNpcNativeCoverage catches single-part in-place native SMR via AddPartAnchor child");
    check(cov.nativeSmrs.count(&dressSmr) == 1 && cov.nativeSmrs.count(&dressOutSmr) == 1,
          "ClassifyNpcNativeCoverage catches MaterialSwitch primary and __EFF_OUTGOING sibling");
    check(cov.nativeSmrs.count(&hatSmr) == 1 && cov.nativeSmrs.count(&bodySmr) == 0,
          "ClassifyNpcNativeCoverage ignores animationAnchor and unrelated nested native child on vanilla parent");
    check(cov.nativeSmrs.count(&coatSmr) == 1 && cov.nativeSmrs.count(&coatSibSmr) == 1,
          "ClassifyNpcNativeCoverage Pass 2 catches detached primary SMR sharing parent with native sibling");
    std::set<void*> vanSmrs;
    for (const auto& c : cov.vanillaCandidates) vanSmrs.insert(c.smr);
    check(vanSmrs == std::set<void*>{&bodySmr, &gloveSmr},
          "ClassifyNpcNativeCoverage leaves only uncovered vanilla SMRs eligible for NPC overlay");
}
}
namespace NpcLogicalPathMatchTest {
namespace FullResourceReload {
std::string NormalizeAssetPath(std::string p) {
    for (char& c : p) {
        if (c == '\\') c = '/';
        else c = char(std::tolower(static_cast<unsigned char>(c)));
    }
    return p;
}
}
namespace RuntimeControls {
std::set<std::string> disabledAppearanceMods;
}
namespace EiemDemandNativeAssembly {
struct Part {
    std::string mesh;
    bool additive = false;
};
struct Rule {
    std::map<int, EiemDirectory::Identity> targets;
    bool skip = false;
    std::vector<std::string> parts;
};
struct Package {
    std::string id;
    std::map<std::string, Rule> rules;
    std::map<std::string, Part> parts;
};
struct Author {
    int dummyCatalog = 1;
    void* catalog = &dummyCatalog;
    Package package;
};
}
namespace EiemCharacterMods {
struct Appearance {};
bool AllowsTarget(const Appearance&, const EiemDirectory::Identity&, const EiemDemandNativeAssembly::Package&,
                  const EiemDemandNativeAssembly::Rule&) { return true; }
bool AllowsBase(const Appearance&, const EiemDirectory::Identity&, const std::string&) { return true; }
bool ModDisabledByAppearance(const Appearance&, const EiemDemandNativeAssembly::Package&) { return false; }
}
namespace DemandLoadingProbe {
struct InstalledGeneration {
    EiemCharacterMods::Appearance appearance;
    std::map<std::string, std::shared_ptr<EiemDemandNativeAssembly::Author>> authors;
    std::set<std::string> disabledAppearanceMods;
};
}
''' + span(spawn, 'struct NpcModRuleMatch {', 'bool DidNpcModOverlayChange(') + r'''
void run() {
    auto gen = std::make_shared<DemandLoadingProbe::InstalledGeneration>();
    const EiemDirectory::Identity npcBody{"assets/beyond/arts/entity/npc/major/lady/nefys/models/s_npc_major_nefys_body_01_lod0.asset",
                                          "s_npc_major_nefys_body_01_lod0"};
    const EiemDirectory::Identity playableSameMeshName{"assets/beyond/arts/entity/character/lady/chr_0099_nefys/models/s_npc_major_nefys_body_01_lod0.asset",
                                                       "s_npc_major_nefys_body_01_lod0"};

    auto modPlayable = std::make_shared<EiemDemandNativeAssembly::Author>();
    modPlayable->package.id = "mod_a_playable";
    modPlayable->package.parts["PartBody"] = {"body.mesh", false};
    modPlayable->package.rules["RulePlayable"] = {{{0, playableSameMeshName}}, false, {"PartBody"}};
    gen->authors["mod_a_playable"] = modPlayable;

    auto modNpc1 = std::make_shared<EiemDemandNativeAssembly::Author>();
    modNpc1->package.id = "mod_b_npc_base";
    modNpc1->package.parts["PartNpcBody"] = {"npc_body.mesh", false};
    modNpc1->package.rules["RuleNpcBase"] = {{{0, npcBody}}, false, {"PartNpcBody"}};
    gen->authors["mod_b_npc_base"] = modNpc1;

    auto modNpc2 = std::make_shared<EiemDemandNativeAssembly::Author>();
    modNpc2->package.id = "mod_c_npc_add";
    modNpc2->package.parts["PartNpcBase2"] = {"npc_body2.mesh", false};
    modNpc2->package.parts["PartNpcAdd"] = {"npc_acc.mesh", true};
    modNpc2->package.rules["RuleNpcAdd"] = {{{0, npcBody}}, false, {"PartNpcBase2", "PartNpcAdd"}};
    gen->authors["mod_c_npc_add"] = modNpc2;

    const std::set<std::string> origMeshes{"s_npc_major_nefys_body_01_lod0"};

    // 1. Empty allowedLogicalTargets -> zero matches (never match by mesh name alone).
    check(BuildNpcModMatches(origMeshes, {}, gen, false).empty(),
          "BuildNpcModMatches rejects all mods when allowedLogicalTargets is empty");

    // 2. Non-overlapping logical path (NPC depends on an unrelated asset) -> zero matches even though Mesh.name matches!
    const std::set<EiemDirectory::Identity> unrelatedTarget{
        {"assets/beyond/arts/entity/npc/common/other/models/s_npc_major_nefys_body_01_lod0.asset",
         "s_npc_major_nefys_body_01_lod0"}};
    check(BuildNpcModMatches(origMeshes, unrelatedTarget, gen, false).empty(),
          "BuildNpcModMatches rejects same Mesh.name when logical resource path does not overlap");

    // 3. Exact NPC logical path (case/backslash variant) matches ONLY the NPC mods, NEVER mod_a_playable!
    const std::set<EiemDirectory::Identity> npcAllowed{
        {"Assets\\Beyond\\Arts\\Entity\\NPC\\Major\\Lady\\Nefys\\Models\\S_NPC_Major_Nefys_Body_01_LOD0.asset",
         "S_NPC_Major_Nefys_Body_01_LOD0"}};
    const auto matches = BuildNpcModMatches(origMeshes, npcAllowed, gen, false);
    check(matches.size() == 2 &&
          matches[0].modId == "mod_b_npc_base" && matches[0].baseReplace && matches[0].partIds == std::vector<std::string>{"PartNpcBody"} &&
          matches[1].modId == "mod_c_npc_add" && !matches[1].baseReplace && matches[1].partIds == std::vector<std::string>{"PartNpcAdd"},
          "BuildNpcModMatches matches exact logical path (normalized), rejects wrong-path same-mesh mod, and arbitrates base vs additive");

    // 4. modsHidden=true -> zero matches.
    check(BuildNpcModMatches(origMeshes, npcAllowed, gen, true).empty(),
          "BuildNpcModMatches suppresses all matches when modsHidden is true");
}
}
namespace BonePosePhaseTest {
using EiemAuthorBoneAnimation::Rotation;
using EiemAuthorBoneAnimation::TransformSample;
struct Ref {
    void* handle = nullptr;
    void* Get() const { return handle; }
};
void Require(bool ok, const char* msg) {
    if (!ok) throw std::runtime_error(msg);
}
struct FakeTr {
    std::array<float, 3> pos{0.f, 0.f, 0.f};
    Rotation rot{0.f, 0.f, 0.f, 1.f};
    std::array<float, 3> scale{1.f, 1.f, 1.f};
    int writeCount = 0;
};
namespace RuntimeShapes {
bool Alive(void* p) { return p != nullptr; }
bool ActiveInHierarchy(void*) { return true; }
}
namespace RuntimeGlobalCloth {
int completeCalls = 0;
void CompleteMasterJob() noexcept { ++completeCalls; }
}
namespace RuntimeControls {
struct { bool modsHidden = false; bool stopping = false; } panel;
std::set<std::string> controlOwners{"pkg_phase"};
std::set<std::string> disabledAppearanceMods;
uint64_t rev = 1;
EiemVariables vars{{"$active", 1.0}};
uint64_t StateRevision(const std::string&) { return rev; }
const EiemVariables& EffectiveValues(const std::string&) { return vars; }
}
namespace RuntimePointer {
uint64_t Revision() { return 1; }
uint64_t MouseRevision() { return Revision(); }
uint64_t InteractRevision() { return Revision(); }
double ReadToken(const std::string&) { return 0.0; }
}
struct PoseSample {
    int frame = -1;
    unsigned sampled = 0;
    void* source = nullptr;
    Rotation rotation{};
    std::array<float, 3> position{}, scale{};
};
struct LiveRotation {
    Ref source;
    std::optional<EiemControlProgram::BonePoseRule> pose;
    std::optional<TransformSample> poseApplied;
    Rotation sourceRest{0.f, 0.f, 0.f, 1.f};
    std::vector<double> inputs;
    uint64_t checkedRevision = UINT64_MAX;
    uint64_t checkedPointerRev = UINT64_MAX;
    bool reported = false;
    std::shared_ptr<PoseSample> sample;
};
struct Bone {
    Ref transform;
    std::string package = "pkg_phase";
    TransformSample rest{0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f};
    bool failed = false;
    std::optional<LiveRotation> live;
};
struct DrivenGroup {
    Ref anchorGo;
    std::vector<std::pair<void*, Bone*>> poseBones;
};
std::map<void*, Bone*> poseBones;
std::unordered_map<void*, DrivenGroup> drivenByAnchor;
int lastPoseFrame = -1;
uint8_t lastPosePassMask = 0;
Rotation RestRotation(const Bone& b) { return {b.rest[3], b.rest[4], b.rest[5], b.rest[6]}; }
Rotation ReadLocalRot(void* p) { return static_cast<FakeTr*>(p)->rot; }
std::array<float, 3> ReadLocalPos(void* p) { return static_cast<FakeTr*>(p)->pos; }
std::array<float, 3> ReadLocalScale(void* p) { return static_cast<FakeTr*>(p)->scale; }
void WriteLocalPosRot(void* p, const float* pos, const float* rot) {
    auto* t = static_cast<FakeTr*>(p);
    std::copy_n(pos, 3, t->pos.begin());
    std::copy_n(rot, 4, t->rot.begin());
    ++t->writeCount;
}
void WriteLocalPosition(void* p, const float* pos) {
    auto* t = static_cast<FakeTr*>(p);
    std::copy_n(pos, 3, t->pos.begin());
    ++t->writeCount;
}
void WriteRotation(void* p, const Rotation& rot) {
    auto* t = static_cast<FakeTr*>(p);
    t->rot = rot;
    ++t->writeCount;
}
void WriteLocalScale(void* p, const float* sc) {
    auto* t = static_cast<FakeTr*>(p);
    std::copy_n(sc, 3, t->scale.begin());
    ++t->writeCount;
}
void WritePose(Bone& bone, void* transform, const EiemControlProgram::BonePoseRule::Values& values,
               const Rotation* tracked = nullptr, bool forceWrite = false);
''' + span(bone_anim, 'void WritePose(Bone& bone,void* transform,const EiemControlProgram::BonePoseRule::Values& values,\n               const Rotation* tracked,bool forceWrite) {', 'void ApplyLiveToDisplay(') + r'''
void run() {
    auto compileRule = [](const std::string& phaseLine, const std::string& whenLine) {
        const std::string iniText =
            "[Mod]\nformat=3\nid=pkg_phase\ncontrols=ini\nscript_version=3\n"
            "[ParameterActive]\nvariable=$active\ntype=bool\ndefault=true\n"
            "[SkeletonRig]\ntype=skeleton\npath=rig.effres\n"
            "[BoneSrc]\nskeleton=SkeletonRig\npath=Root/Thigh\naxis=0,1,0\n"
            "[BoneDst]\nskeleton=SkeletonRig\npath=Root/Guide\naxis=0,1,0\n"
            "[RuleTest]\nsource=BoneSrc\ntarget=BoneDst\n" + phaseLine + whenLine +
            "limits=-90,90\ndo=target.rotation_offset = source.angle\n";
        auto ini = EiemDirectory::ParseIni(EiemDirectory::Bytes(iniText.begin(), iniText.end()));
        EiemVariables vals;
        std::set<std::string> saved;
        auto prog = EiemControlProgram::Declare(ini, vals, saved);
        EiemControlProgram::Compile(*prog, ini, vals, {});
        return prog->bonePoses.at(0);
    };

    FakeTr srcTr;
    srcTr.rot = EiemAuthorBoneAnimation::ParentRotationOffset({0.f, 0.f, 0.f, 1.f}, {0.f, 1.f, 0.f}, 25.0);
    const Rotation expectedRot = srcTr.rot;
    const Rotation clothMutatedRot = EiemAuthorBoneAnimation::ParentRotationOffset({0.f, 0.f, 0.f, 1.f}, {0.f, 1.f, 0.f}, -40.0);

    auto setupBone = [&](Bone& b, FakeTr& dst, const EiemControlProgram::BonePoseRule& r, std::shared_ptr<PoseSample> smp) {
        b = Bone{};
        b.transform = {&dst};
        b.live.emplace();
        b.live->source = {&srcTr};
        b.live->pose = r;
        b.live->inputs.assign(r.InputCount() + r.parameters.size(), 0.0);
        b.live->sample = std::move(smp);
    };

    // 1. PreCloth + Auto only -> HasExplicitPostClothPoseBones() is false.
    {
        FakeTr dstPre, dstAuto;
        Bone bPre, bAuto;
        auto smp = std::make_shared<PoseSample>();
        setupBone(bPre, dstPre, compileRule("phase=pre_cloth\n", "when=$active\n"), smp);
        setupBone(bAuto, dstAuto, compileRule("phase=auto\n", "when=$active\n"), smp);
        poseBones = {{&dstPre, &bPre}, {&dstAuto, &bAuto}};
        drivenByAnchor.clear();
        drivenByAnchor[nullptr].poseBones = {{&dstPre, &bPre}, {&dstAuto, &bAuto}};
        lastPoseFrame = -1; lastPosePassMask = 0;
        RuntimeGlobalCloth::completeCalls = 0;

        check(!HasExplicitPostClothPoseBones(), "HasExplicitPostClothPoseBones is false for auto/pre_cloth only");
        ApplyBonePoses(10, false);
        check(dstPre.writeCount == 1 && dstAuto.writeCount == 1 && RuntimeGlobalCloth::completeCalls == 0,
              "PreCloth and Auto both write in pre-cloth pass without calling CompleteMasterJob");
        // Cloth solver mutates both bones between pre-cloth and post-cloth.
        dstPre.rot = clothMutatedRot;
        dstAuto.rot = clothMutatedRot;
        ApplyBonePoses(10, true);
        check(dstPre.writeCount == 1 && dstPre.rot == clothMutatedRot &&
              dstAuto.writeCount == 1 && dstAuto.rot == clothMutatedRot &&
              RuntimeGlobalCloth::completeCalls == 0,
              "PreCloth skips post-cloth pass and Auto preserves cloth when source pose is unchanged");
        // Next frame without pre-cloth pass: Auto falls back in post-cloth, PreCloth stays silent!
        srcTr.rot = EiemAuthorBoneAnimation::ParentRotationOffset({0.f, 0.f, 0.f, 1.f}, {0.f, 1.f, 0.f}, 35.0);
        ApplyBonePoses(11, true);
        check(dstPre.writeCount == 1 && dstAuto.writeCount == 2 && RuntimeGlobalCloth::completeCalls == 0,
              "Without pre-cloth pass, Auto falls back in post-cloth while PreCloth strictly skips post-cloth");
        srcTr.rot = expectedRot;
    }

    // 2. PostCloth + Both -> HasExplicitPostClothPoseBones() is true, calls CompleteMasterJob(), force-writes over cloth!
    {
        FakeTr dstPost, dstBoth, dstInactivePost;
        Bone bPost, bBoth, bInactive;
        auto smp = std::make_shared<PoseSample>();
        setupBone(bPost, dstPost, compileRule("phase=post_cloth\n", "when=$active\n"), smp);
        setupBone(bBoth, dstBoth, compileRule("phase=both\n", "when=$active\n"), smp);
        setupBone(bInactive, dstInactivePost, compileRule("phase=post_cloth\n", "when=!$active\n"), smp);
        poseBones = {{&dstPost, &bPost}, {&dstBoth, &bBoth}, {&dstInactivePost, &bInactive}};
        drivenByAnchor.clear();
        drivenByAnchor[nullptr].poseBones = {{&dstPost, &bPost}, {&dstBoth, &bBoth}, {&dstInactivePost, &bInactive}};
        lastPoseFrame = -1; lastPosePassMask = 0;
        RuntimeGlobalCloth::completeCalls = 0;

        check(HasExplicitPostClothPoseBones(), "HasExplicitPostClothPoseBones is true for post_cloth/both");
        ApplyBonePoses(20, false);
        check(dstPost.writeCount == 0 && dstBoth.writeCount == 1 && dstInactivePost.writeCount == 0 &&
              RuntimeGlobalCloth::completeCalls == 0,
              "Pre-cloth pass runs Both only, skipping PostCloth without CompleteMasterJob");
        // Cloth mutates targets after pre-cloth.
        dstPost.rot = clothMutatedRot;
        dstBoth.rot = clothMutatedRot;
        dstInactivePost.rot = clothMutatedRot;
        ApplyBonePoses(20, true);
        check(RuntimeGlobalCloth::completeCalls == 1 &&
              dstPost.writeCount == 1 && dstPost.rot == expectedRot &&
              dstBoth.writeCount == 2 && dstBoth.rot == expectedRot &&
              dstInactivePost.writeCount == 0 && dstInactivePost.rot == clothMutatedRot,
              "Post-cloth pass calls CompleteMasterJob once, force-overwrites PostCloth & Both over cloth, and leaves inactive PostCloth untouched");
        // Second frame with identical source pose: PostCloth & Both MUST STILL force-write over cloth in post-cloth!
        dstPost.rot = clothMutatedRot;
        dstBoth.rot = clothMutatedRot;
        ApplyBonePoses(21, false);
        ApplyBonePoses(21, true);
        check(RuntimeGlobalCloth::completeCalls == 2 &&
              dstPost.writeCount == 2 && dstPost.rot == expectedRot &&
              dstBoth.writeCount == 3 && dstBoth.rot == expectedRot,
              "Steady source pose on subsequent frame still force-writes PostCloth & Both over cloth");
    }
}
}
namespace NpcSubMeshHashMatchTest {
using Identity = EiemDirectory::Identity;
using Bytes = std::vector<unsigned char>;
struct Ref {
    void* handle = nullptr;
    static Ref Make(void* p, bool = false) { return {p}; }
    void* Get() const { return handle; }
};
struct TargetRec { Identity source; };
struct InstalledGeneration { std::vector<TargetRec> targets; };
struct Binding { size_t target = 0; uint64_t bundle = 0, asset = 0; };
struct Manifest {
    Ref object;
    std::vector<Binding> bindings;
    std::shared_ptr<const InstalledGeneration> catalog;
    std::mutex npcHashCacheMutex;
    std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> npcHashPackCache;
};
struct Api {
    void* lookup = (void*)1;
    size_t packSize = 16;
    size_t bundleOffset = 0;
    size_t assetOffset = 8;
} api;
bool enabled = true;
std::mutex mutex;
std::map<void*, std::shared_ptr<Manifest>> manifests;
namespace StartupDependencies {
std::atomic<void*> lastSeenManifest{nullptr};
}
std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> manifestTable;
int lookupCalls = 0;
namespace RuntimeShapes {
template <class T>
T Scalar(void*, void*, void** args) {
    ++lookupCalls;
    uint64_t h = *static_cast<uint64_t*>(args[0]);
    auto* out = static_cast<unsigned char*>(args[1]);
    auto it = manifestTable.find(h);
    if (it == manifestTable.end()) return T(0);
    std::memcpy(out + api.bundleOffset, &it->second.first, sizeof(uint64_t));
    std::memcpy(out + api.assetOffset, &it->second.second, sizeof(uint64_t));
    return T(1);
}
}
std::shared_ptr<Manifest> Current(void* obj) {
    auto it = manifests.find(obj);
    return it == manifests.end() ? nullptr : it->second;
}
#define EIEM_DEMAND_NATIVE_ACCEPTANCE 1
''' + span(probe, 'bool ResolveTargetsForLogicalPathHashes(', 'void ReadInstalledTargets()') + r'''
#undef EIEM_DEMAND_NATIVE_ACCEPTANCE
void run() {
    auto gen = std::make_shared<InstalledGeneration>();
    gen->targets = {
        {{"assets/npc/nefys/s_npc_major_nefys_body_01_lod0.asset", "S_npc_major_nefys_body_01_lod0"}},
        {{"assets/npc/nefys/sk_npc_major_nefys_01.fbx", "S_npc_major_nefys_body_01_lod1"}},
        {{"assets/npc/other/s_npc_other_body_01_lod0.asset", "S_npc_major_nefys_body_01_lod0"}},
        {{"assets/npc/nefys/hint_only_cloth.asset", "S_npc_major_nefys_cloth_01_lod0"}},
    };
    int dummyManifest = 0;
    auto m = std::make_shared<Manifest>();
    m->object = Ref::Make(&dummyManifest);
    m->catalog = gen;
    // Target 0 & 1 have exact asset hashes; Target 2 shares bundle 0xB001 with Target 0 but different asset hash!
    // Target 3 is a bundle-hint-only target (binding.asset == 0, binding.bundle == 0xB002).
    m->bindings = {
        {0, 0xB001ULL, 0xA001ULL},
        {1, 0xB001ULL, 0xA002ULL},
        {2, 0xB001ULL, 0xA999ULL},
    };
    manifests.clear();
    manifests[&dummyManifest] = m;
    manifestTable = {
        {0xA001ULL, {0xB001ULL, 0xA001ULL}},
        {0xA002ULL, {0xB001ULL, 0xA002ULL}},
        {0xA003ULL, {0xB002ULL, 0xA003ULL}},
        {0xA777ULL, {0xB001ULL, 0xA777ULL}},
    };

    // 1. Exact hash hit for standalone .asset (0xA001) & .fbx sub-asset (0xA002): ZERO IL2CPP lookups,
    //    and Target 2 in the SAME bundle (0xB001) with different asset hash (0xA999) is strictly rejected!
    std::set<Identity> out;
    lookupCalls = 0;
    check(ResolveTargetsForLogicalPathHashes({0xA001ULL, 0xA002ULL}, out) &&
          lookupCalls == 0 && out.size() == 2 &&
          out.count(gen->targets[0].source) == 1 &&
          out.count(gen->targets[1].source) == 1 &&
          out.count(gen->targets[2].source) == 0,
          "ResolveTargetsForLogicalPathHashes matches exact SubMeshInfo.meshPathHash with zero IL2CPP calls and rejects same-bundle non-matching asset");

    // 2. Same bundle (0xB001) but non-matching asset hash (0xA777) -> zero matches!
    lookupCalls = 0;
    check(ResolveTargetsForLogicalPathHashes({0xA777ULL}, out) && lookupCalls == 0 && out.empty(),
          "ResolveTargetsForLogicalPathHashes returns empty for non-matching SubMeshInfo.meshPathHash even in same bundle");

    // 3. Bundle-hint-only binding (binding.asset == 0, bundle == 0xB002) resolves via manifest lookup & caches!
    m->bindings.push_back({3, 0xB002ULL, 0ULL});
    lookupCalls = 0;
    check(ResolveTargetsForLogicalPathHashes({0xA003ULL}, out) &&
          lookupCalls == 1 && out.size() == 1 &&
          out.count(gen->targets[3].source) == 1,
          "ResolveTargetsForLogicalPathHashes resolves bundle-hint-only binding via manifest lookup");
    check(ResolveTargetsForLogicalPathHashes({0xA003ULL}, out) &&
          lookupCalls == 1 && out.size() == 1 &&
          out.count(gen->targets[3].source) == 1,
          "ResolveTargetsForLogicalPathHashes caches bundle-hint lookup with zero repeat IL2CPP calls");

    // 4. Empty or zero-only pathHashes returns false and clears outTargets.
    check(!ResolveTargetsForLogicalPathHashes({}, out) && out.empty() &&
          !ResolveTargetsForLogicalPathHashes({0ULL}, out) && out.empty(),
          "ResolveTargetsForLogicalPathHashes rejects empty or zero-only pathHash vectors");
}
}
namespace DualClothCompleteJobTest {
namespace RuntimeShapes {
bool managedAlive = true;
void* deadObj = nullptr;
bool Alive(void* p) { return p != nullptr && p != deadObj; }
struct Ref {
    void* handle = nullptr;
    static Ref Make(void* p, bool = false) { return {p}; }
    void* Get() const { return handle; }
};
int beyondCompleteCalls = 0;
int magicaComputeCalls = 0;
int magicaCompleteCalls = 0;
int fakeClothMgr = 0;
int fakeMagicaCompute = 0;
void* Call(void* method, void* self) {
    if (method == (void*)101) return &fakeClothMgr;
    if (method == (void*)102) { ++beyondCompleteCalls; return nullptr; }
    if (method == (void*)201) { if (self) ++magicaComputeCalls; return self ? &fakeMagicaCompute : nullptr; }
    if (method == (void*)202) { if (self) ++magicaCompleteCalls; return nullptr; }
    return nullptr;
}
}
using RuntimeShapes::Ref;
using RuntimeShapes::Call;
namespace GameAnimationCloth {
struct MagicaApi {
    void* compute = (void*)201;
    void* complete = (void*)202;
    bool managerIsUnityObject = true;
} magicaApi;
''' + span(game, 'Ref lastMagicaManager;', 'void BindMagica(') + r'''
}
namespace RuntimeGlobalCloth {
struct {
    void* getClothManager = (void*)101;
    void* completeMasterJob = (void*)102;
} api;
''' + span(glob, 'void CompleteMasterJob() noexcept {', 'void DestroyColliderHosts(') + r'''
}
void run() {
    int fakeMagicaMgr = 0;
    RuntimeShapes::managedAlive = true;
    RuntimeShapes::deadObj = nullptr;
    RuntimeShapes::beyondCompleteCalls = 0;
    RuntimeShapes::magicaComputeCalls = 0;
    RuntimeShapes::magicaCompleteCalls = 0;

    GameAnimationCloth::RecordMagicaManager(&fakeMagicaMgr);
    RuntimeGlobalCloth::CompleteMasterJob();
    check(RuntimeShapes::beyondCompleteCalls == 1 &&
          RuntimeShapes::magicaComputeCalls == 1 &&
          RuntimeShapes::magicaCompleteCalls == 1,
          "CompleteMasterJob completes both BeyondDynamicBone and MagicaCloth jobs");

    // Even if BeyondDynamicBone clothManager getter is absent, MagicaCloth still completes!
    RuntimeGlobalCloth::api.getClothManager = nullptr;
    RuntimeGlobalCloth::CompleteMasterJob();
    check(RuntimeShapes::beyondCompleteCalls == 1 &&
          RuntimeShapes::magicaCompleteCalls == 2,
          "CompleteMasterJob still completes MagicaCloth when BeyondDynamicBone getter is absent");
    RuntimeGlobalCloth::api.getClothManager = (void*)101;

    // Destroyed UnityEngine.Object MagicaPhysicsManager clears handle and skips calls safely.
    RuntimeShapes::deadObj = &fakeMagicaMgr;
    RuntimeGlobalCloth::CompleteMasterJob();
    check(RuntimeShapes::beyondCompleteCalls == 2 &&
          RuntimeShapes::magicaComputeCalls == 2 &&
          RuntimeShapes::magicaCompleteCalls == 2 &&
          GameAnimationCloth::lastMagicaManager.Get() == nullptr,
          "CompleteMagicaMasterJob safely clears dead UnityEngine.Object manager without calling Compute/CompleteJob");

    // Shutdown (managedAlive == false) skips MagicaCloth cleanly.
    RuntimeShapes::deadObj = nullptr;
    GameAnimationCloth::RecordMagicaManager(&fakeMagicaMgr);
    RuntimeShapes::managedAlive = false;
    GameAnimationCloth::CompleteMagicaMasterJob();
    check(RuntimeShapes::magicaCompleteCalls == 2,
          "CompleteMagicaMasterJob skips execution when managedAlive is false");
    RuntimeShapes::managedAlive = true;
}
}
namespace MapLoadHitOnlyTest {
namespace R = EiemNativeRandomAccess;
struct Ref { void* handle = nullptr; };
''' + span(probe, 'struct PersistedCabHintStore {', 'inline PersistedCabHintStore& GlobalCabHintStore(){') + r'''
''' + span(registry, 'struct LiveHelperModel {', 'inline bool (*classifyHelperFn)') + r'''
void run() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() /
        ("eff-mapload-test-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
    std::error_code ec;
    fs::create_directories(dir, ec);
    struct Cleanup {
        fs::path d;
        std::filesystem::path prevSnap;
        ~Cleanup() {
            R::snapshotDirectory = prevSnap;
            std::error_code e;
            fs::remove_all(d, e);
        }
    } cleanup{dir, R::snapshotDirectory};
    R::snapshotDirectory = dir;

    // 1. Direct-lease multi-chunk read + start/EOF/4MiB in-place overwrite detection.
    {
        const fs::path ddsPath = dir / "fake_4k.dds";
        const size_t totalBytes = 64 * 32 * 1024; // 2 MiB (64 x 32 KiB chunks)
        std::vector<unsigned char> payload(totalBytes, 0x5Au);
        {
            std::ofstream out(ddsPath, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(payload.data()), std::streamsize(payload.size()));
        }
        R::File base(ddsPath, 0, false);
        auto lease = base.LeaseDirectRange(0, totalBytes);
        std::vector<unsigned char> chunk(32 * 1024);
        bool cleanRead = true;
        for (size_t off = 0; off < totalBytes; off += chunk.size()) {
            lease->ReadAt(off, chunk.data(), chunk.size());
            if (chunk[0] != 0x5Au) { cleanRead = false; break; }
        }
        check(cleanRead, "LeaseDirectRange streams 64x32KiB chunks cleanly with atomic VerifyStable throttling");
        // Modify the file in-place mid-stream (same size, new content & timestamp/USN) and verify at==0 AND EOF throw!
        lease->ReadAt(32 * 1024, chunk.data(), chunk.size());
        {
            HANDLE h = CreateFileW(ddsPath.c_str(), GENERIC_WRITE,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            check(h != INVALID_HANDLE_VALUE, "In-place test writer opens direct-leased file");
            if (h != INVALID_HANDLE_VALUE) {
                const unsigned char modByte = 0xA5u;
                DWORD written = 0;
                WriteFile(h, &modByte, 1, &written, nullptr);
                FlushFileBuffers(h);
                CloseHandle(h);
            }
        }
        bool caughtStart = false, caughtEnd = false;
        try { lease->ReadAt(0, chunk.data(), chunk.size()); } catch (const std::exception&) { caughtStart = true; }
        try { lease->ReadAt(totalBytes - chunk.size(), chunk.data(), chunk.size()); } catch (const std::exception&) { caughtEnd = true; }
        check(caughtStart && caughtEnd, "LeaseDirectRange at==0 (Mip0) and EOF ReadAt both catch mid-stream in-place overwrite immediately");
    }

    // 2. PersistedCabHintStore: zero disk I/O during RememberPairs, batched write on FlushPending(true).
    {
        const fs::path cachePath = dir / L"cab_hints_v1.cache";
        PersistedCabHintStore store;
        store.RememberPairs({{0x1111222233334444ULL, "CAB-test-alpha"}, {0x5555666677778888ULL, "CAB-test-beta"}});
        check(store.Lookup("CAB-test-alpha") == 0x1111222233334444ULL &&
              store.Lookup("CAB-test-beta") == 0x5555666677778888ULL &&
              !fs::exists(cachePath, ec),
              "PersistedCabHintStore serves RAM hits immediately without synchronous disk I/O during map load");
        store.FlushPending(true);
        check(fs::exists(cachePath, ec) && !store.hasPendingWrites.load(),
              "PersistedCabHintStore::FlushPending(true) persists deferred hints in one batch");
        PersistedCabHintStore reloaded;
        check(reloaded.Lookup("CAB-test-alpha") == 0x1111222233334444ULL &&
              reloaded.Lookup("CAB-test-beta") == 0x5555666677778888ULL,
              "PersistedCabHintStore reloads batched cab_hints_v1.cache cleanly");
    }

    // 3. LiveHelperModel predicates keep Surface (incl. Enemy) and Cloth/BonePose (Character/Npc only) cleanly separated.
    {
        LiveHelperModel enemy{{}, {}, false, true, "Character", "Enemy"};
        LiveHelperModel npc{{}, {}, false, true, "Mix", "Npc"};
        LiveHelperModel prop{{}, {}, false, true, "Lit", "Interactive"};
        LiveHelperModel moddedProp{{}, {}, true, true, "Lit", "Interactive"};
        LiveHelperModel unknown{{}, {}, false, false, "", ""};
        check(enemy.IsSurfaceCandidate() && !enemy.IsClothOrPoseCandidate() && enemy.IsOwnerRelevant() &&
              npc.IsSurfaceCandidate() && npc.IsClothOrPoseCandidate() && npc.IsOwnerRelevant() &&
              !prop.IsSurfaceCandidate() && !prop.IsClothOrPoseCandidate() && !prop.IsOwnerRelevant() &&
              !moddedProp.IsSurfaceCandidate() && !moddedProp.IsClothOrPoseCandidate() && moddedProp.IsOwnerRelevant() &&
              unknown.IsOwnerRelevant(),
              "LiveHelperModel separates Surface (including Enemy), Cloth/Pose (Character/Npc), modded props, and excluded scene props");
    }
}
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
 ClothRebuildModeTest::run();
 AuthoredClothSafetyTest::run();
 NpcNativeCoverageTest::run();
 NpcLogicalPathMatchTest::run();
 NpcSubMeshHashMatchTest::run();
 BonePosePhaseTest::run();
 DualClothCompleteJobTest::run();
 MapLoadHitOnlyTest::run();
 check(MatTest::alpha(),"VFX clone alpha preserves live RGB");
 {
    using namespace SlotTest;
    record.layer0.originalMaterial={&src};record.layer0.switchMaterial={&selected};
    record.native.slot0Material={&src};
    SyncExternalOverrideIfRestored(&record);
    check(!flushes&&record.native.gameReplacingSlot0,"active VFX owns slot");
    current=&unrelated;
    familyChecks=0;
    SyncExternalOverrideIfRestored(&record);
    const int checksAfterFirstReject=familyChecks;
    SyncExternalOverrideIfRestored(&record);
    check(!flushes&&checksAfterFirstReject>0&&familyChecks==checksAfterFirstReject,
          "unrelated material rejected once and cached without repeating MatchesMaterialFamily");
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
               f'/I"{ROOT / "src"}" check.cpp bcrypt.lib /Fecheck.exe')
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        return subprocess.call([path / "check.exe"], cwd=tmp)


if __name__ == "__main__":
    result = main()
    check_pointer_contracts()
    raise SystemExit(result)
