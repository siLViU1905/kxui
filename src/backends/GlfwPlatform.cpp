#include "kxui/backends/GlfwPlatform.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <optional>
#include <string>
#include <vector>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "../InputKeys.h"
#include "../Log.h"
#include "FilePath.h"
#include "GlfwX11.h"
#include "ViewportWindows.h"

namespace kxui
{
    // Named after the backend, because an application can link several of them.
    namespace details::glfw
    {
        // GLFW callbacks only carry the window, and the user pointer belongs to the host.
        std::vector<std::pair<GLFWwindow*, GlfwPlatform*>>& platforms()
        {
            static std::vector<std::pair<GLFWwindow*, GlfwPlatform*>> instances;
            return instances;
        }

        std::optional<MouseButton> to_mouse_button(int button)
        {
            switch (button)
            {
                case GLFW_MOUSE_BUTTON_LEFT: return MouseButton::Left;
                case GLFW_MOUSE_BUTTON_RIGHT: return MouseButton::Right;
                case GLFW_MOUSE_BUTTON_MIDDLE: return MouseButton::Middle;
                default: return std::nullopt;
            }
        }

        Modifiers to_modifiers(int mods)
        {
#ifdef __APPLE__
            constexpr int kShortcut{GLFW_MOD_SUPER};
#else
            constexpr int kShortcut{GLFW_MOD_CONTROL};
#endif
            return {(mods & GLFW_MOD_SHIFT) != 0, (mods & kShortcut) != 0, (mods & GLFW_MOD_ALT) != 0};
        }

        // Characters depend on the keyboard layout, unlike GLFW key codes.
        Key to_character_key(int key, int scancode)
        {
            // Leaves out the keypad, which has names as well.
            if (key > GLFW_KEY_WORLD_2)
                return Key::Unknown;

            const char* name{glfwGetKeyName(key, scancode)};
            const auto  mapped{name ? details::find_character_key(static_cast<unsigned char>(name[0])) : Key::Unknown};
            // Key codes are the characters of the US layout, for layouts without Latin letters or digits.
            return mapped != Key::Unknown ? mapped : details::find_character_key(static_cast<char32_t>(key));
        }

        Key to_key(int key, int scancode)
        {
            switch (key)
            {
                case GLFW_KEY_TAB: return Key::Tab;
                case GLFW_KEY_ENTER:
                case GLFW_KEY_KP_ENTER: return Key::Enter;
                case GLFW_KEY_SPACE: return Key::Space;
                case GLFW_KEY_ESCAPE: return Key::Escape;
                case GLFW_KEY_BACKSPACE: return Key::Backspace;
                case GLFW_KEY_DELETE: return Key::Delete;
                case GLFW_KEY_LEFT: return Key::Left;
                case GLFW_KEY_RIGHT: return Key::Right;
                case GLFW_KEY_UP: return Key::Up;
                case GLFW_KEY_DOWN: return Key::Down;
                case GLFW_KEY_HOME: return Key::Home;
                case GLFW_KEY_END: return Key::End;
                case GLFW_KEY_PAGE_UP: return Key::PageUp;
                case GLFW_KEY_PAGE_DOWN: return Key::PageDown;
                case GLFW_KEY_INSERT: return Key::Insert;
                default: break;
            }
            if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F12)
                return details::offset_key(Key::F1, key - GLFW_KEY_F1);
            return to_character_key(key, scancode);
        }

