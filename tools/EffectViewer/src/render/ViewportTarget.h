#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>
#include <vulkan/vulkan.h>

#include "rhi/GpuResources.h"

namespace ev {

class VulkanDevice;

struct WorldEnvironmentConfig {
    int skyPreset = 0; // 0=深色工作室, 1=中性灰棚, 2=晴空日照, 3=深邃夜战, 4=纯黑对比
    bool renderSkybox = true;
    float sunAzimuthDeg = 42.0f;
    float sunElevationDeg = 52.0f;
    glm::vec3 sunColor{1.0f, 0.96f, 0.92f};
    float sunIntensity = 1.05f;
    glm::vec3 skyZenithColor{0.022f, 0.028f, 0.044f};
    glm::vec3 skyHorizonColor{0.012f, 0.015f, 0.024f};
    glm::vec3 skyGroundColor{0.006f, 0.007f, 0.010f};
    glm::vec3 ambientColor{0.16f, 0.19f, 0.24f};
    float ambientIntensity = 1.0f;
    float iblIntensity = 0.85f;
    float iblReflectionStrength = 0.75f;
    bool fogEnabled = false;
    glm::vec3 fogColor{0.22f, 0.27f, 0.36f};
    float fogDensity = 0.012f;
    float fogStartDist = 8.0f;
    float shadowStrength = 1.0f;
    float shadowBias = 0.0020f;
    bool lutEnabled = true;
    float lutContrast = 1.05f;
    float lutSaturation = 1.04f;
    float lutTemperature = 0.0f;

    [[nodiscard]] glm::vec3 sunDirection() const {
        const float az = glm::radians(sunAzimuthDeg);
        const float el = glm::radians(std::clamp(sunElevationDeg, 4.0f, 89.0f));
        const float cosEl = std::cos(el);
        return glm::normalize(glm::vec3(std::sin(az) * cosEl, std::sin(el), std::cos(az) * cosEl));
    }

