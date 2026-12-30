#include "Swapchain.h"

#include <algorithm>
#include <limits>

namespace vulkan_support
{
    namespace details
    {
        constexpr uint64_t                  kNoTimeout{std::numeric_limits<uint64_t>::max()};
        constexpr vk::ImageSubresourceRange kColorRange{vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1};
    }

    Swapchain::Swapchain(const WindowHooks& window, const VulkanContext& context) : mWindow(window), mContext(context)
    {
    }

    Swapchain::~Swapchain()
    {
        if (*mContext.GetDevice())
            static_cast<void>(mContext.GetDevice().waitIdle());
    }

    kxui::Result<std::unique_ptr<Swapchain>> Swapchain::create(const WindowHooks& window, const VulkanContext& context)
    {
        std::unique_ptr<Swapchain> swapchain{new Swapchain(window, context)};

        return swapchain->CreateFrames()
            .and_then([&] { return swapchain->Recreate(); })
            .transform([&] { return std::move(swapchain); });
    }

    vk::Format Swapchain::GetFormat() const
    {
        return mSurfaceFormat.format;
    }

    bool Swapchain::NeedsRedraw() const
    {
        return mOutdated || GetFramebufferExtent() != mWindowExtent;
    }

    kxui::Result<void> Swapchain::DrawFrame(const RecordFrame& record)
    {
        const auto windowExtent{GetFramebufferExtent()};
        if (!windowExtent.width || !windowExtent.height)
            return {};

        if (NeedsRedraw())
            if (auto result{Recreate()}; !result)
                return result;

        const auto& device{mContext.GetDevice()};
        const auto& frame{mFrames[mFrameIndex]};
        if (const auto result{device.waitForFences(*frame.finished, vk::True, details::kNoTimeout)};
            result != vk::Result::eSuccess)
            return make_error("waitForFences", result);

        const auto [acquired, imageIndex]{mSwapchain.acquireNextImage(details::kNoTimeout, *frame.imageAvailable)};
        if (acquired == vk::Result::eErrorOutOfDateKHR)
        {
            mOutdated = true;
            return {};
        }
        if (acquired != vk::Result::eSuccess && acquired != vk::Result::eSuboptimalKHR)
            return make_error("acquireNextImage", acquired);

        if (auto result{Record(frame, imageIndex, record)}; !result)
            return result;

        if (auto result{check("resetFences", device.resetFences(*frame.finished))}; !result)
            return result;

        const vk::SemaphoreSubmitInfo     waitInfo{
            *frame.imageAvailable, 0, vk::PipelineStageFlagBits2::eColorAttachmentOutput
        };
        const vk::SemaphoreSubmitInfo     signalInfo{
            *mRenderFinished[imageIndex], 0, vk::PipelineStageFlagBits2::eAllCommands
        };
        const vk::CommandBufferSubmitInfo commandInfo{*frame.commands};
        const vk::SubmitInfo2             submitInfo{{}, waitInfo, commandInfo, signalInfo};
        if (auto result{check("submit2", mContext.GetQueue().submit2(submitInfo, *frame.finished))}; !result)
            return result;

        mFrameIndex = (mFrameIndex + 1) % kFramesInFlight;

        const vk::PresentInfoKHR presentInfo{*mRenderFinished[imageIndex], *mSwapchain, imageIndex};
        const auto               presented{mContext.GetQueue().presentKHR(presentInfo)};
        if (presented == vk::Result::eErrorOutOfDateKHR)
            mOutdated = true;
        else if (presented != vk::Result::eSuccess && presented != vk::Result::eSuboptimalKHR)
            return make_error("presentKHR", presented);
        return {};
    }

    kxui::Result<void> Swapchain::CreateFrames()
    {
        const auto& device{mContext.GetDevice()};
        for (auto& frame : mFrames)
        {
            const vk::CommandPoolCreateInfo poolInfo{
                vk::CommandPoolCreateFlagBits::eTransient, mContext.GetQueueFamily()
            };
            auto pool{check("createCommandPool", device.createCommandPool(poolInfo))};
            if (!pool)
                return std::unexpected(pool.error());
            frame.pool = std::move(*pool);

            const vk::CommandBufferAllocateInfo commandInfo{*frame.pool, vk::CommandBufferLevel::ePrimary, 1};
            auto commands{check("allocateCommandBuffers", device.allocateCommandBuffers(commandInfo))};
            if (!commands)
                return std::unexpected(commands.error());
            frame.commands = std::move(commands->front());

            auto semaphore{check("createSemaphore", device.createSemaphore({}))};
            if (!semaphore)
                return std::unexpected(semaphore.error());
            frame.imageAvailable = std::move(*semaphore);

            auto fence{check("createFence", device.createFence({vk::FenceCreateFlagBits::eSignaled}))};
            if (!fence)
                return std::unexpected(fence.error());
            frame.finished = std::move(*fence);
        }
        return {};
    }

