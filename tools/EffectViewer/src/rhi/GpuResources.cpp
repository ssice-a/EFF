#include "rhi/GpuResources.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <utility>

#include "rhi/VulkanDevice.h"

namespace ev {
namespace {

struct FormatMetrics {
    std::uint32_t blockW = 1;
    std::uint32_t blockH = 1;
    std::uint32_t bytesPerBlock = 4;
};

FormatMetrics getFormatMetrics(VkFormat fmt) {
    switch (fmt) {
        case VK_FORMAT_BC1_RGBA_UNORM_BLOCK:
        case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:
        case VK_FORMAT_BC4_UNORM_BLOCK:
            return {4, 4, 8};
        case VK_FORMAT_BC2_UNORM_BLOCK:
        case VK_FORMAT_BC2_SRGB_BLOCK:
        case VK_FORMAT_BC3_UNORM_BLOCK:
        case VK_FORMAT_BC3_SRGB_BLOCK:
        case VK_FORMAT_BC5_UNORM_BLOCK:
        case VK_FORMAT_BC6H_UFLOAT_BLOCK:
        case VK_FORMAT_BC7_UNORM_BLOCK:
        case VK_FORMAT_BC7_SRGB_BLOCK:
            return {4, 4, 16};
        case VK_FORMAT_R8_UNORM:
            return {1, 1, 1};
        case VK_FORMAT_R8G8_UNORM:
        case VK_FORMAT_R16_UNORM:
        case VK_FORMAT_R16_SFLOAT:
        case VK_FORMAT_R5G6B5_UNORM_PACK16:
        case VK_FORMAT_R4G4B4A4_UNORM_PACK16:
            return {1, 1, 2};
        case VK_FORMAT_R16G16_SFLOAT:
        case VK_FORMAT_R16G16_UNORM:
        case VK_FORMAT_R32_SFLOAT:
        case VK_FORMAT_R8G8B8A8_UNORM:
        case VK_FORMAT_R8G8B8A8_SRGB:
        case VK_FORMAT_B8G8R8A8_UNORM:
        case VK_FORMAT_B8G8R8A8_SRGB:
            return {1, 1, 4};
        case VK_FORMAT_R16G16B16A16_SFLOAT:
        case VK_FORMAT_R16G16B16A16_UNORM:
        case VK_FORMAT_R32G32_SFLOAT:
            return {1, 1, 8};
        case VK_FORMAT_R32G32B32A32_SFLOAT:
            return {1, 1, 16};
        default:
            return {1, 1, 4};
    }
}

std::size_t mipSliceBytes(VkFormat fmt, std::uint32_t w, std::uint32_t h) {
    const auto m = getFormatMetrics(fmt);
    const std::uint32_t bw = std::max(1u, (w + m.blockW - 1) / m.blockW);
    const std::uint32_t bh = std::max(1u, (h + m.blockH - 1) / m.blockH);
    return static_cast<std::size_t>(bw) * static_cast<std::size_t>(bh) * m.bytesPerBlock;
}

VkSamplerAddressMode unityWrapToVk(std::int32_t w) {
    switch (w) {
        case 1: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case 2: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
        case 3: return VK_SAMPLER_ADDRESS_MODE_MIRROR_CLAMP_TO_EDGE;
        case 0:
        default: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
}

} // namespace

VkFormat unityTextureFormatToVulkan(std::int32_t fmt, std::int32_t colorSpace) {
    const bool srgb = (colorSpace == 1);
    switch (fmt) {
        case 1:  return VK_FORMAT_R8_UNORM;  // Alpha8 fallback
        case 63: return VK_FORMAT_R8_UNORM;  // R8
        case 62: return VK_FORMAT_R8G8_UNORM; // RG16
        case 9:  return VK_FORMAT_R16_UNORM; // R16
        case 72: return VK_FORMAT_R16G16_UNORM; // RG32
        case 74: return VK_FORMAT_R16G16B16A16_UNORM; // RGBA64
        case 4:  return srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM; // RGBA32
        case 14: return srgb ? VK_FORMAT_B8G8R8A8_SRGB : VK_FORMAT_B8G8R8A8_UNORM; // BGRA32
        case 7:  return VK_FORMAT_R5G6B5_UNORM_PACK16;
        case 13: return VK_FORMAT_R4G4B4A4_UNORM_PACK16;
        case 15: return VK_FORMAT_R16_SFLOAT;
        case 16: return VK_FORMAT_R16G16_SFLOAT;
        case 17: return VK_FORMAT_R16G16B16A16_SFLOAT;
        case 18: return VK_FORMAT_R32_SFLOAT;
        case 19: return VK_FORMAT_R32G32_SFLOAT;
        case 20: return VK_FORMAT_R32G32B32A32_SFLOAT;
        case 10: return srgb ? VK_FORMAT_BC1_RGBA_SRGB_BLOCK : VK_FORMAT_BC1_RGBA_UNORM_BLOCK; // DXT1
        case 12: return srgb ? VK_FORMAT_BC3_SRGB_BLOCK : VK_FORMAT_BC3_UNORM_BLOCK; // DXT5
        case 26: return VK_FORMAT_BC4_UNORM_BLOCK;
        case 27: return VK_FORMAT_BC5_UNORM_BLOCK;
        case 24: return VK_FORMAT_BC6H_UFLOAT_BLOCK;
        case 25: return srgb ? VK_FORMAT_BC7_SRGB_BLOCK : VK_FORMAT_BC7_UNORM_BLOCK;
        default: return VK_FORMAT_UNDEFINED;
    }
}

VkSampler createUnitySampler(
    const VulkanDevice& device,
    std::int32_t filterMode,
    std::int32_t aniso,
    float mipBias,
    std::int32_t wrapU,
    std::int32_t wrapV,
    std::int32_t wrapW) {
    VkSamplerCreateInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    const VkFilter f = (filterMode == 0) ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
    si.magFilter = f;
    si.minFilter = f;
    si.mipmapMode = (filterMode == 2) ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU = unityWrapToVk(wrapU);
    si.addressModeV = unityWrapToVk(wrapV);
    si.addressModeW = unityWrapToVk(wrapW);
    si.mipLodBias = mipBias;
    si.anisotropyEnable = (aniso > 1 && device.enabledFeatures().samplerAnisotropy) ? VK_TRUE : VK_FALSE;
    si.maxAnisotropy = si.anisotropyEnable ? std::min(static_cast<float>(aniso), device.properties().limits.maxSamplerAnisotropy) : 1.0f;
    si.maxLod = VK_LOD_CLAMP_NONE;

    VkSampler sampler = VK_NULL_HANDLE;
    if (vkCreateSampler(device.device(), &si, nullptr, &sampler) != VK_SUCCESS) {
        throw std::runtime_error("vkCreateSampler failed");
    }
    return sampler;
}

GpuBuffer::~GpuBuffer() { destroy(); }

GpuBuffer::GpuBuffer(GpuBuffer&& other) noexcept
    : device_(other.device_), buffer_(other.buffer_), memory_(other.memory_), size_(other.size_), mapped_(other.mapped_) {
    other.device_ = nullptr; other.buffer_ = VK_NULL_HANDLE; other.memory_ = VK_NULL_HANDLE; other.size_ = 0; other.mapped_ = nullptr;
}

GpuBuffer& GpuBuffer::operator=(GpuBuffer&& other) noexcept {
    if (this != &other) {
        destroy();
        device_ = other.device_; buffer_ = other.buffer_; memory_ = other.memory_; size_ = other.size_; mapped_ = other.mapped_;
        other.device_ = nullptr; other.buffer_ = VK_NULL_HANDLE; other.memory_ = VK_NULL_HANDLE; other.size_ = 0; other.mapped_ = nullptr;
    }
    return *this;
}

void GpuBuffer::create(const VulkanDevice& device, VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags memProps) {
    destroy();
    device_ = &device;
    size_ = std::max<VkDeviceSize>(1, size);

    VkBufferCreateInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bi.size = size_;
    bi.usage = usage;
    bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vkCreateBuffer(device.device(), &bi, nullptr, &buffer_) != VK_SUCCESS) {
        throw std::runtime_error("vkCreateBuffer failed");
    }

