#pragma once

#include <format>
#include <string>
#include <string_view>

#include "kxui/Log.h"

namespace kxui
{
    class Widget;
}

namespace kxui::details
{
    // Defined by CMake for the Debug configuration.
#ifdef KXUI_LOG_ENABLED
    inline constexpr bool kLogEnabled{true};
#else
    inline constexpr bool kLogEnabled{false};
#endif

    // Only defined when logging is enabled.
    bool is_logged(LogLevel level);
    void write_log(LogLevel level, std::string_view source, std::string_view text);

    // The type of the widget, with its text if it is a label or a button.
    std::string describe_widget(const Widget* widget);
    // The widgets that the user is interacting with.
    struct WidgetInteraction
    {
        const Widget* focused{};
        const Widget* hovered{};
        const Widget* pressed{};
    };

    // Such as "focused, disabled", or empty when nothing about the widget is special.
    std::string describe_states(const Widget& widget, const WidgetInteraction& interaction);
    // One line for the widget and every one inside of it.
    std::string describe_tree(const Widget& widget, const WidgetInteraction& interaction);
}

// Takes a LogLevel without its scope, the source, and the arguments of std::format. They are only evaluated when the message
// is logged, and other builds than Debug contain no code for it.
#define KXUI_LOG(level, source, ...) \
    do \
    { \
        if constexpr (::kxui::details::kLogEnabled) \
            if (::kxui::details::is_logged(::kxui::LogLevel::level)) \
                ::kxui::details::write_log(::kxui::LogLevel::level, source, std::format(__VA_ARGS__)); \
    } \
    while (false)
