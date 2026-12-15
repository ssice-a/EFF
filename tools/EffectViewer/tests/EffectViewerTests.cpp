#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "core/AnimationEvaluator.h"
#include "core/AssetTypes.h"
#include "core/CharacterLoader.h"
#include "core/EditHistory.h"
#include "core/EffectPackageLoader.h"
#include "core/PackageSaver.h"
#include "core/ParticleSimulator.h"
#include "core/SkillTimeline.h"
#include "core/VkShaderCache.h"
#include "render/Camera.h"

namespace fs = std::filesystem;

namespace {

int gFailures = 0;

void check(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL] " << file << ":" << line << " (" << expr << ")\n";
        ++gFailures;
    }
}

#define CHECK(cond) check((cond), #cond, __FILE__, __LINE__)

void appendU32(std::vector<std::uint8_t>& buf, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        buf.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFu));
    }
}

void appendI32(std::vector<std::uint8_t>& buf, std::int32_t v) {
    appendU32(buf, static_cast<std::uint32_t>(v));
}

void appendF32(std::vector<std::uint8_t>& buf, float v) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &v, 4);
    appendU32(buf, bits);
}

void appendBlobStr(std::vector<std::uint8_t>& buf, const std::string& s) {
    appendI32(buf, static_cast<std::int32_t>(s.size()));
    buf.insert(buf.end(), s.begin(), s.end());
    const std::size_t pad = (4 - (s.size() & 3u)) & 3u;
    for (std::size_t i = 0; i < pad; ++i) buf.push_back(0);
}

void testCameraReverseZ() {
    ev::Camera cam;
    cam.target = glm::vec3(0.0f);
    cam.distance = 4.0f;
    cam.yawRadians = 0.0f;
    cam.pitchRadians = 0.0f;
    cam.nearPlane = 0.1f;
    cam.farPlane = 100.0f;

    const glm::mat4 proj = cam.projectionMatrix(16.0f / 9.0f);
    const glm::vec4 nearPt = proj * glm::vec4(0.0f, 0.0f, cam.nearPlane, 1.0f);
    const glm::vec4 farPt = proj * glm::vec4(0.0f, 0.0f, cam.farPlane, 1.0f);
    const float nearNdcZ = nearPt.z / nearPt.w;
    const float farNdcZ = farPt.z / farPt.w;

    CHECK(std::abs(nearNdcZ - 1.0f) < 1e-4f);
    CHECK(std::abs(farNdcZ - 0.0f) < 1e-4f);

    cam.focusBounds(glm::vec3(-1.0f, 0.0f, -1.0f), glm::vec3(1.0f, 2.0f, 1.0f));
    CHECK(std::abs(cam.target.y - 1.0f) < 1e-4f);
    CHECK(cam.distance > 1.0f);
}

void testHierarchyVisibilityAndSolo() {
    ev::EffectPackage pkg;
    ev::SceneNode root;
    root.name = "Root";
    root.parentIndex = -1;
    root.childIndices = {1, 3};

    ev::SceneNode childA;
    childA.name = "ChildA";
    childA.parentIndex = 0;
    childA.childIndices = {2};
    childA.localPosition = glm::vec3(2.0f, 0.0f, 0.0f);

    ev::SceneNode grandA;
    grandA.name = "GrandChildA1";
    grandA.parentIndex = 1;
    grandA.localPosition = glm::vec3(0.0f, 3.0f, 0.0f);

    ev::SceneNode childB;
    childB.name = "ChildB";
    childB.parentIndex = 0;

    pkg.nodes = {root, childA, grandA, childB};
    pkg.rootNodeIndex = 0;
    pkg.recomputeWorldMatrices();

    CHECK(std::abs(pkg.nodes[2].worldMatrix[3][0] - 2.0f) < 1e-4f);
    CHECK(std::abs(pkg.nodes[2].worldMatrix[3][1] - 3.0f) < 1e-4f);
    CHECK(!pkg.anySoloActive());
    CHECK(pkg.isNodeEffectiveVisible(0));
    CHECK(pkg.isNodeEffectiveVisible(2));
    CHECK(pkg.isNodeEffectiveVisible(3));

    // Hide ChildA -> hides GrandChildA1 as well
    pkg.nodes[1].visible = false;
    CHECK(pkg.isNodeEffectiveVisible(0));
    CHECK(!pkg.isNodeEffectiveVisible(1));
    CHECK(!pkg.isNodeEffectiveVisible(2));
    CHECK(pkg.isNodeEffectiveVisible(3));

    // Restore visibility, solo GrandChildA1 -> only solo'd branch renders
    pkg.nodes[1].visible = true;
    pkg.nodes[2].solo = true;
    CHECK(pkg.anySoloActive());
    CHECK(!pkg.isNodeEffectiveVisible(0));
    CHECK(!pkg.isNodeEffectiveVisible(1));
    CHECK(pkg.isNodeEffectiveVisible(2));
    CHECK(!pkg.isNodeEffectiveVisible(3));

    // Solo ChildA instead -> ChildA and GrandChildA1 visible, ChildB hidden
    pkg.nodes[2].solo = false;
    pkg.nodes[1].solo = true;
    CHECK(pkg.isNodeEffectiveVisible(1));
    CHECK(pkg.isNodeEffectiveVisible(2));
    CHECK(!pkg.isNodeEffectiveVisible(3));
}

void testParamBlobAndPackingAndContainers(const fs::path& tempDir) {
    // 1. Construct synthetic Endfield ParamBlob (ver=202506210)
    std::vector<std::uint8_t> blob;
    appendI32(blob, 202506210);
    appendI32(blob, 1); // 1 CB
    appendBlobStr(blob, "UnityPerMaterial");
    appendI32(blob, 48); // size
    appendI32(blob, 3);  // 3 members

    // _Color @ 0
    appendBlobStr(blob, "_Color");
    appendI32(blob, 0); appendI32(blob, 1); appendI32(blob, 4); appendI32(blob, 0); appendI32(blob, 0);
    appendI32(blob, 0);

    // _MainTex_ST @ 16
    appendBlobStr(blob, "_MainTex_ST");
    appendI32(blob, 0); appendI32(blob, 1); appendI32(blob, 4); appendI32(blob, 0); appendI32(blob, 0);
    appendI32(blob, 16);

    // _Intensity @ 32
    appendBlobStr(blob, "_Intensity");
    appendI32(blob, 0); appendI32(blob, 1); appendI32(blob, 1); appendI32(blob, 0); appendI32(blob, 0);
    appendI32(blob, 32);

    appendI32(blob, 0); // numStructs
    appendI32(blob, 0); // numResources

    appendI32(blob, 1); // 1 DescriptorSet
    appendBlobStr(blob, "Set1");
    appendI32(blob, 1); // setId
    appendI32(blob, 1); // numBindings
    appendI32(blob, 1); // maxBindingIndex
    appendBlobStr(blob, "UnityPerMaterial");
    appendI32(blob, 0); // binding
    appendI32(blob, 6); // UBO
    appendU32(blob, 0x00000010u);
    appendU32(blob, 0u);

    ev::ParamBlobData parsed;
    std::string err;
    CHECK(ev::EffectPackageLoader::parseParamBlobBinary(blob, parsed, err));
    CHECK(parsed.version == 202506210);
    CHECK(parsed.constantBuffers.size() == 1);
    const auto* cb = parsed.findCb("UnityPerMaterial");
    CHECK(cb != nullptr);
    if (cb) {
        ev::MaterialAsset mat;
        mat.colorProps["_Color"] = glm::vec4(0.25f, 0.5f, 0.75f, 1.0f);
        mat.floatProps["_Intensity"] = 3.5f;
        ev::MaterialTexProp tex;
        tex.name = "_MainTex";
        tex.scale = glm::vec2(2.0f, 4.0f);
        tex.offset = glm::vec2(0.1f, 0.2f);
        mat.texProps.push_back(tex);

        ev::ParamConstantBufferMeta commonCb;
        commonCb.name = "UnityPerMaterial";
        commonCb.size = 64;
        commonCb.params.push_back({"_PerObjDummy", 0, 1, 1, 0, 0, 36});
        commonCb.params.push_back({"_perObjOpacity", 0, 1, 1, 0, 0, 40});
        commonCb.params.push_back({"_CommonTint", 0, 1, 4, 0, 0, 48});
        mat.colorProps["_CommonTint"] = glm::vec4(0.5f, 0.25f, 0.75f, 1.0f);

        std::map<std::string, ev::TextureAsset> dummyTex;
        std::vector<std::uint8_t> ubo;
        ev::EffectPackageLoader::packUnityPerMaterial(*cb, nullptr, mat, dummyTex, ubo, &commonCb);
        CHECK(ubo.size() == 64);

        float col0 = 0.0f, stX = 0.0f, stW = 0.0f, inten = 0.0f, opacity = 0.0f, ct0 = 0.0f;
        std::memcpy(&col0, ubo.data() + 0, 4);
        std::memcpy(&stX, ubo.data() + 16, 4);
        std::memcpy(&stW, ubo.data() + 28, 4);
        std::memcpy(&inten, ubo.data() + 32, 4);
        std::memcpy(&opacity, ubo.data() + 40, 4);
        std::memcpy(&ct0, ubo.data() + 48, 4);
        CHECK(std::abs(col0 - 0.25f) < 1e-5f);
        CHECK(std::abs(stX - 2.0f) < 1e-5f);
        CHECK(std::abs(stW - 0.2f) < 1e-5f);
        CHECK(std::abs(inten - 3.5f) < 1e-5f);
        CHECK(std::abs(opacity - 1.0f) < 1e-5f);
        CHECK(std::abs(ct0 - 0.5f) < 1e-5f);
    }

    // 2. Synthetic EFFTEXB1 + EFFMSHB1 roundtrip
    fs::create_directories(tempDir);
    const fs::path texPath = tempDir / "test.texbin";
    {
        std::vector<std::uint8_t> tb;
        const char magic[8] = {'E','F','F','T','E','X','B','1'};
        tb.insert(tb.end(), magic, magic + 8);
        appendI32(tb, 1);  // ver
        appendI32(tb, 4);  // width
        appendI32(tb, 4);  // height
        appendI32(tb, 4);  // RGBA32
        appendI32(tb, 2);  // Tex2D
        appendI32(tb, 1);  // mipCount
        appendI32(tb, 1);  // imageCount
        appendI32(tb, 1);  // sRGB
        appendI32(tb, 1);  // filter
        appendI32(tb, 1);  // aniso
        appendF32(tb, 0.0f);
        appendI32(tb, 0); appendI32(tb, 0); appendI32(tb, 0);
        const std::uint32_t payloadBytes = 4 * 4 * 4;
        appendU32(tb, payloadBytes);
        for (std::uint32_t i = 0; i < payloadBytes; ++i) {
            tb.push_back(static_cast<std::uint8_t>(i & 0xFFu));
        }
        std::ofstream f(texPath, std::ios::binary);
        f.write(reinterpret_cast<const char*>(tb.data()), static_cast<std::streamsize>(tb.size()));
    }
    ev::TextureAsset loadedTex;
    CHECK(ev::EffectPackageLoader::loadTexBin(texPath, loadedTex, err));
    CHECK(loadedTex.width == 4 && loadedTex.height == 4 && loadedTex.payload.size() == 64);

    const fs::path meshPath = tempDir / "test.meshbin";
    {
        std::vector<std::uint8_t> mb;
        const char magic[8] = {'E','F','F','M','S','H','B','1'};
        mb.insert(mb.end(), magic, magic + 8);
        appendI32(mb, 1);  // ver
        appendU32(mb, 3); // vertexCount
        appendU32(mb, 3); // indexCount
        appendU32(mb, 7u); // attrMask: normal(1) | tangent(2) | color(4)
        appendU32(mb, 1u); // uvMask: UV0
        appendI32(mb, 2); for (int k = 1; k < 8; ++k) appendI32(mb, 0); // uvDims[8]
        appendF32(mb, -1.0f); appendF32(mb, -1.0f); appendF32(mb, 0.0f);
        appendF32(mb,  1.0f); appendF32(mb,  1.0f); appendF32(mb, 0.0f);
        appendI32(mb, 1); // submeshCount

        appendU32(mb, 0); appendU32(mb, 3); appendI32(mb, 0);
        appendU32(mb, 0); appendU32(mb, 0); appendU32(mb, 3);
        appendF32(mb, -1.0f); appendF32(mb, -1.0f); appendF32(mb, 0.0f);
        appendF32(mb,  1.0f); appendF32(mb,  1.0f); appendF32(mb, 0.0f);

        appendU32(mb, 0); appendU32(mb, 1); appendU32(mb, 2);

        // SoA positions
        appendF32(mb, 0.0f); appendF32(mb, 1.0f); appendF32(mb, 0.0f);
        appendF32(mb, 1.0f); appendF32(mb, -1.0f); appendF32(mb, 0.0f);
        appendF32(mb, -1.0f); appendF32(mb, -1.0f); appendF32(mb, 0.0f);
        // SoA normals
        for (int v = 0; v < 3; ++v) { appendF32(mb, 0.0f); appendF32(mb, 0.0f); appendF32(mb, 1.0f); }
        // SoA tangents
        for (int v = 0; v < 3; ++v) { appendF32(mb, 1.0f); appendF32(mb, 0.0f); appendF32(mb, 0.0f); appendF32(mb, 1.0f); }
        // SoA colors
        for (int v = 0; v < 3; ++v) { appendF32(mb, 1.0f); appendF32(mb, 1.0f); appendF32(mb, 1.0f); appendF32(mb, 1.0f); }
        // SoA UV0
        for (int v = 0; v < 3; ++v) { appendF32(mb, 0.5f); appendF32(mb, 0.5f); }

        std::ofstream f(meshPath, std::ios::binary);
        f.write(reinterpret_cast<const char*>(mb.data()), static_cast<std::streamsize>(mb.size()));
    }
    ev::MeshAsset loadedMesh;
    CHECK(ev::EffectPackageLoader::loadMeshBin(meshPath, loadedMesh, err));
    CHECK(loadedMesh.vertices.size() == 3 && loadedMesh.indices.size() == 3 && loadedMesh.submeshes.size() == 1);
}

