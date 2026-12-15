#include "render/ViewportTarget.h"

#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <stdexcept>

#include <glm/gtc/packing.hpp>

#include "core/VkShaderCache.h"
#include "rhi/VulkanDevice.h"

namespace ev {
namespace {

struct BloomPush {
    float texelX = 0.0f;
    float texelY = 0.0f;
    float mode = 0.0f;
    float threshold = 1.0f;
};

struct CompositePush {
    float exposure = 1.0f;
    int debugMode = 0;
    float bloomIntensity = 0.35f;
    float bgPreset = 0.0f;
    int aaMode = 1;
    float casStrength = 1.0f;
    float invW = 1.0f / 1280.0f;
    float invH = 1.0f / 720.0f;
    float lutStrength = 1.0f;
    float ppChromatic = 0.0f;
    float ppRadialBlur = 0.0f;
    float ppBwFlash = 0.0f;
    float ppSceneDark = 0.0f;
    float pad0 = 0.0f;
};

VkShaderModule createShaderModule(const VulkanDevice& dev, const std::vector<std::uint32_t>& spv) {
    VkShaderModuleCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    ci.codeSize = spv.size() * sizeof(std::uint32_t);
    ci.pCode = spv.data();
    VkShaderModule mod = VK_NULL_HANDLE;
    if (vkCreateShaderModule(dev.device(), &ci, nullptr, &mod) != VK_SUCCESS) {
        throw std::runtime_error("vkCreateShaderModule failed");
    }
    return mod;
}

VkPipeline createFullscreenPipeline(
    const VulkanDevice& dev,
    const std::string& fragSpvName,
    VkPipelineLayout pipeLayout,
    VkRenderPass renderPass) {
    std::vector<std::uint32_t> vsWords, fsWords;
    std::string err;
    const std::filesystem::path shDir = EFFECT_VIEWER_SHADER_DIR;
    if (!VkShaderCache::loadSpirvFile(shDir / "viewport_composite.vert.spv", vsWords, err) ||
        !VkShaderCache::loadSpirvFile(shDir / fragSpvName, fsWords, err)) {
        throw std::runtime_error(err);
    }
    VkShaderModule vs = createShaderModule(dev, vsWords);
    VkShaderModule fs = createShaderModule(dev, fsWords);

    std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vs;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fs;
    stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_FALSE};
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, nullptr, 0, 1, nullptr, 1, nullptr};
    VkPipelineRasterizationStateCreateInfo rs{};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState cba{};
    cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, nullptr, 0, VK_FALSE, VK_LOGIC_OP_COPY, 1, &cba};
    std::array<VkDynamicState, 2> dynStates{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 2, dynStates.data()};

    VkGraphicsPipelineCreateInfo pci{};
    pci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pci.stageCount = 2;
    pci.pStages = stages.data();
    pci.pVertexInputState = &vi;
    pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vp;
    pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms;
    pci.pColorBlendState = &cb;
    pci.pDynamicState = &ds;
    pci.layout = pipeLayout;
    pci.renderPass = renderPass;
    pci.subpass = 0;

    VkPipeline pipe = VK_NULL_HANDLE;
    const VkResult res = vkCreateGraphicsPipelines(dev.device(), VK_NULL_HANDLE, 1, &pci, nullptr, &pipe);
    vkDestroyShaderModule(dev.device(), vs, nullptr);
    vkDestroyShaderModule(dev.device(), fs, nullptr);
    if (res != VK_SUCCESS) {
        throw std::runtime_error("Failed creating fullscreen pipeline: " + fragSpvName);
    }
    return pipe;
}

VkRenderPass createSingleColorPass(
    VkDevice dev,
    VkFormat format,
    VkAttachmentLoadOp loadOp,
    VkImageLayout initialLayout,
    VkImageLayout finalLayout,
    VkPipelineStageFlags dstStage,
    VkAccessFlags dstAccess) {
    VkAttachmentDescription att{};
    att.format = format;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = loadOp;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = initialLayout;
    att.finalLayout = finalLayout;

    VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &ref;

    std::array<VkSubpassDependency, 2> deps{};
    deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    deps[0].dstSubpass = 0;
    deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;
    deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    deps[1].srcSubpass = 0;
    deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    deps[1].dstStageMask = dstStage;
    deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    deps[1].dstAccessMask = dstAccess;

    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpci.attachmentCount = 1;
    rpci.pAttachments = &att;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = static_cast<std::uint32_t>(deps.size());
    rpci.pDependencies = deps.data();

    VkRenderPass rp = VK_NULL_HANDLE;
    if (vkCreateRenderPass(dev, &rpci, nullptr, &rp) != VK_SUCCESS) {
        throw std::runtime_error("Failed creating single-color render pass");
    }
    return rp;
}

void setFullViewportAndScissor(VkCommandBuffer cmd, VkExtent2D ext) {
    VkViewport vp{0.0f, 0.0f, static_cast<float>(ext.width), static_cast<float>(ext.height), 0.0f, 1.0f};
    VkRect2D sc{{0, 0}, ext};
    vkCmdSetViewport(cmd, 0, 1, &vp);
    vkCmdSetScissor(cmd, 0, 1, &sc);
}

void writeCombinedSamplerSet(
    VkDevice dev,
    VkDescriptorSet set,
    const std::vector<std::pair<std::uint32_t, VkDescriptorImageInfo>>& imgs) {
    std::vector<VkWriteDescriptorSet> writes(imgs.size());
    for (std::size_t i = 0; i < imgs.size(); ++i) {
        writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].dstSet = set;
        writes[i].dstBinding = imgs[i].first;
        writes[i].descriptorCount = 1;
        writes[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[i].pImageInfo = &imgs[i].second;
    }
    vkUpdateDescriptorSets(dev, static_cast<std::uint32_t>(writes.size()), writes.data(), 0, nullptr);
}

} // namespace

ViewportTarget::ViewportTarget(const VulkanDevice& device) : device_(device) {}

ViewportTarget::~ViewportTarget() { destroy(); }

void ViewportTarget::create(std::uint32_t width, std::uint32_t height, bool forImGui) {
    destroy();
    extent_ = {std::max(16u, width), std::max(16u, height)};
    createRenderPasses();
    createHelperPipelines();
    createTargetsAndFramebuffers();
    updateImGuiBinding(forImGui);
}

void ViewportTarget::resize(std::uint32_t width, std::uint32_t height, bool forImGui) {
    width = std::max(16u, width);
    height = std::max(16u, height);
    if (extent_.width == width && extent_.height == height) return;

    device_.waitIdle();
    if (imguiTexId_ != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(imguiTexId_);
        imguiTexId_ = VK_NULL_HANDLE;
    }
    destroyTargetsAndFramebuffers();

    extent_ = {width, height};
    createTargetsAndFramebuffers();
    updateImGuiBinding(forImGui);
}

