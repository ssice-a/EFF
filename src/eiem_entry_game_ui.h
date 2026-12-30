#pragma once
#include "eiem_game_ui.h"
#include <algorithm>
#include <map>
#include <unordered_map>
#include <unordered_set>

// Only the main thread may enqueue Unity refs or apply masks.
// Never change GameObject activation, native text, layer masks or camera state.
namespace Entry::RuntimeGameUi {
using UnityApi::Ref;
using UnityApi::Alive;
using UnityApi::Call;
using UnityApi::Scalar;
struct TextType { Ref type; void* getter=nullptr; };
struct Api {
  Ref canvas,group;
  void* tmpText=nullptr;
  std::vector<TextType> labels;
  void *find=nullptr,*findUnsorted=nullptr,*root=nullptr,*order=nullptr;
  void *add=nullptr,*alpha=nullptr,*setAlpha=nullptr;
  bool ready=false;
};
inline Api api;
inline void InstallNotifications(void** assemblies,size_t count);

inline void Install(void** assemblies,size_t count) noexcept {
  try {
    auto klass=[&](const char* ns,const char* name){return FindClass(ns,name,assemblies,count);};
    Api a;
    auto canvas=klass("UnityEngine","Canvas"),group=klass("UnityEngine","CanvasGroup");
    a.canvas=UnityApi::MakeSystemType(canvas);
    a.group=UnityApi::MakeSystemType(group);
    a.root=Exact(canvas,"get_isRootCanvas",{},"System.Boolean",false);
    a.order=Exact(canvas,"get_sortingOrder",{},"System.Int32",false);
    a.findUnsorted=Exact(UnityApi::objectClass,"FindObjectsByType",
        {"System.Type","UnityEngine.FindObjectsSortMode"},"UnityEngine.Object[]",true);
    a.find=Exact(UnityApi::objectClass,"FindObjectsOfType",{"System.Type"},"UnityEngine.Object[]",true);
    a.add=Exact(UnityApi::gameObjectClass,"AddComponent",{"System.Type"},"UnityEngine.Component",false);
    a.alpha=Exact(group,"get_alpha",{},"System.Single",false);
    a.setAlpha=Exact(group,"set_alpha",{"System.Single"},"System.Void",false);
    auto text=[&](void* cls)->void*{
      if(!cls)return nullptr;
      auto type=UnityApi::MakeSystemType(cls);
      auto getter=Exact(cls,"get_text",{},"System.String",false);
      if(type.Get())a.labels.push_back({std::move(type),getter});
      return getter;
    };
    auto legacy=klass("UnityEngine.UI","Text");
    text(legacy);
    // Query the base type under Canvas roots to include game-specific TMP subclasses.
    auto tmp=klass("TMPro","TMP_Text");
    a.tmpText=text(tmp);
    a.ready=a.canvas.Get()&&a.group.Get()&&(a.findUnsorted||a.find)&&a.alpha&&a.setAlpha&&
            a.add&&UnityApi::objectDestroy&&UnityApi::goGetComponent&&UnityApi::goTransform&&
            UnityApi::trGetParent&&UnityApi::componentGo&&UnityApi::objectName&&Ref::weakHandle;
    api=std::move(a);
  }catch(...){api.ready=false;}
  if(api.ready)try{InstallNotifications(assemblies,count);}
  catch(...){Log("[GAME-UI-EVENTS] optional binding failed, retaining scheduled discovery");}
}

inline void* Transform(void* go) {
  return UnityApi::goTransformIcall?UnityApi::goTransformIcall(go):Call(UnityApi::goTransform,go);
}
inline void* Parent(void* tr) {
  return UnityApi::trGetParentIcall?UnityApi::trGetParentIcall(tr):Call(UnityApi::trGetParent,tr);
}
inline std::string Path(void* go) {
  std::string path;
  auto tr=Transform(go);
  for(unsigned depth=0;depth<14&&Alive(tr);++depth,tr=Parent(tr)){
    auto name=EiemGameUi::DisplayName(UnityApi::Name(tr));
    path=path.empty()?std::move(name):name+" / "+path;
  }
  return path;
}

struct Mask {
  Ref group,owner;
  float previous=1.f;
  bool added=false;
  void Set(void* obj,float value){
    void* args[]={&value};
    Call(api.setAlpha,obj,args);
  }
  struct Result { bool acquired; float before,after; };
  Result Hide(void* go) {
    auto obj=group.Get();
    const bool acquired=!Alive(obj);
    if(acquired){
      group={};owner={};
      void* args[]={api.group.Get()};
      obj=Call(UnityApi::goGetComponent,go,args);
      const bool created=!Alive(obj);
      if(created)obj=Call(api.add,go,args);
      Require(Alive(obj),"UI alpha group unavailable");
      // Pin only masked components. Losing a weak wrapper while alpha is zero
      // must never orphan an invisible group on a pooled page.
      try {
        auto saved=Ref::Make(obj,false);
        owner=Ref::Make(go,false);
        previous=Scalar<float>(api.alpha,obj);
        group=std::move(saved);
        added=created;
      }catch(...){owner={};if(created)UnityApi::DestroyObject(obj);throw;}
    }
    const float current=acquired?previous:Scalar<float>(api.alpha,obj);
    if(current!=0.f){
      previous=current; // keep a native fade observed during the mask
      Set(obj,0.f);
      return {acquired,current,Scalar<float>(api.alpha,obj)};
    }
    return {acquired,current,current};
  }
  void Restore(){
    auto obj=group.Get();
    if(Alive(obj)){
      // A native write after the last sample wins over our saved value.
      if(Scalar<float>(api.alpha,obj)==0.f)Set(obj,previous);
      if(added)UnityApi::DestroyObject(obj);
    }
    group={};owner={};added=false;
  }
};

struct Target {
  bool canvas=false,branch=false,uid=false;
  int order=0;
};
struct Discovery {
  std::unordered_map<void*,Target> found;
  size_t errors=0;
  // A local notification is not a catalog refresh. Only labels we actually
  // classified can lose their old UID flag; untouched HUD/Ins slots survive.
  bool partial=false;
  std::unordered_set<void*> checked, siblings, captions;
  std::unordered_map<void*,void*> numbers;
  std::unordered_map<void*,bool> namedParents;
  void Label(void* label,void* getter,bool dirty=false) {
    auto go=UnityApi::ComponentGo(label);
    if(!Alive(go)||!UnityApi::ActiveInHierarchy(go))return;
    if(partial&&(checked.count(go)||found.count(go)))return;
    auto parent=UnityApi::ComponentGo(Parent(Transform(go)));
    if(Alive(parent)){
      auto node=namedParents.try_emplace(parent,false);
      if(node.second)node.first->second=EiemGameUi::UidNode(UnityApi::Name(parent));
      if(node.first->second){found[parent].uid=true;return;}
    }
    if(EiemGameUi::UidNode(UnityApi::Name(go)))found[go].uid=true;
    if(!getter)return;
    // Keep the classification, never the string or account number.
    const auto tag=EiemGameUi::Classify(String(Call(getter,label)));
    if(partial)checked.insert(go);
    if(tag==EiemGameUi::Label::Uid)found[go].uid=true;
    else if(parent&&(tag==EiemGameUi::Label::Prefix||tag==EiemGameUi::Label::Number)){
      if(dirty)siblings.insert(parent);
      if(tag==EiemGameUi::Label::Prefix)captions.insert(parent);
      else {
        auto value=numbers.emplace(parent,go);
        if(!value.second&&value.first->second!=go)value.first->second=nullptr;
      }
    }
  }
  void Labels(void* root) {
    if(!UnityApi::goGetComponentsInChildren)return;
    for(const auto& kind:api.labels){
      unsigned char inactive=0;
      void* args[]={kind.type.Get(),&inactive};
      auto list=Ref::Make(Call(UnityApi::goGetComponentsInChildren,root,args),false);
      for(auto label:UnityApi::ReferenceArray(list.Get())){
        try {Label(label,kind.getter);}catch(...){++errors;}
      }
    }
  }
  void Resolve(){
    // A single dirty number is not evidence of a UID. Check the unchanged
    // caption and competing numbers on direct siblings, not the whole canvas.
    for(auto parent:siblings)try {
      if(!UnityApi::trChildCount||!UnityApi::trGetChild){Labels(parent);continue;}
      auto tr=Transform(parent);
      const int count=Scalar<int>(UnityApi::trChildCount,tr);
      for(int i=0;i<count;++i){
        void* args[]={&i};
        auto go=UnityApi::ComponentGo(Call(UnityApi::trGetChild,tr,args));
        if(!Alive(go)||checked.count(go)||!UnityApi::ActiveInHierarchy(go))continue;
        for(const auto& kind:api.labels){
          void* type[]={kind.type.Get()};
          auto label=Call(UnityApi::goGetComponent,go,type);
          if(Alive(label))Label(label,kind.getter);
        }
      }
    }catch(...){++errors;captions.erase(parent);}
    for(const auto& row:numbers)if(row.second&&captions.count(row.first))found[row.second].uid=true;
  }
  void Branches(void* go,int order,bool includeAll) {
    if(!UnityApi::trChildCount||!UnityApi::trGetChild)return;
    auto tr=Transform(go);
    if(!Alive(tr))return;
    const int count=Scalar<int>(UnityApi::trChildCount,tr);
    for(int i=0;i<count;++i){
      void* args[]={&i};
      auto child=UnityApi::ComponentGo(Call(UnityApi::trGetChild,tr,args));
      if(!Alive(child)||!UnityApi::ActiveInHierarchy(child))continue;
      const bool uid=EiemGameUi::UidNode(UnityApi::Name(child));
      if(!includeAll&&!uid)continue;
      auto& t=found[child];
      t.branch=true;
      if(!t.canvas)t.order=order;
      t.uid|=uid;
    }
  }
  void Scan(bool catalog,bool uid,bool branches) {
    int unsorted=0;
    void* args[]={api.canvas.Get(),&unsorted};
    auto list=Ref::Make(Call(api.findUnsorted?api.findUnsorted:api.find,nullptr,args),false);
    Require(list.Get()!=nullptr,"UI canvas search unavailable");
    for(auto canvas:UnityApi::ReferenceArray(list.Get())){
      try {
        if(!Alive(canvas))continue;
        auto go=UnityApi::ComponentGo(canvas);
        if(!Alive(go)||!UnityApi::ActiveInHierarchy(go))continue;
        const bool root=!api.root||Scalar<unsigned char>(api.root,canvas)!=0;
        const bool named=uid&&EiemGameUi::UidNode(UnityApi::Name(go));
        const int order=catalog&&api.order?Scalar<int>(api.order,canvas):0;
        if(catalog||named){
          auto& target=found[go];
          target.canvas=true;
          target.uid|=named;
          target.order=order;
        }
        // Textless badges under the root canvas must not depend on Ins being open.
        if(root&&(branches||uid))Branches(go,order,branches);
        if(root&&uid)Labels(go);
      }catch(...){++errors;}
    }
    Resolve();
  }
};

enum class MaskStage { Tick, Scan, Queue, Pre, Before, After };
struct Slot {
  Ref go;
  Mask mask;
  uint64_t token=0;
  Target target{};
  bool seen=false,dormantUid=false,verified=false;
};
class Service {
  std::unordered_map<void*,Slot> slots;
  EiemGameUi::Options options;
  uint64_t token=0,revision=0,scene=0,nextScan=0,nextApply=0;
  bool inspecting=false,started=false;
  // Canvas passes are not frames. A successful sample proves local alpha
  // only, not what reached the screen. Never log names, paths or text.
  struct MaskTrace {
    uint64_t pass=0,acquired=0,late=0,reapplied=0,unmasked=0,verified=0,released=0,failed=0;
    void Note(uint64_t& count,MaskStage stage,const char* event,uint64_t slot) noexcept {
      static const char* const stages[]={"tick","scan","queue","pre","will-before","will-after"};
      ++count;
      if(count>16&&(count&(count-1)))return;
      try {Log("[GAME-UI-UID] stage=%s event=%s pass=%llu slot=%llu count=%llu",
               stages[size_t(stage)],event,pass,slot,count);}
      catch(...){/* diagnostics must not affect the mask */}
    }
  } trace;

