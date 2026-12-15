#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace ev {

// -------- Effect Prefab Animation (.anim.json / EFF_EFFECT_ANIM) --------

struct AnimKeyScalar {
    float t = 0.0f;
    float v = 0.0f;
    float inS = 0.0f;
    float outS = 0.0f;
    bool stepped = false;
};

struct AnimKeyVec3 {
    float t = 0.0f;
    glm::vec3 v{0.0f};
    glm::vec3 inS{0.0f};
    glm::vec3 outS{0.0f};
    glm::bvec3 stepped{false};
};

struct AnimKeyQuat {
    float t = 0.0f;
    glm::vec4 v{0.0f, 0.0f, 0.0f, 1.0f}; // serialized x,y,z,w
    glm::vec4 inS{0.0f};
    glm::vec4 outS{0.0f};
    glm::bvec4 stepped{false};
};

struct AnimFloatTrack {
    std::string path;
    std::string attributeName;
    std::uint32_t attribute = 0;
    std::int32_t classId = 0;
    std::vector<AnimKeyScalar> keys;
};

struct AnimVec3Track {
    std::string path;
    std::vector<AnimKeyVec3> keys;
};

struct AnimQuatTrack {
    std::string path;
    std::vector<AnimKeyQuat> keys;
};

struct EffectAnimClip {
    std::string identity;
    std::string name;
    std::filesystem::path filePath;
    float sampleRate = 60.0f;
    float stopTime = 0.0f;
    std::int32_t wrapMode = 0;
    bool loopTime = false;

    std::vector<AnimVec3Track> translations;
    std::vector<AnimQuatTrack> rotations;
    std::vector<AnimVec3Track> scales;
    std::vector<AnimVec3Track> eulers;
    std::vector<AnimFloatTrack> floats;
};

// -------- Read-Only Reference Character & Action Animation (.eff / .effanim / .eanim) --------

