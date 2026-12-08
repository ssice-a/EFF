#pragma once

namespace RuntimeCharacterSurface {
using RuntimeShapes::Ref;
struct alignas(16) PerDraw : std::array<uint32_t,4> {
  bool operator==(const PerDraw& other) const {
    using Words=std::array<uint32_t,4>;
    return static_cast<const Words&>(*this)==static_cast<const Words&>(other);
  }
};
static_assert(sizeof(PerDraw)==16);
using Read = void(*)(void*,int,PerDraw*);
using Write = void(*)(void*,int,const PerDraw*);
Read read=nullptr;
Write originalWrite=nullptr;
int slot=0, component=0, wetShift=0, snowShift=0;
void* helperType=nullptr;
void* materialHasProperty=nullptr;
void* propertyToId=nullptr;
std::optional<int> weatherProperty;
uint32_t characterType=0,mixedType=0;
std::atomic<DWORD> mainThread{0};

struct Patch {
  uint32_t mask=0,bits=0;
  uint32_t Apply(uint32_t source) const {return (source&~mask)|bits;}
};
Patch Decode(uint32_t value){
  Patch patch;
  if(value&0x100u){
    patch.mask|=0xffu<<wetShift;
    patch.bits|=(value&0xffu)<<wetShift;
  }
  if(value&0x20000u){
    patch.mask|=0xffu<<snowShift;
    patch.bits|=((value>>9)&0xffu)<<snowShift;
  }
  return patch;
}

struct Output {
  Ref renderer;
  uint32_t native=0;
};
std::unordered_map<void*,Output> outputs;
std::unordered_map<void*,Ref> candidates;
Patch overlay;

void CopyPerDraw(void* source,void* target) {
  if(!read||!originalWrite)return;
  PerDraw value{};
  read(source,slot,&value);
  originalWrite(target,slot,&value);
}

void Set(void* renderer,int index,const PerDraw* value){
  if(index==slot&&value&&GetCurrentThreadId()==mainThread.load(std::memory_order_relaxed)&&overlay.mask){
    auto found=outputs.find(renderer);
    if(found!=outputs.end()&&found->second.renderer.Get()==renderer){
      auto next=*value;
      found->second.native=next[component];
      next[component]=overlay.Apply(next[component]);
      originalWrite(renderer,index,&next);
      return;
    }
  }
  originalWrite(renderer,index,value);
}

void Apply(void* renderer,const Output& output,Patch patch,uint32_t restoreMask){
  PerDraw latest{};
  read(renderer,slot,&latest);
  const auto target=patch.Apply((latest[component]&~restoreMask)|(output.native&restoreMask));
  if(latest[component]==target)return;
  latest[component]=target;
  originalWrite(renderer,slot,&latest);
}

// Reuse the native model owners. Cache each root's Renderers for the current
// effect session. They are weak references and never keep a model or bundle alive.
struct Root {Ref object;std::vector<Ref> renderers;};
std::unordered_map<void*,Root> roots;
uint64_t ownerRevision=0,cloneRevision=0;
uint32_t applied=0;

bool IsCharacter(const std::string& path){
  return !EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(path)).empty();
}

bool SupportsSurface(void* renderer){
  // The same per-draw slot is also used by Lit shaders for emissive data.
  // Keep the override on renderers whose material slots use character weather.
  if(!weatherProperty){
    void* args[]={il2cpp_string_new("_DisableRainEffectOnMaterial")};
    weatherProperty=RuntimeShapes::Scalar<int>(propertyToId,nullptr,args);
  }
  auto materials=Ref::Make(FullResourceReload::Call(FullResourceReload::api.materials,renderer),false);
  if(!materials.Get())return false;
  bool supported=false;
  for(auto material:FullResourceReload::ReferenceArray(materials.Get())){
    if(!material)continue;
    void* args[]={&*weatherProperty};
    if(!RuntimeShapes::Scalar<unsigned char>(materialHasProperty,material,args))return false;
    supported=true;
  }
  return supported;
}

void Bind(void* renderer,const Ref& reference,Patch patch){
  PerDraw native{};
  read(renderer,slot,&native);
  auto& output=outputs.emplace(renderer,Output{reference,native[component]}).first->second;
  Apply(renderer,output,patch,0);
}

void MaterialsChanged(void* renderer) noexcept {
  if(GetCurrentThreadId()!=mainThread.load(std::memory_order_relaxed)||!overlay.mask)return;
  const auto candidate=candidates.find(renderer);
  if(candidate==candidates.end()||candidate->second.Get()!=renderer)return;
  try {
    const auto output=outputs.find(renderer);
    if(SupportsSurface(renderer)){
      if(output==outputs.end())Bind(renderer,candidate->second,overlay);
    }else if(output!=outputs.end()){
      Apply(renderer,output->second,{},overlay.mask);
      outputs.erase(output);
    }
  }catch(const std::exception& error){
    Log("[LUA-CHARACTER-SURFACE-GAP] material=%s",error.what());
  }
}

