#include "render/EffectRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <stdexcept>

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/packing.hpp>

#include "core/EffectPackageLoader.h"
#include "render/ViewportTarget.h"
#include "rhi/VulkanDevice.h"

namespace ev {
namespace {

struct CharDrawUBO {
    glm::mat4 viewProj{1.0f};
    glm::mat4 unjitteredViewProj{1.0f};
    glm::mat4 prevUnjitteredViewProj{1.0f};
    glm::mat4 shadowViewProj{1.0f};
    glm::vec4 camPos{0.0f};
    glm::vec4 prevCamPos{0.0f};
    glm::vec4 tintColor{1.0f};
    glm::vec4 params{0.0f};            // x=shadingMode, y=texMode, z=unlitLineMode, w=boneCount
    glm::vec4 emissiveColor{0.0f};     // rgb=_EmissionColor*_EmissionBrightness, a=alphaMultiplier
    glm::vec4 matParams{0.0f};         // x=metallic, y=smoothness, z=bumpScale, w=alphaClipThresh
    glm::vec4 matFlags{0.0f};          // x=hasBump, y=hasMetallicMap, z=useGrayAsAlpha, w=specialMode
    glm::vec4 lightDir{0.45f, 0.78f, 0.42f, 1.0f / 1024.0f};
    glm::vec4 auxFlags{0.0f};          // x=hasRampMap, y=isHair, z=isSkin, w=hasShadowLut
    glm::vec4 auxFlags2{0.0f};         // x=hasSpecRamp, y=hasOutlineMask, z=hasSdfLightmap, w=outlineAverageNormal
    glm::vec4 outlineParams{0.5f, 0.0f, 0.5f, 1.5f};      // x=width, y=offsetZ, z=brightness, w=saturation
    glm::vec4 outlineTint{0.0f, 0.0f, 0.0f, 0.0f};        // rgb=tint, w=enable
    glm::vec4 shadowColorParams{0.55f, 1.2f, 1.0f, 0.0f}; // x=shadowBri, y=shadowSat, z=specular, w=anisotropy
    glm::vec4 viewportParams{1.0f / 1280.0f, 1.0f / 720.0f, 16.0f / 9.0f, 0.392699f};
    glm::vec4 headDirForward{0.0f, 0.0f, 1.0f, 0.0f};
    glm::vec4 headDirRight{-1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec4 sunColorIntensity{1.0f, 0.96f, 0.92f, 1.05f};
    glm::vec4 ambientColorIbl{0.16f, 0.19f, 0.24f, 0.85f};
    glm::vec4 skyHorizonShadow{0.012f, 0.015f, 0.024f, 1.0f};
    glm::vec4 fogColorDensity{0.22f, 0.27f, 0.36f, 0.0f};
    glm::vec4 fogParams{8.0f, 0.75f, 0.0f, 0.0f};
};

struct CharBonesSSBO {
    std::array<glm::mat4, 256> bones{};
    std::array<glm::mat4, 256> prevBones{};
};

glm::mat4 computeShadowViewProj(const CharacterModel* charModel, const CharacterPoseResult& pose, const glm::vec3& lightDir) {
    glm::vec3 center(0.0f, 0.9f, 0.0f);
    float radius = 2.2f;
    if (charModel != nullptr && charModel->valid()) {
        if (!pose.boneWorldPositions.empty()) {
            glm::vec3 bMin(1e9f), bMax(-1e9f);
            for (const auto& p : pose.boneWorldPositions) {
                bMin = glm::min(bMin, p);
                bMax = glm::max(bMax, p);
            }
            center = (bMin + bMax) * 0.5f;
            radius = std::clamp(glm::length(bMax - bMin) * 0.65f, 1.8f, 5.5f);
        } else {
            center = charModel->modelPosition + glm::vec3(0.0f, 0.9f, 0.0f);
        }
    }

    const glm::vec3 L = glm::normalize(lightDir);
    const glm::vec3 forward = -L;
    const glm::vec3 worldUp = (std::abs(forward.y) > 0.98f) ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::vec3 right = glm::normalize(glm::cross(worldUp, forward));
    const glm::vec3 up = glm::cross(forward, right);
    const glm::vec3 lightOrigin = center + L * 8.0f;

    glm::mat4 view(1.0f);
    view[0][0] = right.x;   view[1][0] = right.y;   view[2][0] = right.z;
    view[0][1] = up.x;      view[1][1] = up.y;      view[2][1] = up.z;
    view[0][2] = forward.x; view[1][2] = forward.y; view[2][2] = forward.z;
    view = view * glm::translate(glm::mat4(1.0f), -lightOrigin);

    // Reverse-Z [near=1, far=0] LH ortho without Y-flip (character_shadow.vert negates clip.y)
    const float zNear = 0.5f;
    const float zFar = 18.0f;
    glm::mat4 proj(0.0f);
    proj[0][0] = 1.0f / radius;
    proj[1][1] = 1.0f / radius;
    proj[2][2] = -1.0f / (zFar - zNear);
    proj[3][2] = zFar / (zFar - zNear);
    proj[3][3] = 1.0f;
    return proj * view;
}

VkShaderModule makeShaderModule(VkDevice dev, const std::vector<std::uint32_t>& words) {
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, words.size() * 4, words.data()};
    VkShaderModule m = VK_NULL_HANDLE;
    if (vkCreateShaderModule(dev, &ci, nullptr, &m) != VK_SUCCESS) {
        throw std::runtime_error("vkCreateShaderModule failed");
    }
    return m;
}

VkDescriptorType toVkDescriptorType(std::int32_t dt) {
    switch (dt) {
        case 0: return VK_DESCRIPTOR_TYPE_SAMPLER;
        case 2: return VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        case 6: return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        case 7: return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        default: return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    }
}

VkBlendFactor unityBlendToVk(int b) {
    switch (b) {
        case 0: return VK_BLEND_FACTOR_ZERO;
        case 1: return VK_BLEND_FACTOR_ONE;
        case 2: return VK_BLEND_FACTOR_DST_COLOR;
        case 3: return VK_BLEND_FACTOR_SRC_COLOR;
        case 4: return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
        case 5: return VK_BLEND_FACTOR_SRC_ALPHA;
        case 6: return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
        case 7: return VK_BLEND_FACTOR_DST_ALPHA;
        case 8: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
        case 9: return VK_BLEND_FACTOR_SRC_ALPHA_SATURATE;
        case 10: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        default: return VK_BLEND_FACTOR_ONE;
    }
}

// Converts Unity CompareFunction (0..8) into Vulkan Reverse-Z compare op.
VkCompareOp unityZTestToReverseZ(int ztest) {
    switch (ztest) {
        case 1: return VK_COMPARE_OP_NEVER;
        case 2: return VK_COMPARE_OP_GREATER;          // Unity Less -> Reverse-Z Greater
        case 3: return VK_COMPARE_OP_EQUAL;
        case 4: return VK_COMPARE_OP_GREATER_OR_EQUAL; // Unity LEqual -> Reverse-Z GEqual
        case 5: return VK_COMPARE_OP_LESS;             // Unity Greater -> Reverse-Z Less
        case 6: return VK_COMPARE_OP_NOT_EQUAL;
        case 7: return VK_COMPARE_OP_LESS_OR_EQUAL;    // Unity GEqual -> Reverse-Z LEqual
        case 8:
        case 0:
        default: return VK_COMPARE_OP_ALWAYS;
    }
}

VkCullModeFlags unityCullToVk(int cull) {
    switch (cull) {
        case 1: return VK_CULL_MODE_FRONT_BIT;
        case 2: return VK_CULL_MODE_BACK_BIT;
        case 0:
        default: return VK_CULL_MODE_NONE;
    }
}

VkBlendOp unityBlendOpToVk(int op) {
    switch (op) {
        case 1: return VK_BLEND_OP_SUBTRACT;
        case 2: return VK_BLEND_OP_REVERSE_SUBTRACT;
        case 3: return VK_BLEND_OP_MIN;
        case 4: return VK_BLEND_OP_MAX;
        case 0:
        default: return VK_BLEND_OP_ADD;
    }
}

VkColorComponentFlags unityColorMaskToVk(int mask) {
    // Unity ColorWriteMask bits: Alpha=1, Blue=2, Green=4, Red=8
    VkColorComponentFlags flags = 0;
    if (mask & 8) flags |= VK_COLOR_COMPONENT_R_BIT;
    if (mask & 4) flags |= VK_COLOR_COMPONENT_G_BIT;
    if (mask & 2) flags |= VK_COLOR_COMPONENT_B_BIT;
    if (mask & 1) flags |= VK_COLOR_COMPONENT_A_BIT;
    return flags;
}

float resolveStateFloat(const FloatStateVal& sv, const MaterialAsset& mat, float fallback) {
    if (!sv.name.empty() && sv.name != "<noninit>") {
        if (auto it = mat.floatProps.find(sv.name); it != mat.floatProps.end()) return it->second;
        // Common Endfield property naming fallback (_CullMode vs _Cull)
        if (sv.name == "_Cull") {
            if (auto it2 = mat.floatProps.find("_CullMode"); it2 != mat.floatProps.end()) return it2->second;
        }
        return fallback;
    }
    return (!sv.name.empty()) ? sv.val : fallback;
}

VkFormat spirvInputFormat(const SpirvVertexInput& in) {
    if (in.isUint) return VK_FORMAT_R32G32B32A32_UINT;
    if (in.isSint) return VK_FORMAT_R32G32B32A32_SINT;
    switch (in.components) {
        case 1: return VK_FORMAT_R32_SFLOAT;
        case 2: return VK_FORMAT_R32G32_SFLOAT;
        case 3: return VK_FORMAT_R32G32B32_SFLOAT;
        default: return VK_FORMAT_R32G32B32A32_SFLOAT;
    }
}

std::vector<VkVertexInputAttributeDescription> buildVertexAttributes(const std::vector<SpirvVertexInput>& inputs) {
    bool isMeshLayout = false;
    bool isUvDepthLayout = false;
    std::uint32_t firstIntLoc = 0xFFFFFFFFu;
    for (const auto& in : inputs) {
        if (in.location == 1 && !in.isUint && !in.isSint) {
            if (in.components == 3) isMeshLayout = true;
            else if (in.components == 2) isUvDepthLayout = true;
        }
        if ((in.isUint || in.isSint) && in.location < firstIntLoc) {
            firstIntLoc = in.location;
        }
    }
    // Particle shaders with extra TEXCOORD before NORMAL shift BLENDINDICES to loc >= 7
    const bool shiftedParticleUv = (!isMeshLayout && !isUvDepthLayout && firstIntLoc != 0xFFFFFFFFu && firstIntLoc >= 7);

    std::vector<VkVertexInputAttributeDescription> attrs;
    attrs.reserve(inputs.size());
    for (const auto& in : inputs) {
        VkFormat fmt = spirvInputFormat(in);
        std::uint32_t offset = static_cast<std::uint32_t>(offsetof(VfxVertex, custom2));
        if (in.isUint || in.isSint) {
            offset = static_cast<std::uint32_t>(offsetof(VfxVertex, boneIndices));
        } else if (isUvDepthLayout) {
            switch (in.location) {
                case 0: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, pos)); break;
                case 1: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, uv01)); break;
                case 2: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, custom1)); break;
                default: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, custom2)); break;
            }
        } else if (isMeshLayout) {
            switch (in.location) {
                case 0: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, pos)); break;
                case 1: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, normal)); break;
                case 2: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, tangent)); break;
                case 3: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, color)); break;
                case 4: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, uv01)); break;
                case 5: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, custom1)); break;
                case 6:
                    // HGRP mesh shaders pass previous position here; keep within vec3 pos (pads .w=1)
                    offset = static_cast<std::uint32_t>(offsetof(VfxVertex, pos));
                    fmt = VK_FORMAT_R32G32B32_SFLOAT;
                    break;
                default:
                    offset = static_cast<std::uint32_t>(offsetof(VfxVertex, custom2));
                    break;
            }
        } else {
            switch (in.location) {
                case 0: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, pos)); break;
                case 1: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, color)); break;
                case 2: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, uv01)); break;
                case 3: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, custom1)); break;
                case 4: offset = static_cast<std::uint32_t>(shiftedParticleUv ? offsetof(VfxVertex, custom2) : offsetof(VfxVertex, normal)); break;
                case 5: offset = static_cast<std::uint32_t>(shiftedParticleUv ? offsetof(VfxVertex, normal) : offsetof(VfxVertex, custom2)); break;
                default: offset = static_cast<std::uint32_t>(offsetof(VfxVertex, custom2)); break;
            }
        }
        attrs.push_back({in.location, 0, fmt, offset});
    }
    return attrs;
}

} // namespace

void EffectRenderer::MaterialGpuState::destroy(VkDevice dev) {
    if (depthPartner) {
        depthPartner->destroy(dev);
        depthPartner.reset();
    }
    if (nextPass) {
        nextPass->destroy(dev);
        nextPass.reset();
    }
    for (auto& [k, pipe] : pipelines) {
        if (pipe != VK_NULL_HANDLE) vkDestroyPipeline(dev, pipe, nullptr);
    }
    pipelines.clear();
    if (pipelineLayout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(dev, pipelineLayout, nullptr); pipelineLayout = VK_NULL_HANDLE; }
    for (auto& sl : setLayouts) {
        if (sl != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(dev, sl, nullptr); sl = VK_NULL_HANDLE; }
    }
    packedUbo.clear();
    packedGlobalsUbo.clear();
    packedKeywords.clear();
    vsInputs.clear();
    fsOutputCount = 2;
    subShaderIndex = -1;
    passIndex = -1;
    isDepthPrePass = false;
    isGBufferPass = false;
    isDepthOnlyPass = false;
    usesSceneColorTex = false;
    valid = false;
}

EffectRenderer::EffectRenderer(const VulkanDevice& device) : device_(device) {}

EffectRenderer::~EffectRenderer() { shutdown(); }

void EffectRenderer::initialize(VkRenderPass shadowRenderPass, VkRenderPass depthPreRenderPass, VkRenderPass gbufferRenderPass, VkRenderPass sceneRenderPass) {
    shutdown();
    shadowRenderPass_ = shadowRenderPass;
    depthPreRenderPass_ = depthPreRenderPass;
    gbufferRenderPass_ = gbufferRenderPass;
    sceneRenderPass_ = sceneRenderPass;
    arena_.create(device_, kMaxFramesInFlight, 16 * 1024 * 1024,
        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

    std::array<VkDescriptorPoolSize, 5> poolSizes{{
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 8192},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2048},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 8192},
        {VK_DESCRIPTOR_TYPE_SAMPLER, 4096},
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2048}
    }};
    for (auto& pool : frameDescPools_) {
        VkDescriptorPoolCreateInfo pci{};
        pci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        pci.maxSets = 4096;
        pci.poolSizeCount = static_cast<std::uint32_t>(poolSizes.size());
        pci.pPoolSizes = poolSizes.data();
        if (vkCreateDescriptorPool(device_.device(), &pci, nullptr, &pool) != VK_SUCCESS) {
            throw std::runtime_error("vkCreateDescriptorPool failed");
        }
    }

    createDefaults();
    createCharacterPipelines(shadowRenderPass, gbufferRenderPass, sceneRenderPass);
}

void EffectRenderer::shutdown() {
    if (device_.device() == VK_NULL_HANDLE) return;
    device_.waitIdle();

    clearCharacterResources();
    clearWeaponResources();
    VkDevice dev = device_.device();
    for (VkPipeline* p : {
             &charShadowPipeline_, &charLitCullNonePipeline_, &charLitCullFrontPipeline_, &charLitCullBackPipeline_,
             &charFwdCullNonePipeline_, &charFwdCullFrontPipeline_, &charFwdCullBackPipeline_,
             &charOutlineDepthWritePipeline_, &charOutlineNoDepthWritePipeline_,
             &charWirePipeline_, &charDepthOnlyPipeline_, &charLinePipeline_, &charAxisPipeline_,
             &charTransAlphaCullNonePipeline_, &charTransAlphaCullBackPipeline_, &charTransAddCullNonePipeline_}) {
        if (*p != VK_NULL_HANDLE) { vkDestroyPipeline(dev, *p, nullptr); *p = VK_NULL_HANDLE; }
    }
    if (charPipeLayout_ != VK_NULL_HANDLE) { vkDestroyPipelineLayout(dev, charPipeLayout_, nullptr); charPipeLayout_ = VK_NULL_HANDLE; }
    if (charSetLayout_ != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(dev, charSetLayout_, nullptr); charSetLayout_ = VK_NULL_HANDLE; }

    primaryBundle_.destroy(dev);
    for (auto& ms : baselineMaterialStates_) ms.destroy(dev);
    baselineMaterialStates_.clear();
    for (auto& [_, ob] : overlayBundles_) {
        if (ob) ob->destroy(dev);
    }
    overlayBundles_.clear();
    lastRenderedPkg_ = nullptr;

    for (auto& [name, smp] : globalSamplers_) {
        if (smp != VK_NULL_HANDLE) vkDestroySampler(device_.device(), smp, nullptr);
    }
    globalSamplers_.clear();

    dummyWhite2D_ = UploadedTexture{};
    dummyBlack2D_ = UploadedTexture{};
    dummyFlatNormal2D_ = UploadedTexture{};
    dummyCube_ = UploadedTexture{};
    envCubemap_ = UploadedTexture{};
    hasCachedEnvCube_ = false;
    dummy3D_ = UploadedTexture{};
    dummy2DArray_ = UploadedTexture{};
    zeroDummyBuffer_.destroy();
    quadMesh_.vertexBuffer.destroy();
    quadMesh_.indexBuffer.destroy();
    groundQuadVbo_.destroy();
    groundQuadIbo_.destroy();

    for (auto& pool : frameDescPools_) {
        if (pool != VK_NULL_HANDLE) { vkDestroyDescriptorPool(device_.device(), pool, nullptr); pool = VK_NULL_HANDLE; }
    }
    arena_.destroy();
}

