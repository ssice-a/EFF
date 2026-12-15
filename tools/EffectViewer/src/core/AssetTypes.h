#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "core/CharacterTypes.h"
#include "core/ParticleTypes.h"

namespace ev {

// Canonical vertex layout expected by HGRP VFX/Mesh shaders (locations 0..8)
struct VfxVertex {
    glm::vec3 pos{0.0f};
    glm::vec4 color{1.0f};
    glm::vec4 uv01{0.0f};
    glm::vec4 custom1{0.0f};
    glm::vec4 normal{0.0f, 0.0f, 1.0f, 0.0f};
    glm::vec4 tangent{1.0f, 0.0f, 0.0f, 1.0f};
    glm::vec4 custom2{0.0f};
    glm::uvec4 boneIndices{0u};
};

struct SubmeshDesc {
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    std::int32_t topology = 0;
    std::uint32_t baseVertex = 0;
    std::uint32_t firstVertex = 0;
    std::uint32_t vertexCount = 0;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
};

struct MeshAsset {
    std::string identity;
    std::string name;
    std::filesystem::path filePath;
    std::vector<VfxVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<SubmeshDesc> submeshes;
    std::vector<glm::vec4> uv2;
    std::vector<glm::vec4> uv3;
    std::vector<glm::ivec4> skinBoneIndices;
    std::vector<glm::vec4> skinBoneWeights;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
};

struct TextureAsset {
    std::string identity;
    std::string name;
    std::filesystem::path filePath;
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t textureFormat = 0;
    std::string textureFormatName;
    std::int32_t dimension = 2; // 2=Tex2D, 3=Tex3D, 4=Cube, 5=Tex2DArray
    std::int32_t mipCount = 1;
    std::int32_t imageCount = 1;
    std::int32_t colorSpace = 0; // 0=Linear/Gamma, 1=sRGB
    std::int32_t filterMode = 1;
    std::int32_t aniso = 1;
    float mipBias = 0.0f;
    std::int32_t wrapU = 0;
    std::int32_t wrapV = 0;
    std::int32_t wrapW = 0;
    std::vector<std::uint8_t> payload;
};

struct ParamMemberMeta {
    std::string name;
    std::int32_t type = 0;
    std::int32_t rows = 1;
    std::int32_t cols = 1;
    std::int32_t arraySize = 0;
    std::int32_t flags = 0;
    std::int32_t byteOffset = 0;
};

struct ParamConstantBufferMeta {
    std::string name;
    std::int32_t size = 0;
    std::vector<ParamMemberMeta> params;
};

struct ParamBindingMeta {
    std::string name;
    std::int32_t binding = 0;
    std::int32_t descriptorType = 0; // 0=Sampler, 2=SampledImage, 6=UBO, 7=SSBO
    std::uint32_t arrayOrStage = 0;
    std::uint32_t packedInfo = 0;
};

struct ParamDescriptorSetMeta {
    std::string name;
    std::int32_t setId = 0;
    std::int32_t maxBindingIndex = 0;
    std::vector<ParamBindingMeta> bindings;
};

struct ParamBlobData {
    std::int32_t version = 0;
    std::vector<ParamConstantBufferMeta> constantBuffers;
    std::vector<ParamDescriptorSetMeta> descriptorSets;

    [[nodiscard]] const ParamConstantBufferMeta* findCb(const std::string& cbName) const;
    [[nodiscard]] const ParamDescriptorSetMeta* findSet(std::int32_t setId) const;
};

struct ShaderPropertyMeta {
    std::string name;
    std::string description;
    std::vector<std::string> attributes;
    std::int32_t type = 0; // 0=Color, 1=Vector, 2=Float, 3=Range, 4=TexEnv, 5=Int
    std::uint32_t flags = 0;
    std::array<float, 4> defValue{0, 0, 0, 0};
    std::string defTexName;
    std::int32_t defTexDim = 2;
};

struct FloatStateVal {
    float val = 0.0f;
    std::string name;
};

struct ShaderPassStateMeta {
    FloatStateVal srcBlend, destBlend, srcBlendAlpha, destBlendAlpha;
    FloatStateVal blendOp, blendOpAlpha, colMask;
    FloatStateVal zTest, zWrite, culling;
};

struct ShaderVariantRef {
    std::int32_t group = 0;
    std::int32_t blobIndex = -1;
    std::int32_t paramBlobIndex = -1;
    std::vector<std::string> keywords;
};

struct ShaderPassMeta {
    std::int32_t index = 0;
    std::string name;
    ShaderPassStateMeta state;
    std::vector<ParamConstantBufferMeta> commonConstantBuffers;
    std::vector<ShaderVariantRef> vulkanVariants;

