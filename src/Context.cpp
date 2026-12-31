#include "kxui/Context.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <ranges>
#include <utility>

#include "InputKeys.h"
#include "Inspector.h"
#include "Log.h"
#include "Utf8.h"
#include "kxui/Builders.h"
#include "widgets/ToastStack.h"

namespace kxui
{
    namespace details
    {
        constexpr float kPopupMargin{8.f};

        void collect_focusable(Widget& widget, std::vector<Widget*>& result)
        {
            if (!widget.IsReachable() || !widget.IsEnabled())
                return;
            if (widget.IsFocusable())
                result.push_back(&widget);
            for (const auto& child : widget.GetChildren())
                collect_focusable(*child, result);
        }

        bool contains(const Widget& ancestor, const Widget* widget)
        {
            while (widget && widget != &ancestor)
                widget = widget->GetParent();
            return widget;
        }

        // Unlike Widget::HitTest, this only depends on the bounds. The widget itself is in the viewport shown.
        const Widget* find_by_bounds(const Widget& widget, Vec2 position, ViewportId shown, ViewportId searched)
        {
            if (!widget.IsReachable() || (shown == searched && !widget.GetBounds().Contains(position)))
                return nullptr;

            const Vec2 inner{widget.GetContentTransform().ToInner(position)};
            for (const auto& child : widget.GetChildren() | std::views::reverse)
                if (const auto* found{find_by_bounds(*child, inner, widget.GetChildViewport(*child).value_or(shown), searched)})
                    return found;
            return shown == searched ? &widget : nullptr;
        }

        template<typename... Overloads>
        struct VisitOverloads : Overloads...
        {
            using Overloads::operator()...;
        };
    }

    Context::Context(std::unique_ptr<FontAtlas> font, const Theme& theme) : mFont(std::move(font)),
                                                                           mTheme(theme),
                                                                           mInspected(nullptr),
                                                                           mPicking(false),
                                                                           mDragCandidate(nullptr),
                                                                           mPanned(nullptr),
                                                                           mDropTarget(nullptr),
                                                                           mHovered(nullptr),
                                                                           mPressed(nullptr),
                                                                           mFocused(nullptr),
                                                                           mTooltipOwner(nullptr),
                                                                           mClickedWidget(nullptr),
                                                                           mTime(0.0),
                                                                           mTooltipTime(0.0),
                                                                           mClickTime(0.0),
                                                                           mClickCount(0),
                                                                           mDeltaTime(0.f),
                                                                           mFocusVisible(false),
                                                                           mRevealPending(false),
                                                                           mSkipText(false),
                                                                           mWasAnimating(false),
                                                                           mTooltipPending(false),
                                                                           mLayoutDirty(true),
                                                                           mPaintDirty(true)
    {
    }

    Context::~Context() = default;

    Result<std::unique_ptr<Context>> Context::create(ContextOptions options)
    {
        auto font{FontAtlas::create(options.fontPath)};
        if (!font)
            return std::unexpected(std::move(font.error()));

        KXUI_LOG(Info, "context", "Created");
        return std::unique_ptr<Context>{new Context(std::move(*font), options.theme)};
    }

    Result<FontId> Context::LoadFont(const std::filesystem::path& path)
    {
        return mFont->AddFont(path);
    }

    Result<void> Context::AddFallbackFont(const std::filesystem::path& path)
    {
        return mFont->AddFallback(path).transform([this] { mLayoutDirty = true; });
    }

    void Context::SetRoot(std::unique_ptr<Widget> root)
    {
        if (mRoot)
            Retire(std::move(mRoot));

        mRoot = std::move(root);
        if (mRoot)
            mRoot->SetContext(this);
        KXUI_LOG(Info, "context", "Root is {}", details::describe_widget(mRoot.get()));
        mLayoutDirty = true;
    }

    Widget* Context::GetRoot() const
    {
        return mRoot.get();
    }

    void Context::OpenPopup(std::unique_ptr<Widget> popup, Widget& anchor, const PopupOptions& options)
    {
        if (const auto parent{FindPopup(&anchor)})
            ClosePopupsFrom(*parent + 1);
        else
            ClosePopups();

        if (popup)
            PushPopup({.widget = std::move(popup), .anchor = &anchor, .previousFocus = mFocused, .options = options});
    }

    void Context::OpenDialog(std::unique_ptr<Widget> dialog, Widget* initialFocus)
    {
        ClosePopups();
        if (dialog)
            PushPopup({
                .widget = std::move(dialog), .previousFocus = mFocused, .options = {.initialFocus = initialFocus}, .modal = true
            });
    }

    void Context::PushPopup(Popup popup)
    {
        KXUI_LOG(Info, "context", "{} {} opened from {}", popup.modal ? "Dialog" : "Popup",
                 details::describe_widget(popup.widget.get()), details::describe_widget(popup.anchor));
        popup.widget->SetContext(this);
        mLayoutDirty = true;
        HideTooltip();
        SetInteraction(mPressed, nullptr);
        auto* focus{popup.options.initialFocus};
        mPopups.push_back(std::move(popup));
        SetFocus(focus, mFocusVisible);
    }

    void Context::ShowToast(const Toast& toast)
    {
        KXUI_LOG(Info, "context", "Message shown");
        if (!mToasts)
        {
            mToasts = std::make_unique<details::ToastStack>();
            mToasts->SetContext(this);
        }
        mToasts->Add(mTheme, toast);
        mLayoutDirty = true;
    }

    void Context::CloseToasts()
    {
        if (mToasts)
            mToasts->CloseAll();
    }

    void Context::TrackToasts()
    {
        if (mToasts)
            mToasts->Track(mTime, mHovered);
    }

    void Context::ClosePopup()
    {
        if (!mPopups.empty())
            ClosePopupsFrom(mPopups.size() - 1);
    }

