"""Compile EFF's actual appearance shortcut path against simulated Unity views (Windows, MSVC)."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def span(header, first, end):
    text = (ROOT / "src" / header).read_text(encoding="utf8")
    start = text.index(first)
    return text[start:text.index(end, start)]


def program():
    views = span("eiem_entry_pointer.h", "bool ShortcutTextureDisplayed(", "}  // namespace RuntimePointer")
    rendered = span("eiem_entry_runtime_shapes.h", "bool RendererRendered(void* renderer)", "bool ModelRendered(void* renderer) {")
    gate = span("eiem_entry_runtime_shapes.h", "bool ShortcutModelRendered(", "// A missing native PPtr")
    return r"""
#include <algorithm>
#include <atomic>
#include <cmath>
#include <iostream>
#include <memory>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <optional>
#include <string>
#include <vector>
#include <array>
#include "eiem_pointer_interact.h"
using std::string;
using Vec3=std::array<float,3>;
struct Node{bool valid=true,enabled=true,active=true,visible=true,off=false,native=true,shadow=false,owns=true,hasBounds=true;int layer=2;float x=50.f;void* root=nullptr;};
Node* obj(void* p){return static_cast<Node*>(p);}
Node mainCam,uiCam,root,garment,face,other,story,stage;
bool camera=true;int lastFrame=0;bool ui=false;bool inStory=false;
bool Alive(void*p){return p&&obj(p)->valid;}
bool ActiveInHierarchy(void*p){return Alive(p)&&obj(p)->active;}
bool ActualEnabled(void*p){return obj(p)->enabled;}
struct Ref{static Ref Make(void*p,bool){return {p};}void* p=nullptr;void* Get()const{return p;}};
struct Spec{string package="dress";bool visible=true;};
struct ModelVisibility{Ref root;std::vector<Ref> renderers;};
struct Lazy{bool waiting=false,prevWantVisible=false,settled=false;};
struct Switch{std::string selectedPart;bool waiting=false;};
struct Bound{Ref renderer,mesh;bool authorVisible=true,authorSuppressed=false,nativeEnabled=true,modelReady=true,tracksNativeEnabled=true,animationCompanion=false,animationVisible=false;std::shared_ptr<Lazy> lazyMaterial;std::shared_ptr<Switch> materialSwitch;std::shared_ptr<ModelVisibility> modelVisibility;Spec spec;};
std::unordered_map<void*,Bound> bound;
std::unordered_map<string,std::vector<void*>> boundByPackage;
std::atomic<uint64_t> boundRevision{1};
const Spec* SpecFor(Bound& b){return &b.spec;}
bool OwnsMesh(void*r,void*,void*){return obj(r)->owns;}
void* SourceMeshFor(void*r,Bound&){return r;}
bool vis(void*r){return obj(r)->visible;}
struct Api {void* rendererVisible=nullptr;bool (*rendererVisibleIcall)(void*)=vis;void* rendererGameObject=(void*)1;void* forceRenderingOff=(void*)2;} api;
void* Call(void*,void*r){return r;}
template<class T>T Scalar(void*m,void*r){return T(m==api.forceRenderingOff?obj(r)->off:obj(r)->visible);}
namespace RendererCompositor{
 struct Record {struct {std::optional<bool> visible;}layer1;};Record rec;
 Record* FindRecord(void*){return &rec;}
 bool IsSuppressed(void*r){return !obj(r)->enabled;}
 bool ReadNativeEnabled(void*r){return obj(r)->native;}
}
namespace RuntimeControls {uint64_t revision=1;bool nativeSceneLoading=false;bool videoCgActive=false;bool& storyOwnsAnimation=inStory;}
namespace RuntimeStage{bool IsInLoadingOrTransition(){return false;}}
namespace RuntimeShapes {using ::lastFrame;}
namespace RuntimeStageGizmo {
 struct {
   void *findImages=(void*)2,*rawImageClass=(void*)3,*imageTexture=(void*)4,*graphicDepth=(void*)5;
   void *canvasRenderer=(void*)6,*canvasCull=(void*)7,*canvasAlpha=(void*)8,*worldToScreenPoint=(void*)9;
   void *getPixelWidth=(void*)10,*getPixelHeight=(void*)11,*getCullingMask=(void*)12,*getTargetTexture=(void*)13;
   void *getMainCamera=(void*)14,*getAllCameras=(void*)15;
 } api;
}
Node image,texture;
bool rt=false,showImage=false,storyReady=true;
float alpha=1;
int scans=0;
namespace RuntimeStory{void CollectLiveStoryAnimators(std::vector<void*>& out){if(storyReady)out.push_back(&story);}}
namespace UnityApi {
 using ::Alive;using ::ActiveInHierarchy;std::atomic<bool> managedAlive{true};
 void* ComponentGo(void*p){return p;}
 int ShadowMode(void*p){return obj(p)->shadow?3:0;}
 bool IsVisible(void*p){return obj(p)->visible;}
 bool GetRendererWorldBounds(void*r,std::array<float,6>& b){b={obj(r)->x,50,5,1,1,1};return obj(r)->hasBounds;}
 int layer(void* r){return obj(r)->layer;}auto goGetLayerIcall=layer;void* goGetLayer=(void*)1;
 void* behaviourIsActiveAndEnabled=(void*)16;
 Ref MakeSystemType(void*p){return {p};}
 void* Call(void*m,void*,void** =nullptr){
   auto& a=RuntimeStageGizmo::api;
   if(m==a.getMainCamera)return camera?&mainCam:nullptr;
   if(m==a.getTargetTexture)return rt?&texture:nullptr;
   if(m==a.imageTexture)return showImage?&texture:nullptr;
   if(m==a.canvasRenderer)return &image;
   if(m==a.findImages)++scans;
   return m;
 }
 std::vector<void*> ReferenceArray(void*p){if(p==RuntimeStageGizmo::api.findImages)return {&image};return {&uiCam};}
 template<class T>T Scalar(void*m,void* p){
   auto& a=RuntimeStageGizmo::api;
   if(m==a.getCullingMask)return T(4);
   if(m==a.getPixelWidth||m==a.getPixelHeight)return T(100);
   if(m==a.canvasAlpha)return T(alpha);
   if(m==a.canvasCull)return T(image.off);
   return T(obj(p)->layer);
 }
}
namespace FullResourceReload {
 bool RootContains(void*parent,void*child){return obj(child)->root==parent;}
 uint64_t ownerRevision=0;struct Model{Ref root;};std::map<void*,Model> liveUIModels;
}
namespace RuntimeStageGizmo {
 bool TryWorldToScreen(void*,const Vec3& p,Vec3& out){out=p;return true;}
}
#include "eiem_shortcut_view.h"
using namespace Entry;
namespace Entry::RuntimePointer {
bool IsBehaviourActiveAndEnabled(void*p){return Alive(p)&&obj(p)->enabled;}
""" + views + "\n}\n" + rendered + gate + r"""
int main(){
 int failed=0,total=0;
 auto reset=[](){
   RuntimeControls::videoCgActive=RuntimeControls::nativeSceneLoading=false;
   FullResourceReload::liveUIModels.clear();++FullResourceReload::ownerRevision;
   showImage=rt=false;storyReady=true;alpha=1;image=uiCam=mainCam=Node{};
   garment=face=other=story=root=stage=Node{};camera=true;ui=inStory=false;api.rendererVisibleIcall=vis;
   bound.clear();boundByPackage.clear();RendererCompositor::rec.layer1.visible.reset();
   auto model=std::make_shared<ModelVisibility>();model->root={&root};
   for(auto r:{&garment,&face,&other}){
     r->root=&root;model->renderers.push_back({r});if(r==&face)continue;
     auto& b=bound[r];b.renderer={r};b.mesh={r};b.modelVisibility=model;
     if(r==&other)b.spec.package="other";boundByPackage[b.spec.package].push_back(r);
   }
   ++boundRevision;++lastFrame;
 };
 auto hidden=[](){garment.enabled=garment.visible=false;auto& b=bound.at(&garment);b.authorSuppressed=true;b.authorVisible=false;};
 auto check=[&](const char*s,bool want){
   if(ui)FullResourceReload::liveUIModels[&root].root={&root};
   ++total;bool ok=ShortcutModelRendered("dress")==want;failed+=!ok;
   std::cout<<(ok?"PASS ":"FAIL ")<<s<<"\n";
 };
 reset();check("visible world",true);
 reset();camera=false;check("camera unavailable",false);
 reset();api.rendererVisibleIcall=nullptr;check("renderer signal unavailable",false);
 reset();garment.visible=false;check("other part cannot unlock invisible mod",false);
 reset();garment.enabled=false;check("hardware disabled",false);
 reset();garment.off=true;check("force off",false);
 reset();garment.shadow=true;check("shadow only",false);
 reset();garment.active=false;check("inactive",false);
 reset();garment.owns=false;check("renderer reused",false);
 reset();garment.x=250;check("own bounds off-screen",false);
 reset();garment.layer=5;check("camera culling mask",false);
 reset();garment.hasBounds=false;check("bounds unavailable",false);
 reset();ui=true;check("foreground UI",true);
 reset();ui=true;garment.root=face.root=other.root=&stage;check("world behind UI",false);
 reset();inStory=true;check("world behind story",false);
 reset();inStory=true;garment.root=&story;check("story actor",true);
 reset();hidden();check("hidden clothing can return",true);
 reset();hidden();face.visible=false;check("other mod cannot unlock hidden clothing",false);
 reset();hidden();face.off=true;check("force-off native witness",false);
 reset();hidden();garment.native=false;bound[&garment].nativeEnabled=false;check("game hid clothing",false);
 reset();hidden();RendererCompositor::rec.layer1.visible=false;check("surface suppression",false);
 reset();hidden();bound[&garment].animationCompanion=true;bound[&garment].authorVisible=true;check("companion can start",true);
 reset();hidden();bound[&garment].lazyMaterial=std::make_shared<Lazy>();bound[&garment].lazyMaterial->waiting=true;check("loading is not self-hide",false);
 reset();hidden();face.x=-300;check("native witness outside screen",false);
 reset();check("cache visible",true);garment.visible=false;++boundRevision;check("same-frame retirement",false);
 reset();RuntimeControls::videoCgActive=true;check("video CG",false);
 reset();RuntimeControls::nativeSceneLoading=true;check("scene loading",false);
 reset();inStory=true;storyReady=false;check("timeline not ready",false);
 reset();inStory=true;story.active=false;garment.root=&story;check("inactive actor",false);
 reset();rt=true;check("offscreen world camera",false);
 reset();ui=true;uiCam.enabled=false;check("inactive UI camera",false);
 reset();ui=true;rt=true;check("unpresented render texture",false);
 reset();ui=true;rt=true;showImage=true;check("displayed UI texture",true);
 reset();ui=true;rt=true;showImage=true;image.off=true;check("culled UI texture",false);
 reset();ui=true;rt=true;showImage=true;alpha=0;check("transparent UI texture",false);
 reset();ui=true;rt=true;showImage=true;image.enabled=false;check("inactive RawImage",false);
 reset();inStory=true;rt=true;showImage=true;garment.root=&story;check("displayed timeline texture",true);
 reset();ui=true;rt=true;showImage=true;garment.layer=6;check("RT rejects wrong layer",false);
 reset();ui=true;rt=true;showImage=true;garment.root=&stage;check("RT rejects world behind UI",false);
 reset();bound[&garment].modelReady=false;check("not ready",false);
 reset();bound[&garment].spec.package="other";check("retired package index",false);
 reset();bound[&garment].renderer={&other};check("stale weak handle",false);
 reset();hidden();face.root=&stage;check("unrelated native host",false);
 reset();hidden();garment.root=&stage;check("detached garment",false);
 reset();hidden();auto& sw=bound.at(&garment).materialSwitch;sw=std::make_shared<Switch>();
 check("material switch off can return",true);
 sw->waiting=true;++lastFrame;check("material switch while waiting",false);
 sw->waiting=false;sw->selectedPart="another";++lastFrame;check("material switch has no drawn selection",false);
 reset();hidden();auto& lazy=bound.at(&garment).lazyMaterial;lazy=std::make_shared<Lazy>();
 lazy->settled=true;check("settled lazy hide can return",true);
 lazy->prevWantVisible=true;++lastFrame;check("lazy missing requested mesh",false);
 reset();ui=true;rt=true;showImage=true;const int before=scans;check("RT refresh",true);
 ++lastFrame;image.off=true;check("cached image rechecked on hold",false);
 ++lastFrame;image.off=false;check("cached image restored on hold",true);
 ++total;const bool reused=scans==before+1;failed+=!reused;
 std::cout<<(reused?"PASS ":"FAIL ")<<"no repeated image search on hold\n";
 std::cout<<"checks="<<total<<" failed="<<failed<<"\n";
 return failed?1:0;
}
"""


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
