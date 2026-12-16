# VMD Camera, Height Scaling, Audio & Facial Morph Pitfalls

Battle-tested rules for 1:1 MMD camera fidelity, zero-drift BGM audio, and clean Endfield facial expressions.

---

## 1. Camera Pitfall #1 — Baked Keyframes vs Lossless `camera.curve=1`

- **Problem with baked 30/60 fps camera sampling**:
  - MMD cameras are authored in **polar orbit space** (`target`, `euler_rot`, `distance`, `fov`) with **6 independent cubic Bezier channels** (`X, Y, Z, Rot, Dist, FOV`) and **1-frame hard cuts** (`dt == 1` frame with large jump).
  - Baking to Cartesian `(eye_pos, quat)` at 30/60 fps causes:
    1. Orbit chord shrinking on fast 180° pans.
    2. Blurry 1-frame interpolation streaks / whip-pans across hard camera cuts if `CONSTANT` / `camera.cuts` is missed.
    3. Loss of exact Bezier easing curves.
- **Verified Best Solution — Lossless Native VMD Curve (`EFF_CAMERA_VMD_CURVES/1`)**:
  - Build the camera clip with `eiem_vmd_import.build_vmd_camera_curve_clip()` and declare in `mod.ini`:
    ```ini
    [ResourceSamples_CamMyDance]
    type=animation-samples
    path=animations/MyDance_镜头.effanim

    [AnimationCamMyDance]
    label=MyDance 镜头
    duration=180.0
    speed_variable=$anim_speed_CamMyDance
    speed=1
    loop=0
    autoplay=0
    sample_rate=60
    camera.curve=1
    camera.space=stage
    camera.height_ref=1.2204
    camera.height_scale_mode=y_only
    samples=ResourceSamples_CamMyDance
    ```
  - `eff.dll` (`src/eiem_camera_animation.h`) evaluates the exact MMD polar orbit + 6-channel Bezier + hard-cut flag at native display FPS (120/144/240 Hz!) using the exact algebraic Unity LH formula:
    - `R_u = Ry(pi - ry) * Rx(-rx) * Rz(-rz)`
    - `tgt_u = (-px * sx, +py * sy + heightOffset, -pz * sz) * scale`
    - `eye_u = tgt_u + R_u * (0, 0, +dist * scale * sd * distanceScale)`
  - Bonus: The `.effanim` payload is **tiny** (just raw VMD keyframes, a few KB instead of several MB!).

---

## 2. Camera Pitfall #2 — Cropped Heads / Full Body Not Visible (`height_ref` & `y_only`)

- **Symptom**: On Endfield characters (`Girl 1.47 m`, `Lady 1.55 m`, `Male ~1.70 m`), a raw MMD camera (`scale = 0.08`, authored for a ~`1.22 m` Tda head height) points at the character's chest/stomach, cuts off their head, or sits too close to show full-body choreography!
- **Root cause**:
  - `eff.dll` computes runtime `heightScale = clamp(leadActor.metrics.height / camera.height_ref, 0.5, 2.0)`.
  - If `camera.height_ref` is `0` (disabled), `heightScale = 1.0` — so a `1.55 m` Lady stands **33 cm taller** than the MMD camera target!
  - If `camera.height_ref` is mistakenly set to `1.47` (Endfield Girl height) while `curve.scale = 0.08` (Tda scale), then Girl gets `1.0` (still cropped!) and Loli (`1.27 m`) gets shrunk to `0.86`!
- **Exact Formula**:
  - **`camera.height_ref = source_pmx_head_y * curve.scale`**
  - For standard Tda / MMD dance cameras (`scale = 0.08`, Tda `HeadY ≈ 15.255` MMD units):
    - **`camera.height_ref = 1.2204`**
    - Resulting live runtime `heightScale`:
      - Loli (`1.269 m`): `1.04×`
      - Girl (`1.470 m`): `1.20×`
      - Lady (`1.553 m`): `1.27×`
      - Male (`~1.70 m`): `1.39×`
- **`camera.height_scale_mode=y_only` vs `uniform`**:
  - **`y_only` (Recommended for ALL dances, especially 2P–7P!)**:
    - `sx = 1.0`, `sz = 1.0` (preserves horizontal stage X/Z target positions so multi-dancer formations stay centered), while **`sy = heightScale` AND polar distance `sd = heightScale`** (keeps exact head-to-foot vertical & distance framing!).
  - **`uniform`**: Scales `X, Y, Z, Dist` all by `heightScale`. Only appropriate for single-actor centered close-up scenes where horizontal target offsets must scale with one actor's body size.
