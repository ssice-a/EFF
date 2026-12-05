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

enum class Backend {Beyond,Magica};

struct MagicaApi {
  struct BoneType {Ref type;void* transforms=nullptr;};
  std::vector<BoneType> boneTypes;
  void *clothData=nullptr,*selection=nullptr,*vertices=nullptr,*listArray=nullptr,*listSize=nullptr;
  void *indexArray=nullptr,*indexSize=nullptr;
  void *teamActive=nullptr,*blend=nullptr,*simulate=nullptr,*apply=nullptr,*compute=nullptr,*complete=nullptr;
} magicaApi;

void BindMagica(void** assemblies,size_t count) {
  try {
    auto find=[&](const char* name){return FindClass("MagicaCloth",name,assemblies,count);};
    auto method=[&](void* klass,const char* name,const char* type,bool staticMethod=false) {
      auto value=Exact(klass,name,{},type,staticMethod);
      Require(value,"Magica cloth method missing: "+std::string(name));
      return value;
    };
    auto base=find("BaseCloth"),team=find("PhysicsTeam"),data=find("ClothData");
    auto manager=find("MagicaPhysicsManager"),compute=find("PhysicsManagerCompute");
    Require(base&&team&&data&&manager&&compute,"Magica cloth classes missing");
    MagicaApi next;
    next.clothData=method(base,"get_ClothData","MagicaCloth.ClothData");
    next.teamActive=method(team,"IsActive","System.Boolean");
    next.blend=FullResourceReload::Field(team,"userBlendWeight","System.Single");
    next.simulate=FullResourceReload::Field(team,"userPhysicsBlendWeight","System.Single");
    next.apply=method(base,"UpdateBlend","System.Void");
    next.compute=method(manager,"get_Compute","MagicaCloth.PhysicsManagerCompute");
    next.complete=method(compute,"CompleteJob","System.Void");
    next.selection=FullResourceReload::Field(data,"selectionData",nullptr);
    next.vertices=FullResourceReload::Field(data,"useVertexList",nullptr);
    auto indexType=il2cpp_field_get_type(next.selection);
    auto indexClass=il2cpp_class_from_type(indexType);
    Require(indexClass&&indexClass==il2cpp_class_from_type(il2cpp_field_get_type(next.vertices)),
            "Magica cloth index types differ");
    if(il2cpp_type_get_type(indexType)==0x15){
      next.indexArray=FullResourceReload::Field(indexClass,"_items","System.Int32[]");
      next.indexSize=FullResourceReload::Field(indexClass,"_size","System.Int32");
    }else {
      FullResourceReload::Field(data,"selectionData","System.Int32[]");
    }
    for(const char* name:{"MagicaBoneCloth","MagicaBoneSpring"})if(auto klass=find(name)){
      auto transformField=FullResourceReload::Field(klass,"useTransformList",nullptr);
      auto listType=il2cpp_field_get_type(transformField);
      Require(listType&&il2cpp_type_get_type(listType)==0x15,"Magica cloth Transform list type differs");
      auto list=il2cpp_class_from_type(listType);
      auto items=FullResourceReload::Field(list,"_items","UnityEngine.Transform[]");
      auto size=FullResourceReload::Field(list,"_size","System.Int32");
      Require(!next.listArray||(next.listArray==items&&next.listSize==size),"Magica bone lists differ");
      next.listArray=items;next.listSize=size;
      auto type=Ref::Make(il2cpp_type_get_object(il2cpp_class_get_type(klass)),false);
      Require(type.Get(),"Magica cloth component type missing");
      next.boneTypes.push_back({std::move(type),transformField});
    }
    Require(!next.boneTypes.empty(),"Magica bone components missing");
    magicaApi=std::move(next);
  }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] Magica bind=%s",error.what());}
}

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
  bool authored=false;
  bool affected=false;
  Backend backend=Backend::Beyond;
  std::vector<Ref> moving;
};

