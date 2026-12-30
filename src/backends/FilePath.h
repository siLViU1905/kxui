#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace kxui::details
{
    // Windows would read plain char strings in the ANSI code page instead of UTF-8.
    inline std::filesystem::path to_path(std::string_view utf8)
    {
        return {std::u8string(utf8.begin(), utf8.end())};
    }
}
