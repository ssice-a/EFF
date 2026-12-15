// TU3: Zero-IL2CPP Audio Engine (WASAPI/WAV/MF), ACL Decompression, IK, Cloth & Compositor Core.
// Archived into bin/eff_core.lib for standalone unit tests and linked into eff.dll.
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX
#define EIEM_IMPL_AUDIO_ANIM_MATH 1

#include "eiem_math_3d.h"
#include "eiem_skin_math.h"
#include "eiem_animation_samples.h"
#include "eiem_sampled_animation.h"
#include "eiem_author_bone_animation.h"
#include "eiem_camera_animation.h"
#include "eiem_camera_fade_core.h"
#include "eiem_capture_skin_palette.h"
#include "eiem_chain_pose.h"
#include "eiem_contact_ik.h"
#include "eiem_shape_animation_player.h"
#include "eiem_anim_timeline_engine.h"
#include "eiem_renderer_compositor_core.h"
#include "eiem_audio_engine.h"
#if defined(EIEM_ANIMATION_ACL)
#include "eiem_animation_acl.h"
#endif