    void applyPreset(int preset) {
        skyPreset = preset;
        switch (preset) {
            case 1: // 中性灰棚 Studio Neutral
                renderSkybox = false;
                sunAzimuthDeg = 38.0f; sunElevationDeg = 55.0f;
                sunColor = {1.0f, 0.98f, 0.96f}; sunIntensity = 1.00f;
                skyZenithColor = {0.22f, 0.22f, 0.24f};
                skyHorizonColor = {0.16f, 0.16f, 0.18f};
                skyGroundColor = {0.10f, 0.10f, 0.11f};
                ambientColor = {0.22f, 0.23f, 0.25f};
                ambientIntensity = 1.05f; iblIntensity = 0.90f;
                fogEnabled = false;
                break;
            case 2: // 晴空日照 Outdoor Day
                renderSkybox = true;
                sunAzimuthDeg = 46.0f; sunElevationDeg = 48.0f;
                sunColor = {1.0f, 0.95f, 0.86f}; sunIntensity = 1.15f;
                skyZenithColor = {0.055f, 0.155f, 0.420f};
                skyHorizonColor = {0.160f, 0.255f, 0.380f};
                skyGroundColor = {0.035f, 0.040f, 0.048f};
                ambientColor = {0.16f, 0.22f, 0.30f};
                ambientIntensity = 1.05f; iblIntensity = 0.95f;
                fogEnabled = true; fogColor = {0.18f, 0.26f, 0.37f}; fogDensity = 0.003f; fogStartDist = 18.0f;
                break;
            case 3: // 深邃夜战 Night Combat
                renderSkybox = true;
                sunAzimuthDeg = -135.0f; sunElevationDeg = 32.0f;
                sunColor = {0.62f, 0.76f, 1.00f}; sunIntensity = 0.90f;
                skyZenithColor = {0.006f, 0.011f, 0.028f};
                skyHorizonColor = {0.014f, 0.024f, 0.052f};
                skyGroundColor = {0.004f, 0.005f, 0.009f};
                ambientColor = {0.10f, 0.14f, 0.22f};
                ambientIntensity = 0.90f; iblIntensity = 0.78f;
                fogEnabled = true; fogColor = {0.015f, 0.024f, 0.048f}; fogDensity = 0.004f; fogStartDist = 16.0f;
                break;
            case 4: // 纯黑对比 Pure Black
                renderSkybox = false;
                sunAzimuthDeg = 42.0f; sunElevationDeg = 52.0f;
                sunColor = {1.0f, 0.96f, 0.92f}; sunIntensity = 0.98f;
                skyZenithColor = {0.0f, 0.0f, 0.0f};
                skyHorizonColor = {0.0f, 0.0f, 0.0f};
                skyGroundColor = {0.0f, 0.0f, 0.0f};
                ambientColor = {0.14f, 0.16f, 0.20f};
                ambientIntensity = 0.95f; iblIntensity = 0.75f;
                fogEnabled = false;
                break;
            case 0:
            default: // 深色工作室 Studio Dark
                skyPreset = 0;
                renderSkybox = false;
                sunAzimuthDeg = 42.0f; sunElevationDeg = 52.0f;
                sunColor = {1.0f, 0.96f, 0.92f}; sunIntensity = 1.05f;
                skyZenithColor = {0.022f, 0.028f, 0.044f};
                skyHorizonColor = {0.012f, 0.015f, 0.024f};
                skyGroundColor = {0.006f, 0.007f, 0.010f};
                ambientColor = {0.16f, 0.19f, 0.24f};
                ambientIntensity = 1.00f; iblIntensity = 0.85f;
                fogEnabled = false;
                break;
        }
    }
};

struct DeferredCompUBO {
    glm::mat4 viewProj{1.0f};
    glm::mat4 invViewProj{1.0f};
    glm::mat4 shadowViewProj{1.0f};
    glm::vec4 camPos{0.0f};
    glm::vec4 lightDir{0.4f, 0.8f, 0.4f, 0.002f};
    glm::vec4 params{1.0f, 0.0f, 1.0f / 2048.0f, 1.0f}; // x=showGrid, y=skyPreset, z=shadowTexelSize, w=skyboxMode
    glm::vec4 sunColorIntensity{1.0f, 0.96f, 0.92f, 1.05f};
    glm::vec4 ambientSkyIbl{0.16f, 0.19f, 0.24f, 0.85f};      // rgb=ambientColor*intensity, w=iblIntensity
    glm::vec4 skyHorizonShadow{0.012f, 0.015f, 0.024f, 1.0f}; // rgb=horizon, w=shadowStrength
    glm::vec4 fogColorDensity{0.22f, 0.27f, 0.36f, 0.0f};   // rgb=fogColor, w=fogDensity
    glm::vec4 fogParams{8.0f, 0.75f, 0.0f, 0.0f};             // x=fogStart, y=iblReflStrength
};

struct TaaUBO {
    glm::mat4 currInvUnjViewProj{1.0f};
    glm::mat4 prevUnjViewProj{1.0f};
    glm::vec4 camDelta{0.0f};
    glm::vec4 texelParams{1.0f};
    glm::vec4 taaParams{1.0f, 1.0f, 0.90f, 0.76f}; // x=enabled, y=resetHistory, z=staticW, w=movingW
};

class ViewportTarget {
public:
    static constexpr std::uint32_t kShadowSize = 2048;
    static constexpr std::uint32_t kBloomLevels = 4;

    explicit ViewportTarget(const VulkanDevice& device);
    ~ViewportTarget();

    ViewportTarget(const ViewportTarget&) = delete;
    ViewportTarget& operator=(const ViewportTarget&) = delete;

    void create(std::uint32_t width, std::uint32_t height, bool forImGui);
    void resize(std::uint32_t width, std::uint32_t height, bool forImGui);
    void destroy();

    void beginShadowPass(VkCommandBuffer cmd) const;
    void endShadowPass(VkCommandBuffer cmd) const;

    void beginDepthPrePass(VkCommandBuffer cmd) const;
    void endDepthPrePass(VkCommandBuffer cmd) const;

    void beginGBufferPass(VkCommandBuffer cmd) const;
    void endGBufferPass(VkCommandBuffer cmd) const;

    void runDepthCopyPass(VkCommandBuffer cmd) const;
    void runDeferredCompositionPass(VkCommandBuffer cmd, std::uint32_t frameSlot, const DeferredCompUBO& ubo) const;

