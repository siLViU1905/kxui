#include "kxui/backends/Sdl2Platform.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL.h>

#include "../InputKeys.h"
#include "../Log.h"
#include "FilePath.h"
#include "ViewportWindows.h"

namespace kxui
{
    // Named after the backend, because an application can link several of them.
    namespace details::sdl2
    {
        std::optional<MouseButton> to_mouse_button(Uint8 button)
        {
            switch (button)
            {
                case SDL_BUTTON_LEFT: return MouseButton::Left;
                case SDL_BUTTON_RIGHT: return MouseButton::Right;
                case SDL_BUTTON_MIDDLE: return MouseButton::Middle;
                default: return std::nullopt;
            }
        }

        Modifiers to_modifiers(int mods)
        {
#ifdef __APPLE__
            constexpr int kShortcut{KMOD_GUI};
#else
            constexpr int kShortcut{KMOD_CTRL};
#endif
            // Some layouts report AltGr as a modifier of its own.
            const bool altGr{(mods & KMOD_MODE) != 0};
            return {(mods & KMOD_SHIFT) != 0, altGr || (mods & kShortcut) != 0, altGr || (mods & KMOD_ALT) != 0};
        }

        // Characters depend on the keyboard layout, unlike scancodes.
        Key to_character_key(SDL_Keycode key, SDL_Scancode scancode)
        {
            if (const auto mapped{details::find_character_key(static_cast<char32_t>(key))}; mapped != Key::Unknown)
                return mapped;

            // For layouts without Latin letters or digits.
            if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
                return details::offset_key(Key::A, scancode - SDL_SCANCODE_A);
            if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9)
                return details::offset_key(Key::Digit1, scancode - SDL_SCANCODE_1);
            return scancode == SDL_SCANCODE_0 ? Key::Digit0 : Key::Unknown;
        }

        Key to_key(SDL_Keycode key, SDL_Scancode scancode)
        {
            switch (key)
            {
                case SDLK_TAB: return Key::Tab;
                case SDLK_RETURN:
                case SDLK_KP_ENTER: return Key::Enter;
                case SDLK_SPACE: return Key::Space;
                case SDLK_ESCAPE: return Key::Escape;
                case SDLK_BACKSPACE: return Key::Backspace;
                case SDLK_DELETE: return Key::Delete;
                case SDLK_LEFT: return Key::Left;
                case SDLK_RIGHT: return Key::Right;
                case SDLK_UP: return Key::Up;
                case SDLK_DOWN: return Key::Down;
                case SDLK_HOME: return Key::Home;
                case SDLK_END: return Key::End;
                case SDLK_PAGEUP: return Key::PageUp;
                case SDLK_PAGEDOWN: return Key::PageDown;
                case SDLK_INSERT: return Key::Insert;
                default: break;
            }
            if (key >= SDLK_F1 && key <= SDLK_F12)
                return details::offset_key(Key::F1, static_cast<int>(key - SDLK_F1));
            return to_character_key(key, scancode);
        }

        double get_time()
        {
            return static_cast<double>(SDL_GetPerformanceCounter()) / static_cast<double>(SDL_GetPerformanceFrequency());
        }

        bool can_position_windows()
        {
            const char* driver{SDL_GetCurrentVideoDriver()};
            return driver && std::ranges::contains(std::initializer_list<std::string_view>{"windows", "cocoa", "x11"},
                                                   std::string_view{driver});
        }

        SDL_Window* get_event_window(const SDL_Event& event)
        {
            switch (event.type)
            {
                case SDL_MOUSEMOTION: return SDL_GetWindowFromID(event.motion.windowID);
                case SDL_MOUSEBUTTONDOWN:
                case SDL_MOUSEBUTTONUP: return SDL_GetWindowFromID(event.button.windowID);
                case SDL_MOUSEWHEEL: return SDL_GetWindowFromID(event.wheel.windowID);
                case SDL_KEYDOWN: return SDL_GetWindowFromID(event.key.windowID);
                case SDL_TEXTINPUT: return SDL_GetWindowFromID(event.text.windowID);
                case SDL_DROPBEGIN:
                case SDL_DROPFILE:
                case SDL_DROPCOMPLETE: return SDL_GetWindowFromID(event.drop.windowID);
                case SDL_WINDOWEVENT: return SDL_GetWindowFromID(event.window.windowID);
                default: return nullptr;
            }
        }

        // Sets a hint for as long as the object exists.
        class ScopedHint
        {
        public:
            KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(ScopedHint)

