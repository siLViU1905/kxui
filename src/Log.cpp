#include "Log.h"

#include <utility>

#ifdef KXUI_LOG_ENABLED
#include <cstdio>
#include <typeinfo>

#ifdef __GNUG__
#include <cstdlib>
#include <memory>

#include <cxxabi.h>
#endif

#include "kxui/widgets/Button.h"
#include "kxui/widgets/Label.h"
#endif

namespace kxui
{
#ifdef KXUI_LOG_ENABLED
    namespace details
    {
        std::function<void(const LogMessage&)> log_handler;
        LogLevel                               log_level{LogLevel::Info};

        std::string_view to_string(LogLevel level)
        {
            switch (level)
            {
                case LogLevel::Debug: return "debug";
                case LogLevel::Info: return "info";
                case LogLevel::Warning: return "warning";
            }
            return "";
        }

        std::string get_type_name(const Widget& widget)
        {
            const char* const name{typeid(widget).name()};
#ifdef __GNUG__
            const std::unique_ptr<char, void (*)(void*)> demangled{
                abi::__cxa_demangle(name, nullptr, nullptr, nullptr), std::free
            };
            std::string_view result{demangled ? demangled.get() : name};
#else
            std::string_view result{name};
#endif
            for (const std::string_view prefix : {"class ", "struct ", "kxui::", "details::"})
                if (result.starts_with(prefix))
                    result.remove_prefix(prefix.size());
            return std::string{result};
        }

        bool is_logged(LogLevel level)
        {
            return level >= log_level;
        }

        void write_log(LogLevel level, std::string_view source, std::string_view text)
        {
            if (!log_handler)
            {
                const auto line{std::format("[kxui] {} {}: {}\n", to_string(level), source, text)};
                std::fwrite(line.data(), 1, line.size(), stderr);
                return;
            }

            // Copied because the handler may replace itself.
            const auto handler{log_handler};
            handler({level, source, text});
        }

        std::string describe_widget(const Widget* widget)
        {
            if (!widget)
                return "nothing";

            auto result{get_type_name(*widget)};
            if (const auto* label{dynamic_cast<const Label*>(widget)})
                result += std::format(" \"{}\"", label->GetText());
            else if (const auto* button{dynamic_cast<const Button*>(widget)})
                result += std::format(" \"{}\"", button->GetText());
            return result;
        }

        std::string describe_states(const Widget& widget, const WidgetInteraction& interaction)
        {
            std::string result;
            for (const auto& [applies, state] : {
                     std::pair<bool, std::string_view>{&widget == interaction.focused, "focused"},
                     {&widget == interaction.hovered, "hovered"},
                     {&widget == interaction.pressed, "pressed"},
                     {!widget.IsVisible(), "hidden"},
                     {!widget.IsEnabled(), "disabled"}
                 })
                if (applies)
                    result += std::format("{}{}", result.empty() ? "" : ", ", state);
            return result;
        }

        void append_tree(std::string& result, const Widget& widget, const WidgetInteraction& interaction, size_t depth)
        {
            const auto& bounds{widget.GetBounds()};
            result += std::format("\n{:{}}{} at {:.0f},{:.0f} size {:.0f}x{:.0f}", "", 2 * depth, describe_widget(&widget),
                                  bounds.x, bounds.y, bounds.width, bounds.height);
            if (const auto states{describe_states(widget, interaction)}; !states.empty())
                result += std::format(" [{}]", states);
            for (const auto& child : widget.GetChildren())
                append_tree(result, *child, interaction, depth + 1);
        }

        std::string describe_tree(const Widget& widget, const WidgetInteraction& interaction)
        {
            std::string result;
            append_tree(result, widget, interaction, 1);
            return result;
        }
    }

    void set_log_handler(std::function<void(const LogMessage&)> handler)
    {
        details::log_handler = std::move(handler);
    }

    void set_log_level(LogLevel level)
    {
        details::log_level = level;
    }
#else
    void set_log_handler(std::function<void(const LogMessage&)>)
    {
    }

    void set_log_level(LogLevel)
    {
    }
#endif
}
