#ifndef LR2_PLATFORMVULKAN_H
#define LR2_PLATFORMVULKAN_H

// What Vulkan needs from the system, for a window with DRAWING_VULKAN (PlatformWindow.h). Port only; implemented in
// src/platform/sdl/Window.cpp.
#include "Vulkan.h"

PFN_vkGetInstanceProcAddr PlatformVulkanFunctions();                    // 0 = there is no Vulkan
const char *const        *PlatformVulkanExtensions(unsigned int &count);        // which the instance needs to draw in a window
int PlatformVulkanSurface(VkInstance instance, VkSurfaceKHR &surface);  // the window for Vulkan. 0 = failed

#endif // LR2_PLATFORMVULKAN_H
