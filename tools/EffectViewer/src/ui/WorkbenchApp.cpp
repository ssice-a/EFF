#include "ui/WorkbenchApp.h"
#include "ui/UiPlatform.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

#include <SDL3/SDL_vulkan.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>
#include <implot.h>
#include <ImGuizmo.h>
#include <nlohmann/json.hpp>

#include "core/CharacterLoader.h"
#include "core/EffectPackageLoader.h"
#include "core/PackageSaver.h"
#include "core/SkillTimeline.h"

namespace fs = std::filesystem;

namespace ev {
namespace {

void checkVk(VkResult res, const char* what) {
    if (res != VK_SUCCESS) {
        throw std::runtime_error(std::string(what) + " failed (VkResult=" + std::to_string(res) + ")");
    }
}

void applyStudioTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 3.0f;
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;
    style.TabRounding = 3.0f;
    style.PopupRounding = 4.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.ItemSpacing = ImVec2(6.0f, 4.0f);
    style.FramePadding = ImVec2(6.0f, 3.0f);

    // Blender-inspired neutral dark slate with clear contrast & readable selection blues
    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.115f, 0.120f, 0.135f, 1.0f);
    c[ImGuiCol_ChildBg] = ImVec4(0.095f, 0.100f, 0.115f, 1.0f);
    c[ImGuiCol_PopupBg] = ImVec4(0.13f, 0.14f, 0.16f, 0.98f);
    c[ImGuiCol_Border] = ImVec4(0.24f, 0.26f, 0.31f, 0.85f);
    c[ImGuiCol_FrameBg] = ImVec4(0.17f, 0.18f, 0.22f, 1.0f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.23f, 0.26f, 0.32f, 1.0f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.26f, 0.34f, 0.45f, 1.0f);
    c[ImGuiCol_Header] = ImVec4(0.22f, 0.37f, 0.54f, 0.72f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.28f, 0.48f, 0.68f, 0.88f);
    c[ImGuiCol_HeaderActive] = ImVec4(0.32f, 0.56f, 0.80f, 1.0f);
    c[ImGuiCol_TitleBg] = ImVec4(0.10f, 0.11f, 0.13f, 1.0f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.16f, 0.20f, 0.27f, 1.0f);
    c[ImGuiCol_Tab] = ImVec4(0.14f, 0.16f, 0.19f, 1.0f);
    c[ImGuiCol_TabHovered] = ImVec4(0.26f, 0.42f, 0.60f, 1.0f);
    c[ImGuiCol_TabSelected] = ImVec4(0.22f, 0.34f, 0.48f, 1.0f);
    c[ImGuiCol_TabDimmedSelected] = ImVec4(0.16f, 0.22f, 0.30f, 1.0f);
    c[ImGuiCol_Button] = ImVec4(0.21f, 0.24f, 0.29f, 1.0f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.29f, 0.42f, 0.58f, 1.0f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.26f, 0.50f, 0.74f, 1.0f);
    c[ImGuiCol_CheckMark] = ImVec4(0.38f, 0.80f, 0.98f, 1.0f);
}

glm::mat4 buildGizmoViewLH(const Camera& cam) {
    const glm::vec3 pos = cam.position();
    return glm::lookAtLH(pos, cam.target, glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 buildGizmoProjLH(const Camera& cam, float aspect) {
    // ImGuizmo::worldToPos & ComputeCameraRay already flip Y for OpenGL-style clip projection (p[1][1] > 0).
    return glm::perspectiveLH_ZO(cam.fovYRadians, aspect, cam.nearPlane, cam.farPlane);
}

const char* editorTypeLabel(EditorType t) {
    switch (t) {
        case EditorType::Viewport3D:         return "3D 实时视口";
        case EditorType::Outliner:           return "大纲与集合";
        case EditorType::Inspector:          return "属性检查器";
        case EditorType::Timeline:           return "时间轴与技能总览";
        case EditorType::GraphEditor:        return "动作曲线与渐变";
        case EditorType::CharacterAction:    return "角色动作与挂点驱动";
        case EditorType::AssetImporterBuild: return "从游戏导入与打包";
        default:                             return "未知编辑器";
    }
}

std::string toLowerStr(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

bool containsStrNoCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    return toLowerStr(haystack).find(toLowerStr(needle)) != std::string::npos;
}

void pushRecentPath(std::vector<fs::path>& list, const fs::path& p) {
    if (p.empty()) return;
    const fs::path norm = p.lexically_normal();
    list.erase(std::remove_if(list.begin(), list.end(), [&](const fs::path& x) {
        return x.lexically_normal() == norm;
    }), list.end());
    list.insert(list.begin(), norm);
    if (list.size() > 8) list.resize(8);
}

} // namespace

WorkbenchApp::WorkbenchApp() = default;

WorkbenchApp::~WorkbenchApp() {
    shutdown();
}

bool WorkbenchApp::initialize(const fs::path& initialPackage,
                              bool enableValidation,
                              const fs::path& initialCharacter,
                              const fs::path& initialCharAnim,
                              const std::string& mountBoneSubstr,
                              float triggerOffsetSec,
                              const fs::path& initialSkillTimeline,
                              int initialSkillEntry,
                              int initialSkillEvent) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return false;
    }

    std::snprintf(gameDirBuf_.data(), gameDirBuf_.size(), "%s", "D:/Hypergryph Launcher/games/Endfield Game");
    std::snprintf(gameWorkspaceBuf_.data(), gameWorkspaceBuf_.size(), "%s", "auto");
    std::snprintf(exportTargetRootBuf_.data(), exportTargetRootBuf_.size(), "%s", "E:/EIEM_Workspace/imported_effects");
    std::snprintf(gameFilterBuf_.data(), gameFilterBuf_.size(), "%s", "laevat");

    window_ = SDL_CreateWindow(
        "终末地特效工作台 EffectViewer [Vulkan SPIR-V | Blender 交互范式]",
        static_cast<int>(swapchainExtent_.width),
        static_cast<int>(swapchainExtent_.height),
        SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
    );
    if (!window_) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        return false;
    }
    SDL_StartTextInput(window_);

    device_ = std::make_unique<VulkanDevice>(window_, enableValidation);

    for (auto& fsync : frames_) {
        VkCommandPoolCreateInfo cpci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr,
            VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, device_->graphicsFamily()};
        checkVk(vkCreateCommandPool(device_->device(), &cpci, nullptr, &fsync.cmdPool), "vkCreateCommandPool");

        VkCommandBufferAllocateInfo cbai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr,
            fsync.cmdPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
        checkVk(vkAllocateCommandBuffers(device_->device(), &cbai, &fsync.cmdBuffer), "vkAllocateCommandBuffers");

        VkSemaphoreCreateInfo sci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        checkVk(vkCreateSemaphore(device_->device(), &sci, nullptr, &fsync.imageAvailable), "vkCreateSemaphore");
        checkVk(vkCreateSemaphore(device_->device(), &sci, nullptr, &fsync.renderFinished), "vkCreateSemaphore");

        VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT};
        checkVk(vkCreateFence(device_->device(), &fci, nullptr, &fsync.inFlight), "vkCreateFence");
    }

    if (!createSwapchain() || !initImGui()) {
        return false;
    }

    worldEnv_.applyPreset(bgPreset_);
    viewportTarget_ = std::make_unique<ViewportTarget>(*device_);
    viewportTarget_->create(1280, 720, true);

    renderer_ = std::make_unique<EffectRenderer>(*device_);
    renderer_->initialize(viewportTarget_->shadowRenderPass(),
                          viewportTarget_->depthPreRenderPass(),
                          viewportTarget_->gbufferRenderPass(),
                          viewportTarget_->sceneRenderPass());

    if (!initialPackage.empty()) {
        openPackage(initialPackage);
    } else if (initialSkillTimeline.empty()) {
        const fs::path defaultSample =
            "C:/Users/25487/.gemini/antigravity/brain/20be4f8c-f2f4-4755-ac2c-c1b2ccd2b613/scratch/TestRuntimeOut";
        if (fs::exists(defaultSample / "runtime" / "runtime-assets.json")) {
            openPackage(defaultSample);
        }
    }

    if (!initialCharacter.empty()) {
        if (openCharacterPackage(initialCharacter)) {
            character_.triggerOffsetSec = triggerOffsetSec;
            if (!mountBoneSubstr.empty()) {
                std::string low = mountBoneSubstr;
                for (char& ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                for (std::size_t i = 0; i < character_.bones.size(); ++i) {
                    std::string bp = character_.bones[i].path;
                    for (char& ch : bp) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                    if (bp.find(low) != std::string::npos) {
                        character_.mountBoneIndex = static_cast<std::int32_t>(i);
                        break;
                    }
                }
            }
        }
    } else {
        const fs::path laevatChar =
            "E:/EIEM_Workspace/assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0016_laevat_postmodel.eff";
        const fs::path defaultChar = fs::exists(laevatChar / "mod.ini")
            ? laevatChar
            : fs::path("E:/EIEM_Workspace/assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0035_liino_postmodel.eff");
        if (fs::exists(defaultChar / "mod.ini")) {
            std::snprintf(charPathBuf_.data(), charPathBuf_.size(), "%s", defaultChar.string().c_str());
        }
    }
    if (!initialCharAnim.empty() && character_.valid()) {
        openCharacterAnimation(initialCharAnim);
    }
    if (!initialSkillTimeline.empty()) {
        openSkillTimeline(initialSkillTimeline, initialSkillEntry, initialSkillEvent);
    }

    return true;
}

bool WorkbenchApp::createSwapchain() {
    VkSurfaceCapabilitiesKHR caps{};
    checkVk(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device_->physicalDevice(), device_->surface(), &caps),
        "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");

    std::uint32_t fmtCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device_->physicalDevice(), device_->surface(), &fmtCount, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(fmtCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(device_->physicalDevice(), device_->surface(), &fmtCount, formats.data());

    VkSurfaceFormatKHR chosenFmt = formats.front();
    for (const auto& f : formats) {
        if (f.format == VK_FORMAT_B8G8R8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            chosenFmt = f;
            break;
        }
    }
    swapchainFormat_ = chosenFmt.format;

    if (caps.currentExtent.width != std::numeric_limits<std::uint32_t>::max()) {
        swapchainExtent_ = caps.currentExtent;
    } else {
        int pw = 1280, ph = 720;
        SDL_GetWindowSizeInPixels(window_, &pw, &ph);
        swapchainExtent_.width = std::clamp(static_cast<std::uint32_t>(pw), caps.minImageExtent.width, caps.maxImageExtent.width);
        swapchainExtent_.height = std::clamp(static_cast<std::uint32_t>(ph), caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (swapchainExtent_.width == 0 || swapchainExtent_.height == 0) {
        return false;
    }

    std::uint32_t imgCount = caps.minImageCount + 1;
    if (caps.maxImageCount > 0 && imgCount > caps.maxImageCount) {
        imgCount = caps.maxImageCount;
    }

    VkSwapchainCreateInfoKHR sci{};
    sci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    sci.surface = device_->surface();
    sci.minImageCount = imgCount;
    sci.imageFormat = chosenFmt.format;
    sci.imageColorSpace = chosenFmt.colorSpace;
    sci.imageExtent = swapchainExtent_;
    sci.imageArrayLayers = 1;
    sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    std::array<std::uint32_t, 2> queueFamilies{device_->graphicsFamily(), device_->presentFamily()};
    if (device_->graphicsFamily() != device_->presentFamily()) {
        sci.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        sci.queueFamilyIndexCount = 2;
        sci.pQueueFamilyIndices = queueFamilies.data();
    } else {
        sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }
    sci.preTransform = caps.currentTransform;
    sci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    sci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    sci.clipped = VK_TRUE;

    checkVk(vkCreateSwapchainKHR(device_->device(), &sci, nullptr, &swapchain_), "vkCreateSwapchainKHR");

    std::uint32_t actualCount = 0;
    vkGetSwapchainImagesKHR(device_->device(), swapchain_, &actualCount, nullptr);
    swapchainImages_.resize(actualCount);
    vkGetSwapchainImagesKHR(device_->device(), swapchain_, &actualCount, swapchainImages_.data());

    if (swapchainRenderPass_ == VK_NULL_HANDLE) {
        VkAttachmentDescription att{};
        att.format = swapchainFormat_;
        att.samples = VK_SAMPLE_COUNT_1_BIT;
        att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        att.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkSubpassDescription sub{};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.colorAttachmentCount = 1;
        sub.pColorAttachments = &ref;

        VkSubpassDependency dep{};
        dep.srcSubpass = VK_SUBPASS_EXTERNAL;
        dep.dstSubpass = 0;
        dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, nullptr, 0, 1, &att, 1, &sub, 1, &dep};
        checkVk(vkCreateRenderPass(device_->device(), &rpci, nullptr, &swapchainRenderPass_), "vkCreateRenderPass");
    }

    swapchainViews_.resize(actualCount, VK_NULL_HANDLE);
    swapchainFramebuffers_.resize(actualCount, VK_NULL_HANDLE);
    for (std::uint32_t i = 0; i < actualCount; ++i) {
        VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vci.image = swapchainImages_[i];
        vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        vci.format = swapchainFormat_;
        vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        checkVk(vkCreateImageView(device_->device(), &vci, nullptr, &swapchainViews_[i]), "vkCreateImageView");

        VkFramebufferCreateInfo fci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, nullptr, 0,
            swapchainRenderPass_, 1, &swapchainViews_[i], swapchainExtent_.width, swapchainExtent_.height, 1};
        checkVk(vkCreateFramebuffer(device_->device(), &fci, nullptr, &swapchainFramebuffers_[i]), "vkCreateFramebuffer");
    }

    renderFinishedPerImage_.assign(actualCount, VK_NULL_HANDLE);
    for (std::uint32_t i = 0; i < actualCount; ++i) {
        VkSemaphoreCreateInfo smci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        checkVk(vkCreateSemaphore(device_->device(), &smci, nullptr, &renderFinishedPerImage_[i]), "vkCreateSemaphore");
    }

    return true;
}

void WorkbenchApp::destroySwapchain() {
    if (!device_) return;
    VkDevice dev = device_->device();
    for (VkSemaphore s : renderFinishedPerImage_) {
        if (s != VK_NULL_HANDLE) vkDestroySemaphore(dev, s, nullptr);
    }
    renderFinishedPerImage_.clear();
    for (VkFramebuffer fb : swapchainFramebuffers_) {
        if (fb != VK_NULL_HANDLE) vkDestroyFramebuffer(dev, fb, nullptr);
    }
    swapchainFramebuffers_.clear();
    for (VkImageView iv : swapchainViews_) {
        if (iv != VK_NULL_HANDLE) vkDestroyImageView(dev, iv, nullptr);
    }
    swapchainViews_.clear();
    swapchainImages_.clear();
    if (swapchain_ != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(dev, swapchain_, nullptr);
        swapchain_ = VK_NULL_HANDLE;
    }
}

bool WorkbenchApp::recreateSwapchain() {
    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(window_, &pw, &ph);
    if (pw == 0 || ph == 0) {
        return false;
    }
    device_->waitIdle();
    destroySwapchain();
    const bool ok = createSwapchain();
    if (ok && imguiInitialized_) {
        ImGui_ImplVulkan_SetMinImageCount(std::max<std::uint32_t>(2, static_cast<std::uint32_t>(swapchainImages_.size())));
    }
    swapchainRebuildNeeded_ = false;
    return ok;
}

bool WorkbenchApp::initImGui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigDockingWithShift = false; // Allow direct edge-drag splitting/docking without holding Shift

    const fs::path zhFont("C:/Windows/Fonts/msyh.ttc");
    if (fs::exists(zhFont)) {
        io.Fonts->AddFontFromFileTTF(zhFont.string().c_str(), 16.0f, nullptr, io.Fonts->GetGlyphRangesChineseFull());
    } else {
        io.Fonts->AddFontDefault();
    }

    applyStudioTheme();

    ImGui_ImplSDL3_InitForVulkan(window_);

    ImGui_ImplVulkan_InitInfo initInfo{};
    initInfo.ApiVersion = VK_API_VERSION_1_3;
    initInfo.Instance = device_->instance();
    initInfo.PhysicalDevice = device_->physicalDevice();
    initInfo.Device = device_->device();
    initInfo.QueueFamily = device_->graphicsFamily();
    initInfo.Queue = device_->graphicsQueue();
    initInfo.DescriptorPoolSize = 256;
    initInfo.MinImageCount = std::max<std::uint32_t>(2, static_cast<std::uint32_t>(swapchainImages_.size()));
    initInfo.ImageCount = std::max<std::uint32_t>(2, static_cast<std::uint32_t>(swapchainImages_.size()));
    initInfo.PipelineInfoMain.RenderPass = swapchainRenderPass_;
    initInfo.PipelineInfoMain.Subpass = 0;
    initInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

    if (!ImGui_ImplVulkan_Init(&initInfo)) {
        std::cerr << "ImGui_ImplVulkan_Init failed\n";
        return false;
    }

    imguiInitialized_ = true;
    return true;
}

void WorkbenchApp::shutdownImGui() {
    if (!imguiInitialized_) return;
    device_->waitIdle();
    clearPackageTextureThumbs();
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
    imguiInitialized_ = false;
}

