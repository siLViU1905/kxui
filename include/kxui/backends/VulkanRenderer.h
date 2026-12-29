#pragma once

#include <memory>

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

        // Leave renderPass null to use dynamic rendering with the formats below.
        VkRenderPass renderPass{VK_NULL_HANDLE};
        uint32_t     subpass{};
        VkFormat     colorFormat{VK_FORMAT_UNDEFINED};
        VkFormat     depthFormat{VK_FORMAT_UNDEFINED};
        VkFormat     stencilFormat{VK_FORMAT_UNDEFINED};

        VkSampleCountFlagBits        sampleCount{VK_SAMPLE_COUNT_1_BIT};
        VkPipelineCache              pipelineCache{VK_NULL_HANDLE};
        const VkAllocationCallbacks* allocator{};
    };

    // The device must be idle when the renderer is destroyed.
    class VulkanRenderer
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(VulkanRenderer)
        ~VulkanRenderer();

        static Result<std::unique_ptr<VulkanRenderer>> create(const VulkanRendererInfo& info);

        // Records into a command buffer that is inside a render pass or dynamic rendering. Call once per frame.
        // Submits to the queue and waits when the font texture changed.
        Result<void> RenderDrawData(const DrawData& drawData, VkCommandBuffer commandBuffer);

    private:
        class Impl;

        explicit VulkanRenderer(std::unique_ptr<Impl> impl);

        std::unique_ptr<Impl> mImpl;
    };
}
