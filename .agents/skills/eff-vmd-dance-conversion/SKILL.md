---
name: eff-vmd-dance-conversion
description: >-
  End-to-end runbook and troubleshooting skill for converting MMD VMD dance motions
  (solo, multi-actor, camera, BGM audio, facial morphs, and handheld props like fans)
  into high-quality Endfield Framework (EFF) Format 3 (script_version=3) Action Mods
  across Loli/Girl/Lady/Male body types. Use this skill whenever a user asks to convert,
  retarget, fix, batch-build, or package VMD dance animations, VMD cameras, or PMX
  dance props for Arknights: Endfield (EFF), or asks to diagnose IK, hand-clap clipping,
  finger deformation, camera framing, height scaling, prop black-shadow, or audio sync issues.
---

# EFF VMD Dance Conversion Skill

Use this skill to convert MMD `.vmd` dance assets (motion, camera, facial morphs, audio, and optional handheld `.pmx` props) into production-grade **EFF Format 3 (`script_version=3`)** dance Mods that inherit global body-type detection, stages, actor pools, hotkeys, and the unified Actions panel from `EFF-Functions/MMD-Core`.

> **Core philosophy**: One-click VMD conversion gets you ~80% of the way, but real dance quality comes from **using the true source PMX skeleton**, **lossless VMD camera curves with `y_only` height scaling**, **palm-surface hand-clap anti-clipping without mutating fingers**, **dynamic `parent_bone.N` prop binding**, and **per-body-type (`Loli / Girl / Lady / Male`) verification**.

---

## Quick Decision Tree: Choose the Right Pipeline

| Scenario | Recommended Pipeline | Entry Point |
|---|---|---|
| Single dance or multi-rig (`Loli/Girl/Lady`) dance with visual preview, lossless camera (`camera.curve=1` + `y_only` + auto `height_ref`), BGM audio, and manual keyframe polish in Blender | **Route A: Blender Addon One-Click Dance Wizard (`eiem.import_vmd_dance`)** + optional manual fix (`eiem.extract_overlay_action`) | `tools/Blender/eiem_vmd_import.py` (`EFF_OT_import_vmd_dance`) |
| Multi-song collection, multi-actor choreography (2P–7P), or complex handheld props with dynamic `parent_bone.N` hand switches | **Route B: Headless Blender CLI Batch Pipeline** | `tools/Blender/convert_vmd_batch.py` / `tools/Blender/batch_convert_vmd_collection.py` |

---

## Prerequisites & Inputs to Collect First

Before converting, verify and collect every available input:

1. **Motion `.vmd` file(s)** — one per dancer role (e.g., `Center`, `Left`, `Right`, `BackLeft`, `BackRight`). Check the VMD header `model_name` via `eiem_vmd.read(path).model`.
2. **Matching Source `.pmx` skeleton** (strongly recommended — never silently rely on the hardcoded Tda fallback if the VMD was authored on YYB / Tda-edit / Izumi / カスタム少女 / SHK / Baltimore / male PMX).
3. **Target Endfield Skeleton `.effres` files** (Unity left-handed coordinates) for all needed profiles:
   - `Rig_Loli` (e.g., `chr_0034_typhoea` / `chr_0028_wulfa`, `HeadY = 1.269 m`, `FA/UA = 0.83`)
   - `Rig_Girl` (e.g., `chr_0003_endminf`, `HeadY = 1.470 m`, `FA/UA = 1.19`)
   - `Rig_Lady` (e.g., `chr_0016_laevat`, `HeadY = 1.553 m`, `FA/UA = 1.25`)
   - `Rig_Male` (optional; falls back cleanly to `Lady` in `[Variant*]` if no male rig is baked)
4. **Optional Camera `.vmd`** — verify `bool(eiem_vmd.read(cam_path).camera)`.
5. **Optional BGM Audio** — convert `.mp3`/`.ogg`/`.flac` to uncompressed PCM **`.wav`** (44.1 kHz or 48 kHz) for zero-drift playback as `master=Audio<Id>`.
6. **Optional Face Avatar JSON** — e.g. `girl__data_facemorph_avatar_endminf.json` so `eiem_vmd_face.py` filters out 0-bone NO-OP controls (such as `mouth_laugh_a` on most avatars).
7. **Optional Handheld Prop `.pmx` + Prop `.vmd`** (folding fan, round fan, mic, umbrella, etc.).
8. **Runtime baseline**: `EFF >= v2.0.32` + `EFF-Functions` (`MMD-Core` + `Skirt-Auxiliary`).

