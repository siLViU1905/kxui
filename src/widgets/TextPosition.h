#pragma once

#include <string_view>

#include "kxui/LayoutContext.h"

namespace kxui::details
{
    // Finds the codepoint boundary in a line of text that is closest to x.
    size_t find_text_position(const LayoutContext& layout, std::string_view line, float fontSize, float x);
}
