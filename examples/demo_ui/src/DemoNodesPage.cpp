#include "DemoUi.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <kxui/nodes/NodeEditorBuilder.h>

namespace demo
{
    namespace details
    {
        constexpr std::string_view kNumberType{"number"};
        constexpr std::string_view kColorType{"color"};

        constexpr kxui::Color kNumberColor{120, 190, 140};
        constexpr kxui::Color kColorColor{232, 190, 80};

        enum class NodeKind : uint8_t
        {
            Number,
            Color,
            Mix,
            Output
        };

        // The ids of the pins follow the one of their node, so it has to be a multiple of this.
        constexpr uint64_t kNodeStride{10};

        std::string_view to_string(NodeKind kind)
        {
            switch (kind)
            {
                case NodeKind::Number: return "Number";
                case NodeKind::Color: return "Color";
                case NodeKind::Mix: return "Mix";
                case NodeKind::Output: return "Output";
            }
            return "Unknown";
        }

        // Mixes colors with nodes. Shared by the handlers of the page, which end together with its widgets.
        class ColorGraph : public std::enable_shared_from_this<ColorGraph>
        {
        public:
            ColorGraph(kxui::Context& context, kxui::NodeEditor& editor) : mContext(context), mEditor(editor) {}

            uint64_t Add(NodeKind kind, kxui::Vec2 position, float number = 0.5f, kxui::Color color = {92, 140, 245})
            {
                const auto id{mNextId += kNodeStride};
                mNodes.emplace_back(id, kind, number, color);

                const auto pin{[id](uint64_t offset, std::string_view text, std::string_view type)
                {
                    return kxui::GraphPin{
                        .id = id + offset, .text = std::string{text}, .type = std::string{type},
                        .color = type == kNumberType ? kNumberColor : kColorColor
                    };
                }};
                kxui::GraphNode node{.id = id, .title = std::string{to_string(kind)}, .position = position};
                std::unique_ptr<kxui::Widget> content;
                switch (kind)
                {
                    case NodeKind::Number:
                        node.outputs = {pin(4, "Value", kNumberType)};
                        node.color = kxui::Color{46, 92, 66};
                        content = kxui::slider(0.f, 1.f).Value(number).Width(140.f).OnChange([this, id](float value)
                        {
                            Find(id)->number = value;
                            Refresh();
                        }).Build();
                        break;
                    case NodeKind::Color:
                        node.outputs = {pin(4, "Color", kColorType)};
                        node.color = kxui::Color{112, 88, 34};
                        content = kxui::color_picker(color).Size({160.f, 80.f}).OnChange([this, id](kxui::Color value)
                        {
                            Find(id)->color = value;
                            Refresh();
                        }).Build();
                        break;
                    case NodeKind::Mix:
                        node.inputs = {pin(1, "A", kColorType), pin(2, "B", kColorType), pin(3, "Amount", kNumberType)};
                        node.outputs = {pin(4, "Color", kColorType)};
                        node.color = kxui::Color{58, 74, 122};
                        break;
                    case NodeKind::Output:
                        node.inputs = {pin(1, "Color", kColorType)};
                        node.color = kxui::Color{104, 50, 70};
                        content = kxui::column().Bind(Find(id)->preview).MinWidth(140.f).Padding(32.f).Build();
                        break;
                }
                mEditor.AddNode(std::move(node), std::move(content));
                Refresh();
                return id;
            }

            void Remove(uint64_t id)
            {
                std::erase_if(mNodes, [id](const Node& node) { return node.id == id; });
                Refresh();
            }

            void Refresh()
            {
                for (const auto& node : mNodes)
                    if (auto* preview{node.preview.Get()})
                        preview->SetBackground(EvaluateColor(node.id + 1), 6.f);
            }

            // True when a link would make a node depend on itself.
            bool MakesCycle(uint64_t output, uint64_t input) const
            {
                const auto target{input / kNodeStride};
                std::vector pending{output / kNodeStride};
                std::set<uint64_t> visited;
                while (!pending.empty())
                {
                    const auto node{pending.back()};
                    pending.pop_back();
                    if (node == target)
                        return true;
                    if (!visited.insert(node).second)
                        continue;
                    for (const auto& link : mEditor.GetLinks())
                        if (link.to / kNodeStride == node)
                            pending.push_back(link.from / kNodeStride);
                }
                return false;
            }

            // Offers new nodes at a position in the window. With a pin, the new node is linked to it.
            void OpenAddMenu(kxui::Vec2 position, std::optional<uint64_t> pin = {})
            {
                std::vector<kxui::MenuItem> items;
                for (const auto kind : {NodeKind::Number, NodeKind::Color, NodeKind::Mix, NodeKind::Output})
                    items.push_back({.text = std::string{to_string(kind)}, .onSelect = [this, self = shared_from_this(), kind, position, pin]
                    {
                        const auto id{Add(kind, mEditor.ToCanvas(position))};
                        for (uint64_t other{id + 1}; pin && other <= id + 4; ++other)
                            if (mEditor.AddLink({.from = *pin, .to = other}))
                                break;
                        Refresh();
                    }});
                kxui::open_menu(mContext, mEditor, items, {.placement = kxui::PopupPlacement::Position, .position = position});
            }