void ViewportTarget::destroyTargetsAndFramebuffers() {
    VkDevice dev = device_.device();
    auto killFb = [&](VkFramebuffer& fb) {
        if (fb != VK_NULL_HANDLE) { vkDestroyFramebuffer(dev, fb, nullptr); fb = VK_NULL_HANDLE; }
    };
    killFb(shadowFb_);
    killFb(depthPreFb_);
    killFb(gbufferFb_);
    killFb(depthCopyFb_);
    killFb(deferredCompFb_);
    killFb(sceneFb_);
    killFb(taaFb_[0]);
    killFb(taaFb_[1]);
    killFb(compositeFb_);
    for (auto& fb : bloomDownFb_) killFb(fb);
    for (auto& fb : bloomUpFb_) killFb(fb);

    shadowDepth_.destroy();
    gbufEmissive_.destroy();
    gbufTag_.destroy();
    gbufNormal_.destroy();
    gbufAlbedo_.destroy();
    sceneDepthCopy_.destroy();
    opaqueHdrCopy_.destroy();
    hdrColor_.destroy();
    motionColor_.destroy();
    depth_.destroy();
    taaHistory_[0].destroy();
    taaHistory_[1].destroy();
    displayColor_.destroy();
    for (auto& img : bloomDown_) img.destroy();
    for (auto& img : bloomUp_) img.destroy();
    taaHistoryValid_ = false;
    taaHistoryIdx_ = 0;
}

void ViewportTarget::destroy() {
    VkDevice dev = device_.device();
    if (dev == VK_NULL_HANDLE) return;
    if (imguiTexId_ != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(imguiTexId_);
        imguiTexId_ = VK_NULL_HANDLE;
    }
    destroyTargetsAndFramebuffers();
    colorLutTex_ = UploadedTexture{};
    fallbackEnvCube_ = UploadedTexture{};
    boundEnvCubeView_ = VK_NULL_HANDLE;
    boundEnvCubeSampler_ = VK_NULL_HANDLE;
    lastLutContrast_ = -1.0f;

    auto killPipe = [&](VkPipeline& p, VkPipelineLayout& pl, VkDescriptorSetLayout& dsl) {
        if (p != VK_NULL_HANDLE) { vkDestroyPipeline(dev, p, nullptr); p = VK_NULL_HANDLE; }
        if (pl != VK_NULL_HANDLE) { vkDestroyPipelineLayout(dev, pl, nullptr); pl = VK_NULL_HANDLE; }
        if (dsl != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(dev, dsl, nullptr); dsl = VK_NULL_HANDLE; }
    };
    killPipe(depthCopyPipeline_, depthCopyPipeLayout_, depthCopySetLayout_);
    killPipe(deferredPipeline_, deferredPipeLayout_, deferredSetLayout_);
    killPipe(taaPipeline_, taaPipeLayout_, taaSetLayout_);
    killPipe(bloomPipeline_, bloomPipeLayout_, bloomSetLayout_);
    killPipe(compositePipeline_, compositePipeLayout_, compositeSetLayout_);

    if (helperDescPool_ != VK_NULL_HANDLE) { vkDestroyDescriptorPool(dev, helperDescPool_, nullptr); helperDescPool_ = VK_NULL_HANDLE; }
    deferredUboBuf_.destroy();
    taaUboBuf_.destroy();

    auto killRp = [&](VkRenderPass& rp) {
        if (rp != VK_NULL_HANDLE) { vkDestroyRenderPass(dev, rp, nullptr); rp = VK_NULL_HANDLE; }
    };
    killRp(shadowPass_);
    killRp(depthPrePass_);
    killRp(gbufferPass_);
    killRp(depthCopyPass_);
    killRp(deferredCompPass_);
    killRp(scenePass_);
    killRp(taaPass_);
    killRp(bloomPass_);
    killRp(compositePass_);

    if (sampler_ != VK_NULL_HANDLE) { vkDestroySampler(dev, sampler_, nullptr); sampler_ = VK_NULL_HANDLE; }
    if (nearestSampler_ != VK_NULL_HANDLE) { vkDestroySampler(dev, nearestSampler_, nullptr); nearestSampler_ = VK_NULL_HANDLE; }
    imguiBound_ = false;
}

