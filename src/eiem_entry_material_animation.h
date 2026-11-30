#pragma once
// Included in Entry after RuntimeShapes and native owner helpers.
namespace RuntimeMaterials {
using RuntimeShapes::Ref;using RuntimeShapes::Call;using RuntimeShapes::Scalar;
using Components=std::array<float,4>;
using Samples=std::map<std::string,double>;
constexpr int authoredSlot=0; // PFB assembly places each authored Part's material in its own Renderer's first slot.
struct Api {void *blockClass=nullptr,*ctor=nullptr,*copy=nullptr,*getSlot=nullptr,*getGlobal=nullptr,*empty=nullptr,*propertyId=nullptr,*has=nullptr,*materials=nullptr,*setFloat=nullptr,*setVector=nullptr,*setColor=nullptr,*getVector=nullptr;
 void *clone=nullptr,*sharedMaterial=nullptr,*setSharedMaterial=nullptr,*materialFloat=nullptr,*materialVector=nullptr,*materialColor=nullptr,*getMaterialVector=nullptr;
 void *getMaterialColor=nullptr,*hasBlockVector=nullptr,*getTag=nullptr,*copyMaterial=nullptr,*arraySet=nullptr;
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
struct Property {std::string kind,name;int id=0;std::map<unsigned,std::string> channels;};
struct Bound {
 Ref renderer,mesh,baseline,work,sourceMaterial,animatedMaterial;
 std::string package,marker,material;
 std::vector<Property> properties;
 Samples lastValues;
 std::vector<std::shared_ptr<EiemAnimationSamples::Owner>> sampleOwners;
 uint64_t definitionRevision=0;
 bool installed=false,baseEmpty=true,baseSlot=true,suspended=false,retiring=false;
 ULONGLONG observeAt=0;
 bool observed=false;
};
std::map<void*,Bound> bound;bool enabled=false;uint64_t revision=0;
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
void RestoreMaterial(Bound& b,void* current){
 if(current&&current==b.animatedMaterial.Get())Assign(b,b.sourceMaterial.Get());
}
void Stop(Bound& b){
 if(!RuntimeShapes::Alive(b.renderer.Get()))return;
 RestoreBlock(b);
 if(b.animatedMaterial.Get())RestoreMaterial(b,Call(api.sharedMaterial,b.renderer.Get()));
 b.lastValues.clear();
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
   for(size_t i=0;i<materials.size();++i)if(materials[i]==instance){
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
 if(!copy){
  void* args[]={source};auto clone=Ref::Make(Call(api.clone,nullptr,args),false);
  Require(RuntimeShapes::Alive(clone.Get())&&clone.Get()!=source,"animated Material clone failed");
  b.animatedMaterial=std::move(clone);copy=b.animatedMaterial.Get();
 }else if(!b.installed||!std::all_of(b.lastValues.begin(),b.lastValues.end(),[&](const auto& previous){return samples.count(previous.first)!=0;})){
  void* args[]={source};Call(api.copyMaterial,copy,args);
 }
 if(current!=copy)Assign(b,copy);
}
bool HasBlockComponents(void* block,int id,const Components& values){
 void* key[]={&id};
 if(api.hasBlockVector)return Scalar<unsigned char>(api.hasBlockVector,block,key)!=0;
 if(api.hasBlockVectorIcall)return api.hasBlockVectorIcall(block,id);
 // Some player builds strip both presence APIs. GetVector returns zero for
 // absent fields, so only nonzero vectors can be distinguished from absence.
 return std::any_of(values.begin(),values.end(),[](float value){return value!=0;});
}
Samples Current(const Bound& b){
 Samples samples;
 if(active&&!b.suspended&&!b.retiring&&b.definitionRevision==RuntimeControls::revision)
 for(const auto& property:b.properties)for(const auto& channel:property.channels){
  double value=0;if(Channel(b.package,channel.second,value))samples.emplace(channel.second,value);
 }
 return samples;
}
void Values(Bound& b,const Samples& samples){
 for(const auto& property:b.properties){
  Components values{};unsigned changed=0;
  for(const auto& c:property.channels){
    auto sample=samples.find(c.second);if(sample==samples.end())continue;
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
void Capture(Bound& b){Read(api.getSlot,b.renderer.Get(),b.baseline.Get());b.baseEmpty=api.empty?Scalar<unsigned char>(api.empty,b.baseline.Get())!=0:api.emptyIcall(b.baseline.Get());Read(b.baseEmpty?api.getGlobal:api.getSlot,b.renderer.Get(),b.work.Get());}
void Apply(Bound& b,void* current,Samples samples){
 b.baseSlot=IsBaseSlot(b,current);
 if(!b.baseSlot||samples.empty()){
  RestoreBlock(b);
  RestoreMaterial(b,current);
  b.lastValues.clear();
  return;
 }
 PrepareMaterial(b,current,samples);
 Values(b,samples);
 originalSlot(b.renderer.Get(),b.work.Get(),authoredSlot);
 b.installed=true;b.lastValues=std::move(samples);
}
// One bounded readback after binding distinguishes an inactive sample source
// from an applied vector. Never sample/read Unity properties on a worker.
void Observe(Bound& b){if(b.observed||GetTickCount64()<b.observeAt)return;b.observed=true;
 auto player=RuntimeControls::animations.find(b.package);Log("[MATERIAL-ANIMATION-STATE] package=%s renderer=%p installed=%d sampleOwners=%zu outputs=%zu",b.package.c_str(),b.renderer.Get(),int(b.installed),b.sampleOwners.size(),player==RuntimeControls::animations.end()?0:player->second.output.size());
 if(!b.installed||!api.getVector)return;auto readback=Block();originalGetSlot(b.renderer.Get(),readback.Get(),authoredSlot);
 for(const auto& p:b.properties)if(p.kind=="VECTOR"){void* args[]={const_cast<int*>(&p.id)};auto actual=Scalar<std::array<float,4>>(api.getVector,readback.Get(),args);std::array<double,4> wanted{};for(const auto& c:p.channels)Channel(b.package,c.second,wanted[c.first]);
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
  auto samples=IsBaseSlot(*b,current)&&RuntimeShapes::SourceMesh(renderer)==b->mesh.Get()?Current(*b):Samples{};
  if(!samples.empty())Capture(*b);
  Apply(*b,current,std::move(samples));
 }catch(const std::exception& e){Failed(*b,"materials",e);}
}
void SetMaterial(void* renderer,void* material){SetMaterials(renderer,material,originalSetMaterial);}
void SetMaterialArray(void* renderer,void* materials){SetMaterials(renderer,materials,originalSetMaterialArray);}

// Keep the most recent native block and only overlay the author's channels.
void SetSlot(void* renderer,void* block,int slot){
 originalSlot(renderer,block,slot);
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::MaterialSlot);
 auto b=slot==authoredSlot?Find(renderer):nullptr;
 if(!b||!b->installed)return;
 performance.hit=true;
 try{Capture(*b);Apply(*b,Call(api.sharedMaterial,renderer),Current(*b));}
 catch(const std::exception& e){Failed(*b,"gameSlot",e);}
}
void SetGlobal(void* renderer,void* block){
 originalGlobal(renderer,block);
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::MaterialGlobal);
 auto b=Find(renderer);
 if(!b||!b->installed||!b->baseEmpty)return;
 performance.hit=true;
 try{Read(api.getGlobal,renderer,b->work.Get());Apply(*b,Call(api.sharedMaterial,renderer),Current(*b));}
 catch(const std::exception& e){Failed(*b,"gameGlobal",e);}
}
void GetSlot(void* renderer,void* block,int slot){originalGetSlot(renderer,block,slot);EiemLoadPerformance::Scope performance(EiemLoadPerformance::MaterialRead);auto b=internalRead||slot!=authoredSlot?nullptr:Find(renderer);if(!b||!b->installed)return;performance.hit=true;
 try{void* args[]={b->baseline.Get()};Call(api.copy,block,args);}catch(const std::exception& e){Log("[MATERIAL-ANIMATION-GAP] gameRead=%s",e.what());}}
void Forget(void* renderer){
 auto it=bound.find(renderer);
 if(it==bound.end())return;
 if(releaseDepth){
  if(!it->second.retiring)releasedRenderers.push_back(renderer);
  it->second.retiring=true;
  try{Stop(it->second);}catch(const std::exception& e){Failed(it->second,"release",e);}
  return;
 }
 Retire(it->second);
 bound.erase(it);hasBindings.store(!bound.empty(),std::memory_order_relaxed);
}
ReleaseScope::ReleaseScope(){++releaseDepth;}
ReleaseScope::~ReleaseScope(){
 if(--releaseDepth)return;
 for(auto renderer:releasedRenderers)Forget(renderer);
 releasedRenderers.clear();
}
void Suspend(void* renderer){
 auto b=Find(renderer);
 if(!b)return;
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
  for(const auto& property:properties)for(const auto& channel:property.channels)consumes|=clip.second.tracks.count(channel.second)!=0;
  auto source=clip.second.sampleSource;if(consumes&&source&&source->activity&&activities.insert(source->activity.get()).second)owners.push_back(std::make_shared<EiemAnimationSamples::Owner>(source->activity));}
 if(properties.empty())Stop(b);else RestoreBlock(b);
 b.properties=std::move(properties);b.sampleOwners=std::move(owners);b.definitionRevision=RuntimeControls::revision;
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
 std::map<std::string,Property> properties;for(const auto& row:owner->materialTracks)if(row.second.material==spec.material){const auto& t=row.second;auto& property=properties[t.property];Require(property.kind.empty()||property.kind==t.kind,"material animated property type differs");property.kind=t.kind;property.name=t.property;Require(property.channels.emplace(t.component,row.first).second,"material animated component duplicate");}
 if(prior!=bound.end()){
  auto& b=prior->second;
  Define(b,*owner,Describe(b.sourceMaterial.Get(),std::move(properties),spec.part));return;
 }
 if(properties.empty())return;performance.hit=true;
 auto source=Ref::Make(Call(api.sharedMaterial,renderer),false);
 Require(RuntimeShapes::Alive(source.Get()),"material animation requires a live material in the assembled slot");
 if(spec.scopedMaterial){
   auto key=Ref::Make(il2cpp_string_new(EiemDemandMaterialAssembly::scopedMaterialTag),false);
   auto fallback=Ref::Make(il2cpp_string_new(""),false);
   bool searchFallbacks=false;
   void* args[]={key.Get(),&searchFallbacks,fallback.Get()};
   if(!api.getTag||String(Call(api.getTag,source.Get(),args))!="1")return;
 }
 auto definition=Describe(source.Get(),std::move(properties),spec.part);
 if(definition.empty())return;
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
  try{
   auto renderer=b.renderer.Get();
   if(!RuntimeShapes::Alive(renderer)){Forget(entry->first);continue;}
   if(b.definitionRevision!=revision){ClearDefinition(b);continue;}
   if(b.properties.empty()||b.suspended||b.retiring)continue;
   if(RuntimeShapes::SourceMesh(renderer)!=b.mesh.Get()){
    if(b.installed)Stop(b);
    continue;
   }
   Observe(b);
   if(!b.baseSlot&&assigned)continue;
   auto samples=Current(b);
   if(samples.empty()){
    if(b.installed)Stop(b);
    else if(!assigned&&b.animatedMaterial.Get())RestoreMaterial(b,Call(api.sharedMaterial,renderer));
    continue;
   }
   if(b.installed&&samples==b.lastValues&&assigned)continue;
   auto current=Call(api.sharedMaterial,renderer);
   if(b.installed&&samples==b.lastValues&&current==b.animatedMaterial.Get())continue;
   if(!b.installed)Capture(b);
   else{
    originalSlot(renderer,b.baseEmpty?nullptr:b.baseline.Get(),authoredSlot);
    Read(b.baseEmpty?api.getGlobal:api.getSlot,renderer,b.work.Get());
   }
   Apply(b,current,std::move(samples));
  }catch(const std::exception& e){Failed(b,"frame",e);}
 }
}
void Install(void** assemblies,size_t count){try{
 auto method=FullResourceReload::Method;auto renderer=FindClass("UnityEngine","Renderer",assemblies,count),material=FindClass("UnityEngine","Material",assemblies,count);api.blockClass=FindClass("UnityEngine","MaterialPropertyBlock",assemblies,count);Require(api.blockClass&&il2cpp_object_new,"material animation property block type missing");
 api.arraySet=Exact(FindClass("System","Array",assemblies,count),"SetValue",{"System.Object","System.Int32"},"System.Void",false);
 api.ctor=method(api.blockClass,".ctor",{},"System.Void",false);api.empty=Exact(api.blockClass,"get_isEmpty",{},"System.Boolean",false);
 api.copy=method(api.blockClass,"CopyFrom",{"UnityEngine.MaterialPropertyBlock"},"System.Void",false);
 if(!api.empty)api.emptyIcall=(decltype(api.emptyIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::get_isEmpty");
 Require(api.empty||api.emptyIcall,"material block emptiness engine binding absent");
 api.getSlot=method(renderer,"GetPropertyBlock",{"UnityEngine.MaterialPropertyBlock","System.Int32"},"System.Void",false);api.getGlobal=method(renderer,"GetPropertyBlock",{"UnityEngine.MaterialPropertyBlock"},"System.Void",false);
 api.materials=method(renderer,"get_sharedMaterials",{},"UnityEngine.Material[]",false);api.has=method(material,"HasProperty",{"System.String"},"System.Boolean",false);
 api.getTag=Exact(material,"GetTag",{"System.String","System.Boolean","System.String"},"System.String",false);
 api.sharedMaterial=method(renderer,"get_sharedMaterial",{},"UnityEngine.Material",false);api.setSharedMaterial=method(renderer,"set_sharedMaterial",{"UnityEngine.Material"},"System.Void",false);
 api.clone=method(FindClass("UnityEngine","Object",assemblies,count),"Instantiate",{"UnityEngine.Object"},"UnityEngine.Object",true);
 api.copyMaterial=method(material,"CopyPropertiesFromMaterial",{"UnityEngine.Material"},"System.Void",false);
 api.materialFloat=method(material,"SetFloat",{"System.Int32","System.Single"},"System.Void",false);api.materialVector=method(material,"SetVector",{"System.Int32","UnityEngine.Vector4"},"System.Void",false);api.materialColor=method(material,"SetColor",{"System.Int32","UnityEngine.Color"},"System.Void",false);
 api.getMaterialVector=Exact(material,"GetVector",{"System.Int32"},"UnityEngine.Vector4",false);
 if(!api.getMaterialVector)api.getMaterialVector=Exact(material,"GetColorImpl",{"System.Int32"},"UnityEngine.Color",false);
 api.getMaterialColor=Exact(material,"GetColor",{"System.Int32"},"UnityEngine.Color",false);
 if(!api.getMaterialColor)api.getMaterialColor=Exact(material,"GetColorImpl",{"System.Int32"},"UnityEngine.Color",false);
 api.propertyId=method(FindClass("UnityEngine","Shader",assemblies,count),"PropertyToID",{"System.String"},"System.Int32",true);
 api.setFloat=method(api.blockClass,"SetFloat",{"System.Int32","System.Single"},"System.Void",false);api.setVector=method(api.blockClass,"SetVector",{"System.Int32","UnityEngine.Vector4"},"System.Void",false);api.setColor=method(api.blockClass,"SetColor",{"System.Int32","UnityEngine.Color"},"System.Void",false);
 api.getVector=Exact(api.blockClass,"GetVector",{"System.Int32"},"UnityEngine.Vector4",false);
 if(!api.getVector)api.getVector=Exact(api.blockClass,"GetVectorImpl",{"System.Int32"},"UnityEngine.Vector4",false);
 api.hasBlockVector=Exact(api.blockClass,"HasVector",{"System.Int32"},"System.Boolean",false);
 if(!api.hasBlockVector)api.hasBlockVector=Exact(api.blockClass,"HasVectorImpl",{"System.Int32"},"System.Boolean",false);
 if(!api.hasBlockVector)api.hasBlockVectorIcall=(decltype(api.hasBlockVectorIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::HasVectorImpl(System.Int32)");
 if(!api.hasBlockVector&&!api.hasBlockVectorIcall)api.hasBlockVectorIcall=(decltype(api.hasBlockVectorIcall))il2cpp_resolve_icall("UnityEngine.MaterialPropertyBlock::HasVectorImpl");
 auto slot=il2cpp_resolve_icall("UnityEngine.Renderer::Internal_SetPropertyBlockMaterialIndex"),global=il2cpp_resolve_icall("UnityEngine.Renderer::Internal_SetPropertyBlock");Require(slot&&global&&!installed.count(slot)&&!installed.count(global),"material animation native block setters unavailable");
 Require(Entry::InstallAddress(slot,"Renderer.Internal_SetPropertyBlockMaterialIndex",(void*)SetSlot,(void**)&originalSlot),"material slot override hook failed");
 Require(Entry::InstallAddress(global,"Renderer.Internal_SetPropertyBlock",(void*)SetGlobal,(void**)&originalGlobal),"material global override hook failed");revision=RuntimeControls::revision;
 auto getter=il2cpp_resolve_icall("UnityEngine.Renderer::Internal_GetPropertyBlockMaterialIndex");Require(getter&&!installed.count(getter),"material block native read binding unavailable");
 Require(Entry::InstallAddress(getter,"Renderer.Internal_GetPropertyBlockMaterialIndex",(void*)GetSlot,(void**)&originalGetSlot),"material block game read hook failed");enabled=true;
 auto nativeSet=il2cpp_resolve_icall("UnityEngine.Renderer::SetMaterial(UnityEngine.Material)");
 auto nativeArray=il2cpp_resolve_icall("UnityEngine.Renderer::SetMaterialArray(UnityEngine.Material[])");
 if(nativeSet)Entry::InstallAddress(nativeSet,"Renderer.SetMaterial",(void*)SetMaterial,(void**)&originalSetMaterial);
 if(nativeArray)Entry::InstallAddress(nativeArray,"Renderer.SetMaterialArray",(void*)SetMaterialArray,(void**)&originalSetMaterialArray);
 Log("[MATERIAL-ANIMATION-READY] rendererSlotOwnership=1 gameBlockPreserved=1 slotAssignments=%d arrayAssignments=%d workerUnityCalls=0",int(originalSetMaterial!=nullptr),int(originalSetMaterialArray!=nullptr));
 }catch(const std::exception& e){enabled=false;Log("[MATERIAL-ANIMATION-GAP] install=%s existingModStartupPreserved=1",e.what());}}
}
