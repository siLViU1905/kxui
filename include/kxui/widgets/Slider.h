#pragma once

#include <functional>

#include "kxui/widgets/Control.h"

namespace kxui
{
    class Slider : public Control
    {
    public:
        using OnChange = std::function<void(float)>;
        using PaintFunction = std::function<void(Painter&, const SliderState&)>;

        Slider(float min, float max);

        float GetValue() const;
        // Clamps to the range and rounds to the step. Does not call OnChange.
        void  SetValue(float value);
        void  SetRange(float min, float max);
        // Zero makes the slider continuous.
        void  SetStep(float step);
        void  SetWidth(float width);
        // Called when the user moves the slider.
        void  SetOnChange(OnChange onChange);
        // Draws the slider instead of its usual look. An empty function brings that back.
        void  SetPaintFunction(PaintFunction paint);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        bool HandlesDragging() const override;
        bool HandleKey(const KeyPressed& event) override;

    private:
        float       Constrain(float value) const;
        void        ChangeValue(float value);
        SliderState GetState(const Theme& theme) const;
        void        PaintDefault(Painter& painter, const SliderState& state) const;

        float         mMin;
        float         mMax;
        float         mValue;
        float         mStep;
        float         mWidth;
        OnChange      mOnChange;
        PaintFunction mPaint;
    };
}
