#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    namespace details
    {
        class DockWindowFrame;
        struct DockLayoutNode;
        class TabTitle;
    }

    enum class DockSide : uint8_t
    {
        // As another tab.
        Center,
        Left,
        Right,
        Top,
        Bottom
    };

    struct DockOptions
    {
        DockSide            side{DockSide::Center};
        // Title of the panel to dock next to. Empty docks at the edge of the whole area.
        std::string         relativeTo;
        // Share of the space taken from the neighbor.
        float               ratio{0.3f};
        // Opens the panel in its own window instead, relative to the area.
        std::optional<Rect> floating;
        bool                closable{true};
    };

    // Panels that the user can rearrange. Dragging a tab shows where it can be docked, and dropping it anywhere
    // else turns it into a floating window. Where the platform allows it, floating windows can leave the area and
    // become windows of the operating system. Panels are identified by their title, and each one scrolls when its
    // content does not fit.
    class DockArea : public Widget
    {
    public:
        using OnClose = std::function<void(const std::string&)>;

        DockArea();
        ~DockArea() override;

        bool                                     IsOpaque() const override;
        std::span<const std::unique_ptr<Widget>> GetChildren() const override;
        Widget*                                  HitTest(Vec2 position) override;
        Widget*                                  HitTestViewport(ViewportId id, Vec2 position) override;
        std::optional<ViewportId>                GetChildViewport(const Widget& child) const override;

        // Does nothing if a panel with this title exists.
        void AddPanel(std::string title, std::unique_ptr<Widget> content, const DockOptions& options = {});
        void RemovePanel(std::string_view title);
        void MovePanel(std::string_view title, const DockOptions& options);
        // Brings the panel to the front of its tabs.
        void SelectPanel(std::string_view title);
        bool HasPanel(std::string_view title) const;
        bool IsFloating(std::string_view title) const;
        // Describes the arrangement as text, which the host can store and pass to LoadLayout later.
        std::string  SaveLayout() const;
        // Rearranges the existing panels. Unknown titles are ignored, and panels that the layout does not mention
        // become tabs of the main area. Changes nothing when the text is invalid.
        Result<void> LoadLayout(std::string_view layout);

        // Only shows floating windows. The area itself is invisible, lets the mouse through and accepts no panels, so it
        // can cover an application that draws its own interface.
        void SetWindowsOnly(bool windowsOnly);

        // Called after the user closed a panel.
        void SetOnClose(OnClose onClose);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;
        void HandleDescendantPress(const Widget& target) override;
        void HandleViewportMoved(ViewportId id, Vec2 position) override;
        void HandleViewportClosed(ViewportId id) override;

    private:
        friend class details::DockWindowFrame;

        struct Panel
        {
            std::string        title;
            details::TabTitle* tab{};
            Widget*            content{};
            bool               closable{};
        };

        // Either a split with two children or a leaf with tabs.
        struct Node
        {
            std::unique_ptr<Node> first;
            std::unique_ptr<Node> second;
            Widget*               handle{};
            bool                  sideBySide{};
            float                 ratio{0.5f};
            std::vector<Panel*>   panels;
            size_t                selected{};
            Rect                  bounds;
            float                 headerHeight{};

            bool IsLeaf() const { return !first; }
        };

        struct Window
        {
            std::unique_ptr<Node>     root;
            // Relative to the area.
            Rect                      rect;
            details::DockWindowFrame* frame{};
            // Differs from the main viewport while the window is outside of the area.
            ViewportId                viewport{ViewportId::Main};

            bool IsDetached() const { return viewport != ViewportId::Main; }
        };

        struct DropTarget
        {
            Node*    leaf{};
            DockSide side{};
        };

        Panel* FindPanel(std::string_view title) const;
        // Calls visit for every leaf until it returns true.
        template<typename Visit>
        static bool visit_leaves(Node* node, const Visit& visit)
        {
            if (node->IsLeaf())
                return visit(*node);
            return visit_leaves(node->first.get(), visit) || visit_leaves(node->second.get(), visit);
        }
        Node*       FindLeaf(const Panel& panel) const;
        Node*       FindLeafAt(Vec2 position) const;
        // The floating window that shows a direct child, or null.
        const Window* FindWindow(const Widget& child) const;
        static bool contains_node(const Window& window, const Node* node);
        DropTarget  FindDropTarget(Vec2 position) const;

        // Creates the handle of a node whose children and direction are set.
        void AddHandle(Node& node);
        std::unique_ptr<Node> BuildNode(const details::DockLayoutNode& layout);
        void OpenWindow(std::unique_ptr<Node> root, const Rect& rect);
        void RemoveHandles(const Node& node);

        void Insert(Panel& panel, const DockOptions& options);
        void InsertInto(std::unique_ptr<Node>& root, Node* target, Panel& panel, DockSide side, float ratio);
        void Detach(Panel& panel);
        void Collapse(std::unique_ptr<Node>& node);
        void OpenWindow(Panel& panel, const Rect& rect);
        void Destroy(Panel& panel);
        void Drop(Panel& panel, Vec2 position);
        void RaiseWindow(size_t index);
        // Orders the children from back to front, so that windows cover what lies below them.
        void SortChildren();

        void ArrangeNode(Node& node, const Rect& bounds);
        void PaintNode(Painter& painter, const Node& node) const;
        void ArrangeWindow(Window& window, const Rect& bounds);
        void CloseWindow(Window& window);
        void EndDrag();
        void ClosePanel(Panel& panel);
        void PaintDropMarkers(Painter& painter, const Node& leaf) const;
        void PaintDragLabel(Painter& painter, const Node* leaf) const;
        void RemoveChild(const Widget* child);

        static Rect get_marker_bounds(const DockStyle& style, const Node& leaf, DockSide side);
        static Rect get_preview_bounds(const Node& leaf, DockSide side);

        std::vector<std::unique_ptr<Widget>> mChildren;
        std::vector<std::unique_ptr<Panel>>  mPanels;
        std::unique_ptr<Node>                mRoot;
        std::vector<Window>                  mWindows;
        Panel*                               mDragged;
        Vec2                                 mDragPosition;
        // Shows the dragged title outside of the main window.
        ViewportId                           mDragViewport;
        Vec2                                 mMainWindowPosition;
        bool                                 mWindowsOnly;
        OnClose                              mOnClose;
    };
}
