#pragma once

#include <optional>
#include <vector>

#include "kxui/widgets/Table.h"

namespace kxui::details
{
    // The columns, the order and the selection of a Table. A row is an index of the host and a position counts the rows as
    // they are shown.
    class TableModel
    {
    public:
        TableModel(std::vector<TableColumn> columns, size_t rowCount);

        const std::vector<TableColumn>& GetColumns() const;
        // Width that the columns need before any of them grows.
        float                           GetMinWidth() const;
        // Divides the available width between the columns.
        void                            LayoutColumns(float width);
        float                           GetColumnWidth(size_t column) const;
        void                            SetColumnWidth(size_t column, float width);
        // Fixes the widths of the columns up to this one, so that its edge can follow the pointer.
        void                            FreezeColumns(size_t last);

        size_t GetRowCount() const;
        void   SetRowCount(size_t count);
        size_t ToRow(size_t position) const;
        size_t ToPosition(size_t row) const;

        const std::optional<TableSort>& GetSort() const;
        void                            SetSort(std::optional<TableSort> sort);
        // Ascending, descending, then unsorted.
        void                            CycleSort(size_t column);
        void                            Sort();

        RowSelection          GetSelectionMode() const;
        void                  SetSelectionMode(RowSelection mode);
        bool                  IsSelected(size_t row) const;
        std::vector<size_t>   GetSelectedRows() const;
        void                  SetSelectedRows(const std::vector<size_t>& rows);
        // The row that the arrow keys start from.
        std::optional<size_t> GetCurrentRow() const;

        // These return whether the selection changed. Toggle keeps the other rows. Extend selects everything between the
        // last row that was selected without it and this one.
        bool Select(size_t position, bool toggle, bool extend);
        bool SelectAll();
        bool ClearSelection();

    private:
        bool Replace(std::vector<bool> selected);

        std::vector<TableColumn> mColumns;
        // As of the last layout.
        std::vector<float>       mWidths;
        size_t                   mRowCount;
        // The row at each position. Empty while unsorted.
        std::vector<size_t>      mOrder;
        std::optional<TableSort> mSort;
        RowSelection             mMode;
        std::vector<bool>        mSelected;
        std::optional<size_t>    mAnchor;
        std::optional<size_t>    mCurrent;
    };
}