            ScopedHint(const char* name, const char* value) : mName(name)
            {
                if (const char* previous{SDL_GetHint(name)})
                    mPrevious = previous;
                SDL_SetHint(name, value);
            }

            ~ScopedHint()
            {
                if (mPrevious)
                    SDL_SetHint(mName, mPrevious->c_str());
                else
                    SDL_ResetHint(mName);
            }

        private:
            const char*                mName;
            std::optional<std::string> mPrevious;
        };
    }

    class Sdl2Platform::Windows : public details::WindowSystem
    {
    public:
        explicit Windows(Sdl2Platform& platform) : list(platform.mContext, *this), mPlatform(platform)
        {
        }

        void* Open(ViewportKind kind, const details::ScreenRect& rect) override
        {
            auto* main{mPlatform.mWindow};
            // The renderer needs the same kind of window as for the main one.
            auto flags{SDL_GetWindowFlags(main) & (SDL_WINDOW_OPENGL | SDL_WINDOW_VULKAN | SDL_WINDOW_METAL | SDL_WINDOW_ALLOW_HIGHDPI)};
            flags |= SDL_WINDOW_HIDDEN | SDL_WINDOW_BORDERLESS;
            // These types never take the keyboard focus, which would end a drag in the main window.
            if (kind == ViewportKind::Popup)
                flags |= SDL_WINDOW_ALWAYS_ON_TOP | SDL_WINDOW_SKIP_TASKBAR | SDL_WINDOW_POPUP_MENU;
            else if (kind == ViewportKind::Overlay)
                flags |= SDL_WINDOW_ALWAYS_ON_TOP | SDL_WINDOW_SKIP_TASKBAR | SDL_WINDOW_TOOLTIP;

            auto* window{SDL_CreateWindow(SDL_GetWindowTitle(main), rect.x, rect.y, rect.width, rect.height, flags)};
            if (!window)
                return nullptr;

            const details::sdl2::ScopedHint hint{SDL_HINT_WINDOW_NO_ACTIVATION_WHEN_SHOWN, "1"};
            SDL_SetWindowPosition(window, rect.x, rect.y);
            SDL_ShowWindow(window);
            // Some window managers ignore the position of a window that is not visible yet.
            SDL_SetWindowPosition(window, rect.x, rect.y);
            return window;
        }

        void Close(void* window) override
        {
            closeRequests.erase(static_cast<SDL_Window*>(window));
            SDL_DestroyWindow(static_cast<SDL_Window*>(window));
        }

        void Hide(void* window) override
        {
            SDL_HideWindow(static_cast<SDL_Window*>(window));
        }

        void Move(void* window, int x, int y) override
        {
            SDL_SetWindowPosition(static_cast<SDL_Window*>(window), x, y);
        }

        void Resize(void* window, int width, int height) override
        {
            SDL_SetWindowSize(static_cast<SDL_Window*>(window), width, height);
        }

        details::ScreenRect GetPosition(void* window) const override
        {
            details::ScreenRect rect;
            SDL_GetWindowPosition(static_cast<SDL_Window*>(window), &rect.x, &rect.y);
            return rect;
        }

        bool TakeCloseRequest(void* window) override
        {
            return closeRequests.erase(static_cast<SDL_Window*>(window)) > 0;
        }

        bool IsMousePressed() const override
        {
            return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0;
        }

        double GetTime() const override
        {
            return details::sdl2::get_time();
        }

        float GetScreenScale() const override
        {
            return mPlatform.GetScreenScale();
        }

        std::set<SDL_Window*>    closeRequests;
        details::ViewportWindows list;

    private:
        Sdl2Platform& mPlatform;
    };

    Sdl2Platform::Sdl2Platform(Context& context, SDL_Window* window, const Sdl2PlatformOptions& options)
        : mContext(context),
          mWindow(window),
          mCursors{
              {CursorShape::Hand, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND)},
              {CursorShape::Text, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_IBEAM)},
              {CursorShape::ResizeHorizontal, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZEWE)},
              {CursorShape::ResizeVertical, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZENS)}
          },
          mCursorShape(CursorShape::Arrow),
          mLastFrameTime(details::sdl2::get_time()),
          mFocusLost(false),
          mUsesGlobalMouse(false),
          mScale(options.scale),
          mTextStarted(false)
    {
        if (options.viewports && details::sdl2::can_position_windows())
        {
            SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
            mWindows = std::make_unique<Windows>(*this);
        }
        mContext.SetClipboard({
            []
            {
                char*             text{SDL_GetClipboardText()};
                const std::string result{text ? text : ""};
                SDL_free(text);
                return result;
            },
            [](const std::string& text) { SDL_SetClipboardText(text.c_str()); }
        });
    }

    Sdl2Platform::~Sdl2Platform()
    {
        mWindows.reset();
        SDL_SetCursor(SDL_GetDefaultCursor());
        for (const auto& [shape, cursor] : mCursors)
            SDL_FreeCursor(cursor);
        mContext.SetClipboard({});
    }

    Result<std::unique_ptr<Sdl2Platform>> Sdl2Platform::create(Context& context, SDL_Window* window,
                                                               const Sdl2PlatformOptions& options)
    {
        if (!window)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The SDL window is null"});

        std::unique_ptr<Sdl2Platform> platform{new Sdl2Platform(context, window, options)};
        KXUI_LOG(Info, "platform", "SDL2, {} viewport windows", platform->mWindows ? "with" : "without");
        platform->NewFrame();
        return platform;
    }

    void Sdl2Platform::ProcessEvent(const SDL_Event& event)
    {
        auto* window{details::sdl2::get_event_window(event)};
        if (!window || !IsOwnWindow(window))
            return;

        switch (event.type)
        {
            case SDL_MOUSEMOTION:
                PushMousePosition(window, static_cast<float>(event.motion.x), static_cast<float>(event.motion.y));
                break;
            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP:
                if (const auto button{details::sdl2::to_mouse_button(event.button.button)})
                {
                    // The pointer can reach a window without a motion event, for example when the window opens below it.
                    PushMousePosition(window, static_cast<float>(event.button.x), static_cast<float>(event.button.y));
                    if (event.type == SDL_MOUSEBUTTONDOWN)
                        mContext.PushEvent(MousePressed{*button, details::sdl2::to_modifiers(SDL_GetModState())});
                    else
                        mContext.PushEvent(MouseReleased{*button});
                }
                break;
            case SDL_MOUSEWHEEL:
            {
                // SDL counts to the right.
                Vec2 lines{-event.wheel.preciseX, event.wheel.preciseY};
                // Some systems already turn the wheel sideways while Shift is held.
                if ((SDL_GetModState() & KMOD_SHIFT) != 0 && lines.x == 0.f)
                    std::swap(lines.x, lines.y);
                mContext.PushEvent(MouseScrolled{lines});
                break;
            }
            case SDL_KEYDOWN:
            {
                const auto key{details::sdl2::to_key(event.key.keysym.sym, event.key.keysym.scancode)};
                const bool repeatable{key != Key::Enter && key != Key::Space};
                if (!event.key.repeat || repeatable)
                {
                    const auto [shift, shortcut, alt]{details::sdl2::to_modifiers(event.key.keysym.mod)};
                    mContext.PushEvent(KeyPressed{key, shift, shortcut, alt});
                }
                break;
            }
            case SDL_TEXTINPUT:
                mContext.PushText(event.text.text);
                break;
            case SDL_DROPBEGIN:
                mDroppedFiles.clear();
                break;
            case SDL_DROPFILE:
                if (event.drop.file)
                    mDroppedFiles.push_back(details::to_path(event.drop.file));
                break;
            case SDL_DROPCOMPLETE:
                if (!mDroppedFiles.empty())
                {
                    // SDL2 does not report where the files were dropped.
                    int mouseX{};
                    int mouseY{};
                    int windowX{};
                    int windowY{};
                    SDL_GetGlobalMouseState(&mouseX, &mouseY);
                    SDL_GetWindowPosition(window, &windowX, &windowY);
                    PushMousePosition(window, static_cast<float>(mouseX - windowX), static_cast<float>(mouseY - windowY));
                    mContext.PushEvent(FilesDropped{std::exchange(mDroppedFiles, {})});
                }
                break;
            case SDL_WINDOWEVENT:
                if (event.window.event == SDL_WINDOWEVENT_LEAVE)
                    mContext.PushEvent(MouseLeftWindow{mWindows ? mWindows->list.FindViewport(window) : ViewportId::Main});
                else if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
                    mFocusLost = true;
                else if (event.window.event == SDL_WINDOWEVENT_CLOSE && mWindows && window != mWindow)
                    mWindows->closeRequests.insert(window);
                break;
            default:
                break;
        }
    }

    void Sdl2Platform::NewFrame()
    {
        const double now{details::sdl2::get_time()};
        mContext.AdvanceTime(static_cast<float>(now - mLastFrameTime));
        mLastFrameTime = now;

        int width{};
        int height{};
        SDL_GetWindowSizeInPixels(mWindow, &width, &height);
        if (width > 0 && height > 0)
        {
            const float scale{GetContentScale()};
            mContext.SetDisplay({static_cast<float>(width) / scale, static_cast<float>(height) / scale}, scale);
            if (mWindows)
                UpdateDesktop();
        }

        // Clicking another window of this application moves the focus, but does not take it away.
        if (std::exchange(mFocusLost, false) && !IsOwnWindow(SDL_GetKeyboardFocus()))
            mContext.PushEvent(WindowFocusLost{});
        UpdateTextInput();

        const auto shape{mContext.GetCursorShape()};
        if (shape != mCursorShape)
        {
            mCursorShape = shape;
            const auto cursor{mCursors.find(shape)};
            SDL_SetCursor(cursor != mCursors.end() && cursor->second ? cursor->second : SDL_GetDefaultCursor());
        }
    }

    void Sdl2Platform::UpdateDesktop()
    {
        const float toLogical{1.f / GetScreenScale()};
        const auto  convert{[toLogical](int value) { return static_cast<float>(value) * toLogical; }};

        std::vector<Rect> areas;
        for (int i{}; i < SDL_GetNumVideoDisplays(); ++i)
            if (SDL_Rect bounds; SDL_GetDisplayUsableBounds(i, &bounds) == 0 && bounds.w > 0 && bounds.h > 0)
                areas.push_back({convert(bounds.x), convert(bounds.y), convert(bounds.w), convert(bounds.h)});

        int x{};
        int y{};
        SDL_GetWindowPosition(mWindow, &x, &y);
        mContext.SetDesktop({convert(x), convert(y)}, std::move(areas));
    }

    void Sdl2Platform::UpdateTextInput()
    {
        // Leaving text input on would keep on-screen keyboards open. SDL2 starts with it on when there is none.
        const bool wanted{mContext.WantsText()};
        if (wanted == mTextStarted)
            return;

        mTextStarted = wanted;
        if (wanted)
            SDL_StartTextInput();
        else
            SDL_StopTextInput();
    }

    void Sdl2Platform::UpdateViewports()
    {
        if (mWindows)
            mWindows->list.Update();
    }

    SDL_Window* Sdl2Platform::GetWindow(ViewportId id) const
    {
        if (id == ViewportId::Main)
            return mWindow;
        return mWindows ? static_cast<SDL_Window*>(mWindows->list.FindWindow(id)) : nullptr;
    }

    bool Sdl2Platform::IsOwnWindow(const SDL_Window* window) const
    {
        return window && (window == mWindow || (mWindows && mWindows->list.FindViewport(window) != ViewportId::Main));
    }

    float Sdl2Platform::GetContentScale() const
    {
        if (mScale > 0.f)
            return mScale;

        int pixels{};
        int width{};
        SDL_GetWindowSizeInPixels(mWindow, &pixels, nullptr);
        SDL_GetWindowSize(mWindow, &width, nullptr);
        return pixels > 0 && width > 0 ? static_cast<float>(pixels) / static_cast<float>(width) : 1.f;
    }

    float Sdl2Platform::GetScreenScale() const
    {
        int width{};
        SDL_GetWindowSize(mWindow, &width, nullptr);
        const float logicalWidth{mContext.GetDrawData().displaySize.x};
        return width > 0 && logicalWidth > 0.f ? static_cast<float>(width) / logicalWidth : 1.f;
    }

    void Sdl2Platform::PushMousePosition(SDL_Window* window, float x, float y)
    {
        const float toLogical{1.f / GetScreenScale()};
        if (window == mWindow)
        {
            mContext.PushEvent(MouseMoved{Vec2{x, y} * toLogical});
            return;
        }

        int mainX{};
        int mainY{};
        SDL_GetWindowPosition(mWindow, &mainX, &mainY);
        const auto viewport{mWindows->list.FindViewport(window)};
        // While a window is dragged, its position and the position inside of it can be out of step. The release has
        // to be measured in the same way as the motion before it.
        const bool pressed{mWindows->IsMousePressed()};
        if (std::exchange(mUsesGlobalMouse, pressed) || pressed)
        {
            int globalX{};
            int globalY{};
            SDL_GetGlobalMouseState(&globalX, &globalY);
            const Vec2 screen{static_cast<float>(globalX - mainX), static_cast<float>(globalY - mainY)};
            mContext.PushEvent(MouseMoved{screen * toLogical, viewport});
            return;
        }

        int windowX{};
        int windowY{};
        SDL_GetWindowPosition(window, &windowX, &windowY);
        const Vec2 screen{static_cast<float>(windowX - mainX) + x, static_cast<float>(windowY - mainY) + y};
        mContext.PushEvent(MouseMoved{screen * toLogical, viewport});
    }
}