    void beginScenePass(VkCommandBuffer cmd) const;
    void endScenePass(VkCommandBuffer cmd) const;
    void captureSceneColorAndDepthForRefraction(VkCommandBuffer cmd) const;
    void resetTaaHistory() { taaHistoryValid_ = false; }

    void runCompositePass(
        VkCommandBuffer cmd,
        std::uint32_t frameSlot,
        const TaaUBO& taaUbo,
        float exposure,
        int debugMode,
        float bloomIntensity = 0.22f,
        int bgPreset = 0,
        float bloomThreshold = 2.2f,
        bool bloomEnabled = true,
        int aaMode = 1,
        float casStrength = 1.0f,
        float lutStrength = 1.0f,
        float ppChromaticAberration = 0.0f,
        float ppRadialBlur = 0.0f,
        float ppBwFlash = 0.0f,
        float ppSceneDark = 0.0f);

    void updateEnvCubemapBinding(VkImageView cubeView, VkSampler cubeSampler);
    void updateColorGradingLut(const WorldEnvironmentConfig& env);

    [[nodiscard]] std::vector<std::uint8_t> readbackDisplayRgba8() const;

    [[nodiscard]] VkRenderPass shadowRenderPass() const { return shadowPass_; }
    [[nodiscard]] VkRenderPass depthPreRenderPass() const { return depthPrePass_; }
    [[nodiscard]] VkRenderPass gbufferRenderPass() const { return gbufferPass_; }
    [[nodiscard]] VkRenderPass sceneRenderPass() const { return scenePass_; }
    [[nodiscard]] VkExtent2D extent() const { return extent_; }
    [[nodiscard]] VkExtent2D shadowExtent() const { return {kShadowSize, kShadowSize}; }
    [[nodiscard]] VkImageView displayView() const { return displayColor_.view(); }
    [[nodiscard]] VkImageView sceneDepthCopyView() const { return sceneDepthCopy_.view(); }
    [[nodiscard]] VkImageView opaqueHdrCopyView() const { return opaqueHdrCopy_.view(); }
    [[nodiscard]] VkImageView gbufNormalView() const { return gbufNormal_.view(); }
    [[nodiscard]] VkImageView shadowDepthView() const { return shadowDepth_.view(); }
    [[nodiscard]] VkSampler displaySampler() const { return sampler_; }
    [[nodiscard]] VkDescriptorSet imguiTextureId() const { return imguiTexId_; }

private:
    static constexpr std::uint32_t kDeferredUboSlots = 4;
    static constexpr VkDeviceSize kDeferredUboStride = 512;

    void createTargetsAndFramebuffers();
    void destroyTargetsAndFramebuffers();
    void createRenderPasses();
    void createHelperPipelines();
    void updateImGuiBinding(bool forImGui);

    const VulkanDevice& device_;
    VkExtent2D extent_{1280, 720};
    bool imguiBound_ = false;

    // Shadow & HGRP 5-Target G-Buffer
    GpuImage shadowDepth_;
    GpuImage gbufEmissive_;
    GpuImage gbufTag_;
    GpuImage gbufNormal_;
    GpuImage gbufAlbedo_;
    GpuImage sceneDepthCopy_;
    GpuImage opaqueHdrCopy_;

    // Forward VFX + TAA History Ping-Pong + Composite targets
    GpuImage hdrColor_;
    GpuImage motionColor_;
    GpuImage depth_;
    std::array<GpuImage, 2> taaHistory_{};
    GpuImage displayColor_;
    UploadedTexture colorLutTex_;
    UploadedTexture fallbackEnvCube_;
    VkImageView boundEnvCubeView_ = VK_NULL_HANDLE;
    VkSampler boundEnvCubeSampler_ = VK_NULL_HANDLE;
    float lastLutContrast_ = -1.0f;
    float lastLutSaturation_ = -1.0f;
    float lastLutTemperature_ = 999.0f;

    // 4-level Bloom pyramid (1/2, 1/4, 1/8, 1/16)
    std::array<GpuImage, kBloomLevels> bloomDown_{};
    std::array<GpuImage, kBloomLevels - 1> bloomUp_{};

