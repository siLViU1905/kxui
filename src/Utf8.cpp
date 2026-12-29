#include "Utf8.h"

#include <cstddef>

namespace kxui::details
{
    char32_t next_codepoint(std::string_view& text)
    {
        constexpr char32_t kReplacement{0xFFFD};

        const auto lead{static_cast<unsigned char>(text.front())};
        text.remove_prefix(1);
        if (lead < 0x80)
            return lead;

        size_t   continuationCount{};
        char32_t codepoint{};
        char32_t minimum{};
        if ((lead & 0xE0) == 0xC0)
        {
            continuationCount = 1;
            codepoint = lead & 0x1F;
            minimum = 0x80;
        }
        else if ((lead & 0xF0) == 0xE0)
        {
            continuationCount = 2;
            codepoint = lead & 0x0F;
            minimum = 0x800;
        }
        else if ((lead & 0xF8) == 0xF0)
        {
            continuationCount = 3;
            codepoint = lead & 0x07;
            minimum = 0x10000;
        }
        else
            return kReplacement;

        for (size_t i{}; i < continuationCount; ++i)
        {
            if (text.empty() || (static_cast<unsigned char>(text.front()) & 0xC0) != 0x80)
                return kReplacement;

            codepoint = (codepoint << 6) | (static_cast<unsigned char>(text.front()) & 0x3F);
            text.remove_prefix(1);
        }

        const bool surrogate{codepoint >= 0xD800 && codepoint <= 0xDFFF};
        if (codepoint < minimum || codepoint > 0x10FFFF || surrogate)
            return kReplacement;

        return codepoint;
    }
}