    VkMemoryRequirements req{};
    vkGetBufferMemoryRequirements(device.device(), buffer_, &req);
    VkMemoryAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = device.findMemoryType(req.memoryTypeBits, memProps);
    if (vkAllocateMemory(device.device(), &ai, nullptr, &memory_) != VK_SUCCESS) {
        throw std::runtime_error("vkAllocateMemory failed for buffer");
    }
    vkBindBufferMemory(device.device(), buffer_, memory_, 0);

    if (memProps & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) {
        vkMapMemory(device.device(), memory_, 0, size_, 0, &mapped_);
    }
}

void GpuBuffer::createWithStaging(const VulkanDevice& device, const void* data, VkDeviceSize size, VkBufferUsageFlags usage) {
    create(device, size, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (!data || size == 0) return;

    GpuBuffer staging;
    staging.create(device, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    staging.uploadHost(data, static_cast<std::size_t>(size));

    VkCommandBuffer cmd = device.beginImmediateCommands();
    VkBufferCopy copy{0, 0, size};
    vkCmdCopyBuffer(cmd, staging.handle(), buffer_, 1, &copy);
    device.endImmediateCommands(cmd);
}

void GpuBuffer::uploadHost(const void* data, std::size_t size, VkDeviceSize offset) {
    if (!mapped_ || !data || size == 0) return;
    std::memcpy(static_cast<std::uint8_t*>(mapped_) + offset, data, size);
}

void GpuBuffer::destroy() {
    if (!device_) return;
    if (mapped_) {
        vkUnmapMemory(device_->device(), memory_);
        mapped_ = nullptr;
    }
    if (buffer_ != VK_NULL_HANDLE) {
        vkDestroyBuffer(device_->device(), buffer_, nullptr);
        buffer_ = VK_NULL_HANDLE;
    }
    if (memory_ != VK_NULL_HANDLE) {
        vkFreeMemory(device_->device(), memory_, nullptr);
        memory_ = VK_NULL_HANDLE;
    }
    size_ = 0;
    device_ = nullptr;
}

GpuImage::~GpuImage() { destroy(); }

GpuImage::GpuImage(GpuImage&& other) noexcept
    : device_(other.device_), image_(other.image_), memory_(other.memory_), view_(other.view_),
      format_(other.format_), extent_(other.extent_), mipLevels_(other.mipLevels_), arrayLayers_(other.arrayLayers_) {
    other.device_ = nullptr; other.image_ = VK_NULL_HANDLE; other.memory_ = VK_NULL_HANDLE; other.view_ = VK_NULL_HANDLE;
}

GpuImage& GpuImage::operator=(GpuImage&& other) noexcept {
    if (this != &other) {
        destroy();
        device_ = other.device_; image_ = other.image_; memory_ = other.memory_; view_ = other.view_;
        format_ = other.format_; extent_ = other.extent_; mipLevels_ = other.mipLevels_; arrayLayers_ = other.arrayLayers_;
        other.device_ = nullptr; other.image_ = VK_NULL_HANDLE; other.memory_ = VK_NULL_HANDLE; other.view_ = VK_NULL_HANDLE;
    }
    return *this;
}

void GpuImage::create2D(
    const VulkanDevice& device,
    VkFormat format,
    VkExtent2D extent,
    VkImageUsageFlags usage,
    VkImageAspectFlags aspect,
    std::uint32_t mipLevels,
    std::uint32_t arrayLayers,
    VkImageViewType viewType,
    VkImageCreateFlags flags) {
    destroy();
    device_ = &device;
    format_ = format;
    extent_ = {std::max(1u, extent.width), std::max(1u, extent.height)};
    mipLevels_ = std::max(1u, mipLevels);
    arrayLayers_ = std::max(1u, arrayLayers);

    VkImageCreateInfo ii{};
    ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ii.flags = flags;
    ii.imageType = VK_IMAGE_TYPE_2D;
    ii.format = format_;
    ii.extent = {extent_.width, extent_.height, 1};
    ii.mipLevels = mipLevels_;
    ii.arrayLayers = arrayLayers_;
    ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.tiling = VK_IMAGE_TILING_OPTIMAL;
    ii.usage = usage;
    ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vkCreateImage(device.device(), &ii, nullptr, &image_) != VK_SUCCESS) {
        throw std::runtime_error("vkCreateImage failed");
    }

    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(device.device(), image_, &req);
    VkMemoryAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = device.findMemoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (vkAllocateMemory(device.device(), &ai, nullptr, &memory_) != VK_SUCCESS) {
        throw std::runtime_error("vkAllocateMemory failed for image");
    }
    vkBindImageMemory(device.device(), image_, memory_, 0);

    VkImageViewCreateInfo vi{};
    vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vi.image = image_;
    vi.viewType = viewType;
    vi.format = format_;
    vi.subresourceRange = {aspect, 0, mipLevels_, 0, arrayLayers_};
    if (vkCreateImageView(device.device(), &vi, nullptr, &view_) != VK_SUCCESS) {
        throw std::runtime_error("vkCreateImageView failed");
    }
}

void GpuImage::create3D(
    const VulkanDevice& device,
    VkFormat format,
    VkExtent3D extent,
    VkImageUsageFlags usage,
    VkImageAspectFlags aspect,
    std::uint32_t mipLevels) {
    destroy();
    device_ = &device;
    format_ = format;
    extent_ = {std::max(1u, extent.width), std::max(1u, extent.height)};
    mipLevels_ = std::max(1u, mipLevels);
    arrayLayers_ = 1;

    VkImageCreateInfo ii{};
    ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ii.imageType = VK_IMAGE_TYPE_3D;
    ii.format = format_;
    ii.extent = {std::max(1u, extent.width), std::max(1u, extent.height), std::max(1u, extent.depth)};
    ii.mipLevels = mipLevels_;
    ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.tiling = VK_IMAGE_TILING_OPTIMAL;
    ii.usage = usage;
    if (vkCreateImage(device.device(), &ii, nullptr, &image_) != VK_SUCCESS) {
        throw std::runtime_error("vkCreateImage 3D failed");
    }

    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(device.device(), image_, &req);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, req.size,
        device.findMemoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)};
    vkAllocateMemory(device.device(), &ai, nullptr, &memory_);
    vkBindImageMemory(device.device(), image_, memory_, 0);

