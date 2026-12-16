# Skeletons, Body Types, IK & Hand-Contact Pitfalls

Hard-won technical details and quantitative fixes from converting 80+ MMD dances and interactive motions onto Arknights: Endfield rigs.

---

## 1. Verified Endfield vs MMD Skeleton Geometry

All Endfield female characters converge tightly to **3 exact skeletal proportions** (intra-profile variance `< 0.001 m`, measured in Unity meters, Y-up):

| Body Profile | Example Operators | `HeadY` | `PelvisY` | `AnkleY` | Leg Length | UpperArm (`UA`) | Forearm (`FA`) | **`FA / UA`** | Shoulder Width | Arm Drop Angle |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **Loli** | `chr_0034_typhoea`, `chr_0028_wulfa` | `1.269 m` | `0.821 m` | `0.108 m` | `0.713 m` | `0.204 m` | **`0.169 m`** | **`0.83`** | `0.181 m` | `49.0°` |
| **Girl** | `chr_0003_endminf`, `chr_0005_chen`, `chr_0004_pelica` | `1.470 m` | `0.946 m` | `0.155 m` | `0.791 m` | `0.204 m` | **`0.243 m`** | **`1.19`** | `0.209 m` | `48.4°` |
| **Lady** | `chr_0016_laevat`, `chr_0030_zhuangfy`, `chr_0031_mifu` | `1.553 m` | `1.017 m` | `0.149 m` | `0.869 m` | `0.206 m` | **`0.257 m`** | **`1.25`** | `0.217 m` | `47.7°` |

### Why Naive Single-Profile / Pure-FK Retargeting Fails
1. **Extreme `FA/UA` asymmetry**: Upper arm is nearly identical across all 3 body types (`0.204–0.206 m`), while forearm varies massively: Loli is short (`0.83×`), whereas Girl (`1.19×`) and Lady (`1.25×`) have forearms **19–25% longer** than their upper arms. Most MMD models have `FA/UA ≈ 0.87–0.98`.
   - Consequence: Pure FK rotation transfer causes **Girl/Lady hands to overshoot and clip through each other or the chest by 4–10 cm**, while **Loli hands fall short and leave gaps** during claps/touches.
2. **A-Pose rest angles**: Endfield rest arms hang at `~48°–49°` with sloped clavicles (`-15.7°` to `-23.9°`), while MMD models vary wildly (`28.7°` on カスタム少女, `37.4°` on Tda, clavicle `+13.7°` on SHK Haku).
3. **4-segment spine**: Endfield has `Bip001_Pelvis → Bip001_Spine (+7.2–8.6 cm) → Bip001_Spine1 → Bip001_Spine2`, whereas MMD puts `下半身` and `上半身` at the same origin. Leaving `Bip001_Spine1` unanimated creates stiff waist kinks and 5–9 cm shoulder drift during bends.

---

## 2. Pitfall #1 — Hardcoded Tda Fallback vs True Source PMX

- **Symptom**: Shoulders hunch forward ~8–10°, arms sit too high or too wide, hands miss target landmarks, or feet float/sink.
- **Root cause**: Without `source_pmx`, `eiem_vmd_retarget.py` falls back to hardcoded Tda stance directions (`STANCE`, `SOURCE_LEG_LENGTH = 10.6242`). Non-Tda models (YYB, Izumi, カスタム少女, SHK, Baltimore, male rigs) have `10°–28°` clavicle/spine/arm rest-angle differences.
- **Fix**:
  1. Read `eiem_vmd.read(vmd_path).model` to identify the authoring model.
  2. Always supply **`source_pmx`** (CLI `--pmx` / manifest `"pmx"` / Blender `source_pmx_path`) matching that rig family.
  3. The PMX evaluator (`eiem_pmx_skeleton.py`) runs full PMX 2.0/2.1 deformation order `(after_physics, deform_layer, bone_index)`, including `付与親` (grant-parent inheritance like `肩C = -肩P`), `上半身3`, `足先EX`, and PMX CCD IK.

---

## 3. Pitfall #2 — Arm / Hand IK & Leg IK

- **Leg IK (`左足IK` / `右足IK` + `左つま先IK` / `右つま先IK` + `足先EX`)**:
  - Keep `bake_ik=True` so VMD leg IK targets are solved on the source PMX and baked cleanly into `Thigh / Calf / Foot / Toe0`.
  - Watch IK toggle edges (`motion.ik`): `eiem_vmd_import.py` samples `frame - 0.01` and `frame` as protected frames so abrupt IK on/off switches do not blur across intervals.
  - Keep `Toe0` shape relative to pre-direction-aligned `Foot` (already handled in `_sample_body_pmx_eai`) so tiptoe / heel-lift poses stay intact.
- **Arm / Hand IK (`左腕IK`, `右腕IK`, `左手首IK`, `右手首IK`, `左ひじIK`, `IKLeftArm`, `IKRightArm`, `左腕切りIK`)**:
  - Many MMD motions drive arms exclusively through Arm IK while FK `腕`/`ひじ` tracks are nearly empty.
  - Keep `bake_arm_ik=True` and supply `source_pmx` so CCD Arm IK is solved in PMX space first, then transferred via Landmark-Anchored Arm IK.

---

