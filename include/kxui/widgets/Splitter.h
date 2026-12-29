#pragma once

#include <vector>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    // Two areas with a bar between them that the user can drag.
    class Splitter : public Widget
    {
    public:
        enum class Direction : uint8_t
        {
            Horizontal,
            Vertical
        };

        Splitter(Direction direction, std::unique_ptr<Widget> first, std::unique_ptr<Widget> second);

        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        float GetRatio() const;
        // Share of the space that the first area takes, between 0 and 1.
        void  SetRatio(float ratio);
        void  SetMinSize(float size);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;

    private:
        float GetFirstSize(float available) const;

        // The first area, the second area and the handle.
        std::vector<std::unique_ptr<Widget>> mChildren;
        Direction                            mDirection;
        float                                mRatio;
        float                                mMinSize;
    };
}
