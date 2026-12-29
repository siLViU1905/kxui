#pragma once

#include <map>
#include <memory>
#include <vector>

#include "kxui/Context.h"

struct GLFWwindow;
struct GLFWcursor;

namespace kxui
{
    struct GlfwPlatformOptions
    {
        // When false, the host forwards its own GLFW callbacks to the Handle methods.
        bool installCallbacks{true};
        // Lets content leave the main window. Not available on Wayland, where windows cannot be positioned.
        bool viewports{true};
    };

    // Previously installed callbacks keep working and the window user pointer is left to the host.
    // Must be destroyed before the window and the Context.
    class GlfwPlatform
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(GlfwPlatform)
        ~GlfwPlatform();

        static Result<std::unique_ptr<GlfwPlatform>> create(Context& context, GLFWwindow* window,
                                                            const GlfwPlatformOptions& options = {});

        void NewFrame();
        // Opens, moves and hides the windows of Context::GetViewports. Call it after Context::Update and before the
        // renderer draws them. A hidden window is destroyed by the next call, once the renderer has let go of it.
        void        UpdateViewports();
        // Null when the viewport has no window.
        GLFWwindow* GetWindow(ViewportId id) const;

        void HandleCursorPosition(double x, double y);
        void HandleCursorEnter(bool entered);
        void HandleMouseButton(int button, int action);
        void HandleScroll(double x, double y);
        void HandleKey(int key, int scancode, int action, int mods);
        void HandleCharacter(unsigned int codepoint);
        void HandleWindowFocus(bool focused);

    private:
        struct Callbacks;

        struct ViewportWindow
        {
            ViewportId  id{};
            GLFWwindow* window{};
            int         x{};
            int         y{};
            int         width{};
            int         height{};
            double      changeTime{};
            bool        stale{};
        };

        GlfwPlatform(Context& context, GLFWwindow* window);

        void       UpdateDesktop();
        void       OpenWindow(const Viewport& viewport);
        // Prepares the hints for a window like the main one. Returns true if it needs an OpenGL context.
        bool       ConfigureContext() const;
        static void DisableVerticalSync(GLFWwindow* window);
        void       PlaceWindow(ViewportWindow& target, const Rect& rect);
        void       AcceptUserChanges(ViewportWindow& target);
        void       ApplyCursor(GLFWwindow* window) const;
        bool       IsAnyWindow(int attribute) const;
        bool       IsMousePressed() const;
        ViewportId FindViewport(GLFWwindow* window) const;
        // Screen coordinates per logical unit.
        float      GetScreenScale() const;
        void       HandleCursor(GLFWwindow* window, double x, double y);

        void InstallCallbacks();
        static void set_callbacks(GLFWwindow* window);

        static GlfwPlatform* find(GLFWwindow* window);

        static void glfw_cursor_position_callback(GLFWwindow* window, double x, double y);
        static void glfw_cursor_enter_callback(GLFWwindow* window, int entered);
        static void glfw_mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
        static void glfw_scroll_callback(GLFWwindow* window, double x, double y);
        static void glfw_key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
        static void glfw_character_callback(GLFWwindow* window, unsigned int codepoint);
        static void glfw_window_focus_callback(GLFWwindow* window, int focused);

        Context&                   mContext;
        GLFWwindow*                mWindow;
        // Shapes without an entry use the default arrow.
        std::map<CursorShape, GLFWcursor*> mCursors;
        CursorShape                mCursorShape;
        double                     mLastFrameTime;
        bool                       mViewportsEnabled{};
        bool                       mFocusChanged{};
        std::vector<ViewportWindow> mViewportWindows;
        std::unique_ptr<Callbacks> mPreviousCallbacks;
    };
}
