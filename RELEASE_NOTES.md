# EFF v2.0.49

- **Materials and transparency** ([#19](https://github.com/ssice-a/EFF/issues/19), [#26](https://github.com/ssice-a/EFF/issues/26), [#37](https://github.com/ssice-a/EFF/issues/37)): Restore the previous effect material and carry the selected color and opacity to its replacement. Sliders regain control when a dissolve, animation or temporary override ends. Silent swaps are detected on the next scheduled check, not necessarily in the same frame.
- **Story characters and physics** ([#30](https://github.com/ssice-a/EFF/issues/30)): Retire only the renderers actually replaced or hidden by a partial overlay. Keep unrelated parts and additive sources bound. After F10 removes the last weight rule, retained physics components use their authored weights again.
- **Animation and loading**: Preserve the current shape when playback stops or changes tracks, including afterimages. Reuse model inputs and type metadata, reduce duplicate snapshot work and record frame timings for investigating stalls. These changes do not eliminate game-side loading pauses.
- **Visibility and controls**: Apply saved LOD preferences at startup, keep F11 comparisons reversible and preserve appearance choices across reloads. Animation shortcuts now respect modifiers on both tap and hold.

Download `EFF_v2.0.49_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods. Photo-mode and intermittent character visibility fixes still need in-game confirmation.

# EFF v2.0.48

- **Character LOD ([PR #44](https://github.com/ssice-a/EFF/pull/44))**: Correct the distance multiplier for Characters & NPCs. This addresses premature detail loss affecting some EFMI parts and character shadows. Thanks to @BakaMai for the fix. All Scene and the default Off setting are unchanged.
- **Stage and F11**: Keep the game's requested LOD separate from Stage locks, including mirrors. When all overrides are released, restore the latest game request. Recheck hidden parts on LOD transitions without waking retired renderers.
- **Performance comparison**: Cancelling the A/B test while a visibility change is being prepared no longer risks leaving Mods hidden or undoing a later manual F11 press.

Download `EFF_v2.0.48_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.47

- **Distance detail ([PR #42](https://github.com/ssice-a/EFF/pull/42))**: Open **Ins > Settings > Engine Force LOD0 Lock**. Choose Off (default), Characters & NPCs, or All Scene. The character setting keeps the environment at native detail. All Scene can increase GPU load. Distant cloth and facial updates are optional for eligible, loaded characters.
- **Native comparison**: F11 hides Mods and suspends EFF's LOD and distant-update overrides together. Press F11 again to reapply your settings. The performance panel uses the same comparison and reports LOD control time separately.
- **Restoration**: Preserve Stage actors and their mirrors, track changes to the game's LOD requests and quality settings, and restore native character tags when overrides end.
- **Ins panel**: Prefer the Windows system D3D11 library for the offscreen panel to avoid conflicts with local graphics wrappers. Thanks to @BakaMai for both contributions to PR #42.

Download `EFF_v2.0.47_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.46

- **Pointer interactions ([PR #41](https://github.com/ssice-a/EFF/pull/41))**: Skip expired or replaced renderers before reading their transforms. Thanks to @zhixhangPaperIM.
- **UID masking ([#39](https://github.com/ssice-a/EFF/issues/39))**: Check newly opened and reused controls before drawing and recheck after UI fades. Diagnostics record mask events, not account text. Check the actual screen before sharing.
- **Character physics ([#40](https://github.com/ssice-a/EFF/issues/40))**: Preload the scripts used by added physics components before the components themselves. This fixes missing dependencies when opening a character preview first. The reported hang still needs confirmation with the original Mod.
- **Optional GPU diagnostic**: Use **Ins > Settings** to run a one-shot compute and readback check on the current graphics device. This is a diagnostic, not a visual effect. [Vulkan and DX11 test guide](https://github.com/ssice-a/EFF/blob/v2.0.46/docs/gpu-compute-probe.md)

# EFF v2.0.45

- **Game UI and UID**: Open **Ins > Game UI** to search active canvases and groups, hide individual layers, or hide all game UI. Restore layers keeps the UID setting. UID masking is on by default for each session. It only changes visuals, not game input. New or custom UI may still show a UID, so check the screen before sharing. [Layer controls](https://github.com/ssice-a/EFF/blob/v2.0.45/docs/game-ui-layers.md)
- **Appearance shortcuts**: Keyboard switches, animation keys and scripted key events now check the visible model in the current world, preview or real-time story. Off-screen characters no longer qualify just because another Mod is drawn. Intentionally hidden outfits can still be switched back on when the same character is visible.
- **Character rendering**: Keep native bundle lookups separate from replacement dependencies to address intermittent missing eye meshes in character previews. Recheck visibility when the game wakes a renderer even if the Mod's controls haven't changed. The intermittent preview issue still needs in-game confirmation.

Download `EFF_v2.0.45_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.44

- **Character names ([#38](https://github.com/ssice-a/EFF/issues/38))**: The Ins panel now reads localized names from the game's character table even without Stage Mods. It retries while translations load, caches complete results, and corrects the fallback for Arcane (诀).
- **Material recovery ([#37](https://github.com/ssice-a/EFF/issues/37), [#26](https://github.com/ssice-a/EFF/issues/26))**: Reapply the selected material and opacity when the game restores a reused renderer after a temporary effect. Keep intentionally empty slots hidden. The Vulkan party-switch and photo-mode sequences still need in-game confirmation.
- **Mesh loading**: Keep snapshots up to 512 KiB in memory within a 64 MiB budget to reduce temporary file I/O. Larger snapshots still use disk.

Download `EFF_v2.0.44_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.43

- **Open-World Zero-Intercept 3D Pointer & Input Capture Hardening**:
  - Restricts `GameInputInterceptor` game-input swallowing strictly to UI Preview (`AllowsGameInputCapture`) and prevents unmodified `LMB`/`RMB` triggers from firing in locked open-world crosshair mode (`AllowsOpenWorldCrosshairTrigger`), eliminating open-world jump/attack input loss while preserving full UI Preview drag capture and side-button/modifier open-world interaction.
  - Hardens `WM_INPUT` button-up masking (only eating Win32 UP packets for actually swallowed buttons, leaving mouse inputs untouched during keyboard drags), clears stale capture bits on scene/loading transitions and owner release, adds a stationary software-cursor center latch (`prevSoftwareCursor`) eliminating 9x9 viewport-center flicker, improves UI Preview camera framing & miss-cache invalidation (`HasAnyActiveUIModel`, origin + torso probes, `uiSig`/`mainCam` keys), and fixes bone-B liveness rescans and multi-character spring root priority.
- **Demand Loading, Composition & Lazy/Compositor Stability ([#35](https://github.com/ssice-a/EFF/issues/35), [#26](https://github.com/ssice-a/EFF/issues/26))**:
  - Preserves `materialTracks`, `material.*` program bindings, `effects`, and ternary expression (`clamp`/`lerp`/`smoothstep`) third-operand variable prefixes/visibility across `EiemComposedPackage::Compose` and `RuntimeVisibility`, preventing animated hidden parts from being misclassified as lazy parts (fixing [#35](https://github.com/ssice-a/EFF/issues/35)), and fixes `__EFF_LAZY_<scope>` attachment child path stripping.
  - Keeps cross-Mod borrowed shared textures alive across `TrimUnusedAssetCaches()` via `RootUsage::usedTextures`, resets author catalogs via `PrepareForReuse()` before publishing new generations, restores lazy manifest retention for native dependency trees and unresolved-target tracking, and prevents `carrierOnly` bundles from poisoning `fastPreparedGroups`.
  - Fixes `UnwrappedBaseMaterial` empty-slot dash vanish handling, different-shader `_VFXInstance` override yielding, `pureBlockAnim` guards for `animFloats`/`animVecs`, synchronous lazy-load failure retry backoff, deferred initial reveal during active dash overrides, `ApplyOutputs` deferred-LOD and cross-package blendshape starvation, whole-model visibility registration, mesh-less `animationAnchor` hotkey gating, and `GlobalBonePose` `story_active`/`stage_active` idle gating.
- **Performance Monitor Telemetry, A/B F11 Parity & MiniHUD Recovery ([#36](https://github.com/ssice-a/EFF/issues/36))**:
  - Persists Format 3 mesh vertex/blendshape telemetry across `TrimUnusedAssetCaches()`, skips unbuilt pre-warm DDS textures, deduplicates cross-Mod VRAM by `CAB#PathID` before `contentHash`, and upgrades `CollectAuthorTelemetry` to tri-state `AuthorTelemetryStatus` (`Ok`/`NotFound`/`LockBusy`) so disabled Mods properly clear to zero while transient lock contention preserves deduplicated totals (fixing [#36](https://github.com/ssice-a/EFF/issues/36)).
  - Fixes companion-animation `visibleRenderers` and `faceRules`/`springs` `activeInScene` counters, blocks physical `F10`/`F11` during 3-second A/B tests with exact `WaitingHide` cancel parity, stops off-main-thread memory/DXGI polling on shutdown, and triggers device recovery/WARP fallback on MiniHUD staging readback failures or timeouts.

Download `EFF_v2.0.43_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.42

- **3D Interaction Software-Cursor & Virtual-Drag Regression Fix**:
  - Queries `UnityEngine.Cursor::get_lockState()` and `get_visible()` via IL2CPP icall in `RuntimePointer` (`ClassifyPointerCursor`) so unlocked custom software cursors (where Win32 `CURSOR_SHOWING` is false while `CursorLockMode` is `None`/`Confined`) continue casting rays and dragging from actual pointer coordinates `(clientPt.x, clientPt.y)` instead of being misclassified as locked screen-center crosshairs — fixing `v2.0.39`–`v2.0.41` regressions on `require_cursor=false` / `cursor_mode=any` 3D interaction Mods (such as `do=pull` and `on=interact.drag` setups).
  - Fixes virtual-cursor dragging in locked crosshair mode by removing the unreachable `cur.cursorVisible` guard on the `cur.dx/cur.dy` fallback and adding a passive `pointerObserveRawDrag` channel in `GameInputInterceptor` so `WM_INPUT` relative mouse deltas are collected even when `capture=none` or when a game manually re-centers an unlocked hidden cursor.
  - Adds `interactive=%zu` count to `[GLOBAL-BONE-POSE-BIND]` and opt-in `detailed=1` `[POINTER-INTERACT]` state-transition diagnostics (`hover_enter` / `press` / `drag_first` / `release`).
- **Strict On-Screen Visibility Gate for Appearance Mod Hotkeys**:
  - Upgrades `RuntimeShapes::ShortcutModelRendered` with active-camera resolution (`ResolveActiveScreenCamera`) and near-plane-clipped 3D world-AABB viewport projection (`IsWorldAabbOnScreen` using `Renderer::get_bounds_Injected` with safe root-transform fallback for fully hidden outfits), isolating Character Overview (`UIModels`) from Open World squad members and eliminating off-screen shadow-cascade and `authorSuppressed` false positives.
  - Extends `PollControls` so `[Animation*]` hotkeys (`animationKeys`) obey the same on-screen visibility gate for appearance Mods while leaving standalone logic/stage Mods unaffected, backed by new cursor-classification, viewport-projection, and animation-hotkey regression tests in `control_program_smoke` and `control_panel_smoke`.

Download `EFF_v2.0.42_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.41

- **Ins Control Panel Cross-GPU / AMD / Overlay Freeze Fix**:
  - Restores `D3D_DRIVER_TYPE_WARP` (pure-CPU SIMD offscreen D3D11 -> GDI readback) as the primary backend in `EiemControlPanel::Window::Run`, eliminating freezes and GPU driver deadlocks introduced in `v2.0.40` when opening the `Ins` panel on AMD GPUs (Adrenalin / AFMF / Anti-Lag), Vulkan backends, RTSS / ReShade overlays, dual-GPU laptops, and Proton, while retaining hardware D3D11 strictly as a fallback if WARP fails.
  - Adds bounded `D3D11_MAP_FLAG_DO_NOT_WAIT` staging readback polling (`MapStagingRead`, 250 ms timeout + `GetDeviceRemovedReason` check) for both the main panel and Mini Perf HUD hardware fallback paths, adds `stage=device-created` diagnostics, and locks default `driver=warp` selection into `control_panel_smoke --graphics-recovery`.
  - Moves `DxgiVramSampler` (`CreateDXGIFactory1` / `EnumAdapters1` / `QueryVideoMemoryInfo`) and `K32GetProcessMemoryInfo` off the Unity main thread onto the non-Unity Win32 poller thread (zero idle cost when sampling is off) and prefers the GPU adapter reporting active process `CurrentUsage` on hybrid-GPU systems.
- **Opt-In Top-Level NTFS Junction Support for External Mod Libraries ([#33](https://github.com/ssice-a/EFF/pull/33))**:
  - Adds `[Compatibility] allow_mod_junctions=false` (opt-in, off by default) in `plugin/eff.ini` allowing direct top-level NTFS directory junctions under `plugin/mods/` to point to single Mod roots on local fixed drives (including across drives), while rejecting symlinks, volume mounts, non-fixed drives, chained reparse points, recursive child discovery, and reparse points inside Mod resources, deduplicating by volume/file ID with preference for ordinary folders.
  - Hardens `JunctionTarget` to accept trailing-backslash substitute names emitted by external Mod managers (while keeping hidden-target and bare-drive-root rejection intact), emits `[MOD-JUNCTION-SKIP]` diagnostics for rejected top-level links when enabled, and wires `build_mod_junction_smoke.cmd` into the release regression suite. Thanks to [io445636597](https://github.com/io445636597) for PR #33.

Download `EFF_v2.0.41_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.40

- **Frameless Glass Control Panel UI Refactor**:
  - Refactors the `Ins` control panel with a frameless glass layout (`eiem_panel_theme.h`, `eiem_panel_widgets.h`), pinned non-scrolling header bar, responsive two-column sidebar (`width >= 940`, default `980x680`) with compact fallback, Obsidian Dark and Frosted Light glass themes, adjustable panel opacity and font scaling (`12–28px` with dynamic toolbar folding), hardware-first D3D11 rendering with 2-strike WARP fallback, and a 60 FPS frame-paced event-driven UI loop.
- **Performance & Stutter Attribution Center + Mini Perf HUD**:
  - Adds a zero-idle-cost Level 0/1/2 `RuntimePerf` monitor (`eiem_entry_perf_monitor.h`, `eiem_panel_perf_view.h`, `eiem_perf_types.h`) inside the `Ins` panel along with an optional translucent, click-through Mini Perf HUD (auto-hides on Alt-Tab and persists across restarts).
  - Tracks total frame time vs. `effMs` with 8-bucket QPC timing (`Anim`, `Controls`, `Shapes`, `Bones`, `Cloth`, `Stage`, `DemandIo`, `Surface`), 240-frame dual curves, 4-quadrant automatic stutter attribution (`Healthy`, `EffCpuHotspot`, `ModGpuVramHeavy`, `GameOrExternalBottleneck`), DXGI VRAM and process memory (`K32GetProcessMemoryInfo`), Unity Texture Streaming (`current` / `target` / `budget` plus `Texture.nonStreamingTextureMemory` starvation detection so normal 95%–100% open-world streaming cache fill never triggers false warnings), and zero-disk-I/O Format 3 `Catalog` post-cap Mod VRAM, texture, 4K/8K/1-Mip, and loaded mesh vertex telemetry.
  - Includes a 3-second automated `F11` Mod hide/restore A/B causal stutter test (with cancel and scene-loading parity protection), 3-phase on-demand load breakdown, collapsible leak baseline diff and hitch snapshots, and off-main-thread TXT & JSON diagnostic report export.
- **Combat Micro-Stutter Fixes**:
  - Filters transient combat skill and VFX entities (`att_widget_*`, `abilityentity_*`, `/effects/`, `/fx/`, `p_fx`, `projectile`) in `RuntimeGlobalCloth::IsExcludedTransientPath` before `performance` registration or `ownerRevision` bumps, eliminating spurious `BeyondBoneCloth` builds during combat skills.
  - Adds a bounded LRU ref-counted immutable afterimage `snapshotPool` (max 12 entries total / 2 per source, generation-evicted on `F10`/`F11`) to `RuntimeShapes`, eliminating repeated per-dash CPU mesh clones and destroys during dash afterimages.

Download `EFF_v2.0.40_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.39

- **INI-Driven 3D Character Interaction Triggers & Open-World Support**:
  - Removes hardcoded open-world `EventSystem.IsPointerOverGameObject()` ray-blocking and hardcoded story blocking in `RuntimePointer`, handing scene and UI gating back to Mod INI rules via `allow_in=world|ui|story|all` (default `world, ui`), `block_over_ui=false|true|auto` (default `false`), and `when=` / `enabled=` expressions that can read `$var`, `game.in_world` / `game.in_ui` / `game.in_combat` / `game.in_boss_fight` / `game.in_cutscene` / `game.weather.*`, `mouse.*`, and `interact.*` ([INI rule syntax](https://github.com/ssice-a/EFF/blob/v2.0.39/docs/ini-rule-syntax.md)).
  - Adds unified `key=` / `trigger=` chord triggers on `[Interact*]` supporting all 5 mouse buttons (`MOUSE1`–`MOUSE5` / `SIDE1` / `SIDE2` / `X1` / `X2` / `XBUTTON1` / `XBUTTON2`) and arbitrary keyboard VKs (`A`–`Z`, `F1`–`F24`, etc., with `Ctrl`/`Shift`/`Alt`/`Win` modifiers), plus expanded `button=` side-button aliases and read-only `mouse.xmb1`, `mouse.xmb2`, `mouse.over_ui`, and `game.in_world` queries.
  - Extends `GameInputInterceptor` to 5-button mouse + 256-bit keyboard VK capture (`WM_XBUTTON*` returning `TRUE` to suppress browser Back/Forward, `RI_MOUSE_BUTTON_4/5_*`, `WM_KEYDOWN/SYSKEYDOWN/CHAR/KEYUP`, and `RIM_TYPEKEYBOARD`), and adds hidden-cursor crosshair 3D raycasting + `WM_INPUT` relative-delta virtual-cursor dragging (`cursor_mode=cursor|crosshair|any`, `drag_sensitivity=`) so side-button and keyboard triggers produce exact 3D drag positions in open world while cleanly freezing camera orbit.
  - Tightens trigger matching with `modifier_match=auto|exact|loose` (default `auto` strictly rejecting extraneous `Ctrl`/`Shift`/`Win` while tolerating Endfield's `Alt`-to-reveal-cursor), `max_hit_distance=`, and multi-key overlapping handle arbitration (`bestHover` + `bestPress` + per-VK capture).
- **Large-Scene 3D Interaction & Bone-Pose Performance Optimization**:
  - Replaces full per-revision hierarchy rescans and whole-skeleton GCHandle caching with an incremental persistent `rootCache`, lazy per-root bone binding budgeted to at most 2 scans/frame (using direct `Transform::get_childCount` / `GetChild` icalls and storing only matched bone weak refs), root-first ray-vs-sphere broad-phase culling using moving torso/pelvis probes, per-root frame bone-transform memoization, and pre-raycast handle/combat/modifier early-outs that skip Unity camera/ray/UI queries completely when no handle can fire.
  - Adds compile-time `pointerTokenMask` tracking to `BonePoseRule` and `GlobalBonePoseRule` so non-mouse bone-pose and cloth-chain rules are no longer woken up on routine cursor movement.

Download `EFF_v2.0.39_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.38

- **Lazy-Loaded Material Parameter & Animation Track Registration ([#31](https://github.com/ssice-a/EFF/pull/31))**:
  - Registers material parameter sliders and animation tracks after asynchronous `LazyMaterial` slot handoff completes and model readiness is reached, with 2-second retry scheduling on transient registration errors and source-matched cleanup (`ForgetLazySource`) so releasing an old lease never interrupts a subsequent owner's animation or dissolve.
  - Hardens F10 control-revision reloads during active external material overrides (re-arming `bindingPending` and waking lazy renderers once the override clears), prevents `RuntimeMaterials::Register` from short-circuiting on `transient` dissolve entries or mismatched base materials, unifies deferred track registration across both scoped and non-scoped lazy materials, and keeps `RestoreLazySlot` dissolve cleanup and `material_scope` change re-requests safe.
- **INI Control Panel Right Alignment ([#32](https://github.com/ssice-a/EFF/pull/32))**:
  - Adds optional `align=left|right` (default `left`) to `[UI*]` `button` and `checkbox` controls (including auto-inferred boolean checkboxes), allowing two-column rows inside collapsible groups to align cleanly with the group header's right edge while falling back to left-aligned wrapping when space is tight ([INI control program](https://github.com/ssice-a/EFF/blob/v2.0.38/docs/ini-control-program.md)).
- **Format 3 INI & Blender Submodule Sync**:
  - Fixes Format 3 INI section-shortening collisions and updates the pinned `tools/Blender` exporter submodule.

Download `EFF_v2.0.38_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.37

- **Map-Loading & Non-Hit Bundle Hot-Path Acceleration**:
  - Eliminates per-bundle mutex and IL2CPP overhead for non-modded assets during map loads and Dijiang transitions by adding a unified fast-reject path (`DependenciesAndAppendShared`) backed by an expanded `2048`-word atomic Bloom filter (`candidateOrTargetFilter` / `edgeSourceFilter`), direct `AssetProxy.m_pack` struct reads (with alignment, exact-class, and one-time `GetAssetInfo()` self-verification), `unordered_map` manifest candidate lookups, hash-keyed `provenanceMissHashes` negative caching, and a `65536`-entry dependency cache.
  - Offloads persistent `cab_hints_v1.cache` disk writes off the load hot path via deferred coalesced flushing (`FlushPending` / `FlushDeferredCaches`), expands pooled native bundle source handles with safer eviction, and evicts volatile non-USN RAM-only DDS digest entries on F10 hot-reload (`ClearVolatileDigests`) so edited DDS files on USN-disabled drives never serve stale digests.
  - Prevents idle/non-modded `EntityRenderHelper` instances from entering per-frame renderer tracking (`HelperReady` only registers helpers with modded renderers), reducing active visibility hook churn (`hooks(vis)`).
- **Per-Frame Polling & Runtime CPU Optimization (`-31% ~ -38%` `effMs`)**:
  - **Stage, UI Models & NPC Overlays**: Decouples `HasActiveUIModel()` from `actorRegistry` via a lightweight revision-cached `UiModelProbe` (eliminating 60 Hz `YieldToGame()` / `spawnRevision` storms), caches `NpcModOverlay` generation/hidden checks and `NPCAvatarManager.ShouldCreateByPostModel` lookups while retaining pending SMR retries, and preserves `UpdateSceneTransitionState()` camera fields during `YieldToGame()`.
  - **Physics, Global Cloth & Bone Poses**: Replaces 60 Hz `MaintainAuthoredPhysics` reflection polling with revision-gated verification + 4 Hz (`15`-frame) running-state health checks and `team <= 0` backoff, triggers `CompleteMasterJob()` lazily only when post-cloth or guarded hosts actually execute, skips redundant `GlobalCloth` containment scans without leaking nested Part/UI exclusions, and caches non-custom `RuntimeGlobalBonePoses` activity per revision.
  - **Story, Surface, Shapes, Pointer, Audio & Compositor**: Throttles `RuntimeStory` fallback polling (`100–250 ms` by state) with hooked `World` release tracking (`TryCachedWorldPresent`) and deduplicated `VideoCG` checks; caches `RuntimeCharacterSurface` layer-rule flags unconditionally (`RefreshRendererRuleFlags`); refreshes hardware `enabled` state for C++-activated LOD blendshapes every 8 frames; skips unfocused Win32 pointer queries and caches bone-scan / system-button state in `RuntimePointer`; refreshes game audio settings on standalone voice start and active playback; and narrows `RendererCompositor` external-override rejection caching with full slot-0 material identity keys.
  - **Live Verification**: Reduces measured per-frame EFF CPU overhead (`effMs`) by `31%–34%` on title/idle screens (`0.238–0.265 ms` -> `0.173–0.176 ms`) and `34%–38%` in open-world 4-character gameplay (`0.519–0.552 ms` -> `0.341–0.343 ms`, with `anim` and `post` buckets down `30%–45%`), trims startup declaration scanning by `14.8%`, and eliminates `[AUTHORED-CLOTH-FALLBACK]` hits.

Download `EFF_v2.0.37_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.36

- **Custom `BeyondBoneCloth` (`type=physics`) World & `UIModels` Follow-Up Fix ([#29](https://github.com/ssice-a/EFF/issues/29))**:
  - Stops stripping `FIXED` root bone writeback flags (`Flag_WorldRotWrite | Flag_Restore`) on standalone `type=physics` authored `BeyondBoneCloth` chains inside `MaintainAuthoredPhysics`, fixing world-space stuttering, stiffness, and twitching on weighted custom chains with `rootRotation > 0` while preserving selective `SyncDownstreamFixedRoots` strictly for chains rooted under EFF `GlobalCloth`.
  - Switches already-running `BeyondBoneCloth` teams (`UIModels` `preview-to-unscaled`, Stage stand-ins) in-place via `SetParameterChange()` without calling `Disable`/`EndUse`/`BuildAndRun()` (which always returns `false` once `State_Build` is set), and inspects both raw `SerializeData.updateMode` and effective `ClothProcess.GetClothUpdateMode()` so `AnimatorLinkage (10)` is never masked as `Normal (0)`.
  - Raises conservative teleport reset floor thresholds (`teleportDistance >= 3.0m`, `teleportRotation >= 180°`) when upgrading `teleportMode=0` donor templates so sprints, dashes, and fast turns never trigger false cloth resets.
- **NPC Overlay Per-SMR Native Coverage & Exact Logical-Path Matching ([#30](https://github.com/ssice-a/EFF/issues/30))**:
  - Adds `ParseEffNativeMarker` and `ClassifyNpcNativeCoverage` so `NpcModOverlay` recognizes and skips all `DemandNativeAssembly`-assembled SMRs (static `__EFF_PART_`, dynamic `__EFF_SHAPE_`, `MaterialSwitch` `__EFF_SWITCH`/`__EFF_OUTGOING`, `LazyMaterial` `__EFF_LAZY`, primary in-place SMRs via direct `AddPartAnchor` child, and detached sibling fallback) and scopes retire/restore strictly to overlay-owned SMRs (`onlySmrs` / `skipSmrs`), fixing duplicate mesh replacement and opaque hair/clothing alpha masks in story scenes.
  - Matches `CreateNpcComponent` (`Common`/`VIP`) NPCs strictly by exact logical asset path: extracts `SubMeshInfo.meshPathHash` directly from `NPCAvatarMeshAssetsSO.GetAllAvatarSlotMeshAssets()` (`partSubMeshsLOD0..3`) and matches against `RuntimeManifestBinary` `AssetData.pathHashHead` (`ResolveTargetsForLogicalPathHashes`, with cached lookup fallback for bundle-hinted targets) while calling `NPCAvatarManager.ShouldCreateByPostModel(templateType)` to keep PostModel prefab NPCs on load-time native assembly.
- **Configurable Bone-Pose Execution Phase (`phase=`) & Dual-Backend Cloth Synchronization**:
  - Exposes `phase=auto | pre_cloth (pre) | post_cloth (post) | both` on `[Rule*]` bone-pose, `chain_pose`, and interactive `pull`/`look_at` rules across `RuntimeBones`, `RuntimeGlobalBonePoses`, and `DisplayPose` ([INI rule syntax](https://github.com/ssice-a/EFF/blob/v2.0.36/docs/ini-rule-syntax.md)).
  - Extends `RuntimeGlobalCloth::CompleteMasterJob()` to synchronize both `BeyondDynamicBone.ClothManager.CompleteMasterJob()` and `MagicaCloth.PhysicsManagerCompute.CompleteJob()`, ensuring explicit `post_cloth`/`both` rules cleanly override solved cloth on both solver backends without worker races, dual-backend PreCloth replay leaks, non-cloth interactive skips, distant-cull drops, or `DisplayPose` `dt` double-stepping.

Download `EFF_v2.0.36_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.35

- **UIModels & Custom `BeyondBoneCloth` Physics Fix ([#29](https://github.com/ssice-a/EFF/issues/29))**:
  - Protects EFF-authored `type=physics` (`__EFF_*`) components from game `SetClothSimulateWeight*(0)` / `UIModels` `-1` zeroing curves (`gameSetter=skipped`, preserving `serializeData.clothSimulateWeight` and authored `blendWeight`), while leaving unmanaged vanilla `MagicaBoneCloth` and vanilla `BeyondBoneCloth` strictly under game control on `UIModels`.
  - Runs Preview (`UIModels`) EFF `BeyondBoneCloth` and `[ClothProfile]` chains in `ClothUpdateMode::Unscaled (2)` so custom physics keep simulating smoothly even when `Time.timeScale == 0` in UI previews, and properly disables `CheckSliderSerializeData` distance culling (`CullingSettings.distanceCullingLength.use = false`) alongside camera/LOD culling across world, preview, and stage stand-ins.
  - Adds full multi-link bone chain support to `[ClothProfile]` (`chain=true`, `chain_depth=0..32`, plus automatic merging of explicit parent-child matches such as two-segment breasts), splits nested direct parent-child external roots across team partitions, strips fixed-root writeback flags on downstream native cloth chains (fixing breast jiggle on characters like Zhiyan whose chest bones host downstream ribbons), and guards downstream `MagicaCloth` teams across all owners.
  - Preserves three-state `FIXED` / `MOVE` / `IGNORE` physics nodes cleanly across `postmodel` and `uimodel` prefabs (`ignoreFromRootBones` merge-without-overwrite, optional native `IGNORE` nodes on `uimodel`, duplicate bone path & zero-`MOVE` group validation).
- **Bone Pose, Pointer Interaction & INI Control Hardening**:
  - Fixes a potential UAF in `RuntimeGlobalBonePoses` (`overflowBones` moved to `std::deque`), coordinates dual-solver Beyond/Magica replay per node, validates `InvertAffineMat4` before caching `smrInRoot`, eliminates idle 60 Hz `Reconcile` churn (`globalBonePoseNonCustomRevision`), and enforces `scope=mod` boundaries even when `match.character` is present.
  - Hardens `[Interact*]` / `[Spring*]` pointer interaction with `NaN`-safe `StepSpring1D`, `Camera.targetTexture` offscreen filtering + `allCameras` fallback, 3D vs. screen-space drag scaling (`activeScale`), overlay capture/foreground guards, and clean F10/F11/scene-transition resets.
  - Tightens INI control validation (rejecting mismatched `chain=false` + `chain_depth>0` and cross-mode `pull`/`look_at`/`chain_pose` fields).
- **Renderer Compositor, Material Surface & Blender Exporter Fixes**:
  - Hardens dash/VFX material replacement and vanish (`sharedMaterials=[]`) handling in `RendererCompositor` (inheritance-walking `ReadListBackingArray`, RAII `FreshCloneGuard` before slot-0 assignment, non-switch stale `sourceMaterials[0]` self-healing, `hasTextureOverrides` propagation, and `try/catch` guards on shared proxy loads).
  - Prioritizes `liveUIModels` / `liveStoryAnimators` identity in `RuntimeCharacterSurface`, updates `Material-Control/mod.ini` to exclude `performance` cutscenes and disable `_STYLIZED_FRESNEL` on wet skin, and fixes Blender multi-material slot resolution for nested `source/manifest.json` (`pointer.identity` + `slot`) and automatic render queue inference on surface/alpha-test flips.

Download `EFF_v2.0.35_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.34

- Restores material properties and texture overrides when the game returns a renderer to its original material after a temporary effect. Reselecting a color also refreshes the source materials used by subsequent views.
- Keeps authored bone chains active during low positive animation weights. Separates Beyond and Magica pose updates and restores temporary Magica weights after UI display sampling. The old experimental MeshCloth path is not included.
- Fixes an early result check during F10 reloads with large file sets. Adds a diagnostic for large single-mip DDS textures.
- Adds optional `mount_bone` attachment paths for independent skeletons and updates facial expression authoring. The source exporter preserves empty effect bone slots and reports material properties driven by animation.

Download `EFF_v2.0.34_dll.zip` for Windows x64. Keep your existing `plugin/eff.ini` and Mods when upgrading.

# EFF v2.0.33

- Dramatically accelerates multi-operator scene loading (such as Dijiang with many 4K DDS Mods) via zero-copy direct DDS range leasing (`LeaseDirectRange`), persistent cross-restart NTFS-USN-validated DDS SHA-256 caching (`dds_digest_v1.cache`), parallel multi-core texture digest prewarming before shared preparation (`PrewarmDigestsParallel`), persistent verified-on-use CAB-to-bundle hint caching (`cab_hints_v1.cache`), expanded native source handle pooling (`192`), and lock-free read-side shared-input index lookups. In real-world 35-Mod Dijiang tests, multi-operator load bursts drop from `5.14 s` to `1.56 s` (`3.3x` faster even on cold first run) and average shared bundle completion drops from `1591 ms` to `467 ms` (`3.4x` faster).
- Restores `100%` backward compatibility with early Format 3 binary `controls.effres` key-switch Mods by restoring `EiemExpression::Op` wire values (`Equal=4`, `NotEqual=5`, `And=10`, `Or=11`, `Modulo=16`, `Lerp=20`, moving `Abs`/`Sqrt` after `Lerp` with compile-time `static_assert` guards). This also fixes `eiem_author_controls_ini.h` missing `usesFunctions` detection for `abs()`/`sqrt()`.
- Fixes `[ShapeControl*]` / `[Part*] shape.*` blendshape channels losing their weights after the first frame when overwritten by Unity's Animator (`RuntimeShapes::ApplyOutputs` now maintains `shapeControlKeys` every frame with zero cost for Mods without shape controls).
- Fixes conditional `[Part*]` (`LazyMaterial` / `MaterialSwitch`) permanent invisibility traps by refreshing live hardware `enabled` state via `RendererCompositor::RefreshNativeEnabledFromHardware()` on `modelReady` promotion and waking `deferredInactiveRenderers` when Unity C++ (`LODGroup` or native prefab activation) enables renderers without managed `Renderer.set_enabled`.
- Protects legacy Format 3 `[Resource*] type=physics` authored cloth components in `PhysicsRuntime::OnDidApplyAnimationPropertiesHook` against combat/ultimate Animator zeroing and LOD culling, resets `[Effect*]` attachment `recoverCount` after `5 s` of stable playback so long sessions never permanently disable effects after 10 UI/cutscene recoveries, and aligns startup global shortcut conflict checks with F10 reload (matching full `EiemKeyChord` with modifiers and skipping only conflicting Mods instead of aborting startup).

Download `EFF_v2.0.33_dll.zip` for Windows x64. Existing Format 3 Mods remain compatible.

# EFF v2.0.32

- Adds dynamic prop `parent_bone.N = <time>:<bone>` attachment schedules (`script_version=3`) with segment-clamped bone animation sampling (`SampleClamped`) so held props (such as dance fans) switch cleanly between hands without cross-boundary interpolation smear, supported across both runtime and Format 3 authoring tools.
- Adds body-height-aware stage camera adaptation and live panel controls for **Camera Distance (`0.5x–2.0x`)** and **Camera Height Offset (`-0.50m..+0.50m`)** with one-click reset.
- Fixes one-click "Disable / Restore All Character Mods" leaving NPC appearance Mods active (`IsCharacterOrNpcGroup`), and eliminates stale modded prefabs leaking into Free Mode spawns after disabling character Mods by tracking hit-only `observedPrefabs` and verifying `BundleProxyContainer.assetPools` occupancy outside `prefabCacheMutex` during route pruning.
- Enforces strict character-before-NPC ordering across all Stage actor pickers and scene auto-fill scoring (`charLive -> charModded -> charStock -> npcLive -> npcModded -> npcStock`).
- Eliminates first-hotkey-switch hitching by seeding `EiemEntryPreferences` on swap, deferring cold async `MaterialSwitch` / lazy-material loads on inactive LOD1–3 renderers while still applying warm cached materials immediately (`IsSwitchMaterialWarm`), expanding idle switch cache (`2 -> 12`) with throttled async submissions (`<= 2/frame`), and asynchronously pre-warming dissolve mask textures.
- Adds bounded hit-only `RendererCompositor::HealPerDrawDrift()` so UI Formation / scene activations preserve active rain/wetness PerDraw overrides, and upgrades `examples/EFF-Functions/Material-Control/mod.ini` (`blob 695`) with full-width flowing water streaks (`_SilkStockingsColor.a = 0.20`), energy-conserving micro-metallic + neutral linear `_BaseColor` balance (zero dry-skin whitening, jet-black body straps, `3.6x–4.5x` higher streak visibility), and a 3-tier **Body Water Streak Clarity** dropdown (`Natural` / `Clear` / `Enhanced`).

Download `EFF_v2.0.32_dll.zip` for Windows x64. Existing Format 3 Mods remain compatible.

# EFF v2.0.31

- Fixes a `100%` `0xC0000005` crash on the first facial expression rule trigger (`ApplyCoreFaceOverride` calling `UnityApi::MarkEngagedComponent(core)` on `Beyond.Gameplay.Core.SkeletalMorphCore`, which is a plain managed C# class rather than a `UnityEngine.Component`), along with 4 sibling `SkeletalMorphCore` type-confusion sites in `OwnerReleasing`, `Tail`, `IdentifyCharacter`, and `Alive(core)` checks ([#27](https://github.com/ssice-a/EFF/issues/27)).
- Replaces `UnityApi::Alive(core)` on `SkeletalMorphCore` with `GameFaceAnimation::CoreReady(core)` (managed `Ref` + `IsInited()`) so plain C# fields at offset `+0x10` are never misinterpreted as `UnityEngine.Object::m_CachedPtr`, and adds an IL2CPP `UnityEngine.Component` inheritance guard to `UnityApi::MarkEngagedComponent` and `MarkDetachableHelperComponent`. Thanks to [BakaMai](https://github.com/BakaMai) for the immediate root-cause report.

Download `EFF_v2.0.31_dll.zip` for Windows x64. Existing Format 3 Mods remain compatible.

# EFF v2.0.30

- Fixes sporadic `0xC0000005` crashes in `UnityEngine.GameObject::get_transform` during periodic cache pruning and `EntityRenderHelper.OnRelease` by introducing `ReleaseKind::DeadKeyPrune` (preventing dereferencing of Boehm-GC-reclaimed raw map keys), storing true `GameObject*` refs in `RuntimeCharacterSurface::RootMeta`, adding IL2CPP runtime class checks in `FullResourceReload::RootContains`, and hardening weak-ref raw-key checks across `RuntimeGameBones` and `RuntimeAttachments` ([#24](https://github.com/ssice-a/EFF/issues/24)).
- Integrates `RendererCompositor` natively with Endfield's `EntityRenderHelperMaterialController.RendererInfo` and `MeshMaterialController` (`_VFXInstance` / `_RHClone`): hit-only binding synchronizes `RendererInfo.sourceMaterials[0]` and `sourceMaterialsWithPersistent[0]` whenever `MaterialSwitch` or lazy materials swap slot 0, preserves the game's per-instance dash-dissolve clone in slot 0 while writing Layer 2 material overrides (such as sheer `_BaseColor.a` sliders) directly onto it, and uses same-family material matching on recovery. This fixes both sheer alpha lockouts and post-dodge DDS color fallbacks on lazily switched outfit variants ([#19](https://github.com/ssice-a/EFF/issues/19), [#26](https://github.com/ssice-a/EFF/issues/26)).
- Fixes `scope=mod` `target=game.character.face` facial expression rules never firing in pure character Mods without `[Animation]` tracks by adding lightweight hit-only `RuntimeGameBones::modFaceOwners` binding (zero animation-rig or IK-solver overhead) across open-world, story, and UI preview models, and completes facial fallback chains for `eye_shy_a`, `brow_shy_a`, and `mouth_surprised_s_a_ctrl` ([#25](https://github.com/ssice-a/EFF/issues/25)).
- Restricts periodic 30-second process-memory queries and `[EFF-RUNTIME-MEMORY]` logging to `detailed=true` diagnostic sessions. Thanks to [Aditems](https://github.com/Aditems), [FourWood423](https://github.com/FourWood423), and [BakaMai](https://github.com/BakaMai) for crash dumps, logs, and root-cause reports.

Download `EFF_v2.0.30_dll.zip` for Windows x64. Existing Format 3 Mods remain compatible.

# EFF v2.0.29

- Adds native `BeyondBoneCapsuleCollider` / `BeyondBoneSphereCollider` support to `[ClothProfile*]` (`colliders=` and `collider_mode=point|edge`), extending `[Collider*]` to accept both single-bone native collider parameters (`bone`, `shape=CAPSULE|SPHERE`, `radius`, `end_radius`/`endRadius`, `span`, `aligned_on_center`/`alignedOnCenter`, `direction`, `reverse`, `offset`, `rotation`) and existing two-bone segments (`bone_a` + `bone_b`), solved natively by the game's BeyondDynamicBone engine with zero per-frame polling overhead ([#20](https://github.com/ssice-a/EFF/issues/20)).
- Fixes secondary/global cloth physics freezing or culling during combat skills and ultimate animations by configuring high `LOD` / `AbilityLOD` thresholds (`999`), disabling camera/distance culling on `GlobalCloth`, excluding `GlobalCloth` from `CharacterAnimationComponent.m_boneCloths` skill zero-weight sweeps, protecting `GlobalCloth` weight/LOD in `PhysicsRuntime`, starting `Timeline`/`Performance` cloth immediately in `Normal` mode, tuning teleport reset thresholds, and dirtying cached shadow weight before restoring authored cloth weight.
- Fixes dynamic material property overrides (such as sheer `_BaseColor.a` sliders) resetting to baked defaults and locking out after special dashes by recognizing same-shader, same-base-name runtime material clones (` (Instance)` / `(Clone)`) inside `RendererCompositor`, hooking Unity's 2-argument `Renderer.SetMaterialArray(Material[], int)`, and recovering restored base materials automatically ([#19](https://github.com/ssice-a/EFF/issues/19)).
- Fixes effect prefab replacement fallback when resolving `source.prefab` materials in preload closures containing Unity built-in resources (`unity default resources`, `unity_builtin_extra`, `unity editor resources`), and guards shader/dependency lookups against built-in CABs ([#21](https://github.com/ssice-a/EFF/issues/21)). Thanks to [sfyx2233](https://github.com/sfyx2233) and [Aditems](https://github.com/Aditems) for detailed diagnostics and reproduction logs.

Download `EFF_v2.0.29_dll.zip` for Windows x64. Existing Format 3 Mods remain compatible.

# EFF v2.0.28

- Consolidates Renderer visibility, shared-Renderer material switches, material animations/dissolve, character surface rules, and per-draw rain/snow overrides into a unified 3-tier `RendererCompositor` with zero-clone MPB dynamic properties, preserved render queues, and mesh-handoff native visibility recovery.
- Replaces periodic polling/GC sweeps with pure event-driven runtime tracking across shapes, surface rules, global cloth, NPC overlays, and `MaterialSwitch` (now backed by explicit atomic holder leases and bounded LRU caching), eliminating idle-frame overhead and reducing hitching on F10/F11 reloads and scene transitions.
- Adds pointer/mouse interaction primitives (screen/world pointer coordinates, hover, drag, spring, pull, and look-at) to the INI control program, consolidates sample global rules under `examples/EFF-Functions/` (`Material-Control`, `MMD-Core`, `Secondary-Physics`, `Skirt-Auxiliary`), and adds `[Graphics] allow_mod_camera` and `[Audio]` settings to `eff.ini`.
- Improves `ChainPose` sitting drape, deep-squat anti-clipping, backward-folded calf outward guards, and pre-collision temporal smoothing; isolates companion-animation `GlobalCloth` teams from the character's main cloth solver and adds native teleport/blink anti-stretch clamping.
- Fixes Stage `replace`-mode logical mesh matching, `NpcModOverlay` coexistence with open-world/UI/story actors, streaming WASAPI/MediaFoundation audio seek/EOF/failure handling, deferred F10 prefab-proxy retry state reset and early wakeup, and pooled native bundle header lifecycle safety.

Download `EFF_v2.0.28_dll.zip` for Windows x64. Existing Format 3 Mods remain compatible.

# EFF v2.0.27

- Adds INI script v3 (`script_version=3`) with native camera animation, standalone WASAPI/MediaFoundation audio playback (with per-group track controls and game BGM handoff), rig-profile adaptation, contact IK, and multi-actor stage playback supporting both `replace` and `free` modes, companion dancers on world and UI pages, and an interactive terrain-aware 3D stage gizmo.
- Adds the global bone pose rule engine (`target=game.character.bone_pose`, `do=solve skirt_capsule`) for anti-clipping skirt root posing, and splits the sample functional rules into modular packages under `examples/EFF-Functions/` (`Character-Weather`, `MMD-Core`, `Outfit-Dissolve`, `Secondary-Physics`, `Skirt-Auxiliary`).
- Reorganizes the Ins control panel by category with Chinese character name mapping, adjustable font scaling, improved layout bounds, and lower per-frame polling overhead across animation, physics, and loading hot paths.
- Fixes native secondary physics participation during custom animations and restores directional shadow visibility for semi-transparent replacement materials in the open world.
- Fixes missing 3D UI model particle effects (such as Rossi and Endmin UI effects) by preserving authored `m_RenderInUI=0` across shared world/NPC/UI effect generations instead of triggering 3D `CharUI` camera `HGUIParticleComponent` culling.
- Fixes disappearing native eyes/face meshes when switching characters (such as Rossi and Si) in the Formation UI by scoping generation CAB isolation strictly to each consumer's matched carriers and pruning retired `generationNames` entries across `postmodel`/`uimodel` load and reclaim cycles.

Download `EFF_v2.0.27_dll.zip` for Windows x64. Existing Format 3 Mods remain compatible; INI script v3 stage/camera/audio/global-bone-pose features require **EFF v2.0.27 or newer**.

# EFF v2.0.26

- Adds INI script v2 (`script_version=2`) and compact Format 3 assembly (`assembly_version=1`), including `[SourceSlots…]`, shared `lod.path`, material rules (`target=Material…` and `when=animation.sampled($channel)`), local `let` variables, `min`/`max`/`clamp`/`lerp`, expanded `event.source` filters, bone pose rules (`[Bone…]` and `do=track plane`), native facial expression rules (`target=game.character.face`, `target.face.<ctrl>`, `do=expression`), and shared animation timelines (`[Timeline…]`, including body + facial clip pairing). [INI script guide](https://github.com/ssice-a/EFF/blob/v2.0.26/docs/ini-script-language.md)
- Adds per-bone layered playback for authored bone animations with last-started ownership and automatic fallback when a covering clip stops or ends, retaining playback order across F10.
- Adds visual-only facial expression overrides for open-world characters, UI previews, and cutscenes/story actors (`mode=override|replace|additive`, `priority`, and `match=` character filtering), keeping native game facial logic and cutscene progression untouched without falling back to native cutscene facial poses.
- Shares the native Renderer for mutually exclusive same-mesh outfit color/material switches, loading selected materials and textures on demand and supporting dual-draw dissolve transitions.
- Falls back to the declared game texture when `mod_texture_max_size` cannot be met by an existing DDS mip level (`[MOD-DDS-SOURCE-FALLBACK]`), decouples external `.resS` pixel storage from mip-streaming residency, shares identical DDS Texture2D declarations within a Mod, and strengthens live-edit fingerprints and snapshot byte verification.
- Keeps native bone-chain physics available while experimental per-vertex MeshCloth remains paused in production builds.

**Mod authors** should update EFF Blender (v0.50.43), AnimeStudio (v1.9.10), EFF Mod Manager (v0.2.9), and the shared native tools. Blender exports now use `script_version=2` and `assembly_version=1`, which require **EFF v2.0.26 or newer**.

# EFF v2.0.25

- Adds INI script v1 with conditional actions and parameter-change events. One shortcut can switch a mesh or material, play an animation, or toggle a mounted effect. Blender's switch groups export to the same INI syntax. [INI script guide](https://github.com/ssice-a/EFF/blob/v2.0.25/docs/ini-script-language.md)
- Extends Mod shortcuts to mouse buttons and wheels, standard gamepads, and controllers exposed by Windows GameInput. Standard gamepads can fall back to XInput. GameInput is required for wheel shortcuts, generic controller controls, and separate main and numpad Enter bindings.
- Improves F10 when the game retains an old Prefab in the world or on a character page. Reduces dependency-list work on unrelated resource requests while retaining logical Mesh discovery for story prefabs.
- Improves authored animation handoff for faces, native idle props and effects, and bone-chain physics. NPC and cutscene movement, dialogue, and progression remain under game control.
- Keeps native bone-chain physics available. Experimental per-vertex MeshCloth export and runtime assembly are paused. Older experimental MeshCloth groups are skipped when the Mod loads.

**Mod authors** should update EFF Blender and the shared native tools, then re-export their Mods from their existing `.blend` projects to pick up the latest resource export and loading improvements. All Blender exports use `script_version=1`, which requires **EFF v2.0.25 or newer**.

# EFF v2.0.24

- Compiles Mod logic from INI rules for outfit switches, directional dissolve, character wetness and snow, and native secondary physics. To use existing Lua author windows, set `legacy_lua_panels=true` under `[Compatibility]` in `plugin/eff.ini`. Those windows can still read Mod parameters and invoke INI actions. Convert Lua gameplay logic using the [INI rules guide](https://github.com/ssice-a/EFF/blob/v2.0.24/docs/ini-rule-syntax.md).
- Adds independent switches for outfit dissolve, rain and snow materials, and secondary physics under **Ins → Global Rules → Author panels**. The switches take effect immediately and retain their state across F10 and restarts. Outfit shortcuts still work with dissolve turned off. Install or update the [EFF-Functions `mod.ini`](https://raw.githubusercontent.com/ssice-a/EFF/v2.0.24/examples/EFF-Functions/mod.ini) at `plugin/mods/EFF-Functions/mod.ini` to use these controls.
- Keeps outfit shortcuts scoped to Mods with a visible instance while instances of the same Mod share the selected state. Reused Renderers recover their native visibility when the previous Mod hid them.
- Preserves native animation twist when the game's cloth solver writes to an EFF-created single-segment chain in character previews. Preview physics settings are validated when the Mod loads or reloads.
- Finds actors embedded in cutscene prefabs through the game's Timeline animation bindings. Global secondary physics uses each bound actor's own skinned bones and releases chains when the actor leaves the Timeline.
- Improves Ins recovery when Direct3D device initialization or readback fails.

**Authors** can update EFF Blender through the continuous channel and re-export from their existing `.blend` projects to refresh exported resources and use the latest loading path.

Cutscene physics passed offline binding, rebinding and retirement checks. The game confirmed both Timeline hooks at startup. Playback of an actual cutscene with an embedded actor is pending in-game verification.

# EFF v2.0.23

- Fixes missing modded models when the game drops an asynchronous Bundle operation before publishing the result. EFF hands the result back through the game's completion method once the original request is ready. Thanks to [Fall-of-Fall](https://github.com/Fall-of-Fall) for investigating the squad loading case in [#16](https://github.com/ssice-a/EFF/pull/16).
- Fixes visibility controls when an already matched Part uses the original Mesh name, including Kay's outfit switch. Fixes authored cloth motion on character detail pages.
- Lets authored animations play on matching NPCs and story models while dialogue, scene movement and facing stay under game control. The exported clip controls whether game IK can affect its pose.
- Adds Lua logic scripts for shortcuts and live material, shape and animation controls. The sample functional Mod provides directional outfit dissolve and character-material wetness and snow. See the [Lua author guide](https://github.com/ssice-a/EFF/blob/v2.0.23/docs/lua-mod-logic.md).
- Avoids submitting old BC5 and BC7 textures with a base side smaller than four pixels. The affected slot uses its declared game texture. The updated Blender exporter writes these narrow textures as RGBA8 with their original dimensions and mip levels.

Download `EFF_v2.0.23_dll.zip` for Windows x64. Existing Format 3 packages can still be used. **Authors** can update EFF Blender through the continuous channel and re-export their original `.blend` projects to restore any narrow replacement DDS flagged by `[MOD-DDS-SOURCE-FALLBACK]` and enable the game's mip streaming for eligible textures.

# EFF v2.0.22

- Fixes a resource dependency lifetime issue that could leave a modded character missing after loading or pressing F10. Loaded bundles keep the dependency versions they acquired until the game releases them.
- Keeps startup, F10, resource failures, and Ins panel initialization in the default log. Routine messages are written in batches, and the previous log segment is saved as `plugin/eff_log.previous.txt`.
- Adds **Open log folder** and **Report an issue** to Ins settings. See the [issue reporting guide](https://github.com/ssice-a/EFF#如何提交-issue).

Download `EFF_v2.0.22_dll.zip` for Windows x64. Existing Format 3 mods remain compatible. Authors can re-export their original Blender projects with the current EFF add-on to generate textures eligible for the game's mip streaming when the source texture uses it.

# EFF v2.0.21

- Reduces repeated asset lookups when loading characters and reuses prepared meshes, materials, and textures while the game still holds them. Story prefabs continue to match by logical resource path.
- Uses the game's mip streaming for eligible BC5 and BC7 DDS replacements with a complete mip chain when the source texture uses streaming. Existing Format 3 mods remain compatible.
- Improves F10 reloads and character-page switching by keeping idle animations, preview props, and pending asset requests associated with the correct model instance.
- Preserves temporary materials used by native skills and resumes mod material controls when the base material returns.
- Retains the original culling bounds for split skinned mesh parts that share the original root, reducing cases where whole parts disappear during animations.
- Updates the Blender add-on's UV controls and fixes editing and applying presets on newly created physics chains. The update is available through the Blender continuous channel.

Download `EFF_v2.0.21_dll.zip` for Windows x64. Peak VRAM usage with many mods installed has yet to be measured.

# EFF v2.0.20

- Adds unified compressed animation clips for game and author skeletons, shape keys, material parameters and mapped facial animation. Animation groups share playback controls and a timeline, and can include additional meshes and skeletons.
- Stores skeletal animation bindings in the animation resource and checks them against the exported skeleton. Update the Blender add-on and shared native tools when authoring these animations.
- Suspends the native Animator and IK while an authored clip drives the game skeleton. Eligible unanimated cloth chains continue using the game's simulation. Stopping the clip restores native control.
- Organizes the Ins panel by character and Mod, with separate appearance, animation, key and parameter controls, English and Chinese display, and shared state for author panels. The selected page, panel size and language persist across restarts. F11 temporarily hides Mods for the current session.
- Preserves proxy renderers' original materials when replacing meshes, including shadow consumers. Adds an optional DDS mip size limit in `eff.ini`, disabled by default.
- Updates Blender's animation export, VMD import, effect authoring and multi-skeleton workflows. AnimeStudio exports facial mapping data for those workflows.

Download `EFF_v2.0.20_dll.zip` for Windows x64. Animation behavior across every LOD and character display page has not yet been verified in game.

# EFF v2.0.19

- Adds unified compressed animation clips for game and author skeletons, shape keys, material parameters and mapped facial animation. Animation groups share playback controls and a timeline, and can include additional meshes and skeletons.
- Suspends the native Animator and IK while an authored clip drives the game skeleton. Eligible unanimated cloth chains continue using the game's simulation. Stopping the clip restores native control.
- Organizes the Ins panel by character and Mod, with separate appearance, animation, key and parameter controls, English and Chinese display, and shared state for author panels. F11 temporarily hides Mods for the current session.
- Remembers the last selected character, category and settings page across game restarts, along with the panel size and language.
- Preserves proxy renderers' original materials when replacing meshes, including shadow consumers. Adds an optional DDS mip size limit in `eff.ini`, disabled by default.
- Updates Blender's animation export, VMD import, effect authoring and multi-skeleton workflows. AnimeStudio exports facial mapping data for those workflows.

Download `EFF_v2.0.19_dll.zip` for Windows x64. Existing Format 3 mods remain supported. Animation behavior across every LOD and character display page has not yet been verified in game.

# EFF v2.0.18

- Adds a preview of Lua author panels for Format 3 mods. Authors can build tabs, custom layouts, image buttons, and backgrounds, then connect them to existing INI actions, material controls, and animation playback. Players can enable author panels and their shortcuts from Ins. See the [author guide](https://github.com/ssice-a/EFF/blob/v2.0.18/docs/custom-mod-gui.md).
- Makes the Ins window resizable. Closing an author panel or pressing F10 releases its Lua, image, and widget state. A busy author panel leaves room for Ins and other panels to submit commands, and reports operations that need to be retried.
- Reduces repeated mesh-route discovery and material preparation when loading modded squad members. EFF follows game requests and preserves mesh matching for story prefabs.
- Fixes custom cloth chains that fail to move on character detail pages while preserving their behavior in the world.
- The Blender continuous update preserves author GUI settings when re-exporting a mod and imports source packages that lack optional cloth data. AnimeStudio can export selected Endfield meshes with their source prefabs for Blender.

Download `EFF_v2.0.18_dll.zip` for Windows x64. Existing Format 3 mods remain compatible.

# EFF v2.0.17

- The Ins panel now has an editable numeric field next to each slider. Sliders exposed from Blender use the range set by the mod author.
- Material controls apply immediately as you drag a slider or enter a value, without pressing F10. Authors can expose a single color or vector component, such as `_BaseColor` alpha, while preserving the other components.
- The Blender EFF sidebar adds a Material Parameters panel for viewing, adding, editing, and removing exposed material controls.

Download `EFF_v2.0.17_dll.zip` for Windows x64. Existing Format 3 mods remain compatible. Authors can get the updated Blender exporter through the `continuous` channel.

# EFF v2.0.16

- Resolves Format 3 mesh and material references against the current game manifest. A game update can move those assets to different Bundles without requiring authors to export their mods again, as long as the assets keep their logical identities.
- Fixes missing and purple materials by queuing authored Material and Texture dependencies through the game's own loader before the matched prefab is assembled.
- Supports the current game's extended Bundle directory entries. Unrecognized storage formats leave the affected game request intact and log the reason.
- F10 resumes deferred refreshes soon after the game releases a retained prefab. Startup and reload continue to read mod payloads only when a game request matches.
- Blender splits multi-material meshes into compact Parts and preserves skin weights and shape keys. Existing Format 3 packages can still be used. Export again to get the smaller mesh resources.

Download `EFF_v2.0.16_dll.zip` for Windows x64. The Blender exporter update is available through the `continuous` channel.

# EFF v2.0.15

- Plays authored bone animation on additional bones and supports live rotation retargeting from the game's animated skeleton. Shape, material and bone channels can share one action.
- Allows individual mesh parts to opt out of afterimages with `afterimage=false` in their Part section.
- Keeps visible models active during F10 while the game still holds a shared prefab needed by the reload.
- Stores temporary Mod resource snapshots next to the game and falls back to the Windows temporary directory if the preferred location cannot be written. Existing requests can finish reading their original bytes while Mod files are changed or removed.
- Updates Blender material and skeleton round trips, including editable inherited material parameters and retarget mappings.

Download `EFF_v2.0.15_dll.zip` for Windows x64. The runtime uses Format 3. Use EFF Blender 0.50.38 to author and export the new bone and afterimage settings.

# EFF v2.0.14

- Fixes custom cloth physics weights being overridden by character animations. The game's own cloth groups retain their animation-driven weights.
- Fixes compatibility with Format 3 skeletons that use an empty relative path for the root node.

Download `EFF_v2.0.14_dll.zip` for Windows x64. Existing Format 3 mods remain compatible with this update.

# EFF v2.0.13

- Unifies effect resources, material changes and animation targets under Format 3 INI assembly, including selected-emitter export, author Empty mounts and one animation group for Shape, Bone and Material channels.
- Keeps existing native resources on an unchanged F10 and still retries failed refreshes. In-game tests confirmed that disabling and re-enabling a Mod refreshes both the world and the display page in place.
- Fixes F10 routing for shared world and display weapons, restores original resources when a Mod changes target, and evicts dependency-readiness state with the shared graph input that owns it.
- Removes repeated native target inspection within a request and preserves typed preparation failures; a real game Bundle now completes 325 target queries within the existing 8 MiB budget.
- Adds compatible Ins panel presentation backends, graphics-stage diagnostics and recovery from handled D3D11 failures. AMD with RTSS and Proton still require platform-specific acceptance.
- Uses buffered runtime logging and leaves detailed particle sampling opt-in through `[Diagnostics] detailed=true`.
- Updates Blender authoring, preview performance, INI/DDS round trips and Action handling. Manager adds weapon retargeting, character target information and offline index diagnostics.

The reload regression suite verifies shared input reclamation after the last holder retires. The short in-game session verified owner refresh and native dependency release. Long-session memory and GPU residency remain unmeasured.

Windows x64. Runtime input remains Format 3. The release includes the game DLL package, `EFF_Shared_Native_Tools_v2.0.13.zip`, and the shared-tools manifest.

# EFF v2.0.12

Coordinated with EFF Blender 0.50.7, AnimeStudio 1.9.5, and EFF Mod Manager 0.2.3. This release adds explicit game-Prefab replacement by logical path and completes the standalone effect authoring route.

- Adds distinct mesh-attachment and game-Prefab replacement modes for effect Mods. Replacement routes the chosen logical Prefab path through the game's normal instantiate lifecycle and matches the original root activation state.
- Supports standalone effect-only Format 3 Mods, reusable emitter data, and native effect assets without copying game-owned resources into the Mod.
- Adds AnimeStudio author-owned particle Prefab creation from the game's TypeTrees, with Blender authoring/export and round-trip validation.
- Keeps source effect paths exact and path-based so game hash changes do not invalidate replacement targets.

Shared tools package: `EFF_Shared_Native_Tools_v2.0.12.zip`. Windows x64; runtime input remains Format 3.

# EFF v2.0.11

This coordinated release pairs EFF Blender 0.50.6, EFF Mod Manager 0.2.3, and AnimeStudio 1.9.4. It adds author-controlled bone animation resources and keeps effect preview/export data round-trippable across EFF, Blender, and AnimeStudio.

- Adds Format 3 Skeleton and sampled bone animation resources, with multiple author skeletons per Mod and explicit source-versus-author bone handling.
- Keeps animation controls on one timeline so shape keys, material animation, and author bone tracks can be exported together without changing demand-driven loading.
- Preserves effect preview VAT UV channels, colors, tangent handedness, native submesh metadata, and texture stream metadata for faithful inspection.
- Adds effect-block clipboard semantics for copying the complete visual block, including logical resource references, without bundling game-owned assets.

Shared tools package: `EFF_Shared_Native_Tools_v2.0.11.zip`. Windows x64; runtime input remains Format 3.

# EFF v2.0.10

本次修复多个武器 Mod 共用游戏原生材质输入时的误冲突。Windows x64，运行时仍只接受 Format 3；兼容 EFF Blender 0.50.5、EFF Mod Manager v0.2.3 和 AnimeStudio v1.9.2。

- 跨 Mod 材质输入现在按 CAB、资源身份、依赖和编译后字节判断是否相同；相同输入可以共享，不同内容或身份仍会明确拒绝，避免错误复用。
- 增加独立 View、跨依赖组共享及不同输入冲突的回归覆盖。

共享工具包：`EFF_Shared_Native_Tools_v2.0.10.zip`。本次仅更新 DLL 运行逻辑，无需重新导出现有 Mod。

## EFF v2.0.9

本次为多武器 Mod 材质修复版。配套 EFF Blender 0.50.5（continuous 通道）、EFF Mod Manager v0.2.3、AnimeStudio v1.9.2；Windows x64，运行时仍只接受 Format 3。

- 修复武器原生材质只存在于游戏 manifest 的“容器路径＋资源名”索引时，DLL 仅按路径哈希查询导致整个武器资源组回退的问题；两个游戏查询入口现在互为按需回退。
- 修复不同 Mod 编辑同一源材质时，共享节点因 `View` 指针不同而产生假冲突的问题。现在比较编译后字节；内容一致时共享，内容不同仍拒绝冲突。
- 增加逻辑路径索引回退、FBX 查询顺序、相同输入跨 Mod 共享及不同输入冲突回归。

共享工具包：`EFF_Shared_Native_Tools_v2.0.9.zip`。安装 DLL 更新后无需因上述逻辑路径修复重新导出 Mod。

## EFF v2.0.8

本次为剧情加载、武器替换及共享资源生命周期修复版。配套 EFF Blender 0.50.5（continuous 通道）、EFF Mod Manager v0.2.3、AnimeStudio v1.9.2；Windows x64，运行时仍只接受 Format 3。

- 修复大型剧情 Prefab 检查时重复解压相同数据块、耗尽累计读取预算而导致转场黑屏的问题；按源位置读取所需字段，不增加缓存或读取上限。准备失败时仍保留游戏自身获取 BundleProxy 的调用语义。
- 补齐剧情 Timeline 直接克隆实例的控制登记，使其继承同一 Mod 的当前开关状态；保持游戏自身的隐藏状态，不扫描场景。
- 修复依赖型静态武器 Mesh 缺少公开资源入口时未登记路由的问题。Blender 导出精确的来源 Bundle 声明，运行时仍按完整逻辑路径和子资源身份验证。
- 修复武器详情页内嵌材质寻址，以及同包贴图回指原 Prefab 形成的依赖环；保留材质实际引用的本地资源闭包和流式贴图范围。本机同一武器详情页已由用户反馈替换生效。
- 修复不同消费者复用共享输入时丢失材质依赖声明的冲突；补齐游戏卸载合成 Bundle 时的直接依赖引用释放，继续由游戏管理共享引用生命周期。
- 继续只准备游戏实际命中的替换资源，不批量预载 Mod；新增逻辑路由、内嵌材质/贴图闭包、跨消费者共享及卸载生命周期回归。

共享工具包：`EFF_Shared_Native_Tools_v2.0.8.zip`。武器导出请同时更新 Blender continuous 插件和共享工具；新增 Bundle 路由声明需要本版运行时支持。

已知边界：部分 lx UI 粒子实例仍会记录 `renderInUI` 设置未生效的告警，粒子模拟可继续，实际绘制需单独核验；本版不宣称解决该问题。原剧情的完整播放、剧情/世界按键同步及长期切图回收仍需更多实机场景验证。Tangtang 水特效的完整技能时间轴、其它 VAT 类型与蒙皮预览不属于本次修复承诺；约 20 秒加载的责任归因也未完成严格对照。

## EFF v2.0.7

配套 EFF Blender 0.50.4（continuous 通道）、EFF Mod Manager v0.2.3、AnimeStudio v1.9.2；Windows x64。运行时仍只接受 Format 3。

- 修复 F10 后仍引用旧资源及角色消失的问题：按资源代际更新路由，补齐同步加载入口和已发布依赖图的就绪查询。
- 修复作者材质/贴图错误继承 Prefab 原生依赖；继续只准备游戏实际命中的替换资源，不批量预载整个 Mod。
- 修复游戏运行中直接覆盖 Mod 文件可能污染旧模型延迟读取流的问题：仅在 Mesh、DDS/贴图骨架及特效输入实际命中时创建临时磁盘快照，旧视图保持原字节，新代读取新文件，最终视图释放时自动清理。新增覆盖、截断、双代并发读取及未命中资源不加载回归；该项仍待游戏内复测。
- Blender 单材质导入同时支持 EFFSOURCE `.mat` 与 Format 3 `.effres`，分别绑定解包图片与 Mod DDS；修复 Mod 材质再次导出的原生来源选择。
- 改进 Manager 的 Mod 列表刷新、打开目录、更新缓存和安装暂存位置；大体积缓存使用非系统盘资源位置。
- AnimeStudio 构建支持独立输出目录；四端产物在本地构建、验证后上传，发布过程不重复触发云端构建。
- 增加资源代际、同步原生加载、材质导入/DDS 回读及发布包内容回归。F10 已由用户实机确认恢复；任意物理或特效结构变更仍需分别验证。

共享工具包：`EFF_Shared_Native_Tools_v2.0.7.zip`。Blender 通过插件更新检查获取 continuous 产物；Mod 材质再次导出需要对应的 EFFSOURCE 基线。

## EFF v2.0.6

配套 EFF Blender v0.50.3、EFF Mod Manager v0.2.2、AnimeStudio v1.9.1；Windows x64。运行时仍只接受 Format 3。

- 统一 F10 热重载入口，让 Format 3 Mod 控制与独立特效使用同一资源代际和刷新事务。
- 修正 Format 2 迁移的 Mesh 坐标约定：作者快照转换到 Blender 坐标，运行时 Mesh 保留游戏原生 UV；形态键压缩帧展开时保留原 UV 值。
- 迁移时复用内容和采样语义完全相同的贴图，避免同一 DDS 被重复写出。
- 增加 UV 原值、形态键帧展开、贴图行序和共享工具发布预检回归。

共享工具包：`EFF_Shared_Native_Tools_v2.0.6.zip`。

## EFF v2.0.5

配套 EFF Blender v0.50.2、AnimeStudio v1.9.1；Windows x64。运行时仍只接受 Format 3。

- 接受 `packages/` 命名空间中的 Mesh 目标及 Material/Texture 来源身份，与 `assets/` 使用同一逻辑路径规则。
- 继续拒绝路径穿越、反斜杠、盘符和空路径段；不会把游戏资源身份误当作本地贴图文件。
- 增加运行时清单、作者工具和 Blender 导出回归测试，覆盖 package 资源路径及非法路径。

共享工具包：`EFF_Shared_Native_Tools_v2.0.5.zip`。

## EFF v2.0.4

配套发布修复共享 Format 2 迁移工具，支持旧 Mod 目录中未引用的回滚 `.bak` 文件，不再因此拒绝整批迁移。

- Format 2 迁移仍验证所有声明资源；仅忽略未被清单引用的回滚副本。
- 增加迁移回归测试，覆盖含 `.bak` 文件的真实目录模式。
- Mesh 导出保留作者 UV 与切线手性；贴图行方向在离线 DDS 编码阶段统一处理，迁移与 Blender 导出使用同一规则。

共享工具包：`EFF_Shared_Native_Tools_v2.0.4.zip`。运行时仍只接受 Format 3。

## EFF v2.0.3

本次为 Format 3 架构重构，配套 EFF Blender v0.50.0、AnimeStudio v1.9.0、EFF Mod Manager v0.2.0。

- DLL 只接受 Format 3 自描述资源目录；旧格式转换统一由 Mod Manager 离线完成，运行时不增加旧格式兼容分支。
- 改为按游戏请求准备原生资源输入，复用当前 CAB/path ID、依赖与反序列化流程；无需在 Mod 内携带 compiled.bin 或 source-inputs.bin。
- Mesh、材质、贴图、物理、特效、控制资源独立保存；公共来源索引与作者工具使用共享位置和 SHA256 校验。
- 修复变身、大招换模、回收和跨场景后切换组丢失状态：游戏原生显隐意图与作者过滤后的实际显隐分别管理，UI 与大世界共用控制值。
- 修复特效挂载 Part 标识、原生材质外部 CAB 的直接依赖解析、材质属性移除与热重载生命周期。
- 修复按需加载下特效挂载骨骼表未发布的问题；lx 特效与大招换模后的按键切换均已由用户实机确认。
- Blender 导出只保留实际使用的骨骼槽位；新增可撤销的空顶点组清理，保留所有正权重。

## 安装与迁移

退出游戏后，将 EFF_v2.0.10_dll.zip 解压到游戏根目录。保留个人 plugin/eff.ini、plugin/mods 与 state.ini。旧 Mod 先用 EFF Mod Manager v0.2.3 迁移为 Format 3，或用配套 Blender 重新导出。共享作者工具供离线作者与迁移工具使用，无需安装到游戏目录。

## 验证

按键切换问题已由用户在游戏中确认修复。发布工作流继续验证依赖图、材质移除、模型显隐生命周期、热重载事务、DLL 加载、索引更新和共享工具收据。资源权重修复属于本地 Mod 资产修改，不包含用户 Mod 或工程到公开发布包。

- Release preflight now provisions pinned DirectXTex and NumPy. Offline composition fixtures follow the current overlap and schema contracts; the runtime remains Format 3 only. Tags v2.0.0 through v2.0.2 were not published.

## English

Format 3 is the only runtime format. Legacy conversion runs offline in Mod Manager. Demand-driven native inputs retain game-owned deserialization and bounded dependency discovery. Fixes native visibility snapshots after transformation, effect Part bindings, direct material dependencies and reload lifecycle handling. The Blender exporter compacts unused skin palette entries and provides undoable empty-group cleanup. Preserve personal settings and migrate older Mods before upgrading.
