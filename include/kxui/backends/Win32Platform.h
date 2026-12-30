#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>

#include "kxui/Context.h"

// The types behind HWND and HCURSOR. An application that includes windows.h passes those directly.
struct HWND__;
struct HICON__;

namespace kxui
{
    struct Win32PlatformOptions
    {
        // When false, the host forwards the messages of its window to HandleMessage.
        bool installProcedure{true};
        // Lets content leave the main window.
        bool viewports{true};
    };

    // Works with a window that the host created with CreateWindowExW, on the same thread. The message loop has to call
    // TranslateMessage, or no text arrives. Sharp text on scaled displays needs a process that is DPI aware.
    // Must be destroyed before the window and the Context.
    class Win32Platform
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Win32Platform)
        ~Win32Platform();

        static Result<std::unique_ptr<Win32Platform>> create(Context& context, HWND__* window,
                                                             const Win32PlatformOptions& options = {});

        // Takes the arguments of a window procedure. When it returns a value, the window procedure has to return it too,
        // and must not handle the message any further. Messages of unrelated windows are ignored.
        std::optional<intptr_t> HandleMessage(HWND__* window, unsigned int message, uintptr_t wParam, intptr_t lParam);

        void NewFrame();
        // Opens, moves and hides the windows of Context::GetViewports. Call it after Context::Update and before the
        // renderer draws them. A hidden window is destroyed by the next call, once the renderer has let go of it.
        void    UpdateViewports();
        // Null when the viewport has no window.
        HWND__* GetWindow(ViewportId id) const;

    private:
        class Windows;

        Win32Platform(Context& context, HWND__* window);

        Result<void> InstallProcedure();
        void         UpdateDesktop();
        bool         IsOwnWindow(HWND__* window) const;
        // Pixels per logical unit.
        float        GetContentScale() const;
        void         ApplyCursor() const;
        // Asks for a message when the pointer leaves the window.
        void         TrackMouse(HWND__* window);
        void         PushMousePosition(HWND__* window, intptr_t lParam);
        void         HandleButton(HWND__* window, MouseButton button, bool pressed, intptr_t lParam);
        void         HandleWheel(float x, float y);
        void         HandleKey(uintptr_t virtualKey, intptr_t lParam);
        void         HandleCharacter(uintptr_t unit);
        void         HandleDrop(HWND__* window, uintptr_t drop);

        Context&                        mContext;
        HWND__*                         mWindow;
        std::map<CursorShape, HICON__*> mCursors;
        CursorShape                     mCursorShape;
        double                          mLastFrameTime;
        bool                            mFocusLost;
        bool                            mProcedureInstalled;
        bool                            mAcceptedFiles;
        // The window below the pointer, or null outside of all windows.
        HWND__*                         mTrackedWindow;
        // One bit for every MouseButton that is down.
        uint32_t                        mPressedButtons;
        // Characters outside of the basic plane arrive in two messages.
        char16_t                        mHighSurrogate;
        // Null when viewports are turned off.
        std::unique_ptr<Windows>        mWindows;
    };
}
