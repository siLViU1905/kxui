#include <cstdio>
#include <filesystem>
#include <memory>
#include <print>

#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <kxui/kxui.h>
#include <kxui/backends/GlfwPlatform.h>

#include "D3d11Window.h"
#include "DemoUi.h"

namespace glfw_d3d11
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
        // Direct3D brings its own swapchain.
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
        return WindowPointer{glfwCreateWindow(1100, 760, "kxui demo (GLFW, Direct3D 11)", nullptr, nullptr)};
    }

    HWND get_native_window(GLFWwindow* window)
    {
        return glfwGetWin32Window(window);
    }

    kxui::Result<void> run(const std::filesystem::path& assets)
    {
        const GlfwSession session;
        const auto        window{session.initialized ? create_window() : nullptr};
        if (!window)
            return std::unexpected(kxui::Error{kxui::ErrorCode::PlatformFailure, "Cannot open a window"});

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::GlfwPlatform::create(**context, window.get())};
        if (!platform)
            return std::unexpected(platform.error());

        const auto device{d3d11_support::D3d11Window::create(get_native_window(window.get()))};
        if (!device)
            return std::unexpected(device.error());

        kxui::D3d11RendererInfo info;
        info.getWindow = [&platform](kxui::ViewportId id) -> void*
        {
            auto* viewport{(*platform)->GetWindow(id)};
            return viewport ? get_native_window(viewport) : nullptr;
        };
        const auto renderer{(*device)->CreateRenderer(info)};
        if (!renderer)
            return std::unexpected(renderer.error());

        const auto image{
            (*renderer)->CreateTexture(demo::DemoUi::make_image_pixels(), demo::DemoUi::kImageWidth, demo::DemoUi::kImageHeight)
        };
        if (!image)
            return std::unexpected(image.error());

        const demo::DemoUi ui{**context, *image, assets.parent_path() / "dock_layout.txt"};

        bool exposed{};
        glfwSetWindowUserPointer(window.get(), &exposed);
        glfwSetWindowRefreshCallback(window.get(), [](GLFWwindow* handle)
        {
            *static_cast<bool*>(glfwGetWindowUserPointer(handle)) = true;
        });

        while (!glfwWindowShouldClose(window.get()))
        {
            (*platform)->NewFrame();
            if ((*context)->Update() || exposed)
            {
                if (auto drawn{(*device)->Draw(**renderer, (*context)->GetDrawData())}; !drawn)
                    return drawn;
            }
            exposed = false;

            (*platform)->UpdateViewports();
            if (auto drawn{(*renderer)->RenderViewports((*context)->GetViewports())}; !drawn)
                return drawn;

            if ((*context)->IsAnimating())
                glfwPollEvents();
            else if (const auto timeout{(*context)->GetWaitTimeout()})
                glfwWaitEventsTimeout(*timeout);
            else
                glfwWaitEvents();
        }
        return {};
    }
}

int main(int argc, char** argv)
{
    const auto executable{std::filesystem::path{argc > 0 ? argv[0] : ""}};
    const auto result{glfw_d3d11::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
