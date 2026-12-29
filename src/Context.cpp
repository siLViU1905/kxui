#include "kxui/Context.h"

#include <algorithm>
#include <utility>

namespace kxui
{
    namespace details
    {
        void collect_focusable(Widget& widget, std::vector<Widget*>& result)
        {
            if (widget.IsFocusable())
                result.push_back(&widget);
            for (const auto& child : widget.GetChildren())
                collect_focusable(*child, result);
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
                                                                           mPopupAnchor(nullptr),
                                                                           mDeltaTime(0.f),
                                                                           mFocusVisible(false),
                                                                           mWasAnimating(false),
                                                                           mPopupOpened(false),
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

    void Context::OpenPopup(std::unique_ptr<Widget> popup, Widget& anchor, Widget* initialFocus)
    {
        ClosePopup();
        if (!popup)
            return;

        mPopup = std::move(popup);
        mPopup->SetContext(this);
        mPopupAnchor = &anchor;
        mPopupOpened = true;
        mLayoutDirty = true;
        SetInteraction(mPressed, nullptr);
        SetFocus(initialFocus, mFocusVisible);
    }

    void Context::ClosePopup()
    {
        if (!mPopup)
            return;

        auto* anchor{std::exchange(mPopupAnchor, nullptr)};
        Retire(std::move(mPopup));
        if (anchor && anchor->IsFocusable())
            SetFocus(anchor, mFocusVisible);
        mPaintDirty = true;
        RefreshHover();
    }

    bool Context::HasPopup() const
    {
        return mPopup != nullptr;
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

    bool Context::WantsMouse() const
    {
        return mHovered || mPressed || mPopup;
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
        const float deltaTime{mWasAnimating ? elapsed : 0.f};
        if (mAnimated.empty())
            return;

        mPaintDirty = true;
        // Taken out of the member because a widget may start animating its children.
        for (auto* widget : std::exchange(mAnimated, {}))
            if (widget->Animate(deltaTime))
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
            if (widget)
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
        if (mPopup && !mHovered)
        {
            ClosePopup();
            return;
        }
        if (button != MouseButton::Left)
            return;

        SetInteraction(mPressed, mHovered && mHovered->IsInteractive() ? mHovered : nullptr);
        if (!mPressed || mPressed->IsFocusable())
            SetFocus(mPressed, false);
        if (mPressed && mMousePosition)
            mPressed->HandlePress(*mMousePosition);
    }

    void Context::HandleMouseReleased(MouseButton button)
    {
        if (button != MouseButton::Left || !mPressed)
            return;

        auto* pressed{mPressed};
        SetInteraction(mPressed, nullptr);
        if (pressed == mHovered)
            pressed->Activate();
    }

    void Context::HandleMouseScrolled(Vec2 lines)
    {
        for (auto* widget{mHovered}; widget; widget = widget->GetParent())
            if (widget->HandleScroll(lines))
                break;
        RefreshHover();
    }

    void Context::HandleKeyPressed(const KeyPressed& event)
    {
        if (mFocused && mFocused->HandleKey(event))
            return;

        if (event.key == Key::Tab)
            MoveFocus(event.shift);
        else if (mPopup && (event.key == Key::Up || event.key == Key::Down))
            MoveFocus(event.key == Key::Up);
        else if (mPopup && event.key == Key::Escape)
            ClosePopup();
        else if (mFocused && (event.key == Key::Enter || event.key == Key::Space))
            mFocused->Activate();
    }

    void Context::RefreshHover()
    {
        auto* root{mPopup ? mPopup.get() : mRoot.get()};
        SetInteraction(mHovered, root && mMousePosition ? root->HitTest(*mMousePosition) : nullptr);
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
        if (auto* root{mPopup ? mPopup.get() : mRoot.get()})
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
        if (!mFocused)
            return;

        for (auto* ancestor{mFocused->GetParent()}; ancestor; ancestor = ancestor->GetParent())
            ancestor->Reveal(mFocused->GetBounds(), transition);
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
        if (mPopupAnchor == &widget)
        {
            mPopupAnchor = nullptr;
            ClosePopup();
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
        if (mPopup)
            LayoutPopup();
        RefreshHover();
    }

    void Context::LayoutPopup()
    {
        constexpr float kGap{4.f};
        constexpr float kMargin{8.f};

        const Vec2  display{mDrawData.displaySize};
        const Rect  anchor{mPopupAnchor->GetBounds()};
        const float maxWidth{std::max(0.f, display.x - 2.f * kMargin)};
        const Vec2  desired{mPopup->Measure(GetLayoutContext(), maxWidth)};
        const float width{std::min(std::max(desired.x, anchor.width), maxWidth)};

        const float below{display.y - kMargin - (anchor.y + anchor.height + kGap)};
        const float above{anchor.y - kGap - kMargin};
        const bool  placeBelow{desired.y <= below || below >= above};
        const float height{std::clamp(desired.y, 0.f, std::max(0.f, placeBelow ? below : above))};

        const float x{std::clamp(anchor.x, kMargin, std::max(kMargin, display.x - kMargin - width))};
        const float y{placeBelow ? anchor.y + anchor.height + kGap : anchor.y - kGap - height};
        mPopup->Arrange({x, y, width, height});

        if (std::exchange(mPopupOpened, false))
            RevealFocus(kInstant);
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
            if (mPopup)
                mPopup->Paint(painter);
            painter.Finish();
        }
        while (atlasHeight != mFont->GetTexture().height);

        mDrawData.fontTexture = mFont->GetTexture();
        ++mDrawData.version;
    }
}