void WorkbenchApp::clearPackageTextureThumbs() {
    if (!imguiInitialized_ || packageTexThumbs_.empty()) {
        packageTexThumbs_.clear();
        return;
    }
    device_->waitIdle();
    for (VkDescriptorSet ds : packageTexThumbs_) {
        if (ds != VK_NULL_HANDLE) {
            ImGui_ImplVulkan_RemoveTexture(ds);
        }
    }
    packageTexThumbs_.clear();
}

void WorkbenchApp::syncPackageTextureThumbs() {
    clearPackageTextureThumbs();
    if (!imguiInitialized_ || !renderer_ || !hasPackage_) return;
    const std::size_t count = std::min<std::size_t>(package_.textures.size(), 128u);
    packageTexThumbs_.resize(package_.textures.size(), VK_NULL_HANDLE);
    for (std::size_t i = 0; i < count; ++i) {
        VkSampler smp = VK_NULL_HANDLE;
        VkImageView iv = VK_NULL_HANDLE;
        if (renderer_->getPrimaryTextureBinding(i, smp, iv)) {
            packageTexThumbs_[i] = ImGui_ImplVulkan_AddTexture(smp, iv, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
    }
}

bool WorkbenchApp::openPackage(const fs::path& efffxDir, bool preserveCamera) {
    EffectPackage loaded;
    std::string err;
    if (!EffectPackageLoader::loadPackage(efffxDir, loaded, err)) {
        statusMessage_ = "加载特效包失败：" + err;
        return false;
    }

    clearPackageTextureThumbs();
    device_->waitIdle();
    package_ = std::move(loaded);
    hasPackage_ = true;
    history_.reset(package_);
    baselinePackage_ = package_;
    hasBaseline_ = true;
    pendingUndoLabel_.clear();
    selectedNodeIndex_ = package_.rootNodeIndex;
    selectedMaterialIndex_ = package_.materials.empty() ? -1 : 0;
    pushRecentPath(recentEffectDirs_, efffxDir);

    float maxDur = 2.0f;
    for (const auto& node : package_.nodes) {
        if (node.hasParticleSystem) {
            maxDur = std::max(maxDur, character_.triggerOffsetSec + node.particleSystem.startDelay + node.particleSystem.lengthInSec);
        }
    }
    for (const auto& clip : package_.animations) {
        maxDur = std::max(maxDur, character_.triggerOffsetSec + clip.stopTime);
    }
    if (character_.valid() && character_.activeAnimIndex >= 0 &&
        static_cast<std::size_t>(character_.activeAnimIndex) < character_.animations.size()) {
        maxDur = std::max(maxDur, character_.animations[static_cast<std::size_t>(character_.activeAnimIndex)].duration);
    }
    timelineDuration_ = maxDur;
    timelineSec_ = std::min(timelineSec_, timelineDuration_);

    if (!preserveCamera) {
        focusCameraOnSelectionOrScene();
    }
    renderer_->loadPackageResources(package_);
    syncPackageTextureThumbs();

    const std::string pStr = efffxDir.string();
    std::snprintf(packagePathBuf_.data(), packagePathBuf_.size(), "%s", pStr.c_str());

    const fs::path sidecarSkill = efffxDir / "skill-timeline.json";
    if (fs::exists(sidecarSkill)) {
        openSkillTimeline(sidecarSkill);
    }
    overlayLayers_.erase(
        std::remove_if(overlayLayers_.begin(), overlayLayers_.end(),
            [](const EffectLayerSlot& s) { return s.category == "summon"; }),
        overlayLayers_.end());
    if (autoLoadAssetVfxNames_) {
        const float offSec = character_.valid() ? character_.triggerOffsetSec : 0.0f;
        const float endSec = character_.valid() ? character_.triggerEndSec : -1.0f;
        appendAssetSummonLayers(package_, offSec, endSec);
    }
    syncRendererOverlayResources();
    resetTemporalPlaybackState();

    statusMessage_ = "已加载特效包：" + efffxDir.filename().string() + "（" +
                     std::to_string(package_.nodes.size()) + " 节点，" +
                     std::to_string(package_.materials.size()) + " 材质）";
    return true;
}

bool WorkbenchApp::reloadCurrentPackage() {
    if (!hasPackage_ || package_.rootDir.empty()) return false;
    const fs::path rootCopy = package_.rootDir;
    return openPackage(rootCopy, /*preserveCamera=*/true);
}

void WorkbenchApp::resetTemporalPlaybackState() {
    if (renderer_) renderer_->resetTemporalState();
    if (viewportTarget_) viewportTarget_->resetTaaHistory();
    taaPhase_ = 0;
}

bool WorkbenchApp::undoEdit() {
    if (!hasPackage_) return false;
    std::string lbl;
    if (history_.undo(package_, &lbl)) {
        if (selectedNodeIndex_ >= static_cast<std::int32_t>(package_.nodes.size()) ||
            (selectedNodeIndex_ >= 0 && package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)].deletedInEdit)) {
            selectedNodeIndex_ = package_.rootNodeIndex;
        }
        statusMessage_ = "已撤销：" + (lbl.empty() ? "操作" : lbl);
        pendingUndoLabel_.clear();
        return true;
    }
    statusMessage_ = "没有可撤销的历史记录";
    return false;
}

bool WorkbenchApp::redoEdit() {
    if (!hasPackage_) return false;
    std::string lbl;
    if (history_.redo(package_, &lbl)) {
        if (selectedNodeIndex_ >= static_cast<std::int32_t>(package_.nodes.size())) {
            selectedNodeIndex_ = package_.rootNodeIndex;
        }
        statusMessage_ = "已重做：" + (lbl.empty() ? "操作" : lbl);
        pendingUndoLabel_.clear();
        return true;
    }
    statusMessage_ = "没有可重做的记录";
    return false;
}

void WorkbenchApp::duplicateSelectedNode() {
    if (!hasPackage_ || selectedNodeIndex_ < 0) return;
    if (selectedNodeIndex_ == package_.rootNodeIndex) {
        statusMessage_ = "无法复制根节点，请先选中子发射器或子分组节点";
        return;
    }
    const std::int32_t newIdx = package_.duplicateEmitterNode(selectedNodeIndex_);
    if (newIdx < 0) {
        statusMessage_ = "复制节点失败（已删除节点或索引无效）";
        return;
    }
    selectedNodeIndex_ = newIdx;
    const std::string newName = package_.nodes[static_cast<std::size_t>(newIdx)].name;
    history_.commitIfChanged(package_, "复制发射器：" + newName);
    statusMessage_ = "已复制节点：" + newName;
}

void WorkbenchApp::deleteSelectedNode() {
    if (!hasPackage_ || selectedNodeIndex_ < 0 ||
        static_cast<std::size_t>(selectedNodeIndex_) >= package_.nodes.size()) {
        return;
    }
    if (selectedNodeIndex_ == package_.rootNodeIndex) {
        statusMessage_ = "根节点不可删除";
        return;
    }
    const std::string removedName = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)].name;
    const std::int32_t fallbackParent = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)].parentIndex;
    if (!package_.markNodeDeleted(selectedNodeIndex_, true)) {
        statusMessage_ = "无法删除该节点";
        return;
    }
    selectedNodeIndex_ = (fallbackParent >= 0) ? fallbackParent : package_.rootNodeIndex;
    history_.commitIfChanged(package_, "删除发射器：" + removedName);
    statusMessage_ = "已删除节点：" + removedName + "（可按 Ctrl+Z 撤销恢复）";
}

void WorkbenchApp::toggleSelectedVisibility() {
    if (!hasPackage_ || selectedNodeIndex_ < 0 ||
        static_cast<std::size_t>(selectedNodeIndex_) >= package_.nodes.size()) {
        return;
    }
    auto& node = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)];
    node.visible = !node.visible;
    history_.commitIfChanged(package_, (node.visible ? "显示节点：" : "隐藏节点：") + node.name);
    statusMessage_ = (node.visible ? "已显示节点：" : "已隐藏节点：") + node.name;
}

void WorkbenchApp::createEmptyGroupNode() {
    if (!hasPackage_) return;
    const std::int32_t newIdx = package_.createEmptyGroupNode(selectedNodeIndex_, "FXGroup");
    if (newIdx < 0) return;
    selectedNodeIndex_ = newIdx;
    const std::string nm = package_.nodes[static_cast<std::size_t>(newIdx)].name;
    history_.commitIfChanged(package_, "新建分组节点：" + nm);
    statusMessage_ = "已新建本地分组节点：" + nm;
}

void WorkbenchApp::toggleSelectedSolo() {
    if (!hasPackage_ || selectedNodeIndex_ < 0 ||
        static_cast<std::size_t>(selectedNodeIndex_) >= package_.nodes.size()) {
        return;
    }
    auto& node = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)];
    const bool newSolo = !node.solo;
    node.solo = newSolo;
    history_.commitIfChanged(package_, (newSolo ? "加入独显：" : "移出独显：") + node.name);
    statusMessage_ = newSolo ? ("已加入独显集合：" + node.name) : ("已移出独显：" + node.name);
}

void WorkbenchApp::clearAllSolo() {
    if (!hasPackage_) return;
    bool changed = false;
    for (auto& n : package_.nodes) {
        if (n.solo) {
            n.solo = false;
            changed = true;
        }
    }
    if (changed) {
        history_.commitIfChanged(package_, "退出全部独显");
    }
    statusMessage_ = "已清除所有独显标记";
}

void WorkbenchApp::unhideAllNodes() {
    if (!hasPackage_) return;
    bool changed = false;
    for (auto& n : package_.nodes) {
        if (!n.deletedInEdit && (!n.visible || n.solo || !n.activeSelf)) {
            n.visible = true;
            n.solo = false;
            n.activeSelf = true;
            changed = true;
        }
    }
    if (changed) {
        history_.commitIfChanged(package_, "全部显示 (Alt+H)");
    }
    statusMessage_ = "已恢复显示所有节点 (Alt+H)";
}

void WorkbenchApp::focusCameraOnSelectionOrScene() {
    if (hasPackage_ && selectedNodeIndex_ >= 0 &&
        static_cast<std::size_t>(selectedNodeIndex_) < package_.nodes.size()) {
        const auto& node = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)];
        if (!node.deletedInEdit && selectedNodeIndex_ != package_.rootNodeIndex) {
            const glm::vec3 wp = glm::vec3(node.worldMatrix[3]);
            const float halfExt = std::max(0.45f, node.particleSystem.startSize * 0.75f);
            camera_.focusBounds(wp - glm::vec3(halfExt), wp + glm::vec3(halfExt));
            return;
        }
    }
    if (hasPackage_) {
        glm::vec3 bMin, bMax;
        package_.computeContentBounds(bMin, bMax);
        if (character_.valid() && !character_.meshes.empty()) {
            glm::vec3 cMin(1e9f), cMax(-1e9f);
            bool anyChar = false;
            for (const auto& m : character_.meshes) {
                if (!m.visible) continue;
                cMin = glm::min(cMin, m.boundsMin + character_.modelPosition);
                cMax = glm::max(cMax, m.boundsMax + character_.modelPosition);
                anyChar = true;
            }
            if (anyChar) {
                const glm::vec3 cCenter = 0.5f * (cMin + cMax);
                const glm::vec3 maxReach(2.35f, 1.75f, 2.35f);
                bMin = glm::min(cMin, glm::max(bMin, cCenter - maxReach));
                bMax = glm::max(cMax, glm::min(bMax, cCenter + maxReach));
            }
        }
        camera_.focusBounds(bMin, bMax);
        return;
    }
    if (character_.valid() && !character_.meshes.empty()) {
        glm::vec3 bMin(1e9f), bMax(-1e9f);
        bool any = false;
        for (const auto& m : character_.meshes) {
            if (!m.visible) continue;
            bMin = glm::min(bMin, m.boundsMin + character_.modelPosition);
            bMax = glm::max(bMax, m.boundsMax + character_.modelPosition);
            any = true;
        }
        if (any) camera_.focusBounds(bMin, bMax);
    }
}

void WorkbenchApp::renameSelectedNode(const std::string& newName) {
    if (!hasPackage_ || selectedNodeIndex_ < 0 ||
        static_cast<std::size_t>(selectedNodeIndex_) >= package_.nodes.size() || newName.empty()) {
        return;
    }
    auto& node = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)];
    if (node.name != newName) {
        node.name = newName;
        pendingUndoLabel_ = "重命名节点：" + newName;
    }
}

bool WorkbenchApp::openCharacterPackage(const fs::path& effDir) {
    CharacterModel loaded;
    std::string err;
    if (!CharacterLoader::loadEffPackage(effDir, loaded, err)) {
        statusMessage_ = "加载角色失败：" + err;
        return false;
    }

    device_->waitIdle();
    character_ = std::move(loaded);
    renderer_->loadCharacterResources(character_);

    if (!character_.animations.empty()) {
        character_.activeAnimIndex = character_.animations.size() > 1 ? 1 : 0;
        const float cd = character_.animations[static_cast<std::size_t>(character_.activeAnimIndex)].duration;
        timelineDuration_ = std::max(timelineDuration_, cd);
    }

    if (!character_.meshes.empty()) {
        glm::vec3 bMin(1e9f), bMax(-1e9f);
        bool any = false;
        for (const auto& m : character_.meshes) {
            if (!m.visible) continue;
            if (character_.lodFilter >= 0 && m.lodLevel >= 0 && m.lodLevel != character_.lodFilter) continue;
            bMin = glm::min(bMin, m.boundsMin + character_.modelPosition);
            bMax = glm::max(bMax, m.boundsMax + character_.modelPosition);
            any = true;
        }
        if (any && !hasPackage_) {
            camera_.focusBounds(bMin, bMax);
        }
        if (any) {
            camera_.yawRadians = 2.75f;
        }
    }

    const std::string cStr = effDir.string();
    std::snprintf(charPathBuf_.data(), charPathBuf_.size(), "%s", cStr.c_str());

    charVfxPartVisible_ = false;
    for (const auto& m : character_.meshes) {
        if (containsStrNoCase(m.name, "vfx") && m.visible) {
            charVfxPartVisible_ = true;
            break;
        }
    }

    scannedWorkspaceEffs_ = false;
    scanWorkspaceAssets();
    if (!weaponModel_.valid() && containsStrNoCase(character_.name, "laevat")) {
        for (const auto& wp : discoveredWeaponEffs_) {
            if (containsStrNoCase(wp.filename().string(), "wpn_sword_0021_refined")) {
                openWeaponPackage(wp);
                break;
            }
        }
    } else if (weaponModel_.valid()) {
        weaponAttachBoneIdx_ = SkillTimelineLoader::resolveMountBoneIndex(character_, "Bip001_R_Hand");
        if (weaponAttachBoneIdx_ < 0) weaponAttachBoneIdx_ = SkillTimelineLoader::resolveMountBoneIndex(character_, "R_Hand");
    }

    statusMessage_ = "已加载角色：" + character_.name +
                     "（骨骼=" + std::to_string(character_.bones.size()) +
                     "，网格=" + std::to_string(character_.meshes.size()) + "）";
    resetTemporalPlaybackState();
    return true;
}

bool WorkbenchApp::openWeaponPackage(const fs::path& effDir) {
    CharacterModel loaded;
    std::string err;
    if (!CharacterLoader::loadEffPackage(effDir, loaded, err)) {
        statusMessage_ = "加载武器失败：" + err;
        return false;
    }

    device_->waitIdle();
    weaponModel_ = std::move(loaded);
    renderer_->loadWeaponResources(weaponModel_);
    weaponEnabled_ = true;
    if (character_.valid()) {
        weaponAttachBoneIdx_ = SkillTimelineLoader::resolveMountBoneIndex(character_, "Bip001_R_Hand");
        if (weaponAttachBoneIdx_ < 0) weaponAttachBoneIdx_ = SkillTimelineLoader::resolveMountBoneIndex(character_, "R_Hand");
        if (weaponAttachBoneIdx_ < 0) weaponAttachBoneIdx_ = SkillTimelineLoader::resolveMountBoneIndex(character_, "Prop1");
    } else {
        weaponAttachBoneIdx_ = -1;
    }
    statusMessage_ = "已挂载武器：" + weaponModel_.name + "（网格=" + std::to_string(weaponModel_.meshes.size()) + "）";
    resetTemporalPlaybackState();
    return true;
}

void WorkbenchApp::clearWeaponPackage() {
    if (!weaponModel_.valid()) return;
    device_->waitIdle();
    weaponModel_ = {};
    weaponAttachBoneIdx_ = -1;
    if (renderer_) renderer_->clearWeaponResources();
    statusMessage_ = "已卸载当前武器模型";
    resetTemporalPlaybackState();
}

