#include <cstdio>
#include <filesystem>
#include <format>
#include <memory>
#include <print>
#include <string_view>
#include <vector>

#include <kxui/kxui.h>
#include <kxui/backends/Sdl2Platform.h>
#include <kxui/backends/VulkanRenderer.h>

// The demo has its own main function, which SDL would replace on some platforms.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_vulkan.h>

#include "DemoUi.h"
#include "Swapchain.h"
#include "VulkanContext.h"

namespace sdl2_vulkan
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
            SDL_CreateWindow("kxui demo (SDL2, Vulkan)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1100, 760,
                             SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI)
        };
    }

    std::vector<const char*> get_instance_extensions(SDL_Window* window)
    {
        unsigned int count{};
        SDL_Vulkan_GetInstanceExtensions(window, &count, nullptr);
        std::vector<const char*> names(count);
        SDL_Vulkan_GetInstanceExtensions(window, &count, names.data());
        return names;
    }

    kxui::Result<VkSurfaceKHR> create_surface(VkInstance instance, SDL_Window* window)
    {
        VkSurfaceKHR surface{};
        if (!SDL_Vulkan_CreateSurface(window, instance, &surface))
            return make_error("SDL_Vulkan_CreateSurface");
        return surface;
    }

    vk::Extent2D get_framebuffer_size(SDL_Window* window)
    {
        int width{};
        int height{};
        SDL_GetWindowSizeInPixels(window, &width, &height);
        return {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
    }

    void wait_for_event(const kxui::Context& context, const kxui::VulkanRenderer& renderer)
    {
        if (context.IsAnimating() || renderer.NeedsViewportRedraw())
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

        const vulkan_support::WindowHooks hooks{
            .instanceExtensions = get_instance_extensions(window.get()),
            .createSurface = [&window](VkInstance instance) { return create_surface(instance, window.get()); },
            .getFramebufferSize = [&window] { return get_framebuffer_size(window.get()); }
        };
        const auto vulkan{vulkan_support::VulkanContext::create(hooks)};
        if (!vulkan)
            return std::unexpected(vulkan.error());

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::Sdl2Platform::create(**context, window.get())};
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

        while (true)
        {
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
            }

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
    }
}

int main(int argc, char** argv)
{
    const auto executable{std::filesystem::path{argc > 0 ? argv[0] : ""}};
    const auto result{sdl2_vulkan::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
