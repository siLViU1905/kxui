#include "kxui/widgets/DockArea.h"

#include <algorithm>
#include <array>
#include <ranges>
#include <unordered_map>
#include <utility>

#include "DockLayout.h"
#include "DockWindowFrame.h"
#include "SplitHandle.h"
#include "TabRow.h"
#include "TabTitle.h"
#include "kxui/Context.h"
#include "kxui/widgets/ScrollView.h"

namespace kxui
{
    namespace details
    {
        constexpr float kDropRatio{0.5f};
        constexpr float kMinRatio{0.05f};
        constexpr Vec2  kFloatingSize{320.f, 240.f};
        constexpr float kDefaultWindowOffset{40.f};
        // How much of a floating window always stays inside the area.
        constexpr float kMinVisible{40.f};

        constexpr std::array kDockSides{DockSide::Center, DockSide::Left, DockSide::Right, DockSide::Top, DockSide::Bottom};
    }

    DockArea::DockArea() : mRoot(std::make_unique<Node>()), mDragged(nullptr), mDragViewport(ViewportId::Main), mWindowsOnly(false)
    {
    }

    DockArea::~DockArea() = default;

    bool DockArea::IsOpaque() const
    {
        return !mWindowsOnly;
    }

    std::span<const std::unique_ptr<Widget>> DockArea::GetChildren() const
    {
        return mChildren;
    }

    Widget* DockArea::HitTest(Vec2 position)
    {
        if (!IsReachable() || !GetBounds().Contains(position))
            return nullptr;

        for (const auto& child : mChildren | std::views::reverse)
            if (const auto* window{FindWindow(*child)}; !window || !window->IsDetached())
                if (auto* hit{child->HitTest(position)})
                    return IsEnabled() ? hit : this;
        return mWindowsOnly ? nullptr : this;
    }

    Widget* DockArea::HitTestViewport(ViewportId id, Vec2 position)
    {
        for (const auto& child : mChildren | std::views::reverse)
            if (const auto* window{FindWindow(*child)}; window && window->viewport == id)
                if (auto* hit{child->HitTest(position)})
                    return IsEnabled() ? hit : this;
        return nullptr;
    }

    std::optional<ViewportId> DockArea::GetChildViewport(const Widget& child) const
    {
        const auto* window{FindWindow(child)};
        return window && window->IsDetached() ? std::optional{window->viewport} : std::nullopt;
    }

    void DockArea::AddPanel(std::string title, std::unique_ptr<Widget> content, const DockOptions& options)
    {
        if (!content || HasPanel(title))
            return;

        mPanels.push_back(std::make_unique<Panel>(std::move(title)));
        auto& panel{*mPanels.back()};
        panel.closable = options.closable;

        details::TabTitleCallbacks callbacks;
        callbacks.onSelect = [this, &panel] { SelectPanel(panel.title); };
        callbacks.onDrag = [this, &panel](Vec2 position)
        {
            mDragged = &panel;
            mDragPosition = position;
            if (mDragViewport == ViewportId::Main && GetContext()->SupportsViewports())
                mDragViewport = GetContext()->OpenViewport(*this);
            InvalidatePaint();
        };
        callbacks.onDrop = [this, &panel](Vec2 position) { Drop(panel, position); };
        callbacks.onDragCancel = [this] { EndDrag(); };
        if (options.closable)
            callbacks.onClose = [this, &panel] { ClosePanel(panel); };

        auto tab{std::make_unique<details::TabTitle>(panel.title, std::move(callbacks))};
        auto view{std::make_unique<ScrollView>(std::move(content))};
        panel.tab = tab.get();
        panel.content = view.get();
        Adopt(*tab);
        Adopt(*view);
        mChildren.push_back(std::move(tab));
        mChildren.push_back(std::move(view));
        Insert(panel, options);
    }

    void DockArea::RemovePanel(std::string_view title)
    {
        if (auto* panel{FindPanel(title)})
            Destroy(*panel);
    }

