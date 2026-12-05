#pragma once

#include <SDL3/SDL.h>
#include <vulkan/vulkan.h>

namespace u2::standalone {

inline constexpr char kSdlBarycentricDeviceProperty[] = "bb.native.vulkan.barycentric_enabled";

class VulkanSdlPresenterDevice {
public:
    VulkanSdlPresenterDevice() = default;
    ~VulkanSdlPresenterDevice() { reset(); }
    VulkanSdlPresenterDevice(const VulkanSdlPresenterDevice&) = delete;
    VulkanSdlPresenterDevice& operator=(const VulkanSdlPresenterDevice&) = delete;

    // The caller destroys the returned renderer before resetting the device or destroying the window.
    SDL_Renderer* create_renderer(SDL_Window* window);
    void reset();

private:
    SDL_Renderer* create(SDL_Window* window);
    VkInstance instance_{};
    VkSurfaceKHR surface_{};
    VkDevice device_{};
};

} // namespace u2::standalone
