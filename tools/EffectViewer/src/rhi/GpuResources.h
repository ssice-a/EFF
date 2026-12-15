#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <vulkan/vulkan.h>

#include "core/AssetTypes.h"

namespace ev {

class VulkanDevice;

class GpuBuffer {
public:
    GpuBuffer() = default;
    ~GpuBuffer();

    GpuBuffer(const GpuBuffer&) = delete;
    GpuBuffer& operator=(const GpuBuffer&) = delete;
    GpuBuffer(GpuBuffer&& other) noexcept;
    GpuBuffer& operator=(GpuBuffer&& other) noexcept;

    void create(const VulkanDevice& device, VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags memProps);
    void createWithStaging(const VulkanDevice& device, const void* data, VkDeviceSize size, VkBufferUsageFlags usage);
    void uploadHost(const void* data, std::size_t size, VkDeviceSize offset = 0);
    void destroy();

    [[nodiscard]] VkBuffer handle() const { return buffer_; }
    [[nodiscard]] VkDeviceSize size() const { return size_; }
    [[nodiscard]] void* mappedPtr() const { return mapped_; }

private:
    const VulkanDevice* device_ = nullptr;
    VkBuffer buffer_ = VK_NULL_HANDLE;
    VkDeviceMemory memory_ = VK_NULL_HANDLE;
    VkDeviceSize size_ = 0;
    void* mapped_ = nullptr;
};

class GpuImage {
public:
    GpuImage() = default;
    ~GpuImage();

    GpuImage(const GpuImage&) = delete;
    GpuImage& operator=(const GpuImage&) = delete;
    GpuImage(GpuImage&& other) noexcept;
    GpuImage& operator=(GpuImage&& other) noexcept;

    void create2D(
        const VulkanDevice& device,
        VkFormat format,
        VkExtent2D extent,
        VkImageUsageFlags usage,
        VkImageAspectFlags aspect,
        std::uint32_t mipLevels = 1,
        std::uint32_t arrayLayers = 1,
        VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D,
        VkImageCreateFlags flags = 0
    );
    void create3D(
        const VulkanDevice& device,
        VkFormat format,
        VkExtent3D extent,
        VkImageUsageFlags usage,
        VkImageAspectFlags aspect,
        std::uint32_t mipLevels = 1
    );
    void destroy();

    [[nodiscard]] VkImage handle() const { return image_; }
    [[nodiscard]] VkImageView view() const { return view_; }
    [[nodiscard]] VkFormat format() const { return format_; }
    [[nodiscard]] VkExtent2D extent() const { return extent_; }
    [[nodiscard]] std::uint32_t mipLevels() const { return mipLevels_; }
    [[nodiscard]] std::uint32_t arrayLayers() const { return arrayLayers_; }

private:
    const VulkanDevice* device_ = nullptr;
    VkImage image_ = VK_NULL_HANDLE;
    VkDeviceMemory memory_ = VK_NULL_HANDLE;
    VkImageView view_ = VK_NULL_HANDLE;
    VkFormat format_ = VK_FORMAT_UNDEFINED;
    VkExtent2D extent_{};
    std::uint32_t mipLevels_ = 1;
    std::uint32_t arrayLayers_ = 1;
};

struct UploadedTexture {
    GpuImage image;
    VkSampler sampler = VK_NULL_HANDLE;
    const VulkanDevice* device = nullptr;
    int dimension = 2;

    UploadedTexture() = default;
    ~UploadedTexture();
    UploadedTexture(const UploadedTexture&) = delete;
    UploadedTexture& operator=(const UploadedTexture&) = delete;
    UploadedTexture(UploadedTexture&&) noexcept;
    UploadedTexture& operator=(UploadedTexture&&) noexcept;

    [[nodiscard]] bool upload(const VulkanDevice& dev, const TextureAsset& asset);
    [[nodiscard]] bool uploadSolidRgba8(const VulkanDevice& dev, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a,
        int dimension = 2, VkFilter filter = VK_FILTER_LINEAR, VkSamplerAddressMode wrap = VK_SAMPLER_ADDRESS_MODE_REPEAT);
    [[nodiscard]] bool uploadRgba16F2D(const VulkanDevice& dev, std::uint32_t width, std::uint32_t height,
        const std::uint16_t* rgba16fPixels, std::size_t halfCount);
    [[nodiscard]] bool uploadCubemapRgba16F(const VulkanDevice& dev, std::uint32_t baseSize, std::uint32_t mipLevels,
        const std::vector<std::uint16_t>& packedFaceMipsRgba16F);
};

class LinearDynamicArena {
public:
    void create(const VulkanDevice& device, std::size_t frameSlots, VkDeviceSize bytesPerFrame, VkBufferUsageFlags usage);
    void destroy();
    void reset(std::uint32_t slot);

    struct Slice {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        VkDeviceSize range = 0;
    };
    Slice allocate(std::uint32_t slot, const void* data, std::size_t size);

private:
    VkDeviceSize alignment_ = 256;
    std::vector<GpuBuffer> buffers_;
    std::vector<VkDeviceSize> cursors_;
};

void cmdTransitionImage(
    VkCommandBuffer cmd,
    VkImage image,
    VkImageAspectFlags aspect,
    VkImageLayout oldLayout,
    VkImageLayout newLayout,
    VkPipelineStageFlags srcStage,
    VkPipelineStageFlags dstStage,
    VkAccessFlags srcAccess,
    VkAccessFlags dstAccess,
    std::uint32_t mipLevels = 1,
    std::uint32_t arrayLayers = 1
);

[[nodiscard]] VkFormat unityTextureFormatToVulkan(std::int32_t textureFormat, std::int32_t colorSpace);
[[nodiscard]] VkSampler createUnitySampler(const VulkanDevice& device, std::int32_t filterMode, std::int32_t aniso,
    float mipBias, std::int32_t wrapU, std::int32_t wrapV, std::int32_t wrapW);

} // namespace ev
