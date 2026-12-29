#pragma once

#include <memory>
#include <optional>

#include <kxui/Core.h>

struct GLFWwindow;

namespace vulkan_demo
{
    class Window
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Window)
        ~Window();

        static kxui::Result<std::unique_ptr<Window>> create(int width, int height, const char* title);

        bool        IsOpen() const;
        void        PollEvents() const;
        // Without a timeout, waits until something happens.
        void        WaitForEvents(std::optional<float> timeout) const;
        GLFWwindow* GetGlfwWindow() const;

    private:
        Window() = default;

        GLFWwindow* mWindowHandle{};
        bool        mInitialized{};
    };
}