        float get_content_scale(GLFWwindow* window)
        {
            float scaleX{};
            float scaleY{};
            glfwGetWindowContentScale(window, &scaleX, &scaleY);
            return scaleX > 0.f ? scaleX : 1.f;
        }
    }

    struct GlfwPlatform::Callbacks
    {
        GLFWcursorposfun   cursorPosition{};
        GLFWcursorenterfun cursorEnter{};
        GLFWmousebuttonfun mouseButton{};
        GLFWscrollfun      scroll{};
        GLFWkeyfun         key{};
        GLFWcharfun        character{};
        GLFWwindowfocusfun windowFocus{};
        GLFWdropfun        drop{};
    };

    class GlfwPlatform::Windows : public details::WindowSystem
    {
    public:
        explicit Windows(GlfwPlatform& platform) : list(platform.mContext, *this), mPlatform(platform)
        {
        }

        void* Open(ViewportKind kind, const details::ScreenRect& rect) override
        {
            // Hints are global, so whatever the host set for its own windows must not leak in here.
            glfwDefaultWindowHints();
            const bool openGl{ConfigureContext()};
            glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
            glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
            glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
            glfwWindowHint(GLFW_FLOATING, kind == ViewportKind::Window ? GLFW_FALSE : GLFW_TRUE);
            glfwWindowHint(GLFW_MOUSE_PASSTHROUGH, kind == ViewportKind::Overlay ? GLFW_TRUE : GLFW_FALSE);

            auto* main{mPlatform.mWindow};
            auto* window{glfwCreateWindow(rect.width, rect.height, glfwGetWindowTitle(main), nullptr, openGl ? main : nullptr)};
            glfwDefaultWindowHints();
            if (!window)
                return nullptr;

            if (openGl)
                DisableVerticalSync(window);
            details::glfw::platforms().emplace_back(window, &mPlatform);
            set_callbacks(window);
            mPlatform.ApplyCursor(window);

            details::prevent_focus_on_map(window);
            glfwSetWindowPos(window, rect.x, rect.y);
            glfwShowWindow(window);
            // Some window managers ignore the position of a window that is not visible yet.
            glfwSetWindowPos(window, rect.x, rect.y);
            return window;
        }

        void Close(void* window) override
        {
            std::erase_if(details::glfw::platforms(), [window](const auto& entry) { return entry.first == window; });
            glfwDestroyWindow(static_cast<GLFWwindow*>(window));
        }

        void Hide(void* window) override
        {
            glfwHideWindow(static_cast<GLFWwindow*>(window));
        }

        void Move(void* window, int x, int y) override
        {
            glfwSetWindowPos(static_cast<GLFWwindow*>(window), x, y);
        }

        void Resize(void* window, int width, int height) override
        {
            glfwSetWindowSize(static_cast<GLFWwindow*>(window), width, height);
        }

        details::ScreenRect GetPosition(void* window) const override
        {
            details::ScreenRect rect;
            glfwGetWindowPos(static_cast<GLFWwindow*>(window), &rect.x, &rect.y);
            return rect;
        }

        bool TakeCloseRequest(void* window) override
        {
            auto* handle{static_cast<GLFWwindow*>(window)};
            if (!glfwWindowShouldClose(handle))
                return false;
            glfwSetWindowShouldClose(handle, GLFW_FALSE);
            return true;
        }

        bool IsMousePressed() const override
        {
            const auto pressed{[](void* window)
            {
                return glfwGetMouseButton(static_cast<GLFWwindow*>(window), GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
            }};
            return pressed(mPlatform.mWindow) || std::ranges::any_of(list.GetWindows(), pressed);
        }

        double GetTime() const override
        {
            return glfwGetTime();
        }

        float GetScreenScale() const override
        {
            return mPlatform.GetScreenScale();
        }

        details::ViewportWindows list;

    private:
        // Prepares the hints for a window like the main one. Returns true if it needs an OpenGL context.
        bool ConfigureContext() const
        {
            auto*     main{mPlatform.mWindow};
            const int api{glfwGetWindowAttrib(main, GLFW_CLIENT_API)};
            glfwWindowHint(GLFW_CLIENT_API, api);
            if (api == GLFW_NO_API)
                return false;

            // Objects can only be shared between contexts of the same kind.
            for (const int attribute : {
                     GLFW_CONTEXT_CREATION_API, GLFW_CONTEXT_VERSION_MAJOR, GLFW_CONTEXT_VERSION_MINOR, GLFW_OPENGL_PROFILE,
                     GLFW_OPENGL_FORWARD_COMPAT
                 })
                glfwWindowHint(attribute, glfwGetWindowAttrib(main, attribute));
            return true;
        }

        static void DisableVerticalSync(GLFWwindow* window)
        {
            // The main window already paces the application. Waiting for every other window too would slow it down.
            auto* current{glfwGetCurrentContext()};
            glfwMakeContextCurrent(window);
            glfwSwapInterval(0);
            glfwMakeContextCurrent(current);
        }

        GlfwPlatform& mPlatform;
    };

    GlfwPlatform::GlfwPlatform(Context& context, GLFWwindow* window) : mContext(context),
                                                                      mWindow(window),
                                                                      mCursors{
                                                                          {CursorShape::Hand, glfwCreateStandardCursor(GLFW_POINTING_HAND_CURSOR)},
                                                                          {CursorShape::Text, glfwCreateStandardCursor(GLFW_IBEAM_CURSOR)},
                                                                          {CursorShape::ResizeHorizontal, glfwCreateStandardCursor(GLFW_RESIZE_EW_CURSOR)},
                                                                          {CursorShape::ResizeVertical, glfwCreateStandardCursor(GLFW_RESIZE_NS_CURSOR)}
                                                                      },
                                                                      mCursorShape(CursorShape::Arrow),
                                                                      mLastFrameTime(glfwGetTime()),
                                                                      mFocusChanged(false)
    {
        details::glfw::platforms().emplace_back(window, this);
        context.SetClipboard({
            [window]
            {
                const char* text{glfwGetClipboardString(window)};
                return std::string{text ? text : ""};
            },
            [window](const std::string& text) { glfwSetClipboardString(window, text.c_str()); }
        });
    }

    GlfwPlatform::~GlfwPlatform()
    {
        if (mPreviousCallbacks)
        {
            glfwSetCursorPosCallback(mWindow, mPreviousCallbacks->cursorPosition);
            glfwSetCursorEnterCallback(mWindow, mPreviousCallbacks->cursorEnter);
            glfwSetMouseButtonCallback(mWindow, mPreviousCallbacks->mouseButton);
            glfwSetScrollCallback(mWindow, mPreviousCallbacks->scroll);
            glfwSetKeyCallback(mWindow, mPreviousCallbacks->key);
            glfwSetCharCallback(mWindow, mPreviousCallbacks->character);
            glfwSetWindowFocusCallback(mWindow, mPreviousCallbacks->windowFocus);
            glfwSetDropCallback(mWindow, mPreviousCallbacks->drop);
        }

        mWindows.reset();
        for (const auto& [shape, cursor] : mCursors)
            if (cursor)
                glfwDestroyCursor(cursor);

        mContext.SetClipboard({});

        std::erase_if(details::glfw::platforms(), [this](const auto& entry) { return entry.second == this; });
    }

    Result<std::unique_ptr<GlfwPlatform>> GlfwPlatform::create(Context& context, GLFWwindow* window,
                                                               const GlfwPlatformOptions& options)
    {
        if (!window)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The GLFW window is null"});
        if (find(window))
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The window already has a GlfwPlatform"});

        std::unique_ptr<GlfwPlatform> platform{new GlfwPlatform(context, window)};
        if (options.viewports && glfwGetPlatform() != GLFW_PLATFORM_WAYLAND)
            platform->mWindows = std::make_unique<Windows>(*platform);
        if (options.installCallbacks)
            platform->InstallCallbacks();
        KXUI_LOG(Info, "platform", "GLFW, {} viewport windows", platform->mWindows ? "with" : "without");
        platform->NewFrame();
        return platform;
    }

    void GlfwPlatform::NewFrame()
    {
        const double now{glfwGetTime()};
        mContext.AdvanceTime(static_cast<float>(now - mLastFrameTime));
        mLastFrameTime = now;

        int width{};
        int height{};
        glfwGetFramebufferSize(mWindow, &width, &height);
        if (width > 0 && height > 0)
        {
            const float scale{details::glfw::get_content_scale(mWindow)};
            mContext.SetDisplay({static_cast<float>(width) / scale, static_cast<float>(height) / scale}, scale);
            if (mWindows)
                UpdateDesktop();
        }

        // Clicking another window of this application moves the focus, but does not take it away.
        if (std::exchange(mFocusChanged, false) && !IsAnyWindowFocused())
            HandleWindowFocus(false);

        const auto shape{mContext.GetCursorShape()};
        if (shape != mCursorShape)
        {
            mCursorShape = shape;
            ApplyCursor(mWindow);
            if (mWindows)
                for (auto* window : mWindows->list.GetWindows())
                    ApplyCursor(static_cast<GLFWwindow*>(window));
        }
    }

    void GlfwPlatform::ApplyCursor(GLFWwindow* window) const
    {
        const auto cursor{mCursors.find(mCursorShape)};
        glfwSetCursor(window, cursor != mCursors.end() ? cursor->second : nullptr);
    }

    float GlfwPlatform::GetScreenScale() const
    {
        int width{};
        glfwGetWindowSize(mWindow, &width, nullptr);
        const float logicalWidth{mContext.GetDrawData().displaySize.x};
        return width > 0 && logicalWidth > 0.f ? static_cast<float>(width) / logicalWidth : 1.f;
    }

    void GlfwPlatform::UpdateDesktop()
    {
        const float toLogical{1.f / GetScreenScale()};
        const auto  convert{[toLogical](int value) { return static_cast<float>(value) * toLogical; }};

        int               count{};
        auto* const*      monitors{glfwGetMonitors(&count)};
        std::vector<Rect> areas;
        for (int i{}; i < count; ++i)
        {
            int x{};
            int y{};
            int width{};
            int height{};
            glfwGetMonitorWorkarea(monitors[i], &x, &y, &width, &height);
            if (width > 0 && height > 0)
                areas.push_back({convert(x), convert(y), convert(width), convert(height)});
        }

        int x{};
        int y{};
        glfwGetWindowPos(mWindow, &x, &y);
        mContext.SetDesktop({convert(x), convert(y)}, std::move(areas));
    }

    void GlfwPlatform::UpdateViewports()
    {
        if (mWindows)
            mWindows->list.Update();
    }

    GLFWwindow* GlfwPlatform::GetWindow(ViewportId id) const
    {
        if (id == ViewportId::Main)
            return mWindow;
        return mWindows ? static_cast<GLFWwindow*>(mWindows->list.FindWindow(id)) : nullptr;
    }

    bool GlfwPlatform::IsAnyWindowFocused() const
    {
        const auto focused{[](void* window) { return glfwGetWindowAttrib(static_cast<GLFWwindow*>(window), GLFW_FOCUSED) != 0; }};
        return focused(mWindow) || (mWindows && std::ranges::any_of(mWindows->list.GetWindows(), focused));
    }

    void GlfwPlatform::HandleCursor(GLFWwindow* window, double x, double y)
    {
        if (window == mWindow)
        {
            HandleCursorPosition(x, y);
            return;
        }

        int mainX{};
        int mainY{};
        int windowX{};
        int windowY{};
        glfwGetWindowPos(mWindow, &mainX, &mainY);
        glfwGetWindowPos(window, &windowX, &windowY);
        // The window may have moved since the event, so both positions have to be from the same moment.
        glfwGetCursorPos(window, &x, &y);
        const Vec2 screen{static_cast<float>(windowX - mainX + x), static_cast<float>(windowY - mainY + y)};
        mContext.PushEvent(MouseMoved{screen * (1.f / GetScreenScale()), mWindows->list.FindViewport(window)});
    }

    void GlfwPlatform::HandleCursorPosition(double x, double y)
    {
        int framebufferWidth{};
        int windowWidth{};
        glfwGetFramebufferSize(mWindow, &framebufferWidth, nullptr);
        glfwGetWindowSize(mWindow, &windowWidth, nullptr);
        if (framebufferWidth <= 0 || windowWidth <= 0)
            return;

        // Window coordinates are pixels on Windows and X11 but already scaled on macOS and Wayland.
        const float pixelsPerUnit{static_cast<float>(framebufferWidth) / static_cast<float>(windowWidth)};
        const Vec2  position{static_cast<float>(x), static_cast<float>(y)};
        mContext.PushEvent(MouseMoved{position * (pixelsPerUnit / details::glfw::get_content_scale(mWindow))});
    }

    void GlfwPlatform::HandleCursorEnter(bool entered)
    {
        if (!entered)
        {
            mContext.PushEvent(MouseLeftWindow{});
            return;
        }

        double x{};
        double y{};
        glfwGetCursorPos(mWindow, &x, &y);
        HandleCursorPosition(x, y);
    }

    void GlfwPlatform::HandleMouseButton(int button, int action, int mods)
    {
        const auto mapped{details::glfw::to_mouse_button(button)};
        if (!mapped)
            return;

        if (action == GLFW_PRESS)
            mContext.PushEvent(MousePressed{*mapped, details::glfw::to_modifiers(mods)});
        else
            mContext.PushEvent(MouseReleased{*mapped});
    }

    void GlfwPlatform::HandleScroll(double x, double y)
    {
        // Only the window with the focus knows which keys are down.
        const auto holdsShift{[](void* window)
        {
            auto* handle{static_cast<GLFWwindow*>(window)};
            return glfwGetKey(handle, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                   glfwGetKey(handle, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
        }};
        const bool shift{holdsShift(mWindow) || (mWindows && std::ranges::any_of(mWindows->list.GetWindows(), holdsShift))};
        // Some systems already turn the wheel sideways while Shift is held.
        if (shift && x == 0.0)
            std::swap(x, y);
        mContext.PushEvent(MouseScrolled{{static_cast<float>(x), static_cast<float>(y)}});
    }

    void GlfwPlatform::HandleKey(int key, int scancode, int action, int mods)
    {
        const auto mapped{details::glfw::to_key(key, scancode)};
        const bool repeatable{mapped != Key::Enter && mapped != Key::Space};
        if (action == GLFW_PRESS || (action == GLFW_REPEAT && repeatable))
        {
            const auto [shift, shortcut, alt]{details::glfw::to_modifiers(mods)};
            mContext.PushEvent(KeyPressed{mapped, shift, shortcut, alt});
        }
    }

    void GlfwPlatform::HandleCharacter(unsigned int codepoint)
    {
        mContext.PushEvent(TextEntered{codepoint});
    }

    void GlfwPlatform::HandleWindowFocus(bool focused)
    {
        if (!focused)
            mContext.PushEvent(WindowFocusLost{});
    }

    void GlfwPlatform::HandleDrop(int count, const char** paths)
    {
        DropFiles(mWindow, count, paths);
    }

    void GlfwPlatform::DropFiles(GLFWwindow* window, int count, const char** paths)
    {
        // The pointer can reach the window without a cursor event while another application drags.
        double x{};
        double y{};
        glfwGetCursorPos(window, &x, &y);
        HandleCursor(window, x, y);

        FilesDropped dropped;
        for (int i{}; i < count; ++i)
            dropped.files.push_back(details::to_path(paths[i]));
        mContext.PushEvent(dropped);
    }

    void GlfwPlatform::InstallCallbacks()
    {
        mPreviousCallbacks = std::make_unique<Callbacks>();
        mPreviousCallbacks->cursorPosition = glfwSetCursorPosCallback(mWindow, glfw_cursor_position_callback);
        mPreviousCallbacks->cursorEnter = glfwSetCursorEnterCallback(mWindow, glfw_cursor_enter_callback);
        mPreviousCallbacks->mouseButton = glfwSetMouseButtonCallback(mWindow, glfw_mouse_button_callback);
        mPreviousCallbacks->scroll = glfwSetScrollCallback(mWindow, glfw_scroll_callback);
        mPreviousCallbacks->key = glfwSetKeyCallback(mWindow, glfw_key_callback);
        mPreviousCallbacks->character = glfwSetCharCallback(mWindow, glfw_character_callback);
        mPreviousCallbacks->windowFocus = glfwSetWindowFocusCallback(mWindow, glfw_window_focus_callback);
        mPreviousCallbacks->drop = glfwSetDropCallback(mWindow, glfw_drop_callback);
    }

    void GlfwPlatform::set_callbacks(GLFWwindow* window)
    {
        glfwSetCursorPosCallback(window, glfw_cursor_position_callback);
        glfwSetCursorEnterCallback(window, glfw_cursor_enter_callback);
        glfwSetMouseButtonCallback(window, glfw_mouse_button_callback);
        glfwSetScrollCallback(window, glfw_scroll_callback);
        glfwSetKeyCallback(window, glfw_key_callback);
        glfwSetCharCallback(window, glfw_character_callback);
        glfwSetWindowFocusCallback(window, glfw_window_focus_callback);
        glfwSetDropCallback(window, glfw_drop_callback);
    }

    GlfwPlatform* GlfwPlatform::find(GLFWwindow* window)
    {
        const auto& instances{details::glfw::platforms()};
        const auto  found{std::ranges::find(instances, window, &std::pair<GLFWwindow*, GlfwPlatform*>::first)};
        return found != instances.end() ? found->second : nullptr;
    }

    void GlfwPlatform::glfw_cursor_position_callback(GLFWwindow* window, double x, double y)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (window == self->mWindow && self->mPreviousCallbacks->cursorPosition)
            self->mPreviousCallbacks->cursorPosition(window, x, y);
        self->HandleCursor(window, x, y);
    }

    void GlfwPlatform::glfw_cursor_enter_callback(GLFWwindow* window, int entered)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (window == self->mWindow && self->mPreviousCallbacks->cursorEnter)
            self->mPreviousCallbacks->cursorEnter(window, entered);
        if (entered == GLFW_FALSE)
        {
            self->mContext.PushEvent(MouseLeftWindow{
                self->mWindows ? self->mWindows->list.FindViewport(window) : ViewportId::Main
            });
            return;
        }

        double x{};
        double y{};
        glfwGetCursorPos(window, &x, &y);
        self->HandleCursor(window, x, y);
    }

    void GlfwPlatform::glfw_mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (window == self->mWindow && self->mPreviousCallbacks->mouseButton)
            self->mPreviousCallbacks->mouseButton(window, button, action, mods);
        self->HandleMouseButton(button, action, mods);
    }

    void GlfwPlatform::glfw_scroll_callback(GLFWwindow* window, double x, double y)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (window == self->mWindow && self->mPreviousCallbacks->scroll)
            self->mPreviousCallbacks->scroll(window, x, y);
        self->HandleScroll(x, y);
    }

    void GlfwPlatform::glfw_key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (window == self->mWindow && self->mPreviousCallbacks->key)
            self->mPreviousCallbacks->key(window, key, scancode, action, mods);
        self->HandleKey(key, scancode, action, mods);
    }

    void GlfwPlatform::glfw_character_callback(GLFWwindow* window, unsigned int codepoint)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (window == self->mWindow && self->mPreviousCallbacks->character)
            self->mPreviousCallbacks->character(window, codepoint);
        self->HandleCharacter(codepoint);
    }

    void GlfwPlatform::glfw_window_focus_callback(GLFWwindow* window, int focused)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (window == self->mWindow && self->mPreviousCallbacks->windowFocus)
            self->mPreviousCallbacks->windowFocus(window, focused);
        self->mFocusChanged = true;
    }

    void GlfwPlatform::glfw_drop_callback(GLFWwindow* window, int count, const char** paths)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (window == self->mWindow && self->mPreviousCallbacks->drop)
            self->mPreviousCallbacks->drop(window, count, paths);
        self->DropFiles(window, count, paths);
    }
}