    [[nodiscard]] const ParamConstantBufferMeta* findCommonCb(const std::string& cbName) const;
};

struct ShaderSubShaderMeta {
    std::int32_t index = 0;
    std::int32_t lod = 0;
    std::vector<ShaderPassMeta> passes;
};

struct ShaderAsset {
    std::string identity;
    std::string name;
    std::filesystem::path metadataPath;
    std::filesystem::path vkBlobPath;
    std::vector<ShaderPropertyMeta> properties;
    std::vector<std::string> keywordNames;
    std::vector<ShaderSubShaderMeta> subShaders;
};

struct MaterialTexProp {
    std::string name;
    std::string textureIdentity;
    glm::vec2 scale{1.0f};
    glm::vec2 offset{0.0f};
    std::int32_t uvSetIndex = 0;
};

struct MaterialPassVariant {
    std::int32_t subShaderIndex = 0;
    std::int32_t subShaderLod = 0;
    std::int32_t passIndex = 0;
    std::string passName;
    std::int32_t blobIndex = -1;
    std::int32_t paramBlobIndex = -1;
    std::vector<std::string> matchedKeywords;
    std::filesystem::path vertexSpvPath;
    std::filesystem::path fragmentSpvPath;
    std::filesystem::path paramJsonPath;
};

struct MaterialAsset {
    std::string identity;
    std::string name;
    std::string shaderIdentity;
    std::int32_t renderQueue = 3000;
    std::vector<std::string> validKeywords;
    std::vector<std::string> disabledPasses;
    std::vector<MaterialTexProp> texProps;
    std::map<std::string, float> floatProps;
    std::map<std::string, std::int32_t> intProps;
    std::map<std::string, glm::vec4> colorProps;
    std::vector<MaterialPassVariant> matchedVariants;
    std::string objectJsonPath;

    // Live runtime override flags mutated by Inspector UI
    std::vector<std::string> liveKeywords;
    bool variantDirty = false;
    bool uboDirty = true;
};

struct VertexStreamEntry {
    std::int32_t id = 0;
    std::string name;
};

struct ParticleSystemData {
    std::string identity;
    std::string objectJsonPath;
    bool enabled = true;
    float lengthInSec = 5.0f;
    bool looping = true;
    bool prewarm = false;
    float startDelay = 0.0f;
    float simulationSpeed = 1.0f;
    bool moveWithTransform = false; // false=Local space, true=World space simulation
    int scalingMode = 1; // 0=Hierarchy, 1=Local, 2=Shape
    std::uint32_t randomSeed = 0;
    bool autoRandomSeed = true;
    int maxNumParticles = 1000;

    // Legacy quick scalar aliases (kept synced with curves for Inspector drag edits & saving)
    float startLifetime = 1.0f;
    float startSpeed = 0.0f;
    float startSize = 1.0f;
    glm::vec4 startColor{1.0f};
    float rateOverTime = 10.0f;

    // Full Shuriken curves/gradients/modules
    MinMaxCurve startLifetimeCurve;
    MinMaxCurve startSpeedCurve;
    MinMaxCurve startSizeCurve;
    MinMaxCurve startSizeYCurve;
    MinMaxCurve startSizeZCurve;
    bool size3D = false;
    MinMaxCurve startRotationXCurve;
    MinMaxCurve startRotationYCurve;
    MinMaxCurve startRotationZCurve;
    bool rotation3D = false;
    MinMaxGradient startColorGradient;
    MinMaxCurve gravityModifierCurve;

    bool emissionEnabled = true;
    MinMaxCurve rateOverTimeCurve;
    MinMaxCurve rateOverDistanceCurve;
    std::vector<ParticleBurst> bursts;

    ParticleShapeModule shape;
    ParticleSizeOverLifetimeModule sizeOverLifetime;
    ParticleRotationOverLifetimeModule rotationOverLifetime;
    bool colorOverLifetimeEnabled = false;
    MinMaxGradient colorOverLifetime;
    ParticleVelocityModule velocityOverLifetime;
    ParticleVelocityModule forceOverLifetime;
    ParticleClampVelocityModule clampVelocity;
    ParticleNoiseModule noise;
    ParticleUVModule textureSheet;
    ParticleCustomDataModule customData;
    ParticleInheritVelocityModule inheritVelocity;
    ParticleSizeBySpeedModule sizeBySpeed;
    ParticleRotationBySpeedModule rotationBySpeed;
    ParticleColorBySpeedModule colorBySpeed;
    ParticleSubModule subModule;
    ParticleTrailModule trail;
    bool isSubEmitterTarget = false;
};

struct EffectSettingData {
    bool present = false;
    std::string identity;
    std::string objectJsonPath;
    bool enabled = true;
    int bboxMode = 0;
    glm::vec3 bboxMin{-1.0f};
    glm::vec3 bboxMax{1.0f};
    bool isLoop = false;
    float duration = 5.0f;
    bool randomDelay = false;
    float delay = 0.0f;
    float fadeoutTime = 0.0f;
    int timeScaleMode = 0;
    float cullDis = 100.0f;
    bool cullDisable = false;
    bool grounded = false;
    std::vector<std::string> referencedVfxNames;
};

struct EffectAnimationData {
    bool present = false;
    std::string identity;
    std::string objectJsonPath;
    bool enabled = true;
    bool isEnableChangeState = false;
    std::string startClipIdentity;
    std::string loopClipIdentity;
    std::string endClipIdentity;
};

struct ParticleRendererData {
    std::string identity;
    std::string objectJsonPath;
    bool enabled = true;
    std::int32_t renderMode = 0; // 0=Billboard, 1=Stretched, 2=Horizontal, 3=Vertical, 4=Mesh, 5=None
    std::int32_t alignment = 0;
    std::int32_t sortingOrder = 0;
    glm::vec3 pivot{0.0f};
    glm::vec3 flip{0.0f};
    float velocityScale = 0.0f;
    float lengthScale = 2.0f;
    std::string meshIdentity;
    std::vector<std::string> materialIdentities;
    std::vector<VertexStreamEntry> vertexStreams;
};

struct LineRendererData {
    bool enabled = true;
    std::int32_t sortingOrder = 0;
    bool useWorldSpace = false;
    bool loop = false;
    int textureMode = 0;
    float widthMultiplier = 0.05f;
    AnimationCurve widthCurve;
    Gradient colorGradient;
    std::vector<glm::vec3> positions;
    std::vector<std::string> materialIdentities;
};

struct SkinnedMeshRendererData {
    bool enabled = true;
    std::int32_t sortingOrder = 0;
    std::string meshIdentity;
    std::vector<std::string> materialIdentities;
    std::vector<std::string> boneTransformIdentities;
    std::string rootBoneIdentity;
};

struct VfxTrailRendererData {
    bool enabled = true;
    float delay = 0.0f;
    float duration = 9999.0f;
    float timeLength = 0.5f;
    float widthScale = 1.0f;
    int textureMode = 0;
    bool useBladeDirMesh = false;
    int bladeDirAxis = 0;
    float bladeAnchor = 0.0f;
    AnimationCurve widthCurve;
    Gradient colorGradient;
};

struct SceneNode {
    std::string identity;
    std::string name;
    std::string gameObjectJsonPath;
    std::string transformIdentity;
    std::string transformJsonPath;
    std::string parentTransformIdentity;
    std::int32_t parentIndex = -1;
    std::vector<std::int32_t> childIndices;

