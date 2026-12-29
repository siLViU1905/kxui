#pragma once

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include <kxui/backends/VulkanRenderer.h>

#include "VulkanContext.h"

namespace vulkan_support
{
    class Swapchain
    {
    public:
        static constexpr uint32_t kFramesInFlight{2};

        using RecordFrame = std::function<kxui::Result<void>(vk::CommandBuffer)>;

        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Swapchain)
        ~Swapchain();

        static kxui::Result<std::unique_ptr<Swapchain>> create(const WindowHooks& window, const VulkanContext& context);

        vk::Format GetFormat() const;
        // True when the swapchain no longer matches the window and the frame has to be drawn again.
        bool       NeedsRedraw() const;

        // Describes how to draw into this swapchain.
        kxui::VulkanRendererInfo MakeRendererInfo() const;

        // Clears the image, calls record inside dynamic rendering and presents.
        kxui::Result<void> DrawFrame(const RecordFrame& record);

    private:
        struct Frame
        {
            vk::raii::CommandPool   pool{nullptr};
            vk::raii::CommandBuffer commands{nullptr};
            vk::raii::Semaphore     imageAvailable{nullptr};
            vk::raii::Fence         finished{nullptr};
        };

        Swapchain(const WindowHooks& window, const VulkanContext& context);

        kxui::Result<void> CreateFrames();
        kxui::Result<void> Recreate();
        kxui::Result<void> Record(const Frame& frame, uint32_t imageIndex, const RecordFrame& record) const;
        vk::Extent2D       GetFramebufferExtent() const;

        static vk::SurfaceFormatKHR choose_surface_format(const std::vector<vk::SurfaceFormatKHR>& available);

        const WindowHooks&   mWindow;
        const VulkanContext& mContext;

        vk::raii::SwapchainKHR             mSwapchain{nullptr};
        std::vector<vk::Image>             mImages;
        std::vector<vk::raii::ImageView>   mImageViews;
        // Indexed by image, because presentation may still be waiting on one after the frame fence signals.
        std::vector<vk::raii::Semaphore>   mRenderFinished;
        std::array<Frame, kFramesInFlight> mFrames;
        vk::SurfaceFormatKHR               mSurfaceFormat;
        vk::Extent2D                       mExtent;
        vk::Extent2D                       mWindowExtent;
        uint32_t                           mFrameIndex{};
        bool                               mOutdated{};
    };
}
