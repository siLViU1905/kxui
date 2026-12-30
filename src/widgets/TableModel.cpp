#include "TableModel.h"

#include <algorithm>
#include <numeric>
#include <utility>

namespace kxui::details
{
    TableModel::TableModel(std::vector<TableColumn> columns, size_t rowCount) : mColumns(std::move(columns)),
                                                                                mRowCount(rowCount),
                                                                                mMode(RowSelection::Multiple),
                                                                                mSelected(rowCount)
    {
        LayoutColumns(0.f);
    }

    const std::vector<TableColumn>& TableModel::GetColumns() const
    {
        return mColumns;
    }

    float TableModel::GetMinWidth() const
    {
        float width{};
        for (const auto& column : mColumns)
            width += std::max(column.minWidth, column.width);
        return width;
    }

    void TableModel::LayoutColumns(float width)
    {
        float grow{};
        for (const auto& column : mColumns)
            grow += column.grow;
        const float free{std::max(0.f, width - GetMinWidth())};

        mWidths.clear();
        for (const auto& column : mColumns)
            mWidths.push_back(std::max(column.minWidth, column.width) + (grow > 0.f ? free * column.grow / grow : 0.f));
    }

    float TableModel::GetColumnWidth(size_t column) const
    {
        return column < mWidths.size() ? mWidths[column] : 0.f;
    }

    void TableModel::SetColumnWidth(size_t column, float width)
    {
        if (column >= mColumns.size())
            return;

        mColumns[column].width = std::max(mColumns[column].minWidth, width);
        mColumns[column].grow = 0.f;
        mWidths[column] = mColumns[column].width;
    }

    void TableModel::FreezeColumns(size_t last)
    {
        for (size_t i{}; i <= last; ++i)
            SetColumnWidth(i, mWidths[i]);
    }

    size_t TableModel::GetRowCount() const
    {
        return mRowCount;
    }

    void TableModel::SetRowCount(size_t count)
    {
        mRowCount = count;
        mSelected.resize(count);
        for (auto* row : {&mAnchor, &mCurrent})
            if (*row && **row >= count)
                row->reset();
        Sort();
    }

    size_t TableModel::ToRow(size_t position) const
    {
        return mOrder.empty() ? position : mOrder[position];
    }

    size_t TableModel::ToPosition(size_t row) const
    {
        return mOrder.empty() ? row : static_cast<size_t>(std::ranges::find(mOrder, row) - mOrder.begin());
    }

    const std::optional<TableSort>& TableModel::GetSort() const
    {
        return mSort;
    }

    void TableModel::SetSort(std::optional<TableSort> sort)
    {
        const bool valid{sort && sort->column < mColumns.size() && mColumns[sort->column].less};
        mSort = valid ? sort : std::nullopt;
        Sort();
    }

    void TableModel::CycleSort(size_t column)
    {
        if (!mSort || mSort->column != column)
            SetSort(TableSort{column});
        else if (!mSort->descending)
            SetSort(TableSort{column, true});
        else
            SetSort(std::nullopt);
    }

    void TableModel::Sort()
    {
        mOrder.clear();
        if (!mSort)
            return;

        mOrder.resize(mRowCount);
        std::iota(mOrder.begin(), mOrder.end(), size_t{});
        const auto& less{mColumns[mSort->column].less};
        // Swapping the arguments instead of reversing the result keeps the order of equal rows.
        if (mSort->descending)
            std::ranges::stable_sort(mOrder, [&less](size_t first, size_t second) { return less(second, first); });
        else
            std::ranges::stable_sort(mOrder, [&less](size_t first, size_t second) { return less(first, second); });
    }

    RowSelection TableModel::GetSelectionMode() const
    {
        return mMode;
    }

    void TableModel::SetSelectionMode(RowSelection mode)
    {
        mMode = mode;
        SetSelectedRows({});
    }

    bool TableModel::IsSelected(size_t row) const
    {
        return row < mSelected.size() && mSelected[row];
    }

    std::vector<size_t> TableModel::GetSelectedRows() const
    {
        std::vector<size_t> rows;
        for (size_t position{}; position < mRowCount; ++position)
            if (const auto row{ToRow(position)}; mSelected[row])
                rows.push_back(row);
        return rows;
    }

    void TableModel::SetSelectedRows(const std::vector<size_t>& rows)
    {
        mSelected.assign(mRowCount, false);
        mAnchor.reset();
        mCurrent.reset();
        for (const auto row : rows)
        {
            if (mMode == RowSelection::None || row >= mRowCount)
                continue;
            // Only the last one stays when a single row can be selected.
            if (mMode == RowSelection::Single && mCurrent)
                mSelected[*mCurrent] = false;
            mSelected[row] = true;
            mAnchor = mCurrent = row;
        }
    }

    std::optional<size_t> TableModel::GetCurrentRow() const
    {
        return mCurrent;
    }

    bool TableModel::Select(size_t position, bool toggle, bool extend)
    {
        if (mMode == RowSelection::None)
            return false;

        const auto row{ToRow(position)};
        const bool multiple{mMode == RowSelection::Multiple};
        mCurrent = row;
        auto selected{multiple && toggle ? mSelected : std::vector<bool>(mRowCount)};
        if (multiple && extend && mAnchor)
        {
            const auto [first, last]{std::minmax({ToPosition(*mAnchor), position})};
            for (size_t i{first}; i <= last; ++i)
                selected[ToRow(i)] = true;
            return Replace(std::move(selected));
        }

        mAnchor = row;
        selected[row] = !(toggle && mSelected[row]);
        return Replace(std::move(selected));
    }

    bool TableModel::SelectAll()
    {
        return mMode == RowSelection::Multiple && Replace(std::vector<bool>(mRowCount, true));
    }

    bool TableModel::ClearSelection()
    {
        return Replace(std::vector<bool>(mRowCount));
    }

    bool TableModel::Replace(std::vector<bool> selected)
    {
        if (mSelected == selected)
            return false;

        mSelected = std::move(selected);
        return true;
    }
}
