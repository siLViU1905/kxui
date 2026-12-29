#pragma once

struct GLFWwindow;

namespace kxui::details
{
    // X11 window managers give the focus to every new window, and GLFW has no way to refuse it. Losing the focus
    // would end a drag in the main window. Does nothing on other platforms. Call it before showing the window.
    void prevent_focus_on_map(GLFWwindow* window);
}