---

## Step-by-Step Conversion Workflow

### Step 1 — Audit Inputs Before Baking
Run a quick inspection with `eiem_vmd.read()` on every motion/camera VMD:
- Record `motion.model` (to match the true source PMX), last frame, and duration (`last_frame / 30.0`).
- Check whether the VMD uses **Arm/Hand IK** (`左腕IK`, `右腕IK`, `IKLeftArm`, `IKRightArm`, `左手首IK`, `左ひじIK`) or **Toe EX** (`左足先EX`, `右足先EX`).
- Check whether `全ての親` / `センター` has horizontal locomotion:
  - **Solo/multi-actor dances with stage choreography or floor movement**: MUST set **`in_place=False`**! (Use **`eiem.import_vmd_dance`** which defaults to `in_place=False`, `close_facing_claps=True`, `camera.curve=1`, `y_only`, and auto `height_ref`; note `eiem.import_vmd` still defaults to `in_place=True` for idle loops.)
- Check if camera VMD exists and compute `source_head_y * scale` (typically `15.255 * 0.08 = 1.2204 m` for Tda-height models) for `camera.height_ref`.

### Step 2 — Retarget Body, Hands, IK & Facial Morphs
Follow [references/skeleton-and-ik-pitfalls.md](./references/skeleton-and-ik-pitfalls.md) for every setting and edge case:
- Always pass explicit **`source_pmx`** when available.
- Recommended `RetargetCompensation` defaults for dances:
  - `bake_ik=True`, `bake_arm_ik=True`
  - `split_spine1=True` (prevents stiff lower-back kinks on Endfield's 4-segment spine)
  - `use_endfield_twist=True` (drives native `Bip001_L/RUpArmTwist(1)` and `Bip001_L/R_ForeTwist(1)` so wrists/elbows never candy-wrapper twist)
  - `conjugate_fingers=True` (conjugates finger local axes by palm rest-frame delta; prevents 10–20° bent-finger drift)
  - `preserve_hand_contact=True`, `landmark_arm_ik=True`, `close_facing_claps=True` (fixes Loli short-forearm reach gaps & Girl/Lady long-forearm clap clipping without distorting fingers)
  - `foot_ground_clamp`: set `False` when choreography has intentional jumps/lifts/elevations or tuned `scene_z_offset`; enable only when feet visibly sink into the floor on flat dances.
- Sample rate:
  - **`60` fps** for smooth dance curves, or **`30` fps exact integer VMD grid** (`[float(i) for i in range(end_i + 1)]`) to avoid fractional cubic-Bezier overhead on large collections.
- Facial morphs: pass `avatar_path` to `eiem_vmd_face.map_vmd_morphs()` so 0-bone NO-OP controls automatically fall back to active Endfield face controllers, and keep eye gaze (`両目`/`左目`/`右目`) enabled.

### Step 3 — Convert Camera & Audio
Follow [references/camera-audio-and-faces.md](./references/camera-audio-and-faces.md):
- **Preferred (1:1 native MMD fidelity)**: Export VMD camera using `build_vmd_camera_curve_clip()` (`EFF_CAMERA_VMD_CURVES/1`) with:
  - `camera.curve=1`
  - `camera.space=stage`
  - `camera.height_ref=1.2204` (or actual `source_pmx_head_y * scale`)
  - `camera.height_scale_mode=y_only` (scales vertical Y and polar framing distance proportionally to character height while preserving multi-actor horizontal X/Z framing!)
- **Blender Addon GUI (`eiem.import_vmd_dance` / `eiem.import_vmd_camera`)**: Now defaults to **`use_vmd_curve=True`** (`camera.curve=1`), **`camera_space='stage'`**, **`height_scale_mode='y_only'`**, and **`auto_height_ref=True`** (auto-computing `source_pmx_head_y * 0.08` or Tda `1.2204 m`). Uncheck「无损原版 VMD 曲线」only if you manually edited the Blender camera FCurves and want to export the edited sampled curves instead.
- **Audio**: Place `.wav` under `audio/`, declare `[ResourceAudio*]` + `[Audio*]` with `mute_game_bgm=1`, and set **`master=Audio<Id>`** in `[Timeline*]` so body, camera, props, and music stay strictly locked to the audio clock.

### Step 4 — Convert Handheld / Stage Props (If Any)
Follow [references/props-and-mod-ini.md](./references/props-and-mod-ini.md):
- Pack prop `.pmx` into a **standalone zero-override Format 3 Mod** (`props/Prop_<Name>/`) exporting a global `[ActorPrefab<Name>]`.
- **Prevent black shadow / overlapping-face artifacts**:
  - Never leave coincident double-sided coplanar polygons with conflicting normals or broken tangents.
  - Split front/back faces into distinct meshes/materials with `_Cull=2` (back-face culling) whenever front & back art differ (e.g. folding fans), or use `_Cull=0` ONLY on clean single-sheet zero-overlap geometry.
  - Use a non-skin cloth/prop game material template with explicit flat normal (`(128,128,0,255)`), clean metallic/gloss, black emission, `_BumpScale=0`, `_EnableOutlineMask=0`, `_DisableRainEffectOnMaterial=0`.
- **Prevent floating/detaching handheld props**:
  - Bake prop motion in the active holding hand bone's local frame (per body profile `Loli/Girl/Lady`) and declare time-keyed **`parent_bone.N=<seconds>:<boneName>`** (e.g. `0:Bip001_R_Hand`, `103.3:Bip001_L_Hand`, `105.6:Bip001_R_Finger12`) inside `[Animation<Prop>_<Profile>]`.
  - Switch per-profile prop animations via `[StageRule*]` with `when=ActorSlotDanceLead.profile == "loli"` + `overlay=...` + `blend=override`.

### Step 5 — Assemble Clean Format 3 `mod.ini` (Inherit `MMD-Core`)
Follow the templates in [references/props-and-mod-ini.md](./references/props-and-mod-ini.md):
- Set `format=3`, `type=logic`, `controls=ini`, `script_version=3`.
- **Do NOT duplicate** `[RigProfile*]`, `[ActorPoolDefault]`, global hotkeys, or `[UIActionsHost]` — inherit them from `EFF-Functions/MMD-Core`.
- Set `collection=舞蹈` on dance `[Stage*]` sections so separate dance packs automatically merge under the same top-level collection in the Actions panel.
- Wire `[Variant*]` with `default=..._Girl`, `profile.loli=..._Loli`, `profile.lady=..._Lady`, `profile.male=..._Lady` (or `_Male`).

### Step 6 — Validate, Polish & Package
Never ship a converted dance without passing all 5 checks:
1. **Manifest & ACL validation**: Validate `mod.ini` via `EFF_AuthorAssets_ValidateManifestW` (from `eff_author_assets_format3.dll`) — must return `0` with zero missing files.
2. **Quantitative hand/foot audit** (optional Python check or Blender scrub): Inspect clap frames, crossed-arm frames, deep squats, and floor contact across **Loli, Girl, and Lady**; if specific frames still clip, hand-edit in Blender and extract a minimal delta with **`eiem.extract_overlay_action`** (`EFF_OT_extract_overlay_action`).
3. **In-game verification (`F10` hot-reload)**:
   - Test across **Loli**, **Girl**, and **Lady** operators (e.g., `typhoea`, `endminf`, `laevat`) in both **Replace Mode** and **Free Mode (3D gizmo)**.
   - Check camera framing (no cropped head, no 1-frame cut whip-pan, no floor clipping), audio sync, facial expressions, skirt behavior (with `EFF-Functions/Skirt-Auxiliary` enabled), and prop attachment during fast spins/hand swaps.
   - Check `plugin/eff_log.txt` for zero `[ERROR]` / `[CAMERA-ANIMATION-GAP]` / missing resource warnings.
4. **Clean packaging**: Exclude personal `state.ini` files from every folder, verify every relative path in `mod.ini`, and run ZIP CRC integrity check (`zipfile.testzip()`).

---

## Deep-Dive References

Load only the reference file relevant to the current problem:
- **Skeletons, Body Types, IK, Hand Claps & Manual Polish**: [references/skeleton-and-ik-pitfalls.md](./references/skeleton-and-ik-pitfalls.md)
- **Cameras (`camera.curve=1`), Height Scaling, Audio & Facial Morphs**: [references/camera-audio-and-faces.md](./references/camera-audio-and-faces.md)
- **Handheld Props (Black Shadows / Dynamic Hand Binding) & Format 3 `mod.ini` Templates**: [references/props-and-mod-ini.md](./references/props-and-mod-ini.md)
