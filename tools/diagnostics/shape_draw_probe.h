#pragma once
#include "../../deps/renderdoc/renderdoc_app.h"
#include <utility>

namespace ShapeDrawProbe {
using RuntimeShapes::Alive;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
namespace Models=FullResourceReload;

struct Target {
 Ref renderer,mesh;
 std::string part;
 int channel=-1;
 int channelCount=0;
};

Target FindTarget(const std::string& route,const std::string& package,
                  const std::string& part,const std::string& channel) {
 std::set<std::string> installedIds;
 if(const auto& graph=RuntimeControls::controlGraph) {
  for(const auto& candidate:*graph)
   if(candidate.id==package||EiemDirectory::DeclaredId(candidate)==package)installedIds.insert(candidate.id);
 }
 Require(!installedIds.empty(),"shape draw Mod ID is not in the live control graph");
 Target target;
 for(const auto& [renderer,binding]:RuntimeShapes::bound) {
  const auto spec=RuntimeControls::specs.find(binding.marker);
  if(spec==RuntimeControls::specs.end()||!installedIds.count(spec->second.package)||spec->second.part!=part||
     !spec->second.controls.count(channel)||!binding.shapeCompatible||!binding.modelReady)continue;
  const auto index=binding.indices.find(channel);
  auto mesh=binding.mesh.Get();
  if(index==binding.indices.end()||binding.renderer.Get()!=renderer||!Alive(mesh)||
     RuntimeShapes::RendererKind(renderer)!=137||RuntimeShapes::SourceMesh(renderer)!=mesh||
     !RuntimeShapes::ActualEnabled(renderer)||!RuntimeShapes::RendererRendered(renderer)||
     RuntimeGameBones::OwnsShape(renderer,index->second))continue;
  const auto owner=RuntimeShapes::Call(RuntimeShapes::api.rendererGameObject,renderer);
  if(!Alive(owner))continue;
  const auto inRoot=[&](const auto& entry){return Models::RootContains(entry.second.root.Get(),owner);};
  const bool preview=std::any_of(Models::liveUIModels.begin(),Models::liveUIModels.end(),inRoot);
  if(route=="ui"? !preview : preview||!std::any_of(Models::liveParts.begin(),Models::liveParts.end(),inRoot))continue;
  Require(!target.renderer.Get(),"shape draw found multiple visible instances of the same Part");
  const int count=Scalar<int>(RuntimeShapes::api.shapeCount,mesh);
  Require(index->second>=0&&index->second<count,"shape draw channel index is out of range");
  target={binding.renderer,binding.mesh,part,index->second,count};
 }
 return target;
}

RENDERDOC_API_1_6_0* CaptureApi() {
 auto module=GetModuleHandleW(L"gfxtrace.dll");
 auto get=module?reinterpret_cast<pRENDERDOC_GetAPI>(GetProcAddress(module,"RENDERDOC_GetAPI")):nullptr;
 RENDERDOC_API_1_6_0* capture=nullptr;
 Require(get&&get(eRENDERDOC_API_Version_1_6_0,reinterpret_cast<void**>(&capture))==1&&capture&&
         capture->IsFrameCapturing&&capture->GetNumCaptures&&capture->GetCapture&&
         capture->TriggerMultiFrameCapture&&capture->SetCaptureFilePathTemplate&&
         capture->GetCaptureFilePathTemplate,"shape draw GfxTrace API unavailable");
 Require(!capture->IsFrameCapturing(),"another GPU capture is active");
 return capture;
}

float ReadWeight(void* renderer,int index) {
 void* args[]={&index};
 return Scalar<float>(RuntimeShapes::api.getWeight,renderer,args);
}

struct Stage {
 const char* name;
 float weight;
 unsigned captures;
};
constexpr Stage stages[]={{"zero",0.f,1},{"active",100.f,2},{"restored",0.f,1}};

struct Run {
 Target target;
 std::filesystem::path output;
 RENDERDOC_API_1_6_0* capture=nullptr;
 std::string previousTemplate;
 std::vector<float> otherWeights;
 ULONGLONG deadline=0;
 unsigned stage=0,firstCapture=0;
 int readyFrame=-1,rendererId=0,meshId=0;
 bool requested=false,overrideUsed=false;