    bool activeSelf = true;
    bool visible = true; // Outliner eye toggle
    bool solo = false;   // Outliner S isolate toggle
    bool deletedInEdit = false; // Removed in Workbench (recoverable via Undo)
    bool isCloned = false;      // Cloned/added in Workbench

    std::string templateNodeIdentity;
    std::string templateTransformIdentity;
    std::string templatePsIdentity;
    std::string templatePrIdentity;

    glm::vec3 localPosition{0.0f};
    glm::quat localRotation{1.0f, 0.0f, 0.0f, 0.0f}; // w, x, y, z
    glm::vec3 localScale{1.0f};
    glm::mat4 worldMatrix{1.0f};

    bool hasParticleSystem = false;
    ParticleSystemData particleSystem;

    bool hasParticleRenderer = false;
    ParticleRendererData particleRenderer;

    bool hasMeshRenderer = false;
    std::string staticMeshIdentity;
    std::vector<std::string> staticMaterialIdentities;

    bool hasLineRenderer = false;
    LineRendererData lineRenderer;

    bool hasSkinnedMeshRenderer = false;
    SkinnedMeshRendererData skinnedMeshRenderer;

    bool hasVfxTrailRenderer = false;
    VfxTrailRendererData vfxTrailRenderer;

    bool hasVfxBillboard = false;
    int billboardMode = 0;
    glm::vec3 billboardRotationDeg{0.0f};

    bool hasFollowBoneTool = false;
    bool followBoneRotation = true;

    std::vector<std::string> scriptTags;
};

struct EffectPackage {
    std::filesystem::path rootDir;
    std::string prefabPath;
    std::string rootIdentity;
    std::int32_t rootNodeIndex = -1;

    std::vector<SceneNode> nodes;
    std::vector<TextureAsset> textures;
    std::vector<MeshAsset> meshes;
    std::vector<ShaderAsset> shaders;
    std::vector<MaterialAsset> materials;
    std::vector<EffectAnimClip> animations;
    bool applyEffectAnim = true;
    bool applyLogicDelay = false;
    std::int32_t activeEffectAnimIndex = 0;
    EffectSettingData effectSetting;
    EffectAnimationData effectAnimation;
    std::map<std::string, ParamBlobData> paramBlobsByFile;

    std::map<std::string, std::size_t> textureIndexById;
    std::map<std::string, std::size_t> meshIndexById;
    std::map<std::string, std::size_t> shaderIndexById;
    std::map<std::string, std::size_t> materialIndexById;
    std::vector<std::string> warnings;

    [[nodiscard]] bool anySoloActive() const;
    [[nodiscard]] bool isNodeEffectiveVisible(std::int32_t nodeIdx) const;
    [[nodiscard]] bool isNodeRenderableForFrame(std::int32_t nodeIdx, const std::vector<bool>* animActive) const;
    void recomputeWorldMatrices();
    void computeContentBounds(glm::vec3& outMin, glm::vec3& outMax) const;
    std::int32_t duplicateEmitterNode(std::int32_t sourceIdx);
    std::int32_t createEmptyGroupNode(std::int32_t parentIdx = -1, const std::string& desiredName = {});
    bool markNodeDeleted(std::int32_t nodeIdx, bool deleted = true);
};

} // namespace ev
