#pragma once

#include <cstdint>
#include <variant>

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
        X
    };

    enum class CursorShape : uint8_t
    {
        Arrow,
        Hand,
        Text
    };

    struct MouseMoved
    {
        Vec2 position;
    };

    struct MouseLeftWindow
    {
    };

    struct MousePressed
    {
        MouseButton button{};
    };

    struct MouseReleased
    {
        MouseButton button{};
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

    struct WindowFocusLost
    {
    };

    using InputEvent = std::variant<MouseMoved, MouseLeftWindow, MousePressed, MouseReleased, KeyPressed,
                                    TextEntered, WindowFocusLost>;
}
