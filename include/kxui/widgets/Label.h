#pragma once

#include <optional>
#include <string>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    class Label : public Widget
    {
    public:
        explicit Label(std::string text);

        void Paint(Painter& painter) const override;

        const std::string& GetText() const;
        void               SetText(std::string text);
        // Unset values follow the theme.
        void               SetFontSize(std::optional<float> fontSize);
        void               SetColor(std::optional<Color> color);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout) override;

    private:
        std::string          mText;
        std::optional<float> mFontSize;
        std::optional<Color> mColor;
    };
}