    void DockArea::MovePanel(std::string_view title, const DockOptions& options)
    {
        auto* panel{FindPanel(title)};
        if (!panel || options.relativeTo == title)
            return;

        Detach(*panel);
        Insert(*panel, options);
    }

    void DockArea::SelectPanel(std::string_view title)
    {
        auto* panel{FindPanel(title)};
        if (!panel)
            return;

        auto* leaf{FindLeaf(*panel)};
        leaf->selected = static_cast<size_t>(std::ranges::find(leaf->panels, panel) - leaf->panels.begin());
        InvalidateLayout();
    }

    bool DockArea::HasPanel(std::string_view title) const
    {
        return FindPanel(title);
    }

    bool DockArea::IsFloating(std::string_view title) const
    {
        const auto* panel{FindPanel(title)};
        if (!panel)
            return false;

        const auto* leaf{FindLeaf(*panel)};
        return !visit_leaves(mRoot.get(), [leaf](const Node& candidate) { return &candidate == leaf; });
    }

    void DockArea::SetWindowsOnly(bool windowsOnly)
    {
        mWindowsOnly = windowsOnly;
        InvalidatePaint();
    }

    void DockArea::SetOnClose(OnClose onClose)
    {
        mOnClose = std::move(onClose);
    }

    Vec2 DockArea::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        constexpr Vec2 kSize{400.f, 300.f};
        for (const auto& panel : mPanels)
            panel->tab->Measure(layout, maxWidth);
        return {std::min(kSize.x, maxWidth), kSize.y};
    }

    void DockArea::ArrangeContent(const Rect& bounds)
    {
        ArrangeNode(*mRoot, bounds);

        const Vec2 previousPosition{std::exchange(mMainWindowPosition, GetContext()->GetMainWindowPosition())};
        const Vec2 moved{previousPosition - mMainWindowPosition};
        for (auto& window : mWindows)
        {
            // Detached windows keep their place on the desktop when the main window moves.
            if (window.IsDetached())
            {
                window.rect.x += moved.x;
                window.rect.y += moved.y;
            }
            ArrangeWindow(window, bounds);
        }
    }

    void DockArea::ArrangeWindow(Window& window, const Rect& bounds)
    {
        auto&      context{*GetContext()};
        const auto getAbsolute{[&] { return window.rect + Rect{bounds.x, bounds.y, 0.f, 0.f}; }};

        // Switching while a mouse button is down would destroy the window that receives the mouse input.
        if (!window.frame->IsHeld() && !mDragged)
        {
            const Vec2 display{context.GetDrawData().displaySize};
            const auto absolute{getAbsolute()};
            const bool inside{bounds.Contains(absolute) && Rect{0.f, 0.f, display.x, display.y}.Contains(absolute)};
            const bool detach{!inside && context.SupportsViewports()};
            if (detach && !window.IsDetached())
                window.viewport = context.OpenViewport(*this);
            else if (!detach && window.IsDetached())
                context.CloseViewport(std::exchange(window.viewport, ViewportId::Main));
        }

        auto&      rect{window.rect};
        const bool free{window.IsDetached() || (context.SupportsViewports() && window.frame->IsHeld())};
        const auto area{free ? context.GetMonitorArea(getAbsolute().Position()) - Rect{bounds.x, bounds.y, 0.f, 0.f}
                             : Rect{0.f, 0.f, bounds.width, bounds.height}};
        rect.x = std::clamp(rect.x, area.x + details::kMinVisible - rect.width,
                            std::max(area.x, area.x + area.width - details::kMinVisible));
        rect.y = std::clamp(rect.y, area.y, std::max(area.y, area.y + area.height - details::kMinVisible));

        const auto  theme{GetTheme()};
        const float border{theme.dock.resizeBorder};
        window.frame->Arrange(getAbsolute());
        ArrangeNode(*window.root, getAbsolute().Inset({border, theme.popupBorderWidth, border, border}));
    }

    void DockArea::ArrangeNode(Node& node, const Rect& bounds)
    {
        node.bounds = bounds;
        if (!node.IsLeaf())
        {
            const float thickness{GetTheme().splitter.thickness};
            const float available{std::max(0.f, (node.sideBySide ? bounds.width : bounds.height) - thickness)};
            const float first{available * node.ratio};
            const auto  slice{[&](float start, float size)
            {
                return node.sideBySide ? Rect{bounds.x + start, bounds.y, size, bounds.height}
                                       : Rect{bounds.x, bounds.y + start, bounds.width, size};
            }};
            ArrangeNode(*node.first, slice(0.f, first));
            ArrangeNode(*node.second, slice(first + thickness, available - first));
            node.handle->Arrange(slice(first, thickness));
            return;
        }

        const auto  layout{GetLayoutContext()};
        const auto& style{layout.GetTheme().dock};
        float       x{bounds.x + style.tabInset};
        node.headerHeight = 0.f;

        std::vector<float> widths;
        for (const auto* panel : node.panels)
            widths.push_back(panel->tab->GetDesiredSize().x);
        const float titleSpace{bounds.width - style.tabInset * static_cast<float>(widths.size() + 1)};
        const float limit{details::find_title_limit(widths, titleSpace)};
        for (size_t i{}; i < node.panels.size(); ++i)
        {
            const auto& panel{*node.panels[i]};
            const Vec2  desired{panel.tab->GetDesiredSize()};
            const Vec2  size{std::min(desired.x, limit), desired.y};
            node.headerHeight = std::max(node.headerHeight, size.y + 2.f * style.tabInset);
            panel.tab->Arrange({x, bounds.y + style.tabInset, size.x, size.y});
            panel.tab->SetSelected(i == node.selected);
            x += size.x + style.tabInset;
        }

        const Rect content{
            bounds.Inset({style.contentPadding, node.headerHeight + style.contentPadding, style.contentPadding, style.contentPadding})
        };
        const Rect available{content.x, content.y, std::max(0.f, content.width), std::max(0.f, content.height)};
        for (size_t i{}; i < node.panels.size(); ++i)
        {
            auto& widget{*node.panels[i]->content};
            // Changing the visibility requests another layout, so it must only happen on real changes.
            widget.SetVisible(i == node.selected);
            if (i != node.selected)
                continue;
            widget.Measure(layout, available.width);
            widget.Arrange(available);
        }
    }

    void DockArea::PaintContent(Painter& painter) const
    {
        const auto* target{mDragged ? FindLeafAt(mDragPosition) : nullptr};
        const auto  detachedTarget{
            std::ranges::find_if(mWindows, [target](const Window& window)
            {
                return window.IsDetached() && contains_node(window, target);
            })
        };

        painter.PushClip(GetBounds());
        if (!mWindowsOnly)
            PaintNode(painter, *mRoot);
        for (const auto& window : mWindows)
            if (!window.IsDetached())
            {
                window.frame->Paint(painter);
                PaintNode(painter, *window.root);
            }
        if (target && detachedTarget == mWindows.end())
            PaintDropMarkers(painter, *target);
        painter.PopClip();

        for (const auto& window : mWindows)
        {
            if (!window.IsDetached())
                continue;

            painter.PushViewport(window.viewport, ViewportKind::Window, window.frame->GetBounds(), painter.GetTheme().popupBorder);
            window.frame->Paint(painter);
            PaintNode(painter, *window.root);
            if (contains_node(window, target))
                PaintDropMarkers(painter, *target);
            painter.PopViewport();
        }
        if (mDragged)
            PaintDragLabel(painter, detachedTarget != mWindows.end() ? target : nullptr);
    }

    void DockArea::PaintNode(Painter& painter, const Node& node) const
    {
        if (!node.IsLeaf())
        {
            PaintNode(painter, *node.first);
            PaintNode(painter, *node.second);
            node.handle->Paint(painter);
            return;
        }

        const auto& theme{painter.GetTheme()};
        painter.PushClip(node.bounds);
        painter.FillRect(node.bounds, theme.popup, theme.fieldRadius);
        for (const auto* panel : node.panels)
            panel->tab->Paint(painter);
        painter.FillRect({node.bounds.x, node.bounds.y + node.headerHeight - 1.f, node.bounds.width, 1.f}, theme.popupBorder);
        for (const auto* panel : node.panels)
            panel->content->Paint(painter);
        painter.PopClip();
    }

    void DockArea::PaintDropMarkers(Painter& painter, const Node& leaf) const
    {
        const auto& theme{painter.GetTheme()};
        const auto  target{FindDropTarget(mDragPosition)};
        if (target.leaf)
        {
            auto preview{theme.accent};
            preview.a = 70;
            painter.FillRect(get_preview_bounds(*target.leaf, target.side), preview, theme.fieldRadius);
        }

        for (const auto side : details::kDockSides)
        {
            const Rect marker{get_marker_bounds(theme.dock, leaf, side)};
            const bool active{target.leaf == &leaf && target.side == side};
            painter.FillRect(marker, active ? theme.accent : theme.popupBorder, theme.fieldRadius);

            Rect half{marker.Inset(Edges::all(marker.width / 4.f))};
            painter.FillRect(half, theme.field, 2.f);
            if (side == DockSide::Left || side == DockSide::Right)
            {
                half.width /= 2.f;
                half.x += side == DockSide::Right ? half.width : 0.f;
            }
            else if (side == DockSide::Top || side == DockSide::Bottom)
            {
                half.height /= 2.f;
                half.y += side == DockSide::Bottom ? half.height : 0.f;
            }
            painter.FillRect(half, theme.thumb, 2.f);
        }
    }

    void DockArea::PaintDragLabel(Painter& painter, const Node* leaf) const
    {
        const auto& theme{painter.GetTheme()};
        const Vec2  text{GetLayoutContext().MeasureText(mDragged->title, theme.fontSize)};
        const Vec2  size{text + theme.fieldPadding.Size()};
        const Vec2  position{mDragPosition + Vec2{14.f, 14.f}};
        const Rect  bounds{position.x, position.y, size.x, size.y};
        const Vec2  display{GetContext()->GetDrawData().displaySize};
        const auto  paint{[&](float radius)
        {
            painter.FillRect(bounds, theme.buttonHovered, radius);
            painter.DrawString(position + Vec2{theme.fieldPadding.left, theme.fieldPadding.top}, mDragged->title,
                               theme.fontSize, theme.text);
        }};

        // The leaf is only given when it belongs to a window that covers the main one.
        if (mDragViewport == ViewportId::Main || (!leaf && Rect{0.f, 0.f, display.x, display.y}.Contains(bounds)))
        {
            paint(theme.fieldRadius);
            return;
        }
        painter.PushViewport(mDragViewport, ViewportKind::Overlay, bounds, theme.buttonHovered);
        paint(0.f);
        painter.PopViewport();
    }

    void DockArea::HandleDescendantPress(const Widget& target)
    {
        const auto* child{&target};
        while (child->GetParent() != this)
            child = child->GetParent();

        if (const auto* window{FindWindow(*child)})
            RaiseWindow(static_cast<size_t>(window - mWindows.data()));
    }

    void DockArea::HandleViewportMoved(ViewportId id, Vec2 position)
    {
        const auto window{std::ranges::find(mWindows, id, &Window::viewport)};
        if (window == mWindows.end())
            return;

        window->rect.x = position.x - GetBounds().x;
        window->rect.y = position.y - GetBounds().y;
        InvalidateLayout();
    }

    void DockArea::HandleViewportClosed(ViewportId id)
    {
        const auto window{std::ranges::find(mWindows, id, &Window::viewport)};
        if (window == mWindows.end())
            return;

        std::vector<std::string> titles;
        visit_leaves(window->root.get(), [&titles](const Node& leaf)
        {
            for (const auto* panel : leaf.panels)
                if (panel->closable)
                    titles.push_back(panel->title);
            return false;
        });
        // Looked up again each time, because the close handler may change the panels.
        for (const auto& title : titles)
            if (auto* panel{FindPanel(title)})
                ClosePanel(*panel);
    }

    const DockArea::Window* DockArea::FindWindow(const Widget& child) const
    {
        const auto shows{[&child](auto& self, const Node& node) -> bool
        {
            if (!node.IsLeaf())
                return node.handle == &child || self(self, *node.first) || self(self, *node.second);
            return std::ranges::any_of(node.panels, [&child](const Panel* panel)
            {
                return panel->tab == &child || panel->content == &child;
            });
        }};
        const auto found{
            std::ranges::find_if(mWindows, [&](const Window& window)
            {
                return window.frame == &child || shows(shows, *window.root);
            })
        };
        return found != mWindows.end() ? &*found : nullptr;
    }

    bool DockArea::contains_node(const Window& window, const Node* node)
    {
        return node && visit_leaves(window.root.get(), [node](const Node& leaf) { return &leaf == node; });
    }

    DockArea::Panel* DockArea::FindPanel(std::string_view title) const
    {
        const auto found{std::ranges::find_if(mPanels, [title](const auto& panel) { return panel->title == title; })};
        return found != mPanels.end() ? found->get() : nullptr;
    }

    DockArea::Node* DockArea::FindLeaf(const Panel& panel) const
    {
        Node*      result{};
        const auto visit{[&](Node& leaf)
        {
            if (!std::ranges::contains(leaf.panels, &panel))
                return false;
            result = &leaf;
            return true;
        }};
        if (!visit_leaves(mRoot.get(), visit))
            for (const auto& window : mWindows)
                if (visit_leaves(window.root.get(), visit))
                    break;
        return result;
    }

    DockArea::Node* DockArea::FindLeafAt(Vec2 position) const
    {
        Node*      result{};
        const auto visit{[&](Node& leaf)
        {
            if (!leaf.bounds.Contains(position))
                return false;
            result = &leaf;
            return true;
        }};

        // A window that only holds the dragged panel moves along with it, so it is no target.
        const auto* own{mDragged ? FindLeaf(*mDragged) : nullptr};
        for (auto window{mWindows.rbegin()}; window != mWindows.rend(); ++window)
            if ((window->root.get() != own || own->panels.size() > 1) && visit_leaves(window->root.get(), visit))
                return result;
        if (!mWindowsOnly)
            visit_leaves(mRoot.get(), visit);
        return result;
    }

    DockArea::DropTarget DockArea::FindDropTarget(Vec2 position) const
    {
        auto* leaf{FindLeafAt(position)};
        if (!leaf)
            return {};

        const auto* own{FindLeaf(*mDragged)};
        const bool  alone{leaf == own && own->panels.size() == 1};
        const auto  style{GetTheme().dock};
        for (const auto side : details::kDockSides)
            if (get_marker_bounds(style, *leaf, side).Contains(position))
                return alone ? DropTarget{} : DropTarget{leaf, side};

        const Rect header{leaf->bounds.x, leaf->bounds.y, leaf->bounds.width, leaf->headerHeight};
        return header.Contains(position) ? DropTarget{leaf, DockSide::Center} : DropTarget{};
    }

    void DockArea::Insert(Panel& panel, const DockOptions& options)
    {
        if (options.floating)
        {
            OpenWindow(panel, *options.floating);
            return;
        }

        const auto* neighbor{FindPanel(options.relativeTo)};
        auto*       leaf{neighbor && neighbor != &panel ? FindLeaf(*neighbor) : nullptr};
        if (!leaf && mWindowsOnly)
        {
            OpenWindow(panel, {details::kDefaultWindowOffset, details::kDefaultWindowOffset, details::kFloatingSize.x, details::kFloatingSize.y});
            return;
        }
        if (!leaf)
        {
            InsertInto(mRoot, mRoot.get(), panel, options.side, options.ratio);
            return;
        }

        for (auto& window : mWindows)
            if (visit_leaves(window.root.get(), [leaf](const Node& candidate) { return &candidate == leaf; }))
            {
                InsertInto(window.root, leaf, panel, options.side, options.ratio);
                return;
            }
        InsertInto(mRoot, leaf, panel, options.side, options.ratio);
    }

    void DockArea::InsertInto(std::unique_ptr<Node>& root, Node* target, Panel& panel, DockSide side, float ratio)
    {
        // Splits cannot hold tabs, and an empty leaf has nothing to be split from.
        while (side == DockSide::Center && !target->IsLeaf())
            target = target->first.get();
        if (side == DockSide::Center || (target->IsLeaf() && target->panels.empty()))
        {
            target->panels.push_back(&panel);
            target->selected = target->panels.size() - 1;
            SortChildren();
            return;
        }

        const auto findOwner{[target](auto& self, std::unique_ptr<Node>& node) -> std::unique_ptr<Node>*
        {
            if (node.get() == target)
                return &node;
            if (node->IsLeaf())
                return nullptr;
            auto* owner{self(self, node->first)};
            return owner ? owner : self(self, node->second);
        }};
        auto& owner{*findOwner(findOwner, root)};

        auto leaf{std::make_unique<Node>()};
        leaf->panels.push_back(&panel);

        auto       split{std::make_unique<Node>()};
        const bool before{side == DockSide::Left || side == DockSide::Top};
        split->sideBySide = side == DockSide::Left || side == DockSide::Right;
        split->ratio = std::clamp(before ? ratio : 1.f - ratio, details::kMinRatio, 1.f - details::kMinRatio);
        split->first = before ? std::move(leaf) : std::move(owner);
        split->second = before ? std::move(owner) : std::move(leaf);

        AddHandle(*split);
        owner = std::move(split);
        SortChildren();
    }

    void DockArea::Detach(Panel& panel)
    {
        auto*      leaf{FindLeaf(panel)};
        const auto index{static_cast<size_t>(std::ranges::find(leaf->panels, &panel) - leaf->panels.begin())};
        leaf->panels.erase(leaf->panels.begin() + static_cast<std::ptrdiff_t>(index));
        if (leaf->selected > index || leaf->selected == leaf->panels.size())
            leaf->selected = leaf->selected > 0 ? leaf->selected - 1 : 0;

        Collapse(mRoot);
        for (auto& window : mWindows)
            Collapse(window.root);
        std::erase_if(mWindows, [this](Window& window)
        {
            if (!window.root->IsLeaf() || !window.root->panels.empty())
                return false;
            CloseWindow(window);
            return true;
        });
        InvalidateLayout();
    }

    void DockArea::Collapse(std::unique_ptr<Node>& node)
    {
        if (node->IsLeaf())
            return;

        Collapse(node->first);
        Collapse(node->second);
        const auto isEmpty{[](const Node& child) { return child.IsLeaf() && child.panels.empty(); }};
        if (!isEmpty(*node->first) && !isEmpty(*node->second))
            return;

        RemoveChild(node->handle);
        // Moved out first, because assigning to node destroys the split that owns both.
        auto remaining{std::move(isEmpty(*node->first) ? node->second : node->first)};
        node = std::move(remaining);
    }

    void DockArea::AddHandle(Node& node)
    {
        auto handle{std::make_unique<details::SplitHandle>(node.sideBySide, [this, &node](Vec2 position)
        {
            const auto& bounds{node.bounds};
            const float size{node.sideBySide ? bounds.width : bounds.height};
            const float offset{node.sideBySide ? position.x - bounds.x : position.y - bounds.y};
            if (size > 0.f)
                node.ratio = std::clamp(offset / size, details::kMinRatio, 1.f - details::kMinRatio);
            InvalidateLayout();
        })};
        node.handle = handle.get();
        Adopt(*handle);
        mChildren.push_back(std::move(handle));
    }

    void DockArea::RemoveHandles(const Node& node)
    {
        if (node.IsLeaf())
            return;

        RemoveHandles(*node.first);
        RemoveHandles(*node.second);
        RemoveChild(node.handle);
    }

    void DockArea::OpenWindow(Panel& panel, const Rect& rect)
    {
        auto root{std::make_unique<Node>()};
        root->panels.push_back(&panel);
        OpenWindow(std::move(root), rect);
    }

    void DockArea::OpenWindow(std::unique_ptr<Node> root, const Rect& rect)
    {
        auto frame{std::make_unique<details::DockWindowFrame>(*this)};
        mWindows.push_back({std::move(root), rect, frame.get()});
        Adopt(*frame);
        mChildren.push_back(std::move(frame));
        SortChildren();
    }

    std::string DockArea::SaveLayout() const
    {
        const auto describe{[](auto& self, const Node& node) -> details::DockLayoutNode
        {
            details::DockLayoutNode result;
            if (node.IsLeaf())
            {
                result.selected = node.selected;
                for (const auto* panel : node.panels)
                    result.titles.push_back(panel->title);
                return result;
            }
            result.sideBySide = node.sideBySide;
            result.ratio = node.ratio;
            result.children.push_back(self(self, *node.first));
            result.children.push_back(self(self, *node.second));
            return result;
        }};

        details::DockLayout layout{describe(describe, *mRoot), {}};
        for (const auto& window : mWindows)
            layout.windows.push_back({describe(describe, *window.root), window.rect});
        return details::write_dock_layout(layout);
    }

    Result<void> DockArea::LoadLayout(std::string_view text)
    {
        const auto layout{details::read_dock_layout(text)};
        if (!layout)
            return std::unexpected(layout.error());

        EndDrag();
        RemoveHandles(*mRoot);
        for (auto& window : mWindows)
            CloseWindow(window);
        mWindows.clear();

        mRoot = BuildNode(layout->root);
        Collapse(mRoot);
        for (const auto& window : layout->windows)
        {
            auto root{BuildNode(window.root)};
            Collapse(root);
            if (!root->IsLeaf() || !root->panels.empty())
                OpenWindow(std::move(root), window.rect);
        }

        for (const auto& panel : mPanels)
            if (!FindLeaf(*panel))
                Insert(*panel, {});
        SortChildren();
        return {};
    }

    std::unique_ptr<DockArea::Node> DockArea::BuildNode(const details::DockLayoutNode& layout)
    {
        auto node{std::make_unique<Node>()};
        if (!layout.children.empty())
        {
            node->sideBySide = layout.sideBySide;
            node->ratio = std::clamp(layout.ratio, details::kMinRatio, 1.f - details::kMinRatio);
            node->first = BuildNode(layout.children[0]);
            node->second = BuildNode(layout.children[1]);
            AddHandle(*node);
            return node;
        }

        for (size_t i{}; i < layout.titles.size(); ++i)
        {
            auto* panel{FindPanel(layout.titles[i])};
            if (!panel || std::ranges::contains(node->panels, panel))
                continue;
            if (i == layout.selected)
                node->selected = node->panels.size();
            node->panels.push_back(panel);
        }
        return node;
    }

    void DockArea::CloseWindow(Window& window)
    {
        RemoveHandles(*window.root);
        RemoveChild(window.frame);
        if (window.IsDetached() && GetContext())
            GetContext()->CloseViewport(window.viewport);
    }

    void DockArea::EndDrag()
    {
        mDragged = nullptr;
        if (mDragViewport != ViewportId::Main && GetContext())
            GetContext()->CloseViewport(mDragViewport);
        mDragViewport = ViewportId::Main;
        InvalidateLayout();
    }

    void DockArea::ClosePanel(Panel& panel)
    {
        const auto closed{panel.title};
        Destroy(panel);
        // Copied because the handler may replace itself.
        if (const auto onClose{mOnClose})
            onClose(closed);
    }

    void DockArea::Destroy(Panel& panel)
    {
        if (mDragged == &panel)
            EndDrag();

        Detach(panel);
        RemoveChild(panel.tab);
        RemoveChild(panel.content);
        std::erase_if(mPanels, [&panel](const auto& candidate) { return candidate.get() == &panel; });
    }

    void DockArea::Drop(Panel& panel, Vec2 position)
    {
        const auto  target{FindDropTarget(position)};
        const auto* own{FindLeaf(panel)};
        const bool  alone{own->panels.size() == 1};
        EndDrag();

        if (!target.leaf)
        {
            const Vec2 local{position - GetBounds().Position() - Vec2{details::kFloatingSize.x / 4.f, GetTheme().dock.tabInset * 3.f}};
            for (auto& window : mWindows)
                if (alone && window.root.get() == own)
                {
                    window.rect.x = local.x;
                    window.rect.y = local.y;
                    InvalidateLayout();
                    return;
                }
            Detach(panel);
            OpenWindow(panel, {local.x, local.y, details::kFloatingSize.x, details::kFloatingSize.y});
            return;
        }
        if (target.leaf == own && target.side == DockSide::Center)
            return;

        // Leaves keep their address when others collapse, so the target survives detaching the panel.
        Detach(panel);
        for (auto& window : mWindows)
            if (visit_leaves(window.root.get(), [&](const Node& leaf) { return &leaf == target.leaf; }))
            {
                InsertInto(window.root, target.leaf, panel, target.side, details::kDropRatio);
                return;
            }
        InsertInto(mRoot, target.leaf, panel, target.side, details::kDropRatio);
    }

    void DockArea::RaiseWindow(size_t index)
    {
        if (index + 1 == mWindows.size())
            return;

        std::rotate(mWindows.begin() + static_cast<std::ptrdiff_t>(index),
                    mWindows.begin() + static_cast<std::ptrdiff_t>(index) + 1, mWindows.end());
        SortChildren();
    }

    void DockArea::SortChildren()
    {
        std::unordered_map<const Widget*, size_t> order;
        const auto                                add{[&order](const Widget* widget) { order.emplace(widget, order.size()); }};
        const auto                                addNode{[&add](auto& self, const Node& node) -> void
        {
            if (!node.IsLeaf())
            {
                self(self, *node.first);
                self(self, *node.second);
                add(node.handle);
                return;
            }
            for (const auto* panel : node.panels)
            {
                add(panel->tab);
                add(panel->content);
            }
        }};

        addNode(addNode, *mRoot);
        for (const auto& window : mWindows)
        {
            add(window.frame);
            addNode(addNode, *window.root);
        }
        std::ranges::sort(mChildren, {}, [&order](const auto& child) { return order[child.get()]; });
        InvalidateLayout();
    }

    void DockArea::RemoveChild(const Widget* child)
    {
        const auto found{std::ranges::find(mChildren, child, &std::unique_ptr<Widget>::get)};
        if (found == mChildren.end())
            return;

        auto removed{std::move(*found)};
        mChildren.erase(found);
        Retire(std::move(removed));
    }

    Rect DockArea::get_marker_bounds(const DockStyle& style, const Node& leaf, DockSide side)
    {
        const float size{style.markerSize};
        const float step{size + style.markerGap};
        const auto& bounds{leaf.bounds};
        Vec2        position{bounds.Position() + (bounds.Size() - Vec2{size, size}) * 0.5f};
        switch (side)
        {
            case DockSide::Center: break;
            case DockSide::Left: position.x -= step; break;
            case DockSide::Right: position.x += step; break;
            case DockSide::Top: position.y -= step; break;
            case DockSide::Bottom: position.y += step; break;
        }
        return {position.x, position.y, size, size};
    }

    Rect DockArea::get_preview_bounds(const Node& leaf, DockSide side)
    {
        auto       bounds{leaf.bounds};
        const Vec2 taken{bounds.Size() * details::kDropRatio};
        switch (side)
        {
            case DockSide::Center: break;
            case DockSide::Left: bounds.width = taken.x; break;
            case DockSide::Right:
                bounds.x += bounds.width - taken.x;
                bounds.width = taken.x;
                break;
            case DockSide::Top: bounds.height = taken.y; break;
            case DockSide::Bottom:
                bounds.y += bounds.height - taken.y;
                bounds.height = taken.y;
                break;
        }
        return bounds;
    }
}