void EffectRenderer::createDefaults() {
    std::array<VfxVertex, 4> qv{};
    // Unit quad in XY [-0.5, 0.5]
    qv[0].pos = {-0.5f, -0.5f, 0.0f}; qv[0].uv01 = {0, 0, 0, 0};
    qv[1].pos = {-0.5f,  0.5f, 0.0f}; qv[1].uv01 = {0, 1, 0, 1};
    qv[2].pos = { 0.5f,  0.5f, 0.0f}; qv[2].uv01 = {1, 1, 1, 1};
    qv[3].pos = { 0.5f, -0.5f, 0.0f}; qv[3].uv01 = {1, 0, 1, 0};
    for (auto& v : qv) v.normal = {0, 0, -1, 0};
    std::array<std::uint32_t, 6> qi{0, 1, 2, 0, 2, 3};

    quadMesh_.vertexBuffer.createWithStaging(device_, qv.data(), sizeof(qv), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    quadMesh_.indexBuffer.createWithStaging(device_, qi.data(), sizeof(qi), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    quadMesh_.totalIndices = 6;
    quadMesh_.submeshes = {{0, 6, 0, 0, 0, 4, {-0.5f, -0.5f, 0.0f}, {0.5f, 0.5f, 0.0f}}};

    // Depth-only ground floor receiver slightly below y=0 grid so VFXDecal (_CameraDepthTexture) projects onto floor without Z-fighting
    std::array<SkinnedVertex, 4> gv{};
    gv[0].pos = {-450.0f, -0.002f, -450.0f}; gv[0].uv = {0.0f, 0.0f};
    gv[1].pos = { 450.0f, -0.002f, -450.0f}; gv[1].uv = {1.0f, 0.0f};
    gv[2].pos = { 450.0f, -0.002f,  450.0f}; gv[2].uv = {1.0f, 1.0f};
    gv[3].pos = {-450.0f, -0.002f,  450.0f}; gv[3].uv = {0.0f, 1.0f};
    for (auto& v : gv) {
        v.normal = {0.0f, 1.0f, 0.0f};
        v.boneIndices = {0u, 0u, 0u, 0u};
        v.boneWeights = {1.0f, 0.0f, 0.0f, 0.0f};
        v.tangent = {1.0f, 0.0f, 0.0f, 1.0f};
    }
    std::array<std::uint32_t, 6> gi{0, 1, 2, 0, 2, 3};
    groundQuadVbo_.createWithStaging(device_, gv.data(), sizeof(gv), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    groundQuadIbo_.createWithStaging(device_, gi.data(), sizeof(gi), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

    std::vector<std::uint8_t> zeros(65536, 0);
    zeroDummyBuffer_.createWithStaging(device_, zeros.data(), zeros.size(),
        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);

    if (!dummyWhite2D_.uploadSolidRgba8(device_, 255, 255, 255, 255, 2) ||
        !dummyBlack2D_.uploadSolidRgba8(device_, 0, 0, 0, 0, 2) ||
        !dummy3D_.uploadSolidRgba8(device_, 255, 255, 255, 255, 3) ||
        !dummyCube_.uploadSolidRgba8(device_, 60, 65, 80, 255, 4) ||
        !dummy2DArray_.uploadSolidRgba8(device_, 255, 255, 255, 255, 5)) {
        throw std::runtime_error("Failed creating default dummy Vulkan textures");
    }
    {
        TextureAsset flatN;
        flatN.width = 1;
        flatN.height = 1;
        flatN.textureFormat = 4;
        flatN.colorSpace = 0; // Linear UNORM
        flatN.filterMode = 1;
        flatN.payload = {128, 128, 255, 255};
        if (!dummyFlatNormal2D_.upload(device_, flatN)) {
            throw std::runtime_error("Failed creating flat normal dummy texture");
        }
    }

    auto makeGlobalSmp = [&](const char* name, VkFilter f, VkSamplerMipmapMode mip, VkSamplerAddressMode addr, bool compare) {
        VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        si.magFilter = f; si.minFilter = f; si.mipmapMode = mip;
        si.addressModeU = addr; si.addressModeV = addr; si.addressModeW = addr;
        si.compareEnable = compare ? VK_TRUE : VK_FALSE;
        si.compareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
        si.maxLod = VK_LOD_CLAMP_NONE;
        VkSampler s = VK_NULL_HANDLE;
        vkCreateSampler(device_.device(), &si, nullptr, &s);
        globalSamplers_[name] = s;
    };
    makeGlobalSmp("s_trilinear_repeat_sampler", VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, false);
    makeGlobalSmp("s_trilinear_clamp_sampler", VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, false);
    makeGlobalSmp("s_point_repeat_sampler", VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT, false);
    makeGlobalSmp("s_point_clamp_sampler", VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, false);
    makeGlobalSmp("s_linear_repeat_sampler", VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT, false);
    makeGlobalSmp("s_linear_clamp_sampler", VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, false);
    makeGlobalSmp("s_linear_clamp_compare_sampler", VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, true);
    makeGlobalSmp("s_point_clamp_float_sampler", VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, false);
    makeGlobalSmp("s_linear_repeat_compare_sampler", VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT, true);
    makeGlobalSmp("mirror_linear_sampler_SceneColorTexture", VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT, false);
}

void EffectRenderer::createCharacterPipelines(VkRenderPass shadowPass, VkRenderPass gbufferPass, VkRenderPass scenePass) {
    std::array<VkDescriptorSetLayoutBinding, 13> bindings{{
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {4, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {5, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {6, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {7, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {8, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {9, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {10, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {11, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr},
        {12, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}
    }};
    VkDescriptorSetLayoutCreateInfo dsl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0,
        static_cast<std::uint32_t>(bindings.size()), bindings.data()};
    if (vkCreateDescriptorSetLayout(device_.device(), &dsl, nullptr, &charSetLayout_) != VK_SUCCESS) {
        throw std::runtime_error("Failed creating character descriptor set layout");
    }
    VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &charSetLayout_, 0, nullptr};
    if (vkCreatePipelineLayout(device_.device(), &pli, nullptr, &charPipeLayout_) != VK_SUCCESS) {
        throw std::runtime_error("Failed creating character pipeline layout");
    }

    auto loadMod = [&](const char* fileName) -> VkShaderModule {
        std::vector<std::uint32_t> words;
        std::string err;
        if (!VkShaderCache::loadSpirvFile(std::filesystem::path(EFFECT_VIEWER_SHADER_DIR) / fileName, words, err)) {
            throw std::runtime_error(err);
        }
        return makeShaderModule(device_.device(), words);
    };

    VkShaderModule charSkinVs = loadMod("character_skin.vert.spv");
    VkShaderModule charSkinFs = loadMod("character_skin.frag.spv");
    VkShaderModule charGBufFs = loadMod("character_gbuffer.frag.spv");
    VkShaderModule charFwdFs  = loadMod("character_forward.frag.spv");
    VkShaderModule charOutVs  = loadMod("character_outline.vert.spv");
    VkShaderModule charOutFs  = loadMod("character_outline.frag.spv");
    VkShaderModule charTransFs = loadMod("character_transparent.frag.spv");
    VkShaderModule charShadVs = loadMod("character_shadow.vert.spv");
    VkShaderModule charShadFs = loadMod("character_shadow.frag.spv");

    VkVertexInputBindingDescription vBind{0, sizeof(SkinnedVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    std::array<VkVertexInputAttributeDescription, 7> attrs{{
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SkinnedVertex, pos)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SkinnedVertex, normal)},
        {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(SkinnedVertex, uv)},
        {3, 0, VK_FORMAT_R32G32B32A32_UINT, offsetof(SkinnedVertex, boneIndices)},
        {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(SkinnedVertex, boneWeights)},
        {5, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(SkinnedVertex, tangent)},
        {6, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(SkinnedVertex, outlineAttr)}
    }};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &vBind;
    vi.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attrs.size());
    vi.pVertexAttributeDescriptions = attrs.data();

    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, nullptr, 0, 1, nullptr, 1, nullptr};
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    std::array<VkDynamicState, 2> dyn{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 2, dyn.data()};

    // blendMode: 0=Opaque, 1=Alpha(SRC_ALPHA, ONE_MINUS_SRC_ALPHA), 2=Additive(SRC_ALPHA, ONE)
    auto buildPipe = [&](VkRenderPass rp, VkShaderModule vsMod, VkShaderModule fsMod,
                         VkPrimitiveTopology topo, VkPolygonMode poly, VkCullModeFlags cull,
                         std::uint32_t colorCount, VkColorComponentFlags colorMask,
                         bool depthTest, bool depthWrite, int transBlend, VkPipeline& outPipe,
                         bool writeMotionInScene = false, VkCompareOp depthOp = VK_COMPARE_OP_GREATER_OR_EQUAL) {
        std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = vsMod; stages[0].pName = "main";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = fsMod; stages[1].pName = "main";

        VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0, topo, VK_FALSE};
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        rs.polygonMode = poly;
        rs.cullMode = cull;
        rs.frontFace = VK_FRONT_FACE_CLOCKWISE;
        rs.lineWidth = 1.0f;
        VkPipelineDepthStencilStateCreateInfo dss{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        dss.depthTestEnable = depthTest ? VK_TRUE : VK_FALSE;
        dss.depthWriteEnable = depthWrite ? VK_TRUE : VK_FALSE;
        dss.depthCompareOp = depthOp;

        std::array<VkPipelineColorBlendAttachmentState, 5> cbas{};
        for (std::uint32_t i = 0; i < colorCount; ++i) {
            cbas[i].blendEnable = (transBlend != 0 && i == 0) ? VK_TRUE : VK_FALSE;
            if (transBlend == 1 && i == 0) {
                cbas[i].srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
                cbas[i].dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
                cbas[i].colorBlendOp = VK_BLEND_OP_ADD;
                cbas[i].srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
                cbas[i].dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
                cbas[i].alphaBlendOp = VK_BLEND_OP_ADD;
            } else if (transBlend == 2 && i == 0) {
                cbas[i].srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
                cbas[i].dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
                cbas[i].colorBlendOp = VK_BLEND_OP_ADD;
                cbas[i].srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
                cbas[i].dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
                cbas[i].alphaBlendOp = VK_BLEND_OP_ADD;
            }
            cbas[i].colorWriteMask = (rp == scenePass && i > 0 && !writeMotionInScene) ? 0u : colorMask;
        }
        VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            nullptr, 0, VK_FALSE, VK_LOGIC_OP_COPY, colorCount, colorCount > 0 ? cbas.data() : nullptr};

        VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        pci.stageCount = 2; pci.pStages = stages.data();
        pci.pVertexInputState = &vi; pci.pInputAssemblyState = &ia;
        pci.pViewportState = &vp; pci.pRasterizationState = &rs;
        pci.pMultisampleState = &ms; pci.pDepthStencilState = &dss;
        pci.pColorBlendState = &cb; pci.pDynamicState = &ds;
        pci.layout = charPipeLayout_; pci.renderPass = rp; pci.subpass = 0;
        if (vkCreateGraphicsPipelines(device_.device(), VK_NULL_HANDLE, 1, &pci, nullptr, &outPipe) != VK_SUCCESS) {
            throw std::runtime_error("Failed creating character pipeline variant");
        }
    };

    const VkColorComponentFlags kAllRgba = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                           VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    buildPipe(shadowPass,  charShadVs, charShadFs, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE,      0, 0,        true,  true,  0, charShadowPipeline_);
    buildPipe(gbufferPass, charSkinVs, charGBufFs, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE,      5, kAllRgba, true,  true,  0, charLitCullNonePipeline_);
    buildPipe(gbufferPass, charSkinVs, charGBufFs, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_FRONT_BIT, 5, kAllRgba, true,  true,  0, charLitCullFrontPipeline_);
    buildPipe(gbufferPass, charSkinVs, charGBufFs, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_BACK_BIT,  5, kAllRgba, true,  true,  0, charLitCullBackPipeline_);
    buildPipe(gbufferPass, charSkinVs, charGBufFs, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_LINE, VK_CULL_MODE_NONE,      5, kAllRgba, true,  true,  0, charWirePipeline_);
    buildPipe(gbufferPass, charSkinVs, charGBufFs, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE,      5, 0,        true,  true,  0, charDepthOnlyPipeline_);
    buildPipe(scenePass,   charSkinVs, charSkinFs, VK_PRIMITIVE_TOPOLOGY_LINE_LIST,     VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE,      2, kAllRgba, false, false, 0, charLinePipeline_);
    buildPipe(scenePass,   charSkinVs, charSkinFs, VK_PRIMITIVE_TOPOLOGY_LINE_LIST,     VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE,      2, kAllRgba, true,  false, 0, charAxisPipeline_);
    buildPipe(scenePass,   charSkinVs, charFwdFs,  VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE,      2, kAllRgba, true,  false, 0, charFwdCullNonePipeline_, true);
    buildPipe(scenePass,   charSkinVs, charFwdFs,  VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_FRONT_BIT, 2, kAllRgba, true,  false, 0, charFwdCullFrontPipeline_, true);
    buildPipe(scenePass,   charSkinVs, charFwdFs,  VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_BACK_BIT,  2, kAllRgba, true,  false, 0, charFwdCullBackPipeline_, true);
    buildPipe(scenePass,   charOutVs,  charOutFs,  VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_FRONT_BIT, 2, kAllRgba, true,  true,  0, charOutlineDepthWritePipeline_, true, VK_COMPARE_OP_GREATER);
    buildPipe(scenePass,   charOutVs,  charOutFs,  VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_FRONT_BIT, 2, kAllRgba, true,  false, 0, charOutlineNoDepthWritePipeline_, true, VK_COMPARE_OP_GREATER);
    buildPipe(scenePass,   charSkinVs, charTransFs, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE,     2, kAllRgba, true,  false, 1, charTransAlphaCullNonePipeline_);
    buildPipe(scenePass,   charSkinVs, charTransFs, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_BACK_BIT, 2, kAllRgba, true,  false, 1, charTransAlphaCullBackPipeline_);
    buildPipe(scenePass,   charSkinVs, charTransFs, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE,     2, kAllRgba, true,  false, 2, charTransAddCullNonePipeline_);

    for (VkShaderModule m : {charSkinVs, charSkinFs, charGBufFs, charFwdFs, charOutVs, charOutFs, charTransFs, charShadVs, charShadFs}) {
        vkDestroyShaderModule(device_.device(), m, nullptr);
    }
}

void EffectRenderer::PackageGpuBundle::destroy(VkDevice dev) {
    for (auto& ms : materialStates) ms.destroy(dev);
    materialStates.clear();
    meshes.clear();
    textures.clear();
    texIndexById.clear();
    meshIndexById.clear();
    prevVfxDrawWorlds.clear();
    prevVfxPkg = nullptr;
}

void EffectRenderer::clearSkinnedModelGpu(SkinnedModelGpu& dst) {
    device_.waitIdle();
    dst.meshes.clear();
    dst.textures.clear();
    dst.texByRelPath.clear();
    dst.prevMeshBones.clear();
    dst.prevModel = nullptr;
    dst.hasPrevPose = false;
}

void EffectRenderer::uploadSkinnedModelGpu(const CharacterModel& srcModel, SkinnedModelGpu& dst) {
    clearSkinnedModelGpu(dst);
    if (!srcModel.valid()) return;

    dst.textures.resize(srcModel.textures.size());
    for (std::size_t i = 0; i < srcModel.textures.size(); ++i) {
        const auto& src = srcModel.textures[i];
        TextureAsset ta;
        ta.width = static_cast<std::int32_t>(src.width);
        ta.height = static_cast<std::int32_t>(src.height);
        ta.textureFormat = 4; // RGBA32
        ta.colorSpace = src.colorSpace; // 1=sRGB, 0=Linear UNORM
        ta.filterMode = 1;
        ta.wrapU = src.wrapMode;
        ta.wrapV = src.wrapMode;
        ta.payload = src.rgba8;
        if (!dst.textures[i].upload(device_, ta)) {
            (void)dst.textures[i].uploadSolidRgba8(device_, 255, 255, 255, 255, 2);
        }
        dst.texByRelPath[src.relPath] = i;
    }

    dst.meshes.resize(srcModel.meshes.size());
    for (std::size_t i = 0; i < srcModel.meshes.size(); ++i) {
        const auto& m = srcModel.meshes[i];
        if (m.vertices.empty() || m.indices.empty()) continue;
        dst.meshes[i].vertexBuffer.createWithStaging(
            device_, m.vertices.data(), m.vertices.size() * sizeof(SkinnedVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        dst.meshes[i].indexBuffer.createWithStaging(
            device_, m.indices.data(), m.indices.size() * sizeof(std::uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
        dst.meshes[i].submeshes = m.submeshes;
        dst.meshes[i].lodLevel = m.lodLevel;
        dst.meshes[i].totalIndices = static_cast<std::uint32_t>(m.indices.size());
    }
}

void EffectRenderer::buildSkinnedBoneSsbos(
    std::uint32_t frameSlot,
    const CharacterModel& model,
    const CharacterPoseResult& pose,
    const glm::mat4& rootMat,
    SkinnedModelGpu& gpu,
    std::vector<VkDescriptorBufferInfo>& outSsbos) {
    const bool resetPrev = !gpu.hasPrevPose || (gpu.prevModel != &model) ||
                           (gpu.prevMeshBones.size() != model.meshes.size());
    if (resetPrev) {
        gpu.prevMeshBones.assign(model.meshes.size(), {});
    }
    outSsbos.assign(model.meshes.size(), {});
    for (std::size_t mi = 0; mi < gpu.meshes.size() && mi < model.meshes.size(); ++mi) {
        const auto& gpuM = gpu.meshes[mi];
        const auto& cpuM = model.meshes[mi];
        if (!cpuM.visible || gpuM.totalIndices == 0) continue;
        if (model.lodFilter >= 0 && gpuM.lodLevel >= 0 && gpuM.lodLevel != model.lodFilter) continue;

        CharBonesSSBO ssbo{};
        const std::size_t bCount = std::min<std::size_t>(256u, cpuM.boneMapIndices.size());
        if (bCount == 0) {
            ssbo.bones[0] = rootMat;
        } else {
            for (std::size_t b = 0; b < bCount; ++b) {
                const std::int32_t sb = cpuM.boneMapIndices[b];
                const glm::mat4 boneW = (sb >= 0 && static_cast<std::size_t>(sb) < pose.boneWorldMatrices.size())
                    ? (rootMat * pose.boneWorldMatrices[static_cast<std::size_t>(sb)])
                    : rootMat;
                const glm::mat4 invBind = (b < cpuM.bindPoses.size()) ? cpuM.bindPoses[b] : glm::mat4(1.0f);
                ssbo.bones[b] = boneW * invBind;
            }
        }
        ssbo.prevBones = resetPrev ? ssbo.bones : gpu.prevMeshBones[mi];
        gpu.prevMeshBones[mi] = ssbo.bones;

        const auto sSlice = arena_.allocate(frameSlot, &ssbo, sizeof(ssbo));
        if (sSlice.buffer != VK_NULL_HANDLE) {
            outSsbos[mi] = {sSlice.buffer, sSlice.offset, sizeof(CharBonesSSBO)};
        }
    }
    gpu.prevModel = &model;
    gpu.hasPrevPose = true;
}

void EffectRenderer::clearCharacterResources() {
    clearSkinnedModelGpu(charGpu_);
    cachedHeadBoneIndex_ = -1;
    cachedHeadCharModel_ = nullptr;
    cachedHeadRestInvRot_ = glm::mat3(1.0f);
    lastCharPose_ = CharacterPoseResult{};
}

void EffectRenderer::loadCharacterResources(const CharacterModel& charModel) {
    uploadSkinnedModelGpu(charModel, charGpu_);
    cachedHeadBoneIndex_ = -1;
    cachedHeadCharModel_ = nullptr;
    cachedHeadRestInvRot_ = glm::mat3(1.0f);
}

void EffectRenderer::clearWeaponResources() {
    clearSkinnedModelGpu(weaponGpu_);
}

void EffectRenderer::loadWeaponResources(const CharacterModel& weaponModel) {
    uploadSkinnedModelGpu(weaponModel, weaponGpu_);
}

void EffectRenderer::drawDebugLineSegments(
    VkCommandBuffer cmd,
    std::uint32_t frameSlot,
    const Camera& camera,
    VkExtent2D extent,
    const std::vector<SkinnedVertex>& verts,
    const glm::vec4& color,
    bool depthTested) {
    if (verts.empty() || charLinePipeline_ == VK_NULL_HANDLE) return;
    const glm::mat4 vp = (currJitViewProj_[3][3] != 0.0f)
        ? currJitViewProj_
        : camera.cameraRelativeViewProj(static_cast<float>(extent.width) / static_cast<float>(std::max<std::uint32_t>(1, extent.height)));
    const glm::vec4 camPos4(camera.position(), 1.0f);
    const auto vSlice = arena_.allocate(frameSlot, verts.data(), verts.size() * sizeof(SkinnedVertex));
    if (vSlice.buffer == VK_NULL_HANDLE) return;

    CharDrawUBO ubo{};
    ubo.viewProj = vp;
    ubo.unjitteredViewProj = vp;
    ubo.prevUnjitteredViewProj = vp;
    ubo.camPos = camPos4;
    ubo.prevCamPos = camPos4;
    ubo.tintColor = color;
    ubo.params = glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
    const auto uSlice = arena_.allocate(frameSlot, &ubo, sizeof(ubo));
    if (uSlice.buffer == VK_NULL_HANDLE) return;

    const glm::mat4 ident[2] = {glm::mat4(1.0f), glm::mat4(1.0f)};
    const auto sSlice = arena_.allocate(frameSlot, ident, sizeof(ident));
    if (sSlice.buffer == VK_NULL_HANDLE) return;

    VkDescriptorSet set0 = allocateSet(frameSlot, charSetLayout_);
    VkDescriptorBufferInfo bi{uSlice.buffer, uSlice.offset, sizeof(CharDrawUBO)};
    VkDescriptorBufferInfo sbi{sSlice.buffer, sSlice.offset, sizeof(CharBonesSSBO)};
    VkDescriptorImageInfo iiBase{dummyWhite2D_.sampler, dummyWhite2D_.image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo iiNorm{dummyFlatNormal2D_.sampler, dummyFlatNormal2D_.image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo iiBlk{dummyBlack2D_.sampler, dummyBlack2D_.image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    std::array<VkWriteDescriptorSet, 12> w{};
    w[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bi, nullptr};
    w[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 1, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 2, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiNorm, nullptr, nullptr};
    w[3] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 3, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBlk, nullptr, nullptr};
    w[4] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 4, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBlk, nullptr, nullptr};
    w[5] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 5, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[6] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 6, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBlk, nullptr, nullptr};
    w[7] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 7, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBlk, nullptr, nullptr};
    w[8] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 8, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[9] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 9, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[10] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 10, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[11] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 11, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &sbi, nullptr};
    vkUpdateDescriptorSets(device_.device(), static_cast<std::uint32_t>(w.size()), w.data(), 0, nullptr);

    const VkPipeline linePipe = (depthTested && charAxisPipeline_ != VK_NULL_HANDLE) ? charAxisPipeline_ : charLinePipeline_;
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, linePipe);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, charPipeLayout_, 0, 1, &set0, 0, nullptr);
    const VkDeviceSize off = vSlice.offset;
    vkCmdBindVertexBuffers(cmd, 0, 1, &vSlice.buffer, &off);
    vkCmdDraw(cmd, static_cast<std::uint32_t>(verts.size()), 1, 0, 0);
    stats_.drawCalls++;
}

void EffectRenderer::drawGroundDepth(
    VkCommandBuffer cmd,
    std::uint32_t frameSlot,
    const glm::mat4& viewProj,
    const glm::vec3& camPos) {
    if (charDepthOnlyPipeline_ == VK_NULL_HANDLE ||
        groundQuadVbo_.handle() == VK_NULL_HANDLE ||
        groundQuadIbo_.handle() == VK_NULL_HANDLE) {
        return;
    }

    CharDrawUBO ubo{};
    ubo.viewProj = viewProj;
    ubo.unjitteredViewProj = viewProj;
    ubo.prevUnjitteredViewProj = viewProj;
    ubo.camPos = glm::vec4(camPos, 1.0f);
    ubo.prevCamPos = glm::vec4(camPos, 1.0f);
    ubo.params = glm::vec4(2.0f, 0.0f, 0.0f, 1.0f);
    const auto uSlice = arena_.allocate(frameSlot, &ubo, sizeof(ubo));
    if (uSlice.buffer == VK_NULL_HANDLE) return;

    const glm::mat4 ident[2] = {glm::mat4(1.0f), glm::mat4(1.0f)};
    const auto sSlice = arena_.allocate(frameSlot, ident, sizeof(ident));
    if (sSlice.buffer == VK_NULL_HANDLE) return;

    VkDescriptorSet set0 = allocateSet(frameSlot, charSetLayout_);
    VkDescriptorBufferInfo bi{uSlice.buffer, uSlice.offset, sizeof(CharDrawUBO)};
    VkDescriptorBufferInfo sbi{sSlice.buffer, sSlice.offset, sizeof(CharBonesSSBO)};
    VkDescriptorImageInfo iiBase{dummyWhite2D_.sampler, dummyWhite2D_.image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo iiBlk{dummyBlack2D_.sampler, dummyBlack2D_.image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    std::array<VkWriteDescriptorSet, 12> w{};
    w[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bi, nullptr};
    w[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 1, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 2, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[3] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 3, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBlk, nullptr, nullptr};
    w[4] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 4, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBlk, nullptr, nullptr};
    w[5] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 5, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[6] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 6, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBlk, nullptr, nullptr};
    w[7] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 7, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBlk, nullptr, nullptr};
    w[8] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 8, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[9] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 9, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[10] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 10, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
    w[11] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 11, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &sbi, nullptr};
    vkUpdateDescriptorSets(device_.device(), static_cast<std::uint32_t>(w.size()), w.data(), 0, nullptr);

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, charDepthOnlyPipeline_);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, charPipeLayout_, 0, 1, &set0, 0, nullptr);
    const VkDeviceSize off = 0;
    const VkBuffer vb = groundQuadVbo_.handle();
    vkCmdBindVertexBuffers(cmd, 0, 1, &vb, &off);
    vkCmdBindIndexBuffer(cmd, groundQuadIbo_.handle(), 0, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(cmd, 6, 1, 0, 0, 0);
    stats_.drawCalls++;
}

void EffectRenderer::drawWorldAxes(
    VkCommandBuffer cmd,
    std::uint32_t frameSlot,
    const Camera& camera,
    VkExtent2D extent) {
    auto addArrow = [&](const glm::vec3& axis, const glm::vec3& sideA, const glm::vec3& sideB, const glm::vec4& col) {
        constexpr float L = 0.55f;
        constexpr float H = 0.07f;
        constexpr float R = 0.024f;
        const glm::vec3 o(0.0f, 0.004f, 0.0f);
        const glm::vec3 tip = o + axis * L;
        const glm::vec3 base = o + axis * (L - H);
        std::vector<SkinnedVertex> verts;
        auto seg = [&](const glm::vec3& a, const glm::vec3& b) {
            SkinnedVertex va{}, vb{};
            va.pos = a;
            vb.pos = b;
            verts.push_back(va);
            verts.push_back(vb);
        };
        seg(o, tip);
        seg(tip, base + sideA * R);
        seg(tip, base - sideA * R);
        seg(tip, base + sideB * R);
        seg(tip, base - sideB * R);
        drawDebugLineSegments(cmd, frameSlot, camera, extent, verts, col, true);
    };
    addArrow({1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.86f, 0.24f, 0.24f, 1.0f});
    addArrow({0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.24f, 0.84f, 0.34f, 1.0f});
    addArrow({0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.26f, 0.50f, 0.92f, 1.0f});
}

void EffectRenderer::drawDebugGizmos(
    VkCommandBuffer cmd,
    std::uint32_t frameSlot,
    const Camera& camera,
    VkExtent2D extent,
    const EffectPackage& pkg,
    const glm::mat4& mountRootMat,
    std::int32_t selectedNodeIndex,
    bool showBoundsGizmo,
    bool showShapeGizmo) {
    auto pushLine = [](std::vector<SkinnedVertex>& out, const glm::vec3& a, const glm::vec3& b) {
        SkinnedVertex va{}, vb{};
        va.pos = a;
        vb.pos = b;
        out.push_back(va);
        out.push_back(vb);
    };
    auto pushBox = [&](std::vector<SkinnedVertex>& out, const glm::mat4& xform, const glm::vec3& mn, const glm::vec3& mx) {
        const glm::vec3 c[8] = {
            glm::vec3(xform * glm::vec4(mn.x, mn.y, mn.z, 1.0f)),
            glm::vec3(xform * glm::vec4(mx.x, mn.y, mn.z, 1.0f)),
            glm::vec3(xform * glm::vec4(mx.x, mx.y, mn.z, 1.0f)),
            glm::vec3(xform * glm::vec4(mn.x, mx.y, mn.z, 1.0f)),
            glm::vec3(xform * glm::vec4(mn.x, mn.y, mx.z, 1.0f)),
            glm::vec3(xform * glm::vec4(mx.x, mn.y, mx.z, 1.0f)),
            glm::vec3(xform * glm::vec4(mx.x, mx.y, mx.z, 1.0f)),
            glm::vec3(xform * glm::vec4(mn.x, mx.y, mx.z, 1.0f)),
        };
        const int e[12][2] = {{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
        for (const auto& edge : e) pushLine(out, c[edge[0]], c[edge[1]]);
    };
    auto pushArc = [&](std::vector<SkinnedVertex>& out, const glm::mat4& xform, const glm::vec3& center,
                       float r, float arcDeg, int axisMode /*0=XY,1=XZ,2=YZ*/) {
        constexpr int kSegs = 28;
        const float maxRad = glm::radians(std::clamp(arcDeg, 1.0f, 360.0f));
        for (int i = 0; i < kSegs; ++i) {
            const float t0 = maxRad * static_cast<float>(i) / static_cast<float>(kSegs);
            const float t1 = maxRad * static_cast<float>(i + 1) / static_cast<float>(kSegs);
            auto pt = [&](float th) -> glm::vec3 {
                if (axisMode == 0) return center + glm::vec3(std::cos(th) * r, std::sin(th) * r, 0.0f);
                if (axisMode == 1) return center + glm::vec3(std::cos(th) * r, 0.0f, std::sin(th) * r);
                return center + glm::vec3(0.0f, std::cos(th) * r, std::sin(th) * r);
            };
            pushLine(out, glm::vec3(xform * glm::vec4(pt(t0), 1.0f)), glm::vec3(xform * glm::vec4(pt(t1), 1.0f)));
        }
    };

    if (showBoundsGizmo && pkg.effectSetting.present) {
        std::vector<SkinnedVertex> bboxLines;
        bboxLines.reserve(24);
        pushBox(bboxLines, mountRootMat, pkg.effectSetting.bboxMin, pkg.effectSetting.bboxMax);
        drawDebugLineSegments(cmd, frameSlot, camera, extent, bboxLines, glm::vec4(1.0f, 0.72f, 0.20f, 1.0f));
    }

    if (showShapeGizmo) {
        std::vector<SkinnedVertex> shapeLines;
        for (std::size_t ni = 0; ni < pkg.nodes.size(); ++ni) {
            if (selectedNodeIndex >= 0 && static_cast<std::size_t>(selectedNodeIndex) != ni) continue;
            const auto& node = pkg.nodes[ni];
            if (!node.hasParticleSystem || !node.particleSystem.shape.enabled) continue;
            if (selectedNodeIndex < 0 && !pkg.isNodeEffectiveVisible(static_cast<std::int32_t>(ni))) continue;

            const auto& sh = node.particleSystem.shape;
            const glm::mat4 nw = (ni < primaryBundle_.lastPkgPose.worldMatrices.size()) ? primaryBundle_.lastPkgPose.worldMatrices[ni] : node.worldMatrix;
            const glm::vec3 rRad = glm::radians(sh.rotationDeg);
            const glm::mat4 shapeRot =
                glm::rotate(glm::mat4(1.0f), rRad.y, glm::vec3(0.0f, 1.0f, 0.0f)) *
                glm::rotate(glm::mat4(1.0f), rRad.x, glm::vec3(1.0f, 0.0f, 0.0f)) *
                glm::rotate(glm::mat4(1.0f), rRad.z, glm::vec3(0.0f, 0.0f, 1.0f));
            const glm::mat4 shapeM = nw * glm::translate(glm::mat4(1.0f), sh.position) * shapeRot * glm::scale(glm::mat4(1.0f), sh.scale);

            if (sh.type == 0 || sh.type == 2) { // Sphere / Hemisphere
                pushArc(shapeLines, shapeM, glm::vec3(0.0f), sh.radius, sh.arcDeg, 0);
                pushArc(shapeLines, shapeM, glm::vec3(0.0f), sh.radius, sh.arcDeg, 1);
                pushArc(shapeLines, shapeM, glm::vec3(0.0f), sh.radius, sh.arcDeg, 2);
            } else if (sh.type == 4 || sh.type == 8 || sh.type == 7) { // Cone / ConeVolume / ConeShell
                const float rTop = sh.radius + sh.length * std::tan(glm::radians(std::clamp(sh.angleDeg, 0.0f, 89.0f)));
                pushArc(shapeLines, shapeM, glm::vec3(0.0f), sh.radius, sh.arcDeg, 0);
                pushArc(shapeLines, shapeM, glm::vec3(0.0f, 0.0f, sh.length), rTop, sh.arcDeg, 0);
                for (int k = 0; k < 4; ++k) {
                    const float a = static_cast<float>(k) * 1.5707963f;
                    pushLine(shapeLines,
                             glm::vec3(shapeM * glm::vec4(std::cos(a) * sh.radius, std::sin(a) * sh.radius, 0.0f, 1.0f)),
                             glm::vec3(shapeM * glm::vec4(std::cos(a) * rTop, std::sin(a) * rTop, sh.length, 1.0f)));
                }
            } else if (sh.type == 10 || sh.type == 11) { // Circle / CircleEdge
                pushArc(shapeLines, shapeM, glm::vec3(0.0f), sh.radius, sh.arcDeg, 0);
            } else if (sh.type == 12) { // SingleSidedEdge
                pushLine(shapeLines,
                         glm::vec3(shapeM * glm::vec4(-sh.radius, 0.0f, 0.0f, 1.0f)),
                         glm::vec3(shapeM * glm::vec4(sh.radius, 0.0f, 0.0f, 1.0f)));
            } else { // Box / BoxShell / default
                pushBox(shapeLines, shapeM, glm::vec3(-0.5f), glm::vec3(0.5f));
            }
        }
        drawDebugLineSegments(cmd, frameSlot, camera, extent, shapeLines, glm::vec4(0.24f, 0.92f, 0.44f, 1.0f));
    }
}

void EffectRenderer::drawCharacterGeometry(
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
    const CharacterPoseResult&,
    const std::vector<VkDescriptorBufferInfo>& meshBoneSsbos,
    const glm::vec3& headForward,
    const glm::vec3& headRight,
    bool drawTransparentPass,
    bool wireframe,
    VkPipeline forcedOverride,
    bool drawOpaqueForwardPass,
    bool drawOutlinePass,
    VkImageView shadowView) {
    if (!charModel.visible) return;
    if (drawTransparentPass && charModel.shadingMode == 2) return;
    if (drawOutlinePass && (charModel.shadingMode >= 2 || wireframe)) return;

    const glm::vec4 camPos4(camPos, 1.0f);
    const glm::vec4 prevCamPos4(prevCamPos, 1.0f);
    const float wF = static_cast<float>(std::max<std::uint32_t>(1u, extent.width));
    const float hF = static_cast<float>(std::max<std::uint32_t>(1u, extent.height));

    VkPipeline boundPipe = VK_NULL_HANDLE;
    auto bindPipe = [&](VkPipeline p) {
        if (p != VK_NULL_HANDLE && p != boundPipe) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
            boundPipe = p;
        }
    };
    auto lookupTex = [&](const std::string& rel, const UploadedTexture& fallback, bool& outFound) -> const UploadedTexture* {
        outFound = false;
        if (!rel.empty()) {
            if (auto it = modelGpu.texByRelPath.find(rel); it != modelGpu.texByRelPath.end() && it->second < modelGpu.textures.size()) {
                outFound = true;
                return &modelGpu.textures[it->second];
            }
        }
        return &fallback;
    };

    for (std::size_t mi = 0; mi < modelGpu.meshes.size() && mi < charModel.meshes.size(); ++mi) {
        const auto& gpuM = modelGpu.meshes[mi];
        const auto& cpuM = charModel.meshes[mi];
        if (!cpuM.visible || gpuM.totalIndices == 0) continue;
        if (charModel.lodFilter >= 0 && gpuM.lodLevel >= 0 && gpuM.lodLevel != charModel.lodFilter) continue;
        if (mi >= meshBoneSsbos.size() || meshBoneSsbos[mi].buffer == VK_NULL_HANDLE) continue;

        const std::size_t effectiveBones = std::max<std::size_t>(1u, std::min<std::size_t>(256u, cpuM.boneMapIndices.size()));
        CharDrawUBO ubo{};
        ubo.viewProj = viewProj;
        ubo.unjitteredViewProj = unjViewProj;
        ubo.prevUnjitteredViewProj = prevUnjViewProj;
        ubo.shadowViewProj = shadowViewProj;
        ubo.camPos = camPos4;
        ubo.prevCamPos = prevCamPos4;
        ubo.viewportParams = glm::vec4(1.0f / wF, 1.0f / hF, wF / hF, halfFovYRad);
        ubo.headDirForward = glm::vec4(headForward, 0.0f);
        ubo.headDirRight = glm::vec4(headRight, 0.0f);

        const VkDeviceSize vOff = 0;
        const VkBuffer vb = gpuM.vertexBuffer.handle();
        vkCmdBindVertexBuffers(cmd, 0, 1, &vb, &vOff);
        vkCmdBindIndexBuffer(cmd, gpuM.indexBuffer.handle(), 0, VK_INDEX_TYPE_UINT32);

        auto hasTokenIc = [](const std::string& s, const char* needle) -> bool {
            const std::size_t nLen = std::strlen(needle);
            if (nLen == 0 || s.size() < nLen) return false;
            for (std::size_t i = 0; i + nLen <= s.size(); ++i) {
                bool eq = true;
                for (std::size_t j = 0; j < nLen; ++j) {
                    if (std::tolower(static_cast<unsigned char>(s[i + j])) != needle[j]) {
                        eq = false;
                        break;
                    }
                }
                if (eq) return true;
            }
            return false;
        };

        auto drawSub = [&](const CharSubmesh& sm) {
            if (sm.indexCount == 0) return;
            const bool isTrans = sm.isTransparent();
            if (isTrans != drawTransparentPass) return;
            if (drawOutlinePass && !sm.enableOutline) return;

            VkPipeline targetPipe = forcedOverride;
            if (targetPipe == VK_NULL_HANDLE) {
                if (drawOutlinePass) {
                    targetPipe = (sm.outlineOffsetZ > 0.001f)
                        ? charOutlineDepthWritePipeline_
                        : charOutlineNoDepthWritePipeline_;
                } else if (drawTransparentPass) {
                    if (sm.isVfxShell || sm.blendMode == 1) {
                        targetPipe = charTransAddCullNonePipeline_;
                    } else if (sm.cullMode == 0) {
                        targetPipe = charTransAlphaCullNonePipeline_;
                    } else {
                        targetPipe = charTransAlphaCullBackPipeline_;
                    }
                } else if (drawOpaqueForwardPass) {
                    if (sm.cullMode == 0) targetPipe = charFwdCullNonePipeline_;
                    else if (sm.cullMode == 1) targetPipe = charFwdCullFrontPipeline_;
                    else targetPipe = charFwdCullBackPipeline_;
                } else if (charModel.shadingMode == 2) {
                    targetPipe = charDepthOnlyPipeline_;
                } else if (wireframe) {
                    targetPipe = charWirePipeline_;
                } else {
                    if (sm.cullMode == 0) targetPipe = charLitCullNonePipeline_;
                    else if (sm.cullMode == 1) targetPipe = charLitCullFrontPipeline_;
                    else targetPipe = charLitCullBackPipeline_;
                }
            }
            if (targetPipe == VK_NULL_HANDLE) return;
            bindPipe(targetPipe);

            bool hasBase = false, hasBump = false, hasMetal = false, hasEmis = false, hasRamp = false;
            bool hasShadowLut = false, hasSpecRamp = false, hasOutlineMask = false, hasSdf = false;
            const UploadedTexture* texBase = lookupTex(sm.diffuseTexRelPath, dummyWhite2D_, hasBase);
            const UploadedTexture* texBump = lookupTex(sm.normalTexRelPath, dummyFlatNormal2D_, hasBump);
            const UploadedTexture* texMetal = lookupTex(sm.metallicTexRelPath, dummyBlack2D_, hasMetal);
            const UploadedTexture* texEmis = lookupTex(sm.emissionTexRelPath, dummyBlack2D_, hasEmis);
            const UploadedTexture* texRamp = lookupTex(sm.rampTexRelPath, dummyWhite2D_, hasRamp);
            const UploadedTexture* texLut = lookupTex(sm.shadowLutTexRelPath, dummyBlack2D_, hasShadowLut);
            const UploadedTexture* texSpecRamp = lookupTex(sm.specRampTexRelPath, dummyWhite2D_, hasSpecRamp);
            const UploadedTexture* texOutlineMask = lookupTex(sm.outlineMaskTexRelPath, dummyWhite2D_, hasOutlineMask);
            const UploadedTexture* texSdf = lookupTex(sm.sdfLightmapTexRelPath, dummyWhite2D_, hasSdf);

            const bool cutoutMat = sm.alphaClip ||
                                   (sm.materialName.find("hairt") != std::string::npos && !isTrans);
            const float texMode = !hasBase ? 0.0f : (cutoutMat ? 2.0f : 1.0f);
            float specialMode = 0.0f;
            if (sm.isVfxShell) specialMode = 2.0f;
            else if (sm.isHairShadow) specialMode = 1.0f;
            else if (sm.useEmission && hasEmis) specialMode = 3.0f;

            const bool isHair = hasTokenIc(sm.materialName, "hair");
            const bool isSkin = hasTokenIc(sm.materialName, "body") ||
                                hasTokenIc(sm.materialName, "face") ||
                                hasTokenIc(sm.materialName, "skin");

            ubo.tintColor = sm.baseColor;
            ubo.params = glm::vec4(static_cast<float>(charModel.shadingMode),
                                   texMode,
                                   0.0f,
                                   static_cast<float>(effectiveBones));
            ubo.emissiveColor = glm::vec4(glm::vec3(sm.emissionColor), sm.alphaMultiplier);
            ubo.matParams = glm::vec4(sm.metallic, sm.smoothness, sm.bumpScale,
                                      sm.alphaClip ? sm.alphaClipThreshold : 0.28f);
            ubo.matFlags = glm::vec4(hasBump ? 1.0f : 0.0f,
                                     hasMetal ? 1.0f : 0.0f,
                                     sm.useGrayAsAlpha ? 1.0f : 0.0f,
                                     specialMode);
            ubo.lightDir = glm::vec4(activeEnv_.sunDirection(),
                                     1.0f / static_cast<float>(ViewportTarget::kShadowSize));
            ubo.sunColorIntensity = glm::vec4(activeEnv_.sunColor, activeEnv_.sunIntensity);
            ubo.ambientColorIbl = glm::vec4(activeEnv_.ambientColor * activeEnv_.ambientIntensity, activeEnv_.iblIntensity);
            ubo.skyHorizonShadow = glm::vec4(activeEnv_.skyHorizonColor, activeEnv_.shadowStrength);
            ubo.fogColorDensity = glm::vec4(activeEnv_.fogColor, activeEnv_.fogEnabled ? activeEnv_.fogDensity : 0.0f);
            ubo.fogParams = glm::vec4(activeEnv_.fogStartDist, activeEnv_.iblReflectionStrength, 0.0f, 0.0f);
            ubo.auxFlags = glm::vec4(hasRamp ? 1.0f : 0.0f,
                                     isHair ? 1.0f : 0.0f,
                                     isSkin ? 1.0f : 0.0f,
                                     (sm.useShadowLutTex && hasShadowLut) ? 1.0f : 0.0f);
            ubo.auxFlags2 = glm::vec4((sm.useSpecRampMap && hasSpecRamp) ? 1.0f : 0.0f,
                                      (sm.enableOutlineMask && hasOutlineMask) ? 1.0f : 0.0f,
                                      (sm.useSDFLightmap && hasSdf) ? 1.0f : 0.0f,
                                      sm.outlineAverageNormal ? 1.0f : 0.0f);
            ubo.outlineParams = glm::vec4(sm.outlineWidth, sm.outlineOffsetZ,
                                          sm.outlineColorBrightness, sm.outlineColorSaturation);
            ubo.outlineTint = glm::vec4(glm::vec3(sm.outlineTintColor), sm.outlineTintEnable ? 1.0f : 0.0f);
            ubo.shadowColorParams = glm::vec4(sm.shadowColorBrightness, sm.shadowColorSaturation,
                                              sm.specularIntensity, sm.anisotropyIntensity);

            const auto uSlice = arena_.allocate(frameSlot, &ubo, sizeof(ubo));
            if (uSlice.buffer == VK_NULL_HANDLE) return;

            const auto sIt = globalSamplers_.find("s_point_clamp_sampler");
            const VkSampler shadowSampler = (sIt != globalSamplers_.end()) ? sIt->second : dummyBlack2D_.sampler;
            const bool canBindShadow = (targetPipe != charShadowPipeline_) && (shadowView != VK_NULL_HANDLE);
            const VkDescriptorImageInfo iiShadow{
                canBindShadow ? shadowSampler : dummyBlack2D_.sampler,
                canBindShadow ? shadowView : dummyBlack2D_.image.view(),
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
            };

            VkDescriptorSet set0 = allocateSet(frameSlot, charSetLayout_);
            VkDescriptorBufferInfo bi{uSlice.buffer, uSlice.offset, sizeof(CharDrawUBO)};
            VkDescriptorBufferInfo sbi = meshBoneSsbos[mi];
            VkDescriptorImageInfo iiBase{texBase->sampler, texBase->image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iiBump{texBump->sampler, texBump->image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iiMetal{texMetal->sampler, texMetal->image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iiEmis{texEmis->sampler, texEmis->image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iiRamp{texRamp->sampler, texRamp->image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iiLut{texLut->sampler, texLut->image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iiSpecRamp{texSpecRamp->sampler, texSpecRamp->image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iiOutMask{texOutlineMask->sampler, texOutlineMask->image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iiSdf{texSdf->sampler, texSdf->image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            const UploadedTexture& envTex = (envCubemap_.image.handle() != VK_NULL_HANDLE) ? envCubemap_ : dummyCube_;
            VkDescriptorImageInfo iiEnvCube{envTex.sampler, envTex.image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            std::array<VkWriteDescriptorSet, 13> w{};
            w[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bi, nullptr};
            w[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 1, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBase, nullptr, nullptr};
            w[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 2, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiBump, nullptr, nullptr};
            w[3] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 3, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiMetal, nullptr, nullptr};
            w[4] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 4, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiEmis, nullptr, nullptr};
            w[5] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 5, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiRamp, nullptr, nullptr};
            w[6] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 6, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiShadow, nullptr, nullptr};
            w[7] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 7, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiLut, nullptr, nullptr};
            w[8] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 8, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiSpecRamp, nullptr, nullptr};
            w[9] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 9, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiOutMask, nullptr, nullptr};
            w[10] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 10, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiSdf, nullptr, nullptr};
            w[11] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 11, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &sbi, nullptr};
            w[12] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, 12, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &iiEnvCube, nullptr, nullptr};
            vkUpdateDescriptorSets(device_.device(), static_cast<std::uint32_t>(w.size()), w.data(), 0, nullptr);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, charPipeLayout_, 0, 1, &set0, 0, nullptr);
            vkCmdDrawIndexed(cmd, sm.indexCount, 1, sm.firstIndex, static_cast<std::int32_t>(sm.baseVertex), 0);
            stats_.drawCalls++;
        };

        if (gpuM.submeshes.empty()) {
            CharSubmesh fallbackSub;
            fallbackSub.indexCount = gpuM.totalIndices;
            drawSub(fallbackSub);
        } else {
            for (const auto& sm : gpuM.submeshes) {
                drawSub(sm);
            }
        }
    }
}

void EffectRenderer::drawCharacterSkeletonLines(
    VkCommandBuffer cmd,
    std::uint32_t frameSlot,
    const Camera& camera,
    VkExtent2D extent,
    const CharacterModel& charModel,
    const CharacterPoseResult& pose) {
    if (!charModel.showSkeleton || pose.boneWorldPositions.empty()) return;

    auto drawLineSegments = [&](const std::vector<SkinnedVertex>& verts, const glm::vec4& color) {
        drawDebugLineSegments(cmd, frameSlot, camera, extent, verts, color);
    };

    std::vector<SkinnedVertex> boneSegs;
    boneSegs.reserve(charModel.bones.size() * 2);
    for (std::size_t i = 0; i < charModel.bones.size(); ++i) {
        const std::int32_t p = charModel.bones[i].parentIndex;
        if (p <= 0 || static_cast<std::size_t>(p) >= pose.boneWorldPositions.size()) continue;
        SkinnedVertex a{}, b{};
        a.pos = pose.boneWorldPositions[static_cast<std::size_t>(p)];
        b.pos = pose.boneWorldPositions[i];
        boneSegs.push_back(a);
        boneSegs.push_back(b);
    }
    drawLineSegments(boneSegs, glm::vec4(0.20f, 0.88f, 1.0f, 1.0f));

    if (pose.hasMount) {
        const glm::vec3 o = glm::vec3(pose.mountWorldMatrix[3]);
        const float arm = 0.20f;
        auto makeAxis = [&](const glm::vec3& dir, const glm::vec4& col) {
            SkinnedVertex a{}, b{};
            a.pos = o;
            b.pos = o + glm::normalize(dir) * arm;
            drawLineSegments({a, b}, col);
        };
        makeAxis(glm::vec3(pose.mountWorldMatrix[0]), glm::vec4(1.0f, 0.25f, 0.25f, 1.0f));
        makeAxis(glm::vec3(pose.mountWorldMatrix[1]), glm::vec4(0.25f, 1.0f, 0.35f, 1.0f));
        makeAxis(glm::vec3(pose.mountWorldMatrix[2]), glm::vec4(0.30f, 0.60f, 1.0f, 1.0f));
    }
}

void EffectRenderer::uploadPackageBundle(EffectPackage& pkg, PackageGpuBundle& dst) {
    dst.destroy(device_.device());

    dst.textures.resize(pkg.textures.size());
    for (std::size_t i = 0; i < pkg.textures.size(); ++i) {
        if (!dst.textures[i].upload(device_, pkg.textures[i])) {
            stats_.lastError = "Texture upload failed: " + pkg.textures[i].name;
            (void)dst.textures[i].uploadSolidRgba8(device_, 255, 0, 255, 255, 2);
        }
        dst.texIndexById[pkg.textures[i].identity] = i;
    }

    dst.meshes.resize(pkg.meshes.size());
    for (std::size_t i = 0; i < pkg.meshes.size(); ++i) {
        const auto& m = pkg.meshes[i];
        if (m.vertices.empty() || m.indices.empty()) continue;
        dst.meshes[i].vertexBuffer.createWithStaging(device_, m.vertices.data(), m.vertices.size() * sizeof(VfxVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        dst.meshes[i].indexBuffer.createWithStaging(device_, m.indices.data(), m.indices.size() * sizeof(std::uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
        dst.meshes[i].submeshes = m.submeshes;
        dst.meshes[i].totalIndices = static_cast<std::uint32_t>(m.indices.size());
        dst.meshIndexById[m.identity] = i;
    }

    dst.materialStates.resize(pkg.materials.size());
    for (std::size_t i = 0; i < pkg.materials.size(); ++i) {
        std::string err;
        if (!buildMaterialGpuState(pkg, pkg.materials[i], dst.materialStates[i], err) && !err.empty()) {
            pkg.warnings.push_back(err);
        }
    }
}

void EffectRenderer::loadPackageResources(EffectPackage& pkg) {
    device_.waitIdle();
    for (auto& ms : baselineMaterialStates_) ms.destroy(device_.device());
    baselineMaterialStates_.clear();
    baselineSim_.reset();
    baselinePkgPose_ = EvaluatedPackagePose{};
    lastRenderedPkg_ = nullptr;
    uploadPackageBundle(pkg, primaryBundle_);
}

bool EffectRenderer::getPrimaryTextureBinding(std::size_t texIdx, VkSampler& outSampler, VkImageView& outView) const {
    if (texIdx >= primaryBundle_.textures.size()) return false;
    const auto& tex = primaryBundle_.textures[texIdx];
    if (tex.sampler == VK_NULL_HANDLE || tex.image.view() == VK_NULL_HANDLE) return false;
    outSampler = tex.sampler;
    outView = tex.image.view();
    return true;
}

void EffectRenderer::syncOverlayPackageResources(const std::vector<EffectPackage*>& overlayPkgs) {
    bool needWait = false;
    for (const auto& [ptr, _] : overlayBundles_) {
        if (std::find(overlayPkgs.begin(), overlayPkgs.end(), ptr) == overlayPkgs.end()) {
            needWait = true;
            break;
        }
    }
    if (needWait) device_.waitIdle();

    for (auto it = overlayBundles_.begin(); it != overlayBundles_.end();) {
        if (std::find(overlayPkgs.begin(), overlayPkgs.end(), it->first) == overlayPkgs.end()) {
            if (it->second) it->second->destroy(device_.device());
            it = overlayBundles_.erase(it);
        } else {
            ++it;
        }
    }
    for (EffectPackage* op : overlayPkgs) {
        if (op == nullptr) continue;
        if (!overlayBundles_.contains(op)) {
            auto b = std::make_unique<PackageGpuBundle>();
            uploadPackageBundle(*op, *b);
            overlayBundles_.emplace(op, std::move(b));
        }
    }
}

void EffectRenderer::rebuildMaterialVariant(EffectPackage& pkg, std::size_t materialIndex) {
    if (materialIndex < primaryBundle_.materialStates.size()) {
        rebuildMaterialVariantInto(pkg, materialIndex, primaryBundle_.materialStates[materialIndex]);
    }
}

void EffectRenderer::finalizeMaterialGpuState(const MaterialAsset& mat, MaterialGpuState& state, std::string& err, bool forDepthPrePass, const std::string& passNameOverride) {
    state.vsInputs = VkShaderCache::readSpirvVertexInputs(state.vertexSpv);
    state.fsOutputCount = VkShaderCache::readSpirvFragmentOutputCount(state.fragmentSpv);
    state.usesSceneColorTex = false;
    if (const auto* ds0 = state.params.findSet(0)) {
        for (const auto& b : ds0->bindings) {
            if (b.descriptorType == 2 &&
                (b.name == "_SceneColorTexture" || b.name == "_GrabTexture" || b.name == "_CameraOpaqueTexture")) {
                state.usesSceneColorTex = true;
                break;
            }
        }
    }
    if (forDepthPrePass) {
        state.isDepthPrePass = true;
        state.isGBufferPass = false;
        state.isDepthOnlyPass = false;
    } else {
        const std::string passName = !passNameOverride.empty() ? passNameOverride
            : (mat.matchedVariants.empty() ? std::string{} : mat.matchedVariants[0].passName);
        state.isDepthPrePass = false;
        state.isGBufferPass = (passName == "HGBuffer" || state.fsOutputCount >= 5);
        state.isDepthOnlyPass = (!state.isGBufferPass && (passName == "DepthOnly" || state.fsOutputCount == 0));
    }

    for (int s = 0; s < 4; ++s) {
        std::vector<VkDescriptorSetLayoutBinding> bindings;
        if (const auto* ds = state.params.findSet(s)) {
            bindings.reserve(ds->bindings.size());
            for (const auto& b : ds->bindings) {
                bindings.push_back({
                    static_cast<std::uint32_t>(b.binding),
                    toVkDescriptorType(b.descriptorType),
                    1,
                    VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                    nullptr
                });
            }
        }
        VkDescriptorSetLayoutCreateInfo dsl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0,
            static_cast<std::uint32_t>(bindings.size()), bindings.data()};
        if (vkCreateDescriptorSetLayout(device_.device(), &dsl, nullptr, &state.setLayouts[s]) != VK_SUCCESS) {
            err = "Failed creating descriptor set layout for " + mat.name;
            state.destroy(device_.device());
            return;
        }
    }

    VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0,
        static_cast<std::uint32_t>(state.setLayouts.size()), state.setLayouts.data(), 0, nullptr};
    if (vkCreatePipelineLayout(device_.device(), &pli, nullptr, &state.pipelineLayout) != VK_SUCCESS) {
        err = "Failed creating pipeline layout for " + mat.name;
        state.destroy(device_.device());
        return;
    }
    state.valid = true;
    state.packedKeywords = mat.liveKeywords;
}

void EffectRenderer::tryBuildDepthPartner(const EffectPackage& pkg, const MaterialAsset& mat, MaterialGpuState& state) {
    if (!state.valid || !state.isGBufferPass || depthPreRenderPass_ == VK_NULL_HANDLE) return;
    auto sit = pkg.shaderIndexById.find(mat.shaderIdentity);
    if (sit == pkg.shaderIndexById.end()) return;
    const auto& shader = pkg.shaders[sit->second];

    const int subIdx = state.subShaderIndex;
    if (subIdx < 0 || static_cast<std::size_t>(subIdx) >= shader.subShaders.size()) return;
    const auto& sub = shader.subShaders[static_cast<std::size_t>(subIdx)];
    int depthPassIdx = -1;
    for (std::size_t pi = 0; pi < sub.passes.size(); ++pi) {
        if (sub.passes[pi].name == "DepthOnly") {
            depthPassIdx = static_cast<int>(pi);
            break;
        }
    }
    if (depthPassIdx < 0) return;

    const ShaderVariantRef* best = VkShaderCache::matchVariant(shader, subIdx, depthPassIdx, mat.liveKeywords);
    if (!best) return;

    DecodedVariantPayload payload;
    std::string err;
    if (!shaderCache_.decodeVariantFromVkBlob(shader, subIdx, best->blobIndex, best->paramBlobIndex, payload, err)) {
        return;
    }
    if (VkShaderCache::readSpirvFragmentOutputCount(payload.fragmentSpirv) != 0u) {
        return;
    }

    auto partner = std::make_unique<MaterialGpuState>();
    partner->vertexSpv = std::move(payload.vertexSpirv);
    partner->fragmentSpv = std::move(payload.fragmentSpirv);
    partner->params = std::move(payload.params);
    partner->subShaderIndex = subIdx;
    partner->passIndex = depthPassIdx;
    finalizeMaterialGpuState(mat, *partner, err, /*forDepthPrePass=*/true);
    if (partner->valid) {
        state.depthPartner = std::move(partner);
    }
}

void EffectRenderer::rebuildMaterialVariantInto(EffectPackage& pkg, std::size_t materialIndex, MaterialGpuState& state) {
    if (materialIndex >= pkg.materials.size()) return;
    auto& mat = pkg.materials[materialIndex];
    auto it = pkg.shaderIndexById.find(mat.shaderIdentity);
    if (it == pkg.shaderIndexById.end()) return;
    const auto& shader = pkg.shaders[it->second];

    device_.waitIdle();
    auto rebuildOne = [&](MaterialGpuState& dst, std::size_t varIdx, bool updateMatchedRef) -> bool {
        const std::int32_t subIdx = (varIdx < mat.matchedVariants.size()) ? mat.matchedVariants[varIdx].subShaderIndex : 0;
        const std::int32_t passIdx = (varIdx < mat.matchedVariants.size()) ? mat.matchedVariants[varIdx].passIndex : 0;
        const std::string passNm = (varIdx < mat.matchedVariants.size()) ? mat.matchedVariants[varIdx].passName : std::string{};
        const ShaderVariantRef* best = VkShaderCache::matchVariant(shader, subIdx, passIdx, mat.liveKeywords);
        if (!best) return false;
        DecodedVariantPayload payload;
        std::string err;
        if (!shaderCache_.decodeVariantFromVkBlob(shader, subIdx, best->blobIndex, best->paramBlobIndex, payload, err)) {
            stats_.lastError = err;
            return false;
        }
        dst.vertexSpv = std::move(payload.vertexSpirv);
        dst.fragmentSpv = std::move(payload.fragmentSpirv);
        dst.params = std::move(payload.params);
        dst.subShaderIndex = subIdx;
        dst.passIndex = passIdx;
        finalizeMaterialGpuState(mat, dst, err, false, passNm);
        if (!dst.valid) {
            stats_.lastError = err;
            return false;
        }
        tryBuildDepthPartner(pkg, mat, dst);
        if (updateMatchedRef && varIdx < mat.matchedVariants.size()) {
            mat.matchedVariants[varIdx].blobIndex = payload.blobIndex;
            mat.matchedVariants[varIdx].paramBlobIndex = payload.paramBlobIndex;
            mat.matchedVariants[varIdx].matchedKeywords = best->keywords;
        }
        return true;
    };

    state.destroy(device_.device());
    if (!rebuildOne(state, 0, true)) return;

    MaterialGpuState* tail = &state;
    for (std::size_t vi = 1; vi < mat.matchedVariants.size(); ++vi) {
        const auto& v = mat.matchedVariants[vi];
        if (std::find(mat.disabledPasses.begin(), mat.disabledPasses.end(), v.passName) != mat.disabledPasses.end()) continue;
        if (v.passName == "ShadowCaster" || v.passName == "RayTracingReflection" ||
            v.passName == "TextureStreamingFeedback" || v.passName == "DepthOnly") {
            continue;
        }
        auto extra = std::make_unique<MaterialGpuState>();
        if (rebuildOne(*extra, vi, true)) {
            tail->nextPass = std::move(extra);
            tail = tail->nextPass.get();
        }
    }
    mat.variantDirty = false;
    mat.uboDirty = true;
}

bool EffectRenderer::buildMaterialGpuState(const EffectPackage& pkg, MaterialAsset& mat, MaterialGpuState& out, std::string& err) {
    out.destroy(device_.device());
    if (mat.matchedVariants.empty()) {
        err = "Material '" + mat.name + "' has no matched Vulkan shader variant";
        return false;
    }

    auto loadVariantInto = [&](const MaterialPassVariant& v, MaterialGpuState& dst, std::string& localErr) -> bool {
        if (v.vertexSpvPath.empty() || v.fragmentSpvPath.empty()) {
            localErr = "Material '" + mat.name + "' is missing SPIR-V paths";
            return false;
        }
        if (!VkShaderCache::loadSpirvFile(v.vertexSpvPath, dst.vertexSpv, localErr) ||
            !VkShaderCache::loadSpirvFile(v.fragmentSpvPath, dst.fragmentSpv, localErr)) {
            return false;
        }
        const std::string pRel = std::filesystem::relative(v.paramJsonPath, pkg.rootDir).generic_string();
        if (auto pit = pkg.paramBlobsByFile.find(pRel); pit != pkg.paramBlobsByFile.end()) {
            dst.params = pit->second;
        } else if (!EffectPackageLoader::loadParamBlobJson(v.paramJsonPath, dst.params, localErr)) {
            return false;
        }
        dst.subShaderIndex = v.subShaderIndex;
        dst.passIndex = v.passIndex;
        finalizeMaterialGpuState(mat, dst, localErr, false, v.passName);
        if (!dst.valid) return false;
        tryBuildDepthPartner(pkg, mat, dst);
        return true;
    };

    auto isPassDisabled = [&](const std::string& pName) {
        if (pName.empty()) return false;
        for (const auto& dp : mat.disabledPasses) {
            if (dp == pName) return true;
        }
        return false;
    };
    auto isRenderPassRelevant = [&](const MaterialPassVariant& v) {
        if (isPassDisabled(v.passName)) return false;
        return v.passName != "ShadowCaster" && v.passName != "RayTracingReflection" &&
               v.passName != "TextureStreamingFeedback" && v.passName != "DepthOnly";
    };

    bool builtPrimary = false;
    MaterialGpuState* tail = &out;
    for (std::size_t vi = 0; vi < mat.matchedVariants.size(); ++vi) {
        const auto& v = mat.matchedVariants[vi];
        if (!isRenderPassRelevant(v)) continue;
        if (!builtPrimary) {
            if (!loadVariantInto(v, out, err)) return false;
            builtPrimary = true;
            tail = &out;
        } else {
            bool dup = false;
            for (const MaterialGpuState* p = &out; p != nullptr; p = p->nextPass.get()) {
                if (p->subShaderIndex == v.subShaderIndex && p->passIndex == v.passIndex) {
                    dup = true;
                    break;
                }
            }
            if (dup) continue;
            auto extra = std::make_unique<MaterialGpuState>();
            std::string subErr;
            if (loadVariantInto(v, *extra, subErr) && !extra->isDepthOnlyPass) {
                tail->nextPass = std::move(extra);
                tail = tail->nextPass.get();
            }
        }
    }
    if (!builtPrimary) {
        if (!loadVariantInto(mat.matchedVariants[0], out, err)) return false;
    }
    mat.uboDirty = true;
    return true;
}

VkPipeline EffectRenderer::getOrCreateMaterialPipeline(
    MaterialGpuState& state,
    const ShaderAsset* shader,
    const MaterialAsset& mat,
    bool wireframe,
    bool negativeWinding) {
    if (state.isDepthOnlyPass && !state.isDepthPrePass) return VK_NULL_HANDLE;

    int srcBlend = 1, dstBlend = 10, srcBlendA = 1, dstBlendA = 10;
    int blendOp = 0, blendOpA = 0, colMask = 15;
    int zTest = 4, zWrite = state.isDepthPrePass ? 1 : 0, cull = 0;

    if (shader != nullptr) {
        const int subIdx = (state.subShaderIndex >= 0) ? state.subShaderIndex
                           : (mat.matchedVariants.empty() ? -1 : mat.matchedVariants[0].subShaderIndex);
        const int pIdx = (state.passIndex >= 0) ? state.passIndex
                         : (mat.matchedVariants.empty() ? -1 : mat.matchedVariants[0].passIndex);
        if (subIdx >= 0 && static_cast<std::size_t>(subIdx) < shader->subShaders.size()) {
            const auto& ss = shader->subShaders[static_cast<std::size_t>(subIdx)];
            if (pIdx >= 0 && static_cast<std::size_t>(pIdx) < ss.passes.size()) {
                const auto& st = ss.passes[static_cast<std::size_t>(pIdx)].state;
                srcBlend = static_cast<int>(resolveStateFloat(st.srcBlend, mat, 1.0f));
                dstBlend = static_cast<int>(resolveStateFloat(st.destBlend, mat, 10.0f));
                srcBlendA = static_cast<int>(resolveStateFloat(st.srcBlendAlpha, mat, static_cast<float>(srcBlend)));
                dstBlendA = static_cast<int>(resolveStateFloat(st.destBlendAlpha, mat, static_cast<float>(dstBlend)));
                blendOp = static_cast<int>(resolveStateFloat(st.blendOp, mat, 0.0f));
                blendOpA = static_cast<int>(resolveStateFloat(st.blendOpAlpha, mat, static_cast<float>(blendOp)));
                colMask = static_cast<int>(resolveStateFloat(st.colMask, mat, 15.0f));
                zTest = static_cast<int>(resolveStateFloat(st.zTest, mat, 4.0f));
                zWrite = static_cast<int>(resolveStateFloat(st.zWrite, mat, (state.isGBufferPass || state.isDepthPrePass) ? 1.0f : 0.0f));
                cull = static_cast<int>(resolveStateFloat(st.culling, mat, (state.isGBufferPass || state.isDepthPrePass) ? 2.0f : 0.0f));
            }
        }
    }
    if (auto it = mat.floatProps.find("_DisableZTest"); it != mat.floatProps.end() && it->second > 0.5f && !state.isDepthPrePass) {
        zTest = 8;
    }
    if (state.isGBufferPass && zTest == 3 && zWrite == 0 && (!state.depthPartner || !state.depthPartner->valid)) {
        zTest = 4;
        zWrite = 1;
    }
    if (wireframe && (state.isDepthPrePass || device_.enabledFeatures().fillModeNonSolid == VK_FALSE)) {
        wireframe = false;
    }

    const std::uint64_t rpMode = state.isDepthPrePass ? 2ULL : (state.isGBufferPass ? 1ULL : 0ULL);
    const std::uint64_t motionMask = (!state.isDepthPrePass && !state.isGBufferPass && state.fsOutputCount >= 2) ? 1ULL : 0ULL;
    const std::uint64_t key =
        (static_cast<std::uint64_t>(srcBlend & 0xF)) |
        (static_cast<std::uint64_t>(dstBlend & 0xF) << 4) |
        (static_cast<std::uint64_t>(srcBlendA & 0xF) << 8) |
        (static_cast<std::uint64_t>(dstBlendA & 0xF) << 12) |
        (static_cast<std::uint64_t>(zTest & 0xF) << 16) |
        (static_cast<std::uint64_t>(zWrite & 1) << 20) |
        (static_cast<std::uint64_t>(cull & 3) << 21) |
        (static_cast<std::uint64_t>(wireframe ? 1 : 0) << 23) |
        (rpMode << 24) |
        (static_cast<std::uint64_t>(negativeWinding ? 1 : 0) << 26) |
        (static_cast<std::uint64_t>(blendOp & 7) << 27) |
        (static_cast<std::uint64_t>(blendOpA & 7) << 30) |
        (static_cast<std::uint64_t>(colMask & 0xF) << 33) |
        (motionMask << 37);

    if (auto it = state.pipelines.find(key); it != state.pipelines.end()) return it->second;

    VkShaderModule vs = makeShaderModule(device_.device(), state.vertexSpv);
    VkShaderModule fs = makeShaderModule(device_.device(), state.fragmentSpv);

    std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = vs; stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = fs; stages[1].pName = "main";

    VkVertexInputBindingDescription vbd{0, sizeof(VfxVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    auto attrs = buildVertexAttributes(state.vsInputs);
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &vbd;
    vi.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attrs.size());
    vi.pVertexAttributeDescriptions = attrs.data();

    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_FALSE};
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, nullptr, 0, 1, nullptr, 1, nullptr};

    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = wireframe ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
    rs.cullMode = wireframe ? VK_CULL_MODE_NONE : unityCullToVk(cull);
    rs.frontFace = negativeWinding ? VK_FRONT_FACE_COUNTER_CLOCKWISE : VK_FRONT_FACE_CLOCKWISE;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo dss{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    dss.depthTestEnable = VK_TRUE;
    dss.depthWriteEnable = (zWrite != 0) ? VK_TRUE : VK_FALSE;
    dss.depthCompareOp = unityZTestToReverseZ(zTest);

    constexpr VkColorComponentFlags kAllRgba =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    std::array<VkPipelineColorBlendAttachmentState, 5> gbufferCbas{};
    for (auto& a : gbufferCbas) {
        a.blendEnable = VK_FALSE;
        a.colorWriteMask = kAllRgba;
    }

    std::array<VkPipelineColorBlendAttachmentState, 2> sceneCbas{};
    const bool blendEnabled = !(srcBlend == 1 && dstBlend == 0 && srcBlendA == 1 && dstBlendA == 0);
    sceneCbas[0].blendEnable = blendEnabled ? VK_TRUE : VK_FALSE;
    sceneCbas[0].srcColorBlendFactor = unityBlendToVk(srcBlend);
    sceneCbas[0].dstColorBlendFactor = unityBlendToVk(dstBlend);
    sceneCbas[0].colorBlendOp = unityBlendOpToVk(blendOp);
    sceneCbas[0].srcAlphaBlendFactor = unityBlendToVk(srcBlendA);
    sceneCbas[0].dstAlphaBlendFactor = unityBlendToVk(dstBlendA);
    sceneCbas[0].alphaBlendOp = unityBlendOpToVk(blendOpA);
    sceneCbas[0].colorWriteMask = unityColorMaskToVk(colMask);
    sceneCbas[1].blendEnable = VK_FALSE;
    sceneCbas[1].colorWriteMask = (state.fsOutputCount >= 2) ? kAllRgba : 0;

    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    if (state.isDepthPrePass) {
        cb.attachmentCount = 0;
        cb.pAttachments = nullptr;
    } else if (state.isGBufferPass) {
        cb.attachmentCount = static_cast<std::uint32_t>(gbufferCbas.size());
        cb.pAttachments = gbufferCbas.data();
    } else {
        cb.attachmentCount = static_cast<std::uint32_t>(sceneCbas.size());
        cb.pAttachments = sceneCbas.data();
    }

    std::array<VkDynamicState, 2> dyn{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 2, dyn.data()};

    VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pci.stageCount = 2; pci.pStages = stages.data();
    pci.pVertexInputState = &vi; pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vp; pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms; pci.pDepthStencilState = &dss;
    pci.pColorBlendState = &cb; pci.pDynamicState = &ds;
    pci.layout = state.pipelineLayout;
    pci.renderPass = state.isDepthPrePass ? depthPreRenderPass_ : (state.isGBufferPass ? gbufferRenderPass_ : sceneRenderPass_);
    pci.subpass = 0;

    VkPipeline pipe = VK_NULL_HANDLE;
    const VkResult res = vkCreateGraphicsPipelines(device_.device(), VK_NULL_HANDLE, 1, &pci, nullptr, &pipe);
    vkDestroyShaderModule(device_.device(), vs, nullptr);
    vkDestroyShaderModule(device_.device(), fs, nullptr);
    if (res != VK_SUCCESS) {
        stats_.lastError = "vkCreateGraphicsPipelines failed for material " + mat.name;
        return VK_NULL_HANDLE;
    }
    state.pipelines[key] = pipe;
    return pipe;
}

VkDescriptorSet EffectRenderer::allocateSet(std::uint32_t frameSlot, VkDescriptorSetLayout layout) {
    VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, frameDescPools_[frameSlot], 1, &layout};
    VkDescriptorSet set = VK_NULL_HANDLE;
    if (vkAllocateDescriptorSets(device_.device(), &dsai, &set) != VK_SUCCESS) {
        throw std::runtime_error("vkAllocateDescriptorSets failed for frame slot");
    }
    return set;
}

void EffectRenderer::fillSet0Globals(const Camera& camera, VkExtent2D extent, float tSec,
    std::vector<std::uint8_t>& outTransformVars, std::vector<std::uint8_t>& outPerPass, std::vector<std::uint8_t>& outShaderGlobals) const {
    outTransformVars.assign(1312, 0);
    outPerPass.assign(32, 0);
    outShaderGlobals.assign(3328, 0);

    const float aspect = static_cast<float>(extent.width) / static_cast<float>(std::max<std::uint32_t>(1u, extent.height));
    const glm::mat4 viewRot = camera.viewRotationMatrix();
    const glm::mat4 proj = (currJitProj_[3][2] != 0.0f) ? currJitProj_ : camera.projectionMatrix(aspect);
    const glm::mat4 unjProj = camera.projectionMatrix(aspect);
    const glm::mat4 vp = proj * viewRot;
    const glm::mat4 unjVp = unjProj * viewRot;
    const glm::vec3 camPos = camera.position();
    const glm::mat4 viewWorld = viewRot * glm::translate(glm::mat4(1.0f), -camPos);
    const glm::mat4 invViewWorld = glm::inverse(viewWorld);
    const glm::mat4 invProj = glm::inverse(proj);
    const glm::mat4 vpWorld = proj * viewWorld;
    const glm::mat4 invVpWorld = glm::inverse(vpWorld);
    const glm::mat4 unjVpWorld = unjProj * viewWorld;
    const glm::mat4 invUnjVpWorld = glm::inverse(unjVpWorld);
    const glm::mat4 ident(1.0f);
    const glm::vec4 camPos4(camPos, 1.0f);
    const glm::mat4 prevVp = hasPrevFrameCamera_ ? prevUnjViewProj_ : unjVp;
    const glm::vec3 prevCamPosSafe = hasPrevFrameCamera_ ? prevCamPos_ : camPos;
    const glm::vec4 prevCamPos4(prevCamPosSafe, 1.0f);
    const glm::mat4 prevVpWorld = prevVp * glm::translate(glm::mat4(1.0f), -prevCamPosSafe);

    // SPIR-V UBO matrices use RowMajor + OpVectorTimesMatrix (vec * M), matching column-major glm::mat4 memory.
    std::memcpy(outTransformVars.data() + 0, &viewWorld, 64);         // _ViewMatrix
    std::memcpy(outTransformVars.data() + 64, &invViewWorld, 64);     // _InvViewMatrix
    std::memcpy(outTransformVars.data() + 128, &proj, 64);            // _ProjMatrix
    std::memcpy(outTransformVars.data() + 192, &invProj, 64);         // _InvProjMatrix
    std::memcpy(outTransformVars.data() + 256, &vpWorld, 64);         // _ViewProjMatrix
    std::memcpy(outTransformVars.data() + 320, &vp, 64);              // _ViewNoTransProjMatrix
    std::memcpy(outTransformVars.data() + 384, &invVpWorld, 64);      // _InvViewProjMatrix
    std::memcpy(outTransformVars.data() + 448, &unjVpWorld, 64);      // _NonJitteredViewProjMatrix
    std::memcpy(outTransformVars.data() + 512, &unjVp, 64);           // _NonJitteredViewNoTransProjMatrix
    std::memcpy(outTransformVars.data() + 576, &invUnjVpWorld, 64);   // _InvNonJitteredViewProjMatrix
    std::memcpy(outTransformVars.data() + 640, &ident, 64);
    std::memcpy(outTransformVars.data() + 704, &camPos4, 16);         // _WorldSpaceCameraPos
    std::memcpy(outTransformVars.data() + 720, &prevVpWorld, 64);
    std::memcpy(outTransformVars.data() + 848, &prevVp, 64);
    std::memcpy(outTransformVars.data() + 912, &prevVp, 64);
    std::memcpy(outTransformVars.data() + 1104, &ident, 64);
    std::memcpy(outTransformVars.data() + 1296, &prevCamPos4, 16);    // _PrevCameraPos

    const float w = static_cast<float>(extent.width);
    const float h = static_cast<float>(extent.height);
    const float zNear = std::max(1e-4f, camera.nearPlane);
    const float zFar = std::max(zNear + 1.0f, camera.farPlane);
    const float zRatioMinus1 = (zFar / zNear) - 1.0f;

    const glm::vec4 screenSize(w, h, 1.0f / w, 1.0f / h);
    const glm::vec4 zBufferParams(zRatioMinus1, 1.0f, zRatioMinus1 / zFar, 1.0f / zFar);
    const glm::vec4 projectionParams(-1.0f, zNear, zFar, 1.0f / zFar);
    const glm::vec4 screenParams(w, h, 1.0f + 1.0f / w, 1.0f + 1.0f / h);
    const glm::vec4 timeVec(tSec / 20.0f, tSec, tSec * 2.0f, tSec * 3.0f);
    const glm::vec4 globalMipBias(0.0f, 1.0f, 0.0f, 1.0f);
    const glm::vec4 exposureMisc(1.0f, 1.0f, 1.0f, 0.1f);
    const glm::vec4 envGlobal0(0.28772f, 0.28772f, 1.0f, 0.0f);
    const glm::vec4 envGlobal1(0.0f, 0.0f, 1.0f, 1.0f);
    const glm::vec4 graphicsFeat1(7.0f, 0.0f, 0.0f, 0.0f);
    const glm::vec4 ones(1.0f, 1.0f, 1.0f, 1.0f);
    const glm::vec4 onesZero(1.0f, 1.0f, 1.0f, 0.0f);
    const float normAge = std::fmod(std::max(0.0f, tSec), 2.0f) * 0.5f;
    const glm::vec4 m77(camPos.x, camPos.y, camPos.z, tSec);
    const glm::vec4 m81(1.0f, normAge, 0.0f, 0.0f);
    const glm::vec3 sunDir = activeEnv_.sunDirection();
    const glm::vec4 sunDirW(sunDir.x, sunDir.y, sunDir.z, -0.1f);
    const glm::vec4 sunCol4(activeEnv_.sunColor * activeEnv_.sunIntensity, 1.0f);
    const glm::vec4 fogCol4(activeEnv_.fogColor, activeEnv_.fogEnabled ? activeEnv_.fogDensity : 0.0f);
    const glm::vec4 fogPar4(activeEnv_.fogStartDist, 1.0f, 0.0f, 0.0f);
    const glm::vec3 shSky = activeEnv_.skyZenithColor * activeEnv_.iblIntensity;
    const glm::vec3 shHoriz = activeEnv_.skyHorizonColor * activeEnv_.iblIntensity + activeEnv_.ambientColor * activeEnv_.ambientIntensity * 0.5f;
    const glm::vec3 shGround = activeEnv_.skyGroundColor * activeEnv_.iblIntensity;
    const glm::vec4 shAr(sunDir.x * activeEnv_.sunColor.r * 0.35f, (shSky.r - shGround.r) * 0.45f, sunDir.z * activeEnv_.sunColor.r * 0.35f, shHoriz.r + 0.15f);
    const glm::vec4 shAg(sunDir.x * activeEnv_.sunColor.g * 0.35f, (shSky.g - shGround.g) * 0.45f, sunDir.z * activeEnv_.sunColor.g * 0.35f, shHoriz.g + 0.15f);
    const glm::vec4 shAb(sunDir.x * activeEnv_.sunColor.b * 0.35f, (shSky.b - shGround.b) * 0.45f, sunDir.z * activeEnv_.sunColor.b * 0.35f, shHoriz.b + 0.18f);

    std::memcpy(outShaderGlobals.data() + 0, &screenSize, 16);       // _ScreenSize
    std::memcpy(outShaderGlobals.data() + 16, &screenSize, 16);
    std::memcpy(outShaderGlobals.data() + 32, &zBufferParams, 16);    // _ZBufferParams (Reverse-Z LinearEyeDepth)
    std::memcpy(outShaderGlobals.data() + 48, &projectionParams, 16); // _ProjectionParams
    std::memcpy(outShaderGlobals.data() + 80, &screenParams, 16);     // _ScreenParams
    std::memcpy(outShaderGlobals.data() + 320, &timeVec, 16);         // _Time
    std::memcpy(outShaderGlobals.data() + 416, &globalMipBias, 16);   // _GlobalMipBias, Pow2, FrameCount
    std::memcpy(outShaderGlobals.data() + 432, &exposureMisc, 16);    // _ExposureWithMiscParams
    std::memcpy(outShaderGlobals.data() + 464, &envGlobal0, 16);      // _EnvironmentGlobalParams0
    std::memcpy(outShaderGlobals.data() + 480, &envGlobal1, 16);
    std::memcpy(outShaderGlobals.data() + 496, &graphicsFeat1, 16);   // _GraphicsFeaturesGlobalParam1
    std::memcpy(outShaderGlobals.data() + 1136, &fogCol4, 16);
    std::memcpy(outShaderGlobals.data() + 1152, &fogPar4, 16);
    std::memcpy(outShaderGlobals.data() + 1520, &ones, 16);
    std::memcpy(outShaderGlobals.data() + 1600, &onesZero, 16);
    std::memcpy(outShaderGlobals.data() + 1632, &onesZero, 16);
    std::memcpy(outShaderGlobals.data() + 1648, &onesZero, 16);
    std::memcpy(outShaderGlobals.data() + 1680, &m77, 16);            // _VFXParams0
    std::memcpy(outShaderGlobals.data() + 1696, &ones, 16);           // global RGB tint
    std::memcpy(outShaderGlobals.data() + 1744, &m81, 16);            // global alpha & normAge
    std::memcpy(outShaderGlobals.data() + 1936, &sunDirW, 16);        // sun direction
    std::memcpy(outShaderGlobals.data() + 1952, &sunCol4, 16);        // sun color * intensity
    std::memcpy(outShaderGlobals.data() + 2848, &shAr, 16);           // unity_SHAr
    std::memcpy(outShaderGlobals.data() + 2864, &shAg, 16);           // unity_SHAg
    std::memcpy(outShaderGlobals.data() + 2880, &shAb, 16);           // unity_SHAb
}

void EffectRenderer::updateEnvironmentCubemap(const WorldEnvironmentConfig& env, ViewportTarget* target) {
    auto nearEqV3 = [](const glm::vec3& a, const glm::vec3& b) {
        return glm::dot(a - b, a - b) < 1e-6f;
    };
    const bool same = hasCachedEnvCube_ &&
        cachedEnvCubemapCfg_.skyPreset == env.skyPreset &&
        nearEqV3(cachedEnvCubemapCfg_.skyZenithColor, env.skyZenithColor) &&
        nearEqV3(cachedEnvCubemapCfg_.skyHorizonColor, env.skyHorizonColor) &&
        nearEqV3(cachedEnvCubemapCfg_.skyGroundColor, env.skyGroundColor) &&
        nearEqV3(cachedEnvCubemapCfg_.sunColor, env.sunColor) &&
        std::abs(cachedEnvCubemapCfg_.sunIntensity - env.sunIntensity) < 1e-3f &&
        std::abs(cachedEnvCubemapCfg_.sunAzimuthDeg - env.sunAzimuthDeg) < 0.05f &&
        std::abs(cachedEnvCubemapCfg_.sunElevationDeg - env.sunElevationDeg) < 0.05f &&
        std::abs(cachedEnvCubemapCfg_.iblIntensity - env.iblIntensity) < 1e-3f;
    if (!same) {
        if (envCubemap_.image.handle() != VK_NULL_HANDLE) {
            device_.waitIdle();
        }
        cachedEnvCubemapCfg_ = env;
        hasCachedEnvCube_ = true;

        constexpr std::uint32_t kBaseSize = 32;
        constexpr std::uint32_t kMipCount = 5;
        const glm::vec3 sunDir = env.sunDirection();
        const glm::vec3 sunRad = env.sunColor * env.sunIntensity;
        std::vector<std::uint16_t> data;
        data.reserve(kBaseSize * kBaseSize * 6u * 5u);

        auto faceDir = [](std::uint32_t face, float u, float v) -> glm::vec3 {
            glm::vec3 d(0.0f);
            switch (face) {
                case 0: d = { 1.0f, -v, -u}; break;
                case 1: d = {-1.0f, -v,  u}; break;
                case 2: d = { u,  1.0f,  v}; break;
                case 3: d = { u, -1.0f, -v}; break;
                case 4: d = { u, -v,  1.0f}; break;
                default:d = {-u, -v, -1.0f}; break;
            }
            return glm::normalize(d);
        };

        for (std::uint32_t mip = 0; mip < kMipCount; ++mip) {
            const std::uint32_t sz = std::max(1u, kBaseSize >> mip);
            const float roughT = static_cast<float>(mip) / static_cast<float>(kMipCount - 1u);
            const float sunPower = glm::mix(96.0f, 3.0f, roughT);
            const float sunScale = glm::mix(4.5f, 0.35f, roughT);
            for (std::uint32_t face = 0; face < 6u; ++face) {
                for (std::uint32_t y = 0; y < sz; ++y) {
                    const float v = ((static_cast<float>(y) + 0.5f) / static_cast<float>(sz)) * 2.0f - 1.0f;
                    for (std::uint32_t x = 0; x < sz; ++x) {
                        const float u = ((static_cast<float>(x) + 0.5f) / static_cast<float>(sz)) * 2.0f - 1.0f;
                        const glm::vec3 dir = faceDir(face, u, v);
                        glm::vec3 col;
                        if (dir.y >= 0.0f) {
                            col = glm::mix(env.skyHorizonColor, env.skyZenithColor, std::pow(dir.y, 0.65f));
                        } else {
                            col = glm::mix(env.skyHorizonColor, env.skyGroundColor, std::min(1.0f, -dir.y * 2.0f));
                        }
                        col += env.ambientColor * (env.ambientIntensity * 0.25f);
                        const float sd = std::max(0.0f, glm::dot(dir, sunDir));
                        col += sunRad * (std::pow(sd, sunPower) * sunScale);
                        col *= std::max(0.05f, env.iblIntensity);
                        data.push_back(glm::packHalf1x16(col.r));
                        data.push_back(glm::packHalf1x16(col.g));
                        data.push_back(glm::packHalf1x16(col.b));
                        data.push_back(glm::packHalf1x16(1.0f));
                    }
                }
            }
        }
        (void)envCubemap_.uploadCubemapRgba16F(device_, kBaseSize, kMipCount, data);
    }
    if (target != nullptr && envCubemap_.image.handle() != VK_NULL_HANDLE) {
        target->updateEnvCubemapBinding(envCubemap_.image.view(), envCubemap_.sampler);
    }
}

void EffectRenderer::preparePackageMaterialStates(EffectPackage* pkg, std::vector<MaterialGpuState>& states) {
    if (pkg == nullptr) return;
    if (states.size() != pkg->materials.size()) {
        for (auto& ms : states) ms.destroy(device_.device());
        states.resize(pkg->materials.size());
        for (std::size_t i = 0; i < pkg->materials.size(); ++i) {
            std::string err;
            (void)buildMaterialGpuState(*pkg, pkg->materials[i], states[i], err);
        }
    }
    for (std::size_t i = 0; i < pkg->materials.size(); ++i) {
        auto& mat = pkg->materials[i];
        if (!states[i].valid || mat.variantDirty || states[i].packedKeywords != mat.liveKeywords) {
            if (!states[i].valid) {
                std::string err;
                (void)buildMaterialGpuState(*pkg, mat, states[i], err);
            } else {
                rebuildMaterialVariantInto(*pkg, i, states[i]);
            }
        }
    }
}

void EffectRenderer::drawPreparedDraws(VkCommandBuffer cmd, const std::vector<PreparedDraw>& draws) {
    for (const auto& d : draws) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, d.pipeline);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, d.pipelineLayout,
            0, static_cast<std::uint32_t>(d.descriptorSets.size()), d.descriptorSets.data(), 0, nullptr);
        vkCmdBindVertexBuffers(cmd, 0, 1, &d.vbo, &d.vboOffset);
        vkCmdBindIndexBuffer(cmd, d.ibo, d.iboOffset, VK_INDEX_TYPE_UINT32);
        vkCmdDrawIndexed(cmd, d.indexCount, 1, d.firstIndex, d.vertexOffset, 0);
        stats_.drawCalls++;
    }
}

