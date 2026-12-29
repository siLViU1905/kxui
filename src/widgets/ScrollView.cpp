#include "kxui/widgets/ScrollView.h"

#include <algorithm>
#include <utility>

#include "ScrollBar.h"

namespace kxui
{
    namespace details
    {
        constexpr float      kLineHeight{56.f};
        constexpr float      kRevealMargin{8.f};
        constexpr Transition kScrollTransition{.duration = 0.18f};
    }

    ScrollView::ScrollView(std::unique_ptr<Widget> content) : mBar(nullptr), mScroll(0.f), mHeight(200.f), mFitContent(false)
    {
        auto bar{std::make_unique<details::ScrollBar>([this](float offset) { ScrollTo(offset); })};
        mBar = bar.get();

        Adopt(*content);
        Adopt(*bar);
        mChildren.push_back(std::move(content));
        mChildren.push_back(std::move(bar));
    }

    bool ScrollView::IsOpaque() const
    {
        return true;
    }

    std::span<const std::unique_ptr<Widget>> ScrollView::GetChildren() const
    {
        return mChildren;
    }

    void ScrollView::SetContent(std::unique_ptr<Widget> content)
    {
        Adopt(*content);
        Retire(std::exchange(mChildren.front(), std::move(content)));
        mScroll = Animated{0.f};
    }

    void ScrollView::SetHeight(float height)
    {
        mHeight = height;
        mFitContent = false;
        InvalidateLayout();
    }

    void ScrollView::SetMaxHeight(float height)
    {
        mHeight = height;
        mFitContent = true;
        InvalidateLayout();
    }

    float ScrollView::GetScroll() const
    {
        return mScroll.Get();
    }

    float ScrollView::GetMaxScroll() const
    {
        return std::max(0.f, mChildren.front()->GetDesiredSize().y - GetBounds().height);
    }

    void ScrollView::ScrollTo(float offset, const Transition& transition)
    {
        mScroll.AnimateTo(std::clamp(offset, 0.f, GetMaxScroll()), transition);
        StartAnimating();
        if (IsArranged())
            ArrangeContent(GetBounds());
    }

    Vec2 ScrollView::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        // Always leaves room for the bar, because whether it shows depends on the wrapped height.
        for (const auto& child : mChildren)
            child->Measure(layout, maxWidth - details::ScrollBar::kWidth);
        const Vec2 content{mChildren.front()->GetDesiredSize()};
        return {content.x + details::ScrollBar::kWidth, mFitContent ? std::min(content.y, mHeight) : mHeight};
    }

    void ScrollView::ArrangeContent(const Rect& bounds)
    {
        const float maxScroll{GetMaxScroll()};
        if (mScroll.GetTarget() > maxScroll)
            mScroll = Animated{maxScroll};

        auto&       content{*mChildren.front()};
        const float barWidth{maxScroll > 0.f ? details::ScrollBar::kWidth : 0.f};
        const float contentHeight{std::max(bounds.height, content.GetDesiredSize().y)};
        content.Arrange({bounds.x, bounds.y - mScroll.Get(), std::max(0.f, bounds.width - barWidth), contentHeight});

        mBar->SetMetrics(bounds.height, contentHeight, mScroll.Get());
        mBar->Arrange({bounds.x + bounds.width - barWidth, bounds.y, barWidth, bounds.height});
    }

    void ScrollView::PaintContent(Painter& painter) const
    {
        painter.PushClip(GetBounds());
        mChildren.front()->Paint(painter);
        if (GetMaxScroll() > 0.f)
            mBar->Paint(painter);
        painter.PopClip();
    }

    bool ScrollView::AnimateContent(float deltaTime)
    {
        if (!mScroll.IsRunning())
            return false;

        mScroll.Advance(deltaTime);
        ArrangeContent(GetBounds());
        return mScroll.IsRunning();
    }

    bool ScrollView::HandleScroll(Vec2 lines)
    {
        const float previous{mScroll.GetTarget()};
        const float target{std::clamp(previous - lines.y * details::kLineHeight, 0.f, GetMaxScroll())};
        // At the end of the content an outer view gets the chance to scroll.
        if (target == previous)
            return false;

        ScrollTo(target, details::kScrollTransition);
        return true;
    }

    void ScrollView::Reveal(const Rect& area, const Transition& transition)
    {
        const auto& bounds{GetBounds()};
        const float top{area.y - bounds.y + mScroll.Get() - details::kRevealMargin};
        const float bottom{top + area.height + 2.f * details::kRevealMargin};
        const float current{mScroll.GetTarget()};
        if (top < current)
            ScrollTo(top, transition);
        else if (bottom > current + bounds.height)
            ScrollTo(bottom - bounds.height, transition);
    }
}