void testRealSamplePackage(const fs::path& efffxDir) {
    if (!fs::exists(efffxDir / "runtime" / "runtime-assets.json")) {
        std::cout << "[INFO] Sample package not found, skipping real package test: " << efffxDir.string() << "\n";
        return;
    }

    ev::EffectPackage pkg;
    std::string err;
    CHECK(ev::EffectPackageLoader::loadPackage(efffxDir, pkg, err));
    if (!err.empty()) {
        std::cerr << "loadPackage error: " << err << "\n";
    }
    CHECK(pkg.nodes.size() == 9);
    CHECK(pkg.rootNodeIndex == 0);
    CHECK(pkg.textures.size() == 9);
    CHECK(pkg.meshes.size() == 2);
    CHECK(pkg.shaders.size() == 1);
    CHECK(pkg.materials.size() == 6);

    ev::VkShaderCache cache;
    bool testedLiveDecode = false;
    for (const auto& mat : pkg.materials) {
        CHECK(!mat.matchedVariants.empty());
        if (mat.matchedVariants.empty()) {
            continue;
        }
        const auto& mv = mat.matchedVariants.front();
        std::vector<std::uint32_t> vsWords;
        CHECK(ev::VkShaderCache::loadSpirvFile(mv.vertexSpvPath, vsWords, err));
        const auto locs = ev::VkShaderCache::readSpirvInputLocations(vsWords);
        CHECK(locs.size() >= 6);

        if (!testedLiveDecode) {
            const auto shaderIt = pkg.shaderIndexById.find(mat.shaderIdentity);
            CHECK(shaderIt != pkg.shaderIndexById.end());
            if (shaderIt != pkg.shaderIndexById.end()) {
                const auto& shader = pkg.shaders[shaderIt->second];
                const auto* vref = ev::VkShaderCache::matchVariant(shader, mv.subShaderIndex, mv.passIndex, mat.liveKeywords);
                CHECK(vref != nullptr);
                if (vref) {
                    ev::DecodedVariantPayload livePayload;
                    CHECK(cache.decodeVariantFromVkBlob(
                        shader, mv.subShaderIndex, vref->blobIndex, vref->paramBlobIndex, livePayload, err));
                    CHECK(livePayload.vertexSpirv == vsWords);
                    CHECK(!livePayload.fragmentSpirv.empty());
                    CHECK(livePayload.params.findCb("UnityPerMaterial") != nullptr);
                    testedLiveDecode = true;
                }
            }
        }
    }
    CHECK(testedLiveDecode);

    // Verify Shuriken particle simulation on real Endfield package
    ev::ParticleSimulator simA, simB;
    simA.simulatePackage(pkg, 0.15f);
    simB.simulatePackage(pkg, 1.80f);
    simB.simulatePackage(pkg, 0.15f); // scrub back must match identically
    CHECK(simA.totalAliveParticles() > 50);
    CHECK(simA.totalAliveParticles() == simB.totalAliveParticles());

    // Burst heart (node 3: Particle System (4)) evaluates animated Custom1.z dissolve curve monotonically
    const auto* e3 = simA.findEmitter(3);
    CHECK(e3 != nullptr && !e3->particles.empty());
    if (e3 && !e3->particles.empty()) {
        const float zEarly = e3->particles[0].custom1.z;
        CHECK(zEarly > 0.36f && zEarly < 1.0f);
        ev::ParticleSimulator simMid;
        simMid.simulatePackage(pkg, 0.35f);
        const auto* e3Mid = simMid.findEmitter(3);
        CHECK(e3Mid != nullptr && !e3Mid->particles.empty());
        if (e3Mid && !e3Mid->particles.empty()) {
            CHECK(e3Mid->particles[0].custom1.z > zEarly);
        }
    }

    // Delayed bokeh emitter (node 7: loopguangban, delay=1.3s) is 0 at t=0.15s, active at t=1.80s with 2x2 UV tiles
    const auto* e7Early = simA.findEmitter(7);
    CHECK(e7Early != nullptr && e7Early->particles.empty());
    simB.simulatePackage(pkg, 1.80f);
    const auto* e7Late = simB.findEmitter(7);
    CHECK(e7Late != nullptr && e7Late->particles.size() >= 5);
    if (e7Late && !e7Late->particles.empty()) {
        CHECK(std::abs(e7Late->particles[0].uvRect.z - 0.5f) < 1e-4f);
        CHECK(std::abs(e7Late->particles[0].uvRect.w - 0.5f) < 1e-4f);
    }
}