// The game passes a channel ID to the controller. Its own packer subtracts
// the channel bias before shifting the one-byte value into the Renderer data.
int ChannelShift(int channel,int bias){
  Require(channel>=bias&&bias>=0,"character environment channel is below the packing bias");
  const auto shift=channel-bias;
  Require(shift<=24&&shift%8==0,"character environment channel is outside the packed value");
  return shift;
}

void Reconcile(Patch patch){
  std::unordered_map<void*,Ref> owners;
  for(const auto& entry:FullResourceReload::liveParts) {
    const auto& part=entry.second;
    if(auto root=part.root.Get();root&&part.part.Get()&&IsCharacter(part.path))owners.emplace(root,part.root);
  }
  for(const auto& entry:FullResourceReload::liveUIModels) {
    const auto& model=entry.second;
    if(auto root=model.root.Get();root&&model.loader.Get()&&IsCharacter(model.path))owners.emplace(root,model.root);
  }
  for(const auto& entry:FullResourceReload::liveControlledClones) {
    const auto& clone=entry.second;
    if(auto root=clone.root.Get();root&&IsCharacter(clone.path))owners.emplace(root,clone.root);
  }
  for(const auto& entry:FullResourceReload::liveMaterialClones) {
    const auto& clone=entry.second;
    if(auto root=clone.root.Get();root&&IsCharacter(clone.path))owners.emplace(root,clone.root);
  }
  for(const auto& entry:FullResourceReload::liveHelperModels) {
    const auto& model=entry.second;
    auto root=model.root.Get(),helper=model.helper.Get();
    if(!root||owners.count(root)||!RuntimeShapes::Alive(helper))continue;
    unsigned char force=0;void* args[]={&force};
    const auto type=RuntimeShapes::Scalar<uint32_t>(
        il2cpp_object_get_virtual_method(helper,helperType),helper,args);
    if(type==characterType||type==mixedType)owners.emplace(root,model.root);
  }

  std::unordered_map<void*,Ref> next;
  for(const auto& [root,ref]:owners){
    if(!RuntimeShapes::Alive(root))continue;
    auto found=roots.find(root);
    if(found==roots.end()||found->second.object.Get()!=root){
      Root owner{ref,{}};
      for(const auto& renderer:FullResourceReload::Components(root)){
        auto object=renderer.Get();
        if(RuntimeShapes::Alive(object)&&RuntimeShapes::RendererKind(object))
          owner.renderers.push_back(Ref::Make(object,true));
      }
      found=roots.insert_or_assign(root,std::move(owner)).first;
    }
    for(const auto& renderer:found->second.renderers)
      if(auto object=renderer.Get())next.emplace(object,renderer);
  }
  for(auto it=roots.begin();it!=roots.end();)
    if(!owners.count(it->first))it=roots.erase(it);else ++it;
  for(auto it=outputs.begin();it!=outputs.end();){
    auto renderer=it->second.renderer.Get();
    if(renderer==it->first&&next.count(renderer)){++it;continue;}
    if(RuntimeShapes::Alive(renderer))Apply(renderer,it->second,{},overlay.mask);
    it=outputs.erase(it);
  }
  for(auto& [renderer,reference]:next){
    if(outputs.count(renderer)||!RuntimeShapes::Alive(renderer)||!SupportsSurface(renderer))continue;
    Bind(renderer,reference,patch);
  }
  candidates=std::move(next);
}

void Frame() noexcept {
  if(!originalWrite)return;
  const auto value=active.load(std::memory_order_relaxed)?
      RuntimeControls::characterSurface.load(std::memory_order_relaxed):0;
  if(!value&&!applied&&outputs.empty())return;
  const bool ownersChanged=ownerRevision!=FullResourceReload::ownerRevision||
    cloneRevision!=FullResourceReload::materialCloneRevision;
  if(value==applied&&!ownersChanged)return;
  ownerRevision=FullResourceReload::ownerRevision;
  cloneRevision=FullResourceReload::materialCloneRevision;
  try {
    mainThread.store(GetCurrentThreadId(),std::memory_order_relaxed);
    const auto patch=Decode(value);
    if(value&&(!applied||ownersChanged))Reconcile(patch);
    if(value!=applied){
      for(const auto& [key,output]:outputs)
        if(auto renderer=output.renderer.Get();RuntimeShapes::Alive(renderer))Apply(renderer,output,patch,overlay.mask);
      Log("[LUA-CHARACTER-SURFACE] wetness=%d snow=%d renderers=%zu",
        value&0x100u?int(value&0xffu):-1,value&0x20000u?int((value>>9)&0xffu):-1,outputs.size());
    }
    if(!value){outputs.clear();candidates.clear();roots.clear();}
    overlay=patch;
    applied=value;
  }catch(const std::exception& error){
    Log("[LUA-CHARACTER-SURFACE-GAP] frame=%s",error.what());
    for(const auto& [key,output]:outputs)try{
      if(auto renderer=output.renderer.Get();RuntimeShapes::Alive(renderer))Apply(renderer,output,{},overlay.mask|Decode(value).mask);
    }catch(...){}
    outputs.clear();candidates.clear();roots.clear();overlay={};applied=value;
  }
}

