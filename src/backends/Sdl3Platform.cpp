#include "kxui/backends/Sdl3Platform.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

#include "../InputKeys.h"
#include "../Log.h"
#include "FilePath.h"
#include "ViewportWindows.h"

namespace kxui
{
    // Named after the backend, because an application can link several of them.
    namespace details::sdl3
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
            constexpr int kShortcut{SDL_KMOD_GUI};
#else
            constexpr int kShortcut{SDL_KMOD_CTRL};
#endif
            // Some layouts report AltGr as a modifier of its own.
            const bool altGr{(mods & SDL_KMOD_MODE) != 0};
            return {(mods & SDL_KMOD_SHIFT) != 0, altGr || (mods & kShortcut) != 0, altGr || (mods & SDL_KMOD_ALT) != 0};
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
            return static_cast<double>(SDL_GetTicksNS()) / 1e9;
        }

        bool can_position_windows()
        {
            const char* driver{SDL_GetCurrentVideoDriver()};
            return driver && std::ranges::contains(std::initializer_list<std::string_view>{"windows", "cocoa", "x11"},
                                                   std::string_view{driver});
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

    class Sdl3Platform::Windows : public details::WindowSystem
    {
    public:
        explicit Windows(Sdl3Platform& platform) : list(platform.mContext, *this), mPlatform(platform)
        {
        }

        void* Open(ViewportKind kind, const details::ScreenRect& rect) override
        {
            auto* main{mPlatform.mWindow};
            // The renderer needs the same kind of window as for the main one.
            auto flags{SDL_GetWindowFlags(main) & (SDL_WINDOW_OPENGL | SDL_WINDOW_VULKAN | SDL_WINDOW_METAL | SDL_WINDOW_HIGH_PIXEL_DENSITY)};
            flags |= SDL_WINDOW_HIDDEN | SDL_WINDOW_BORDERLESS;
            if (kind != ViewportKind::Window)
                flags |= SDL_WINDOW_ALWAYS_ON_TOP | SDL_WINDOW_UTILITY | SDL_WINDOW_NOT_FOCUSABLE;

            auto* window{SDL_CreateWindow(SDL_GetWindowTitle(main), rect.width, rect.height, flags)};
            if (!window)
                return nullptr;

            const details::sdl3::ScopedHint hint{SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0"};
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
            return details::sdl3::get_time();
        }

        float GetScreenScale() const override
        {
            return mPlatform.GetScreenScale();
        }

        std::set<SDL_Window*>    closeRequests;
        details::ViewportWindows list;

    private:
        Sdl3Platform& mPlatform;
    };

    Sdl3Platform::Sdl3Platform(Context& context, SDL_Window* window, const Sdl3PlatformOptions& options)
        : mContext(context),
          mWindow(window),
          mCursors{
              {CursorShape::Hand, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER)},
              {CursorShape::Text, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT)},
              {CursorShape::ResizeHorizontal, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE)},
              {CursorShape::ResizeVertical, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE)}
          },
          mCursorShape(CursorShape::Arrow),
          mLastFrameTime(details::sdl3::get_time()),
          mFocusLost(false),
          mUsesGlobalMouse(false),
          mTextWindow(nullptr)
    {
        if (options.viewports && details::sdl3::can_position_windows())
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

    Sdl3Platform::~Sdl3Platform()
    {
        mWindows.reset();
        SDL_SetCursor(SDL_GetDefaultCursor());
        for (const auto& [shape, cursor] : mCursors)
            SDL_DestroyCursor(cursor);
        mContext.SetClipboard({});
    }

    Result<std::unique_ptr<Sdl3Platform>> Sdl3Platform::create(Context& context, SDL_Window* window,
                                                               const Sdl3PlatformOptions& options)
    {
        if (!window)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The SDL window is null"});

        std::unique_ptr<Sdl3Platform> platform{new Sdl3Platform(context, window, options)};
        KXUI_LOG(Info, "platform", "SDL3, {} viewport windows", platform->mWindows ? "with" : "without");
        platform->NewFrame();
        return platform;
    }

    void Sdl3Platform::ProcessEvent(const SDL_Event& event)
    {
        auto* window{SDL_GetWindowFromEvent(&event)};
        if (!window || !IsOwnWindow(window))
            return;

        switch (event.type)
        {
            case SDL_EVENT_MOUSE_MOTION:
                PushMousePosition(window, event.motion.x, event.motion.y);
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (const auto button{details::sdl3::to_mouse_button(event.button.button)})
                {
                    // The pointer can reach a window without a motion event, for example when the window opens below it.
                    PushMousePosition(window, event.button.x, event.button.y);
                    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
                        mContext.PushEvent(MousePressed{*button, details::sdl3::to_modifiers(SDL_GetModState())});
                    else
                        mContext.PushEvent(MouseReleased{*button});
                }
                break;
            case SDL_EVENT_MOUSE_WHEEL:
            {
                // SDL counts to the right.
                Vec2 lines{-event.wheel.x, event.wheel.y};
                // Some systems already turn the wheel sideways while Shift is held.
                if ((SDL_GetModState() & SDL_KMOD_SHIFT) != 0 && lines.x == 0.f)
                    std::swap(lines.x, lines.y);
                mContext.PushEvent(MouseScrolled{lines});
                break;
            }
            case SDL_EVENT_KEY_DOWN:
            {
                const auto key{details::sdl3::to_key(event.key.key, event.key.scancode)};
                const bool repeatable{key != Key::Enter && key != Key::Space};
                if (!event.key.repeat || repeatable)
                {
                    const auto [shift, shortcut, alt]{details::sdl3::to_modifiers(event.key.mod)};
                    mContext.PushEvent(KeyPressed{key, shift, shortcut, alt});
                }
                break;
            }
            case SDL_EVENT_TEXT_INPUT:
                mContext.PushText(event.text.text);
                break;
            case SDL_EVENT_DROP_BEGIN:
                mDroppedFiles.clear();
                break;
            case SDL_EVENT_DROP_POSITION:
                // With X11, GNOME reports that the drag left the window right before the files arrive. SDL then forgets
                // the position and sends the files with (0, 0).
                mDropPosition = {event.drop.x, event.drop.y};
                break;
            case SDL_EVENT_DROP_FILE:
                if (event.drop.data)
                    mDroppedFiles.push_back(details::to_path(event.drop.data));
                break;
            case SDL_EVENT_DROP_COMPLETE:
                // Also sent without files, when the drag leaves the window.
                if (!mDroppedFiles.empty())
                {
                    PushMousePosition(window, mDropPosition.x, mDropPosition.y);
                    mContext.PushEvent(FilesDropped{std::exchange(mDroppedFiles, {})});
                }
                break;
            case SDL_EVENT_WINDOW_MOUSE_LEAVE:
                mContext.PushEvent(MouseLeftWindow{mWindows ? mWindows->list.FindViewport(window) : ViewportId::Main});
                break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                mFocusLost = true;
                break;
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                if (mWindows && window != mWindow)
                    mWindows->closeRequests.insert(window);
                break;
            default:
                break;
        }
    }

    void Sdl3Platform::NewFrame()
    {
        const double now{details::sdl3::get_time()};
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

    void Sdl3Platform::UpdateDesktop()
    {
        const float toLogical{1.f / GetScreenScale()};
        const auto  convert{[toLogical](int value) { return static_cast<float>(value) * toLogical; }};

        std::vector<Rect> areas;
        int               count{};
        auto*             displays{SDL_GetDisplays(&count)};
        for (int i{}; i < count; ++i)
            if (SDL_Rect bounds; SDL_GetDisplayUsableBounds(displays[i], &bounds) && bounds.w > 0 && bounds.h > 0)
                areas.push_back({convert(bounds.x), convert(bounds.y), convert(bounds.w), convert(bounds.h)});
        SDL_free(displays);

        int x{};
        int y{};
        SDL_GetWindowPosition(mWindow, &x, &y);
        mContext.SetDesktop({convert(x), convert(y)}, std::move(areas));
    }

    void Sdl3Platform::UpdateTextInput()
    {
        // SDL only delivers text to windows that asked for it. Leaving it on would keep on-screen keyboards open.
        auto* focused{SDL_GetKeyboardFocus()};
        auto* wanted{mContext.WantsText() && IsOwnWindow(focused) ? focused : nullptr};
        if (wanted == mTextWindow)
            return;

        if (IsOwnWindow(mTextWindow))
            SDL_StopTextInput(mTextWindow);
        if (wanted)
            SDL_StartTextInput(wanted);
        mTextWindow = wanted;
    }

    void Sdl3Platform::UpdateViewports()
    {
        if (mWindows)
            mWindows->list.Update();
    }

    SDL_Window* Sdl3Platform::GetWindow(ViewportId id) const
    {
        if (id == ViewportId::Main)
            return mWindow;
        return mWindows ? static_cast<SDL_Window*>(mWindows->list.FindWindow(id)) : nullptr;
    }

    bool Sdl3Platform::IsOwnWindow(const SDL_Window* window) const
    {
        return window && (window == mWindow || (mWindows && mWindows->list.FindViewport(window) != ViewportId::Main));
    }

    float Sdl3Platform::GetContentScale() const
    {
        const float scale{SDL_GetWindowDisplayScale(mWindow)};
        return scale > 0.f ? scale : 1.f;
    }

    float Sdl3Platform::GetScreenScale() const
    {
        int width{};
        SDL_GetWindowSize(mWindow, &width, nullptr);
        const float logicalWidth{mContext.GetDrawData().displaySize.x};
        return width > 0 && logicalWidth > 0.f ? static_cast<float>(width) / logicalWidth : 1.f;
    }

    void Sdl3Platform::PushMousePosition(SDL_Window* window, float x, float y)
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
            float globalX{};
            float globalY{};
            SDL_GetGlobalMouseState(&globalX, &globalY);
            const Vec2 screen{globalX - static_cast<float>(mainX), globalY - static_cast<float>(mainY)};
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