bool WorkbenchApp::openCharacterAnimation(const fs::path& animPath) {
    if (!character_.valid()) {
        statusMessage_ = "请先加载角色模型 (.eff)，再加载动作文件 (.eanim)";
        return false;
    }
    std::string err;
    if (!CharacterLoader::loadAnimationFile(animPath, character_, err)) {
        statusMessage_ = "加载角色动作失败：" + err;
        return false;
    }
    if (character_.activeAnimIndex >= 0 &&
        static_cast<std::size_t>(character_.activeAnimIndex) < character_.animations.size()) {
        const auto& c = character_.animations[static_cast<std::size_t>(character_.activeAnimIndex)];
        timelineDuration_ = std::max(timelineDuration_, c.duration);
        statusMessage_ = "已导入动作库：" + c.name + "（共 " + std::to_string(character_.animations.size()) + " 个动作）";
    }
    std::snprintf(charAnimPathBuf_.data(), charAnimPathBuf_.size(), "%s", animPath.string().c_str());
    resetTemporalPlaybackState();
    return true;
}

bool WorkbenchApp::openSkillTimeline(const fs::path& jsonPath, int entryIdx, int eventIdx) {
    SkillTimelineDocument doc;
    std::string err;
    if (!SkillTimelineLoader::loadFromFile(jsonPath, doc, err)) {
        statusMessage_ = "加载技能时间轴失败：" + err;
        return false;
    }
    doc.activeEntryIndex = std::clamp(entryIdx, 0, static_cast<int>(doc.entries.size()) - 1);
    const auto& curEntry = doc.entries[static_cast<std::size_t>(doc.activeEntryIndex)];
    if (!curEntry.effectActions.empty()) {
        doc.activeEventIndex = std::clamp(eventIdx, 0, static_cast<int>(curEntry.effectActions.size()) - 1);
    } else {
        doc.activeEventIndex = -1;
    }
    skillTimeline_ = std::move(doc);
    std::snprintf(skillPathBuf_.data(), skillPathBuf_.size(), "%s", jsonPath.string().c_str());
    applyActiveSkillEvent();
    statusMessage_ = "已加载技能时间轴（" + std::to_string(skillTimeline_.entries.size()) + " 条动作/技能映射）";
    return true;
}

void WorkbenchApp::applyActiveSkillEvent() {
    if (!skillTimeline_.valid()) return;
    if (const auto* evt = skillTimeline_.activeEvent()) {
        if (!evt->packagePath.empty()) {
            const fs::path targetPkg(evt->packagePath);
            std::error_code ec;
            const bool samePkg = hasPackage_ && (package_.rootDir.lexically_normal() == targetPkg.lexically_normal());
            if (!samePkg && fs::exists(targetPkg / "runtime" / "runtime-assets.json", ec)) {
                openPackage(targetPkg, /*preserveCamera=*/hasPackage_);
            }
        }
    }
    float suggestedDur = timelineDuration_;
    if (SkillTimelineLoader::applyEventToPreview(
            skillTimeline_, skillTimeline_.activeEntryIndex, skillTimeline_.activeEventIndex,
            character_, suggestedDur)) {
        timelineDuration_ = std::max(timelineDuration_, suggestedDur);
    }
    syncSkillAndIdleLayersForCurrentAnim();
    resetTemporalPlaybackState();
}

std::vector<fs::path> WorkbenchApp::effectSearchDirs() const {
    std::vector<fs::path> dirs;
    std::error_code ec;
    auto pushDir = [&](const fs::path& d) {
        if (d.empty() || !fs::exists(d, ec) || !fs::is_directory(d, ec)) return;
        const fs::path norm = d.lexically_normal();
        for (const auto& existing : dirs) {
            if (existing.lexically_normal() == norm) return;
        }
        dirs.push_back(norm);
    };
    if (hasPackage_ && !package_.rootDir.empty()) pushDir(package_.rootDir.parent_path());
    if (skillTimeline_.valid() && !skillTimeline_.sourcePath.empty()) {
        pushDir(skillTimeline_.sourcePath.parent_path() / "effects");
        pushDir(skillTimeline_.sourcePath.parent_path());
    }
    pushDir(fs::path(exportTargetRootBuf_.data()));
    pushDir(fs::path("E:/EIEM_Workspace/laevat_workbench/effects"));
    pushDir(fs::path("E:/EIEM_Workspace/imported_effects"));
    return dirs;
}

void WorkbenchApp::syncRendererOverlayResources() {
    if (!renderer_) return;
    std::vector<EffectPackage*> ptrs;
    ptrs.reserve(overlayLayers_.size());
    for (const auto& layer : overlayLayers_) {
        if (layer.pkg) ptrs.push_back(layer.pkg.get());
    }
    renderer_->syncOverlayPackageResources(ptrs);
}

void WorkbenchApp::appendAssetSummonLayers(const EffectPackage& sourcePkg, float baseOffsetSec, float baseEndSec) {
    if (!autoLoadAssetVfxNames_) return;
    scanWorkspaceAssets();
    const auto searchDirs = effectSearchDirs();
    const std::string srcStem = toLowerStr(fs::path(sourcePkg.rootDir).stem().string());

    auto alreadyLoaded = [&](const fs::path& dir) {
        const fs::path norm = dir.lexically_normal();
        if (hasPackage_ && package_.rootDir.lexically_normal() == norm) return true;
        for (const auto& l : overlayLayers_) {
            if (l.rootDir.lexically_normal() == norm) return true;
        }
        return false;
    };

    auto tryLoadSummonDir = [&](const fs::path& dir, const std::string& tagName) {
        std::error_code ec;
        if (dir.empty() || alreadyLoaded(dir) || !fs::exists(dir / "runtime" / "runtime-assets.json", ec)) return;
        auto pkgPtr = std::make_shared<EffectPackage>();
        std::string err;
        if (!EffectPackageLoader::loadPackage(dir, *pkgPtr, err) || pkgPtr->nodes.empty()) return;
        EffectLayerSlot slot;
        slot.label = tagName.empty() ? dir.stem().string() : tagName;
        slot.category = "summon";
        slot.rootDir = dir;
        slot.pkg = std::move(pkgPtr);
        slot.enabled = true;
        slot.triggerOffsetSec = baseOffsetSec;
        slot.triggerEndSec = baseEndSec;
        slot.mountBoneIndex = character_.valid() ? character_.mountBoneIndex : -1;
        slot.mountFollowRotation = character_.valid() ? character_.mountFollowRotation : true;
        overlayLayers_.push_back(std::move(slot));
    };

    for (const auto& refName : sourcePkg.effectSetting.referencedVfxNames) {
        if (refName.empty()) continue;
        fs::path resolved;
        for (const auto& dir : searchDirs) {
            resolved = SkillTimelineLoader::resolveEffectDirByName(dir, refName, &discoveredWorkspaceEffects_);
            if (!resolved.empty()) break;
        }
        if (!resolved.empty() && toLowerStr(resolved.stem().string()) != srcStem) {
            tryLoadSummonDir(resolved, refName);
        }
    }

    // Companion fallback when an *_asset proxy prefab has 0 renderable nodes itself
    if (sourcePkg.nodes.empty() && srcStem.size() > 6 && srcStem.rfind("_asset") == srcStem.size() - 6) {
        const std::string coreStem = srcStem.substr(0, srcStem.size() - 6);
        int added = 0;
        for (const auto& cand : discoveredWorkspaceEffects_) {
            const std::string candStem = toLowerStr(cand.stem().string());
            if (candStem == srcStem) continue;
            if (candStem.find(coreStem) != std::string::npos) {
                tryLoadSummonDir(cand, cand.stem().string());
                if (++added >= 3) break;
            }
        }
    }
}

bool WorkbenchApp::addManualOverlayLayer(const fs::path& efffxDir, const std::string& label, const std::string& category, const std::string& mountBoneName) {
    std::error_code ec;
    if (!fs::exists(efffxDir / "runtime" / "runtime-assets.json", ec)) return false;
    const fs::path norm = efffxDir.lexically_normal();
    for (auto& existing : overlayLayers_) {
        if (existing.rootDir.lexically_normal() == norm) {
            existing.enabled = true;
            syncRendererOverlayResources();
            return true;
        }
    }
    auto pkgPtr = std::make_shared<EffectPackage>();
    std::string err;
    if (!EffectPackageLoader::loadPackage(efffxDir, *pkgPtr, err)) {
        statusMessage_ = "叠加特效加载失败：" + err;
        return false;
    }
    EffectLayerSlot slot;
    slot.label = label.empty() ? efffxDir.stem().string() : label;
    slot.category = category.empty() ? "manual" : category;
    slot.rootDir = norm;
    slot.pkg = std::move(pkgPtr);
    slot.enabled = true;
    slot.triggerOffsetSec = 0.0f;
    slot.triggerEndSec = -1.0f;
    if (character_.valid() && !mountBoneName.empty()) {
        slot.mountBoneIndex = SkillTimelineLoader::resolveMountBoneIndex(character_, mountBoneName);
    }
    overlayLayers_.push_back(std::move(slot));
    syncRendererOverlayResources();
    resetTemporalPlaybackState();
    statusMessage_ = "已添加叠加特效图层：" + efffxDir.filename().string();
    return true;
}

void WorkbenchApp::promoteLayerToPrimary(std::size_t idx) {
    if (idx >= overlayLayers_.size()) return;
    const EffectLayerSlot chosen = overlayLayers_[idx];
    if (chosen.rootDir.empty()) return;

    const fs::path targetDir = chosen.rootDir;
    const float offSec = chosen.triggerOffsetSec;
    const float endSec = chosen.triggerEndSec;
    const std::int32_t boneIdx = chosen.mountBoneIndex;
    const bool followRot = chosen.mountFollowRotation;

    if (const auto* entry = skillTimeline_.activeEntry()) {
        for (std::size_t ei = 0; ei < entry->effectActions.size(); ++ei) {
            const fs::path ep(entry->effectActions[ei].packagePath);
            if (!ep.empty() && ep.lexically_normal() == targetDir.lexically_normal()) {
                skillTimeline_.activeEventIndex = static_cast<std::int32_t>(ei);
                applyActiveSkillEvent();
                return;
            }
        }
    }

    if (openPackage(targetDir, /*preserveCamera=*/true)) {
        character_.triggerOffsetSec = offSec;
        character_.triggerEndSec = endSec;
        character_.mountBoneIndex = boneIdx;
        character_.mountFollowRotation = followRot;
        overlayLayers_.erase(
            std::remove_if(overlayLayers_.begin(), overlayLayers_.end(),
                [&](const EffectLayerSlot& s) { return s.rootDir.lexically_normal() == targetDir.lexically_normal(); }),
            overlayLayers_.end());
        syncRendererOverlayResources();
    }
}

void WorkbenchApp::applyBuffPreset(int presetKind) {
    scanWorkspaceAssets();
    overlayLayers_.erase(
        std::remove_if(overlayLayers_.begin(), overlayLayers_.end(),
            [](const EffectLayerSlot& s) { return s.category == "idle_buff"; }),
        overlayLayers_.end());
    if (presetKind == 0) {
        for (auto& m : character_.meshes) {
            if (containsStrNoCase(m.name, "vfx")) m.visible = false;
        }
        charVfxPartVisible_ = false;
        syncRendererOverlayResources();
        statusMessage_ = "已清空常驻待机/Buff 叠加层";
        return;
    }

    const auto dirs = effectSearchDirs();
    auto findByStem = [&](const std::string& stem) -> fs::path {
        for (const auto& d : dirs) {
            const fs::path p = SkillTimelineLoader::resolveEffectDirByName(d, stem, &discoveredWorkspaceEffects_);
            if (!p.empty()) return p;
        }
        return {};
    };

    if (presetKind == 1) {
        addManualOverlayLayer(findByStem("p_fxbat_laevat_buff_trail_loop"), "武器火焰残影Buff", "idle_buff", "Bip001_R_Hand");
        addManualOverlayLayer(findByStem("p_fxbat_laevat_normal_skill_buff_fire"), "战技环身火焰Buff", "idle_buff", "Bip001_Pelvis");
        addManualOverlayLayer(findByStem("p_laevat_normal_skill_buff"), "背脊蓄能Buff", "idle_buff", "beijia_jnt");
    } else if (presetKind == 2) {
        addManualOverlayLayer(findByStem("p_fxui_laevat_toppotential_01"), "顶级潜能头环", "idle_buff", "Bip001_Head");
        for (auto& m : character_.meshes) {
            if (containsStrNoCase(m.name, "vfx")) m.visible = true;
        }
        charVfxPartVisible_ = true;
    } else if (presetKind == 3) {
        addManualOverlayLayer(findByStem("p_laevat_relax_sp_01"), "待机Relax_Sp01主体", "idle_buff", "Bip001_Pelvis");
        addManualOverlayLayer(findByStem("p_fxbat_laevat_relax_sp_01"), "待机Relax战斗焰1", "idle_buff", "Bip001_R_Hand");
        addManualOverlayLayer(findByStem("p_fxbat_laevat_relax_sp_01_2"), "待机Relax战斗焰2", "idle_buff", "Bip001_L_Hand");
        addManualOverlayLayer(findByStem("p_fxbat_laevat_relax_sp_01_3"), "待机Relax战斗焰3", "idle_buff", "");
    }
    syncRendererOverlayResources();
}

void WorkbenchApp::syncSkillAndIdleLayersForCurrentAnim() {
    overlayLayers_.erase(
        std::remove_if(overlayLayers_.begin(), overlayLayers_.end(),
            [](const EffectLayerSlot& s) {
                return s.category == "skill" || s.category == "summon" || s.category == "idle_buff";
            }),
        overlayLayers_.end());

    scanWorkspaceAssets();
    const auto searchDirs = effectSearchDirs();
    float maxLayerEnd = timelineDuration_;

    if (hasPackage_) {
        const float offSec = character_.valid() ? character_.triggerOffsetSec : 0.0f;
        const float endSec = character_.valid() ? character_.triggerEndSec : -1.0f;
        appendAssetSummonLayers(package_, offSec, endSec);
    }

    bool matchedSkillEntry = false;
    if (multiSkillLayerSync_ && skillTimeline_.valid()) {
        if (const auto* entry = skillTimeline_.activeEntry()) {
            matchedSkillEntry = true;
            for (std::size_t ai = 0; ai < entry->effectActions.size(); ++ai) {
                if (static_cast<int>(ai) == skillTimeline_.activeEventIndex) continue;
                const auto& evt = entry->effectActions[ai];
                fs::path fxDir = fs::path(evt.packagePath);
                std::error_code ec;
                if (fxDir.empty() || !fs::exists(fxDir / "runtime" / "runtime-assets.json", ec)) {
                    fxDir.clear();
                    for (const auto& d : searchDirs) {
                        fxDir = SkillTimelineLoader::resolveEffectDirByName(d, evt.effectName, &discoveredWorkspaceEffects_);
                        if (!fxDir.empty()) break;
                    }
                }
                if (fxDir.empty() || (hasPackage_ && fxDir.lexically_normal() == package_.rootDir.lexically_normal())) {
                    continue;
                }
                auto pkgPtr = std::make_shared<EffectPackage>();
                std::string err;
                if (!EffectPackageLoader::loadPackage(fxDir, *pkgPtr, err)) continue;

                EffectLayerSlot slot;
                slot.label = evt.effectName.empty() ? fxDir.stem().string() : evt.effectName;
                slot.category = "skill";
                slot.rootDir = fxDir;
                slot.pkg = pkgPtr;
                slot.enabled = true;
                slot.triggerOffsetSec = evt.startSec();
                slot.triggerEndSec = evt.endSec();
                slot.mountFollowRotation = true;
                slot.mountBoneIndex = character_.valid()
                    ? SkillTimelineLoader::resolveMountBoneIndex(character_, evt.mountPointName)
                    : -1;
                maxLayerEnd = std::max(maxLayerEnd, evt.endSec() > 0.0f ? evt.endSec() : (evt.startSec() + 2.0f));
                overlayLayers_.push_back(std::move(slot));
                appendAssetSummonLayers(*pkgPtr, evt.startSec(), evt.endSec());
            }
        }
    }

    if (idleBuffLayerActive_ && character_.valid() && character_.activeAnimIndex >= 0 &&
        static_cast<std::size_t>(character_.activeAnimIndex) < character_.animations.size()) {
        const std::string& clipName = character_.animations[static_cast<std::size_t>(character_.activeAnimIndex)].name;
        const bool animMatchedInSkill = skillTimeline_.valid() &&
            !SkillTimelineLoader::findSkillEventsForAnim(skillTimeline_, clipName).empty();
        if (!animMatchedInSkill || !matchedSkillEntry) {
            const auto matchedFx = SkillTimelineLoader::findMatchingEffectsForAnim(clipName, discoveredWorkspaceEffects_);
            int count = 0;
            for (const auto& fxDir : matchedFx) {
                if (hasPackage_ && fxDir.lexically_normal() == package_.rootDir.lexically_normal()) continue;
                auto pkgPtr = std::make_shared<EffectPackage>();
                std::string err;
                if (!EffectPackageLoader::loadPackage(fxDir, *pkgPtr, err)) continue;
                EffectLayerSlot slot;
                slot.label = fxDir.stem().string();
                slot.category = "idle_buff";
                slot.rootDir = fxDir;
                slot.pkg = std::move(pkgPtr);
                slot.enabled = true;
                slot.triggerOffsetSec = 0.0f;
                slot.triggerEndSec = -1.0f;
                slot.mountBoneIndex = SkillTimelineLoader::resolveMountBoneIndex(character_, "Bip001_Pelvis");
                overlayLayers_.push_back(std::move(slot));
                if (++count >= 6) break;
            }
        }
    }

    timelineDuration_ = std::max(timelineDuration_, maxLayerEnd);
    syncRendererOverlayResources();
}