std::vector<Ref> ReadTransforms(void* data,void* field,void* sizeField,void* arrayField,bool keepSlots=false) {
  void* list=nullptr;
  il2cpp_field_get_value(data,field,&list);
  if(!list)return {};
  auto listRef=Ref::Make(list,false);
  void* array=nullptr;
  int count=0;
  il2cpp_field_get_value(listRef.Get(),sizeField,&count);
  il2cpp_field_get_value(listRef.Get(),arrayField,&array);
  Require(count>=0,"cloth Transform list size differs");
  if(!count)return {};
  auto arrayRef=Ref::Make(array,false);
  const auto slots=FullResourceReload::ReferenceArray(arrayRef.Get());
  Require(size_t(count)<=slots.size(),"cloth Transform list exceeds its backing array");
  std::vector<Ref> result;
  result.reserve(size_t(count));
  for(int i=0;i<count;++i){
    auto slot=slots[size_t(i)];
    if(RuntimeShapes::Alive(slot))result.push_back(Ref::Make(slot,true));
    else if(keepSlots)result.emplace_back();
  }
  return result;
}

std::vector<int> ReadMagicaIndices(void* data,void* field) {
  void* array=nullptr;
  il2cpp_field_get_value(data,field,&array);
  auto ref=Ref::Make(array,false);
  int used=0;
  if(ref.Get()&&magicaApi.indexArray){
    il2cpp_field_get_value(ref.Get(),magicaApi.indexSize,&used);
    il2cpp_field_get_value(ref.Get(),magicaApi.indexArray,&array);
  }
  auto storage=Ref::Make(array,false);
  size_t count=0;
  Require(ArrayLength(storage.Get(),&count),"Magica cloth topology array unavailable");
  if(magicaApi.indexArray){
    Require(used>=0&&size_t(used)<=count,"Magica cloth topology list size differs");
    count=size_t(used);
  }
  std::vector<int> values(count);
  Require(!count||CopyRaw((char*)storage.Get()+32,values.data(),count*sizeof(int)),"Magica cloth topology array unreadable");
  return values;
}

bool Descendant(void* target,void* ancestor) {
  if(!target||!ancestor||target==ancestor)return false;
  void* args[]={ancestor};
  return Scalar<unsigned char>(FullResourceReload::api.isChild,target,args)!=0;
}

template<class FindAnimator>
std::vector<Chain> Collect(void* owner,void* ownerTransform,const FindAnimator& findAnimator,bool nativeMagica=false) {
  std::vector<Chain> result;
  unsigned char includeInactive=1;
  const auto owned=[&](const Ref& ref) {
    auto bone=ref.Get();
    return bone&&(bone==ownerTransform||Descendant(bone,ownerTransform))&&findAnimator(bone);
  };
  if(auto type=api.type.Get()){
    void* args[]={type,&includeInactive};
    auto components=Ref::Make(Call(FullResourceReload::api.components,owner,args),false);
    for(auto component:FullResourceReload::ReferenceArray(components.Get())) {
      if(!RuntimeShapes::Alive(component))continue;
      auto data=Ref::Make(Call(api.data,component),false);
      if(!data.Get())continue;
      auto roots=ReadTransforms(data.Get(),api.roots,api.listSize,api.listArray);
      if(roots.empty()||!std::all_of(roots.begin(),roots.end(),owned))continue;
      auto ignored=ReadTransforms(data.Get(),api.ignored,api.listSize,api.listArray);
      result.push_back({Ref::Make(component,true),std::move(roots),std::move(ignored),
                        {},false,PhysicsRuntime::IsAuthoredGroup(component)});
    }
  }
  if(nativeMagica)for(const auto& entry:magicaApi.boneTypes){
    void* args[]={entry.type.Get(),&includeInactive};
    auto components=Ref::Make(Call(FullResourceReload::api.components,owner,args),false);
    for(auto component:FullResourceReload::ReferenceArray(components.Get()))try{
      if(!RuntimeShapes::Alive(component))continue;
      auto data=Ref::Make(Call(magicaApi.clothData,component),false);
      if(!RuntimeShapes::Alive(data.Get()))continue;
      auto bones=ReadTransforms(component,entry.transforms,magicaApi.listSize,magicaApi.listArray,true);
      const auto vertices=ReadMagicaIndices(data.Get(),magicaApi.vertices);
      const auto selection=ReadMagicaIndices(data.Get(),magicaApi.selection);
      Require(vertices.size()==selection.size(),"Magica cloth vertex and selection counts differ");
      Chain chain;chain.component=Ref::Make(component,true);chain.backend=Backend::Magica;
      bool matches=true;
      for(size_t i=0;i<vertices.size();++i){
        if(selection[i]!=1&&selection[i]!=2)continue;
        const auto vertex=vertices[i];
        if(vertex<0||size_t(vertex)>=bones.size()||!owned(bones[vertex])){matches=false;break;}
        (selection[i]==1?chain.moving:chain.roots).push_back(Ref::Make(bones[vertex].Get(),true));
      }
      if(matches&&!chain.moving.empty())result.push_back(std::move(chain));
    }catch(const std::exception& error){
      static unsigned reports=0;
      if(reports<4){++reports;Log("[GAME-ANIMATION-CLOTH-GAP] Magica topology=%s",error.what());}
    }
  }
  return result;
}

