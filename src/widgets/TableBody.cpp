#include "TableBody.h"

#include <algorithm>
#include <array>
#include <utility>

#include "TableModel.h"
#include "kxui/Context.h"
#include "kxui/widgets/ScrollView.h"

namespace kxui::details
{
    class TableRow : public Widget
    {
    public:
        TableRow(const TableModel& model, std::vector<std::unique_ptr<Widget>> cells) : mModel(model), mCells(std::move(cells))
        {
            for (const auto& cell : mCells)
                Attach(*cell);
        }

        std::span<const std::unique_ptr<Widget>> GetChildren() const override
        {
            return mCells;
        }

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override
        {
            mPadding = layout.GetTheme().table.cellPadding;
            float height{};
            for (size_t i{}; i < mCells.size(); ++i)
                height = std::max(height, mCells[i]->Measure(layout, GetInnerWidth(i)).y);
            return {maxWidth, height};
        }

        void ArrangeContent(const Rect& bounds) override
        {
            float x{bounds.x};
            for (size_t i{}; i < mCells.size(); ++i)
            {
                const auto  align{mModel.GetColumns()[i].align};
                const float inner{GetInnerWidth(i)};
                const Vec2  desired{mCells[i]->GetDesiredSize()};
                const float width{align == Align::Stretch ? inner : std::min(desired.x, inner)};
                const float height{std::min(desired.y, bounds.height)};
                const float free{align == Align::End ? inner - width : align == Align::Center ? (inner - width) / 2.f : 0.f};
                mCells[i]->Arrange({x + mPadding + free, bounds.y + (bounds.height - height) / 2.f, width, height});
                x += mModel.GetColumnWidth(i);
            }
        }

        void PaintContent(Painter& painter) const override
        {
            for (const auto& cell : mCells)
            {
                // Every clip costs a draw command, so only cells that are too large get one.
                const auto& bounds{cell->GetBounds()};
                const Vec2  desired{cell->GetDesiredSize()};
                const bool  clipped{desired.x > bounds.width || desired.y > bounds.height};
                if (clipped)
                    painter.PushClip(bounds);
                cell->Paint(painter);
                if (clipped)
                    painter.PopClip();
            }
        }

    private:
        float GetInnerWidth(size_t column) const
        {
            return std::max(0.f, mModel.GetColumnWidth(column) - 2.f * mPadding);
        }

        const TableModel&                    mModel;
        std::vector<std::unique_ptr<Widget>> mCells;
        float                                mPadding{};
    };

    TableBody::TableBody(TableModel& model, const Table::BuildCell& buildCell, const Table::RowPaintFunction& paintRow,
                         std::function<void()> onArranged)
        : VirtualRows(model.GetRowCount(), 1.f, [&model, &buildCell](size_t position)
          {
              std::vector<std::unique_ptr<Widget>> cells;
              for (size_t column{}; column < model.GetColumns().size(); ++column)
                  cells.push_back(buildCell(model.ToRow(position), column));
              return std::make_unique<TableRow>(model, std::move(cells));
          }),
          mModel(model),
          mPaintRow(paintRow),
          mOnArranged(std::move(onArranged))
    {
    }

    bool TableBody::IsInteractive() const
    {
        return true;
    }

    bool TableBody::IsFocusable() const
    {
        return mModel.GetSelectionMode() != RowSelection::None;
    }

    CursorShape TableBody::GetCursorShape() const
    {
        return CursorShape::Arrow;
    }

    void TableBody::SetFixedRowHeight(std::optional<float> height)
    {
        mFixedRowHeight = height;
        InvalidateLayout();
    }

    void TableBody::SetOnSelect(Table::OnSelect onSelect)
    {
        mOnSelect = std::move(onSelect);
    }

    void TableBody::SetOnOpen(Table::OnOpen onOpen)
    {
        mOnOpen = std::move(onOpen);
    }

