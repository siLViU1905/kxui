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

        const std::string& GetText() const;
        void               SetText(std::string text);
        // Unset values follow the theme.
        void               SetFontSize(std::optional<float> fontSize);
        void               SetFont(std::optional<FontId> font);
        void               SetColor(std::optional<Color> color);
        // On by default. Without wrapping, long text is as wide as it needs to be.
        void               SetWrap(bool wrap);
        // Off by default. Ends lines that are too long with an ellipsis instead of wrapping them.
        void               SetElide(bool elide);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;

    private:
        std::string           mText;
        std::string           mLines;
        std::optional<float>  mFontSize;
        std::optional<Color>  mColor;
        std::optional<FontId> mFont;
        bool                  mWrap;
        bool                  mElide;
    };
}
