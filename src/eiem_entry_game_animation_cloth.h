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
  bool authored=false;
  bool affected=false;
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
    result.push_back({Ref::Make(component,true),std::move(roots),ReadTransforms(data.Get(),api.ignored),
                      {},false,PhysicsRuntime::IsAuthoredGroup(component)});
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

bool ReadsPose(const Chain& chain,void* bone) {
  return MayMove(chain,bone)||std::any_of(chain.roots.begin(),chain.roots.end(),[&](const Ref& root){
    return root.Get()==bone||Descendant(root.Get(),bone);
  });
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

void Restore(const Ref& reference,Weights previous) {
  auto component=reference.Get();
  if(!RuntimeShapes::Alive(component))return;
  const auto current=Read(component);
  const Weights next{current.simulate==1.f?previous.simulate:current.simulate,
                     current.blend==1.f?previous.blend:current.blend};
  if(next.simulate!=current.simulate||next.blend!=current.blend)Write(component,next);
}

void Restore(Chain& chain) {
  if(auto previous=std::exchange(chain.restore,std::nullopt))Restore(chain.component,*previous);
}

bool Running(const Chain& chain) {
  auto component=chain.component.Get();
  if(!RuntimeShapes::Alive(component))return false;
  auto process=Ref::Make(Call(api.process,component),false);
  return process.Get()&&Scalar<unsigned char>(api.running,process.Get());
}

void Update(Chain& chain) {
  if(!chain.eligible||!Running(chain)){Restore(chain);return;}
  auto component=chain.component.Get();
  const auto current=Read(component);
  if(!std::isfinite(current.simulate)||!std::isfinite(current.blend))return;
  if(current.simulate==1.f&&current.blend==1.f)return;
  auto previous=chain.restore.value_or(current);
  if(current.simulate!=1.f)previous.simulate=current.simulate;
  if(current.blend!=1.f)previous.blend=current.blend;
  chain.restore=previous;
  Write(component,{1.f,1.f});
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
ReadSchedule originalScheduleRead=nullptr;
WriteSchedule originalScheduleWrite=nullptr;
void (*complete)(JobHandle*)=nullptr;
void* animatorBufferFlag=nullptr;
bool projectionReady=false;

struct Input {
  Ref transform;
  EiemAuthorBoneAnimation::TransformSample pose;
};

struct Projection {
  std::vector<Input> inputs;
  std::map<void*,EiemAuthorBoneAnimation::TransformSample> outputs;
  std::vector<std::pair<Ref,Weights>> weights;
  void* array=nullptr;
  bool reading=false;
  bool wrote=false;

  ~Projection(){
    for(const auto& [component,previous]:weights)try {Restore(component,previous);}
    catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] release display weights=%s",error.what());}
  }
};
thread_local Projection* projection=nullptr;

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
    static unsigned reports=0;
    if(reports<4){++reports;Log("[GAME-ANIMATION-CLOTH-GAP] project display pose=%s",error.what());}
    return false;
  }
  schedule();
  Complete(result);
  if(writing)for(auto& [transform,pose]:active.outputs)try {
    if(RuntimeShapes::Alive(transform))pose=ReadNativePose(transform);
  }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] read solved pose=%s",error.what());}
  return true;
}

JobHandle ReadTransform(void* manager,JobHandle dependency,void* method) {
  if(!projection||projection->reading)return originalRead(manager,dependency,method);
  struct ReadScope {
    Projection& active;
    explicit ReadScope(Projection& value):active(value){active.reading=true;}
    ~ReadScope(){active.reading=false;}
  } read(*projection);
  return originalRead(manager,dependency,method);
}

void ScheduleRead(void* params,void* array,int batch,JobHandle* result) {
  auto schedule=[&]{originalScheduleRead(params,array,batch,result);};
  if(projection&&projection->reading&&array&&
     ScheduleWithPose(*projection,static_cast<JobHandle*>(params),*result,false,schedule)){
    projection->array=array;
    return;
  }
  schedule();
}

void ScheduleWrite(void* params,void* array,JobHandle* result) {
  auto schedule=[&]{originalScheduleWrite(params,array,result);};
  // For cross-frame cloth this is the game's write of the previous buffer.
  // It uses the same array as the preceding read and may output world-space
  // rotation/position. Let Unity convert those against the displayed parent.
  if(projection&&array&&projection->array==array&&!projection->reading){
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

void InstallProjection(void** assemblies,size_t count) {
  try {
    Require(il2cpp_class_get_nested_types&&il2cpp_field_static_get_value&&il2cpp_resolve_icall,
            "cloth Transform job metadata unavailable");
    auto job=FindClass("Unity.Jobs","JobHandle",assemblies,count);
    auto utility=FindClass("Unity.Jobs.LowLevel.Unsafe","JobsUtility",assemblies,count);
    auto manager=FindClass("BeyondDynamicBone","DynamicBoneTransformManager",assemblies,count);
    auto magica=FindClass("BeyondDynamicBone","MagicaManager",assemblies,count);
    Require(job&&utility&&manager&&magica,"cloth Transform job classes unavailable");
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
    animatorBufferFlag=FullResourceReload::Field(magica,"UseAnimatorTransform","System.Boolean",true);
    complete=reinterpret_cast<decltype(complete)>(
        il2cpp_resolve_icall("Unity.Jobs.JobHandle::ScheduleBatchedJobsAndComplete(Unity.Jobs.JobHandle&)"));
    auto read=il2cpp_resolve_icall(
        "Unity.Jobs.LowLevel.Unsafe.JobsUtility::ScheduleParallelForTransformReadOnly_Injected(Unity.Jobs.LowLevel.Unsafe.JobsUtility/JobScheduleParameters&,System.IntPtr,System.Int32,Unity.Jobs.JobHandle&)");
    auto write=il2cpp_resolve_icall(
        "Unity.Jobs.LowLevel.Unsafe.JobsUtility::ScheduleParallelForTransform_Injected(Unity.Jobs.LowLevel.Unsafe.JobsUtility/JobScheduleParameters&,System.IntPtr,Unity.Jobs.JobHandle&)");
    Require(complete&&read&&write&&
            Entry::Install(manager,"ReadTransform",{"Unity.Jobs.JobHandle"},"Unity.Jobs.JobHandle",false,
                           (void*)ReadTransform,(void**)&originalRead)&&
            Entry::InstallAddress(read,"ScheduleParallelForTransformReadOnly_Injected",(void*)ScheduleRead,(void**)&originalScheduleRead)&&
            Entry::InstallAddress(write,"ScheduleParallelForTransform_Injected",(void*)ScheduleWrite,(void**)&originalScheduleWrite),
            "cloth Transform scheduling hooks unavailable");
    projectionReady=true;
    Log("[GAME-ANIMATION-CLOTH-READY] displayPose=1 jobs=TransformAccessArray");
  }catch(const std::exception& error){Log("[GAME-ANIMATION-CLOTH-GAP] install display pose=%s",error.what());}
}
} // namespace GameAnimationCloth
