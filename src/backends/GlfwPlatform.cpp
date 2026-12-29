#include "kxui/backends/GlfwPlatform.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <optional>
#include <string>
#include <vector>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace kxui
{
    namespace details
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

        Key to_key(int key)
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
                default: return Key::Unknown;
            }
        }

        // Letters depend on the keyboard layout, unlike GLFW key codes.
        Key to_shortcut_key(int key, int scancode)
        {
            const char* name{glfwGetKeyName(key, scancode)};
            switch (name ? name[0] : '\0')
            {
                case 'a': return Key::A;
                case 'c': return Key::C;
                case 'v': return Key::V;
                case 'x': return Key::X;
                case 'y': return Key::Y;
                case 'z': return Key::Z;
                default: return Key::Unknown;
            }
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
                                                                      mLastFrameTime(glfwGetTime())
    {
        details::platforms().emplace_back(window, this);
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
        }

        for (const auto& viewport : mViewportWindows)
            glfwDestroyWindow(viewport.window);
        for (const auto& [shape, cursor] : mCursors)
            if (cursor)
                glfwDestroyCursor(cursor);

        mContext.SetClipboard({});

        std::erase_if(details::platforms(), [this](const auto& entry) { return entry.second == this; });
    }

    Result<std::unique_ptr<GlfwPlatform>> GlfwPlatform::create(Context& context, GLFWwindow* window,
                                                               const GlfwPlatformOptions& options)
    {
        if (!window)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The GLFW window is null"});
        if (find(window))
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The window already has a GlfwPlatform"});

        std::unique_ptr<GlfwPlatform> platform{new GlfwPlatform(context, window)};
        platform->mViewportsEnabled = options.viewports && glfwGetPlatform() != GLFW_PLATFORM_WAYLAND;
        if (options.installCallbacks)
            platform->InstallCallbacks();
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
            const float scale{details::get_content_scale(mWindow)};
            mContext.SetDisplay({static_cast<float>(width) / scale, static_cast<float>(height) / scale}, scale);
            if (mViewportsEnabled)
                UpdateDesktop();
        }

        // Clicking another window of this application moves the focus, but does not take it away.
        if (std::exchange(mFocusChanged, false) && !IsAnyWindow(GLFW_FOCUSED))
            HandleWindowFocus(false);

        const auto shape{mContext.GetCursorShape()};
        if (shape != mCursorShape)
        {
            mCursorShape = shape;
            ApplyCursor(mWindow);
            for (const auto& viewport : mViewportWindows)
                ApplyCursor(viewport.window);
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
        std::erase_if(mViewportWindows, [](const ViewportWindow& target)
        {
            if (!target.stale)
                return false;
            std::erase_if(details::platforms(), [&target](const auto& entry) { return entry.first == target.window; });
            glfwDestroyWindow(target.window);
            return true;
        });

        const auto viewports{mContext.GetViewports()};
        for (auto& target : mViewportWindows)
            if (!std::ranges::contains(viewports, target.id, &Viewport::id))
            {
                target.stale = true;
                glfwHideWindow(target.window);
            }

        for (const auto& viewport : viewports)
        {
            const auto found{std::ranges::find(mViewportWindows, viewport.id, &ViewportWindow::id)};
            if (found != mViewportWindows.end())
                PlaceWindow(*found, viewport.rect);
            else
                OpenWindow(viewport);
        }

        for (auto& target : mViewportWindows)
            if (!target.stale)
                AcceptUserChanges(target);
    }

    GLFWwindow* GlfwPlatform::GetWindow(ViewportId id) const
    {
        if (id == ViewportId::Main)
            return mWindow;
        const auto found{std::ranges::find(mViewportWindows, id, &ViewportWindow::id)};
        return found != mViewportWindows.end() ? found->window : nullptr;
    }

    void GlfwPlatform::OpenWindow(const Viewport& viewport)
    {
        const bool window{viewport.kind == ViewportKind::Window};

        // Hints are global, so whatever the host set for its own windows must not leak in here.
        glfwDefaultWindowHints();
        const bool openGl{ConfigureContext()};
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
        glfwWindowHint(GLFW_FLOATING, window ? GLFW_FALSE : GLFW_TRUE);
        glfwWindowHint(GLFW_MOUSE_PASSTHROUGH, viewport.kind == ViewportKind::Overlay ? GLFW_TRUE : GLFW_FALSE);

        const float scale{GetScreenScale()};
        const int   width{std::max(1, static_cast<int>(std::lround(viewport.rect.width * scale)))};
        const int   height{std::max(1, static_cast<int>(std::lround(viewport.rect.height * scale)))};
        auto*       handle{glfwCreateWindow(width, height, glfwGetWindowTitle(mWindow), nullptr, openGl ? mWindow : nullptr)};
        glfwDefaultWindowHints();
        if (!handle)
            return;
        if (openGl)
            DisableVerticalSync(handle);

        details::platforms().emplace_back(handle, this);
        set_callbacks(handle);
        ApplyCursor(handle);

        auto& target{mViewportWindows.emplace_back(ViewportWindow{.id = viewport.id, .window = handle})};
        PlaceWindow(target, viewport.rect);
        glfwShowWindow(handle);
        // Some window managers ignore the position of a window that is not visible yet.
        glfwSetWindowPos(handle, target.x, target.y);
    }

    bool GlfwPlatform::ConfigureContext() const
    {
        const int api{glfwGetWindowAttrib(mWindow, GLFW_CLIENT_API)};
        glfwWindowHint(GLFW_CLIENT_API, api);
        if (api == GLFW_NO_API)
            return false;

        // Objects can only be shared between contexts of the same kind.
        for (const int attribute : {
                 GLFW_CONTEXT_CREATION_API, GLFW_CONTEXT_VERSION_MAJOR, GLFW_CONTEXT_VERSION_MINOR, GLFW_OPENGL_PROFILE,
                 GLFW_OPENGL_FORWARD_COMPAT
             })
            glfwWindowHint(attribute, glfwGetWindowAttrib(mWindow, attribute));
        return true;
    }

    void GlfwPlatform::DisableVerticalSync(GLFWwindow* window)
    {
        // The main window already paces the application. Waiting for every other window too would slow it down.
        auto* current{glfwGetCurrentContext()};
        glfwMakeContextCurrent(window);
        glfwSwapInterval(0);
        glfwMakeContextCurrent(current);
    }

    void GlfwPlatform::PlaceWindow(ViewportWindow& target, const Rect& rect)
    {
        const float scale{GetScreenScale()};
        const Vec2  position{(rect.Position() + mContext.GetMainWindowPosition()) * scale};
        const int   x{static_cast<int>(std::lround(position.x))};
        const int   y{static_cast<int>(std::lround(position.y))};
        const int   width{std::max(1, static_cast<int>(std::lround(rect.width * scale)))};
        const int   height{std::max(1, static_cast<int>(std::lround(rect.height * scale)))};

        if (width != target.width || height != target.height)
            glfwSetWindowSize(target.window, width, height);
        if (x != target.x || y != target.y)
            glfwSetWindowPos(target.window, x, y);
        else if (width == target.width && height == target.height)
            return;

        target.x = x;
        target.y = y;
        target.width = width;
        target.height = height;
        target.changeTime = glfwGetTime();
    }

    void GlfwPlatform::AcceptUserChanges(ViewportWindow& target)
    {
        // Window managers apply positions with a delay, which must not be mistaken for a move by the user.
        constexpr double kSettleTime{0.25};
        constexpr int    kTolerance{1};

        if (glfwWindowShouldClose(target.window))
        {
            glfwSetWindowShouldClose(target.window, GLFW_FALSE);
            mContext.NotifyViewportClosed(target.id);
            return;
        }

        int x{};
        int y{};
        glfwGetWindowPos(target.window, &x, &y);
        const bool moved{std::abs(x - target.x) > kTolerance || std::abs(y - target.y) > kTolerance};
        if (!moved || IsMousePressed() || glfwGetTime() - target.changeTime < kSettleTime)
            return;

        target.x = x;
        target.y = y;
        const Vec2 desktop{Vec2{static_cast<float>(x), static_cast<float>(y)} * (1.f / GetScreenScale())};
        mContext.NotifyViewportMoved(target.id, desktop - mContext.GetMainWindowPosition());
    }

    bool GlfwPlatform::IsAnyWindow(int attribute) const
    {
        return glfwGetWindowAttrib(mWindow, attribute) || std::ranges::any_of(mViewportWindows, [attribute](const auto& target)
        {
            return glfwGetWindowAttrib(target.window, attribute) != 0;
        });
    }

    bool GlfwPlatform::IsMousePressed() const
    {
        const auto pressed{[](GLFWwindow* window) { return glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS; }};
        return pressed(mWindow) || std::ranges::any_of(mViewportWindows, pressed, &ViewportWindow::window);
    }

    ViewportId GlfwPlatform::FindViewport(GLFWwindow* window) const
    {
        const auto found{std::ranges::find(mViewportWindows, window, &ViewportWindow::window)};
        return found != mViewportWindows.end() ? found->id : ViewportId::Main;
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
        const Vec2 screen{static_cast<float>(windowX - mainX + x), static_cast<float>(windowY - mainY + y)};
        mContext.PushEvent(MouseMoved{screen * (1.f / GetScreenScale()), FindViewport(window)});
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
        mContext.PushEvent(MouseMoved{position * (pixelsPerUnit / details::get_content_scale(mWindow))});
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

    void GlfwPlatform::HandleMouseButton(int button, int action)
    {
        const auto mapped{details::to_mouse_button(button)};
        if (!mapped)
            return;

        if (action == GLFW_PRESS)
            mContext.PushEvent(MousePressed{*mapped});
        else
            mContext.PushEvent(MouseReleased{*mapped});
    }

    void GlfwPlatform::HandleScroll(double x, double y)
    {
        mContext.PushEvent(MouseScrolled{{static_cast<float>(x), static_cast<float>(y)}});
    }

    void GlfwPlatform::HandleKey(int key, int scancode, int action, int mods)
    {
#ifdef __APPLE__
        const bool shortcut{(mods & GLFW_MOD_SUPER) != 0};
#else
        const bool shortcut{(mods & GLFW_MOD_CONTROL) != 0};
#endif
        auto mapped{details::to_key(key)};
        if (mapped == Key::Unknown && shortcut)
            mapped = details::to_shortcut_key(key, scancode);

        const bool repeatable{mapped != Key::Enter && mapped != Key::Space};
        if (action == GLFW_PRESS || (action == GLFW_REPEAT && repeatable))
            mContext.PushEvent(KeyPressed{mapped, (mods & GLFW_MOD_SHIFT) != 0, shortcut});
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
    }

    GlfwPlatform* GlfwPlatform::find(GLFWwindow* window)
    {
        const auto& instances{details::platforms()};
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
            self->mContext.PushEvent(MouseLeftWindow{self->FindViewport(window)});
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
        self->HandleMouseButton(button, action);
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
}