void EffectRenderer::resetTemporalState() {
    hasPrevFrameCamera_ = false;
    charGpu_.hasPrevPose = false;
    weaponGpu_.hasPrevPose = false;
    primaryBundle_.simulator.reset();
    baselineSim_.reset();
    primaryBundle_.prevVfxDrawWorlds.clear();
    primaryBundle_.prevVfxPkg = nullptr;
    for (auto& [_, ob] : overlayBundles_) {
        if (ob) {
            ob->simulator.reset();
            ob->prevVfxDrawWorlds.clear();
            ob->prevVfxPkg = nullptr;
        }
    }
}

void EffectRenderer::fillTaaUbo(TaaUBO& out, bool taaEnabled, bool resetHistory) const {
    out.currInvUnjViewProj = currInvUnjViewProj_;
    out.prevUnjViewProj = hasPrevFrameCamera_ ? prevUnjViewProj_ : currUnjViewProj_;
    out.camDelta = glm::vec4(currCamPos_ - (hasPrevFrameCamera_ ? prevCamPos_ : currCamPos_), 0.0f);
    out.taaParams = glm::vec4(
        taaEnabled ? 1.0f : 0.0f,
        (resetHistory || !hasPrevFrameCamera_) ? 1.0f : 0.0f,
        0.90f,
        0.76f);
}

