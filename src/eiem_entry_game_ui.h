#pragma once
#include "eiem_game_ui.h"
#include <algorithm>
#include <map>
#include <unordered_map>
#include <unordered_set>

// Called only by the existing once-per-frame main-thread coordinator.
// Never change GameObject activation, native text, layer masks or camera state.
namespace Entry::RuntimeGameUi {
using UnityApi::Ref;
using UnityApi::Alive;
using UnityApi::Call;
using UnityApi::Scalar;
struct TextType { Ref type; void* getter=nullptr; };
struct Api {
  Ref canvas,group;
  std::vector<TextType> labels;
  void *find=nullptr,*findUnsorted=nullptr,*root=nullptr,*order=nullptr;
  void *add=nullptr,*alpha=nullptr,*setAlpha=nullptr;
  bool ready=false;
};
inline Api api;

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
    auto text=[&](void* cls,void* base){
      if(!cls)return;
      auto type=UnityApi::MakeSystemType(cls);
      if(type.Get())a.labels.push_back({std::move(type),Exact(base,"get_text",{},"System.String",false)});
    };
    auto legacy=klass("UnityEngine.UI","Text");
    text(legacy,legacy);
    // Query the base type under Canvas roots to include game-specific TMP subclasses.
    auto tmp=klass("TMPro","TMP_Text");
    text(tmp,tmp);
    a.ready=a.canvas.Get()&&a.group.Get()&&(a.findUnsorted||a.find)&&a.alpha&&a.setAlpha&&
            a.add&&UnityApi::objectDestroy&&UnityApi::goGetComponent&&UnityApi::goTransform&&
            UnityApi::trGetParent&&UnityApi::componentGo&&UnityApi::objectName&&Ref::weakHandle;
    api=std::move(a);
  }catch(...){api.ready=false;}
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
  void Hide(void* go) {
    auto obj=group.Get();
    if(!Alive(obj)){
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
    const float current=Scalar<float>(api.alpha,obj);
    if(current!=0.f){
      previous=current; // keep a native fade observed during the mask
      Set(obj,0.f);
    }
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
  void Labels(void* root) {
    if(!UnityApi::goGetComponentsInChildren)return;
    std::unordered_set<void*> captions;
    std::unordered_map<void*,void*> numbers;
    std::unordered_map<void*,bool> namedParents;
    for(const auto& kind:api.labels){
      unsigned char inactive=0;
      void* args[]={kind.type.Get(),&inactive};
      auto list=Ref::Make(Call(UnityApi::goGetComponentsInChildren,root,args),false);
      for(auto label:UnityApi::ReferenceArray(list.Get())){
        try {
          auto go=UnityApi::ComponentGo(label);
          if(!Alive(go)||!UnityApi::ActiveInHierarchy(go))continue;
          auto parent=UnityApi::ComponentGo(Parent(Transform(go)));
          if(Alive(parent)){
            auto node=namedParents.try_emplace(parent,false);
            if(node.second)node.first->second=EiemGameUi::UidNode(UnityApi::Name(parent));
            if(node.first->second){found[parent].uid=true;continue;}
          }
          if(EiemGameUi::UidNode(UnityApi::Name(go)))found[go].uid=true;
          if(!kind.getter)continue;
          // The only result retained from text is a classification.
          const auto tag=EiemGameUi::Classify(String(Call(kind.getter,label)));
          if(tag==EiemGameUi::Label::Uid)found[go].uid=true;
          else if(tag==EiemGameUi::Label::Prefix&&parent)captions.insert(parent);
          else if(tag==EiemGameUi::Label::Number&&parent){
            auto value=numbers.emplace(parent,go);
            if(!value.second&&value.first->second!=go)value.first->second=nullptr;
          }
        }catch(...){++errors;}
      }
    }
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
  }
};

struct Slot {
  Ref go;
  Mask mask;
  uint64_t token=0;
  Target target{};
  bool seen=false;
};
class Service {
  std::unordered_map<void*,Slot> slots;
  EiemGameUi::Options options;
  uint64_t token=0,revision=0,scene=0,nextScan=0,nextApply=0;
  bool inspecting=false;

  void Retire(EiemGameUi::Channel& channel,uint64_t key){
    if(options.layers.erase(key))channel.Retire(key);
  }
  void Merge(EiemGameUi::Channel& channel,const Discovery& scan){
    for(auto& row:slots)row.second.seen=false;
    for(auto& [go,target]:scan.found){
      auto& s=slots[go];
      if(s.go.Get()!=go){
        s.mask.Restore();
        Retire(channel,s.token);
        s.go=Ref::Make(go,true);
        s.token=++token;
      }
      s.seen=true;s.target=target;
    }
  }
  void Apply(EiemGameUi::Channel& channel,EiemGameUi::Report* report,bool sampled=true) {
    for(auto it=slots.begin();it!=slots.end();){
      auto cur=it++;
      auto& s=cur->second;
      // Between scans only check active masks, not the whole UI catalog.
      if(!sampled&&!s.mask.group.Get())continue;
      try {
        auto go=s.go.Get();
        const bool live=go&&go==cur->first&&Alive(go);
        const bool displayed=live&&s.seen&&UnityApi::ActiveInHierarchy(go);
        const auto& t=s.target;
        const bool wanted=displayed&&options.Wants(s.token,t.canvas,t.uid);
        if(wanted)s.mask.Hide(go);
        else if(s.mask.group.Get())s.mask.Restore();
        if(!displayed){
          if(!live)Retire(channel,s.token);
          if(!live||!options.layers.count(s.token))slots.erase(cur);
          continue;
        }
        if(!report)continue;
        if(t.uid){++report->uidFound;if(wanted)++report->uidMasked;}
        if(t.canvas||t.branch)
          report->layers.push_back({s.token,Path(go),t.order,t.canvas,t.uid,wanted});
      }catch(...){if(report)++report->errors;}
    }
  }
public:
  // 'now' is monotonic wall time. Paused and slow-motion UI must still be usable.
  bool Tick(EiemGameUi::Channel& channel,bool panelOpen,uint64_t now,uint64_t sceneRevision,bool stop=false) noexcept {
    const bool browse=panelOpen&&channel.inspecting.load(std::memory_order_relaxed);
    const auto serial=channel.revision.load(std::memory_order_acquire);
    const bool changed=serial!=revision||browse!=inspecting||scene!=sceneRevision;
    if(!changed&&!stop&&now<nextApply)return false;
    try {
      if(changed)options=channel.Read();
      if(stop){options={};options.hideUid=false;}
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
      Apply(channel,report.get(),scan);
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
} // namespace Entry::RuntimeGameUi
