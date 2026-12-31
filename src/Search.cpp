#include "Search.h"

#include <algorithm>

#include "Utf8.h"

namespace kxui::details
{
    char32_t fold_case(char32_t codepoint)
    {
        const auto isIn{[codepoint](char32_t first, char32_t last) { return codepoint >= first && codepoint <= last; }};
        if (isIn(U'A', U'Z') || (isIn(0xC0, 0xDE) && codepoint != 0xD7) || isIn(0x391, 0x3A9) || isIn(0x410, 0x42F))
            return codepoint + 0x20;
        if (isIn(0x400, 0x40F))
            return codepoint + 0x50;

        // Here both cases of a letter follow each other.
        const bool evenUpper{
            (isIn(0x100, 0x137) && codepoint != 0x130) || isIn(0x14A, 0x177) || isIn(0x1DE, 0x1EF) ||
            isIn(0x1F8, 0x21F) || isIn(0x222, 0x233) || isIn(0x460, 0x481) || isIn(0x48A, 0x4BF) || isIn(0x4D0, 0x52F) ||
            isIn(0x1E00, 0x1E95) || isIn(0x1EA0, 0x1EFF)
        };
        const bool oddUpper{isIn(0x139, 0x148) || isIn(0x179, 0x17E) || isIn(0x1CD, 0x1DC) || isIn(0x4C1, 0x4CE)};
        if (oddUpper)
            return codepoint % 2 == 1 ? codepoint + 1 : codepoint;
        return evenUpper && codepoint % 2 == 0 ? codepoint + 1 : codepoint;
    }

    std::string fold_case(std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        while (!text.empty())
            result += encode(fold_case(next_codepoint(text)));
        return result;
    }

    bool matches_search(std::string_view text, std::string_view query)
    {
        while (true)
        {
            query.remove_prefix(std::min(query.find_first_not_of(' '), query.size()));
            if (query.empty())
                return true;

            const auto word{query.substr(0, query.find(' '))};
            if (!text.contains(word))
                return false;
            query.remove_prefix(word.size());
        }
    }
}
