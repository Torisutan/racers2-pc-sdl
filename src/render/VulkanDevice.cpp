// VulkanDevice.cpp -- starts Vulkan and chooses the graphics card (VulkanDevice.h). Port only.
#include "VulkanDevice.h"
#include "CmdLine.h"
#include "PortOptions.h"
#include "Log.h"
#include "PlatformVulkan.h"
#include "RenderBackends.h"
#include <stdio.h>
#include <string.h>
#include <vector>

static const char *const CHECKING_LAYER = "VK_LAYER_KHRONOS_validation";
static const char *const PORTABILITY_SUBSET = "VK_KHR_portability_subset";      // only vulkan_beta.h has the name

static VKAPI_ATTR VkBool32 VKAPI_CALL PrintMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT,
                                                   const VkDebugUtilsMessengerCallbackDataEXT *data, void *)
{
    LogError("Vulkan: %s, %s", severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT ? "error" : "warning", data->pMessage);
    return VK_FALSE;        // the call goes on
}

static bool HasExtension(const std::vector<VkExtensionProperties> &extensions, const char *name)
{
    for (const VkExtensionProperties &extension : extensions)
        if (strcmp(extension.extensionName, name) == 0)
            return true;
    return false;
}

// ---- what the modern renderer needs. All cards for PCs since about 2015 have it, if their driver has Vulkan 1.3

struct sModernFeatures {
    VkPhysicalDeviceFeatures2        base;
    VkPhysicalDeviceVulkan11Features since11;
    VkPhysicalDeviceVulkan12Features since12;
    VkPhysicalDeviceVulkan13Features since13;

    sModernFeatures() : base(), since11(), since12(), since13()
    {
        base.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        since11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
        since12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        since13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        base.pNext = &since11;
        since11.pNext = &since12;
        since12.pNext = &since13;
    }
    sModernFeatures(const sModernFeatures &) = delete;      // they point to each other
    sModernFeatures &operator=(const sModernFeatures &) = delete;
};

static const struct {
    const char *name;
    VkBool32 &(*get)(sModernFeatures &features);
} s_needs[] = {
#define LR2_NEED(part, name) { #name, [](sModernFeatures &features) -> VkBool32 & { return features.part.name; } }
    LR2_NEED(base.features, multiDrawIndirect),
    LR2_NEED(base.features, drawIndirectFirstInstance),
    LR2_NEED(since11, shaderDrawParameters),
    LR2_NEED(since12, drawIndirectCount),
    LR2_NEED(since12, runtimeDescriptorArray),                          // all textures in one table
    LR2_NEED(since12, shaderSampledImageArrayNonUniformIndexing),
    LR2_NEED(since12, descriptorBindingPartiallyBound),
    LR2_NEED(since12, descriptorBindingSampledImageUpdateAfterBind),
    LR2_NEED(since12, descriptorBindingUpdateUnusedWhilePending),
    LR2_NEED(since12, scalarBlockLayout),
    LR2_NEED(since12, bufferDeviceAddress),
    LR2_NEED(since12, timelineSemaphore),
    LR2_NEED(since13, dynamicRendering),
    LR2_NEED(since13, shaderDemoteToHelperInvocation),
    LR2_NEED(since13, synchronization2),
#undef LR2_NEED
};

// 0 = it has everything, else the name of something it lacks.
static const char *FindMissing(VkPhysicalDevice card, const VkPhysicalDeviceProperties &properties)
{
    if (properties.apiVersion < VK_API_VERSION_1_3)     // the structures for the features are not known before
        return "Vulkan 1.3";
    sModernFeatures features;
    vk.GetPhysicalDeviceFeatures2(card, &features.base);
    for (const auto &need : s_needs)
        if (!need.get(features))
            return need.name;
    return 0;
}

static bool HasCheckingLayer()
{
    uint32_t count = 0;
    if (vk.EnumerateInstanceLayerProperties(&count, 0) != VK_SUCCESS)
        return false;
    std::vector<VkLayerProperties> layers(count);
    if (count == 0 || vk.EnumerateInstanceLayerProperties(&count, layers.data()) < VK_SUCCESS)
        return false;
    for (const VkLayerProperties &layer : layers)
        if (strcmp(layer.layerName, CHECKING_LAYER) == 0)
            return true;
    return false;
}

