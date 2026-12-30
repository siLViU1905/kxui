#pragma once

#include <vector>

#include "kxui/widgets/ListView.h"

namespace kxui::details
{
    // The content of the ScrollView inside a ListView or a Table.
    class VirtualRows : public Widget
    {
    public:
        VirtualRows(size_t count, float rowHeight, ListView::BuildRow buildRow);

        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        size_t GetCount() const;
        void   SetCount(size_t count);
        float  GetRowHeight() const;
        void   Refresh();

    protected:
        // Does not request a layout, so that it can be called while measuring.
        void   SetRowHeight(float height);
        // The index of the first child.
        size_t GetFirst() const;

        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;

    private:
        void ShowRange(size_t first, size_t last);

        std::vector<std::unique_ptr<Widget>> mRows;
        size_t                               mFirst;
        size_t                               mCount;
        float                                mRowHeight;
        ListView::BuildRow                   mBuildRow;
    };
}