void Install(void** assemblies,size_t count) noexcept {
  if(!RuntimeShapes::enabled||!FullResourceReload::enabled)return;
  try {
    auto renderer=FindClass("UnityEngine","Renderer",assemblies,count);
    auto channel=FindClass("Beyond.Rendering","CustomPerDrawDataChannelUtils",assemblies,count);
    auto type=FindClass("Beyond.Rendering","RenderHelperType",assemblies,count);
    auto helper=FindClass("Beyond.Gameplay.View","EntityRenderHelper",assemblies,count);
    Require(renderer&&channel&&type&&helper&&il2cpp_resolve_icall&&il2cpp_field_static_get_value,
      "character surface rendering metadata unavailable");
    const auto literal=[&](const char* name){
      auto field=FullResourceReload::Field(channel,name,"System.Int32",true);
      Require(il2cpp_field_get_flags(field)&0x40,"per-draw field is not a constant");
      int value=0;il2cpp_field_static_get_value(field,&value);return value;
    };
    slot=literal("CHARACTER_PARAMS_INDEX");
    component=literal("CHARACTER_ENVIRONMENT_EFFECT_INTENSITY_CHANNEL");
    const auto bias=literal("CHARACTER_PARAMS_CHANNEL_BIT_BIAS");
    wetShift=ChannelShift(literal("CHARACTER_WET_EFFECT_GLOBAL_INTENSITY_CHANNEL_BIT"),bias);
    snowShift=ChannelShift(literal("CHARACTER_SNOW_EFFECT_INTENSITY_CHANNEL_BIT"),bias);
    Require(slot>=0&&slot<=15&&component>=0&&component<4&&wetShift!=snowShift,
        "character environment per-draw packing differs");
    auto material=FindClass("UnityEngine","Material",assemblies,count);
    auto shader=FindClass("UnityEngine","Shader",assemblies,count);
    materialHasProperty=FullResourceReload::Method(material,"HasProperty",{"System.Int32"},"System.Boolean",false);
    propertyToId=FullResourceReload::Method(shader,"PropertyToID",{"System.String"},"System.Int32",true);
    auto character=FullResourceReload::Enum(type,"Character"),mixed=FullResourceReload::Enum(type,"Mix");
    Require(character.width==4&&mixed.width==4,"character helper type extent differs");
    characterType=uint32_t(character.bits);mixedType=uint32_t(mixed.bits);
    helperType=FullResourceReload::Method(helper,"GetRenderHelperType",{"System.Boolean"},"Beyond.Rendering.RenderHelperType",false);
    Require(Exact(renderer,"GetCustomPerDrawData_Injected",{"System.Int32","UnityEngine.Vector4&"},"System.Void",false)&&
        Exact(renderer,"SetCustomPerDrawData_Injected",{"System.Int32","UnityEngine.Vector4&"},"System.Void",false),
        "character surface per-draw accessors differ");
    read=reinterpret_cast<Read>(il2cpp_resolve_icall(
        "UnityEngine.Renderer::GetCustomPerDrawData_Injected(System.Int32,UnityEngine.Vector4&)"));
    auto write=il2cpp_resolve_icall(
        "UnityEngine.Renderer::SetCustomPerDrawData_Injected(System.Int32,UnityEngine.Vector4&)");
    Require(read&&write&&Entry::InstallAddress(write,"Renderer.SetCustomPerDrawData_Injected",
      (void*)Set,(void**)&originalWrite),"character surface per-draw binding unavailable");
    Log("[LUA-CHARACTER-SURFACE-READY] slot=%d component=%d wetShift=%d snowShift=%d",slot,component,wetShift,snowShift);
  }catch(const std::exception& error){
    Log("[LUA-CHARACTER-SURFACE-GAP] install=%s",error.what());
  }
}
}
