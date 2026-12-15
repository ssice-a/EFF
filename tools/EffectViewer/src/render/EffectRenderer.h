#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <vulkan/vulkan.h>

#include "core/AnimationEvaluator.h"
#include "core/AssetTypes.h"
#include "core/CharacterLoader.h"
#include "core/CharacterTypes.h"
#include "core/ParticleSimulator.h"
#include "core/VkShaderCache.h"
#include "render/Camera.h"
#include "render/ViewportTarget.h"
#include "rhi/GpuResources.h"

namespace ev {

class VulkanDevice;

struct RenderStats {
    std::uint32_t visibleNodes = 0;
    std::uint32_t aliveParticles = 0;
    std::uint32_t drawCalls = 0;
    std::uint32_t activePipelines = 0;
    std::uint32_t frameTextures = 0;
    float ppChromaticAberration = 0.0f;
    float ppRadialBlur = 0.0f;
    float ppBwFlash = 0.0f;
    float ppSceneDark = 0.0f;
    std::string lastError;
};

struct WeaponAttachmentInput {
    const CharacterModel* model = nullptr;
    std::int32_t attachBoneIndex = -1;
    glm::vec3 localPos{0.0f};
    glm::vec3 localEulerDeg{0.0f};
    float scale = 1.0f;
    bool enabled = true;
};

struct OverlayEffectLayerInput {
    EffectPackage* pkg = nullptr;
    float triggerOffsetSec = 0.0f;
    float triggerEndSec = -1.0f;
    std::int32_t mountBoneIndex = -1;
    bool mountFollowRotation = true;
    glm::vec3 mountLocalOffset{0.0f};
    glm::quat mountLocalRotation{1.0f, 0.0f, 0.0f, 0.0f};
};

class EffectRenderer {
public:
    static constexpr std::size_t kMaxFramesInFlight = 2;

    explicit EffectRenderer(const VulkanDevice& device);
    ~EffectRenderer();

    EffectRenderer(const EffectRenderer&) = delete;
    EffectRenderer& operator=(const EffectRenderer&) = delete;

    void initialize(VkRenderPass shadowRenderPass, VkRenderPass depthPreRenderPass, VkRenderPass gbufferRenderPass, VkRenderPass sceneRenderPass);
    void shutdown();

    void loadPackageResources(EffectPackage& pkg);
    void syncOverlayPackageResources(const std::vector<EffectPackage*>& overlayPkgs);
    void loadCharacterResources(const CharacterModel& charModel);
    void clearCharacterResources();
    void loadWeaponResources(const CharacterModel& weaponModel);
    void clearWeaponResources();
    void rebuildMaterialVariant(EffectPackage& pkg, std::size_t materialIndex);
    void renderScene(
        VkCommandBuffer cmd,
        std::uint32_t frameSlot,
        ViewportTarget& target,
        EffectPackage* pkg,
        const Camera& camera,
        float timelineSeconds,
        bool showGrid,
        bool wireframe,
        const CharacterModel* charModel = nullptr,
        bool showBoundsGizmo = false,
        bool showShapeGizmo = false,
        std::int32_t selectedNodeIndex = -1,
        EffectPackage* compareBaselinePkg = nullptr,
        float compareSplitFrac = 1.0f,
        int bgPreset = 0,
        bool showAxes = true,
        bool outlineEnabled = true,
        bool taaJitterEnabled = false,
        std::uint32_t taaPhase = 0,
        const WorldEnvironmentConfig* worldEnv = nullptr,
        const WeaponAttachmentInput* weaponAttach = nullptr,
        const std::vector<OverlayEffectLayerInput>* overlayLayers = nullptr
    );

    void fillTaaUbo(TaaUBO& out, bool taaEnabled, bool resetHistory) const;
    void resetTemporalState();

    [[nodiscard]] const RenderStats& stats() const { return stats_; }
    [[nodiscard]] const CharacterPoseResult& lastCharacterPose() const { return lastCharPose_; }
    [[nodiscard]] const EvaluatedPackagePose& lastPackagePose() const { return primaryBundle_.lastPkgPose; }
    [[nodiscard]] bool getPrimaryTextureBinding(std::size_t texIdx, VkSampler& outSampler, VkImageView& outView) const;

private:
    struct GpuMesh {
        GpuBuffer vertexBuffer;
        GpuBuffer indexBuffer;
        std::vector<SubmeshDesc> submeshes;
        std::uint32_t totalIndices = 0;
    };

