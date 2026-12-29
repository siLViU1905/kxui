#include "VulkanSwapchain.h"

#include <algorithm>
#include <limits>
#include <utility>

#include "VulkanResult.h"

namespace kxui::details
{
    constexpr uint32_t kUndefinedExtent{std::numeric_limits<uint32_t>::max()};
    // Presenting to a hidden window can block forever, which must not freeze the application.
    constexpr uint64_t kAcquireTimeout{100'000'000};

    VulkanSwapchain::VulkanSwapchain(const VulkanRendererInfo& info, VkSurfaceKHR surface) : mInfo(info),
                                                                                             mSurface(surface),
                                                                                             mFrames(info.framesInFlight)
    {
    }

    VulkanSwapchain::~VulkanSwapchain()
    {
        // The swapchain has to go before its surface.
        mImages.clear();
        mSwapchain.Reset();
        vkDestroySurfaceKHR(mInfo.instance, mSurface, mInfo.allocator);
    }

    Result<std::unique_ptr<VulkanSwapchain>> VulkanSwapchain::create(const VulkanRendererInfo& info, VkSurfaceKHR surface)
    {
        std::unique_ptr<VulkanSwapchain> swapchain{new VulkanSwapchain(info, surface)};
        return swapchain->Initialize().transform([&] { return std::move(swapchain); });
    }

    VkFormat VulkanSwapchain::GetFormat() const
    {
        return mFormat.format;
    }

    VkRenderPass VulkanSwapchain::GetRenderPass() const
    {
        return mRenderPass.Get();
    }

    Result<void> VulkanSwapchain::Initialize()
    {
        VkBool32 supported{VK_FALSE};
        if (auto result{
            check(vkGetPhysicalDeviceSurfaceSupportKHR(mInfo.physicalDevice, mInfo.queueFamily, mSurface, &supported),
                  "vkGetPhysicalDeviceSurfaceSupportKHR")
        }; !result)
            return result;
        if (!supported)
            return std::unexpected(Error{ErrorCode::RendererFailure, "The queue cannot present to viewport windows"});

        return ChooseFormat()
            .and_then([this] { return CreateRenderPass(); })
            .and_then([this] { return CreateFrames(); });
    }

    Result<void> VulkanSwapchain::ChooseFormat()
    {
        uint32_t count{};
        vkGetPhysicalDeviceSurfaceFormatsKHR(mInfo.physicalDevice, mSurface, &count, nullptr);
        std::vector<VkSurfaceFormatKHR> formats(count);
        vkGetPhysicalDeviceSurfaceFormatsKHR(mInfo.physicalDevice, mSurface, &count, formats.data());
        if (formats.empty())
            return std::unexpected(Error{ErrorCode::RendererFailure, "The viewport surface has no formats"});

        mFormat = formats.front();
        for (const auto wanted : {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_UNORM, mInfo.colorFormat})
            if (const auto found{std::ranges::find(formats, wanted, &VkSurfaceFormatKHR::format)}; found != formats.end())
                mFormat = *found;

        vkGetPhysicalDeviceSurfacePresentModesKHR(mInfo.physicalDevice, mSurface, &count, nullptr);
        std::vector<VkPresentModeKHR> modes(count);
        vkGetPhysicalDeviceSurfacePresentModesKHR(mInfo.physicalDevice, mSurface, &count, modes.data());
        // The main window already paces the application. Waiting for every other window too would slow it down.
        if (std::ranges::contains(modes, VK_PRESENT_MODE_MAILBOX_KHR))
            mPresentMode = VK_PRESENT_MODE_MAILBOX_KHR;
        return {};
    }

