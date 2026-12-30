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

    void ProgressBar::SetPaintFunction(PaintFunction paint)
    {
        mPaint = std::move(paint);
        InvalidatePaint();
    }

    Vec2 ProgressBar::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return {mWidth, layout.GetTheme().progressBar.height};
    }

    void ProgressBar::PaintContent(Painter& painter) const
    {
        if (!mPaint)
        {
            PaintDefault(painter);
            return;
        }
        ProgressBarState state;
        state.bounds = GetBounds();
        state.enabled = IsEnabled();
        state.paintDefault = [this, &painter] { PaintDefault(painter); };
        state.progress = mValue.Get();
        mPaint(painter, state);
    }

    void ProgressBar::PaintDefault(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.progressBar};
        const auto& bounds{GetBounds()};
        const float radius{style.radius.value_or(bounds.height / 2.f)};
        painter.FillRect(bounds, style.track.value_or(theme.fieldBorder), radius);
        painter.FillRect({bounds.x, bounds.y, bounds.width * mValue.Get(), bounds.height}, style.fill.value_or(theme.accent),
                         radius);
    }

    bool ProgressBar::AnimateContent(float deltaTime)
    {
        mValue.Advance(deltaTime);
        return mValue.IsRunning();
    }
}