    struct CharGpuMesh {
        GpuBuffer vertexBuffer;
        GpuBuffer indexBuffer;
        std::vector<CharSubmesh> submeshes;
        std::int32_t lodLevel = 0;
        std::uint32_t totalIndices = 0;
    };

    struct MaterialGpuState {
        std::vector<std::uint32_t> vertexSpv;
        std::vector<std::uint32_t> fragmentSpv;
        std::vector<SpirvVertexInput> vsInputs;
        std::uint32_t fsOutputCount = 2;
        int subShaderIndex = -1;
        int passIndex = -1;
        bool isDepthPrePass = false;
        bool isGBufferPass = false;
        bool isDepthOnlyPass = false;
        bool usesSceneColorTex = false;
        ParamBlobData params;
        std::array<VkDescriptorSetLayout, 4> setLayouts{VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE};
        VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
        std::unordered_map<std::uint64_t, VkPipeline> pipelines;
        std::unique_ptr<MaterialGpuState> depthPartner;
        std::unique_ptr<MaterialGpuState> nextPass;
        bool valid = false;

        // Cached packed UnityPerMaterial + $Globals bytes + active keywords
        std::vector<std::uint8_t> packedUbo;
        std::vector<std::uint8_t> packedGlobalsUbo;
        std::vector<std::string> packedKeywords;
        void destroy(VkDevice dev);
    };

    struct PreparedDraw {
        std::int32_t renderQueue = 3000;
        float viewDist = 0.0f;
        bool usesSceneColor = false;
        VkPipeline pipeline = VK_NULL_HANDLE;
        VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
        std::array<VkDescriptorSet, 4> descriptorSets{};
        VkBuffer vbo = VK_NULL_HANDLE;
        VkDeviceSize vboOffset = 0;
        VkBuffer ibo = VK_NULL_HANDLE;
        VkDeviceSize iboOffset = 0;
        std::uint32_t indexCount = 0;
        std::uint32_t firstIndex = 0;
        std::int32_t vertexOffset = 0;
    };

    struct PreparedPackageScene {
        const EffectPackage* pkg = nullptr;
        glm::mat4 mountRoot{1.0f};
        std::vector<PreparedDraw> depthPreDraws;
        std::vector<PreparedDraw> gbufferDraws;
        std::vector<PreparedDraw> sceneDraws;
    };

    struct SkinnedModelGpu {
        std::vector<CharGpuMesh> meshes;
        std::vector<UploadedTexture> textures;
        std::unordered_map<std::string, std::size_t> texByRelPath;
        std::vector<std::array<glm::mat4, 256>> prevMeshBones;
        const CharacterModel* prevModel = nullptr;
        bool hasPrevPose = false;
    };

    struct PackageGpuBundle {
        std::vector<UploadedTexture> textures;
        std::unordered_map<std::string, std::size_t> texIndexById;
        std::vector<GpuMesh> meshes;
        std::unordered_map<std::string, std::size_t> meshIndexById;
        std::vector<MaterialGpuState> materialStates;
        ParticleSimulator simulator;
        EvaluatedPackagePose lastPkgPose;
        std::unordered_map<std::uint64_t, glm::mat4> prevVfxDrawWorlds;
        const EffectPackage* prevVfxPkg = nullptr;
        void destroy(VkDevice dev);
    };

    void uploadSkinnedModelGpu(const CharacterModel& model, SkinnedModelGpu& dst);
    void clearSkinnedModelGpu(SkinnedModelGpu& dst);
    void buildSkinnedBoneSsbos(
        std::uint32_t frameSlot,
        const CharacterModel& model,
        const CharacterPoseResult& pose,
        const glm::mat4& rootMat,
        SkinnedModelGpu& gpu,
        std::vector<VkDescriptorBufferInfo>& outSsbos
    );
    void uploadPackageBundle(EffectPackage& pkg, PackageGpuBundle& dst);

    void finalizeMaterialGpuState(const MaterialAsset& mat, MaterialGpuState& state, std::string& err, bool forDepthPrePass = false, const std::string& passNameOverride = "");
    void tryBuildDepthPartner(const EffectPackage& pkg, const MaterialAsset& mat, MaterialGpuState& state);
    void rebuildMaterialVariantInto(EffectPackage& pkg, std::size_t materialIndex, MaterialGpuState& state);
    void preparePackageMaterialStates(EffectPackage* pkg, std::vector<MaterialGpuState>& states);