void WorkbenchApp::scanWorkspaceAssets() {
    if (scannedWorkspaceEffs_) return;
    scannedWorkspaceEffs_ = true;
    discoveredCharEffs_.clear();
    discoveredWeaponEffs_.clear();
    discoveredWorkspaceEffects_.clear();

    std::error_code ec;
    const fs::path charBase = "E:/EIEM_Workspace/assets/beyond/dynamicassets/gameplay";
    if (fs::exists(charBase, ec)) {
        for (auto it = fs::recursive_directory_iterator(charBase, ec); it != fs::recursive_directory_iterator(); ++it) {
            if (ec) break;
            if (it->is_directory()) {
                const std::string pLow = toLowerStr(it->path().string());
                if (pLow.find(".eff-backups") != std::string::npos) {
                    it.disable_recursion_pending();
                    continue;
                }
                if (it->path().extension() == ".eff") {
                    if (pLow.find("\\weapons\\") != std::string::npos || pLow.find("/weapons/") != std::string::npos ||
                        containsStrNoCase(it->path().filename().string(), "wpn_")) {
                        discoveredWeaponEffs_.push_back(it->path());
                    } else {
                        discoveredCharEffs_.push_back(it->path());
                    }
                    it.disable_recursion_pending();
                }
            }
        }
        std::sort(discoveredCharEffs_.begin(), discoveredCharEffs_.end());
        std::sort(discoveredWeaponEffs_.begin(), discoveredWeaponEffs_.end());
    }

    const std::array<fs::path, 3> fxSearchRoots = {
        fs::path("E:/EIEM_Workspace/laevat_workbench/effects"),
        fs::path("E:/EIEM_Workspace/imported_effects"),
        fs::path(exportTargetRootBuf_.data())
    };
    for (const auto& root : fxSearchRoots) {
        if (root.empty() || !fs::exists(root, ec)) continue;
        for (const auto& entry : fs::directory_iterator(root, ec)) {
            if (ec) break;
            if (entry.is_directory() && fs::exists(entry.path() / "effect.json", ec)) {
                discoveredWorkspaceEffects_.push_back(entry.path());
            }
        }
    }
    std::sort(discoveredWorkspaceEffects_.begin(), discoveredWorkspaceEffects_.end());
    discoveredWorkspaceEffects_.erase(
        std::unique(discoveredWorkspaceEffects_.begin(), discoveredWorkspaceEffects_.end()),
        discoveredWorkspaceEffects_.end());
}

fs::path WorkbenchApp::locateAnimeStudioExe() const {
    const std::array<fs::path, 3> candidates = {
        fs::path("E:/vscode/EIEM/tools/AnimeStudio/AnimeStudio.GUI/bin/Release/net9.0-windows/AnimeStudio.GUI.exe"),
        fs::path("E:/vscode/EIEM/tools/AnimeStudio/AnimeStudio.GUI/bin/Debug/net9.0-windows/AnimeStudio.GUI.exe"),
        fs::current_path() / "AnimeStudio.GUI.exe"
    };
    std::error_code ec;
    for (const auto& p : candidates) {
        if (fs::exists(p, ec)) return p;
    }
    return {};
}

bool WorkbenchApp::queryGamePrefabs() {
    const fs::path cliExe = locateAnimeStudioExe();
    if (cliExe.empty()) {
        gameImportStatus_ = "未找到 AnimeStudio.GUI.exe，请先编译 AnimeStudio.GUI。";
        statusMessage_ = gameImportStatus_;
        return false;
    }
    const std::string gameDir = gameDirBuf_.data();
    const std::string wsHint = std::strlen(gameWorkspaceBuf_.data()) > 0 ? gameWorkspaceBuf_.data() : "auto";
    const std::string filter = gameFilterBuf_.data();

    HiddenCommandResult cmd = UiPlatform::runHiddenConsoleCommand(
        cliExe, {"--list-eff-prefabs", gameDir, wsHint, filter}, cliExe.parent_path());
    if (!cmd.launchError.empty()) {
        gameImportStatus_ = "启动检索失败：" + cmd.launchError;
        statusMessage_ = gameImportStatus_;
        return false;
    }
    if (cmd.exitCode != 0) {
        gameImportStatus_ = "游戏目录检索失败（退出码 " + std::to_string(cmd.exitCode) + "）：" +
                            (!cmd.stderrText.empty() ? cmd.stderrText : cmd.stdoutText);
        statusMessage_ = gameImportStatus_;
        return false;
    }

    try {
        const nlohmann::json j = nlohmann::json::parse(cmd.stdoutText);
        if (j.contains("workspace") && j["workspace"].is_string()) {
            const std::string ws = j["workspace"].get<std::string>();
            if (!ws.empty()) {
                std::snprintf(gameWorkspaceBuf_.data(), gameWorkspaceBuf_.size(), "%s", ws.c_str());
            }
        }
        gamePrefabResults_.clear();
        const fs::path outRoot(exportTargetRootBuf_.data());
        std::error_code ec;
        for (const auto& row : j.value("effects", nlohmann::json::array())) {
            if (!row.is_string()) continue;
            GamePrefabEntry item;
            item.containerPath = row.get<std::string>();
            const fs::path cp(item.containerPath);
            item.displayName = cp.stem().string();
            const fs::path maybeExported = outRoot / (cp.stem().string() + ".efffx");
            if (fs::exists(maybeExported / "effect.json", ec)) {
                item.alreadyExported = true;
                item.exportedDir = maybeExported;
            }
            gamePrefabResults_.push_back(std::move(item));
        }
        const int totalFx = j.value("totalEffects", static_cast<int>(gamePrefabResults_.size()));
        gameImportStatus_ = "检索完成：匹配到 " + std::to_string(totalFx) + " 个特效预制体（显示前 " +
                            std::to_string(gamePrefabResults_.size()) + " 个）。";
        statusMessage_ = gameImportStatus_;
        return true;
    } catch (const std::exception& ex) {
        gameImportStatus_ = std::string("解析索引 JSON 失败：") + ex.what();
        statusMessage_ = gameImportStatus_;
        return false;
    }
}

bool WorkbenchApp::exportSelectedGamePrefabs(bool autoOpenFirst) {
    std::vector<std::string> targets;
    for (const auto& item : gamePrefabResults_) {
        if (item.selected) targets.push_back(item.containerPath);
    }
    if (targets.empty()) {
        gameImportStatus_ = "请先勾选至少一个要导出的游戏特效 Prefab。";
        statusMessage_ = gameImportStatus_;
        return false;
    }
    const fs::path cliExe = locateAnimeStudioExe();
    if (cliExe.empty()) {
        gameImportStatus_ = "未找到 AnimeStudio.GUI.exe，无法导出。";
        statusMessage_ = gameImportStatus_;
        return false;
    }

    std::vector<std::string> args = {
        "--export-eff-effects-flat",
        gameDirBuf_.data(),
        std::strlen(gameWorkspaceBuf_.data()) > 0 ? gameWorkspaceBuf_.data() : "auto",
        exportTargetRootBuf_.data()
    };
    args.insert(args.end(), targets.begin(), targets.end());

    HiddenCommandResult cmd = UiPlatform::runHiddenConsoleCommand(cliExe, args, cliExe.parent_path());
    if (!cmd.launchError.empty()) {
        gameImportStatus_ = "启动导出进程失败：" + cmd.launchError;
        statusMessage_ = gameImportStatus_;
        return false;
    }
    if (cmd.exitCode != 0 && cmd.stdoutText.empty()) {
        gameImportStatus_ = "导出失败：" + cmd.stderrText;
        statusMessage_ = gameImportStatus_;
        return false;
    }

    try {
        const nlohmann::json res = nlohmann::json::parse(cmd.stdoutText);
        const auto& exported = res.value("exported", nlohmann::json::array());
        const auto& failed = res.value("failed", nlohmann::json::array());
        scannedWorkspaceEffs_ = false;
        scanWorkspaceAssets();

        for (auto& g : gamePrefabResults_) {
            const fs::path p = fs::path(exportTargetRootBuf_.data()) / (fs::path(g.containerPath).stem().string() + ".efffx");
            std::error_code ec;
            if (fs::exists(p / "effect.json", ec)) {
                g.alreadyExported = true;
                g.exportedDir = p;
            }
        }

        gameImportStatus_ = "导出完成：成功 " + std::to_string(exported.size()) + " 个，失败 " + std::to_string(failed.size()) + " 个。";
        if (!failed.empty() && failed[0].is_string()) {
            gameImportStatus_ += " [" + failed[0].get<std::string>() + "]";
        }
        statusMessage_ = gameImportStatus_;

        if (autoOpenFirst && !exported.empty() && exported[0].is_string()) {
            openPackage(fs::path(exported[0].get<std::string>()));
        }
        return !exported.empty();
    } catch (const std::exception& ex) {
        gameImportStatus_ = std::string("导出结果解析失败：") + ex.what();
        statusMessage_ = gameImportStatus_;
        return false;
    }
}

bool WorkbenchApp::saveCurrentPackage() {
    if (!hasPackage_) return false;
    SaveResult res;
    std::string err;
    if (!PackageSaver::saveEdits(package_, res, err)) {
        statusMessage_ = "保存失败：" + err;
        return false;
    }
    statusMessage_ = "已保存到本地工作包（" + std::to_string(res.filesWritten) + " 个对象 JSON）";
    return true;
}

fs::path WorkbenchApp::findPackFormat3Script() const {
    const std::array<fs::path, 3> candidates = {
        fs::path("E:/vscode/EIEM/tools/EffectViewer/scripts/pack_eff_format3_mod.py"),
        fs::current_path() / "scripts" / "pack_eff_format3_mod.py",
        fs::current_path() / "pack_eff_format3_mod.py"
    };
    std::error_code ec;
    for (const auto& p : candidates) {
        if (fs::exists(p, ec)) return p;
    }
    return {};
}

bool WorkbenchApp::buildEffBundle() {
    if (!hasPackage_) return false;
    fs::path cleanRoot = package_.rootDir.lexically_normal();
    if (!cleanRoot.has_filename() && cleanRoot.has_parent_path()) {
        cleanRoot = cleanRoot.parent_path();
    }
    const std::string baseName = cleanRoot.filename().string().empty() ? "effect" : cleanRoot.filename().string();
    const fs::path parentDir = cleanRoot.parent_path().empty() ? fs::current_path() : cleanRoot.parent_path();
    const fs::path editsJsonPath = parentDir / (baseName + "_edits.json");
    const fs::path builtDir = parentDir / (baseName + "_built");
    std::string modFolderStem = baseName;
    if (modFolderStem.size() > 6 && toLowerStr(modFolderStem.substr(modFolderStem.size() - 6)) == ".efffx") {
        modFolderStem.resize(modFolderStem.size() - 6);
    }
    const fs::path modOutDir = parentDir / (modFolderStem + "_EFF_Mod");

    SaveResult res;
    std::string err;
    if (!PackageSaver::exportEffEdits(package_, editsJsonPath, res, err)) {
        buildLogSummary_ = "导出差异声明失败：" + err;
        statusMessage_ = buildLogSummary_;
        return false;
    }

    const fs::path cliExe = locateAnimeStudioExe();
    if (cliExe.empty()) {
        buildLogSummary_ = "已写入 EFF 差异描述文件：" + editsJsonPath.string() + "（但未找到 AnimeStudio.GUI.exe 进行编译）";
        statusMessage_ = buildLogSummary_;
        return false;
    }

    // Temporarily swap pristine source files back from .viewer_pristine if Ctrl+S previously mutated local JSONs
    struct PristineSwapGuard {
        struct SavedPair {
            fs::path livePath;
            std::string savedBytes;
        };
        std::vector<SavedPair> restored;
        explicit PristineSwapGuard(const fs::path& root) {
            const fs::path pRoot = root / ".viewer_pristine";
            std::error_code ec;
            if (!fs::exists(pRoot, ec)) return;
            for (const auto& entry : fs::recursive_directory_iterator(pRoot, ec)) {
                if (ec || !entry.is_regular_file()) continue;
                const fs::path rel = fs::relative(entry.path(), pRoot, ec);
                if (ec || rel.empty()) continue;
                const fs::path live = root / rel;
                if (!fs::exists(live, ec)) continue;
                std::ifstream finLive(live, std::ios::binary);
                std::ifstream finPrist(entry.path(), std::ios::binary);
                if (!finLive || !finPrist) continue;
                std::string liveBytes((std::istreambuf_iterator<char>(finLive)), std::istreambuf_iterator<char>());
                std::string pristBytes((std::istreambuf_iterator<char>(finPrist)), std::istreambuf_iterator<char>());
                if (liveBytes != pristBytes) {
                    finLive.close();
                    finPrist.close();
                    std::ofstream fout(live, std::ios::binary | std::ios::trunc);
                    if (fout) {
                        fout.write(pristBytes.data(), static_cast<std::streamsize>(pristBytes.size()));
                        restored.push_back({live, std::move(liveBytes)});
                    }
                }
            }
        }
        ~PristineSwapGuard() {
            for (const auto& sp : restored) {
                std::ofstream fout(sp.livePath, std::ios::binary | std::ios::trunc);
                if (fout) fout.write(sp.savedBytes.data(), static_cast<std::streamsize>(sp.savedBytes.size()));
            }
        }
    } pristineGuard(cleanRoot);

    HiddenCommandResult cmd = UiPlatform::runHiddenConsoleCommand(
        cliExe,
        {"--build-eff-effects", cleanRoot.string(), editsJsonPath.string(), builtDir.string()},
        cliExe.parent_path());

    std::string sidecarStatus;
    const fs::path statusFile = fs::path(builtDir.string() + ".status.txt");
    if (fs::exists(statusFile)) {
        std::ifstream fin(statusFile, std::ios::binary);
        if (fin) {
            sidecarStatus.assign(std::istreambuf_iterator<char>(fin), std::istreambuf_iterator<char>());
        }
    }

    if (cmd.launchError.empty() && cmd.exitCode == 0) {
        lastBuiltOutputDir_ = builtDir;
        lastBuiltFormat3ModDir_.clear();
        buildLogSummary_ = "原生包编译成功（共 " + std::to_string(res.filesWritten) + " 项改动）-> " + builtDir.string();

        const fs::path packerPy = findPackFormat3Script();
        if (!packerPy.empty()) {
            HiddenCommandResult packCmd = UiPlatform::runHiddenConsoleCommand(
                "python",
                {packerPy.string(), cleanRoot.string(), editsJsonPath.string(), builtDir.string(), modOutDir.string(), package_.prefabPath},
                packerPy.parent_path());
            if (packCmd.launchError.empty() && packCmd.exitCode == 0 && fs::exists(modOutDir / "mod.ini")) {
                lastBuiltFormat3ModDir_ = modOutDir;
                buildLogSummary_ += "\nEFF Format 3 Mod 已生成 (mod.ini + .effres) -> " + modOutDir.string();
            } else {
                buildLogSummary_ += "\n[提示] Format 3 打包未完成：" +
                    (!packCmd.stderrText.empty() ? packCmd.stderrText : packCmd.stdoutText);
            }
        }
        if (!sidecarStatus.empty()) buildLogSummary_ += "\n" + sidecarStatus;
        statusMessage_ = lastBuiltFormat3ModDir_.empty()
            ? ("EFF 原生打包成功 -> " + builtDir.string())
            : ("EFF Format 3 Mod 生成成功 -> " + modOutDir.string());
        return true;
    }

    buildLogSummary_ = "EFF 打包失败（退出码 " + std::to_string(cmd.exitCode) + "）";
    if (!sidecarStatus.empty()) buildLogSummary_ += "：" + sidecarStatus;
    else if (!cmd.stderrText.empty()) buildLogSummary_ += "：" + cmd.stderrText;
    else if (!cmd.launchError.empty()) buildLogSummary_ += "：" + cmd.launchError;
    statusMessage_ = buildLogSummary_;
    return false;
}