    VkImageViewCreateInfo vi{};
    vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vi.image = image_;
    vi.viewType = VK_IMAGE_VIEW_TYPE_3D;
    vi.format = format_;
    vi.subresourceRange = {aspect, 0, mipLevels_, 0, 1};
    vkCreateImageView(device.device(), &vi, nullptr, &view_);
}

void GpuImage::destroy() {
    if (!device_) return;
    if (view_ != VK_NULL_HANDLE) { vkDestroyImageView(device_->device(), view_, nullptr); view_ = VK_NULL_HANDLE; }
    if (image_ != VK_NULL_HANDLE) { vkDestroyImage(device_->device(), image_, nullptr); image_ = VK_NULL_HANDLE; }
    if (memory_ != VK_NULL_HANDLE) { vkFreeMemory(device_->device(), memory_, nullptr); memory_ = VK_NULL_HANDLE; }
    device_ = nullptr;
}

UploadedTexture::~UploadedTexture() {
    if (device && sampler != VK_NULL_HANDLE) {
        vkDestroySampler(device->device(), sampler, nullptr);
        sampler = VK_NULL_HANDLE;
    }
}

UploadedTexture::UploadedTexture(UploadedTexture&& o) noexcept
    : image(std::move(o.image)), sampler(o.sampler), device(o.device), dimension(o.dimension) {
    o.sampler = VK_NULL_HANDLE;
    o.device = nullptr;
}

