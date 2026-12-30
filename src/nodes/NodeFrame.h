#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "kxui/nodes/NodeGraph.h"
#include "kxui/nodes/NodeStyle.h"
#include "kxui/widgets/Widget.h"

namespace kxui::details
{
    struct PinState
    {
        bool linked{};
        // Under the pointer, or a possible end of the dragged link.
        bool highlighted{};
        // Cannot take the dragged link.
        bool dimmed{};
    };

    // Shows a node of a NodeEditor, which handles all input except for the one of the content. Its bounds are on the canvas.
    class NodeFrame : public Widget
    {
    public:
        using GetPinState = std::function<PinState(uint64_t)>;

        NodeFrame(GraphNode node, std::unique_ptr<Widget> content, GetPinState getPinState);

        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        const GraphNode& GetNode() const;
        void             SetPosition(Vec2 position);
        void             SetSelected(bool selected);

        const GraphPin* FindPin(uint64_t id) const;
        bool            IsOutput(uint64_t pin) const;
        // On the canvas.
        Vec2            GetPinPosition(uint64_t id) const;
        // The closest pin within a distance.
        std::optional<uint64_t> FindPinAt(Vec2 position, float distance) const;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;

    private:
        Vec2 GetPinPosition(bool output, size_t row) const;
        void PaintPins(Painter& painter, bool output) const;

        GraphNode   mNode;
        GetPinState mGetPinState;
        // Empty or a single widget.
        std::vector<std::unique_ptr<Widget>> mContent;
        std::vector<float>                   mOutputWidths;
        // Of the last layout, because the positions of the pins have to match it.
        NodeStyle                            mStyle;
        float                                mLineHeight;
        bool                                 mSelected;
    };
}