int WorkbenchApp::run(int captureFrame, int exitAfterFrames) {
    bool running = true;
    std::uint64_t prevTicks = SDL_GetPerformanceCounter();
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    int frameCount = 0;

    auto triggerRenderDocCapture = [&]() {
#ifdef _WIN32
        HMODULE rdocMod = GetModuleHandleA("renderdoc.dll");
        if (!rdocMod) return;
        using GetApiFn = int(__cdecl*)(int, void**);
        auto getApi = reinterpret_cast<GetApiFn>(GetProcAddress(rdocMod, "RENDERDOC_GetAPI"));
        if (!getApi) return;
        void** apiPtrs = nullptr;
        // 10102 = eRENDERDOC_API_Version_1_1_2; slot 15 = TriggerCapture()
        if (getApi(10102, reinterpret_cast<void**>(&apiPtrs)) == 1 && apiPtrs != nullptr && apiPtrs[15] != nullptr) {
            reinterpret_cast<void(__cdecl*)()>(apiPtrs[15])();
        }
#endif
    };

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL3_ProcessEvent(&ev);
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && ev.window.windowID == SDL_GetWindowID(window_)) {
                running = false;
            } else if (ev.type == SDL_EVENT_WINDOW_RESIZED || ev.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                swapchainRebuildNeeded_ = true;
            }
        }

        if (swapchainRebuildNeeded_) {
            if (!recreateSwapchain()) {
                SDL_Delay(16);
                continue;
            }
        }

        const std::uint64_t nowTicks = SDL_GetPerformanceCounter();
        const float dt = static_cast<float>(std::min(0.05, static_cast<double>(nowTicks - prevTicks) / freq));
        prevTicks = nowTicks;

        if (playing_ && (hasPackage_ || (character_.valid() && character_.playingAnim))) {
            timelineSec_ += dt * playbackSpeed_;
            if (timelineSec_ > timelineDuration_) {
                if (looping_) {
                    timelineSec_ = std::fmod(timelineSec_, std::max(0.01f, timelineDuration_));
                    resetTemporalPlaybackState();
                } else {
                    timelineSec_ = timelineDuration_;
                    playing_ = false;
                }
            }
        }

        if (captureFrame >= 0 && frameCount == captureFrame) {
            triggerRenderDocCapture();
        }
        renderFrame(dt);
        ++frameCount;
        if (exitAfterFrames > 0 && frameCount >= exitAfterFrames) {
            running = false;
        }
    }

    return 0;
}

void WorkbenchApp::renderFrame(float /*deltaSeconds*/) {
    if (pendingViewportW_ >= 64 && pendingViewportH_ >= 64) {
        const VkExtent2D cur = viewportTarget_->extent();
        if (cur.width != pendingViewportW_ || cur.height != pendingViewportH_) {
            device_->waitIdle();
            viewportTarget_->resize(pendingViewportW_, pendingViewportH_, true);
        }
        pendingViewportW_ = 0;
        pendingViewportH_ = 0;
    }

    FrameSync& sync = frames_[frameIndex_];
    vkWaitForFences(device_->device(), 1, &sync.inFlight, VK_TRUE, UINT64_MAX);

    std::uint32_t imageIndex = 0;
    const VkResult acqRes = vkAcquireNextImageKHR(
        device_->device(), swapchain_, UINT64_MAX, sync.imageAvailable, VK_NULL_HANDLE, &imageIndex);
    if (acqRes == VK_ERROR_OUT_OF_DATE_KHR) {
        swapchainRebuildNeeded_ = true;
        return;
    }
    if (acqRes != VK_SUCCESS && acqRes != VK_SUBOPTIMAL_KHR) {
        throw std::runtime_error("vkAcquireNextImageKHR failed");
    }

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();

    buildDockspaceAndPanels();

    ImGui::Render();

    vkResetFences(device_->device(), 1, &sync.inFlight);
    vkResetCommandPool(device_->device(), sync.cmdPool, 0);

    VkCommandBuffer cmd = sync.cmdBuffer;
    VkCommandBufferBeginInfo cbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    checkVk(vkBeginCommandBuffer(cmd, &cbi), "vkBeginCommandBuffer");

    EffectPackage* cmpPtr = (hasPackage_ && hasBaseline_ && compareMode_ != 0) ? &baselinePackage_ : nullptr;
    const float cmpSplit = (compareMode_ == 1) ? 0.0f : (compareMode_ == 2 ? compareSplitFrac_ : 1.0f);
    const bool taaActive = (aaMode_ == 1) && (debugViewMode_ == 0);

    WeaponAttachmentInput weaponAttach{};
    weaponAttach.model = (weaponModel_.valid() && weaponEnabled_) ? &weaponModel_ : nullptr;
    weaponAttach.attachBoneIndex = weaponAttachBoneIdx_;
    weaponAttach.localPos = weaponLocalPos_;
    weaponAttach.localEulerDeg = weaponLocalEulerDeg_;
    weaponAttach.scale = weaponScale_;
    weaponAttach.enabled = weaponEnabled_;

    std::vector<OverlayEffectLayerInput> overlayInputs;
    overlayInputs.reserve(overlayLayers_.size());
    for (const auto& layer : overlayLayers_) {
        if (!layer.enabled || !layer.pkg) continue;
        OverlayEffectLayerInput in{};
        in.pkg = layer.pkg.get();
        in.triggerOffsetSec = layer.triggerOffsetSec;
        in.triggerEndSec = layer.triggerEndSec;
        in.mountBoneIndex = layer.mountBoneIndex;
        in.mountFollowRotation = layer.mountFollowRotation;
        in.mountLocalOffset = layer.mountLocalOffset;
        in.mountLocalRotation = layer.mountLocalRotation;
        overlayInputs.push_back(in);
    }

    renderer_->renderScene(
        cmd,
        frameIndex_,
        *viewportTarget_,
        hasPackage_ ? &package_ : nullptr,
        camera_,
        timelineSec_,
        showGrid_,
        wireframe_,
        character_.valid() ? &character_ : nullptr,
        showBoundsGizmo_,
        showShapeGizmo_,
        selectedNodeIndex_,
        cmpPtr,
        cmpSplit,
        bgPreset_,
        showAxes_,
        outlineEnabled_,
        taaActive,
        taaPhase_,
        &worldEnv_,
        weaponAttach.model ? &weaponAttach : nullptr,
        overlayInputs.empty() ? nullptr : &overlayInputs
    );
    TaaUBO taaUbo{};
    renderer_->fillTaaUbo(taaUbo, taaActive, !taaActive);
    const auto& rStats = renderer_->stats();
    viewportTarget_->runCompositePass(
        cmd, frameIndex_, taaUbo, exposure_, debugViewMode_, bloomIntensity_,
        worldEnv_.skyPreset, bloomThreshold_, bloomEnabled_, aaMode_, casStrength_,
        worldEnv_.lutEnabled ? 1.0f : 0.0f,
        rStats.ppChromaticAberration, rStats.ppRadialBlur, rStats.ppBwFlash, rStats.ppSceneDark);
    ++taaPhase_;

    VkClearValue clearColor{};
    clearColor.color = {{0.07f, 0.08f, 0.10f, 1.0f}};
    VkRenderPassBeginInfo rpbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rpbi.renderPass = swapchainRenderPass_;
    rpbi.framebuffer = swapchainFramebuffers_[imageIndex];
    rpbi.renderArea = {{0, 0}, swapchainExtent_};
    rpbi.clearValueCount = 1;
    rpbi.pClearValues = &clearColor;
    vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);

    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);

    vkCmdEndRenderPass(cmd);
    checkVk(vkEndCommandBuffer(cmd), "vkEndCommandBuffer");

    const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSemaphore signalSem = renderFinishedPerImage_[imageIndex];
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = &sync.imageAvailable;
    si.pWaitDstStageMask = &waitStage;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &signalSem;
    checkVk(vkQueueSubmit(device_->graphicsQueue(), 1, &si, sync.inFlight), "vkQueueSubmit");

    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &signalSem;
    pi.swapchainCount = 1;
    pi.pSwapchains = &swapchain_;
    pi.pImageIndices = &imageIndex;
    const VkResult presRes = vkQueuePresentKHR(device_->presentQueue(), &pi);
    if (presRes == VK_ERROR_OUT_OF_DATE_KHR || presRes == VK_SUBOPTIMAL_KHR) {
        swapchainRebuildNeeded_ = true;
    }

    frameIndex_ = (frameIndex_ + 1) % kMaxFramesInFlight;
}

std::string WorkbenchApp::areaWindowTitle(const WorkspaceArea& area) const {
    return std::string(editorTypeLabel(area.type)) + "###Area_" + std::to_string(area.id);
}

void WorkbenchApp::applyWorkspacePreset(WorkspaceLayoutPreset preset) {
    activePreset_ = preset;
    if (preset == WorkspaceLayoutPreset::CompareSplit) {
        compareMode_ = 2;
        compareSplitFrac_ = 0.5f;
    }
    rebuildPresetNextFrame_ = true;
    layoutBuilt_ = false;
}

void WorkbenchApp::addFloatingOrDockedArea(EditorType type, int importerTab) {
    for (auto& a : areas_) {
        if (a.type == type) {
            if (type == EditorType::AssetImporterBuild && importerTab >= 0) {
                a.importerTab = importerTab;
            }
            ImGui::SetWindowFocus(areaWindowTitle(a).c_str());
            return;
        }
    }
    WorkspaceArea area;
    area.id = nextAreaId_++;
    area.type = type;
    area.importerTab = importerTab;
    areas_.push_back(area);
    ImGui::SetNextWindowSize(ImVec2(560.0f, 440.0f), ImGuiCond_FirstUseEver);
}

void WorkbenchApp::processPendingSplit(std::uint32_t dockspaceId) {
    if (!pendingSplit_.pending) return;
    pendingSplit_.pending = false;

    WorkspaceArea newArea;
    newArea.id = nextAreaId_++;
    newArea.type = pendingSplit_.newType;

    const ImGuiID srcDock = static_cast<ImGuiID>(pendingSplit_.sourceDockId);
    if (srcDock != 0 && ImGui::DockBuilderGetNode(srcDock) != nullptr) {
        ImGuiID newNodeId = 0;
        ImGuiID keepNodeId = srcDock;
        const ImGuiDir dir = (pendingSplit_.direction == 0) ? ImGuiDir_Right : ImGuiDir_Down;
        ImGui::DockBuilderSplitNode(srcDock, dir, 0.45f, &newNodeId, &keepNodeId);
        if (keepNodeId != 0) {
            for (const auto& existing : areas_) {
                if (existing.dockId == srcDock) {
                    ImGui::DockBuilderDockWindow(areaWindowTitle(existing).c_str(), keepNodeId);
                }
            }
        }
        ImGui::DockBuilderDockWindow(areaWindowTitle(newArea).c_str(), newNodeId != 0 ? newNodeId : srcDock);
        ImGui::DockBuilderFinish(static_cast<ImGuiID>(dockspaceId));
    }
    areas_.push_back(newArea);
}

void WorkbenchApp::buildDockspaceAndPanels() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float topChromeH = 74.0f;

    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, topChromeH));
    ImGui::SetNextWindowViewport(vp->ID);
    ImGuiWindowFlags chromeFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking |
                                   ImGuiWindowFlags_MenuBar;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 4.0f));
    if (ImGui::Begin("##TopStudioChrome", nullptr, chromeFlags)) {
        drawMainMenuBar();
        drawContextCapsuleBanner();
    }
    ImGui::End();
    ImGui::PopStyleVar();

    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + topChromeH));
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, std::max(100.0f, vp->WorkSize.y - topChromeH)));
    ImGui::SetNextWindowViewport(vp->ID);
    ImGuiWindowFlags hostFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
                                 ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
                                 ImGuiWindowFlags_NoBackground;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("WorkbenchDockHost", nullptr, hostFlags);
    ImGui::PopStyleVar(3);

    const ImGuiID dockspaceId = ImGui::GetID("EffectViewerDockSpace");
    ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);

    if (!layoutBuilt_ || rebuildPresetNextFrame_) {
        layoutBuilt_ = true;
        rebuildPresetNextFrame_ = false;
        areas_.clear();

        auto makeArea = [&](EditorType t, int importerTab = 0) -> WorkspaceArea {
            WorkspaceArea a;
            a.id = nextAreaId_++;
            a.type = t;
            a.importerTab = importerTab;
            areas_.push_back(a);
            return a;
        };

        ImGui::DockBuilderRemoveNode(dockspaceId);
        ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspaceId, ImVec2(vp->WorkSize.x, std::max(100.0f, vp->WorkSize.y - topChromeH)));

        ImGuiID mainId = dockspaceId;
        if (activePreset_ == WorkspaceLayoutPreset::Standard) {
            ImGuiID bottomId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Down, 0.25f, nullptr, &mainId);
            ImGuiID leftId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Left, 0.23f, nullptr, &mainId);
            ImGuiID leftBotId = ImGui::DockBuilderSplitNode(leftId, ImGuiDir_Down, 0.48f, nullptr, &leftId);
            ImGuiID rightId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Right, 0.27f, nullptr, &mainId);
            ImGuiID bottomLeftId = ImGui::DockBuilderSplitNode(bottomId, ImGuiDir_Left, 0.30f, nullptr, &bottomId);

            auto aOut = makeArea(EditorType::Outliner);
            auto aChar = makeArea(EditorType::CharacterAction);
            auto aVp = makeArea(EditorType::Viewport3D);
            auto aIns = makeArea(EditorType::Inspector);
            auto aImp = makeArea(EditorType::AssetImporterBuild, 0);
            auto aTim = makeArea(EditorType::Timeline);
            primaryViewportAreaId_ = aVp.id;

            ImGui::DockBuilderDockWindow(areaWindowTitle(aOut).c_str(), leftId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aChar).c_str(), leftBotId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aVp).c_str(), mainId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aIns).c_str(), rightId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aImp).c_str(), bottomLeftId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aTim).c_str(), bottomId);
        } else if (activePreset_ == WorkspaceLayoutPreset::ActionSync) {
            ImGuiID bottomId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Down, 0.26f, nullptr, &mainId);
            ImGuiID leftId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Left, 0.28f, nullptr, &mainId);
            ImGuiID rightId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Right, 0.27f, nullptr, &mainId);
            ImGuiID rightTopId = ImGui::DockBuilderSplitNode(rightId, ImGuiDir_Up, 0.36f, nullptr, &rightId);

            auto aChar = makeArea(EditorType::CharacterAction);
            auto aVp = makeArea(EditorType::Viewport3D);
            auto aOut = makeArea(EditorType::Outliner);
            auto aIns = makeArea(EditorType::Inspector);
            auto aTim = makeArea(EditorType::Timeline);
            primaryViewportAreaId_ = aVp.id;

            ImGui::DockBuilderDockWindow(areaWindowTitle(aChar).c_str(), leftId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aVp).c_str(), mainId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aOut).c_str(), rightTopId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aIns).c_str(), rightId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aTim).c_str(), bottomId);
        } else if (activePreset_ == WorkspaceLayoutPreset::CurveFocus) {
            ImGuiID leftId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Left, 0.20f, nullptr, &mainId);
            ImGuiID rightId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Right, 0.28f, nullptr, &mainId);
            ImGuiID centerBottomId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Down, 0.44f, nullptr, &mainId);

            auto aOut = makeArea(EditorType::Outliner);
            auto aVp = makeArea(EditorType::Viewport3D);
            auto aGr = makeArea(EditorType::GraphEditor);
            auto aIns = makeArea(EditorType::Inspector);
            primaryViewportAreaId_ = aVp.id;

            ImGui::DockBuilderDockWindow(areaWindowTitle(aOut).c_str(), leftId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aVp).c_str(), mainId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aGr).c_str(), centerBottomId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aIns).c_str(), rightId);
        } else { // CompareSplit
            ImGuiID leftId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Left, 0.20f, nullptr, &mainId);
            ImGuiID rightId = ImGui::DockBuilderSplitNode(mainId, ImGuiDir_Right, 0.30f, nullptr, &mainId);
            ImGuiID rightTopId = ImGui::DockBuilderSplitNode(rightId, ImGuiDir_Up, 0.56f, nullptr, &rightId);

            auto aOut = makeArea(EditorType::Outliner);
            auto aVp = makeArea(EditorType::Viewport3D);
            auto aIns = makeArea(EditorType::Inspector);
            auto aImp = makeArea(EditorType::AssetImporterBuild, 2); // Diff & Build EFF tab
            primaryViewportAreaId_ = aVp.id;

            ImGui::DockBuilderDockWindow(areaWindowTitle(aOut).c_str(), leftId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aVp).c_str(), mainId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aIns).c_str(), rightTopId);
            ImGui::DockBuilderDockWindow(areaWindowTitle(aImp).c_str(), rightId);
        }
        ImGui::DockBuilderFinish(dockspaceId);
    }

    processPendingSplit(static_cast<std::uint32_t>(dockspaceId));

    ImGui::End();

    // Draw every open WorkspaceArea
    for (std::size_t i = 0; i < areas_.size(); ++i) {
        drawAreaWindow(areas_[i]);
    }

    // Reclaim closed areas; ensure primary viewport ownership updates cleanly
    areas_.erase(std::remove_if(areas_.begin(), areas_.end(), [](const WorkspaceArea& a) { return !a.open; }), areas_.end());
    bool primaryAlive = false;
    int firstVpId = -1;
    for (const auto& a : areas_) {
        if (a.type == EditorType::Viewport3D) {
            if (firstVpId < 0) firstVpId = a.id;
            if (a.id == primaryViewportAreaId_) primaryAlive = true;
        }
    }
    if (!primaryAlive && firstVpId >= 0) primaryViewportAreaId_ = firstVpId;

    handleGlobalShortcuts();
    drawShortcutCheatsheetModal();

    if (hasPackage_ && !ImGui::IsAnyItemActive() && !ImGuizmo::IsUsing()) {
        if (history_.commitIfChanged(package_, pendingUndoLabel_.empty() ? "属性调整" : pendingUndoLabel_)) {
            pendingUndoLabel_.clear();
        }
    }
}

