#include "vulkan_sdl_presenter.h"

#include <SDL3/SDL_vulkan.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <vector>

namespace u2::standalone {
namespace {

template <typename T>
T info(VkStructureType type) {
    T result{};
    result.sType = type;
    return result;
}

bool has_extension(const std::vector<VkExtensionProperties>& extensions, const char* name) {
    return std::ranges::any_of(extensions, [name](const auto& extension) {
        return std::strcmp(extension.extensionName, name) == 0;
    });
}

bool succeeded(VkResult result, const char* operation) {
    return result == VK_SUCCESS || SDL_SetError("%s failed (%d)", operation, static_cast<int>(result));
}

struct QueueFamilies {
    uint32_t graphics{UINT32_MAX};
    uint32_t present{UINT32_MAX};
};

QueueFamilies find_queues(VkPhysicalDevice physical, VkSurfaceKHR surface) {
    uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families.data());
    QueueFamilies result;
    for (uint32_t family = 0; family < count; ++family) {
        if (!families[family].queueCount) continue;
        const bool graphics = (families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0;
        VkBool32 present = VK_FALSE;
        if (vkGetPhysicalDeviceSurfaceSupportKHR(physical, family, surface, &present) != VK_SUCCESS) continue;
        if (graphics && present) return {family, family};
        if (graphics && result.graphics == UINT32_MAX) result.graphics = family;
        if (present && result.present == UINT32_MAX) result.present = family;
    }
    return result;
}

} // namespace

void VulkanSdlPresenterDevice::reset() {
    if (device_) vkDestroyDevice(device_, nullptr);
    if (surface_) SDL_Vulkan_DestroySurface(instance_, surface_, nullptr);
    if (instance_) vkDestroyInstance(instance_, nullptr);
    device_ = VK_NULL_HANDLE;
    surface_ = VK_NULL_HANDLE;
    instance_ = VK_NULL_HANDLE;
}

SDL_Renderer* VulkanSdlPresenterDevice::create_renderer(SDL_Window* window) {
    auto* renderer = create(window);
    if (!renderer) reset();
    return renderer;
}

SDL_Renderer* VulkanSdlPresenterDevice::create(SDL_Window* window) {
    const auto enumerate_version = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
        vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion"));
    uint32_t loader_version = VK_API_VERSION_1_0;
    if (!enumerate_version || enumerate_version(&loader_version) != VK_SUCCESS ||
        loader_version < VK_API_VERSION_1_2) {
        SDL_SetError("Vulkan 1.2 required for the ADR-007 barycentric presenter probe");
        return nullptr;
    }

    uint32_t count = 0;
    const auto* sdl_extensions = SDL_Vulkan_GetInstanceExtensions(&count);
    if (!sdl_extensions) return nullptr;
    std::vector<const char*> instance_extensions(sdl_extensions, sdl_extensions + count);
    if (!succeeded(vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr),
                   "Enumerating Vulkan instance extensions")) return nullptr;
    std::vector<VkExtensionProperties> available(count);
    if (!succeeded(vkEnumerateInstanceExtensionProperties(nullptr, &count, available.data()),
                   "Reading Vulkan instance extensions")) return nullptr;
    const char* properties2 = VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME;
    const bool sdl_properties2 = has_extension(available, properties2);
    if (sdl_properties2 && std::ranges::none_of(instance_extensions, [properties2](const char* name) {
            return std::strcmp(name, properties2) == 0;
        })) {
        instance_extensions.push_back(properties2);
    }

    auto app = info<VkApplicationInfo>(VK_STRUCTURE_TYPE_APPLICATION_INFO);
    app.pApplicationName = "Native Vulkan presenter probe";
    app.apiVersion = VK_API_VERSION_1_2;
    auto instance_info = info<VkInstanceCreateInfo>(VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO);
    instance_info.pApplicationInfo = &app;
    instance_info.enabledExtensionCount = static_cast<uint32_t>(instance_extensions.size());
    instance_info.ppEnabledExtensionNames = instance_extensions.data();
    if (!succeeded(vkCreateInstance(&instance_info, nullptr, &instance_), "Creating Vulkan presenter instance") ||
        !SDL_Vulkan_CreateSurface(window, instance_, nullptr, &surface_)) return nullptr;