void ViewportTarget::createRenderPasses() {
    VkDevice dev = device_.device();

    // 1. Directional Shadow Depth Pass (Reverse-Z D32_SFLOAT)
    {
        VkAttachmentDescription shAtt{};
        shAtt.format = VK_FORMAT_D32_SFLOAT;
        shAtt.samples = VK_SAMPLE_COUNT_1_BIT;
        shAtt.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        shAtt.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        shAtt.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        shAtt.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        shAtt.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        shAtt.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        VkAttachmentReference dRef{0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription sub{};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.pDepthStencilAttachment = &dRef;

        std::array<VkSubpassDependency, 2> deps{};
        deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
        deps[0].dstSubpass = 0;
        deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        deps[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        deps[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        deps[1].srcSubpass = 0;
        deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
        deps[1].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        deps[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        rpci.attachmentCount = 1;
        rpci.pAttachments = &shAtt;
        rpci.subpassCount = 1;
        rpci.pSubpasses = &sub;
        rpci.dependencyCount = static_cast<std::uint32_t>(deps.size());
        rpci.pDependencies = deps.data();
        if (vkCreateRenderPass(dev, &rpci, nullptr, &shadowPass_) != VK_SUCCESS) {
            throw std::runtime_error("Failed creating shadow render pass");
        }
    }

    // 1.5. HGRP DepthOnly Pre-Pass (Reverse-Z D32_SFLOAT -> feeds G-Buffer Equal tests & dithered cutouts)
    {
        VkAttachmentDescription dpAtt{};
        dpAtt.format = VK_FORMAT_D32_SFLOAT;
        dpAtt.samples = VK_SAMPLE_COUNT_1_BIT;
        dpAtt.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        dpAtt.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        dpAtt.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        dpAtt.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        dpAtt.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        dpAtt.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        VkAttachmentReference dRef{0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription sub{};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.colorAttachmentCount = 0;
        sub.pDepthStencilAttachment = &dRef;

        std::array<VkSubpassDependency, 2> deps{};
        deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
        deps[0].dstSubpass = 0;
        deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        deps[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        deps[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        deps[1].srcSubpass = 0;
        deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
        deps[1].srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        deps[1].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        deps[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        deps[1].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        rpci.attachmentCount = 1;
        rpci.pAttachments = &dpAtt;
        rpci.subpassCount = 1;
        rpci.pSubpasses = &sub;
        rpci.dependencyCount = static_cast<std::uint32_t>(deps.size());
        rpci.pDependencies = deps.data();
        if (vkCreateRenderPass(dev, &rpci, nullptr, &depthPrePass_) != VK_SUCCESS) {
            throw std::runtime_error("Failed creating depth pre-pass");
        }
    }

    // 2. HGRP 5-Target G-Buffer + LOADed Reverse-Z Depth
    {
        const std::array<VkFormat, 5> colorFormats{{
            VK_FORMAT_R16G16B16A16_SFLOAT,    // Slot 0: Emissive / Initial Scene
            VK_FORMAT_R16G16B16A16_SFLOAT,    // Slot 1: Motion Vector
            VK_FORMAT_R8G8B8A8_UNORM,         // Slot 2: Object / Material Tag
            VK_FORMAT_A2B10G10R10_UNORM_PACK32, // Slot 3: Octahedral Normal + Smoothness
            VK_FORMAT_R8G8B8A8_SRGB           // Slot 4: Base Color (sRGB) + Coverage
        }};
        std::array<VkAttachmentDescription, 6> atts{};
        for (std::size_t i = 0; i < 5; ++i) {
            atts[i].format = colorFormats[i];
            atts[i].samples = VK_SAMPLE_COUNT_1_BIT;
            atts[i].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            atts[i].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            atts[i].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            atts[i].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            atts[i].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            // Motion buffer continues directly into Forward scenePass_ as COLOR_ATTACHMENT_OPTIMAL
            atts[i].finalLayout = (i == 1)
                ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
                : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        atts[5].format = VK_FORMAT_D32_SFLOAT;
        atts[5].samples = VK_SAMPLE_COUNT_1_BIT;
        atts[5].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        atts[5].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        atts[5].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        atts[5].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        atts[5].initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        atts[5].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        std::array<VkAttachmentReference, 5> colorRefs{};
        for (std::uint32_t i = 0; i < 5; ++i) {
            colorRefs[i] = {i, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        }
        VkAttachmentReference depthRef{5, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};

        VkSubpassDescription sub{};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.colorAttachmentCount = static_cast<std::uint32_t>(colorRefs.size());
        sub.pColorAttachments = colorRefs.data();
        sub.pDepthStencilAttachment = &depthRef;

        std::array<VkSubpassDependency, 2> deps{};
        deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
        deps[0].dstSubpass = 0;
        deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        deps[1].srcSubpass = 0;
        deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
        deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        rpci.attachmentCount = static_cast<std::uint32_t>(atts.size());
        rpci.pAttachments = atts.data();
        rpci.subpassCount = 1;
        rpci.pSubpasses = &sub;
        rpci.dependencyCount = static_cast<std::uint32_t>(deps.size());
        rpci.pDependencies = deps.data();
        if (vkCreateRenderPass(dev, &rpci, nullptr, &gbufferPass_) != VK_SUCCESS) {
            throw std::runtime_error("Failed creating G-Buffer render pass");
        }
    }

    // 3. Depth Copy pass (D32_SFLOAT -> R32_SFLOAT)
    depthCopyPass_ = createSingleColorPass(
        dev, VK_FORMAT_R32_SFLOAT, VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);

    // 4. Deferred Composition pass -> opaqueHdrCopy_ (TRANSFER_SRC_OPTIMAL so we can seed hdrColor_)
    deferredCompPass_ = createSingleColorPass(
        dev, VK_FORMAT_R16G16B16A16_SFLOAT, VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);

    // 5. Forward Transparent VFX Scene pass (LOADs opaque HDR + Motion + G-Buffer Depth)
    {
        std::array<VkAttachmentDescription, 3> sceneAtts{};
        sceneAtts[0].format = VK_FORMAT_R16G16B16A16_SFLOAT;
        sceneAtts[0].samples = VK_SAMPLE_COUNT_1_BIT;
        sceneAtts[0].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        sceneAtts[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        sceneAtts[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        sceneAtts[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        sceneAtts[0].initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        sceneAtts[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        sceneAtts[1] = sceneAtts[0];

        sceneAtts[2].format = VK_FORMAT_D32_SFLOAT;
        sceneAtts[2].samples = VK_SAMPLE_COUNT_1_BIT;
        sceneAtts[2].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        sceneAtts[2].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        sceneAtts[2].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        sceneAtts[2].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        sceneAtts[2].initialLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        sceneAtts[2].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        std::array<VkAttachmentReference, 2> colorRefs{{
            {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
            {1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}
        }};
        VkAttachmentReference depthRef{2, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};

        VkSubpassDescription sub{};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.colorAttachmentCount = static_cast<std::uint32_t>(colorRefs.size());
        sub.pColorAttachments = colorRefs.data();
        sub.pDepthStencilAttachment = &depthRef;

        std::array<VkSubpassDependency, 2> deps{};
        deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
        deps[0].dstSubpass = 0;
        deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
        deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
        deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                              VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        deps[1].srcSubpass = 0;
        deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
        deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo rpi{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        rpi.attachmentCount = static_cast<std::uint32_t>(sceneAtts.size());
        rpi.pAttachments = sceneAtts.data();
        rpi.subpassCount = 1;
        rpi.pSubpasses = &sub;
        rpi.dependencyCount = static_cast<std::uint32_t>(deps.size());
        rpi.pDependencies = deps.data();
        if (vkCreateRenderPass(dev, &rpi, nullptr, &scenePass_) != VK_SUCCESS) {
            throw std::runtime_error("Failed creating scene render pass");
        }
    }

    // 5.5. Endfield TAA Resolve pass (ping-pong history R16G16B16A16_SFLOAT, stays SHADER_READ_ONLY_OPTIMAL)
    taaPass_ = createSingleColorPass(
        dev, VK_FORMAT_R16G16B16A16_SFLOAT, VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);

    // 6. Bloom Pyramid shared pass (R16G16B16A16_SFLOAT -> SHADER_READ_ONLY_OPTIMAL)
    bloomPass_ = createSingleColorPass(
        dev, VK_FORMAT_R16G16B16A16_SFLOAT, VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);

    // 7. ToneMap / Composite pass -> RGBA8 UNORM display image
    compositePass_ = createSingleColorPass(
        dev, VK_FORMAT_R8G8B8A8_UNORM, VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
}

void ViewportTarget::createHelperPipelines() {
    VkDevice dev = device_.device();

    {
        VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        si.magFilter = VK_FILTER_LINEAR;
        si.minFilter = VK_FILTER_LINEAR;
        si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        si.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        si.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        vkCreateSampler(dev, &si, nullptr, &sampler_);
    }
    {
        VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        si.magFilter = VK_FILTER_NEAREST;
        si.minFilter = VK_FILTER_NEAREST;
        si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        si.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        si.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        vkCreateSampler(dev, &si, nullptr, &nearestSampler_);
    }

    deferredUboBuf_.create(
        device_, kDeferredUboSlots * kDeferredUboStride,
        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    taaUboBuf_.create(
        device_, kDeferredUboSlots * kDeferredUboStride,
        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    // Descriptor Pool covering DepthCopy (1), DeferredComp (4), TAA (8), Bloom (9), Composite (2)
    std::array<VkDescriptorPoolSize, 2> poolSizes{{
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 128},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, kDeferredUboSlots * 4}
    }};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = 32;
    dpi.poolSizeCount = static_cast<std::uint32_t>(poolSizes.size());
    dpi.pPoolSizes = poolSizes.data();
    if (vkCreateDescriptorPool(dev, &dpi, nullptr, &helperDescPool_) != VK_SUCCESS) {
        throw std::runtime_error("Failed creating ViewportTarget descriptor pool");
    }

    // 1. Depth Copy pipeline
    {
        VkDescriptorSetLayoutBinding b{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo dsl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 1, &b};
        vkCreateDescriptorSetLayout(dev, &dsl, nullptr, &depthCopySetLayout_);
        VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, helperDescPool_, 1, &depthCopySetLayout_};
        vkAllocateDescriptorSets(dev, &dsai, &depthCopyDescSet_);
        VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &depthCopySetLayout_, 0, nullptr};
        vkCreatePipelineLayout(dev, &pli, nullptr, &depthCopyPipeLayout_);
        depthCopyPipeline_ = createFullscreenPipeline(device_, "hgrp_depth_copy.frag.spv", depthCopyPipeLayout_, depthCopyPass_);
    }

    // 2. Deferred Composition pipeline (7 textures: GBuffer[0..3], DepthCopy, Shadow, EnvCube + UBO binding 7)
    {
        std::array<VkDescriptorSetLayoutBinding, 8> bindings{};
        for (std::uint32_t i = 0; i < 6; ++i) {
            bindings[i] = {i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        }
        bindings[6] = {6, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        bindings[7] = {7, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo dsl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0,
            static_cast<std::uint32_t>(bindings.size()), bindings.data()};
        vkCreateDescriptorSetLayout(dev, &dsl, nullptr, &deferredSetLayout_);
        std::array<VkDescriptorSetLayout, kDeferredUboSlots> layouts{};
        layouts.fill(deferredSetLayout_);
        VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, helperDescPool_,
            kDeferredUboSlots, layouts.data()};
        vkAllocateDescriptorSets(dev, &dsai, deferredDescSets_.data());
        VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &deferredSetLayout_, 0, nullptr};
        vkCreatePipelineLayout(dev, &pli, nullptr, &deferredPipeLayout_);
        deferredPipeline_ = createFullscreenPipeline(device_, "hgrp_deferred_comp.frag.spv", deferredPipeLayout_, deferredCompPass_);
    }

    // 2.5. Endfield TAA Resolve pipeline
    {
        std::array<VkDescriptorSetLayoutBinding, 5> bindings{{
            {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {4, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}
        }};
        VkDescriptorSetLayoutCreateInfo dsl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0,
            static_cast<std::uint32_t>(bindings.size()), bindings.data()};
        vkCreateDescriptorSetLayout(dev, &dsl, nullptr, &taaSetLayout_);
        std::array<VkDescriptorSetLayout, kDeferredUboSlots * 2> layouts{};
        layouts.fill(taaSetLayout_);
        VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, helperDescPool_,
            static_cast<std::uint32_t>(layouts.size()), layouts.data()};
        vkAllocateDescriptorSets(dev, &dsai, taaDescSets_.data());
        VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &taaSetLayout_, 0, nullptr};
        vkCreatePipelineLayout(dev, &pli, nullptr, &taaPipeLayout_);
        taaPipeline_ = createFullscreenPipeline(device_, "hgrp_taa.frag.spv", taaPipeLayout_, taaPass_);
    }

    // 3. Bloom Pyramid pipeline
    {
        std::array<VkDescriptorSetLayoutBinding, 2> bindings{{
            {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}
        }};
        VkDescriptorSetLayoutCreateInfo dsl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0,
            static_cast<std::uint32_t>(bindings.size()), bindings.data()};
        vkCreateDescriptorSetLayout(dev, &dsl, nullptr, &bloomSetLayout_);
        std::array<VkDescriptorSetLayout, kBloomLevels + (kBloomLevels - 1)> layouts{};
        layouts.fill(bloomSetLayout_);
        VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, helperDescPool_,
            static_cast<std::uint32_t>(layouts.size()), layouts.data()};
        vkAllocateDescriptorSets(dev, &dsai, bloomDescSets_.data());
        std::array<VkDescriptorSetLayout, 2> startLayouts{{bloomSetLayout_, bloomSetLayout_}};
        VkDescriptorSetAllocateInfo sDsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, helperDescPool_,
            2, startLayouts.data()};
        vkAllocateDescriptorSets(dev, &sDsai, bloomStartDescSets_.data());
        VkPushConstantRange pcr{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(BloomPush)};
        VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &bloomSetLayout_, 1, &pcr};
        vkCreatePipelineLayout(dev, &pli, nullptr, &bloomPipeLayout_);
        bloomPipeline_ = createFullscreenPipeline(device_, "hgrp_bloom.frag.spv", bloomPipeLayout_, bloomPass_);
    }

    // 4. ToneMap & Composite pipeline (2 ping-pong sets matching taaHistory_[0/1], binding 6 = Log2 3D LUT)
    {
        std::array<VkDescriptorSetLayoutBinding, 7> bindings{};
        for (std::uint32_t i = 0; i < 7; ++i) {
            bindings[i] = {i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        }
        VkDescriptorSetLayoutCreateInfo dsl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0,
            static_cast<std::uint32_t>(bindings.size()), bindings.data()};
        vkCreateDescriptorSetLayout(dev, &dsl, nullptr, &compositeSetLayout_);
        std::array<VkDescriptorSetLayout, 2> layouts{{compositeSetLayout_, compositeSetLayout_}};
        VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, helperDescPool_,
            2, layouts.data()};
        vkAllocateDescriptorSets(dev, &dsai, compositeDescSets_.data());
        VkPushConstantRange pcr{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(CompositePush)};
        VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &compositeSetLayout_, 1, &pcr};
        vkCreatePipelineLayout(dev, &pli, nullptr, &compositePipeLayout_);
        compositePipeline_ = createFullscreenPipeline(device_, "viewport_composite.frag.spv", compositePipeLayout_, compositePass_);
    }
}

void ViewportTarget::createTargetsAndFramebuffers() {
    VkDevice dev = device_.device();
    const VkImageUsageFlags colorSampled = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;

    shadowDepth_.create2D(device_, VK_FORMAT_D32_SFLOAT, {kShadowSize, kShadowSize},
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);

    gbufEmissive_.create2D(device_, VK_FORMAT_R16G16B16A16_SFLOAT, extent_, colorSampled, VK_IMAGE_ASPECT_COLOR_BIT);
    gbufTag_.create2D(device_, VK_FORMAT_R8G8B8A8_UNORM, extent_, colorSampled, VK_IMAGE_ASPECT_COLOR_BIT);
    gbufNormal_.create2D(device_, VK_FORMAT_A2B10G10R10_UNORM_PACK32, extent_, colorSampled, VK_IMAGE_ASPECT_COLOR_BIT);
    gbufAlbedo_.create2D(device_, VK_FORMAT_R8G8B8A8_SRGB, extent_, colorSampled, VK_IMAGE_ASPECT_COLOR_BIT);
    sceneDepthCopy_.create2D(device_, VK_FORMAT_R32_SFLOAT, extent_, colorSampled, VK_IMAGE_ASPECT_COLOR_BIT);
    opaqueHdrCopy_.create2D(device_, VK_FORMAT_R16G16B16A16_SFLOAT, extent_,
        colorSampled | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

    hdrColor_.create2D(device_, VK_FORMAT_R16G16B16A16_SFLOAT, extent_,
        colorSampled | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    motionColor_.create2D(device_, VK_FORMAT_R16G16B16A16_SFLOAT, extent_, colorSampled, VK_IMAGE_ASPECT_COLOR_BIT);
    depth_.create2D(device_, VK_FORMAT_D32_SFLOAT, extent_,
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
    taaHistory_[0].create2D(device_, VK_FORMAT_R16G16B16A16_SFLOAT, extent_, colorSampled, VK_IMAGE_ASPECT_COLOR_BIT);
    taaHistory_[1].create2D(device_, VK_FORMAT_R16G16B16A16_SFLOAT, extent_, colorSampled, VK_IMAGE_ASPECT_COLOR_BIT);
    displayColor_.create2D(device_, VK_FORMAT_R8G8B8A8_UNORM, extent_,
        colorSampled | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

    // Transition ping-pong TAA targets to SHADER_READ_ONLY_OPTIMAL before initial taaPass_ reads/writes
    {
        VkCommandBuffer initCmd = device_.beginImmediateCommands();
        for (int i = 0; i < 2; ++i) {
            cmdTransitionImage(initCmd, taaHistory_[i].handle(), VK_IMAGE_ASPECT_COLOR_BIT,
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                0, VK_ACCESS_SHADER_READ_BIT);
        }
        device_.endImmediateCommands(initCmd);
    }

    auto makeFb = [&](VkRenderPass rp, const VkImageView* views, std::uint32_t count, VkExtent2D ext, VkFramebuffer& outFb) {
        VkFramebufferCreateInfo fbi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, nullptr, 0, rp, count, views, ext.width, ext.height, 1};
        if (vkCreateFramebuffer(dev, &fbi, nullptr, &outFb) != VK_SUCCESS) {
            throw std::runtime_error("Failed creating ViewportTarget framebuffer");
        }
    };

    const VkImageView shView = shadowDepth_.view();
    makeFb(shadowPass_, &shView, 1, {kShadowSize, kShadowSize}, shadowFb_);

    const VkImageView dpView = depth_.view();
    makeFb(depthPrePass_, &dpView, 1, extent_, depthPreFb_);

    std::array<VkImageView, 6> gbufViews{{
        gbufEmissive_.view(), motionColor_.view(), gbufTag_.view(),
        gbufNormal_.view(), gbufAlbedo_.view(), depth_.view()
    }};
    makeFb(gbufferPass_, gbufViews.data(), static_cast<std::uint32_t>(gbufViews.size()), extent_, gbufferFb_);

    const VkImageView dcView = sceneDepthCopy_.view();
    makeFb(depthCopyPass_, &dcView, 1, extent_, depthCopyFb_);

    const VkImageView ohView = opaqueHdrCopy_.view();
    makeFb(deferredCompPass_, &ohView, 1, extent_, deferredCompFb_);

    std::array<VkImageView, 3> sceneViews{{hdrColor_.view(), motionColor_.view(), depth_.view()}};
    makeFb(scenePass_, sceneViews.data(), static_cast<std::uint32_t>(sceneViews.size()), extent_, sceneFb_);

    for (int i = 0; i < 2; ++i) {
        const VkImageView tv = taaHistory_[i].view();
        makeFb(taaPass_, &tv, 1, extent_, taaFb_[i]);
    }

    const VkImageView compView = displayColor_.view();
    makeFb(compositePass_, &compView, 1, extent_, compositeFb_);

    VkExtent2D mipExt = extent_;
    for (std::uint32_t i = 0; i < kBloomLevels; ++i) {
        mipExt = {std::max(1u, mipExt.width / 2), std::max(1u, mipExt.height / 2)};
        bloomDown_[i].create2D(device_, VK_FORMAT_R16G16B16A16_SFLOAT, mipExt, colorSampled, VK_IMAGE_ASPECT_COLOR_BIT);
        const VkImageView v = bloomDown_[i].view();
        makeFb(bloomPass_, &v, 1, mipExt, bloomDownFb_[i]);
        if (i < kBloomLevels - 1) {
            bloomUp_[i].create2D(device_, VK_FORMAT_R16G16B16A16_SFLOAT, mipExt, colorSampled, VK_IMAGE_ASPECT_COLOR_BIT);
            const VkImageView uv = bloomUp_[i].view();
            makeFb(bloomPass_, &uv, 1, mipExt, bloomUpFb_[i]);
        }
    }

    // Bind DepthCopy descriptor
    writeCombinedSamplerSet(dev, depthCopyDescSet_, {
        {0, {nearestSampler_, depth_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
    });

    // Bind DeferredComposition descriptors across all ring UBO slots
    if (fallbackEnvCube_.image.handle() == VK_NULL_HANDLE) {
        (void)fallbackEnvCube_.uploadSolidRgba8(device_, 36, 42, 56, 255, 4, VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
    }
    if (colorLutTex_.image.handle() == VK_NULL_HANDLE) {
        WorldEnvironmentConfig defaultEnv{};
        updateColorGradingLut(defaultEnv);
    }
    const VkImageView envView = (boundEnvCubeView_ != VK_NULL_HANDLE) ? boundEnvCubeView_ : fallbackEnvCube_.image.view();
    const VkSampler envSmp = (boundEnvCubeSampler_ != VK_NULL_HANDLE) ? boundEnvCubeSampler_ : fallbackEnvCube_.sampler;
    for (std::uint32_t i = 0; i < kDeferredUboSlots; ++i) {
        writeCombinedSamplerSet(dev, deferredDescSets_[i], {
            {0, {nearestSampler_, gbufAlbedo_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {1, {nearestSampler_, gbufNormal_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {2, {nearestSampler_, gbufTag_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {3, {nearestSampler_, gbufEmissive_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {4, {nearestSampler_, sceneDepthCopy_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {5, {nearestSampler_, shadowDepth_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {7, {envSmp, envView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
        });
        VkDescriptorBufferInfo bi{deferredUboBuf_.handle(), static_cast<VkDeviceSize>(i) * kDeferredUboStride, sizeof(DeferredCompUBO)};
        VkWriteDescriptorSet uw{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        uw.dstSet = deferredDescSets_[i];
        uw.dstBinding = 6;
        uw.descriptorCount = 1;
        uw.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        uw.pBufferInfo = &bi;
        vkUpdateDescriptorSets(dev, 1, &uw, 0, nullptr);
    }

    // Bind TAA descriptors across ping-pong targets (curr=0/1, prev=1-curr) x rotating ring UBO slots
    for (std::uint32_t c = 0; c < 2u; ++c) {
        const std::uint32_t prev = 1u - c;
        for (std::uint32_t slot = 0; slot < kDeferredUboSlots; ++slot) {
            const std::uint32_t idx = c * kDeferredUboSlots + slot;
            writeCombinedSamplerSet(dev, taaDescSets_[idx], {
                {0, {sampler_, hdrColor_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
                {1, {nearestSampler_, motionColor_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
                {2, {nearestSampler_, sceneDepthCopy_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
                {3, {sampler_, taaHistory_[prev].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
            });
            VkDescriptorBufferInfo bi{taaUboBuf_.handle(), static_cast<VkDeviceSize>(slot) * kDeferredUboStride, sizeof(TaaUBO)};
            VkWriteDescriptorSet uw{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            uw.dstSet = taaDescSets_[idx];
            uw.dstBinding = 4;
            uw.descriptorCount = 1;
            uw.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            uw.pBufferInfo = &bi;
            vkUpdateDescriptorSets(dev, 1, &uw, 0, nullptr);
        }
    }

    // Bind Bloom descriptors: start sets read taaHistory_[0/1]->down0, [1..3]=down(i-1)->down(i), [4..6]=upsample
    for (std::uint32_t c = 0; c < 2u; ++c) {
        writeCombinedSamplerSet(dev, bloomStartDescSets_[c], {
            {0, {sampler_, taaHistory_[c].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {1, {sampler_, taaHistory_[c].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
        });
    }
    for (std::uint32_t i = 1; i < kBloomLevels; ++i) {
        writeCombinedSamplerSet(dev, bloomDescSets_[i], {
            {0, {sampler_, bloomDown_[i - 1].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {1, {sampler_, hdrColor_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
        });
    }
    writeCombinedSamplerSet(dev, bloomDescSets_[4], {
        {0, {sampler_, bloomDown_[3].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
        {1, {sampler_, bloomDown_[2].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
    });
    writeCombinedSamplerSet(dev, bloomDescSets_[5], {
        {0, {sampler_, bloomUp_[2].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
        {1, {sampler_, bloomDown_[1].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
    });
    writeCombinedSamplerSet(dev, bloomDescSets_[6], {
        {0, {sampler_, bloomUp_[1].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
        {1, {sampler_, bloomDown_[0].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
    });

    // Bind Composite descriptor (2 ping-pong sets matching taaHistory_[0/1] + Log2 3D LUT)
    const VkImageView lutView = (colorLutTex_.image.handle() != VK_NULL_HANDLE) ? colorLutTex_.image.view() : displayColor_.view();
    const VkSampler lutSmp = (colorLutTex_.sampler != VK_NULL_HANDLE) ? colorLutTex_.sampler : sampler_;
    for (std::uint32_t c = 0; c < 2u; ++c) {
        writeCombinedSamplerSet(dev, compositeDescSets_[c], {
            {0, {sampler_, taaHistory_[c].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {1, {sampler_, motionColor_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {2, {sampler_, bloomUp_[0].view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {3, {nearestSampler_, gbufNormal_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {4, {nearestSampler_, gbufAlbedo_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {5, {nearestSampler_, sceneDepthCopy_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
            {6, {lutSmp, lutView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
        });
    }
}

void ViewportTarget::updateImGuiBinding(bool forImGui) {
    imguiBound_ = forImGui;
    if (forImGui) {
        imguiTexId_ = ImGui_ImplVulkan_AddTexture(sampler_, displayColor_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
}

void ViewportTarget::beginShadowPass(VkCommandBuffer cmd) const {
    VkClearValue clear{};
    clear.depthStencil = {0.0f, 0}; // Reverse-Z clear = 0.0
    const VkExtent2D ext{kShadowSize, kShadowSize};
    VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rbi.renderPass = shadowPass_;
    rbi.framebuffer = shadowFb_;
    rbi.renderArea = {{0, 0}, ext};
    rbi.clearValueCount = 1;
    rbi.pClearValues = &clear;
    vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
    setFullViewportAndScissor(cmd, ext);
}

void ViewportTarget::endShadowPass(VkCommandBuffer cmd) const {
    vkCmdEndRenderPass(cmd);
}

void ViewportTarget::beginDepthPrePass(VkCommandBuffer cmd) const {
    VkClearValue clear{};
    clear.depthStencil = {0.0f, 0}; // Reverse-Z clear = 0.0
    VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rbi.renderPass = depthPrePass_;
    rbi.framebuffer = depthPreFb_;
    rbi.renderArea = {{0, 0}, extent_};
    rbi.clearValueCount = 1;
    rbi.pClearValues = &clear;
    vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
    setFullViewportAndScissor(cmd, extent_);
}

void ViewportTarget::endDepthPrePass(VkCommandBuffer cmd) const {
    vkCmdEndRenderPass(cmd);
}

void ViewportTarget::beginGBufferPass(VkCommandBuffer cmd) const {
    std::array<VkClearValue, 6> clears{};
    for (std::size_t i = 0; i < 5; ++i) {
        clears[i].color = {{0.0f, 0.0f, 0.0f, 0.0f}};
    }
    clears[5].depthStencil = {0.0f, 0}; // Reverse-Z clear = 0.0

    VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rbi.renderPass = gbufferPass_;
    rbi.framebuffer = gbufferFb_;
    rbi.renderArea = {{0, 0}, extent_};
    rbi.clearValueCount = static_cast<std::uint32_t>(clears.size());
    rbi.pClearValues = clears.data();
    vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
    setFullViewportAndScissor(cmd, extent_);
}

void ViewportTarget::endGBufferPass(VkCommandBuffer cmd) const {
    vkCmdEndRenderPass(cmd);
}

void ViewportTarget::runDepthCopyPass(VkCommandBuffer cmd) const {
    VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rbi.renderPass = depthCopyPass_;
    rbi.framebuffer = depthCopyFb_;
    rbi.renderArea = {{0, 0}, extent_};
    vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
    setFullViewportAndScissor(cmd, extent_);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, depthCopyPipeline_);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, depthCopyPipeLayout_, 0, 1, &depthCopyDescSet_, 0, nullptr);
    vkCmdDraw(cmd, 3, 1, 0, 0);
    vkCmdEndRenderPass(cmd);
}

void ViewportTarget::runDeferredCompositionPass(VkCommandBuffer cmd, std::uint32_t frameSlot, const DeferredCompUBO& ubo) const {
    const std::uint32_t slot = frameSlot % kDeferredUboSlots;
    // Note: mutable-like upload to ring slot buffer
    const_cast<GpuBuffer&>(deferredUboBuf_).uploadHost(&ubo, sizeof(ubo), static_cast<VkDeviceSize>(slot) * kDeferredUboStride);

    VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rbi.renderPass = deferredCompPass_;
    rbi.framebuffer = deferredCompFb_;
    rbi.renderArea = {{0, 0}, extent_};
    vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
    setFullViewportAndScissor(cmd, extent_);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, deferredPipeline_);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, deferredPipeLayout_, 0, 1, &deferredDescSets_[slot], 0, nullptr);
    vkCmdDraw(cmd, 3, 1, 0, 0);
    vkCmdEndRenderPass(cmd);

    // Seed hdrColor_ from opaqueHdrCopy_ and transition opaqueHdrCopy_ to SHADER_READ_ONLY for _SceneColorTexture
    cmdTransitionImage(cmd, hdrColor_.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, VK_ACCESS_TRANSFER_WRITE_BIT);

    VkImageCopy copy{};
    copy.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.extent = {extent_.width, extent_.height, 1};
    vkCmdCopyImage(cmd, opaqueHdrCopy_.handle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        hdrColor_.handle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);

    cmdTransitionImage(cmd, opaqueHdrCopy_.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_READ_BIT);

    cmdTransitionImage(cmd, hdrColor_.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
}

void ViewportTarget::beginScenePass(VkCommandBuffer cmd) const {
    VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rbi.renderPass = scenePass_;
    rbi.framebuffer = sceneFb_;
    rbi.renderArea = {{0, 0}, extent_};
    vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
    setFullViewportAndScissor(cmd, extent_);
}

void ViewportTarget::endScenePass(VkCommandBuffer cmd) const {
    vkCmdEndRenderPass(cmd);
}

void ViewportTarget::captureSceneColorAndDepthForRefraction(VkCommandBuffer cmd) const {
    cmdTransitionImage(cmd, depth_.handle(), VK_IMAGE_ASPECT_DEPTH_BIT,
        VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT);
    runDepthCopyPass(cmd);

    cmdTransitionImage(cmd, hdrColor_.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_READ_BIT);
    cmdTransitionImage(cmd, opaqueHdrCopy_.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);

    VkImageCopy copy{};
    copy.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.extent = {extent_.width, extent_.height, 1};
    vkCmdCopyImage(cmd, hdrColor_.handle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        opaqueHdrCopy_.handle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);

    cmdTransitionImage(cmd, opaqueHdrCopy_.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT);
    cmdTransitionImage(cmd, hdrColor_.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
    cmdTransitionImage(cmd, motionColor_.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
}

void ViewportTarget::runCompositePass(
    VkCommandBuffer cmd,
    std::uint32_t frameSlot,
    const TaaUBO& taaUbo,
    float exposure,
    int debugMode,
    float bloomIntensity,
    int bgPreset,
    float bloomThreshold,
    bool bloomEnabled,
    int aaMode,
    float casStrength,
    float lutStrength,
    float ppChromaticAberration,
    float ppRadialBlur,
    float ppBwFlash,
    float ppSceneDark) {
    const std::uint32_t currIdx = taaHistoryIdx_ % 2u;
    const std::uint32_t slot = frameSlot % kDeferredUboSlots;
    const bool taaReadyThisFrame = taaHistoryValid_ && (aaMode == 1) && (taaUbo.taaParams.y < 0.5f);

    TaaUBO uploadedTaa = taaUbo;
    uploadedTaa.texelParams = glm::vec4(
        1.0f / static_cast<float>(std::max<std::uint32_t>(1u, extent_.width)),
        1.0f / static_cast<float>(std::max<std::uint32_t>(1u, extent_.height)),
        static_cast<float>(extent_.width),
        static_cast<float>(extent_.height));
    uploadedTaa.taaParams.x = (aaMode == 1) ? 1.0f : 0.0f;
    uploadedTaa.taaParams.y = taaReadyThisFrame ? 0.0f : 1.0f;
    taaUboBuf_.uploadHost(&uploadedTaa, sizeof(uploadedTaa), static_cast<VkDeviceSize>(slot) * kDeferredUboStride);

    // 1. Endfield TAA Resolve -> taaHistory_[currIdx]
    {
        VkRenderPassBeginInfo trbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        trbi.renderPass = taaPass_;
        trbi.framebuffer = taaFb_[currIdx];
        trbi.renderArea = {{0, 0}, extent_};
        vkCmdBeginRenderPass(cmd, &trbi, VK_SUBPASS_CONTENTS_INLINE);
        setFullViewportAndScissor(cmd, extent_);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, taaPipeline_);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, taaPipeLayout_, 0, 1,
            &taaDescSets_[currIdx * kDeferredUboSlots + slot], 0, nullptr);
        vkCmdDraw(cmd, 3, 1, 0, 0);
        vkCmdEndRenderPass(cmd);
    }

    const float effectiveThreshold = std::clamp(bloomThreshold, 0.2f, 20.0f);
    const float effectiveBloom = bloomEnabled ? std::max(0.0f, bloomIntensity) : 0.0f;
    auto runBloomStep = [&](VkFramebuffer fb, VkDescriptorSet set, VkExtent2D srcExt, VkExtent2D dstExt, float mode) {
        VkRenderPassBeginInfo brbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        brbi.renderPass = bloomPass_;
        brbi.framebuffer = fb;
        brbi.renderArea = {{0, 0}, dstExt};
        vkCmdBeginRenderPass(cmd, &brbi, VK_SUBPASS_CONTENTS_INLINE);
        setFullViewportAndScissor(cmd, dstExt);
        BloomPush bpc{1.0f / static_cast<float>(srcExt.width), 1.0f / static_cast<float>(srcExt.height), mode, effectiveThreshold};
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, bloomPipeline_);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, bloomPipeLayout_, 0, 1, &set, 0, nullptr);
        vkCmdPushConstants(cmd, bloomPipeLayout_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(bpc), &bpc);
        vkCmdDraw(cmd, 3, 1, 0, 0);
        vkCmdEndRenderPass(cmd);
    };

    // 2. 4-level Bloom Extract + Downsample13 (reads resolved taaHistory_[currIdx])
    runBloomStep(bloomDownFb_[0], bloomStartDescSets_[currIdx], extent_, bloomDown_[0].extent(), 0.0f);
    for (std::uint32_t i = 1; i < kBloomLevels; ++i) {
        runBloomStep(bloomDownFb_[i], bloomDescSets_[i], bloomDown_[i - 1].extent(), bloomDown_[i].extent(), 1.0f);
    }
    // 3-step Normalized Tent9 Upsample
    runBloomStep(bloomUpFb_[2], bloomDescSets_[4], bloomDown_[3].extent(), bloomUp_[2].extent(), 2.0f);
    runBloomStep(bloomUpFb_[1], bloomDescSets_[5], bloomUp_[2].extent(), bloomUp_[1].extent(), 2.0f);
    runBloomStep(bloomUpFb_[0], bloomDescSets_[6], bloomUp_[1].extent(), bloomUp_[0].extent(), 2.0f);

    // 3. Final CAS Sharpen / FXAA fallback + ACES ToneMap + 3-Channel Dither -> displayColor_
    VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rbi.renderPass = compositePass_;
    rbi.framebuffer = compositeFb_;
    rbi.renderArea = {{0, 0}, extent_};
    vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
    setFullViewportAndScissor(cmd, extent_);

    // Fall back to spatial FXAA on single-frame renders before TAA history accumulates
    const int effectiveAaMode = (aaMode == 1 && !taaReadyThisFrame) ? 2 : aaMode;
    CompositePush pc{
        exposure,
        debugMode,
        effectiveBloom,
        static_cast<float>(bgPreset),
        effectiveAaMode,
        casStrength,
        1.0f / static_cast<float>(std::max<std::uint32_t>(1u, extent_.width)),
        1.0f / static_cast<float>(std::max<std::uint32_t>(1u, extent_.height)),
        lutStrength,
        ppChromaticAberration,
        ppRadialBlur,
        ppBwFlash,
        ppSceneDark,
        0.0f
    };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, compositePipeline_);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, compositePipeLayout_, 0, 1,
        &compositeDescSets_[currIdx], 0, nullptr);
    vkCmdPushConstants(cmd, compositePipeLayout_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(pc), &pc);
    vkCmdDraw(cmd, 3, 1, 0, 0);
    vkCmdEndRenderPass(cmd);

    if (aaMode == 1 && debugMode == 0) {
        taaHistoryValid_ = true;
        taaHistoryIdx_ = 1u - currIdx;
    } else {
        taaHistoryValid_ = false;
        taaHistoryIdx_ = 0;
    }
}

std::vector<std::uint8_t> ViewportTarget::readbackDisplayRgba8() const {
    const VkDeviceSize byteSize = static_cast<VkDeviceSize>(extent_.width) * extent_.height * 4;
    GpuBuffer staging;
    staging.create(device_, byteSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    VkCommandBuffer cmd = device_.beginImmediateCommands();
    cmdTransitionImage(cmd, displayColor_.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_READ_BIT);
    VkBufferImageCopy copy{0, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {extent_.width, extent_.height, 1}};
    vkCmdCopyImageToBuffer(cmd, displayColor_.handle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, staging.handle(), 1, &copy);
    cmdTransitionImage(cmd, displayColor_.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_READ_BIT);
    device_.endImmediateCommands(cmd);

    std::vector<std::uint8_t> out(static_cast<std::size_t>(byteSize));
    std::memcpy(out.data(), staging.mappedPtr(), out.size());
    return out;
}

void ViewportTarget::updateEnvCubemapBinding(VkImageView cubeView, VkSampler cubeSampler) {
    if (cubeView == VK_NULL_HANDLE || cubeSampler == VK_NULL_HANDLE) return;
    if (boundEnvCubeView_ == cubeView && boundEnvCubeSampler_ == cubeSampler) return;
    boundEnvCubeView_ = cubeView;
    boundEnvCubeSampler_ = cubeSampler;
    VkDevice dev = device_.device();
    if (dev == VK_NULL_HANDLE) return;
    for (std::uint32_t i = 0; i < kDeferredUboSlots; ++i) {
        if (deferredDescSets_[i] != VK_NULL_HANDLE) {
            writeCombinedSamplerSet(dev, deferredDescSets_[i], {
                {7, {boundEnvCubeSampler_, boundEnvCubeView_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
            });
        }
    }
}

void ViewportTarget::updateColorGradingLut(const WorldEnvironmentConfig& env) {
    if (colorLutTex_.image.handle() != VK_NULL_HANDLE &&
        std::abs(env.lutContrast - lastLutContrast_) < 1e-4f &&
        std::abs(env.lutSaturation - lastLutSaturation_) < 1e-4f &&
        std::abs(env.lutTemperature - lastLutTemperature_) < 1e-4f) {
        return;
    }
    lastLutContrast_ = env.lutContrast;
    lastLutSaturation_ = env.lutSaturation;
    lastLutTemperature_ = env.lutTemperature;

    constexpr std::uint32_t kDim = 32;
    constexpr std::uint32_t kWidth = kDim * kDim; // 1024
    constexpr std::uint32_t kHeight = kDim;       // 32
    std::vector<std::uint16_t> lutHalf(static_cast<std::size_t>(kWidth) * kHeight * 4u, 0);

    // Endfield Log2 -> Linear transfer (matching PS_1002 L339 1024x32 R16G16B16A16_FLOAT LUT)
    constexpr float kLogMin = -8.5f;
    constexpr float kLogMax = 6.5f;
    auto logNormToLin = [&](float u) -> float {
        return std::pow(2.0f, glm::mix(kLogMin, kLogMax, std::clamp(u, 0.0f, 1.0f)));
    };
    const glm::vec3 tempShift(
        1.0f + env.lutTemperature * 0.14f,
        1.0f + env.lutTemperature * 0.02f,
        1.0f - env.lutTemperature * 0.14f);

    for (std::uint32_t b = 0; b < kDim; ++b) {
        const float bf = static_cast<float>(b) / static_cast<float>(kDim - 1u);
        for (std::uint32_t g = 0; g < kDim; ++g) {
            const float gf = static_cast<float>(g) / static_cast<float>(kDim - 1u);
            for (std::uint32_t r = 0; r < kDim; ++r) {
                const float rf = static_cast<float>(r) / static_cast<float>(kDim - 1u);
                glm::vec3 lin(logNormToLin(rf), logNormToLin(gf), logNormToLin(bf));
                lin *= tempShift;
                // Gentle log-space S-curve contrast around mid-grey 0.18
                const float lum = std::max(1e-5f, glm::dot(lin, glm::vec3(0.2126f, 0.7152f, 0.0722f)));
                const float midRatio = lum / 0.18f;
                const float contrastScale = std::pow(midRatio, std::clamp(env.lutContrast, 0.5f, 1.8f)) * 0.18f / lum;
                lin *= contrastScale;
                const float newLum = glm::dot(lin, glm::vec3(0.2126f, 0.7152f, 0.0722f));
                lin = glm::max(glm::vec3(0.0f), glm::mix(glm::vec3(newLum), lin, std::clamp(env.lutSaturation, 0.0f, 2.0f)));

                const std::uint32_t px = b * kDim + r;
                const std::size_t off = (static_cast<std::size_t>(g) * kWidth + px) * 4u;
                lutHalf[off + 0] = glm::packHalf1x16(lin.r);
                lutHalf[off + 1] = glm::packHalf1x16(lin.g);
                lutHalf[off + 2] = glm::packHalf1x16(lin.b);
                lutHalf[off + 3] = glm::packHalf1x16(1.0f);
            }
        }
    }
    if (colorLutTex_.image.handle() != VK_NULL_HANDLE) {
        device_.waitIdle();
    }
    (void)colorLutTex_.uploadRgba16F2D(device_, kWidth, kHeight, lutHalf.data(), lutHalf.size());
    if (compositeDescSets_[0] != VK_NULL_HANDLE) {
        VkDevice dev = device_.device();
        for (std::uint32_t c = 0; c < 2u; ++c) {
            writeCombinedSamplerSet(dev, compositeDescSets_[c], {
                {6, {colorLutTex_.sampler, colorLutTex_.image.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}
            });
        }
    }
}

} // namespace ev
