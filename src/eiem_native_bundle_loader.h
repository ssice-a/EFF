#pragma once
#include "eiem_input_span_view.h"
#include <algorithm>
#include <functional>
#include <optional>
#include <unordered_map>
namespace Entry {

// Public AssetBundle bindings and file ownership used by the generation
// transaction. Disk preparation never submits a native load; the caller owns
// GC roots and waits for native requests before releasing these file locks.
namespace NativeBundle {
using RuntimeShapes::Ref;
using FileHold=EiemNativeInput::FileHold;
#ifndef EIEM_NATIVE_BUNDLE_API_DEFINED
struct Api {
  void *load = nullptr, *done = nullptr, *bundle = nullptr, *assetLoad = nullptr;
  void *result = nullptr, *unload = nullptr;
  void *stream=nullptr,*streamAsync=nullptr,*byteClass=nullptr;
  void *streamClass=nullptr,*streamCtor=nullptr;
  void *nativeStreamClass=nullptr,*nativeStreamCtor=nullptr;
  using StreamFn=void*(*)(void*,uint32_t,uint32_t);
  using DoneFn=unsigned char(*)(void*);
  StreamFn streamIcall=nullptr,streamAsyncIcall=nullptr;
  DoneFn doneIcall=nullptr;
};
using Handoff = std::function<bool(void* request,void* bundle)>;
#endif
Api api;
std::atomic<bool> enabled{false};
struct MemoryRequest {
 Ref request,stream;
 std::shared_ptr<const void> owner;
 std::shared_ptr<EiemInputSpanView::Cursor> view;
 std::shared_ptr<const EiemNativeInput::Bytes> bytes;
 std::function<void(void*)> completed;
 std::string fileIdentity;
 Handoff handoff;
 std::optional<Ref> loaded;
 ULONGLONG handoffDeadline=0;
};
struct MemoryBundle {Ref bundle,stream;std::shared_ptr<const void> owner;std::shared_ptr<EiemInputSpanView::Cursor> view;std::shared_ptr<const EiemNativeInput::Bytes> bytes;std::string fileIdentity;};
struct MemoryUnload {Ref request;void* bundle=nullptr;std::shared_ptr<uint32_t> identity;};
std::mutex memoryMutex;
std::map<void*,MemoryRequest> memoryRequests;
std::map<void*,MemoryBundle> memoryBundles;
std::map<void*,MemoryUnload> memoryUnloads;
std::atomic<bool> memoryWork{false};
std::atomic<bool> hasMemoryBundles{false};
std::atomic<bool> hasMemoryRequests{false};
struct PtrBloom {
  static constexpr size_t kWords=1024;
  std::array<std::atomic<uint64_t>,kWords> bits{};
  static uint64_t Mix(uint64_t x) noexcept {
    x^=x>>30;x*=0xbf58476d1ce4e5b9ULL;x^=x>>27;x*=0x94d049bb133111ebULL;x^=x>>31;return x;
  }
  void Add(const void* p) noexcept {
    const uint64_t k=reinterpret_cast<uintptr_t>(p);
    const uint64_t h1=Mix(k),h2=Mix(k^0x9e3779b97f4a7c15ULL);
    bits[(h1>>6)&(kWords-1)].fetch_or(1ULL<<(h1&63),std::memory_order_release);
    bits[(h2>>6)&(kWords-1)].fetch_or(1ULL<<(h2&63),std::memory_order_release);
  }
  bool MayContain(const void* p) const noexcept {
    const uint64_t k=reinterpret_cast<uintptr_t>(p);
    const uint64_t h1=Mix(k);
    if(!(bits[(h1>>6)&(kWords-1)].load(std::memory_order_acquire)&(1ULL<<(h1&63))))return false;
    const uint64_t h2=Mix(k^0x9e3779b97f4a7c15ULL);
    return (bits[(h2>>6)&(kWords-1)].load(std::memory_order_acquire)&(1ULL<<(h2&63)))!=0;
  }
};
PtrBloom memoryBundleFilter,memoryRequestFilter;
using UnloadFn=void(*)(void*,bool);
using UnloadAsyncFn=void*(*)(void*,bool);
using UnloadAllFn=void(*)(bool);
UnloadFn originalUnload=nullptr;
UnloadAsyncFn originalUnloadAsync=nullptr;
UnloadAllFn originalUnloadAll=nullptr;
using StreamReadFn=void(*)(void*,int32_t,int32_t,void*,void*,void*);
using StreamSeekFn=void(*)(int64_t,uint32_t,void*,void*,void*);
using StreamLengthFn=void(*)(void*,void*,void*);
StreamReadFn originalStreamRead=nullptr;StreamSeekFn originalStreamSeek=nullptr;StreamLengthFn originalStreamLength=nullptr;
std::mutex viewMutex;std::unordered_map<void*,std::weak_ptr<EiemInputSpanView::Cursor>> viewStreams;
std::atomic<bool> viewStreamsPresent{false};bool viewCallbacksReady=false;
std::shared_ptr<EiemInputSpanView::Cursor> StreamView(void* stream){
 if(!viewStreamsPresent.load(std::memory_order_relaxed))return {};
 std::lock_guard<std::mutex> lock(viewMutex);auto found=viewStreams.find(stream);if(found==viewStreams.end())return {};
 auto view=found->second.lock();if(!view){viewStreams.erase(found);viewStreamsPresent=!viewStreams.empty();}return view;
}
void StreamRead(void* array,int32_t offset,int32_t count,void* stream,void* result,void* info){
 std::shared_ptr<EiemInputSpanView::Cursor> view;{EiemLoadPerformance::Scope route(EiemLoadPerformance::StreamRoute);view=StreamView(stream);route.hit=bool(view);}if(!view){originalStreamRead(array,offset,count,stream,result,info);return;}
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::ViewRead);performance.hit=true;
 int32_t read=0;try{size_t length=0;Require(result&&offset>=0&&count>=0&&Entry::ArrayLength(array,&length)&&size_t(offset)<=length&&size_t(count)<=length-size_t(offset),"compiled stream Read buffer range differs");
  read=int32_t(view->Read((unsigned char*)array+32+offset,size_t(count)));
  EiemLoadPerformance::Bytes(EiemLoadPerformance::ViewRead,uint64_t(read));
 }catch(const std::exception& error){Log("[NATIVE-VIEW-READ-FAILED] reason=%s",error.what());}
 if(result)std::memcpy(result,&read,sizeof(read));
}
void StreamSeek(int64_t offset,uint32_t origin,void* stream,void* result,void* info){
 std::shared_ptr<EiemInputSpanView::Cursor> view;{EiemLoadPerformance::Scope route(EiemLoadPerformance::StreamRoute);view=StreamView(stream);route.hit=bool(view);}if(!view){originalStreamSeek(offset,origin,stream,result,info);return;}
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::ViewSeek);performance.hit=true;
 int64_t position=-1;try{Require(result,"compiled stream Seek result absent");position=view->Seek(offset,origin);}catch(const std::exception& error){Log("[NATIVE-VIEW-SEEK-FAILED] reason=%s",error.what());}
 if(result)std::memcpy(result,&position,sizeof(position));
}
void StreamLength(void* stream,void* result,void* info){
 std::shared_ptr<EiemInputSpanView::Cursor> view;{EiemLoadPerformance::Scope route(EiemLoadPerformance::StreamRoute);view=StreamView(stream);route.hit=bool(view);}if(!view){originalStreamLength(stream,result,info);return;}
 int64_t length=view->Length();if(result)std::memcpy(result,&length,sizeof(length));
}
std::shared_ptr<uint32_t> MemoryIdentity(void* bundle){
 if(!bundle||!hasMemoryBundles.load(std::memory_order_acquire)||!memoryBundleFilter.MayContain(bundle))return {};
 std::lock_guard<std::mutex> lock(memoryMutex);auto found=memoryBundles.find(bundle);
 return found==memoryBundles.end()?std::shared_ptr<uint32_t>{}:found->second.bundle.handle;
}
void ReleasedMemory(void* bundle,const std::shared_ptr<uint32_t>& identity){
 if(!identity)return;std::lock_guard<std::mutex> lock(memoryMutex);auto found=memoryBundles.find(bundle);
 if(found!=memoryBundles.end()&&found->second.bundle.handle==identity){memoryBundles.erase(found);hasMemoryBundles.store(!memoryBundles.empty(),std::memory_order_release);}
}
void Unload(void* bundle,bool destroy){
 auto identity=MemoryIdentity(bundle);originalUnload(bundle,destroy);ReleasedMemory(bundle,identity);
}
void UnloadAll(bool destroy){
 if(originalUnloadAll)originalUnloadAll(destroy);
 std::lock_guard<std::mutex> lock(memoryMutex);
 memoryBundles.clear();
 hasMemoryBundles.store(false,std::memory_order_release);
}
size_t UnloadIdentity(const std::string& fileIdentity){
 if(fileIdentity.empty())return 0;std::vector<void*> bundles;
 {std::lock_guard<std::mutex> lock(memoryMutex);for(const auto& row:memoryBundles)
   if(row.second.fileIdentity==fileIdentity)bundles.push_back(row.first);}
 for(auto bundle:bundles)Unload(bundle,false);
 if(!bundles.empty())Log("[NATIVE-BUNDLE-RELOAD-UNLOAD] file=%s bundles=%zu preserveLoadedObjects=1",fileIdentity.c_str(),bundles.size());
 return bundles.size();
}
void* UnloadAsync(void* bundle,bool destroy){
 auto identity=MemoryIdentity(bundle);auto request=originalUnloadAsync(bundle,destroy);
 if(identity&&request){auto rooted=Ref::Make(request,false);std::lock_guard<std::mutex> lock(memoryMutex);
  memoryUnloads.emplace(request,MemoryUnload{std::move(rooted),bundle,std::move(identity)});memoryWork=true;
 }return request;
}
void RetainMemory(void* request,const Ref& stream,std::shared_ptr<const void> owner={},std::shared_ptr<EiemInputSpanView::Cursor> view={},std::function<void(void*)> completed={},std::string fileIdentity={},Handoff handoff={}){
 auto rooted=Ref::Make(request,false);std::lock_guard<std::mutex> lock(memoryMutex);
 memoryRequestFilter.Add(request);
 memoryRequests.emplace(request,MemoryRequest{std::move(rooted),stream,std::move(owner),std::move(view),{},
  std::move(completed),std::move(fileIdentity),std::move(handoff),std::nullopt});
 hasMemoryRequests.store(true,std::memory_order_release);
 memoryWork=true;
}
void DeliverMemory(const MemoryRequest& load){
 auto request=load.request.Get();
 void* loadedBundle=load.loaded?load.loaded->Get():nullptr;
 try{
  // Never forcibly Unload(loadedBundle, true) on an arbitrary wall-clock timer:
  // DeliverSharedRequest returns true as soon as the proxy finishes, fails, is
  // recycled, or is GC'd, and returns false ONLY while the live BundleProxy is
  // still actively waiting on this exact AssetBundleCreateRequest (e.g. >5s load).
  if(!load.handoff(request,loadedBundle))return;
 }catch(...){Log("[NATIVE-BUNDLE-HANDOFF-FAILED] request=%p",request);}
 {
  std::lock_guard<std::mutex> lock(memoryMutex);
  auto found=memoryRequests.find(request);
  if(found!=memoryRequests.end()&&found->second.request.handle==load.request.handle&&found->second.loaded)
   memoryRequests.erase(found);
  hasMemoryRequests.store(!memoryRequests.empty(),std::memory_order_release);
  memoryWork=!memoryRequests.empty()||!memoryUnloads.empty();
 }
}
#ifndef EIEM_NATIVE_BUNDLE_API_DEFINED
void CompleteMemory(void* request,void* bundle,bool fromGetter=false){
#else
void CompleteMemory(void* request,void* bundle,bool fromGetter){
#endif
 if(!request||!hasMemoryRequests.load(std::memory_order_acquire)||!memoryRequestFilter.MayContain(request))return;
 std::function<void(void*)> completed;
 {
  std::lock_guard<std::mutex> lock(memoryMutex);auto it=memoryRequests.find(request);if(it==memoryRequests.end()||it->second.loaded)return;
  auto& load=it->second;
  // A null result alone does not tell us whether a watched request is done.
  if(!bundle&&load.handoff&&fromGetter)return;
  Ref bundleRef;
  if(bundle){bundleRef=Ref::Make(bundle,false);
   memoryBundleFilter.Add(bundle);
   memoryBundles.insert_or_assign(bundle,MemoryBundle{bundleRef,std::move(load.stream),std::move(load.owner),std::move(load.view),std::move(load.bytes),load.fileIdentity});
   hasMemoryBundles.store(true,std::memory_order_release);}
  else Log("[ENTRY-RULE-LOAD-FAILED] request=%p archiveStream=1 nativeBundleNull=1",request);
  completed=std::move(load.completed);
  if(load.handoff){
   // The game may still be inside its own completion after reading this getter.
   // Only a later main-thread collection can attempt to hand the result back.
   load.loaded=std::move(bundleRef);
   load.handoffDeadline=GetTickCount64()+5000;
   load.stream={};load.owner.reset();load.view.reset();load.bytes.reset();
  }else memoryRequests.erase(it);
  hasMemoryRequests.store(!memoryRequests.empty(),std::memory_order_release);
  memoryWork=!memoryRequests.empty()||!memoryUnloads.empty();
 }
 if(completed)try{completed(bundle);}catch(...){Log("[NATIVE-BUNDLE-COMPLETION-CALLBACK-FAILED] request=%p",request);}
}
void CollectMemory(){
#if defined(EIEM_LOAD_PERF)
 static ULONGLONG reported=0;auto now=GetTickCount64();if(now-reported>=5000){reported=now;size_t requests=0,bundles=0,unloads=0,views=0;{std::lock_guard<std::mutex> lock(memoryMutex);requests=memoryRequests.size();bundles=memoryBundles.size();unloads=memoryUnloads.size();}{std::lock_guard<std::mutex> lock(viewMutex);views=viewStreams.size();}Log("[DEBUG-loadperf] nativeLifetime=1 requests=%zu bundles=%zu unloads=%zu viewStreams=%zu consumersRetained=1",requests,bundles,unloads,views);}
#endif
 if(!memoryWork.load(std::memory_order_relaxed))return;
 EiemLoadPerformance::Scope performance(EiemLoadPerformance::StreamLifetime);
 // Public getters can reenter completion observers. Never hold this mutex
 // across a managed call, and retain seekable streams beyond request completion.
 struct ReqPoll {void* key=nullptr;Ref request;bool hasLoaded=false;};
 struct UnloadPoll {void* key=nullptr;Ref request;void* bundle=nullptr;std::shared_ptr<uint32_t> identity;};
 struct Scratch {bool collecting=false;std::vector<ReqPoll> requests;std::vector<UnloadPoll> unloads;};
 static thread_local Scratch scratch;if(scratch.collecting)return;
 struct Guard {Scratch& value;explicit Guard(Scratch& v):value(v){value.collecting=true;}~Guard(){value.requests.clear();value.unloads.clear();value.collecting=false;}}guard(scratch);
 auto& requests=scratch.requests;auto& unloads=scratch.unloads;
 {std::lock_guard<std::mutex> lock(memoryMutex);requests.reserve(memoryRequests.size());unloads.reserve(memoryUnloads.size());
  for(const auto& item:memoryRequests)requests.push_back({item.first,item.second.request,bool(item.second.loaded)});
  for(const auto& item:memoryUnloads)unloads.push_back({item.first,item.second.request,item.second.bundle,item.second.identity});}
 auto isAsyncDone=[](void* req) -> bool {
  if(!req)return false;
  if(api.doneIcall)return api.doneIcall(req)!=0;
  return RuntimeShapes::Scalar<unsigned char>(api.done,req)!=0;
 };
 for(const auto& item:requests){
  try{
   auto request=item.request.Get();
   if(!request)continue;
   if(item.hasLoaded){
    MemoryRequest load;bool found=false;
    {std::lock_guard<std::mutex> lock(memoryMutex);auto it=memoryRequests.find(item.key);
     if(it!=memoryRequests.end()&&it->second.loaded){load=it->second;found=true;}}
    if(found)DeliverMemory(load);
   }else if(isAsyncDone(request))CompleteMemory(request,RuntimeShapes::Call(api.bundle,request));
  }catch(const std::exception& e){Log("[NATIVE-BUNDLE-COLLECT-GAP] request=%p reason=%s",item.key,e.what());}
  catch(...){}
 }
 for(const auto& item:unloads){
  try{
   if(isAsyncDone(item.request.Get())){
    ReleasedMemory(item.bundle,item.identity);
    std::lock_guard<std::mutex> lock(memoryMutex);auto it=memoryUnloads.find(item.key);
    if(it!=memoryUnloads.end()&&it->second.request.handle==item.request.handle)memoryUnloads.erase(it);
   }
  }catch(const std::exception& e){Log("[NATIVE-BUNDLE-UNLOAD-GAP] request=%p reason=%s",item.key,e.what());}
  catch(...){}
 }
 {std::lock_guard<std::mutex> lock(memoryMutex);memoryWork=!memoryRequests.empty()||!memoryUnloads.empty();}
}
Ref Array(const unsigned char* data,size_t size){
 EiemDirectory::Require(api.byteClass&&il2cpp_array_new&&(!size||data),"rule native Byte array binding/data absent");auto value=Ref::Make(il2cpp_array_new(api.byteClass,size),false);EiemDirectory::Require(value.Get(),"rule native Byte array allocation failed");
 size_t length=0;EiemDirectory::Require(Entry::ArrayLength(value.Get(),&length)&&length==size,"rule native Byte array layout differs");if(length)memcpy((char*)value.Get()+32,data,length);return value;
}
Ref Array(const EiemNativeInput::Bytes& bytes){return Array(bytes.data(),bytes.size());}
void BindMemoryStream(void* bundle,void** assemblies,size_t count){
 api.streamClass=FindClass("System.IO","MemoryStream",assemblies,count);
 api.streamCtor=Exact(api.streamClass,".ctor",{"System.Byte[]","System.Boolean"},"System.Void",false);
 api.nativeStreamClass=FindClass("System.IO","UnmanagedMemoryStream",assemblies,count);
 api.nativeStreamCtor=Exact(api.nativeStreamClass,".ctor",{"System.Byte*","System.Int64"},"System.Void",false);
 if(!Exact(api.nativeStreamClass,"Read",{"System.Byte[]","System.Int32","System.Int32"},"System.Int32",false)||
    !Exact(api.nativeStreamClass,"Seek",{"System.Int64","System.IO.SeekOrigin"},"System.Int64",false)||
    !Exact(api.nativeStreamClass,"get_Length",{},"System.Int64",false))api.nativeStreamCtor=nullptr;
 auto helpers=FindClass("UnityEngine","ManagedStreamHelpers",assemblies,count);
 Require(Exact(helpers,"ManagedStreamRead",{"System.Byte[]","System.Int32","System.Int32","System.IO.Stream","System.IntPtr"},"System.Void",true)&&
             Exact(helpers,"ManagedStreamSeek",{"System.Int64","System.UInt32","System.IO.Stream","System.IntPtr"},"System.Void",true)&&
             Exact(helpers,"ManagedStreamLength",{"System.IO.Stream","System.IntPtr"},"System.Void",true),"rule managed archive stream callbacks absent");
 api.stream=Exact(bundle,"LoadFromStreamInternal",{"System.IO.Stream","System.UInt32","System.UInt32"},"UnityEngine.AssetBundle",true);
 api.streamAsync=Exact(bundle,"LoadFromStreamAsyncInternal",{"System.IO.Stream","System.UInt32","System.UInt32"},"UnityEngine.AssetBundleCreateRequest",true);
 api.streamIcall=api.streamAsyncIcall=nullptr;
 if(il2cpp_resolve_icall){
  if(!api.stream)api.streamIcall=(Api::StreamFn)il2cpp_resolve_icall("UnityEngine.AssetBundle::LoadFromStreamInternal");
  if(!api.streamAsync)api.streamAsyncIcall=(Api::StreamFn)il2cpp_resolve_icall("UnityEngine.AssetBundle::LoadFromStreamAsyncInternal");
 }
}
void* SubmitStream(Ref stream,std::shared_ptr<const void> owner,uint32_t crc,bool asynchronous,std::shared_ptr<EiemInputSpanView::Cursor> view={},std::function<void(void*)> completed={},std::string fileIdentity={},Handoff handoff={}){
 Require(stream.Get()&&
             (asynchronous?(api.streamAsync||api.streamAsyncIcall):(api.stream||api.streamIcall)),"rule archive stream bindings absent");
 uint32_t bufferSize=0u;
 if(view){
  const int64_t viewLen=view->Length();
  if(viewLen>512*1024)bufferSize=256u*1024u;
  else if(viewLen>64*1024)bufferSize=128u*1024u;
 }
 auto icall=asynchronous?api.streamAsyncIcall:api.streamIcall;
 void* args[]={stream.Get(),&crc,&bufferSize};
 // The archive stream entry preserves CAB members and external resource data.
 // LoadFromMemory eagerly decompresses through a different game reader.
 auto result=icall?icall(stream.Get(),crc,bufferSize):RuntimeShapes::Call(asynchronous?api.streamAsync:api.stream,nullptr,args);
 if(result){if(asynchronous)RetainMemory(result,stream,std::move(owner),std::move(view),std::move(completed),std::move(fileIdentity),std::move(handoff));else{
  auto rooted=Ref::Make(result,false);std::lock_guard<std::mutex> lock(memoryMutex);
  memoryBundleFilter.Add(result);
  memoryBundles.emplace(result,MemoryBundle{std::move(rooted),std::move(stream),std::move(owner),std::move(view),{},std::move(fileIdentity)});
  hasMemoryBundles.store(true,std::memory_order_release);
 }}return result;
}
void* LoadMemory(void* array,uint32_t crc,bool asynchronous){
 Require(api.streamClass&&api.streamCtor&&il2cpp_object_new,"rule MemoryStream bindings absent");
 auto stream=Ref::Make(il2cpp_object_new(api.streamClass),false);Require(stream.Get(),"rule MemoryStream allocation failed");
 bool writable=false;void* constructor[]={array,&writable};RuntimeShapes::Call(api.streamCtor,stream.Get(),constructor);
 return SubmitStream(std::move(stream),{},crc,asynchronous);
}
#ifndef EIEM_NATIVE_BUNDLE_API_DEFINED
void* LoadView(const std::shared_ptr<const EiemInputSpanView::View>& view,uint32_t crc,bool asynchronous,std::function<void(void*)> completed={},std::string fileIdentity={},Handoff handoff={}){
#else
void* LoadView(const std::shared_ptr<const EiemInputSpanView::View>& view,uint32_t crc,bool asynchronous,std::function<void(void*)> completed,std::string fileIdentity,Handoff handoff){
#endif
 Require(viewCallbacksReady&&view&&view->Size()&&api.streamClass&&api.streamCtor&&il2cpp_object_new,"compiled native view stream bindings absent");
 // The facade is an empty readable MemoryStream. A missed callback returns
 // EOF, rather than exposing fabricated native pointers or a giant allocation.
 auto empty=Array(nullptr,0);auto stream=Ref::Make(il2cpp_object_new(api.streamClass),false);Require(stream.Get(),"compiled view stream allocation failed");
 bool writable=false;void* args[]={empty.Get(),&writable};RuntimeShapes::Call(api.streamCtor,stream.Get(),args);
 auto cursor=std::make_shared<EiemInputSpanView::Cursor>(view);
 {std::lock_guard<std::mutex> lock(viewMutex);for(auto it=viewStreams.begin();it!=viewStreams.end();)if(it->second.expired())it=viewStreams.erase(it);else ++it;
  Require(viewStreams.emplace(stream.Get(),cursor).second,"compiled view stream pointer reused before retirement");viewStreamsPresent=true;
 }
 return SubmitStream(std::move(stream),{},crc,asynchronous,std::move(cursor),std::move(completed),std::move(fileIdentity),std::move(handoff));
}
void* LoadBytes(const unsigned char* data,size_t size,std::shared_ptr<const void> owner,uint32_t crc,bool asynchronous){
 Require(data&&owner&&size&&size<=INT64_MAX,"rule native stream byte extent differs");
 if(!api.nativeStreamCtor){auto array=Array(data,size);return LoadMemory(array.Get(),crc,asynchronous);}
 auto stream=Ref::Make(il2cpp_object_new(api.nativeStreamClass),false);Require(stream.Get(),"rule native stream allocation failed");
 int64_t length=int64_t(size);
 // IL2CPP passes pointer parameters directly through the argument slot;
 // value parameters such as Int64 are dereferenced by the invoker. Passing
 // &pointer here creates a valid stream over the stack variable, not the input.
 void* constructor[]={const_cast<unsigned char*>(data),&length};
 RuntimeShapes::Call(api.nativeStreamCtor,stream.Get(),constructor);
 // The public two-argument constructor is read-only. The immutable backing
 // survives both async completion and subsequent Bundle seek/read operations.
 return SubmitStream(std::move(stream),std::move(owner),crc,asynchronous);
}
void* LoadBytes(const std::shared_ptr<const EiemNativeInput::Bytes>& bytes,uint32_t crc,bool asynchronous){
 Require(bytes!=nullptr,"rule native stream byte owner absent");auto result=LoadBytes(bytes->data(),bytes->size(),std::shared_ptr<const void>(bytes),crc,asynchronous);if(result){std::lock_guard<std::mutex> lock(memoryMutex);if(asynchronous){auto it=memoryRequests.find(result);if(it!=memoryRequests.end())it->second.bytes=bytes;}else{auto it=memoryBundles.find(result);if(it!=memoryBundles.end())it->second.bytes=bytes;}}return result;
}
uint64_t Clock() {
  LARGE_INTEGER value{};
  QueryPerformanceCounter(&value);
  return uint64_t(value.QuadPart);
}
inline double Ms(uint64_t start) {
  LARGE_INTEGER frequency{};
  QueryPerformanceFrequency(&frequency);
  return frequency.QuadPart ? double(Clock() - start) * 1000.0 / double(frequency.QuadPart) : 0;
}
void Install(void** assemblies, size_t count) {
  Observe([&] {
    Require(RuntimeShapes::enabled && il2cpp_runtime_invoke && il2cpp_gchandle_new && il2cpp_object_new &&
                il2cpp_string_new && il2cpp_class_get_type && il2cpp_type_get_object,
            "generation public load APIs unavailable");
    auto bundle = FindClass("UnityEngine", "AssetBundle", assemblies, count);
    auto request = FindClass("UnityEngine", "AssetBundleCreateRequest", assemblies, count);
    auto assetRequest = FindClass("UnityEngine", "AssetBundleRequest", assemblies, count);
    auto operation = FindClass("UnityEngine", "AsyncOperation", assemblies, count);
    api.load = Exact(bundle, "LoadFromFileAsync",
                     {"System.String", "System.UInt32", "System.UInt64"},
                     "UnityEngine.AssetBundleCreateRequest", true);
    api.byteClass=FindClass("System","Byte",assemblies,count);
    BindMemoryStream(bundle,assemblies,count);
    api.done = Exact(operation, "get_isDone", {}, "System.Boolean", false);
    api.doneIcall = nullptr;
    if (il2cpp_resolve_icall) {
      api.doneIcall = reinterpret_cast<Api::DoneFn>(il2cpp_resolve_icall("UnityEngine.AsyncOperation::get_isDone()"));
      if (!api.doneIcall)
        api.doneIcall = reinterpret_cast<Api::DoneFn>(il2cpp_resolve_icall("UnityEngine.AsyncOperation::get_isDone"));
    }
    api.bundle = Exact(request, "get_assetBundle", {}, "UnityEngine.AssetBundle", false);
    api.assetLoad = Exact(bundle, "LoadAssetAsync_Internal",
                          {"System.String", "System.Type"}, "UnityEngine.AssetBundleRequest", false);
    api.result = Exact(assetRequest, "GetResult", {}, "UnityEngine.Object", false);
    api.unload = Exact(bundle, "Unload", {"System.Boolean"}, "System.Void", false);
    Require(api.load && api.done && api.bundle && api.assetLoad && api.result && api.unload&&
                (api.stream||api.streamIcall)&&(api.streamAsync||api.streamAsyncIcall)&&api.streamClass&&api.streamCtor&&api.byteClass,
            "generation exact public load signatures incomplete");
    auto bindUnload=[](const char* name,void* detour,void** original){
     auto address=il2cpp_resolve_icall?il2cpp_resolve_icall(name):nullptr;
     Require(Entry::InstallAddress(address,name,detour,original),"native Bundle release lifecycle hook absent");
    };
    bindUnload("UnityEngine.AssetBundle::Unload(System.Boolean)",(void*)Unload,(void**)&originalUnload);
    bindUnload("UnityEngine.AssetBundle::UnloadAsync(System.Boolean)",(void*)UnloadAsync,(void**)&originalUnloadAsync);
    if(il2cpp_resolve_icall){
      if(auto unloadAll=il2cpp_resolve_icall("UnityEngine.AssetBundle::UnloadAllAssetBundles(System.Boolean)"))
        Entry::InstallAddress(unloadAll,"UnityEngine.AssetBundle::UnloadAllAssetBundles(System.Boolean)",(void*)UnloadAll,(void**)&originalUnloadAll);
    }
    auto helpers=FindClass("UnityEngine","ManagedStreamHelpers",assemblies,count);
    viewCallbacksReady=Entry::Install(helpers,"ManagedStreamRead",{"System.Byte[]","System.Int32","System.Int32","System.IO.Stream","System.IntPtr"},"System.Void",true,(void*)StreamRead,(void**)&originalStreamRead)&&
     Entry::Install(helpers,"ManagedStreamSeek",{"System.Int64","System.UInt32","System.IO.Stream","System.IntPtr"},"System.Void",true,(void*)StreamSeek,(void**)&originalStreamSeek)&&
     Entry::Install(helpers,"ManagedStreamLength",{"System.IO.Stream","System.IntPtr"},"System.Void",true,(void*)StreamLength,(void**)&originalStreamLength);
    Require(viewCallbacksReady,"compiled native view stream callbacks unavailable");
    enabled = true;
    Log("[NATIVE-BUNDLE-READY] publicAsyncBindings=1 archiveMemoryStream=1 nativeByteStream=%d syncStreamIcall=%d asyncStreamIcall=%d releaseEvents=1 idleBundleQueries=0 diskPreparationNativeCalls=0",int(bool(api.nativeStreamCtor)),int(bool(api.streamIcall)),int(bool(api.streamAsyncIcall)));
  });
}
} // namespace NativeBundle
} // namespace Entry
