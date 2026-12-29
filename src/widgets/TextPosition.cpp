#include "TextPosition.h"

#include "../Utf8.h"

namespace kxui::details
{
    size_t find_text_position(const LayoutContext& layout, std::string_view line, float fontSize, float x)
    {
        float offset{};
        for (auto rest{line}; !rest.empty();)
        {
            const auto  before{rest};
            next_codepoint(rest);
            const float advance{layout.MeasureText(before.substr(0, before.size() - rest.size()), fontSize).x};
            if (x < offset + advance / 2.f)
                return line.size() - before.size();
            offset += advance;
        }
        return line.size();
    }
}