void EffectRenderer::renderScene(
    VkCommandBuffer cmd,
    std::uint32_t frameSlot,
    ViewportTarget& target,
    EffectPackage* pkg,
    const Camera& camera,
    float timelineSeconds,
    bool showGrid,
    bool wireframe,
    const CharacterModel* charModel,
    bool showBoundsGizmo,
    bool showShapeGizmo,
    std::int32_t selectedNodeIndex,
    EffectPackage* compareBaselinePkg,
    float compareSplitFrac,
    int bgPreset,
    bool showAxes,
    bool outlineEnabled,
    bool taaJitterEnabled,
    std::uint32_t taaPhase,
    const WorldEnvironmentConfig* worldEnv,
    const WeaponAttachmentInput* weaponAttach,
    const std::vector<OverlayEffectLayerInput>* overlayLayers) {
    stats_.visibleNodes = 0;
    stats_.aliveParticles = 0;
    stats_.drawCalls = 0;
    stats_.activePipelines = 0;
    stats_.frameTextures = static_cast<std::uint32_t>(primaryBundle_.textures.size());
    stats_.ppChromaticAberration = 0.0f;
    stats_.ppRadialBlur = 0.0f;
    stats_.ppBwFlash = 0.0f;
    stats_.ppSceneDark = 0.0f;

    if (worldEnv != nullptr) {
        activeEnv_ = *worldEnv;
    } else {
        activeEnv_.applyPreset(bgPreset);
    }
    updateEnvironmentCubemap(activeEnv_, &target);
    target.updateColorGradingLut(activeEnv_);

    arena_.reset(frameSlot);
    vkResetDescriptorPool(device_.device(), frameDescPools_[frameSlot], 0);

    // Prepare all material descriptor layouts / shader variants BEFORE beginning render pass
    preparePackageMaterialStates(pkg, primaryBundle_.materialStates);
    if (compareBaselinePkg != nullptr) {
        preparePackageMaterialStates(compareBaselinePkg, baselineMaterialStates_);
    }
    if (overlayLayers != nullptr) {
        for (const auto& ol : *overlayLayers) {
            if (ol.pkg != nullptr) {
                if (auto oit = overlayBundles_.find(ol.pkg); oit != overlayBundles_.end() && oit->second) {
                    preparePackageMaterialStates(ol.pkg, oit->second->materialStates);
                }
            }
        }
    }

    const VkExtent2D ext = target.extent();
    const float aspect = static_cast<float>(ext.width) / static_cast<float>(std::max<std::uint32_t>(1, ext.height));

    // Set up Halton(2,3) camera projection jitter & track unjittered current/previous frames for TAA velocity
    activeTaaJitter_ = taaJitterEnabled;
    if (taaJitterEnabled) {
        Camera::halton23(taaPhase, activeJitterPxX_, activeJitterPxY_);
    } else {
        activeJitterPxX_ = 0.0f;
        activeJitterPxY_ = 0.0f;
    }
    currCamPos_ = camera.position();
    currUnjViewProj_ = camera.cameraRelativeViewProj(aspect);
    currInvUnjViewProj_ = glm::inverse(currUnjViewProj_);
    currJitProj_ = taaJitterEnabled
        ? camera.jitteredProjectionMatrix(aspect, activeJitterPxX_, activeJitterPxY_, ext.width, ext.height)
        : camera.projectionMatrix(aspect);
    currJitViewProj_ = currJitProj_ * camera.viewRotationMatrix();
    const glm::mat4 effectivePrevUnjVp = hasPrevFrameCamera_ ? prevUnjViewProj_ : currUnjViewProj_;
    const glm::vec3 effectivePrevCamPos = hasPrevFrameCamera_ ? prevCamPos_ : currCamPos_;

    const bool hasChar = (charModel != nullptr && charModel->valid());
    glm::vec3 headForward(0.0f, 0.0f, 1.0f);
    glm::vec3 headRight(-1.0f, 0.0f, 0.0f);
    std::vector<VkDescriptorBufferInfo> charMeshBoneSsbos;
    if (hasChar) {
        CharacterLoader::evaluatePose(*charModel, timelineSeconds, lastCharPose_);
        const glm::mat4 modelRootMat =
            glm::translate(glm::mat4(1.0f), charModel->modelPosition) * glm::mat4_cast(charModel->modelRotation);
        headForward = glm::normalize(glm::mat3(modelRootMat) * glm::vec3(0.0f, 0.0f, 1.0f));
        headRight = glm::normalize(glm::mat3(modelRootMat) * glm::vec3(-1.0f, 0.0f, 0.0f));

        if (cachedHeadCharModel_ != charModel) {
            cachedHeadCharModel_ = charModel;
            cachedHeadBoneIndex_ = -1;
            cachedHeadRestInvRot_ = glm::mat3(1.0f);
            for (std::size_t bi = 0; bi < charModel->bones.size(); ++bi) {
                std::string low = charModel->bones[bi].name;
                for (char& ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (low.find("head") != std::string::npos &&
                    low.find("shadow") == std::string::npos &&
                    low.find("end") == std::string::npos) {
                    cachedHeadBoneIndex_ = static_cast<std::int32_t>(bi);
                    if (low == "bip001 head" || low == "head" || low == "bip001_head") break;
                }
            }
            if (cachedHeadBoneIndex_ >= 0 &&
                static_cast<std::size_t>(cachedHeadBoneIndex_) < charModel->bones.size()) {
                std::vector<std::int32_t> chain;
                for (std::int32_t cur = cachedHeadBoneIndex_; cur >= 0; cur = charModel->bones[static_cast<std::size_t>(cur)].parentIndex) {
                    chain.push_back(cur);
                    if (chain.size() > charModel->bones.size()) break;
                }
                glm::mat4 restHeadW(1.0f);
                for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
                    const auto& b = charModel->bones[static_cast<std::size_t>(*it)];
                    const glm::mat4 loc =
                        glm::translate(glm::mat4(1.0f), b.localPos) *
                        glm::mat4_cast(b.localRot) *
                        glm::scale(glm::mat4(1.0f), b.localScale);
                    restHeadW = restHeadW * loc;
                }
                cachedHeadRestInvRot_ = glm::inverse(glm::mat3(restHeadW));
            }
        }
        if (cachedHeadBoneIndex_ >= 0 &&
            static_cast<std::size_t>(cachedHeadBoneIndex_) < lastCharPose_.boneWorldMatrices.size()) {
            const glm::mat3 hm(lastCharPose_.boneWorldMatrices[static_cast<std::size_t>(cachedHeadBoneIndex_)]);
            const glm::mat3 deltaR = hm * cachedHeadRestInvRot_;
            headForward = glm::normalize(deltaR * headForward);
            headRight = glm::normalize(deltaR * headRight);
        }

        buildSkinnedBoneSsbos(frameSlot, *charModel, lastCharPose_, glm::mat4(1.0f), charGpu_, charMeshBoneSsbos);
    } else {
        lastCharPose_ = CharacterPoseResult{};
        charGpu_.prevModel = nullptr;
        charGpu_.hasPrevPose = false;
    }

    const bool hasWeapon = (weaponAttach != nullptr && weaponAttach->enabled &&
                            weaponAttach->model != nullptr && weaponAttach->model->valid() &&
                            !weaponGpu_.meshes.empty());
    CharacterPoseResult weaponPose{};
    std::vector<VkDescriptorBufferInfo> weaponBoneSsbos;
    if (hasWeapon) {
        glm::mat4 attachW(1.0f);
        if (hasChar && weaponAttach->attachBoneIndex >= 0 &&
            static_cast<std::size_t>(weaponAttach->attachBoneIndex) < lastCharPose_.boneWorldMatrices.size()) {
            attachW = lastCharPose_.boneWorldMatrices[static_cast<std::size_t>(weaponAttach->attachBoneIndex)];
        } else if (hasChar) {
            attachW = glm::translate(glm::mat4(1.0f), charModel->modelPosition) * glm::mat4_cast(charModel->modelRotation);
        }
        const glm::mat4 weaponLocal =
            glm::translate(glm::mat4(1.0f), weaponAttach->localPos) *
            glm::mat4_cast(glm::quat(glm::radians(weaponAttach->localEulerDeg))) *
            glm::scale(glm::mat4(1.0f), glm::vec3(std::max(0.01f, weaponAttach->scale)));
        const glm::mat4 weaponRootW = attachW * weaponLocal;
        if (!weaponAttach->model->bones.empty()) {
            CharacterLoader::evaluatePose(*weaponAttach->model, timelineSeconds, weaponPose);
        }
        buildSkinnedBoneSsbos(frameSlot, *weaponAttach->model, weaponPose, weaponRootW, weaponGpu_, weaponBoneSsbos);
    } else {
        weaponGpu_.prevModel = nullptr;
        weaponGpu_.hasPrevPose = false;
    }

    const bool splitActive = (pkg != nullptr && compareBaselinePkg != nullptr &&
                              compareSplitFrac > 0.001f && compareSplitFrac < 0.999f);
    PreparedPackageScene baseScene, mainScene;
    if (splitActive) {
        preparePackageScene(frameSlot, target, compareBaselinePkg, primaryBundle_, baselineMaterialStates_, camera,
                            timelineSeconds, wireframe, charModel, /*forceRepackUbo=*/true, nullptr, false, baseScene,
                            &baselineSim_, &baselinePkgPose_, /*countStats=*/false);
        preparePackageScene(frameSlot, target, pkg, primaryBundle_, primaryBundle_.materialStates, camera,
                            timelineSeconds, wireframe, charModel, /*forceRepackUbo=*/true, nullptr, false, mainScene);
        if (overlayLayers != nullptr) {
            for (const auto& ol : *overlayLayers) {
                if (ol.pkg == nullptr) continue;
                auto oit = overlayBundles_.find(ol.pkg);
                if (oit == overlayBundles_.end() || !oit->second) continue;
                preparePackageScene(frameSlot, target, ol.pkg, *oit->second, oit->second->materialStates, camera,
                                    timelineSeconds, wireframe, charModel, false, &ol, true, baseScene,
                                    nullptr, nullptr, /*countStats=*/false);
                preparePackageScene(frameSlot, target, ol.pkg, *oit->second, oit->second->materialStates, camera,
                                    timelineSeconds, wireframe, charModel, false, &ol, true, mainScene);
            }
        }
        lastRenderedPkg_ = nullptr;
    } else {
        const bool showBase = (compareBaselinePkg != nullptr && compareSplitFrac <= 0.001f);
        EffectPackage* activePkg = showBase ? compareBaselinePkg : pkg;
        std::vector<MaterialGpuState>& activeStates = showBase ? baselineMaterialStates_ : primaryBundle_.materialStates;
        const bool forceRepack = (activePkg != lastRenderedPkg_);
        lastRenderedPkg_ = activePkg;
        preparePackageScene(frameSlot, target, activePkg, primaryBundle_, activeStates, camera,
                            timelineSeconds, wireframe, charModel, forceRepack, nullptr, false, mainScene,
                            showBase ? &baselineSim_ : nullptr, showBase ? &baselinePkgPose_ : nullptr, true);
        if (!showBase && overlayLayers != nullptr) {
            for (const auto& ol : *overlayLayers) {
                if (ol.pkg == nullptr) continue;
                auto oit = overlayBundles_.find(ol.pkg);
                if (oit == overlayBundles_.end() || !oit->second) continue;
                preparePackageScene(frameSlot, target, ol.pkg, *oit->second, oit->second->materialStates, camera,
                                    timelineSeconds, wireframe, charModel, false, &ol, true, mainScene);
            }
        }
    }

    auto accumulateVfxPp = [&](const EffectPackage* pSrc, const EvaluatedPackagePose& poseSrc) {
        if (pSrc == nullptr || pSrc->nodes.empty()) return;
        for (std::size_t ni = 0; ni < pSrc->nodes.size(); ++ni) {
            if (!pSrc->isNodeRenderableForFrame(static_cast<std::int32_t>(ni), &poseSrc.nodeActive)) continue;
            for (const auto& tag : pSrc->nodes[ni].scriptTags) {
                if (tag == "VFXPPChromaticAberration") stats_.ppChromaticAberration = 0.55f;
                else if (tag == "VFXPPRadialBlur")     stats_.ppRadialBlur = 0.45f;
                else if (tag == "VFXPPBWFlash")        stats_.ppBwFlash = 0.65f;
                else if (tag == "VFXSceneDark")        stats_.ppSceneDark = 0.60f;
            }
        }
    };
    const EffectPackage* ppSrc = (mainScene.pkg != nullptr) ? mainScene.pkg : pkg;
    accumulateVfxPp(ppSrc, primaryBundle_.lastPkgPose);
    if (!splitActive && overlayLayers != nullptr) {
        for (const auto& ol : *overlayLayers) {
            if (ol.pkg == nullptr) continue;
            if (auto oit = overlayBundles_.find(ol.pkg); oit != overlayBundles_.end() && oit->second) {
                accumulateVfxPp(ol.pkg, oit->second->lastPkgPose);
            }
        }
    }

    const std::uint32_t splitX = splitActive
        ? std::clamp<std::uint32_t>(
            static_cast<std::uint32_t>(std::lround(compareSplitFrac * static_cast<float>(ext.width))),
            1u, std::max<std::uint32_t>(2u, ext.width) - 1u)
        : ext.width;
    const VkRect2D leftSc{{0, 0}, {splitX, ext.height}};
    const VkRect2D rightSc{{static_cast<std::int32_t>(splitX), 0}, {ext.width - splitX, ext.height}};
    const VkRect2D fullSc{{0, 0}, ext};

    const glm::vec3 lightDir = activeEnv_.sunDirection();
    const glm::mat4 shadowVp = computeShadowViewProj(hasChar ? charModel : nullptr, lastCharPose_, lightDir);
    const float halfFovY = camera.fovYRadians * 0.5f;

    auto drawAttachedModels = [&](const glm::mat4& vp, const glm::mat4& unjVp, const glm::mat4& pUnjVp,
                                  bool trans, bool wire, VkPipeline overrideP, bool fwd, bool outl, VkImageView shView) {
        if (hasChar && charModel->visible) {
            drawCharacterGeometry(cmd, frameSlot, vp, unjVp, pUnjVp, shadowVp,
                                  currCamPos_, effectivePrevCamPos, ext, halfFovY, *charModel, charGpu_, lastCharPose_,
                                  charMeshBoneSsbos, headForward, headRight, trans, wire, overrideP, fwd, outl, shView);
        }
        if (hasWeapon && weaponAttach->model->visible) {
            drawCharacterGeometry(cmd, frameSlot, vp, unjVp, pUnjVp, shadowVp,
                                  currCamPos_, effectivePrevCamPos, ext, halfFovY, *weaponAttach->model, weaponGpu_, weaponPose,
                                  weaponBoneSsbos, headForward, headRight, trans, wire, overrideP, fwd, outl, shView);
        }
    };

    // 1. Directional Shadow Depth Pass (Reverse-Z D32_SFLOAT)
    target.beginShadowPass(cmd);
    if (charShadowPipeline_ != VK_NULL_HANDLE) {
        drawAttachedModels(shadowVp, shadowVp, effectivePrevUnjVp, false, false, charShadowPipeline_, false, false, VK_NULL_HANDLE);
    }
    target.endShadowPass(cmd);

    // 1.5. HGRP DepthOnly Pre-Pass (populates depth_ & executes Bayer dither / dissolve discard)
    target.beginDepthPrePass(cmd);
    if (splitActive) {
        if (!baseScene.depthPreDraws.empty()) {
            vkCmdSetScissor(cmd, 0, 1, &leftSc);
            drawPreparedDraws(cmd, baseScene.depthPreDraws);
        }
        if (!mainScene.depthPreDraws.empty()) {
            vkCmdSetScissor(cmd, 0, 1, &rightSc);
            drawPreparedDraws(cmd, mainScene.depthPreDraws);
        }
        vkCmdSetScissor(cmd, 0, 1, &fullSc);
    } else {
        drawPreparedDraws(cmd, mainScene.depthPreDraws);
    }
    target.endDepthPrePass(cmd);

    // 2. HGRP 5-Target G-Buffer + LOADed Reverse-Z Depth (Character + Weapon + HGBuffer VFX)
    target.beginGBufferPass(cmd);
    drawAttachedModels(currJitViewProj_, currUnjViewProj_, effectivePrevUnjVp, false, wireframe, VK_NULL_HANDLE, false, false, VK_NULL_HANDLE);
    if ((showGrid || pkg != nullptr) && !wireframe) {
        drawGroundDepth(cmd, frameSlot, currJitViewProj_, currCamPos_);
    }
    if (splitActive) {
        if (!baseScene.gbufferDraws.empty()) {
            vkCmdSetScissor(cmd, 0, 1, &leftSc);
            drawPreparedDraws(cmd, baseScene.gbufferDraws);
        }
        if (!mainScene.gbufferDraws.empty()) {
            vkCmdSetScissor(cmd, 0, 1, &rightSc);
            drawPreparedDraws(cmd, mainScene.gbufferDraws);
        }
        vkCmdSetScissor(cmd, 0, 1, &fullSc);
    } else {
        drawPreparedDraws(cmd, mainScene.gbufferDraws);
    }
    target.endGBufferPass(cmd);

    // 3. Depth Copy Pass (D32_SFLOAT -> R32_SFLOAT for _CameraDepthTexture & DeferredComp)
    target.runDepthCopyPass(cmd);

    // 4. HGRP Deferred Composition -> opaqueHdrCopy_ + seed hdrColor_
    DeferredCompUBO defUbo{};
    defUbo.viewProj = currJitViewProj_;
    defUbo.invViewProj = glm::inverse(currJitViewProj_);
    defUbo.shadowViewProj = shadowVp;
    defUbo.camPos = glm::vec4(currCamPos_, 1.0f);
    defUbo.lightDir = glm::vec4(lightDir, std::max(0.0005f, activeEnv_.shadowBias));
    defUbo.params = glm::vec4(showGrid ? 1.0f : 0.0f, static_cast<float>(activeEnv_.skyPreset),
                              1.0f / static_cast<float>(ViewportTarget::kShadowSize),
                              activeEnv_.renderSkybox ? 1.0f : 0.0f);
    defUbo.sunColorIntensity = glm::vec4(activeEnv_.sunColor, activeEnv_.sunIntensity);
    defUbo.ambientSkyIbl = glm::vec4(activeEnv_.ambientColor * activeEnv_.ambientIntensity, activeEnv_.iblIntensity);
    defUbo.skyHorizonShadow = glm::vec4(activeEnv_.skyHorizonColor, activeEnv_.shadowStrength);
    defUbo.fogColorDensity = glm::vec4(activeEnv_.fogColor, activeEnv_.fogEnabled ? activeEnv_.fogDensity : 0.0f);
    defUbo.fogParams = glm::vec4(activeEnv_.fogStartDist, activeEnv_.iblReflectionStrength, 0.0f, 0.0f);
    target.runDeferredCompositionPass(cmd, frameSlot, defUbo);

    // 5. Endfield Character+Weapon Forward -> Outlines -> Transparent -> Transparent/Refraction VFX & Gizmos
    target.beginScenePass(cmd);
    if (!wireframe) {
        const int effShade = hasChar ? charModel->shadingMode : (hasWeapon ? weaponAttach->model->shadingMode : 0);
        if (effShade == 0) {
            drawAttachedModels(currJitViewProj_, currUnjViewProj_, effectivePrevUnjVp, false, false, VK_NULL_HANDLE, true, false, target.shadowDepthView());
        }
        if (outlineEnabled && effShade <= 1) {
            drawAttachedModels(currJitViewProj_, currUnjViewProj_, effectivePrevUnjVp, false, false, VK_NULL_HANDLE, false, true, target.shadowDepthView());
        }
        drawAttachedModels(currJitViewProj_, currUnjViewProj_, effectivePrevUnjVp, true, false, VK_NULL_HANDLE, false, false, target.shadowDepthView());
    }
    if (showAxes) {
        drawWorldAxes(cmd, frameSlot, camera, ext);
    }
    auto anyUsesGrab = [](const std::vector<PreparedDraw>& ds) {
        for (const auto& d : ds) if (d.usesSceneColor) return true;
        return false;
    };
    const bool needPostCharGrab = splitActive
        ? (anyUsesGrab(baseScene.sceneDraws) || anyUsesGrab(mainScene.sceneDraws))
        : anyUsesGrab(mainScene.sceneDraws);

    if (splitActive) {
        if (hasChar) drawCharacterSkeletonLines(cmd, frameSlot, camera, ext, *charModel, lastCharPose_);

        auto firstGrabOf = [](const std::vector<PreparedDraw>& ds) -> std::size_t {
            for (std::size_t di = 0; di < ds.size(); ++di) {
                if (ds[di].usesSceneColor) return di;
            }
            return ds.size();
        };
        const std::size_t bGrab = firstGrabOf(baseScene.sceneDraws);
        const std::size_t mGrab = firstGrabOf(mainScene.sceneDraws);

        if (bGrab > 0) {
            std::vector<PreparedDraw> bPre(baseScene.sceneDraws.begin(), baseScene.sceneDraws.begin() + static_cast<std::ptrdiff_t>(bGrab));
            vkCmdSetScissor(cmd, 0, 1, &leftSc);
            drawPreparedDraws(cmd, bPre);
        }
        if (mGrab > 0) {
            std::vector<PreparedDraw> mPre(mainScene.sceneDraws.begin(), mainScene.sceneDraws.begin() + static_cast<std::ptrdiff_t>(mGrab));
            vkCmdSetScissor(cmd, 0, 1, &rightSc);
            drawPreparedDraws(cmd, mPre);
        }

        if (needPostCharGrab) {
            target.endScenePass(cmd);
            target.captureSceneColorAndDepthForRefraction(cmd);
            target.beginScenePass(cmd);
        }

        auto drawSplitTail = [&](const PreparedPackageScene& sc, std::size_t grabIdx, const VkRect2D& scissor) {
            vkCmdSetScissor(cmd, 0, 1, &scissor);
            if (grabIdx < sc.sceneDraws.size()) {
                std::vector<PreparedDraw> post(sc.sceneDraws.begin() + static_cast<std::ptrdiff_t>(grabIdx), sc.sceneDraws.end());
                drawPreparedDraws(cmd, post);
            }
            if (sc.pkg != nullptr && (showBoundsGizmo || showShapeGizmo)) {
                drawDebugGizmos(cmd, frameSlot, camera, ext, *sc.pkg, sc.mountRoot,
                                selectedNodeIndex, showBoundsGizmo, showShapeGizmo);
            }
        };
        drawSplitTail(baseScene, bGrab, leftSc);
        drawSplitTail(mainScene, mGrab, rightSc);
        vkCmdSetScissor(cmd, 0, 1, &fullSc);
    } else {
        if (hasChar) {
            drawCharacterSkeletonLines(cmd, frameSlot, camera, ext, *charModel, lastCharPose_);
        }
        std::size_t firstGrabIdx = mainScene.sceneDraws.size();
        for (std::size_t di = 0; di < mainScene.sceneDraws.size(); ++di) {
            if (mainScene.sceneDraws[di].usesSceneColor) {
                firstGrabIdx = di;
                break;
            }
        }
        if (firstGrabIdx < mainScene.sceneDraws.size()) {
            if (firstGrabIdx > 0) {
                std::vector<PreparedDraw> preDraws(mainScene.sceneDraws.begin(),
                    mainScene.sceneDraws.begin() + static_cast<std::ptrdiff_t>(firstGrabIdx));
                drawPreparedDraws(cmd, preDraws);
            }
            target.endScenePass(cmd);
            target.captureSceneColorAndDepthForRefraction(cmd);
            target.beginScenePass(cmd);
            std::vector<PreparedDraw> postDraws(mainScene.sceneDraws.begin() + static_cast<std::ptrdiff_t>(firstGrabIdx),
                mainScene.sceneDraws.end());
            drawPreparedDraws(cmd, postDraws);
        } else {
            drawPreparedDraws(cmd, mainScene.sceneDraws);
        }
        if (mainScene.pkg != nullptr && (showBoundsGizmo || showShapeGizmo)) {
            drawDebugGizmos(cmd, frameSlot, camera, ext, *mainScene.pkg, mainScene.mountRoot,
                            selectedNodeIndex, showBoundsGizmo, showShapeGizmo);
        }
    }
    target.endScenePass(cmd);

    prevUnjViewProj_ = currUnjViewProj_;
    prevCamPos_ = currCamPos_;
    hasPrevFrameCamera_ = true;
}