bool MayMove(const Chain& chain,void* bone) {
  if(chain.backend==Backend::Magica)
    return std::any_of(chain.moving.begin(),chain.moving.end(),[&](const Ref& ref){return ref.Get()==bone;});
  const auto root=std::any_of(chain.roots.begin(),chain.roots.end(),[&](const Ref& value){return value.Get()==bone;});
  if(root)return false;
  for(const auto& ignored:chain.ignored)
    if(ignored.Get()==bone||Descendant(bone,ignored.Get()))return false;
  return std::any_of(chain.roots.begin(),chain.roots.end(),[&](const Ref& value){return Descendant(bone,value.Get());});
}

bool ReadsPose(const Chain& chain,void* bone) {
  if(chain.backend==Backend::Magica&&std::any_of(chain.moving.begin(),chain.moving.end(),
      [&](const Ref& moving){return Descendant(moving.Get(),bone);}))return true;
  return MayMove(chain,bone)||std::any_of(chain.roots.begin(),chain.roots.end(),[&](const Ref& root){
    return root.Get()==bone||Descendant(root.Get(),bone);
  });
}

Weights Read(void* component,Backend backend=Backend::Beyond) {
  Weights weights{};
  il2cpp_field_get_value(component,backend==Backend::Magica?magicaApi.simulate:api.simulate,&weights.simulate);
  il2cpp_field_get_value(component,backend==Backend::Magica?magicaApi.blend:api.blend,&weights.blend);
  return weights;
}

void Write(void* component,Weights weights,Backend backend=Backend::Beyond) {
  il2cpp_field_set_value(component,backend==Backend::Magica?magicaApi.simulate:api.simulate,&weights.simulate);
  il2cpp_field_set_value(component,backend==Backend::Magica?magicaApi.blend:api.blend,&weights.blend);
  // The native property handler commits both values and dirties the solver's
  // parameters through the same path used by animated cloth properties.
  Call(backend==Backend::Magica?magicaApi.apply:api.apply,component);
}

void Restore(const Ref& reference,Weights previous,Backend backend=Backend::Beyond) {
  auto component=reference.Get();
  if(!RuntimeShapes::Alive(component))return;
  const auto current=Read(component,backend);
  const Weights next{current.simulate==1.f?previous.simulate:current.simulate,
                     current.blend==1.f?previous.blend:current.blend};
  if(next.simulate!=current.simulate||next.blend!=current.blend)Write(component,next,backend);
}

void Restore(Chain& chain) {
  if(auto previous=std::exchange(chain.restore,std::nullopt))Restore(chain.component,*previous,chain.backend);
}