 Run(Target selected,const std::filesystem::path& directory):target(std::move(selected)) {
  capture=CaptureApi();
  if(const auto* path=capture->GetCaptureFilePathTemplate())previousTemplate=path;
  auto renderer=target.renderer.Get();
  rendererId=Models::Id(renderer);
  meshId=Models::Id(target.mesh.Get());
  for(int i=0;i<target.channelCount;++i)
   otherWeights.push_back(i==target.channel?0.f:ReadWeight(renderer,i));
  output=directory/(std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
  std::filesystem::create_directories(output);
  deadline=GetTickCount64()+25000;
  Log("[SHAPE-DRAW-PROBE] begin part=%s renderer=%d mesh=%d channelIndex=%d originalWeight=%.6g output=%s",
      target.part.c_str(),rendererId,meshId,target.channel,ReadWeight(renderer,target.channel),
      output.u8string().c_str());
 }
 ~Run(){capture->SetCaptureFilePathTemplate(previousTemplate.c_str());}

 void RecordCaptures(const Stage& current) const {
  const auto prefix=std::string(current.name)+"_frame";
  for(unsigned i=0;i<current.captures;++i) {
   uint32_t length=0;
   uint64_t timestamp=0;
   Require(capture->GetCapture(firstCapture+i,nullptr,&length,&timestamp)==1&&length&&length<32768,
           "shape draw capture metadata unavailable");
   std::vector<char> path(size_t(length)+1,0);
   ++length;
   Require(capture->GetCapture(firstCapture+i,path.data(),&length,&timestamp)==1&&length<=path.size(),
           "shape draw capture path unavailable");
   const auto capturePath=std::filesystem::u8path(path.data());
   Require(capturePath.filename().u8string().rfind(prefix,0)==0&&
           std::filesystem::is_regular_file(capturePath)&&
           std::filesystem::equivalent(capturePath.parent_path(),output),
           "shape draw output did not match this stage");
   Log("[SHAPE-DRAW-PROBE] saved stage=%s index=%u file=%s",current.name,firstCapture+i,path.data());
  }
 }

 bool Poll(int frame) {
  Require(GetTickCount64()<deadline,"shape draw timed out waiting for frame captures");
  auto renderer=target.renderer.Get();
  auto mesh=target.mesh.Get();
  Require(Alive(renderer)&&Alive(mesh)&&RuntimeShapes::SourceMesh(renderer)==mesh&&
          RuntimeShapes::ActualEnabled(renderer)&&RuntimeShapes::RendererRendered(renderer),
          "shape draw target stopped drawing the same Mesh");
  Require(std::exchange(overrideUsed,false),"normal shape write path stopped visiting the target channel");
  const auto& current=stages[stage];
  const float weight=ReadWeight(renderer,target.channel);
  Require(std::abs(weight-current.weight)<0.0001f,"shape draw weight readback differs");
  for(int i=0;i<target.channelCount;++i)if(i!=target.channel)
   Require(std::abs(ReadWeight(renderer,i)-otherWeights[i])<0.0001f,"another shape channel changed during the capture");

  if(readyFrame<0)readyFrame=frame;
  if(!requested&&frame-readyFrame>=2) {
   Require(!capture->IsFrameCapturing(),"another GPU capture started during shape draw");
   const auto prefix=(output/current.name).u8string();
   capture->SetCaptureFilePathTemplate(prefix.c_str());
   firstCapture=capture->GetNumCaptures();
   capture->TriggerMultiFrameCapture(current.captures);
   requested=true;
   Log("[SHAPE-DRAW-PROBE] request stage=%s unityFrame=%d renderer=%d mesh=%d weight=%.6g frames=%u",
       current.name,frame,rendererId,meshId,weight,current.captures);
  }
  if(!requested||capture->IsFrameCapturing()||capture->GetNumCaptures()-firstCapture<current.captures)return false;
  RecordCaptures(current);
  ++stage;
  readyFrame=-1;
  requested=false;
  return stage==std::size(stages);
 }
};

std::unique_ptr<Run> run;

float Weight(void* renderer,void* mesh,int channel,float normal) noexcept {
 if(!run||run->target.renderer.Get()!=renderer||run->target.mesh.Get()!=mesh||run->target.channel!=channel)
  return normal;
 run->overrideUsed=true;
 return stages[run->stage].weight;
}

void Frame(int frame) noexcept {
 static bool wasDown=false;
 const bool down=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_F8)&0x8000);
 const bool triggered=!std::exchange(wasDown,down)&&down;
 try {
  if(run) {
   if(run->Poll(frame)) {
    Log("[SHAPE-DRAW-PROBE] complete unityFrame=%d output=%s",frame,run->output.u8string().c_str());
    run.reset();
   }
   return;
  }
  if(!triggered)return;
  DWORD foreground=0;
  GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
  if(foreground!=GetCurrentProcessId())return;
  const auto directory=gameDirectory/L"plugin/diagnostics/shape-draw";
  std::ifstream command(directory/"run.txt");
  if(!command)return;
  std::string route,package,channel,part;
  Require(bool(command>>route>>package)&&(route=="ui"||route=="world")&&
          bool(std::getline(command>>std::ws,channel))&&!channel.empty(),
          "shape draw expects route, Mod ID, shape name, then a list of Parts");
  while(command>>part) {
   auto target=FindTarget(route,package,part,channel);
   if(!target.renderer.Get())continue;
   run=std::make_unique<Run>(std::move(target),directory);
   return;
  }
  Require(false,"shape draw found no visible matching Part on the requested route");
 } catch(const std::exception& error) {
  Log("[SHAPE-DRAW-PROBE] stopped unityFrame=%d reason=%s",frame,error.what());
  run.reset();
 }
}
} // namespace ShapeDrawProbe
