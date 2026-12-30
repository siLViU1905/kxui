#include "kxui/widgets/Table.h"

#include <algorithm>
#include <utility>

#include "TableBody.h"
#include "TableHeader.h"
#include "TableModel.h"
#include "kxui/widgets/ScrollView.h"

namespace kxui
{
    Table::Table(std::vector<TableColumn> columns, size_t rowCount, BuildCell buildCell)
        : mModel(std::make_unique<details::TableModel>(std::move(columns), rowCount)),
          mBuildCell(std::move(buildCell)),
          mHeight(240.f)
    {
        auto header{std::make_unique<details::TableHeader>(*mModel, mPaintTitle, [this](size_t column) { SortByUser(column); })};
        // The titles follow the rows, which also move without a layout while they scroll.
        auto body{std::make_unique<details::TableBody>(*mModel, mBuildCell, mPaintRow, [this]
        {
            const auto& bounds{GetBounds()};
            mHeader->ArrangeAt({bounds.x, bounds.y, bounds.width, mHeader->GetDesiredSize().y}, mBody->GetBounds().x);
        })};
        mHeader = header.get();
        mBody = body.get();
        auto view{std::make_unique<ScrollView>(std::move(body))};
        mView = view.get();
        mView->SetHorizontalScrolling(true);

        mChildren.push_back(std::move(header));
        mChildren.push_back(std::move(view));
        for (const auto& child : mChildren)
            Adopt(*child);
    }

    Table::~Table() = default;

    Widget* Table::FindFocusTarget()
    {
        auto* rows{mView->FindFocusTarget()};
        return rows ? rows : Widget::FindFocusTarget();
    }

    bool Table::IsOpaque() const
    {
        return true;
    }

    std::span<const std::unique_ptr<Widget>> Table::GetChildren() const
    {
        return mChildren;
    }

    size_t Table::GetRowCount() const
    {
        return mModel->GetRowCount();
    }

    void Table::SetRowCount(size_t count)
    {
        mModel->SetRowCount(count);
        mBody->SetCount(count);
        mBody->Refresh();
    }

    void Table::Refresh()
    {
        mModel->Sort();
        mBody->Refresh();
    }

    void Table::ScrollToRow(size_t row, const Transition& transition)
    {
        mPendingScroll = {row, transition};
        InvalidateLayout();
    }

    void Table::SetHeight(float height)
    {
        mHeight = height;
        InvalidateLayout();
    }

    void Table::SetRowHeight(std::optional<float> height)
    {
        mBody->SetFixedRowHeight(height);
    }

    float Table::GetColumnWidth(size_t column) const
    {
        return mModel->GetColumnWidth(column);
    }

    void Table::SetColumnWidth(size_t column, float width)
    {
        mModel->SetColumnWidth(column, width);
        InvalidateLayout();
    }

    const std::optional<TableSort>& Table::GetSort() const
    {
        return mModel->GetSort();
    }

    void Table::SetSort(std::optional<TableSort> sort)
    {
        mModel->SetSort(sort);
        mBody->Refresh();
    }

    void Table::SetOnSort(OnSort onSort)
    {
        mOnSort = std::move(onSort);
    }

    void Table::SetSelectionMode(RowSelection mode)
    {
        mModel->SetSelectionMode(mode);
        InvalidatePaint();
    }

    bool Table::IsSelected(size_t row) const
    {
        return mModel->IsSelected(row);
    }

    std::vector<size_t> Table::GetSelectedRows() const
    {
        return mModel->GetSelectedRows();
    }

    void Table::SetSelectedRows(const std::vector<size_t>& rows)
    {
        mModel->SetSelectedRows(rows);
        InvalidatePaint();
    }

    void Table::SetOnSelect(OnSelect onSelect)
    {
        mBody->SetOnSelect(std::move(onSelect));
    }

    void Table::SetOnOpen(OnOpen onOpen)
    {
        mBody->SetOnOpen(std::move(onOpen));
    }

    void Table::SetOnRowMenu(OnRowMenu onRowMenu)
    {
        mBody->SetOnRowMenu(std::move(onRowMenu));
    }

    void Table::SetRowPaintFunction(RowPaintFunction paint)
    {
        mPaintRow = std::move(paint);
        InvalidatePaint();
    }

    void Table::SetTitlePaintFunction(TitlePaintFunction paint)
    {
        mPaintTitle = std::move(paint);
        InvalidatePaint();
    }

    Vec2 Table::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        for (const auto& child : mChildren)
            child->Measure(layout, maxWidth);
        return {std::min(maxWidth, mModel->GetMinWidth() + layout.GetTheme().scrollBar.width), mHeight};
    }

    void Table::ArrangeContent(const Rect& bounds)
    {
        const float titles{std::min(bounds.height, mHeader->GetDesiredSize().y)};
        mView->Arrange({bounds.x, bounds.y + titles, bounds.width, bounds.height - titles});
        if (const auto pending{std::exchange(mPendingScroll, std::nullopt)}; pending && GetRowCount() > 0)
            mBody->ScrollToPosition(mModel->ToPosition(std::min(pending->row, GetRowCount() - 1)), pending->transition);
    }

    void Table::PaintContent(Painter& painter) const
    {
        for (const auto& child : mChildren)
            child->Paint(painter);
    }

    std::optional<DragPayload> Table::StartDrag(Vec2 position)
    {
        // Dragging a title or the empty space below the rows moves nothing.
        const auto& rows{mBody->GetBounds()};
        const bool  onRow{mView->GetBounds().Contains(position) && position.y < rows.y + mBody->GetDesiredSize().y};
        return onRow ? Widget::StartDrag(position) : std::nullopt;
    }

    void Table::SortByUser(size_t column)
    {
        mModel->CycleSort(column);
        mBody->Refresh();
        // Copied because the handler may replace itself.
        if (const auto onSort{mOnSort})
            onSort(mModel->GetSort());
    }
}
