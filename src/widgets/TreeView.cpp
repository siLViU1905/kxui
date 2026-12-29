#include "kxui/widgets/TreeView.h"

#include <algorithm>

#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        constexpr float kRowPadding{5.f};
        constexpr float kIndentWidth{18.f};
        constexpr float kTreeIconSize{16.f};
        constexpr float kTreeIconGap{6.f};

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
    }

    TreeView::TreeView(std::vector<TreeNode> nodes) : mNodes(std::move(nodes)), mRowHeight(0.f)
    {
        RefreshRows();
        SetOnContextMenu([this](Vec2 position)
        {
            const auto row{GetRowAt(position.y)};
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

    Vec2 TreeView::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const float fontSize{layout.GetTheme().fontSize};
        mRowHeight = layout.MeasureText("", fontSize).y + 2.f * details::kRowPadding;

        float width{};
        for (const auto& [node, depth] : mRows)
            width = std::max(width, GetIndent(depth + 2) + (node->icon ? details::kTreeIconSize + details::kTreeIconGap : 0.f) +
                                    layout.MeasureText(node->text, fontSize).x);
        return {std::min(width, maxWidth), mRowHeight * static_cast<float>(mRows.size())};
    }

    void TreeView::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};

        for (size_t i{}; i < mRows.size(); ++i)
        {
            const auto& [node, depth]{mRows[i]};
            const Rect  row{bounds.x, bounds.y + static_cast<float>(i) * mRowHeight, bounds.width, mRowHeight};
            if (mSelected == node->id)
                painter.FillRect(row, theme.selection, theme.fieldRadius);
            else if (IsHovered() && mHoveredRow == i)
            {
                auto hover{theme.buttonHovered};
                hover.a = 90;
                painter.FillRect(row, hover, theme.fieldRadius);
            }

            float      x{row.x + GetIndent(depth)};
            const auto drawIcon{[&](IconId icon, Color color)
            {
                paint_icon(painter, icon, {x, row.y + (row.height - details::kTreeIconSize) / 2.f, details::kTreeIconSize,
                                           details::kTreeIconSize}, color);
            }};
            if (!node->children.empty())
                drawIcon(node->expanded ? IconId::ChevronDown : IconId::ChevronRight, theme.placeholder);
            x = row.x + GetIndent(depth + 1);
            if (node->icon)
            {
                drawIcon(*node->icon, theme.placeholder);
                x += details::kTreeIconSize + details::kTreeIconGap;
            }
            painter.DrawString({x, row.y + details::kRowPadding}, node->text, theme.fontSize, theme.text);
        }
    }

    void TreeView::HandlePress(Vec2 position, int clickCount)
    {
        const auto row{GetRowAt(position.y)};
        if (!row)
            return;

        auto&       node{*mRows[*row].node};
        const float arrow{GetBounds().x + GetIndent(mRows[*row].depth)};
        if (!node.children.empty() && position.x >= arrow && position.x < arrow + details::kIndentWidth)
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
        const auto row{GetSelectedRow()};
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
        const auto id{GetNodeAt(position.y)};
        return mNodeDragSource && id ? mNodeDragSource(*id) : Control::StartDrag(position);
    }

    std::optional<Rect> TreeView::GetDropArea(const DragPayload& payload, Vec2 position) const
    {
        const auto  id{GetNodeAt(position.y)};
        const auto& bounds{GetBounds()};
        if (!FindNodeDropTarget(id, payload))
            return Control::GetDropArea(payload, position);
        if (!id)
            return bounds;
        return Rect{bounds.x, bounds.y + static_cast<float>(*GetRowAt(position.y)) * mRowHeight, bounds.width, mRowHeight};
    }

    void TreeView::HandleDrop(const DragPayload& payload, Vec2 position)
    {
        const auto  id{GetNodeAt(position.y)};
        const auto* target{FindNodeDropTarget(id, payload)};
        if (!target)
        {
            Control::HandleDrop(payload, position);
            return;
        }

        // Copied because the handler usually replaces the nodes and may destroy this widget.
        const auto onDrop{target->onDrop};
        onDrop(id, payload);
    }

    std::optional<uint64_t> TreeView::GetNodeAt(float y) const
    {
        const auto row{GetRowAt(y)};
        return row ? std::optional{mRows[*row].node->id} : std::nullopt;
    }

    const NodeDropTarget* TreeView::FindNodeDropTarget(std::optional<uint64_t> id, const DragPayload& payload) const
    {
        const auto found{
            std::ranges::find_if(mNodeDropTargets, [&](const NodeDropTarget& target)
            {
                return target.type == payload.type && target.onDrop && (!target.accepts || target.accepts(id, payload));
            })
        };
        return found != mNodeDropTargets.end() ? &*found : nullptr;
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

    std::optional<size_t> TreeView::GetSelectedRow() const
    {
        for (size_t i{}; i < mRows.size(); ++i)
            if (mSelected == mRows[i].node->id)
                return i;
        return std::nullopt;
    }

    float TreeView::GetIndent(size_t depth) const
    {
        return details::kTreeIconGap + details::kIndentWidth * static_cast<float>(depth);
    }

    void TreeView::Select(size_t row)
    {
        const auto id{mRows[row].node->id};
        RevealInAncestors({GetBounds().x, GetBounds().y + static_cast<float>(row) * mRowHeight, 0.f, mRowHeight});
        if (mSelected == id)
            return;

        SetSelected(id);
        // Copied because the handler may replace itself.
        if (const auto onSelect{mOnSelect})
            onSelect(id);
    }
}