void WorkbenchApp::drawMainMenuBar() {
    if (!ImGui::BeginMenuBar()) return;

    if (ImGui::BeginMenu("文件")) {
        if (ImGui::MenuItem("打开特效包 (.efffx)...", nullptr)) {
            fs::path picked;
            const fs::path init = package_.rootDir.empty() ? fs::path("E:/EIEM_Workspace") : package_.rootDir.parent_path();
            if (UiPlatform::pickFolderDialog("选择解包后的特效包文件夹 (.efffx)", init, picked)) {
                openPackage(picked);
            }
        }
        if (ImGui::MenuItem("打开角色模型 (.eff)...", nullptr)) {
            fs::path picked;
            const fs::path init = character_.rootDir.empty()
                ? fs::path("E:/EIEM_Workspace/assets/beyond/dynamicassets/gameplay/actors/postmodels/characters")
                : character_.rootDir.parent_path();
            if (UiPlatform::pickFolderDialog("选择角色模型目录 (.eff)", init, picked)) {
                openCharacterPackage(picked);
            }
        }
        if (ImGui::MenuItem("导入角色动作 (.eanim)...", nullptr, false, character_.valid())) {
            fs::path picked;
            if (UiPlatform::pickOpenFileDialog("选择角色动画文件 (.eanim / .json)", "角色动作 (*.eanim;*.json)", "*.eanim;*.json", "E:/EIEM_Workspace", picked)) {
                openCharacterAnimation(picked);
            }
        }
        if (ImGui::MenuItem("加载技能时间轴 (.json)...", nullptr)) {
            fs::path picked;
            if (UiPlatform::pickOpenFileDialog("选择技能/动作时间轴 JSON", "时间轴配置 (*.json)", "*.json", "E:/EIEM_Workspace", picked)) {
                openSkillTimeline(picked);
            }
        }
        if (!recentEffectDirs_.empty() && ImGui::BeginMenu("最近打开的特效包")) {
            for (const auto& rp : recentEffectDirs_) {
                if (ImGui::MenuItem(rp.filename().string().c_str())) {
                    openPackage(rp);
                }
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("保存修改到本地 (.efffx)", "Ctrl+S", false, hasPackage_)) {
            saveCurrentPackage();
        }
        if (ImGui::MenuItem("重新加载当前特效包", "F5", false, hasPackage_)) {
            reloadCurrentPackage();
        }
        if (ImGui::MenuItem("保存技能触发时间轴预设...", nullptr, false, skillTimeline_.valid())) {
            fs::path outJson;
            const fs::path defPath = fs::path("E:/EIEM_Workspace/laevat_workbench/custom_triggers.skill.json");
            if (UiPlatform::pickSaveFileDialog("保存 EFF 动作触发时间轴 JSON", "JSON 文件 (*.json)", "*.json", defPath, outJson)) {
                std::string err;
                if (SkillTimelineLoader::saveEffTriggerPreset(skillTimeline_, outJson, err)) {
                    statusMessage_ = "已保存动作触发预设：" + outJson.string();
                } else {
                    statusMessage_ = "保存时间轴失败：" + err;
                }
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem("校验并打包导出游戏 EFF Mod", nullptr, false, hasPackage_)) {
            buildEffBundle();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("退出", "Alt+F4")) {
            SDL_Event q{};
            q.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&q);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("编辑")) {
        const std::string uLbl = history_.canUndo() ? ("撤销：" + history_.undoLabel()) : "撤销";
        const std::string rLbl = history_.canRedo() ? ("重做：" + history_.redoLabel()) : "重做";
        if (ImGui::MenuItem(uLbl.c_str(), "Ctrl+Z", false, history_.canUndo())) undoEdit();
        if (ImGui::MenuItem(rLbl.c_str(), "Ctrl+Y", false, history_.canRedo())) redoEdit();
        if (ImGui::MenuItem("全部还原为原版状态", nullptr, false, hasPackage_ && hasBaseline_)) {
            const auto diffList = history_.diff(EditHistory::capture(baselinePackage_), EditHistory::capture(package_), package_);
            if (!diffList.empty()) {
                package_ = baselinePackage_;
                package_.recomputeWorldMatrices();
                history_.commitIfChanged(package_, "还原全部为原版");
                selectedNodeIndex_ = package_.rootNodeIndex;
                statusMessage_ = "已还原全部参数为导入原版状态";
            }
        }
        ImGui::Separator();
        const bool canCloneDel = hasPackage_ && selectedNodeIndex_ >= 0 && selectedNodeIndex_ != package_.rootNodeIndex;
        if (ImGui::MenuItem("复制选中发射器/节点", "Shift+D", false, canCloneDel)) duplicateSelectedNode();
        if (ImGui::MenuItem("删除选中发射器/节点", "X / Del", false, canCloneDel)) deleteSelectedNode();
        ImGui::Separator();
        if (ImGui::MenuItem("隐藏/显示选中节点", "H", false, hasPackage_ && selectedNodeIndex_ >= 0)) toggleSelectedVisibility();
        if (ImGui::MenuItem("仅独显选中节点 (Solo)", "Shift+H", false, hasPackage_ && selectedNodeIndex_ >= 0)) toggleSelectedSolo();
        if (ImGui::MenuItem("显示全部隐藏节点", "Alt+H", false, hasPackage_)) unhideAllNodes();
        ImGui::Separator();
        if (ImGui::BeginMenu("视口鼠标交互习惯")) {
            if (ImGui::MenuItem("Blender 习惯（中键旋转 / Shift+中键平移 / 右键菜单）[推荐]", nullptr, viewportNavMode_ == 0)) {
                viewportNavMode_ = 0;
            }
            if (ImGui::MenuItem("Unity / Maya 习惯（Alt+左键或右键旋转 / 中键平移）", nullptr, viewportNavMode_ == 1)) {
                viewportNavMode_ = 1;
            }
            ImGui::EndMenu();
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("视图")) {
        if (ImGui::MenuItem("聚焦选中节点或场景", "小键盘 . / F / Home")) focusCameraOnSelectionOrScene();
        if (ImGui::MenuItem("正视图（对准人物正面）", "小键盘 1")) camera_.snapFront(false);
        if (ImGui::MenuItem("背视图", "Ctrl + 1")) camera_.snapFront(true);
        if (ImGui::MenuItem("右视图", "小键盘 3")) camera_.snapRight(false);
        if (ImGui::MenuItem("左视图", "Ctrl + 3")) camera_.snapRight(true);
        if (ImGui::MenuItem("顶视图", "小键盘 7")) camera_.snapTop(false);
        if (ImGui::MenuItem("底视图", "Ctrl + 7")) camera_.snapTop(true);
        ImGui::Separator();
        ImGui::MenuItem("显示地面参照网格", nullptr, &showGrid_);
        ImGui::MenuItem("显示世界坐标轴 (+X红 +Y绿 +Z蓝)", nullptr, &showAxes_);
        ImGui::MenuItem("显示选中节点边界框", nullptr, &showBoundsGizmo_);
        ImGui::MenuItem("显示发射器形状线框", nullptr, &showShapeGizmo_);
        ImGui::MenuItem("网格线框着色 (Wireframe)", nullptr, &wireframe_);
        ImGui::MenuItem("角色描边轮廓线 (Outline)", nullptr, &outlineEnabled_);
        ImGui::MenuItem("开启后处理泛光 (Bloom)", nullptr, &bloomEnabled_);
        if (ImGui::BeginMenu("抗锯齿模式 (Anti-Aliasing)")) {
            const char* aaNames[] = {"关闭", "终末地 TAA + CAS (推荐)", "快速 FXAA"};
            for (int i = 0; i < 3; ++i) {
                if (ImGui::MenuItem(aaNames[i], nullptr, aaMode_ == i)) {
                    aaMode_ = i;
                    if (viewportTarget_) viewportTarget_->resetTaaHistory();
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("背景环境预设")) {
            const char* bgNames[] = {"深色工作室 Studio Dark", "中性灰摄影棚 Neutral", "晴空日照 Outdoor Day", "深邃夜战 Night", "纯黑对比 Black"};
            for (int i = 0; i < 5; ++i) {
                if (ImGui::MenuItem(bgNames[i], nullptr, worldEnv_.skyPreset == i)) {
                    bgPreset_ = i;
                    worldEnv_.applyPreset(i);
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("渲染调试通道")) {
            const char* dbgNames[] = {"完整光照 + 泛光", "HDR 原图", "透明通道 Alpha", "运动矢量", "G-Buffer 法线", "G-Buffer 反照率", "深度缓冲 Depth", "泛光 Bloom"};
            for (int i = 0; i < 8; ++i) {
                if (ImGui::MenuItem(dbgNames[i], nullptr, debugViewMode_ == i)) debugViewMode_ = i;
            }
            ImGui::EndMenu();
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("从游戏导入")) {
        if (ImGui::MenuItem("从游戏资源检索并一键导入 (.efffx)...")) {
            addFloatingOrDockedArea(EditorType::AssetImporterBuild, 0);
        }
        if (ImGui::MenuItem("扫描本地工作区已有特效 (E:\\EIEM_Workspace)")) {
            scannedWorkspaceEffs_ = false;
            scanWorkspaceAssets();
            addFloatingOrDockedArea(EditorType::AssetImporterBuild, 0);
        }
        if (ImGui::MenuItem("打开 AnimeStudio 图形界面的【特效工作台 (EFF)】")) {
            const fs::path exe = locateAnimeStudioExe();
            if (!exe.empty()) UiPlatform::openFolderInExplorer(exe);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("页面管理")) {
        if (ImGui::BeginMenu("+ 新增页面 (可拖动停靠或切换类型)")) {
            for (int t = 0; t <= static_cast<int>(EditorType::AssetImporterBuild); ++t) {
                const auto et = static_cast<EditorType>(t);
                if (ImGui::MenuItem(editorTypeLabel(et))) {
                    WorkspaceArea a;
                    a.id = nextAreaId_++;
                    a.type = et;
                    areas_.push_back(a);
                }
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("布局 1：标准制作工作区（大纲/视口/属性/导入/时间轴）", nullptr, activePreset_ == WorkspaceLayoutPreset::Standard)) {
            applyWorkspacePreset(WorkspaceLayoutPreset::Standard);
        }
        if (ImGui::MenuItem("布局 2：动作-特效对帧工作区（强化角色动作与时间轴）", nullptr, activePreset_ == WorkspaceLayoutPreset::ActionSync)) {
            applyWorkspacePreset(WorkspaceLayoutPreset::ActionSync);
        }
        if (ImGui::MenuItem("布局 3：曲线调参工作区（大型曲线与渐变编辑器）", nullptr, activePreset_ == WorkspaceLayoutPreset::CurveFocus)) {
            applyWorkspacePreset(WorkspaceLayoutPreset::CurveFocus);
        }
        if (ImGui::MenuItem("布局 4：改前后分屏对比（原版 vs 修改实时卷帘）", nullptr, activePreset_ == WorkspaceLayoutPreset::CompareSplit)) {
            applyWorkspacePreset(WorkspaceLayoutPreset::CompareSplit);
        }
        ImGui::EndMenu();
    }

    if (ImGui::MenuItem("快捷键说明")) {
        showShortcutModal_ = true;
    }

    ImGui::EndMenuBar();
}

void WorkbenchApp::drawContextCapsuleBanner() {
    ImGui::Separator();

    // 1. Character & Immediate Animation Quick-Switcher
    if (character_.valid()) {
        std::string animName = "静默姿态";
        if (character_.activeAnimIndex >= 0 &&
            static_cast<std::size_t>(character_.activeAnimIndex) < character_.animations.size()) {
            animName = character_.animations[static_cast<std::size_t>(character_.activeAnimIndex)].name;
        }
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.28f, 0.38f, 1.0f));
        if (ImGui::Button(("[动作] " + character_.name + "##CharPill").c_str())) {
            addFloatingOrDockedArea(EditorType::CharacterAction, 0);
        }
        ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("点击打开/定位「角色动作与特效对应」面板");

        ImGui::SameLine();
        ImGui::SetNextItemWidth(230.0f);
        if (ImGui::BeginCombo("##QuickActionSelect", animName.c_str())) {
            for (std::size_t ai = 0; ai < character_.animations.size(); ++ai) {
                const auto& clip = character_.animations[ai];
                const auto matches = SkillTimelineLoader::findSkillEventsForAnim(skillTimeline_, clip.name);
                const bool isSel = (character_.activeAnimIndex == static_cast<std::int32_t>(ai));
                std::string lbl = clip.name + " (" + std::to_string(static_cast<int>(std::lround(clip.duration * 30.0f))) + "f)";
                if (!matches.empty()) lbl += " [" + std::to_string(matches.size()) + "特效]";
                if (ImGui::Selectable((lbl + "##qa" + std::to_string(ai)).c_str(), isSel)) {
                    character_.activeAnimIndex = static_cast<std::int32_t>(ai);
                    timelineDuration_ = std::max(1.5f, clip.duration);
                    timelineSec_ = 0.0f;
                    if (!matches.empty()) {
                        skillTimeline_.activeEntryIndex = matches[0].first;
                        if (matches[0].second >= 0) {
                            skillTimeline_.activeEventIndex = matches[0].second;
                            applyActiveSkillEvent();
                        } else {
                            syncSkillAndIdleLayersForCurrentAnim();
                        }
                    } else {
                        syncSkillAndIdleLayersForCurrentAnim();
                    }
                }
            }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("直接切换角色动作 (%zu 个可用动作)，并自动联动对应技能特效", character_.animations.size());
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.28f, 0.38f, 1.0f));
        if (ImGui::Button("[角色] 无角色模型（点击加载）##CharPill")) {
            addFloatingOrDockedArea(EditorType::CharacterAction, 0);
        }
        ImGui::PopStyleColor();
    }

    // 2. Active Effect & Trigger info pill
    ImGui::SameLine();
    std::string fxText = hasPackage_
        ? (fs::path(package_.rootDir).filename().string() + " (" + std::to_string(package_.nodes.size()) + "节点)")
        : "未打开特效 (.efffx)";
    if (const auto* evt = skillTimeline_.activeEvent()) {
        fxText += " | 挂点:" + (evt->mountPointName.empty() ? std::string("默认") : evt->mountPointName) +
                  " [" + std::to_string(evt->startFrame) + "~" + std::to_string(evt->endFrame) + "f]";
    }
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.25f, 0.34f, 1.0f));
    if (ImGui::Button(("[特效] " + fxText + "##FxPill").c_str())) {
        addFloatingOrDockedArea(EditorType::AssetImporterBuild, 0);
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("点击打开「从游戏导入与工作区特效」列表");

    // 3. Transport + Blender Gizmo buttons
    ImGui::SameLine();
    if (ImGui::Button(playing_ ? "暂停 (Space)" : "播放 (Space)")) {
        playing_ = !playing_;
    }
    ImGui::SameLine();
    ImGui::Checkbox("循环", &looping_);
    ImGui::SameLine();
    const int frameAt30 = static_cast<int>(std::lround(timelineSec_ * 30.0f));
    ImGui::Text("%.2fs (%df)", timelineSec_, frameAt30);

    ImGui::SameLine();
    const auto gizBtn = [&](const char* lbl, int op, const char* tip) {
        const bool active = (gizmoOp_ == op);
        if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.56f, 0.84f, 1.0f));
        if (ImGui::Button(lbl)) gizmoOp_ = op;
        if (active) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip);
    };
    gizBtn("G 移动", 0, "切换移动操纵器 (快捷键 G)");
    ImGui::SameLine();
    gizBtn("R 旋转", 1, "切换旋转操纵器 (快捷键 R)");
    ImGui::SameLine();
    gizBtn("S 缩放", 2, "切换缩放操纵器 (快捷键 S)");

    // 4. Baseline Compare + Diff Badge + Save / Build
    ImGui::SameLine();
    ImGui::SetNextItemWidth(105.0f);
    const char* cmpModes[] = {"效果：修改后", "效果：原版", "原版|修改分屏"};
    ImGui::Combo("##CompareCombo", &compareMode_, cmpModes, 3);
    if (compareMode_ == 2) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70.0f);
        ImGui::SliderFloat("##CmpSplit", &compareSplitFrac_, 0.05f, 0.95f, "%.2f");
    }

    if (hasPackage_ && hasBaseline_) {
        const auto diffs = history_.diff(EditHistory::capture(baselinePackage_), EditHistory::capture(package_), package_);
        ImGui::SameLine();
        if (!diffs.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.34f, 0.14f, 1.0f));
            if (ImGui::Button(("改动:" + std::to_string(diffs.size()) + "##DiffBadge").c_str())) {
                addFloatingOrDockedArea(EditorType::AssetImporterBuild, 2);
            }
            ImGui::PopStyleColor();
        } else {
            ImGui::TextDisabled("无改动");
        }
        ImGui::SameLine();
        if (ImGui::Button("保存 (Ctrl+S)")) saveCurrentPackage();
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.45f, 0.28f, 1.0f));
        if (ImGui::Button("打包游戏 EFF")) buildEffBundle();
        ImGui::PopStyleColor();
    }

    if (!statusMessage_.empty()) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.75f, 0.88f, 0.98f, 1.0f), "| %s", statusMessage_.c_str());
    }
}

