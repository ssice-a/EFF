#pragma once
namespace Entry {

namespace RuntimeAnimations {
// RuntimeShapes::Update owns the Unity-frame guard. All target adapters observe
// this one clock, after input and generation publication. Binding attachments
// can create author nodes; sample those nodes in the same frame before render.
void Frame(double elapsed,int frame,bool focused) {
  const bool perf = RuntimePerf::IsSampling();
  auto now = [&]() noexcept { return perf ? RuntimeShapes::FramePerfState::Now() : 0; };
  const int64_t t0 = now();
  RuntimeGameBones::SyncRigProfiles();
  const int64_t t1 = now();
  RuntimeStage::SyncSlotsAndProfiles();
  const int64_t t2 = now();
  {
    static uint64_t lastAnimSceneRev=0;
    const uint64_t curAnimSceneRev=RuntimeStage::SceneTransitionRevision();
    if(curAnimSceneRev!=lastAnimSceneRev){
      lastAnimSceneRev=curAnimSceneRev;
      RuntimeShapes::SweepDeadRuntimeState();
    }
  }
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  DemandLoadingProbe::MaterialSwitchFrame();
#endif
  RuntimeAudio::SyncMasterClocks();
  const int64_t t3 = now();
  {EiemLoadPerformance::Scope animation(EiemLoadPerformance::ShapeAnimation);
    RuntimeControls::AdvanceAnimations(elapsed,RuntimeStage::IsInLoadingOrTransition());}
  const int64_t t4 = now();
  {
    EiemFrameTrace::Span material(EiemFrameTrace::Kind::Material);
    RuntimeMaterials::DissolveFrame(elapsed);
    RuntimeMaterials::Frame();
    RuntimeControls::AdvanceMaterialTweens(elapsed);
  }
  const int64_t t5 = now();
  {
    EiemFrameTrace::Span shapes(EiemFrameTrace::Kind::Shapes);
    RuntimeShapes::ApplyOutputs(frame);
  }
  const int64_t t6 = now();
  RuntimeBones::Frame();
  RuntimeAttachments::Frame();
  RuntimeAuthorTransforms::Frame();
  const int64_t t7 = now();
  RuntimeStage::UpdateFreeMove(elapsed,focused);
  RuntimeStage::ApplyStagePosesAndContacts(frame);
  RuntimeAudio::Frame(focused);
  RuntimeCamera::Frame();
  const int64_t t8 = now();
  if (perf) {
    RuntimePerf::AddBucketTicks(EiemPerf::Bucket::Animation, (t1 - t0) + (t4 - t3) + (t7 - t6));
    RuntimePerf::AddBucketTicks(EiemPerf::Bucket::StageAudio, (t2 - t1) + (t3 - t2) + (t8 - t7));
    RuntimePerf::AddBucketTicks(EiemPerf::Bucket::SurfaceMaterial, t5 - t4);
    RuntimePerf::AddBucketTicks(EiemPerf::Bucket::Shapes, t6 - t5);
  }
}
}
} // namespace Entry