            // For nodes and groups.
            void OpenSelectionMenu(kxui::Vec2 position)
            {
                kxui::open_menu(mContext, mEditor, {
                    {.text = "Group", .onSelect = [this, self = shared_from_this()] { mEditor.GroupSelection({.title = "Group"}); }},
                    {.text = "Delete", .onSelect = [this, self = shared_from_this()] { mEditor.DeleteSelection(); }, .shortcut = "Delete"}
                }, {.placement = kxui::PopupPlacement::Position, .position = position});
            }

        private:
            struct Node
            {
                uint64_t                      id{};
                NodeKind                      kind{};
                float                         number{};
                kxui::Color                   color;
                kxui::WidgetRef<kxui::Column> preview;
            };

            Node* Find(uint64_t id)
            {
                const auto found{std::ranges::find(mNodes, id, &Node::id)};
                return found != mNodes.end() ? &*found : nullptr;
            }

            // The node whose output is linked to an input.
            Node* FindSource(uint64_t input)
            {
                const auto links{mEditor.GetLinks()};
                const auto found{std::ranges::find(links, input, &kxui::GraphLink::to)};
                return found != links.end() ? Find(found->from / kNodeStride * kNodeStride) : nullptr;
            }

            kxui::Color EvaluateColor(uint64_t input)
            {
                const auto* source{FindSource(input)};
                if (!source)
                    return {0, 0, 0};
                if (source->kind == NodeKind::Color)
                    return source->color;

                const auto* amount{FindSource(source->id + 3)};
                return kxui::mix(EvaluateColor(source->id + 1), EvaluateColor(source->id + 2), amount ? amount->number : 0.5f);
            }

            kxui::Context&    mContext;
            kxui::NodeEditor& mEditor;
            std::vector<Node> mNodes;
            uint64_t          mNextId{};
        };
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildNodesPage()
    {
        using details::NodeKind;

        kxui::NodeEditor* editor{};
        auto              canvas{kxui::node_editor().Bind(editor).Height(0.f).Grow()};
        const auto        graph{std::make_shared<details::ColorGraph>(mContext, *editor)};

        const auto red{graph->Add(NodeKind::Color, {0.f, 0.f}, 0.f, {222, 88, 88})};
        const auto blue{graph->Add(NodeKind::Color, {0.f, 180.f}, 0.f, {92, 140, 245})};
        const auto amount{graph->Add(NodeKind::Number, {0.f, 360.f}, 0.35f)};
        const auto mix{graph->Add(NodeKind::Mix, {270.f, 170.f})};
        const auto output{graph->Add(NodeKind::Output, {470.f, 170.f})};
        // Leads the link below the other nodes.
        const auto spare{graph->Add(NodeKind::Mix, {470.f, 330.f})};
        canvas.Link(red + 4, mix + 1).Link(blue + 4, mix + 2).Link(amount + 4, mix + 3).Link(mix + 4, output + 1);
        if (const auto detour{editor->AddLink({.from = amount + 4, .to = spare + 3})})
            editor->SetLinkPoints(*detour, {{300.f, 490.f}, {420.f, 490.f}});
        graph->Refresh();

        canvas
            .Group({.title = "Colors", .area = {-20.f, -50.f, 224.f, 390.f}, .color = kxui::Color{150, 116, 40}})
            .Group({
                .title = "Comment", .area = {270.f, 0.f, 340.f, 120.f},
                .text = "Drag the title of a group to move everything inside of it, and its edges to resize it."
            })
            .FrameNodes()
            .LinkRule([graph](const kxui::GraphPin& from, const kxui::GraphPin& to) { return !graph->MakesCycle(from.id, to.id); })
            .OnLink([graph](const kxui::GraphLink&) { graph->Refresh(); })
            .OnUnlink([graph](const kxui::GraphLink&) { graph->Refresh(); })
            .OnNodeRemoved([graph](uint64_t id) { graph->Remove(id); })
            .OnNodeMenu([graph](uint64_t, kxui::Vec2 position) { graph->OpenSelectionMenu(position); })
            .OnGroupMenu([graph](uint64_t, kxui::Vec2 position) { graph->OpenSelectionMenu(position); })
            .OnCanvasMenu([graph](kxui::Vec2 position) { graph->OpenAddMenu(position); })
            .OnLinkDropped([graph](uint64_t pin, kxui::Vec2 position) { graph->OpenAddMenu(position, pin); });

        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(kxui::label("Drag from one pin to another to link them. Right click adds nodes, and so does a link that ends "
                               "on the empty canvas. Double click a link to bend it. The wheel zooms, the middle button moves the "
                               "canvas and Home shows everything.").FontSize(14.f).TextColor({128, 136, 156}))
            .Child(std::move(canvas))
            .Build();
    }
}
