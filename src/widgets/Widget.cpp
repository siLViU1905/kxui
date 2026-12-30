#include "kxui/widgets/Widget.h"

#include <algorithm>
#include <ranges>

#include "../Log.h"
#include "kxui/Context.h"

namespace kxui
{
    Widget::Widget() : mContext(nullptr),
                       mParent(nullptr),
                       mGrow(0.f),
                       mOpacity(1.f),
                       mOffset(Vec2{}),
                       mArranged(false),
                       mVisible(true),
                       mEnabled(true),
                       mLeaving(false)
    {
    }

    Widget::~Widget()
    {
        ReleaseTracker();
    }

    const std::shared_ptr<Widget*>& Widget::GetTracker()
    {
        if (!mTracker)
            mTracker = std::make_shared<Widget*>(this);
        return mTracker;
    }

    void Widget::ReleaseTracker()
    {
        if (mTracker)
            *mTracker = nullptr;
        mTracker.reset();
    }

    Vec2 Widget::Measure(const LayoutContext& layout, float maxWidth)
    {
        const float width{std::max(0.f, maxWidth)};
        if (mStyle)
        {
            Theme theme{layout.GetTheme()};
            mStyle(theme);
            mDesiredSize = MeasureContent(layout.WithTheme(theme), width);
        }
        else
            mDesiredSize = MeasureContent(layout, width);
        return mDesiredSize;
    }

    void Widget::Arrange(const Rect& bounds)
    {
        mBounds = bounds;
        ArrangeContent(bounds);
        mArranged = true;
    }

    void Widget::Paint(Painter& painter) const
    {
        if (!mVisible || mOpacity.Get() <= 0.f)
            return;

        // Disabled widgets inside of a disabled one must not fade twice.
        const bool  fades{!mEnabled && (!mParent || mParent->IsEnabled())};
        const float opacity{mOpacity.Get() * (fades ? painter.GetTheme().disabledOpacity : 1.f)};
        painter.PushLayer(mOffset.Get(), opacity);
        if (mStyle)
        {
            Theme theme{painter.GetTheme()};
            mStyle(theme);
            painter.PushTheme(theme);
            PaintContent(painter);
            painter.PopTheme();
        }
        else
            PaintContent(painter);
        painter.PopLayer();
    }

    void Widget::Activate()
    {
    }

    bool Widget::IsInteractive() const
    {
        return false;
    }

    bool Widget::IsFocusable() const
    {
        return IsInteractive();
    }

    Widget* Widget::FindFocusTarget()
    {
        if (!IsReachable() || !mEnabled)
            return nullptr;
        if (IsFocusable())
            return this;
        for (const auto& child : GetChildren())
            if (auto* target{child->FindFocusTarget()})
                return target;
        return nullptr;
    }

    bool Widget::AcceptsText() const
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

    CursorShape Widget::GetCursorShape() const
    {
        return IsInteractive() ? CursorShape::Hand : CursorShape::Arrow;
    }

    Widget* Widget::HitTest(Vec2 position)
    {
        if (!IsReachable() || !mBounds.Contains(position))
            return nullptr;

        const Vec2 inner{GetContentTransform().ToInner(position)};
        for (const auto& child : GetChildren() | std::views::reverse)
            if (auto* hit{child->HitTest(inner)})
                return mEnabled ? hit : this;

        const bool reacts{!mTooltip.empty() || mOnContextMenu || mDragSource || !mDropTargets.empty()};
        return IsOpaque() || reacts ? this : nullptr;
    }

    Widget* Widget::HitTestViewport(ViewportId id, Vec2 position)
    {
        return nullptr;
    }

    std::optional<ViewportId> Widget::GetChildViewport(const Widget& child) const
    {
        return std::nullopt;
    }

    ContentTransform Widget::GetContentTransform() const
    {
        return {};
    }

    const Rect& Widget::GetBounds() const
    {
        return mBounds;
    }

