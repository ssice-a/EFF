#pragma once

namespace GameAnimationCloth {
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;

struct Api {
  Ref type;
  void *data=nullptr,*process=nullptr,*running=nullptr,*apply=nullptr;
  void *roots=nullptr,*ignored=nullptr,*simulate=nullptr,*blend=nullptr;
  void *listArray=nullptr,*listSize=nullptr;
} api;

void Bind(void** assemblies,size_t count) {
  try {
    auto cloth=FindClass("BeyondDynamicBone","BeyondBoneCloth",assemblies,count);
    auto data=FindClass("BeyondDynamicBone","ClothSerializeData",assemblies,count);
    auto process=FindClass("BeyondDynamicBone","ClothProcess",assemblies,count);
    Api next;
    next.data=Exact(cloth,"get_SerializeData",{},"BeyondDynamicBone.ClothSerializeData",false);
    next.process=Exact(cloth,"get_Process",{},"BeyondDynamicBone.ClothProcess",false);
    next.running=Exact(process,"IsRunning",{},"System.Boolean",false);
    next.apply=Exact(cloth,"OnDidApplyAnimationProperties",{},"System.Void",false);
    Require(next.data&&next.process&&next.running&&next.apply&&il2cpp_field_set_value,
            "cloth animation input APIs missing");
    next.roots=FullResourceReload::Field(data,"rootBones",nullptr);
    next.ignored=FullResourceReload::Field(data,"ignoreFromRootBones",nullptr);
    auto listType=il2cpp_field_get_type(next.roots);
    Require(listType&&il2cpp_type_get_type(listType)==0x15&&
            il2cpp_class_from_type(listType)==il2cpp_class_from_type(il2cpp_field_get_type(next.ignored)),
            "cloth root and exclusion lists differ");
    auto list=il2cpp_class_from_type(listType);
    next.listArray=FullResourceReload::Field(list,"_items","UnityEngine.Transform[]");
    next.listSize=FullResourceReload::Field(list,"_size","System.Int32");
    next.simulate=FullResourceReload::Field(cloth,"clothSimulateWeightProperty","System.Single");
    next.blend=FullResourceReload::Field(cloth,"blendWeightProperty","System.Single");
    next.type=Ref::Make(il2cpp_type_get_object(il2cpp_class_get_type(cloth)),false);
    Require(next.type.Get(),"cloth component type missing");
    api=std::move(next);
  } catch(const std::exception& error) {
    Log("[GAME-ANIMATION-CLOTH-GAP] bind=%s",error.what());
  }
}

struct Weights {float simulate,blend;};
struct Chain {
  Ref component;
  std::vector<Ref> roots,ignored;
  std::optional<Weights> restore;
  bool eligible=false;
};

std::vector<Ref> ReadTransforms(void* data,void* field) {
  void* list=nullptr;
  il2cpp_field_get_value(data,field,&list);
  if(!list)return {};
  auto listRef=Ref::Make(list,false);
  void* array=nullptr;
  int count=0;
  il2cpp_field_get_value(listRef.Get(),api.listSize,&count);
  il2cpp_field_get_value(listRef.Get(),api.listArray,&array);
  Require(count>=0,"cloth Transform list size differs");
  if(!count)return {};
  auto arrayRef=Ref::Make(array,false);
  const auto slots=FullResourceReload::ReferenceArray(arrayRef.Get());
  Require(size_t(count)<=slots.size(),"cloth Transform list exceeds its backing array");
  std::vector<Ref> result;
  result.reserve(size_t(count));
  for(int i=0;i<count;++i)if(RuntimeShapes::Alive(slots[size_t(i)]))
    result.push_back(Ref::Make(slots[size_t(i)],true));
  return result;
}

bool Descendant(void* target,void* ancestor) {
  if(!target||!ancestor||target==ancestor)return false;
  void* args[]={ancestor};
  return Scalar<unsigned char>(FullResourceReload::api.isChild,target,args)!=0;
}

template<class FindAnimator>
std::vector<Chain> Collect(void* owner,void* ownerTransform,const FindAnimator& findAnimator) {
  std::vector<Chain> result;
  if(!api.type.Get())return result;
  unsigned char includeInactive=1;
  void* args[]={api.type.Get(),&includeInactive};
  auto components=Ref::Make(Call(FullResourceReload::api.components,owner,args),false);
  for(auto component:FullResourceReload::ReferenceArray(components.Get())) {
    if(!RuntimeShapes::Alive(component))continue;
    auto data=Ref::Make(Call(api.data,component),false);
    if(!data.Get())continue;
    auto roots=ReadTransforms(data.Get(),api.roots);
    if(roots.empty())continue;
    const auto owned=[&](const Ref& root) {
      auto bone=root.Get();
      if(bone!=ownerTransform&&!Descendant(bone,ownerTransform))return false;
      return findAnimator(bone);
    };
    if(!std::all_of(roots.begin(),roots.end(),owned))continue;
    result.push_back({Ref::Make(component,true),std::move(roots),ReadTransforms(data.Get(),api.ignored),{},false});
  }
  return result;
}

bool MayMove(const Chain& chain,void* bone) {
  const auto root=std::any_of(chain.roots.begin(),chain.roots.end(),[&](const Ref& value){return value.Get()==bone;});
  if(root)return false;
  for(const auto& ignored:chain.ignored)
    if(ignored.Get()==bone||Descendant(bone,ignored.Get()))return false;
  return std::any_of(chain.roots.begin(),chain.roots.end(),[&](const Ref& value){return Descendant(bone,value.Get());});
}

Weights Read(void* component) {
  Weights weights{};
  il2cpp_field_get_value(component,api.simulate,&weights.simulate);
  il2cpp_field_get_value(component,api.blend,&weights.blend);
  return weights;
}

void Write(void* component,Weights weights) {
  il2cpp_field_set_value(component,api.simulate,&weights.simulate);
  il2cpp_field_set_value(component,api.blend,&weights.blend);
  // The native property handler commits both values and dirties the solver's
  // parameters through the same path used by animated cloth properties.
  Call(api.apply,component);
}

void Restore(Chain& chain) {
  if(!chain.restore)return;
  const auto previous=*chain.restore;
  chain.restore.reset();
  auto component=chain.component.Get();
  if(!RuntimeShapes::Alive(component))return;
  const auto current=Read(component);
  const Weights next{current.simulate==1.f?previous.simulate:current.simulate,
                     current.blend==1.f?previous.blend:current.blend};
  if(next.simulate!=current.simulate||next.blend!=current.blend)Write(component,next);
}

void Update(Chain& chain) {
  if(!chain.eligible){Restore(chain);return;}
  auto component=chain.component.Get();
  if(!RuntimeShapes::Alive(component))return;
  auto process=Ref::Make(Call(api.process,component),false);
  if(!process.Get()||!Scalar<unsigned char>(api.running,process.Get())){Restore(chain);return;}
  const auto current=Read(component);
  if(!std::isfinite(current.simulate)||!std::isfinite(current.blend))return;
  if(current.simulate==1.f&&current.blend==1.f)return;
  auto previous=chain.restore.value_or(current);
  if(current.simulate!=1.f)previous.simulate=current.simulate;
  if(current.blend!=1.f)previous.blend=current.blend;
  chain.restore=previous;
  Write(component,{1.f,1.f});
}
} // namespace GameAnimationCloth