UploadedTexture& UploadedTexture::operator=(UploadedTexture&& o) noexcept {
    if (this != &o) {
        if (device && sampler != VK_NULL_HANDLE) vkDestroySampler(device->device(), sampler, nullptr);
        image = std::move(o.image);
        sampler = o.sampler;
        device = o.device;
        dimension = o.dimension;
        o.sampler = VK_NULL_HANDLE;
        o.device = nullptr;
    }
    return *this;
}

bool UploadedTexture::upload(const VulkanDevice& dev, const TextureAsset& asset) {
    device = &dev;
    dimension = asset.dimension;
    const VkFormat fmt = unityTextureFormatToVulkan(asset.textureFormat, asset.colorSpace);
    if (fmt == VK_FORMAT_UNDEFINED || asset.width <= 0 || asset.height <= 0 || asset.payload.empty()) {
        return uploadSolidRgba8(dev, 255, 255, 255, 255, asset.dimension);
    }

    if (asset.dimension == 3) {
        const std::uint32_t w = static_cast<std::uint32_t>(asset.width);
        const std::uint32_t h = static_cast<std::uint32_t>(asset.height);
        const std::uint32_t depth = static_cast<std::uint32_t>(std::max(1, asset.imageCount));
        std::uint32_t mw = w, mh = h, md = depth;
        std::size_t offset = 0;
        std::vector<VkBufferImageCopy> regions;
        std::uint32_t validMips = 0;
        for (std::uint32_t m = 0; m < static_cast<std::uint32_t>(std::max(1, asset.mipCount)); ++m) {
            const std::size_t sliceBytes = mipSliceBytes(fmt, mw, mh);
            const std::size_t totalBytes = sliceBytes * md;
            if (offset + totalBytes > asset.payload.size()) break;
            VkBufferImageCopy reg{};
            reg.bufferOffset = offset;
            reg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, m, 0, 1};
            reg.imageExtent = {mw, mh, md};
            regions.push_back(reg);
            offset += totalBytes;
            mw = std::max(1u, mw >> 1);
            mh = std::max(1u, mh >> 1);
            md = std::max(1u, md >> 1);
            ++validMips;
        }
        if (validMips == 0 || regions.empty()) {
            return uploadSolidRgba8(dev, 255, 255, 255, 255, asset.dimension);
        }
        image.create3D(dev, fmt, {w, h, depth},
            VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, validMips);

        GpuBuffer staging;
        staging.create(dev, asset.payload.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        staging.uploadHost(asset.payload.data(), asset.payload.size());

        VkCommandBuffer cmd = dev.beginImmediateCommands();
        cmdTransitionImage(cmd, image.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
            VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            0, VK_ACCESS_TRANSFER_WRITE_BIT, validMips, 1);
        vkCmdCopyBufferToImage(cmd, staging.handle(), image.handle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            static_cast<std::uint32_t>(regions.size()), regions.data());
        cmdTransitionImage(cmd, image.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, validMips, 1);
        dev.endImmediateCommands(cmd);

        sampler = createUnitySampler(dev, asset.filterMode, asset.aniso, asset.mipBias, asset.wrapU, asset.wrapV, asset.wrapW);
        return true;
    }

    const std::uint32_t layers = (asset.dimension == 4) ? 6u : static_cast<std::uint32_t>(std::max(1, asset.imageCount));
    const std::uint32_t reqMips = static_cast<std::uint32_t>(std::max(1, asset.mipCount));
    std::vector<VkBufferImageCopy> regions;

    // Validate how many full mip levels fit inside payload (Unity stores layer-major or mip-major per face).
    std::uint32_t validMips = 0;
    std::size_t offset = 0;
    for (std::uint32_t layer = 0; layer < layers; ++layer) {
        std::uint32_t mw = static_cast<std::uint32_t>(asset.width);
        std::uint32_t mh = static_cast<std::uint32_t>(asset.height);
        std::uint32_t layerMips = 0;
        for (std::uint32_t m = 0; m < reqMips; ++m) {
            const std::size_t bytes = mipSliceBytes(fmt, mw, mh);
            if (offset + bytes > asset.payload.size()) break;
            VkBufferImageCopy reg{};
            reg.bufferOffset = offset;
            reg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, m, layer, 1};
            reg.imageExtent = {mw, mh, 1};
            regions.push_back(reg);
            offset += bytes;
            mw = std::max(1u, mw >> 1);
            mh = std::max(1u, mh >> 1);
            layerMips++;
        }
        if (layer == 0) validMips = layerMips;
    }

    if (validMips == 0 || regions.empty()) {
        return uploadSolidRgba8(dev, 255, 255, 255, 255, asset.dimension);
    }
    regions.erase(std::remove_if(regions.begin(), regions.end(), [&](const VkBufferImageCopy& r) {
        return r.imageSubresource.mipLevel >= validMips;
    }), regions.end());

    const VkImageViewType vt = (asset.dimension == 4) ? VK_IMAGE_VIEW_TYPE_CUBE :
                               (layers > 1) ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
    const VkImageCreateFlags cf = (asset.dimension == 4) ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0u;
    image.create2D(dev, fmt, {static_cast<std::uint32_t>(asset.width), static_cast<std::uint32_t>(asset.height)},
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, validMips, layers, vt, cf);

    GpuBuffer staging;
    staging.create(dev, asset.payload.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    staging.uploadHost(asset.payload.data(), asset.payload.size());

    VkCommandBuffer cmd = dev.beginImmediateCommands();
    cmdTransitionImage(cmd, image.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, VK_ACCESS_TRANSFER_WRITE_BIT, validMips, layers);
    vkCmdCopyBufferToImage(cmd, staging.handle(), image.handle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        static_cast<std::uint32_t>(regions.size()), regions.data());
    cmdTransitionImage(cmd, image.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, validMips, layers);
    dev.endImmediateCommands(cmd);

    sampler = createUnitySampler(dev, asset.filterMode, asset.aniso, asset.mipBias, asset.wrapU, asset.wrapV, asset.wrapW);
    return true;
}

