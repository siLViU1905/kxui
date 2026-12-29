#include "kxui/widgets/Collapsible.h"

#include <algorithm>
#include <functional>

#include "kxui/widgets/Control.h"
#include "kxui/widgets/Icon.h"

namespace kxui
{
    namespace details
    {
        constexpr float      kArrowSize{16.f};
        constexpr float      kArrowGap{6.f};
        constexpr float      kHeaderGap{6.f};
        constexpr Transition kExpandTransition{.duration = 0.18f};

        class CollapsibleHeader : public Control
        {
        public:
            CollapsibleHeader(std::string title, const Collapsible& owner, std::function<void()> onToggle)
                : mTitle(std::move(title)), mOwner(owner), mOnToggle(std::move(onToggle))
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
                return Vec2{kArrowSize + kArrowGap + text.x, text.y} + theme.fieldPadding.Size();
            }

            void PaintContent(Painter& painter) const override
            {
                const auto& theme{painter.GetTheme()};
                const auto& bounds{GetBounds()};
                const Rect  content{bounds.Inset(theme.fieldPadding)};

                PaintFocusRing(painter, bounds, theme.buttonRadius);
                painter.FillRect(bounds, mix(theme.button, theme.buttonHovered, GetHoverAmount()), theme.buttonRadius);
                paint_icon(painter, mOwner.IsExpanded() ? IconId::ChevronDown : IconId::ChevronRight,
                           {content.x, bounds.y + (bounds.height - kArrowSize) / 2.f, kArrowSize, kArrowSize}, theme.text);
                painter.DrawString({content.x + kArrowSize + kArrowGap, content.y}, mTitle, theme.fontSize, theme.text);
            }

        private:
            std::string           mTitle;
            const Collapsible&    mOwner;
            std::function<void()> mOnToggle;
        };
    }

    Collapsible::Collapsible(std::string title, std::unique_ptr<Widget> content) : mAmount(0.f)
    {
        mChildren.push_back(std::make_unique<details::CollapsibleHeader>(std::move(title), *this,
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

        mAmount.AnimateTo(expanded ? 1.f : 0.f, GetContext() ? details::kExpandTransition : kInstant);
        if (expanded || !mAmount.IsRunning())
            mChildren.back()->SetVisible(expanded);
        InvalidateLayout();
        StartAnimating();
    }

    Vec2 Collapsible::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const Vec2 header{mChildren.front()->Measure(layout, maxWidth)};
        const Vec2 content{mChildren.back()->Measure(layout, maxWidth)};
        return {std::max(header.x, content.x), header.y + (details::kHeaderGap + content.y) * mAmount.Get()};
    }

    void Collapsible::ArrangeContent(const Rect& bounds)
    {
        const float headerHeight{mChildren.front()->GetDesiredSize().y};
        mChildren.front()->Arrange({bounds.x, bounds.y, bounds.width, headerHeight});
        mChildren.back()->Arrange({
            bounds.x, bounds.y + headerHeight + details::kHeaderGap, bounds.width, mChildren.back()->GetDesiredSize().y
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