    void preparePackageScene(
        std::uint32_t frameSlot,
        const ViewportTarget& target,
        EffectPackage* pkg,
        PackageGpuBundle& bundle,
        std::vector<MaterialGpuState>& matStates,
        const Camera& camera,
        float timelineSeconds,
        bool wireframe,
        const CharacterModel* charModel,
        bool forceRepackUbo,
        const OverlayEffectLayerInput* layerOverride,
        bool appendToScene,
        PreparedPackageScene& outScene,
        ParticleSimulator* simOverride = nullptr,
        EvaluatedPackagePose* poseOverride = nullptr,
        bool countStats = true
    );
    void drawPreparedDraws(VkCommandBuffer cmd, const std::vector<PreparedDraw>& draws);

    void createDefaults();
    void createCharacterPipelines(VkRenderPass shadowPass, VkRenderPass gbufferPass, VkRenderPass scenePass);
    void drawDebugLineSegments(
        VkCommandBuffer cmd,
        std::uint32_t frameSlot,
        const Camera& camera,
        VkExtent2D extent,
        const std::vector<SkinnedVertex>& verts,
        const glm::vec4& color,
        bool depthTested = false
    );
    void drawWorldAxes(VkCommandBuffer cmd, std::uint32_t frameSlot, const Camera& camera, VkExtent2D extent);
    void drawGroundDepth(VkCommandBuffer cmd, std::uint32_t frameSlot, const glm::mat4& viewProj, const glm::vec3& camPos);
    void drawDebugGizmos(
        VkCommandBuffer cmd,
        std::uint32_t frameSlot,
        const Camera& camera,
        VkExtent2D extent,
        const EffectPackage& pkg,
        const glm::mat4& mountRootMat,
        std::int32_t selectedNodeIndex,
        bool showBoundsGizmo,
        bool showShapeGizmo
    );
    void drawCharacterGeometry(
        VkCommandBuffer cmd,
        std::uint32_t frameSlot,
        const glm::mat4& viewProj,
        const glm::mat4& unjViewProj,
        const glm::mat4& prevUnjViewProj,
        const glm::mat4& shadowViewProj,
        const glm::vec3& camPos,
        const glm::vec3& prevCamPos,
        VkExtent2D extent,
        float halfFovYRad,
        const CharacterModel& charModel,
        const SkinnedModelGpu& modelGpu,
        const CharacterPoseResult& pose,
        const std::vector<VkDescriptorBufferInfo>& meshBoneSsbos,
        const glm::vec3& headForward,
        const glm::vec3& headRight,
        bool drawTransparentPass,
        bool wireframe,
        VkPipeline forcedOverride = VK_NULL_HANDLE,
        bool drawOpaqueForwardPass = false,
        bool drawOutlinePass = false,
        VkImageView shadowView = VK_NULL_HANDLE
    );
    void drawCharacterSkeletonLines(
        VkCommandBuffer cmd,
        std::uint32_t frameSlot,
        const Camera& camera,
        VkExtent2D extent,
        const CharacterModel& charModel,
        const CharacterPoseResult& pose
    );
    bool buildMaterialGpuState(const EffectPackage& pkg, MaterialAsset& mat, MaterialGpuState& out, std::string& err);
    VkPipeline getOrCreateMaterialPipeline(MaterialGpuState& state, const ShaderAsset* shader, const MaterialAsset& mat, bool wireframe, bool negativeWinding = false);
    VkDescriptorSet allocateSet(std::uint32_t frameSlot, VkDescriptorSetLayout layout);

    void fillSet0Globals(const Camera& camera, VkExtent2D extent, float tSec,
        std::vector<std::uint8_t>& outTransformVars, std::vector<std::uint8_t>& outPerPass, std::vector<std::uint8_t>& outShaderGlobals) const;
    void updateEnvironmentCubemap(const WorldEnvironmentConfig& env, ViewportTarget* target);

    const VulkanDevice& device_;
    VkRenderPass shadowRenderPass_ = VK_NULL_HANDLE;
    VkRenderPass depthPreRenderPass_ = VK_NULL_HANDLE;
    VkRenderPass gbufferRenderPass_ = VK_NULL_HANDLE;
    VkRenderPass sceneRenderPass_ = VK_NULL_HANDLE;
    VkShaderCache shaderCache_;

