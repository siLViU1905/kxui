#include "kxui/widgets/ScrollView.h"

#include <algorithm>
#include <limits>
#include <utility>

#include "ScrollBar.h"

namespace kxui
{
    namespace details
    {
        constexpr float      kLineHeight{56.f};
        constexpr float      kRevealMargin{8.f};
        constexpr Transition kScrollTransition{.duration = 0.18f};

        // How fast to scroll while a payload is dragged at this distance from the start of the view.
        float get_edge_speed(float position, float view, float scroll, float maxScroll)
        {
            constexpr float kZone{32.f};
            constexpr float kMaxSpeed{900.f};

            const float zone{std::min(kZone, view / 4.f)};
            if (zone <= 0.f)
                return 0.f;
            if (position < zone && scroll > 0.f)
                return -kMaxSpeed * std::min(1.f, (zone - position) / zone);
            if (position > view - zone && scroll < maxScroll)
                return kMaxSpeed * std::min(1.f, (position - view + zone) / zone);
            return 0.f;
        }

        // Where to scroll so that a part of the content becomes visible, moving as little as possible.
        float reveal(float scroll, float start, float length, float view)
        {
            const float end{start + length};
            // A part larger than the view may already fill it.
            if (start <= scroll && end >= scroll + view)
                return scroll;
            if (start < scroll)
                return start;
            return end > scroll + view ? std::min(start, end - view) : scroll;
        }
    }

    ScrollView::ScrollView(std::unique_ptr<Widget> content) : mBar(nullptr),
                                                              mHorizontalBar(nullptr),
                                                              mScroll(0.f),
                                                              mHorizontalScroll(0.f),
                                                              mHeight(200.f),
                                                              mFitContent(false),
                                                              mHorizontal(false)
    {
        using details::ScrollBar;
        auto bar{std::make_unique<ScrollBar>(ScrollBar::Direction::Vertical, [this](float offset) { ScrollTo(offset); })};
        auto horizontalBar{
            std::make_unique<ScrollBar>(ScrollBar::Direction::Horizontal, [this](float offset) { ScrollHorizontallyTo(offset); })
        };
        mBar = bar.get();
        mHorizontalBar = horizontalBar.get();

        mChildren.push_back(std::move(content));
        mChildren.push_back(std::move(bar));
        mChildren.push_back(std::move(horizontalBar));
        for (const auto& child : mChildren)
            Adopt(*child);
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
        mHorizontalScroll = Animated{0.f};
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

    void ScrollView::SetHorizontalScrolling(bool enabled)
    {
        mHorizontal = enabled;
        InvalidateLayout();
    }

    float ScrollView::GetScroll() const
    {
        return mScroll.Get();
    }

    float ScrollView::GetMaxScroll() const
    {
        return std::max(0.f, mChildren.front()->GetDesiredSize().y - GetViewSize().y);
    }

    void ScrollView::ScrollTo(float offset, const Transition& transition)
    {
        Scroll(mScroll, std::clamp(offset, 0.f, GetMaxScroll()), transition);
    }

    float ScrollView::GetHorizontalScroll() const
    {
        return mHorizontalScroll.Get();
    }

    float ScrollView::GetMaxHorizontalScroll() const
    {
        return mHorizontal ? std::max(0.f, mChildren.front()->GetDesiredSize().x - GetViewSize().x) : 0.f;
    }

    void ScrollView::ScrollHorizontallyTo(float offset, const Transition& transition)
    {
        Scroll(mHorizontalScroll, std::clamp(offset, 0.f, GetMaxHorizontalScroll()), transition);
    }

    void ScrollView::Scroll(Animated<float>& scroll, float target, const Transition& transition)
    {
        scroll.AnimateTo(target, transition);
        StartAnimating();
        if (IsArranged())
            ArrangeContent(GetBounds());
    }

    Vec2 ScrollView::GetViewSize() const
    {
        constexpr float kBar{details::ScrollBar::kWidth};

        const Vec2 size{GetBounds().Size()};
        const Vec2 content{mChildren.front()->GetDesiredSize()};
        // Each bar takes space that can make the other one necessary.
        bool       wide{mHorizontal && content.x > size.x};
        const bool tall{content.y > size.y - (wide ? kBar : 0.f)};
        wide = mHorizontal && content.x > size.x - (tall ? kBar : 0.f);
        return {std::max(0.f, size.x - (tall ? kBar : 0.f)), std::max(0.f, size.y - (wide ? kBar : 0.f))};
    }

    Vec2 ScrollView::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        constexpr float kBar{details::ScrollBar::kWidth};

        // Always leaves room for the bar, because whether it shows depends on the wrapped height.
        const float available{maxWidth - kBar};
        for (const auto& child : mChildren)
            child->Measure(layout, mHorizontal ? std::numeric_limits<float>::max() : available);
        const Vec2  content{mChildren.front()->GetDesiredSize()};
        const float width{mHorizontal ? std::min(content.x, std::max(0.f, available)) : content.x};
        const float height{content.y + (content.x > width ? kBar : 0.f)};
        return {width + kBar, mFitContent ? std::min(height, mHeight) : mHeight};
    }