    const auto get_features = reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures2>(
        vkGetInstanceProcAddr(instance_, "vkGetPhysicalDeviceFeatures2"));
    if (!get_features) {
        SDL_SetError("Vulkan presenter feature query is unavailable");
        return nullptr;
    }
    if (!succeeded(vkEnumeratePhysicalDevices(instance_, &count, nullptr), "Enumerating GPUs")) return nullptr;
    std::vector<VkPhysicalDevice> physical_devices(count);
    if (!succeeded(vkEnumeratePhysicalDevices(instance_, &count, physical_devices.data()), "Reading GPUs")) {
        return nullptr;
    }
    physical_devices.resize(count);

    constexpr std::array sdl_ycbcr_extensions{
        VK_KHR_SAMPLER_YCBCR_CONVERSION_EXTENSION_NAME, VK_KHR_MAINTENANCE1_EXTENSION_NAME,
        VK_KHR_BIND_MEMORY_2_EXTENSION_NAME, VK_KHR_GET_MEMORY_REQUIREMENTS_2_EXTENSION_NAME,
    };
    VkPhysicalDevice selected{};
    QueueFamilies queues;
    for (auto physical : physical_devices) {
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(physical, &properties);
        if (properties.apiVersion < VK_API_VERSION_1_2) continue;
        const auto families = find_queues(physical, surface_);
        if (families.graphics == UINT32_MAX || families.present == UINT32_MAX) continue;
        if (vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, nullptr) != VK_SUCCESS) continue;
        available.resize(count);
        if (vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, available.data()) != VK_SUCCESS) continue;
        available.resize(count);
        if (!has_extension(available, VK_KHR_SWAPCHAIN_EXTENSION_NAME) ||
            !has_extension(available, VK_KHR_FRAGMENT_SHADER_BARYCENTRIC_EXTENSION_NAME)) continue;

        // SDL 3.4 checks these advertised extensions on a supplied physical device.
        const bool sdl_ycbcr = sdl_properties2 && std::ranges::all_of(sdl_ycbcr_extensions,
            [&available](const char* name) { return has_extension(available, name); });
        auto v11 = info<VkPhysicalDeviceVulkan11Features>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES);
        auto v12 = info<VkPhysicalDeviceVulkan12Features>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES);
        auto barycentric = info<VkPhysicalDeviceFragmentShaderBarycentricFeaturesKHR>(
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_BARYCENTRIC_FEATURES_KHR);
        barycentric.pNext = &v12;
        v12.pNext = &v11;
        auto features = info<VkPhysicalDeviceFeatures2>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2);
        features.pNext = &barycentric;
        get_features(physical, &features);
        if (!barycentric.fragmentShaderBarycentric ||
            !features.features.sampleRateShading || !features.features.shaderImageGatherExtended ||
            !features.features.shaderInt64 || !features.features.shaderInt16 ||
            !v11.storageBuffer16BitAccess || (sdl_ycbcr && !v11.samplerYcbcrConversion) ||
            !v12.storageBuffer8BitAccess || !v12.shaderInt8) continue;

        auto enable_v11 = info<VkPhysicalDeviceVulkan11Features>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES);
        enable_v11.storageBuffer16BitAccess = VK_TRUE;
        enable_v11.samplerYcbcrConversion = sdl_ycbcr ? VK_TRUE : VK_FALSE;
        auto enable_v12 = info<VkPhysicalDeviceVulkan12Features>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES);
        enable_v12.storageBuffer8BitAccess = VK_TRUE;
        enable_v12.shaderInt8 = VK_TRUE;
        enable_v12.pNext = &enable_v11;
        auto enable_barycentric = info<VkPhysicalDeviceFragmentShaderBarycentricFeaturesKHR>(
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_BARYCENTRIC_FEATURES_KHR);
        enable_barycentric.fragmentShaderBarycentric = VK_TRUE;
        enable_barycentric.pNext = &enable_v12;
        auto enable_features = info<VkPhysicalDeviceFeatures2>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2);
        enable_features.features.sampleRateShading = VK_TRUE;
        enable_features.features.shaderImageGatherExtended = VK_TRUE;
        enable_features.features.shaderInt64 = VK_TRUE;
        enable_features.features.shaderInt16 = VK_TRUE;
        enable_features.pNext = &enable_barycentric;

        std::vector<const char*> extensions{
            VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_KHR_FRAGMENT_SHADER_BARYCENTRIC_EXTENSION_NAME,
        };
        if (sdl_ycbcr) extensions.insert(extensions.end(), sdl_ycbcr_extensions.begin(), sdl_ycbcr_extensions.end());
        const float priority = 1.f;
        auto graphics = info<VkDeviceQueueCreateInfo>(VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO);
        graphics.queueFamilyIndex = families.graphics;
        graphics.queueCount = 1;
        graphics.pQueuePriorities = &priority;
        std::array create_queues{graphics, graphics};
        create_queues[1].queueFamilyIndex = families.present;
        auto device_info = info<VkDeviceCreateInfo>(VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO);
        device_info.pNext = &enable_features;
        device_info.queueCreateInfoCount = families.graphics == families.present ? 1 : 2;
        device_info.pQueueCreateInfos = create_queues.data();
        device_info.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
        device_info.ppEnabledExtensionNames = extensions.data();
        VkDevice device{};
        if (vkCreateDevice(physical, &device_info, nullptr, &device) != VK_SUCCESS) continue;
        device_ = device;
        selected = physical;
        queues = families;
        break;
    }
    if (!device_) {
        SDL_SetError("No Vulkan presentation device with fragment shader barycentrics");
        return nullptr;
    }

    const auto props = SDL_CreateProperties();
    if (!props) return nullptr;
    const bool configured =
        SDL_SetStringProperty(props, SDL_PROP_RENDERER_CREATE_NAME_STRING, "vulkan") &&
        SDL_SetPointerProperty(props, SDL_PROP_RENDERER_CREATE_WINDOW_POINTER, window) &&
        SDL_SetPointerProperty(props, SDL_PROP_RENDERER_CREATE_VULKAN_INSTANCE_POINTER, instance_) &&
        SDL_SetNumberProperty(props, SDL_PROP_RENDERER_CREATE_VULKAN_SURFACE_NUMBER, static_cast<Sint64>(
            reinterpret_cast<uintptr_t>(surface_))) &&
        SDL_SetPointerProperty(props, SDL_PROP_RENDERER_CREATE_VULKAN_PHYSICAL_DEVICE_POINTER, selected) &&
        SDL_SetPointerProperty(props, SDL_PROP_RENDERER_CREATE_VULKAN_DEVICE_POINTER, device_) &&
        SDL_SetNumberProperty(props, SDL_PROP_RENDERER_CREATE_VULKAN_GRAPHICS_QUEUE_FAMILY_INDEX_NUMBER,
                              queues.graphics) &&
        SDL_SetNumberProperty(props, SDL_PROP_RENDERER_CREATE_VULKAN_PRESENT_QUEUE_FAMILY_INDEX_NUMBER,
                              queues.present) &&
        SDL_SetNumberProperty(props, SDL_PROP_RENDERER_CREATE_PRESENT_VSYNC_NUMBER, 1);
    auto* renderer = configured ? SDL_CreateRendererWithProperties(props) : nullptr;
    SDL_DestroyProperties(props);
    if (!renderer) return nullptr;
    const auto renderer_props = SDL_GetRendererProperties(renderer);
    if (SDL_GetPointerProperty(renderer_props, SDL_PROP_RENDERER_VULKAN_DEVICE_POINTER, nullptr) != device_ ||
        !SDL_SetBooleanProperty(renderer_props, kSdlBarycentricDeviceProperty, true)) {
        SDL_DestroyRenderer(renderer);
        SDL_SetError("SDL did not expose the configured Vulkan presenter device");
        return nullptr;
    }
    std::printf("[U2 Native Vulkan] application device supplied to SDL: device=%p\n", static_cast<void*>(device_));
    return renderer;
}

} // namespace u2::standalone