void WorkbenchApp::drawShortcutCheatsheetModal() {
    if (showShortcutModal_) {
        ImGui::OpenPopup("Blender 范式快捷键与交互指南");
        showShortcutModal_ = false;
    }
    ImGui::SetNextWindowSize(ImVec2(560.0f, 440.0f), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Blender 范式快捷键与交互指南", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "3D 视口鼠标操作（当前模式：%s）",
            viewportNavMode_ == 0 ? "Blender 习惯 [推荐]" : "Unity / Maya 习惯");
        ImGui::Separator();
        ImGui::BulletText("Blender 模式：鼠标中键拖动 = 环绕旋转视角 (Orbit)");
        ImGui::BulletText("Shift + 鼠标中键拖动 = 平移观察中心 (Pan)");
        ImGui::BulletText("Ctrl + 鼠标中键上下拖动 或 滚轮 = 缩放视角 (Zoom)");
        ImGui::BulletText("鼠标右键单击 = 打开节点快捷菜单 | 视口右上角 XYZ 球可点选切换正/右/顶视图");
        ImGui::BulletText("鼠标左键 = 点击/拖拽 3D 变换轴 (G/R/S)");
        ImGui::Spacing();

        ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "常用快捷键（对齐 Blender）");
        ImGui::Separator();
        ImGui::BulletText("Space：播放 / 暂停特效与角色动作");
        ImGui::BulletText("G / R / S：切换 移动 / 旋转 / 缩放 操纵器");
        ImGui::BulletText("Shift + D：复制当前选中的特效发射器");
        ImGui::BulletText("X 或 Delete：删除当前选中的特效发射器（支持 Ctrl+Z 撤销）");
        ImGui::BulletText("H / Shift+H / Alt+H：隐藏选中 / 仅独显选中 (Solo) / 全部显示");
        ImGui::BulletText("小键盘 . (句号) / Home / Shift+C / F：聚焦选中发射器或完整场景");
        ImGui::BulletText("小键盘 1 / 3 / 7（+Ctrl 反向）：正/右/顶 视图");
        ImGui::BulletText("Ctrl+Z / Ctrl+Y / Ctrl+S：撤销 / 重做 / 保存修改");
        ImGui::Spacing();
        ImGui::TextWrapped("提示：每个子窗口左上角的下拉菜单可以随时切换显示内容（如曲线、时间轴、角色动作、导入打包等）；右上角的「右拆 / 下拆」或直接拖动标签页到边缘都可以自由分屏或合并页面。");
        ImGui::Spacing();
        if (ImGui::Button("关闭", ImVec2(120.0f, 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void WorkbenchApp::handleGlobalShortcuts() {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) return;

    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
        if (io.KeyShift) redoEdit(); else undoEdit();
        return;
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
        redoEdit();
        return;
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) {
        saveCurrentPackage();
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) {
        reloadCurrentPackage();
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) {
        playing_ = !playing_;
        return;
    }
    handleViewportNodeShortcuts();
}

void WorkbenchApp::handleViewportNodeShortcuts() {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) return;

    if (!io.KeyCtrl && !io.KeyAlt && !io.KeyShift) {
        if (ImGui::IsKeyPressed(ImGuiKey_G, false)) gizmoOp_ = 0;
        if (ImGui::IsKeyPressed(ImGuiKey_R, false)) gizmoOp_ = 1;
        if (ImGui::IsKeyPressed(ImGuiKey_S, false)) gizmoOp_ = 2;
        if (viewportNavMode_ == 1) {
            if (ImGui::IsKeyPressed(ImGuiKey_W, false)) gizmoOp_ = 0;
            if (ImGui::IsKeyPressed(ImGuiKey_E, false)) gizmoOp_ = 1;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_H, false)) toggleSelectedVisibility();
        if (ImGui::IsKeyPressed(ImGuiKey_X, false)) deleteSelectedNode();
        if (ImGui::IsKeyPressed(ImGuiKey_F, false) || ImGui::IsKeyPressed(ImGuiKey_Period, false) ||
            ImGui::IsKeyPressed(ImGuiKey_KeypadDecimal, false) || ImGui::IsKeyPressed(ImGuiKey_Home, false)) {
            focusCameraOnSelectionOrScene();
        }
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
        deleteSelectedNode();
    }
    if (io.KeyShift && !io.KeyCtrl && !io.KeyAlt) {
        if (ImGui::IsKeyPressed(ImGuiKey_D, false)) duplicateSelectedNode();
        if (ImGui::IsKeyPressed(ImGuiKey_H, false)) toggleSelectedSolo();
        if (ImGui::IsKeyPressed(ImGuiKey_C, false)) focusCameraOnSelectionOrScene();
    }
    if (io.KeyAlt && !io.KeyCtrl && !io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_H, false)) {
        unhideAllNodes();
    }

    if (ImGui::IsKeyPressed(ImGuiKey_Keypad1, false) || (!io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_1, false))) {
        camera_.snapFront(io.KeyCtrl);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Keypad3, false) || (!io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_3, false))) {
        camera_.snapRight(io.KeyCtrl);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Keypad7, false) || (!io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_7, false))) {
        camera_.snapTop(io.KeyCtrl);
    }
}

