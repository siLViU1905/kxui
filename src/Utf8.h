#pragma once

#include <string>
#include <string_view>

namespace kxui::details
{
    // Consumes one codepoint from the front of text. Malformed input yields U+FFFD.
    char32_t next_codepoint(std::string_view& text);

    // Invalid codepoints are encoded as U+FFFD.
    std::string encode(char32_t codepoint);
}
