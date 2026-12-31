#include "kxui/nodes/NodeEditor.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <ranges>

#include "../Log.h"
#include "LinkPath.h"
#include "NodeFrame.h"
#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        constexpr float kEditorHeight{400.f};
        constexpr float kEditorWidth{600.f};
        constexpr float kZoomStep{1.1f};
        constexpr float kPanStep{40.f};
        constexpr float kPinReach{12.f};
        constexpr float kPointReach{9.f};
        constexpr float kLinkReach{6.f};
        constexpr float kGroupEdgeReach{5.f};
        constexpr float kGroupMargin{20.f};
        constexpr float kMinGroupSize{60.f};
        constexpr float kDragDistance{3.f};
        constexpr float kViewMargin{32.f};

        NodeFrame& to_node_frame(const std::unique_ptr<Widget>& widget)
        {
            return static_cast<NodeFrame&>(*widget);
        }

        Rect make_area(Vec2 a, Vec2 b)
        {
            return {std::min(a.x, b.x), std::min(a.y, b.y), std::abs(a.x - b.x), std::abs(a.y - b.y)};
        }

        bool overlaps(const Rect& a, const Rect& b)
        {
            return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
        }

        Rect merge(const Rect& a, const Rect& b)
        {
            const Vec2 start{std::min(a.x, b.x), std::min(a.y, b.y)};
            return {
                start.x, start.y, std::max(a.x + a.width, b.x + b.width) - start.x, std::max(a.y + a.height, b.y + b.height) - start.y
            };
        }

        // Large pins can be hit everywhere.
        float get_pin_reach(const NodeStyle& style)
        {
            return std::max(kPinReach, style.pinRadius + style.pinHoverGrowth);
        }

        // On the canvas, so that links stay easy to hit when they are small on the screen.
        float get_link_reach(const NodeStyle& style, float zoom)
        {
            return std::max(kLinkReach / zoom, style.linkWidth / 2.f);
        }

        void draw_path(Painter& painter, std::span<const Curve> path, float width, Color color)
        {
            for (const auto& curve : path)
                painter.DrawBezier(curve[0], curve[1], curve[2], curve[3], width, color);
        }

        Vec2 round_position(Vec2 position)
        {
            return {std::round(position.x), std::round(position.y)};
        }

        void toggle_id(std::set<uint64_t>& ids, uint64_t id)
        {
            if (!ids.erase(id))
                ids.insert(id);
        }

        // Copies the handler first, because it may replace itself.
        template<typename Handler, typename... Args>
        void call_handler(const Handler& handler, const Args&... args)
        {
            if (const auto copy{handler})
                copy(args...);
        }
    }

    NodeEditor::NodeEditor() : mZoom(1.f),
                               mHeight(details::kEditorHeight),
                               mLineHeight(0.f),
                               mFramePending(false),
                               mMinimapVisible(false),
                               mGesture(Gesture::None),
                               mGestureMoved(false),
                               mLinkPin(0)
    {
        SetOnContextMenu([this](Vec2 position) { OpenMenu(position); });
    }

    std::span<const std::unique_ptr<Widget>> NodeEditor::GetChildren() const
    {
        return mFrames;
    }

    ContentTransform NodeEditor::GetContentTransform() const
    {
        return {GetBounds().Position() + mPan, mZoom};
    }

    CursorShape NodeEditor::GetCursorShape() const
    {
        if (mHoveredPin || mGesture == Gesture::DragLink)
            return CursorShape::Hand;

        const auto edges{mGesture == Gesture::ResizeGroup ? std::optional{mResizedEdges} : mHoveredEdges};
        if (!edges)
            return CursorShape::Arrow;
        return edges->left || edges->right ? CursorShape::ResizeHorizontal : CursorShape::ResizeVertical;
    }

    Widget* NodeEditor::HitTest(Vec2 position)
    {
        auto* const hit{Control::HitTest(position)};
        if (!hit || hit == this)
            return hit;

        if (IsOverMinimap(position))
            return this;

        // Nodes and pins hide the content of the nodes behind them.
        const Vec2 canvas{GetContentTransform().ToInner(position)};
        const auto* frame{FindFrameAt(canvas)};
        for (const Widget* widget{hit}; widget; widget = widget->GetParent())
            if (widget == frame)
                return FindPinAt(canvas) ? this : hit;
        return this;
    }

    bool NodeEditor::AddNode(GraphNode node, std::unique_ptr<Widget> content)
    {
        std::set<uint64_t> pins;
        for (const auto* group : {&node.inputs, &node.outputs})
            for (const auto& pin : *group)
                if (mPins.contains(pin.id) || !pins.insert(pin.id).second)
                {
                    KXUI_LOG(Warning, "nodes", "Node {} was not added, because pin {} already exists", node.id, pin.id);
                    return false;
                }
        if (FindFrame(node.id))
        {
            KXUI_LOG(Warning, "nodes", "Node {} was not added, because it already exists", node.id);
            return false;
        }

        auto frame{
            std::make_unique<details::NodeFrame>(std::move(node), std::move(content), [this](uint64_t pin) { return GetPinState(pin); })
        };
        for (const auto pin : pins)
            mPins[pin] = frame.get();
        Adopt(*frame);
        mFrames.push_back(std::move(frame));
        return true;
    }

    void NodeEditor::RemoveNode(uint64_t id)
    {
        const auto found{
            std::ranges::find(mFrames, id, [](const auto& frame) { return details::to_node_frame(frame).GetNode().id; })
        };
        if (found == mFrames.end())
            return;

        const auto* frame{&details::to_node_frame(*found)};
        std::vector<uint64_t> links;
        for (const auto& link : mLinks)
            if (mPins.at(link.from) == frame || mPins.at(link.to) == frame)
                links.push_back(link.id);
        for (const auto link : links)
            RemoveLink(link);

        if (mGesture == Gesture::DragLink && mPins.at(mLinkPin) == frame)
            mGesture = Gesture::None;
        if (mHoveredPin && mPins.at(*mHoveredPin) == frame)
            mHoveredPin.reset();
        std::erase_if(mPins, [frame](const auto& pin) { return pin.second == frame; });
        mSelection.nodes.erase(id);

        auto removed{std::move(*found)};
        mFrames.erase(found);
        Retire(std::move(removed));
        InvalidateLayout();
    }

    const GraphNode* NodeEditor::FindNode(uint64_t id) const
    {
        const auto* frame{FindFrame(id)};
        return frame ? &frame->GetNode() : nullptr;
    }

    std::vector<GraphNode> NodeEditor::GetNodes() const
    {
        std::vector<GraphNode> nodes;
        nodes.reserve(mFrames.size());
        for (const auto& frame : mFrames)
            nodes.push_back(details::to_node_frame(frame).GetNode());
        return nodes;
    }

    void NodeEditor::SetNodePosition(uint64_t id, Vec2 position)
    {
        if (auto* frame{FindFrame(id)})
            frame->SetPosition(position);
    }

    std::optional<uint64_t> NodeEditor::AddLink(GraphLink link)
    {
        if (!CanLink(link.from, link.to))
        {
            KXUI_LOG(Warning, "nodes", "Pins {} and {} cannot be linked", link.from, link.to);
            return std::nullopt;
        }
        if (!IsOutput(link.from))
            std::swap(link.from, link.to);
        if (link.id != 0 && std::ranges::contains(mLinks, link.id, &GraphLink::id))
            return std::nullopt;

        Insert(link);
        return link.id;
    }

    std::vector<GraphLink> NodeEditor::Insert(GraphLink& link)
    {
        std::vector<GraphLink> replaced;
        const auto existing{
            std::ranges::find_if(mLinks, [&link](const GraphLink& other) { return other.from == link.from && other.to == link.to; })
        };
        if (existing != mLinks.end())
        {
            link = *existing;
            return replaced;
        }

        for (const auto pin : {link.from, link.to})
            while (IsFull(pin))
            {
                const auto oldest{*std::ranges::find_if(mLinks, [pin](const GraphLink& other) { return other.from == pin || other.to == pin; })};
                replaced.push_back(oldest);
                RemoveLink(oldest.id);
            }

        if (link.id == 0)
        {
            // The replaced ids are not used again right away, so that the handlers can tell both apart.
            for (const auto* links : {&mLinks, &replaced})
                for (const auto& other : *links)
                    link.id = std::max(link.id, other.id);
            ++link.id;
        }
        mLinks.push_back(link);
        InvalidatePaint();
        return replaced;
    }

    void NodeEditor::RemoveLink(uint64_t id)
    {
        std::erase_if(mLinks, [id](const GraphLink& link) { return link.id == id; });
        mSelection.links.erase(id);
        if (mHoveredLink == id)
            mHoveredLink.reset();
        if (mHoveredPoint && mHoveredPoint->link == id)
            mHoveredPoint.reset();
        if (mTakenLink == id)
            mTakenLink.reset();
        InvalidatePaint();
    }

    std::span<const GraphLink> NodeEditor::GetLinks() const
    {
        return mLinks;
    }

    void NodeEditor::SetLinkPoints(uint64_t id, std::vector<Vec2> points)
    {
        const auto found{std::ranges::find(mLinks, id, &GraphLink::id)};
        if (found == mLinks.end())
            return;

        found->points = std::move(points);
        InvalidatePaint();
    }

    bool NodeEditor::CanLink(uint64_t first, uint64_t second) const
    {
        const auto* output{FindPin(first)};
        const auto* input{FindPin(second)};
        if (!output || !input || IsOutput(first) == IsOutput(second) || mPins.at(first) == mPins.at(second))
            return false;
        if (!IsOutput(first))
            std::swap(output, input);

        const bool fits{output->type == input->type || output->type.empty() || input->type.empty()};
        return fits && (!mLinkRule || mLinkRule(*output, *input));
    }

    void NodeEditor::SetLinkRule(std::function<bool(const GraphPin& output, const GraphPin& input)> rule)
    {
        mLinkRule = std::move(rule);
    }

    std::optional<uint64_t> NodeEditor::AddGroup(GraphGroup group)
    {
        if (group.id == 0)
        {
            for (const auto& other : mGroups)
                group.id = std::max(group.id, other.id);
            ++group.id;
        }
        else if (FindGroup(group.id))
        {
            KXUI_LOG(Warning, "nodes", "Group {} was not added, because it already exists", group.id);
            return std::nullopt;
        }

        const auto id{group.id};
        mGroups.push_back(std::move(group));
        SortGroups();
        return id;
    }

    std::optional<uint64_t> NodeEditor::GroupSelection(GraphGroup group)
    {
        std::optional<Rect> area;
        const auto          include{[&area](const Rect& rect) { area = area ? details::merge(*area, rect) : rect; }};
        for (const auto id : mSelection.nodes)
            include(FindFrame(id)->GetBounds());
        for (const auto id : mSelection.groups)
            include(FindGroup(id)->area);
        if (!area)
            return std::nullopt;

        constexpr float kMargin{details::kGroupMargin};
        group.area = area->Inset({-kMargin, -kMargin - GetGroupTitle(group).height, -kMargin, -kMargin});
        return AddGroup(std::move(group));
    }

    void NodeEditor::SetGroup(GraphGroup group)
    {
        const auto found{std::ranges::find(mGroups, group.id, &GraphGroup::id)};
        if (found == mGroups.end())
            return;

        *found = std::move(group);
        SortGroups();
    }

    void NodeEditor::SetGroupArea(uint64_t id, const Rect& area)
    {
        if (const auto* found{FindGroup(id)})
        {
            auto group{*found};
            group.area = area;
            SetGroup(std::move(group));
        }
    }

    void NodeEditor::SortGroups()
    {
        // Keeps small groups in front of the ones around them.
        std::ranges::stable_sort(mGroups, std::ranges::greater{}, [](const GraphGroup& group)
        {
            return group.area.width * group.area.height;
        });
        InvalidatePaint();
    }

    void NodeEditor::RemoveGroup(uint64_t id)
    {
        std::erase_if(mGroups, [id](const GraphGroup& group) { return group.id == id; });
        mSelection.groups.erase(id);
        if (mHoveredEdges && mHoveredEdges->group == id)
            mHoveredEdges.reset();
        InvalidatePaint();
    }

    const GraphGroup* NodeEditor::FindGroup(uint64_t id) const
    {
        const auto found{std::ranges::find(mGroups, id, &GraphGroup::id)};
        return found != mGroups.end() ? &*found : nullptr;
    }

    std::span<const GraphGroup> NodeEditor::GetGroups() const
    {
        return mGroups;
    }

    void NodeEditor::Clear()
    {
        mGesture = Gesture::None;
        mTakenLink.reset();
        mHoveredPin.reset();
        mHoveredLink.reset();
        mHoveredPoint.reset();
        mHoveredEdges.reset();
        mSelection = {};
        mLinks.clear();
        mGroups.clear();
        mPins.clear();
        for (auto& frame : std::exchange(mFrames, {}))
            Retire(std::move(frame));
        InvalidateLayout();
    }

    const GraphSelection& NodeEditor::GetSelection() const
    {
        return mSelection;
    }

    void NodeEditor::SetSelection(GraphSelection selection)
    {
        std::erase_if(selection.nodes, [this](uint64_t id) { return !FindFrame(id); });
        std::erase_if(selection.links, [this](uint64_t id) { return !FindLink(id); });
        std::erase_if(selection.groups, [this](uint64_t id) { return !FindGroup(id); });
        mSelection = std::move(selection);
        for (const auto& child : mFrames)
        {
            auto& frame{details::to_node_frame(child)};
            frame.SetSelected(mSelection.nodes.contains(frame.GetNode().id));
        }
        InvalidatePaint();
    }

    void NodeEditor::Select(GraphSelection selection)
    {
        const auto previous{mSelection};
        SetSelection(std::move(selection));
        if (mSelection != previous)
            details::call_handler(mOnSelectionChange);
    }

    void NodeEditor::SelectAll()
    {
        GraphSelection selection;
        for (const auto& frame : mFrames)
            selection.nodes.insert(details::to_node_frame(frame).GetNode().id);
        for (const auto& group : mGroups)
            selection.groups.insert(group.id);
        Select(std::move(selection));
    }

    void NodeEditor::DeleteSelection()
    {
        CancelGesture();
        const auto selection{mSelection};
        if (selection == GraphSelection{})
            return;

        std::vector<GraphLink> links;
        for (const auto& link : mLinks)
            if (selection.links.contains(link.id) || selection.nodes.contains(mPins.at(link.from)->GetNode().id) ||
                selection.nodes.contains(mPins.at(link.to)->GetNode().id))
                links.push_back(link);

        for (const auto& link : links)
            RemoveLink(link.id);
        for (const auto id : selection.nodes)
            RemoveNode(id);
        for (const auto id : selection.groups)
            RemoveGroup(id);

        // After everything is gone, because the handlers can change the graph as well.
        for (const auto& link : links)
            details::call_handler(mOnUnlink, link);
        for (const auto id : selection.nodes)
            details::call_handler(mOnNodeRemoved, id);
        for (const auto id : selection.groups)
            details::call_handler(mOnGroupRemoved, id);
        details::call_handler(mOnSelectionChange);
    }

    float NodeEditor::GetZoom() const
    {
        return mZoom;
    }

    void NodeEditor::SetZoom(float zoom)
    {
        ZoomAt(GetBounds().Position() + GetBounds().Size() * 0.5f, zoom);
    }

    void NodeEditor::ZoomAt(Vec2 position, float zoom)
    {
        const Vec2 canvas{GetContentTransform().ToInner(position)};
        mZoom = std::clamp(zoom, kMinZoom, kMaxZoom);
        mPan = position - GetBounds().Position() - canvas * mZoom;
        InvalidatePaint();
    }

    void NodeEditor::CenterOn(Vec2 position)
    {
        mPan = GetBounds().Size() * 0.5f - position * mZoom;
        InvalidatePaint();
    }

    void NodeEditor::FrameNodes()
    {
        mFramePending = true;
        InvalidateLayout();
    }

    void NodeEditor::ShowAllNodes()
    {
        const Vec2 view{GetBounds().Size()};
        const auto area{GetContentArea()};
        if (!area || view.x <= 0.f || view.y <= 0.f)
            return;

        mFramePending = false;
        const Vec2  size{area->Size()};
        const float fitting{
            std::min((view.x - 2.f * details::kViewMargin) / size.x, (view.y - 2.f * details::kViewMargin) / size.y)
        };
        mZoom = std::clamp(fitting, kMinZoom, 1.f);
        CenterOn(area->Position() + size * 0.5f);
    }

    Vec2 NodeEditor::ToCanvas(Vec2 windowPosition) const
    {
        return GetContentTransform().ToInner(FromWindow(windowPosition));
    }

    void NodeEditor::SetMinimapVisible(bool visible)
    {
        mMinimapVisible = visible;
        InvalidatePaint();
    }

    bool NodeEditor::IsMinimapVisible() const
    {
        return mMinimapVisible;
    }

    void NodeEditor::SetHeight(float height)
    {
        mHeight = height;
        InvalidateLayout();
    }

    void NodeEditor::SetOnLink(OnLink onLink)
    {
        mOnLink = std::move(onLink);
    }

    void NodeEditor::SetOnUnlink(OnLink onUnlink)
    {
        mOnUnlink = std::move(onUnlink);
    }

    void NodeEditor::SetOnLinkChanged(OnLink onLinkChanged)
    {
        mOnLinkChanged = std::move(onLinkChanged);
    }

    void NodeEditor::SetOnNodeRemoved(OnNode onNodeRemoved)
    {
        mOnNodeRemoved = std::move(onNodeRemoved);
    }

    void NodeEditor::SetOnNodeMoved(OnNode onNodeMoved)
    {
        mOnNodeMoved = std::move(onNodeMoved);
    }

    void NodeEditor::SetOnGroupChanged(OnNode onGroupChanged)
    {
        mOnGroupChanged = std::move(onGroupChanged);
    }

    void NodeEditor::SetOnGroupRemoved(OnNode onGroupRemoved)
    {
        mOnGroupRemoved = std::move(onGroupRemoved);
    }

    void NodeEditor::SetOnGroupMenu(OnNodeMenu onGroupMenu)
    {
        mOnGroupMenu = std::move(onGroupMenu);
    }

    void NodeEditor::SetOnSelectionChange(std::function<void()> onSelectionChange)
    {
        mOnSelectionChange = std::move(onSelectionChange);
    }

    void NodeEditor::SetOnNodeMenu(OnNodeMenu onNodeMenu)
    {
        mOnNodeMenu = std::move(onNodeMenu);
    }

    void NodeEditor::SetOnCanvasMenu(OnCanvasMenu onCanvasMenu)
    {
        mOnCanvasMenu = std::move(onCanvasMenu);
    }

    void NodeEditor::SetOnLinkDropped(OnNodeMenu onLinkDropped)
    {
        mOnLinkDropped = std::move(onLinkDropped);
    }

    Vec2 NodeEditor::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        mLineHeight = layout.MeasureText("", layout.GetTheme().fontSize).y;
        for (const auto& frame : mFrames)
            frame->Measure(layout, std::numeric_limits<float>::max());
        return {std::min(maxWidth, details::kEditorWidth), mHeight};
    }

    void NodeEditor::ArrangeContent(const Rect& bounds)
    {
        for (const auto& child : mFrames)
        {
            const Vec2 position{details::to_node_frame(child).GetNode().position};
            const Vec2 size{child->GetDesiredSize()};
            child->Arrange({position.x, position.y, size.x, size.y});
        }
        if (mFramePending)
            ShowAllNodes();
    }

    Rect NodeEditor::GetVisibleArea() const
    {
        const auto& bounds{GetBounds()};
        const auto  transform{GetContentTransform()};
        const Vec2  position{transform.ToInner(bounds.Position())};
        return {position.x, position.y, bounds.width / mZoom, bounds.height / mZoom};
    }

    std::optional<Rect> NodeEditor::GetContentArea() const
    {
        std::optional<Rect> area;
        const auto          include{[&area](const Rect& rect) { area = area ? details::merge(*area, rect) : rect; }};
        for (const auto& frame : mFrames)
            include(frame->GetBounds());
        for (const auto& group : mGroups)
            include(group.area);
        for (const auto& link : mLinks)
            for (const auto& point : link.points)
                include({point.x, point.y, 0.f, 0.f});
        return area;
    }

    std::optional<NodeEditor::Minimap> NodeEditor::GetMinimap() const
    {
        const auto content{mMinimapVisible ? GetContentArea() : std::nullopt};
        if (!content)
            return std::nullopt;

        const auto  theme{GetTheme()};
        const auto& style{theme.modules.Get<NodeStyle>()};
        const auto& bounds{GetBounds()};
        const Vec2  size{style.minimapSize};
        if (size.x > bounds.width / 2.f || size.y > bounds.height / 2.f)
            return std::nullopt;

        Minimap map{.bounds = {
            bounds.x + bounds.width - style.minimapMargin - size.x,
            bounds.y + bounds.height - style.minimapMargin - size.y, size.x, size.y
        }};
        const Rect inner{map.bounds.Inset(Edges::all(style.minimapPadding))};
        const Rect area{mGesture == Gesture::MoveView ? mMinimapArea : details::merge(*content, GetVisibleArea())};
        map.transform.scale = std::min(inner.width / area.width, inner.height / area.height);
        if (map.transform.scale <= 0.f)
            return std::nullopt;
        const Vec2 center{area.Position() + area.Size() * 0.5f};
        map.transform.offset = inner.Position() + inner.Size() * 0.5f - center * map.transform.scale;
        return map;
    }

    bool NodeEditor::IsOverMinimap(Vec2 position) const
    {
        const auto map{GetMinimap()};
        return map && map->bounds.Contains(position);
    }

    void NodeEditor::MoveView(Vec2 position)
    {
        const auto map{GetMinimap()};
        const auto content{GetContentArea()};
        if (!map || !content)
            return;

        // The map also shows the space around the graph, where the view could get further away with every drag.
        const auto& [x, y, width, height]{*content};
        const Vec2  target{map->transform.ToInner(position)};
        CenterOn({std::clamp(target.x, x, x + width), std::clamp(target.y, y, y + height)});
    }

    void NodeEditor::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.modules.Get<NodeStyle>()};
        const auto  transform{GetContentTransform()};
        const Rect  visible{GetVisibleArea()};
        // How far borders and pins reach over the edges of a node.
        const float overhang{std::max({details::get_pin_reach(style) + 1.f, style.borderWidth, style.selectedBorderWidth})};

        PaintFocusRing(painter, GetBounds(), 0.f);
        painter.PushClip(GetBounds());
        painter.FillRect(GetBounds(), style.canvas.value_or(theme.field));
        PaintGrid(painter);

        painter.PushLayer(transform.offset, 1.f, transform.scale);
        PaintGroups(painter);
        PaintLinks(painter);
        for (const auto& frame : mFrames)
            if (details::overlaps(frame->GetBounds().Inset(Edges::all(-overhang)), visible))
                frame->Paint(painter);

        if (mGesture == Gesture::DragLink && FindPin(mLinkPin))
        {
            const auto* pin{FindPin(mLinkPin)};
            const bool  output{IsOutput(mLinkPin)};
            const Vec2  start{GetPinPosition(mLinkPin)};
            const Vec2  end{mHoveredPin && CanLink(mLinkPin, *mHoveredPin) ? GetPinPosition(*mHoveredPin) : mPointer};
            const auto* taken{FindLink(mTakenLink.value_or(0))};
            const auto  path{
                details::make_link_path(output ? start : end, taken ? taken->points : std::vector<Vec2>{}, output ? end : start)
            };
            details::draw_path(painter, path, style.linkWidth, pin->color.value_or(style.pin.value_or(theme.accent)));
        }
        painter.PopLayer();

        if (mGesture == Gesture::SelectArea && mGestureMoved)
        {
            const Rect area{details::make_area(transform.ToOuter(mGestureStart), transform.ToOuter(mPointer))};
            const auto color{style.selectionArea.value_or(theme.accent)};
            auto       fill{color};
            fill.a = 40;
            painter.FillRect(area, fill);
            const std::array<Vec2, 4> outline{{
                area.Position(), {area.x + area.width, area.y}, area.Position() + area.Size(), {area.x, area.y + area.height}
            }};
            painter.DrawPolyline(outline, 1.f, color, true);
        }
        PaintMinimap(painter);
        painter.PopClip();
    }

    void NodeEditor::PaintMinimap(Painter& painter) const
    {
        const auto map{GetMinimap()};
        if (!map)
            return;

        const auto& theme{painter.GetTheme()};
        const auto& style{theme.modules.Get<NodeStyle>()};
        const auto  fade{[](Color color, uint8_t opacity)
        {
            color.a = opacity;
            return color;
        }};
        const auto  toMap{[&map](const Rect& rect)
        {
            constexpr float kMinSize{2.f};

            const Rect shown{map->transform.ToOuter(rect)};
            return Rect{shown.x, shown.y, std::max(shown.width, kMinSize), std::max(shown.height, kMinSize)};
        }};

        painter.FillRect(map->bounds, style.minimap.value_or(fade(theme.field, 230)), style.radius);
        painter.StrokeRect(map->bounds, style.borderWidth, style.border.value_or(theme.popupBorder), style.radius);
        painter.PushClip(map->bounds.Inset(Edges::all(style.borderWidth)));
        for (const auto& group : mGroups)
        {
            const Color color{group.color.value_or(style.group.value_or(theme.button))};
            painter.FillRect(toMap(group.area), fade(color, static_cast<uint8_t>(color.a / 2)));
        }
        for (const auto& child : mFrames)
        {
            const auto& node{details::to_node_frame(child).GetNode()};
            const bool  selected{mSelection.nodes.contains(node.id)};
            painter.FillRect(toMap(child->GetBounds()), selected ? style.selectedBorder.value_or(theme.accent)
                                                                 : node.color.value_or(style.title.value_or(theme.button)));
        }

        const Rect  view{toMap(GetVisibleArea())};
        const Color outline{style.minimapView.value_or(theme.text)};
        painter.FillRect(view, fade(outline, 20));
        painter.StrokeRect(view, 1.f, outline);
        painter.PopClip();
    }

    void NodeEditor::PaintGrid(Painter& painter) const
    {
        constexpr float kMinSpacing{14.f};
        constexpr int   kMajor{4};

        const auto& theme{painter.GetTheme()};
        const auto& style{theme.modules.Get<NodeStyle>()};
        if (style.gridSpacing <= 0.f)
            return;

        const auto& bounds{GetBounds()};
        const auto  transform{GetContentTransform()};
        const Rect  visible{GetVisibleArea()};
        float       spacing{style.gridSpacing};
        while (spacing * mZoom < kMinSpacing)
            spacing *= static_cast<float>(kMajor);

        const auto fade{[&theme](uint8_t opacity)
        {
            auto color{theme.fieldBorder};
            color.a = opacity;
            return color;
        }};
        const Color minor{style.grid.value_or(fade(45))};
        const Color major{style.gridMajor.value_or(fade(110))};
        // Calls paint with the position on the screen and the color of every line that starts in a range of the canvas.
        const auto forEachLine{[&](float start, float length, float offset, const auto& paint)
        {
            for (int line{static_cast<int>(std::ceil(start / spacing))}; static_cast<float>(line) * spacing < start + length; ++line)
                paint(offset + static_cast<float>(line) * spacing * mZoom, line % kMajor == 0 ? major : minor);
        }};
        forEachLine(visible.x, visible.width, transform.offset.x, [&](float x, Color color)
        {
            painter.FillRect({x, bounds.y, style.gridLineWidth, bounds.height}, color);
        });
        forEachLine(visible.y, visible.height, transform.offset.y, [&](float y, Color color)
        {
            painter.FillRect({bounds.x, y, bounds.width, style.gridLineWidth}, color);
        });
    }

    void NodeEditor::PaintGroups(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.modules.Get<NodeStyle>()};
        const auto  layout{GetLayoutContext()};
        const Rect  visible{GetVisibleArea()};
        for (const auto& group : mGroups)
        {
            if (!details::overlaps(group.area, visible))
                continue;

            const bool  selected{mSelection.groups.contains(group.id)};
            const Color color{group.color.value_or(style.group.value_or(theme.button))};
            const Rect  title{GetGroupTitle(group)};
            const float width{std::max(0.f, title.width - 2.f * style.padding)};
            auto        fill{color};
            fill.a = static_cast<uint8_t>(color.a / 4);
            painter.FillRect(group.area, fill, style.radius);
            fill.a = static_cast<uint8_t>(color.a / 2);
            painter.FillRect(title, fill, {style.radius, style.radius, 0.f, 0.f});
            painter.StrokeRect(group.area, selected ? style.selectedBorderWidth : style.borderWidth,
                               selected ? style.selectedBorder.value_or(theme.accent) : color, style.radius);
            painter.DrawString({title.x + style.padding, title.y + style.titlePadding},
                               layout.ElideText(group.title, theme.fontSize, width), theme.fontSize, theme.text);
            if (group.text.empty())
                continue;

            const Rect body{group.area.Inset({style.padding, title.height + style.sectionGap, style.padding, style.sectionGap})};
            painter.PushClip(body);
            painter.DrawString(body.Position(), layout.WrapText(group.text, theme.fontSize, width), theme.fontSize, theme.text);
            painter.PopClip();
        }
    }

    void NodeEditor::PaintLinks(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.modules.Get<NodeStyle>()};
        for (const auto& link : mLinks)
        {
            if (mGesture == Gesture::DragLink && mTakenLink == link.id)
                continue;

            const auto  path{details::make_link_path(GetPinPosition(link.from), link.points, GetPinPosition(link.to))};
            const Color color{FindPin(link.from)->color.value_or(style.pin.value_or(theme.accent))};
            const bool  selected{mSelection.links.contains(link.id)};
            const bool  outlined{selected || mHoveredLink == link.id};
            auto        outline{selected ? style.selectedLink.value_or(theme.text) : color};
            outline.a = selected ? 255 : 90;
            if (outlined)
                details::draw_path(painter, path, style.linkWidth + 2.f * style.linkOutlineWidth, outline);
            details::draw_path(painter, path, style.linkWidth, color);

            for (size_t i{}; i < link.points.size(); ++i)
            {
                const float radius{style.linkPointRadius + (mHoveredPoint == LinkPoint{link.id, i} ? style.pinHoverGrowth : 0.f)};
                if (outlined)
                    painter.FillCircle(link.points[i], radius + style.linkOutlineWidth, outline);
                painter.FillCircle(link.points[i], radius, color);
            }
        }
    }

    details::NodeFrame* NodeEditor::FindFrame(uint64_t id) const
    {
        const auto found{
            std::ranges::find(mFrames, id, [](const auto& frame) { return details::to_node_frame(frame).GetNode().id; })
        };
        return found != mFrames.end() ? &details::to_node_frame(*found) : nullptr;
    }

    details::NodeFrame* NodeEditor::FindFrameAt(Vec2 position) const
    {
        for (const auto& frame : mFrames | std::views::reverse)
            if (frame->GetBounds().Contains(position))
                return &details::to_node_frame(frame);
        return nullptr;
    }

    std::optional<uint64_t> NodeEditor::FindPinAt(Vec2 position) const
    {
        // Pins stay easy to hit when they are small on the screen, but do not cover the text when they are large.
        const float reach{details::get_pin_reach(GetTheme().modules.Get<NodeStyle>()) / std::min(1.f, mZoom)};
        for (const auto& child : mFrames | std::views::reverse)
        {
            const auto& frame{details::to_node_frame(child)};
            if (const auto pin{frame.FindPinAt(position, reach)})
                return pin;
            if (frame.GetBounds().Contains(position))
                return std::nullopt;
        }
        return std::nullopt;
    }

    std::optional<uint64_t> NodeEditor::FindLinkAt(Vec2 position) const
    {
        const float reach{details::get_link_reach(GetTheme().modules.Get<NodeStyle>(), mZoom)};
        for (const auto& link : mLinks | std::views::reverse)
        {
            const auto path{details::make_link_path(GetPinPosition(link.from), link.points, GetPinPosition(link.to))};
            if (details::find_curve_at(path, position, reach))
                return link.id;
        }
        return std::nullopt;
    }

    std::optional<NodeEditor::LinkPoint> NodeEditor::FindPointAt(Vec2 position) const
    {
        const auto  theme{GetTheme()};
        const auto& style{theme.modules.Get<NodeStyle>()};
        const float reach{std::max(details::kPointReach, style.linkPointRadius + style.pinHoverGrowth) / std::min(1.f, mZoom)};
        for (const auto& link : mLinks | std::views::reverse)
            for (size_t i{link.points.size()}; i > 0; --i)
            {
                const Vec2 delta{link.points[i - 1] - position};
                if (std::hypot(delta.x, delta.y) <= reach)
                    return LinkPoint{link.id, i - 1};
            }
        return std::nullopt;
    }

    const GraphLink* NodeEditor::FindLink(uint64_t id) const
    {
        const auto found{std::ranges::find(mLinks, id, &GraphLink::id)};
        return found != mLinks.end() ? &*found : nullptr;
    }

    std::optional<NodeEditor::GroupEdges> NodeEditor::FindGroupEdgesAt(Vec2 position) const
    {
        const float reach{details::kGroupEdgeReach / std::min(1.f, mZoom)};
        for (const auto& group : mGroups | std::views::reverse)
        {
            const auto& area{group.area};
            if (!area.Inset(Edges::all(-reach)).Contains(position) || area.Inset(Edges::all(reach)).Contains(position))
                continue;
            return GroupEdges{
                .group = group.id, .left = position.x < area.x + reach, .top = position.y < area.y + reach,
                .right = position.x >= area.x + area.width - reach, .bottom = position.y >= area.y + area.height - reach
            };
        }
        return std::nullopt;
    }

    const GraphGroup* NodeEditor::FindGroupAt(Vec2 position) const
    {
        for (const auto& group : mGroups | std::views::reverse)
            if (GetGroupTitle(group).Contains(position))
                return &group;
        return nullptr;
    }

    Rect NodeEditor::GetGroupTitle(const GraphGroup& group) const
    {
        const float height{mLineHeight + 2.f * GetTheme().modules.Get<NodeStyle>().titlePadding};
        return {group.area.x, group.area.y, group.area.width, std::min(height, group.area.height)};
    }

    const GraphPin* NodeEditor::FindPin(uint64_t id) const
    {
        const auto found{mPins.find(id)};
        return found != mPins.end() ? found->second->FindPin(id) : nullptr;
    }

    bool NodeEditor::IsOutput(uint64_t pin) const
    {
        return mPins.at(pin)->IsOutput(pin);
    }

    Vec2 NodeEditor::GetPinPosition(uint64_t pin) const
    {
        return mPins.at(pin)->GetPinPosition(pin);
    }

    size_t NodeEditor::CountLinks(uint64_t pin) const
    {
        return static_cast<size_t>(std::ranges::count_if(mLinks, [pin](const GraphLink& link) { return link.from == pin || link.to == pin; }));
    }

    bool NodeEditor::IsFull(uint64_t pin) const
    {
        const size_t limit{FindPin(pin)->maxLinks};
        if (limit == 0 && IsOutput(pin))
            return false;
        return CountLinks(pin) >= std::max<size_t>(1, limit);
    }

    details::PinState NodeEditor::GetPinState(uint64_t pin) const
    {
        details::PinState state;
        state.linked = std::ranges::any_of(mLinks, [this, pin](const GraphLink& link)
        {
            const bool taken{mGesture == Gesture::DragLink && mTakenLink == link.id};
            return !taken && (link.from == pin || link.to == pin);
        });
        if (mGesture == Gesture::DragLink)
        {
            state.dimmed = pin != mLinkPin && !CanLink(mLinkPin, pin);
            state.highlighted = pin == mLinkPin || (mHoveredPin == pin && !state.dimmed);
        }
        else
            state.highlighted = mHoveredPin == pin;
        return state;
    }

    void NodeEditor::BringToFront(const Widget& frame)
    {
        const auto found{std::ranges::find(mFrames, &frame, &std::unique_ptr<Widget>::get)};
        std::rotate(found, found + 1, mFrames.end());
        InvalidatePaint();
    }

    void NodeEditor::HandleInteractionChanged()
    {
        Control::HandleInteractionChanged();
        if (mGesture != Gesture::None && !IsPressed())
            CancelGesture();
        if (!IsHovered() && mGesture == Gesture::None)
        {
            mHoveredPin.reset();
            mHoveredLink.reset();
            mHoveredPoint.reset();
            mHoveredEdges.reset();
        }
    }

    void NodeEditor::HandlePress(Vec2 position, int clickCount)
    {
        const auto modifiers{GetContext()->GetPressModifiers()};
        const bool extend{modifiers.shift || modifiers.shortcut};
        const Vec2 canvas{GetContentTransform().ToInner(position)};
        mPointer = canvas;
        mGestureStart = canvas;
        mGestureMoved = false;
        mPressedSelection.reset();
        mStartSelection = mSelection;

        if (IsOverMinimap(position))
        {
            mMinimapArea = details::merge(GetContentArea().value_or(Rect{}), GetVisibleArea());
            mStartPan = mPan;
            mGesture = Gesture::MoveView;
            MoveView(position);
            return;
        }

        if (const auto pin{FindPinAt(canvas)})
        {
            StartLink(*pin);
            return;
        }

        auto selection{extend ? mSelection : GraphSelection{}};
        if (auto* frame{FindFrameAt(canvas)})
        {
            const auto id{frame->GetNode().id};
            BringToFront(*frame);
            if (extend)
                details::toggle_id(selection.nodes, id);
            else if (mSelection.nodes.contains(id))
            {
                // Keeps the others selected, because they may be about to move together.
                selection = mSelection;
                mPressedSelection = {.nodes = {id}};
            }
            else
                selection.nodes.insert(id);
            if (selection.nodes.contains(id))
                StartMoving(canvas);
            Select(std::move(selection));
        }
        else if (const auto point{FindPointAt(canvas)})
        {
            if (extend)
                details::toggle_id(selection.links, point->link);
            else
                selection.links.insert(point->link);
            if (!extend && clickCount == 2)
                RemovePoint(*point);
            else
                StartMovingPoint(*point);
            Select(std::move(selection));
        }
        else if (const auto link{FindLinkAt(canvas)})
        {
            if (!extend && clickCount == 2)
                AddPoint(*link, canvas);
            if (extend)
                details::toggle_id(selection.links, *link);
            else
                selection.links.insert(*link);
            Select(std::move(selection));
        }
        else if (const auto edges{FindGroupEdgesAt(canvas)})
        {
            selection.groups.insert(edges->group);
            StartResizing(*edges);
            Select(std::move(selection));
        }
        else if (const auto* group{FindGroupAt(canvas)})
        {
            const auto id{group->id};
            if (extend)
                details::toggle_id(selection.groups, id);
            else if (mSelection.groups.contains(id))
            {
                selection = mSelection;
                mPressedSelection = {.groups = {id}};
            }
            else
                selection.groups.insert(id);
            if (selection.groups.contains(id))
                StartMoving(canvas);
            Select(std::move(selection));
        }
        else
        {
            mGesture = Gesture::SelectArea;
            SetSelection(std::move(selection));
        }
    }

    void NodeEditor::StartMoving(Vec2 position)
    {
        mGesture = Gesture::MoveNodes;
        mGestureStart = position;
    }

    void NodeEditor::StartLink(uint64_t pin)
    {
        mGesture = Gesture::DragLink;
        mLinkPin = pin;
        mTakenLink.reset();
        mHoveredLink.reset();
        if (!IsOutput(pin) && IsFull(pin))
        {
            const auto newest{std::ranges::find_last(mLinks, pin, &GraphLink::to).begin()};
            mTakenLink = newest->id;
            mLinkPin = newest->from;
        }
        InvalidatePaint();
    }

    void NodeEditor::StartMovingPoint(const LinkPoint& point)
    {
        const auto& points{FindLink(point.link)->points};
        mGesture = Gesture::MovePoint;
        mMovedPoint = point;
        mMovedPointStart = points[point.index];
        mStartPoints = {{point.link, points}};
    }

    void NodeEditor::AddPoint(uint64_t link, Vec2 position)
    {
        const auto& found{*FindLink(link)};
        const auto  path{details::make_link_path(GetPinPosition(found.from), found.points, GetPinPosition(found.to))};
        const float reach{details::get_link_reach(GetTheme().modules.Get<NodeStyle>(), mZoom)};
        const auto  index{details::find_curve_at(path, position, reach).value_or(0)};
        const auto  before{found.points};
        auto        points{before};
        points.insert(points.begin() + static_cast<std::ptrdiff_t>(index), details::round_position(position));
        SetLinkPoints(link, std::move(points));

        const LinkPoint added{link, index};
        StartMovingPoint(added);
        // Escape also takes back the new point.
        mStartPoints = {{link, before}};
        mHoveredPoint = added;
    }

    void NodeEditor::RemovePoint(const LinkPoint& point)
    {
        auto points{FindLink(point.link)->points};
        mStartPoints = {{point.link, points}};
        points.erase(points.begin() + static_cast<std::ptrdiff_t>(point.index));
        SetLinkPoints(point.link, std::move(points));
        mHoveredPoint.reset();
        ReportPoints();
    }

    void NodeEditor::MovePoint(Vec2 position)
    {
        const auto* link{FindLink(mMovedPoint.link)};
        // The application can change the link in the meantime.
        if (!link || mMovedPoint.index >= link->points.size())
            return;

        auto points{link->points};
        points[mMovedPoint.index] = position;
        SetLinkPoints(mMovedPoint.link, std::move(points));
    }

    void NodeEditor::ReportPoints()
    {
        for (const auto& [id, points] : std::exchange(mStartPoints, {}))
            if (const auto* link{FindLink(id)}; link && link->points != points)
                details::call_handler(mOnLinkChanged, GraphLink{*link});
    }

    void NodeEditor::HandleDrag(Vec2 position)
    {
        if (mGesture == Gesture::None)
            return;
        if (mGesture == Gesture::MoveView)
        {
            MoveView(position);
            return;
        }

        mPointer = GetContentTransform().ToInner(position);
        const Vec2 moved{mPointer - mGestureStart};
        if (!mGestureMoved)
        {
            if (std::hypot(moved.x, moved.y) * mZoom < details::kDragDistance)
                return;
            mGestureMoved = true;
            if (mGesture == Gesture::MoveNodes)
                CollectMoved();
        }

        switch (mGesture)
        {
            case Gesture::MoveNodes:
                for (const auto& [id, start] : mStartPositions)
                    SetNodePosition(id, details::round_position(start + moved));
                for (auto [id, points] : mStartPoints)
                {
                    for (auto& point : points)
                        point = details::round_position(point + moved);
                    SetLinkPoints(id, std::move(points));
                }
                for (const auto& [id, area] : mStartAreas)
                {
                    const Vec2 target{details::round_position(area.Position() + moved)};
                    SetGroupArea(id, {target.x, target.y, area.width, area.height});
                }
                break;
            case Gesture::MovePoint:
                MovePoint(details::round_position(mMovedPointStart + moved));
                break;
            case Gesture::DragLink:
                mHoveredPin = FindPinAt(mPointer);
                break;
            case Gesture::ResizeGroup:
                ResizeGroup(moved);
                break;
            case Gesture::SelectArea:
                UpdateArea();
                break;
            case Gesture::MoveView:
            case Gesture::None:
                break;
        }
        InvalidatePaint();
    }

    void NodeEditor::CollectMoved()
    {
        mStartPositions.clear();
        mStartPoints.clear();
        mStartAreas.clear();
        auto nodes{mSelection.nodes};
        auto groups{mSelection.groups};
        for (const auto id : mSelection.groups)
        {
            const auto& area{FindGroup(id)->area};
            for (const auto& child : mFrames)
                if (const auto& bounds{child->GetBounds()}; area.Contains(bounds.Position() + bounds.Size() * 0.5f))
                    nodes.insert(details::to_node_frame(child).GetNode().id);
            for (const auto& group : mGroups)
                if (area.Contains(group.area))
                    groups.insert(group.id);
        }
        for (const auto id : nodes)
            mStartPositions.emplace_back(id, FindNode(id)->position);
        for (const auto id : groups)
            mStartAreas.emplace_back(id, FindGroup(id)->area);

        const auto moves{[this](uint64_t pin)
        {
            return std::ranges::contains(mStartPositions, mPins.at(pin)->GetNode().id, &std::pair<uint64_t, Vec2>::first);
        }};
        for (const auto& link : mLinks)
            if (!link.points.empty() && moves(link.from) && moves(link.to))
                mStartPoints.emplace_back(link.id, link.points);
    }

    void NodeEditor::StartResizing(const GroupEdges& edges)
    {
        mGesture = Gesture::ResizeGroup;
        mResizedEdges = edges;
        mStartAreas = {{edges.group, FindGroup(edges.group)->area}};
    }

    void NodeEditor::ResizeGroup(Vec2 moved)
    {
        if (mStartAreas.empty())
            return;

        const auto [id, start]{mStartAreas.front()};
        const auto resize{[](float& position, float& length, float distance, bool first, bool last)
        {
            // A group that is already smaller can still be made larger.
            const float shrink{std::max(0.f, length - details::kMinGroupSize)};
            const float change{std::round(first ? std::min(distance, shrink) : last ? std::max(distance, -shrink) : 0.f)};
            position += first ? change : 0.f;
            length += first ? -change : change;
        }};
        auto area{start};
        resize(area.x, area.width, moved.x, mResizedEdges.left, mResizedEdges.right);
        resize(area.y, area.height, moved.y, mResizedEdges.top, mResizedEdges.bottom);
        SetGroupArea(id, area);
    }

    void NodeEditor::ReportGroups()
    {
        for (const auto& [id, area] : std::exchange(mStartAreas, {}))
            if (const auto* group{FindGroup(id)}; group && group->area != area)
                details::call_handler(mOnGroupChanged, id);
    }

    void NodeEditor::RestoreGroups()
    {
        for (const auto& [id, area] : std::exchange(mStartAreas, {}))
            SetGroupArea(id, area);
    }

    void NodeEditor::UpdateArea()
    {
        const auto modifiers{GetContext()->GetPressModifiers()};
        const Rect area{details::make_area(mGestureStart, mPointer)};
        auto       selection{modifiers.shift || modifiers.shortcut ? mStartSelection : GraphSelection{}};
        for (const auto& child : mFrames)
            if (details::overlaps(child->GetBounds(), area))
                selection.nodes.insert(details::to_node_frame(child).GetNode().id);
        // Only as a whole, because an area inside of a group is meant for its nodes.
        for (const auto& group : mGroups)
            if (area.Contains(group.area))
                selection.groups.insert(group.id);
        SetSelection(std::move(selection));
    }

    void NodeEditor::HandleRelease(Vec2 position)
    {
        HandleDrag(position);
        InvalidatePaint();
        // The handlers can open a popup, which must not cancel what is already done.
        switch (std::exchange(mGesture, Gesture::None))
        {
            case Gesture::MoveNodes:
                if (mGestureMoved)
                {
                    for (const auto& [id, start] : std::exchange(mStartPositions, {}))
                        details::call_handler(mOnNodeMoved, id);
                    ReportPoints();
                    ReportGroups();
                }
                else if (mPressedSelection)
                    Select(*mPressedSelection);
                break;
            case Gesture::MovePoint:
                ReportPoints();
                break;
            case Gesture::ResizeGroup:
                ReportGroups();
                break;
            case Gesture::DragLink:
                FinishLink(GetContext()->GetMousePosition().value_or(Vec2{}));
                break;
            case Gesture::SelectArea:
                if (mSelection != mStartSelection)
                    details::call_handler(mOnSelectionChange);
                break;
            case Gesture::MoveView:
            case Gesture::None:
                break;
        }
    }

    void NodeEditor::FinishLink(Vec2 windowPosition)
    {
        const auto taken{std::ranges::find(mLinks, std::exchange(mTakenLink, {}).value_or(0), &GraphLink::id)};
        const auto removed{taken != mLinks.end() ? std::optional{*taken} : std::nullopt};
        const auto pin{mLinkPin};
        if (!mGestureMoved)
            return;

        if (mHoveredPin && CanLink(pin, *mHoveredPin))
        {
            GraphLink link{.from = pin, .to = *mHoveredPin};
            if (!IsOutput(pin))
                std::swap(link.from, link.to);
            // Back where it came from.
            if (removed && removed->to == link.to)
                return;

            if (removed)
            {
                link.points = removed->points;
                RemoveLink(removed->id);
            }
            const auto count{mLinks.size()};
            const auto replaced{Insert(link)};
            const bool added{!replaced.empty() || mLinks.size() > count};
            if (removed)
                details::call_handler(mOnUnlink, *removed);
            for (const auto& other : replaced)
                details::call_handler(mOnUnlink, other);
            if (added)
                details::call_handler(mOnLink, link);
            return;
        }

        if (removed)
        {
            RemoveLink(removed->id);
            details::call_handler(mOnUnlink, *removed);
        }
        else if (!mHoveredPin && !FindFrameAt(mPointer) && GetBounds().Contains(FromWindow(windowPosition)))
            details::call_handler(mOnLinkDropped, pin, windowPosition);
    }

    void NodeEditor::CancelGesture()
    {
        switch (std::exchange(mGesture, Gesture::None))
        {
            case Gesture::MoveNodes:
                for (const auto& [id, start] : std::exchange(mStartPositions, {}))
                    SetNodePosition(id, start);
                RestorePoints();
                RestoreGroups();
                break;
            case Gesture::ResizeGroup:
                RestoreGroups();
                break;
            case Gesture::MovePoint:
                RestorePoints();
                break;
            case Gesture::MoveView:
                mPan = mStartPan;
                break;
            case Gesture::SelectArea:
                SetSelection(mStartSelection);
                break;
            case Gesture::DragLink:
                mTakenLink.reset();
                break;
            case Gesture::None:
                break;
        }
        InvalidatePaint();
    }

    void NodeEditor::RestorePoints()
    {
        for (auto& [id, points] : std::exchange(mStartPoints, {}))
            SetLinkPoints(id, std::move(points));
    }

    bool NodeEditor::HandlesDragging() const
    {
        return true;
    }

    bool NodeEditor::HandlesPanning() const
    {
        return true;
    }

    void NodeEditor::HandlePan(Vec2 delta)
    {
        mPan = mPan + delta;
        InvalidatePaint();
    }

    void NodeEditor::HandleDescendantPress(const Widget& target)
    {
        const auto* frame{&target};
        while (frame->GetParent() != this)
            frame = frame->GetParent();

        BringToFront(*frame);
        const auto id{static_cast<const details::NodeFrame*>(frame)->GetNode().id};
        if (!mSelection.nodes.contains(id))
            Select({.nodes = {id}});
    }

    void NodeEditor::OpenMenu(Vec2 windowPosition)
    {
        if (IsOverMinimap(FromWindow(windowPosition)))
            return;

        const Vec2  canvas{ToCanvas(windowPosition)};
        const auto* frame{FindFrameAt(canvas)};
        const auto* group{frame ? nullptr : FindGroupAt(canvas)};
        if (group)
        {
            const auto id{group->id};
            if (!mSelection.groups.contains(id))
                Select({.groups = {id}});
            details::call_handler(mOnGroupMenu, id, windowPosition);
            return;
        }
        if (!frame)
        {
            details::call_handler(mOnCanvasMenu, windowPosition);
            return;
        }

        const auto id{frame->GetNode().id};
        BringToFront(*frame);
        if (!mSelection.nodes.contains(id))
            Select({.nodes = {id}});
        details::call_handler(mOnNodeMenu, id, windowPosition);
    }

    void NodeEditor::HandleHover(Vec2 position)
    {
        const Vec2 canvas{GetContentTransform().ToInner(position)};
        const bool onMinimap{IsOverMinimap(position)};
        const auto pin{onMinimap ? std::nullopt : FindPinAt(canvas)};
        const bool covered{onMinimap || pin || FindFrameAt(canvas)};
        const auto point{covered ? std::nullopt : FindPointAt(canvas)};
        const auto link{covered ? std::nullopt : point ? std::optional{point->link} : FindLinkAt(canvas)};
        const auto edges{covered || link ? std::nullopt : FindGroupEdgesAt(canvas)};
        if (pin == mHoveredPin && link == mHoveredLink && point == mHoveredPoint && edges == mHoveredEdges)
            return;

        mHoveredPin = pin;
        mHoveredLink = link;
        mHoveredPoint = point;
        mHoveredEdges = edges;
        InvalidatePaint();
    }

    bool NodeEditor::HandleKey(const KeyPressed& event)
    {
        switch (event.key)
        {
            case Key::Escape:
                if (mGesture == Gesture::None)
                    return false;
                CancelGesture();
                return true;
            case Key::Delete:
            case Key::Backspace:
                DeleteSelection();
                return true;
            case Key::A:
                if (!event.shortcut)
                    return false;
                SelectAll();
                return true;
            case Key::Home:
                FrameNodes();
                return true;
            case Key::Left: HandlePan({details::kPanStep, 0.f}); return true;
            case Key::Right: HandlePan({-details::kPanStep, 0.f}); return true;
            case Key::Up: HandlePan({0.f, details::kPanStep}); return true;
            case Key::Down: HandlePan({0.f, -details::kPanStep}); return true;
            default:
                return false;
        }
    }

    bool NodeEditor::HandleScroll(Vec2 lines)
    {
        const auto pointer{GetContext()->GetMousePosition()};
        if (lines.y != 0.f && pointer)
        {
            const float zoom{mZoom * std::pow(details::kZoomStep, lines.y)};
            const Vec2  position{FromWindow(*pointer)};
            // What is below the map has nothing to do with the pointer.
            if (IsOverMinimap(position))
                SetZoom(zoom);
            else
                ZoomAt(position, zoom);
        }
        if (lines.x != 0.f)
            HandlePan({lines.x * details::kPanStep, 0.f});
        return true;
    }

    void NodeEditor::Reveal(const Rect& area, const Transition& transition)
    {
        const auto shift{[](float start, float length, float viewStart, float viewLength)
        {
            constexpr float kMargin{details::kViewMargin};
            if (start < viewStart + kMargin)
                return viewStart + kMargin - start;
            return std::min(0.f, std::max(viewStart + kMargin - start, viewStart + viewLength - kMargin - start - length));
        }};
        const auto& bounds{GetBounds()};
        const Vec2  delta{
            shift(area.x, area.width, bounds.x, bounds.width), shift(area.y, area.height, bounds.y, bounds.height)
        };
        if (delta != Vec2{})
            HandlePan(delta);
    }
}
