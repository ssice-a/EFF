# Handheld Props & Format 3 `mod.ini` Templates

Complete guide for converting MMD props (folding fans, round fans, umbrellas, chairs, poles) without black shadows or floating hands, plus production `script_version=3` `mod.ini` templates.

---

## 1. Prop Pitfall #1 — Overlapping / Double-Sided Face Black Shadows

This is the #1 visual bug when importing MMD fans, ribbons, paper, or flat props into Endfield's Unity NPR/cloth shader:

- **Symptom**: One side or the folds of a fan render pitch-black or flicker with dark shadow bands even in bright daylight.
- **Root causes**:
  1. MMD `.pmx` props often duplicate the exact same thin sheet twice back-to-back with `< 0.5 mm` separation or inverted winding → self-shadowing / Z-fighting / flipped normals.
  2. Using a game character **skin** shader instead of a **cloth/prop** shader, or leaving inherited normal/AO/metallic-gloss maps from a character body material (which inject character skin shadow ramps and body normal wrinkles onto the prop!).
  3. Unhidden author instruction/credit meshes inside the PMX (e.g. `読んだら消してね素材` in `零式舞扇1.3_漆.pmx`).
- **Verified Fixes** (proven in `build_new_fan_props.py` on `Prop_FoldingFan` & `Prop_ZeroFan`):
  1. **Filter hidden/credit materials** before exporting PMX geometry.
  2. **Clean normals & culling**:
     - If front and back have **different textures** (like `Prop_ZeroFan` front calligraphy `mo1.jpg` & back `mo2.jpg`): split into **separate parts/materials** (`PartZeroFanFront`, `PartZeroFanBack`), ensure outward-pointing normals with clean physical separation (never coplanar zero-thickness duplicates), and set **`_Cull = 2`** (standard backface culling)!
     - If it is a **single thin sheet** with no back-duplicate (like a single-plane silk round fan): set **`_Cull = 0`** (double-sided) with clean uniform outward normal.
  3. **Use a clean non-skin cloth shader template** (e.g. `M_npc_major_chenpast_cloth_01`) with neutral companion maps:
     - `_BaseMap`: prop albedo PNG (converted RGBA)
     - `_BumpMap`: flat normal map `(128, 128, 0, 255)` + `_BumpScale = 0`
     - `_MetallicGlossMap`: clean matte/semi-gloss `(0, 255, 180, 90)`
     - `_EmissionMap`: pure black `(0, 0, 0, 255)`
     - `_EnableAlphaTest = 0`, `_AlphaClip = 0`, `_EnableOutlineMask = 0`, `_DisableRainEffectOnMaterial = 0`
  4. **Pack props as standalone zero-override Format 3 sub-mods** under `props/Prop_<Name>/` exporting a global `[ActorPrefab<Name>]`:
     ```ini
     [Mod]
     format=3
     id=Prop_MyFan
     type=logic
     controls=ini
     assembly_version=1
     key_switch_enabled=1
     script_version=3

     ; [Texture*], [Material*], [Mesh*], [Part*], [SkeletonRig_MyFan] ...

     [ActorPrefabMyFan]
     scope=global
     label=我的折扇
     skeleton=SkeletonRig_MyFan
     parts=PartMyFanFrame, PartMyFanFront, PartMyFanBack
     ```

---

## 2. Prop Pitfall #2 — Floating / Detaching Fans During Fast Spins & Hand Swaps

