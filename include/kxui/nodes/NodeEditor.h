#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "kxui/nodes/NodeGraph.h"
#include "kxui/nodes/NodeStyle.h"
#include "kxui/widgets/Control.h"

namespace kxui
{
    namespace details
    {
        class NodeFrame;
        struct PinState;
    }

    // An endless canvas with nodes that the user moves, links, selects and deletes.
    //
    // Dragging from a pin makes a link, and dragging a linked input takes its link away. Dragging on the empty canvas selects
    // nodes, where Shift or Ctrl adds to the selection. The wheel zooms and the middle button moves the canvas. With the
    // focus, Delete removes the selection, Ctrl+A selects all nodes, Home shows all of them and the arrow keys move the canvas.
    //
    // A double click on a link adds a point that leads the link around other nodes. Points are dragged like nodes, and a
    // double click removes them. They also move together with the nodes at both ends of their link.
    //
    // The functions that change the graph do not call the handlers, which only report what the user did.
    class NodeEditor : public Control
    {
    public:
        static constexpr float kMinZoom{0.25f};
        static constexpr float kMaxZoom{2.f};

        using OnLink = std::function<void(const GraphLink&)>;
        using OnNode = std::function<void(uint64_t)>;
        // Positions are the ones of the pointer in the window, as for menus. See ToCanvas.
        using OnNodeMenu = std::function<void(uint64_t, Vec2)>;
        using OnCanvasMenu = std::function<void(Vec2)>;

        NodeEditor();

        std::span<const std::unique_ptr<Widget>> GetChildren() const override;
        ContentTransform                         GetContentTransform() const override;
        CursorShape                              GetCursorShape() const override;
        Widget*                                  HitTest(Vec2 position) override;

        // The content is shown below the pins and can hold any widgets. Does nothing and returns false when an id is
        // already in use.
        bool AddNode(GraphNode node, std::unique_ptr<Widget> content = {});
        // Also removes the links of the node.
        void RemoveNode(uint64_t id);
        // Null when there is no such node. Valid until the node is removed.
        const GraphNode* FindNode(uint64_t id) const;
        // All nodes with their current positions, from back to front.
        std::vector<GraphNode> GetNodes() const;
        void SetNodePosition(uint64_t id, Vec2 position);

        // Returns the id of the link, or nothing when the pins do not fit together. Picks a free id when it is zero.
        std::optional<uint64_t>    AddLink(GraphLink link);
        void                       RemoveLink(uint64_t id);
        std::span<const GraphLink> GetLinks() const;
        void                       SetLinkPoints(uint64_t id, std::vector<Vec2> points);
        // The pins can be given in either order.
        bool CanLink(uint64_t first, uint64_t second) const;
        // Refuses links in addition to the rules in GraphPin, for example to prevent cycles.
        void SetLinkRule(std::function<bool(const GraphPin& output, const GraphPin& input)> rule);

        // Removes everything.
        void Clear();

        const GraphSelection& GetSelection() const;
        void                  SetSelection(GraphSelection selection);
        // Like the Delete key, so this calls the handlers.
        void DeleteSelection();

        float GetZoom() const;
        // Keeps the center of the view in place.
        void  SetZoom(float zoom);
        // Moves this point of the canvas to the center of the view.
        void  CenterOn(Vec2 position);
        // Shows all nodes, at their normal size or smaller. Happens after the next layout.
        void  FrameNodes();
        // From a position in the window to the coordinates of GraphNode::position.
        Vec2  ToCanvas(Vec2 windowPosition) const;

        // Height the editor asks its parent for. Use Grow to fill the available space instead.
        void SetHeight(float height);

        void SetOnLink(OnLink onLink);
        void SetOnUnlink(OnLink onUnlink);
        // Called when the user added, moved or removed points of a link.
        void SetOnLinkChanged(OnLink onLinkChanged);
        // Called after the links of the node were reported as removed.
        void SetOnNodeRemoved(OnNode onNodeRemoved);
        // Called once for every moved node when the button is released.
        void SetOnNodeMoved(OnNode onNodeMoved);
        void SetOnSelectionChange(std::function<void()> onSelectionChange);
        void SetOnNodeMenu(OnNodeMenu onNodeMenu);
        void SetOnCanvasMenu(OnCanvasMenu onCanvasMenu);
        // A new link was dropped on the empty canvas, for example to offer nodes that fit to the pin.
        void SetOnLinkDropped(OnNodeMenu onLinkDropped);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;
        void HandleInteractionChanged() override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        void HandleRelease(Vec2 position) override;
        bool HandlesDragging() const override;
        bool HandlesPanning() const override;
        void HandlePan(Vec2 delta) override;
        void HandleDescendantPress(const Widget& target) override;
        void HandleHover(Vec2 position) override;
        bool HandleKey(const KeyPressed& event) override;
        bool HandleScroll(Vec2 lines) override;
        void Reveal(const Rect& area, const Transition& transition) override;

