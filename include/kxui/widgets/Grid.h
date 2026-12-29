#pragma once

#include <cstddef>
#include <vector>

#include "kxui/widgets/LinearLayout.h"

namespace kxui
{
    // Places its children in rows, from left to right and top to bottom. Every child fills the width of its column.
    class Grid : public Container
    {
    public:
        // One entry per column. Zero makes the column as wide as its widest child, anything else is its share of the
        // width that remains.
        explicit Grid(std::vector<float> columns);
        // As many equal columns as fit, each at least this wide.
        explicit Grid(float minColumnWidth);

        // Distance between columns and between rows.
        void SetSpacing(Vec2 spacing);
        // Placement of children that are lower than their row.
        void SetAlign(Align align);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;

    private:
        void               FitColumns(float width, size_t childCount);
        // The width of every column when the grid gets this much, without padding.
        std::vector<float> GetColumnWidths(float width) const;

        std::vector<float> mColumns;
        // Zero when the columns are given explicitly.
        float              mMinColumnWidth;
        Vec2               mSpacing;
        Align              mAlign;

        // Widest child of each column and highest child of each row.
        std::vector<float> mContentWidths;
        std::vector<float> mRowHeights;
    };
}
