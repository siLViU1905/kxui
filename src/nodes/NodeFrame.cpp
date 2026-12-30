#include "NodeFrame.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace kxui::details
{
    constexpr float kMinWidth{120.f};
    constexpr float kMaxContentWidth{320.f};
    constexpr float kFramePadding{12.f};
    constexpr float kTitlePadding{6.f};
    constexpr float kPinSpacing{4.f};
    constexpr float kPinColumnGap{24.f};
    constexpr float kSectionGap{8.f};
    constexpr float kPinRadius{5.f};
    constexpr float kFrameRadius{8.f};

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
        const float title{mLineHeight + 2.f * kTitlePadding};
        return {
            output ? bounds.x + bounds.width : bounds.x,
            bounds.y + title + kSectionGap + static_cast<float>(row) * (mLineHeight + kPinSpacing) + mLineHeight / 2.f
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
        const float fontSize{layout.GetTheme().fontSize};
        const Vec2  title{layout.MeasureText(mNode.title, fontSize)};
        mLineHeight = layout.MeasureText("", fontSize).y;

        float width{std::max(kMinWidth, title.x + 2.f * kFramePadding)};
        float height{mLineHeight + 2.f * kTitlePadding};

        const size_t rows{std::max(mNode.inputs.size(), mNode.outputs.size())};
        mOutputWidths.clear();
        for (size_t i{}; i < rows; ++i)
        {
            const float input{i < mNode.inputs.size() ? layout.MeasureText(mNode.inputs[i].text, fontSize).x : 0.f};
            const float output{i < mNode.outputs.size() ? layout.MeasureText(mNode.outputs[i].text, fontSize).x : 0.f};
            const float gap{input > 0.f && output > 0.f ? kPinColumnGap : 0.f};
            width = std::max(width, input + gap + output + 2.f * kFramePadding);
            mOutputWidths.push_back(output);
        }
        if (rows > 0)
            height += kSectionGap + static_cast<float>(rows) * (mLineHeight + kPinSpacing) - kPinSpacing;

        if (!mContent.empty())
        {
            const Vec2 content{mContent.front()->Measure(layout, kMaxContentWidth)};
            width = std::max(width, content.x + 2.f * kFramePadding);
            height += kSectionGap + content.y;
        }
        return {width, height + kSectionGap};
    }

    void NodeFrame::ArrangeContent(const Rect& bounds)
    {
        if (mContent.empty())
            return;

        const float height{mContent.front()->GetDesiredSize().y};
        mContent.front()->Arrange({
            bounds.x + kFramePadding, bounds.y + bounds.height - kSectionGap - height, bounds.width - 2.f * kFramePadding, height
        });
    }

    void NodeFrame::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        const float border{mSelected ? 2.f : 1.f};
        const Rect  title{bounds.x, bounds.y, bounds.width, mLineHeight + 2.f * kTitlePadding};
        const Color titleColor{mNode.color.value_or(theme.button)};

        painter.FillRect(bounds.Inset(Edges::all(-border)), mSelected ? theme.accent : theme.popupBorder, kFrameRadius + border);
        painter.FillRect(bounds, theme.popup, kFrameRadius);
        painter.FillRect(title, titleColor, kFrameRadius);
        // Only the upper corners are round.
        painter.FillRect(title.Inset({0.f, title.height / 2.f, 0.f, 0.f}), titleColor);
        painter.DrawString({title.x + kFramePadding, title.y + kTitlePadding}, mNode.title, theme.fontSize, theme.text);

        PaintPins(painter, false);
        PaintPins(painter, true);
        if (!mContent.empty())
            mContent.front()->Paint(painter);
    }

    void NodeFrame::PaintPins(Painter& painter, bool output) const
    {
        constexpr float kStroke{2.f};
        constexpr float kHighlight{2.f};
        constexpr float kDimmedOpacity{0.3f};

        const auto& theme{painter.GetTheme()};
        const auto& pins{output ? mNode.outputs : mNode.inputs};
        for (size_t i{}; i < pins.size(); ++i)
        {
            const auto& pin{pins[i]};
            const auto  state{mGetPinState(pin.id)};
            const Vec2  center{GetPinPosition(output, i)};
            const Color color{pin.color.value_or(theme.accent)};
            const float radius{kPinRadius + (state.highlighted ? kHighlight : 0.f)};

            // Covers the edge of the node, which must not shine through a faded pin.
            painter.FillCircle(center, radius + 1.f, theme.popup);
            painter.PushLayer({}, state.dimmed ? kDimmedOpacity : 1.f);
            if (state.linked || state.highlighted)
                painter.FillCircle(center, radius, color);
            else
                painter.DrawCircle(center, radius - kStroke / 2.f, kStroke, color);

            const float x{output ? center.x - kFramePadding - mOutputWidths[i] : center.x + kFramePadding};
            painter.DrawString({x, center.y - mLineHeight / 2.f}, pin.text, theme.fontSize, theme.text);
            painter.PopLayer();
        }
    }
}
