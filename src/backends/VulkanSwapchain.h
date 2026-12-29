#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "VulkanHandle.h"
#include "kxui/backends/VulkanRenderer.h"

namespace kxui::details
{
    // Presents one viewport window. The queue must not use it anymore when it is destroyed.
    class VulkanSwapchain
    {
    public:
        enum class Status : uint8_t
        {
            Presented,
            // The window was not ready, so the same content has to be drawn again.
            Retry
        };

        // Records into a render pass of the given extent. The index counts the frames in flight.
        using RecordFrame = std::function<Result<void>(VkCommandBuffer, VkExtent2D, size_t)>;

        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(VulkanSwapchain)
        ~VulkanSwapchain();

        // Takes ownership of the surface, also when it fails.
        static Result<std::unique_ptr<VulkanSwapchain>> create(const VulkanRendererInfo& info, VkSurfaceKHR surface);

        VkFormat     GetFormat() const;
        VkRenderPass GetRenderPass() const;

        // The size is only used where the surface does not know its own.
        Result<Status> Draw(VkExtent2D size, Color background, const RecordFrame& record);

    private:
        struct Image
        {
            VulkanHandle<vkDestroyImageView>   view;
            VulkanHandle<vkDestroyFramebuffer> framebuffer;
            // Belongs to the image, because presenting can still wait on it after the frame has finished.
            VulkanHandle<vkDestroySemaphore>   renderFinished;
        };

        struct Frame
        {
            VulkanHandle<vkDestroyCommandPool> pool;
            VkCommandBuffer                    commands{VK_NULL_HANDLE};
            VulkanHandle<vkDestroySemaphore>   imageAvailable;
            VulkanHandle<vkDestroyFence>       finished;
        };

        VulkanSwapchain(const VulkanRendererInfo& info, VkSurfaceKHR surface);

        Result<void> Initialize();
        Result<void> ChooseFormat();
        Result<void> CreateRenderPass();
        Result<void> CreateFrames();
        Result<void> CreateImages();
        // Leaves the extent empty when nothing can be shown at the moment.
        Result<void> Recreate(const VkSurfaceCapabilitiesKHR& capabilities, VkExtent2D size);
        Result<void> Record(const Frame& frame, uint32_t imageIndex, Color background, const RecordFrame& record) const;

        VulkanRendererInfo                 mInfo;
        VkSurfaceKHR                       mSurface;
        VkSurfaceFormatKHR                 mFormat{};
        VkPresentModeKHR                   mPresentMode{VK_PRESENT_MODE_FIFO_KHR};
        VulkanHandle<vkDestroyRenderPass>  mRenderPass;
        VulkanHandle<vkDestroySwapchainKHR> mSwapchain;
        std::vector<Image>                 mImages;
        std::vector<Frame>                 mFrames;
        VkExtent2D                         mExtent{};
        size_t                             mFrameIndex{};
        bool                               mOutdated{true};
        bool                               mWasSuboptimal{};
    };
}