bool Running(const Chain& chain) {
  auto component=chain.component.Get();
  if(!RuntimeShapes::Alive(component))return false;
  if(chain.backend==Backend::Magica)return Scalar<unsigned char>(magicaApi.teamActive,component)!=0;
  auto process=Ref::Make(Call(api.process,component),false);
  return process.Get()&&Scalar<unsigned char>(api.running,process.Get());
}

void Update(Chain& chain) {
  if(!chain.eligible||!Running(chain)){Restore(chain);return;}
  auto component=chain.component.Get();
  const auto current=Read(component,chain.backend);
  if(!std::isfinite(current.simulate)||!std::isfinite(current.blend))return;
  if(current.simulate==1.f&&current.blend==1.f)return;
  auto previous=chain.restore.value_or(current);
  if(current.simulate!=1.f)previous.simulate=current.simulate;
  if(current.blend!=1.f)previous.blend=current.blend;
  chain.restore=previous;
  Write(component,{1.f,1.f},chain.backend);
}

// Only the native Transform jobs borrow the authored pose. Timeline, Animator,
// IK and ClothUpdate's managed callbacks continue to use the original bones.
struct JobHandle {
  uint64_t group;
  uint32_t type;
};
using TransformJob=JobHandle(*)(void*,JobHandle,void*);
using ReadSchedule=void(*)(void*,void*,int,JobHandle*);
using WriteSchedule=void(*)(void*,void*,JobHandle*);
TransformJob originalRead=nullptr;
TransformJob originalWrite=nullptr,originalWriteBuffered=nullptr;
using MagicaRead=void(*)(void*,void*);
using MagicaWrite=void(*)(void*,int,void*);
MagicaRead originalMagicaRead=nullptr;
MagicaWrite originalMagicaWrite=nullptr;
ReadSchedule originalScheduleRead=nullptr;
WriteSchedule originalScheduleWrite=nullptr;
void (*complete)(JobHandle*)=nullptr;
void* animatorBufferFlag=nullptr;
bool projectionReady=false,transformJobsReady=false,magicaProjectionReady=false;

struct Input {
  Ref transform;
  EiemAuthorBoneAnimation::TransformSample pose;
};

struct Projection {
  std::vector<Input> inputs;
  std::map<void*,EiemAuthorBoneAnimation::TransformSample> outputs;
  std::map<void*,EiemAuthorBoneAnimation::TransformSample> segmentInputs;
  struct WeightOverride {Ref component;Weights weights;Backend backend;};
  std::vector<WeightOverride> weights;
  void* array=nullptr;
  bool reading=false,writing=false,failed=false;
  bool wrote=false;
  Backend backend=Backend::Beyond;
  void* magicaManager=nullptr;

  void CompleteMagicaJobs() const {
    if(magicaManager)
      if(auto compute=Call(magicaApi.compute,magicaManager))Call(magicaApi.complete,compute);
  }

  ~Projection(){
    if(!weights.empty())try {CompleteMagicaJobs();}
    catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] complete Magica jobs=%s",error.what());}
    for(const auto& [component,previous,backend]:weights)try {Restore(component,previous,backend);}
    catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] release display weights=%s",error.what());}
  }
};
thread_local Projection* projection=nullptr;
thread_local Projection* magicaProjection=nullptr;

struct JobScope {
  bool& flag;
  const bool previous;
  explicit JobScope(bool& value):flag(value),previous(std::exchange(value,true)){}
  ~JobScope(){flag=previous;}
};

struct ProjectedTransforms {
  std::vector<Input> restore;
  size_t applied=0;

  template<class ReadPose>
  void Apply(const Projection& active,bool writing,const ReadPose& readPose) {
    const auto& inputs=active.inputs;
    restore.reserve(inputs.size());
    for(const auto& input:inputs){
      auto transform=input.transform.Get();
      Require(RuntimeShapes::Alive(transform),"display cloth Transform retired");
      const auto current=readPose(transform);
      if(current==input.pose&&(!writing||!active.outputs.count(transform)))continue;
      restore.push_back({input.transform,current});
      ++applied;
      if(current!=input.pose)RuntimeBones::Write(transform,input.pose);
    }
  }