bool UploadedTexture::uploadSolidRgba8(const VulkanDevice& dev, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a,
    int dim, VkFilter filter, VkSamplerAddressMode wrap) {
    device = &dev;
    dimension = dim;
    const std::uint32_t layers = (dimension == 4) ? 6u : 1u;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(layers) * 4);
    for (std::uint32_t i = 0; i < layers; ++i) {
        pixels[i * 4 + 0] = r; pixels[i * 4 + 1] = g; pixels[i * 4 + 2] = b; pixels[i * 4 + 3] = a;
    }

    if (dimension == 3) {
        image.create3D(dev, VK_FORMAT_R8G8B8A8_UNORM, {1, 1, 1},
            VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    } else {
        const VkImageViewType vt = (dimension == 4) ? VK_IMAGE_VIEW_TYPE_CUBE :
                                   (dimension == 5) ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
        const VkImageCreateFlags cf = (dimension == 4) ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0u;
        image.create2D(dev, VK_FORMAT_R8G8B8A8_UNORM, {1, 1},
            VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, 1, layers, vt, cf);
    }

    GpuBuffer staging;
    staging.create(dev, pixels.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    staging.uploadHost(pixels.data(), pixels.size());

    VkCommandBuffer cmd = dev.beginImmediateCommands();
    cmdTransitionImage(cmd, image.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, VK_ACCESS_TRANSFER_WRITE_BIT, 1, layers);
    VkBufferImageCopy reg{0, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, layers}, {0, 0, 0}, {1, 1, 1}};
    vkCmdCopyBufferToImage(cmd, staging.handle(), image.handle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &reg);
    cmdTransitionImage(cmd, image.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, 1, layers);
    dev.endImmediateCommands(cmd);

    VkSamplerCreateInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    si.magFilter = filter;
    si.minFilter = filter;
    si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    si.addressModeU = wrap;
    si.addressModeV = wrap;
    si.addressModeW = wrap;
    si.maxLod = 1.0f;
    vkCreateSampler(dev.device(), &si, nullptr, &sampler);
    return true;
}

