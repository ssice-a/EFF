"""Exercise the real EFF Game UI service with in-memory Unity doubles (MSVC)."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def program():
    return r'''
#include <iostream>
#include <cstdarg>
#include <cstdio>
#include <atomic>
#include <stdexcept>
#include <utility>
#include <map>
#include <vector>
#include <set>
#include <string>
#include <deque>
#include <memory>
#include <cstdint>
using std::string;
namespace Entry {
struct Obj {
 string name,text;
 bool live=true,active=true,root=false,refuse=false;
 int order=0;
 float alpha=1;
 Obj *parent=nullptr,*group=nullptr;
 std::vector<void*> children,labels;
};
std::deque<Obj> pool;
std::map<string,int> names;
std::map<void*,int> generation;
std::vector<void*> canvases;
int scans=0,reads=0,adds=0,destroys=0;
bool fail=false,ignoreNextZero=false;
Obj* obj(void* p){return (Obj*)p;}
Obj* make(string name,Obj* parent=nullptr){
 pool.emplace_back();auto& n=pool.back();
 n.name=name;n.parent=parent;
 if(parent)parent->children.push_back(&n);
 return &n;
}
void* key(const char* n){return &names[n];}
void* FindClass(const char*,const char* name,void**,size_t){return key(name);}
void* Exact(void*,const char* name,std::initializer_list<const char*>,const char*,bool){return key(name);}
string String(void* p){return p?*static_cast<string*>(p):"";}
void Require(bool v,const char* msg){if(!v)throw std::runtime_error(msg);}
namespace UnityApi {
std::atomic_bool managedAlive{true};
bool mainThread=true;
bool initializedThread=true;
bool Main(){return mainThread;}
bool OnMainThreadFast(){return initializedThread&&mainThread;}
struct Ref {
 void* p=nullptr;int gen=0;bool weak=false;
 static inline bool weakHandle=true;
 void* Get()const{return p&&(!weak||generation[p]==gen)?p:nullptr;}
 static Ref Make(void* p,bool weak){return {p,generation[p],weak};}
};
void *objectClass=key("Object"),*gameObjectClass=key("GameObject"),*objectDestroy=key("Destroy");
void *goGetComponent=key("GetComponent"),*goGetComponentsInChildren=key("Components");
void *goTransform=key("Transform"),*trGetParent=key("Parent"),*objectName=key("Name");
void *componentGo=key("Go"),*trChildCount=key("Count"),*trGetChild=key("Child");
void* (*trGetParentIcall)(void*)=nullptr;
void* (*goTransformIcall)(void*)=nullptr;
Ref MakeSystemType(void* p){return Ref::Make(p,false);}
bool Alive(void* p){return p&&obj(p)->live;}
void* ComponentGo(void* p){return Alive(p)?p:nullptr;}
bool ActiveInHierarchy(void* p){
 for(auto n=obj(p);n;n=n->parent)if(!n->live||!n->active)return false;
 return p!=nullptr;
}
string Name(void* p){return obj(p)->name;}
std::vector<void*> ReferenceArray(void* p){return *static_cast<std::vector<void*>*>(p);}
bool deferDestroy=false;
std::vector<Obj*> destroyQueue;
void DestroyObject(void* p){++destroys;if(deferDestroy)destroyQueue.push_back(obj(p));else obj(p)->live=false;}
std::vector<void*> empty;
void* Call(void* fn,void* self=nullptr,void** args=nullptr){
 auto o=obj(self);
 if(fn==key("FindObjectsByType")||fn==key("FindObjectsOfType")){
  ++scans;if(fail)throw std::runtime_error("simulated unavailable list");return &canvases;
 }
 if(fn==goTransform)return self;
 if(fn==trGetParent)return o->parent;
 if(fn==trGetChild)return o->children.at(*static_cast<int*>(args[0]));
 if(fn==goGetComponentsInChildren)return args[0]==key("Text")?&o->labels:&empty;
 if(fn==goGetComponent){
  if(args[0]==key("CanvasGroup"))return o->group;
  return args[0]==key("TMP_Text")&&!o->text.empty()?self:nullptr;
 }
 if(fn==key("AddComponent")){
  if(o->refuse)return nullptr;
  ++adds;return o->group=make("mask");
 }
 if(fn==key("set_alpha")){
  if(*static_cast<float*>(args[0])==0&&std::exchange(ignoreNextZero,false))return nullptr;
  o->alpha=*static_cast<float*>(args[0]);return nullptr;}
 if(fn==key("get_text")){++reads;return &o->text;}
 throw std::runtime_error("unexpected call");
}
template<class T>T Scalar(void* fn,void* p){
 auto o=obj(p);
 if(fn==trChildCount)return T(o->children.size());
 if(fn==key("get_isRootCanvas"))return T(o->root);
 if(fn==key("get_sortingOrder"))return T(o->order);
 if(fn==key("get_alpha"))return T(o->alpha);
 throw std::runtime_error("unexpected scalar");
}
}
}
#include "eiem_game_ui.h"
namespace Entry {
namespace RuntimeControls { struct {EiemGameUi::Channel gameUi;std::atomic_bool stopping{false};} panel; }
std::vector<string> trace;
void Log(const char* fmt,...){
 char line[512];va_list args;va_start(args,fmt);vsnprintf(line,sizeof(line),fmt,args);va_end(args);
 if(string(line).find("[GAME-UI-UID]")==0)trace.emplace_back(line);
}
bool recorded(const string& event){
 for(const auto& line:trace)if(line.find(event)!=string::npos)return true;
 return false;
}
using Event=void(*)(void*,void*);
using Draw=void(*)(void*);
int panelCalls=0,dirtyCalls=0,drawCalls=0;
Obj* expectedMasked=nullptr;
bool drawMasked=false;
extern Draw renderEvent;
bool nestedDraw=false,preMasked=false;
int enabledCalls=0,preCalls=0;
void onPanel(void*,void*){++panelCalls;if(nestedDraw)renderEvent(nullptr);}
void onEnabled(void*,void*){++enabledCalls;if(nestedDraw)renderEvent(nullptr);}
void onPre(void*){
 ++preCalls;
 preMasked=expectedMasked&&expectedMasked->group&&expectedMasked->group->live&&expectedMasked->group->alpha==0;
}
Event uiEnable=onEnabled,tmpEnable=onEnabled;
Draw preEvent=onPre;
void onDirty(void*,void*){++dirtyCalls;}
extern Event dirtyEvent;
Obj* duringDraw=nullptr;
void onDraw(void*){
 ++drawCalls;
 if(duringDraw){
  auto late=std::exchange(duringDraw,nullptr);
  late->text="UID: 100000004";dirtyEvent(late,nullptr);
  expectedMasked->group->alpha=.72f;
 }drawMasked=expectedMasked&&expectedMasked->group&&expectedMasked->group->live&&expectedMasked->group->alpha==0;}
Event panelEvent=onPanel,dirtyEvent=onDirty;
Draw renderEvent=onDraw;
bool Install(void* cls,const char* name,std::initializer_list<const char*> args,const char* result,bool stat,void* target,void** original){
 if(!args.size()&&string(result)=="System.Void"){
  if(!stat&&cls==key("UIText")&&string(name)=="OnEnable"){*original=(void*)onEnabled;uiEnable=Event(target);return true;}
  if(!stat&&cls==key("TextMeshProUGUI")&&string(name)=="OnEnable"){*original=(void*)onEnabled;tmpEnable=Event(target);return true;}
  if(stat&&cls==key("Canvas")&&string(name)=="SendPreWillRenderCanvases"){*original=(void*)onPre;preEvent=Draw(target);return true;}
  if(!stat&&cls==key("LuaPanel")&&string(name)=="OnEnable"){*original=(void*)onPanel;panelEvent=Event(target);return true;}
  if(!stat&&cls==key("TextMeshProUGUI")&&string(name)=="SetVerticesDirty"){*original=(void*)onDirty;dirtyEvent=Event(target);return true;}
  if(stat&&cls==key("Canvas")&&string(name)=="SendWillRenderCanvases"){*original=(void*)onDraw;renderEvent=Draw(target);return true;}
 }
 throw std::runtime_error("unexpected event ABI");
}
}
#include "eiem_entry_game_ui.h"
using namespace Entry;
using namespace Entry::RuntimeGameUi;
using namespace EiemGameUi;
bool hidden(Obj* n){return UnityApi::Alive(n->group)&&n->group->alpha==0;}
int main(){
 int failures=0;
 auto check=[&](bool value,const char* name){
   if(!value)++failures;
   std::cout<<(value?"PASS ":"FAIL ")<<name<<"\n";
 };
 check(UidNode("UID")&&UidNode("Text_Player_UID")&&UidNode("UIDGroup(Clone)"),"exact UID widgets");
 check(!UidNode("Guide")&&!UidNode("UIDialog")&&!UidNode("UserIDInput"),"do not match unrelated controls");
 check(Classify(" UID : 123456789 ")==Label::Uid&&Classify("<b>UID</b>\xef\xbc\x9a" "1000023")==Label::Uid,"formatted UID");
 check(Classify("Your UID:12345678")==Label::Other&&Classify("UID:123")==Label::Other,"no chat sentence or short number");
 check(DisplayName("Page1234567/##")=="Page***/__","redacted captions");
 auto hud=make("HUD");hud->root=true;hud->order=3;
 auto bar=make("Stats",hud);bar->group=make("native");bar->group->alpha=.55f;
 auto coin=make("Coins",hud);coin->text="1234567890";
 auto badge=make("Text",hud);badge->text="UID: 100002003";
 auto other=make("Menu",hud);other->order=9;
 auto field=make("UIDialog",hud);field->text="Update";
 canvases={other,hud};
 hud->labels={coin,badge,field};
 Channel ch;
 Service s;
 uint64_t now=1,scene=1;
 auto tick=[&](uint64_t dt=1){now+=dt;return s.Tick(ch,true,now,scene);};
 auto token=[&](const string& path){
   for(const auto& r:ch.View()->layers)if(r.path==path)return r.key;
   return uint64_t(0);
 };
 Install(nullptr,0);
 check(api.ready,"optional API binding");
 check(!tick()&&hidden(badge)&&!hidden(coin)&&!hidden(field)&&!hidden(hud),"default UID only before opening panel");
 check(!ch.View()&&scans==1&&badge->text=="UID: 100002003","no published text or mutation");
 for(int i=0;i<50;++i)tick(10);
 check(scans==1&&adds==1,"no graph scan per frame or repeated component creation");
 ch.inspecting=true;
 check(tick()&&ch.View()->ready&&ch.View()->uidMasked==1,"open panel requests fresh report");
 check(token("HUD / Stats")&&token("HUD / Menu")&&ch.View()->layers.front().order==9,"canvas hierarchy and sorting");
 trace.clear();
 badge->group->alpha=.8f;ignoreNextZero=true;
 check(tick(900)&&ch.View()->uidMasked==0&&ch.View()->errors==1&&recorded("event=unmasked"),
       "ignored alpha write reported, not counted as a hidden UID");
 tick(90);check(hidden(badge)&&recorded("event=reapply"),"failed alpha write retried on next pass");
 auto prefs=ch.Read();
 prefs.layers.insert(token("HUD / Stats"));ch.Write(prefs);tick();
 check(hidden(bar)&&hidden(badge)&&!hidden(other),"select a single layer");
 bar->group->alpha=.67f;tick(90);
 check(hidden(bar),"resuppress changed native alpha");
 prefs.hideAll=true;ch.Write(prefs);tick();
 check(hidden(hud)&&hidden(other)&&hidden(bar),"all includes nested canvases");
 auto transient=make("Popup");transient->root=true;canvases.push_back(transient);
 tick(950);check(hidden(transient),"newly opened popup follows all");
 prefs.hideAll=false;ch.Write(prefs);tick();
 check(!hidden(hud)&&hidden(bar)&&!hidden(other)&&!hidden(transient),"remove global mask, preserve choices");
 prefs.RestoreLayers();ch.Write(prefs);tick();
 check(bar->group->alpha==.67f&&bar->group->live&&hidden(badge),"restore latest native fade, preserve UID");
 prefs.hideUid=false;ch.Write(prefs);tick();
 check(!hidden(badge)&&!badge->group->live,"release owned mask when UID disabled");
 auto label=make("Caption",other);label->text="UID";
 auto num=make("Value",other);num->text="100003004";
 auto wm=make("UIDPanel",hud);auto child=make("Text",wm);
 hud->labels.insert(hud->labels.end(),{label,num,child});
 prefs.hideUid=true;ch.Write(prefs);tick();
 check(hidden(num)&&!hidden(coin)&&hidden(wm)&&!hidden(other),"split label sibling and named container");
 badge->text="Daily mission";++scene;tick();
 check(!hidden(badge)&&hidden(num),"recycled text no longer UID, rescan on transition");
 prefs.layers.insert(token("HUD / Stats"));ch.Write(prefs);tick();
 check(hidden(bar),"reselect");
 bar->active=false;tick(100);
 check(!hidden(bar),"inactive pooled group is restored");
 bar->active=true;ch.Refresh();tick();check(hidden(bar),"same instance reactivated");
 ++generation[bar];ch.Refresh();tick();
 check(!hidden(bar)&&!prefs.layers.count(token("HUD / Stats")),"same pointer new lifetime not selected");
 check(ch.Read().layers.empty(),"retired selection removed from inspector");
 prefs.RestoreLayers();prefs.layers.insert(token("HUD / Stats"));ch.Write(prefs);tick();
 bar->group->alpha=.74f;prefs.RestoreLayers();ch.Write(prefs);tick();
 check(bar->group->alpha==.74f,"do not overwrite a later native write");
 bar->group->alpha=0;prefs.layers.insert(token("HUD / Stats"));ch.Write(prefs);tick();
 prefs.RestoreLayers();ch.Write(prefs);tick();
 check(bar->group->live&&bar->group->alpha==0,"native hidden remains hidden");
 auto bad=make("Denied");bad->root=true;bad->refuse=true;canvases.push_back(bad);
 prefs.hideAll=true;ch.Write(prefs);tick();
 check(ch.View()->errors==1&&hidden(hud)&&!hidden(bad),"unavailable branch isolated and reported");
 const auto calls=reads;
 now+=10;
 s.Tick(ch,false,now,scene);
 check(scans>0&&reads==calls&&hidden(hud),"closed panel all mode skips label scans");
 auto later=make("NewCanvas");later->root=true;canvases.push_back(later);
 now+=400;s.Tick(ch,false,now,scene);
 check(hidden(later)&&reads==calls,"closed inspector follows new canvases");
 prefs.hideAll=false;ch.Write(prefs);tick();
 check(!hidden(later)&&hidden(num)&&hidden(wm),"UID reacquired when leaving hide-all");
 auto ambiguous=make("Score",other);ambiguous->text="88888888";hud->labels.push_back(ambiguous);
 ch.Refresh();tick();
 check(!hidden(num)&&!hidden(ambiguous),"multiple unrelated numbers are not a UID");
 hud->labels.pop_back();ch.Refresh();tick();
 check(hidden(num)&&!hidden(coin),"UID split pair reacquired");
 prefs.hideAll=true;ch.Write(prefs);tick();
 fail=true;prefs.RestoreLayers();prefs.hideUid=false;ch.Write(prefs);tick();
 check(!hidden(hud)&&!hidden(num)&&!hidden(wm),"failed discovery cannot strand masks");
 fail=false;api.findUnsorted=nullptr;prefs.hideUid=true;ch.Write(prefs);tick();
 check(hidden(num),"legacy search API");
 s.Tick(ch,false,++now,scene,true);
 check(!hidden(num)&&!hidden(wm),"shutdown restoration");
 Channel startup;Service fresh;
 auto uidBadge=make("UID_Watermark",hud);
 auto namedPanel=make("Player_UID",hud);
 auto wrap=make("Content",namedPanel);
 auto nested=make("Number",wrap);nested->text="123456789";
 hud->labels.push_back(nested);
 fresh.Tick(startup,false,1,1);
 check(hidden(uidBadge)&&hidden(namedPanel),"named non-text UID groups hidden without opening Ins");
 startup.inspecting=true;fresh.Tick(startup,true,2,1);
 startup.inspecting=false;fresh.Tick(startup,false,3,1);
 check(hidden(uidBadge)&&hidden(namedPanel),"closing the layer browser keeps UID hidden");
 auto offUid=startup.Read();offUid.hideUid=false;startup.Write(offUid);
 fresh.Tick(startup,false,4,1);
 check(!hidden(uidBadge)&&!hidden(namedPanel),"named widget alpha restored");
 // #39: the HUD already contains a UID. No scene, Ins, or settings change.
 Channel& menu=RuntimeControls::panel.gameUi;
 auto early=make("PlayerUidTxt",hud);hud->labels.push_back(early);
 expectedMasked=early;
 UnityApi::initializedThread=false;
 preEvent(nullptr);
 check(preMasked&&hidden(early),"UID first pre-canvas before main-thread cache and first tick");
 UnityApi::initializedThread=true;
 service.Tick(menu,false,10,1);
 const int oldScans=scans;
 auto card=make("Card",hud);
 auto tag=make("PlayerUidTxt",card);
 auto button=make("PlayerUidTxtBtn",card);
 tag->group=make("native fade");tag->group->alpha=.9f;
 card->labels={tag,button};
 hud->labels.insert(hud->labels.end(),{tag,button});
 panelEvent(card,nullptr);
 service.Tick(menu,false,11,1);
 expectedMasked=tag;
 renderEvent(nullptr);
 check(recorded("stage=will-after event=confirmed"),"initial mask checked again after canvas listeners");
 check(hidden(tag)&&drawMasked&&!hidden(button)&&!hidden(card),"39 first draw of new card hides only PlayerUidTxt");
 check(hidden(uidBadge)&&scans==oldScans,"39 incremental discovery preserves HUD without global search");
 tag->group->alpha=.72f;
 renderEvent(nullptr);
 check(hidden(tag)&&drawMasked,"39 repeated Canvas pass catches native fade without another tick");
 card->active=false;service.Tick(menu,false,120,1);
 check(tag->group->alpha==.72f,"39 pool release restores latest alpha");
 card->active=true;dirtyEvent(tag,nullptr);renderEvent(nullptr);
 check(hidden(tag)&&drawMasked,"39 pooled label reopens after LateUpdate");
 auto dynamic=make("Value",card);dynamic->text="UID: 100000001";
 card->labels.push_back(dynamic);hud->labels.push_back(dynamic);
 int oldReads=reads;
 for(int i=0;i<100;i++)dirtyEvent(dynamic,nullptr);
 expectedMasked=dynamic;
 renderEvent(nullptr);
 check(drawMasked&&hidden(dynamic)&&reads-oldReads==1,"39 late TMP assignment, repeated dirties coalesced");
 dynamic->text="Daily mission";dirtyEvent(dynamic,nullptr);renderEvent(nullptr);
 check(!hidden(dynamic)&&hidden(tag),"39 reuse as ordinary text restores only that label");
 auto pair=make("Pair",card);
 auto prefix=make("Caption",pair);prefix->text="UID";
 auto value=make("Value",pair);value->text="100000002";
 pair->labels={prefix,value};
 dirtyEvent(value,nullptr);renderEvent(nullptr);
 check(hidden(value)&&!hidden(prefix),"39 late split UID checks unchanged direct sibling");
 auto score=make("Score",pair);score->text="100000005";pair->labels.push_back(score);
 dirtyEvent(score,nullptr);renderEvent(nullptr);
 check(!hidden(value)&&!hidden(score)&&!hidden(coin),"39 ambiguity restores number, no unrelated numeric masks");
 auto gone=make("UID",card);dirtyEvent(gone,nullptr);gone->live=false;
 auto inactive=make("UID",card);inactive->active=false;dirtyEvent(inactive,nullptr);
 renderEvent(nullptr);
 check(!gone->group&&!inactive->group&&hidden(tag),"39 destroyed and inactive labels ignored");
 auto notMain=make("PlayerUidTxt",card);
 UnityApi::mainThread=false;dirtyEvent(notMain,nullptr);renderEvent(nullptr);
 UnityApi::mainThread=true;renderEvent(nullptr);
 check(!hidden(notMain),"39 off-thread events do not touch Unity objects");
 dynamic->text="UID: 100000003";dirtyEvent(dynamic,nullptr);
 service.Tick(menu,false,121,1);
 expectedMasked=tag;
 check(hidden(dynamic)&&scans==oldScans,"39 main tick fallback without Canvas notification");
 check(panelCalls==1&&dirtyCalls==108&&drawCalls==10,"39 forwarding exactly once including off-thread calls");
 // Missing dirty notifications are normal for a pooled, unchanged number.
 tag->active=false;renderEvent(nullptr);
 check(!hidden(tag),"inactive named label releases the mask");
 tag->active=true;expectedMasked=tag;drawMasked=false;
 renderEvent(nullptr);
 check(drawMasked&&hidden(tag),"silent reactivation hides UID on the first draw without dirty");
 tag->active=false;renderEvent(nullptr);
 tag->name="PlayerUidTxtBtn";tag->active=true;renderEvent(nullptr);
 check(!hidden(tag),"pooled UID renamed to button is not masked");
 tag->name="PlayerUidTxt";uiEnable(tag,nullptr);renderEvent(nullptr);
 tag->active=false;renderEvent(nullptr);
 tag->name="Value";tag->text="UID: 100000007";tag->active=true;
 uiEnable(tag,nullptr);renderEvent(nullptr);
 check(hidden(tag)&&drawMasked,"reactivation reclassified as dynamic UID wins over stale name");
 tag->name="PlayerUidTxt";tag->text="";uiEnable(tag,nullptr);renderEvent(nullptr);
 auto delayed=make("Value",card);delayed->text="UID: 100000008";delayed->active=false;
 card->labels.push_back(delayed);hud->labels.push_back(delayed);
 panelEvent(card,nullptr);renderEvent(nullptr);
 delayed->active=true;expectedMasked=delayed;
 nestedDraw=true;drawMasked=false;uiEnable(delayed,nullptr);nestedDraw=false;
 check(drawMasked&&hidden(delayed),"late UIText OnEnable covers nested Canvas before dirty");
 auto tmp=make("Value",card);tmp->text="UID: 100000009";
 card->labels.push_back(tmp);hud->labels.push_back(tmp);
 expectedMasked=tmp;tmpEnable(tmp,nullptr);preEvent(nullptr);
 check(preMasked&&hidden(tmp),"TMP OnEnable hides at pre-canvas without panel or dirty");
 auto latePanel=make("Popup",hud);auto panelUid=make("PlayerUidTxt",latePanel);
 latePanel->labels={panelUid};hud->labels.push_back(panelUid);
 expectedMasked=panelUid;drawMasked=false;nestedDraw=true;panelEvent(latePanel,nullptr);nestedDraw=false;
 check(drawMasked&&hidden(panelUid),"panel OnEnable nested render cannot beat discovery");
 check(enabledCalls==5&&preCalls==2&&scans==oldScans,"optional callbacks forwarded once, no global rescan");
 expectedMasked=dynamic;renderEvent(nullptr);
 trace.clear();
 int beforeFrames=reads;
 for(int frame=0;frame<120;++frame)renderEvent(nullptr);
 check(trace.empty()&&scans==oldScans&&reads==beforeFrames,"39 no idle canvas or text scans on repeated submissions");
 dynamic->text="unassigned";dirtyEvent(dynamic,nullptr);renderEvent(nullptr);
 // A panel listener may populate a label from inside willRenderCanvases.
 trace.clear();expectedMasked=tag;duringDraw=dynamic;renderEvent(nullptr);
 check(!drawMasked&&hidden(tag)&&recorded("stage=will-after event=reapply")
       &&recorded("stage=will-after event=acquire"),"late UID and alpha overwrite distinguished after listener");
 check(!recorded("100000004")&&!recorded("PlayerUidTxt"),"no UID contents or widget names in trace");
 check(hidden(dynamic)&&hidden(tag),"39 dirty and native fade inside canvas callbacks are corrected on return");
 dynamic->text="Ordinary";dirtyEvent(dynamic,nullptr);renderEvent(nullptr);
 score->text="ordinary";dirtyEvent(score,nullptr);renderEvent(nullptr);
 check(hidden(value),"39 split UID reacquired when the other number disappears");
 prefix->text="Rank";dirtyEvent(prefix,nullptr);renderEvent(nullptr);
 check(!hidden(value),"39 changed standalone caption releases unchanged number");
 // Destroy is deferred by Unity. A pooled instance can reactivate before it completes.
 using UnityApi::deferDestroy;
 using UnityApi::destroyQueue;
 deferDestroy=true;dynamic->text="UID: 100000003";dirtyEvent(dynamic,nullptr);renderEvent(nullptr);
 dynamic->active=false;renderEvent(nullptr);
 dynamic->active=true;dirtyEvent(dynamic,nullptr);renderEvent(nullptr);
 bool samePass=hidden(dynamic);
 for(auto group:destroyQueue)group->live=false;
 destroyQueue.clear();deferDestroy=false;renderEvent(nullptr);
 check(samePass&&hidden(dynamic),"39 pooled reenable tolerates delayed group destruction");
 auto allMode=menu.Read();allMode.hideAll=true;menu.Write(allMode);service.Tick(menu,false,122,1);
 auto idleReads=reads;
 for(int i=0;i<100;i++)dirtyEvent(dynamic,nullptr);
 panelEvent(card,nullptr);renderEvent(nullptr);
 check(hidden(hud)&&reads==idleReads,"39 closed hide-all skips text events");
 allMode.hideAll=false;menu.Write(allMode);service.Tick(menu,false,123,1);
 auto noUid=menu.Read();noUid.hideUid=false;menu.Write(noUid);
 dirtyEvent(tag,nullptr);service.Tick(menu,false,124,1);
 auto offReads=reads;
 dirtyEvent(dynamic,nullptr);panelEvent(card,nullptr);renderEvent(nullptr);
 check(!hidden(tag)&&tag->group->alpha==.72f&&!hidden(dynamic)&&reads==offReads,"39 disabled clears pending work and restores the native fade");
 menu.Write({});service.Tick(menu,false,125,1);
 menu.inspecting=true;service.Tick(menu,true,126,1);
 auto selected=menu.Read();
 for(const auto& row:menu.View()->layers)if(row.path=="HUD / Stats")selected.layers.insert(row.key);
 menu.Write(selected);service.Tick(menu,true,127,1);
 panelEvent(card,nullptr);dirtyEvent(tag,nullptr);renderEvent(nullptr);
 check(!selected.layers.empty()&&hidden(bar)&&hidden(tag)&&menu.Read().layers==selected.layers,"39 partial update preserves selected layer and token");
 selected.RestoreLayers();menu.Write(selected);service.Tick(menu,true,128,1);
 dirtyEvent(tag,nullptr);service.Tick(menu,false,129,1,true);
 renderEvent(nullptr);
 check(!hidden(tag)&&!hidden(dynamic)&&!hidden(uidBadge),"39 no late masks after shutdown");
 Channel quiet;Service idle;
 auto off=quiet.Read();off.hideUid=false;quiet.Write(off);
 const auto before=scans;
 idle.BeforeCanvas(quiet);
 check(scans==before,"first pre-canvas respects UID disabled before startup");
 idle.Tick(quiet,false,1,1);idle.Tick(quiet,false,8000,1);
 check(scans==before,"no scans if feature off and inspector closed");
 api.ready=false;quiet.inspecting=true;
 idle.Tick(quiet,true,9000,1);
 check(!quiet.View()->ready&&scans==before,"missing API reported without writes");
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
