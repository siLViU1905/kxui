#include "kxui/Input.h"

#include <charconv>
#include <string>
#include <utility>

#include "InputKeys.h"

namespace kxui
{
    namespace details
    {
        constexpr std::pair<std::string_view, Key> kKeyNames[]{
            {"tab", Key::Tab},
            {"enter", Key::Enter},
            {"return", Key::Enter},
            {"space", Key::Space},
            {"escape", Key::Escape},
            {"esc", Key::Escape},
            {"backspace", Key::Backspace},
            {"delete", Key::Delete},
            {"del", Key::Delete},
            {"insert", Key::Insert},
            {"ins", Key::Insert},
            {"left", Key::Left},
            {"right", Key::Right},
            {"up", Key::Up},
            {"down", Key::Down},
            {"home", Key::Home},
            {"end", Key::End},
            {"pageup", Key::PageUp},
            {"pgup", Key::PageUp},
            {"pagedown", Key::PageDown},
            {"pgdn", Key::PageDown}
        };

        // Lowercase and without spaces.
        std::string normalize(std::string_view text)
        {
            std::string result{text};
            std::erase(result, ' ');
            for (char& character : result)
                if (character >= 'A' && character <= 'Z')
                    character = static_cast<char>(character - 'A' + 'a');
            return result;
        }

        Key find_named_key(std::string_view name)
        {
            if (name.size() == 1)
                return find_character_key(static_cast<unsigned char>(name.front()));

            if (name.starts_with('f'))
            {
                int               number{};
                const auto* const end{name.data() + name.size()};
                const auto        parsed{std::from_chars(name.data() + 1, end, number)};
                if (parsed.ec == std::errc{} && parsed.ptr == end && number >= 1 && number <= 12)
                    return offset_key(Key::F1, number - 1);
            }

            for (const auto& [known, key] : kKeyNames)
                if (known == name)
                    return key;
            return Key::Unknown;
        }

        Key offset_key(Key first, int offset)
        {
            return static_cast<Key>(static_cast<int>(first) + offset);
        }

        Key find_character_key(char32_t character)
        {
            if (character >= U'a' && character <= U'z')
                return offset_key(Key::A, static_cast<int>(character - U'a'));
            if (character >= U'A' && character <= U'Z')
                return offset_key(Key::A, static_cast<int>(character - U'A'));
            if (character >= U'0' && character <= U'9')
                return offset_key(Key::Digit0, static_cast<int>(character - U'0'));

            switch (character)
            {
                case U'-': return Key::Minus;
                case U'=': return Key::Equal;
                case U'[': return Key::LeftBracket;
                case U']': return Key::RightBracket;
                case U'\\': return Key::Backslash;
                case U';': return Key::Semicolon;
                case U'\'': return Key::Apostrophe;
                case U',': return Key::Comma;
                case U'.': return Key::Period;
                case U'/': return Key::Slash;
                case U'`': return Key::Backquote;
                default: return Key::Unknown;
            }
        }

        bool types_text(const KeyPressed& event)
        {
            // Unknown keys can type characters that have no Key.
            const bool character{
                event.key == Key::Unknown || event.key == Key::Space || (event.key >= Key::A && event.key <= Key::Backquote)
            };
#ifdef __APPLE__
            return character && !event.shortcut;
#else
            // Either none of them or both, which is AltGr.
            return character && event.shortcut == event.alt;
#endif
        }
    }

    std::optional<KeyPressed> parse_shortcut(std::string_view text)
    {
        KeyPressed result;
        for (size_t end{text.find('+')}; end != std::string_view::npos; end = text.find('+'))
        {
            const auto modifier{details::normalize(text.substr(0, end))};
            if (modifier == "ctrl" || modifier == "cmd")
                result.shortcut = true;
            else if (modifier == "shift")
                result.shift = true;
            else if (modifier == "alt" || modifier == "option")
                result.alt = true;
            else
                return std::nullopt;
            text.remove_prefix(end + 1);
        }

        result.key = details::find_named_key(details::normalize(text));
        if (result.key == Key::Unknown)
            return std::nullopt;
        return result;
    }
}
