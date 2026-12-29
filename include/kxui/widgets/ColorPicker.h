#pragma once

#include <functional>

#include "kxui/Hsv.h"
#include "kxui/widgets/Control.h"

namespace kxui
{
    // A saturation and value field next to a hue bar. With the keyboard, the arrows move inside the field and
    // Shift with Up or Down changes the hue.
    class ColorPicker : public Control
    {
    public:
        using OnChange = std::function<void(Color)>;

        explicit ColorPicker(Color color);

        Color GetColor() const;
        // Keeps the alpha of color. Does not call OnChange.
        void  SetColor(Color color);
        void  SetSize(Vec2 size);
        // Adds a bar for the alpha.
        void  SetAlphaEnabled(bool enabled);
        // Called when the user picks a color.
        void  SetOnChange(OnChange onChange);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        bool HandlesDragging() const override;
        bool HandleKey(const KeyPressed& event) override;

    private:
        enum class Part : uint8_t
        {
            Field,
            Hue,
            Alpha
        };

        Rect GetPartBounds(Part part) const;
        void Pick(const Hsv& hsv, uint8_t alpha);

        // Kept as HSV because the hue of grays is lost in RGB.
        Hsv      mHsv;
        uint8_t  mAlpha;
        Vec2     mSize;
        bool     mAlphaEnabled;
        Part     mDragged;
        OnChange mOnChange;
    };
}