  void Retire(EiemGameUi::Channel& channel,uint64_t key){
    if(options.layers.erase(key))channel.Retire(key);
  }
  Slot& Acquire(EiemGameUi::Channel& channel,void* go) {
    auto& s=slots[go];
    if(s.go.Get()!=go){
      s.mask.Restore();
      Retire(channel,s.token);
      s.go=Ref::Make(go,true);
      s.token=++token;
      s.target={};s.dormantUid=false;s.verified=false;
    }
    return s;
  }
  // Remember only parents of standalone UID captions. If the caption or a
  // competing number becomes ordinary text, re-evaluate its unchanged peers.
  std::unordered_map<void*,Ref> captionParents;
  void RememberCaptions(const Discovery& d){
    for(auto parent:d.captions){
      auto& saved=captionParents[parent];
      if(saved.Get()!=parent)saved=Ref::Make(parent,true);
    }
  }
  void Merge(EiemGameUi::Channel& channel,const Discovery& scan){
    captionParents.clear();
    RememberCaptions(scan);
    for(auto& row:slots)row.second.seen=false;
    for(auto& [go,target]:scan.found){
      auto& s=Acquire(channel,go);
      s.seen=true;s.target=target;s.dormantUid=false;
    }
  }
  void Apply(EiemGameUi::Channel& channel,EiemGameUi::Report* report,bool sampled=true,const Discovery* update=nullptr,
             MaskStage stage=MaskStage::Tick) {
    for(auto it=slots.begin();it!=slots.end();){
      auto cur=it++;
      auto& s=cur->second;
      const bool wasUid=s.target.uid;
      // Between scans only check active masks, not the whole UI catalog.
      if(update){
        if(!s.target.uid)continue;
        if(update->checked.count(cur->first)&&!update->found.count(cur->first))s.target.uid=false;
      }else if(!sampled&&!s.mask.group.Get())continue;
      try {
        auto go=s.go.Get();
        const bool live=go&&go==cur->first&&Alive(go);
        const bool active=live&&UnityApi::ActiveInHierarchy(go);
        // Pooled, named UID widgets can wake without a text rebuild or a panel
        // event. Retain only their weak identity, never an inactive alpha mask.
        // Text-derived matches must be classified again by the enable callback.
        if(live&&tracking&&s.target.uid&&!active){
          if(s.mask.group.Get())s.mask.Restore();
          s.verified=false;
          if(s.dormantUid||EiemGameUi::UidNode(UnityApi::Name(go))){
            s.dormantUid=true;
            continue;
          }
        }
        if(s.dormantUid){
          s.dormantUid=false;
          s.target.uid=active&&tracking&&EiemGameUi::UidNode(UnityApi::Name(go));
          if(s.target.uid)s.seen=true;
        }
        const bool displayed=active&&s.seen;
        const auto& t=s.target;
        const bool wanted=displayed&&options.Wants(s.token,t.canvas,t.uid);
        bool masked=false;
        if(wanted){
          const auto sample=s.mask.Hide(go);
          masked=sample.after==0.f;
          if(!masked&&report)++report->errors;
          if(t.uid&&tracking){
            if(sample.acquired||!masked)s.verified=false;
            if(!masked)trace.Note(trace.unmasked,stage,"unmasked",s.token);
            else if(sample.acquired)trace.Note(stage==MaskStage::After?trace.late:trace.acquired,stage,"acquire",s.token);
            else if(sample.before!=0.f)trace.Note(trace.reapplied,stage,"reapply",s.token);
            if(masked&&stage==MaskStage::After&&!s.verified){
              s.verified=true;
              trace.Note(trace.verified,stage,"confirmed",s.token);
            }
          }
        }else if(s.mask.group.Get()){
          s.mask.Restore();
          s.verified=false;
          if(wasUid&&active&&tracking)trace.Note(trace.released,stage,"release-active",s.token);
        }
        if(!displayed||(!t.uid&&!t.canvas&&!t.branch)){
          if(!live)Retire(channel,s.token);
          if(!live||!options.layers.count(s.token))slots.erase(cur);
          continue;
        }
        if(!report)continue;
        if(t.uid){++report->uidFound;if(masked)++report->uidMasked;}
        if(t.canvas||t.branch)
          report->layers.push_back({s.token,Path(go),t.order,t.canvas,t.uid,masked});
      }catch(...){
        if(wasUid&&tracking)trace.Note(trace.failed,stage,"error",s.token);
        if(report)++report->errors;
      }
    }
  }
  struct Pending { Ref component; bool panel; };
  std::unordered_map<void*,Pending> pending;
  bool tracking=false,busy=false;
  struct Guard {
    bool& flag;
    explicit Guard(bool& f):flag(f){flag=true;}
    ~Guard(){flag=false;}
  };
  void Flush(EiemGameUi::Channel& channel,MaskStage stage=MaskStage::Queue){
    if(!tracking)return;
    if(pending.empty()){
      static const Discovery unchanged;
      Apply(channel,nullptr,false,&unchanged,stage);
      return;
    }
    Discovery d;
    d.partial=true;
    {
      // Unity can emit further notifications during a read or a mask write.
      // Never iterate the queue being filled by the callbacks.
      decltype(pending) batch;
      batch.swap(pending);
      for(const auto& row:batch)try{
        auto obj=row.second.component.Get();
        if(!Alive(obj))continue;
        if(row.second.panel){
          auto go=UnityApi::ComponentGo(obj);
          if(Alive(go)&&UnityApi::ActiveInHierarchy(go))d.Labels(go);
        }else d.Label(obj,api.tmpText,true);
      }catch(...){++d.errors;}
      for(const auto& pair:captionParents)
        if(d.namedParents.count(pair.first)&&pair.second.Get()==pair.first)d.siblings.insert(pair.first);
      d.Resolve();
      RememberCaptions(d);
      for(auto& row:d.found){
        auto& s=Acquire(channel,row.first);
        s.seen=true;
        s.dormantUid=false;
        s.target.uid=true; // do not overwrite the layer token, kind or order
      }
    }
    // A fade may overwrite alpha without changing any text. Recheck even
    // for a second canvas submission within the same Unity frame.
    Apply(channel,nullptr,false,&d,stage);
  }
public:
  void Notify(void* component,bool panel) noexcept {
    if(!tracking||!component||pending.count(component)||pending.size()>=4096)return;
    try {pending.emplace(component,Pending{Ref::Make(component,false),panel});}
    catch(...){/* regular discovery remains available */}
  }
  void BeforeCanvas(EiemGameUi::Channel& channel,MaskStage stage=MaskStage::Pre) noexcept {
    if(busy)return;
    ++trace.pass;
    // A canvas may be submitted before EFF's first LateUpdate. Respect the
    // actual channel, including users who disabled masking, from draw zero.
    if(!started&&api.ready){Tick(channel,false,0,0,false,stage);return;}
    if(!tracking)return;
    Guard guard(busy);
    try {Flush(channel,stage);}catch(...){/* keep the regular discovery fallback */}
  }
  // 'now' is monotonic wall time. Paused and slow-motion UI must still be usable.
  bool Tick(EiemGameUi::Channel& channel,bool panelOpen,uint64_t now,uint64_t sceneRevision,bool stop=false,
            MaskStage origin=MaskStage::Tick) noexcept {
    const bool browse=panelOpen&&channel.inspecting.load(std::memory_order_relaxed);
    const auto serial=channel.revision.load(std::memory_order_acquire);
    const bool changed=serial!=revision||browse!=inspecting||scene!=sceneRevision;
    if(busy)return false;
    Guard guard(busy);
    if(!changed&&!stop&&now<nextApply){
      if(!pending.empty())try{Flush(channel);}catch(...){}
      return false;
    }
    try {
      if(changed)options=channel.Read();
      if(stop){options={};options.hideUid=false;}
      started=api.ready||stop;
      tracking=api.ready&&!stop&&options.hideUid&&(browse||!options.hideAll);
      if(!tracking)pending.clear();
      inspecting=browse;revision=serial;scene=sceneRevision;
      const bool scan=changed||now>=nextScan||stop;
      const bool need=!stop&&(browse||options.hideAll||options.hideUid||!options.layers.empty());
      if(!need&&slots.empty()){nextApply=nextScan=now+4000;return false;}
      std::shared_ptr<EiemGameUi::Report> report;
      if(scan&&browse)report=std::make_shared<EiemGameUi::Report>();
      if(scan){
        Discovery discovery;
        if(api.ready&&need){
          const bool branches=browse||!options.layers.empty();
          // With the inspector closed, a global mask only needs active
          // canvases. Rescan UID labels immediately when leaving this mode.
          discovery.Scan(branches||options.hideAll,browse||(options.hideUid&&!options.hideAll),branches);
        }
        Merge(channel,discovery);
        if(report){report->ready=api.ready;report->errors=discovery.errors;}
        nextScan=now+(!api.ready?5000:browse?850:options.hideAll?350:slots.empty()?1100:3000);
      }
      Apply(channel,report.get(),scan,nullptr,scan&&origin==MaskStage::Tick?MaskStage::Scan:origin);
      if(!pending.empty())Flush(channel);
      nextApply=slots.empty()?nextScan:std::min<uint64_t>(nextScan,now+80);
      if(report){
        std::sort(report->layers.begin(),report->layers.end(),[](const auto& a,const auto& b){
          if(a.order!=b.order)return a.order>b.order;
          return a.path==b.path?a.key<b.key:a.path<b.path;
        });
        channel.Publish(std::move(report));
        return true;
      }
    }catch(...){
      // Do not strand a previous mask just because enumeration failed.
      Apply(channel,nullptr);
      nextApply=nextScan=now+1000;
      if(browse){channel.Publish({});return true;}
    }
    return false;
  }
};
inline Service service;

// Use EFF's optional, exact managed bindings. Activation and text rebuild
// callbacks only enqueue; they never add a CanvasGroup inside SetVerticesDirty.
using ComponentEvent=void(*)(void*,void*);
using CanvasEvent=void(*)(void*);
inline ComponentEvent originalPanel=nullptr,originalDirty=nullptr;
inline ComponentEvent originalUiEnabled=nullptr,originalTmpEnabled=nullptr;
inline CanvasEvent originalPreCanvas=nullptr,originalCanvas=nullptr;
inline bool CanObserve() noexcept {
  return UnityApi::managedAlive.load(std::memory_order_relaxed)&&UnityApi::OnMainThreadFast()&&
         !RuntimeControls::panel.stopping.load(std::memory_order_relaxed);
}
inline void Enabled(ComponentEvent original,void* self,void* info,bool panel){
  // OnEnable can submit a nested canvas. Queue before forwarding and once
  // again after initialization. Notify coalesces if the first item was not consumed.
  if(CanObserve())service.Notify(self,panel);
  original(self,info);
  if(CanObserve())service.Notify(self,panel);
}
inline void PanelEnabled(void* self,void* info){Enabled(originalPanel,self,info,true);}
inline void UiEnabled(void* self,void* info){Enabled(originalUiEnabled,self,info,false);}
inline void TmpEnabled(void* self,void* info){Enabled(originalTmpEnabled,self,info,false);}
inline void TextDirty(void* self,void* info){
  originalDirty(self,info);
  if(CanObserve())service.Notify(self,false);
}
inline void CanvasPass(MaskStage stage) noexcept {
  if(!UnityApi::managedAlive.load(std::memory_order_relaxed)||
     RuntimeControls::panel.stopping.load(std::memory_order_relaxed))return;
  try {
    // Only Canvas may initialize the main-thread cache, never a text callback.
    if(UnityApi::OnMainThreadFast()||UnityApi::Main())service.BeforeCanvas(RuntimeControls::panel.gameUi,stage);
  }catch(...){}
}
inline void PreRender(void* info){
  CanvasPass(MaskStage::Pre);
  originalPreCanvas(info);
}
inline void WillRender(void* info){
  CanvasPass(MaskStage::Before);
  originalCanvas(info);
  // Canvas listeners can populate a pooled card or restart a fade while
  // rebuilding it. Catch those changes before control returns to the player.
  CanvasPass(MaskStage::After);
}
inline void InstallNotifications(void** assemblies,size_t count) {
  auto bind=[&](const char* ns,const char* name,const char* method,bool stat,void* fn,void** saved){
    if(*saved)return true;
    auto cls=FindClass(ns,name,assemblies,count);
    return cls&&Entry::Install(cls,method,{},"System.Void",stat,fn,saved);
  };
  const bool panel=bind("Beyond.UI","LuaPanel","OnEnable",false,(void*)PanelEnabled,(void**)&originalPanel);
  const bool text=bind("TMPro","TextMeshProUGUI","SetVerticesDirty",false,(void*)TextDirty,(void**)&originalDirty);
  const bool uiEnable=bind("Beyond.UI","UIText","OnEnable",false,(void*)UiEnabled,(void**)&originalUiEnabled);
  const bool tmpEnable=bind("TMPro","TextMeshProUGUI","OnEnable",false,(void*)TmpEnabled,(void**)&originalTmpEnabled);
  const bool pre=bind("UnityEngine","Canvas","SendPreWillRenderCanvases",true,(void*)PreRender,(void**)&originalPreCanvas);
  const bool canvas=bind("UnityEngine","Canvas","SendWillRenderCanvases",true,(void*)WillRender,(void**)&originalCanvas);
  Log("[GAME-UI-EVENTS] panel=%d tmp=%d beforeCanvas=%d uiEnable=%d tmpEnable=%d preCanvas=%d",
      int(panel),int(text),int(canvas),int(uiEnable),int(tmpEnable),int(pre));
}
} // namespace Entry::RuntimeGameUi
