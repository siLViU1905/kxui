#include "kxui/widgets/Slider.h"

#include <algorithm>
#include <cmath>

namespace kxui
{
    namespace details
    {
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

    void Slider::SetPaintFunction(PaintFunction paint)
    {
        mPaint = std::move(paint);
        InvalidatePaint();
    }

    Vec2 Slider::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& style{layout.GetTheme().slider};
        return {mWidth, std::max(style.height, 2.f * style.thumbRadius)};
    }

    void Slider::PaintContent(Painter& painter) const
    {
        auto state{GetState(painter.GetTheme())};
        if (!mPaint)
        {
            PaintDefault(painter, state);
            return;
        }
        state.paintDefault = [this, &painter, &state] { PaintDefault(painter, state); };
        mPaint(painter, state);
    }

    SliderState Slider::GetState(const Theme& theme) const
    {
        const auto& style{theme.slider};
        const auto& bounds{GetBounds()};
        const float centerY{bounds.y + bounds.height / 2.f};
        const float travel{std::max(0.f, bounds.width - 2.f * style.thumbRadius)};
        SliderState state;
        FillState(state);
        state.value = mValue;
        state.progress = mMax > mMin ? (mValue - mMin) / (mMax - mMin) : 0.f;
        state.track = {bounds.x, centerY - style.trackHeight / 2.f, bounds.width, style.trackHeight};
        state.thumb = {bounds.x + style.thumbRadius + travel * state.progress, centerY};
        return state;
    }

    void Slider::PaintDefault(Painter& painter, const SliderState& state) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.slider};
        const auto& track{state.track};
        const float trackRadius{style.trackRadius.value_or(style.trackHeight / 2.f)};
        painter.FillRect(track, style.track.value_or(theme.fieldBorder), trackRadius);
        painter.FillRect({track.x, track.y, state.thumb.x - track.x, track.height}, style.fill.value_or(theme.accent), trackRadius);

        const float radius{style.thumbRadius + style.thumbHoverGrowth * state.hover};
        const Rect  thumb{state.thumb.x - radius, state.thumb.y - radius, 2.f * radius, 2.f * radius};
        PaintFocusRing(painter, thumb, radius);
        painter.FillRect(thumb, style.thumb.value_or(theme.thumb), radius);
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
        const float thumbRadius{GetTheme().slider.thumbRadius};
        const float travel{bounds.width - 2.f * thumbRadius};
        if (travel <= 0.f)
            return;

        const float progress{(position.x - bounds.x - thumbRadius) / travel};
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
