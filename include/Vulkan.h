#ifndef LR2_VULKAN_H
#define LR2_VULKAN_H

// The functions of Vulkan that the renderer uses: `vk.CmdDraw(...)` is vkCmdDraw. Port only. Vulkan 1.1 and nothing newer, so that old
// drivers and MoltenVK (macOS) are enough; only the modern renderer needs 1.3. The program is not linked with Vulkan: it also starts where there is none.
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
    F(GetPhysicalDeviceFeatures2) \
    F(GetPhysicalDeviceFormatProperties) \
    F(GetPhysicalDeviceMemoryProperties) \
    F(GetPhysicalDeviceProperties) \
    F(GetPhysicalDeviceProperties2) \
    F(GetPhysicalDeviceQueueFamilyProperties) \
    F(GetPhysicalDeviceSurfaceCapabilitiesKHR) \
    F(GetPhysicalDeviceSurfaceFormatsKHR) \
    F(GetPhysicalDeviceSurfacePresentModesKHR) \
    F(GetPhysicalDeviceSurfaceSupportKHR)

#define LR2_VULKAN_DEVICE_FUNCTIONS(F) \
    F(AcquireNextImageKHR) \
    F(AllocateCommandBuffers) \
    F(AllocateDescriptorSets) \
    F(AllocateMemory) \
    F(BeginCommandBuffer) \
    F(BindBufferMemory) \
    F(BindImageMemory) \
    F(CmdBeginRenderPass) \
    F(CmdBindDescriptorSets) \
    F(CmdBindIndexBuffer) \
    F(CmdBindPipeline) \
    F(CmdBindVertexBuffers) \
    F(CmdBlitImage) \
    F(CmdClearAttachments) \
    F(CmdClearColorImage) \
    F(CmdCopyBuffer) \
    F(CmdCopyBufferToImage) \
    F(CmdCopyImageToBuffer) \
    F(CmdDraw) \
    F(CmdDrawIndexed) \
    F(CmdEndRenderPass) \
    F(CmdPipelineBarrier) \
    F(CmdPushConstants) \
    F(CmdSetDepthBias) \
    F(CmdSetScissor) \
    F(CmdSetStencilReference) \
    F(CmdSetViewport) \
    F(CreateBuffer) \
    F(CreateCommandPool) \
    F(CreateDescriptorPool) \
    F(CreateDescriptorSetLayout) \
    F(CreateFence) \
    F(CreateFramebuffer) \
    F(CreateGraphicsPipelines) \
    F(CreateImage) \
    F(CreateImageView) \
    F(CreatePipelineLayout) \
    F(CreateRenderPass) \
    F(CreateSampler) \
    F(CreateSemaphore) \
    F(CreateShaderModule) \
    F(CreateSwapchainKHR) \
    F(DestroyBuffer) \
    F(DestroyCommandPool) \
    F(DestroyDescriptorPool) \
    F(DestroyDescriptorSetLayout) \
    F(DestroyDevice) \
    F(DestroyFence) \
    F(DestroyFramebuffer) \
    F(DestroyImage) \
    F(DestroyImageView) \
    F(DestroyPipeline) \
    F(DestroyPipelineLayout) \
    F(DestroyRenderPass) \
    F(DestroySampler) \
    F(DestroySemaphore) \
    F(DestroyShaderModule) \
    F(DestroySwapchainKHR) \
    F(DeviceWaitIdle) \
    F(EndCommandBuffer) \
    F(FreeMemory) \
    F(GetBufferMemoryRequirements) \
    F(GetDeviceQueue) \
    F(GetImageMemoryRequirements) \
    F(GetSwapchainImagesKHR) \
    F(MapMemory) \
    F(QueuePresentKHR) \
    F(QueueSubmit) \
    F(ResetCommandPool) \
    F(ResetFences) \
    F(UpdateDescriptorSets) \
    F(WaitForFences)

// For the modern renderer. 0 without VULKAN_MODERN (VulkanDevice.h).
#define LR2_VULKAN_MODERN_FUNCTIONS(F) \
    F(CmdBeginRendering) \
    F(CmdDispatch) \
    F(CmdDispatchIndirect) \
    F(CmdDrawIndexedIndirect) \
    F(CmdEndRendering) \
    F(CmdPipelineBarrier2) \
    F(CmdResetQueryPool) \
    F(CmdSetCullMode) \
    F(CmdSetDepthCompareOp) \
    F(CmdSetDepthTestEnable) \
    F(CmdSetDepthWriteEnable) \
    F(CmdSetStencilOp) \
    F(CmdSetStencilTestEnable) \
    F(CmdUpdateBuffer) \
    F(CmdWriteTimestamp2) \
    F(CreateComputePipelines) \
    F(CreateQueryPool) \
    F(DestroyQueryPool) \
    F(GetBufferDeviceAddress) \
    F(GetQueryPoolResults)

// To follow rays. 0 without cVulkanDevice::m_hasRays.
#define LR2_VULKAN_RAY_FUNCTIONS(F) \
    F(CmdBuildAccelerationStructuresKHR) \
    F(CmdCopyAccelerationStructureKHR) \
    F(CmdWriteAccelerationStructuresPropertiesKHR) \
    F(CreateAccelerationStructureKHR) \
    F(DestroyAccelerationStructureKHR) \
    F(GetAccelerationStructureBuildSizesKHR) \
    F(GetAccelerationStructureDeviceAddressKHR)

struct sVulkan {
    PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
    PFN_vkWaitForPresentKHR WaitForPresentKHR;  // 0 without sVulkanAbilities::presentWait
    PFN_vkSetHdrMetadataEXT SetHdrMetadataEXT;  // 0 without cVulkanDevice::m_wantsHdr, and where the driver has none
#define LR2_DECLARE(name) PFN_vk##name name;
    LR2_VULKAN_START_FUNCTIONS(LR2_DECLARE)
    LR2_VULKAN_INSTANCE_FUNCTIONS(LR2_DECLARE)
    LR2_VULKAN_DEVICE_FUNCTIONS(LR2_DECLARE)
    LR2_VULKAN_MODERN_FUNCTIONS(LR2_DECLARE)
    LR2_VULKAN_RAY_FUNCTIONS(LR2_DECLARE)
#undef LR2_DECLARE

    // In this order. 0 = all are there, else the name of one that is missing.
    const char *LoadStart();                    // with a window that has Vulkan
    const char *LoadInstance(VkInstance instance);
    const char *LoadDevice(VkDevice device);
    const char *LoadModern(VkDevice device);    // after LoadDevice, only for a device with Vulkan 1.3
    const char *LoadRays(VkDevice device);      // after that, only for a device that was made for rays
};
extern sVulkan vk;

#endif // LR2_VULKAN_H
