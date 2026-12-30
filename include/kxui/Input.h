#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>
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
        PageUp,
        PageDown,
        Insert,
        // Keys that type a character follow the keyboard layout. A to Z, Digit0 to Digit9 and F1 to F12 stay in order.
        A,
        B,
        C,
        D,
        E,
        F,
        G,
        H,
        I,
        J,
        K,
        L,
        M,
        N,
        O,
        P,
        Q,
        R,
        S,
        T,
        U,
        V,
        W,
        X,
        Y,
        Z,
        Digit0,
        Digit1,
        Digit2,
        Digit3,
        Digit4,
        Digit5,
        Digit6,
        Digit7,
        Digit8,
        Digit9,
        Minus,
        Equal,
        LeftBracket,
        RightBracket,
        Backslash,
        Semicolon,
        Apostrophe,
        Comma,
        Period,
        Slash,
        Backquote,
        F1,
        F2,
        F3,
        F4,
        F5,
        F6,
        F7,
        F8,
        F9,
        F10,
        F11,
        F12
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

    // Keys held while a mouse button goes down.
    struct Modifiers
    {
        bool shift{};
        // Ctrl, or Command on macOS.
        bool shortcut{};
        bool alt{};

        bool operator==(const Modifiers&) const = default;
    };

    struct MousePressed
    {
        MouseButton button{};
        Modifiers   modifiers;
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
        // Option on macOS. AltGr counts as Ctrl and Alt together, as on Windows.
        bool alt{};

        bool operator==(const KeyPressed&) const = default;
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

    // Reads text such as "Ctrl+Shift+S", "Alt+Enter" or "F5". Ctrl means Command on macOS. Empty when a part is unknown.
    std::optional<KeyPressed> parse_shortcut(std::string_view text);
}
