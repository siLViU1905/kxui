#include "Window.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace vulkan_demo
{
    Window::~Window()
    {
        if (mWindowHandle)
            glfwDestroyWindow(mWindowHandle);
        if (mInitialized)
            glfwTerminate();
    }

    kxui::Result<std::unique_ptr<Window>> Window::create(int width, int height, const char* title)
    {
        std::unique_ptr<Window> window{new Window()};

        window->mInitialized = glfwInit();
        if (!window->mInitialized)
            return std::unexpected(kxui::Error{kxui::ErrorCode::PlatformFailure, "Failed to initialize GLFW"});

        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);

        window->mWindowHandle = glfwCreateWindow(width, height, title, nullptr, nullptr);
        if (!window->mWindowHandle)
            return std::unexpected(kxui::Error{kxui::ErrorCode::PlatformFailure, "Failed to create the window"});

        return window;
    }

    bool Window::IsOpen() const
    {
        return !glfwWindowShouldClose(mWindowHandle);
    }

    void Window::PollEvents() const
    {
        glfwPollEvents();
    }

    void Window::WaitForEvents(std::optional<float> timeout) const
    {
        if (timeout)
            glfwWaitEventsTimeout(*timeout);
        else
            glfwWaitEvents();
    }

    GLFWwindow* Window::GetGlfwWindow() const
    {
        return mWindowHandle;
    }
}
