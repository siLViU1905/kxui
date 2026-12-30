#include <cstdio>
#include <filesystem>
#include <format>
#include <memory>
#include <print>
#include <string_view>

#include <SDL3/SDL.h>

#include <kxui/kxui.h>
#include <kxui/backends/Sdl3Platform.h>

#include "D3d11Window.h"
#include "DemoUi.h"

namespace sdl3_d3d11
{
    struct SdlSession
    {
        SdlSession()
        {
            initialized = SDL_Init(SDL_INIT_VIDEO);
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
            SDL_CreateWindow("kxui demo (SDL3, Direct3D 11)", 1100, 760, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY)
        };
    }

    HWND get_native_window(SDL_Window* window)
    {
        return static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    }

    void wait_for_event(const kxui::Context& context)
    {
        if (context.IsAnimating())
            return;
        if (const auto timeout{context.GetWaitTimeout()})
            SDL_WaitEventTimeout(nullptr, static_cast<Sint32>(*timeout * 1000.f) + 1);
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

        const auto platform{kxui::Sdl3Platform::create(**context, window.get())};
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
                const bool isMain{SDL_GetWindowFromEvent(&event) == window.get()};
                if (event.type == SDL_EVENT_QUIT || (isMain && event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED))
                    return {};
                exposed |= isMain && event.type == SDL_EVENT_WINDOW_EXPOSED;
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
    const auto result{sdl3_d3d11::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
