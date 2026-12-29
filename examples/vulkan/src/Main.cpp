#include <cstdio>
#include <filesystem>
#include <memory>
#include <print>

#include <kxui/kxui.h>
#include <kxui/backends/GlfwPlatform.h>
#include <kxui/backends/VulkanRenderer.h>

// Declares its Vulkan functions only when the Vulkan headers come first.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "DemoUi.h"
#include "Swapchain.h"
#include "VulkanContext.h"
#include "Window.h"

namespace vulkan_demo
{
    kxui::Result<void> run(const std::filesystem::path& assets)
    {
        const auto window{Window::create(1100, 760, "kxui demo (Vulkan)")};
        if (!window)
            return std::unexpected(window.error());

        const auto vulkan{VulkanContext::create(**window)};
        if (!vulkan)
            return std::unexpected(vulkan.error());

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::GlfwPlatform::create(**context, (*window)->GetGlfwWindow())};
        if (!platform)
            return std::unexpected(platform.error());

        // Declared before the swapchain, whose destructor waits for the device before the renderer goes away.
        std::unique_ptr<kxui::VulkanRenderer> renderer;

        const auto swapchain{Swapchain::create(**window, **vulkan)};
        if (!swapchain)
            return std::unexpected(swapchain.error());

        kxui::VulkanRendererInfo info;
        info.physicalDevice = *(*vulkan)->GetPhysicalDevice();
        info.device = *(*vulkan)->GetDevice();
        info.queueFamily = (*vulkan)->GetQueueFamily();
        info.queue = *(*vulkan)->GetQueue();
        info.framesInFlight = Swapchain::kFramesInFlight;
        info.colorFormat = static_cast<VkFormat>((*swapchain)->GetFormat());
        info.instance = *(*vulkan)->GetInstance();
        info.createSurface = [&platform, &info](kxui::ViewportId viewport) -> kxui::Result<VkSurfaceKHR>
        {
            VkSurfaceKHR surface{};
            const auto   result{glfwCreateWindowSurface(info.instance, (*platform)->GetWindow(viewport), nullptr, &surface)};
            if (result != VK_SUCCESS)
                return make_error("glfwCreateWindowSurface", static_cast<vk::Result>(result));
            return surface;
        };
        auto created{kxui::VulkanRenderer::create(info)};
        if (!created)
            return std::unexpected(created.error());
        renderer = std::move(*created);

        const auto image{
            renderer->CreateTexture(demo::DemoUi::make_image_pixels(), demo::DemoUi::kImageWidth, demo::DemoUi::kImageHeight)
        };
        if (!image)
            return std::unexpected(image.error());

        const demo::DemoUi ui{**context, *image, assets.parent_path() / "dock_layout.txt"};

        while ((*window)->IsOpen())
        {
            (*platform)->NewFrame();
            const bool changed{(*context)->Update()};

            if (changed || (*swapchain)->NeedsRedraw())
            {
                const auto drawn{
                    (*swapchain)->DrawFrame([&](vk::CommandBuffer commands)
                    {
                        return renderer->RenderDrawData((*context)->GetDrawData(), commands);
                    })
                };
                if (!drawn)
                    return drawn;
            }

            (*platform)->UpdateViewports();
            if (const auto drawn{renderer->RenderViewports((*context)->GetViewports())}; !drawn)
                return drawn;

            if ((*context)->IsAnimating() || renderer->NeedsViewportRedraw())
                (*window)->PollEvents();
            else
                (*window)->WaitForEvents((*context)->GetWaitTimeout());
        }
        return {};
    }
}

int main(int argc, char** argv)
{
    const auto executable{std::filesystem::path{argc > 0 ? argv[0] : ""}};
    const auto result{vulkan_demo::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