    VkSampler sampler_ = VK_NULL_HANDLE;
    VkSampler nearestSampler_ = VK_NULL_HANDLE;

    VkRenderPass shadowPass_ = VK_NULL_HANDLE;
    VkFramebuffer shadowFb_ = VK_NULL_HANDLE;

    VkRenderPass depthPrePass_ = VK_NULL_HANDLE;
    VkFramebuffer depthPreFb_ = VK_NULL_HANDLE;

    VkRenderPass gbufferPass_ = VK_NULL_HANDLE;
    VkFramebuffer gbufferFb_ = VK_NULL_HANDLE;

    VkRenderPass depthCopyPass_ = VK_NULL_HANDLE;
    VkFramebuffer depthCopyFb_ = VK_NULL_HANDLE;

    VkRenderPass deferredCompPass_ = VK_NULL_HANDLE;
    VkFramebuffer deferredCompFb_ = VK_NULL_HANDLE;

    VkRenderPass scenePass_ = VK_NULL_HANDLE;
    VkFramebuffer sceneFb_ = VK_NULL_HANDLE;

    VkRenderPass taaPass_ = VK_NULL_HANDLE;
    std::array<VkFramebuffer, 2> taaFb_{};
    std::uint32_t taaHistoryIdx_ = 0;
    bool taaHistoryValid_ = false;

    VkRenderPass bloomPass_ = VK_NULL_HANDLE;
    std::array<VkFramebuffer, kBloomLevels> bloomDownFb_{};
    std::array<VkFramebuffer, kBloomLevels - 1> bloomUpFb_{};

    VkRenderPass compositePass_ = VK_NULL_HANDLE;
    VkFramebuffer compositeFb_ = VK_NULL_HANDLE;

    VkDescriptorPool helperDescPool_ = VK_NULL_HANDLE;

    // Depth Copy pipeline
    VkDescriptorSetLayout depthCopySetLayout_ = VK_NULL_HANDLE;
    VkDescriptorSet depthCopyDescSet_ = VK_NULL_HANDLE;
    VkPipelineLayout depthCopyPipeLayout_ = VK_NULL_HANDLE;
    VkPipeline depthCopyPipeline_ = VK_NULL_HANDLE;

    // Deferred Composition pipeline + rotating ring UBO
    GpuBuffer deferredUboBuf_;
    VkDescriptorSetLayout deferredSetLayout_ = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, kDeferredUboSlots> deferredDescSets_{};
    VkPipelineLayout deferredPipeLayout_ = VK_NULL_HANDLE;
    VkPipeline deferredPipeline_ = VK_NULL_HANDLE;

    // Endfield TAA resolve pipeline + rotating ring UBO + ping-pong history descriptor sets
    GpuBuffer taaUboBuf_;
    VkDescriptorSetLayout taaSetLayout_ = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, kDeferredUboSlots * 2> taaDescSets_{};
    VkPipelineLayout taaPipeLayout_ = VK_NULL_HANDLE;
    VkPipeline taaPipeline_ = VK_NULL_HANDLE;

    // Bloom pyramid pipeline (start sets for taaHistory 0/1, then [0]=reserved, [1..3]=down, [4..6]=up)
    VkDescriptorSetLayout bloomSetLayout_ = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, 2> bloomStartDescSets_{};
    std::array<VkDescriptorSet, kBloomLevels + (kBloomLevels - 1)> bloomDescSets_{};
    VkPipelineLayout bloomPipeLayout_ = VK_NULL_HANDLE;
    VkPipeline bloomPipeline_ = VK_NULL_HANDLE;

    // Final CAS + FXAA + ToneMap & Debug Composite pipeline (2 sets matching taaHistory 0/1)
    VkDescriptorSetLayout compositeSetLayout_ = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, 2> compositeDescSets_{};
    VkPipelineLayout compositePipeLayout_ = VK_NULL_HANDLE;
    VkPipeline compositePipeline_ = VK_NULL_HANDLE;

    VkDescriptorSet imguiTexId_ = VK_NULL_HANDLE;
};

} // namespace ev
