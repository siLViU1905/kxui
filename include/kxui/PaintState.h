#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string_view>

#include "kxui/Geometry.h"

namespace kxui
{
    class Painter;
    enum class IconId : uint8_t;

    // What a widget passes to the function that draws it in place of its own look. Only valid during the call. The size of
    // the widget and its reaction to the user stay the same, so what the theme says about sizes still applies.
    struct PaintState
    {
        Rect bounds;
        // A disabled widget is already faded by its opacity.
        bool enabled{true};
        // Draws the usual look, for functions that only add something below or above it.
        std::function<void()> paintDefault;
    };

    // The amounts go from 0 to 1 as the state becomes active.
    struct ControlState : PaintState
    {
        float hover{};
        float press{};
        // Follows the keyboard focus. The function has to show it, because the usual ring is part of the look.
        float focus{};
    };

    struct ButtonState : ControlState
    {
        std::string_view      text;
        // The usual place of the text, which is centered together with the icon.
        Vec2                  textPosition;
        std::optional<IconId> icon;
        Rect                  iconBounds;
    };

    struct CheckboxState : ControlState
    {
        std::string_view text;
        Vec2             textPosition;
        // The usual place of the box.
        Rect             box;
        // Goes from 0 to 1 as the check mark appears.
        float            checked{};
    };

    // One option of a RadioGroup.
    struct RadioState : ControlState
    {
        size_t           index{};
        std::string_view text;
        Vec2             textPosition;
        // The usual place of the circle.
        Rect             circle;
        // Goes from 0 to 1 as the option becomes the selected one.
        float            selected{};
    };

    struct SliderState : ControlState
    {
        float value{};
        // Where the value lies in the range, from 0 to 1.
        float progress{};
        Rect  track;
        // The center of the thumb. The pointer drags this point, so the thumb should be drawn here.
        Vec2  thumb;
    };

    struct ProgressBarState : PaintState
    {
        // From 0 to 1, including the animation.
        float progress{};
    };
}
