#pragma once

#include <cstdint>
#include <filesystem>
#include <variant>
#include <vector>

#include "kxui/DrawData.h"
#include "kxui/Geometry.h"

namespace kxui
{
    enum class MouseButton : uint8_t
    {
        Left,
        Right,
        Middle
    };

    enum class Key : uint8_t
    {
        Unknown,
        Tab,
        Enter,
        Space,
        Escape,
        Backspace,
        Delete,
        Left,
        Right,
        Up,
        Down,
        Home,
        End,
        A,
        C,
        V,
        X,
        Y,
        Z
    };

    enum class CursorShape : uint8_t
    {
        Arrow,
        Hand,
        Text,
        ResizeHorizontal,
        ResizeVertical
    };

    struct MouseMoved
    {
        // Relative to the main window, also when the pointer is over another viewport.
        Vec2       position;
        ViewportId viewport{ViewportId::Main};
    };

    struct MouseLeftWindow
    {
        ViewportId viewport{ViewportId::Main};
    };

    struct MousePressed
    {
        MouseButton button{};
    };

    struct MouseReleased
    {
        MouseButton button{};
    };

    struct MouseScrolled
    {
        // Wheel steps. Positive is up and left, and touchpads report fractions.
        Vec2 lines;
    };

    struct KeyPressed
    {
        Key  key{};
        bool shift{};
        // Ctrl, or Command on macOS.
        bool shortcut{};
    };

    struct TextEntered
    {
        char32_t codepoint{};
    };

    // Files dropped from another application, at the position of the last MouseMoved.
    struct FilesDropped
    {
        std::vector<std::filesystem::path> files;
    };

    struct WindowFocusLost
    {
    };

    using InputEvent = std::variant<MouseMoved, MouseLeftWindow, MousePressed, MouseReleased,
                                    MouseScrolled, KeyPressed, TextEntered, FilesDropped, WindowFocusLost>;
}