    private:
        enum class Gesture : uint8_t
        {
            None,
            MoveNodes,
            DragLink,
            MovePoint,
            SelectArea
        };

        struct LinkPoint
        {
            uint64_t link{};
            size_t   index{};

            bool operator==(const LinkPoint&) const = default;
        };

        details::NodeFrame* FindFrame(uint64_t id) const;
        // The topmost node at a position on the canvas.
        details::NodeFrame* FindFrameAt(Vec2 position) const;
        std::optional<uint64_t> FindPinAt(Vec2 position) const;
        std::optional<uint64_t> FindLinkAt(Vec2 position) const;
        std::optional<LinkPoint> FindPointAt(Vec2 position) const;
        const GraphLink*  FindLink(uint64_t id) const;
        const GraphPin*   FindPin(uint64_t id) const;
        bool              IsOutput(uint64_t pin) const;
        Vec2              GetPinPosition(uint64_t pin) const;
        details::PinState GetPinState(uint64_t pin) const;
        size_t            CountLinks(uint64_t pin) const;
        // True when another link would replace one.
        bool              IsFull(uint64_t pin) const;

        // Adds a link that is known to fit and returns the ones it replaces.
        std::vector<GraphLink> Insert(GraphLink& link);
        void BringToFront(const Widget& frame);
        // Changes the selection because of the user.
        void Select(GraphSelection selection);
        void SelectAll();

        void StartMoving(Vec2 position);
        // Remembers where everything is that moves with the selection.
        void CollectMoved();
        void StartLink(uint64_t pin);
        void StartMovingPoint(const LinkPoint& point);
        // Adds a point where the link passes the position, and lets the user drag it.
        void AddPoint(uint64_t link, Vec2 position);
        void RemovePoint(const LinkPoint& point);
        void MovePoint(Vec2 position);
        void UpdateArea();
        void FinishLink(Vec2 windowPosition);
        // Calls the handler for all links whose points are not the ones in mStartPoints any more.
        void ReportPoints();
        void RestorePoints();
        void CancelGesture();
        void OpenMenu(Vec2 windowPosition);

        void ZoomAt(Vec2 position, float zoom);
        void ShowAllNodes();
        Rect GetVisibleArea() const;
        void PaintGrid(Painter& painter) const;
        void PaintLinks(Painter& painter) const;

        // The nodes from back to front, all of them a details::NodeFrame.
        std::vector<std::unique_ptr<Widget>>     mFrames;
        std::map<uint64_t, details::NodeFrame*>  mPins;
        // From oldest to newest.
        std::vector<GraphLink>                   mLinks;
        GraphSelection                           mSelection;

        // Position of the canvas origin relative to the bounds.
        Vec2  mPan;
        float mZoom;
        float mHeight;
        bool  mFramePending;

        Gesture                                mGesture;
        // On the canvas.
        Vec2                                   mGestureStart;
        Vec2                                   mPointer;
        bool                                   mGestureMoved;
        // Selects the pressed node alone if the pointer does not move.
        std::optional<uint64_t>                mPressedNode;
        std::vector<std::pair<uint64_t, Vec2>> mStartPositions;
        std::vector<std::pair<uint64_t, std::vector<Vec2>>> mStartPoints;
        GraphSelection                         mStartSelection;
        uint64_t                               mLinkPin;
        // The existing link that is being dragged away from its input.
        std::optional<uint64_t>                mTakenLink;
        LinkPoint                              mMovedPoint;
        Vec2                                   mMovedPointStart;

        std::optional<uint64_t>  mHoveredPin;
        std::optional<uint64_t>  mHoveredLink;
        std::optional<LinkPoint> mHoveredPoint;

        std::function<bool(const GraphPin&, const GraphPin&)> mLinkRule;
        OnLink                mOnLink;
        OnLink                mOnUnlink;
        OnLink                mOnLinkChanged;
        OnNode                mOnNodeRemoved;
        OnNode                mOnNodeMoved;
        std::function<void()> mOnSelectionChange;
        OnNodeMenu            mOnNodeMenu;
        OnCanvasMenu          mOnCanvasMenu;
        OnNodeMenu            mOnLinkDropped;
    };
}
