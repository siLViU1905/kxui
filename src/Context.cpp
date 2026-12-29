#include "kxui/Context.h"

#include <algorithm>
#include <utility>

namespace kxui
{
    namespace details
    {
        void collect_interactive(Widget& widget, std::vector<Widget*>& result)
        {
            if (widget.IsInteractive())
                result.push_back(&widget);
            for (const auto& child : widget.GetChildren())
                collect_interactive(*child, result);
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
                                                                           mFocusVisible(false),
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

    CursorShape Context::GetCursorShape() const
    {
        return mHovered && mHovered->IsInteractive() ? CursorShape::Hand : CursorShape::Arrow;
    }

    bool Context::Update()
    {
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
        return changed;
    }

    const DrawData& Context::GetDrawData() const
    {
        return mDrawData;
    }

    bool Context::WantsMouse() const
    {
        return mHovered || mPressed;
    }

    bool Context::WantsKeyboard() const
    {
        return mFocused;
    }

    void Context::Dispatch(const InputEvent& event)
    {
        std::visit(details::VisitOverloads{
                       [this](const MouseMoved& moved)
                       {
                           mMousePosition = moved.position;
                           RefreshHover();
                       },
                       [this](const MouseLeftWindow&)
                       {
                           mMousePosition.reset();
                           RefreshHover();
                       },
                       [this](const MousePressed& pressed) { HandleMousePressed(pressed.button); },
                       [this](const MouseReleased& released) { HandleMouseReleased(released.button); },
                       [this](const KeyPressed& pressed) { HandleKeyPressed(pressed); },
                       [this](const WindowFocusLost&)
                       {
                           mPressed = nullptr;
                           mPaintDirty = true;
                       }
                   }, event);
    }

    void Context::HandleMousePressed(MouseButton button)
    {
        if (button != MouseButton::Left)
            return;

        mPressed = mHovered && mHovered->IsInteractive() ? mHovered : nullptr;
        SetFocus(mPressed, false);
        mPaintDirty = true;
    }

    void Context::HandleMouseReleased(MouseButton button)
    {
        if (button != MouseButton::Left || !mPressed)
            return;

        auto* pressed{std::exchange(mPressed, nullptr)};
        mPaintDirty = true;
        if (pressed == mHovered)
            pressed->Activate();
    }

    void Context::HandleKeyPressed(const KeyPressed& event)
    {
        if (event.key == Key::Tab)
            MoveFocus(event.shift);
        else if (mFocused && (event.key == Key::Enter || event.key == Key::Space))
            mFocused->Activate();
    }

    void Context::RefreshHover()
    {
        auto* hovered{mRoot && mMousePosition ? mRoot->HitTest(*mMousePosition) : nullptr};
        if (hovered == mHovered)
            return;

        mHovered = hovered;
        mPaintDirty = true;
    }

    void Context::SetFocus(Widget* widget, bool visible)
    {
        mFocused = widget;
        mFocusVisible = visible;
        mPaintDirty = true;
    }

    void Context::MoveFocus(bool backwards)
    {
        std::vector<Widget*> candidates;
        if (mRoot)
            details::collect_interactive(*mRoot, candidates);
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

        for (const auto& child : widget.GetChildren())
            Forget(*child);
    }

    void Context::Layout()
    {
        mLayoutDirty = false;
        mPaintDirty = true;
        if (mRoot)
        {
            mRoot->Measure(LayoutContext{*mFont, mTheme, mDrawData.scale});
            mRoot->Arrange({0.f, 0.f, mDrawData.displaySize.x, mDrawData.displaySize.y});
        }
        RefreshHover();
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
            painter.Finish();
        }
        while (atlasHeight != mFont->GetTexture().height);

        mDrawData.fontTexture = mFont->GetTexture();
        ++mDrawData.version;
    }
}