cVulkanDevice::cVulkanDevice()
    : m_instance(VK_NULL_HANDLE), m_surface(VK_NULL_HANDLE), m_card(VK_NULL_HANDLE), m_properties(), m_memory(), m_device(VK_NULL_HANDLE), m_family(0),
      m_queue(VK_NULL_HANDLE), m_abilities(), m_hasRays(0), m_wantsHdr(0), m_messenger(VK_NULL_HANDLE), m_level(VULKAN_BASE), m_lost(0), m_loseEvery(0)
{
}

int cVulkanDevice::Check(VkResult result, const char *what)
{
    if (result >= VK_SUCCESS)
        return 1;
    if (!m_lost)
        LogError("Vulkan: error, %s failed with %d", what, (int)result);
    m_lost = 1;
    return 0;
}

// Other programs get between the game and the graphics card with layers, to draw over it or to record it. Not all of them do it well.
static void LogLayers()
{
    uint32_t count = 0;
    std::vector<VkLayerProperties> layers;
    if (vk.EnumerateInstanceLayerProperties(&count, 0) == VK_SUCCESS && count > 0) {
        layers.resize(count);
        if (vk.EnumerateInstanceLayerProperties(&count, layers.data()) < VK_SUCCESS)
            layers.clear();
    }
    for (const VkLayerProperties &layer : layers)
        Log("Vulkan layer: %s", layer.layerName);
}

int cVulkanDevice::Start(eVulkanLevel level, int rays)
{
    m_hasRays = rays;                   // StartDevice looks whether it can
    m_level = level;
    m_lost = 0;
    m_loseEvery = CmdLine_HasArg("/losecard") ? CmdLine_GetArgInt("/losecard") : 0;
    if (const char *missing = vk.LoadStart()) {
        SetStartError("The graphics driver has no %s.", missing);
        return 0;
    }
    LogLayers();
    if (!StartInstance() || !ChooseCard() || !StartDevice())
        return 0;
    Log("Vulkan is started with \"%s\", rays %s", m_properties.deviceName, m_hasRays ? "on" : "off");
    return 1;
}

int cVulkanDevice::StartInstance()
{
    uint32_t count = 0;
    std::vector<VkExtensionProperties> available;
    if (vk.EnumerateInstanceExtensionProperties(0, &count, 0) == VK_SUCCESS && count > 0) {
        available.resize(count);
        if (vk.EnumerateInstanceExtensionProperties(0, &count, available.data()) < VK_SUCCESS)
            available.clear();
    }

    unsigned int needed = 0;
    const char *const *names = PlatformVulkanExtensions(needed);
    std::vector<const char *> extensions(names, names + needed);
    VkInstanceCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    if (HasExtension(available, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)) {       // else the loader keeps quiet about MoltenVK
        extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
        info.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
    }

    // Without a wish for it as well: the menu only offers it if the window could
    const bool knowsHdr = m_level == VULKAN_MODERN && HasExtension(available, VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
    m_wantsHdr = knowsHdr && PortOption_Get(OPTION_HDR);
    if (knowsHdr)
        extensions.push_back(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);

    VkDebugUtilsMessengerCreateInfoEXT messages = {};
    messages.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    messages.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    messages.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    messages.pfnUserCallback = PrintMessage;
    const bool checking = CmdLine_HasArg("/checkvulkan") != 0;
    if (checking) {
        if (!HasCheckingLayer()) {          // a check that checks nothing must not look like a good one
            SetStartError("/checkvulkan needs %s, which is not installed.", CHECKING_LAYER);
            return 0;
        }
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);        // the layer has it, if nobody else does
        info.enabledLayerCount = 1;
        info.ppEnabledLayerNames = &CHECKING_LAYER;
        info.pNext = &messages;             // for making and deleting the instance itself
    }

    VkApplicationInfo program = {};
    program.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    program.pApplicationName = "racers2";
    program.apiVersion = m_level == VULKAN_MODERN ? VK_API_VERSION_1_3 : VK_API_VERSION_1_1;     // 1.1 takes any
    info.pApplicationInfo = &program;
    info.enabledExtensionCount = (uint32_t)extensions.size();
    info.ppEnabledExtensionNames = extensions.data();
    const VkResult result = vk.CreateInstance(&info, 0, &m_instance);
    if (result != VK_SUCCESS) {
        m_instance = VK_NULL_HANDLE;
        SetStartError("Vulkan %s could not be started (%d).", m_level == VULKAN_MODERN ? "1.3" : "1.1", (int)result);
        return 0;
    }
    if (const char *missing = vk.LoadInstance(m_instance)) {
        SetStartError("The graphics driver has no %s.", missing);
        return 0;
    }
    if (checking) {
        const PFN_vkCreateDebugUtilsMessengerEXT create =
            reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(vk.GetInstanceProcAddr(m_instance, "vkCreateDebugUtilsMessengerEXT"));
        if (create == 0 || create(m_instance, &messages, 0, &m_messenger) != VK_SUCCESS) {
            SetStartError("/checkvulkan gets no messages from the graphics driver.");
            return 0;
        }
    }
    if (!PlatformVulkanSurface(m_instance, m_surface)) {
        SetStartError("Vulkan cannot draw in the window.");
        return 0;
    }
    return 1;
}