    void Context::ClosePopups()
    {
        size_t first{mPopups.size()};
        while (first > 0 && !mPopups[first - 1].modal)
            --first;
        ClosePopupsFrom(first);
    }

    void Context::CloseNestedPopups(const Widget& widget)
    {
        if (const auto index{FindPopup(&widget)})
            ClosePopupsFrom(*index + 1);
        else
            ClosePopups();
    }

    void Context::ClosePopupsFrom(size_t index)
    {
        if (mPopups.size() <= index)
            return;

        while (mPopups.size() > index)
        {
            auto popup{std::move(mPopups.back())};
            mPopups.pop_back();
            KXUI_LOG(Info, "context", "{} {} closed", popup.modal ? "Dialog" : "Popup",
                     details::describe_widget(popup.widget.get()));

            const bool hadFocus{!mFocused || details::contains(*popup.widget, mFocused)};
            Retire(std::move(popup.widget));
            if (hadFocus)
                SetFocus(popup.previousFocus, mFocusVisible);
        }
        mPaintDirty = true;
        RefreshHover();
    }

    bool Context::HasPopup() const
    {
        return !mPopups.empty();
    }

    bool Context::HasPopupFrom(const Widget& anchor) const
    {
        return std::ranges::contains(mPopups, &anchor, &Popup::anchor);
    }

    std::optional<size_t> Context::FindPopup(const Widget* widget) const
    {
        for (size_t i{mPopups.size()}; i-- > 0;)
            if (details::contains(*mPopups[i].widget, widget))
                return i;
        return std::nullopt;
    }

