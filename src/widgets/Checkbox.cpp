#include "kxui/widgets/Checkbox.h"

#include <algorithm>

#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        constexpr float kBoxSize{20.f};
        constexpr float kBoxRadius{5.f};
        constexpr float kBoxBorder{1.f};
        constexpr float kTextGap{10.f};
        constexpr float kMarkWidth{2.f};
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
        const float duration{GetContext() ? GetContext()->GetTheme().interactionDuration * 1.5f : 0.f};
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

    Vec2 Checkbox::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        mTextSize = layout.MeasureText(mText, layout.GetTheme().fontSize);
        const float textWidth{mText.empty() ? 0.f : details::kTextGap + mTextSize.x};
        return {details::kBoxSize + textWidth, std::max(details::kBoxSize, mTextSize.y)};
    }

    void Checkbox::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        const float amount{mCheck.Get()};
        const Rect  box{bounds.x, bounds.y + (bounds.height - details::kBoxSize) / 2.f, details::kBoxSize, details::kBoxSize};

        PaintFocusRing(painter, box, details::kBoxRadius);
        const Color border{mix(theme.fieldBorder, theme.accent, std::max(amount, GetHoverAmount()))};
        painter.FillRect(box, border, details::kBoxRadius);
        painter.FillRect(box.Inset(Edges::all(details::kBoxBorder)), mix(theme.field, theme.accent, amount),
                         details::kBoxRadius - details::kBoxBorder);

        if (amount > 0.f)
        {
            const Vec2  start{box.Position() + Vec2{5.5f, 10.5f}};
            const Vec2  corner{box.Position() + Vec2{8.75f, 13.75f}};
            const Vec2  end{box.Position() + Vec2{14.5f, 6.5f}};
            const float first{std::min(1.f, amount / details::kShortStroke)};
            const float second{std::max(0.f, (amount - details::kShortStroke) / (1.f - details::kShortStroke))};
            painter.DrawLine(start, start + (corner - start) * first, details::kMarkWidth, theme.thumb);
            if (second > 0.f)
                painter.DrawLine(corner, corner + (end - corner) * second, details::kMarkWidth, theme.thumb);
        }

        painter.DrawString({box.x + box.width + details::kTextGap, bounds.y + (bounds.height - mTextSize.y) / 2.f}, mText,
                           theme.fontSize, theme.text);
    }

    bool Checkbox::AnimateContent(float deltaTime)
    {
        const bool interactionRunning{Control::AnimateContent(deltaTime)};
        mCheck.Advance(deltaTime);
        return interactionRunning || mCheck.IsRunning();
    }
}
