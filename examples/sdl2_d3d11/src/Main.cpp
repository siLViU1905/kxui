#include <cstdio>
#include <filesystem>
#include <format>
#include <memory>
#include <print>
#include <string_view>

// The demo has its own main function, which SDL would replace on some platforms.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_syswm.h>

#include <kxui/kxui.h>
#include <kxui/backends/Sdl2Platform.h>

#include "D3d11Window.h"
#include "DemoUi.h"

namespace sdl2_d3d11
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

    using WindowPointer = std::unique_ptr<SDL_Window, WindowDeleter>;

    std::unexpected<kxui::Error> make_error(std::string_view operation)
    {
        return std::unexpected(kxui::Error{
            kxui::ErrorCode::PlatformFailure, std::format("{} failed: {}", operation, SDL_GetError())
        });
    }

    WindowPointer create_window()
    {
        return WindowPointer{
            SDL_CreateWindow("kxui demo (SDL2, Direct3D 11)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1100, 760,
                             SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI)
        };
    }

    HWND get_native_window(SDL_Window* window)
    {
        SDL_SysWMinfo info;
        SDL_VERSION(&info.version);
        return SDL_GetWindowWMInfo(window, &info) ? info.info.win.window : nullptr;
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

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::Sdl2Platform::create(**context, window.get())};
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
            {
                if (auto drawn{(*device)->Draw(**renderer, (*context)->GetDrawData())}; !drawn)
                    return drawn;
            }

            (*platform)->UpdateViewports();
            if (auto drawn{(*renderer)->RenderViewports((*context)->GetViewports())}; !drawn)
                return drawn;
            wait_for_event(**context);
        }
    }
}

int main(int argc, char** argv)
{
    const auto executable{std::filesystem::path{argc > 0 ? argv[0] : ""}};
    const auto result{sdl2_d3d11::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
