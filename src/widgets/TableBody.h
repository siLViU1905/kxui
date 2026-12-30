#pragma once

#include <functional>
#include <optional>

#include "VirtualRows.h"
#include "kxui/widgets/Table.h"

namespace kxui::details
{
    class TableModel;

    // The rows of a Table, as the content of its ScrollView. Takes the mouse and the keys for all of them.
    class TableBody : public VirtualRows
    {
    public:
        // Calls onArranged whenever the rows or the columns moved. The function that draws the rows belongs to the table and
        // can change.
        TableBody(TableModel& model, const Table::BuildCell& buildCell, const Table::RowPaintFunction& paintRow,
                  std::function<void()> onArranged);

        bool        IsInteractive() const override;
        bool        IsFocusable() const override;
        CursorShape GetCursorShape() const override;

        void SetFixedRowHeight(std::optional<float> height);
        void SetOnSelect(Table::OnSelect onSelect);
        void SetOnOpen(Table::OnOpen onOpen);
        void SetOnRowMenu(Table::OnRowMenu onRowMenu);

        // Scrolls the table as little as possible, but nothing around it.
        void ScrollToPosition(size_t position, const Transition& transition);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleRelease(Vec2 position) override;
        void HandleHover(Vec2 position) override;
        bool HandleKey(const KeyPressed& event) override;

    private:
        float                 GetViewHeight() const;
        std::optional<size_t> GetPositionAt(float y) const;
        void                  Select(size_t position, bool toggle, bool extend);
        void                  Report(bool changed);
        TableRowState         GetRowState(size_t index) const;
        void                  PaintRowBackground(Painter& painter, const TableRowState& state) const;
        // Around the current row, or around all of them when there is none.
        void                  PaintFocus(Painter& painter) const;

        TableModel&                    mModel;
        const Table::RowPaintFunction& mPaintRow;
        std::function<void()>          mOnArranged;
        std::optional<float>           mFixedRowHeight;
        std::optional<size_t>          mHovered;
        // Pressed while several rows were selected. Selecting only this one waits for the release, so that all of them
        // can be dragged.
        std::optional<size_t>          mPending;
        Table::OnSelect                mOnSelect;
        Table::OnOpen                  mOnOpen;
        Table::OnRowMenu               mOnRowMenu;
    };
}
