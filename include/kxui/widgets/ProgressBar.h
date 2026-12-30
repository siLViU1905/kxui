#pragma once

#include "kxui/PaintState.h"
#include "kxui/widgets/Widget.h"

namespace kxui
{
    class ProgressBar : public Widget
    {
    public:
        using PaintFunction = std::function<void(Painter&, const ProgressBarState&)>;

        explicit ProgressBar(float value);

        float GetValue() const;
        // Between 0 and 1.
        void  SetValue(float value, const Transition& transition = {});
        void  SetWidth(float width);
        // Draws the bar instead of its usual look. An empty function brings that back.
        void  SetPaintFunction(PaintFunction paint);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        bool AnimateContent(float deltaTime) override;

    private:
        void PaintDefault(Painter& painter) const;

        Animated<float> mValue;
        float           mWidth;
        PaintFunction   mPaint;
    };
}