    void ScrollView::ArrangeContent(const Rect& bounds)
    {
        const auto limit{[](Animated<float>& scroll, float max)
        {
            if (scroll.GetTarget() > max)
                scroll = Animated{max};
        }};
        limit(mScroll, GetMaxScroll());
        limit(mHorizontalScroll, GetMaxHorizontalScroll());

        auto&      content{*mChildren.front()};
        const Vec2 view{GetViewSize()};
        const Vec2 size{
            mHorizontal ? std::max(view.x, content.GetDesiredSize().x) : view.x, std::max(view.y, content.GetDesiredSize().y)
        };
        content.Arrange({bounds.x - mHorizontalScroll.Get(), bounds.y - mScroll.Get(), size.x, size.y});

        // A bar that is not needed gets no size.
        mBar->SetMetrics(view.y, size.y, mScroll.Get());
        mBar->Arrange({bounds.x + view.x, bounds.y, bounds.width - view.x, view.y});
        mHorizontalBar->SetMetrics(view.x, size.x, mHorizontalScroll.Get());
        mHorizontalBar->Arrange({bounds.x, bounds.y + view.y, view.x, bounds.height - view.y});
    }

    void ScrollView::PaintContent(Painter& painter) const
    {
        const auto& bounds{GetBounds()};
        const Vec2  view{GetViewSize()};
        painter.PushClip({bounds.x, bounds.y, view.x, view.y});
        mChildren.front()->Paint(painter);
        painter.PopClip();

        if (GetMaxScroll() > 0.f)
            mBar->Paint(painter);
        if (GetMaxHorizontalScroll() > 0.f)
            mHorizontalBar->Paint(painter);
    }

    bool ScrollView::AnimateContent(float deltaTime)
    {
        // Set again by HandleDragOver after this, for as long as the pointer stays at the edge.
        const Vec2 speed{std::exchange(mEdgeSpeed, {})};
        if (speed.x != 0.f)
            ScrollHorizontallyTo(mHorizontalScroll.Get() + speed.x * deltaTime);
        if (speed.y != 0.f)
            ScrollTo(mScroll.Get() + speed.y * deltaTime);

        if (!mScroll.IsRunning() && !mHorizontalScroll.IsRunning())
            return false;

        mScroll.Advance(deltaTime);
        mHorizontalScroll.Advance(deltaTime);
        ArrangeContent(GetBounds());
        return mScroll.IsRunning() || mHorizontalScroll.IsRunning();
    }

    bool ScrollView::HandleScroll(Vec2 lines)
    {
        const Vec2 previous{mHorizontalScroll.GetTarget(), mScroll.GetTarget()};
        const Vec2 target{
            std::clamp(previous.x - lines.x * details::kLineHeight, 0.f, GetMaxHorizontalScroll()),
            std::clamp(previous.y - lines.y * details::kLineHeight, 0.f, GetMaxScroll())
        };
        // At the end of the content an outer view gets the chance to scroll.
        if (target == previous)
            return false;

        if (target.x != previous.x)
            ScrollHorizontallyTo(target.x, details::kScrollTransition);
        if (target.y != previous.y)
            ScrollTo(target.y, details::kScrollTransition);
        return true;
    }

    bool ScrollView::HandleDragOver(Vec2 position)
    {
        const Vec2 view{GetViewSize()};
        const Vec2 local{position - GetBounds().Position()};
        mEdgeSpeed = {
            details::get_edge_speed(local.x, view.x, mHorizontalScroll.Get(), GetMaxHorizontalScroll()),
            details::get_edge_speed(local.y, view.y, mScroll.Get(), GetMaxScroll())
        };
        if (mEdgeSpeed == Vec2{})
            return false;

        StartAnimating();
        return true;
    }

    void ScrollView::Reveal(const Rect& area, const Transition& transition)
    {
        constexpr float kMargin{details::kRevealMargin};

        const Vec2 view{GetViewSize()};
        const Vec2 start{area.Position() - GetBounds().Position() + Vec2{mHorizontalScroll.Get(), mScroll.Get()}};
        const Vec2 scroll{mHorizontalScroll.GetTarget(), mScroll.GetTarget()};
        const float y{details::reveal(scroll.y, start.y - kMargin, area.height + 2.f * kMargin, view.y)};
        if (y != scroll.y)
            ScrollTo(y, transition);

        // Areas without a width, like the rows of a tree, have no preferred horizontal position.
        if (area.width <= 0.f)
            return;
        const float x{details::reveal(scroll.x, start.x - kMargin, area.width + 2.f * kMargin, view.x)};
        if (x != scroll.x)
            ScrollHorizontallyTo(x, transition);
    }
}
