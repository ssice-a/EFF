#pragma once
// Included in Entry after RuntimeShapes and native owner helpers.
namespace RuntimeCharacterSurface {void MaterialsChanged(void*) noexcept;}
namespace RuntimeCharacterSurface {void CopyPerDraw(void*,void*);}
namespace RuntimeMaterials {
using RuntimeShapes::Ref;using RuntimeShapes::Call;using RuntimeShapes::Scalar;
using Components=std::array<float,4>;
using Samples=std::map<std::string,double>;
constexpr int authoredSlot=0; // PFB assembly places each authored Part's material in its own Renderer's first slot.
struct Api {void *blockClass=nullptr,*ctor=nullptr,*copy=nullptr,*clear=nullptr,*getSlot=nullptr,*getGlobal=nullptr,*empty=nullptr,*propertyId=nullptr,*has=nullptr,*hasFloat=nullptr,*hasColor=nullptr,*hasVector=nullptr,*materials=nullptr,*setFloat=nullptr,*setVector=nullptr,*setColor=nullptr,*getVector=nullptr;
 void *clone=nullptr,*sharedMaterial=nullptr,*setSharedMaterial=nullptr,*materialFloat=nullptr,*materialVector=nullptr,*materialColor=nullptr,*getMaterialVector=nullptr;
 void *getMaterialColor=nullptr,*hasBlockVector=nullptr,*getTag=nullptr,*copyMaterial=nullptr,*arraySet=nullptr;
 void *keywordOn=nullptr,*keywordOff=nullptr,*keywordEnabled=nullptr,*keywordIndex=nullptr,*keywordCount=nullptr;
 void *shadowMode=nullptr,*texture=nullptr;
 void *blockTexture=nullptr,*rendererBounds=nullptr;
 void *setActive=nullptr,*getLayer=nullptr,*setLayer=nullptr;
 void *getHideFlags=nullptr,*setHideFlags=nullptr;
 bool getTagWithDefault=false;
 bool(*emptyIcall)(void*)=nullptr;
 bool(*hasBlockVectorIcall)(void*,int)=nullptr;} api;
using SlotSetter=void(*)(void*,void*,int);using GlobalSetter=void(*)(void*,void*);
SlotSetter originalSlot=nullptr;GlobalSetter originalGlobal=nullptr;
SlotSetter originalGetSlot=nullptr;
GlobalSetter originalSetMaterial=nullptr,originalSetMaterialArray=nullptr;
thread_local unsigned internalRead=0,materialWriteDepth=0;
struct DepthScope {
 unsigned& depth;
 explicit DepthScope(unsigned& value):depth(value){++depth;}
 ~DepthScope(){--depth;}
};
struct MaterialChannel {
 std::string driver,input;
 bool sampled=false;
 std::set<std::string> dependencies;
};
struct Property {std::string kind,name;int id=0;std::map<unsigned,MaterialChannel> channels;};
struct Dissolve {
 struct Cutoff {
  int positionId,directionId;
  float position=0;
  Components direction{};
 };
 std::shared_ptr<const EiemControlRenderRules::Dissolve> profile;
 Ref keyword,texture;
 int progress=0,mask=0;
 std::vector<std::pair<int,float>> floats;
 std::vector<std::pair<int,Components>> colors;
 std::optional<Cutoff> cutoff;
 float amount=0;
 bool target=false;
 uint64_t revision=0,rulesRevision=0;
 double maskWait=0;
 bool WaitingForMask() const {return !profile->texture.empty()&&!texture.Get();}
};
struct Bound {
 Ref renderer,mesh,baseline,work,sourceMaterial,animatedMaterial,visibilityOwner;
 std::string package,marker,material;
 std::vector<Property> properties;
 Samples lastValues;
 std::vector<std::shared_ptr<EiemAnimationSamples::Owner>> sampleOwners;
 uint64_t definitionRevision=0;
 uint64_t lastCheckedStateRev=~uint64_t(0);
 bool installed=false,baseEmpty=true,baseSlot=true,suspended=false,retiring=false;
 ULONGLONG observeAt=0;
 bool observed=false;
 std::optional<Dissolve> dissolve;
 std::string appliedKeyword;
 bool transient=false;
};
std::map<void*,Bound> bound;bool enabled=false;uint64_t revision=0;
struct SavedSourceMaterial {
 Ref renderer,material;
};
std::map<void*,SavedSourceMaterial> knownSourceMaterials;
std::set<void*> dissolving;
void CancelDissolve(void* renderer) noexcept;
struct DissolveTextureLease {FullResourceReload::Lease lease;uint64_t revision;ULONGLONG lastUsed;};
std::map<std::string,DissolveTextureLease> dissolveTextures;
Ref dissolveTextureType;
std::atomic<DWORD> unityThread{0};std::atomic<bool> hasBindings{false};
thread_local unsigned releaseDepth=0;
thread_local std::vector<void*> releasedRenderers;
bool Channel(const std::string& package,const std::string& variable,double& value){
 auto channels=RuntimeControls::continuousChannels.find(package);bool continuous=channels!=RuntimeControls::continuousChannels.end()&&channels->second.count(variable);
 auto player=RuntimeControls::animations.find(package);if(player==RuntimeControls::animations.end())return false;
 if(!continuous&&!player->second.output.count(variable))return false;value=RuntimeControls::EffectiveValues(package).at(variable);return true;
}
Ref Block(){auto b=Ref::Make(il2cpp_object_new(api.blockClass),false);Require(b.Get(),"material property block allocation failed");Call(api.ctor,b.Get());return b;}
void Read(void* method,void* renderer,void* block){DepthScope scope(internalRead);int slot=authoredSlot;void* args[]={block,&slot};Call(method,renderer,args);}
bool OnUnityThread(){return hasBindings.load(std::memory_order_relaxed)&&unityThread.load(std::memory_order_relaxed)==GetCurrentThreadId();}
void Assign(Bound& b,void* material){
 DepthScope scope(materialWriteDepth);
 void* args[]={material};Call(api.setSharedMaterial,b.renderer.Get(),args);
}
void RestoreBlock(Bound& b){
 if(!b.installed)return;
 originalSlot(b.renderer.Get(),b.baseEmpty?nullptr:b.baseline.Get(),authoredSlot);
 b.installed=false;
}
bool IsBaseSlot(const Bound& b,void* current){
 return current&&(current==b.sourceMaterial.Get()||current==b.animatedMaterial.Get());
}
void RememberSourceMaterial(void* renderer,const Ref& source) noexcept {
 if(!renderer||!RuntimeShapes::Alive(source.Get()))return;
 try{
  if(knownSourceMaterials.size()>=1024){
   for(auto it=knownSourceMaterials.begin();it!=knownSourceMaterials.end();){
    auto r=it->second.renderer.Get();
    if(r!=it->first||!RuntimeShapes::Alive(r)||!RuntimeShapes::Alive(it->second.material.Get()))it=knownSourceMaterials.erase(it);
    else ++it;
   }
  }
  knownSourceMaterials.insert_or_assign(renderer,SavedSourceMaterial{Ref::Make(renderer,true),source});
 }catch(...){}
}
Ref RecoverSourceMaterial(void* renderer) noexcept {
 if(!renderer||!enabled)return {};
 auto found=knownSourceMaterials.find(renderer);
 if(found==knownSourceMaterials.end())return {};
 if(found->second.renderer.Get()!=renderer||!RuntimeShapes::Alive(renderer)||
    !RuntimeShapes::Alive(found->second.material.Get())){
  knownSourceMaterials.erase(found);
  return {};
 }
 try{
  DepthScope scope(materialWriteDepth);
  if(originalSetMaterial)originalSetMaterial(renderer,found->second.material.Get());
  else if(api.setSharedMaterial){void* args[]={found->second.material.Get()};Call(api.setSharedMaterial,renderer,args);}
  return found->second.material;
 }catch(...){return {};}
}
void RestoreMaterial(Bound& b,void* current){
 if(current&&current==b.animatedMaterial.Get()&&RuntimeShapes::Alive(b.sourceMaterial.Get()))Assign(b,b.sourceMaterial.Get());
}
void ClearDissolve(Bound& b) {
 if(b.appliedKeyword.empty())return;
 auto keyword=Ref::Make(il2cpp_string_new(b.appliedKeyword.c_str()),false);
 void* args[]={keyword.Get()};Call(api.keywordOff,b.animatedMaterial.Get(),args);
 b.appliedKeyword.clear();
 // Another authored channel may still own this copy. Restore the game
 // material's textures and constants before writing its next samples.
 void* source[]={b.sourceMaterial.Get()};Call(api.copyMaterial,b.animatedMaterial.Get(),source);
 b.lastValues.clear();
}
void Stop(Bound& b){
 if(!RuntimeShapes::Alive(b.renderer.Get()))return;
 RestoreBlock(b);
 ClearDissolve(b);
 if(b.animatedMaterial.Get())RestoreMaterial(b,Call(api.sharedMaterial,b.renderer.Get()));
 b.lastValues.clear();
 b.lastCheckedStateRev=~uint64_t(0);
}
void Retire(Bound& b) noexcept {
 try{Stop(b);}catch(const std::exception& e){
  // The native renderer may still point to the copy. Leave its lifetime to Unity if detaching failed.
  Log("[MATERIAL-ANIMATION-GAP] detach=%s",e.what());return;
 }
 try{
  auto instance=b.animatedMaterial.Get();
  if(!RuntimeShapes::Alive(instance))return;
  auto renderer=b.renderer.Get();
  if(RuntimeShapes::Alive(renderer)){
   auto array=Ref::Make(Call(api.materials,renderer),false);
   auto materials=FullResourceReload::ReferenceArray(array.Get());
   bool changed=false;
   for(size_t i=0;i<materials.size();++i)if(materials[i]==instance&&RuntimeShapes::Alive(b.sourceMaterial.Get())){
    Require(originalSetMaterialArray&&api.arraySet,"retired copy still belongs to a native material array");
    int index=int(i);void* args[]={b.sourceMaterial.Get(),&index};
    Call(api.arraySet,array.Get(),args);changed=true;
   }
   if(changed){DepthScope scope(materialWriteDepth);originalSetMaterialArray(renderer,array.Get());}
  }
  void* args[]={instance};Call(RuntimeShapes::api.destroy,nullptr,args);
 }catch(const std::exception& e){Log("[MATERIAL-ANIMATION-GAP] retire=%s",e.what());}
}
void PrepareMaterial(Bound& b,void* current,const Samples& samples){
 auto copy=b.animatedMaterial.Get(),source=b.sourceMaterial.Get();
 Require(RuntimeShapes::Alive(source),"animated Material source was retired");
 if(!RuntimeShapes::Alive(copy)){
  void* args[]={source};auto clone=Ref::Make(Call(api.clone,nullptr,args),false);
  Require(RuntimeShapes::Alive(clone.Get())&&clone.Get()!=source,"animated Material clone failed");
  if(api.getHideFlags&&api.setHideFlags)try{
   constexpr int32_t dontUnloadUnusedAsset=32;
   int32_t flags=Scalar<int32_t>(api.getHideFlags,clone.Get())|dontUnloadUnusedAsset;
   void* flagArgs[]={&flags};Call(api.setHideFlags,clone.Get(),flagArgs);
  }catch(...){}
  b.animatedMaterial=std::move(clone);copy=b.animatedMaterial.Get();
  b.lastValues.clear();
 }else if(!b.installed||!std::all_of(b.lastValues.begin(),b.lastValues.end(),[&](const auto& previous){return samples.count(previous.first)!=0;})){
  void* args[]={source};Call(api.copyMaterial,copy,args);
 }
 if(current!=copy)Assign(b,copy);
}
bool HasBlockComponents(void* block,int id,const Components& values){
 if(api.hasBlockVectorIcall)return api.hasBlockVectorIcall(block,id);
 void* key[]={&id};
 if(api.hasBlockVector)return Scalar<unsigned char>(api.hasBlockVector,block,key)!=0;
 // Some player builds strip both presence APIs. GetVector returns zero for
 // absent fields, so only nonzero vectors can be distinguished from absence.
 return std::any_of(values.begin(),values.end(),[](float value){return value!=0;});
}
Samples Current(const Bound& b){
 Samples samples;
 if(active&&!b.suspended&&!b.retiring&&b.definitionRevision==RuntimeControls::revision)
 for(const auto& property:b.properties)for(const auto& [component,channel]:property.channels){
  double value;
  if(channel.sampled){
   const auto& output=RuntimeControls::animations.at(b.package).output;
   auto found=output.find(channel.input);
   if(found==output.end())continue;
   value=found->second;
  }else if(const auto tween=RuntimeControls::MaterialTweenValue(b.package,channel.driver))
   value=*tween;
  else if(!Channel(b.package,channel.input,value))continue;
  if(std::isfinite(value)&&std::abs(value)<=FLT_MAX)samples.emplace(channel.driver,value);
 }
 return samples;
}
void Values(Bound& b,const Samples& samples){
 for(const auto& property:b.properties){
  Components values{};unsigned changed=0;
  for(const auto& c:property.channels){
    auto sample=samples.find(c.second.driver);if(sample==samples.end())continue;
    auto value=sample->second;
    Require(std::isfinite(value)&&std::abs(value)<=FLT_MAX,"material property exceeds float range");
    values[c.first]=float(value);changed|=1u<<c.first;
  }
  if(!changed)continue;
  const bool scalar=property.kind=="FLOAT",color=property.kind=="COLOR";
  auto id=property.id;
  Components materialValues=values,blockValues{};
  bool preserveBlock=false;
  if(!scalar&&changed!=15){
    auto getter=color?api.getMaterialColor:api.getMaterialVector;
    void* key[]={&id};
    materialValues=Scalar<Components>(getter,b.sourceMaterial.Get(),key);
   blockValues=Scalar<Components>(api.getVector,b.work.Get(),key);
   preserveBlock=HasBlockComponents(b.work.Get(),id,blockValues);
   for(unsigned i=0;i<4;++i)if(changed&(1u<<i))materialValues[i]=values[i];
  }
  void* materialArgs[]={&id,materialValues.data()};
  Call(scalar?api.materialFloat:color?api.materialColor:api.materialVector,b.animatedMaterial.Get(),materialArgs);
  // Supply Material constants as well as per-slot PropertyBlocks. A successful
  // block readback alone does not establish which path the draw consumes.
  // Both use the same sample without mutating the shared donor or game block.
  Call(scalar?api.setFloat:color?api.setColor:api.setVector,b.work.Get(),materialArgs);
  if(preserveBlock){
   // Colors and vectors share the native block storage. Let SetColor convert
   // the driven components, then merge without converting the others again.
   void* key[]={&id};auto converted=Scalar<Components>(api.getVector,b.work.Get(),key);
   for(unsigned i=0;i<4;++i)if(changed&(1u<<i))blockValues[i]=converted[i];
   void* blockArgs[]={&id,blockValues.data()};Call(api.setVector,b.work.Get(),blockArgs);
  }
  EiemLoadPerformance::Add(EiemLoadPerformance::Operation::MaterialValueWrite);
 }
}
void Capture(Bound& b){Read(api.getSlot,b.renderer.Get(),b.baseline.Get());b.baseEmpty=api.emptyIcall?api.emptyIcall(b.baseline.Get()):Scalar<unsigned char>(api.empty,b.baseline.Get())!=0;Read(b.baseEmpty?api.getGlobal:api.getSlot,b.renderer.Get(),b.work.Get());}
bool SampleCutoff(void* renderer,Dissolve& dissolve){
 if(!dissolve.cutoff)return true;
 const auto& recipe=*dissolve.profile->cutoff;
 std::array<double,3> axis{recipe.axis[0],recipe.axis[1],recipe.axis[2]};
 if(!recipe.worldSpace){
  auto transform=Call(RuntimeShapes::api.transform,renderer);
  if(!transform)return false;
  const auto matrix=Scalar<std::array<float,16>>(RuntimeShapes::api.localToWorld,transform);
  axis={};
  for(size_t row=0;row<axis.size();++row)
   for(size_t column=0;column<axis.size();++column)
    axis[row]+=double(matrix[column*4+row])*recipe.axis[column];
 }
 const double length=std::hypot(axis[0],axis[1],axis[2]);
 if(!(length>0)||!std::isfinite(length))return false;
 for(auto& component:axis)component/=length;
 struct Bounds {std::array<float,3> center,extents;};
 const auto bounds=Scalar<Bounds>(api.rendererBounds,renderer);
 // Project the world AABB onto the cutoff normal. This is equivalent to
 // projecting all eight corners and taking the minimum and maximum.
 double center=0,radius=0;
 for(size_t i=0;i<axis.size();++i){
  if(!(bounds.extents[i]>=0))return false;
  center+=double(bounds.center[i])*axis[i];
  radius+=double(bounds.extents[i])*std::abs(axis[i]);
 }
 const double paddedRadius=radius*(1+2*recipe.padding);
 const double fraction=recipe.reverse?1.0-dissolve.amount:dissolve.amount;
 const double position=center+(2*fraction-1)*paddedRadius;
 if(!(radius>0)||!std::isfinite(position)||std::abs(position)>FLT_MAX)return false;
 dissolve.cutoff->position=float(position);
 dissolve.cutoff->direction={float(axis[0]),float(axis[1]),float(axis[2]),0};
 return true;
}
void Apply(Bound& b,void* current,Samples samples){
 b.baseSlot=IsBaseSlot(b,current);
 const bool transition=b.dissolve&&!b.dissolve->WaitingForMask();
 if(!b.baseSlot||(samples.empty()&&!transition)){
  RestoreBlock(b);
  ClearDissolve(b);
  RestoreMaterial(b,current);
  b.lastValues.clear();
  return;
 }
 PrepareMaterial(b,current,samples);
 Values(b,samples);
 if(transition){
  auto& d=*b.dissolve;
  if(b.appliedKeyword.empty()||!b.installed){
   b.appliedKeyword=d.profile->keyword;
   void* keyword[]={d.keyword.Get()};Call(api.keywordOn,b.animatedMaterial.Get(),keyword);
  }
  auto write=[&](int id,float value){
   void* args[]={&id,&value};Call(api.materialFloat,b.animatedMaterial.Get(),args);Call(api.setFloat,b.work.Get(),args);
  };
  for(const auto& [id,value]:d.floats)write(id,value);
  write(d.progress,d.profile->Value(d.amount));
  if(d.cutoff){
   auto& cutoff=*d.cutoff;
   write(cutoff.positionId,cutoff.position);
   void* args[]={&cutoff.directionId,cutoff.direction.data()};
   Call(api.materialVector,b.animatedMaterial.Get(),args);Call(api.setVector,b.work.Get(),args);
  }
  for(auto& [id,color]:d.colors){
   int property=id;void* args[]={&property,color.data()};
   Call(api.materialColor,b.animatedMaterial.Get(),args);Call(api.setColor,b.work.Get(),args);
  }
  if(d.texture.Get()){
   void* args[]={&d.mask,d.texture.Get()};
   Call(api.texture,b.animatedMaterial.Get(),args);Call(api.blockTexture,b.work.Get(),args);
  }
 }
 originalSlot(b.renderer.Get(),b.work.Get(),authoredSlot);
 b.installed=true;b.lastValues=std::move(samples);
}
// One bounded readback after binding distinguishes an inactive sample source
// from an applied vector. Never sample/read Unity properties on a worker.
void Observe(Bound& b){if(b.observed||GetTickCount64()<b.observeAt)return;b.observed=true;
 auto player=RuntimeControls::animations.find(b.package);Log("[MATERIAL-ANIMATION-STATE] package=%s renderer=%p installed=%d sampleOwners=%zu outputs=%zu",b.package.c_str(),b.renderer.Get(),int(b.installed),b.sampleOwners.size(),player==RuntimeControls::animations.end()?0:player->second.output.size());
 if(!b.installed||!api.getVector)return;auto readback=Block();originalGetSlot(b.renderer.Get(),readback.Get(),authoredSlot);
 for(const auto& p:b.properties)if(p.kind=="VECTOR"){void* args[]={const_cast<int*>(&p.id)};auto actual=Scalar<std::array<float,4>>(api.getVector,readback.Get(),args);std::array<double,4> wanted{};for(const auto& c:p.channels)if(auto sample=b.lastValues.find(c.second.driver);sample!=b.lastValues.end())wanted[c.first]=sample->second;
  auto material=api.getMaterialVector&&b.animatedMaterial.Get()?Scalar<std::array<float,4>>(api.getMaterialVector,b.animatedMaterial.Get(),args):std::array<float,4>{};
  Log("[MATERIAL-ANIMATION-VECTOR] package=%s renderer=%p property=%s wanted=(%.6g,%.6g,%.6g,%.6g) native=(%.6g,%.6g,%.6g,%.6g) material=(%.6g,%.6g,%.6g,%.6g) instance=%p donor=%p",b.package.c_str(),b.renderer.Get(),p.name.c_str(),wanted[0],wanted[1],wanted[2],wanted[3],actual[0],actual[1],actual[2],actual[3],material[0],material[1],material[2],material[3],b.animatedMaterial.Get(),b.sourceMaterial.Get());}}
void ClearDefinition(Bound& b){
 b.properties.clear();b.sampleOwners.clear();b.definitionRevision=RuntimeControls::revision;
 Stop(b);
}
void Failed(Bound& b,const char* operation,const std::exception& e) noexcept {
 Log("[MATERIAL-ANIMATION-GAP] %s=%s",operation,e.what());
 try{ClearDefinition(b);}catch(const std::exception& error){Log("[MATERIAL-ANIMATION-GAP] restore=%s",error.what());}
}
Bound* Find(void* renderer){
 if(!OnUnityThread())return nullptr;
 auto it=bound.find(renderer);
 return it==bound.end()||it->second.renderer.Get()!=renderer?nullptr:&it->second;
}
// Restore the game's block before the native setter, so any changes made by
// that setter become the new baseline. Unknown materials keep their own shader
// and settings until the renderer receives its original slot back.
void SetMaterials(void* renderer,void* input,GlobalSetter original){
 auto b=materialWriteDepth?nullptr:Find(renderer);
 if(!b){original(renderer,input);return;}
 try{RestoreBlock(*b);}catch(const std::exception& e){Failed(*b,"beforeMaterials",e);}
 {
  DepthScope scope(materialWriteDepth);
  original(renderer,input);
 }
 try{
  auto current=Call(api.sharedMaterial,renderer);
  if(!RuntimeShapes::Alive(current)&&RuntimeShapes::Alive(b->sourceMaterial.Get())){
   // A pooled EntityRenderHelper/MeshMaterialController reset wrote a destroyed
   // material handle into the renderer slot; immediately heal back to the live AssetBundle source.
   Assign(*b,b->sourceMaterial.Get());
   current=b->sourceMaterial.Get();
  }
  const bool original=IsBaseSlot(*b,current)&&RuntimeShapes::OwnsMesh(renderer,RuntimeShapes::SourceMesh(renderer),b->mesh.Get());
  const bool endDissolve=!original&&b->dissolve.has_value();
  if(endDissolve)b->dissolve.reset();
  auto samples=original?Current(*b):Samples{};
  if(!samples.empty()||(b->dissolve&&!b->dissolve->WaitingForMask()))Capture(*b);
  Apply(*b,current,std::move(samples));
  b->lastCheckedStateRev=~uint64_t(0);
  if(endDissolve){
   CancelDissolve(renderer);
   auto shape=RuntimeShapes::bound.find(renderer);
   if(shape!=RuntimeShapes::bound.end()&&shape->second.renderer.Get()==renderer&&
      RuntimeShapes::OwnsMesh(renderer,RuntimeShapes::SourceMesh(renderer),shape->second.mesh.Get()))RuntimeShapes::WriteVisibility(renderer,shape->second);
  }
 }catch(const std::exception& e){if(auto live=Find(renderer))Failed(*live,"materials",e);}
}
void SetMaterial(void* renderer,void* material){
 SetMaterials(renderer,material,originalSetMaterial);
 if(!materialWriteDepth){RuntimeShapes::SwitchSlotChanged(renderer);RuntimeCharacterSurface::MaterialsChanged(renderer);}
}
void SetMaterialArray(void* renderer,void* materials){
 SetMaterials(renderer,materials,originalSetMaterialArray);
 if(!materialWriteDepth){RuntimeShapes::SwitchSlotChanged(renderer);RuntimeCharacterSurface::MaterialsChanged(renderer);}
}
void* CurrentSlot(void* renderer) {
 if(!enabled||!api.sharedMaterial||!renderer)return nullptr;
 return Call(api.sharedMaterial,renderer);
}
bool IsSwitchSlot(void* renderer,void* expected,void* current) {
 auto b=Find(renderer);
 return b&&b->dissolve&&b->sourceMaterial.Get()==expected&&IsBaseSlot(*b,current);
}
bool SwitchSlot(void* renderer,void* material) {
 if(!enabled||!originalSetMaterial)return false;
 SetMaterials(renderer,material,originalSetMaterial);
 RuntimeCharacterSurface::MaterialsChanged(renderer);
 return true;
}

void ClearSwitchOutgoing(void* renderer,void* fallback) {
 if(!renderer)return;
 if(api.setActive&&RuntimeShapes::api.rendererGameObject){
  auto object=Call(RuntimeShapes::api.rendererGameObject,renderer);
  if(RuntimeShapes::Alive(object)){
   unsigned char inactive=0;void* args[]={&inactive};
   Call(api.setActive,object,args);
  }
 }
 if(originalSetMaterial)originalSetMaterial(renderer,fallback);
 if(originalSlot)originalSlot(renderer,nullptr,authoredSlot);
 if(originalGlobal)originalGlobal(renderer,nullptr);
}
bool PrepareSwitchOutgoing(void* source,void* renderer,void* material) {
 if(!api.setActive||!originalSetMaterial||!originalSlot||!originalGlobal)return false;
 auto object=Ref::Make(Call(RuntimeShapes::api.rendererGameObject,renderer),false);
 if(!RuntimeShapes::Alive(object.Get()))return false;
 RuntimeShapes::WriteEnabled(renderer,false);
 if(api.getLayer&&api.setLayer){
  auto sourceObject=Call(RuntimeShapes::api.rendererGameObject,source);
  auto layer=Scalar<int>(api.getLayer,sourceObject);void* args[]={&layer};
  Call(api.setLayer,object.Get(),args);
 }
 auto block=Block();
 // Read the actual draw blocks, including EFF's property overlays. The
 // primary's dissolve has already restored its original property values.
 originalGetSlot(source,block.Get(),authoredSlot);
 originalSlot(renderer,block.Get(),authoredSlot);
 Read(api.getGlobal,source,block.Get());
 originalGlobal(renderer,block.Get());
 originalSetMaterial(renderer,material);
 RuntimeCharacterSurface::CopyPerDraw(source,renderer);
 unsigned char active=1;void* args[]={&active};
 Call(api.setActive,object.Get(),args);
 return true;
}

// Keep the most recent native block and only overlay the author's channels.
void SetSlot(void* renderer,void* block,int slot){
 originalSlot(renderer,block,slot);
 if(!hasBindings.load(std::memory_order_relaxed))return;
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::MaterialSlot);
 auto b=slot==authoredSlot?Find(renderer):nullptr;
 if(!b||!b->installed)return;
 performance.hit=true;
 try{Capture(*b);Apply(*b,Call(api.sharedMaterial,renderer),Current(*b));}
 catch(const std::exception& e){Failed(*b,"gameSlot",e);}
}
void SetGlobal(void* renderer,void* block){
 originalGlobal(renderer,block);
 if(!hasBindings.load(std::memory_order_relaxed))return;
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::MaterialGlobal);
 auto b=Find(renderer);
 if(!b||!b->installed||!b->baseEmpty)return;
 performance.hit=true;
 try{Read(api.getGlobal,renderer,b->work.Get());Apply(*b,Call(api.sharedMaterial,renderer),Current(*b));}
 catch(const std::exception& e){Failed(*b,"gameGlobal",e);}
}
void GetSlot(void* renderer,void* block,int slot){originalGetSlot(renderer,block,slot);if(!hasBindings.load(std::memory_order_relaxed)||internalRead||slot!=authoredSlot)return;EiemLoadPerformance::Scope performance(EiemLoadPerformance::MaterialRead);auto b=Find(renderer);if(!b||!b->installed)return;performance.hit=true;
 try{void* args[]={b->baseline.Get()};Call(api.copy,block,args);}catch(const std::exception& e){Log("[MATERIAL-ANIMATION-GAP] gameRead=%s",e.what());}}
