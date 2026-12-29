// Vulkan.cpp -- gets the functions of Vulkan from the system (Vulkan.h). Port only.
#include "Vulkan.h"
#include "PlatformVulkan.h"

sVulkan vk;

const char *sVulkan::LoadStart()
{
    GetInstanceProcAddr = PlatformVulkanFunctions();
    if (GetInstanceProcAddr == 0)
        return "vkGetInstanceProcAddr";
#define LR2_LOAD(name) \
    name = reinterpret_cast<PFN_vk##name>(GetInstanceProcAddr(VK_NULL_HANDLE, "vk" #name)); \
    if (name == 0) \
        return "vk" #name;
    LR2_VULKAN_START_FUNCTIONS(LR2_LOAD)
#undef LR2_LOAD
    return 0;
}

const char *sVulkan::LoadInstance(VkInstance instance)
{
#define LR2_LOAD(name) \
    name = reinterpret_cast<PFN_vk##name>(GetInstanceProcAddr(instance, "vk" #name)); \
    if (name == 0) \
        return "vk" #name;
    LR2_VULKAN_INSTANCE_FUNCTIONS(LR2_LOAD)
#undef LR2_LOAD
    return 0;
}

const char *sVulkan::LoadDevice(VkDevice device)
{
#define LR2_LOAD(name) \
    name = reinterpret_cast<PFN_vk##name>(GetDeviceProcAddr(device, "vk" #name)); \
    if (name == 0) \
        return "vk" #name;
    LR2_VULKAN_DEVICE_FUNCTIONS(LR2_LOAD)
#undef LR2_LOAD
    return 0;
}

const char *sVulkan::LoadModern(VkDevice device)
{
#define LR2_LOAD(name) \
    name = reinterpret_cast<PFN_vk##name>(GetDeviceProcAddr(device, "vk" #name)); \
    if (name == 0) \
        return "vk" #name;
    LR2_VULKAN_MODERN_FUNCTIONS(LR2_LOAD)
#undef LR2_LOAD
    return 0;
}

const char *sVulkan::LoadRays(VkDevice device)
{
#define LR2_LOAD(name) \
    name = reinterpret_cast<PFN_vk##name>(GetDeviceProcAddr(device, "vk" #name)); \
    if (name == 0) \
        return "vk" #name;
    LR2_VULKAN_RAY_FUNCTIONS(LR2_LOAD)
#undef LR2_LOAD
    return 0;
}
