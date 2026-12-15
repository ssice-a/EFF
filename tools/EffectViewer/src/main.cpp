#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "core/AssetTypes.h"
#include "core/CharacterLoader.h"
#include "core/CharacterTypes.h"
#include "core/EffectPackageLoader.h"
#include "core/SkillTimeline.h"
#include "render/Camera.h"
#include "render/EffectRenderer.h"
#include "render/ViewportTarget.h"
#include "rhi/VulkanDevice.h"
#include "ui/WorkbenchApp.h"

namespace fs = std::filesystem;

namespace {

struct HeadlessOptions {
    bool headless = false;
    bool validation = false;
    bool wireframe = false;
    bool hideGrid = false;
    bool hideAllNodes = false;
    std::int32_t soloNode = -1;
    std::uint32_t width = 1280;
    std::uint32_t height = 720;
    float timeSec = 0.25f;
    float exposure = 1.0f;
    float bloomIntensity = 0.22f;
    float bloomThreshold = 2.2f;
    bool bloomEnabled = true;
    bool outlineEnabled = true;
    int aaMode = 1;
    float casStrength = 1.0f;
    int taaFrames = 1;
    int debugMode = 0;
    int bgPreset = 0;
    bool showSkeleton = false;
    bool showBoundsGizmo = false;
    bool showShapeGizmo = false;
    bool hideAxes = false;
    bool applyLogicDelay = false;
    bool hasCustomYaw = false;
    float yawRadians = 2.75f;
    float pitchRadians = 0.22f;
    int charShading = 0;
    int animIndex = -1;
    int skillEntry = 0;
    int skillEvent = 0;
    float triggerOffset = 0.0f;
    bool multiSkill = false;
    int idlePreset = 0;
    int captureFrame = -1;
    int exitAfterFrames = -1;
    std::string mountBoneSubstr;
    fs::path characterDir;
    fs::path weaponDir;
    fs::path charAnimPath;
    fs::path skillTimelinePath;
    fs::path packageDir;
    fs::path baselinePackageDir;
    float compareSplitFrac = 1.0f;
    fs::path outPpm;
};

void writePpm(const fs::path& outPath, std::uint32_t w, std::uint32_t h, const std::vector<std::uint8_t>& rgba) {
    if (outPath.has_parent_path()) {
        std::error_code ec;
        fs::create_directories(outPath.parent_path(), ec);
    }
    std::ofstream f(outPath, std::ios::binary);
    if (!f) {
        throw std::runtime_error("Failed opening PPM output: " + outPath.string());
    }
    f << "P6\n" << w << " " << h << "\n255\n";
    std::vector<char> rgb(static_cast<std::size_t>(w) * h * 3);
    for (std::size_t i = 0; i < static_cast<std::size_t>(w) * h; ++i) {
        rgb[i * 3 + 0] = static_cast<char>(rgba[i * 4 + 0]);
        rgb[i * 3 + 1] = static_cast<char>(rgba[i * 4 + 1]);
        rgb[i * 3 + 2] = static_cast<char>(rgba[i * 4 + 2]);
    }
    f.write(rgb.data(), static_cast<std::streamsize>(rgb.size()));
}

int runHeadless(const HeadlessOptions& opt) {
    if (opt.packageDir.empty() && opt.characterDir.empty()) {
        std::cerr << "--headless-render requires a package directory or --character.\n";
        return 2;
    }

    ev::EffectPackage pkg;
    bool hasPkg = false;
    std::string err;
    if (!opt.packageDir.empty()) {
        if (!ev::EffectPackageLoader::loadPackage(opt.packageDir, pkg, err)) {
            std::cerr << "Failed loading package: " << err << "\n";
            return 1;
        }
        hasPkg = true;
    }

    if (opt.hideAllNodes) {
        for (auto& node : pkg.nodes) {
            node.visible = false;
        }
    }
    if (opt.soloNode >= 0 && static_cast<std::size_t>(opt.soloNode) < pkg.nodes.size()) {
        pkg.nodes[static_cast<std::size_t>(opt.soloNode)].solo = true;
    }

    ev::EffectPackage basePkg;
    bool hasBasePkg = false;
    if (!opt.baselinePackageDir.empty()) {
        if (!ev::EffectPackageLoader::loadPackage(opt.baselinePackageDir, basePkg, err)) {
            std::cerr << "Failed loading baseline package: " << err << "\n";
            return 1;
        }
        hasBasePkg = true;
    }

    ev::CharacterModel charModel;
    if (!opt.characterDir.empty()) {
        if (!ev::CharacterLoader::loadEffPackage(opt.characterDir, charModel, err)) {
            std::cerr << "Failed loading character: " << err << "\n";
            return 1;
        }
        charModel.showSkeleton = opt.showSkeleton;
        charModel.shadingMode = opt.charShading;
        charModel.triggerOffsetSec = opt.triggerOffset;
        if (!opt.charAnimPath.empty()) {
            if (!ev::CharacterLoader::loadAnimationFile(opt.charAnimPath, charModel, err)) {
                std::cerr << "Failed loading char anim: " << err << "\n";
                return 1;
            }
        }
        if (opt.animIndex >= 0 && static_cast<std::size_t>(opt.animIndex) < charModel.animations.size()) {
            charModel.activeAnimIndex = opt.animIndex;
        } else if (charModel.animations.size() > 1 && opt.charAnimPath.empty()) {
            charModel.activeAnimIndex = 1;
        }
        if (!opt.mountBoneSubstr.empty()) {
            std::string low = opt.mountBoneSubstr;
            for (char& ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            for (std::size_t i = 0; i < charModel.bones.size(); ++i) {
                std::string bp = charModel.bones[i].path;
                for (char& ch : bp) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (bp.find(low) != std::string::npos) {
                    charModel.mountBoneIndex = static_cast<std::int32_t>(i);
                    break;
                }
            }
        }
    }

    ev::CharacterModel weaponModel;
    std::int32_t weaponAttachBoneIdx = -1;
    if (!opt.weaponDir.empty()) {
        if (!ev::CharacterLoader::loadEffPackage(opt.weaponDir, weaponModel, err)) {
            std::cerr << "Failed loading weapon: " << err << "\n";
            return 1;
        }
        if (charModel.valid()) {
            weaponAttachBoneIdx = ev::SkillTimelineLoader::resolveMountBoneIndex(charModel, "Bip001_R_Hand");
            if (weaponAttachBoneIdx < 0) weaponAttachBoneIdx = ev::SkillTimelineLoader::resolveMountBoneIndex(charModel, "R_Hand");
        }
    }

    ev::SkillTimelineDocument skillDoc;
    std::vector<std::shared_ptr<ev::EffectPackage>> overlayPkgs;
    std::vector<ev::OverlayEffectLayerInput> overlayInputs;
    if (!opt.skillTimelinePath.empty()) {
        if (!ev::SkillTimelineLoader::loadFromFile(opt.skillTimelinePath, skillDoc, err)) {
            std::cerr << "Failed loading skill timeline: " << err << "\n";
            return 1;
        }
        float skillDur = 1.0f;
        ev::SkillTimelineLoader::applyEventToPreview(skillDoc, opt.skillEntry, opt.skillEvent, charModel, skillDur);
        if (opt.multiSkill) {
            if (const auto* entry = (opt.skillEntry >= 0 && static_cast<std::size_t>(opt.skillEntry) < skillDoc.entries.size())
                    ? &skillDoc.entries[static_cast<std::size_t>(opt.skillEntry)] : nullptr) {
                const fs::path fxRoot = opt.skillTimelinePath.parent_path() / "effects";
                for (std::size_t ei = 0; ei < entry->effectActions.size(); ++ei) {
                    if (static_cast<int>(ei) == opt.skillEvent) continue;
                    const auto& act = entry->effectActions[ei];
                    fs::path p = act.packagePath.empty()
                        ? ev::SkillTimelineLoader::resolveEffectDirByName(fxRoot, act.effectName)
                        : fs::path(act.packagePath);
                    if (p.empty() && fs::exists(fxRoot)) {
                        p = ev::SkillTimelineLoader::resolveEffectDirByName(fxRoot, act.effectName);
                    }
                    if (p.empty() || (hasPkg && p.lexically_normal() == pkg.rootDir.lexically_normal())) continue;
                    auto op = std::make_shared<ev::EffectPackage>();
                    std::string oErr;
                    if (ev::EffectPackageLoader::loadPackage(p, *op, oErr)) {
                        ev::OverlayEffectLayerInput in{};
                        in.pkg = op.get();
                        in.triggerOffsetSec = act.startSec();
                        in.triggerEndSec = act.endSec();
                        in.mountBoneIndex = charModel.valid()
                            ? ev::SkillTimelineLoader::resolveMountBoneIndex(charModel, act.mountPointName)
                            : -1;
                        in.mountFollowRotation = true;
                        overlayPkgs.push_back(std::move(op));
                        overlayInputs.push_back(in);
                    }
                }
            }
        }
    }

    ev::VulkanDevice device(nullptr, opt.validation);
    ev::ViewportTarget target(device);
    target.create(opt.width, opt.height, false);

    ev::EffectRenderer renderer(device);
    renderer.initialize(target.shadowRenderPass(), target.depthPreRenderPass(), target.gbufferRenderPass(), target.sceneRenderPass());
    if (hasPkg) renderer.loadPackageResources(pkg);
    if (charModel.valid()) renderer.loadCharacterResources(charModel);
    if (weaponModel.valid()) renderer.loadWeaponResources(weaponModel);
    if (!overlayPkgs.empty()) {
        std::vector<ev::EffectPackage*> ptrs;
        ptrs.reserve(overlayPkgs.size());
        for (const auto& op : overlayPkgs) ptrs.push_back(op.get());
        renderer.syncOverlayPackageResources(ptrs);
    }

    ev::Camera camera;
    {
        glm::vec3 bMin(1e9f), bMax(-1e9f);
        bool any = false;
        if (hasPkg) {
            pkg.computeContentBounds(bMin, bMax);
            any = true;
        }
        if (charModel.valid()) {
            for (const auto& m : charModel.meshes) {
                if (!m.visible) continue;
                if (charModel.lodFilter >= 0 && m.lodLevel >= 0 && m.lodLevel != charModel.lodFilter) continue;
                bMin = any ? glm::min(bMin, m.boundsMin + charModel.modelPosition) : (m.boundsMin + charModel.modelPosition);
                bMax = any ? glm::max(bMax, m.boundsMax + charModel.modelPosition) : (m.boundsMax + charModel.modelPosition);
                any = true;
            }
            camera.yawRadians = opt.yawRadians;
            camera.pitchRadians = opt.pitchRadians;
        }
        if (any) camera.focusBounds(bMin, bMax);
        if (opt.hasCustomYaw) {
            camera.yawRadians = opt.yawRadians;
            camera.pitchRadians = opt.pitchRadians;
        }
    }

        if (hasPkg) {
            pkg.applyLogicDelay = opt.applyLogicDelay;
        }
        if (hasBasePkg) {
            basePkg.applyLogicDelay = opt.applyLogicDelay;
        }
        ev::WeaponAttachmentInput wpnAttach{};
        wpnAttach.model = weaponModel.valid() ? &weaponModel : nullptr;
        wpnAttach.attachBoneIndex = weaponAttachBoneIdx;
        wpnAttach.enabled = weaponModel.valid();

        ev::WorldEnvironmentConfig envCfg{};
        envCfg.skyPreset = opt.bgPreset;
        envCfg.applyPreset(opt.bgPreset);

        const int framesToRun = std::max(1, (opt.aaMode == 1) ? opt.taaFrames : 1);
        for (int tf = 0; tf < framesToRun; ++tf) {
            const bool taaJitter = (opt.aaMode == 1) && (framesToRun > 1) && (opt.debugMode == 0);
            VkCommandBuffer cmd = device.beginImmediateCommands();
            renderer.renderScene(cmd, 0, target, hasPkg ? &pkg : nullptr, camera, opt.timeSec,
                                 !opt.hideGrid, opt.wireframe, charModel.valid() ? &charModel : nullptr,
                                 opt.showBoundsGizmo, opt.showShapeGizmo, opt.soloNode,
                                 hasBasePkg ? &basePkg : nullptr, opt.compareSplitFrac, opt.bgPreset, !opt.hideAxes,
                                 opt.outlineEnabled, taaJitter, static_cast<std::uint32_t>(tf),
                                 &envCfg,
                                 wpnAttach.model ? &wpnAttach : nullptr,
                                 overlayInputs.empty() ? nullptr : &overlayInputs);
            ev::TaaUBO taaUbo{};
            renderer.fillTaaUbo(taaUbo, (opt.aaMode == 1) && (framesToRun > 1) && (opt.debugMode == 0), tf == 0);
            const auto& st = renderer.stats();
            target.runCompositePass(cmd, 0, taaUbo, opt.exposure, opt.debugMode, opt.bloomIntensity, opt.bgPreset,
                                    opt.bloomThreshold, opt.bloomEnabled, opt.aaMode, opt.casStrength, 1.0f,
                                    st.ppChromaticAberration, st.ppRadialBlur, st.ppBwFlash, st.ppSceneDark);
            device.endImmediateCommands(cmd);
        }

    const std::vector<std::uint8_t> rgba = target.readbackDisplayRgba8();
    if (!opt.outPpm.empty()) {
        writePpm(opt.outPpm, opt.width, opt.height, rgba);
    }

    // Background composite color without grid is near RGB(18, 22, 31)
    std::uint64_t brightPixels = 0;
    std::uint64_t nonBgPixels = 0;
    std::uint32_t maxChannel = 0;
    for (std::size_t i = 0; i + 3 < rgba.size(); i += 4) {
        const std::uint32_t r = rgba[i + 0];
        const std::uint32_t g = rgba[i + 1];
        const std::uint32_t b = rgba[i + 2];
        maxChannel = std::max(maxChannel, std::max({r, g, b}));
        if (std::abs(static_cast<int>(r) - 18) > 6 ||
            std::abs(static_cast<int>(g) - 22) > 6 ||
            std::abs(static_cast<int>(b) - 31) > 6) {
            ++nonBgPixels;
        }
        if (r > 60 || g > 60 || b > 60) {
            ++brightPixels;
        }
    }

    const auto& st = renderer.stats();
    std::cout << "Headless render complete:\n"
              << "  prefab=" << (hasPkg ? pkg.prefabPath : "<character-only>") << "\n"
              << "  nodes=" << pkg.nodes.size()
              << " textures=" << pkg.textures.size()
              << " meshes=" << pkg.meshes.size()
              << " shaders=" << pkg.shaders.size()
              << " materials=" << pkg.materials.size()
              << " anims=" << pkg.animations.size() << "\n";
    if (charModel.valid()) {
        std::cout << "  character=" << charModel.name
                  << " bones=" << charModel.bones.size()
                  << " charMeshes=" << charModel.meshes.size()
                  << " charAnims=" << charModel.animations.size()
                  << " mountBone=" << charModel.mountBoneIndex << "\n";
    }
    if (weaponModel.valid()) {
        std::cout << "  weapon=" << weaponModel.name
                  << " wpnMeshes=" << weaponModel.meshes.size()
                  << " attachBone=" << weaponAttachBoneIdx << "\n";
    }
    if (!overlayInputs.empty()) {
        std::cout << "  overlayLayers=" << overlayInputs.size() << "\n";
    }
    std::cout << "  visibleNodes=" << st.visibleNodes
              << " aliveParticles=" << st.aliveParticles
              << " drawCalls=" << st.drawCalls
              << " activePipelines=" << st.activePipelines
              << " frameTextures=" << st.frameTextures << "\n"
              << "  nonBgPixels=" << nonBgPixels
              << " brightPixels=" << brightPixels
              << " maxRgb=" << maxChannel << "\n";
    if (skillDoc.valid()) {
        if (const auto* se = (opt.skillEntry >= 0 && static_cast<std::size_t>(opt.skillEntry) < skillDoc.entries.size())
                ? &skillDoc.entries[static_cast<std::size_t>(opt.skillEntry)] : nullptr) {
            std::cout << "  skill=" << se->skillId << " anim=" << se->animName
                      << " triggerOffset=" << charModel.triggerOffsetSec
                      << " triggerEnd=" << charModel.triggerEndSec << "\n";
        }
    }
    if (!st.lastError.empty()) {
        std::cout << "  lastError=" << st.lastError << "\n";
    }

    renderer.shutdown();
    target.destroy();
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    HeadlessOptions opt;
    fs::path initialGuiPackage;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--headless-render" && i + 1 < argc) {
            opt.headless = true;
            opt.packageDir = argv[++i];
        } else if (arg == "--headless-character" && i + 1 < argc) {
            opt.headless = true;
            opt.characterDir = argv[++i];
        } else if (arg == "--out" && i + 1 < argc) {
            opt.outPpm = argv[++i];
        } else if (arg == "--time" && i + 1 < argc) {
            opt.timeSec = std::stof(argv[++i]);
        } else if (arg == "--exposure" && i + 1 < argc) {
            opt.exposure = std::stof(argv[++i]);
        } else if (arg == "--bloom" && i + 1 < argc) {
            opt.bloomIntensity = std::stof(argv[++i]);
        } else if (arg == "--bloom-threshold" && i + 1 < argc) {
            opt.bloomThreshold = std::stof(argv[++i]);
        } else if (arg == "--no-bloom") {
            opt.bloomEnabled = false;
        } else if (arg == "--no-outline") {
            opt.outlineEnabled = false;
        } else if (arg == "--aa" && i + 1 < argc) {
            const std::string m = argv[++i];
            if (m == "off") opt.aaMode = 0;
            else if (m == "fxaa") opt.aaMode = 2;
            else opt.aaMode = 1;
        } else if (arg == "--cas" && i + 1 < argc) {
            opt.casStrength = std::stof(argv[++i]);
        } else if (arg == "--taa-frames" && i + 1 < argc) {
            opt.taaFrames = std::max(1, std::stoi(argv[++i]));
        } else if (arg == "--no-axes") {
            opt.hideAxes = true;
        } else if (arg == "--debug-mode" && i + 1 < argc) {
            opt.debugMode = std::stoi(argv[++i]);
        } else if (arg == "--bg" && i + 1 < argc) {
            opt.bgPreset = std::stoi(argv[++i]);
        } else if (arg == "--character" && i + 1 < argc) {
            opt.characterDir = argv[++i];
        } else if (arg == "--char-anim" && i + 1 < argc) {
            opt.charAnimPath = argv[++i];
        } else if (arg == "--skill-timeline" && i + 1 < argc) {
            opt.skillTimelinePath = argv[++i];
        } else if (arg == "--skill-entry" && i + 1 < argc) {
            opt.skillEntry = std::stoi(argv[++i]);
        } else if (arg == "--skill-event" && i + 1 < argc) {
            opt.skillEvent = std::stoi(argv[++i]);
        } else if (arg == "--anim-index" && i + 1 < argc) {
            opt.animIndex = std::stoi(argv[++i]);
        } else if (arg == "--mount-bone" && i + 1 < argc) {
            opt.mountBoneSubstr = argv[++i];
        } else if (arg == "--trigger-offset" && i + 1 < argc) {
            opt.triggerOffset = std::stof(argv[++i]);
        } else if (arg == "--weapon" && i + 1 < argc) {
            opt.weaponDir = argv[++i];
        } else if (arg == "--multi-skill") {
            opt.multiSkill = true;
        } else if (arg == "--idle-preset" && i + 1 < argc) {
            opt.idlePreset = std::stoi(argv[++i]);
        } else if (arg == "--capture-frame" && i + 1 < argc) {
            opt.captureFrame = std::stoi(argv[++i]);
        } else if (arg == "--exit-frame" && i + 1 < argc) {
            opt.exitAfterFrames = std::stoi(argv[++i]);
        } else if (arg == "--char-shading" && i + 1 < argc) {
            opt.charShading = std::stoi(argv[++i]);
        } else if (arg == "--skeleton") {
            opt.showSkeleton = true;
        } else if (arg == "--bbox-gizmo") {
            opt.showBoundsGizmo = true;
        } else if (arg == "--shape-gizmo") {
            opt.showShapeGizmo = true;
        } else if (arg == "--apply-logic-delay") {
            opt.applyLogicDelay = true;
        } else if (arg == "--baseline-pkg" && i + 1 < argc) {
            opt.baselinePackageDir = argv[++i];
        } else if (arg == "--compare-split" && i + 1 < argc) {
            opt.compareSplitFrac = std::stof(argv[++i]);
        } else if (arg == "--yaw" && i + 1 < argc) {
            opt.hasCustomYaw = true;
            opt.yawRadians = std::stof(argv[++i]);
        } else if (arg == "--pitch" && i + 1 < argc) {
            opt.hasCustomYaw = true;
            opt.pitchRadians = std::stof(argv[++i]);
        } else if (arg == "--solo-node" && i + 1 < argc) {
            opt.soloNode = std::stoi(argv[++i]);
        } else if (arg == "--width" && i + 1 < argc) {
            opt.width = static_cast<std::uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--height" && i + 1 < argc) {
            opt.height = static_cast<std::uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--validation") {
            opt.validation = true;
        } else if (arg == "--wireframe") {
            opt.wireframe = true;
        } else if (arg == "--no-grid") {
            opt.hideGrid = true;
        } else if (arg == "--hide-all") {
            opt.hideAllNodes = true;
        } else if (!arg.empty() && arg[0] != '-') {
            initialGuiPackage = arg;
        }
    }

    try {
        if (opt.headless) {
            return runHeadless(opt);
        }

        ev::WorkbenchApp app;
        if (!app.initialize(initialGuiPackage, opt.validation, opt.characterDir, opt.charAnimPath,
                            opt.mountBoneSubstr, opt.triggerOffset, opt.skillTimelinePath,
                            opt.skillEntry, opt.skillEvent)) {
            return 1;
        }
        if (!opt.weaponDir.empty()) {
            app.openWeaponPackage(opt.weaponDir);
        }
        if (opt.idlePreset > 0) {
            app.applyBuffPreset(opt.idlePreset);
        }
        return app.run(opt.captureFrame, opt.exitAfterFrames);
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << "\n";
        return 1;
    }
}
