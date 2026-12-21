#pragma once
namespace Entry {

void ReportRuntimeMemory() noexcept {
  if(RuntimeControls::nativeSceneLoading||RuntimeStage::IsInLoadingOrTransition())return;
  static ULONGLONG next=0;
  const auto now=GetTickCount64();
  if(now<next)return;
  next=now+30000;
  try{
    StartupDependencies::PruneProxySnapshots();
    FullResourceReload::PruneExpiredCaches([](void* deadRoot, bool rootStillAlive) noexcept {
      Entry::NotifyOwnerReleasing(
          deadRoot,
          rootStillAlive ? Entry::ReleaseKind::HelperRelease : Entry::ReleaseKind::DeadKeyPrune);
    });
    RuntimeShapes::SweepDeadRuntimeState();
    RuntimeShapes::PruneCached();
    UnityApi::PruneDeadEngagedRoots();
    RuntimeGlobalBonePoses::PruneDeadRoots();
    RuntimeGlobalCloth::PruneDeadState();
    PhysicsRuntime::PruneExpired();
    DemandLoadingProbe::PruneDeadState();
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    DemandLoadingProbe::PruneDeadVersionedProxies();
#endif
    if(settings.DetailedDiagnostics()){
      using MemoryFn=BOOL(WINAPI*)(HANDLE,PPROCESS_MEMORY_COUNTERS,DWORD);
      static const auto query=reinterpret_cast<MemoryFn>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"K32GetProcessMemoryInfo"));
      PROCESS_MEMORY_COUNTERS_EX memory{};memory.cb=sizeof(memory);
      const bool measured=query&&query(GetCurrentProcess(),reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&memory),sizeof(memory));
      size_t bundleRequests=0,bundles=0,bundleUnloads=0;
      {std::lock_guard<std::mutex> lock(NativeBundle::memoryMutex);
        bundleRequests=NativeBundle::memoryRequests.size();bundles=NativeBundle::memoryBundles.size();
        bundleUnloads=NativeBundle::memoryUnloads.size();}
      Log("[EFF-RUNTIME-MEMORY] frame=%d processCounters=%d privateBytes=%llu workingSetBytes=%llu nativeRequests=%zu nativeBundles=%zu nativeUnloads=%zu dissolveMasks=%zu",
        RuntimeShapes::lastFrame,int(measured),(unsigned long long)memory.PrivateUsage,
        (unsigned long long)memory.WorkingSetSize,bundleRequests,bundles,bundleUnloads,
        RuntimeMaterials::DissolveTextureCount());
    }
  }catch(const std::exception& error){Log("[EFF-RUNTIME-MEMORY-GAP] reason=%s",error.what());}
}

void CommitPendingReload() {
  FullResourceReload::PollControlledClones();
  DemandGenerationReload::Frame();
  NativeBundle::CollectMemory();
  ::Entry::EffectDebug::Frame();
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  DemandLoadingProbe::PumpSharedRetirements();
  if(!RuntimeControls::nativeSceneLoading&&!RuntimeStage::IsInLoadingOrTransition())
    DemandLoadingProbe::FlushDeferredCaches(false);
#endif
  ReportRuntimeMemory();
#if defined(EIEM_NATIVE_ANIMATION_PROBE)
  ::Entry::NativeAnimationProbe::Frame();
#endif
#if defined(EIEM_LOAD_PERF)
  if(EiemLoadPerformance::RuntimeSampleDue()){
    using W=EiemLoadPerformance::Workload;using EiemLoadPerformance::Set;
    Set(W::Mods,RuntimeControls::controlGraph?RuntimeControls::controlGraph->size():0);
    Set(W::Parts,FullResourceReload::liveParts.size());Set(W::UIModels,FullResourceReload::liveUIModels.size());Set(W::PendingUI,FullResourceReload::pendingUIModels.size());
    size_t cachedShapes=0,captureGroups=0,liveSnaps=0;
    RuntimeShapes::TelemetryCounts(cachedShapes,captureGroups,liveSnaps);
    Set(W::ShapeBindings,RuntimeShapes::bound.size());Set(W::ShapeCache,cachedShapes);Set(W::CaptureGroups,captureGroups);Set(W::CaptureSnapshots,liveSnaps);
    Set(W::MaterialBindings,RuntimeMaterials::BoundCount());size_t active=0,channels=0;
    for(const auto& row:RuntimeControls::animations){active+=row.second.ActiveCount();channels+=row.second.output.size();}
    Set(W::ActiveAnimations,active);Set(W::AnimationChannels,channels);Set(W::EffectBindings,RuntimeAttachments::bindings.size());size_t instances=0,quarantined=0;uint64_t archiveBytes=0;
    for(const auto& row:RuntimeAttachments::bindings)instances+=bool(row.second.instance);
    for(const auto& g:EffectDebug::generations){quarantined+=g->quarantined;for(const auto& b:g->manifest->bundles)archiveBytes+=b.Size();}
    for(const auto& instance:EffectDebug::retiredInstances)quarantined+=instance->quarantined;
    Set(W::EffectInstances,instances);Set(W::EffectGenerations,EffectDebug::generations.size());Set(W::EffectRetired,EffectDebug::retiredInstances.size());Set(W::EffectQuarantined,quarantined);Set(W::EffectArchiveBytes,archiveBytes);
    Set(W::RetainedGenerations,0);Set(W::Routes,0);
    EiemLoadPerformance::FinishRuntimeSample();
  }
#endif
}
} // namespace Entry