void testCurvesGradientsAndSaveBack(const fs::path& efffxDir, const fs::path& scratchCopyDir) {
    ev::AnimationCurve curve;
    curve.keys = {
        {0.0f, 0.0f, 0.0f, 0.0f},
        {1.0f, 1.0f, 0.0f, 0.0f}
    };
    CHECK(std::abs(curve.evaluate(0.5f) - 0.5f) < 1e-4f);
    CHECK(std::abs(curve.evaluate(0.25f) - 0.15625f) < 1e-4f);

    ev::Gradient grad;
    grad.colorKeys = {{0.0f, {1, 0, 0}}, {1.0f, {0, 0, 1}}};
    grad.alphaKeys = {{0.0f, 0.0f}, {1.0f, 1.0f}};
    const glm::vec4 gMid = grad.evaluate(0.5f);
    CHECK(std::abs(gMid.r - 0.5f) < 1e-4f && std::abs(gMid.b - 0.5f) < 1e-4f && std::abs(gMid.a - 0.5f) < 1e-4f);

    if (!fs::exists(efffxDir / "runtime" / "runtime-assets.json")) return;

    std::error_code ec;
    fs::remove_all(scratchCopyDir, ec);
    fs::create_directories(scratchCopyDir);
    fs::copy(efffxDir, scratchCopyDir, fs::copy_options::recursive | fs::copy_options::overwrite_existing);

    ev::EffectPackage pkg;
    std::string err;
    CHECK(ev::EffectPackageLoader::loadPackage(scratchCopyDir, pkg, err));
    CHECK(pkg.nodes.size() == 9);

    const float origPosY = pkg.nodes[0].localPosition.y;
    pkg.nodes[0].activeSelf = !pkg.nodes[0].activeSelf; // GameObject ClassID 1 is not editable in EFF_EFFECT_EDIT v1
    pkg.nodes[0].localPosition.y += 1.25f;
    pkg.materials[0].floatProps["_TintColorIntensity"] = 12.5f;
    if (!pkg.nodes[3].particleSystem.objectJsonPath.empty()) {
        pkg.nodes[3].particleSystem.startSize = 2.25f;
    }

    // Verify EFF_EFFECT_EDIT v1 export before saveEdits mutates baseline files on disk.
    if (fs::exists(scratchCopyDir / "source" / "manifest.json")) {
        const fs::path editsPath = scratchCopyDir.parent_path() / "test_eff_edits.json";
        ev::SaveResult effRes;
        CHECK(ev::PackageSaver::exportEffEdits(pkg, editsPath, effRes, err));
        CHECK(effRes.filesWritten >= 2);

        std::ifstream editsIn(editsPath);
        CHECK(static_cast<bool>(editsIn));
        nlohmann::json editsDoc;
        editsIn >> editsDoc;
        CHECK(editsDoc.value("format", "") == "EFF_EFFECT_EDIT");
        CHECK(editsDoc.value("version", 0) == 1);
        CHECK(editsDoc.value("sourceManifestSha256", "").size() == 64);
        CHECK(editsDoc.value("sourceEffectSha256", "").size() == 64);
        CHECK(editsDoc.contains("objects") && editsDoc["objects"].is_array());
        CHECK(editsDoc["objects"].size() == static_cast<size_t>(effRes.filesWritten));
        for (const auto& entry : editsDoc["objects"]) {
            CHECK(entry.value("identity", "") != pkg.nodes[0].identity); // never emit GameObject ClassID 1
            CHECK(entry.value("sourceDataSha256", "").size() == 64);
            CHECK(entry.contains("data") && entry["data"].is_object());
        }

        // Baseline objects/*.json inside scratchCopyDir must remain unmutated by exportEffEdits.
        ev::EffectPackage untouchedCheck;
        CHECK(ev::EffectPackageLoader::loadPackage(scratchCopyDir, untouchedCheck, err));
        CHECK(std::abs(untouchedCheck.nodes[0].localPosition.y - origPosY) < 1e-5f);
    }

    ev::SaveResult sr;
    CHECK(ev::PackageSaver::saveEdits(pkg, sr, err));
    CHECK(sr.filesWritten >= 2);

    ev::EffectPackage reloaded;
    CHECK(ev::EffectPackageLoader::loadPackage(scratchCopyDir, reloaded, err));
    CHECK(std::abs(reloaded.nodes[0].localPosition.y - pkg.nodes[0].localPosition.y) < 1e-4f);
    CHECK(std::abs(reloaded.nodes[3].particleSystem.startSize - 2.25f) < 1e-4f);
    CHECK(std::abs(reloaded.materials[0].floatProps.at("_TintColorIntensity") - 12.5f) < 1e-4f);
}

void writeSampleEffEditsArtifact(const fs::path& efffxDir, const fs::path& outEditsPath) {
    ev::EffectPackage pkg;
    std::string err;
    CHECK(ev::EffectPackageLoader::loadPackage(efffxDir, pkg, err));
    pkg.nodes[0].localPosition.y += 1.25f;
    pkg.materials[0].floatProps["_TintColorIntensity"] = 12.5f;
    if (!pkg.nodes[3].particleSystem.objectJsonPath.empty()) {
        pkg.nodes[3].particleSystem.startSize = 2.25f;
    }
    if (pkg.effectSetting.present) {
        pkg.effectSetting.cullDis = 140.0f;
        pkg.effectSetting.bboxMax.y += 1.0f;
    }
    ev::SaveResult effRes;
    CHECK(ev::PackageSaver::exportEffEdits(pkg, outEditsPath, effRes, err));
    CHECK(effRes.filesWritten >= 2);
}

void testEffectAnimationEvaluator(const fs::path& efffxDir) {
    if (!fs::exists(efffxDir / "runtime" / "animations" / "000000.anim.json")) return;
    ev::EffectPackage pkg;
    std::string err;
    CHECK(ev::EffectPackageLoader::loadPackage(efffxDir, pkg, err));
    CHECK(pkg.animations.size() >= 1);
    if (pkg.animations.empty()) return;

    const auto& clip = pkg.animations[0];
    CHECK(clip.name == "A_fxbat_liino_relax_react_01");
    CHECK(std::abs(clip.stopTime - 0.3f) < 1e-4f);
    CHECK(clip.translations.size() == 1);
    CHECK(clip.translations[0].path == "2/1");

    const auto pathMap = ev::AnimationEvaluator::buildNodePathMap(pkg);
    CHECK(pathMap.contains("2/1"));
    const std::size_t node21 = static_cast<std::size_t>(pathMap.at("2/1"));
    const glm::vec3 origPos21 = pkg.nodes[node21].localPosition;

    ev::EvaluatedPackagePose pose0, pose05;
    ev::AnimationEvaluator::evaluatePackagePose(pkg, 0.0f, glm::mat4(1.0f), pose0);
    ev::AnimationEvaluator::evaluatePackagePose(pkg, 0.05f, glm::mat4(1.0f), pose05);

    CHECK(pose0.nodeAnimated[node21]);
    CHECK(std::abs(pose0.localPositions[node21].x - (-0.098f)) < 1e-3f);
    CHECK(std::abs(pose0.localPositions[node21].y - 1.278f) < 1e-3f);
    CHECK(std::abs(pose05.localPositions[node21].x - (-0.116f)) < 1e-3f);
    CHECK(std::abs(pose05.localPositions[node21].y - 1.273f) < 1e-3f);
    // Base package nodes must remain untouched by non-destructive animation evaluation
    CHECK(glm::length(pkg.nodes[node21].localPosition - origPos21) < 1e-6f);
}

void testCharacterSkelMeshAndAnimPipelines(const fs::path& tempDir) {
    // 1. Test EFF_ANIMATION_LIBRARY (.eanim) JSON parsing & slerp evaluation
    {
        std::error_code ec;
        fs::create_directories(tempDir, ec);
        const fs::path eanimPath = tempDir / "sample_test.eanim";
        const nlohmann::json eanim = {
            {"format", "EFF_ANIMATION_LIBRARY"},
            {"coordinate", "unity-y-up-left-handed"},
            {"skeleton", {
                {{"path", "Root"}, {"parent", nullptr}, {"position", {0,0,0}}, {"rotation", {0,0,0,1}}, {"scale", {1,1,1}}},
                {{"path", "Root/Hand"}, {"parent", "Root"}, {"position", {1,0,0}}, {"rotation", {0,0,0,1}}, {"scale", {1,1,1}}}
            }},
            {"clips", {
                {
                    {"name", "Wave"},
                    {"kind", "Anim"},
                    {"duration", 1.0f},
                    {"loop", true},
                    {"times", {0.0f, 1.0f}},
                    {"tracks", {
                        {
                            {"path", "Root/Hand"},
                            {"samples", {
                                {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f},
                                {3.0f, 2.0f, 0.0f, 0.0f, 0.7071068f, 0.0f, 0.7071068f, 1.0f, 1.0f, 1.0f}
                            }}
                        }
                    }}
                }
            }}
        };
        {
            std::ofstream out(eanimPath);
            out << eanim.dump(2);
        }

        ev::CharacterModel synth;
        synth.bones = {
            {"Root", "Root", -1, {0,0,0}, {1,0,0,0}, {1,1,1}},
            {"Root/Hand", "Hand", 0, {1,0,0}, {1,0,0,0}, {1,1,1}}
        };
        synth.boneIndexByPath["Root"] = 0;
        synth.boneIndexByPath["Root/Hand"] = 1;
        synth.mountBoneIndex = 1;

        std::string err;
        CHECK(ev::CharacterLoader::loadAnimationFile(eanimPath, synth, err));
        CHECK(synth.animations.size() == 1);
        synth.activeAnimIndex = 0;

        ev::CharacterPoseResult pMid;
        ev::CharacterLoader::evaluatePose(synth, 0.5f, pMid);
        CHECK(pMid.hasMount);
        CHECK(std::abs(pMid.boneWorldPositions[1].x - 2.0f) < 1e-3f);
        CHECK(std::abs(pMid.boneWorldPositions[1].y - 1.0f) < 1e-3f);

        // Moving bone + World-Space ParticleSystem leaves early particle behind late particle
        ev::EffectPackage tinyFx;
        ev::SceneNode n;
        n.identity = "mover";
        n.name = "Mover";
        n.visible = true;
        n.activeSelf = true;
        n.hasParticleSystem = true;
        n.particleSystem.enabled = true;
        n.particleSystem.moveWithTransform = true; // World space
        n.particleSystem.lengthInSec = 2.0f;
        n.particleSystem.startLifetime = 2.0f;
        n.particleSystem.startLifetimeCurve.scalar = 2.0f;
        n.particleSystem.rateOverTime = 20.0f;
        n.particleSystem.rateOverTimeCurve.scalar = 20.0f;
        n.particleSystem.startSpeed = 0.0f;
        n.particleSystem.startSpeedCurve.scalar = 0.0f;
        tinyFx.nodes.push_back(n);
        tinyFx.rootNodeIndex = 0;

        ev::ParticleSimulator sim;
        sim.simulatePackage(tinyFx, 0.8f, [&](std::size_t, float t) -> glm::mat4 {
            ev::CharacterPoseResult cp;
            ev::CharacterLoader::evaluatePose(synth, t, cp);
            return cp.mountWorldMatrix;
        });
        const auto* em = sim.findEmitter(0);
        CHECK(em != nullptr && em->particles.size() >= 10);
        if (em && em->particles.size() >= 10) {
            CHECK(em->particles.front().position.x < em->particles.back().position.x - 0.5f);
        }
        std::filesystem::remove_all(tempDir, ec);
    }

    // 2. Test real EFF character (.eff) skeleton + skinned meshes + bindposes + WIC PNG textures
    const fs::path liinoEff = "E:/EIEM_Workspace/assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0035_liino_postmodel.eff";
    if (fs::exists(liinoEff / "mod.ini")) {
        ev::CharacterModel charM;
        std::string err;
        CHECK(ev::CharacterLoader::loadEffPackage(liinoEff, charM, err));
        CHECK(charM.bones.size() == 367);
        CHECK(charM.meshes.size() >= 20);
        CHECK(charM.textures.size() > 0);
        CHECK(charM.animations.size() >= 3);

        // Verify Rest Pose matrix * bindPose maps every palette bone consistently into upright Unity Y-up space
        charM.activeAnimIndex = 0; // [Built-in] Rest Pose
        ev::CharacterPoseResult restPose;
        ev::CharacterLoader::evaluatePose(charM, 0.0f, restPose);
        bool checkedBodyMesh = false;
        for (const auto& mesh : charM.meshes) {
            if (mesh.name.find("S_actor_liino_body_01_lod0") == std::string::npos) continue;
            checkedBodyMesh = true;
            CHECK(mesh.boundsMax.y > 1.3f && mesh.boundsMin.y >= -0.2f);
            CHECK(mesh.bindPoses.size() == mesh.boneMapIndices.size());
            CHECK(!mesh.boneMapIndices.empty());
            glm::mat4 refProd(1.0f);
            bool haveRef = false;
            for (std::size_t b = 0; b < mesh.boneMapIndices.size(); ++b) {
                const std::int32_t sb = mesh.boneMapIndices[b];
                CHECK(sb >= 0);
                if (sb >= 0) {
                    const glm::mat4 prod = restPose.boneWorldMatrices[static_cast<std::size_t>(sb)] * mesh.bindPoses[b];
                    if (!haveRef) {
                        refProd = prod;
                        haveRef = true;
                    } else {
                        float maxErr = 0.0f;
                        for (int c = 0; c < 4; ++c) {
                            for (int r = 0; r < 4; ++r) {
                                maxErr = std::max(maxErr, std::abs(prod[c][r] - refProd[c][r]));
                            }
                        }
                        CHECK(maxErr < 0.025f);
                    }
                }
            }
            break;
        }
        CHECK(checkedBodyMesh);

        // Verify Skill Slash Arc moves Bip001_R_Hand significantly
        charM.activeAnimIndex = 2; // Skill Slash Arc
        for (std::size_t i = 0; i < charM.bones.size(); ++i) {
            if (charM.bones[i].name == "Bip001_R_Hand") {
                charM.mountBoneIndex = static_cast<std::int32_t>(i);
                break;
            }
        }
        ev::CharacterPoseResult poseA, poseB;
        ev::CharacterLoader::evaluatePose(charM, 0.0f, poseA);
        ev::CharacterLoader::evaluatePose(charM, 0.45f, poseB);
        CHECK(poseA.hasMount && poseB.hasMount);
        CHECK(glm::length(glm::vec3(poseB.mountWorldMatrix[3]) - glm::vec3(poseA.mountWorldMatrix[3])) > 0.1f);
    }

    // 3. Test real EFFANM2 + EFF_ANIMATION_ACL/1 binary .effanim decompression if available
    const fs::path vmdRoot = "E:/vscode/EIEM/bin/local-deployments/.20261212-vmd-batch-vmd-batch-work";
    if (fs::exists(vmdRoot)) {
        fs::path foundEffAnim;
        std::error_code ec;
        for (auto it = fs::recursive_directory_iterator(vmdRoot, ec); it != fs::recursive_directory_iterator(); ++it) {
            if (ec) break;
            if (it->is_regular_file() && it->path().extension() == ".effanim") {
                foundEffAnim = it->path();
                break;
            }
        }
        if (!foundEffAnim.empty()) {
            ev::CharacterModel dummy;
            std::string err;
            CHECK(ev::CharacterLoader::loadAnimationFile(foundEffAnim, dummy, err));
            CHECK(dummy.animations.size() == 1);
            if (!dummy.animations.empty()) {
                const auto& c = dummy.animations[0];
                CHECK(c.sourceKind == "effanim-acl");
                CHECK(c.tracks.size() > 10);
                CHECK(!c.tracks[0].samples.empty());
                const auto& q = c.tracks[0].samples[0].rot;
                CHECK(std::abs(glm::length(q) - 1.0f) < 1e-2f);
            }
        }
    }
}