  ~ProjectedTransforms(){
    while(applied)try{
      const auto& input=restore[--applied];
      if(auto transform=input.transform.Get();RuntimeShapes::Alive(transform))
        RuntimeBones::Write(transform,input.pose);
    }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] restore display pose=%s",error.what());}
  }
};

EiemAuthorBoneAnimation::TransformSample ReadNativePose(void* transform);

void PreserveSegmentTwist(const EiemAuthorBoneAnimation::TransformSample& animated,
                          EiemAuthorBoneAnimation::TransformSample& solved) {
  using namespace EiemAuthorBoneAnimation;
  const Rotation animation{animated[3],animated[4],animated[5],animated[6]};
  const Rotation native{solved[3],solved[4],solved[5],solved[6]};
  if(RuntimeBones::SameRotation(animation,native))return;
  const auto fromLength=std::hypot(double(animated[0]),double(animated[1]),double(animated[2]));
  const auto toLength=std::hypot(double(solved[0]),double(solved[1]),double(solved[2]));
  auto rotation=animation;
  if(std::isfinite(fromLength)&&std::isfinite(toLength)&&fromLength>=1e-6&&toLength>=1e-6){
    const std::array<double,3> from{animated[0]/fromLength,animated[1]/fromLength,animated[2]/fromLength};
    const std::array<double,3> to{solved[0]/toLength,solved[1]/toLength,solved[2]/toLength};
    const auto dot=from[0]*to[0]+from[1]*to[1]+from[2]*to[2];
    // A half turn has no unique swing axis for a single segment.
    if(dot>=-0.9999){
      const auto swing=Normalize({float(from[1]*to[2]-from[2]*to[1]),
                                  float(from[2]*to[0]-from[0]*to[2]),
                                  float(from[0]*to[1]-from[1]*to[0]),float(1+dot)});
      rotation=Normalize(Multiply(swing,animation));
    }
  }
  std::copy(rotation.begin(),rotation.end(),solved.begin()+3);
}

void Complete(JobHandle& handle) {
  if(handle.group)complete(&handle);
  handle={};
}

template<class Schedule>
bool ScheduleWithPose(Projection& active,JobHandle* dependency,JobHandle& result,bool writing,const Schedule& schedule) {
  // Before applying any Transform changes, finish a job that may still read
  // from the same TransformAccessArray. Complete this job before restoring
  // the pose, so the native worker can never observe a half-restored rig.
  Complete(*dependency);
  ProjectedTransforms temporary;
  try {temporary.Apply(active,writing,ReadNativePose);}
  catch(const std::exception& error){
    active.failed=true;
    static unsigned reports=0;
    if(reports<4){++reports;Log("[GAME-ANIMATION-CLOTH-GAP] project display pose=%s",error.what());}
    return false;
  }
  schedule();
  Complete(result);
  if(writing)for(auto& [transform,pose]:active.outputs)try {
    if(!RuntimeShapes::Alive(transform))continue;
    auto solved=ReadNativePose(transform);
    if(auto input=active.segmentInputs.find(transform);input!=active.segmentInputs.end())
      PreserveSegmentTwist(input->second,solved);
    pose=solved;
  }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] read solved pose=%s",error.what());}
  return true;
}

JobHandle ReadTransform(void* manager,JobHandle dependency,void* method) {
  if(!projection||projection->reading)return originalRead(manager,dependency,method);
  JobScope read(projection->reading);
  return originalRead(manager,dependency,method);
}

JobHandle WriteManagedTransform(TransformJob write,void* manager,JobHandle dependency,void* method) {
  if(!projection||projection->writing)return write(manager,dependency,method);
  JobScope scope(projection->writing);
  return write(manager,dependency,method);
}

