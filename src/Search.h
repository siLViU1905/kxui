#pragma once

#include <string>
#include <string_view>

namespace kxui::details
{
    // Turns upper case into lower case for the alphabets of Latin, Greek and Cyrillic. Other characters stay the same.
    char32_t    fold_case(char32_t codepoint);
    std::string fold_case(std::string_view text);

    // Whether every word of the query is somewhere in the text. Both have to be folded before.
    bool matches_search(std::string_view text, std::string_view query);
}
