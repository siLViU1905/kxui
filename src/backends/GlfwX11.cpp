#include "GlfwX11.h"

#if defined(__unix__) && !defined(__APPLE__)

#include <dlfcn.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

// Declared here instead of including glfw3native.h, which would need the X11 headers. They are weak because GLFW can be
// built without X11.
extern "C"
{
    __attribute__((weak)) void*         glfwGetX11Display();
    __attribute__((weak)) unsigned long glfwGetX11Window(GLFWwindow* window);
}

namespace kxui::details
{
    void prevent_focus_on_map(GLFWwindow* window)
    {
        if (glfwGetPlatform() != GLFW_PLATFORM_X11 || !glfwGetX11Display || !glfwGetX11Window)
            return;

        using InternAtom = unsigned long (*)(void* display, const char* name, int onlyIfExists);
        using ChangeProperty = int (*)(void* display, unsigned long window, unsigned long property, unsigned long type,
                                       int format, int mode, const unsigned char* data, int count);

        // GLFW has already loaded the library, so this only looks it up.
        static void* const library{dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL)};
        if (!library)
            return;
        static const auto internAtom{reinterpret_cast<InternAtom>(dlsym(library, "XInternAtom"))};
        static const auto changeProperty{reinterpret_cast<ChangeProperty>(dlsym(library, "XChangeProperty"))};
        if (!internAtom || !changeProperty)
            return;

        constexpr unsigned long kCardinalType{6};
        constexpr int           kFormat{32};
        constexpr int           kReplace{0};
        // The specification reserves the time 0 for windows that do not want the focus when they appear.
        constexpr unsigned long kNoFocusTime{0};
        auto*                   display{glfwGetX11Display()};
        changeProperty(display, glfwGetX11Window(window), internAtom(display, "_NET_WM_USER_TIME", 0), kCardinalType, kFormat,
                       kReplace, reinterpret_cast<const unsigned char*>(&kNoFocusTime), 1);
    }
}

#else

namespace kxui::details
{
    void prevent_focus_on_map(GLFWwindow* window)
    {
    }
}

#endif