    Rect Widget::ToWindow(const Rect& area) const
    {
        Rect result{area};
        for (const auto* ancestor{mParent}; ancestor; ancestor = ancestor->mParent)
            result = ancestor->GetContentTransform().ToOuter(result);
        return result;
    }

    Vec2 Widget::FromWindow(Vec2 position) const
    {
        return mParent ? mParent->GetContentTransform().ToInner(mParent->FromWindow(position)) : position;
    }

    Vec2 Widget::GetDesiredSize() const
    {
        return mDesiredSize;
    }

    Widget* Widget::GetParent() const
    {
        return mParent;
    }

    bool Widget::IsArranged() const
    {
        return mArranged;
    }

    bool Widget::IsVisible() const
    {
        return mVisible;
    }

    void Widget::SetVisible(bool visible)
    {
        if (mVisible == visible)
            return;

        mVisible = visible;
        KXUI_LOG(Debug, "widget", "{} is {}", details::describe_widget(this), visible ? "visible" : "hidden");
        if (!visible && mContext)
            mContext->ReleaseInteraction(*this);
        InvalidateLayout();
    }

    bool Widget::IsReachable() const
    {
        return mVisible && !mLeaving;
    }

    void Widget::RevealInAncestors(const Rect& area, const Transition& transition)
    {
        Rect outer{area};
        for (auto* ancestor{mParent}; ancestor; ancestor = ancestor->mParent)
        {
            outer = ancestor->GetContentTransform().ToOuter(outer);
            ancestor->Reveal(outer, transition);
        }
    }

    bool Widget::IsEnabled() const
    {
        const auto* widget{this};
        while (widget && widget->mEnabled)
            widget = widget->mParent;
        return !widget;
    }

    void Widget::SetEnabled(bool enabled)
    {
        if (mEnabled == enabled)
            return;

        mEnabled = enabled;
        KXUI_LOG(Debug, "widget", "{} is {}", details::describe_widget(this), enabled ? "enabled" : "disabled");
        if (!enabled && mContext)
            mContext->ReleaseInteraction(*this);
        InvalidatePaint();
    }

    void Widget::SetStyle(std::function<void(Theme&)> style)
    {
        mStyle = std::move(style);
        InvalidateLayout();
    }

    Theme Widget::GetTheme() const
    {
        Theme theme;
        if (mParent)
            theme = mParent->GetTheme();
        else if (mContext)
            theme = mContext->GetTheme();
        if (mStyle)
            mStyle(theme);
        return theme;
    }

    LayoutContext Widget::GetLayoutContext() const
    {
        return mContext->GetLayoutContext().WithTheme(GetTheme());
    }

    const std::string& Widget::GetTooltip() const
    {
        return mTooltip;
    }

    void Widget::SetTooltip(std::string tooltip)
    {
        mTooltip = std::move(tooltip);
    }

    void Widget::SetOnContextMenu(std::function<void(Vec2)> onContextMenu)
    {
        mOnContextMenu = std::move(onContextMenu);
    }

    void Widget::SetDragSource(std::function<std::optional<DragPayload>()> dragSource)
    {
        mDragSource = std::move(dragSource);
    }

