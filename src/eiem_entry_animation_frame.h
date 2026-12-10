#pragma once

namespace RuntimeAnimations {
// RuntimeShapes::Update owns the Unity-frame guard. All target adapters observe
// this one clock, after input and generation publication. Binding attachments
// can create author nodes; sample those nodes in the same frame before render.
void Frame(double elapsed,int frame,bool focused) {
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  DemandLoadingProbe::MaterialSwitchFrame();
#endif
  RuntimeGameBones::SyncRigProfiles();
  RuntimeStage::SyncSlotsAndProfiles();
  RuntimeAudio::SyncMasterClocks();
  {EiemLoadPerformance::Scope animation(EiemLoadPerformance::ShapeAnimation);
    RuntimeControls::AdvanceAnimations(elapsed);
    RuntimeStage::AdvanceExtraGroups(elapsed);}
  RuntimeMaterials::DissolveFrame(elapsed);
  RuntimeMaterials::Frame();
  RuntimeControls::AdvanceMaterialTweens(elapsed);
  RuntimeShapes::ApplyOutputs(frame);
  RuntimeBones::Frame();
  RuntimeAttachments::Frame();
  RuntimeAuthorTransforms::Frame();
  RuntimeStage::ApplyStagePosesAndContacts(frame);
  RuntimeStage::UpdateFreeMove(elapsed,focused);
  RuntimeAudio::Frame(focused);
  RuntimeCamera::Frame();
}
}
