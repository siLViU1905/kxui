#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

// Only a Debug build of kxui logs, whatever the build type of the application is. In the other builds the functions still
// exist, but do nothing.
namespace kxui
{
    enum class LogLevel : uint8_t
    {
        // What happens many times per second, such as layout and hovering.
        Debug,
        Info,
        // Something was ignored or cannot be shown.
        Warning
    };

    struct LogMessage
    {
        LogLevel         level{};
        // The part of the library, such as "context" or "font".
        std::string_view source;
        std::string_view text;
    };

    // Receives the messages instead of stderr, and an empty handler brings back stderr. The views are only valid during the
    // call. The handler can run in the middle of a layout, so it must not call kxui or change widgets. Not synchronized, so
    // set it before other threads use kxui.
    void set_log_handler(std::function<void(const LogMessage&)> handler);

    // Leaves out the messages below level. Info is the default.
    void set_log_level(LogLevel level);
}
