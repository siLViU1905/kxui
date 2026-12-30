#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "kxui/PaintState.h"
#include "kxui/widgets/LinearLayout.h"

namespace kxui
{
    class ScrollView;

    namespace details
    {
        class TableBody;
        class TableHeader;
        class TableModel;
    }

    struct TableColumn
    {
        std::string title;
        float       width{120.f};
        // The user cannot make the column narrower than this.
        float       minWidth{40.f};
        // Share of the space that all columns together leave free. Resizing a column fixes its width and the ones of the
        // columns before it.
        float       grow{};
        // Places the title and the cells. Stretch makes the cells as wide as the column.
        Align       align{Align::Start};
        bool        resizable{true};
        // Whether the first row comes before the second one. A click on the title only sorts when this is set.
        std::function<bool(size_t, size_t)> less;
    };

    struct TableSort
    {
        size_t column{};
        bool   descending{};

        bool operator==(const TableSort&) const = default;
    };

    enum class RowSelection : uint8_t
    {
        None,
        Single,
        // Ctrl and Shift select more rows.
        Multiple
    };

    // Rows and columns below titles that stay in place while the rows scroll. Only creates widgets for the visible rows,
    // like a ListView. A row keeps its index when the table is sorted, so the host never has to reorder its data.
    class Table : public Widget
    {
    public:
        // Receives the row, then the column.
        using BuildCell = std::function<std::unique_ptr<Widget>(size_t, size_t)>;
        using OnSelect = std::function<void(const std::vector<size_t>&)>;
        using OnSort = std::function<void(const std::optional<TableSort>&)>;
        using OnOpen = std::function<void(size_t)>;
        using OnRowMenu = std::function<void(size_t, Vec2)>;
        using RowPaintFunction = std::function<void(Painter&, const TableRowState&)>;
        using TitlePaintFunction = std::function<void(Painter&, const TableTitleState&)>;

        Table(std::vector<TableColumn> columns, size_t rowCount, BuildCell buildCell);
        ~Table() override;

        // Prefers the rows to the titles.
        Widget*                                  FindFocusTarget() override;
        bool                                     IsOpaque() const override;
        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        size_t GetRowCount() const;
        // Also does the same as Refresh. The selection keeps its indices, so change it when rows were inserted or removed
        // before the end.
        void   SetRowCount(size_t count);
        // Sorts and builds the visible rows again after the data behind them changed.
        void   Refresh();
        // Scrolls as little as possible, during the next layout.
        void   ScrollToRow(size_t row, const Transition& transition = kInstant);
        // Includes the titles. Use Grow to fill the available space instead.
        void   SetHeight(float height);
        // Unset leaves room for one line of text.
        void   SetRowHeight(std::optional<float> height);

        float GetColumnWidth(size_t column) const;
        // The column stops growing.
        void  SetColumnWidth(size_t column, float width);

        const std::optional<TableSort>& GetSort() const;
        // Empty returns to the order of the indices. Does not call OnSort.
        void                            SetSort(std::optional<TableSort> sort);
        // Called when the user sorts.
        void                            SetOnSort(OnSort onSort);

        // Multiple by default. Clears the selection.
        void                SetSelectionMode(RowSelection mode);
        bool                IsSelected(size_t row) const;
        // In the order in which they are shown.
        std::vector<size_t> GetSelectedRows() const;
        // Does not call OnSelect.
        void                SetSelectedRows(const std::vector<size_t>& rows);
        // Called with the selected rows when the user changes the selection.
        void                SetOnSelect(OnSelect onSelect);
        // Called on a double click or Enter.
        void                SetOnOpen(OnOpen onOpen);
        // Called on a right click, after selecting the row if it was not selected yet.
        void                SetOnRowMenu(OnRowMenu onRowMenu);
        // These draw every row and every title instead of their usual look. An empty function brings that back.
        void                SetRowPaintFunction(RowPaintFunction paint);
        void                SetTitlePaintFunction(TitlePaintFunction paint);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;
        std::optional<DragPayload> StartDrag(Vec2 position) override;

    private:
        struct PendingScroll
        {
            size_t     row{};
            Transition transition;
        };

        void SortByUser(size_t column);

        std::unique_ptr<details::TableModel> mModel;
        BuildCell                            mBuildCell;
        RowPaintFunction                     mPaintRow;
        TitlePaintFunction                   mPaintTitle;
        // The titles, then the scroll view that holds the rows.
        std::vector<std::unique_ptr<Widget>> mChildren;
        details::TableHeader*                mHeader;
        ScrollView*                          mView;
        details::TableBody*                  mBody;
        std::optional<PendingScroll>         mPendingScroll;
        float                                mHeight;
        OnSort                               mOnSort;
    };
}
