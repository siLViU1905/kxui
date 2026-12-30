#include <cstdio>
#include <filesystem>
#include <memory>
#include <print>

#include <kxui/kxui.h>
#include <kxui/backends/VulkanRenderer.h>
#include <kxui/backends/Win32Platform.h>

#include "DemoUi.h"
#include "Swapchain.h"
#include "VulkanContext.h"
#include "Win32Window.h"

// Needs windows.h before it.
#include <vulkan/vulkan_win32.h>

namespace win32_vulkan
{
    kxui::Result<VkSurfaceKHR> create_surface(VkInstance instance, HWND window)
    {
        VkWin32SurfaceCreateInfoKHR info{};
        info.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
        info.hinstance = GetModuleHandleW(nullptr);
        info.hwnd = window;

        VkSurfaceKHR surface{};
        const auto   result{static_cast<vk::Result>(vkCreateWin32SurfaceKHR(instance, &info, nullptr, &surface))};
        if (result != vk::Result::eSuccess)
            return vulkan_support::make_error("vkCreateWin32SurfaceKHR", result);
        return surface;
    }

    void wait_for_event(const kxui::Context& context, const kxui::VulkanRenderer& renderer)
    {
        if (!context.IsAnimating() && !renderer.NeedsViewportRedraw())
            win32_support::Win32Window::wait_for_message(context.GetWaitTimeout());
    }

    kxui::Result<void> run(const std::filesystem::path& assets)
    {
        const auto window{win32_support::Win32Window::create(L"kxui demo (Win32, Vulkan)", 1100, 760)};
        if (!window)
            return std::unexpected(window.error());

        const vulkan_support::WindowHooks hooks{
            .instanceExtensions = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME},
            .createSurface = [&window](VkInstance instance) { return create_surface(instance, (*window)->GetHandle()); },
            .getFramebufferSize = [&window]
            {
                const auto [width, height]{(*window)->GetSize()};
                return vk::Extent2D{static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
            }
        };
        const auto vulkan{vulkan_support::VulkanContext::create(hooks)};
        if (!vulkan)
            return std::unexpected(vulkan.error());

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::Win32Platform::create(**context, (*window)->GetHandle())};
        if (!platform)
            return std::unexpected(platform.error());

        // Declared before the swapchain, whose destructor waits for the device before the renderer goes away.
        std::unique_ptr<kxui::VulkanRenderer> renderer;

        const auto swapchain{vulkan_support::Swapchain::create(hooks, **vulkan)};
        if (!swapchain)
            return std::unexpected(swapchain.error());

        auto info{(*swapchain)->MakeRendererInfo()};
        info.createSurface = [&platform, instance = info.instance](kxui::ViewportId id)
        {
            return create_surface(instance, (*platform)->GetWindow(id));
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

        while ((*window)->ProcessMessages())
        {
            (*platform)->NewFrame();
            if ((*context)->Update() || (*window)->TakeExposed() || (*swapchain)->NeedsRedraw())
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

            wait_for_event(**context, *renderer);
        }
        return {};
    }
}

int main(int argc, char** argv)
{
    const auto executable{std::filesystem::path{argc > 0 ? argv[0] : ""}};
    const auto result{win32_vulkan::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
