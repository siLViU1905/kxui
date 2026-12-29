#include "kxui/widgets/Slider.h"

#include <algorithm>
#include <cmath>

namespace kxui
{
    namespace details
    {
        constexpr float kSliderHeight{24.f};
        constexpr float kTrackHeight{6.f};
        constexpr float kThumbRadius{8.f};
        constexpr float kThumbHoverGrowth{2.f};
        constexpr float kKeyboardSteps{100.f};
    }

    Slider::Slider(float min, float max) : mMin(min), mMax(std::max(min, max)), mValue(min), mStep(0.f), mWidth(200.f)
    {
    }

    float Slider::GetValue() const
    {
        return mValue;
    }

    void Slider::SetValue(float value)
    {
        mValue = Constrain(value);
        InvalidatePaint();
    }

    void Slider::SetRange(float min, float max)
    {
        mMin = min;
        mMax = std::max(min, max);
        SetValue(mValue);
    }

    void Slider::SetStep(float step)
    {
        mStep = step;
        SetValue(mValue);
    }

    void Slider::SetWidth(float width)
    {
        mWidth = width;
        InvalidateLayout();
    }

    void Slider::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    Vec2 Slider::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return {mWidth, details::kSliderHeight};
    }

    void Slider::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        const float centerY{bounds.y + bounds.height / 2.f};
        const float travel{std::max(0.f, bounds.width - 2.f * details::kThumbRadius)};
        const float progress{mMax > mMin ? (mValue - mMin) / (mMax - mMin) : 0.f};
        const float thumbX{bounds.x + details::kThumbRadius + travel * progress};

        const Rect track{bounds.x, centerY - details::kTrackHeight / 2.f, bounds.width, details::kTrackHeight};
        painter.FillRect(track, theme.fieldBorder, details::kTrackHeight / 2.f);
        painter.FillRect({track.x, track.y, thumbX - track.x, track.height}, theme.accent, details::kTrackHeight / 2.f);

        const float radius{details::kThumbRadius + details::kThumbHoverGrowth * GetHoverAmount()};
        const Rect  thumb{thumbX - radius, centerY - radius, 2.f * radius, 2.f * radius};
        PaintFocusRing(painter, thumb, radius);
        painter.FillRect(thumb, theme.thumb, radius);
    }

    void Slider::HandlePress(Vec2 position, int clickCount)
    {
        HandleDrag(position);
    }

    bool Slider::HandlesDragging() const
    {
        return true;
    }

    void Slider::HandleDrag(Vec2 position)
    {
        const auto& bounds{GetBounds()};
        const float travel{bounds.width - 2.f * details::kThumbRadius};
        if (travel <= 0.f)
            return;

        const float progress{(position.x - bounds.x - details::kThumbRadius) / travel};
        ChangeValue(std::lerp(mMin, mMax, std::clamp(progress, 0.f, 1.f)));
    }

    bool Slider::HandleKey(const KeyPressed& event)
    {
        const float step{mStep > 0.f ? mStep : (mMax - mMin) / details::kKeyboardSteps};
        switch (event.key)
        {
            case Key::Left:
            case Key::Down: ChangeValue(mValue - step); return true;
            case Key::Right:
            case Key::Up: ChangeValue(mValue + step); return true;
            case Key::Home: ChangeValue(mMin); return true;
            case Key::End: ChangeValue(mMax); return true;
            default: return false;
        }
    }

    float Slider::Constrain(float value) const
    {
        if (mStep > 0.f)
            value = mMin + std::round((value - mMin) / mStep) * mStep;
        return std::clamp(value, mMin, mMax);
    }

    void Slider::ChangeValue(float value)
    {
        const float previous{mValue};
        SetValue(value);
        if (mValue == previous)
            return;

        // Copied because the handler may replace itself.
        if (const auto onChange{mOnChange})
            onChange(mValue);
    }
}