JobHandle WriteTransform(void* manager,JobHandle dependency,void* method) {
  return WriteManagedTransform(originalWrite,manager,dependency,method);
}

JobHandle WriteBufferedTransform(void* manager,JobHandle dependency,void* method) {
  return WriteManagedTransform(originalWriteBuffered,manager,dependency,method);
}

void ReadMagicaTransform(void* manager,void* method) {
  if(!magicaProjection)return originalMagicaRead(manager,method);
  JobScope scope(magicaProjection->reading);
  originalMagicaRead(manager,method);
}

void WriteMagicaTransform(void* manager,int buffer,void* method) {
  if(!magicaProjection)return originalMagicaWrite(manager,buffer,method);
  JobScope scope(magicaProjection->writing);
  originalMagicaWrite(manager,buffer,method);
}

void ScheduleRead(void* params,void* array,int batch,JobHandle* result) {
  auto schedule=[&]{originalScheduleRead(params,array,batch,result);};
  if(magicaProjection&&!magicaProjection->failed&&magicaProjection->reading&&array&&
     ScheduleWithPose(*magicaProjection,static_cast<JobHandle*>(params),*result,false,schedule))return;
  if(projection&&!projection->failed&&projection->reading&&array&&
     ScheduleWithPose(*projection,static_cast<JobHandle*>(params),*result,false,schedule)){
    projection->array=array;
    return;
  }
  schedule();
}

void ScheduleWrite(void* params,void* array,JobHandle* result) {
  auto schedule=[&]{originalScheduleWrite(params,array,result);};
  // MagicaCloth uses the regular Transform scheduler for its read job too.
  if(auto active=magicaProjection;active&&!active->failed&&array&&(active->reading||active->writing)){
    if(ScheduleWithPose(*active,static_cast<JobHandle*>(params),*result,active->writing,schedule)){
      active->wrote|=active->writing;
      return;
    }
  }
  // Cross-frame cloth can write the previous buffer before it reads the new
  // inputs. The native write scope identifies that job even on the first call.
  if(projection&&!projection->failed&&array&&!projection->reading&&
     (projection->writing||projection->array==array)){
    projection->array=nullptr;
    if(ScheduleWithPose(*projection,static_cast<JobHandle*>(params),*result,true,schedule)){
      projection->wrote=true;
      return;
    }
  }
  schedule();
}

bool CanProject() {
  if(!projectionReady)return false;
  unsigned char animatorBuffer=0;
  il2cpp_field_static_get_value(animatorBufferFlag,&animatorBuffer);
  return !animatorBuffer;
}

bool InstallMagicaJobs(void** assemblies,size_t count) {
  if(!transformJobsReady||magicaApi.boneTypes.empty())return false;
  auto bone=FindClass("MagicaCloth","PhysicsManagerBoneData",assemblies,count);
  return Entry::Install(bone,"ReadBoneFromTransform",{},"System.Void",false,
                        (void*)ReadMagicaTransform,(void**)&originalMagicaRead)&&
         Entry::Install(bone,"WriteBoneToTransform",{"System.Int32"},"System.Void",false,
                        (void*)WriteMagicaTransform,(void**)&originalMagicaWrite);
}