void WorkbenchApp::drawAreaHeaderBar(WorkspaceArea& area) {
    ImGui::PushID(area.id);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.0f, 2.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f, 2.0f));

    ImGui::SetNextItemWidth(175.0f);
    int curType = static_cast<int>(area.type);
    const char* labels[] = {
        "3D 实时视口",
        "大纲与集合",
        "属性检查器",
        "时间轴与技能总览",
        "动作曲线与渐变",
        "角色动作与挂点驱动",
        "从游戏导入与打包"
    };
    if (ImGui::Combo("##EditorType", &curType, labels, 7)) {
        area.type = static_cast<EditorType>(curType);
        if (area.type == EditorType::Viewport3D) {
            primaryViewportAreaId_ = area.id;
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("切换此页面显示的编辑器类型（类似 Blender 左上角视图切换）");
    }

    const float btnBlockW = 148.0f;
    const float availW = ImGui::GetContentRegionAvail().x;
    if (availW > btnBlockW) {
        ImGui::SameLine(ImGui::GetCursorPosX() + availW - btnBlockW);
    } else {
        ImGui::SameLine();
    }

    if (ImGui::Button("右拆##SplitR")) {
        pendingSplit_.pending = true;
        pendingSplit_.sourceAreaId = area.id;
        pendingSplit_.sourceDockId = static_cast<std::uint32_t>(ImGui::GetWindowDockID());
        pendingSplit_.direction = 0;
        pendingSplit_.newType = (area.type == EditorType::Viewport3D) ? EditorType::GraphEditor : area.type;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("在右侧拆出一个独立页面（可再切换显示内容）");

    ImGui::SameLine();
    if (ImGui::Button("下拆##SplitD")) {
        pendingSplit_.pending = true;
        pendingSplit_.sourceAreaId = area.id;
        pendingSplit_.sourceDockId = static_cast<std::uint32_t>(ImGui::GetWindowDockID());
        pendingSplit_.direction = 1;
        pendingSplit_.newType = (area.type == EditorType::Viewport3D) ? EditorType::Timeline : area.type;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("在下方拆出一个独立页面（也可直接拖动本页标签停靠/合并）");

    ImGui::SameLine();
    if (ImGui::Button("×##CloseArea")) {
        area.open = false;
    }

    ImGui::PopStyleVar(2);
    ImGui::Separator();
    ImGui::PopID();
}

void WorkbenchApp::drawAreaWindow(WorkspaceArea& area) {
    const std::string title = areaWindowTitle(area);
    const bool isViewport = (area.type == EditorType::Viewport3D);
    if (isViewport) ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(4.0f, 4.0f));
    const bool visible = ImGui::Begin(title.c_str(), &area.open);
    if (isViewport) ImGui::PopStyleVar();

    area.dockId = static_cast<std::uint32_t>(ImGui::GetWindowDockID());

    if (visible) {
        drawAreaHeaderBar(area);
        switch (area.type) {
            case EditorType::Viewport3D:         drawViewportAreaContent(area); break;
            case EditorType::Outliner:           drawOutlinerAreaContent(area); break;
            case EditorType::Inspector:          drawInspectorAreaContent(area); break;
            case EditorType::Timeline:           drawTimelineAreaContent(area); break;
            case EditorType::GraphEditor:        drawGraphEditorAreaContent(area); break;
            case EditorType::CharacterAction:    drawCharacterActionAreaContent(area); break;
            case EditorType::AssetImporterBuild: drawAssetImporterBuildAreaContent(area); break;
        }
    }
    ImGui::End();
}

void WorkbenchApp::drawViewportAreaContent(WorkspaceArea& area) {
    if (area.id != primaryViewportAreaId_) {
        ImGui::Spacing();
        ImGui::TextWrapped("当前主 3D 实时渲染输出正在另一个视口页面中显示。");
        ImGui::TextDisabled("您可以点击下方按钮将实时渲染切换到此页面，或在左上角下拉框中选择【曲线编辑器】【时间轴】等其他功能。");
        if (ImGui::Button("在此页面激活主 3D 视口渲染")) {
            primaryViewportAreaId_ = area.id;
        }
        return;
    }

    // Blender-style Viewport Shading, Gizmo & Post-Processing Header Bar
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.0f, 2.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f, 2.0f));

    int shadingPreset = 0;
    if (wireframe_) shadingPreset = 3;
    else if (debugViewMode_ != 0) shadingPreset = 5;
    else if (character_.shadingMode == 3) shadingPreset = 1;
    else if (character_.shadingMode == 1) shadingPreset = 2;
    else if (character_.shadingMode == 2) shadingPreset = 4;

    const char* shadingItems[] = {
        "着色: 完整光照+材质",
        "着色: 纯贴图无光",
        "着色: 白模黏土",
        "着色: 网格线框 (Wire)",
        "着色: 仅深度遮挡",
        "着色: 渲染通道调试"
    };
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::Combo("##ViewportShadingCombo", &shadingPreset, shadingItems, 6)) {
        wireframe_ = (shadingPreset == 3);
        if (shadingPreset != 5) debugViewMode_ = 0;
        if (shadingPreset == 0) character_.shadingMode = 0;
        else if (shadingPreset == 1) character_.shadingMode = 3;
        else if (shadingPreset == 2) character_.shadingMode = 1;
        else if (shadingPreset == 4) character_.shadingMode = 2;
        else if (shadingPreset == 5 && debugViewMode_ == 0) debugViewMode_ = 4; // Normal channel default
    }
    if (shadingPreset == 5 || debugViewMode_ != 0) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120.0f);
        const char* dbgNames[] = {"完整合成", "HDR 原图", "透明 Alpha", "运动矢量 MV", "G-Buf 法线", "G-Buf 反照率", "深度 Depth", "泛光 Bloom"};
        ImGui::Combo("##ViewportDbgChan", &debugViewMode_, dbgNames, 8);
    }

    ImGui::SameLine();
    ImGui::Checkbox("网格", &showGrid_);
    ImGui::SameLine();
    ImGui::Checkbox("坐标轴", &showAxes_);
    ImGui::SameLine();
    ImGui::Checkbox("骨骼", &character_.showSkeleton);
    ImGui::SameLine();
    ImGui::Checkbox("发射框", &showShapeGizmo_);
    ImGui::SameLine();
    ImGui::Checkbox("泛光", &bloomEnabled_);
    ImGui::SameLine();
    if (ImGui::Button("后处理/亮度##BloomPopupBtn")) {
        ImGui::OpenPopup("##ViewportBloomPopup");
    }
    if (ImGui::BeginPopup("##ViewportBloomPopup")) {
        ImGui::Checkbox("角色描边轮廓线 Outline", &outlineEnabled_);
        const char* aaItems[] = {"关闭 AA", "终末地 TAA + CAS", "空间 FXAA"};
        ImGui::SetNextItemWidth(180.0f);
        if (ImGui::Combo("抗锯齿##PopupAA", &aaMode_, aaItems, 3)) {
            if (viewportTarget_) viewportTarget_->resetTaaHistory();
        }
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("CAS 锐化强度", &casStrength_, 0.0f, 1.5f, "%.2f");
        ImGui::Separator();
        ImGui::Checkbox("启用泛光 Bloom", &bloomEnabled_);
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("曝光 Exposure", &exposure_, 0.1f, 3.0f, "%.2f");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("泛光强度 Intensity", &bloomIntensity_, 0.0f, 1.5f, "%.2f");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("泛光阈值 Threshold", &bloomThreshold_, 0.3f, 8.0f, "%.2f");
        if (ImGui::Button("恢复推荐后处理默认值")) {
            exposure_ = 1.0f;
            bloomIntensity_ = 0.22f;
            bloomThreshold_ = 2.2f;
            bloomEnabled_ = true;
            outlineEnabled_ = true;
            aaMode_ = 1;
            casStrength_ = 1.0f;
            if (viewportTarget_) viewportTarget_->resetTaaHistory();
        }
        ImGui::EndPopup();
    }

    ImGui::SameLine();
    if (ImGui::Button("世界环境光照##WorldEnvBtn")) {
        ImGui::OpenPopup("##ViewportWorldEnvPopup");
    }
    if (ImGui::BeginPopup("##ViewportWorldEnvPopup")) {
        const char* envPresets[] = {"深色工作室 Dark", "中性灰 Neutral", "晴空日照 Outdoor", "深邃夜战 Night", "纯黑对比 Black"};
        ImGui::SetNextItemWidth(190.0f);
        if (ImGui::Combo("环境预设##EnvPresetCombo", &worldEnv_.skyPreset, envPresets, 5)) {
            bgPreset_ = worldEnv_.skyPreset;
            worldEnv_.applyPreset(worldEnv_.skyPreset);
        }
        ImGui::Checkbox("显示程序化全景天空盒 & IBL", &worldEnv_.renderSkybox);
        ImGui::SeparatorText("主方向光与阴影 (Directional Sun)");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("方位角 Azimuth", &worldEnv_.sunAzimuthDeg, -180.0f, 180.0f, "%.1f°");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("高度角 Elevation", &worldEnv_.sunElevationDeg, 5.0f, 89.0f, "%.1f°");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("阳光强度 Sun", &worldEnv_.sunIntensity, 0.0f, 3.0f, "%.2f");
        ImGui::ColorEdit3("阳光颜色 SunColor", glm::value_ptr(worldEnv_.sunColor));
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("阴影强度 Shadow", &worldEnv_.shadowStrength, 0.0f, 1.0f, "%.2f");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("阴影偏移 Bias", &worldEnv_.shadowBias, 0.0005f, 0.01f, "%.4f");

        ImGui::SeparatorText("天空盒 / 环境 IBL 反射");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("环境光强度 Ambient", &worldEnv_.ambientIntensity, 0.0f, 2.5f, "%.2f");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("IBL 亮度 IBLBri", &worldEnv_.iblIntensity, 0.0f, 2.5f, "%.2f");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("IBL 反射贡献", &worldEnv_.iblReflectionStrength, 0.0f, 2.0f, "%.2f");
        ImGui::ColorEdit3("天顶色 Zenith", glm::value_ptr(worldEnv_.skyZenithColor));
        ImGui::ColorEdit3("地平线色 Horizon", glm::value_ptr(worldEnv_.skyHorizonColor));
        ImGui::ColorEdit3("环境补光 Ambient", glm::value_ptr(worldEnv_.ambientColor));

        ImGui::SeparatorText("大气雾效 (Distance Fog)");
        ImGui::Checkbox("启用距离雾效", &worldEnv_.fogEnabled);
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("雾浓度 Density", &worldEnv_.fogDensity, 0.0f, 0.1f, "%.4f");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("雾起始距离", &worldEnv_.fogStartDist, 0.0f, 40.0f, "%.1f");
        ImGui::ColorEdit3("雾颜色 FogColor", glm::value_ptr(worldEnv_.fogColor));

        ImGui::SeparatorText("终末地 Log2 3D LUT 调色");
        ImGui::Checkbox("启用 Log2 3D LUT (1024x32)", &worldEnv_.lutEnabled);
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("对比度 Contrast", &worldEnv_.lutContrast, 0.7f, 1.5f, "%.2f");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("饱和度 Saturation", &worldEnv_.lutSaturation, 0.0f, 1.8f, "%.2f");
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderFloat("色温 Temperature", &worldEnv_.lutTemperature, -1.0f, 1.0f, "%.2f");
        if (renderer_) {
            const auto& st = renderer_->stats();
            if (st.ppChromaticAberration > 0 || st.ppRadialBlur > 0 || st.ppBwFlash > 0 || st.ppSceneDark > 0) {
                ImGui::TextColored(ImVec4(0.45f, 0.90f, 1.0f, 1.0f),
                    "激活 VFXPP: %s%s%s%s",
                    st.ppChromaticAberration > 0 ? "色差 " : "",
                    st.ppRadialBlur > 0 ? "径向模糊 " : "",
                    st.ppBwFlash > 0 ? "黑白闪 " : "",
                    st.ppSceneDark > 0 ? "压暗" : "");
            }
        }
        ImGui::EndPopup();
    }

    ImGui::SameLine();
    const char* navLbl = (viewportNavMode_ == 0) ? "操控: Blender(中键旋转)" : "操控: Unity(右键旋转)";
    if (ImGui::Button(navLbl)) {
        viewportNavMode_ = (viewportNavMode_ == 0) ? 1 : 0;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("点击一键切换视口鼠标旋转方式（Blender中键旋转 vs Unity右键/Alt+左键旋转）");
    }
    ImGui::PopStyleVar(2);

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const std::uint32_t targetW = static_cast<std::uint32_t>(std::max(64.0f, avail.x));
    const std::uint32_t targetH = static_cast<std::uint32_t>(std::max(64.0f, avail.y));
    const VkExtent2D cur = viewportTarget_->extent();
    if (cur.width != targetW || cur.height != targetH) {
        pendingViewportW_ = targetW;
        pendingViewportH_ = targetH;
    }

    const ImVec2 imagePos = ImGui::GetCursorScreenPos();
    if (viewportTarget_->imguiTextureId() != VK_NULL_HANDLE) {
        ImGui::Image(
            reinterpret_cast<ImTextureID>(viewportTarget_->imguiTextureId()),
            ImVec2(static_cast<float>(targetW), static_cast<float>(targetH))
        );
    }

    // Active mouse capture over 3D viewport image so MMB/RMB orbit never drops or drags window chrome
    ImGui::SetCursorScreenPos(imagePos);
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton(
        "##ViewportInputCapture",
        ImVec2(static_cast<float>(targetW), static_cast<float>(targetH)),
        ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight
    );
    const bool hovered = ImGui::IsItemHovered();
    const bool activeCapture = ImGui::IsItemActive();
    const ImGuiIO& io = ImGui::GetIO();

    // Interactive Blender-style Top-Right 3D Navigation Axis Gizmo
    bool gizmoAxisClicked = false;
    {
        const ImVec2 gizCenter(imagePos.x + static_cast<float>(targetW) - 56.0f, imagePos.y + 56.0f);
        constexpr float kArm = 32.0f;
        const glm::mat3 rotView = glm::mat3(camera_.viewRotationMatrix());
        struct AxisDot {
            glm::vec3 dir;
            const char* label;
            ImU32 col;
            bool positive;
            int actionId; // 0=+X, 1=-X, 2=+Y, 3=-Y, 4=+Z, 5=-Z
            ImVec2 screenPos;
            float depthZ;
        };
        std::array<AxisDot, 6> dots{{
            {{ 1, 0, 0}, "X",  IM_COL32(235,  72,  72, 255), true,  0, {}, 0.0f},
            {{-1, 0, 0}, "-X", IM_COL32(130,  46,  46, 200), false, 1, {}, 0.0f},
            {{ 0, 1, 0}, "Y",  IM_COL32( 76, 224,  96, 255), true,  2, {}, 0.0f},
            {{ 0,-1, 0}, "-Y", IM_COL32( 46, 125,  58, 200), false, 3, {}, 0.0f},
            {{ 0, 0, 1}, "Z",  IM_COL32( 78, 150, 255, 255), true,  4, {}, 0.0f},
            {{ 0, 0,-1}, "-Z", IM_COL32( 46,  86, 150, 200), false, 5, {}, 0.0f}
        }};
        for (auto& d : dots) {
            const glm::vec3 v = rotView * d.dir;
            d.screenPos = ImVec2(gizCenter.x + v.x * kArm, gizCenter.y - v.y * kArm);
            d.depthZ = v.z;
        }
        std::sort(dots.begin(), dots.end(), [](const AxisDot& a, const AxisDot& b) {
            return a.depthZ > b.depthZ;
        });

        ImDrawList* vdl = ImGui::GetWindowDrawList();
        const float bgDistSq = (io.MousePos.x - gizCenter.x) * (io.MousePos.x - gizCenter.x) +
                               (io.MousePos.y - gizCenter.y) * (io.MousePos.y - gizCenter.y);
        vdl->AddCircleFilled(gizCenter, 44.0f, (bgDistSq <= 44.0f * 44.0f) ? IM_COL32(38, 42, 54, 155) : IM_COL32(22, 25, 32, 95));

        int hoveredAxis = -1;
        for (int i = 5; i >= 0; --i) {
            const float dx = io.MousePos.x - dots[i].screenPos.x;
            const float dy = io.MousePos.y - dots[i].screenPos.y;
            if (dx * dx + dy * dy <= 11.0f * 11.0f) {
                hoveredAxis = dots[i].actionId;
                break;
            }
        }
        for (const auto& d : dots) {
            if (d.positive) {
                vdl->AddLine(gizCenter, d.screenPos, d.col, 2.2f);
            }
            const float rad = d.positive ? 9.5f : 7.0f;
            const bool isHov = (hoveredAxis == d.actionId);
            vdl->AddCircleFilled(d.screenPos, isHov ? (rad + 2.0f) : rad, d.col);
            if (isHov) vdl->AddCircle(d.screenPos, rad + 2.5f, IM_COL32(255, 255, 255, 230), 16, 1.5f);
            if (d.positive || isHov) {
                vdl->AddText(ImVec2(d.screenPos.x - (d.positive ? 3.5f : 6.5f), d.screenPos.y - 6.5f),
                             IM_COL32(255, 255, 255, 255), d.label);
            }
        }
        if (hoveredAxis >= 0 && ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
            io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < 16.0f) {
            gizmoAxisClicked = true;
            if (hoveredAxis == 0) camera_.snapRight(false);
            else if (hoveredAxis == 1) camera_.snapRight(true);
            else if (hoveredAxis == 2) camera_.snapTop(false);
            else if (hoveredAxis == 3) camera_.snapTop(true);
            else if (hoveredAxis == 4) camera_.snapFront(false);
            else if (hoveredAxis == 5) camera_.snapFront(true);
        }
    }

    if (hasPackage_ && selectedNodeIndex_ >= 0 &&
        static_cast<std::size_t>(selectedNodeIndex_) < package_.nodes.size() &&
        !package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)].deletedInEdit &&
        (!character_.valid() || selectedNodeIndex_ != package_.rootNodeIndex)) {
        SceneNode& node = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)];
        ImGuizmo::SetOrthographic(false);
        ImGuizmo::AllowAxisFlip(false);
        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(imagePos.x, imagePos.y, static_cast<float>(targetW), static_cast<float>(targetH));

        const auto& pkgPose = renderer_->lastPackagePose();
        const float aspect = static_cast<float>(targetW) / static_cast<float>(std::max<std::uint32_t>(1, targetH));
        glm::mat4 gView = buildGizmoViewLH(camera_);
        glm::mat4 gProj = buildGizmoProjLH(camera_, aspect);
        glm::mat4 world = (static_cast<std::size_t>(selectedNodeIndex_) < pkgPose.worldMatrices.size())
            ? pkgPose.worldMatrices[static_cast<std::size_t>(selectedNodeIndex_)]
            : node.worldMatrix;

        const ImGuizmo::OPERATION op = (gizmoOp_ == 0) ? ImGuizmo::TRANSLATE :
                                       (gizmoOp_ == 1) ? ImGuizmo::ROTATE : ImGuizmo::SCALE;
        const bool gizmoAnimLocked = package_.applyEffectAnim &&
            (static_cast<std::size_t>(selectedNodeIndex_) < pkgPose.nodeAnimated.size()) &&
            pkgPose.nodeAnimated[static_cast<std::size_t>(selectedNodeIndex_)];
        if (gizmoAnimLocked) {
            ImGui::GetWindowDrawList()->AddText(
                ImVec2(imagePos.x + 12.0f, imagePos.y + 98.0f),
                IM_COL32(255, 195, 80, 245),
                "[动画锁定] 当前节点正被 .anim.json 驱动；请在大纲或检查器取消“应用原生预制体动画”后自由移动");
        }
        if (ImGuizmo::Manipulate(glm::value_ptr(gView), glm::value_ptr(gProj), op, ImGuizmo::LOCAL, glm::value_ptr(world))) {
            if (gizmoAnimLocked) {
                statusMessage_ = "提示：该节点正由 .anim.json 动画驱动（在检查器取消勾选“应用原生预制体动画”即可自由移动）";
            } else {
                glm::mat4 parentWorld = character_.valid() ? renderer_->lastCharacterPose().mountWorldMatrix : glm::mat4(1.0f);
                if (node.parentIndex >= 0) {
                    if (static_cast<std::size_t>(node.parentIndex) < pkgPose.worldMatrices.size()) {
                        parentWorld = pkgPose.worldMatrices[static_cast<std::size_t>(node.parentIndex)];
                    } else if (static_cast<std::size_t>(node.parentIndex) < package_.nodes.size()) {
                        parentWorld = package_.nodes[static_cast<std::size_t>(node.parentIndex)].worldMatrix;
                    }
                }
                const float detP = glm::determinant(parentWorld);
                const glm::mat4 invP = (std::abs(detP) > 1e-6f) ? glm::inverse(parentWorld) : glm::mat4(1.0f);
                const glm::mat4 localM = invP * world;
                float t[3]{}, rDeg[3]{}, s[3]{1, 1, 1};
                ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(localM), t, rDeg, s);
                const glm::vec3 tVec(t[0], t[1], t[2]);
                const glm::vec3 rVec(rDeg[0], rDeg[1], rDeg[2]);
                const glm::vec3 sVec(std::max(1e-3f, s[0]), std::max(1e-3f, s[1]), std::max(1e-3f, s[2]));
                auto finiteV3 = [](const glm::vec3& v) {
                    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
                };
                if (finiteV3(tVec) && finiteV3(rVec) && finiteV3(sVec)) {
                    node.localPosition = tVec;
                    node.localRotation = glm::normalize(glm::quat(glm::radians(rVec)));
                    node.localScale = sVec;
                    package_.recomputeWorldMatrices();
                    pendingUndoLabel_ = "视口变换：" + node.name;
                }
            }
        }
    }

    if ((hovered || activeCapture) && !ImGuizmo::IsUsing() && !gizmoAxisClicked) {
        if (viewportNavMode_ == 0) {
            // Blender style: Middle drag = Orbit, Shift+Middle drag = Pan, Ctrl+Middle / Wheel = Zoom
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f)) {
                if (io.KeyShift) {
                    camera_.pan(io.MouseDelta.x, io.MouseDelta.y);
                } else if (io.KeyCtrl) {
                    camera_.zoom(-io.MouseDelta.y * 0.03f);
                } else {
                    camera_.orbit(io.MouseDelta.x * 0.008f, io.MouseDelta.y * 0.008f);
                }
            }
        } else {
            // Unity style: Alt+Left or Right drag = Orbit, Middle drag = Pan
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f) ||
                (io.KeyAlt && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f))) {
                camera_.orbit(io.MouseDelta.x * 0.008f, io.MouseDelta.y * 0.008f);
            }
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f)) {
                camera_.pan(io.MouseDelta.x, io.MouseDelta.y);
            }
        }
        if (hovered && std::abs(io.MouseWheel) > 0.0f) {
            camera_.zoom(io.MouseWheel);
        }
        if (hovered) {
            if (ImGui::IsMouseReleased(ImGuiMouseButton_Right) &&
                io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < 16.0f) {
                ImGui::OpenPopup("##ViewportCtxMenu");
            }
        }
    }

    if (ImGui::BeginPopup("##ViewportCtxMenu")) {
        const bool canNode = hasPackage_ && selectedNodeIndex_ >= 0 &&
            selectedNodeIndex_ != package_.rootNodeIndex &&
            static_cast<std::size_t>(selectedNodeIndex_) < package_.nodes.size();
        if (canNode) {
            ImGui::TextDisabled("当前节点：%s", package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)].name.c_str());
            ImGui::Separator();
            if (ImGui::MenuItem("复制发射器", "Shift+D")) duplicateSelectedNode();
            if (ImGui::MenuItem("删除发射器", "X")) deleteSelectedNode();
            if (ImGui::MenuItem("隐藏 / 显示", "H")) toggleSelectedVisibility();
            if (ImGui::MenuItem("仅独显此节点 (Solo)", "Shift+H")) toggleSelectedSolo();
        }
        if (ImGui::MenuItem("显示全部隐藏节点", "Alt+H", false, hasPackage_)) unhideAllNodes();
        ImGui::Separator();
        if (ImGui::MenuItem("移动 (G)", nullptr, gizmoOp_ == 0)) gizmoOp_ = 0;
        if (ImGui::MenuItem("旋转 (R)", nullptr, gizmoOp_ == 1)) gizmoOp_ = 1;
        if (ImGui::MenuItem("缩放 (S)", nullptr, gizmoOp_ == 2)) gizmoOp_ = 2;
        ImGui::Separator();
        if (ImGui::MenuItem("聚焦选中/全场景", "小键盘 . / F / Home")) focusCameraOnSelectionOrScene();
        if (ImGui::MenuItem("正视图（对准人物正面）", "小键盘 1")) camera_.snapFront(false);
        if (ImGui::MenuItem("右视图", "小键盘 3")) camera_.snapRight(false);
        if (ImGui::MenuItem("顶视图", "小键盘 7")) camera_.snapTop(false);
        ImGui::EndPopup();
    }

    // Split Curtain Compare overlay
    if (hasPackage_ && hasBaseline_ && compareMode_ == 2) {
        const float divX = imagePos.x + compareSplitFrac_ * static_cast<float>(targetW);
        ImDrawList* vdl = ImGui::GetWindowDrawList();
        vdl->AddLine(ImVec2(divX, imagePos.y), ImVec2(divX, imagePos.y + static_cast<float>(targetH)),
                     IM_COL32(90, 225, 255, 235), 2.0f);
        vdl->AddText(ImVec2(std::max(imagePos.x + 8.0f, divX - 84.0f), imagePos.y + static_cast<float>(targetH) - 24.0f),
                     IM_COL32(255, 210, 120, 235), "原版 Baseline");
        vdl->AddText(ImVec2(std::min(imagePos.x + static_cast<float>(targetW) - 80.0f, divX + 8.0f), imagePos.y + static_cast<float>(targetH) - 24.0f),
                     IM_COL32(120, 240, 165, 235), "修改后 Edited");

        ImGui::SetCursorScreenPos(ImVec2(divX - 6.0f, imagePos.y));
        ImGui::InvisibleButton("##SplitCurtainDrag", ImVec2(12.0f, static_cast<float>(targetH)));
        if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
        if (ImGui::IsItemActive() && targetW > 4) {
            compareSplitFrac_ = std::clamp((io.MousePos.x - imagePos.x) / static_cast<float>(targetW), 0.05f, 0.95f);
        }
    }

    const auto& st = renderer_->stats();
    std::string hudAnim = "无角色动作";
    if (character_.valid() && character_.activeAnimIndex >= 0 &&
        static_cast<std::size_t>(character_.activeAnimIndex) < character_.animations.size()) {
        hudAnim = character_.animations[static_cast<std::size_t>(character_.activeAnimIndex)].name +
                  (character_.playingAnim ? " [播放中]" : " [暂停]");
    }
    ImGui::SetCursorScreenPos(ImVec2(imagePos.x + 10.0f, imagePos.y + 8.0f));
    ImGui::BeginChild("##ViewportHud", ImVec2(560.0f, 92.0f), false,
        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
    ImGui::TextColored(ImVec4(0.45f, 0.90f, 1.0f, 1.0f), "当前动作: %s | 坐标轴: +X红 +Y绿(上) +Z蓝", hudAnim.c_str());
    ImGui::Text("帧率: %.1f FPS | 绘制批: %u | 存活粒子: %u | 可见节点: %u | 时间: %.2fs (%d帧)",
        io.Framerate, st.drawCalls, st.aliveParticles, st.visibleNodes,
        timelineSec_, static_cast<int>(std::lround(timelineSec_ * 30.0f)));
    ImGui::TextDisabled(viewportNavMode_ == 0
        ? "Blender操控: 中键旋转 | Shift+中键平移 | 滚轮或Ctrl+中键缩放 | 小键盘1/3/7视图 .聚焦"
        : "Unity操控: Alt+左/右键旋转 | 中键平移 | 滚轮缩放 | G/R/S | Shift+D复制 | X删除");
    if (!st.lastError.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%s", st.lastError.c_str());
    }
    ImGui::EndChild();
}

void WorkbenchApp::shutdown() {
    if (device_) {
        device_->waitIdle();
    }
    if (renderer_) {
        renderer_->shutdown();
        renderer_.reset();
    }
    if (viewportTarget_) {
        viewportTarget_->destroy();
        viewportTarget_.reset();
    }
    shutdownImGui();
    destroySwapchain();

    if (device_) {
        VkDevice dev = device_->device();
        if (swapchainRenderPass_ != VK_NULL_HANDLE) {
            vkDestroyRenderPass(dev, swapchainRenderPass_, nullptr);
            swapchainRenderPass_ = VK_NULL_HANDLE;
        }
        for (auto& fsync : frames_) {
            if (fsync.inFlight != VK_NULL_HANDLE) vkDestroyFence(dev, fsync.inFlight, nullptr);
            if (fsync.imageAvailable != VK_NULL_HANDLE) vkDestroySemaphore(dev, fsync.imageAvailable, nullptr);
            if (fsync.renderFinished != VK_NULL_HANDLE) vkDestroySemaphore(dev, fsync.renderFinished, nullptr);
            if (fsync.cmdPool != VK_NULL_HANDLE) vkDestroyCommandPool(dev, fsync.cmdPool, nullptr);
            fsync = {};
        }
        device_.reset();
    }

    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    SDL_Quit();
}

} // namespace ev
