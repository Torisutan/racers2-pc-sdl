#ifndef LR2_VULKAN_H
#define LR2_VULKAN_H

// The functions of Vulkan that the renderer uses: `vk.CmdDraw(...)` is vkCmdDraw. Port only. Vulkan 1.1 and nothing newer, so that old
// drivers and MoltenVK (macOS) are enough. The program is not linked with Vulkan: it also starts where there is none.
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>

// Before there is an instance.
#define LR2_VULKAN_START_FUNCTIONS(F) \
    F(CreateInstance) \
    F(EnumerateInstanceExtensionProperties) \
    F(EnumerateInstanceLayerProperties)

#define LR2_VULKAN_INSTANCE_FUNCTIONS(F) \
    F(CreateDevice) \
    F(DestroyInstance) \
    F(DestroySurfaceKHR) \
    F(EnumerateDeviceExtensionProperties) \
    F(EnumeratePhysicalDevices) \
    F(GetDeviceProcAddr) \
    F(GetPhysicalDeviceProperties) \
    F(GetPhysicalDeviceQueueFamilyProperties) \
    F(GetPhysicalDeviceSurfaceCapabilitiesKHR) \
    F(GetPhysicalDeviceSurfaceFormatsKHR) \
    F(GetPhysicalDeviceSurfacePresentModesKHR) \
    F(GetPhysicalDeviceSurfaceSupportKHR)

#define LR2_VULKAN_DEVICE_FUNCTIONS(F) \
    F(AcquireNextImageKHR) \
    F(AllocateCommandBuffers) \
    F(BeginCommandBuffer) \
    F(CmdClearColorImage) \
    F(CmdPipelineBarrier) \
    F(CreateCommandPool) \
    F(CreateFence) \
    F(CreateSemaphore) \
    F(CreateSwapchainKHR) \
    F(DestroyCommandPool) \
    F(DestroyDevice) \
    F(DestroyFence) \
    F(DestroySemaphore) \
    F(DestroySwapchainKHR) \
    F(DeviceWaitIdle) \
    F(EndCommandBuffer) \
    F(GetDeviceQueue) \
    F(GetSwapchainImagesKHR) \
    F(QueuePresentKHR) \
    F(QueueSubmit) \
    F(ResetCommandPool) \
    F(ResetFences) \
    F(WaitForFences)

struct sVulkan {
    PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
#define LR2_DECLARE(name) PFN_vk##name name;
    LR2_VULKAN_START_FUNCTIONS(LR2_DECLARE)
    LR2_VULKAN_INSTANCE_FUNCTIONS(LR2_DECLARE)
    LR2_VULKAN_DEVICE_FUNCTIONS(LR2_DECLARE)
#undef LR2_DECLARE

    // In this order. 0 = all are there, else the name of one that is missing.
    const char *LoadStart();                    // with a window that has Vulkan
    const char *LoadInstance(VkInstance instance);
    const char *LoadDevice(VkDevice device);
};
extern sVulkan vk;

#endif // LR2_VULKAN_H