    LinearDynamicArena arena_;
    std::array<VkDescriptorPool, kMaxFramesInFlight> frameDescPools_{};

    // Built-in studio resources & dummies
    GpuMesh quadMesh_;
    GpuBuffer groundQuadVbo_;
    GpuBuffer groundQuadIbo_;
    GpuBuffer zeroDummyBuffer_;
    UploadedTexture dummyWhite2D_;
    UploadedTexture dummyBlack2D_;
    UploadedTexture dummyFlatNormal2D_;
    UploadedTexture dummyCube_;
    UploadedTexture envCubemap_;
    WorldEnvironmentConfig activeEnv_{};
    WorldEnvironmentConfig cachedEnvCubemapCfg_{};
    bool hasCachedEnvCube_ = false;
    UploadedTexture dummy3D_;
    UploadedTexture dummy2DArray_;
    std::unordered_map<std::string, VkSampler> globalSamplers_;

    // Character HGRP Shadow / G-Buffer / Transparent / Skeleton overlay pipelines
    VkDescriptorSetLayout charSetLayout_ = VK_NULL_HANDLE;
    VkPipelineLayout charPipeLayout_ = VK_NULL_HANDLE;
    VkPipeline charShadowPipeline_ = VK_NULL_HANDLE;
    VkPipeline charLitCullNonePipeline_ = VK_NULL_HANDLE;
    VkPipeline charLitCullFrontPipeline_ = VK_NULL_HANDLE;
    VkPipeline charLitCullBackPipeline_ = VK_NULL_HANDLE;
    VkPipeline charWirePipeline_ = VK_NULL_HANDLE;
    VkPipeline charDepthOnlyPipeline_ = VK_NULL_HANDLE;
    VkPipeline charLinePipeline_ = VK_NULL_HANDLE;
    VkPipeline charAxisPipeline_ = VK_NULL_HANDLE;
    VkPipeline charFwdCullNonePipeline_ = VK_NULL_HANDLE;
    VkPipeline charFwdCullFrontPipeline_ = VK_NULL_HANDLE;
    VkPipeline charFwdCullBackPipeline_ = VK_NULL_HANDLE;
    VkPipeline charOutlineDepthWritePipeline_ = VK_NULL_HANDLE;
    VkPipeline charOutlineNoDepthWritePipeline_ = VK_NULL_HANDLE;
    VkPipeline charTransAlphaCullNonePipeline_ = VK_NULL_HANDLE;
    VkPipeline charTransAlphaCullBackPipeline_ = VK_NULL_HANDLE;
    VkPipeline charTransAddCullNonePipeline_ = VK_NULL_HANDLE;

    // Temporal / previous-frame tracking for real TAA velocity & camera reprojection
    glm::mat4 currUnjViewProj_{1.0f};
    glm::mat4 currInvUnjViewProj_{1.0f};
    glm::mat4 prevUnjViewProj_{1.0f};
    glm::mat4 currJitProj_{1.0f};
    glm::mat4 currJitViewProj_{1.0f};
    glm::vec3 currCamPos_{0.0f};
    glm::vec3 prevCamPos_{0.0f};
    bool hasPrevFrameCamera_ = false;
    bool activeTaaJitter_ = false;
    float activeJitterPxX_ = 0.0f;
    float activeJitterPxY_ = 0.0f;

    // Character & Weapon GPU resources (shared SkinnedModelGpu pipeline)
    SkinnedModelGpu charGpu_;
    SkinnedModelGpu weaponGpu_;
    std::int32_t cachedHeadBoneIndex_ = -1;
    const CharacterModel* cachedHeadCharModel_ = nullptr;
    glm::mat3 cachedHeadRestInvRot_{1.0f};
    CharacterPoseResult lastCharPose_{};

    // Package-owned GPU assets (primary + baseline compare + concurrent overlay VFX layers)
    PackageGpuBundle primaryBundle_;
    ParticleSimulator baselineSim_;
    EvaluatedPackagePose baselinePkgPose_;
    std::vector<MaterialGpuState> baselineMaterialStates_;
    std::unordered_map<const EffectPackage*, std::unique_ptr<PackageGpuBundle>> overlayBundles_;
    const EffectPackage* lastRenderedPkg_ = nullptr;

    RenderStats stats_{};
};

} // namespace ev