// A queue that both draws and shows pictures in the window. Every graphics card for a PC has one.
int cVulkanDevice::FindFamily(VkPhysicalDevice card, unsigned int &family) const
{
    uint32_t count = 0;
    vk.GetPhysicalDeviceQueueFamilyProperties(card, &count, 0);
    std::vector<VkQueueFamilyProperties> families(count);
    vk.GetPhysicalDeviceQueueFamilyProperties(card, &count, families.data());
    for (uint32_t i = 0; i < count; i++) {
        VkBool32 shows = VK_FALSE;
        if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && vk.GetPhysicalDeviceSurfaceSupportKHR(card, i, m_surface, &shows) == VK_SUCCESS && shows) {
            family = i;
            return 1;
        }
    }
    return 0;
}

static std::vector<VkExtensionProperties> GetExtensions(VkPhysicalDevice card)
{
    uint32_t count = 0;
    std::vector<VkExtensionProperties> extensions;
    if (vk.EnumerateDeviceExtensionProperties(card, 0, &count, 0) == VK_SUCCESS && count > 0) {
        extensions.resize(count);
        if (vk.EnumerateDeviceExtensionProperties(card, 0, &count, extensions.data()) < VK_SUCCESS)
            extensions.clear();
    }
    return extensions;
}

// The fastest kind first. A processor that draws is the last resort.
static int RateCard(VkPhysicalDeviceType type)
{
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 4;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 3;
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return 2;
    default: return 1;
    }
}

static void SetLacking(const char *missing, const char *card)
{
    SetStartError("The modern renderer needs %s, which the graphics card \"%s\" does not have.", missing, card);
}