struct SkelBone {
    std::string path;
    std::string name;
    std::int32_t parentIndex = -1;
    glm::vec3 localPos{0.0f};
    glm::quat localRot{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 localScale{1.0f};
};

struct SkinnedVertex {
    glm::vec3 pos{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    glm::vec2 uv{0.0f};
    glm::uvec4 boneIndices{0u};
    glm::vec4 boneWeights{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec4 tangent{1.0f, 0.0f, 0.0f, 1.0f};
    glm::vec4 outlineAttr{0.0f}; // xy = EFFMESH uv2 smooth outline tangent-space normal, z = 1 if valid
};

struct CharSubmesh {
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    std::uint32_t baseVertex = 0;
    std::string materialName;
    std::string diffuseTexRelPath;
    std::string normalTexRelPath;
    std::string metallicTexRelPath;
    std::string emissionTexRelPath;
    std::string maskTexRelPath;
    std::string rampTexRelPath;
    std::string outlineMaskTexRelPath;
    std::string shadowLutTexRelPath;
    std::string specRampTexRelPath;
    std::string sdfLightmapTexRelPath;
    glm::vec4 baseColor{1.0f};
    glm::vec4 emissionColor{0.0f, 0.0f, 0.0f, 1.0f};
    std::int32_t cullMode = 2;    // 0=None(Double-sided), 1=Front, 2=Back
    std::int32_t surfaceType = 0; // 0=Opaque, 1=Transparent
    std::int32_t blendMode = 0;   // 0=Alpha, 1=Additive, 2=Multiply
    std::int32_t srcBlend = 1;
    std::int32_t dstBlend = 0;
    bool alphaClip = false;
    float alphaClipThreshold = 0.5f;
    bool useGrayAsAlpha = false;
    bool useBumpMap = false;
    bool useMetallicGlossMap = false;
    bool useEmission = false;
    bool useDiffRampMap = false;
    bool isHairShadow = false;
    bool isVfxShell = false;
    bool enableOutline = false;
    bool outlineAverageNormal = true;
    bool enableOutlineMask = false;
    bool outlineTintEnable = false;
    bool useShadowLutTex = false;
    bool useSpecRampMap = false;
    bool useSDFLightmap = false;
    float bumpScale = 1.0f;
    float metallic = 0.0f;
    float smoothness = 0.35f;
    float alphaMultiplier = 1.0f;
    float specularIntensity = 1.0f;
    float outlineWidth = 0.5f;
    float outlineOffsetZ = 0.0f;
    float outlineColorBrightness = 0.5f;
    float outlineColorSaturation = 1.5f;
    float shadowColorBrightness = 0.55f;
    float shadowColorSaturation = 1.2f;
    float anisotropyIntensity = 0.0f;
    glm::vec4 outlineTintColor{0.0f, 0.0f, 0.0f, 1.0f};

    [[nodiscard]] bool isTransparent() const {
        return surfaceType != 0 || useGrayAsAlpha || isHairShadow || isVfxShell;
    }
};

struct CharMeshPart {
    std::string name;
    std::filesystem::path filePath;
    std::int32_t lodLevel = 0; // -1 if unspecified
    bool visible = true;
    std::vector<SkinnedVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<CharSubmesh> submeshes;
    std::vector<glm::mat4> bindPoses;
    std::vector<std::string> bonePaths;
    std::vector<std::int32_t> boneMapIndices; // resolved index into CharacterModel::bones (-1 if unmapped)
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
};

struct CharTexture {
    std::string id;
    std::string relPath;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    int colorSpace = 1; // 1=sRGB, 0=Linear UNORM
    int wrapMode = 0;   // 0=Repeat, 1=ClampToEdge
    std::vector<std::uint8_t> rgba8;
};

struct CharTransformSample {
    glm::vec3 pos{0.0f};
    glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};
};

struct CharAnimTrack {
    std::string bonePath;
    std::int32_t targetBoneIndex = -1;
    std::vector<float> times; // optional per-track timestamps; uniform 1/sampleRate if empty
    std::vector<CharTransformSample> samples;
};

struct CharAnimClip {
    std::string name;
    std::string sourceKind; // "procedural", "effanim-acl", "effanim-samples", "eanim", "anim-json"
    std::filesystem::path sourcePath;
    float duration = 1.0f;
    float sampleRate = 60.0f;
    bool loop = true;
    std::vector<CharAnimTrack> tracks;
};

struct CharacterModel {
    std::filesystem::path rootDir;
    std::string name;
    std::vector<SkelBone> bones;
    std::unordered_map<std::string, std::int32_t> boneIndexByPath;
    std::vector<CharMeshPart> meshes;
    std::vector<CharTexture> textures;
    std::unordered_map<std::string, std::size_t> textureIndexByRelPath;
    std::vector<CharAnimClip> animations;
    std::vector<std::string> warnings;

    // Runtime viewer / mount controls (read-only preview state, never mutates .efffx)
    bool visible = true;
    bool playingAnim = true;
    bool inPlace = true;
    bool showSkeleton = false;
    std::int32_t activeAnimIndex = 0;
    std::int32_t lodFilter = 0;    // 0=LOD0 only, -1=All
    std::int32_t shadingMode = 0;  // 0=Textured PBR+Toon, 1=Clay Studio, 2=Depth Occluder Only, 3=Unlit Base Color
    float animSpeed = 1.0f;
    float triggerOffsetSec = 0.0f; // VFX start offset relative to character action t=0
    float triggerEndSec = -1.0f;   // Optional releaseByAction cutoff in seconds (< triggerOffsetSec = unbounded)

    glm::vec3 modelPosition{0.0f};
    glm::quat modelRotation{1.0f, 0.0f, 0.0f, 0.0f};

    std::int32_t mountBoneIndex = -1; // -1 = unmounted
    bool mountFollowRotation = true;
    glm::vec3 mountLocalOffset{0.0f};
    glm::quat mountLocalRotation{1.0f, 0.0f, 0.0f, 0.0f};

    void clear() {
        rootDir.clear();
        name.clear();
        bones.clear();
        boneIndexByPath.clear();
        meshes.clear();
        textures.clear();
        textureIndexByRelPath.clear();
        animations.clear();
        warnings.clear();
        activeAnimIndex = 0;
        mountBoneIndex = -1;
    }

    [[nodiscard]] bool valid() const {
        return !bones.empty() || !meshes.empty();
    }
};

} // namespace ev
