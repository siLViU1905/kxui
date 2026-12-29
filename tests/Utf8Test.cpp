#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "Utf8.h"

namespace details
{
    std::vector<char32_t> decode(std::string_view text)
    {
        std::vector<char32_t> result;
        while (!text.empty())
            result.push_back(kxui::details::next_codepoint(text));
        return result;
    }
}

TEST(Utf8, DecodesEveryLength)
{
    EXPECT_EQ(details::decode("a\xC8\x99\xE2\x82\xAC\xF0\x9F\x98\x80"),
              (std::vector<char32_t>{U'a', 0x219, 0x20AC, 0x1F600}));
}

TEST(Utf8, ReplacesMalformedInput)
{
    EXPECT_EQ(details::decode("\xFFz"), (std::vector<char32_t>{0xFFFD, U'z'}));
    EXPECT_EQ(details::decode("\xE2\x82"), (std::vector<char32_t>{0xFFFD}));
    EXPECT_EQ(details::decode("\xC0\x80"), (std::vector<char32_t>{0xFFFD}));
}

TEST(Utf8, EncodesWhatItDecodes)
{
    for (const char32_t codepoint : {U'a', char32_t{0x219}, char32_t{0x20AC}, char32_t{0x1F600}})
        EXPECT_EQ(details::decode(kxui::details::encode(codepoint)), std::vector<char32_t>{codepoint});
}
