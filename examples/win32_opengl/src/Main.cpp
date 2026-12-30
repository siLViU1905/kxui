#include <cstdio>
#include <filesystem>
#include <print>

#include <kxui/kxui.h>
#include <kxui/backends/OpenGlRenderer.h>
#include <kxui/backends/Win32Platform.h>

#include "DemoUi.h"
#include "WglContext.h"
#include "Win32Window.h"

// Needs windows.h before it.
#include <GL/gl.h>

namespace win32_opengl
{
    void draw_frame(const win32_support::Win32Window& window, kxui::OpenGlRenderer& renderer, const kxui::DrawData& drawData)
    {
        const auto [width, height]{window.GetSize()};
        glViewport(0, 0, width, height);
        glClearColor(0.07f, 0.075f, 0.095f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        renderer.RenderDrawData(drawData);
        WglContext::swap_buffers(window.GetHandle());
    }

    void wait_for_event(const kxui::Context& context)
    {
        if (!context.IsAnimating())
            win32_support::Win32Window::wait_for_message(context.GetWaitTimeout());
    }

    kxui::Result<void> run(const std::filesystem::path& assets)
    {
        const auto window{win32_support::Win32Window::create(L"kxui demo (Win32, OpenGL)", 1100, 760)};
        if (!window)
            return std::unexpected(window.error());

        const auto glContext{WglContext::create((*window)->GetHandle())};
        if (!glContext)
            return std::unexpected(glContext.error());

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::Win32Platform::create(**context, (*window)->GetHandle())};
        if (!platform)
            return std::unexpected(platform.error());

        kxui::OpenGlRendererInfo info;
        info.getProcAddress = WglContext::get_function;
        // Only the main window waits for the display.
        info.makeCurrent = [&platform, &glContext](kxui::ViewportId id)
        {
            (*glContext)->MakeCurrent((*platform)->GetWindow(id), id == kxui::ViewportId::Main);
        };
        info.swapBuffers = [&platform](kxui::ViewportId id) { WglContext::swap_buffers((*platform)->GetWindow(id)); };
        const auto renderer{kxui::OpenGlRenderer::create(info)};
        if (!renderer)
            return std::unexpected(renderer.error());

        const auto image{
            (*renderer)->CreateTexture(demo::DemoUi::make_image_pixels(), demo::DemoUi::kImageWidth, demo::DemoUi::kImageHeight)
        };
        if (!image)
            return std::unexpected(image.error());

        const demo::DemoUi ui{**context, *image, assets.parent_path() / "dock_layout.txt"};

        while ((*window)->ProcessMessages())
        {
            (*platform)->NewFrame();
            if ((*context)->Update() || (*window)->TakeExposed())
                draw_frame(**window, **renderer, (*context)->GetDrawData());

            (*platform)->UpdateViewports();
            (*renderer)->RenderViewports((*context)->GetViewports());
            wait_for_event(**context);
        }
        return {};
    }
}

int main(int argc, char** argv)
{
    const auto executable{std::filesystem::path{argc > 0 ? argv[0] : ""}};
    const auto result{win32_opengl::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
