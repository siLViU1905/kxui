#include <cstdio>
#include <filesystem>
#include <memory>
#include <print>
#include <vector>

#include <kxui/kxui.h>
#include <kxui/backends/GlfwPlatform.h>
#include <kxui/backends/VulkanRenderer.h>

// Declares its Vulkan functions only when the Vulkan headers come first.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "DemoUi.h"
#include "Swapchain.h"
#include "VulkanContext.h"

namespace glfw_vulkan
{
    struct GlfwSession
    {
        GlfwSession() : initialized(glfwInit() == GLFW_TRUE) {}
        ~GlfwSession() { glfwTerminate(); }

        GlfwSession(const GlfwSession&) = delete;
        GlfwSession& operator=(const GlfwSession&) = delete;

        bool initialized{};
    };

    struct WindowDeleter
    {
        void operator()(GLFWwindow* window) const { glfwDestroyWindow(window); }
    };

    using WindowPointer = std::unique_ptr<GLFWwindow, WindowDeleter>;

    WindowPointer create_window()
    {
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
        return WindowPointer{glfwCreateWindow(1100, 760, "kxui demo (GLFW, Vulkan)", nullptr, nullptr)};
    }

    std::vector<const char*> get_instance_extensions()
    {
        uint32_t     count{};
        const char** names{glfwGetRequiredInstanceExtensions(&count)};
        return names ? std::vector<const char*>(names, names + count) : std::vector<const char*>{};
    }

    kxui::Result<VkSurfaceKHR> create_surface(VkInstance instance, GLFWwindow* window)
    {
        VkSurfaceKHR surface{};
        const auto   result{glfwCreateWindowSurface(instance, window, nullptr, &surface)};
        if (result != VK_SUCCESS)
            return vulkan_support::make_error("glfwCreateWindowSurface", static_cast<vk::Result>(result));
        return surface;
    }

    vk::Extent2D get_framebuffer_size(GLFWwindow* window)
    {
        int width{};
        int height{};
        glfwGetFramebufferSize(window, &width, &height);
        return {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
    }

    void wait_for_event(const kxui::Context& context, const kxui::VulkanRenderer& renderer)
    {
        if (context.IsAnimating() || renderer.NeedsViewportRedraw())
            glfwPollEvents();
        else if (const auto timeout{context.GetWaitTimeout()})
            glfwWaitEventsTimeout(*timeout);
        else
            glfwWaitEvents();
    }

    kxui::Result<void> run(const std::filesystem::path& assets)
    {
        const GlfwSession session;
        const auto        window{session.initialized ? create_window() : nullptr};
        if (!window)
            return std::unexpected(kxui::Error{kxui::ErrorCode::PlatformFailure, "Cannot open a window"});

        const vulkan_support::WindowHooks hooks{
            .instanceExtensions = get_instance_extensions(),
            .createSurface = [&window](VkInstance instance) { return create_surface(instance, window.get()); },
            .getFramebufferSize = [&window] { return get_framebuffer_size(window.get()); }
        };
        const auto vulkan{vulkan_support::VulkanContext::create(hooks)};
        if (!vulkan)
            return std::unexpected(vulkan.error());

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::GlfwPlatform::create(**context, window.get())};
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

        while (!glfwWindowShouldClose(window.get()))
        {
            (*platform)->NewFrame();
            if ((*context)->Update() || (*swapchain)->NeedsRedraw())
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
    const auto result{glfw_vulkan::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
