#pragma once

#include "kxui/widgets/ColorEdit.h"
#include "kxui/widgets/Control.h"

namespace kxui::details
{
    // A field that shows a color with its code, and opens a ColorEdit below it.
    class ColorField : public Control
    {
    public:
        using OnChange = ColorEdit::OnChange;

        ColorField(Color color, bool alpha);

        void Activate() override;

        void SetColor(Color color);
        void SetOnChange(OnChange onChange);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;

    private:
        Color    mColor;
        bool     mAlpha;
        OnChange mOnChange;
    };
}