- **Symptom**: Baking a fan in world/stage space causes it to lag behind or float 5–15 cm away from the character's hand whenever the dancer switches body type (`Loli` vs `Lady` arm length differs by 8+ cm!) or spins the fan fast (`寄明月`, `千盏`).
- **Root cause**: World-space prop tracks ignore the target Endfield skeleton's actual hand trajectory and arm proportions.
- **Verified Fix — Time-Keyed Dynamic Bone Parenting (`parent_bone.N`) + Per-Profile Local Baking**:
  1. For each body profile (`Loli`, `Girl`, `Lady`), evaluate the target Endfield hand/finger world transform at every frame and convert the prop's source transform into the **local space of the currently holding bone** (`inv(T_hand_world) @ T_prop_world`).
  2. Declare dynamic mid-dance hand switches directly on the prop's `[Animation*]` section using **`parent_bone.N=<seconds>:<boneName>`**:
     ```ini
     [AnimationMyDance_Fan_Girl]
     label=MyDance 折扇 (Girl)
     duration=145
     speed_variable=$anim_speed_MyDance_Fan_Girl
     speed=1
     loop=0
     autoplay=0
     sample_rate=60
     clock=clip
     parent_bone.0=0:Bip001_R_Hand
     parent_bone.1=103.3:Bip001_L_Hand
     parent_bone.2=105.6:Bip001_R_Finger12
     parent_bone.3=112.333333:Bip001_R_Hand
     samples=ResourceSamples_MyDance_Fan_Girl
     ```
  3. On the dance `[Timeline*]`, bind the Girl fan clip by default and override for `Loli` and `Lady/Male` using **`[StageRule*]`**:
     ```ini
     [ActorSlotDanceFan]
     label=道具：折扇 (Prop_MyFan)
     role=prop
     default=author:ActorPrefabMyFan
     parent_slot=ActorSlotDanceLead
     visible=1
     allow_squad=false
     allow_game=false

     [TimelineMyDance]
     label=我的折扇舞 (含折扇)
     stage=StageDanceSoloFan
     slot.ActorSlotDanceLead=VariantMyDance_Lead
     slot.ActorSlotDanceFan=MyDance_Fan_Girl
     clips=CamMyDance, AudioMyDance
     master=AudioMyDance
     loop=0

     [StageRuleMyDanceFanLoli]
     slot=ActorSlotDanceFan
     timelines=TimelineMyDance
     when=ActorSlotDanceLead.profile == "loli"
     overlay=MyDance_Fan_Loli
     blend=override

     [StageRuleMyDanceFanLady]
     slot=ActorSlotDanceFan
     timelines=TimelineMyDance
     when=ActorSlotDanceLead.profile == "lady" || ActorSlotDanceLead.profile == "male"
     overlay=MyDance_Fan_Lady
     blend=override
     ```
  - Result: 0.00 mm hand drift during spins, tosses, and hand swaps across Loli, Girl, and Lady!

---

## 3. Clean Format 3 (`script_version=3`) Dance `mod.ini` Templates

All templates below assume the user has **`EFF-Functions/MMD-Core`** installed (which already provides global `RigProfileLoli/Girl/Lady/Male`, `ActorSlotCenter/Partner/Left/Right/BackLeft/BackRight`, `ActorPoolDefault`, stage hotkeys, and the Actions tab).

### Directory Layout
```text
MyDancePack/
├── mod.ini
├── skeletons/
│   ├── Rig_Loli.effres
│   ├── Rig_Girl.effres
│   └── Rig_Lady.effres
├── animations/
│   ├── MySong_Lead_(Loli).effanim
│   ├── MySong_Lead_(Girl).effanim
│   ├── MySong_Lead_(Lady).effanim
│   └── MySong_镜头.effanim
├── audio/
│   └── MySong_BGM.wav
└── props/                       # optional standalone Format 3 sub-mods
    └── Prop_MyFan/
        ├── mod.ini
        ├── meshes/...
        ├── materials/...
        ├── skeletons/...
        └── textures/...
```

