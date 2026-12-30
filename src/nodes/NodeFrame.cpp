#include "NodeFrame.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace kxui::details
{
    NodeFrame::NodeFrame(GraphNode node, std::unique_ptr<Widget> content, GetPinState getPinState)
        : mNode(std::move(node)), mGetPinState(std::move(getPinState)), mLineHeight(0.f), mSelected(false)
    {
        if (!content)
            return;

        Adopt(*content);
        mContent.push_back(std::move(content));
    }

    std::span<const std::unique_ptr<Widget>> NodeFrame::GetChildren() const
    {
        return mContent;
    }

    const GraphNode& NodeFrame::GetNode() const
    {
        return mNode;
    }

    void NodeFrame::SetPosition(Vec2 position)
    {
        mNode.position = position;
        if (IsArranged())
            Arrange({position.x, position.y, GetBounds().width, GetBounds().height});
        InvalidatePaint();
    }

    void NodeFrame::SetSelected(bool selected)
    {
        if (std::exchange(mSelected, selected) != selected)
            InvalidatePaint();
    }

    const GraphPin* NodeFrame::FindPin(uint64_t id) const
    {
        for (const auto* pins : {&mNode.inputs, &mNode.outputs})
            if (const auto found{std::ranges::find(*pins, id, &GraphPin::id)}; found != pins->end())
                return &*found;
        return nullptr;
    }

    bool NodeFrame::IsOutput(uint64_t pin) const
    {
        return std::ranges::contains(mNode.outputs, pin, &GraphPin::id);
    }

    Vec2 NodeFrame::GetPinPosition(uint64_t id) const
    {
        const bool  output{IsOutput(id)};
        const auto& pins{output ? mNode.outputs : mNode.inputs};
        return GetPinPosition(output, static_cast<size_t>(std::ranges::find(pins, id, &GraphPin::id) - pins.begin()));
    }

    Vec2 NodeFrame::GetPinPosition(bool output, size_t row) const
    {
        const auto& bounds{GetBounds()};
        const float title{mLineHeight + 2.f * mStyle.titlePadding};
        return {
            output ? bounds.x + bounds.width : bounds.x,
            bounds.y + title + mStyle.sectionGap + static_cast<float>(row) * (mLineHeight + mStyle.pinSpacing) + mLineHeight / 2.f
        };
    }

    std::optional<uint64_t> NodeFrame::FindPinAt(Vec2 position, float distance) const
    {
        std::optional<uint64_t> closest;
        for (const bool output : {false, true})
        {
            const auto& pins{output ? mNode.outputs : mNode.inputs};
            for (size_t i{}; i < pins.size(); ++i)
            {
                const Vec2  delta{GetPinPosition(output, i) - position};
                const float length{std::hypot(delta.x, delta.y)};
                if (length > distance)
                    continue;
                distance = length;
                closest = pins[i].id;
            }
        }
        return closest;
    }

    Vec2 NodeFrame::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        mStyle = layout.GetTheme().modules.Get<NodeStyle>();
        const float fontSize{layout.GetTheme().fontSize};
        const Vec2  title{layout.MeasureText(mNode.title, fontSize)};
        mLineHeight = layout.MeasureText("", fontSize).y;

        float width{std::max(mStyle.minWidth, title.x + 2.f * mStyle.padding)};
        float height{mLineHeight + 2.f * mStyle.titlePadding};

        const size_t rows{std::max(mNode.inputs.size(), mNode.outputs.size())};
        mOutputWidths.clear();
        for (size_t i{}; i < rows; ++i)
        {
            const float input{i < mNode.inputs.size() ? layout.MeasureText(mNode.inputs[i].text, fontSize).x : 0.f};
            const float output{i < mNode.outputs.size() ? layout.MeasureText(mNode.outputs[i].text, fontSize).x : 0.f};
            const float gap{input > 0.f && output > 0.f ? mStyle.pinColumnGap : 0.f};
            width = std::max(width, input + gap + output + 2.f * mStyle.padding);
            mOutputWidths.push_back(output);
        }
        if (rows > 0)
            height += mStyle.sectionGap + static_cast<float>(rows) * (mLineHeight + mStyle.pinSpacing) - mStyle.pinSpacing;

        if (!mContent.empty())
        {
            const Vec2 content{mContent.front()->Measure(layout, mStyle.maxContentWidth)};
            width = std::max(width, content.x + 2.f * mStyle.padding);
            height += mStyle.sectionGap + content.y;
        }
        return {width, height + mStyle.sectionGap};
    }

    void NodeFrame::ArrangeContent(const Rect& bounds)
    {
        if (mContent.empty())
            return;

        const float height{mContent.front()->GetDesiredSize().y};
        mContent.front()->Arrange({
            bounds.x + mStyle.padding, bounds.y + bounds.height - mStyle.sectionGap - height,
            bounds.width - 2.f * mStyle.padding, height
        });
    }

    void NodeFrame::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        const float border{mSelected ? mStyle.selectedBorderWidth : mStyle.borderWidth};
        const Rect  title{bounds.x, bounds.y, bounds.width, mLineHeight + 2.f * mStyle.titlePadding};
        const Color titleColor{mNode.color.value_or(mStyle.title.value_or(theme.button))};
        const Color borderColor{
            mSelected ? mStyle.selectedBorder.value_or(theme.accent) : mStyle.border.value_or(theme.popupBorder)
        };

        painter.FillRect(bounds.Inset(Edges::all(-border)), borderColor, mStyle.radius + border);
        painter.FillRect(bounds, mStyle.background.value_or(theme.popup), mStyle.radius);
        painter.FillRect(title, titleColor, {mStyle.radius, mStyle.radius, 0.f, 0.f});
        painter.DrawString({title.x + mStyle.padding, title.y + mStyle.titlePadding}, mNode.title, theme.fontSize, theme.text);

        PaintPins(painter, false);
        PaintPins(painter, true);
        if (!mContent.empty())
            mContent.front()->Paint(painter);
    }

    void NodeFrame::PaintPins(Painter& painter, bool output) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& pins{output ? mNode.outputs : mNode.inputs};
        for (size_t i{}; i < pins.size(); ++i)
        {
            const auto& pin{pins[i]};
            const auto  state{mGetPinState(pin.id)};
            const Vec2  center{GetPinPosition(output, i)};
            const Color color{pin.color.value_or(mStyle.pin.value_or(theme.accent))};
            const float radius{mStyle.pinRadius + (state.highlighted ? mStyle.pinHoverGrowth : 0.f)};

            // Covers the edge of the node, which must not shine through a faded pin.
            painter.FillCircle(center, radius + 1.f, mStyle.background.value_or(theme.popup));
            painter.PushLayer({}, state.dimmed ? mStyle.dimmedOpacity : 1.f);
            if (state.linked || state.highlighted)
                painter.FillCircle(center, radius, color);
            else
                painter.DrawCircle(center, radius - mStyle.pinStroke / 2.f, mStyle.pinStroke, color);

            const float x{output ? center.x - mStyle.padding - mOutputWidths[i] : center.x + mStyle.padding};
            painter.DrawString({x, center.y - mLineHeight / 2.f}, pin.text, theme.fontSize, theme.text);
            painter.PopLayer();
        }
    }
}
