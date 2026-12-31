#include "kxui/widgets/TreeView.h"

#include <algorithm>
#include <utility>

#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        // Where a row of this depth starts. The arrow comes first, then the icon and the text one step further.
        float get_indent(const TreeStyle& style, size_t depth)
        {
            return style.iconGap + style.indent * static_cast<float>(depth);
        }

        void paint_tree_row(Painter& painter, const LayoutContext& layout, const TreeRowState& state)
        {
            const auto& theme{painter.GetTheme()};
            if (state.selected)
                painter.FillRect(state.bounds, theme.selection, theme.fieldRadius);
            else if (state.hovered)
            {
                auto hover{theme.buttonHovered};
                hover.a = 90;
                painter.FillRect(state.bounds, hover, theme.fieldRadius);
            }

            if (state.arrow)
                paint_icon(painter, state.expanded ? IconId::ChevronDown : IconId::ChevronRight, *state.arrow, theme.placeholder);
            if (state.icon)
                paint_icon(painter, *state.icon, state.iconBounds, theme.placeholder);

            const float width{state.bounds.x + state.bounds.width - state.textPosition.x};
            painter.DrawString(state.textPosition, layout.ElideText(state.text, theme.fontSize, width), theme.fontSize, theme.text);
        }

        TreeNode* find_node(std::vector<TreeNode>& nodes, uint64_t id)
        {
            for (auto& node : nodes)
            {
                if (node.id == id)
                    return &node;
                if (auto* found{find_node(node.children, id)})
                    return found;
            }
            return nullptr;
        }

        // Returns false when the node is not among nodes or inside of them.
        bool expand_ancestors(std::vector<TreeNode>& nodes, uint64_t id)
        {
            for (auto& node : nodes)
            {
                if (node.id == id)
                    return true;
                if (expand_ancestors(node.children, id))
                {
                    node.expanded = true;
                    return true;
                }
            }
            return false;
        }
    }

    TreeView::TreeView(std::vector<TreeNode> nodes) : mNodes(std::move(nodes)), mRowHeight(0.f)
    {
        RefreshRows();
        SetOnContextMenu([this](Vec2 position)
        {
            const auto row{GetRowAt(FromWindow(position).y)};
            if (!row || !mOnNodeMenu)
                return;

            const auto id{mRows[*row].node->id};
            Select(*row);
            // Copied because the handler may replace itself.
            const auto onNodeMenu{mOnNodeMenu};
            onNodeMenu(id, position);
        });
    }

    CursorShape TreeView::GetCursorShape() const
    {
        return CursorShape::Arrow;
    }

    void TreeView::SetNodes(std::vector<TreeNode> nodes)
    {
        mNodes = std::move(nodes);
        if (mSelected && !Find(*mSelected))
            mSelected.reset();
        RefreshRows();
    }

    const std::vector<TreeNode>& TreeView::GetNodes() const
    {
        return mNodes;
    }

    std::optional<uint64_t> TreeView::GetSelected() const
    {
        return mSelected;
    }

    void TreeView::SetSelected(std::optional<uint64_t> id)
    {
        mSelected = id;
        InvalidatePaint();
    }

    bool TreeView::IsExpanded(uint64_t id) const
    {
        const auto* node{Find(id)};
        return node && node->expanded;
    }

    void TreeView::SetExpanded(uint64_t id, bool expanded)
    {
        if (auto* node{Find(id)})
        {
            node->expanded = expanded;
            RefreshRows();
        }
    }

    void TreeView::ScrollToNode(uint64_t id)
    {
        if (!GetContext() || !details::expand_ancestors(mNodes, id))
            return;

        RefreshRows();
        // The row only has a position once the expanded nodes are laid out.
        mScrollTarget = id;
        GetContext()->NotifyAfterLayout(*this);
    }

    void TreeView::HandleLayoutFinished()
    {
        if (const auto row{FindRow(std::exchange(mScrollTarget, {}))})
            RevealRow(*row);
    }

    void TreeView::SetOnSelect(OnSelect onSelect)
    {
        mOnSelect = std::move(onSelect);
    }

    void TreeView::SetOnOpen(OnSelect onOpen)
    {
        mOnOpen = std::move(onOpen);
    }

    void TreeView::SetOnNodeMenu(OnNodeMenu onNodeMenu)
    {
        mOnNodeMenu = std::move(onNodeMenu);
    }

    void TreeView::SetRowPaintFunction(RowPaintFunction paint)
    {
        mPaintRow = std::move(paint);
        InvalidatePaint();
    }

    Vec2 TreeView::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const float fontSize{layout.GetTheme().fontSize};
        const auto& style{layout.GetTheme().tree};
        mRowHeight = layout.MeasureText("", fontSize).y + 2.f * style.rowPadding;

        float width{};
        for (const auto& [node, depth] : mRows)
            width = std::max(width, details::get_indent(style, depth + 2) + (node->icon ? style.iconSize + style.iconGap : 0.f) +
                                    layout.MeasureText(node->text, fontSize).x);
        return {std::min(width, maxWidth), mRowHeight * static_cast<float>(mRows.size())};
    }

    void TreeView::PaintContent(Painter& painter) const
    {
        const auto layout{GetLayoutContext()};
        for (size_t i{}; i < mRows.size(); ++i)
        {
            auto state{GetRowState(painter.GetTheme(), i)};
            if (!mPaintRow)
            {
                details::paint_tree_row(painter, layout, state);
                continue;
            }
            state.paintDefault = [&painter, &layout, &state] { details::paint_tree_row(painter, layout, state); };
            mPaintRow(painter, state);
        }
    }

    TreeRowState TreeView::GetRowState(const Theme& theme, size_t row) const
    {
        const auto& style{theme.tree};
        const auto& bounds{GetBounds()};
        const auto& [node, depth]{mRows[row]};
        const Rect  area{bounds.x, bounds.y + static_cast<float>(row) * mRowHeight, bounds.width, mRowHeight};
        const auto  iconAt{[&](float x)
        {
            return Rect{x, area.y + (area.height - style.iconSize) / 2.f, style.iconSize, style.iconSize};
        }};

        TreeRowState state;
        state.bounds = area;
        state.enabled = IsEnabled();
        state.id = node->id;
        state.depth = depth;
        state.text = node->text;
        state.icon = node->icon;
        state.expanded = node->expanded;
        state.selected = mSelected == node->id;
        state.hovered = IsHovered() && mHoveredRow == row;
        if (!node->children.empty())
            state.arrow = iconAt(area.x + details::get_indent(style, depth));

        float x{area.x + details::get_indent(style, depth + 1)};
        if (node->icon)
        {
            state.iconBounds = iconAt(x);
            x += style.iconSize + style.iconGap;
        }
        state.textPosition = {x, area.y + style.rowPadding};
        return state;
    }

    void TreeView::HandlePress(Vec2 position, int clickCount)
    {
        const auto row{GetRowAt(position.y)};
        if (!row)
            return;

        auto&       node{*mRows[*row].node};
        const auto  style{GetTheme().tree};
        const float arrow{GetBounds().x + details::get_indent(style, mRows[*row].depth)};
        if (!node.children.empty() && position.x >= arrow && position.x < arrow + style.indent)
        {
            SetExpanded(node.id, !node.expanded);
            return;
        }

        const auto id{node.id};
        Select(*row);
        if (clickCount == 2)
            if (const auto onOpen{mOnOpen})
                onOpen(id);
    }

    void TreeView::HandleHover(Vec2 position)
    {
        const auto row{GetRowAt(position.y)};
        if (row == mHoveredRow)
            return;

        mHoveredRow = row;
        InvalidatePaint();
    }

    bool TreeView::HandleKey(const KeyPressed& event)
    {
        const auto row{FindRow(mSelected)};
        switch (event.key)
        {
            case Key::Up:
            case Key::Down:
                if (mRows.empty())
                    return true;
                if (!row)
                    Select(0);
                else if (event.key == Key::Up && *row > 0)
                    Select(*row - 1);
                else if (event.key == Key::Down && *row + 1 < mRows.size())
                    Select(*row + 1);
                return true;
            case Key::Left:
            case Key::Right:
                if (row)
                    SetExpanded(mRows[*row].node->id, event.key == Key::Right);
                return true;
            case Key::Enter:
                if (const auto onOpen{mOnOpen}; onOpen && mSelected)
                    onOpen(*mSelected);
                return true;
            default:
                return false;
        }
    }

    void TreeView::SetNodeDragSource(std::function<std::optional<DragPayload>(uint64_t)> dragSource)
    {
        mNodeDragSource = std::move(dragSource);
    }

    void TreeView::AddNodeDropTarget(NodeDropTarget target)
    {
        mNodeDropTargets.push_back(std::move(target));
    }

    std::optional<DragPayload> TreeView::StartDrag(Vec2 position)
    {
        const auto row{GetRowAt(position.y)};
        return mNodeDragSource && row ? mNodeDragSource(mRows[*row].node->id) : Control::StartDrag(position);
    }

    std::optional<Rect> TreeView::GetDropArea(const DragPayload& payload, Vec2 position) const
    {
        constexpr float kLine{2.f};

        const auto found{FindDrop(payload, position.y)};
        if (!found)
            return Control::GetDropArea(payload, position);

        const auto& bounds{GetBounds()};
        if (!found->drop.id)
            return bounds;

        const auto  row{static_cast<size_t>(std::ranges::find(mRows, *found->drop.id, [](const RowInfo& info) { return info.node->id; }) -
                                            mRows.begin())};
        const float top{bounds.y + static_cast<float>(row) * mRowHeight};
        if (found->drop.placement == NodePlacement::Inside)
            return Rect{bounds.x, top, bounds.width, mRowHeight};

        // The indentation shows which level the node goes to.
        const float indent{details::get_indent(GetTheme().tree, mRows[row].depth + 1)};
        const float y{found->drop.placement == NodePlacement::Before ? top : top + mRowHeight};
        return Rect{bounds.x + indent, y - kLine / 2.f, std::max(0.f, bounds.width - indent), kLine};
    }

    void TreeView::HandleDrop(const DragPayload& payload, Vec2 position)
    {
        const auto found{FindDrop(payload, position.y)};
        if (!found)
        {
            Control::HandleDrop(payload, position);
            return;
        }

        // Copied because the handler usually replaces the nodes and may destroy this widget.
        const auto onDrop{found->target->onDrop};
        onDrop(found->drop, payload);
    }

    std::vector<NodeDrop> TreeView::GetDropCandidates(float y) const
    {
        // Share of the row at its top and bottom that means between two nodes.
        constexpr float kEdge{0.25f};

        const auto row{GetRowAt(y)};
        if (!row)
            return {NodeDrop{}};

        const auto&    node{*mRows[*row].node};
        const float    progress{(y - GetBounds().y) / mRowHeight - static_cast<float>(*row)};
        const NodeDrop inside{node.id};
        NodeDrop       between{node.id, progress < 0.5f ? NodePlacement::Before : NodePlacement::After};
        // Below an expanded node come its children, not its next sibling.
        if (between.placement == NodePlacement::After && node.expanded && !node.children.empty())
            between = {node.children.front().id, NodePlacement::Before};

        if (progress < kEdge || progress > 1.f - kEdge)
            return {between, inside};
        return {inside, between};
    }

    std::optional<TreeView::FoundDrop> TreeView::FindDrop(const DragPayload& payload, float y) const
    {
        for (const auto& drop : GetDropCandidates(y))
            for (const auto& target : mNodeDropTargets)
            {
                const bool allowed{target.ordered || drop.placement == NodePlacement::Inside};
                if (allowed && target.type == payload.type && target.onDrop && (!target.accepts || target.accepts(drop, payload)))
                    return FoundDrop{&target, drop};
            }
        return std::nullopt;
    }

    void TreeView::CollectRows(std::vector<TreeNode>& nodes, size_t depth)
    {
        for (auto& node : nodes)
        {
            mRows.push_back({&node, depth});
            if (node.expanded)
                CollectRows(node.children, depth + 1);
        }
    }

    void TreeView::RefreshRows()
    {
        mRows.clear();
        CollectRows(mNodes, 0);
        InvalidateLayout();
    }

    TreeNode* TreeView::Find(uint64_t id) const
    {
        // The nodes belong to this object, so only the search itself is const.
        return details::find_node(const_cast<std::vector<TreeNode>&>(mNodes), id);
    }

    std::optional<size_t> TreeView::GetRowAt(float y) const
    {
        const float offset{y - GetBounds().y};
        if (offset < 0.f || mRowHeight <= 0.f)
            return std::nullopt;

        const auto row{static_cast<size_t>(offset / mRowHeight)};
        return row < mRows.size() ? std::optional{row} : std::nullopt;
    }

    std::optional<size_t> TreeView::FindRow(std::optional<uint64_t> id) const
    {
        for (size_t i{}; i < mRows.size(); ++i)
            if (id == mRows[i].node->id)
                return i;
        return std::nullopt;
    }

    void TreeView::RevealRow(size_t row)
    {
        RevealInAncestors({GetBounds().x, GetBounds().y + static_cast<float>(row) * mRowHeight, 0.f, mRowHeight});
    }

    void TreeView::Select(size_t row)
    {
        const auto id{mRows[row].node->id};
        RevealRow(row);
        if (mSelected == id)
            return;

        SetSelected(id);
        // Copied because the handler may replace itself.
        if (const auto onSelect{mOnSelect})
            onSelect(id);
    }
}