    kxui::Result<void> Swapchain::Recreate()
    {
        const auto& device{mContext.GetDevice()};
        const auto& physicalDevice{mContext.GetPhysicalDevice()};
        const auto& surface{mContext.GetSurface()};

        if (auto result{check("waitIdle", device.waitIdle())}; !result)
            return result;

        const auto capabilities{check("getSurfaceCapabilitiesKHR", physicalDevice.getSurfaceCapabilitiesKHR(surface))};
        if (!capabilities)
            return std::unexpected(capabilities.error());

        const auto formats{check("getSurfaceFormatsKHR", physicalDevice.getSurfaceFormatsKHR(surface))};
        if (!formats)
            return std::unexpected(formats.error());
        mSurfaceFormat = choose_surface_format(*formats);

        mWindowExtent = GetFramebufferExtent();
        mExtent = capabilities->currentExtent;
        if (mExtent.width == std::numeric_limits<uint32_t>::max())
        {
            const auto& min{capabilities->minImageExtent};
            const auto& max{capabilities->maxImageExtent};
            mExtent = vk::Extent2D{
                std::clamp(mWindowExtent.width, min.width, max.width),
                std::clamp(mWindowExtent.height, min.height, max.height)
            };
        }

        uint32_t imageCount{capabilities->minImageCount + 1};
        if (capabilities->maxImageCount)
            imageCount = std::min(imageCount, capabilities->maxImageCount);

        vk::SwapchainCreateInfoKHR createInfo{
            {}, *surface, imageCount, mSurfaceFormat.format, mSurfaceFormat.colorSpace, mExtent, 1,
            vk::ImageUsageFlagBits::eColorAttachment, vk::SharingMode::eExclusive
        };
        createInfo.preTransform = capabilities->currentTransform;
        createInfo.presentMode = vk::PresentModeKHR::eFifo;
        createInfo.clipped = vk::True;
        createInfo.oldSwapchain = *mSwapchain;

        auto swapchain{check("createSwapchainKHR", device.createSwapchainKHR(createInfo))};
        if (!swapchain)
            return std::unexpected(swapchain.error());

        mImageViews.clear();
        mRenderFinished.clear();
        mSwapchain = std::move(*swapchain);

        auto images{check("getImages", mSwapchain.getImages())};
        if (!images)
            return std::unexpected(images.error());
        mImages = std::move(*images);

        for (const auto image : mImages)
        {
            auto view{
                check("createImageView", device.createImageView({
                    {}, image, vk::ImageViewType::e2D, mSurfaceFormat.format, {}, details::kColorRange
                }))
            };
            if (!view)
                return std::unexpected(view.error());
            mImageViews.push_back(std::move(*view));

            auto semaphore{check("createSemaphore", device.createSemaphore({}))};
            if (!semaphore)
                return std::unexpected(semaphore.error());
            mRenderFinished.push_back(std::move(*semaphore));
        }

        mOutdated = false;
        return {};
    }

    kxui::Result<void> Swapchain::Record(const Frame& frame, uint32_t imageIndex, const RecordFrame& record) const
    {
        if (auto result{check("resetCommandPool", frame.pool.reset())}; !result)
            return result;
        constexpr vk::CommandBufferBeginInfo beginInfo{vk::CommandBufferUsageFlagBits::eOneTimeSubmit};
        if (auto result{check("beginCommandBuffer", frame.commands.begin(beginInfo))}; !result)
            return result;

        const vk::ImageMemoryBarrier2 toAttachment{
            vk::PipelineStageFlagBits2::eColorAttachmentOutput, {},
            vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::ImageLayout::eUndefined, vk::ImageLayout::eColorAttachmentOptimal,
            vk::QueueFamilyIgnored, vk::QueueFamilyIgnored, mImages[imageIndex], details::kColorRange
        };
        frame.commands.pipelineBarrier2({{}, {}, {}, toAttachment});

        constexpr vk::ClearColorValue     background{0.07f, 0.075f, 0.095f, 1.f};
        const vk::RenderingAttachmentInfo attachment{
            *mImageViews[imageIndex], vk::ImageLayout::eColorAttachmentOptimal, {}, {}, {},
            vk::AttachmentLoadOp::eClear, vk::AttachmentStoreOp::eStore, vk::ClearValue{background}
        };
        frame.commands.beginRendering({{}, {{0, 0}, mExtent}, 1, 0, attachment});
        auto recorded{record(*frame.commands)};
        frame.commands.endRendering();
        if (!recorded)
            return recorded;

        const vk::ImageMemoryBarrier2 toPresent{
            vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::PipelineStageFlagBits2::eNone, {},
            vk::ImageLayout::eColorAttachmentOptimal, vk::ImageLayout::ePresentSrcKHR,
            vk::QueueFamilyIgnored, vk::QueueFamilyIgnored, mImages[imageIndex], details::kColorRange
        };
        frame.commands.pipelineBarrier2({{}, {}, {}, toPresent});

        if (auto result{check("endCommandBuffer", frame.commands.end())}; !result)
            return result;
        return {};
    }

    vk::Extent2D Swapchain::GetFramebufferExtent() const
    {
        return mWindow.getFramebufferSize();
    }

    kxui::VulkanRendererInfo Swapchain::MakeRendererInfo() const
    {
        kxui::VulkanRendererInfo info;
        info.instance = *mContext.GetInstance();
        info.physicalDevice = *mContext.GetPhysicalDevice();
        info.device = *mContext.GetDevice();
        info.queueFamily = mContext.GetQueueFamily();
        info.queue = *mContext.GetQueue();
        info.framesInFlight = kFramesInFlight;
        info.colorFormat = static_cast<VkFormat>(GetFormat());
        return info;
    }

    vk::SurfaceFormatKHR Swapchain::choose_surface_format(const std::vector<vk::SurfaceFormatKHR>& available)
    {
        for (const auto wanted : {vk::Format::eB8G8R8A8Unorm, vk::Format::eR8G8B8A8Unorm})
            for (const auto& candidate : available)
                if (candidate.format == wanted && candidate.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear)
                    return candidate;

        return available.front();
    }
}