- **Blender GUI camera import note (`eiem.import_vmd_camera`)**:
  - Blender uses `cam_data.sensor_fit = 'VERTICAL'`, `sensor_height = 24.0`, `lens = 24 / (2 * tan(fov / 2))` because MMD VMD FOV is **vertical FOV**. Never treat VMD FOV as horizontal FOV or framing will be drastically zoomed in!
  - Remember players also have live **镜距倍率 (`distanceScale`, `0.5x–2.0x`)** and **机位高度偏移 (`heightOffset`, `-0.5m..+0.5m`)** sliders in the EFF `Insert` panel (`v2.0.32`).

---

## 3. Camera Pitfall #3 — `camera.space=stage` vs `actor`

- Always use **`camera.space=stage`** for dances (locks anchor at stage start pose/yaw, matching MMD world stage).
- Using `actor` makes the camera spin wildly whenever the lead dancer turns or steps sideways.
- If the player turns on「舞台跟随主角色」in the panel, `eff.dll` automatically follows the player's root cleanly.

---

## 4. Audio Pitfalls — Sync Drift, Format & Game BGM Overlap

1. **Always convert BGM to `.wav`** (standard PCM WAV) under `audio/`:
   - Avoid MP3 frame-padding lead-in drift (`~26–50 ms`) across looping/seeking.
2. **Always set `master=Audio<Id>` on `[Timeline*]`** when BGM exists:
   - Locks body animation, facial morphs, camera curve, and prop clips to the exact audio playback clock.
   - Set `mute_game_bgm=1` on `[Audio*]` so the game's background music automatically ducks/mutes while dancing and restores cleanly on stop.
3. **Frame-rate precision**:
   - VMD natively runs at **30.0 fps** (`duration = last_vmd_frame / 30.0`).
   - Make sure the VMD audio offset (if the MMD author trimmed intro silence in the `.wav` vs `.vmd`) is verified by listening to the first beat/clap in-game.
   - Do **not** set `loop=1` on full-song dances (`loop=0` stops cleanly at song end; players can replay or switch tracks with `Home`/`PgUp`/`PgDn`).
4. **Multi-group audio**:
   - EFF's stage engine supports spawning multiple independent groups; duplicate-action groups default to muted so BGM doesn't echo/double-play.

---

## 5. Facial Morph Pitfalls — Silent NO-OP Controls & Crash Avoidance

1. **0-bone NO-OP controls in Endfield Avatars**:
   - Many Endfield characters list a morph name in `morphMappingNames`, but its underlying `RefId` has **0 bones and 0 blendshapes** (e.g., `mouth_laugh_a` is NO-OP on 47/74 avatars; `brow_offset_*` on some avatars).
   - **Fix**: Always pass a valid `avatar_path` (e.g., `girl__data_facemorph_avatar_endminf.json`) to `eiem_vmd_face.map_vmd_morphs()`. It inspects `RefIds` to skip NO-OP controls and automatically selects the first populated fallback in `vmd_face_map.json`!
2. **Additive over-stacking (exploded mouth/eyes)**:
   - MMD dances often trigger overlapping morphs simultaneously (e.g. `あ` + `笑い` + `ワ`).
   - `eiem_vmd_face.normalize_face_tracks()` normalizes mutually exclusive mouth/eye/brow groups so their combined weight stays `<= 1.0`. Never bypass normalization!
3. **Eye gaze (`両目`, `左目`, `右目`)**:
   - Don't forget to sample eye bone tracks via `eiem_vmd_face.sample_eye_gaze_tracks()` into `eye_offset_u/d/l/r_*_ctrl` so dancers actually look at the camera!
4. **Face bone controllers vs raw mesh Shape Keys**:
   - Prefer **native Endfield `face.N.control` (`SkeletalMorphCore`)** declared on `[Animation*]` rather than mesh-specific Shape Keys (`use_shape_keys=False`) so expressions work universally across **every** operator and custom character Mod!
   - Ensure users run **`EFF >= v2.0.31/v2.0.32`** (earlier v2.0.30 had a crash in `ApplyCoreFaceOverride` on `SkeletalMorphCore`, fixed in v2.0.31+).