// "/graphicscard 1" takes the first of the computer's list, whether it is the fastest or not.
int cVulkanDevice::ChooseCard()
{
    uint32_t count = 0;
    std::vector<VkPhysicalDevice> cards;
    if (vk.EnumeratePhysicalDevices(m_instance, &count, 0) == VK_SUCCESS && count > 0) {
        cards.resize(count);
        if (vk.EnumeratePhysicalDevices(m_instance, &count, cards.data()) < VK_SUCCESS)
            cards.clear();
    }
    const int wanted = CmdLine_HasArg("/graphicscard") ? CmdLine_GetArgInt("/graphicscard") : 0;
    int best = 0;
    const char *missing = 0;
    char missingFrom[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE] = "";
    for (size_t i = 0; i < cards.size(); i++) {
        VkPhysicalDeviceProperties properties;
        vk.GetPhysicalDeviceProperties(cards[i], &properties);
        unsigned int family = 0;
        const int rating = RateCard(properties.deviceType);
        Log("Vulkan card %d: \"%s\", kind %d, Vulkan %u.%u.%u, driver %08x, card %04x:%04x", (int)i + 1, properties.deviceName, (int)properties.deviceType,
            VK_API_VERSION_MAJOR(properties.apiVersion), VK_API_VERSION_MINOR(properties.apiVersion), VK_API_VERSION_PATCH(properties.apiVersion), properties.driverVersion,
            properties.vendorID, properties.deviceID);
        if (rating <= best || (wanted != 0 && wanted != (int)i + 1) || properties.apiVersion < VK_API_VERSION_1_1 ||
            properties.limits.maxBoundDescriptorSets < 5 ||      // see cVulkanPipelines; the least is 4, but all for PCs have more
            !HasExtension(GetExtensions(cards[i]), VK_KHR_SWAPCHAIN_EXTENSION_NAME) || !FindFamily(cards[i], family))
            continue;
        const char *const lacks = m_level == VULKAN_MODERN ? FindMissing(cards[i], properties) : 0;
        if (lacks) {
            missing = lacks;
            Log("It lacks %s", lacks);
            snprintf(missingFrom, sizeof(missingFrom), "%s", properties.deviceName);
            continue;
        }
        best = rating;
        m_card = cards[i];
        m_properties = properties;
        m_family = family;
    }
    if (best == 0) {
        if (missing)
            SetLacking(missing, missingFrom);
        if (wanted)
            SetStartError("The computer has no graphics card %d with Vulkan 1.1.", wanted);
        SetStartError("The computer has no graphics card with Vulkan 1.1.");        // the first reason stays
        return 0;
    }
    // OpenGL may well have a real one. The modern renderer would be far too slow with a processor, also for somebody who asks for it.
    if (best == 1 && !wanted && (m_level == VULKAN_MODERN || !CmdLine_HasArg("/renderer"))) {
        if (missing)
            SetLacking(missing, missingFrom);
        SetStartError("Only the processor draws with Vulkan here.");
        return 0;
    }
    vk.GetPhysicalDeviceMemoryProperties(m_card, &m_memory);
    for (uint32_t i = 0; i < m_memory.memoryHeapCount; i++)
        Log("Memory %u: %u MB%s", i, (unsigned)(m_memory.memoryHeaps[i].size >> 20), m_memory.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT ? ", of the card" : "");
    if (CmdLine_HasArg("/checkvulkan"))
        fprintf(stderr, "Vulkan version: %u.%u, %s\n", VK_API_VERSION_MAJOR(m_properties.apiVersion), VK_API_VERSION_MINOR(m_properties.apiVersion),
                m_properties.deviceName);
    FindPresentWait();
    if (m_level == VULKAN_MODERN)
        FindAbilities();
    return 1;
}

void cVulkanDevice::FindPresentWait()
{
    const std::vector<VkExtensionProperties> extensions = GetExtensions(m_card);
    if (!HasExtension(extensions, VK_KHR_PRESENT_ID_EXTENSION_NAME) || !HasExtension(extensions, VK_KHR_PRESENT_WAIT_EXTENSION_NAME))
        return;
    VkPhysicalDevicePresentWaitFeaturesKHR waits = {};
    waits.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR;
    VkPhysicalDevicePresentIdFeaturesKHR numbers = {};
    numbers.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR;
    numbers.pNext = &waits;
    VkPhysicalDeviceFeatures2 features = {};
    features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    features.pNext = &numbers;
    vk.GetPhysicalDeviceFeatures2(m_card, &features);
    m_abilities.presentWait = numbers.presentId && waits.presentWait;
}

