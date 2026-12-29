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
        Space
    };

    enum class CursorShape : uint8_t
    {
        Arrow,
        Hand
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
    };

    struct WindowFocusLost
    {
    };

    using InputEvent = std::variant<MouseMoved, MouseLeftWindow, MousePressed, MouseReleased, KeyPressed,
                                    WindowFocusLost>;
}
