#include "kxui/widgets/Checkbox.h"

#include <algorithm>

#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        // The size of the box that the points of the check mark are given for.
        constexpr float kMarkGrid{20.f};
        // Part of the animation spent on the short stroke of the check mark.
        constexpr float kShortStroke{0.35f};
    }

    Checkbox::Checkbox(std::string text) : mText(std::move(text)), mChecked(false), mCheck(0.f)
    {
    }

    void Checkbox::Activate()
    {
        SetChecked(!mChecked);
        // Copied because the handler may replace itself.
        if (const auto onChange{mOnChange})
            onChange(mChecked);
    }

    bool Checkbox::IsChecked() const
    {
        return mChecked;
    }

    void Checkbox::SetChecked(bool checked)
    {
        mChecked = checked;
        const float duration{GetContext() ? GetTheme().interactionDuration * 1.5f : 0.f};
        mCheck.AnimateTo(checked ? 1.f : 0.f, {.duration = duration});
        StartAnimating();
    }

    void Checkbox::SetText(std::string text)
    {
        mText = std::move(text);
        InvalidateLayout();
    }

    void Checkbox::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    void Checkbox::SetPaintFunction(PaintFunction paint)
    {
        mPaint = std::move(paint);
        InvalidatePaint();
    }

    Vec2 Checkbox::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        const auto& style{theme.checkbox};
        mTextSize = layout.MeasureText(mText, theme.fontSize);
        const float textWidth{mText.empty() ? 0.f : style.textGap + mTextSize.x};
        return {style.size + textWidth, std::max(style.size, mTextSize.y)};
    }

    void Checkbox::PaintContent(Painter& painter) const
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

    CheckboxState Checkbox::GetState(const Theme& theme) const
    {
        const auto&   style{theme.checkbox};
        const auto&   bounds{GetBounds()};
        CheckboxState state;
        FillState(state);
        state.text = mText;
        state.box = {bounds.x, bounds.y + (bounds.height - style.size) / 2.f, style.size, style.size};
        state.textPosition = {state.box.x + state.box.width + style.textGap, bounds.y + (bounds.height - mTextSize.y) / 2.f};
        state.checked = mCheck.Get();
        return state;
    }

    void Checkbox::PaintDefault(Painter& painter, const CheckboxState& state) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.checkbox};
        const auto& box{state.box};
        const float amount{state.checked};
        const Color fill{style.fill.value_or(theme.accent)};
        const Color mark{style.mark.value_or(theme.thumb)};

        PaintFocusRing(painter, box, style.radius);
        const Color border{mix(style.border.value_or(theme.fieldBorder), fill, std::max(amount, state.hover))};
        painter.FillRect(box, border, style.radius);
        painter.FillRect(box.Inset(Edges::all(style.borderWidth)), mix(style.background.value_or(theme.field), fill, amount),
                         std::max(0.f, style.radius - style.borderWidth));

        if (amount > 0.f)
        {
            const float scale{style.size / details::kMarkGrid};
            const Vec2  start{box.Position() + Vec2{5.5f, 10.5f} * scale};
            const Vec2  corner{box.Position() + Vec2{8.75f, 13.75f} * scale};
            const Vec2  end{box.Position() + Vec2{14.5f, 6.5f} * scale};
            const float first{std::min(1.f, amount / details::kShortStroke)};
            const float second{std::max(0.f, (amount - details::kShortStroke) / (1.f - details::kShortStroke))};
            painter.DrawLine(start, start + (corner - start) * first, style.markWidth, mark);
            if (second > 0.f)
                painter.DrawLine(corner, corner + (end - corner) * second, style.markWidth, mark);
        }

        painter.DrawString(state.textPosition, state.text, theme.fontSize, theme.text);
    }

    bool Checkbox::AnimateContent(float deltaTime)
    {
        const bool interactionRunning{Control::AnimateContent(deltaTime)};
        mCheck.Advance(deltaTime);
        return interactionRunning || mCheck.IsRunning();
    }
}
