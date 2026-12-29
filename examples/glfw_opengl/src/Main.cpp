#include <cstdio>
#include <filesystem>
#include <memory>
#include <print>

#include <GLFW/glfw3.h>

#include <kxui/kxui.h>
#include <kxui/backends/GlfwPlatform.h>
#include <kxui/backends/OpenGlRenderer.h>

#include "DemoUi.h"

namespace glfw_opengl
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
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        // Required on macOS.
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
        glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
        return WindowPointer{glfwCreateWindow(1100, 760, "kxui demo (GLFW, OpenGL)", nullptr, nullptr)};
    }

    void draw_frame(GLFWwindow* window, kxui::OpenGlRenderer& renderer, const kxui::DrawData& drawData)
    {
        int width{};
        int height{};
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        glClearColor(0.07f, 0.075f, 0.095f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        renderer.RenderDrawData(drawData);
        glfwSwapBuffers(window);
    }

    kxui::Result<void> run(const std::filesystem::path& assets)
    {
        const GlfwSession session;
        const auto        window{session.initialized ? create_window() : nullptr};
        if (!window)
            return std::unexpected(kxui::Error{kxui::ErrorCode::PlatformFailure, "Cannot open an OpenGL 3.3 window"});
        glfwMakeContextCurrent(window.get());
        glfwSwapInterval(1);

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::GlfwPlatform::create(**context, window.get())};
        if (!platform)
            return std::unexpected(platform.error());

        kxui::OpenGlRendererInfo info;
        info.getProcAddress = glfwGetProcAddress;
        info.makeCurrent = [&platform](kxui::ViewportId id) { glfwMakeContextCurrent((*platform)->GetWindow(id)); };
        info.swapBuffers = [&platform](kxui::ViewportId id) { glfwSwapBuffers((*platform)->GetWindow(id)); };
        const auto renderer{kxui::OpenGlRenderer::create(info)};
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
                draw_frame(window.get(), **renderer, (*context)->GetDrawData());
            exposed = false;

            (*platform)->UpdateViewports();
            (*renderer)->RenderViewports((*context)->GetViewports());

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
    const auto result{glfw_opengl::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
