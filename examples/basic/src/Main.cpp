#include <cstdio>
#include <filesystem>
#include <format>
#include <memory>
#include <print>

#include <kxui/kxui.h>
#include <kxui/backends/GlfwPlatform.h>
#include <kxui/backends/VulkanRenderer.h>

#include "Swapchain.h"
#include "VulkanContext.h"
#include "Window.h"

namespace basic
{
    std::unique_ptr<kxui::Widget> build_ui()
    {
        kxui::Label* counter{};

        auto card{
            kxui::column()
            .Padding(24.f)
            .Spacing(16.f)
            .AlignItems(kxui::Align::Center)
            .Background({32, 35, 46}, 12.f)
            .Child(kxui::label("Hello from kxui").FontSize(28.f))
            .Child(kxui::label("Clicked 0 times").Bind(counter))
        };

        // Copied into both handlers. The label lives in the same tree as the buttons, so the pointer stays valid.
        const auto count{std::make_shared<int>(0)};
        const auto setCount{[counter, count](int value)
        {
            *count = value;
            counter->SetText(std::format("Clicked {} {}", value, value == 1 ? "time" : "times"));
        }};

        card.Child(kxui::row()
            .Spacing(12.f)
            .Child(kxui::button("Click me").OnClick([setCount, count] { setCount(*count + 1); }))
            .Child(kxui::button("Reset").OnClick([setCount] { setCount(0); })));

        return kxui::column()
            .AlignItems(kxui::Align::Center)
            .JustifyItems(kxui::Justify::Center)
            .Child(std::move(card))
            .Build();
    }

    kxui::Result<void> run(const std::filesystem::path& assets)
    {
        const auto window{Window::create(800, 500, "kxui basic")};
        if (!window)
            return std::unexpected(window.error());

        const auto vulkan{VulkanContext::create(**window)};
        if (!vulkan)
            return std::unexpected(vulkan.error());

        const auto context{kxui::Context::create({.fontPath = assets / "Inter-Regular.ttf"})};
        if (!context)
            return std::unexpected(context.error());

        const auto platform{kxui::GlfwPlatform::create(**context, (*window)->GetGlfwWindow())};
        if (!platform)
            return std::unexpected(platform.error());

        // Declared before the swapchain, whose destructor waits for the device before the renderer goes away.
        std::unique_ptr<kxui::VulkanRenderer> renderer;

        const auto swapchain{Swapchain::create(**window, **vulkan)};
        if (!swapchain)
            return std::unexpected(swapchain.error());

        kxui::VulkanRendererInfo info;
        info.physicalDevice = *(*vulkan)->GetPhysicalDevice();
        info.device = *(*vulkan)->GetDevice();
        info.queueFamily = (*vulkan)->GetQueueFamily();
        info.queue = *(*vulkan)->GetQueue();
        info.framesInFlight = Swapchain::kFramesInFlight;
        info.colorFormat = static_cast<VkFormat>((*swapchain)->GetFormat());
        auto created{kxui::VulkanRenderer::create(info)};
        if (!created)
            return std::unexpected(created.error());
        renderer = std::move(*created);

        (*context)->SetRoot(build_ui());

        while ((*window)->IsOpen())
        {
            (*platform)->NewFrame();
            const bool changed{(*context)->Update()};

            if (changed || (*swapchain)->NeedsRedraw())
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

            (*window)->WaitForEvents();
        }
        return {};
    }
}

int main(int argc, char** argv)
{
    const auto executable{std::filesystem::path{argc > 0 ? argv[0] : ""}};
    const auto result{basic::run(executable.parent_path() / "assets")};
    if (!result)
    {
        std::println(stderr, "{}", result.error().message);
        return 1;
    }
    return 0;
}