void Forget(void* renderer){
 dissolving.erase(renderer);
 auto it=bound.find(renderer);
 if(it==bound.end())return;
 it->second.dissolve.reset();
 if(releaseDepth&&!it->second.visibilityOwner.handle){
  if(!it->second.retiring)releasedRenderers.push_back(renderer);
  it->second.retiring=true;
  try{Stop(it->second);}catch(const std::exception& e){Failed(it->second,"release",e);}
  return;
 }
 Retire(it->second);
 bound.erase(it);hasBindings.store(!bound.empty(),std::memory_order_relaxed);
 knownSourceMaterials.erase(renderer);
}
ReleaseScope::ReleaseScope(){++releaseDepth;}
ReleaseScope::~ReleaseScope(){
 if(--releaseDepth)return;
 for(auto renderer:releasedRenderers)Forget(renderer);
 releasedRenderers.clear();
}
thread_local unsigned helperInitDepth=0;
HelperInitScope::HelperInitScope(void* helper,void* renderersList) noexcept {
 if(++helperInitDepth!=1||!enabled||!RuntimeShapes::Main())return;
 if(knownSourceMaterials.empty()&&bound.empty())return;
 // EntityRenderHelper.InitAll snapshots each Renderer's current sharedMaterials
 // into RendererInfo.m_originMaterials. Scope repair/stop strictly to THIS
 // entity's renderers so initializing an NPC/stand-in never tears down unrelated
 // characters across the world.
 auto processRenderer=[&](void* r){
  if(!r||!RuntimeShapes::Alive(r))return;
  if(!knownSourceMaterials.empty()){
   auto it=knownSourceMaterials.find(r);
   if(it!=knownSourceMaterials.end()){
    auto tracked=it->second.renderer.Get();
    if(tracked!=r||!RuntimeShapes::Alive(it->second.material.Get())){
     knownSourceMaterials.erase(it);
    }else try{
     auto cur=Call(api.sharedMaterial,r);
     if(!RuntimeShapes::Alive(cur)){
      DepthScope scope(materialWriteDepth);
      if(originalSetMaterial)originalSetMaterial(r,it->second.material.Get());
      else if(api.setSharedMaterial){void* args[]={it->second.material.Get()};Call(api.setSharedMaterial,r,args);}
      Log("[MATERIAL-ANIMATION-REPAIR] phase=pre-helper-init renderer=%p restoredSource=%p",r,it->second.material.Get());
     }
    }catch(...){}
   }
  }
  if(!bound.empty()){
   auto bit=bound.find(r);
   if(bit!=bound.end()&&bit->second.renderer.Get()==r){
    try{
     if(bit->second.installed||bit->second.animatedMaterial.Get())Stop(bit->second);
    }catch(const std::exception& e){Log("[MATERIAL-ANIMATION-GAP] preHelperInit=%s",e.what());}
   }
  }
 };
 bool inspected=false;
 if(renderersList)try{
  static void *cachedListClass=nullptr,*cachedItemsField=nullptr,*cachedSizeField=nullptr;
  auto klass=il2cpp_object_get_class(renderersList);
  if(klass&&klass!=cachedListClass){
   void *iterator=nullptr,*itemsF=nullptr,*sizeF=nullptr;
   while(auto field=il2cpp_class_get_fields(klass,&iterator)){
    auto name=il2cpp_field_get_name(field);
    if(name&&!strcmp(name,"_items"))itemsF=field;
    if(name&&!strcmp(name,"_size"))sizeF=field;
   }
   if(itemsF&&sizeF){cachedListClass=klass;cachedItemsField=itemsF;cachedSizeField=sizeF;}
  }
  if(klass==cachedListClass&&cachedItemsField&&cachedSizeField){
   void* items=nullptr;int size=0;size_t capacity=0;
   il2cpp_field_get_value(renderersList,cachedItemsField,&items);
   il2cpp_field_get_value(renderersList,cachedSizeField,&size);
   if(size>0&&items&&ArrayLength(items,&capacity)&&size_t(size)<=capacity){
    inspected=true;
    for(int i=0;i<size;++i){
     void* r=nullptr;
     if(CopyRaw((char*)items+32+i*sizeof(void*),&r,sizeof(r)))processRenderer(r);
    }
   }
  }
 }catch(...){}
 if(!inspected&&helper&&RuntimeShapes::api.rendererGameObject&&RuntimeShapes::api.modelRenderers&&RuntimeShapes::api.rendererType)try{
  auto go=Call(RuntimeShapes::api.rendererGameObject,helper);
  if(RuntimeShapes::Alive(go)){
   unsigned char inactive=1;void* args[]={RuntimeShapes::api.rendererType,&inactive};
   auto objects=Ref::Make(Call(RuntimeShapes::api.modelRenderers,go,args),false);
   size_t count=0;
   if(objects.Get()&&ArrayLength(objects.Get(),&count)){
    for(size_t i=0;i<count;++i){
     void* r=nullptr;
     if(CopyRaw((char*)objects.Get()+32+i*sizeof(void*),&r,sizeof(r)))processRenderer(r);
    }
   }
  }
 }catch(...){}
}
HelperInitScope::~HelperInitScope() noexcept {
 if(helperInitDepth)--helperInitDepth;
}
void Suspend(void* renderer){
 knownSourceMaterials.erase(renderer);
 auto b=Find(renderer);
 if(!b)return;
 if(b->transient){Forget(renderer);return;}
 dissolving.erase(renderer);b->dissolve.reset();
 b->suspended=true;
 try{Stop(*b);}catch(const std::exception& e){Failed(*b,"suspend",e);}
}
std::vector<Property> Describe(void* material,std::map<std::string,Property> properties,const std::string& part){
 std::vector<Property> result;
 for(auto& row:properties){auto& property=row.second;auto key=Ref::Make(il2cpp_string_new(row.first.c_str()),false);void* args[]={key.Get()};
  if(!Scalar<unsigned char>(api.has,material,args)||
     (property.kind!="FLOAT"&&property.channels.size()<4&&
      (!api.getVector||!(property.kind=="COLOR"?api.getMaterialColor:api.getMaterialVector)))){
   Log("[MATERIAL-ANIMATION-GAP] property=%s part=%s skipped=1",row.first.c_str(),part.c_str());continue;
  }
  property.id=Scalar<int>(api.propertyId,nullptr,args);result.push_back(std::move(property));
 }
 return result;
}
void Define(Bound& b,const Package& owner,std::vector<Property> properties){
 // The Renderer consumes these tracks for its entire model lifetime. Bundle
 // proxies are loader objects and can retire before their instantiated model;
 // their leases alone cannot gate a live material's lazy samples.
 std::vector<std::shared_ptr<EiemAnimationSamples::Owner>> owners;
 std::set<EiemAnimationSamples::Activity*> activities;
 for(const auto& clip:owner.shapeAnimations){bool consumes=false;
  for(const auto& property:properties)for(const auto& channel:property.channels){
   consumes|=clip.second.tracks.count(channel.second.input)!=0;
   for(const auto& dependency:channel.second.dependencies)consumes|=clip.second.tracks.count(dependency)!=0;
  }
  auto source=clip.second.sampleSource;if(consumes&&source&&source->activity&&activities.insert(source->activity.get()).second)owners.push_back(std::make_shared<EiemAnimationSamples::Owner>(source->activity));}
 if(properties.empty())Stop(b);else RestoreBlock(b);
 b.properties=std::move(properties);b.sampleOwners=std::move(owners);b.definitionRevision=RuntimeControls::revision;
}
void BindScopedMaterialTag(void* material) {
 // The game can retain only the two-argument public overload after stripping.
 api.getTag=Exact(material,"GetTag",{"System.String","System.Boolean"},"System.String",false);
 api.getTagWithDefault=false;
 if(!api.getTag){
  api.getTag=Exact(material,"GetTag",{"System.String","System.Boolean","System.String"},"System.String",false);
  api.getTagWithDefault=api.getTag!=nullptr;
 }
}
void Register(void* renderer,void* mesh,const RuntimeControls::Spec& spec) try {
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::MaterialRegister);
 if(!enabled||spec.material.empty())return;
 auto prior=bound.find(renderer);
 if(prior!=bound.end()&&prior->second.renderer.Get()!=renderer){Forget(renderer);prior=bound.end();}
 if(prior!=bound.end()){
  auto& b=prior->second;
  if(b.retiring)return;
  if(b.mesh.Get()!=mesh||b.marker!=spec.marker||b.material!=spec.material){Forget(renderer);prior=bound.end();}
  else {
   b.suspended=false;
   if(b.definitionRevision==RuntimeControls::revision)return;
  }
 }
 auto graph=RuntimeControls::controlGraph;if(!graph)return;const Package* owner=nullptr;for(const auto& p:*graph)if(p.id==spec.package)owner=&p;if(!owner)return;
 std::map<std::string,Property> properties;for(const auto& [variable,track]:owner->materialTracks){
  if(track.material!=spec.material||(!track.part.empty()&&track.part!=spec.part))continue;
  auto& property=properties[track.property];
  Require(property.kind.empty()||property.kind==track.kind,"material animated property type differs");
  property.kind=track.kind;property.name=track.property;
  Require(property.channels.emplace(track.component,MaterialChannel{variable,track.Input(variable),!track.sampleVariable.empty(),track.dependencies}).second,
          "material animated component duplicate");
 }
 if(prior!=bound.end()){
  auto& b=prior->second;
  if(!properties.empty())b.transient=false;
  Define(b,*owner,Describe(b.sourceMaterial.Get(),std::move(properties),spec.part));return;
 }
 if(properties.empty())return;performance.hit=true;
 auto source=Ref::Make(Call(api.sharedMaterial,renderer),false);
 if(!RuntimeShapes::Alive(source.Get())){
  if(auto repaired=RecoverSourceMaterial(renderer);RuntimeShapes::Alive(repaired.Get())){
   Log("[MATERIAL-ANIMATION-REPAIR] package=%s part=%s renderer=%p restoredSource=%p",
       spec.package.c_str(),spec.part.c_str(),renderer,repaired.Get());
   source=std::move(repaired);
  }
 }
 Require(RuntimeShapes::Alive(source.Get()),"material animation requires a live material in the assembled slot");
 if(spec.scopedMaterial){
   if(!api.getTag)return;
   auto key=Ref::Make(il2cpp_string_new(EiemDemandMaterialAssembly::scopedMaterialTag),false);
   auto fallback=api.getTagWithDefault?Ref::Make(il2cpp_string_new(""),false):Ref{};
   bool searchFallbacks=false;
   void* args[]={key.Get(),&searchFallbacks,fallback.Get()};
   if(String(Call(api.getTag,source.Get(),args))!="1")return;
 }
 auto definition=Describe(source.Get(),std::move(properties),spec.part);
 if(definition.empty())return;
 RememberSourceMaterial(renderer,source);
 Bound b;b.renderer=Ref::Make(renderer,true);b.mesh=Ref::Make(mesh,false);b.package=spec.package;b.marker=spec.marker;b.material=spec.material;
 b.sourceMaterial=std::move(source);b.baseline=Block();b.work=Block();b.observeAt=GetTickCount64()+1000;
 Define(b,*owner,std::move(definition));
 Log("[MATERIAL-ANIMATION-BIND] package=%s part=%s properties=%zu rendererSlot=0 sharedMaterialUnchanged=1",spec.package.c_str(),spec.part.c_str(),b.properties.size());
 bound.emplace(renderer,std::move(b));unityThread.store(GetCurrentThreadId(),std::memory_order_relaxed);hasBindings.store(true,std::memory_order_relaxed);
} catch(const std::exception& error) {
 // Native model completion can visit a reused renderer whose material is
 // unavailable. Keep its mesh controls and continue registering siblings.
 Log("[MATERIAL-ANIMATION-GAP] package=%s part=%s renderer=%p registration=%s",spec.package.c_str(),spec.part.c_str(),renderer,error.what());
}
// Share a native asynchronous lease for each mask requested by a valid switch.
const FullResourceReload::Lease* RequestDissolveTexture(const std::string& path){
 if(!dissolveTextureType.Get()||!FullResourceReload::enabled)return nullptr;
 const auto now=GetTickCount64();
 auto found=dissolveTextures.find(path);
 if(found!=dissolveTextures.end()){
  found->second.lastUsed=now;
  found->second.revision=RuntimeControls::revision;
  return &found->second.lease;
 }
 if(dissolveTextures.size()>=16)return nullptr;
 namespace R=FullResourceReload;
 R::SourceReadScope scope;
 R::Lease lease;
 lease.pathHash=R::Path(path);
 void* args[]={R::Self(lease.pathHash,R::api.pathClass),dissolveTextureType.Get(),R::api.rootCategory.Data(),R::api.priority.Data()};
 lease.handle=Ref::Make(Call(R::api.load,nullptr,args),false);
 if(!lease.handle.Get())return nullptr;
 return &dissolveTextures.emplace(path,DissolveTextureLease{std::move(lease),RuntimeControls::revision,now}).first->second.lease;
}
void UpdateDissolveTextures(){
 const auto now=GetTickCount64();
 for(auto it=dissolveTextures.begin();it!=dissolveTextures.end();){
  auto& lease=it->second.lease;
  namespace R=FullResourceReload;
  const bool stale=it->second.revision!=RuntimeControls::revision||RuntimeControls::panel.modsHidden;
  if(lease.handle.Get()&&!lease.done){
   auto self=R::Self(lease.handle,R::api.handleClass);
   lease.done=Scalar<unsigned char>(R::api.done,self)!=0;
   if(lease.done&&!stale)try{
    if(!Scalar<unsigned char>(R::api.error,self)){
     R::SourceReadScope scope;lease.source=Ref::Make(Call(R::api.get,self),false);
    }
   }catch(const std::exception& error){
    Log("[LUA-DISSOLVE-GAP] path=%s mask=%s",it->first.c_str(),error.what());
   }
   if(lease.done)
    Log("[LUA-DISSOLVE-TEXTURE] path=%s ready=%d stale=%d",it->first.c_str(),int(bool(lease.source.Get())),int(stale));
  }
  if(lease.done&&(stale||!lease.source.Get()||now-it->second.lastUsed>30000)){
   auto retired=dissolveTextures.extract(it++);
   try{R::Dispose(retired.mapped().lease);}
   catch(const std::exception& error){Log("[LUA-DISSOLVE-GAP] path=%s retireMask=%s",retired.key().c_str(),error.what());}
  }else ++it;
 }
}
void WriteDissolve(Bound& b,void* current){
 if(!b.installed)Capture(b);
 else {
  originalSlot(b.renderer.Get(),b.baseEmpty?nullptr:b.baseline.Get(),authoredSlot);
  Read(b.baseEmpty?api.getGlobal:api.getSlot,b.renderer.Get(),b.work.Get());
 }
 Apply(b,current,Current(b));
}
void CancelDissolve(void* renderer) noexcept {
 if(!dissolving.erase(renderer))return;
 auto it=bound.find(renderer);if(it==bound.end())return;
 auto& b=it->second;
 // A dissolve-only binding owns no authored tracks. Restore the native slot
 // and retire the copy as soon as the transition stops.
 if(b.transient){Forget(renderer);return;}
 b.dissolve.reset();
 if(b.renderer.Get()!=renderer){Forget(renderer);return;}
 try{
  if(!RuntimeShapes::Alive(renderer))return;
  RestoreBlock(b);
  ClearDissolve(b);
  auto current=Call(api.sharedMaterial,renderer);
  auto samples=RuntimeShapes::OwnsMesh(renderer,RuntimeShapes::SourceMesh(renderer),b.mesh.Get())?Current(b):Samples{};
  if(!samples.empty()&&IsBaseSlot(b,current))Capture(b);
  Apply(b,current,std::move(samples));
 }catch(const std::exception& error){
  Log("[LUA-DISSOLVE-GAP] restore=%s",error.what());
 }
}
std::optional<bool> DissolveVisibility(void* renderer) noexcept {
 if(dissolving.empty()||RuntimeControls::panel.modsHidden)return std::nullopt;
 auto found=bound.find(renderer);
 if(found==bound.end()||!found->second.dissolve||found->second.renderer.Get()!=renderer||
    found->second.dissolve->revision!=RuntimeControls::revision)return std::nullopt;
 const auto& d=*found->second.dissolve;
 return !d.WaitingForMask()||d.amount>0;
}
std::optional<float> DissolveAmount(void* renderer) noexcept {
 auto found=bound.find(renderer);
 if(found==bound.end()||!found->second.dissolve||found->second.renderer.Get()!=renderer||
    found->second.dissolve->revision!=RuntimeControls::revision)return std::nullopt;
 return found->second.dissolve->amount;
}
void RetireDissolve(void* renderer) noexcept {
 auto entry=bound.find(renderer);
 if(entry!=bound.end()&&entry->second.transient){Forget(renderer);return;}
 CancelDissolve(renderer);
}
bool TryDissolve(void* renderer,void* mesh,const RuntimeControls::Spec& spec,float initial,bool target,
                 const std::shared_ptr<const EiemControlRenderRules::Dissolve>& profile,
                 const Ref& source,const Ref& shader,Ref current,void* visibilityOwner) {
 auto prior=bound.find(renderer);
 if(initial==float(target)){CancelDissolve(renderer);return true;}
 if(prior!=bound.end()&&prior->second.dissolve&&prior->second.dissolve->profile==profile&&
    prior->second.dissolve->revision==RuntimeControls::revision){
  prior->second.dissolve->target=target;return true;
 }
 auto keyword=Ref::Make(il2cpp_string_new(profile->keyword.c_str()),false);
 void* keywordArgs[]={keyword.Get()};
 // If the game or original material already drives this effect, preserve it.
 if(Scalar<unsigned char>(api.keywordEnabled,source.Get(),keywordArgs))return false;
 void* keywordLookup[]={shader.Get(),keyword.Get()};
 if(Scalar<uint32_t>(api.keywordIndex,nullptr,keywordLookup)>=Scalar<uint32_t>(api.keywordCount,nullptr,keywordLookup))return false;
 auto property=[&](const std::string& name)->std::optional<int>{
  auto text=Ref::Make(il2cpp_string_new(name.c_str()),false);void* args[]={text.Get()};
  if(!Scalar<unsigned char>(api.has,source.Get(),args))return {};
  return Scalar<int>(api.propertyId,nullptr,args);
 };
 auto progress=property(profile->progress);
 if(!progress)return false;
 Dissolve d;d.profile=profile;d.keyword=std::move(keyword);d.progress=*progress;d.amount=initial;d.target=target;
 d.revision=RuntimeControls::revision;
 d.rulesRevision=RuntimeControls::dissolveRulesRevision;
 if(!profile->mask.empty()){
  auto mask=property(profile->mask);if(!mask)return false;
  d.mask=*mask;
 }
 for(const auto& [name,value]:profile->floats){auto id=property(name);if(!id)return false;d.floats.emplace_back(*id,value);}
 for(const auto& [name,value]:profile->colors){auto id=property(name);if(!id)return false;d.colors.emplace_back(*id,value);}
 if(profile->cutoff){
  if(!api.rendererBounds||!api.materialVector||!api.setVector||
     (!profile->cutoff->worldSpace&&(!RuntimeShapes::api.transform||!RuntimeShapes::api.localToWorld)))return false;
  auto position=property(profile->cutoff->position),direction=property(profile->cutoff->direction);
  if(!position||!direction)return false;
  d.cutoff=Dissolve::Cutoff{*position,*direction};
  if(!SampleCutoff(renderer,d))return false;
 }
 if(!profile->texture.empty()){
  if(!api.blockTexture||!api.texture)return false;
  const auto lease=RequestDissolveTexture(profile->texture);
  if(!lease)return false;
  d.texture=lease->source;
  if(lease->done&&!RuntimeShapes::Alive(d.texture.Get()))return false;
 }
 if(prior!=bound.end()&&prior->second.dissolve){
  CancelDissolve(renderer);
  prior=bound.find(renderer);
  current=Ref::Make(Call(api.sharedMaterial,renderer),false);
  if(!RuntimeShapes::Alive(current.Get())||
     (prior==bound.end()?current.Get()!=source.Get():!IsBaseSlot(prior->second,current.Get())))return false;
 }
 if(prior==bound.end()){
  Bound b;b.renderer=Ref::Make(renderer,true);b.mesh=Ref::Make(mesh,false);
  b.visibilityOwner=Ref::Make(visibilityOwner,true);
  b.baseline=Block();b.work=Block();b.sourceMaterial=source;
  if(!visibilityOwner)RememberSourceMaterial(renderer,source);
  b.package=spec.package;b.marker=spec.marker;b.material=spec.material;b.definitionRevision=RuntimeControls::revision;
  b.transient=true;prior=bound.emplace(renderer,std::move(b)).first;
  unityThread.store(GetCurrentThreadId(),std::memory_order_relaxed);hasBindings.store(true,std::memory_order_relaxed);
 }
 auto& b=prior->second;
 if(b.mesh.Get()!=mesh||b.renderer.Get()!=renderer||b.suspended||b.retiring)return false;
 b.definitionRevision=RuntimeControls::revision;
 dissolving.insert(renderer);b.dissolve=std::move(d);
 if(!b.dissolve->WaitingForMask()){
  WriteDissolve(b,current.Get());
  Log("[LUA-DISSOLVE] package=%s part=%s renderer=%p target=%d keyword=%s seconds=%.3f",spec.package.c_str(),
      spec.part.c_str(),renderer,int(target),profile->keyword.c_str(),profile->seconds);
 }
 return true;
}
bool CanRenderDissolve(void* renderer){
 const auto& shapes=RuntimeShapes::api;
 if(shapes.forceRenderingOff&&Scalar<unsigned char>(shapes.forceRenderingOff,renderer))return false;
 if(!shapes.rendererGameObject||!shapes.activeInHierarchy)return true;
 // An incoming part may have Renderer.enabled=false due to its author state.
 // Only native hierarchy and force-off state can rule it out here.
 auto object=Call(shapes.rendererGameObject,renderer);
 return object&&Scalar<unsigned char>(shapes.activeInHierarchy,object)!=0;
}
bool BeginDissolve(void* renderer,void* mesh,const RuntimeControls::Spec& spec,float previous,bool target,
    const std::shared_ptr<const RuntimeControls::DissolveProfiles>& profiles,void* visibility,void* owner) try {
 if(!enabled||!api.keywordOn||!api.keywordOff||!api.keywordEnabled||!api.keywordIndex||!api.keywordCount||
    !FullResourceReload::api.shader||!api.shadowMode||
    !originalSetMaterial||!originalSetMaterialArray)return false;
 if(profiles&&!profiles->empty()&&
    (dissolving.size()<64||dissolving.count(renderer))&&CanRenderDissolve(renderer)&&
    RuntimeShapes::ModelRendered(visibility)&&Scalar<int>(api.shadowMode,renderer)!=3){
  auto prior=bound.find(renderer);
  const float initial=prior!=bound.end()&&prior->second.dissolve&&
      prior->second.dissolve->revision==RuntimeControls::revision?prior->second.dissolve->amount:float(previous);
  auto current=Ref::Make(Call(api.sharedMaterial,renderer),false);
  if(RuntimeShapes::Alive(current.Get())&&(prior==bound.end()||IsBaseSlot(prior->second,current.Get()))){
   const auto source=prior==bound.end()?current:prior->second.sourceMaterial;
   if(RuntimeShapes::Alive(source.Get())){
    const auto shader=Ref::Make(Call(FullResourceReload::api.shader,source.Get()),false);
    if(RuntimeShapes::Alive(shader.Get())){
      const auto name=String(Call(RuntimeShapes::api.name,shader.Get()));
      for(const auto& profile:*profiles)
       if(profile->shader==name&&RuntimeControls::DissolveProfileActive(profile)&&
          TryDissolve(renderer,mesh,spec,initial,target,profile,source,shader,current,owner))return dissolving.count(renderer)!=0;
    }
   }
  }
 }
 CancelDissolve(renderer);
 return false;
} catch(const std::exception& error){
 CancelDissolve(renderer);Log("[LUA-DISSOLVE-GAP] start=%s",error.what());
 return false;
}
void BeginDissolve(void* renderer,void* mesh,const RuntimeControls::Spec& spec,bool previous,bool target) {
 const auto entry=RuntimeControls::partTransitions.find({spec.package,spec.part});
 BeginDissolve(renderer,mesh,spec,float(previous),target,
   entry!=RuntimeControls::partTransitions.end()&&entry->second.visible==target?entry->second.profiles:nullptr,renderer);
}
void DissolveFrame(double elapsed){
 RuntimeControls::RefreshDissolveRules();
 const auto generation=RuntimeControls::revision;
 const auto rulesRevision=RuntimeControls::dissolveRulesRevision;
 if(!dissolveTextures.empty())try{UpdateDissolveTextures();}
 catch(const std::exception& error){Log("[LUA-DISSOLVE-GAP] texture=%s",error.what());}
 for(auto it=dissolving.begin();it!=dissolving.end();){
  auto renderer=*it++;
  auto material=bound.find(renderer);
  const bool switchOutput=material!=bound.end()&&bool(material->second.visibilityOwner.handle);
  const auto owner=switchOutput?material->second.visibilityOwner.Get():renderer;
  const bool outgoing=switchOutput&&owner!=renderer;
  auto shape=RuntimeShapes::bound.find(owner);
  if(material==bound.end()||shape==RuntimeShapes::bound.end()){
   CancelDissolve(renderer);continue;
  }
  auto& b=material->second;auto& state=shape->second;
  try{
   if(b.renderer.Get()!=renderer||!RuntimeShapes::Alive(renderer)){
    const bool retiresOutgoing=outgoing&&state.materialSwitch&&
      state.materialSwitch->outgoingRenderer.Get()==b.renderer.Get();
    CancelDissolve(renderer);
    if(retiresOutgoing)state.materialSwitch->outgoingMaterial.reset();
    continue;
   }
   if(!RuntimeControls::panel.modsHidden&&state.nativeEnabled&&b.dissolve&&b.dissolve->revision==generation&&
      (b.dissolve->rulesRevision==rulesRevision||RuntimeControls::DissolveProfileActive(b.dissolve->profile))&&
      (outgoing?(state.materialSwitch&&state.materialSwitch->outgoingRenderer.Get()==renderer&&
           state.materialSwitch->outgoingMaterial&&CanRenderDissolve(owner)&&
           RuntimeShapes::OwnsMesh(owner,RuntimeShapes::SourceMesh(owner),state.mesh.Get())):
           state.authorVisible==b.dissolve->target)&&
      RuntimeShapes::OwnsMesh(renderer,RuntimeShapes::SourceMesh(renderer),b.mesh.Get())){
    if(outgoing)RuntimeCharacterSurface::CopyPerDraw(owner,renderer);
    auto& d=*b.dissolve;
    d.rulesRevision=rulesRevision;
    const auto current=Call(api.sharedMaterial,renderer);
    if(IsBaseSlot(b,current)){
     if(d.WaitingForMask()){
      // A cold switch holds its prior visibility for up to 250 ms.
      const auto request=dissolveTextures.find(d.profile->texture);
      d.maskWait+=elapsed;
      if(d.maskWait<=.25&&request!=dissolveTextures.end()){
       if(!request->second.lease.done)continue;
       auto texture=request->second.lease.source;
       if(RuntimeShapes::Alive(texture.Get())&&SampleCutoff(renderer,d)){
        d.texture=std::move(texture);
        WriteDissolve(b,current);
        if(outgoing)RuntimeShapes::WriteEnabled(renderer,true);
        else RuntimeShapes::WriteVisibility(renderer,state);
        Log("[LUA-DISSOLVE] package=%s renderer=%p target=%d keyword=%s seconds=%.3f maskWaitMs=%.0f",
            b.package.c_str(),renderer,int(d.target),d.profile->keyword.c_str(),d.profile->seconds,d.maskWait*1000);
        continue;
       }
      }
     }else{
      const float step=float(std::min(1.0,elapsed/d.profile->seconds));
      d.amount=std::clamp(d.amount+(d.target?step:-step),0.f,1.f);
      if(d.amount!=float(d.target)&&SampleCutoff(renderer,d)){WriteDissolve(b,current);continue;}
     }
    }
   }
   if(outgoing&&state.materialSwitch)RuntimeShapes::StopSwitchOutgoing(renderer,state);
   else {
    CancelDissolve(renderer);
    if(RuntimeShapes::OwnsMesh(renderer,RuntimeShapes::SourceMesh(renderer),state.mesh.Get()))RuntimeShapes::WriteVisibility(renderer,state);
   }
  }catch(const std::exception& error){
   CancelDissolve(renderer);Log("[LUA-DISSOLVE-GAP] frame=%s",error.what());
   try{if(outgoing&&state.materialSwitch)RuntimeShapes::StopSwitchOutgoing(renderer,state);
       else if(state.renderer.Get()==renderer&&RuntimeShapes::Alive(renderer)&&
          RuntimeShapes::OwnsMesh(renderer,RuntimeShapes::SourceMesh(renderer),state.mesh.Get()))RuntimeShapes::WriteVisibility(renderer,state);}
   catch(const std::exception& restore){Log("[LUA-DISSOLVE-GAP] visibility=%s",restore.what());}
  }
 }
}
void Frame(){
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::MaterialFrame);
 if(!enabled)return;performance.hit=!bound.empty();
 if(revision!=RuntimeControls::revision){
  revision=RuntimeControls::revision;
  for(const auto& row:RuntimeShapes::bound){auto spec=RuntimeControls::specs.find(row.second.marker);if(spec!=RuntimeControls::specs.end()&&row.second.modelReady)Register(row.second.renderer.Get(),row.second.mesh.Get(),spec->second);}
 }
 const bool assigned=originalSetMaterial&&originalSetMaterialArray;
 for(auto it=bound.begin();it!=bound.end();){
  auto entry=it++;auto& b=entry->second;
  if(b.transient)continue;
  try{
   auto renderer=b.renderer.Get();
   if(!RuntimeShapes::Alive(renderer)){Forget(entry->first);continue;}
   if(b.definitionRevision!=revision){ClearDefinition(b);continue;}
   if((b.dissolve&&!b.dissolve->WaitingForMask())||b.properties.empty()||b.suspended||b.retiring)continue;
   const uint64_t curStateRev=(uint64_t(active.load(std::memory_order_relaxed))<<63)^RuntimeControls::StateRevision(b.package);
   const bool hasTween=!RuntimeControls::materialTweens.empty()&&RuntimeControls::materialTweens.count(b.package)!=0;
   if(assigned&&b.observed&&b.baseSlot&&!b.dissolve&&!hasTween&&b.lastCheckedStateRev==curStateRev)continue;
   if(!RuntimeShapes::OwnsMesh(renderer,RuntimeShapes::SourceMesh(renderer),b.mesh.Get())){
    if(b.installed)Stop(b);
    continue;
   }
   Observe(b);
   if(!b.baseSlot&&assigned)continue;
   auto samples=Current(b);
   if(samples.empty()){
    if(b.installed)Stop(b);
    else if(!assigned&&b.animatedMaterial.Get())RestoreMaterial(b,Call(api.sharedMaterial,renderer));
    b.lastCheckedStateRev=curStateRev;
    continue;
   }
   if(b.installed&&samples==b.lastValues&&assigned){b.lastCheckedStateRev=curStateRev;continue;}
   auto current=Call(api.sharedMaterial,renderer);
   if(b.installed&&samples==b.lastValues&&current==b.animatedMaterial.Get()){b.lastCheckedStateRev=curStateRev;continue;}
   if(!b.installed)Capture(b);
   else{
    originalSlot(renderer,b.baseEmpty?nullptr:b.baseline.Get(),authoredSlot);
    Read(b.baseEmpty?api.getGlobal:api.getSlot,renderer,b.work.Get());
   }
   Apply(b,current,std::move(samples));
   b.lastCheckedStateRev=curStateRev;
  }catch(const std::exception& e){Failed(b,"frame",e);}
 }
}
void Install(void** assemblies,size_t count){try{
 auto method=FullResourceReload::Method;auto renderer=FindClass("UnityEngine","Renderer",assemblies,count),material=FindClass("UnityEngine","Material",assemblies,count);api.blockClass=FindClass("UnityEngine","MaterialPropertyBlock",assemblies,count);Require(api.blockClass&&il2cpp_object_new,"material animation property block type missing");
 api.arraySet=Exact(FindClass("System","Array",assemblies,count),"SetValue",{"System.Object","System.Int32"},"System.Void",false);
 api.ctor=method(api.blockClass,".ctor",{},"System.Void",false);api.empty=Exact(api.blockClass,"get_isEmpty",{},"System.Boolean",false);
 api.copy=method(api.blockClass,"CopyFrom",{"UnityEngine.MaterialPropertyBlock"},"System.Void",false);
 api.clear=Exact(api.blockClass,"Clear",{},"System.Void",false);
 api.emptyIcall=(decltype(api.emptyIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::get_isEmpty()");
 if(!api.emptyIcall)api.emptyIcall=(decltype(api.emptyIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::get_isEmpty");
 Require(api.empty||api.emptyIcall,"material block emptiness engine binding absent");
 api.getSlot=method(renderer,"GetPropertyBlock",{"UnityEngine.MaterialPropertyBlock","System.Int32"},"System.Void",false);api.getGlobal=method(renderer,"GetPropertyBlock",{"UnityEngine.MaterialPropertyBlock"},"System.Void",false);
 api.materials=method(renderer,"get_sharedMaterials",{},"UnityEngine.Material[]",false);api.has=method(material,"HasProperty",{"System.String"},"System.Boolean",false);
 api.hasFloat=Exact(material,"HasFloat",{"System.Int32"},"System.Boolean",false);
 api.hasColor=Exact(material,"HasColor",{"System.Int32"},"System.Boolean",false);
 api.hasVector=Exact(material,"HasVector",{"System.Int32"},"System.Boolean",false);
 BindScopedMaterialTag(material);
 api.keywordOn=Exact(material,"EnableKeyword",{"System.String"},"System.Void",false);
 api.keywordOff=Exact(material,"DisableKeyword",{"System.String"},"System.Void",false);
 api.keywordEnabled=Exact(material,"IsKeywordEnabled",{"System.String"},"System.Boolean",false);
 auto shader=FindClass("UnityEngine","Shader",assemblies,count);
 if(auto keyword=FindClass("UnityEngine.Rendering","LocalKeyword",assemblies,count)){
  api.keywordIndex=Exact(keyword,"GetShaderKeywordIndex",{"UnityEngine.Shader","System.String"},"System.UInt32",true);
  api.keywordCount=Exact(keyword,"GetShaderKeywordCount",{"UnityEngine.Shader"},"System.UInt32",true);
 }
 api.shadowMode=Exact(renderer,"get_shadowCastingMode",{},"UnityEngine.Rendering.ShadowCastingMode",false);
 api.rendererBounds=Exact(renderer,"get_bounds",{},"UnityEngine.Bounds",false);
 auto go=FindClass("UnityEngine","GameObject",assemblies,count);
 api.setActive=Exact(go,"SetActive",{"System.Boolean"},"System.Void",false);
 api.getLayer=Exact(go,"get_layer",{},"System.Int32",false);
 api.setLayer=Exact(go,"set_layer",{"System.Int32"},"System.Void",false);
 api.texture=Exact(material,"SetTexture",{"System.Int32","UnityEngine.Texture"},"System.Void",false);
 api.blockTexture=Exact(api.blockClass,"SetTexture",{"System.Int32","UnityEngine.Texture"},"System.Void",false);
 if(auto texture=FindClass("UnityEngine","Texture2D",assemblies,count))dissolveTextureType=FullResourceReload::Type(texture);
 api.sharedMaterial=method(renderer,"get_sharedMaterial",{},"UnityEngine.Material",false);api.setSharedMaterial=method(renderer,"set_sharedMaterial",{"UnityEngine.Material"},"System.Void",false);
 auto unityObject=FindClass("UnityEngine","Object",assemblies,count);
 api.clone=method(unityObject,"Instantiate",{"UnityEngine.Object"},"UnityEngine.Object",true);
 api.getHideFlags=Exact(unityObject,"get_hideFlags",{},"UnityEngine.HideFlags",false);
 api.setHideFlags=Exact(unityObject,"set_hideFlags",{"UnityEngine.HideFlags"},"System.Void",false);
 api.copyMaterial=method(material,"CopyPropertiesFromMaterial",{"UnityEngine.Material"},"System.Void",false);
 api.materialFloat=method(material,"SetFloat",{"System.Int32","System.Single"},"System.Void",false);api.materialVector=method(material,"SetVector",{"System.Int32","UnityEngine.Vector4"},"System.Void",false);api.materialColor=method(material,"SetColor",{"System.Int32","UnityEngine.Color"},"System.Void",false);
 api.getMaterialVector=Exact(material,"GetVector",{"System.Int32"},"UnityEngine.Vector4",false);
 if(!api.getMaterialVector)api.getMaterialVector=Exact(material,"GetColorImpl",{"System.Int32"},"UnityEngine.Color",false);
 api.getMaterialColor=Exact(material,"GetColor",{"System.Int32"},"UnityEngine.Color",false);
 if(!api.getMaterialColor)api.getMaterialColor=Exact(material,"GetColorImpl",{"System.Int32"},"UnityEngine.Color",false);
 api.propertyId=method(shader,"PropertyToID",{"System.String"},"System.Int32",true);
 api.setFloat=method(api.blockClass,"SetFloat",{"System.Int32","System.Single"},"System.Void",false);api.setVector=method(api.blockClass,"SetVector",{"System.Int32","UnityEngine.Vector4"},"System.Void",false);api.setColor=method(api.blockClass,"SetColor",{"System.Int32","UnityEngine.Color"},"System.Void",false);
 api.getVector=Exact(api.blockClass,"GetVector",{"System.Int32"},"UnityEngine.Vector4",false);
 if(!api.getVector)api.getVector=Exact(api.blockClass,"GetVectorImpl",{"System.Int32"},"UnityEngine.Vector4",false);
 api.hasBlockVector=Exact(api.blockClass,"HasVector",{"System.Int32"},"System.Boolean",false);
 if(!api.hasBlockVector)api.hasBlockVector=Exact(api.blockClass,"HasVectorImpl",{"System.Int32"},"System.Boolean",false);
 api.hasBlockVectorIcall=(decltype(api.hasBlockVectorIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::HasVectorImpl(System.Int32)");
 if(!api.hasBlockVectorIcall)api.hasBlockVectorIcall=(decltype(api.hasBlockVectorIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::HasVectorImpl");
 auto slot=il2cpp_resolve_icall("UnityEngine.Renderer::Internal_SetPropertyBlockMaterialIndex"),global=il2cpp_resolve_icall("UnityEngine.Renderer::Internal_SetPropertyBlock");Require(slot&&global&&!installed.count(slot)&&!installed.count(global),"material animation native block setters unavailable");
 Require(Entry::InstallAddress(slot,"Renderer.Internal_SetPropertyBlockMaterialIndex",(void*)SetSlot,(void**)&originalSlot),"material slot override hook failed");
 Require(Entry::InstallAddress(global,"Renderer.Internal_SetPropertyBlock",(void*)SetGlobal,(void**)&originalGlobal),"material global override hook failed");revision=RuntimeControls::revision;
 auto getter=il2cpp_resolve_icall("UnityEngine.Renderer::Internal_GetPropertyBlockMaterialIndex");Require(getter&&!installed.count(getter),"material block native read binding unavailable");
 Require(Entry::InstallAddress(getter,"Renderer.Internal_GetPropertyBlockMaterialIndex",(void*)GetSlot,(void**)&originalGetSlot),"material block game read hook failed");enabled=true;
 auto nativeSet=il2cpp_resolve_icall("UnityEngine.Renderer::SetMaterial(UnityEngine.Material)");
 auto nativeArray=il2cpp_resolve_icall("UnityEngine.Renderer::SetMaterialArray(UnityEngine.Material[])");
 if(nativeSet)Entry::InstallAddress(nativeSet,"Renderer.SetMaterial",(void*)SetMaterial,(void**)&originalSetMaterial);
 if(nativeArray)Entry::InstallAddress(nativeArray,"Renderer.SetMaterialArray",(void*)SetMaterialArray,(void**)&originalSetMaterialArray);
 Log("[MATERIAL-ANIMATION-READY] rendererSlotOwnership=1 gameBlockPreserved=1 slotAssignments=%d arrayAssignments=%d scopedMaterialTag=%d workerUnityCalls=0",int(originalSetMaterial!=nullptr),int(originalSetMaterialArray!=nullptr),int(api.getTag!=nullptr));
 Log("[LUA-DISSOLVE-READY] keywordValidation=%d directionalCutoff=%d modelVisibility=%d",
     int(api.keywordIndex&&api.keywordCount),int(api.rendererBounds&&api.materialVector&&api.setVector),
     int(RuntimeShapes::api.rendererVisible||RuntimeShapes::api.rendererVisibleIcall));
 }catch(const std::exception& e){enabled=false;Log("[MATERIAL-ANIMATION-GAP] install=%s existingModStartupPreserved=1",e.what());}}
}
