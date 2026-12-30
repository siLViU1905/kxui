#pragma once

#include <map>
#include <memory>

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
        void HandleMouseButton(int button, int action, int mods);
        void HandleScroll(double x, double y);
        void HandleKey(int key, int scancode, int action, int mods);
        void HandleCharacter(unsigned int codepoint);
        void HandleWindowFocus(bool focused);
        void HandleDrop(int count, const char** paths);

    private:
        struct Callbacks;

        class Windows;

        GlfwPlatform(Context& context, GLFWwindow* window);

        void       UpdateDesktop();
        void       ApplyCursor(GLFWwindow* window) const;
        bool       IsAnyWindowFocused() const;
        // Screen coordinates per logical unit.
        float      GetScreenScale() const;
        void       HandleCursor(GLFWwindow* window, double x, double y);
        void       DropFiles(GLFWwindow* window, int count, const char** paths);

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
        static void glfw_drop_callback(GLFWwindow* window, int count, const char** paths);

        Context&                           mContext;
        GLFWwindow*                        mWindow;
        // Shapes without an entry use the default arrow.
        std::map<CursorShape, GLFWcursor*> mCursors;
        CursorShape                        mCursorShape;
        double                             mLastFrameTime;
        bool                               mFocusChanged;
        // Null when viewports are not available.
        std::unique_ptr<Windows>           mWindows;
        std::unique_ptr<Callbacks>         mPreviousCallbacks;
    };
}
