#include "kxui/backends/GlfwPlatform.h"

#include <algorithm>
#include <optional>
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
        GLFWkeyfun         key{};
        GLFWwindowfocusfun windowFocus{};
    };

    GlfwPlatform::GlfwPlatform(Context& context, GLFWwindow* window) : mContext(context),
                                                                      mWindow(window),
                                                                      mHandCursor(glfwCreateStandardCursor(GLFW_POINTING_HAND_CURSOR)),
                                                                      mCursorShape(CursorShape::Arrow),
                                                                      mLastFrameTime(glfwGetTime())
    {
        details::platforms().emplace_back(window, this);
    }

    GlfwPlatform::~GlfwPlatform()
    {
        if (mPreviousCallbacks)
        {
            glfwSetCursorPosCallback(mWindow, mPreviousCallbacks->cursorPosition);
            glfwSetCursorEnterCallback(mWindow, mPreviousCallbacks->cursorEnter);
            glfwSetMouseButtonCallback(mWindow, mPreviousCallbacks->mouseButton);
            glfwSetKeyCallback(mWindow, mPreviousCallbacks->key);
            glfwSetWindowFocusCallback(mWindow, mPreviousCallbacks->windowFocus);
        }

        if (mHandCursor)
            glfwDestroyCursor(mHandCursor);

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
        }

        const auto shape{mContext.GetCursorShape()};
        if (shape != mCursorShape)
        {
            mCursorShape = shape;
            glfwSetCursor(mWindow, shape == CursorShape::Hand ? mHandCursor : nullptr);
        }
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

    void GlfwPlatform::HandleKey(int key, int action, int mods)
    {
        const auto mapped{details::to_key(key)};
        const bool repeatable{mapped == Key::Tab};
        if (action == GLFW_PRESS || (action == GLFW_REPEAT && repeatable))
            mContext.PushEvent(KeyPressed{mapped, (mods & GLFW_MOD_SHIFT) != 0});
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
        mPreviousCallbacks->key = glfwSetKeyCallback(mWindow, glfw_key_callback);
        mPreviousCallbacks->windowFocus = glfwSetWindowFocusCallback(mWindow, glfw_window_focus_callback);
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
        if (self->mPreviousCallbacks->cursorPosition)
            self->mPreviousCallbacks->cursorPosition(window, x, y);
        self->HandleCursorPosition(x, y);
    }

    void GlfwPlatform::glfw_cursor_enter_callback(GLFWwindow* window, int entered)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (self->mPreviousCallbacks->cursorEnter)
            self->mPreviousCallbacks->cursorEnter(window, entered);
        self->HandleCursorEnter(entered == GLFW_TRUE);
    }

    void GlfwPlatform::glfw_mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (self->mPreviousCallbacks->mouseButton)
            self->mPreviousCallbacks->mouseButton(window, button, action, mods);
        self->HandleMouseButton(button, action);
    }

    void GlfwPlatform::glfw_key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (self->mPreviousCallbacks->key)
            self->mPreviousCallbacks->key(window, key, scancode, action, mods);
        self->HandleKey(key, action, mods);
    }

    void GlfwPlatform::glfw_window_focus_callback(GLFWwindow* window, int focused)
    {
        auto* self{find(window)};
        if (!self)
            return;
        if (self->mPreviousCallbacks->windowFocus)
            self->mPreviousCallbacks->windowFocus(window, focused);
        self->HandleWindowFocus(focused == GLFW_TRUE);
    }
}