    Result<void> VulkanSwapchain::CreateRenderPass()
    {
        VkAttachmentDescription attachment{};
        attachment.format = mFormat.format;
        attachment.samples = VK_SAMPLE_COUNT_1_BIT;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        const VkAttachmentReference reference{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkSubpassDescription        subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &reference;

        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo createInfo{.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        createInfo.attachmentCount = 1;
        createInfo.pAttachments = &attachment;
        createInfo.subpassCount = 1;
        createInfo.pSubpasses = &subpass;
        createInfo.dependencyCount = 1;
        createInfo.pDependencies = &dependency;
        return create_handle(mInfo, vkCreateRenderPass, createInfo, mRenderPass, "vkCreateRenderPass");
    }

    Result<void> VulkanSwapchain::CreateFrames()
    {
        for (auto& frame : mFrames)
        {
            VkCommandPoolCreateInfo poolInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
            poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
            poolInfo.queueFamilyIndex = mInfo.queueFamily;
            const VkSemaphoreCreateInfo semaphoreInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
            VkFenceCreateInfo           fenceInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
            fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

            auto result{
                create_handle(mInfo, vkCreateCommandPool, poolInfo, frame.pool, "vkCreateCommandPool")
                .and_then([&]
                {
                    return create_handle(mInfo, vkCreateSemaphore, semaphoreInfo, frame.imageAvailable, "vkCreateSemaphore");
                })
                .and_then([&] { return create_handle(mInfo, vkCreateFence, fenceInfo, frame.finished, "vkCreateFence"); })
                .and_then([&]
                {
                    VkCommandBufferAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
                    allocateInfo.commandPool = frame.pool.Get();
                    allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
                    allocateInfo.commandBufferCount = 1;
                    return check(vkAllocateCommandBuffers(mInfo.device, &allocateInfo, &frame.commands),
                                 "vkAllocateCommandBuffers");
                })
            };
            if (!result)
                return result;
        }
        return {};
    }

    Result<void> VulkanSwapchain::Recreate(const VkSurfaceCapabilitiesKHR& capabilities, VkExtent2D size)
    {
        if (capabilities.currentExtent.width != kUndefinedExtent)
            size = capabilities.currentExtent;
        size.width = std::clamp(size.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        size.height = std::clamp(size.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
        mExtent = {};
        if (!size.width || !size.height)
            return {};

        if (auto result{check(vkQueueWaitIdle(mInfo.queue), "vkQueueWaitIdle")}; !result)
            return result;

        VkSwapchainCreateInfoKHR createInfo{.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        createInfo.surface = mSurface;
        createInfo.minImageCount = capabilities.minImageCount + 1;
        if (capabilities.maxImageCount)
            createInfo.minImageCount = std::min(createInfo.minImageCount, capabilities.maxImageCount);
        createInfo.imageFormat = mFormat.format;
        createInfo.imageColorSpace = mFormat.colorSpace;
        createInfo.imageExtent = size;
        createInfo.imageArrayLayers = 1;
        createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        createInfo.preTransform = capabilities.currentTransform;
        createInfo.compositeAlpha = capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
                                        ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
                                        : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
        createInfo.presentMode = mPresentMode;
        createInfo.clipped = VK_TRUE;
        createInfo.oldSwapchain = mSwapchain.Get();

        VulkanHandle<vkDestroySwapchainKHR> swapchain;
        if (auto result{create_handle(mInfo, vkCreateSwapchainKHR, createInfo, swapchain, "vkCreateSwapchainKHR")}; !result)
            return result;

        mImages.clear();
        mSwapchain = std::move(swapchain);
        mExtent = size;
        return CreateImages().transform([this] { mOutdated = false; });
    }

    Result<void> VulkanSwapchain::CreateImages()
    {
        uint32_t count{};
        vkGetSwapchainImagesKHR(mInfo.device, mSwapchain.Get(), &count, nullptr);
        std::vector<VkImage> images(count);
        if (auto result{
            check(vkGetSwapchainImagesKHR(mInfo.device, mSwapchain.Get(), &count, images.data()), "vkGetSwapchainImagesKHR")
        }; !result)
            return result;

        for (const auto handle : images)
        {
            auto&                 image{mImages.emplace_back()};
            VkImageViewCreateInfo viewInfo{.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
            viewInfo.image = handle;
            viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
            viewInfo.format = mFormat.format;
            viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            if (auto result{create_handle(mInfo, vkCreateImageView, viewInfo, image.view, "vkCreateImageView")}; !result)
                return result;

            const VkImageView       view{image.view.Get()};
            VkFramebufferCreateInfo framebufferInfo{.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            framebufferInfo.renderPass = mRenderPass.Get();
            framebufferInfo.attachmentCount = 1;
            framebufferInfo.pAttachments = &view;
            framebufferInfo.width = mExtent.width;
            framebufferInfo.height = mExtent.height;
            framebufferInfo.layers = 1;

            const VkSemaphoreCreateInfo semaphoreInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
            auto                        result{
                create_handle(mInfo, vkCreateFramebuffer, framebufferInfo, image.framebuffer, "vkCreateFramebuffer")
                .and_then([&]
                {
                    return create_handle(mInfo, vkCreateSemaphore, semaphoreInfo, image.renderFinished, "vkCreateSemaphore");
                })
            };
            if (!result)
                return result;
        }
        return {};
    }

    Result<VulkanSwapchain::Status> VulkanSwapchain::Draw(VkExtent2D size, Color background, const RecordFrame& record)
    {
        VkSurfaceCapabilitiesKHR capabilities;
        if (auto result{
            check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(mInfo.physicalDevice, mSurface, &capabilities),
                  "vkGetPhysicalDeviceSurfaceCapabilitiesKHR")
        }; !result)
            return std::unexpected(std::move(result.error()));

        const auto wanted{capabilities.currentExtent.width != kUndefinedExtent ? capabilities.currentExtent : size};
        if (mOutdated || wanted.width != mExtent.width || wanted.height != mExtent.height)
            if (auto result{Recreate(capabilities, size)}; !result)
                return std::unexpected(std::move(result.error()));
        if (!mExtent.width)
            return Status::Retry;

        auto&         frame{mFrames[mFrameIndex]};
        const VkFence fence{frame.finished.Get()};
        if (auto result{check(vkWaitForFences(mInfo.device, 1, &fence, VK_TRUE, UINT64_MAX), "vkWaitForFences")}; !result)
            return std::unexpected(std::move(result.error()));

        uint32_t   imageIndex{};
        const auto acquired{
            vkAcquireNextImageKHR(mInfo.device, mSwapchain.Get(), kAcquireTimeout, frame.imageAvailable.Get(), VK_NULL_HANDLE,
                                  &imageIndex)
        };
        if (acquired == VK_ERROR_OUT_OF_DATE_KHR)
            mOutdated = true;
        if (acquired == VK_ERROR_OUT_OF_DATE_KHR || acquired == VK_TIMEOUT || acquired == VK_NOT_READY)
            return Status::Retry;
        if (acquired != VK_SUBOPTIMAL_KHR)
            if (auto result{check(acquired, "vkAcquireNextImageKHR")}; !result)
                return std::unexpected(std::move(result.error()));

        if (auto result{Record(frame, imageIndex, background, record)}; !result)
            return std::unexpected(std::move(result.error()));

        const VkSemaphore              waitSemaphore{frame.imageAvailable.Get()};
        const VkSemaphore              signalSemaphore{mImages[imageIndex].renderFinished.Get()};
        constexpr VkPipelineStageFlags waitStage{VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
        VkSubmitInfo                   submitInfo{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = &waitSemaphore;
        submitInfo.pWaitDstStageMask = &waitStage;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &frame.commands;
        submitInfo.signalSemaphoreCount = 1;
        submitInfo.pSignalSemaphores = &signalSemaphore;

        auto submitted{
            check(vkResetFences(mInfo.device, 1, &fence), "vkResetFences")
            .and_then([&] { return check(vkQueueSubmit(mInfo.queue, 1, &submitInfo, fence), "vkQueueSubmit"); })
        };
        if (!submitted)
            return std::unexpected(std::move(submitted.error()));
        mFrameIndex = (mFrameIndex + 1) % mFrames.size();

        const VkSwapchainKHR swapchain{mSwapchain.Get()};
        VkPresentInfoKHR     presentInfo{.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &signalSemaphore;
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = &swapchain;
        presentInfo.pImageIndices = &imageIndex;
        const auto presented{vkQueuePresentKHR(mInfo.queue, &presentInfo)};
        const bool suboptimal{presented == VK_SUBOPTIMAL_KHR};
        // Some drivers keep reporting this, so a second attempt has to be good enough.
        const bool settled{suboptimal && std::exchange(mWasSuboptimal, suboptimal)};
        if (!suboptimal)
            mWasSuboptimal = false;
        if (settled)
            return Status::Presented;
        if (presented == VK_ERROR_OUT_OF_DATE_KHR || suboptimal)
        {
            mOutdated = true;
            return Status::Retry;
        }
        return check(presented, "vkQueuePresentKHR").transform([] { return Status::Presented; });
    }

    Result<void> VulkanSwapchain::Record(const Frame& frame, uint32_t imageIndex, Color background,
                                         const RecordFrame& record) const
    {
        VkCommandBufferBeginInfo beginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        auto begun{
            check(vkResetCommandPool(mInfo.device, frame.pool.Get(), 0), "vkResetCommandPool")
            .and_then([&] { return check(vkBeginCommandBuffer(frame.commands, &beginInfo), "vkBeginCommandBuffer"); })
        };
        if (!begun)
            return begun;

        const auto         channel{[](uint8_t value) { return static_cast<float>(value) / 255.f; }};
        const VkClearValue clear{.color = {{channel(background.r), channel(background.g), channel(background.b), 1.f}}};
        VkRenderPassBeginInfo passInfo{.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        passInfo.renderPass = mRenderPass.Get();
        passInfo.framebuffer = mImages[imageIndex].framebuffer.Get();
        passInfo.renderArea.extent = mExtent;
        passInfo.clearValueCount = 1;
        passInfo.pClearValues = &clear;
        vkCmdBeginRenderPass(frame.commands, &passInfo, VK_SUBPASS_CONTENTS_INLINE);
        auto recorded{record(frame.commands, mExtent, mFrameIndex)};
        vkCmdEndRenderPass(frame.commands);

        return recorded.and_then([&] { return check(vkEndCommandBuffer(frame.commands), "vkEndCommandBuffer"); });
    }
}
