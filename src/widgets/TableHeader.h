#pragma once

#include <functional>
#include <vector>

#include "kxui/widgets/Table.h"

namespace kxui::details
{
    class TableModel;

    // The titles of a Table with the handles for resizing the columns.
    class TableHeader : public Widget
    {
    public:
        // The function that draws the titles belongs to the table and can change.
        TableHeader(TableModel& model, const Table::TitlePaintFunction& paintTitle, std::function<void(size_t)> onSort);

        bool                                     IsOpaque() const override;
        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        // Places the columns, whose left edge is outside of the bounds while the table is scrolled horizontally.
        void ArrangeAt(const Rect& bounds, float columnsStart);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;

    private:
        TableModel&                          mModel;
        // A title for every column, then a handle for every column. Handles of fixed columns are hidden.
        std::vector<std::unique_ptr<Widget>> mChildren;
        float                                mColumnsStart;
    };
}