bool UploadedTexture::uploadRgba16F2D(const VulkanDevice& dev, std::uint32_t width, std::uint32_t height,
    const std::uint16_t* rgba16fPixels, std::size_t halfCount) {
    if (!rgba16fPixels || width == 0 || height == 0 || halfCount < static_cast<std::size_t>(width) * height * 4u) {
        return false;
    }
    if (device && sampler != VK_NULL_HANDLE) {
        vkDestroySampler(device->device(), sampler, nullptr);
        sampler = VK_NULL_HANDLE;
    }
    device = &dev;
    dimension = 2;
    image.create2D(dev, VK_FORMAT_R16G16B16A16_SFLOAT, {width, height},
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, 1, 1,
        VK_IMAGE_VIEW_TYPE_2D, 0);

    const VkDeviceSize byteSize = static_cast<VkDeviceSize>(width) * height * 8u;
    GpuBuffer staging;
    staging.create(dev, byteSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    staging.uploadHost(rgba16fPixels, static_cast<std::size_t>(byteSize));

    VkCommandBuffer cmd = dev.beginImmediateCommands();
    cmdTransitionImage(cmd, image.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, VK_ACCESS_TRANSFER_WRITE_BIT, 1, 1);
    VkBufferImageCopy reg{0, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {width, height, 1}};
    vkCmdCopyBufferToImage(cmd, staging.handle(), image.handle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &reg);
    cmdTransitionImage(cmd, image.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, 1, 1);
    dev.endImmediateCommands(cmd);

    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.magFilter = VK_FILTER_LINEAR;
    si.minFilter = VK_FILTER_LINEAR;
    si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.maxLod = 1.0f;
    vkCreateSampler(dev.device(), &si, nullptr, &sampler);
    return true;
}

bool UploadedTexture::uploadCubemapRgba16F(const VulkanDevice& dev, std::uint32_t baseSize, std::uint32_t mipLevels,
    const std::vector<std::uint16_t>& packedFaceMipsRgba16F) {
    if (baseSize == 0 || mipLevels == 0 || packedFaceMipsRgba16F.empty()) return false;
    if (device && sampler != VK_NULL_HANDLE) {
        vkDestroySampler(device->device(), sampler, nullptr);
        sampler = VK_NULL_HANDLE;
    }
    device = &dev;
    dimension = 4;
    image.create2D(dev, VK_FORMAT_R16G16B16A16_SFLOAT, {baseSize, baseSize},
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT,
        mipLevels, 6, VK_IMAGE_VIEW_TYPE_CUBE, VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT);

    std::vector<VkBufferImageCopy> regions;
    VkDeviceSize byteOffset = 0;
    for (std::uint32_t mip = 0; mip < mipLevels; ++mip) {
        const std::uint32_t mw = std::max(1u, baseSize >> mip);
        const std::uint32_t mh = std::max(1u, baseSize >> mip);
        const VkDeviceSize faceBytes = static_cast<VkDeviceSize>(mw) * mh * 8u;
        for (std::uint32_t face = 0; face < 6; ++face) {
            VkBufferImageCopy reg{};
            reg.bufferOffset = byteOffset;
            reg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, face, 1};
            reg.imageExtent = {mw, mh, 1};
            regions.push_back(reg);
            byteOffset += faceBytes;
        }
    }
    if (packedFaceMipsRgba16F.size() * 2u < static_cast<std::size_t>(byteOffset)) return false;

    GpuBuffer staging;
    staging.create(dev, byteOffset, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    staging.uploadHost(packedFaceMipsRgba16F.data(), static_cast<std::size_t>(byteOffset));

    VkCommandBuffer cmd = dev.beginImmediateCommands();
    cmdTransitionImage(cmd, image.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, VK_ACCESS_TRANSFER_WRITE_BIT, mipLevels, 6);
    vkCmdCopyBufferToImage(cmd, staging.handle(), image.handle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        static_cast<std::uint32_t>(regions.size()), regions.data());
    cmdTransitionImage(cmd, image.handle(), VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, mipLevels, 6);
    dev.endImmediateCommands(cmd);

    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.magFilter = VK_FILTER_LINEAR;
    si.minFilter = VK_FILTER_LINEAR;
    si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    si.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.maxLod = static_cast<float>(mipLevels - 1);
    vkCreateSampler(dev.device(), &si, nullptr, &sampler);
    return true;
}

void LinearDynamicArena::create(const VulkanDevice& device, std::size_t frameSlots, VkDeviceSize bytesPerFrame, VkBufferUsageFlags usage) {
    destroy();
    const VkDeviceSize minAlign = device.properties().limits.minUniformBufferOffsetAlignment;
    alignment_ = std::max<VkDeviceSize>(minAlign, 64);
    buffers_.resize(frameSlots);
    cursors_.assign(frameSlots, 0);
    for (auto& b : buffers_) {
        b.create(device, bytesPerFrame, usage,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    }
}

void LinearDynamicArena::destroy() {
    buffers_.clear();
    cursors_.clear();
}

void LinearDynamicArena::reset(std::uint32_t slot) {
    if (slot < cursors_.size()) cursors_[slot] = 0;
}

LinearDynamicArena::Slice LinearDynamicArena::allocate(std::uint32_t slot, const void* data, std::size_t size) {
    auto& buf = buffers_[slot];
    VkDeviceSize alignedOff = (cursors_[slot] + alignment_ - 1) & ~(alignment_ - 1);
    if (alignedOff + size > buf.size()) {
        throw std::runtime_error("Dynamic arena exhausted frame budget");
    }
    buf.uploadHost(data, size, alignedOff);
    cursors_[slot] = alignedOff + size;
    return {buf.handle(), alignedOff, size};
}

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
    std::uint32_t mipLevels,
    std::uint32_t arrayLayers) {
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {aspect, 0, mipLevels, 0, arrayLayers};
    barrier.srcAccessMask = srcAccess;
    barrier.dstAccessMask = dstAccess;
    vkCmdPipelineBarrier(cmd, srcStage, dstStage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
}

} // namespace ev
