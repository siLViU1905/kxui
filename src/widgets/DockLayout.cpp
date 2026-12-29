#include "DockLayout.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <optional>

namespace kxui::details
{
    constexpr std::string_view kHeader{"kxui-dock"};
    constexpr int              kVersion{1};
    // Everything is stored as integers, so the format does not depend on the locale.
    constexpr float            kRatioScale{10'000.f};
    constexpr int              kMaxDepth{64};
    constexpr int              kMaxTabs{4096};

    std::string quote(std::string_view text)
    {
        std::string result{'"'};
        for (const char c : text)
        {
            if (c == '"' || c == '\\')
                result += '\\';
            result += c;
        }
        return result + '"';
    }

    void write_node(std::string& output, const DockLayoutNode& node, int depth)
    {
        const std::string indent(static_cast<size_t>(depth) * 2, ' ');
        if (node.children.empty())
        {
            output += std::format("{}tabs {} {}", indent, node.selected, node.titles.size());
            for (const auto& title : node.titles)
                output += ' ' + quote(title);
            output += '\n';
            return;
        }

        output += std::format("{}split {} {}\n", indent, node.sideBySide ? "row" : "column",
                              std::lround(node.ratio * kRatioScale));
        for (const auto& child : node.children)
            write_node(output, child, depth + 1);
    }

    std::string write_dock_layout(const DockLayout& layout)
    {
        auto output{std::format("{} {}\nmain\n", kHeader, kVersion)};
        write_node(output, layout.root, 1);
        for (const auto& [root, rect] : layout.windows)
        {
            output += std::format("window {} {} {} {}\n", std::lround(rect.x), std::lround(rect.y), std::lround(rect.width),
                                  std::lround(rect.height));
            write_node(output, root, 1);
        }
        return output;
    }

    class DockLayoutReader
    {
    public:
        explicit DockLayoutReader(std::string_view text) : mText(text)
        {
        }

        std::optional<DockLayout> Read()
        {
            if (ReadWord() != kHeader || ReadNumber() != kVersion || ReadWord() != "main")
                return std::nullopt;

            DockLayout layout;
            if (!ReadNode(layout.root, 0))
                return std::nullopt;

            for (auto word{ReadWord()}; !word.empty(); word = ReadWord())
            {
                const auto x{ReadNumber()};
                const auto y{ReadNumber()};
                const auto width{ReadNumber()};
                const auto height{ReadNumber()};
                auto&      window{layout.windows.emplace_back()};
                if (word != "window" || !x || !y || !width || !height || *width <= 0 || *height <= 0 ||
                    !ReadNode(window.root, 0))
                    return std::nullopt;
                window.rect = {
                    static_cast<float>(*x), static_cast<float>(*y), static_cast<float>(*width), static_cast<float>(*height)
                };
            }
            return layout;
        }

    private:
        void SkipSpace()
        {
            mText.remove_prefix(std::min(mText.find_first_not_of(" \r\n\t"), mText.size()));
        }

        std::string_view ReadWord()
        {
            SkipSpace();
            const auto word{mText.substr(0, mText.find_first_of(" \r\n\t"))};
            mText.remove_prefix(word.size());
            return word;
        }

        std::optional<int> ReadNumber()
        {
            const auto word{ReadWord()};
            int        value{};
            const auto [end, error]{std::from_chars(word.data(), word.data() + word.size(), value)};
            if (error != std::errc{} || end != word.data() + word.size())
                return std::nullopt;
            return value;
        }

        std::optional<std::string> ReadQuoted()
        {
            SkipSpace();
            if (!mText.starts_with('"'))
                return std::nullopt;

            std::string result;
            for (size_t i{1}; i < mText.size(); ++i)
            {
                if (mText[i] == '"')
                {
                    mText.remove_prefix(i + 1);
                    return result;
                }
                if (mText[i] == '\\' && ++i == mText.size())
                    break;
                result += mText[i];
            }
            return std::nullopt;
        }

        bool ReadNode(DockLayoutNode& node, int depth)
        {
            if (depth > kMaxDepth)
                return false;

            const auto kind{ReadWord()};
            if (kind == "split")
            {
                const auto direction{ReadWord()};
                const auto ratio{ReadNumber()};
                if ((direction != "row" && direction != "column") || !ratio)
                    return false;

                node.sideBySide = direction == "row";
                node.ratio = static_cast<float>(*ratio) / kRatioScale;
                node.children.resize(2);
                return ReadNode(node.children[0], depth + 1) && ReadNode(node.children[1], depth + 1);
            }

            const auto selected{ReadNumber()};
            const auto count{ReadNumber()};
            if (kind != "tabs" || !selected || *selected < 0 || !count || *count < 0 || *count > kMaxTabs)
                return false;

            node.selected = static_cast<size_t>(*selected);
            for (int i{}; i < *count; ++i)
            {
                auto title{ReadQuoted()};
                if (!title)
                    return false;
                node.titles.push_back(std::move(*title));
            }
            return true;
        }

        std::string_view mText;
    };

    Result<DockLayout> read_dock_layout(std::string_view text)
    {
        auto layout{DockLayoutReader{text}.Read()};
        if (!layout)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The text is not a valid dock layout"});
        return std::move(*layout);
    }
}
