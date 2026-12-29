#pragma once

#include <string_view>

namespace kxui::details
{
    // Consumes one codepoint from the front of text. Malformed input yields U+FFFD.
    char32_t next_codepoint(std::string_view& text);
}