    void Widget::AddDropTarget(DropTarget target)
    {
        mDropTargets.push_back(std::move(target));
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

    float Widget::GetOpacity() const
    {
        return mOpacity.Get();
    }

    void Widget::SetOpacity(float opacity, const Transition& transition)
    {
        mOpacity.AnimateTo(opacity, transition);
        StartAnimating();
    }

    Vec2 Widget::GetOffset() const
    {
        return mOffset.Get();
    }

    void Widget::SetOffset(Vec2 offset, const Transition& transition)
    {
        mOffset.AnimateTo(offset, transition);
        StartAnimating();
    }

    void Widget::FadeIn(const Transition& transition)
    {
        mOpacity.Animate(0.f, 1.f, transition);
        StartAnimating();
    }

    void Widget::SlideIn(Vec2 offset, const Transition& transition)
    {
        mOffset.Animate(offset, {}, transition);
        StartAnimating();
    }

    void Widget::ArrangeContent(const Rect& bounds)
    {
    }

    void Widget::HandleLayoutFinished()
    {
    }

    bool Widget::AnimateContent(float deltaTime)
    {
        return false;
    }

    void Widget::HandleInteractionChanged()
    {
    }

    void Widget::HandlePress(Vec2 position, int clickCount)
    {
    }

    void Widget::HandleDrag(Vec2 position)
    {
    }

    void Widget::HandleRelease(Vec2 position)
    {
    }

    bool Widget::HandlesPanning() const
    {
        return false;
    }

    void Widget::HandlePan(Vec2 delta)
    {
    }

    bool Widget::HandlesDragging() const
    {
        return false;
    }

    std::optional<DragPayload> Widget::StartDrag(Vec2 position)
    {
        return mDragSource ? mDragSource() : std::nullopt;
    }

    std::optional<Rect> Widget::GetDropArea(const DragPayload& payload, Vec2 position) const
    {
        return FindDropTarget(payload) ? std::optional{mBounds} : std::nullopt;
    }

    bool Widget::HandleDragOver(Vec2 position)
    {
        return false;
    }

    void Widget::HandleDrop(const DragPayload& payload, Vec2 position)
    {
        if (const auto* target{FindDropTarget(payload)})
        {
            // Copied because the handler may destroy this widget.
            const auto onDrop{target->onDrop};
            onDrop(payload);
        }
    }

    const DropTarget* Widget::FindDropTarget(const DragPayload& payload) const
    {
        const auto found{
            std::ranges::find_if(mDropTargets, [&payload](const DropTarget& target)
            {
                return target.type == payload.type && target.onDrop && (!target.accepts || target.accepts(payload));
            })
        };
        return found != mDropTargets.end() ? &*found : nullptr;
    }

    void Widget::HandleDescendantPress(const Widget& target)
    {
    }

    void Widget::HandleViewportMoved(ViewportId id, Vec2 position)
    {
    }

    void Widget::HandleViewportClosed(ViewportId id)
    {
    }

    void Widget::HandleHover(Vec2 position)
    {
    }

    bool Widget::HandleShortcut(const KeyPressed& event)
    {
        return false;
    }

    bool Widget::HandleKey(const KeyPressed& event)
    {
        return false;
    }

    void Widget::HandleText(char32_t codepoint)
    {
    }

    bool Widget::HandleScroll(Vec2 lines)
    {
        return false;
    }

    void Widget::Reveal(const Rect& area, const Transition& transition)
    {
    }

    Context* Widget::GetContext() const
    {
        return mContext;
    }

    bool Widget::IsHovered() const
    {
        return mContext && mContext->mHovered == this && IsEnabled();
    }

    bool Widget::IsPressed() const
    {
        return mContext && mContext->mPressed == this;
    }

    bool Widget::IsFocused() const
    {
        return mContext && mContext->mFocused == this;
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

    void Widget::StartAnimating()
    {
        if (mContext)
            mContext->StartAnimating(*this);
    }

    void Widget::Adopt(Widget& child)
    {
        Attach(child);
        InvalidateLayout();
    }

    void Widget::Attach(Widget& child)
    {
        child.mParent = this;
        child.SetContext(mContext);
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
        if (mOpacity.IsRunning() || mOffset.IsRunning())
            StartAnimating();
        for (const auto& child : GetChildren())
            child->SetContext(context);
    }

    bool Widget::Animate(float deltaTime)
    {
        mOpacity.Advance(deltaTime);
        mOffset.Advance(deltaTime);
        const bool contentRunning{AnimateContent(deltaTime)};
        return contentRunning || mOpacity.IsRunning() || mOffset.IsRunning();
    }
}
