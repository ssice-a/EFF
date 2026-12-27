# EFF: Endfield resource replacement framework

[中文](README.md) · [How to report an issue](#how-to-report-an-issue)

AnimeStudio exports source assets and templates. Blender creates and compiles each independent Mod. EFF applies the compiled rules before the game creates resources and uses the game's model lifecycle for reloads.

Paired releases: **EFF v2.0.35, EFF Blender v0.50.44, AnimeStudio v1.9.10**. There is one production DLL package. The DLL accepts Format 3 only; Mod Manager v0.2.9 converts legacy packages offline.

See the illustrated quick tutorial for installation, extraction, Blender editing and export: [English](Mod%20Tutorial_EN.md) · [中文](Mod%20Tutorial.md).

## Install

Download `EFF_v2.0.35_dll.zip` from [Releases](https://github.com/ssice-a/EFF/releases), quit the game and extract beside `Endfield.exe`. The current proxy forwarders support Windows installations at `C:\Windows`; other system directories are not supported yet. Preserve `plugin/eff.ini`, your Mods and their `state.ini` when upgrading.

```text
d3dcompiler_47.dll
vulkan-1.dll
plugin/
  eff.dll
  eff.ini
  package-protocol.json
  mods/
    YourMod/
      mod.ini
      meshes/
      materials/
      textures/
```

For a trusted external library, set `allow_mod_junctions=true` under `[Compatibility]` in `plugin/eff.ini` and press F10. This is off by default. A Windows directory junction directly under `plugin/mods/` can point to one Mod on a local fixed drive, including another drive. The target must contain `mod.ini`. Child Mods inside the target are not discovered through the junction. Preferences are written to the target's `state.ini`.

The production DLL and proxies statically link their own C/C++ runtime implementation and do not depend on the game's older MSVCP/VCRUNTIME files. Do not replace the game's runtime files. The DLL distribution has no compiler, source tools or AnimeStudio libraries. Previous `plugin/tools/eff_resource_pack.exe` and `plugin/tools/static-sources/` are unused and can be removed. Move complete Mod folders directly into `plugin/mods/`. Migrate legacy Mods with Mod Manager or re-export with the paired Blender add-on. Format 3 ships independent .effres and DDS resources without compiled.bin or source-inputs.bin. Relative game source paths make the output portable. After game updates, players can use the Mod repair feature in EFF Mod Manager; it matches current game resources and backs up the original package without Blender or manual extraction. Authors can instead refresh extracted sources in AnimeStudio and export their original projects again.

## Features and controls

- Independent character Mods; characters without a Mod retain original assets.
- Skinned Mesh and static MeshFilter/MeshRenderer replacement, materials, textures and visibility. Static Renderers do not support runtime shape controls.
- One source Renderer can expand into multiple author parts. Unspecified targets retain original content. Materials and textures may use game templates or author-created data.
- **Ins** groups Mods by character. The Appearance tab lets you keep the existing composition rules, use the original appearance, or select an installed appearance Mod. That choice is saved and can be paired with a separate animation Mod for the character. Animation, key bindings and parameters are shown by source Mod. Author panels share those same Mod settings. Multiple enabled Mods can respond to the same key.
- **F10** reads the full current Mod set, handles additions/removals/changes and the empty set, and reloads supported world/display owners with animation, weapon and audio rebinding. Failed preparation or submission keeps the current generation.
- **F11** temporarily suspends all Mods and restores original assets on supported model owners. Press it again to restore enabled Mods. F10 keeps the suspension in effect.
- Shape Keys clips have independent playback groups and play/stop shortcuts. Ins provides pause and persistent live speed controls without resetting playback phase.
- Effects can ship as standalone Mods or attach to a character Mesh bone. They follow the model lifecycle, can be toggled by key, reload with all Mod resources through F10, and cover all LODs.
- Animated material parameters and effect resources use the same Mod export and reload pipeline; Mods are discovered recursively below `plugin/mods`.

UI and world instances of a Mod share control values. UI reload uses the game's
loader and page item binding, retaining the displayed model until candidate
verification, page binding and control publication complete. Instances without
a verified page owner reject reload before mutation.

Set `key_switch_enabled=0` or `1` under `[Mod]` in each `mod.ini`, then press F10 to apply manual edits. An omitted flag defaults to enabled. The Ins checkboxes apply immediately and save this same field; disabling keys preserves the Mod's resources and current values.

DLL updates require a game restart. Wait for active model loads to finish before requesting reload. Global shortcuts and camera fade behavior are configured in `plugin/eff.ini`.

For lower VRAM use, set `mod_texture_max_size=4096` or `2048` under `[Graphics]` in `plugin/eff.ini` and press F10. The default value, `0`, keeps the authored resolution. The limit skips larger levels from the Mod DDS's existing mip chain. When no usable mip fits the cap, authored DDS files with a logical game source fall back to the declared game texture and log `[MOD-DDS-SOURCE-FALLBACK]`; legacy scaffold-only resources without a logical source keep the smallest usable level and log `capUnmet=1`. Game-owned textures retain the game's settings.

For a BC5 or BC7 DDS whose base width or height is below four pixels, EFF uses the declared game texture and logs `[MOD-DDS-SOURCE-FALLBACK]`. Authors can re-export these textures with the updated Blender add-on or convert their DDS to RGBA8 with the original dimensions and mip levels.

## How to report an issue

1. **Save the log from the affected session.** Before restarting the game, copy `plugin/eff_log.txt` from the game installation. If you already restarted and `eff_log.previous.txt` exists, check whether it covers the affected session. For a crash, include the game's `Player.log` from the same session if available. Mention in the form if the log is empty or missing.
2. **Search GitHub for the same problem.** If there's a matching issue, add your versions, steps, and logs there. Otherwise, sign in to GitHub, go to **Issues → New issue**, and choose **EFF runtime bug / 游戏内问题**. [Search existing issues](https://github.com/ssice-a/EFF/issues) · [Open the issue form](https://github.com/ssice-a/EFF/issues/new?template=runtime-bug.yml)
3. **Fill in the form and submit it.** Include your EFF and game versions, affected Mod and scene, steps, expected and actual results, approximate time, and how often it happens. For an Ins crash or a visual issue, also include your operating system and GPU.

Drag the log into the form's **Logs** field. You can also attach a screenshot or short recording. Review the attachments for local paths and Mod names before posting. The default log is enough for an initial report, even if the problem happened only once. If a maintainer asks for more detail, set `detailed=true` under `[Diagnostics]` in `plugin/eff.ini`, press F10, and save a fresh log after reproducing the issue.

## Author workflow

1. Export an EFF source package using [AnimeStudio](https://github.com/ssice-a/AnimeStudio). Keep source templates, manifest and author index.
2. Import its `mod.ini` with [EFF Blender](https://github.com/ssice-a/EFF-blender), edit and export selected Meshes. A complete export validates all declarations and only replaces files whose contents changed.
3. Blender obtains shared authoring tools from EFF Releases and writes Format 3 declarations, authored geometry/physics/animation/effect resources and DDS files. Verified tools are cached under the user-selected resource root before publishing.
4. EFF reads Format 3 resources on demand, combines edits on shared inputs and submits native inputs before deserialization. It does not compile geometry/materials/textures, query the global asset index or scan scene Renderers.

The four-endpoint ownership, user-selected resource root, AnimeStudio index location and build/release flow are described in [Shared Tools and Indexes](docs/shared-tools-and-indexes.md). Blender 5.2 users select the AnimeStudio unpack-index location in the add-on UI after installation; they do not select an extraction output directory.

Exports under the game's `plugin/mods/` locate the installation automatically; other output directories require `EFF_RELOAD_GAME`. Players need neither author tools nor source snapshots. `mod.ini` remains the author rule entry; Format 3 stores independent resource files.

Complete original bundles are not saved in the Mod. Format 3 stores authored resources and declarations; native inputs are prepared when the game requests them. Package size is not an estimate of Unity memory usage. See the [loading flow](docs/runtime-resource-discovery.md) and [output contract](docs/adr/0002-runtime-resource-files.md).

## Validation limits

Current implementation, automated regressions, local installation and in-game acceptance are tracked separately in [implementation status](docs/format3-transition-status.md) and [architecture repairs](docs/architecture-repairs-20261112.md). Manager ships its installation and migration dependencies; users do not need to install Blender or an unpacker. Legacy migration still needs its compatible toolset.

Game F10 reload, software update lookup/download and installation after exit are separate paths. See [game reload testing](docs/hot-reload-testing.md) and [software update diagnosis](docs/software-update-audit-20261112.md). Cross-scene behavior, long-lived resource retirement, GPU/active-animation costs and effect combinations require separate in-game validation; historical timing samples do not describe every current scene.

## Credits and license

AnimeStudio and its contributors provide the asset browsing, extraction, and export foundation. Third-party licenses are listed in [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES). EFF is released under AGPL-3.0. The project contains no game assets; game assets remain the property of Hypergryph.

## User Agreement & Disclaimer

<details>
<summary>Please read this agreement before downloading, installing, or using EFF. By using EFF, you acknowledge that you have read, understood, and agreed to the following terms.</summary>

### 1. Open Source License & End User Rights

- EFF is open-sourced under the **AGPL-3.0** license. You may use, modify, and distribute the source code in compliance with that license.
- End users may use and distribute the unmodified software itself.

### 2. Anti-Fraud Statement

- Do not sell the EFF software itself on an online marketplace without providing the repository address and necessary support.
- EFF is freely available on GitHub. If you paid for the software itself, it can still be obtained from GitHub for free.

### 3. Content Compliance & Conduct

- EFF contains no game art assets. Official animations, scenes, models, and other assets in *Arknights: Endfield* belong to Hypergryph and are not covered by AGPL-3.0.
- Do not use EFF or official game assets to create, play, or distribute content that violates laws, the game's rules, or community standards.

### 4. Risk & Disclaimer

- EFF is provided for learning, technical research, and discussion. Use of this tool may violate the game's terms of service and may carry risks including account suspension or data loss.
- Users bear all direct and indirect risks and losses arising from use of EFF. The project assumes no legal or financial liability. Test accounts are recommended.

</details>
