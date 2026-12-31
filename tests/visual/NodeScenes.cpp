#include <kxui/nodes/NodeEditorBuilder.h>

#include "VisualTest.h"

namespace visual
{
    TEST_F(VisualTest, Nodes)
    {
        const auto makeNode{[](uint64_t id, kxui::Vec2 position)
        {
            return kxui::GraphNode{
                .id = id, .title = "Node", .position = position, .inputs = {{.id = id * 10 + 1, .text = "In"}},
                .outputs = {{.id = id * 10 + 2, .text = "Out"}}
            };
        }};
        kxui::NodeEditor* editor{};
        Show(kxui::node_editor()
            .Bind(editor)
            .Height(360.f)
            .Node(makeNode(1, {30.f, 50.f}))
            .Node(makeNode(2, {250.f, 50.f}), kxui::slider(0.f, 1.f).Value(0.5f).Width(100.f))
            .Node(makeNode(3, {60.f, 240.f}))
            .Link(12, 21)
            .Link(22, 31)
            .Group({.title = "Group", .area = {10.f, 10.f, 180.f, 130.f}, .color = kxui::Color{150, 116, 40}})
            .Group({.title = "Comment", .area = {210.f, 190.f, 150.f, 90.f}, .text = "Explains the graph"})
            .Minimap());
        editor->SetLinkPoints(editor->GetLinks()[1].id, {{400.f, 170.f}, {40.f, 180.f}});
        editor->SetSelection({.nodes = {2}, .links = {editor->GetLinks()[1].id}});
        Check("nodes");
    }
}
