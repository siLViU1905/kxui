#include "kxui/widgets/Collapsible.h"

#include <algorithm>
#include <functional>

#include "kxui/widgets/Control.h"
#include "kxui/widgets/Icon.h"

namespace kxui
{
    namespace details
    {
        class CollapsibleHeader : public Control
        {
        public:
            // The amount and the function that draws the title belong to the Collapsible and can change.
            CollapsibleHeader(std::string title, const Animated<float>& amount, const Collapsible::PaintFunction& paint,
                              std::function<void()> onToggle)
                : mTitle(std::move(title)), mAmount(amount), mPaint(paint), mOnToggle(std::move(onToggle))
            {
            }

            void Activate() override
            {
                mOnToggle();
            }

        protected:
            Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override
            {
                const auto& theme{layout.GetTheme()};
                const Vec2  text{layout.MeasureText(mTitle, theme.fontSize)};
                return Vec2{theme.collapsible.iconSize + theme.collapsible.iconGap + text.x, text.y} + theme.fieldPadding.Size();
            }

            void PaintContent(Painter& painter) const override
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

        private:
            CollapsibleState GetState(const Theme& theme) const
            {
                const auto&      style{theme.collapsible};
                const auto&      bounds{GetBounds()};
                const Rect       content{bounds.Inset(theme.fieldPadding)};
                CollapsibleState state;
                FillState(state);
                state.text = mTitle;
                state.textPosition = {content.x + style.iconSize + style.iconGap, content.y};
                state.arrow = {content.x, bounds.y + (bounds.height - style.iconSize) / 2.f, style.iconSize, style.iconSize};
                state.expanded = mAmount.Get();
                return state;
            }

            void PaintDefault(Painter& painter, const CollapsibleState& state) const
            {
                const auto& theme{painter.GetTheme()};
                const auto& style{theme.collapsible};
                PaintFocusRing(painter, state.bounds, theme.buttonRadius);
                painter.FillRect(state.bounds, mix(style.header.value_or(theme.button), style.headerHovered.value_or(theme.buttonHovered),
                                                   state.hover), theme.buttonRadius);
                // Turns at once, while the content still moves.
                paint_icon(painter, mAmount.GetTarget() > 0.f ? IconId::ChevronDown : IconId::ChevronRight, state.arrow, theme.text);
                painter.DrawString(state.textPosition, state.text, theme.fontSize, theme.text);
            }

            std::string                       mTitle;
            const Animated<float>&            mAmount;
            const Collapsible::PaintFunction& mPaint;
            std::function<void()>             mOnToggle;
        };
    }

    Collapsible::Collapsible(std::string title, std::unique_ptr<Widget> content) : mAmount(0.f)
    {
        mChildren.push_back(std::make_unique<details::CollapsibleHeader>(std::move(title), mAmount, mPaint,
                                                                         [this] { SetExpanded(!IsExpanded()); }));
        mChildren.push_back(std::move(content));
        for (const auto& child : mChildren)
            Adopt(*child);
        mChildren.back()->SetVisible(false);
    }

    std::span<const std::unique_ptr<Widget>> Collapsible::GetChildren() const
    {
        return mChildren;
    }

    bool Collapsible::IsExpanded() const
    {
        return mAmount.GetTarget() > 0.f;
    }

    void Collapsible::SetExpanded(bool expanded)
    {
        if (expanded == IsExpanded())
            return;

        mAmount.AnimateTo(expanded ? 1.f : 0.f, {.duration = GetContext() ? GetTheme().collapsible.duration : 0.f});
        if (expanded || !mAmount.IsRunning())
            mChildren.back()->SetVisible(expanded);
        InvalidateLayout();
        StartAnimating();
    }

    void Collapsible::SetPaintFunction(PaintFunction paint)
    {
        mPaint = std::move(paint);
        InvalidatePaint();
    }

    Vec2 Collapsible::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const Vec2 header{mChildren.front()->Measure(layout, maxWidth)};
        const Vec2 content{mChildren.back()->Measure(layout, maxWidth)};
        const float gap{layout.GetTheme().collapsible.contentGap};
        return {std::max(header.x, content.x), header.y + (gap + content.y) * mAmount.Get()};
    }

    void Collapsible::ArrangeContent(const Rect& bounds)
    {
        const float headerHeight{mChildren.front()->GetDesiredSize().y};
        mChildren.front()->Arrange({bounds.x, bounds.y, bounds.width, headerHeight});
        mChildren.back()->Arrange({
            bounds.x, bounds.y + headerHeight + GetTheme().collapsible.contentGap, bounds.width,
            mChildren.back()->GetDesiredSize().y
        });
    }

    void Collapsible::PaintContent(Painter& painter) const
    {
        mChildren.front()->Paint(painter);
        if (mAmount.Get() >= 1.f)
        {
            mChildren.back()->Paint(painter);
            return;
        }

        painter.PushClip(GetBounds());
        mChildren.back()->Paint(painter);
        painter.PopClip();
    }

    bool Collapsible::AnimateContent(float deltaTime)
    {
        if (!mAmount.IsRunning())
            return false;

        mAmount.Advance(deltaTime);
        InvalidateLayout();
        if (mAmount.Get() <= 0.f && !mAmount.IsRunning())
            mChildren.back()->SetVisible(false);
        return mAmount.IsRunning();
    }
}
