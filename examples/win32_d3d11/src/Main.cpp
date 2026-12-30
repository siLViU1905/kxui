#include <cstdio>
#include <filesystem>
#include <print>

#include <kxui/kxui.h>
#include <kxui/backends/Win32Platform.h>

#include "D3d11Window.h"
#include "DemoUi.h"
#include "Win32Window.h"

namespace win32_d3d11
{
    void wait_for_event(const kxui::Context& context)
    {
        if (!context.IsAnimating())
            win32_support::Win32Window::wait_for_message(context.GetWaitTimeout());
    }

    kxui::Result<void> run(const std::filesystem::path& assets)
    {
        const auto window{win32_support::Win32Window::create(L"kxui demo (Win32, Direct3D 11)", 1100, 760)};
        if (!window)
            return std::unexpected(window.error());

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::Win32Platform::create(**context, (*window)->GetHandle())};
        if (!platform)
            return std::unexpected(platform.error());

        const auto device{d3d11_support::D3d11Window::create((*window)->GetHandle())};
        if (!device)
            return std::unexpected(device.error());

        kxui::D3d11RendererInfo info;
        info.getWindow = [&platform](kxui::ViewportId id) -> void* { return (*platform)->GetWindow(id); };
        const auto renderer{(*device)->CreateRenderer(info)};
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
            {
                if (auto drawn{(*device)->Draw(**renderer, (*context)->GetDrawData())}; !drawn)
                    return drawn;
            }

            (*platform)->UpdateViewports();
            if (auto drawn{(*renderer)->RenderViewports((*context)->GetViewports())}; !drawn)
                return drawn;
            wait_for_event(**context);
        }
        return {};
    }
}

int main(int argc, char** argv)
{
    const auto executable{std::filesystem::path{argc > 0 ? argv[0] : ""}};
    const auto result{win32_d3d11::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
