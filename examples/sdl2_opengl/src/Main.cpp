#include <cstdio>
#include <filesystem>
#include <format>
#include <memory>
#include <print>
#include <string_view>
#include <type_traits>

// The demo has its own main function, which SDL would replace on some platforms.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_opengl.h>

#include <kxui/kxui.h>
#include <kxui/backends/OpenGlRenderer.h>
#include <kxui/backends/Sdl2Platform.h>

#include "DemoUi.h"

namespace sdl2_opengl
{
    struct SdlSession
    {
        SdlSession()
        {
            SDL_SetMainReady();
            initialized = SDL_Init(SDL_INIT_VIDEO) == 0;
        }
        ~SdlSession() { SDL_Quit(); }

        SdlSession(const SdlSession&) = delete;
        SdlSession& operator=(const SdlSession&) = delete;

        bool initialized{};
    };

    struct WindowDeleter
    {
        void operator()(SDL_Window* window) const { SDL_DestroyWindow(window); }
    };

    struct ContextDeleter
    {
        void operator()(SDL_GLContext context) const { SDL_GL_DeleteContext(context); }
    };

    using WindowPointer = std::unique_ptr<SDL_Window, WindowDeleter>;
    using ContextPointer = std::unique_ptr<std::remove_pointer_t<SDL_GLContext>, ContextDeleter>;

    std::unexpected<kxui::Error> make_error(std::string_view operation)
    {
        return std::unexpected(kxui::Error{
            kxui::ErrorCode::PlatformFailure, std::format("{} failed: {}", operation, SDL_GetError())
        });
    }

    WindowPointer create_window()
    {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        // Required on macOS.
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
        return WindowPointer{
            SDL_CreateWindow("kxui demo (SDL2, OpenGL)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1100, 760,
                             SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI)
        };
    }

    void draw_frame(SDL_Window* window, kxui::OpenGlRenderer& renderer, const kxui::DrawData& drawData)
    {
        int width{};
        int height{};
        SDL_GetWindowSizeInPixels(window, &width, &height);
        glViewport(0, 0, width, height);
        glClearColor(0.07f, 0.075f, 0.095f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        renderer.RenderDrawData(drawData);
        SDL_GL_SwapWindow(window);
    }

    void wait_for_event(const kxui::Context& context)
    {
        if (context.IsAnimating())
            return;
        if (const auto timeout{context.GetWaitTimeout()})
            SDL_WaitEventTimeout(nullptr, static_cast<int>(*timeout * 1000.f) + 1);
        else
            SDL_WaitEvent(nullptr);
    }

    kxui::Result<void> run(const std::filesystem::path& assets)
    {
        const SdlSession session;
        if (!session.initialized)
            return make_error("SDL_Init");
        const auto window{create_window()};
        if (!window)
            return make_error("SDL_CreateWindow");
        const ContextPointer glContext{SDL_GL_CreateContext(window.get())};
        if (!glContext)
            return make_error("SDL_GL_CreateContext");
        SDL_GL_SetSwapInterval(1);

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::Sdl2Platform::create(**context, window.get())};
        if (!platform)
            return std::unexpected(platform.error());

        kxui::OpenGlRendererInfo info;
        info.getProcAddress = [](const char* name)
        {
            return reinterpret_cast<kxui::GlFunction>(SDL_GL_GetProcAddress(name));
        };
        // SDL can use one context for every window. Only the main one waits for the display.
        info.makeCurrent = [&platform, &glContext](kxui::ViewportId id)
        {
            SDL_GL_MakeCurrent((*platform)->GetWindow(id), glContext.get());
            SDL_GL_SetSwapInterval(id == kxui::ViewportId::Main ? 1 : 0);
        };
        info.swapBuffers = [&platform](kxui::ViewportId id) { SDL_GL_SwapWindow((*platform)->GetWindow(id)); };
        const auto renderer{kxui::OpenGlRenderer::create(info)};
        if (!renderer)
            return std::unexpected(renderer.error());

        const auto image{
            (*renderer)->CreateTexture(demo::DemoUi::make_image_pixels(), demo::DemoUi::kImageWidth, demo::DemoUi::kImageHeight)
        };
        if (!image)
            return std::unexpected(image.error());

        const demo::DemoUi ui{**context, *image, assets.parent_path() / "dock_layout.txt"};

        while (true)
        {
            bool exposed{};
            for (SDL_Event event; SDL_PollEvent(&event);)
            {
                (*platform)->ProcessEvent(event);
                // SDL2 leaves the text of these events to the application.
                if (event.type == SDL_DROPFILE || event.type == SDL_DROPTEXT)
                    SDL_free(event.drop.file);
                const bool isMain{
                    event.type == SDL_WINDOWEVENT && event.window.windowID == SDL_GetWindowID(window.get())
                };
                if (event.type == SDL_QUIT || (isMain && event.window.event == SDL_WINDOWEVENT_CLOSE))
                    return {};
                exposed |= isMain && event.window.event == SDL_WINDOWEVENT_EXPOSED;
            }

            (*platform)->NewFrame();
            if ((*context)->Update() || exposed)
                draw_frame(window.get(), **renderer, (*context)->GetDrawData());

            (*platform)->UpdateViewports();
            (*renderer)->RenderViewports((*context)->GetViewports());
            wait_for_event(**context);
        }
    }
}

int main(int argc, char** argv)
{
    const auto executable{std::filesystem::path{argc > 0 ? argv[0] : ""}};
    const auto result{sdl2_opengl::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
