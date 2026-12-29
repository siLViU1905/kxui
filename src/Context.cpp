#include "kxui/Context.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "kxui/Builders.h"

namespace kxui
{
    namespace details
    {
        constexpr float kPopupMargin{8.f};

        void collect_focusable(Widget& widget, std::vector<Widget*>& result)
        {
            if (!widget.IsReachable())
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

        template<typename... Overloads>
        struct VisitOverloads : Overloads...
        {
            using Overloads::operator()...;
        };
    }

    Context::Context(std::unique_ptr<FontAtlas> font, const Theme& theme) : mFont(std::move(font)),
                                                                           mTheme(theme),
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
            PushPopup({std::move(popup), &anchor, mFocused, options});
    }

    void Context::OpenDialog(std::unique_ptr<Widget> dialog, Widget* initialFocus)
    {
        ClosePopups();
        if (dialog)
            PushPopup({std::move(dialog), nullptr, mFocused, {.initialFocus = initialFocus}, true});
    }

    void Context::PushPopup(Popup popup)
    {
        popup.widget->SetContext(this);
        mLayoutDirty = true;
        HideTooltip();
        SetInteraction(mPressed, nullptr);
        auto* focus{popup.options.initialFocus};
        mPopups.push_back(std::move(popup));
        SetFocus(focus, mFocusVisible);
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

    void Context::SetDisplay(Vec2 logicalSize, float scale)
    {
        if (scale <= 0.f || (mDrawData.displaySize == logicalSize && mDrawData.scale == scale))
            return;

        mDrawData.displaySize = logicalSize;
        mDrawData.scale = scale;
        mLayoutDirty = true;
    }

    void Context::AdvanceTime(float seconds)
    {
        mDeltaTime += std::max(0.f, seconds);
    }

    CursorShape Context::GetCursorShape() const
    {
        const auto* widget{mPressed ? mPressed : mHovered};
        return widget ? widget->GetCursorShape() : CursorShape::Arrow;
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

        for (const auto& event : std::exchange(mEvents, {}))
        {
            // Handlers can rearrange the tree, and the next event has to see the new positions.
            if (mLayoutDirty)
                Layout();
            Dispatch(event);
        }

        if (mLayoutDirty)
            Layout();

        const bool changed{mPaintDirty};
        if (changed)
            Paint();

        mRetired.clear();
        mWasAnimating = IsAnimating();
        return changed;
    }

    const DrawData& Context::GetDrawData() const
    {
        return mDrawData;
    }

    bool Context::IsAnimating() const
    {
        return !mAnimated.empty();
    }

    std::optional<float> Context::GetWaitTimeout() const
    {
        if (!mTooltipPending)
            return std::nullopt;
        return static_cast<float>(std::max(0.0, mTooltipTime + mTheme.tooltipDelay - mTime));
    }

    void Context::ReleaseInteraction(const Widget& widget)
    {
        for (auto** reference : {&mHovered, &mPressed, &mFocused})
            if (*reference && details::contains(widget, *reference))
                SetInteraction(*reference, nullptr);
    }

    bool Context::WantsMouse() const
    {
        return mHovered || mPressed || !mPopups.empty();
    }

    bool Context::WantsKeyboard() const
    {
        return mFocused;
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
                           mMousePosition = moved.position;
                           RefreshHover();
                           if (mPressed)
                               mPressed->HandleDrag(moved.position);
                           else if (mHovered)
                               mHovered->HandleHover(moved.position);
                       },
                       [this](const MouseLeftWindow&)
                       {
                           mMousePosition.reset();
                           RefreshHover();
                       },
                       [this](const MousePressed& pressed) { HandleMousePressed(pressed.button); },
                       [this](const MouseReleased& released) { HandleMouseReleased(released.button); },
                       [this](const MouseScrolled& scrolled) { HandleMouseScrolled(scrolled.lines); },
                       [this](const KeyPressed& pressed) { HandleKeyPressed(pressed); },
                       [this](const TextEntered& entered)
                       {
                           if (mFocused)
                               mFocused->HandleText(entered.codepoint);
                       },
                       [this](const WindowFocusLost&) { SetInteraction(mPressed, nullptr); }
                   }, event);
    }

    void Context::HandleMousePressed(MouseButton button)
    {
        HideTooltip();
        if (!mPopups.empty())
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
                if (const auto onContextMenu{widget->mOnContextMenu})
                {
                    onContextMenu(*mMousePosition);
                    break;
                }
        }
        if (button != MouseButton::Left)
            return;

        TrackClicks();
        SetInteraction(mPressed, mHovered && mHovered->IsInteractive() ? mHovered : nullptr);
        if (!mPressed || mPressed->IsFocusable())
            SetFocus(mPressed, false);
        if (mPressed && mMousePosition)
            mPressed->HandlePress(*mMousePosition, mClickCount);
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
        if (button != MouseButton::Left || !mPressed)
            return;

        auto* pressed{mPressed};
        if (mMousePosition)
            pressed->HandleRelease(*mMousePosition);
        // Releasing can remove the widget, for example when a dragged tab is dropped.
        if (mPressed != pressed)
            return;

        SetInteraction(mPressed, nullptr);
        if (pressed == mHovered)
            pressed->Activate();
    }

    void Context::HandleMouseScrolled(Vec2 lines)
    {
        HideTooltip();
        for (auto* widget{mHovered}; widget; widget = widget->GetParent())
            if (widget->HandleScroll(lines))
                break;
        RefreshHover();
    }

    void Context::HandleKeyPressed(const KeyPressed& event)
    {
        HideTooltip();
        if (mFocused && mFocused->HandleKey(event))
            return;

        if (event.key == Key::Tab)
            MoveFocus(event.shift);
        else if (!mPopups.empty() && (event.key == Key::Up || event.key == Key::Down))
            MoveFocus(event.key == Key::Up);
        else if (!mPopups.empty() && event.key == Key::Escape)
            ClosePopup();
        else if (mFocused && (event.key == Key::Enter || event.key == Key::Space))
            mFocused->Activate();
    }

    void Context::RefreshHover()
    {
        SetInteraction(mHovered, FindHovered());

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

        for (size_t i{mPopups.size()}; i-- > 0;)
        {
            const auto& popup{mPopups[i]};
            if (auto* hit{popup.widget->HitTest(*mMousePosition)})
                return hit;
            if (popup.modal)
                return nullptr;
            if (popup.options.companion)
                if (auto* hit{popup.options.companion->HitTest(*mMousePosition)})
                    return hit;
        }
        return mRoot && mPopups.empty() ? mRoot->HitTest(*mMousePosition) : nullptr;
    }

    void Context::TrackTooltip()
    {
        if (mTooltipPending && mTime - mTooltipTime >= mTheme.tooltipDelay)
            ShowTooltip();
    }

    void Context::ShowTooltip()
    {
        mTooltipPending = false;
        mTooltipPosition = mMousePosition.value_or(Vec2{});
        mTooltip = column()
            .Padding(1.f)
            .Background(mTheme.popupBorder, mTheme.fieldRadius)
            .FadeIn({.duration = mTheme.interactionDuration})
            .Child(column()
                .Padding(Edges::symmetric(10.f, 6.f))
                .Background(mTheme.popup, mTheme.fieldRadius - 1.f)
                .Child(label(mTooltipOwner->GetTooltip()).FontSize(mTheme.fontSize * 0.875f)))
            .Build();
        mTooltip->SetContext(this);
        mLayoutDirty = true;
    }

    void Context::HideTooltip()
    {
        mTooltipPending = false;
        if (!mTooltip)
            return;

        Retire(std::move(mTooltip));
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

    void Context::Forget(const Widget& widget)
    {
        for (auto** reference : {&mHovered, &mPressed, &mFocused})
            if (*reference == &widget)
                *reference = nullptr;
        std::erase(mAnimated, &widget);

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
        if (const auto anchored{std::ranges::find(mPopups, &widget, &Popup::anchor)}; anchored != mPopups.end())
        {
            anchored->anchor = nullptr;
            ClosePopupsFrom(static_cast<size_t>(anchored - mPopups.begin()));
        }

        for (const auto& child : widget.GetChildren())
            Forget(*child);
    }

    void Context::Layout()
    {
        mLayoutDirty = false;
        mPaintDirty = true;
        if (mRoot)
        {
            mRoot->Measure(GetLayoutContext(), mDrawData.displaySize.x);
            mRoot->Arrange({0.f, 0.f, mDrawData.displaySize.x, mDrawData.displaySize.y});
        }
        for (auto& popup : mPopups)
            LayoutPopup(popup);
        if (mTooltip)
        {
            constexpr float kMaxWidth{320.f};
            constexpr Vec2  kPointerSize{12.f, 20.f};

            const Popup tooltip{.options = {.placement = PopupPlacement::Position, .position = mTooltipPosition + kPointerSize}};
            mTooltip->Arrange(PlacePopup(tooltip, mTooltip->Measure(GetLayoutContext(), kMaxWidth)));
        }
        RefreshHover();
    }

    void Context::LayoutPopup(Popup& popup)
    {
        const float maxWidth{std::max(0.f, mDrawData.displaySize.x - 2.f * details::kPopupMargin)};
        popup.widget->Arrange(PlacePopup(popup, popup.widget->Measure(GetLayoutContext(), maxWidth)));

        if (std::exchange(popup.fresh, false) && &popup == &mPopups.back())
            RevealFocus(kInstant);
    }

    Rect Context::PlacePopup(const Popup& popup, Vec2 desired) const
    {
        constexpr float kGap{4.f};
        constexpr float kMargin{details::kPopupMargin};

        const Vec2 display{mDrawData.displaySize};
        const Vec2 limit{std::max(0.f, display.x - 2.f * kMargin), std::max(0.f, display.y - 2.f * kMargin)};
        Vec2       size{std::min(desired.x, limit.x), std::min(desired.y, limit.y)};
        const auto clampInside{[&](Vec2 position)
        {
            return Rect{
                std::clamp(position.x, kMargin, std::max(kMargin, display.x - kMargin - size.x)),
                std::clamp(position.y, kMargin, std::max(kMargin, display.y - kMargin - size.y)), size.x, size.y
            };
        }};

        if (popup.modal)
            return clampInside((display - size) * 0.5f);
        if (popup.options.placement == PopupPlacement::Position)
            return clampInside(popup.options.position);

        const Rect anchor{popup.anchor->GetBounds()};
        if (popup.options.placement == PopupPlacement::Beside)
        {
            const float right{anchor.x + anchor.width + kGap};
            const bool  fits{right + size.x <= display.x - kMargin};
            return clampInside({fits ? right : anchor.x - kGap - size.x, anchor.y - kGap});
        }

        const float below{display.y - kMargin - (anchor.y + anchor.height + kGap)};
        const float above{anchor.y - kGap - kMargin};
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

            Painter painter{mDrawData, *mFont, mTheme};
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
                popup.widget->Paint(painter);
            }
            if (mTooltip)
                mTooltip->Paint(painter);
            painter.Finish();
        }
        while (atlasHeight != mFont->GetTexture().height);

        mDrawData.fontTexture = mFont->GetTexture();
        ++mDrawData.version;
    }
}
