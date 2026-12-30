#pragma once

#include <memory>

#include <kxui/backends/OpenGlRenderer.h>

#include "Win32Window.h"

namespace win32_opengl
{
    // One OpenGL 3.3 context for every window of the application.
    class WglContext
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(WglContext)
        ~WglContext();

        // Makes the context current for the window.
        static kxui::Result<std::unique_ptr<WglContext>> create(HWND window);

        void MakeCurrent(HWND window, bool waitForDisplay) const;

        static void             swap_buffers(HWND window);
        static kxui::GlFunction get_function(const char* name);

    private:
        using SwapInterval = BOOL(WINAPI*)(int interval);

        WglContext();

        HGLRC        mContext;
        // Null when the driver cannot change it.
        SwapInterval mSwapInterval;
    };
}
