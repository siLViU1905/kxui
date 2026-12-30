#include "Win32Window.h"

#include <format>
#include <string>
#include <utility>

namespace win32_support
{
    namespace details
    {
        constexpr std::wstring_view kClassName{L"kxui_demo"};
    }

    std::unexpected<kxui::Error> make_error(std::string_view operation)
    {
        return std::unexpected(kxui::Error{
            kxui::ErrorCode::PlatformFailure, std::format("{} failed: error {}", operation, GetLastError())
        });
    }

    Win32Window::Win32Window() : mWindow(nullptr), mClosed(false), mExposed(false)
    {
    }

    Win32Window::~Win32Window()
    {
        if (mWindow)
            DestroyWindow(mWindow);
        UnregisterClassW(details::kClassName.data(), GetModuleHandleW(nullptr));
    }

    kxui::Result<std::unique_ptr<Win32Window>> Win32Window::create(std::wstring_view title, int width, int height)
    {
        // Without this, Windows stretches the window on scaled displays. An application can also declare it in its manifest.
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

        auto* const instance{GetModuleHandleW(nullptr)};
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        // OpenGL needs a device context that stays the same.
        windowClass.style = CS_OWNDC;
        windowClass.lpfnWndProc = procedure;
        windowClass.hInstance = instance;
        windowClass.lpszClassName = details::kClassName.data();
        if (!RegisterClassExW(&windowClass))
            return make_error("RegisterClassExW");

        std::unique_ptr<Win32Window> window{new Win32Window()};
        constexpr DWORD              kStyle{WS_OVERLAPPEDWINDOW};
        if (!CreateWindowExW(0, windowClass.lpszClassName, std::wstring{title}.c_str(), kStyle, CW_USEDEFAULT, CW_USEDEFAULT,
                             width, height, nullptr, nullptr, instance, window.get()))
            return make_error("CreateWindowExW");

        // The scale is only known once the window is on a monitor.
        const UINT dpi{GetDpiForWindow(window->mWindow)};
        const auto scale{[dpi](int value) { return MulDiv(value, static_cast<int>(dpi), USER_DEFAULT_SCREEN_DPI); }};
        RECT       frame{0, 0, scale(width), scale(height)};
        AdjustWindowRectExForDpi(&frame, kStyle, FALSE, 0, dpi);
        SetWindowPos(window->mWindow, nullptr, 0, 0, frame.right - frame.left, frame.bottom - frame.top,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        ShowWindow(window->mWindow, SW_SHOW);
        return window;
    }

    HWND Win32Window::GetHandle() const
    {
        return mWindow;
    }

    SIZE Win32Window::GetSize() const
    {
        RECT area{};
        GetClientRect(mWindow, &area);
        return {area.right, area.bottom};
    }

    bool Win32Window::ProcessMessages()
    {
        for (MSG message; PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE);)
        {
            if (message.message == WM_QUIT)
                mClosed = true;
            // Turns keys into text.
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        return !mClosed;
    }

    bool Win32Window::TakeExposed()
    {
        return std::exchange(mExposed, false);
    }

    void Win32Window::wait_for_message(std::optional<float> timeout)
    {
        const DWORD milliseconds{timeout ? static_cast<DWORD>(*timeout * 1000.f) + 1 : INFINITE};
        MsgWaitForMultipleObjectsEx(0, nullptr, milliseconds, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }

    std::optional<LRESULT> Win32Window::HandleMessage(UINT message, LPARAM lParam)
    {
        switch (message)
        {
            case WM_CLOSE:
                // The window has to stay until the renderer is gone.
                mClosed = true;
                return 0;
            case WM_PAINT:
                mExposed = true;
                return std::nullopt;
            case WM_DPICHANGED:
            {
                // Keeps the logical size when the window moves to a monitor with another scale.
                const auto& area{*reinterpret_cast<const RECT*>(lParam)};
                SetWindowPos(mWindow, nullptr, area.left, area.top, area.right - area.left, area.bottom - area.top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
                return 0;
            }
            default:
                return std::nullopt;
        }
    }

    LRESULT CALLBACK Win32Window::procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_NCCREATE)
        {
            auto* created{static_cast<Win32Window*>(reinterpret_cast<const CREATESTRUCTW*>(lParam)->lpCreateParams)};
            created->mWindow = window;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(created));
        }

        auto* self{reinterpret_cast<Win32Window*>(GetWindowLongPtrW(window, GWLP_USERDATA))};
        if (const auto result{self ? self->HandleMessage(message, lParam) : std::nullopt})
            return *result;
        return DefWindowProcW(window, message, wParam, lParam);
    }
}