void EffectRenderer::preparePackageScene(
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
    ParticleSimulator* simOverride,
    EvaluatedPackagePose* poseOverride,
    bool countStats) {
    if (!appendToScene) {
        outScene = PreparedPackageScene{};
        outScene.pkg = pkg;
    }
    ParticleSimulator& activeSim = simOverride ? *simOverride : bundle.simulator;
    EvaluatedPackagePose& activePose = poseOverride ? *poseOverride : bundle.lastPkgPose;
    const bool hasChar = (charModel != nullptr && charModel->valid());
    auto resolveMountRootForPose = [&](const CharacterPoseResult& pose) -> glm::mat4 {
        if (!hasChar) return glm::mat4(1.0f);
        if (layerOverride != nullptr && layerOverride->mountBoneIndex >= 0 &&
            static_cast<std::size_t>(layerOverride->mountBoneIndex) < pose.boneWorldMatrices.size()) {
            const glm::mat4 boneW = pose.boneWorldMatrices[static_cast<std::size_t>(layerOverride->mountBoneIndex)];
            const glm::mat4 baseM = layerOverride->mountFollowRotation
                ? boneW
                : glm::translate(glm::mat4(1.0f), glm::vec3(boneW[3]));
            return baseM * glm::translate(glm::mat4(1.0f), layerOverride->mountLocalOffset) *
                   glm::mat4_cast(layerOverride->mountLocalRotation);
        }
        if (layerOverride != nullptr && layerOverride->mountBoneIndex < 0) {
            return pose.mountWorldMatrix * glm::translate(glm::mat4(1.0f), layerOverride->mountLocalOffset) *
                   glm::mat4_cast(layerOverride->mountLocalRotation);
        }
        return pose.mountWorldMatrix;
    };

    glm::mat4 currentMountRoot = resolveMountRootForPose(lastCharPose_);
    float triggerOffset = hasChar ? charModel->triggerOffsetSec : 0.0f;
    float triggerEnd = hasChar ? charModel->triggerEndSec : -1.0f;
    if (layerOverride != nullptr) {
        triggerOffset = layerOverride->triggerOffsetSec;
        triggerEnd = layerOverride->triggerEndSec;
    }
    if (!appendToScene) outScene.mountRoot = currentMountRoot;

    const float vfxLocalTime = timelineSeconds - triggerOffset;
    const float logicDelay = (pkg != nullptr && pkg->applyLogicDelay && pkg->effectSetting.present)
        ? pkg->effectSetting.delay
        : 0.0f;
    const float simAnimTime = std::max(0.0f, vfxLocalTime - logicDelay);
    const bool hasExplicitWindow = (layerOverride != nullptr) || hasChar;
    const bool beforeEnd = !hasExplicitWindow || triggerEnd < triggerOffset || timelineSeconds <= triggerEnd;
    const bool effectTriggered = !hasExplicitWindow || (vfxLocalTime >= 0.0f && beforeEnd);

    if (pkg == nullptr || pkg->nodes.empty() || !effectTriggered) {
        return;
    }

    auto applyBillboardOverrides = [&](EvaluatedPackagePose& pose) {
        const glm::vec3 camPos = camera.position();
        const glm::mat3 camBasis(glm::transpose(glm::mat3(camera.viewRotationMatrix())));
        for (std::size_t ni = 0; ni < pkg->nodes.size() && ni < pose.worldMatrices.size(); ++ni) {
            const auto& nd = pkg->nodes[ni];
            if (!nd.hasVfxBillboard) continue;
            glm::mat4& wm = pose.worldMatrices[ni];
            const glm::vec3 pos(wm[3]);
            const glm::vec3 sc(glm::length(glm::vec3(wm[0])), glm::length(glm::vec3(wm[1])), glm::length(glm::vec3(wm[2])));
            glm::vec3 toCam = camPos - pos;
            if (nd.billboardMode == 1 || nd.billboardMode == 2) toCam.y = 0.0f;
            glm::mat3 basis = camBasis;
            if (glm::length(toCam) > 1e-4f) {
                const glm::vec3 fwd = glm::normalize(toCam);
                const glm::vec3 upRef = (std::abs(fwd.y) > 0.98f) ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
                const glm::vec3 right = glm::normalize(glm::cross(upRef, fwd));
                const glm::vec3 up = glm::cross(fwd, right);
                basis = glm::mat3(right, up, fwd);
            }
            const glm::mat3 extraR = glm::mat3_cast(glm::quat(glm::radians(nd.billboardRotationDeg)));
            const glm::mat3 finalR = basis * extraR;
            wm[0] = glm::vec4(finalR[0] * sc.x, 0.0f);
            wm[1] = glm::vec4(finalR[1] * sc.y, 0.0f);
            wm[2] = glm::vec4(finalR[2] * sc.z, 0.0f);
        }
    };

    // Precompute posed world transforms, active states, and emission rate overrides across fixed 1/60s steps
    const int effMountIdx = (layerOverride != nullptr) ? layerOverride->mountBoneIndex : (hasChar ? charModel->mountBoneIndex : -1);
    const bool needDynamicPoses = (!pkg->animations.empty() && pkg->applyEffectAnim) || (hasChar && effMountIdx >= 0);
    auto makePoseSample = [&](const EvaluatedPackagePose& pose, std::size_t ni) -> ParticleSimulator::NodePoseSample {
        ParticleSimulator::NodePoseSample s;
        s.worldMatrix = (ni < pose.worldMatrices.size()) ? pose.worldMatrices[ni] : currentMountRoot;
        s.localScale = (ni < pose.localScales.size()) ? pose.localScales[ni] : glm::vec3(1.0f);
        s.active = (ni < pose.nodeActive.size()) ? pose.nodeActive[ni] : true;
        if (auto eit = pose.emissionRateOverrides.find(ni); eit != pose.emissionRateOverrides.end()) {
            s.emissionRateOverride = eit->second;
        }
        return s;
    };
    if (needDynamicPoses) {
        constexpr float kStepDt = 1.0f / 60.0f;
        const std::size_t maxSamples = static_cast<std::size_t>(std::clamp(simAnimTime / kStepDt + 4.0f, 2.0f, 3600.0f));
        std::vector<EvaluatedPackagePose> poseCache(maxSamples);
        std::vector<bool> cached(maxSamples, false);
        auto evalAtSample = [&](std::size_t frameIdx) -> const EvaluatedPackagePose& {
            frameIdx = std::min(frameIdx, maxSamples - 1);
            if (!cached[frameIdx]) {
                const float sampleAnimT = static_cast<float>(frameIdx) * kStepDt;
                glm::mat4 rootM(1.0f);
                if (hasChar) {
                    CharacterPoseResult cp;
                    CharacterLoader::evaluatePose(*charModel, sampleAnimT + logicDelay + triggerOffset, cp);
                    rootM = resolveMountRootForPose(cp);
                }
                AnimationEvaluator::evaluatePackagePose(*pkg, sampleAnimT, rootM, poseCache[frameIdx], hasChar);
                applyBillboardOverrides(poseCache[frameIdx]);
                cached[frameIdx] = true;
            }
            return poseCache[frameIdx];
        };
        activeSim.simulatePackage(*pkg, vfxLocalTime, [&](std::size_t ni, float animT) -> ParticleSimulator::NodePoseSample {
            const float safeT = std::max(0.0f, animT);
            const std::size_t idx = static_cast<std::size_t>(std::round(safeT / kStepDt));
            return makePoseSample(evalAtSample(idx), ni);
        });
    } else {
        AnimationEvaluator::evaluatePackagePose(*pkg, simAnimTime, currentMountRoot, activePose, hasChar);
        applyBillboardOverrides(activePose);
        activeSim.simulatePackage(*pkg, vfxLocalTime, [&](std::size_t ni, float) -> ParticleSimulator::NodePoseSample {
            return makePoseSample(activePose, ni);
        });
    }

    AnimationEvaluator::evaluatePackagePose(*pkg, simAnimTime, currentMountRoot, activePose, hasChar);
    applyBillboardOverrides(activePose);
    if (countStats) {
        stats_.aliveParticles += static_cast<std::uint32_t>(activeSim.totalAliveParticles());
    }

    std::unordered_map<std::string, std::size_t> nodeByTransformId;
    for (std::size_t ni = 0; ni < pkg->nodes.size(); ++ni) {
        if (!pkg->nodes[ni].transformIdentity.empty()) {
            nodeByTransformId[pkg->nodes[ni].transformIdentity] = ni;
        }
    }

    std::map<std::string, TextureAsset> texAssetMap;
    for (const auto& ta : pkg->textures) texAssetMap[ta.identity] = ta;

    std::vector<std::uint8_t> transformVars, perPass, shaderGlobals;
    fillSet0Globals(camera, target.extent(), vfxLocalTime, transformVars, perPass, shaderGlobals);
    const auto tvSlice = arena_.allocate(frameSlot, transformVars.data(), transformVars.size());
    const auto ppSlice = arena_.allocate(frameSlot, perPass.data(), perPass.size());
    const auto sgSlice = arena_.allocate(frameSlot, shaderGlobals.data(), shaderGlobals.size());

    struct QueuedDraw {
        std::int32_t renderQueue = 3000;
        float viewDist = 0.0f;
        std::size_t matIdx = 0;
        std::size_t nodeIndex = 0;
        std::uint64_t motionKey = 0;
        VkBuffer vbo = VK_NULL_HANDLE;
        VkDeviceSize vboOffset = 0;
        VkBuffer ibo = VK_NULL_HANDLE;
        VkDeviceSize iboOffset = 0;
        std::uint32_t indexCount = 0;
        std::uint32_t firstIndex = 0;
        std::int32_t vertexOffset = 0;
        glm::mat4 world{1.0f};
    };
    std::vector<QueuedDraw> draws;
    const glm::vec3 camPos = camera.position();
    const glm::mat4 camBillboardRot = glm::transpose(glm::mat3(camera.viewRotationMatrix()));
    const glm::vec3 camRight = glm::vec3(camBillboardRot[0]);
    const glm::vec3 camUp = glm::vec3(camBillboardRot[1]);
    const glm::vec3 camFwd = glm::vec3(camBillboardRot[2]);

    auto srgbToLinearChan = [](float c) -> float {
        if (c <= 0.0f) return 0.0f;
        if (c >= 1.0f) return c;
        return (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
    };
    auto srgbToLinearColor = [&](const glm::vec4& c) -> glm::vec4 {
        return {srgbToLinearChan(c.r), srgbToLinearChan(c.g), srgbToLinearChan(c.b), c.a};
    };

    auto resolveValidMaterial = [&](const std::string& matId, std::size_t& outMatIdx) -> bool {
        if (matId.empty()) return false;
        auto mit = pkg->materialIndexById.find(matId);
        if (mit == pkg->materialIndexById.end()) return false;
        outMatIdx = mit->second;
        if (outMatIdx >= matStates.size()) return false;
        return matStates[outMatIdx].valid;
    };

    auto buildParticleBillboardBatch = [&](const ParticleRendererData& pr, const std::vector<SimulatedParticle>& parts,
                                           std::size_t matIdx, std::size_t nodeIdx) {
        if (parts.empty()) return;
        std::vector<VfxVertex> verts;
        std::vector<std::uint32_t> inds;
        verts.reserve(parts.size() * 4);
        inds.reserve(parts.size() * 6);

        bool wantsAgeInUv2Z = false;
        for (const auto& vs : pr.vertexStreams) {
            if (vs.name == "AgePercent" || vs.name == "NormalizedAge") wantsAgeInUv2Z = true;
        }

        std::vector<std::size_t> sortOrder(parts.size());
        for (std::size_t i = 0; i < parts.size(); ++i) sortOrder[i] = i;
        std::stable_sort(sortOrder.begin(), sortOrder.end(), [&](std::size_t ia, std::size_t ib) {
            const float da = glm::dot(parts[ia].position - camPos, -camFwd);
            const float db = glm::dot(parts[ib].position - camPos, -camFwd);
            return da > db;
        });

        glm::vec3 sumPos(0.0f);
        for (std::size_t si : sortOrder) {
            const auto& sp = parts[si];
            sumPos += sp.position;
            glm::vec3 rAxis = camRight;
            glm::vec3 uAxis = camUp;
            glm::vec3 nAxis = -camFwd;
            if (pr.renderMode == 2) {
                rAxis = {1.0f, 0.0f, 0.0f};
                uAxis = {0.0f, 0.0f, 1.0f};
                nAxis = {0.0f, 1.0f, 0.0f};
            } else if (pr.renderMode == 3) {
                rAxis = glm::normalize(glm::vec3(camRight.x, 0.0f, camRight.z) + glm::vec3(1e-5f, 0.0f, 0.0f));
                uAxis = {0.0f, 1.0f, 0.0f};
                nAxis = glm::normalize(glm::cross(rAxis, uAxis));
            } else if (pr.renderMode == 1) {
                const float speed = glm::length(sp.velocity);
                if (speed > 1e-4f) {
                    const glm::vec3 vDir = sp.velocity / speed;
                    const float stretchLen = std::max(0.002f, sp.size3.y * pr.lengthScale + speed * pr.velocityScale);
                    uAxis = vDir * stretchLen;
                    rAxis = glm::normalize(glm::cross(vDir, -camFwd) + camRight * 1e-4f) * sp.size3.x;
                    nAxis = -camFwd;
                } else {
                    rAxis = camRight * sp.size3.x;
                    uAxis = camUp * std::max(0.002f, sp.size3.y * pr.lengthScale);
                }
            } else {
                glm::vec3 baseRight = camRight;
                glm::vec3 baseUp = camUp;
                if (pr.alignment == 2) {
                    const glm::mat3 emRot = glm::mat3_cast(sp.emitterWorldRot);
                    baseRight = emRot[0];
                    baseUp = emRot[1];
                    nAxis = emRot[2];
                } else if (pr.alignment == 1) {
                    baseRight = {1.0f, 0.0f, 0.0f};
                    baseUp = {0.0f, 1.0f, 0.0f};
                    nAxis = {0.0f, 0.0f, 1.0f};
                }
                const float c = std::cos(-sp.rotationRad.z);
                const float s = std::sin(-sp.rotationRad.z);
                rAxis = baseRight * c + baseUp * s;
                uAxis = -baseRight * s + baseUp * c;
            }

            const glm::vec3 sx = (pr.renderMode == 1) ? rAxis : (rAxis * sp.size3.x);
            const glm::vec3 sy = (pr.renderMode == 1) ? uAxis : (uAxis * sp.size3.y);
            const glm::vec3 pivotOff = sx * pr.pivot.x + sy * pr.pivot.y;
            const glm::vec3 center = sp.position - pivotOff;

            float u0 = sp.uvRect.x;
            float v0 = sp.uvRect.y;
            float u1 = u0 + sp.uvRect.z;
            float v1 = v0 + sp.uvRect.w;
            if (pr.flip.x > 0.5f) std::swap(u0, u1);
            if (pr.flip.y > 0.5f) std::swap(v0, v1);

            const glm::vec4 linColor = srgbToLinearColor(sp.color);
            const std::uint32_t baseV = static_cast<std::uint32_t>(verts.size());
            auto pushVert = [&](float qx, float qy, float u, float v, float u2, float v2) {
                VfxVertex vv{};
                vv.pos = center + sx * qx + sy * qy;
                vv.color = linColor;
                vv.uv01 = {u, v, wantsAgeInUv2Z ? sp.normalizedAge : u2, v2};
                vv.custom1 = sp.custom1;
                vv.custom2 = sp.custom2;
                vv.normal = {nAxis.x, nAxis.y, nAxis.z, 0.0f};
                vv.tangent = {rAxis.x, rAxis.y, rAxis.z, 1.0f};
                verts.push_back(vv);
            };
            pushVert(-0.5f, -0.5f, u0, v0, 0.0f, 0.0f);
            pushVert(-0.5f,  0.5f, u0, v1, 0.0f, 1.0f);
            pushVert( 0.5f,  0.5f, u1, v1, 1.0f, 1.0f);
            pushVert( 0.5f, -0.5f, u1, v0, 1.0f, 0.0f);

            inds.push_back(baseV + 0); inds.push_back(baseV + 1); inds.push_back(baseV + 2);
            inds.push_back(baseV + 0); inds.push_back(baseV + 2); inds.push_back(baseV + 3);
        }

        const auto vSlice = arena_.allocate(frameSlot, verts.data(), verts.size() * sizeof(VfxVertex));
        const auto iSlice = arena_.allocate(frameSlot, inds.data(), inds.size() * sizeof(std::uint32_t));
        if (vSlice.buffer == VK_NULL_HANDLE || iSlice.buffer == VK_NULL_HANDLE) return;

        const glm::vec3 meanPos = sumPos / static_cast<float>(parts.size());
        draws.push_back({
            pkg->materials[matIdx].renderQueue + pr.sortingOrder,
            glm::length(meanPos - camPos),
            matIdx,
            nodeIdx,
            (static_cast<std::uint64_t>(nodeIdx) << 20) | 0x10000ULL,
            vSlice.buffer,
            vSlice.offset,
            iSlice.buffer,
            iSlice.offset,
            static_cast<std::uint32_t>(inds.size()),
            0,
            0,
            glm::mat4(1.0f)
        });
    };

    auto queueMeshParticle = [&](const ParticleRendererData& pr, const SimulatedParticle& sp, std::size_t matIdx, std::size_t nodeIdx, std::uint32_t subSerial) {
        const GpuMesh* meshPtr = &quadMesh_;
        const MeshAsset* meshAssetPtr = nullptr;
        if (!pr.meshIdentity.empty()) {
            if (auto git = bundle.meshIndexById.find(pr.meshIdentity); git != bundle.meshIndexById.end() && bundle.meshes[git->second].totalIndices > 0) {
                meshPtr = &bundle.meshes[git->second];
                if (git->second < pkg->meshes.size()) {
                    meshAssetPtr = &pkg->meshes[git->second];
                }
            }
        }
        glm::mat4 alignM(1.0f);
        if (pr.alignment == 2) {
            alignM = glm::mat4_cast(sp.emitterWorldRot);
        } else if (pr.alignment == 0 || pr.alignment == 3) {
            const glm::vec3 toCam = (pr.alignment == 3) ? (camPos - sp.position) : (-camFwd);
            const float dLen = glm::length(toCam);
            if (dLen > 1e-4f) {
                const glm::vec3 fwd = toCam / dLen;
                const glm::vec3 upRef = (std::abs(fwd.y) > 0.98f) ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
                const glm::vec3 right = glm::normalize(glm::cross(upRef, fwd));
                const glm::vec3 up = glm::cross(fwd, right);
                alignM[0] = glm::vec4(right, 0.0f);
                alignM[1] = glm::vec4(up, 0.0f);
                alignM[2] = glm::vec4(fwd, 0.0f);
            }
        } else if (pr.alignment == 4) {
            const float vLen = glm::length(sp.velocity);
            if (vLen > 1e-4f) {
                const glm::vec3 fwd = sp.velocity / vLen;
                const glm::vec3 upRef = (std::abs(fwd.y) > 0.98f) ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
                const glm::vec3 right = glm::normalize(glm::cross(upRef, fwd));
                const glm::vec3 up = glm::cross(fwd, right);
                alignM[0] = glm::vec4(right, 0.0f);
                alignM[1] = glm::vec4(up, 0.0f);
                alignM[2] = glm::vec4(fwd, 0.0f);
            }
        }
        const glm::mat4 particleRotM =
            glm::rotate(glm::mat4(1.0f), sp.rotationRad.y, glm::vec3(0.0f, 1.0f, 0.0f)) *
            glm::rotate(glm::mat4(1.0f), sp.rotationRad.x, glm::vec3(1.0f, 0.0f, 0.0f)) *
            glm::rotate(glm::mat4(1.0f), sp.rotationRad.z, glm::vec3(0.0f, 0.0f, 1.0f));
        const glm::vec3 flipSign(pr.flip.x > 0.5f ? -1.0f : 1.0f,
                                 pr.flip.y > 0.5f ? -1.0f : 1.0f,
                                 pr.flip.z > 0.5f ? -1.0f : 1.0f);
        const glm::mat4 world = glm::translate(glm::mat4(1.0f), sp.position) *
                                (alignM * particleRotM) *
                                glm::scale(glm::mat4(1.0f), sp.size3 * flipSign) *
                                glm::translate(glm::mat4(1.0f), -pr.pivot);

        const glm::vec4 linColor = srgbToLinearColor(sp.color);
        VkBuffer vbo = meshPtr->vertexBuffer.handle();
        VkDeviceSize vboOff = 0;
        const bool needVertPatch = (linColor != glm::vec4(1.0f) || sp.custom1 != glm::vec4(0.0f) ||
                                    sp.custom2 != glm::vec4(0.0f) || sp.uvRect != glm::vec4(0, 0, 1, 1) ||
                                    (meshAssetPtr != nullptr && !meshAssetPtr->uv2.empty()));
        if (needVertPatch && meshAssetPtr != nullptr && !meshAssetPtr->vertices.empty()) {
            std::vector<VfxVertex> patched = meshAssetPtr->vertices;
            const bool hasUv2 = (meshAssetPtr->uv2.size() == patched.size());
            for (std::size_t vi = 0; vi < patched.size(); ++vi) {
                auto& v = patched[vi];
                v.color *= linColor;
                v.custom1 = (sp.custom1 != glm::vec4(0.0f)) ? sp.custom1 : (hasUv2 ? meshAssetPtr->uv2[vi] : glm::vec4(0.0f));
                v.custom2 = sp.custom2;
                v.uv01.x = sp.uvRect.x + v.uv01.x * sp.uvRect.z;
                v.uv01.y = sp.uvRect.y + v.uv01.y * sp.uvRect.w;
            }
            const auto vSlice = arena_.allocate(frameSlot, patched.data(), patched.size() * sizeof(VfxVertex));
            if (vSlice.buffer != VK_NULL_HANDLE) {
                vbo = vSlice.buffer;
                vboOff = vSlice.offset;
            }
        }
        draws.push_back({
            pkg->materials[matIdx].renderQueue + pr.sortingOrder,
            glm::length(sp.position - camPos),
            matIdx,
            nodeIdx,
            (static_cast<std::uint64_t>(nodeIdx) << 20) | static_cast<std::uint64_t>(subSerial & 0xFFFFFu),
            vbo,
            vboOff,
            meshPtr->indexBuffer.handle(),
            0,
            meshPtr->totalIndices,
            0,
            0,
            world
        });
    };

    auto buildTrailRibbonBatch = [&](const ParticleRendererData& pr,
                                     const std::vector<SimulatedTrailRibbon>& ribbons,
                                     std::size_t trailMatIdx,
                                     std::size_t nodeIdx) {
        if (ribbons.empty()) return;
        std::vector<VfxVertex> verts;
        std::vector<std::uint32_t> inds;
        glm::vec3 sumPos(0.0f);
        std::size_t sumCount = 0;

        for (const auto& rb : ribbons) {
            const std::size_t m = rb.points.size();
            if (m < 2) continue;
            const std::uint32_t baseV = static_cast<std::uint32_t>(verts.size());
            float cumDist = 0.0f;
            const float safeTotal = std::max(1e-4f, rb.totalLength);

            for (std::size_t i = 0; i < m; ++i) {
                const auto& pt = rb.points[i];
                sumPos += pt.position;
                ++sumCount;
                if (i > 0) cumDist += glm::length(pt.position - rb.points[i - 1].position);

                const glm::vec3 tangentDir = (i + 1 < m)
                    ? ((i > 0) ? (rb.points[i + 1].position - rb.points[i - 1].position) : (rb.points[i + 1].position - pt.position))
                    : (pt.position - rb.points[i - 1].position);
                const float tLen = glm::length(tangentDir);
                const glm::vec3 fwd = (tLen > 1e-5f) ? (tangentDir / tLen) : camRight;
                const glm::vec3 viewDir = glm::normalize(camPos - pt.position + glm::vec3(1e-5f));
                glm::vec3 side = glm::cross(viewDir, fwd);
                const float sLen = glm::length(side);
                side = (sLen > 1e-5f) ? (side / sLen) : camUp;

                const float halfW = pt.width * 0.5f;
                float uCoord = cumDist / safeTotal;
                if (rb.textureMode == 1) uCoord = cumDist;
                else if (rb.textureMode == 2) uCoord = static_cast<float>(i) / static_cast<float>(m - 1);
                else if (rb.textureMode == 3) uCoord = static_cast<float>(i);

                auto pushSide = [&](float sign, float vCoord) {
                    VfxVertex vv{};
                    if (pt.hasBladeEdges) {
                        vv.pos = (sign < 0.0f) ? pt.bladeHilt : pt.bladeTip;
                        const glm::vec3 span = pt.bladeTip - pt.bladeHilt;
                        const glm::vec3 bNorm = glm::normalize(glm::cross(fwd, span) + glm::vec3(1e-5f));
                        vv.normal = {bNorm.x, bNorm.y, bNorm.z, 0.0f};
                    } else {
                        vv.pos = pt.position + side * (halfW * sign);
                        vv.normal = {viewDir.x, viewDir.y, viewDir.z, 0.0f};
                    }
                    vv.color = srgbToLinearColor(pt.color);
                    vv.uv01 = {uCoord, vCoord, uCoord, vCoord};
                    vv.custom1 = rb.custom1;
                    vv.custom2 = rb.custom2;
                    vv.tangent = {fwd.x, fwd.y, fwd.z, 1.0f};
                    verts.push_back(vv);
                };
                pushSide(-1.0f, 0.0f);
                pushSide( 1.0f, 1.0f);

                if (i + 1 < m) {
                    const std::uint32_t v0 = baseV + static_cast<std::uint32_t>(i * 2);
                    inds.push_back(v0 + 0); inds.push_back(v0 + 1); inds.push_back(v0 + 3);
                    inds.push_back(v0 + 0); inds.push_back(v0 + 3); inds.push_back(v0 + 2);
                }
            }
        }
        if (verts.empty() || inds.empty()) return;
        const auto vSlice = arena_.allocate(frameSlot, verts.data(), verts.size() * sizeof(VfxVertex));
        const auto iSlice = arena_.allocate(frameSlot, inds.data(), inds.size() * sizeof(std::uint32_t));
        if (vSlice.buffer == VK_NULL_HANDLE || iSlice.buffer == VK_NULL_HANDLE) return;

        const glm::vec3 meanPos = sumPos / static_cast<float>(std::max<std::size_t>(1u, sumCount));
        draws.push_back({
            pkg->materials[trailMatIdx].renderQueue + pr.sortingOrder,
            glm::length(meanPos - camPos),
            trailMatIdx,
            nodeIdx,
            (static_cast<std::uint64_t>(nodeIdx) << 20) | 0x20000ULL,
            vSlice.buffer,
            vSlice.offset,
            iSlice.buffer,
            iSlice.offset,
            static_cast<std::uint32_t>(inds.size()),
            0,
            0,
            glm::mat4(1.0f)
        });
    };

    for (std::size_t ni = 0; ni < pkg->nodes.size(); ++ni) {
        if (!pkg->isNodeRenderableForFrame(static_cast<std::int32_t>(ni), &activePose.nodeActive)) continue;
        const auto& node = pkg->nodes[ni];
        if (countStats) stats_.visibleNodes++;

        if (node.hasParticleRenderer && node.particleRenderer.enabled && node.particleRenderer.renderMode != 5 &&
            (!node.hasParticleSystem || node.particleSystem.enabled)) {
            if (node.particleRenderer.materialIdentities.empty()) continue;
            std::size_t matIdx = 0;
            if (!resolveValidMaterial(node.particleRenderer.materialIdentities[0], matIdx)) continue;

            if (const auto* emitter = activeSim.findEmitter(ni)) {
                if (node.particleRenderer.renderMode == 4) {
                    std::uint32_t psIdx = 0;
                    for (const auto& sp : emitter->particles) {
                        queueMeshParticle(node.particleRenderer, sp, matIdx, ni, psIdx++);
                    }
                } else {
                    buildParticleBillboardBatch(node.particleRenderer, emitter->particles, matIdx, ni);
                }
                if (!emitter->trailRibbons.empty()) {
                    const std::string& tMatId =
                        (node.particleRenderer.materialIdentities.size() >= 2 && !node.particleRenderer.materialIdentities[1].empty())
                        ? node.particleRenderer.materialIdentities[1]
                        : node.particleRenderer.materialIdentities[0];
                    std::size_t tMatIdx = matIdx;
                    if (resolveValidMaterial(tMatId, tMatIdx)) {
                        buildTrailRibbonBatch(node.particleRenderer, emitter->trailRibbons, tMatIdx, ni);
                    }
                }
            } else if (!node.hasParticleSystem) {
                const glm::mat4 nw = (ni < activePose.worldMatrices.size()) ? activePose.worldMatrices[ni] : node.worldMatrix;
                SimulatedParticle fallback;
                fallback.position = glm::vec3(nw[3]);
                fallback.size3 = (ni < activePose.localScales.size()) ? activePose.localScales[ni] : node.localScale;
                fallback.emitterWorldRot = glm::normalize(glm::quat_cast(nw));
                if (node.particleRenderer.renderMode == 4) {
                    queueMeshParticle(node.particleRenderer, fallback, matIdx, ni, 0);
                } else {
                    buildParticleBillboardBatch(node.particleRenderer, {fallback}, matIdx, ni);
                }
            }
        } else if (node.hasVfxTrailRenderer && node.vfxTrailRenderer.enabled && !node.staticMaterialIdentities.empty()) {
            if (const auto* emitter = activeSim.findEmitter(ni); emitter && !emitter->trailRibbons.empty()) {
                std::size_t matIdx = 0;
                if (resolveValidMaterial(node.staticMaterialIdentities[0], matIdx)) {
                    ParticleRendererData tmpPr{};
                    buildTrailRibbonBatch(tmpPr, emitter->trailRibbons, matIdx, ni);
                }
            }
        } else if (node.hasMeshRenderer && !node.staticMaterialIdentities.empty() && !node.staticMeshIdentity.empty()) {
            if (auto git = bundle.meshIndexById.find(node.staticMeshIdentity); git != bundle.meshIndexById.end() && bundle.meshes[git->second].totalIndices > 0) {
                const auto& mesh = bundle.meshes[git->second];
                const glm::mat4 nw = (ni < activePose.worldMatrices.size()) ? activePose.worldMatrices[ni] : node.worldMatrix;
                const std::size_t subCount = std::max<std::size_t>(1u, mesh.submeshes.size());
                for (std::size_t si = 0; si < subCount; ++si) {
                    const std::string& matId = node.staticMaterialIdentities[std::min(si, node.staticMaterialIdentities.size() - 1)];
                    std::size_t matIdx = 0;
                    if (!resolveValidMaterial(matId, matIdx)) continue;
                    const std::uint32_t fIdx = (si < mesh.submeshes.size()) ? mesh.submeshes[si].firstIndex : 0u;
                    const std::uint32_t iCnt = (si < mesh.submeshes.size()) ? mesh.submeshes[si].indexCount : mesh.totalIndices;
                    const std::int32_t bVtx = (si < mesh.submeshes.size()) ? static_cast<std::int32_t>(mesh.submeshes[si].baseVertex) : 0;
                    if (iCnt == 0) continue;
                    draws.push_back({
                        pkg->materials[matIdx].renderQueue,
                        glm::length(glm::vec3(nw[3]) - camPos),
                        matIdx,
                        ni,
                        (static_cast<std::uint64_t>(ni) << 20) | static_cast<std::uint64_t>(si),
                        mesh.vertexBuffer.handle(),
                        0,
                        mesh.indexBuffer.handle(),
                        0,
                        iCnt,
                        fIdx,
                        bVtx,
                        nw
                    });
                }
            }
        } else if (node.hasLineRenderer && node.lineRenderer.enabled && node.lineRenderer.positions.size() >= 2 &&
                   !node.lineRenderer.materialIdentities.empty()) {
            std::size_t matIdx = 0;
            if (resolveValidMaterial(node.lineRenderer.materialIdentities[0], matIdx)) {
                const auto& lr = node.lineRenderer;
                const glm::mat4 nw = (ni < activePose.worldMatrices.size()) ? activePose.worldMatrices[ni] : node.worldMatrix;
                SimulatedTrailRibbon lrRibbon;
                lrRibbon.textureMode = lr.textureMode;
                lrRibbon.worldSpace = true;
                const std::size_t pc = lr.positions.size();
                for (std::size_t pi = 0; pi < pc; ++pi) {
                    const float u = (pc > 1) ? static_cast<float>(pi) / static_cast<float>(pc - 1) : 0.0f;
                    SimulatedTrailPoint tp;
                    tp.position = lr.useWorldSpace ? lr.positions[pi] : glm::vec3(nw * glm::vec4(lr.positions[pi], 1.0f));
                    const float wc = lr.widthCurve.keys.empty() ? 1.0f : lr.widthCurve.evaluate(u);
                    tp.width = std::max(0.002f, lr.widthMultiplier * wc);
                    tp.color = (lr.colorGradient.colorKeys.empty() && lr.colorGradient.alphaKeys.empty())
                        ? glm::vec4(1.0f) : lr.colorGradient.evaluate(u);
                    lrRibbon.points.push_back(tp);
                    if (pi > 0) lrRibbon.totalLength += glm::length(lrRibbon.points[pi].position - lrRibbon.points[pi - 1].position);
                }
                if (lr.loop && lrRibbon.points.size() >= 2) {
                    auto firstPt = lrRibbon.points.front();
                    lrRibbon.totalLength += glm::length(firstPt.position - lrRibbon.points.back().position);
                    lrRibbon.points.push_back(firstPt);
                }
                ParticleRendererData tmpPr{};
                tmpPr.sortingOrder = lr.sortingOrder;
                buildTrailRibbonBatch(tmpPr, {lrRibbon}, matIdx, ni);
            }
        } else if (node.hasSkinnedMeshRenderer && node.skinnedMeshRenderer.enabled &&
                   !node.skinnedMeshRenderer.meshIdentity.empty() && !node.skinnedMeshRenderer.materialIdentities.empty()) {
            const auto& sr = node.skinnedMeshRenderer;
            auto git = bundle.meshIndexById.find(sr.meshIdentity);
            if (git != bundle.meshIndexById.end() && git->second < pkg->meshes.size() && bundle.meshes[git->second].totalIndices > 0) {
                const auto& cpuMesh = pkg->meshes[git->second];
                const auto& gpuMesh = bundle.meshes[git->second];
                const glm::mat4 nw = (ni < activePose.worldMatrices.size()) ? activePose.worldMatrices[ni] : node.worldMatrix;
                VkBuffer vbo = gpuMesh.vertexBuffer.handle();
                VkDeviceSize vboOff = 0;
                glm::mat4 rootBoneMat = nw;
                if (!sr.rootBoneIdentity.empty()) {
                    if (auto rbit = nodeByTransformId.find(sr.rootBoneIdentity); rbit != nodeByTransformId.end() &&
                        rbit->second < activePose.worldMatrices.size()) {
                        rootBoneMat = activePose.worldMatrices[rbit->second];
                    }
                }
                if (!cpuMesh.skinBoneIndices.empty() && !sr.boneTransformIdentities.empty() &&
                    cpuMesh.skinBoneIndices.size() == cpuMesh.vertices.size()) {
                    std::vector<glm::mat4> boneMats(sr.boneTransformIdentities.size(), glm::mat4(1.0f));
                    for (std::size_t bi = 0; bi < sr.boneTransformIdentities.size(); ++bi) {
                        if (auto bit = nodeByTransformId.find(sr.boneTransformIdentities[bi]); bit != nodeByTransformId.end()) {
                            const std::size_t bni = bit->second;
                            const glm::mat4 restW = pkg->nodes[bni].worldMatrix;
                            const glm::mat4 currW = (bni < activePose.worldMatrices.size()) ? activePose.worldMatrices[bni] : restW;
                            boneMats[bi] = currW * glm::inverse(restW);
                        }
                    }
                    std::vector<VfxVertex> skinned = cpuMesh.vertices;
                    for (std::size_t vi = 0; vi < skinned.size(); ++vi) {
                        const auto& idx4 = cpuMesh.skinBoneIndices[vi];
                        const auto& w4 = cpuMesh.skinBoneWeights[vi];
                        glm::mat4 m(0.0f);
                        float wSum = 0.0f;
                        for (int k = 0; k < 4; ++k) {
                            const float w = w4[k];
                            const int bIdx = idx4[k];
                            if (w > 1e-5f && bIdx >= 0 && static_cast<std::size_t>(bIdx) < boneMats.size()) {
                                m += boneMats[static_cast<std::size_t>(bIdx)] * w;
                                wSum += w;
                            }
                        }
                        if (wSum > 1e-5f) {
                            m /= wSum;
                            skinned[vi].pos = glm::vec3(m * glm::vec4(skinned[vi].pos, 1.0f));
                            const glm::mat3 rm(m);
                            const glm::vec3 n = rm * glm::vec3(skinned[vi].normal);
                            if (glm::length(n) > 1e-5f) skinned[vi].normal = glm::vec4(glm::normalize(n), skinned[vi].normal.w);
                        }
                    }
                    const auto vSlice = arena_.allocate(frameSlot, skinned.data(), skinned.size() * sizeof(VfxVertex));
                    if (vSlice.buffer != VK_NULL_HANDLE) {
                        vbo = vSlice.buffer;
                        vboOff = vSlice.offset;
                    }
                }
                const std::size_t subCount = std::max<std::size_t>(1u, gpuMesh.submeshes.size());
                for (std::size_t si = 0; si < subCount; ++si) {
                    const std::string& matId = sr.materialIdentities[std::min(si, sr.materialIdentities.size() - 1)];
                    std::size_t matIdx = 0;
                    if (!resolveValidMaterial(matId, matIdx)) continue;
                    const std::uint32_t fIdx = (si < gpuMesh.submeshes.size()) ? gpuMesh.submeshes[si].firstIndex : 0u;
                    const std::uint32_t iCnt = (si < gpuMesh.submeshes.size()) ? gpuMesh.submeshes[si].indexCount : gpuMesh.totalIndices;
                    const std::int32_t bVtx = (si < gpuMesh.submeshes.size()) ? static_cast<std::int32_t>(gpuMesh.submeshes[si].baseVertex) : 0;
                    if (iCnt == 0) continue;
                    draws.push_back({
                        pkg->materials[matIdx].renderQueue + sr.sortingOrder,
                        glm::length(glm::vec3(rootBoneMat[3]) - camPos),
                        matIdx,
                        ni,
                        (static_cast<std::uint64_t>(ni) << 20) | static_cast<std::uint64_t>(si),
                        vbo,
                        vboOff,
                        gpuMesh.indexBuffer.handle(),
                        0,
                        iCnt,
                        fIdx,
                        bVtx,
                        rootBoneMat
                    });
                }
            }
        }
    }

    auto buildPreparedDrawForState = [&](MaterialGpuState& st, const QueuedDraw& draw, const ShaderAsset* shaderPtr,
                                         const MaterialAsset& mat, bool repackNeeded, bool transientAnimUbo,
                                         const LinearDynamicArena::Slice& drawSlice, PreparedDraw& outPd) -> bool {
        const bool negativeWinding = (glm::determinant(glm::mat3(draw.world)) < 0.0f);
        VkPipeline pipe = getOrCreateMaterialPipeline(st, shaderPtr, mat, wireframe, negativeWinding);
        if (pipe == VK_NULL_HANDLE) return false;
        stats_.activePipelines++;

        std::vector<std::uint8_t> transientUbo;
        if (repackNeeded || st.packedUbo.empty()) {
            auto packNamedCb = [&](const char* cbName, std::vector<std::uint8_t>& dstBytes, std::size_t fallbackZeroSize) {
                const ParamConstantBufferMeta* commonCb = nullptr;
                if (shaderPtr != nullptr) {
                    const int sIdx = (st.subShaderIndex >= 0) ? st.subShaderIndex
                                     : (mat.matchedVariants.empty() ? -1 : mat.matchedVariants[0].subShaderIndex);
                    const int pIdx = (st.passIndex >= 0) ? st.passIndex
                                     : (mat.matchedVariants.empty() ? -1 : mat.matchedVariants[0].passIndex);
                    if (sIdx >= 0 && static_cast<std::size_t>(sIdx) < shaderPtr->subShaders.size()) {
                        const auto& ss = shaderPtr->subShaders[static_cast<std::size_t>(sIdx)];
                        if (pIdx >= 0 && static_cast<std::size_t>(pIdx) < ss.passes.size()) {
                            commonCb = ss.passes[static_cast<std::size_t>(pIdx)].findCommonCb(cbName);
                        }
                    }
                }
                const auto* cb = st.params.findCb(cbName);
                if (cb != nullptr || commonCb != nullptr) {
                    static const ParamConstantBufferMeta kEmptyCb{};
                    EffectPackageLoader::packUnityPerMaterial(cb ? *cb : kEmptyCb, shaderPtr, mat, texAssetMap, dstBytes, commonCb);
                } else if (fallbackZeroSize > 0) {
                    dstBytes.assign(fallbackZeroSize, 0);
                } else {
                    dstBytes.clear();
                }
            };
            if (transientAnimUbo && !st.packedUbo.empty()) {
                packNamedCb("UnityPerMaterial", transientUbo, 256);
            } else {
                packNamedCb("UnityPerMaterial", st.packedUbo, 256);
                packNamedCb("$Globals", st.packedGlobalsUbo, 0);
            }
        }
        const std::vector<std::uint8_t>& matBytes = (!transientUbo.empty()) ? transientUbo : st.packedUbo;
        const auto matUboSlice = arena_.allocate(frameSlot, matBytes.data(), matBytes.size());
        const LinearDynamicArena::Slice globalsSlice = st.packedGlobalsUbo.empty()
            ? LinearDynamicArena::Slice{zeroDummyBuffer_.handle(), 0, zeroDummyBuffer_.size()}
            : arena_.allocate(frameSlot, st.packedGlobalsUbo.data(), st.packedGlobalsUbo.size());

        std::array<VkDescriptorSet, 4> sets{
            allocateSet(frameSlot, st.setLayouts[0]),
            allocateSet(frameSlot, st.setLayouts[1]),
            allocateSet(frameSlot, st.setLayouts[2]),
            allocateSet(frameSlot, st.setLayouts[3])
        };

        std::vector<VkDescriptorBufferInfo> bufInfos;
        std::vector<VkDescriptorImageInfo> imgInfos;
        bufInfos.reserve(64);
        imgInfos.reserve(80);
        std::vector<VkWriteDescriptorSet> writes;
        writes.reserve(80);

        auto writeBuf = [&](VkDescriptorSet dstSet, std::uint32_t binding, VkDescriptorType type, VkBuffer b, VkDeviceSize off, VkDeviceSize rng) {
            bufInfos.push_back({b, off, rng});
            VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            w.dstSet = dstSet; w.dstBinding = binding; w.descriptorCount = 1; w.descriptorType = type;
            w.pBufferInfo = &bufInfos.back();
            writes.push_back(w);
        };
        auto writeImg = [&](VkDescriptorSet dstSet, std::uint32_t binding, VkDescriptorType type, VkImageView view, VkSampler smp) {
            imgInfos.push_back({smp, view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL});
            VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            w.dstSet = dstSet; w.dstBinding = binding; w.descriptorCount = 1; w.descriptorType = type;
            w.pImageInfo = &imgInfos.back();
            writes.push_back(w);
        };
        auto writeBufferBinding = [&](VkDescriptorSet dstSet, const ParamBindingMeta& b) {
            if (b.descriptorType == 7) {
                writeBuf(dstSet, static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                         zeroDummyBuffer_.handle(), 0, zeroDummyBuffer_.size());
                return;
            }
            if (b.name == "_TransformVariables") {
                writeBuf(dstSet, static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, tvSlice.buffer, tvSlice.offset, tvSlice.range);
            } else if (b.name == "_PerPassConstants") {
                writeBuf(dstSet, static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, ppSlice.buffer, ppSlice.offset, ppSlice.range);
            } else if (b.name == "ShaderVariablesGlobal") {
                writeBuf(dstSet, static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, sgSlice.buffer, sgSlice.offset, sgSlice.range);
            } else if (b.name == "UnityPerMaterial") {
                writeBuf(dstSet, static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, matUboSlice.buffer, matUboSlice.offset, matUboSlice.range);
            } else if (b.name == "UnityPerDraw") {
                writeBuf(dstSet, static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, drawSlice.buffer, drawSlice.offset, drawSlice.range);
            } else if (b.name == "$Globals") {
                writeBuf(dstSet, static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, globalsSlice.buffer, globalsSlice.offset, globalsSlice.range);
            } else {
                writeBuf(dstSet, static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, zeroDummyBuffer_.handle(), 0, zeroDummyBuffer_.size());
            }
        };

        const bool allowFeedbackViews = (!st.isGBufferPass && !st.isDepthPrePass);
        if (const auto* ds0 = st.params.findSet(0)) {
            for (const auto& b : ds0->bindings) {
                if (b.descriptorType == 0) {
                    auto sit = globalSamplers_.find(b.name);
                    VkSampler smp = (sit != globalSamplers_.end()) ? sit->second : dummyWhite2D_.sampler;
                    writeImg(sets[0], static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_SAMPLER, VK_NULL_HANDLE, smp);
                } else if (b.descriptorType == 2) {
                    const std::uint32_t dim = (b.packedInfo >> 8) & 0xFFu;
                    VkImageView view = dummyBlack2D_.image.view();
                    if (dim == 3) {
                        view = dummy3D_.image.view();
                    } else if (dim == 4) {
                        view = (envCubemap_.image.handle() != VK_NULL_HANDLE) ? envCubemap_.image.view() : dummyCube_.image.view();
                    } else if (dim == 5) {
                        view = dummy2DArray_.image.view();
                    } else if (allowFeedbackViews && b.name == "_CameraDepthTexture" && target.sceneDepthCopyView() != VK_NULL_HANDLE) {
                        view = target.sceneDepthCopyView();
                    } else if (allowFeedbackViews &&
                               (b.name == "_SceneColorTexture" || b.name == "_GrabTexture" || b.name == "_CameraOpaqueTexture") &&
                               target.opaqueHdrCopyView() != VK_NULL_HANDLE) {
                        view = target.opaqueHdrCopyView();
                    } else if (allowFeedbackViews && b.name == "_GBufferTexture1" && target.gbufNormalView() != VK_NULL_HANDLE) {
                        view = target.gbufNormalView();
                    } else if (b.name.find("Shadow") != std::string::npos) {
                        view = (dim == 2 && target.shadowDepthView() != VK_NULL_HANDLE)
                            ? target.shadowDepthView()
                            : dummyWhite2D_.image.view();
                    }
                    writeImg(sets[0], static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, view, VK_NULL_HANDLE);
                } else {
                    writeBufferBinding(sets[0], b);
                }
            }
        }

        if (const auto* ds1 = st.params.findSet(1)) {
            auto findMatTex = [&](const std::string& propName, std::uint32_t dim) -> const UploadedTexture* {
                const UploadedTexture* fallback = (dim == 3) ? &dummy3D_
                                                : (dim == 4) ? &dummyCube_
                                                : (dim == 5) ? &dummy2DArray_
                                                : ((propName == "_MainTex") ? &dummyWhite2D_ : &dummyBlack2D_);
                for (const auto& tp : mat.texProps) {
                    if (tp.name == propName && !tp.textureIdentity.empty()) {
                        if (auto tit = bundle.texIndexById.find(tp.textureIdentity); tit != bundle.texIndexById.end()) {
                            const auto& ut = bundle.textures[tit->second];
                            if (dim >= 3 && ut.dimension != static_cast<int>(dim)) {
                                return fallback;
                            }
                            return &ut;
                        }
                    }
                }
                return fallback;
            };
            for (const auto& b : ds1->bindings) {
                if (b.descriptorType == 6 || b.descriptorType == 7) {
                    writeBufferBinding(sets[1], b);
                } else if (b.descriptorType == 2) {
                    const std::uint32_t dim = (b.packedInfo >> 8) & 0xFFu;
                    const auto* tex = findMatTex(b.name, dim);
                    writeImg(sets[1], static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, tex->image.view(), VK_NULL_HANDLE);
                } else if (b.descriptorType == 0) {
                    const std::uint32_t dim = (b.packedInfo >> 8) & 0xFFu;
                    const auto* tex = findMatTex(b.name, dim);
                    writeImg(sets[1], static_cast<std::uint32_t>(b.binding), VK_DESCRIPTOR_TYPE_SAMPLER, VK_NULL_HANDLE, tex->sampler);
                }
            }
        }

        for (int s = 2; s <= 3; ++s) {
            if (const auto* dsn = st.params.findSet(s)) {
                for (const auto& b : dsn->bindings) {
                    writeBufferBinding(sets[s], b);
                }
            }
        }

        if (!writes.empty()) {
            vkUpdateDescriptorSets(device_.device(), static_cast<std::uint32_t>(writes.size()), writes.data(), 0, nullptr);
        }

        outPd.renderQueue = draw.renderQueue;
        outPd.viewDist = draw.viewDist;
        outPd.usesSceneColor = st.usesSceneColorTex;
        outPd.pipeline = pipe;
        outPd.pipelineLayout = st.pipelineLayout;
        outPd.descriptorSets = sets;
        outPd.vbo = draw.vbo;
        outPd.vboOffset = draw.vboOffset;
        outPd.ibo = draw.ibo;
        outPd.iboOffset = draw.iboOffset;
        outPd.indexCount = draw.indexCount;
        outPd.firstIndex = draw.firstIndex;
        outPd.vertexOffset = draw.vertexOffset;
        return true;
    };

    const bool trackMotion = (pkg != nullptr && matStates.data() == bundle.materialStates.data());
    if (trackMotion && bundle.prevVfxPkg != pkg) {
        bundle.prevVfxDrawWorlds.clear();
        bundle.prevVfxPkg = pkg;
    }
    std::unordered_map<std::uint64_t, glm::mat4> currVfxWorlds;

    for (const auto& draw : draws) {
        auto& baseMat = pkg->materials[draw.matIdx];
        auto& rootState = matStates[draw.matIdx];

        const ShaderAsset* shaderPtr = nullptr;
        if (auto sit = pkg->shaderIndexById.find(baseMat.shaderIdentity); sit != pkg->shaderIndexById.end()) {
            shaderPtr = &pkg->shaders[sit->second];
        }

        MaterialAsset animMat;
        bool hasAnimMatOverride = false;
        if (!activePose.matFloatSamples.empty()) {
            for (const auto& sample : activePose.matFloatSamples) {
                if (sample.nodeIndex != draw.nodeIndex) continue;
                if (!hasAnimMatOverride) {
                    animMat = baseMat;
                    hasAnimMatOverride = true;
                }
                const std::uint32_t low28 = sample.propertyHash & 0x0FFFFFFFu;
                const std::uint32_t top4 = (sample.propertyHash >> 28) & 0xFu;
                auto applyName = [&](const std::string& propName) {
                    if (top4 == 8u) {
                        animMat.floatProps[propName] = sample.value;
                    } else if (top4 >= 4u && top4 <= 7u) {
                        const int ch = static_cast<int>(top4 - 4u);
                        auto cit = animMat.colorProps.find(propName);
                        if (cit != animMat.colorProps.end()) {
                            cit->second[ch] = sample.value;
                        } else if (animMat.floatProps.contains(propName)) {
                            animMat.floatProps[propName] = sample.value;
                        }
                    }
                };
                bool matched = false;
                for (const auto& [k, _] : baseMat.floatProps) {
                    if ((AnimationEvaluator::crc32Ascii(k) & 0x0FFFFFFFu) == low28) {
                        applyName(k);
                        matched = true;
                    }
                }
                for (const auto& [k, _] : baseMat.colorProps) {
                    if ((AnimationEvaluator::crc32Ascii(k) & 0x0FFFFFFFu) == low28) {
                        applyName(k);
                        matched = true;
                    }
                }
                if (!matched && shaderPtr != nullptr) {
                    for (const auto& sp : shaderPtr->properties) {
                        if ((AnimationEvaluator::crc32Ascii(sp.name) & 0x0FFFFFFFu) == low28) {
                            applyName(sp.name);
                            break;
                        }
                    }
                }
            }
        }
        const MaterialAsset& effectiveMat = hasAnimMatOverride ? animMat : baseMat;

        std::array<std::uint8_t, 256> perDrawBytes{};
        const glm::mat4& worldColMajor = draw.world;
        glm::mat4 prevWorldColMajor = worldColMajor;
        bool hasPrevWorld = false;
        if (trackMotion) {
            if (auto pit = bundle.prevVfxDrawWorlds.find(draw.motionKey); pit != bundle.prevVfxDrawWorlds.end()) {
                prevWorldColMajor = pit->second;
                hasPrevWorld = true;
            }
            currVfxWorlds[draw.motionKey] = worldColMajor;
        }
        const float oddNegScale = (glm::determinant(glm::mat3(worldColMajor)) < 0.0f) ? -1.0f : 1.0f;
        const glm::vec4 m1(1.0f, 0.0f, 0.0f, 0.0f);
        const glm::vec4 m2(1.0f, 1.0f, 1.0f, oddNegScale);
        const glm::vec4 m4(hasPrevWorld ? 1.0f : 0.0f, 1.0f, 0.0f, 0.0f);
        std::memcpy(perDrawBytes.data() + 0, &worldColMajor, 64);
        std::memcpy(perDrawBytes.data() + 64, &m1, 16);
        std::memcpy(perDrawBytes.data() + 80, &m2, 16);
        std::memcpy(perDrawBytes.data() + 96, &prevWorldColMajor, 64);
        std::memcpy(perDrawBytes.data() + 160, &m4, 16);
        const auto drawSlice = arena_.allocate(frameSlot, perDrawBytes.data(), perDrawBytes.size());

        const bool needRepack = forceRepackUbo || baseMat.uboDirty || hasAnimMatOverride;
        for (MaterialGpuState* stPtr = &rootState; stPtr != nullptr; stPtr = stPtr->nextPass.get()) {
            MaterialGpuState& state = *stPtr;
            if (!state.valid || state.isDepthOnlyPass) continue;
            if (state.depthPartner && state.depthPartner->valid) {
                PreparedDraw dpDraw{};
                if (buildPreparedDrawForState(*state.depthPartner, draw, shaderPtr, effectiveMat, needRepack, hasAnimMatOverride, drawSlice, dpDraw)) {
                    outScene.depthPreDraws.push_back(dpDraw);
                }
            }
            PreparedDraw mainDraw{};
            if (buildPreparedDrawForState(state, draw, shaderPtr, effectiveMat, needRepack, hasAnimMatOverride, drawSlice, mainDraw)) {
                if (state.isGBufferPass) {
                    outScene.gbufferDraws.push_back(mainDraw);
                } else {
                    outScene.sceneDraws.push_back(mainDraw);
                }
            }
        }
        baseMat.uboDirty = false;
    }
    if (trackMotion) {
        bundle.prevVfxDrawWorlds = std::move(currVfxWorlds);
    }

    auto frontToBack = [](const PreparedDraw& a, const PreparedDraw& b) {
        if (a.renderQueue != b.renderQueue) return a.renderQueue < b.renderQueue;
        return a.viewDist < b.viewDist;
    };
    std::stable_sort(outScene.depthPreDraws.begin(), outScene.depthPreDraws.end(), frontToBack);
    std::stable_sort(outScene.gbufferDraws.begin(), outScene.gbufferDraws.end(), frontToBack);
    std::stable_sort(outScene.sceneDraws.begin(), outScene.sceneDraws.end(), [](const PreparedDraw& a, const PreparedDraw& b) {
        if (a.renderQueue != b.renderQueue) return a.renderQueue < b.renderQueue;
        return a.viewDist > b.viewDist;
    });
}

} // namespace ev
