#pragma once

#include <functional>
#include <memory>
#include <span>

#include <vulkan/vulkan.h>

#include "kxui/Core.h"
#include "kxui/DrawData.h"

namespace kxui
{
    struct VulkanRendererInfo
    {
        VkPhysicalDevice physicalDevice{VK_NULL_HANDLE};
        VkDevice         device{VK_NULL_HANDLE};
        uint32_t         queueFamily{};
        VkQueue          queue{VK_NULL_HANDLE};
        // Must be at least the number of frames the host lets the GPU lag behind.
        uint32_t         framesInFlight{2};
        // How many textures besides the font atlas can exist at once.
        uint32_t         maxTextures{64};

        // Leave renderPass null to use dynamic rendering with the formats below.
        VkRenderPass renderPass{VK_NULL_HANDLE};
        uint32_t     subpass{};
        VkFormat     colorFormat{VK_FORMAT_UNDEFINED};
        VkFormat     depthFormat{VK_FORMAT_UNDEFINED};
        VkFormat     stencilFormat{VK_FORMAT_UNDEFINED};

        VkSampleCountFlagBits        sampleCount{VK_SAMPLE_COUNT_1_BIT};
        VkPipelineCache              pipelineCache{VK_NULL_HANDLE};
        const VkAllocationCallbacks* allocator{};

        // Only needed for RenderViewports. The function creates a surface for the window of a viewport, and the
        // device needs the swapchain extension.
        VkInstance                                      instance{VK_NULL_HANDLE};
        std::function<Result<VkSurfaceKHR>(ViewportId)> createSurface;
    };

    // The device must be idle when the renderer is destroyed.
    class VulkanRenderer
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(VulkanRenderer)
        ~VulkanRenderer();

        static Result<std::unique_ptr<VulkanRenderer>> create(const VulkanRendererInfo& info);

        // Uploads tightly packed 8 bit RGBA pixels with straight alpha.
        Result<TextureId> CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height);
        // Uses an image owned by the host, which must be in the given layout whenever it is drawn.
        Result<TextureId> AddTexture(VkImageView view, VkImageLayout layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        // Waits for the queue. The texture must not be used by commands that are recorded but not submitted.
        Result<void>      RemoveTexture(TextureId texture);

        // Records into a command buffer that is inside a render pass or dynamic rendering. Call once per frame.
        // Submits to the queue and waits when the font texture changed.
        Result<void> RenderDrawData(const DrawData& drawData, VkCommandBuffer commandBuffer);

        // Draws and presents everything outside of the main window. Call it after the main frame was submitted, in
        // every iteration of the main loop, so that closed viewports release their windows.
        Result<void> RenderViewports(std::span<const Viewport> viewports);
        // True when a window was not ready, so RenderViewports should run again soon.
        bool         NeedsViewportRedraw() const;

    private:
        class Impl;

        explicit VulkanRenderer(std::unique_ptr<Impl> impl);

        std::unique_ptr<Impl> mImpl;
    };
}
