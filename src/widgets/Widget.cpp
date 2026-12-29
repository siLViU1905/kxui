#include "kxui/widgets/Widget.h"

#include <ranges>

#include "kxui/Context.h"

namespace kxui
{
    Widget::Widget() : mContext(nullptr), mParent(nullptr), mGrow(0.f)
    {
    }

    Widget::~Widget() = default;

    Vec2 Widget::Measure(const LayoutContext& layout)
    {
        mDesiredSize = MeasureContent(layout);
        return mDesiredSize;
    }

    void Widget::Arrange(const Rect& bounds)
    {
        mBounds = bounds;
        ArrangeContent(bounds);
    }

    void Widget::Activate()
    {
    }

    bool Widget::IsInteractive() const
    {
        return false;
    }

    bool Widget::IsOpaque() const
    {
        return IsInteractive();
    }

    std::span<const std::unique_ptr<Widget>> Widget::GetChildren() const
    {
        return {};
    }

    Widget* Widget::HitTest(Vec2 position)
    {
        if (!mBounds.Contains(position))
            return nullptr;

        for (const auto& child : GetChildren() | std::views::reverse)
            if (auto* hit{child->HitTest(position)})
                return hit;

        return IsOpaque() ? this : nullptr;
    }

    const Rect& Widget::GetBounds() const
    {
        return mBounds;
    }

    Vec2 Widget::GetDesiredSize() const
    {
        return mDesiredSize;
    }

    Widget* Widget::GetParent() const
    {
        return mParent;
    }

    float Widget::GetGrow() const
    {
        return mGrow;
    }

    void Widget::SetGrow(float grow)
    {
        mGrow = grow;
        InvalidateLayout();
    }

    void Widget::ArrangeContent(const Rect& bounds)
    {
    }

    bool Widget::IsHovered() const
    {
        return mContext && mContext->mHovered == this;
    }

    bool Widget::IsPressed() const
    {
        return mContext && mContext->mPressed == this;
    }

    bool Widget::HasVisibleFocus() const
    {
        return mContext && mContext->mFocused == this && mContext->mFocusVisible;
    }

    void Widget::InvalidateLayout() const
    {
        if (mContext)
            mContext->mLayoutDirty = true;
    }

    void Widget::InvalidatePaint() const
    {
        if (mContext)
            mContext->mPaintDirty = true;
    }

    void Widget::Adopt(Widget& child)
    {
        child.mParent = this;
        child.SetContext(mContext);
        InvalidateLayout();
    }

    void Widget::Retire(std::unique_ptr<Widget> child)
    {
        child->mParent = nullptr;
        if (mContext)
            mContext->Retire(std::move(child));
    }

    void Widget::SetContext(Context* context)
    {
        mContext = context;
        for (const auto& child : GetChildren())
            child->SetContext(context);
    }
}
