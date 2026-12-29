#include "kxui/widgets/ProgressBar.h"

#include <algorithm>

namespace kxui
{
    ProgressBar::ProgressBar(float value) : mValue(std::clamp(value, 0.f, 1.f)), mWidth(200.f)
    {
    }

    float ProgressBar::GetValue() const
    {
        return mValue.GetTarget();
    }

    void ProgressBar::SetValue(float value, const Transition& transition)
    {
        mValue.AnimateTo(std::clamp(value, 0.f, 1.f), GetContext() ? transition : kInstant);
        StartAnimating();
    }

    void ProgressBar::SetWidth(float width)
    {
        mWidth = width;
        InvalidateLayout();
    }

    Vec2 ProgressBar::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        constexpr float kHeight{8.f};
        return {mWidth, kHeight};
    }

    void ProgressBar::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        const float radius{bounds.height / 2.f};
        painter.FillRect(bounds, theme.fieldBorder, radius);
        painter.FillRect({bounds.x, bounds.y, bounds.width * mValue.Get(), bounds.height}, theme.accent, radius);
    }

    bool ProgressBar::AnimateContent(float deltaTime)
    {
        mValue.Advance(deltaTime);
        return mValue.IsRunning();
    }
}