    Result<void> Context::SetShortcut(std::string_view keys, std::function<void()> onPress)
    {
        const auto shortcut{parse_shortcut(keys)};
        if (!shortcut)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "Unknown shortcut: " + std::string{keys}});

        std::erase_if(mShortcuts, [&shortcut](const auto& entry) { return entry.first == *shortcut; });
        if (onPress)
            mShortcuts.emplace_back(*shortcut, std::move(onPress));
        return {};
    }

    const Theme& Context::GetTheme() const
    {
        return mTheme;
    }

    void Context::SetTheme(const Theme& theme)
    {
        mTheme = theme;
        mLayoutDirty = true;
    }

    void Context::PushEvent(const InputEvent& event)
    {
        mEvents.push_back(event);
    }

    void Context::PushText(std::string_view text)
    {
        while (!text.empty())
            PushEvent(TextEntered{details::next_codepoint(text)});
    }

    void Context::SetDisplay(Vec2 logicalSize, float scale)
    {
        if (scale <= 0.f || (mDrawData.displaySize == logicalSize && mDrawData.scale == scale))
            return;

        mDrawData.displaySize = logicalSize;
        mDrawData.scale = scale;
        KXUI_LOG(Debug, "context", "Display is {}x{} at scale {}", logicalSize.x, logicalSize.y, scale);
        mLayoutDirty = true;
    }

    void Context::AdvanceTime(float seconds)
    {
        mDeltaTime += std::max(0.f, seconds);
    }

    CursorShape Context::GetCursorShape() const
    {
        const auto* widget{mPressed ? mPressed : mHovered};
        return widget && widget->IsEnabled() ? widget->GetCursorShape() : CursorShape::Arrow;
    }

    void Context::SetDesktop(Vec2 mainWindowPosition, std::vector<Rect> monitors)
    {
        if (mMainWindowPosition == mainWindowPosition && mMonitors == monitors)
            return;

        mMainWindowPosition = mainWindowPosition;
        mMonitors = std::move(monitors);
        // Open viewports keep their place on the desktop, so their relative position changes.
        if (!mViewportOwners.empty() || !mPopups.empty())
            mLayoutDirty = true;
    }

    void Context::NotifyViewportMoved(ViewportId id, Vec2 position)
    {
        const auto owner{std::ranges::find(mViewportOwners, id, &std::pair<ViewportId, Widget*>::first)};
        if (owner != mViewportOwners.end())
            owner->second->HandleViewportMoved(id, position);
    }

    void Context::NotifyViewportClosed(ViewportId id)
    {
        const auto owner{std::ranges::find(mViewportOwners, id, &std::pair<ViewportId, Widget*>::first)};
        if (owner != mViewportOwners.end())
            owner->second->HandleViewportClosed(id);
        else
            ClosePopups();
    }

    bool Context::SupportsViewports() const
    {
        return !mMonitors.empty();
    }

    ViewportId Context::OpenViewport(Widget& owner)
    {
        const auto id{CreateViewportId()};
        mViewportOwners.emplace_back(id, &owner);
        return id;
    }

    void Context::CloseViewport(ViewportId id)
    {
        std::erase_if(mViewportOwners, [id](const auto& entry) { return entry.first == id; });
    }

    ViewportId Context::CreateViewportId()
    {
        return ViewportId{mNextViewport++};
    }

    Vec2 Context::GetMainWindowPosition() const
    {
        return mMainWindowPosition;
    }

    Rect Context::GetMonitorArea(Vec2 position) const
    {
        const Vec2 desktop{position + mMainWindowPosition};
        const auto distance{[desktop](const Rect& monitor)
        {
            const float x{std::clamp(desktop.x, monitor.x, monitor.x + monitor.width)};
            const float y{std::clamp(desktop.y, monitor.y, monitor.y + monitor.height)};
            return std::hypot(desktop.x - x, desktop.y - y);
        }};
        const auto closest{std::ranges::min_element(mMonitors, {}, distance)};
        if (closest == mMonitors.end())
            return GetViewportRect(ViewportId::Main);
        return {
            closest->x - mMainWindowPosition.x, closest->y - mMainWindowPosition.y, closest->width, closest->height
        };
    }

    ViewportId Context::FindViewport(const Widget* widget) const
    {
        for (; widget; widget = widget->GetParent())
        {
            for (const auto& popup : mPopups)
                if (popup.widget.get() == widget)
                    return popup.viewport;
            if (const auto* parent{widget->GetParent()})
                if (const auto viewport{parent->GetChildViewport(*widget)})
                    return *viewport;
        }
        return ViewportId::Main;
    }

    Rect Context::GetViewportRect(ViewportId id) const
    {
        const auto found{std::ranges::find(mViewports, id, &Viewport::id)};
        return found != mViewports.end() ? found->rect : Rect{0.f, 0.f, mDrawData.displaySize.x, mDrawData.displaySize.y};
    }

    Rect Context::GetPopupArea(ViewportId id, Vec2 position) const
    {
        return id == ViewportId::Main ? GetViewportRect(id) : GetMonitorArea(position);
    }

    void Context::SetClipboard(Clipboard clipboard)
    {
        mClipboard = std::move(clipboard);
    }

    std::string Context::ReadClipboard() const
    {
        return mClipboard.read ? mClipboard.read() : mLocalClipboard;
    }

    void Context::WriteClipboard(const std::string& text)
    {
        if (mClipboard.write)
            mClipboard.write(text);
        else
            mLocalClipboard = text;
    }

    LayoutContext Context::GetLayoutContext() const
    {
        return {*mFont, mTheme, mDrawData.scale};
    }

    bool Context::Update()
    {
        Animate();
        TrackTooltip();
        TrackToasts();

        for (const auto& event : std::exchange(mEvents, {}))
        {
            // Handlers can rearrange the tree, and the next event has to see the new positions.
            if (mLayoutDirty)
                Layout();
            Dispatch(event);
        }
        mSkipText = false;

        if (mLayoutDirty)
            Layout();
        if constexpr (details::kLogEnabled)
            if (mInspector && mPaintDirty)
            {
                details::refresh_inspector(*mInspector);
                if (mLayoutDirty)
                    Layout();
            }

        const bool changed{mPaintDirty};
        if (changed)
            Paint();

        mRetired.clear();
        if (mWasAnimating != IsAnimating())
            KXUI_LOG(Debug, "context", "{}", IsAnimating() ? "Animating" : "Idle");
        mWasAnimating = IsAnimating();
        return changed;
    }

    const DrawData& Context::GetDrawData() const
    {
        return mDrawData;
    }

    std::span<const Viewport> Context::GetViewports() const
    {
        return mViewports;
    }

    bool Context::IsAnimating() const
    {
        return !mAnimated.empty();
    }

    std::optional<float> Context::GetWaitTimeout() const
    {
        auto end{mToasts ? mToasts->GetNextEnd() : std::nullopt};
        if (mTooltipPending)
        {
            const double tooltip{mTooltipTime + mTheme.tooltipDelay};
            end = std::min(end.value_or(tooltip), tooltip);
        }
        return end ? std::optional{static_cast<float>(std::max(0.0, *end - mTime))} : std::nullopt;
    }

    void Context::NotifyAfterLayout(Widget& widget)
    {
        mLayoutDirty = true;
        if (!std::ranges::contains(mAwaitingLayout, &widget))
            mAwaitingLayout.push_back(&widget);
    }

    void Context::ReleaseInteraction(const Widget& widget)
    {
        for (auto** reference : {&mHovered, &mPressed, &mFocused})
            if (*reference && details::contains(widget, *reference))
                SetInteraction(*reference, nullptr);
    }

    void Context::LogWidgets() const
    {
        if (mRoot)
            KXUI_LOG(Info, "context", "Root:{}", details::describe_tree(*mRoot, {mFocused, mHovered, mPressed}));
        for (const auto& popup : mPopups)
            KXUI_LOG(Info, "context", "{}:{}", popup.modal ? "Dialog" : "Popup",
                     details::describe_tree(*popup.widget, {mFocused, mHovered, mPressed}));
    }

    void Context::SetInspectorVisible(bool visible)
    {
        if constexpr (details::kLogEnabled)
        {
            if (visible == IsInspectorVisible())
                return;

            mInspected = nullptr;
            mPicking = false;
            if (visible)
            {
                mInspector = details::make_inspector(*this);
                mInspector->SetContext(this);
            }
            else
                Retire(std::move(mInspector));
            mLayoutDirty = true;
        }
    }

    bool Context::IsInspectorVisible() const
    {
        return mInspector != nullptr;
    }

    bool Context::IsInInspector(const Widget* widget) const
    {
        return mInspector && details::contains(*mInspector, widget);
    }

    const Widget* Context::FindInspected() const
    {
        if (!mMousePosition)
            return nullptr;

        for (const auto& popup : mPopups | std::views::reverse)
            if (const auto* found{details::find_by_bounds(*popup.widget, *mMousePosition, popup.viewport, mMouseViewport)})
                return found;
        return mRoot ? details::find_by_bounds(*mRoot, *mMousePosition, ViewportId::Main, mMouseViewport) : nullptr;
    }

    const DragPayload* Context::GetDragPayload() const
    {
        return mDragPayload ? &*mDragPayload : nullptr;
    }

    const Modifiers& Context::GetPressModifiers() const
    {
        return mPressModifiers;
    }

    std::optional<Vec2> Context::GetMousePosition() const
    {
        return mMousePosition;
    }

    bool Context::WantsMouse() const
    {
        return mHovered || mPressed || mPanned || !mPopups.empty() || mDragPayload || mPicking;
    }

    bool Context::WantsKeyboard() const
    {
        return mFocused;
    }

    bool Context::WantsText() const
    {
        return mFocused && mFocused->AcceptsText();
    }

    void Context::StartAnimating(Widget& widget)
    {
        mPaintDirty = true;
        if (!std::ranges::contains(mAnimated, &widget))
            mAnimated.push_back(&widget);
    }

    void Context::Animate()
    {
        // The host may have slept before this frame, and that time must not skip animations that just started.
        const float elapsed{std::exchange(mDeltaTime, 0.f)};
        mTime += elapsed;
        const float deltaTime{mWasAnimating ? elapsed : 0.f};
        if (mAnimated.empty())
            return;

        mPaintDirty = true;
        // Taken out of the member because a widget may start animating its children.
        for (auto* widget : std::exchange(mAnimated, {}))
            // An earlier widget may have removed this one from the tree.
            if (widget->mContext == this && widget->Animate(deltaTime))
                StartAnimating(*widget);
        RefreshHover();
    }

    void Context::SetInteraction(Widget*& current, Widget* next)
    {
        auto* previous{std::exchange(current, next)};
        if (previous == next)
            return;

        KXUI_LOG(Debug, "widget", "{} {}", &current == &mHovered ? "Hovered" : &current == &mPressed ? "Pressed" : "Focused",
                 details::describe_widget(next));
        mPaintDirty = true;
        for (auto* widget : {previous, next})
            // The first handler may have removed the second widget.
            if (widget && widget->mContext == this)
                widget->HandleInteractionChanged();
    }

    void Context::Dispatch(const InputEvent& event)
    {
        std::visit(details::VisitOverloads{
                       [this](const MouseMoved& moved)
                       {
                           const auto previous{std::exchange(mMousePosition, moved.position)};
                           mMouseViewport = moved.viewport;
                           if (mDragCandidate || mDragPayload)
                               UpdateDrag();
                           if (mDragPayload)
                               return;

                           if (mPanned && previous)
                               mPanned->HandlePan(mPanned->FromWindow(moved.position) - mPanned->FromWindow(*previous));
                           RefreshHover();
                           if (mPressed)
                               mPressed->HandleDrag(mPressed->FromWindow(moved.position));
                           else if (mHovered)
                               mHovered->HandleHover(mHovered->FromWindow(moved.position));
                       },
                       [this](const MouseLeftWindow& left)
                       {
                           // Entering the next window can be reported first, and a drag continues outside.
                           if (left.viewport != mMouseViewport || mPressed || mPanned || mDragPayload)
                               return;
                           mMousePosition.reset();
                           RefreshHover();
                       },
                       [this](const MousePressed& pressed)
                       {
                           mPressModifiers = pressed.modifiers;
                           HandleMousePressed(pressed.button);
                       },
                       [this](const MouseReleased& released) { HandleMouseReleased(released.button); },
                       [this](const MouseScrolled& scrolled) { HandleMouseScrolled(scrolled.lines); },
                       [this](const KeyPressed& pressed)
                       {
                           const auto* previous{mFocused};
                           HandleKeyPressed(pressed);
                           mSkipText = mFocused != previous && details::types_text(pressed);
                       },
                       [this](const TextEntered& entered)
                       {
                           if (!std::exchange(mSkipText, false) && mFocused)
                               mFocused->HandleText(entered.codepoint);
                       },
                       [this](const FilesDropped& dropped) { HandleFilesDropped(dropped); },
                       [this](const WindowFocusLost&)
                       {
                           FinishDrag(false);
                           mPanned = nullptr;
                           SetInteraction(mPressed, nullptr);
                       }
                   }, event);
    }

    void Context::HandleMousePressed(MouseButton button)
    {
        HideTooltip();
        const bool inInspector{IsInInspector(mHovered)};
        if (mPicking && !inInspector)
        {
            // The widget under the pointer is already selected, and it must not notice the click.
            if (button == MouseButton::Left)
                mPicking = false;
            mPaintDirty = true;
            return;
        }
        if (!mPopups.empty() && !inInspector)
        {
            const auto index{FindPopup(mHovered)};
            if (index)
                ClosePopupsFrom(*index + 1);
            else if (!mHovered)
            {
                ClosePopups();
                // A right click may open the next context menu right away.
                if (button != MouseButton::Right || !mPopups.empty())
                    return;
            }
        }

        if (mHovered)
            for (auto* ancestor{mHovered->GetParent()}; ancestor; ancestor = ancestor->GetParent())
                ancestor->HandleDescendantPress(*mHovered);

        if (button == MouseButton::Right && mMousePosition)
        {
            for (auto* widget{mHovered}; widget; widget = widget->GetParent())
                if (const auto onContextMenu{widget->mOnContextMenu}; onContextMenu && widget->IsEnabled())
                {
                    onContextMenu(*mMousePosition);
                    break;
                }
        }
        if (button == MouseButton::Middle)
            StartPanning();
        if (button != MouseButton::Left)
            return;

        TrackClicks();
        SetInteraction(mPressed, mHovered && mHovered->IsInteractive() && mHovered->IsEnabled() ? mHovered : nullptr);
        PrepareDrag();
        // The focus is one of the things that the inspector shows, so using it must not change the focus.
        if (!inInspector && (!mPressed || mPressed->IsFocusable()))
            SetFocus(mPressed, false);
        if (mPressed && mMousePosition)
            mPressed->HandlePress(mPressed->FromWindow(*mMousePosition), mClickCount);
    }

    void Context::StartPanning()
    {
        mPanned = mHovered;
        while (mPanned && !(mPanned->HandlesPanning() && mPanned->IsEnabled()))
            mPanned = mPanned->GetParent();
    }

    void Context::PrepareDrag()
    {
        const bool taken{mPressed && mPressed->HandlesDragging()};
        mDragCandidate = taken ? nullptr : mHovered;
        mDragStart = mMousePosition.value_or(Vec2{});
    }

    void Context::UpdateDrag()
    {
        constexpr float kThreshold{5.f};

        if (!mDragPayload)
        {
            const Vec2 moved{*mMousePosition - mDragStart};
            if (std::hypot(moved.x, moved.y) < kThreshold)
                return;

            auto* source{std::exchange(mDragCandidate, nullptr)};
            for (; source && !mDragPayload; source = source->GetParent())
                if (source->IsEnabled())
                    mDragPayload = source->StartDrag(source->FromWindow(mDragStart));
            if (!mDragPayload)
                return;

            KXUI_LOG(Info, "drag", "Started with type {}", mDragPayload->type);
            // The press now belongs to the drag, so releasing must not click anything.
            SetInteraction(mPressed, nullptr);
            SetInteraction(mHovered, nullptr);
            HideTooltip();
            mDragLabel = {.widget = column()
                .Padding(Edges::symmetric(10.f, 6.f))
                .Background(mTheme.buttonHovered, mTheme.fieldRadius)
                .Child(label(mDragPayload->label).Wrap(false))
                .Build()};
            mDragLabel.widget->SetContext(this);
        }
        UpdateDropArea();
        LayoutDragLabel();
    }

    void Context::UpdateDropArea()
    {
        mPaintDirty = true;
        mDropTarget = nullptr;
        if (!mMousePosition)
            return;

        mMouseViewport = FindViewportAt(*mMousePosition);
        auto* const hovered{FindHovered()};
        for (auto* widget{hovered}; widget; widget = widget->GetParent())
            if (widget->IsEnabled() && widget->HandleDragOver(widget->FromWindow(*mMousePosition)))
                break;
        for (auto* widget{hovered}; widget; widget = widget->GetParent())
        {
            const auto area{widget->GetDropArea(*mDragPayload, widget->FromWindow(*mMousePosition))};
            if (area && widget->IsEnabled())
            {
                mDropTarget = widget;
                mDropArea = widget->ToWindow(*area);
                return;
            }
        }
    }

    void Context::FinishDrag(bool drop)
    {
        mDragCandidate = nullptr;
        if (!mDragPayload)
            return;

        // The state is cleared first, because the handler can change the tree or start something else.
        const auto payload{std::move(*mDragPayload)};
        auto*      target{std::exchange(mDropTarget, nullptr)};
        mDragPayload.reset();
        Retire(std::move(mDragLabel.widget));
        mPaintDirty = true;
        KXUI_LOG(Info, "drag", "{} {}", drop && target ? "Dropped on" : "Ended without a target over",
                 details::describe_widget(target));
        if (drop && target && mMousePosition)
            target->HandleDrop(payload, target->FromWindow(*mMousePosition));
        RefreshHover();
    }

    void Context::LayoutDragLabel()
    {
        constexpr Vec2 kPointerOffset{14.f, 14.f};

        const Vec2 size{mDragLabel.widget->Measure(GetLayoutContext(), std::numeric_limits<float>::max())};
        const Vec2 position{*mMousePosition + kPointerOffset};
        const Rect bounds{position.x, position.y, size.x, size.y};
        const bool inside{mMouseViewport == ViewportId::Main && GetViewportRect(ViewportId::Main).Contains(bounds)};
        const bool detached{!inside && SupportsViewports()};
        if (detached && !mDragLabel.detached)
            mDragLabel.viewport = CreateViewportId();
        else if (!detached)
            mDragLabel.viewport = ViewportId::Main;
        mDragLabel.detached = detached;
        mDragLabel.widget->Arrange(bounds);
    }

    void Context::PaintDrag(Painter& painter) const
    {
        if (!mDragPayload)
            return;

        if (mDropTarget)
            PaintHighlight(painter, *mDropTarget, mDropArea);
        PaintPopup(painter, mDragLabel, *mDragLabel.widget, ViewportKind::Overlay);
    }

    void Context::PaintHighlight(Painter& painter, const Widget& widget, const Rect& area) const
    {
        constexpr float kLine{2.f};

        painter.ResumeViewport(FindViewport(&widget));
        // Keeps the highlight inside of scroll views. What lies around a viewport of its own does not limit it.
        size_t clips{};
        for (const auto* child{&widget}; const auto* parent{child->GetParent()}; child = parent, ++clips)
        {
            if (parent->GetChildViewport(*child))
                break;
            painter.PushClip(parent->ToWindow(parent->GetBounds()));
        }

        auto fill{mTheme.accent};
        fill.a = 40;
        painter.FillRect(area, fill);
        painter.FillRect({area.x, area.y, area.width, kLine}, mTheme.accent);
        painter.FillRect({area.x, area.y + area.height - kLine, area.width, kLine}, mTheme.accent);
        painter.FillRect({area.x, area.y, kLine, area.height}, mTheme.accent);
        painter.FillRect({area.x + area.width - kLine, area.y, kLine, area.height}, mTheme.accent);

        for (; clips > 0; --clips)
            painter.PopClip();
        painter.PopViewport();
    }

    void Context::PaintInspector(Painter& painter) const
    {
        if (!mInspector)
            return;

        const auto* hidden{mInspected};
        while (hidden && hidden->IsVisible())
            hidden = hidden->GetParent();
        if (mInspected && !hidden)
            PaintHighlight(painter, *mInspected, mInspected->ToWindow(mInspected->GetBounds()));
        mInspector->Paint(painter);
    }

    ViewportId Context::FindViewportAt(Vec2 position) const
    {
        for (const auto& viewport : mViewports | std::views::reverse)
            if (viewport.kind != ViewportKind::Overlay && viewport.rect.Contains(position))
                return viewport.id;
        return ViewportId::Main;
    }

    void Context::TrackClicks()
    {
        constexpr double kMaxDelay{0.4};
        constexpr float  kMaxDistance{4.f};

        const Vec2 position{mMousePosition.value_or(Vec2{})};
        const Vec2 moved{position - mClickPosition};
        const bool repeated{
            mHovered == mClickedWidget && mTime - mClickTime <= kMaxDelay && std::abs(moved.x) <= kMaxDistance &&
            std::abs(moved.y) <= kMaxDistance
        };
        mClickCount = repeated ? mClickCount + 1 : 1;
        mClickedWidget = mHovered;
        mClickPosition = position;
        mClickTime = mTime;
    }

    void Context::HandleMouseReleased(MouseButton button)
    {
        if (button == MouseButton::Middle)
            mPanned = nullptr;
        if (button != MouseButton::Left)
            return;

        const bool wasDragging{mDragPayload.has_value()};
        FinishDrag(true);
        if (wasDragging || !mPressed)
            return;

        auto* pressed{mPressed};
        if (mMousePosition)
            pressed->HandleRelease(pressed->FromWindow(*mMousePosition));
        // Releasing can remove the widget, for example when a dragged tab is dropped.
        if (mPressed != pressed)
            return;

        SetInteraction(mPressed, nullptr);
        if (pressed == mHovered)
        {
            KXUI_LOG(Info, "widget", "Clicked {}", details::describe_widget(pressed));
            pressed->Activate();
        }
    }

    void Context::HandleMouseScrolled(Vec2 lines)
    {
        HideTooltip();
        for (auto* widget{mDragPayload ? FindHovered() : mHovered}; widget; widget = widget->GetParent())
            if (widget->HandleScroll(lines))
                break;
        RefreshHover();
    }

    void Context::HandleKeyPressed(const KeyPressed& event)
    {
        HideTooltip();
        if (mDragPayload)
        {
            if (event.key == Key::Escape)
                FinishDrag(false);
            return;
        }
        if (mPicking && event.key == Key::Escape)
        {
            mPicking = false;
            mPaintDirty = true;
            return;
        }
        if (mFocused && mFocused->HandleKey(event))
            return;
        // The focused widget receives the character right after this.
        if (!(WantsText() && details::types_text(event)) && RunShortcut(event))
            return;

        if (event.key == Key::Tab)
            MoveFocus(event.shift);
        else if (!mPopups.empty() && (event.key == Key::Up || event.key == Key::Down))
            MoveFocus(event.key == Key::Up);
        else if (!mPopups.empty() && event.key == Key::Escape)
            ClosePopup();
        else if (mFocused && (event.key == Key::Enter || event.key == Key::Space))
        {
            mPressModifiers = {event.shift, event.shortcut, event.alt};
            KXUI_LOG(Info, "widget", "Activated {} with the keyboard", details::describe_widget(mFocused));
            mFocused->Activate();
        }
    }

    bool Context::RunShortcut(const KeyPressed& event)
    {
        if (!mPopups.empty())
            return false;
        if (mRoot && run_widget_shortcut(*mRoot, event))
            return true;

        const auto shortcut{std::ranges::find(mShortcuts, event, &std::pair<KeyPressed, std::function<void()>>::first)};
        if (shortcut == mShortcuts.end())
            return false;

        // Copied, because the function can change the shortcuts.
        const auto onPress{shortcut->second};
        onPress();
        return true;
    }

    bool Context::run_widget_shortcut(Widget& widget, const KeyPressed& event)
    {
        if (!widget.IsReachable() || !widget.IsEnabled())
            return false;
        if (widget.HandleShortcut(event))
            return true;
        for (const auto& child : widget.GetChildren())
            if (run_widget_shortcut(*child, event))
                return true;
        return false;
    }

    void Context::HandleFilesDropped(const FilesDropped& dropped)
    {
        if (!mMousePosition || dropped.files.empty())
            return;

        HideTooltip();
        // Like a press outside of them.
        if (!FindHovered())
            ClosePopups();

        const Vec2        position{*mMousePosition};
        const DragPayload payload{kFilesType, dropped.files, {}};
        for (auto* widget{FindHovered()}; widget; widget = widget->GetParent())
            if (widget->IsEnabled() && widget->GetDropArea(payload, widget->FromWindow(position)))
            {
                KXUI_LOG(Info, "drag", "{} files dropped on {}", dropped.files.size(), details::describe_widget(widget));
                widget->HandleDrop(payload, widget->FromWindow(position));
                break;
            }
        RefreshHover();
    }

    void Context::RefreshHover()
    {
        // Content can move below the pointer, for example while a list scrolls.
        if (mDragPayload)
        {
            UpdateDropArea();
            return;
        }
        SetInteraction(mHovered, FindHovered());
        if (mPicking && !mHovered)
            if (const auto* inspected{FindInspected()}; inspected && inspected != mInspected)
            {
                mInspected = inspected;
                mPaintDirty = true;
            }

        const Widget* owner{mHovered};
        while (owner && owner->GetTooltip().empty())
            owner = owner->GetParent();
        if (owner == mTooltipOwner)
            return;

        HideTooltip();
        mTooltipOwner = owner;
        mTooltipTime = mTime;
        mTooltipPending = owner && !mPressed;
    }

    Widget* Context::FindHovered() const
    {
        if (!mMousePosition)
            return nullptr;

        if (mInspector)
            if (auto* hit{mMouseViewport == ViewportId::Main ? mInspector->HitTest(*mMousePosition)
                                                             : mInspector->HitTestViewport(mMouseViewport, *mMousePosition)})
                return hit;
        if (mPicking)
            return nullptr;
        if (mToasts && mMouseViewport == ViewportId::Main)
            if (auto* hit{mToasts->HitTest(*mMousePosition)})
                return hit;

        for (size_t i{mPopups.size()}; i-- > 0;)
        {
            const auto& popup{mPopups[i]};
            if (popup.viewport == mMouseViewport)
                if (auto* hit{popup.widget->HitTest(*mMousePosition)})
                    return hit;
            if (popup.modal)
                return nullptr;
            if (popup.options.companion && FindViewport(popup.options.companion) == mMouseViewport)
                if (auto* hit{popup.options.companion->HitTest(*mMousePosition)})
                    return hit;
        }
        if (!mPopups.empty())
            return nullptr;
        if (mMouseViewport == ViewportId::Main)
            return mRoot ? mRoot->HitTest(*mMousePosition) : nullptr;

        const auto owner{std::ranges::find(mViewportOwners, mMouseViewport, &std::pair<ViewportId, Widget*>::first)};
        return owner != mViewportOwners.end() ? owner->second->HitTestViewport(mMouseViewport, *mMousePosition) : nullptr;
    }

    void Context::TrackTooltip()
    {
        if (mTooltipPending && mTime - mTooltipTime >= mTheme.tooltipDelay)
            ShowTooltip();
    }

    void Context::ShowTooltip()
    {
        mTooltipPending = false;
        constexpr Vec2 kPointerSize{12.f, 20.f};

        mTooltip = {.options = {
            .placement = PopupPlacement::Position, .position = mMousePosition.value_or(Vec2{}) + kPointerSize
        }};
        mTooltip.widget = column()
            .Padding(mTheme.popupBorderWidth)
            .Background(mTheme.popupBorder, mTheme.fieldRadius)
            .FadeIn({.duration = mTheme.interactionDuration})
            .Child(column()
                .Padding(mTheme.tooltip.padding)
                .Background(mTheme.popup, std::max(0.f, mTheme.fieldRadius - mTheme.popupBorderWidth))
                .Child(label(mTooltipOwner->GetTooltip()).FontSize(mTheme.fontSize * mTheme.tooltip.fontScale)))
            .Build();
        mTooltip.widget->SetContext(this);
        mLayoutDirty = true;
    }

    void Context::HideTooltip()
    {
        mTooltipPending = false;
        if (!mTooltip.widget)
            return;

        Retire(std::move(mTooltip.widget));
        mPaintDirty = true;
    }

    void Context::SetFocus(Widget* widget, bool visible)
    {
        const bool visibilityChanged{mFocusVisible != visible};
        mFocusVisible = visible;
        if (mFocused != widget)
            SetInteraction(mFocused, widget);
        else if (widget && visibilityChanged)
        {
            mPaintDirty = true;
            widget->HandleInteractionChanged();
        }
    }

    bool Context::Focus(Widget& widget)
    {
        const Widget* root{};
        for (const auto* ancestor{&widget}; ancestor; ancestor = ancestor->GetParent())
        {
            if (!ancestor->IsReachable())
                return false;
            root = ancestor;
        }
        if (root != (mPopups.empty() ? mRoot.get() : mPopups.back().widget.get()) || !widget.IsEnabled())
            return false;

        auto* target{widget.FindFocusTarget()};
        if (!target)
            return false;

        SetFocus(target, true);
        if (mLayoutDirty)
            mRevealPending = true;
        else
            RevealFocus({});
        return true;
    }

    void Context::ClearFocus()
    {
        SetFocus(nullptr, false);
    }

    void Context::MoveFocus(bool backwards)
    {
        std::vector<Widget*> candidates;
        if (auto* root{mPopups.empty() ? mRoot.get() : mPopups.back().widget.get()})
            details::collect_focusable(*root, candidates);
        if (candidates.empty())
            return;

        const auto   current{std::ranges::find(candidates, mFocused)};
        const size_t count{candidates.size()};
        size_t       next{backwards ? count - 1 : 0};
        if (current != candidates.end())
        {
            const auto index{static_cast<size_t>(current - candidates.begin())};
            next = (index + (backwards ? count - 1 : 1)) % count;
        }
        SetFocus(candidates[next], true);
        RevealFocus({});
    }

    void Context::RevealFocus(const Transition& transition)
    {
        if (mFocused)
            mFocused->RevealInAncestors(mFocused->GetBounds(), transition);
    }

    void Context::Retire(std::unique_ptr<Widget> widget)
    {
        Forget(*widget);
        widget->SetContext(nullptr);
        mRetired.push_back(std::move(widget));
    }

    void Context::Forget(Widget& widget)
    {
        for (auto** reference : {&mHovered, &mPressed, &mFocused})
            if (*reference == &widget)
                *reference = nullptr;
        std::erase(mAnimated, &widget);
        std::erase(mAwaitingLayout, &widget);

        if (mPanned == &widget)
            mPanned = nullptr;
        if (mInspected == &widget)
            mInspected = nullptr;
        if (mDragCandidate == &widget)
            mDragCandidate = nullptr;
        if (mDropTarget == &widget)
            mDropTarget = nullptr;
        if (mClickedWidget == &widget)
            mClickedWidget = nullptr;
        if (mTooltipOwner == &widget)
        {
            mTooltipOwner = nullptr;
            HideTooltip();
        }

        for (auto& popup : mPopups)
        {
            if (popup.previousFocus == &widget)
                popup.previousFocus = nullptr;
            if (popup.options.companion == &widget)
                popup.options.companion = nullptr;
        }
        std::erase_if(mViewportOwners, [&widget](const auto& entry) { return entry.second == &widget; });
        if (const auto anchored{std::ranges::find(mPopups, &widget, &Popup::anchor)}; anchored != mPopups.end())
        {
            anchored->anchor = nullptr;
            ClosePopupsFrom(static_cast<size_t>(anchored - mPopups.begin()));
        }

        widget.ReleaseTracker();
        for (const auto& child : widget.GetChildren())
            Forget(*child);
    }

    void Context::Layout()
    {
        KXUI_LOG(Debug, "context", "Layout");
        mLayoutDirty = false;
        mPaintDirty = true;
        if (mRoot)
        {
            mRoot->Measure(GetLayoutContext(), mDrawData.displaySize.x);
            mRoot->Arrange({0.f, 0.f, mDrawData.displaySize.x, mDrawData.displaySize.y});
        }
        for (auto& popup : mPopups)
            LayoutPopup(popup);
        if (mToasts)
        {
            const Vec2  display{mDrawData.displaySize};
            const float width{mToasts->Measure(GetLayoutContext(), display.x).x};
            mToasts->Arrange({display.x - width, 0.f, width, display.y});
        }
        if (mInspector)
        {
            mInspector->Measure(GetLayoutContext(), mDrawData.displaySize.x);
            mInspector->Arrange({0.f, 0.f, mDrawData.displaySize.x, mDrawData.displaySize.y});
        }
        if (mTooltip.widget)
        {
            const auto parent{FindViewport(mTooltipOwner)};
            const Vec2 desired{mTooltip.widget->Measure(GetLayoutContext(), mTheme.tooltip.maxWidth)};
            AssignViewport(mTooltip, parent, PlacePopup(mTooltip, desired, GetPopupArea(parent, mTooltip.options.position)));
        }
        for (auto* widget : std::exchange(mAwaitingLayout, {}))
            widget->HandleLayoutFinished();
        if (std::exchange(mRevealPending, false))
            RevealFocus({});
        RefreshHover();
    }

    void Context::LayoutPopup(Popup& popup)
    {
        const auto parent{popup.modal ? ViewportId::Main : FindViewport(popup.anchor)};
        const bool atPosition{popup.options.placement == PopupPlacement::Position};
        const Vec2 position{
            atPosition || popup.modal ? popup.options.position : popup.anchor->ToWindow(popup.anchor->GetBounds()).Position()
        };
        const Rect area{GetPopupArea(parent, position)};

        const float maxWidth{std::max(0.f, area.width - 2.f * details::kPopupMargin)};
        AssignViewport(popup, parent, PlacePopup(popup, popup.widget->Measure(GetLayoutContext(), maxWidth), area));

        if (std::exchange(popup.fresh, false) && &popup == &mPopups.back())
            RevealFocus(kInstant);
    }

    void Context::AssignViewport(Popup& popup, ViewportId parent, const Rect& rect)
    {
        const auto outer{GetViewportRect(parent)};
        const bool fits{parent == ViewportId::Main || !SupportsViewports() || outer.Contains(rect)};
        if (fits)
            popup.viewport = parent;
        else if (!popup.detached)
            popup.viewport = CreateViewportId();
        popup.detached = !fits;
        popup.widget->Arrange(rect);
    }

    Rect Context::PlacePopup(const Popup& popup, Vec2 desired, const Rect& area) const
    {
        constexpr float kGap{4.f};
        constexpr float kMargin{details::kPopupMargin};

        const float left{area.x + kMargin};
        const float top{area.y + kMargin};
        const float right{area.x + area.width - kMargin};
        const float bottom{area.y + area.height - kMargin};
        const Vec2  limit{std::max(0.f, right - left), std::max(0.f, bottom - top)};
        Vec2        size{std::min(desired.x, limit.x), std::min(desired.y, limit.y)};
        const auto clampInside{[&](Vec2 position)
        {
            return Rect{
                std::clamp(position.x, left, std::max(left, right - size.x)),
                std::clamp(position.y, top, std::max(top, bottom - size.y)), size.x, size.y
            };
        }};

        if (popup.modal)
            return clampInside(area.Position() + (area.Size() - size) * 0.5f);
        if (popup.options.placement == PopupPlacement::Position)
            return clampInside(popup.options.position);

        const Rect anchor{popup.anchor->ToWindow(popup.anchor->GetBounds())};
        if (popup.options.placement == PopupPlacement::Beside)
        {
            const float beside{anchor.x + anchor.width + kGap};
            return clampInside({beside + size.x <= right ? beside : anchor.x - kGap - size.x, anchor.y - kGap});
        }

        const float below{bottom - (anchor.y + anchor.height + kGap)};
        const float above{anchor.y - kGap - top};
        const bool  placeBelow{desired.y <= below || below >= above};
        size.x = std::min(std::max(size.x, anchor.width), limit.x);
        size.y = std::clamp(desired.y, 0.f, std::max(0.f, placeBelow ? below : above));
        return clampInside({anchor.x, placeBelow ? anchor.y + anchor.height + kGap : anchor.y - kGap - size.y});
    }

    void Context::Paint()
    {
        mPaintDirty = false;

        uint32_t atlasHeight{};
        do
        {
            // Growing the atlas mid-paint invalidates texture coordinates that were already emitted.
            atlasHeight = mFont->GetTexture().height;
            mDrawData.vertices.clear();
            mDrawData.indices.clear();
            mDrawData.commands.clear();

            mViewports.clear();

            Painter painter{mDrawData, mViewports, *mFont, mTheme};
            if (mRoot)
                mRoot->Paint(painter);
            for (const auto& popup : mPopups)
            {
                if (popup.modal)
                {
                    painter.PushLayer({}, popup.widget->GetOpacity());
                    painter.FillRect({0.f, 0.f, mDrawData.displaySize.x, mDrawData.displaySize.y}, mTheme.backdrop);
                    painter.PopLayer();
                }
                PaintPopup(painter, popup, *popup.widget, ViewportKind::Popup);
            }
            if (mToasts)
                mToasts->Paint(painter);
            PaintInspector(painter);
            if (mTooltip.widget)
                PaintPopup(painter, mTooltip, *mTooltip.widget, ViewportKind::Overlay);
            PaintDrag(painter);
            painter.Finish();
        }
        while (atlasHeight != mFont->GetTexture().height);

        mDrawData.fontTexture = mFont->GetTexture();
        ++mDrawData.version;
        for (auto& viewport : mViewports)
        {
            viewport.drawData.fontTexture = mDrawData.fontTexture;
            viewport.drawData.version = mDrawData.version;
        }
    }

    void Context::PaintPopup(Painter& painter, const Popup& popup, const Widget& widget, ViewportKind kind) const
    {
        if (popup.viewport == ViewportId::Main)
        {
            widget.Paint(painter);
            return;
        }
        if (popup.detached)
        {
            // Operating system windows have square corners, so the border color fills what the rounding leaves.
            painter.PushViewport(popup.viewport, kind, widget.GetBounds(), mTheme.popupBorder);
            widget.Paint(painter);
            painter.PopViewport();
            return;
        }
        painter.ResumeViewport(popup.viewport);
        widget.Paint(painter);
        painter.PopViewport();
    }
}
