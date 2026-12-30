#pragma once

#include <memory>
#include <optional>
#include <string_view>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <kxui/Core.h>

namespace win32_support
{
    // Describes the last error of the Windows API.
    std::unexpected<kxui::Error> make_error(std::string_view operation);

    class Win32Window
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Win32Window)
        ~Win32Window();

        // The size is the one of the content, in logical units.
        static kxui::Result<std::unique_ptr<Win32Window>> create(std::wstring_view title, int width, int height);

        HWND GetHandle() const;
        // In pixels.
        SIZE GetSize() const;

        // Handles all waiting messages. Returns false once the user has closed the window.
        bool ProcessMessages();
        // True once after a part of the window has to be drawn again.
        bool TakeExposed();

        // Waits for the next message, at most for the given number of seconds.
        static void wait_for_message(std::optional<float> timeout);

    private:
        Win32Window();

        std::optional<LRESULT> HandleMessage(UINT message, LPARAM lParam);

        static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

        HWND mWindow;
        bool mClosed;
        bool mExposed;
    };
}