void InstallProjection(void** assemblies,size_t count) {
  try {
    Require(il2cpp_class_get_nested_types&&il2cpp_field_static_get_value&&il2cpp_resolve_icall,
            "cloth Transform job metadata unavailable");
    auto job=FindClass("Unity.Jobs","JobHandle",assemblies,count);
    auto utility=FindClass("Unity.Jobs.LowLevel.Unsafe","JobsUtility",assemblies,count);
    auto manager=FindClass("BeyondDynamicBone","DynamicBoneTransformManager",assemblies,count);
    auto magica=FindClass("BeyondDynamicBone","MagicaManager",assemblies,count);
    Require(job&&utility,"cloth Transform job classes unavailable");
    uint32_t alignment=0;
    constexpr auto objectHeader=2*sizeof(void*);
    const auto offset=[](void* klass,const char* name,const char* type){
      return il2cpp_field_get_offset(FullResourceReload::Field(klass,name,type));
    };
    const auto group=FullResourceReload::Field(job,"jobGroup",nullptr);
    uint32_t groupAlignment=0;
    Require(il2cpp_class_value_size(job,&alignment)==sizeof(JobHandle)&&alignment==alignof(JobHandle)&&
            il2cpp_field_get_offset(group)==objectHeader&&
            il2cpp_class_value_size(il2cpp_class_from_type(il2cpp_field_get_type(group)),&groupAlignment)==sizeof(uint64_t)&&
            offset(job,"jobType",nullptr)==objectHeader+offsetof(JobHandle,type),
            "cloth JobHandle layout differs");
    void* iterator=nullptr;
    void* parameters=nullptr;
    while(auto nested=il2cpp_class_get_nested_types(utility,&iterator))
      if(!strcmp(il2cpp_class_get_name(nested),"JobScheduleParameters")){parameters=nested;break;}
    Require(parameters&&il2cpp_class_value_size(parameters,&alignment)>=sizeof(JobHandle)&&
            offset(parameters,"Dependency","Unity.Jobs.JobHandle")==objectHeader,"cloth job dependency layout differs");
    complete=reinterpret_cast<decltype(complete)>(
        il2cpp_resolve_icall("Unity.Jobs.JobHandle::ScheduleBatchedJobsAndComplete(Unity.Jobs.JobHandle&)"));
    auto read=il2cpp_resolve_icall(
        "Unity.Jobs.LowLevel.Unsafe.JobsUtility::ScheduleParallelForTransformReadOnly_Injected(Unity.Jobs.LowLevel.Unsafe.JobsUtility/JobScheduleParameters&,System.IntPtr,System.Int32,Unity.Jobs.JobHandle&)");
    auto write=il2cpp_resolve_icall(
        "Unity.Jobs.LowLevel.Unsafe.JobsUtility::ScheduleParallelForTransform_Injected(Unity.Jobs.LowLevel.Unsafe.JobsUtility/JobScheduleParameters&,System.IntPtr,Unity.Jobs.JobHandle&)");
    Require(complete&&read&&write&&
            Entry::InstallAddress(read,"ScheduleParallelForTransformReadOnly_Injected",(void*)ScheduleRead,(void**)&originalScheduleRead)&&
            Entry::InstallAddress(write,"ScheduleParallelForTransform_Injected",(void*)ScheduleWrite,(void**)&originalScheduleWrite),
            "cloth Transform scheduling hooks unavailable");
    transformJobsReady=true;
    if(!manager||!magica)return;
    animatorBufferFlag=FullResourceReload::Field(magica,"UseAnimatorTransform","System.Boolean",true);
    projectionReady=Entry::Install(manager,"ReadTransform",{"Unity.Jobs.JobHandle"},"Unity.Jobs.JobHandle",false,
                                  (void*)ReadTransform,(void**)&originalRead);
    if(!projectionReady)return;
    Entry::Install(manager,"WriteTransform",{"Unity.Jobs.JobHandle"},"Unity.Jobs.JobHandle",false,
                   (void*)WriteTransform,(void**)&originalWrite);
    Entry::Install(manager,"WriteDoubleBufferTransform",{"Unity.Jobs.JobHandle"},"Unity.Jobs.JobHandle",false,
                   (void*)WriteBufferedTransform,(void**)&originalWriteBuffered);
    Log("[GAME-ANIMATION-CLOTH-READY] displayPose=1 jobs=TransformAccessArray nativeWrite=%d bufferedWrite=%d",
        int(originalWrite!=nullptr),int(originalWriteBuffered!=nullptr));
  }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] install display pose=%s",error.what());}
}
} // namespace GameAnimationCloth
