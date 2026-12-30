#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "kxui/widgets/Control.h"
#include "kxui/widgets/Icon.h"

namespace kxui
{
    struct TreeNode
    {
        // Chosen by the host and unique within the tree.
        uint64_t              id{};
        std::string           text;
        std::vector<TreeNode> children;
        std::optional<IconId> icon;
        bool                  expanded{};
    };

    enum class NodePlacement : uint8_t
    {
        Inside,
        // As the sibling right before or after the node.
        Before,
        After
    };

    struct NodeDrop
    {
        // Empty below the last node, which means the end of the top level.
        std::optional<uint64_t> id;
        NodePlacement           placement{NodePlacement::Inside};

        bool operator==(const NodeDrop&) const = default;
    };

    struct NodeDropTarget
    {
        std::string                                              type;
        std::function<void(const NodeDrop&, const DragPayload&)> onDrop;
        // Optional, for refusing single places or payloads.
        std::function<bool(const NodeDrop&, const DragPayload&)> accepts;
        // Allows dropping between nodes, for trees where the order matters.
        bool                                                     ordered{};
    };

    // Up and Down select, Left and Right collapse and expand. Put it in a ScrollView when it can get long.
    class TreeView : public Control
    {
    public:
        using OnSelect = std::function<void(uint64_t)>;
        using OnNodeMenu = std::function<void(uint64_t, Vec2)>;
        using RowPaintFunction = std::function<void(Painter&, const TreeRowState&)>;

        explicit TreeView(std::vector<TreeNode> nodes);

        CursorShape GetCursorShape() const override;

        // Keeps the selection if the node still exists. Expansion comes from the new nodes.
        void                    SetNodes(std::vector<TreeNode> nodes);
        // The nodes as they are shown, so with the changes of the user to what is expanded.
        const std::vector<TreeNode>& GetNodes() const;
        std::optional<uint64_t> GetSelected() const;
        // Does not call OnSelect.
        void                    SetSelected(std::optional<uint64_t> id);
        bool                    IsExpanded(uint64_t id) const;
        void                    SetExpanded(uint64_t id, bool expanded);
        // Expands everything around the node and scrolls the views that contain the tree to it. Only works while the tree
        // is part of a context.
        void                    ScrollToNode(uint64_t id);
        // Called when the user selects a node.
        void                    SetOnSelect(OnSelect onSelect);
        // Called on a double click or Enter.
        void                    SetOnOpen(OnSelect onOpen);
        // Makes nodes draggable. The function receives the id of the node and can refuse the drag.
        void                    SetNodeDragSource(std::function<std::optional<DragPayload>(uint64_t)> dragSource);
        void                    AddNodeDropTarget(NodeDropTarget target);
        // Called on a right click, after selecting the node.
        void                    SetOnNodeMenu(OnNodeMenu onNodeMenu);
        // Draws every node instead of its usual look. An empty function brings that back.
        void                    SetRowPaintFunction(RowPaintFunction paint);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void HandleLayoutFinished() override;
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleHover(Vec2 position) override;
        bool HandleKey(const KeyPressed& event) override;

        std::optional<DragPayload> StartDrag(Vec2 position) override;
        std::optional<Rect>        GetDropArea(const DragPayload& payload, Vec2 position) const override;
        void                       HandleDrop(const DragPayload& payload, Vec2 position) override;

    private:
        struct RowInfo
        {
            TreeNode* node{};
            size_t    depth{};
        };

        TreeRowState          GetRowState(const Theme& theme, size_t row) const;
        void                  CollectRows(std::vector<TreeNode>& nodes, size_t depth);
        void                  RefreshRows();
        TreeNode*             Find(uint64_t id) const;
        // Where to drop at this height, best first.
        std::vector<NodeDrop> GetDropCandidates(float y) const;

        struct FoundDrop
        {
            const NodeDropTarget* target{};
            NodeDrop              drop;
        };

        std::optional<FoundDrop> FindDrop(const DragPayload& payload, float y) const;
        std::optional<size_t> GetRowAt(float y) const;
        std::optional<size_t> FindRow(std::optional<uint64_t> id) const;
        void                  RevealRow(size_t row);
        void                  Select(size_t row);

        std::vector<TreeNode>   mNodes;
        // The visible nodes from top to bottom.
        std::vector<RowInfo>    mRows;
        std::optional<uint64_t> mSelected;
        std::optional<size_t>   mHoveredRow;
        // Revealed after the next layout.
        std::optional<uint64_t> mScrollTarget;
        float                   mRowHeight;
        OnSelect                mOnSelect;
        OnSelect                mOnOpen;
        OnNodeMenu              mOnNodeMenu;
        RowPaintFunction        mPaintRow;

        std::function<std::optional<DragPayload>(uint64_t)> mNodeDragSource;
        std::vector<NodeDropTarget>                         mNodeDropTargets;
    };
}