    void TableBody::SetOnRowMenu(Table::OnRowMenu onRowMenu)
    {
        mOnRowMenu = std::move(onRowMenu);
        if (!mOnRowMenu)
        {
            // Leaves right clicks to the widgets around the rows.
            SetOnContextMenu({});
            return;
        }
        SetOnContextMenu([this](Vec2 position)
        {
            const auto clicked{GetPositionAt(FromWindow(position).y)};
            if (!clicked)
                return;

            const auto row{mModel.ToRow(*clicked)};
            // Copied because a handler may replace the table.
            const auto menu{mOnRowMenu};
            if (!mModel.IsSelected(row))
                Select(*clicked, false, false);
            menu(row, position);
        });
    }

    void TableBody::ScrollToPosition(size_t position, const Transition& transition)
    {
        auto&       view{static_cast<ScrollView&>(*GetParent())};
        const float top{static_cast<float>(position) * GetRowHeight()};
        const float scroll{view.GetScroll()};
        // The top wins when the view is lower than a row.
        const float target{std::min(top, std::max(scroll, top + GetRowHeight() - GetViewHeight()))};
        if (target != scroll)
            view.ScrollTo(target, transition);
    }

    Vec2 TableBody::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        const float line{layout.MeasureText("", theme.fontSize).y};
        SetRowHeight(mFixedRowHeight.value_or(line + 2.f * theme.table.rowPadding));
        return {mModel.GetMinWidth(), VirtualRows::MeasureContent(layout, maxWidth).y};
    }

    void TableBody::ArrangeContent(const Rect& bounds)
    {
        mModel.LayoutColumns(bounds.width);
        VirtualRows::ArrangeContent(bounds);
        mOnArranged();
    }

    void TableBody::PaintContent(Painter& painter) const
    {
        const auto rows{GetChildren()};
        if (!mPaintRow)
        {
            for (size_t i{}; i < rows.size(); ++i)
                PaintRowBackground(painter, GetRowState(i));
            VirtualRows::PaintContent(painter);
            if (HasVisibleFocus())
                PaintFocus(painter);
            return;
        }

        for (size_t i{}; i < rows.size(); ++i)
        {
            auto state{GetRowState(i)};
            state.paintCells = [&painter, &row = *rows[i]] { row.Paint(painter); };
            state.paintDefault = [this, &painter, &state]
            {
                PaintRowBackground(painter, state);
                state.paintCells();
                if (state.focused)
                    PaintFocus(painter);
            };
            mPaintRow(painter, state);
        }
        // No row can show the focus yet.
        if (HasVisibleFocus() && !mModel.GetCurrentRow())
            PaintFocus(painter);
    }

    TableRowState TableBody::GetRowState(size_t index) const
    {
        TableRowState state;
        state.bounds = GetChildren()[index]->GetBounds();
        state.enabled = IsEnabled();
        state.position = GetFirst() + index;
        state.row = mModel.ToRow(state.position);
        state.selected = mModel.IsSelected(state.row);
        state.hovered = IsFocusable() && IsHovered() && mHovered == state.position;
        state.focused = HasVisibleFocus() && mModel.GetCurrentRow() == state.row;
        return state;
    }

    void TableBody::PaintRowBackground(Painter& painter, const TableRowState& state) const
    {
        const auto& theme{painter.GetTheme()};
        if (state.position % 2 == 1)
            painter.FillRect(state.bounds, theme.table.stripe.value_or(Color{theme.text.r, theme.text.g, theme.text.b, 8}));
        if (state.selected)
            painter.FillRect(state.bounds, theme.selection);
        else if (state.hovered)
        {
            auto hover{theme.buttonHovered};
            hover.a = 90;
            painter.FillRect(state.bounds, hover);
        }
    }

    void TableBody::PaintFocus(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& view{GetParent()->GetBounds()};
        const float width{std::min(GetBounds().width, view.width)};
        Rect        area{view.x, view.y, width, GetViewHeight()};
        if (const auto row{mModel.GetCurrentRow()})
            area = {view.x, GetBounds().y + static_cast<float>(mModel.ToPosition(*row)) * GetRowHeight(), width, GetRowHeight()};

        const Rect inner{area.Inset(Edges::all(theme.focusRingWidth / 2.f))};
        const std::array corners{
            inner.Position(), Vec2{inner.x + inner.width, inner.y}, inner.Position() + inner.Size(),
            Vec2{inner.x, inner.y + inner.height}
        };
        painter.DrawPolyline(corners, theme.focusRingWidth, theme.focusRing, true);
    }

    void TableBody::HandlePress(Vec2 position, int clickCount)
    {
        const auto modifiers{GetContext()->GetPressModifiers()};
        const bool plain{!modifiers.shift && !modifiers.shortcut};
        const auto clicked{GetPositionAt(position.y)};
        mPending.reset();
        if (!clicked)
        {
            if (plain)
                Report(mModel.ClearSelection());
            return;
        }

        const auto row{mModel.ToRow(*clicked)};
        // Copied because the handler for the selection may replace the table.
        const auto onOpen{mOnOpen};
        if (plain && clickCount == 1 && mModel.IsSelected(row))
            mPending = clicked;
        else
            Select(*clicked, modifiers.shortcut, modifiers.shift);
        if (plain && clickCount == 2 && onOpen)
            onOpen(row);
    }

    void TableBody::HandleRelease(Vec2 position)
    {
        if (const auto pending{std::exchange(mPending, std::nullopt)}; pending && pending == GetPositionAt(position.y))
            Select(*pending, false, false);
    }

    void TableBody::HandleHover(Vec2 position)
    {
        const auto hovered{GetPositionAt(position.y)};
        if (hovered == mHovered)
            return;

        mHovered = hovered;
        InvalidatePaint();
    }

    bool TableBody::HandleKey(const KeyPressed& event)
    {
        if (event.alt)
            return false;
        if (event.shortcut)
        {
            if (event.key != Key::A || event.shift || mModel.GetSelectionMode() != RowSelection::Multiple)
                return false;
            Report(mModel.SelectAll());
            return true;
        }

        const auto   current{mModel.GetCurrentRow()};
        const size_t count{mModel.GetRowCount()};
        const size_t last{count > 0 ? count - 1 : 0};
        const size_t position{current ? mModel.ToPosition(*current) : 0};
        const size_t page{static_cast<size_t>(std::max(1.f, GetViewHeight() / GetRowHeight() - 1.f))};
        size_t       target{};
        switch (event.key)
        {
            case Key::Up:
                target = position - std::min<size_t>(position, 1);
                break;
            case Key::Down:
                target = current ? std::min(last, position + 1) : 0;
                break;
            case Key::PageUp:
                target = position - std::min(position, page);
                break;
            case Key::PageDown:
                target = std::min(last, position + page);
                break;
            case Key::Home:
                break;
            case Key::End:
                target = last;
                break;
            case Key::Enter:
                // Copied because the handler may replace the table.
                if (const auto onOpen{mOnOpen}; onOpen && current)
                {
                    onOpen(*current);
                    return true;
                }
                return false;
            default:
                return false;
        }
        if (count == 0)
            return true;

        ScrollToPosition(target, kInstant);
        // The view itself is done, so this only scrolls what is around the table.
        const float top{GetBounds().y + static_cast<float>(target) * GetRowHeight()};
        GetParent()->RevealInAncestors({GetBounds().x, top, 0.f, GetRowHeight()});
        Select(target, false, event.shift);
        return true;
    }

    float TableBody::GetViewHeight() const
    {
        const auto& view{static_cast<const ScrollView&>(*GetParent())};
        return view.GetBounds().height - (view.GetMaxHorizontalScroll() > 0.f ? GetTheme().scrollBar.width : 0.f);
    }

    std::optional<size_t> TableBody::GetPositionAt(float y) const
    {
        const float offset{y - GetBounds().y};
        if (offset < 0.f)
            return std::nullopt;

        const auto position{static_cast<size_t>(offset / GetRowHeight())};
        return position < mModel.GetRowCount() ? std::optional{position} : std::nullopt;
    }

    void TableBody::Select(size_t position, bool toggle, bool extend)
    {
        // The current row can move without changing the selection.
        InvalidatePaint();
        Report(mModel.Select(position, toggle, extend));
    }

    void TableBody::Report(bool changed)
    {
        if (!changed)
            return;

        InvalidatePaint();
        // Copied because the handler may replace itself.
        if (const auto onSelect{mOnSelect})
            onSelect(mModel.GetSelectedRows());
    }
}