void cVulkanDevice::FindAbilities()
{
    const std::vector<VkExtensionProperties> extensions = GetExtensions(m_card);
    const bool mayRays = HasExtension(extensions, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) && HasExtension(extensions, VK_KHR_RAY_QUERY_EXTENSION_NAME) &&
                         HasExtension(extensions, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
    const bool mayMeshes = HasExtension(extensions, VK_EXT_MESH_SHADER_EXTENSION_NAME);
    VkPhysicalDeviceFeatures2 features = {};
    features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    VkPhysicalDeviceVulkan12Features since12 = {};
    since12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    VkPhysicalDeviceAccelerationStructureFeaturesKHR structures = {};
    structures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
    VkPhysicalDeviceRayQueryFeaturesKHR queries = {};
    queries.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;
    VkPhysicalDeviceMeshShaderFeaturesEXT meshes = {};
    meshes.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT;
    features.pNext = &since12;
    if (mayRays) {                              // a structure may only be asked for if its extension is there
        since12.pNext = &structures;
        structures.pNext = &queries;
    }
    if (mayMeshes) {
        meshes.pNext = features.pNext;
        features.pNext = &meshes;
    }
    vk.GetPhysicalDeviceFeatures2(m_card, &features);

    uint32_t count = 0;
    vk.GetPhysicalDeviceQueueFamilyProperties(m_card, &count, 0);
    std::vector<VkQueueFamilyProperties> families(count);
    vk.GetPhysicalDeviceQueueFamilyProperties(m_card, &count, families.data());
    m_abilities.rays = structures.accelerationStructure && queries.rayQuery;
    m_abilities.meshShaders = meshes.meshShader && meshes.taskShader;
    m_abilities.halfFloats = since12.shaderFloat16 != VK_FALSE;
    m_abilities.storageFormats = features.features.shaderStorageImageExtendedFormats != VK_FALSE;
    m_abilities.times = m_family < count ? families[m_family].timestampValidBits : 0;
    if (CmdLine_HasArg("/checkvulkan")) {
        const auto Say = [](int can) { return can ? "yes" : "no"; };
        fprintf(stderr, "Vulkan can: rays %s, mesh shaders %s, 16 bit floats %s, times %s, waiting for the screen %s\n", Say(m_abilities.rays), Say(m_abilities.meshShaders),
                Say(m_abilities.halfFloats), Say(m_abilities.times != 0), Say(m_abilities.presentWait));
    }
}

int cVulkanDevice::StartDevice()
{
    std::vector<const char *> extensions(1, VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    if (HasExtension(GetExtensions(m_card), PORTABILITY_SUBSET))        // whoever has it wants it to be named
        extensions.push_back(PORTABILITY_SUBSET);
    const bool hasMetadata = m_wantsHdr && HasExtension(GetExtensions(m_card), VK_EXT_HDR_METADATA_EXTENSION_NAME);
    if (hasMetadata)
        extensions.push_back(VK_EXT_HDR_METADATA_EXTENSION_NAME);

    const float priority = 1.0f;
    VkDeviceQueueCreateInfo queue = {};
    queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue.queueFamilyIndex = m_family;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;
    VkDeviceCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queue;
    info.enabledExtensionCount = (uint32_t)extensions.size();
    info.ppEnabledExtensionNames = extensions.data();
    sModernFeatures features;           // only what is needed is switched on
    if (m_level == VULKAN_MODERN) {
        for (const auto &need : s_needs)
            need.get(features) = VK_TRUE;
        features.base.features.shaderStorageImageExtendedFormats = m_abilities.storageFormats ? VK_TRUE : VK_FALSE;
        info.pNext = &features.base;
    }
    m_hasRays = m_hasRays && m_level == VULKAN_MODERN && m_abilities.rays;
    VkPhysicalDeviceAccelerationStructureFeaturesKHR structures = {};
    structures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
    structures.accelerationStructure = VK_TRUE;
    VkPhysicalDeviceRayQueryFeaturesKHR queries = {};
    queries.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;
    queries.rayQuery = VK_TRUE;
    if (m_hasRays) {
        for (const char *const name : { VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, VK_KHR_RAY_QUERY_EXTENSION_NAME, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME })
            extensions.push_back(name);
        info.enabledExtensionCount = (uint32_t)extensions.size();
        info.ppEnabledExtensionNames = extensions.data();
        structures.pNext = &queries;
        features.since13.pNext = &structures;
    }
    VkPhysicalDevicePresentIdFeaturesKHR numbers = {};
    numbers.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR;
    numbers.presentId = VK_TRUE;
    VkPhysicalDevicePresentWaitFeaturesKHR waits = {};
    waits.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR;
    waits.presentWait = VK_TRUE;
    const bool mayWait = m_abilities.presentWait != 0;
    if (mayWait) {
        extensions.push_back(VK_KHR_PRESENT_ID_EXTENSION_NAME);
        extensions.push_back(VK_KHR_PRESENT_WAIT_EXTENSION_NAME);
        info.enabledExtensionCount = (uint32_t)extensions.size();
        info.ppEnabledExtensionNames = extensions.data();
        numbers.pNext = &waits;
        waits.pNext = const_cast<void *>(info.pNext);
        info.pNext = &numbers;
    }
    const VkResult result = vk.CreateDevice(m_card, &info, 0, &m_device);
    if (result != VK_SUCCESS) {
        m_device = VK_NULL_HANDLE;
        SetStartError("The graphics card \"%s\" could not be started with Vulkan (%d).", m_properties.deviceName, (int)result);
        return 0;
    }
    const char *missing = vk.LoadDevice(m_device);
    if (missing == 0 && m_level == VULKAN_MODERN)
        missing = vk.LoadModern(m_device);
    if (missing == 0 && m_hasRays)
        missing = vk.LoadRays(m_device);
    if (missing) {
        SetStartError("The graphics driver has no %s.", missing);
        return 0;
    }
    vk.WaitForPresentKHR = mayWait ? reinterpret_cast<PFN_vkWaitForPresentKHR>(vk.GetDeviceProcAddr(m_device, "vkWaitForPresentKHR")) : 0;
    vk.SetHdrMetadataEXT = hasMetadata ? reinterpret_cast<PFN_vkSetHdrMetadataEXT>(vk.GetDeviceProcAddr(m_device, "vkSetHdrMetadataEXT")) : 0;
    vk.GetDeviceQueue(m_device, m_family, 0, &m_queue);
    return 1;
}

int cVulkanDevice::Allocate(const VkMemoryRequirements &needs, VkMemoryPropertyFlags wanted, VkMemoryPropertyFlags wished, VkDeviceMemory &memory,
                            uint32_t *type, int addressed) const
{
    for (const VkMemoryPropertyFlags flags : { wanted | wished, wanted, (VkMemoryPropertyFlags)0 })
        for (uint32_t i = 0; i < m_memory.memoryTypeCount; i++) {
            if (!(needs.memoryTypeBits >> i & 1) || (m_memory.memoryTypes[i].propertyFlags & flags) != flags)
                continue;
            if (flags == 0 && (wanted & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT))       // it could not be used
                return 0;
            VkMemoryAllocateFlagsInfo more = {};
            more.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO;
            more.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
            VkMemoryAllocateInfo info = {};
            info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            info.pNext = addressed ? &more : 0;
            info.allocationSize = needs.size;
            info.memoryTypeIndex = i;
            if (vk.AllocateMemory(m_device, &info, 0, &memory) == VK_SUCCESS) {
                if (type)
                    *type = i;
                return 1;
            }
            memory = VK_NULL_HANDLE;
        }
    return 0;
}

int cVulkanDevice::MakeCommands(VkCommandPool &pool, VkCommandBuffer &commands, VkFence &done)
{
    VkCommandPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    poolInfo.queueFamilyIndex = m_family;
    VkFenceCreateInfo fence = {};
    fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;         // nothing to wait for the first time
    if (!Check(vk.CreateCommandPool(m_device, &poolInfo, 0, &pool), "vkCreateCommandPool"))
        return 0;
    VkCommandBufferAllocateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    info.commandPool = pool;
    info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    info.commandBufferCount = 1;
    return Check(vk.AllocateCommandBuffers(m_device, &info, &commands), "vkAllocateCommandBuffers") &&
           Check(vk.CreateFence(m_device, &fence, 0, &done), "vkCreateFence");
}

int cVulkanDevice::BeginCommands(VkCommandPool pool, VkCommandBuffer commands, VkFence done)
{
    VkCommandBufferBeginInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    return Check(vk.WaitForFences(m_device, 1, &done, VK_TRUE, UINT64_MAX), "vkWaitForFences") &&
           Check(vk.ResetCommandPool(m_device, pool, 0), "vkResetCommandPool") && Check(vk.BeginCommandBuffer(commands, &info), "vkBeginCommandBuffer");
}

int cVulkanDevice::Submit(const VkSubmitInfo &submit, VkFence done)
{
    static int number;          // goes on when Vulkan starts again
    if (m_loseEvery > 0 && ++number % m_loseEvery == 0)
        return Check(VK_ERROR_DEVICE_LOST, "/losecard");
    return Check(vk.EndCommandBuffer(submit.pCommandBuffers[0]), "vkEndCommandBuffer") && Check(vk.ResetFences(m_device, 1, &done), "vkResetFences") &&
           Check(vk.QueueSubmit(m_queue, 1, &submit, done), "vkQueueSubmit");
}

void cVulkanDevice::Stop()
{
    if (m_device != VK_NULL_HANDLE)
        vk.DestroyDevice(m_device, 0);
    if (m_surface != VK_NULL_HANDLE)
        vk.DestroySurfaceKHR(m_instance, m_surface, 0);
    if (m_messenger != VK_NULL_HANDLE) {
        const PFN_vkDestroyDebugUtilsMessengerEXT destroy =
            reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(vk.GetInstanceProcAddr(m_instance, "vkDestroyDebugUtilsMessengerEXT"));
        if (destroy)
            destroy(m_instance, m_messenger, 0);
    }
    if (m_instance != VK_NULL_HANDLE)
        vk.DestroyInstance(m_instance, 0);
    *this = cVulkanDevice();
}
