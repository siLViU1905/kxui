#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <vector>

#include "kxui/Context.h"

union SDL_Event;
struct SDL_Window;
struct SDL_Cursor;

namespace kxui
{
    struct Sdl2PlatformOptions
    {
        // Lets content leave the main window. Only available with the Windows, macOS and X11 video drivers, because
        // the others cannot position windows. It also turns on SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, so that a single
        // click works in a window that does not have the focus yet.
        bool viewports{true};
        // Framebuffer pixels per logical unit. When it is 0, only the scaling of macOS and Wayland is detected, because
        // SDL2 does not report the one of Windows and X11.
        float scale{};
    };

    // Needs SDL 2.26 or newer. Must be destroyed before the window, the Context and SDL.
    class Sdl2Platform
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Sdl2Platform)
        ~Sdl2Platform();

        static Result<std::unique_ptr<Sdl2Platform>> create(Context& context, SDL_Window* window,
                                                            const Sdl2PlatformOptions& options = {});

        // Call it with every event from SDL_PollEvent or SDL_WaitEvent. Events of unrelated windows are ignored.
        // SDL_DROPFILE and SDL_DROPTEXT still belong to the host, which has to pass event.drop.file to SDL_free.
        void ProcessEvent(const SDL_Event& event);
        void NewFrame();
        // Opens, moves and hides the windows of Context::GetViewports. Call it after Context::Update and before the
        // renderer draws them. A hidden window is destroyed by the next call, once the renderer has let go of it.
        void        UpdateViewports();
        // Null when the viewport has no window.
        SDL_Window* GetWindow(ViewportId id) const;

    private:
        class Windows;

        Sdl2Platform(Context& context, SDL_Window* window, const Sdl2PlatformOptions& options);

        void  UpdateDesktop();
        void  UpdateTextInput();
        bool  IsOwnWindow(const SDL_Window* window) const;
        // Framebuffer pixels per logical unit.
        float GetContentScale() const;
        // Screen coordinates per logical unit.
        float GetScreenScale() const;
        void  PushMousePosition(SDL_Window* window, float x, float y);

        Context&                           mContext;
        SDL_Window*                        mWindow;
        // Shapes without an entry use the default arrow.
        std::map<CursorShape, SDL_Cursor*> mCursors;
        CursorShape                        mCursorShape;
        double                             mLastFrameTime;
        bool                               mFocusLost;
        bool                               mUsesGlobalMouse;
        float                              mScale;
        bool                               mTextStarted;
        // SDL reports the files of one drop in separate events.
        std::vector<std::filesystem::path> mDroppedFiles;
        // Null when viewports are not available.
        std::unique_ptr<Windows>           mWindows;
    };
}
