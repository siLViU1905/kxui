#pragma once

#include <memory>
#include <optional>
#include <string_view>

#include <vulkan/vulkan_raii.hpp>

#include <kxui/Core.h>

#include "WindowHooks.h"

namespace vulkan_support
{
    std::unexpected<kxui::Error> make_error(std::string_view operation, vk::Result result);

    class VulkanContext
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(VulkanContext)

        static kxui::Result<std::unique_ptr<VulkanContext>> create(const WindowHooks& window);

        const vk::raii::Instance&       GetInstance() const;
        const vk::raii::PhysicalDevice& GetPhysicalDevice() const;
        const vk::raii::Device&         GetDevice() const;
        const vk::raii::SurfaceKHR&     GetSurface() const;
        const vk::raii::Queue&          GetQueue() const;
        uint32_t                        GetQueueFamily() const;

    private:
        VulkanContext() = default;

        kxui::Result<void> CreateInstance(const WindowHooks& window);
        kxui::Result<void> CreateSurface(const WindowHooks& window);
        kxui::Result<void> PickPhysicalDevice();
        kxui::Result<void> CreateLogicalDevice();

        static bool                    is_device_suitable(const vk::raii::PhysicalDevice& device);
        static uint32_t                score_device(const vk::raii::PhysicalDevice& device);
        static std::optional<uint32_t> find_queue_family(const vk::raii::PhysicalDevice& device,
                                                         const vk::raii::SurfaceKHR& surface);

        // Destroyed in reverse order, so each object is declared after what it depends on.
        vk::raii::Context                mContext;
        vk::raii::Instance               mInstance{nullptr};
        vk::raii::DebugUtilsMessengerEXT mDebugMessenger{nullptr};
        vk::raii::SurfaceKHR             mSurface{nullptr};
        vk::raii::PhysicalDevice         mPhysicalDevice{nullptr};
        vk::raii::Device                 mDevice{nullptr};
        vk::raii::Queue                  mQueue{nullptr};
        uint32_t                         mQueueFamily{};
    };
}
