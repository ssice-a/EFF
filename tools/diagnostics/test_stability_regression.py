"""Production-slice regressions for reload, visibility, material retries and frame input (MSVC)."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def section(name):
    text = (ROOT / 'src' / ('eiem_' + name + '.h')).read_text(encoding='utf-8-sig')

    def extract(first, stop='\n}', include=False):
        start = text.index(first)
        end = text.index(stop, start + len(first))
        if include or stop == '\n}':
            end += len(stop)
        return text[start:end] + '\n'

    return extract


def program():
    rc = section('entry_renderer_compositor')
    sh = section('entry_runtime_shapes')
    reload = section('entry_demand_generation_reload')
    ctrl = section('entry_controls')
    chord = section('shortcut_input')
    return r'''
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include "eiem_keys.h"
#include "eiem_renderer_compositor_core.h"
static int gaps=0;
void probe(const char* id, bool actual, bool expected) {
  gaps+=actual!=expected;
  std::cout<<"AUDIT "<<(actual==expected?"PASS ":"GAP ")<<id<<" actual="<<actual<<" expected="<<expected<<"\n";
}
namespace MeshReuse {
struct Ref {void* p=nullptr;void* Get()const{return p;}};
struct Record {
 bool retiredIntentOnly=true;
 struct{bool enabledCaptured=true,enabled=false;} native;
 struct{bool suppressed=false;} hw;
 struct{Ref trackedMesh;bool retiredCompanionHold=false;} layer0;
} cache;
Record* FindRecord(void*) {return &cache;}
bool hardware;
bool ReadHardwareEnabled(void*) {return hardware;}
''' + (
        rc('inline bool ReadNativeEnabled(')
        + rc('inline bool TakeRetiredIntent(')
    ) + r'''
bool read(bool oldValue,bool newValue,bool same,bool suppress){
 int renderer=1,oldMesh=2,newMesh=3;cache=Record{};
 cache.native.enabled=oldValue;cache.hw.suppressed=suppress;
 cache.layer0.trackedMesh.p=&oldMesh;hardware=newValue;
 bool saved=false,suppressed=false;
 bool matched=TakeRetiredIntent(&renderer,same?&oldMesh:&newMesh,saved,suppressed);
 EiemRender::VisibilityInputs input{};
 input.nativeEnabled=matched?saved:ReadNativeEnabled(&renderer);
 return EiemRender::ComposeVisibility(input);
}
}
namespace Appearance {
struct Package {};
struct EiemGlobalConfig{int modTextureMaxSize=0;bool legacyLuaPanels=false,allowModJunctions=false;};
namespace EiemCharacterMods {
using Choices=std::map<std::string,std::string>;
struct Member{bool appearance=true;};
struct Group{std::vector<Member> members{{true}};};
std::map<std::string,Group> Build(const std::vector<Package>&){return {{"chr",Group{}}};}
bool IsCharacterOrNpcGroup(const std::string&){return true;}
}
namespace RuntimeControls{using State=int;}
namespace DemandLoadingProbe {
using EiemCharacterMods::Choices;
struct InstalledGeneration {
 int serial=0;
 std::shared_ptr<std::vector<Package>> packages=std::make_shared<std::vector<Package>>();
 Choices appearanceChoices;
};
int installedGenerationSerial=0;
std::shared_ptr<const InstalledGeneration> installed;
auto CurrentInstalledGeneration(){return installed;}
bool InstalledGenerationFilesUnchanged(const InstalledGeneration&){return true;}
void ApplyAppearance(InstalledGeneration&){}
void RefreshGenerationDelta(InstalledGeneration&,const InstalledGeneration*){}
std::shared_ptr<const InstalledGeneration> BuildInstalledGeneration(int,int,Choices choices,bool,bool){
 auto result=std::make_shared<InstalledGeneration>();
 result->appearanceChoices=choices;
 return result;
}
}
''' + (
        reload('struct Prepared {','enum class OwnerPhase')
        + reload('std::mutex mutex;','// Manual F11')
        + reload('enum class ComparisonTarget',';\n',True)
        + reload('std::shared_ptr<Prepared> pending;', 'bool settlingAppearance=')
        + reload('void Prepare(bool toggle=', '    candidate->config=candidate->')
        + reload('    if(!previous)previous=DemandLoadingProbe::', '    if(candidate->modsHidden)candidate->generation=')
    ) + r'''    if(candidate->modsHidden)throw std::runtime_error("out-of-scope hidden generation");
''' + (
        reload('    else {\n      auto applyAllCharacters=', '    Require(bool(candidate->generation)')
        + reload('    {std::lock_guard<std::mutex> lock(mutex);pending=candidate;', '\n')
    ) + r'''
  }catch(...){throw;}
}
void commit(){
 auto candidate=pending;
 DemandLoadingProbe::installed=candidate->generation;
 pending.reset();hasPendingCandidate=false;
''' + (
        reload('  if(candidate->updateSavedAllCharacterChoices){','\n  }',True)
    ) + r'''
}
bool simulate(bool overlap){
 auto& saved=DemandLoadingProbe::installed;
 savedAllCharacterChoices.clear();
 saved=DemandLoadingProbe::BuildInstalledGeneration(0,0,{{"chr","B"}},false,false);
 appearanceRequest=AppearanceRequest{{},{},false,true,true};Prepare(false,false);
 if(!pending->updateSavedAllCharacterChoices || pending->nextSavedAllCharacterChoices.at("chr")!="B")throw std::runtime_error("did not save B");
 if(overlap)Prepare(false,true); // while the pending generation is waiting on story/scene completion
 commit();
 if(!saved->appearanceChoices.at("chr").empty())throw std::runtime_error("not disabled");
 if(!overlap){Prepare(false,true);commit();}
 appearanceRequest=AppearanceRequest{{},{},false,true,false};Prepare(false,false);commit();
 auto& cfg=saved->appearanceChoices;
 auto restored=cfg.count("chr")?cfg.at("chr"):"automatic";
 std::cout<<"CASE F10_pending="<<overlap<<" restored="<<restored<<"\n";
 return restored=="B";
}
}
namespace Material {
struct Obj {int* p=nullptr;int* Get()const{return p;}};
bool Alive(int*p){return p&&*p;}
struct SwitchMaterial{enum Status{Ready,Failed,Waiting};Status status=Ready;Obj object;};
struct State{
 uint64_t revision=10,failedAt=0;bool slotBlocked=true,slotChanged=true,waiting=false,deferredForInactive=false;
 std::string selectedPart="B",displayedPart="A";
 std::shared_ptr<SwitchMaterial> requested,displayed,profiles;
 Obj original;
};
struct Bound{
 bool nativeEnabled=true,authorVisible=false;
 std::shared_ptr<State> materialSwitch;
 uint64_t visibilityRevision=0,visibilityCheckedRevision=0,cachedPkgStateRevCtrlRev=0;
 const uint64_t*cachedPkgStateRev=nullptr;
};
struct Spec{std::string package="M";};
namespace RuntimeControls{uint64_t shapeValueRevision=10,revision=2;std::map<std::string,uint64_t> shapeStateRevisions;}
namespace RendererCompositor{
 bool HasExternalMaterialOverride(void*){return false;}
 bool IsGameReplacingSlot0(void*){return false;}
 int* UnwrappedBaseMaterial(void*){return nullptr;}
 void SetSwitchMaterial(void*,Obj,Obj){}
}
''' + (
        sh('bool VisibilityDirty(Bound&')
        + sh('bool SwitchRetryOrDead(')
    ) + r'''
void dispatch(Bound& binding){
 void* renderer=nullptr;
 auto& state=*binding.materialSwitch;
''' + (
        sh('  state.waiting=state.requested&&state.requested->status==SwitchMaterial::Waiting;', '\n  const auto current=RendererCompositor::UnwrappedBaseMaterial(renderer);')
    ) + r'''
 if(target){ state.displayed=target; state.displayedPart=state.selectedPart; }
}
bool exercise(bool loseObject){
 Bound binding; Spec spec;
 binding.materialSwitch=std::make_shared<State>(); auto& state=*binding.materialSwitch;
 int a=1,b=loseObject?0:1;
 state.requested=std::make_shared<SwitchMaterial>(); state.requested->object.p=&b;
 state.displayed=std::make_shared<SwitchMaterial>(); state.displayed->object.p=&a;
 dispatch(binding);
''' + (
        sh('  auto revIt=RuntimeControls::shapeStateRevisions.find(spec.package);','  if(changed||(first&&binding.animationCompanion))')
    ) + r'''

 bool itemSwitchActive=SwitchRetryOrDead(binding);
 bool pending=!state.selectedPart.empty() && state.failedAt!=0;
 bool retry=itemSwitchActive||pending||VisibilityDirty(binding,spec);
 std::cout<<"CASE material_dead="<<loseObject<<" displayed="<<state.displayedPart<<" retry="<<retry<<"\n";
  return loseObject?(state.displayedPart=="A"&&retry&&!itemSwitchActive&&pending):state.displayedPart=="B";
}
}
namespace EiemShortcutInput {
bool held;
bool Down(UINT vk){return held && vk==VK_F6;}
UINT Modifiers(const EiemKeyChord&){return MOD_CONTROL;}
struct Frame {
 unsigned pressed[8]{};uint64_t qpc[256]{},lastReleaseQpc[256]{};uint8_t mods[256]{};
 void NotePhysical(UINT,bool,bool){}
''' + (
        chord('  bool LatchedChord(', '\n  }',True)
    ) + r'''
}vkFrame;
}
''' + (
        ctrl('bool Down(const EiemKeyChord& key) {')
        + ctrl('bool ShortcutDown(const EiemKeyChord&')
        + ctrl('bool AnimationKeyDown(const EiemKeyChord& key,bool (*sample)(const EiemKeyChord&)){')
    ) + r'''
int simulate(bool longPress){
 auto sample=Down;
 EiemShortcutInput::held=longPress;
 auto& f=EiemShortcutInput::vkFrame;
 f.pressed[VK_F6/32]=1u<<(VK_F6%32);f.mods[VK_F6]=MOD_CONTROL;f.qpc[VK_F6]=1;
 auto reserved=[](const EiemKeyChord&){return false;};
 struct Binding {EiemKeyChord chord;bool held=false;};
''' + (
        ctrl('  const bool dedupChords=(sample==Down);', '  const bool hasUiHold=')
    ) + r'''
 int out=0;
 for(auto binding:{Binding{{VK_F6,0}},Binding{{VK_F6,MOD_CONTROL}}}){
''' + (
        ctrl('    const bool physical=!reserved(binding.chord)', '    const bool enabled=keySwitchEnabled')
    ) + r'''
   out|=binding.chord.modifiers?2:1;
 }
 return out;
}


namespace Suppression {
struct Ref {void* handle=nullptr;void* Get()const{return handle;}};
struct Record {
  struct {bool enabled=false,enabledCaptured=false;} native;
  struct {bool suppressed=true;} hw;
  bool hiddenByRule=false;
  struct {bool isOutgoingClone=false,active=false;Ref trackedMesh;} layer0;
  bool retiring=false,retiredIntentOnly=false,helperInitDetached=false;
  unsigned dirty=0;
};
std::unordered_map<void*,Record> records;
std::vector<void*> suppressedKeys;
std::unordered_map<void*,size_t> suppressedIndex;
int keys[21],reads=0;
Record* FindRecord(void* k) {return records.count(k)?&records.at(k):nullptr;}
namespace UnityApi {bool Alive(void* k) {return k!=&keys[20];}}
EiemRender::VisibilityInputs BuildVisInputs(const Record& r,bool){
  EiemRender::VisibilityInputs input{};
  input.nativeEnabled=r.native.enabled;
  input.surfaceVis=!r.hiddenByRule;
  return input;
}
using RendererRecord=Record;
namespace RuntimeShapes {void OnNativeEnabledChanged(void*,bool){} bool OwnsMeshForCompositor(void*,void* mesh) {return mesh==keys;}}
bool ReadHardwareEnabled(void* key){++reads;return *static_cast<int*>(key)!=0;}
void FlushRecord(Record& rec){
  if(!(rec.dirty&EiemRender::DirtyVisibility))throw std::runtime_error("unmarked flush");
  for(auto& it:records)if(&it.second==&rec)*static_cast<int*>(it.first)=0;
}
''' + (
        rc('inline void SyncIndexedKey(')
        + rc('inline void SyncSuppressedKey(')
        + rc('inline bool WatchesHiddenOutput(const RendererRecord& rec) noexcept {')
        + rc('inline void RecheckSuppressedVisibility(')
    ) + r'''
void exercise(){
  for(auto& k:keys){records[&k]={};SyncSuppressedKey(&k,true);SyncSuppressedKey(&k,true);}
  records[keys].layer0={false,true,{keys}};
  records[keys+1].layer0={false,true,{keys+1}};
  records[keys+2].retiredIntentOnly=true;
  records[keys+3].helperInitDetached=true;
  records[keys+4].layer0.isOutgoingClone=true;
  records[keys+5].retiring=true;
  auto& rule=records[keys+6];
  rule.hw.suppressed=false;
  rule.hiddenByRule=true;
  probe("native_disabled_rule_observed",WatchesHiddenOutput(rule),true);
  RecheckSuppressedVisibility();
  RecheckSuppressedVisibility();
  // Simulate a delayed native culling refresh with no setter on frame 3.
  for(auto& k:keys)k=1;
  bool bounded=true;
  for(int i=0;i<4;++i){reads=0;RecheckSuppressedVisibility();bounded&=reads<=8;}
  probe("bounded_dead_pruned",bounded&&suppressedKeys.size()==20,true);
  probe("native_reenable_remembered",rule.native.enabled&&rule.native.enabledCaptured,true);
  rule.hiddenByRule=false;
  probe("rule_removed_restores_native",EiemRender::ComposeVisibility(BuildVisInputs(rule,true)),true);
  probe("delayed_covered",keys[0]==0,true);
  probe("rule_only_covered",std::all_of(keys+6,keys+20,[](int k){return !k;}),true);
  probe("no_write_to_retired_reused_or_detached",std::all_of(keys+1,keys+6,[](int k){return k==1;}),true);
  for(auto& k:keys)SyncSuppressedKey(&k,false);
  probe("suppression_drained",suppressedKeys.empty()&&suppressedIndex.empty(),true);
}
}
namespace EmptyMesh {
bool registrationPaused=false;
std::map<void*,int> bound;
bool Alive(void* p){return p!=nullptr;}
void* BindingMesh(void*,void* p){return p;}
int restored=0,ready=0;
void RetireRenderer(void* r){bound.erase(r);}
namespace RendererCompositor {bool HasRetiredIntent(void*){return true;}}
void RestoreReusedVisibility(void*,void*){++restored;}
''' + (
        sh('void RegisterRenderer(void* renderer,void* mesh,bool modelReady=true) {', '  // Fast-path:')
    ) + r'''
  ++ready;
}
void exercise(){
  int r,mesh;bound[&r]=1;
  RegisterRenderer(&r,nullptr);
  probe("empty_mesh_retires_old_binding",bound.empty()&&restored==1&&ready==0,true);
  RegisterRenderer(&r,&mesh);
  probe("next_valid_mesh_continues",ready==1,true);
}
}
struct Window {
''' + (
        sh('  static constexpr size_t maxSamples =','  static int64_t Now()')
    ) + r'''
};
void checkWindow(){
  struct Perf : Window {
    int64_t windowStartQpc=100, freq=1000;
    int lastModsHidden=0,frames=10,closed=0;
    void Flush(int,bool hidden,int64_t now){closed=frames;frames=0;lastModsHidden=hidden;windowStartQpc=now;}
  }framePerf;
  const bool hiddenAfterCommit=true;
  const int frame=11;
  const int64_t t0=150;
''' + (
        sh('  if (framePerf.windowStartQpc == 0)', '  framePerf.reloadTicks +=')
    ) + r'''
  probe("commit_frame_in_new_window",framePerf.closed==10 && framePerf.lastModsHidden==1 &&
        framePerf.frames==1 && framePerf.windowStartQpc==t0,true);
}
int main(){
  checkWindow();
  EmptyMesh::exercise();
  Suppression::exercise();
  for(int hz:{60,144,165,240,1100}){
    Window w;
    for(int i=0;i<30*hz;++i)w.Sample(i==29*hz ? 200.f : 1000.f/hz);
    probe("late_spike", w.peakMs==200.f && w.frameDtMs.size()==(std::min)(size_t(30*hz),w.maxSamples),true);
  }
  probe("ctrl_f6_tap",simulate(false)==2,true);
  probe("ctrl_f6_hold",simulate(true)==2,true);
    probe("different_mesh_off_to_on",MeshReuse::read(false,true,false,false),true);
    probe("different_mesh_on_to_off",MeshReuse::read(true,false,false,false),false);
    probe("same_mesh_remembers_native",MeshReuse::read(true,false,true,false),true);
    probe("suppressed_preserves_native",MeshReuse::read(true,false,false,true),true);
    probe("f10_after_commit_preserves_choice",Appearance::simulate(false),true);
    probe("f10_before_commit_preserves_choice",Appearance::simulate(true),true);
    probe("material_live_selected",Material::exercise(false),true);
    probe("material_dead_requested_scheduled",Material::exercise(true),true);

  return gaps?1:0;
}
'''


def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output(
        [vswhere, "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
         "-property", "installationPath"], text=True).strip()
    vc = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    with TemporaryDirectory() as tmp:
        path = Path(tmp)
        (path / "check.cpp").write_text(program(), encoding="utf8")
        cmd = f'call "{vc}" >nul && cl /nologo /utf-8 /EHsc /std:c++17 /MT /I"{ROOT / "src"}" check.cpp /Fecheck.exe'
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        subprocess.run([path / "check.exe"], cwd=tmp, check=True)


if __name__ == "__main__":
    main()