void testStep5AdvancedModulesAndEffectSetting(const fs::path& sampleDir, const fs::path& tempCopyDir) {
    // 1. TrailModule (PerParticle & Ribbon) + InheritVelocity + Size/Rotation/ColorBySpeed + SubModule propagation
    {
        ev::EffectPackage pkg;
        ev::SceneNode parent;
        parent.identity = "parent_ps";
        parent.name = "ParentEmitter";
        parent.hasParticleSystem = true;
        auto& pps = parent.particleSystem;
        pps.identity = "ps_comp_parent";
        pps.enabled = true;
        pps.lengthInSec = 2.0f;
        pps.looping = false;
        pps.startLifetime = 0.25f;
        pps.startLifetimeCurve.scalar = 0.25f;
        pps.startSpeed = 4.0f;
        pps.startSpeedCurve.scalar = 4.0f;
        pps.rateOverTimeCurve.scalar = 20.0f;
        pps.moveWithTransform = true;
        pps.inheritVelocity.enabled = true;
        pps.inheritVelocity.mode = 0;
        pps.inheritVelocity.curve.scalar = 1.0f;
        pps.sizeBySpeed.enabled = true;
        pps.sizeBySpeed.range = {0.0f, 10.0f};
        pps.sizeBySpeed.x.scalar = 2.0f;
        pps.rotationBySpeed.enabled = true;
        pps.rotationBySpeed.range = {0.0f, 10.0f};
        pps.rotationBySpeed.z.scalar = 3.14159f;
        pps.colorBySpeed.enabled = true;
        pps.colorBySpeed.range = {0.0f, 10.0f};
        pps.colorBySpeed.gradient.minMaxState = 0;
        pps.colorBySpeed.gradient.maxColor = {0.5f, 1.0f, 0.25f, 1.0f};

        pps.trail.enabled = true;
        pps.trail.mode = 0; // PerParticle
        pps.trail.ratio = 1.0f;
        pps.trail.lifetime.scalar = 0.5f;
        pps.trail.minVertexDistance = 0.05f;
        pps.trail.widthOverTrail.scalar = 0.35f;

        pps.subModule.enabled = true;
        ev::ParticleSubEmitterEntry birthSub;
        birthSub.targetNodeIndex = 1;
        birthSub.type = 0; // Birth
        birthSub.properties = 7; // Color | Size | Rot
        birthSub.emitProbability = 1.0f;
        ev::ParticleSubEmitterEntry deathSub;
        deathSub.targetNodeIndex = 1;
        deathSub.type = 2; // Death
        deathSub.properties = 1;
        deathSub.emitProbability = 1.0f;
        pps.subModule.subEmitters = {birthSub, deathSub};

        ev::SceneNode child;
        child.identity = "child_ps";
        child.name = "SubChildEmitter";
        child.parentIndex = 0;
        child.hasParticleSystem = true;
        auto& cps = child.particleSystem;
        cps.identity = "ps_comp_child";
        cps.enabled = true;
        cps.isSubEmitterTarget = true;
        cps.lengthInSec = 0.5f;
        cps.looping = false;
        cps.emissionEnabled = false;
        cps.startLifetimeCurve.scalar = 0.6f;
        cps.startSizeCurve.scalar = 0.5f;
        cps.trail.enabled = true;
        cps.trail.mode = 1; // Ribbon connecting live sub-emitter particles
        cps.trail.ribbonCount = 1;
        cps.trail.widthOverTrail.scalar = 0.2f;

        pkg.nodes.push_back(parent);
        pkg.nodes.push_back(child);
        pkg.nodes[0].childIndices.push_back(1);
        pkg.rootNodeIndex = 0;

        ev::ParticleSimulator sim;
        sim.simulatePackage(pkg, 0.35f, [](std::size_t, float t) -> glm::mat4 {
            return glm::translate(glm::mat4(1.0f), glm::vec3(t * 2.0f, 0.0f, 0.0f));
        });

        const auto* parentOut = sim.findEmitter(0);
        const auto* childOut = sim.findEmitter(1);
        CHECK(parentOut != nullptr && !parentOut->particles.empty());
        CHECK(parentOut != nullptr && !parentOut->trailRibbons.empty());
        if (parentOut && !parentOut->particles.empty()) {
            CHECK(parentOut->particles.front().size3.x > 1.5f); // SizeBySpeed applied
            CHECK(std::abs(parentOut->particles.front().rotationRad.z) > 0.05f); // RotationBySpeed applied
            CHECK(parentOut->particles.front().color.b < 0.5f); // ColorBySpeed applied
        }
        if (parentOut && !parentOut->trailRibbons.empty()) {
            CHECK(parentOut->trailRibbons.front().points.size() >= 2);
            CHECK(parentOut->trailRibbons.front().totalLength > 0.01f);
        }
        CHECK(childOut != nullptr && !childOut->particles.empty());
        CHECK(childOut != nullptr && !childOut->trailRibbons.empty());
    }

    // 2. Real .efffx EffectSetting/EffectAnimation parse + applyLogicDelay + ClassID 114 EFF build roundtrip
    if (fs::exists(sampleDir / "effect.json")) {
        std::error_code ec;
        fs::remove_all(tempCopyDir, ec);
        fs::copy(sampleDir, tempCopyDir, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
        CHECK(!ec);

        ev::EffectPackage pkg;
        std::string err;
        CHECK(ev::EffectPackageLoader::loadPackage(tempCopyDir, pkg, err));
        CHECK(pkg.effectSetting.present);
        CHECK(pkg.effectAnimation.present);
        CHECK(std::abs(pkg.effectSetting.delay - 2.96666f) < 0.05f);
        CHECK(pkg.effectSetting.duration > 4.0f);

        // With applyLogicDelay = true, particle emitters before effectSetting.delay should not emit yet
        pkg.applyLogicDelay = true;
        ev::ParticleSimulator simBeforeDelay, simAfterDelay;
        simBeforeDelay.simulatePackage(pkg, 1.0f);
        CHECK(simBeforeDelay.totalAliveParticles() == 0);
        simAfterDelay.simulatePackage(pkg, pkg.effectSetting.delay + 0.5f);
        CHECK(simAfterDelay.totalAliveParticles() > 0);

        // Mutate ClassID 114 EffectSetting + ParticleSystem TrailModule & export EFF_EFFECT_EDIT v1
        pkg.effectSetting.bboxMin = glm::vec3(-3.25f, -1.5f, -3.25f);
        pkg.effectSetting.bboxMax = glm::vec3(3.25f, 4.5f, 3.25f);
        pkg.effectSetting.cullDis = 140.0f;
        for (auto& n : pkg.nodes) {
            if (n.hasParticleSystem) {
                n.particleSystem.trail.enabled = true;
                n.particleSystem.trail.widthOverTrail.scalar = 0.45f;
                break;
            }
        }
        // Always test direct saveEdits roundtrip on objects/*.json
        ev::SaveResult directRes;
        CHECK(ev::PackageSaver::saveEdits(pkg, directRes, err));
        CHECK(directRes.filesWritten >= 2);
        ev::EffectPackage reloaded5;
        CHECK(ev::EffectPackageLoader::loadPackage(tempCopyDir, reloaded5, err));
        CHECK(std::abs(reloaded5.effectSetting.cullDis - 140.0f) < 0.1f);
        CHECK(std::abs(reloaded5.effectSetting.bboxMin.x - (-3.25f)) < 0.01f);

        // Export EFF_EFFECT_EDIT v1 when source baseline exists (RoundtripStep3)
        if (fs::exists(tempCopyDir / "source" / "manifest.json")) {
            // Restore clean objects/*.json first so diff detects edits vs source baseline
            fs::remove_all(tempCopyDir, ec);
            fs::copy(sampleDir, tempCopyDir, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
            ev::EffectPackage cleanPkg;
            CHECK(ev::EffectPackageLoader::loadPackage(tempCopyDir, cleanPkg, err));
            cleanPkg.effectSetting.bboxMin = glm::vec3(-3.25f, -1.5f, -3.25f);
            cleanPkg.effectSetting.bboxMax = glm::vec3(3.25f, 4.5f, 3.25f);
            cleanPkg.effectSetting.cullDis = 140.0f;
            for (auto& n : cleanPkg.nodes) {
                if (n.hasParticleSystem) {
                    n.particleSystem.trail.enabled = true;
                    n.particleSystem.trail.widthOverTrail.scalar = 0.45f;
                    break;
                }
            }
            const fs::path effEditsPath = tempCopyDir / "step5a_edits.json";
            ev::SaveResult effRes;
            CHECK(ev::PackageSaver::exportEffEdits(cleanPkg, effEditsPath, effRes, err));
            CHECK(effRes.filesWritten >= 2);
            std::ifstream f(effEditsPath);
            nlohmann::json ej = nlohmann::json::parse(f);
            bool saw114 = false;
            bool sawTrail = false;
            for (const auto& ed : ej["objects"]) {
                if (ed.value("identity", "") == cleanPkg.effectSetting.identity) {
                    saw114 = (ed["data"]["cullDis"].get<float>() > 139.0f);
                }
                if (ed["data"].contains("TrailModule") && ed["data"]["TrailModule"]["enabled"].get<bool>()) {
                    sawTrail = true;
                }
            }
            CHECK(saw114);
            CHECK(sawTrail);
        }

        fs::remove_all(tempCopyDir, ec);
    }
}

void testStep5BUndoCurveGradientAndDiff(const fs::path& sampleDir, const fs::path& tempCopyDir) {
    if (!fs::exists(sampleDir / "effect.json")) return;
    std::error_code ec;
    fs::remove_all(tempCopyDir, ec);
    fs::copy(sampleDir, tempCopyDir, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    CHECK(!ec);

    ev::EffectPackage pkg;
    std::string err;
    CHECK(ev::EffectPackageLoader::loadPackage(tempCopyDir, pkg, err));

    ev::EditHistory history;
    history.reset(pkg);
    CHECK(!history.canUndo());
    CHECK(!history.canRedo());

    // Capture baseline reference values
    const glm::vec3 origPos0 = pkg.nodes[0].localPosition;
    const float origIntensity = pkg.materials[0].floatProps.at("_TintColorIntensity");

    // Step 1: Commit Transform + Curve edit
    pkg.nodes[0].localPosition.x += 1.5f;
    pkg.recomputeWorldMatrices();
    std::size_t psNodeIdx = 0;
    for (std::size_t i = 0; i < pkg.nodes.size(); ++i) {
        if (pkg.nodes[i].hasParticleSystem) { psNodeIdx = i; break; }
    }
    auto& ps = pkg.nodes[psNodeIdx].particleSystem;
    ps.sizeOverLifetime.enabled = true;
    ps.sizeOverLifetime.x.minMaxState = 1;
    ps.sizeOverLifetime.x.scalar = 1.8f;
    ps.sizeOverLifetime.x.maxCurve.keys = {
        {0.0f, 0.2f, 0.0f, 0.0f},
        {0.5f, 1.4f, 0.0f, 0.0f},
        {1.0f, 0.1f, 0.0f, 0.0f}
    };
    ps.colorOverLifetimeEnabled = true;
    ps.colorOverLifetime.minMaxState = 1;
    ps.colorOverLifetime.maxGradient.colorKeys = {
        {0.0f, {1.0f, 0.2f, 0.1f}},
        {0.5f, {0.2f, 1.0f, 0.4f}},
        {1.0f, {0.1f, 0.4f, 1.0f}}
    };
    ps.colorOverLifetime.maxGradient.alphaKeys = {
        {0.0f, 0.1f},
        {0.5f, 1.0f},
        {1.0f, 0.0f}
    };
    CHECK(history.commitIfChanged(pkg, "Edit Transform & Curves"));
    CHECK(history.canUndo());
    CHECK(!history.canRedo());

    // Step 2: Commit Material edit
    pkg.materials[0].floatProps["_TintColorIntensity"] = 9.25f;
    pkg.materials[0].liveKeywords.push_back("_TEST_KW_UNDO");
    CHECK(history.commitIfChanged(pkg, "Edit Material"));
    CHECK(history.entryCount() == 3);

    // Check Diffs vs Baseline
    const auto diffs = ev::EditHistory::diff(*history.baselineState(), ev::EditHistory::capture(pkg), pkg);
    CHECK(diffs.size() >= 3);

    // Undo Step 2 -> Material restored + flags set cleanly
    std::string lbl;
    CHECK(history.undo(pkg, &lbl));
    CHECK(lbl == "Edit Material");
    CHECK(std::abs(pkg.materials[0].floatProps.at("_TintColorIntensity") - origIntensity) < 1e-4f);
    CHECK(pkg.materials[0].variantDirty);
    CHECK(pkg.materials[0].uboDirty);
    CHECK(std::abs(pkg.nodes[0].localPosition.x - (origPos0.x + 1.5f)) < 1e-4f);
    CHECK(history.canRedo());

    // Undo Step 1 -> Baseline completely restored
    CHECK(history.undo(pkg, &lbl));
    CHECK(std::abs(pkg.nodes[0].localPosition.x - origPos0.x) < 1e-4f);
    CHECK(!history.canUndo());

    // Redo Step 1 -> Curves & Gradients back, persist via PackageSaver::saveEdits & reload!
    CHECK(history.redo(pkg));
    ev::SaveResult sr;
    CHECK(ev::PackageSaver::saveEdits(pkg, sr, err));
    CHECK(sr.filesWritten >= 2);

    ev::EffectPackage reloaded;
    CHECK(ev::EffectPackageLoader::loadPackage(tempCopyDir, reloaded, err));
    const auto& rps = reloaded.nodes[psNodeIdx].particleSystem;
    CHECK(rps.sizeOverLifetime.enabled);
    CHECK(rps.sizeOverLifetime.x.minMaxState == 1);
    CHECK(std::abs(rps.sizeOverLifetime.x.scalar - 1.8f) < 1e-3f);
    CHECK(rps.sizeOverLifetime.x.maxCurve.keys.size() == 3);
    CHECK(std::abs(rps.sizeOverLifetime.x.maxCurve.keys[1].value - 1.4f) < 1e-3f);
    CHECK(rps.colorOverLifetimeEnabled);
    CHECK(rps.colorOverLifetime.minMaxState == 1);
    CHECK(rps.colorOverLifetime.maxGradient.colorKeys.size() == 3);
    CHECK(rps.colorOverLifetime.maxGradient.alphaKeys.size() == 3);
    CHECK(std::abs(rps.colorOverLifetime.maxGradient.colorKeys[1].color.g - 1.0f) < 1e-3f);
    CHECK(std::abs(rps.colorOverLifetime.maxGradient.alphaKeys[1].alpha - 1.0f) < 1e-3f);

    fs::remove_all(tempCopyDir, ec);
}

void testSkillDataAndAnimationConfigTimeline(const fs::path& tempDir) {
    std::error_code ec;
    fs::create_directories(tempDir, ec);

    // 1. Endfield 30fps SkillData JSON dialect (matching TimelineActionData / EffectActionCfg schema)
    const fs::path skillPath = tempDir / "chr_0030_attack5.skill.json";
    {
        const nlohmann::json j = {
            {"skillId", "chr_0030_zhuangfy_attack5"},
            {"fps", 30},
            {"timelineActions", {
                {
                    {"type", "PlayAnimation"},
                    {"_startFrame", 0},
                    {"_endFrame", 165},
                    {"animName", "Attack05"},
                    {"duration", 5.5f},
                    {"speed", 1.0f},
                    {"blendInTime", 0.1f},
                    {"blendOutTime", 0.3f}
                },
                {
                    {"type", "EffectAction"},
                    {"_startFrame", 6},
                    {"_endFrame", 45},
                    {"provenance", "[4616,5305)"},
                    {"effectActionCfg", {
                        {"effectName", "P_fxbat_zhuangfy_attack_05"},
                        {"mountPoint", 63},
                        {"moveType", 1},
                        {"rotType", 1},
                        {"directionRef", 1},
                        {"positionOffset", {0.0f, 0.25f, 0.5f}},
                        {"rotationOffset", {0.0f, 90.0f, 0.0f}},
                        {"scale", {1.0f, 1.0f, 1.0f}},
                        {"releaseByAction", true},
                        {"isMainCharacterActive", true}
                    }}
                },
                {
                    {"type", "EffectAction"},
                    {"_startFrame", 18},
                    {"_endFrame", 84},
                    {"provenance", "[5994,6683)"},
                    {"effectActionCfg", {
                        {"effectName", "P_fxbat_zhuangfy_attack_05_start"},
                        {"mountPoint", 52},
                        {"moveType", 1},
                        {"rotType", 0},
                        {"directionRef", -1},
                        {"releaseByAction", false}
                    }}
                }
            }}
        };
        std::ofstream out(skillPath);
        out << j.dump(2);
    }

    ev::SkillTimelineDocument doc;
    std::string err;
    CHECK(ev::SkillTimelineLoader::loadFromFile(skillPath, doc, err));
    CHECK(doc.readOnly);
    CHECK(doc.sourceFormat == "skill-data");
    CHECK(doc.entries.size() == 1);
    const auto& e0 = doc.entries[0];
    CHECK(e0.animName == "Attack05");
    CHECK(e0.effectActions.size() == 2);
    CHECK(e0.effectActions[0].mountPointName == "WepR");
    CHECK(e0.effectActions[1].mountPointName == "VBHit");
    CHECK(std::abs(e0.effectActions[0].startSec() - 0.2f) < 1e-4f);  // 6 / 30 = 0.20s
    CHECK(std::abs(e0.effectActions[0].endSec() - 1.5f) < 1e-4f);    // 45 / 30 = 1.50s
    CHECK(!e0.effectActions[0].isActiveAt(0.10f));
    CHECK(e0.effectActions[0].isActiveAt(0.50f));
    CHECK(!e0.effectActions[0].isActiveAt(1.60f)); // releaseByAction=true cuts off after endSec
    CHECK(e0.effectActions[1].isActiveAt(3.00f));  // releaseByAction=false persists past 2.8s

    ev::CharacterModel synthChar;
    synthChar.bones = {
        {"Root", "Root", -1, {0,0,0}, {1,0,0,0}, {1,1,1}},
        {"Root/Spine2", "Spine2", 0, {0,1,0}, {1,0,0,0}, {1,1,1}},
        {"Root/Spine2/Bip001 Prop1", "Bip001 Prop1", 1, {0.3f,0.2f,0}, {1,0,0,0}, {1,1,1}}
    };
    ev::CharAnimClip attackClip;
    attackClip.name = "A_chr_Attack05";
    attackClip.duration = 5.5f;
    synthChar.animations.push_back({});
    synthChar.animations.push_back(attackClip);

    float dur = 0.0f;
    CHECK(ev::SkillTimelineLoader::applyEventToPreview(doc, 0, 0, synthChar, dur));
    CHECK(synthChar.activeAnimIndex == 1);
    CHECK(synthChar.mountBoneIndex == 2); // Resolved WepR -> Bip001 Prop1
    CHECK(std::abs(synthChar.triggerOffsetSec - 0.2f) < 1e-4f);
    CHECK(std::abs(synthChar.triggerEndSec - 1.5f) < 1e-4f);
    CHECK(std::abs(synthChar.mountLocalOffset.z - 0.5f) < 1e-4f);
    CHECK(synthChar.mountFollowRotation);

    CHECK(ev::SkillTimelineLoader::applyEventToPreview(doc, 0, 1, synthChar, dur));
    CHECK(synthChar.mountBoneIndex == 1); // Resolved VBHit -> Spine2
    CHECK(!synthChar.mountFollowRotation);
    CHECK(synthChar.triggerEndSec < 0.0f); // releaseByAction=false -> unbounded

    // 2. AnimationConfig JSON dialect + EFF Trigger Preset export/round-trip
    const fs::path animCfgPath = tempDir / "AnimationConfig_sample.json";
    {
        const nlohmann::json ac = {
            {"format", "animation-config"},
            {"fps", 30},
            {"clips", {
                {"RelaxReact01", {
                    {"duration", 2.0f},
                    {"effects", {
                        {{"effectName", "p_fxbat_liino_relax_react_01"}, {"startFrame", 9}, {"endFrame", 54}, {"mountPoint", "VBHit"}}
                    }}
                }}
            }}
        };
        std::ofstream out(animCfgPath);
        out << ac.dump(2);
    }
    ev::SkillTimelineDocument acDoc;
    CHECK(ev::SkillTimelineLoader::loadFromFile(animCfgPath, acDoc, err));
    CHECK(acDoc.sourceFormat == "animation-config");
    CHECK(acDoc.entries.size() == 1);
    CHECK(acDoc.entries[0].effectActions.size() == 1);
    CHECK(std::abs(acDoc.entries[0].effectActions[0].startSec() - 0.3f) < 1e-4f);

    const fs::path presetOut = tempDir / "sample.eff_triggers.json";
    CHECK(ev::SkillTimelineLoader::saveEffTriggerPreset(doc, presetOut, err));
    ev::SkillTimelineDocument reloadPreset;
    CHECK(ev::SkillTimelineLoader::loadFromFile(presetOut, reloadPreset, err));
    CHECK(!reloadPreset.readOnly);
    CHECK(reloadPreset.entries.size() == 1);
    CHECK(reloadPreset.entries[0].effectActions.size() == 2);

    fs::remove_all(tempDir, ec);
}

void testSpirvVertexTypeReflectionAndOutputCount() {
    auto op = [](std::uint16_t opcode, std::initializer_list<std::uint32_t> operands) -> std::vector<std::uint32_t> {
        std::vector<std::uint32_t> w;
        const std::uint32_t wc = static_cast<std::uint32_t>(1 + operands.size());
        w.push_back((wc << 16) | opcode);
        for (std::uint32_t x : operands) w.push_back(x);
        return w;
    };
    auto append = [](std::vector<std::uint32_t>& dst, const std::vector<std::uint32_t>& src) {
        dst.insert(dst.end(), src.begin(), src.end());
    };

    // Build synthetic SPIR-V module with float, vec3, vec2, uvec4 (loc 8), ivec4 (loc 9), and 5 FS outputs (loc 0..4)
    std::vector<std::uint32_t> spv{0x07230203u, 0x00010300u, 0u, 64u, 0u};
    // Decorate variables with Location=30
    append(spv, op(71, {40u, 30u, 0u})); // var 40 -> loc 0
    append(spv, op(71, {41u, 30u, 1u})); // var 41 -> loc 1
    append(spv, op(71, {42u, 30u, 8u})); // var 42 -> loc 8 (uvec4)
    append(spv, op(71, {43u, 30u, 9u})); // var 43 -> loc 9 (ivec4)
    append(spv, op(71, {50u, 30u, 0u})); // fs out 50 -> loc 0
    append(spv, op(71, {51u, 30u, 4u})); // fs out 51 -> loc 4

    // Scalar & vector types
    append(spv, op(22, {10u, 32u}));         // 10 = float32
    append(spv, op(21, {11u, 32u, 0u}));     // 11 = uint32
    append(spv, op(21, {12u, 32u, 1u}));     // 12 = sint32
    append(spv, op(23, {13u, 10u, 3u}));     // 13 = vec3
    append(spv, op(23, {14u, 10u, 2u}));     // 14 = vec2
    append(spv, op(23, {15u, 11u, 4u}));     // 15 = uvec4
    append(spv, op(23, {16u, 12u, 4u}));     // 16 = ivec4
    append(spv, op(23, {17u, 10u, 4u}));     // 17 = vec4

    // Pointer types (Input=1, Output=3)
    append(spv, op(32, {20u, 1u, 13u}));     // ptr Input vec3
    append(spv, op(32, {21u, 1u, 14u}));     // ptr Input vec2
    append(spv, op(32, {22u, 1u, 15u}));     // ptr Input uvec4
    append(spv, op(32, {23u, 1u, 16u}));     // ptr Input ivec4
    append(spv, op(32, {30u, 3u, 17u}));     // ptr Output vec4

    // Variables
    append(spv, op(59, {20u, 40u, 1u}));
    append(spv, op(59, {21u, 41u, 1u}));
    append(spv, op(59, {22u, 42u, 1u}));
    append(spv, op(59, {23u, 43u, 1u}));
    append(spv, op(59, {30u, 50u, 3u}));
    append(spv, op(59, {30u, 51u, 3u}));

    const auto ins = ev::VkShaderCache::readSpirvVertexInputs(spv);
    CHECK(ins.size() == 4);
    CHECK(ins[0].location == 0 && !ins[0].isUint && !ins[0].isSint && ins[0].components == 3);
    CHECK(ins[1].location == 1 && !ins[1].isUint && !ins[1].isSint && ins[1].components == 2);
    CHECK(ins[2].location == 8 && ins[2].isUint && !ins[2].isSint && ins[2].components == 4);
    CHECK(ins[3].location == 9 && !ins[3].isUint && ins[3].isSint && ins[3].components == 4);

    const auto locs = ev::VkShaderCache::readSpirvInputLocations(spv);
    CHECK(locs == (std::vector<std::uint32_t>{0u, 1u, 8u, 9u}));
    CHECK(ev::VkShaderCache::readSpirvFragmentOutputCount(spv) == 5u);
}

void testEmitterCloneDeleteUndoAndCameraSnap(const fs::path& sampleDir, const fs::path& tempDir) {
    ev::EffectPackage pkg;
    std::string err;
    CHECK(ev::EffectPackageLoader::loadPackage(sampleDir, pkg, err));

    std::int32_t srcEmitterIdx = -1;
    for (std::size_t i = 0; i < pkg.nodes.size(); ++i) {
        if (static_cast<std::int32_t>(i) != pkg.rootNodeIndex &&
            pkg.nodes[i].hasParticleSystem &&
            pkg.nodes[i].hasParticleRenderer &&
            pkg.nodes[i].childIndices.empty()) {
            srcEmitterIdx = static_cast<std::int32_t>(i);
            break;
        }
    }
    if (srcEmitterIdx < 0) {
        for (std::size_t i = 0; i < pkg.nodes.size(); ++i) {
            if (static_cast<std::int32_t>(i) != pkg.rootNodeIndex && pkg.nodes[i].hasParticleSystem) {
                srcEmitterIdx = static_cast<std::int32_t>(i);
                break;
            }
        }
    }
    CHECK(srcEmitterIdx >= 0);
    const std::size_t origCount = pkg.nodes.size();

    ev::EditHistory history;
    history.reset(pkg);
    const ev::PackageEditState baseState = ev::EditHistory::capture(pkg);

    const std::int32_t clonedIdx = pkg.duplicateEmitterNode(srcEmitterIdx);
    CHECK(clonedIdx == static_cast<std::int32_t>(origCount));
    CHECK(pkg.nodes.size() == origCount + 1);
    CHECK(pkg.nodes[static_cast<std::size_t>(clonedIdx)].isCloned);
    CHECK(pkg.nodes[static_cast<std::size_t>(clonedIdx)].templateNodeIdentity ==
          pkg.nodes[static_cast<std::size_t>(srcEmitterIdx)].identity);
    pkg.nodes[static_cast<std::size_t>(clonedIdx)].localPosition += glm::vec3(1.25f, 0.5f, 0.0f);
    pkg.recomputeWorldMatrices();
    CHECK(history.commitIfChanged(pkg, "Clone emitter"));

    CHECK(pkg.markNodeDeleted(srcEmitterIdx, true));
    CHECK(pkg.nodes[static_cast<std::size_t>(srcEmitterIdx)].deletedInEdit);
    CHECK(!pkg.isNodeEffectiveVisible(srcEmitterIdx));
    CHECK(history.commitIfChanged(pkg, "Delete original emitter"));

    const auto diffs = ev::EditHistory::diff(baseState, ev::EditHistory::capture(pkg), pkg);
    bool sawAdded = false, sawDeleted = false;
    for (const auto& d : diffs) {
        if (d.detail.find("新增") != std::string::npos) sawAdded = true;
        if (d.detail.find("删除") != std::string::npos) sawDeleted = true;
    }
    CHECK(sawAdded);
    CHECK(sawDeleted);

    // Export EFF_EFFECT_EDIT JSON containing emitters.added (and emitters.removed if leaf emitter eligible)
    if (fs::exists(sampleDir / "source" / "manifest.json")) {
        std::error_code ec;
        fs::create_directories(tempDir, ec);
        const fs::path editsPath = tempDir / "cloned_deleted_edits.json";
        ev::SaveResult sr;
        std::string saveErr;
        CHECK(ev::PackageSaver::exportEffEdits(pkg, editsPath, sr, saveErr));
        std::ifstream fin(editsPath);
        nlohmann::json ej;
        fin >> ej;
        CHECK(ej.contains("emitters"));
        CHECK(ej["emitters"].contains("added"));
        CHECK(ej["emitters"]["added"].size() >= 4);
        fs::remove_all(tempDir, ec);
    }

    CHECK(history.undo(pkg));
    CHECK(!pkg.nodes[static_cast<std::size_t>(srcEmitterIdx)].deletedInEdit);
    CHECK(history.undo(pkg));
    CHECK(pkg.nodes.size() == origCount);
    CHECK(history.redo(pkg));
    CHECK(pkg.nodes.size() == origCount + 1);

    // Verify Blender camera axis presets (Front looks at -Z / character face at yaw=pi) and orbit direction
    ev::Camera cam;
    cam.snapFront(false);
    CHECK(std::abs(cam.pitchRadians - 0.05f) < 1e-4f);
    CHECK(std::abs(cam.yawRadians - 3.14159265f) < 1e-3f);
    const float yawBeforeOrbit = cam.yawRadians;
    cam.orbit(0.25f, 0.0f);
    CHECK(cam.yawRadians < yawBeforeOrbit); // dragging mouse right turns model right cleanly
    cam.snapFront(true);
    CHECK(std::abs(cam.yawRadians) < 1e-4f);
    cam.snapTop(false);
    CHECK(std::abs(cam.pitchRadians - 1.50f) < 1e-4f);
    cam.snapTop(true);
    CHECK(std::abs(cam.pitchRadians + 1.50f) < 1e-4f);
    cam.snapRight(false);
    CHECK(std::abs(cam.yawRadians - 1.5707963f) < 1e-3f);
    cam.snapRight(true);
    CHECK(std::abs(cam.yawRadians + 1.5707963f) < 1e-3f);

    ev::SkillTimelineDocument sdoc;
    ev::SkillAnimEntry sEntry;
    sEntry.skillId = "char_laevat_attack01";
    sEntry.animName = "attack_01";
    ev::SkillEffectActionEvent seEvt;
    seEvt.effectName = "p_laevat_attack_01";
    sEntry.effectActions.push_back(seEvt);
    sdoc.entries.push_back(sEntry);
    const auto matches = ev::SkillTimelineLoader::findSkillEventsForAnim(sdoc, "attack_01");
    CHECK(matches.size() == 1 && matches[0].first == 0 && matches[0].second == 0);
}

void testMaterialFlagsAndAnimFloats() {
    CHECK(ev::AnimationEvaluator::crc32Ascii("EmissionModule.rateOverTime.scalar") == 2883525743u);
    CHECK((ev::AnimationEvaluator::crc32Ascii("_TintColorAlpha") & 0x0FFFFFFFu) == (2292127880u & 0x0FFFFFFFu));

    // Synthetic clip with string float attributes (m_IsActive, ParticleSystem rate, material.<uint32>)
    const fs::path tmpDir = fs::temp_directory_path() / "eiem_anim_float_test";
    std::error_code ec;
    fs::create_directories(tmpDir, ec);
    const fs::path animPath = tmpDir / "test_floats.anim.json";
    {
        std::ofstream f(animPath);
        f << nlohmann::json({
            {"format", "EFF_EFFECT_ANIM"},
            {"name", "test_floats"},
            {"stopTime", 1.0f},
            {"floats", nlohmann::json::array({
                {{"path", "Sub"}, {"attribute", "m_IsActive"}, {"classId", 1}, {"keys", nlohmann::json::array({{{"t", 0.0f}, {"v", 0.0f}}, {{"t", 0.5f}, {"v", 1.0f}}})}},
                {{"path", "Sub"}, {"attribute", "material.2292127880"}, {"classId", 23}, {"keys", nlohmann::json::array({{{"t", 0.0f}, {"v", 0.25f}}, {{"t", 1.0f}, {"v", 1.0f}}})}},
                {{"path", "Sub"}, {"attribute", "ParticleSystem_2883525743"}, {"classId", 198}, {"keys", nlohmann::json::array({{{"t", 0.0f}, {"v", 42.0f}}})}}
            })}
        }).dump();
    }
    ev::EffectAnimClip clip;
    std::string err;
    CHECK(ev::AnimationEvaluator::loadEffectAnimJson(animPath, "clip0", clip, err));
    CHECK(clip.floats.size() == 3);

    ev::EffectPackage pkg;
    ev::SceneNode root, sub;
    root.name = "Root";
    sub.name = "Sub";
    sub.parentIndex = 0;
    root.childIndices.push_back(1);
    pkg.nodes = {root, sub};
    pkg.rootNodeIndex = 0;
    pkg.animations.push_back(clip);

    ev::EvaluatedPackagePose pose0, pose1;
    ev::AnimationEvaluator::evaluatePackagePose(pkg, 0.1f, glm::mat4(1.0f), pose0);
    ev::AnimationEvaluator::evaluatePackagePose(pkg, 0.8f, glm::mat4(1.0f), pose1);
    CHECK(pose0.nodeActive.size() == 2 && !pose0.nodeActive[1]);
    CHECK(pose1.nodeActive.size() == 2 && pose1.nodeActive[1]);
    CHECK(pose0.emissionRateOverrides[1] == 42.0f);
    CHECK(pose0.matFloatSamples.size() == 1 && pose0.matFloatSamples[0].propertyHash == 2292127880u);
    fs::remove_all(tmpDir, ec);

    // Real Laevat character material parity verification if workspace present
    const fs::path laevatEff = "E:/EIEM_Workspace/assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0016_laevat_postmodel.eff";
    if (fs::exists(laevatEff / "mod.ini")) {
        ev::CharacterModel cm;
        std::string cErr;
        CHECK(ev::CharacterLoader::loadEffPackage(laevatEff, cm, cErr));
        bool checkedCloth01 = false, checkedCloth03 = false, checkedEyewhite = false, checkedHairshadow = false;
        for (const auto& mesh : cm.meshes) {
            for (const auto& sm : mesh.submeshes) {
                if (sm.materialName == "M_actor_laevat_cloth_01") {
                    checkedCloth01 = true;
                    CHECK(sm.cullMode == 0);
                    CHECK(!sm.isTransparent());
                    CHECK(sm.useBumpMap && !sm.normalTexRelPath.empty());
                    CHECK(sm.useMetallicGlossMap && !sm.metallicTexRelPath.empty());
                    CHECK(sm.useEmission && !sm.emissionTexRelPath.empty());
                } else if (sm.materialName == "M_actor_laevat_cloth_03") {
                    checkedCloth03 = true;
                    CHECK(sm.cullMode == 0);
                    CHECK(sm.isTransparent());
                } else if (sm.materialName == "M_eyewhiteshadow_common_01") {
                    checkedEyewhite = true;
                    CHECK(sm.useGrayAsAlpha);
                    CHECK(sm.isTransparent());
                } else if (sm.materialName == "M_hairshadow_common_04") {
                    checkedHairshadow = true;
                    CHECK(sm.useGrayAsAlpha);
                    CHECK(sm.isTransparent());
                }
            }
        }
        CHECK(checkedCloth01);
        CHECK(checkedCloth03);
        CHECK(checkedEyewhite);
        CHECK(checkedHairshadow);
    }
}

void testFidelityAndPristineSaveRoundtrip(const fs::path& sampleDir, const fs::path& scratchCopyDir) {
    // 1. Prewarm burst & rateOverDistance simulation
    {
        ev::EffectPackage spkg;
        spkg.rootNodeIndex = 0;
        ev::SceneNode root;
        root.name = "Root";
        root.hasParticleSystem = false;
        spkg.nodes.push_back(root);

        ev::SceneNode prewarmNode;
        prewarmNode.name = "PrewarmBurst";
        prewarmNode.parentIndex = 0;
        prewarmNode.hasParticleSystem = true;
        prewarmNode.particleSystem.enabled = true;
        prewarmNode.particleSystem.looping = true;
        prewarmNode.particleSystem.prewarm = true;
        prewarmNode.particleSystem.lengthInSec = 1.0f;
        prewarmNode.particleSystem.startLifetime = 0.8f;
        prewarmNode.particleSystem.startLifetimeCurve.scalar = 0.8f;
        prewarmNode.particleSystem.rateOverTime = 0.0f;
        prewarmNode.particleSystem.rateOverTimeCurve.scalar = 0.0f;
        ev::ParticleBurst b;
        b.time = 0.60f;
        b.count.scalar = 6.0f;
        b.cycleCount = 1;
        b.probability = 1.0f;
        prewarmNode.particleSystem.bursts.push_back(b);
        spkg.nodes.push_back(prewarmNode);
        spkg.nodes[0].childIndices.push_back(1);

        ev::SceneNode distNode;
        distNode.name = "RateOverDist";
        distNode.parentIndex = 0;
        distNode.hasParticleSystem = true;
        distNode.particleSystem.enabled = true;
        distNode.particleSystem.lengthInSec = 2.0f;
        distNode.particleSystem.startLifetime = 1.0f;
        distNode.particleSystem.startLifetimeCurve.scalar = 1.0f;
        distNode.particleSystem.rateOverTime = 0.0f;
        distNode.particleSystem.rateOverTimeCurve.scalar = 0.0f;
        distNode.particleSystem.rateOverDistanceCurve.scalar = 5.0f;
        spkg.nodes.push_back(distNode);
        spkg.nodes[0].childIndices.push_back(2);

        ev::SceneNode trailNode;
        trailNode.name = "VfxTrail";
        trailNode.parentIndex = 0;
        trailNode.hasVfxTrailRenderer = true;
        trailNode.vfxTrailRenderer.enabled = true;
        trailNode.vfxTrailRenderer.timeLength = 0.4f;
        trailNode.vfxTrailRenderer.widthScale = 1.0f;
        spkg.nodes.push_back(trailNode);
        spkg.nodes[0].childIndices.push_back(3);

        ev::ParticleSimulator sim;
        sim.simulatePackage(spkg, 0.10f, [&](std::size_t, float tSec) -> ev::ParticleSimulator::NodePoseSample {
            ev::ParticleSimulator::NodePoseSample s;
            s.worldMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(tSec * 20.0f, 0.0f, 0.0f));
            return s;
        });
        const auto* pwOut = sim.findEmitter(1);
        CHECK(pwOut != nullptr && pwOut->particles.size() >= 6);
        const auto* distOut = sim.findEmitter(2);
        CHECK(distOut != nullptr && distOut->particles.size() >= 5);
        const auto* trOut = sim.findEmitter(3);
        CHECK(trOut != nullptr && !trOut->trailRibbons.empty() && trOut->trailRibbons[0].points.size() >= 2);
    }

    // 2. Mount#154..160 resolution & Multi-Solo / createEmptyGroupNode
    {
        ev::CharacterModel cm;
        cm.name = "chr_test";
        ev::SkelBone headBone; headBone.name = "Bip001_Head"; headBone.path = "Root/Bip001_Head";
        ev::SkelBone chainBone; chainBone.name = "L_Bone_Chain_1"; chainBone.path = "Root/beijia_jnt/L_Bone_Chain_1";
        cm.bones = {headBone, chainBone};
        CHECK(!ev::SkillTimelineLoader::mountPointIdToName(154).empty());
        CHECK(!ev::SkillTimelineLoader::mountPointIdToName(160).empty());
        CHECK(ev::SkillTimelineLoader::resolveMountBoneIndex(cm, "Mount#160") == 0);
        CHECK(ev::SkillTimelineLoader::resolveMountBoneIndex(cm, "Mount#154") == 1);

        ev::EffectPackage p;
        p.rootNodeIndex = 0;
        p.nodes.resize(3);
        p.nodes[0].name = "Root"; p.nodes[0].childIndices = {1, 2};
        p.nodes[1].name = "A"; p.nodes[1].parentIndex = 0; p.nodes[1].solo = true;
        p.nodes[2].name = "B"; p.nodes[2].parentIndex = 0; p.nodes[2].solo = true;
        CHECK(p.isNodeEffectiveVisible(1));
        CHECK(p.isNodeEffectiveVisible(2));
        const std::int32_t gIdx = p.createEmptyGroupNode(0, "GrpX");
        CHECK(gIdx == 3);
        CHECK(!p.isNodeEffectiveVisible(3));
    }

    // 3. PackageSaver bursts/shape + Pristine protection across Ctrl+S -> exportEffEdits
    if (fs::exists(sampleDir / "source" / "manifest.json")) {
        std::error_code ec;
        fs::remove_all(scratchCopyDir, ec);
        fs::create_directories(scratchCopyDir.parent_path(), ec);
        fs::copy(sampleDir, scratchCopyDir, fs::copy_options::recursive, ec);
        CHECK(!ec);

        ev::EffectPackage pkg;
        std::string err;
        CHECK(ev::EffectPackageLoader::loadPackage(scratchCopyDir, pkg, err));

        std::size_t psIdx = SIZE_MAX;
        for (std::size_t i = 0; i < pkg.nodes.size(); ++i) {
            if (pkg.nodes[i].hasParticleSystem && !pkg.nodes[i].particleSystem.objectJsonPath.empty()) {
                psIdx = i;
                break;
            }
        }
        CHECK(psIdx != SIZE_MAX);
        auto& ps = pkg.nodes[psIdx].particleSystem;
        ps.prewarm = true;
        ps.shape.enabled = true;
        ps.shape.radius = 3.75f;
        ev::ParticleBurst nb;
        nb.time = 0.12f;
        nb.count.scalar = 15.0f;
        nb.cycleCount = 2;
        ps.bursts.push_back(nb);

        ev::SaveResult sr1;
        CHECK(ev::PackageSaver::saveEdits(pkg, sr1, err));
        CHECK(sr1.filesWritten >= 1);
        CHECK(fs::exists(scratchCopyDir / ".viewer_pristine" / ps.objectJsonPath));

        ev::EffectPackage reloaded;
        CHECK(ev::EffectPackageLoader::loadPackage(scratchCopyDir, reloaded, err));
        const auto& rps = reloaded.nodes[psIdx].particleSystem;
        CHECK(rps.prewarm == true);
        CHECK(std::abs(rps.shape.radius - 3.75f) < 1e-4f);
        CHECK(!rps.bursts.empty() && std::abs(rps.bursts.back().count.scalar - 15.0f) < 1e-4f);

        const fs::path effEditsOut = scratchCopyDir.parent_path() / "post_save_eff_edits.json";
        ev::SaveResult sr2;
        CHECK(ev::PackageSaver::exportEffEdits(pkg, effEditsOut, sr2, err));
        CHECK(sr2.filesWritten >= 1);
        fs::remove_all(scratchCopyDir, ec);
        fs::remove(effEditsOut, ec);
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 4 && std::string(argv[1]) == "--export-emitter-edits") {
            ev::EffectPackage ePkg;
            std::string lErr;
            CHECK(ev::EffectPackageLoader::loadPackage(argv[2], ePkg, lErr));
            std::int32_t targetIdx = -1;
            for (std::size_t ni = 0; ni < ePkg.nodes.size(); ++ni) {
                if (static_cast<std::int32_t>(ni) != ePkg.rootNodeIndex &&
                    ePkg.nodes[ni].hasParticleSystem && ePkg.nodes[ni].hasParticleRenderer &&
                    ePkg.nodes[ni].childIndices.empty()) {
                    targetIdx = static_cast<std::int32_t>(ni);
                    break;
                }
            }
            CHECK(targetIdx >= 0);
            const std::int32_t cIdx = ePkg.duplicateEmitterNode(targetIdx);
            CHECK(cIdx >= 0);
            ePkg.nodes[static_cast<std::size_t>(cIdx)].localPosition += glm::vec3(0.5f, 0.2f, 0.0f);
            ePkg.recomputeWorldMatrices();
            CHECK(ePkg.markNodeDeleted(targetIdx, true));
            ev::SaveResult sr;
            std::string eErr;
            CHECK(ev::PackageSaver::exportEffEdits(ePkg, argv[3], sr, eErr));
            return gFailures == 0 ? 0 : 1;
        }

        std::cout << "[RUN] testCameraReverseZ\n";
        testCameraReverseZ();
        std::cout << "[RUN] testSpirvVertexTypeReflectionAndOutputCount\n";
        testSpirvVertexTypeReflectionAndOutputCount();
        std::cout << "[RUN] testHierarchyVisibilityAndSolo\n";
        testHierarchyVisibilityAndSolo();

        const fs::path tempDir = fs::temp_directory_path() / "eiem_effectviewer_tests";
        std::cout << "[RUN] testParamBlobAndPackingAndContainers\n";
        testParamBlobAndPackingAndContainers(tempDir);
        std::error_code ec;
        fs::remove_all(tempDir, ec);

        fs::path sampleDir = "C:/Users/25487/.gemini/antigravity/brain/20be4f8c-f2f4-4755-ac2c-c1b2ccd2b613/scratch/TestRuntimeOut";
        if (argc > 1) {
            sampleDir = argv[1];
        }
        std::cout << "[RUN] testRealSamplePackage: " << sampleDir.string() << "\n";
        testRealSamplePackage(sampleDir);
        std::cout << "[RUN] testCurvesGradientsAndSaveBack\n";
        testCurvesGradientsAndSaveBack(sampleDir, tempDir / "saved_pkg_copy");
        std::cout << "[RUN] testEffectAnimationEvaluator\n";
        testEffectAnimationEvaluator(sampleDir);
        std::cout << "[RUN] testCharacterSkelMeshAndAnimPipelines\n";
        testCharacterSkelMeshAndAnimPipelines(tempDir / "char_tests");
        std::cout << "[RUN] testStep5AdvancedModulesAndEffectSetting\n";
        testStep5AdvancedModulesAndEffectSetting(sampleDir, tempDir / "step5a_copy");
        std::cout << "[RUN] testStep5BUndoCurveGradientAndDiff\n";
        testStep5BUndoCurveGradientAndDiff(sampleDir, tempDir / "step5b_copy");
        std::cout << "[RUN] testSkillDataAndAnimationConfigTimeline\n";
        testSkillDataAndAnimationConfigTimeline(tempDir / "step5c_skill");
        std::cout << "[RUN] testEmitterCloneDeleteUndoAndCameraSnap\n";
        testEmitterCloneDeleteUndoAndCameraSnap(sampleDir, tempDir / "emitter_crud_test");
        std::cout << "[RUN] testMaterialFlagsAndAnimFloats\n";
        testMaterialFlagsAndAnimFloats();
        std::cout << "[RUN] testFidelityAndPristineSaveRoundtrip\n";
        testFidelityAndPristineSaveRoundtrip(sampleDir, tempDir / "step6_fidelity_test");
        if (argc > 2) {
            std::cout << "[RUN] writeSampleEffEditsArtifact -> " << argv[2] << "\n";
            writeSampleEffEditsArtifact(sampleDir, argv[2]);
        }
    } catch (const std::exception& ex) {
        std::cerr << "[EXCEPTION] " << ex.what() << "\n";
        return 1;
    }

    if (gFailures == 0) {
        std::cout << "[PASS] All EffectViewerTests passed.\n";
        return 0;
    }
    std::cerr << "[FAIL] EffectViewerTests failures: " << gFailures << "\n";
    return 1;
}
