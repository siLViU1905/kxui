#pragma once

#include "kxui/widgets/Widget.h"

namespace kxui
{
    class ProgressBar : public Widget
    {
    public:
        explicit ProgressBar(float value);

        float GetValue() const;
        // Between 0 and 1.
        void  SetValue(float value, const Transition& transition = {});
        void  SetWidth(float width);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        bool AnimateContent(float deltaTime) override;

    private:
        Animated<float> mValue;
        float           mWidth;
    };
}
