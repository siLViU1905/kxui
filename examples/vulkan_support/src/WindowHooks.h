#pragma once

#include <functional>
#include <vector>

#include <vulkan/vulkan.hpp>

#include <kxui/Core.h>

namespace vulkan_support
{
    // What Vulkan needs from a window, so that the setup works with every window library.
    struct WindowHooks
    {
        std::vector<const char*>                              instanceExtensions;
        std::function<kxui::Result<VkSurfaceKHR>(VkInstance)> createSurface;
        std::function<vk::Extent2D()>                         getFramebufferSize;
    };
}
