#pragma once

namespace RuntimeMaterialOverrides {
using RuntimeMaterials::Call;
using RuntimeMaterials::Ref;
using RuntimeMaterials::Scalar;
using RuntimeMaterials::api;
using Rule=EiemControlRenderRules::MaterialOverride;

struct Property {int id;size_t rule;};
struct Slot {
  Ref baseline,work;
  bool useGlobal=false;
  bool installed=false;
  std::vector<Property> properties;
};
struct Renderer {
  Ref object;
  std::string mesh,sourceMesh;
  std::set<std::string> paths;
  std::map<int,Slot> slots;
};
struct Root {
  Ref object;
  std::vector<Ref> renderers;
};
std::unordered_map<void*,Root> roots;
std::unordered_map<void*,Renderer> renderers;
std::atomic<DWORD> gameThread{0};
uint64_t ruleRevision=0,ownerRevision=0,cloneRevision=0,controlRevision=0;
std::set<void*> dirtyRenderers;
std::vector<Rule> appliedRules;
bool SameTarget(const Rule& left,const Rule& right){
  return std::tie(left.shader,left.mesh,left.path,left.property,left.kind)==
    std::tie(right.shader,right.mesh,right.path,right.property,right.kind);
}

Renderer* Find(void* object){
  if(gameThread.load(std::memory_order_relaxed)!=GetCurrentThreadId())return nullptr;
  auto row=renderers.find(object);
  return row==renderers.end()||row->second.object.Get()!=object?nullptr:&row->second;
}
void Render(void* renderer,int index,Slot& slot){
  if(slot.useGlobal){
    void* args[]={slot.work.Get()};Call(api.getGlobal,renderer,args);
  }else{
    void* args[]={slot.baseline.Get()};Call(api.copy,slot.work.Get(),args);
  }
  for(auto& property:slot.properties){
    auto& rule=appliedRules.at(property.rule);
    void* args[]={&property.id,rule.values.data()};
    const auto setter=rule.kind==Rule::Float?api.setFloat:rule.kind==Rule::Color?api.setColor:api.setVector;
    Call(setter,slot.work.Get(),args);
  }
  RuntimeMaterials::originalSlot(renderer,slot.work.Get(),index);
  slot.installed=true;
}
void Restore(void* renderer,Renderer& owner){
  if(owner.object.Get()==renderer&&RuntimeShapes::Alive(renderer))
    for(const auto& [index,slot]:owner.slots)if(slot.installed)
      RuntimeMaterials::originalSlot(renderer,slot.useGlobal?nullptr:slot.baseline.Get(),index);
  owner.slots.clear();
}
void Write(void* renderer,void* block,int index){
  auto owner=Find(renderer);
  if(owner){
    auto found=owner->slots.find(index);
    if(found!=owner->slots.end())try{
      auto& slot=found->second;
      if(block){void* args[]={block};Call(api.copy,slot.baseline.Get(),args);}
      else if(api.clear)Call(api.clear,slot.baseline.Get());
      else slot.baseline=RuntimeMaterials::Block();
      slot.useGlobal=!block||(api.empty?Scalar<unsigned char>(api.empty,block)!=0:api.emptyIcall(block));
      Render(renderer,index,slot);
      return;
    }catch(const std::exception& error){
      owner->slots.erase(found);
      Log("[MATERIAL-OVERRIDE-GAP] write=%s",error.what());
    }
  }
  RuntimeMaterials::originalSlot(renderer,block,index);
}
bool Read(void* renderer,void* block,int index){
  auto owner=Find(renderer);
  if(!owner||!block)return false;
  auto found=owner->slots.find(index);
  if(found==owner->slots.end())return false;
  try{
    void* args[]={found->second.baseline.Get()};Call(api.copy,block,args);
    return true;
  }catch(const std::exception& error){Log("[MATERIAL-OVERRIDE-GAP] read=%s",error.what());return false;}
}
void GlobalChanged(void* renderer){
  if(auto owner=Find(renderer))for(auto it=owner->slots.begin();it!=owner->slots.end();){
    auto current=it++;
    if(!current->second.useGlobal)continue;
    try{Render(renderer,current->first,current->second);}
    catch(const std::exception& error){
      RuntimeMaterials::originalSlot(renderer,nullptr,current->first);owner->slots.erase(current);
      Log("[MATERIAL-OVERRIDE-GAP] global=%s",error.what());
    }
  }
}
void BeforeMaterials(void* renderer){
  try{if(auto owner=Find(renderer))Restore(renderer,*owner);}
  catch(const std::exception& error){Log("[MATERIAL-OVERRIDE-GAP] restore=%s",error.what());}
}
void MaterialsChanged(void* renderer){
  try{if(Find(renderer))dirtyRenderers.insert(renderer);}
  catch(const std::exception& error){Log("[MATERIAL-OVERRIDE-GAP] materials=%s",error.what());}
}
bool MatchesMesh(const Rule& rule,const Renderer& renderer){
  return (rule.mesh.empty()||rule.mesh==renderer.mesh||rule.mesh==renderer.sourceMesh)&&
    (rule.path.empty()||renderer.paths.count(rule.path)!=0);
}
void Configure(void* renderer,Renderer& owner,const std::vector<Rule>& rules){
  const auto mesh=RuntimeShapes::SourceMesh(renderer);
  owner.mesh=RuntimeShapes::Alive(mesh)?String(Call(RuntimeShapes::api.name,mesh)):std::string();
  owner.sourceMesh.clear();
  auto source=RuntimeControls::specs.find(owner.mesh);
  if(source!=RuntimeControls::specs.end())owner.sourceMesh=source->second.target.asset;
  if(std::none_of(rules.begin(),rules.end(),[&](const auto& rule){return MatchesMesh(rule,owner);}))return;
  if(api.shadowMode&&Scalar<int>(api.shadowMode,renderer)==3)return;
  auto materials=Ref::Make(Call(api.materials,renderer),false);
  if(!materials.Get())return;
  auto slots=FullResourceReload::ReferenceArray(materials.Get());
  for(size_t i=0;i<slots.size();++i){
    auto material=slots[i];
    if(!RuntimeShapes::Alive(material))continue;
    auto shader=Ref::Make(Call(FullResourceReload::api.shader,material),false);
    if(!RuntimeShapes::Alive(shader.Get()))continue;
    const auto name=String(Call(RuntimeShapes::api.name,shader.Get()));
    std::vector<Property> properties;
    std::set<std::string> used;
    for(const auto& rule:rules){
      if(rule.shader!=name||!MatchesMesh(rule,owner)||used.count(rule.property))continue;
      auto key=Ref::Make(il2cpp_string_new(rule.property.c_str()),false);
      void* args[]={key.Get()};
      if(!Scalar<unsigned char>(api.has,material,args))continue;
      int id=Scalar<int>(api.propertyId,nullptr,args);
      const auto has=rule.kind==Rule::Float?api.hasFloat:rule.kind==Rule::Color?api.hasColor:api.hasVector;
      void* typedArgs[]={&id};
      if(has&&!Scalar<unsigned char>(has,material,typedArgs))continue;
      properties.push_back({id,size_t(&rule-rules.data())});
      used.insert(rule.property);
    }
    if(properties.empty())continue;
    const auto index=static_cast<int>(i);
    Slot slot{RuntimeMaterials::Block(),RuntimeMaterials::Block(),false,false,std::move(properties)};
    RuntimeMaterials::originalGetSlot(renderer,slot.baseline.Get(),index);
    slot.useGlobal=api.empty?Scalar<unsigned char>(api.empty,slot.baseline.Get())!=0:api.emptyIcall(slot.baseline.Get());
    auto& output=owner.slots.emplace(index,std::move(slot)).first->second;
    Render(renderer,index,output);
  }
}
void Frame() noexcept {
  using namespace RuntimeControls;
  namespace R=FullResourceReload;
  if(!RuntimeMaterials::enabled||!R::api.shader)return;
  if(materialOverrides.empty()&&renderers.empty()){
    if(!appliedRules.empty()){appliedRules.clear();roots.clear();dirtyRenderers.clear();}
    return;
  }
  const bool ownersChanged=ownerRevision!=R::ownerRevision||cloneRevision!=R::materialCloneRevision;
  const bool controlsChanged=controlRevision!=revision;
  if(ruleRevision==materialOverrideRevision&&!ownersChanged&&!controlsChanged&&dirtyRenderers.empty())return;
  gameThread.store(GetCurrentThreadId(),std::memory_order_relaxed);
  try{
    const bool sameTargets=!controlsChanged&&std::equal(appliedRules.begin(),appliedRules.end(),
      materialOverrides.begin(),materialOverrides.end(),SameTarget);
    const bool changedValues=ruleRevision!=materialOverrideRevision;
    ruleRevision=materialOverrideRevision;ownerRevision=R::ownerRevision;cloneRevision=R::materialCloneRevision;controlRevision=revision;
    appliedRules=materialOverrides;
    const auto reconfigure=[&](void* object,Renderer& owner){
      try{Restore(object,owner);Configure(object,owner,appliedRules);}
      catch(const std::exception& error){Restore(object,owner);Log("[MATERIAL-OVERRIDE-GAP] renderer=%s",error.what());}
    };
    if(sameTargets&&!ownersChanged){
      if(changedValues)for(auto& [object,owner]:renderers)
        if(!dirtyRenderers.count(object)&&owner.object.Get()==object&&RuntimeShapes::Alive(object))
          for(auto& [index,slot]:owner.slots)Render(object,index,slot);
      for(auto object:dirtyRenderers)if(auto owner=Find(object);owner&&RuntimeShapes::Alive(object))reconfigure(object,*owner);
      dirtyRenderers.clear();
      return;
    }
    if(materialOverrides.empty()){
      for(auto& [object,owner]:renderers)Restore(object,owner);
      renderers.clear();roots.clear();dirtyRenderers.clear();return;
    }
    struct Owner {Ref root;std::set<std::string> paths;};
    std::unordered_map<void*,Owner> owners;
    const auto add=[&](const Ref& ref,const std::string& path){
      auto root=ref.Get();
      if(!RuntimeShapes::Alive(root))return;
      auto& owner=owners.try_emplace(root,Owner{ref,{}}).first->second;
      if(!path.empty())owner.paths.insert(R::NormalizeAssetPath(path));
    };
    for(const auto& [key,part]:R::liveParts)if(part.part.Get())add(part.root,part.path);
    for(const auto& [key,model]:R::liveUIModels)if(model.loader.Get())add(model.root,model.path);
    for(const auto& [key,clone]:R::liveControlledClones)add(clone.root,clone.path);
    for(const auto& [key,clone]:R::liveMaterialClones)add(clone.root,clone.path);
    for(const auto& [key,model]:R::liveHelperModels)if(model.helper.Get())add(model.root,{});
    for(auto it=roots.begin();it!=roots.end();)
      if(!owners.count(it->first))it=roots.erase(it);else ++it;
    std::unordered_map<void*,Renderer> wanted;
    for(const auto& [root,owner]:owners){
      auto found=roots.find(root);
      if(found==roots.end()||found->second.object.Get()!=root){
        Root candidate{owner.root,{}};
        for(const auto& component:R::Components(root)){
          auto object=component.Get();
          if(RuntimeShapes::Alive(object)&&RuntimeShapes::RendererKind(object))
            candidate.renderers.push_back(Ref::Make(object,true));
        }
        found=roots.insert_or_assign(root,std::move(candidate)).first;
      }
      for(const auto& component:found->second.renderers){
        auto object=component.Get();
        if(!RuntimeShapes::Alive(object))continue;
        auto& entry=wanted.try_emplace(object,Renderer{component,{},{},{},{}}).first->second;
        entry.paths.insert(owner.paths.begin(),owner.paths.end());
      }
    }
    for(auto it=renderers.begin();it!=renderers.end();){
      auto& [object,owner]=*it;
      auto found=wanted.find(object);
      if(found==wanted.end()||owner.object.Get()!=object){
        Restore(object,owner);it=renderers.erase(it);continue;
      }
      if(!sameTargets||owner.paths!=found->second.paths||dirtyRenderers.count(object)){
        owner.paths=std::move(found->second.paths);reconfigure(object,owner);
      }else if(changedValues){
        for(auto& [index,slot]:owner.slots)Render(object,index,slot);
      }
      wanted.erase(found);++it;
    }
    while(!wanted.empty()){
      auto inserted=renderers.insert(wanted.extract(wanted.begin())).position;
      reconfigure(inserted->first,inserted->second);
    }
    dirtyRenderers.clear();
  }catch(const std::exception& error){
    for(auto& [object,owner]:renderers)Restore(object,owner);
    renderers.clear();roots.clear();appliedRules.clear();dirtyRenderers.clear();
    Log("[MATERIAL-OVERRIDE-GAP] frame=%s",error.what());
  }
}
}
