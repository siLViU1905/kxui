#pragma once

#include <memory>

#include <kxui/Core.h>

struct GLFWwindow;

namespace basic
{
    class Window
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Window)
        ~Window();

        static kxui::Result<std::unique_ptr<Window>> create(int width, int height, const char* title);

        bool        IsOpen() const;
        void        PollEvents() const;
        void        WaitForEvents() const;
        GLFWwindow* GetGlfwWindow() const;

    private:
        Window() = default;

        GLFWwindow* mWindowHandle{};
        bool        mInitialized{};
    };
}
