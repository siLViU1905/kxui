#pragma once

#include <memory>
#include <utility>

#include "kxui/Builders.h"
#include "kxui/nodes/NodeEditor.h"

namespace kxui
{
    class NodeEditorBuilder : public WidgetBuilder<NodeEditor>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self>
        Self&& Node(this Self&& self, GraphNode node)
        {
            self.mWidget->AddNode(std::move(node));
            return std::forward<Self>(self);
        }

        template<typename Self, BuildsWidget Builder>
        Self&& Node(this Self&& self, GraphNode node, Builder content)
        {
            self.mWidget->AddNode(std::move(node), content.Build());
            return std::forward<Self>(self);
        }

        // Links an output pin to an input pin. Both nodes have to be added before.
        template<typename Self>
        Self&& Link(this Self&& self, uint64_t from, uint64_t to)
        {
            self.mWidget->AddLink({.from = from, .to = to});
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Group(this Self&& self, GraphGroup group)
        {
            self.mWidget->AddGroup(std::move(group));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Height(this Self&& self, float height)
        {
            self.mWidget->SetHeight(height);
            return std::forward<Self>(self);
        }

        // See NodeEditor::FrameNodes.
        template<typename Self>
        Self&& FrameNodes(this Self&& self)
        {
            self.mWidget->FrameNodes();
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Minimap(this Self&& self, bool visible = true)
        {
            self.mWidget->SetMinimapVisible(visible);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& LinkRule(this Self&& self, std::function<bool(const GraphPin& output, const GraphPin& input)> rule)
        {
            self.mWidget->SetLinkRule(std::move(rule));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnLink(this Self&& self, NodeEditor::OnLink onLink)
        {
            self.mWidget->SetOnLink(std::move(onLink));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnUnlink(this Self&& self, NodeEditor::OnLink onUnlink)
        {
            self.mWidget->SetOnUnlink(std::move(onUnlink));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnLinkChanged(this Self&& self, NodeEditor::OnLink onLinkChanged)
        {
            self.mWidget->SetOnLinkChanged(std::move(onLinkChanged));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnNodeRemoved(this Self&& self, NodeEditor::OnNode onNodeRemoved)
        {
            self.mWidget->SetOnNodeRemoved(std::move(onNodeRemoved));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnNodeMoved(this Self&& self, NodeEditor::OnNode onNodeMoved)
        {
            self.mWidget->SetOnNodeMoved(std::move(onNodeMoved));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnGroupChanged(this Self&& self, NodeEditor::OnNode onGroupChanged)
        {
            self.mWidget->SetOnGroupChanged(std::move(onGroupChanged));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnGroupRemoved(this Self&& self, NodeEditor::OnNode onGroupRemoved)
        {
            self.mWidget->SetOnGroupRemoved(std::move(onGroupRemoved));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnGroupMenu(this Self&& self, NodeEditor::OnNodeMenu onGroupMenu)
        {
            self.mWidget->SetOnGroupMenu(std::move(onGroupMenu));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnSelectionChange(this Self&& self, std::function<void()> onSelectionChange)
        {
            self.mWidget->SetOnSelectionChange(std::move(onSelectionChange));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnNodeMenu(this Self&& self, NodeEditor::OnNodeMenu onNodeMenu)
        {
            self.mWidget->SetOnNodeMenu(std::move(onNodeMenu));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnCanvasMenu(this Self&& self, NodeEditor::OnCanvasMenu onCanvasMenu)
        {
            self.mWidget->SetOnCanvasMenu(std::move(onCanvasMenu));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnLinkDropped(this Self&& self, NodeEditor::OnNodeMenu onLinkDropped)
        {
            self.mWidget->SetOnLinkDropped(std::move(onLinkDropped));
            return std::forward<Self>(self);
        }
    };

    inline NodeEditorBuilder node_editor()
    {
        return NodeEditorBuilder{std::in_place};
    }
}
