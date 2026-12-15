#pragma once
namespace Entry {

namespace RuntimeAnimations {
// RuntimeShapes::Update owns the Unity-frame guard. All target adapters observe
// this one clock, after input and generation publication. Binding attachments
// can create author nodes; sample those nodes in the same frame before render.
void Frame(double elapsed,int frame,bool focused) {
  RuntimeGameBones::SyncRigProfiles();
  RuntimeStage::SyncSlotsAndProfiles();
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
  {EiemLoadPerformance::Scope animation(EiemLoadPerformance::ShapeAnimation);
    RuntimeControls::AdvanceAnimations(elapsed,RuntimeStage::IsInLoadingOrTransition());}
  RuntimeMaterials::DissolveFrame(elapsed);
  RuntimeMaterials::Frame();
  RuntimeControls::AdvanceMaterialTweens(elapsed);
  RuntimeShapes::ApplyOutputs(frame);
  RuntimeBones::Frame();
  RuntimeAttachments::Frame();
  RuntimeAuthorTransforms::Frame();
  RuntimeStage::UpdateFreeMove(elapsed,focused);
  RuntimeStage::ApplyStagePosesAndContacts(frame);
  RuntimeAudio::Frame(focused);
  RuntimeCamera::Frame();
}
}
} // namespace Entry