### Template A — Solo Dance (with Camera + Audio, Auto-Merged into `舞蹈`)
```ini
[Mod]
format=3
id=MyDancePack
type=logic
controls=ini
assembly_version=1
key_switch_enabled=1
script_version=3

[Constants]
persist $anim_speed_MySong_Lead_Girl=1
persist $anim_speed_MySong_Lead_Lady=1
persist $anim_speed_MySong_Lead_Loli=1
persist $anim_speed_CamMySong=1

[SkeletonRig_Loli]
type=skeleton
path=skeletons/Rig_Loli.effres

[SkeletonRig_Girl]
type=skeleton
path=skeletons/Rig_Girl.effres

[SkeletonRig_Lady]
type=skeleton
path=skeletons/Rig_Lady.effres

[ResourceSamples_MySong_Lead_Girl]
type=animation-samples
path=animations/MySong_Lead_(Girl).effanim

[AnimationMySong_Lead_Girl]
label=MySong 主舞 (Girl)
duration=180.0
speed_variable=$anim_speed_MySong_Lead_Girl
speed=1
loop=0
autoplay=0
sample_rate=60
clock=clip
; face.0.skeleton=Rig_Girl / face.0.control=... (auto-generated by exporter)
samples=ResourceSamples_MySong_Lead_Girl

; Repeat [ResourceSamples_*] + [Animation*] for Lady and Loli ...

[ResourceSamples_CamMySong]
type=animation-samples
path=animations/MySong_镜头.effanim

[AnimationCamMySong]
label=MySong 镜头
duration=180.0
speed_variable=$anim_speed_CamMySong
speed=1
loop=0
autoplay=0
sample_rate=60
camera.curve=1
camera.space=stage
camera.height_ref=1.2204
camera.height_scale_mode=y_only
samples=ResourceSamples_CamMySong

[ResourceAudioMySong]
type=audio
path=audio/MySong_BGM.wav

[AudioMySong]
resource=ResourceAudioMySong
label=MySong BGM
duration=180.0
volume=0.9
loop=0
autoplay=0
mute_game_bgm=1

[ActorSlotDanceLead]
label=主舞（女干员优先 / 可任选）
role=actor
default=game:chr_0003_endminf
visible=1
allow_squad=true
allow_game=true

[StageDanceSolo]
label=舞蹈单人舞台
collection=舞蹈
mode=replace
anchor=latched
gizmo=true
gizmo_axes=true
auto_gizmo=auto
placement_preview=auto
ground_snap=true
max_groups=12
slots=ActorSlotDanceLead

[VariantMySong_Lead]
default=MySong_Lead_Girl
profile.loli=MySong_Lead_Loli
profile.lady=MySong_Lead_Lady
profile.male=MySong_Lead_Lady

[TimelineMySong]
label=我的单人舞
stage=StageDanceSolo
slot.ActorSlotDanceLead=VariantMySong_Lead
clips=CamMySong, AudioMySong
master=AudioMySong
loop=0
```

### Template B — Multi-Actor Dance (2P / 3P / 5P Reusing Global `MMD-Core` Slots)
Reuse `ActorSlotCenter`, `ActorSlotPartner`, `ActorSlotLeft`, `ActorSlotRight`, `ActorSlotBackLeft`, `ActorSlotBackRight` directly from `EFF-Functions/MMD-Core`:
```ini
[StageDanceTrio]
label=舞蹈三人舞台
collection=舞蹈
mode=replace
anchor=latched
gizmo=true
gizmo_axes=true
auto_gizmo=auto
placement_preview=auto
ground_snap=true
max_groups=12
slots=ActorSlotCenter, ActorSlotLeft, ActorSlotRight

[TimelineMyTrio]
label=我的三人舞 (3P)
stage=StageDanceTrio
slot.ActorSlotCenter=VariantMyTrio_Center
slot.ActorSlotLeft=VariantMyTrio_Left
slot.ActorSlotRight=VariantMyTrio_Right
clips=CamMyTrio, AudioMyTrio
master=AudioMyTrio
loop=0
```

---

## 4. Packaging & Release Checklist

1. **Validate `mod.ini`** with `EFF_AuthorAssets_ValidateManifestW` (exit code `0`) and confirm every relative `path=` file exists.
2. **Delete / exclude `state.ini`** from the mod folder and every `props/*/` subfolder before zipping.
3. **Never ship `eff.ini` or global `MMD-Core` duplicates** inside a dance pack; tell users to install `EFF >= v2.0.32` + `EFF-Functions` (`MMD-Core` + `Skirt-Auxiliary`).
4. **Verify ZIP integrity** (`zipfile.testzip() is None`) and test by extracting into `plugin/mods/` and pressing **`F10`** in-game.
