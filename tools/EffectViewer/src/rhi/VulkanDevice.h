#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <vulkan/vulkan.h>

struct SDL_Window;

namespace ev {

class VulkanDevice {
public:
    explicit VulkanDevice(SDL_Window* window = nullptr, bool enableValidation = false);
    ~VulkanDevice();

    VulkanDevice(const VulkanDevice&) = delete;
    VulkanDevice& operator=(const VulkanDevice&) = delete;

    [[nodiscard]] VkInstance instance() const { return instance_; }
    [[nodiscard]] VkSurfaceKHR surface() const { return surface_; }
    [[nodiscard]] VkPhysicalDevice physicalDevice() const { return physicalDevice_; }
    [[nodiscard]] VkDevice device() const { return device_; }
    [[nodiscard]] VkQueue graphicsQueue() const { return graphicsQueue_; }
    [[nodiscard]] VkQueue presentQueue() const { return presentQueue_; }
    [[nodiscard]] std::uint32_t graphicsFamily() const { return graphicsFamily_.value(); }
    [[nodiscard]] std::uint32_t presentFamily() const { return presentFamily_.value(); }
    [[nodiscard]] VkCommandPool uploadPool() const { return uploadPool_; }
    [[nodiscard]] const VkPhysicalDeviceProperties& properties() const { return properties_; }
    [[nodiscard]] const VkPhysicalDeviceFeatures& enabledFeatures() const { return enabledFeatures_; }
    [[nodiscard]] bool hasValidation() const { return validationActive_; }
    [[nodiscard]] bool isHeadless() const { return surface_ == VK_NULL_HANDLE; }

    [[nodiscard]] std::uint32_t findMemoryType(std::uint32_t typeFilter, VkMemoryPropertyFlags props) const;
    [[nodiscard]] VkCommandBuffer beginImmediateCommands() const;
    void endImmediateCommands(VkCommandBuffer cmd) const;
    void waitIdle() const;

private:
    bool validationActive_ = false;
    VkInstance instance_ = VK_NULL_HANDLE;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    std::optional<std::uint32_t> graphicsFamily_;
    std::optional<std::uint32_t> presentFamily_;
    VkQueue graphicsQueue_ = VK_NULL_HANDLE;
    VkQueue presentQueue_ = VK_NULL_HANDLE;
    VkCommandPool uploadPool_ = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties properties_{};
    VkPhysicalDeviceFeatures enabledFeatures_{};
};

} // namespace ev
