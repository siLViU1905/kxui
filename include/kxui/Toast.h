#pragma once

#include <functional>
#include <optional>
#include <string>

#include "kxui/Geometry.h"

namespace kxui
{
    // A message in the lower right corner that goes away on its own, for Context::ShowToast.
    struct Toast
    {
        std::string           text;
        // The text of a button such as "Undo", which closes the message and calls onAction. Without a text there is none.
        std::string           action;
        std::function<void()> onAction;
        // Seconds until the message closes, which waits while the pointer is over it. Zero leaves that to the user.
        float                 duration{5.f};
        // Of the bar at the left edge. The accent of the theme when empty.
        std::optional<Color>  color;
    };
}