## 4. Pitfall #3 — Hand Claps, Wrist-Through-Palm Clipping & Finger Deformation

We hit **three consecutive failure modes** on dance hand claps (e.g., `Kamippoina`, `RabbitHole`, `KimagureMercy`, `JiMingYue`, `QianZhan`) — avoid repeating them:

1. **Failure A — Pure FK without hand-contact IK**:
   - Girl/Lady palms slice straight through each other on claps; Loli palms hover 3–5 cm apart.
2. **Failure B — Naive wrist-point push / finger post-clamping**:
   - Pushing wrists apart without respecting palm thickness + facing hemisphere caused **1-frame jitter spikes** (bouncing back and forth across the separation threshold) and **mutated finger/thumb angles**, deforming hand gestures!
3. **Verified Fix (already implemented in `eiem_vmd_retarget.py` Pass 5b)**:
   - Keep `preserve_hand_contact=True`, `landmark_arm_ik=True`, `close_facing_claps=True`, `conjugate_fingers=True`.
   - Measure real Endfield hand geometry (`measure_endfield_hand_thickness(bones)`) and compute palm-surface separation along the facing palm normal `n_axis = normalize(n_L - n_R)` with smooth tilt padding (`wrist`, `Finger2` knuckle, extended `Finger1/2` tips).
   - Apply a **single smooth 1×1 palm-slab clearance** (`[Hand_L, Finger2_L]` vs `[Hand_R, Finger2_R]`) BEFORE a **single `dt`-scaled rate-limited EMA** (`alpha_5b`, `max_5b_step = 0.018 * dt_30`) — **ZERO finger/thumb/wrist rotation mutation** and **ZERO multi-stage oscillation**.
   - **Rule of thumb**: Never write a second post-pass that modifies `Finger*` rotations to "push fingers out of clipping"; adjust the palm-center separation vector `dv_des` via 2-bone Arm IK and let `conjugate_fingers=True` preserve natural finger poses.

---

## 5. Pitfall #4 — Twist Bones (`腕捩` / `手捩`) & Wrist Pinching

- **Symptom**: Elbows or wrists collapse / "candy-wrapper" pinch when arms roll 90°+.
- **Root cause**: Legacy code looked for `*_SP_twist_1/2`, which do not exist on Endfield rigs.
- **Fix**: Keep `use_endfield_twist=True`. Endfield's real twist bones are:
  - Upper arm: `Bip001_LUpArmTwist` → `Bip001_LUpArmTwist1` (and `R` equivalents)
  - Forearm: `Bip001_L_ForeTwist` → `Bip001_L_ForeTwist1` (and `R` equivalents)
  - Axial swing-twist distributes roll smoothly onto these twist bones.

---

## 6. Pitfall #5 — `in_place` Trap & `foot_ground_clamp`

- **`in_place=True` breaks stage dances!**
  - Blender GUI `eiem.import_vmd` and `eiem.batch_retarget_vmd` default to `in_place=True` (meant for idle/looping animations).
  - For **all dances with steps, turns across the stage, or multi-dancer formations (2P–7P)**, MUST set **`in_place=False`** so `全ての親` + `センター` horizontal motion matches the choreography and camera VMD!
- **`foot_ground_clamp`**:
  - Useful on flat-floor dances where heel height differences make shoes sink 1–3 cm into the ground.
  - Disable (`foot_ground_clamp=False`) on elevated/jumping/lying scenes or when using explicit `scene_z_offset` / `ref_heel_lift_z`.

---

## 7. Pitfall #6 — Coordinate Conversion & Quaternion Hemisphere Continuity

- **Blender ↔ Unity LH basis** (`((-1,0,0), (0,0,-1), (0,1,0))`):
  - Because this reflection has `det = -1`, conjugating a quaternion requires multiplying the axial vector by `det` (already handled in `convert_vmd_batch.py:unity_samples` and `batch_convert_vmd_collection.py:_convert_bone_samples_fast`).
  - Always enforce **adjacent quaternion hemisphere continuity** (`dot(q[i-1], q[i]) >= 0`, else negate `q[i]`) BEFORE ACL compression! Otherwise ACL interpolates the long 360° arc, causing violent 1-frame limb snaps.

---

## 8. Pitfall #7 — Skirt Clipping During Deep Squats

- Do **not** hack thigh animations to prevent skirt clipping.
- Rely on **`EFF-Functions/Skirt-Auxiliary`** (paired with `EFF >= v2.0.32`), which dynamically drives skirt auxiliary bones & `BeyondBoneCloth` capsules against thigh angles at runtime across all operators and custom Mods.

---

## 9. Manual Polish Workflow in Blender (`EFF_OT_extract_overlay_action`)

When 98% of a dance looks great but a few frames still have character-specific clipping (e.g., wide sleeves or hair):
1. Duplicate the retargeted Blender `Action` (`base_action` → `edited_action`).
2. Manually keyframe-fix only the offending frames/bones in Blender Pose Mode.
3. Run **`eiem.extract_overlay_action`** (`提取防穿模局部覆盖`) with `rot_threshold_deg=0.5`, `pos_threshold=0.0005`.
4. Export the resulting minimal partial-bone overlay Action and bind it via `[StageRule*]` (`overlay=...`, `blend=override`) for that specific body profile or character without re-baking the whole dance!
