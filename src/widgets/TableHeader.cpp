#include "TableHeader.h"

#include <algorithm>
#include <utility>

#include "SplitHandle.h"
#include "TableModel.h"
#include "kxui/widgets/Icon.h"

namespace kxui::details
{
    class ColumnTitle : public Control
    {
    public:
        ColumnTitle(const TableModel& model, size_t column, std::function<void(size_t)> onSort)
            : mModel(model), mColumn(column), mOnSort(std::move(onSort)), mTextWidth(0.f)
        {
        }

        bool IsInteractive() const override
        {
            return static_cast<bool>(GetColumn().less);
        }

        void Activate() override
        {
            mOnSort(mColumn);
        }

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override
        {
            const auto& theme{layout.GetTheme()};
            const Vec2  text{layout.MeasureText(GetColumn().title, theme.fontSize)};
            mTextWidth = text.x;
            return text + theme.table.titlePadding.Size();
        }

        void PaintContent(Painter& painter) const override
        {
            const auto& theme{painter.GetTheme()};
            const auto& style{theme.table};
            const auto& bounds{GetBounds()};
            const Color background{mix(style.header.value_or(theme.button), theme.buttonHovered, GetHoverAmount())};
            if (GetFocusAmount() > 0.f)
            {
                painter.FillRect(bounds, mix(background, theme.focusRing, GetFocusAmount()), theme.fieldRadius);
                painter.FillRect(bounds.Inset(Edges::all(theme.focusRingWidth)), background,
                                 std::max(0.f, theme.fieldRadius - theme.focusRingWidth));
            }
            else if (GetHoverAmount() > 0.f)
                painter.FillRect(bounds, background, theme.fieldRadius);

            // The arrow follows the title, or comes before it when the title is at the right edge.
            const auto& sort{mModel.GetSort()};
            const bool  sorted{sort && sort->column == mColumn};
            const Rect  inner{bounds.Inset(style.titlePadding)};
            const float iconSpace{sorted ? style.sortIconSize + style.sortIconGap : 0.f};
            const float width{std::max(0.f, std::min(mTextWidth, inner.width - iconSpace))};
            const float free{std::max(0.f, inner.width - iconSpace - width)};
            const bool  atEnd{GetColumn().align == Align::End};
            const float start{inner.x + (atEnd ? free : GetColumn().align == Align::Center ? free / 2.f : 0.f)};
            const Vec2  text{start + (atEnd ? iconSpace : 0.f), inner.y};

            painter.PushClip({text.x, bounds.y, width, bounds.height});
            painter.DrawString(text, GetColumn().title, theme.fontSize, theme.text);
            painter.PopClip();
            if (sorted)
                paint_icon(painter, sort->descending ? IconId::ChevronDown : IconId::ChevronUp,
                           {atEnd ? start : text.x + width + style.sortIconGap, bounds.y + (bounds.height - style.sortIconSize) / 2.f,
                            style.sortIconSize, style.sortIconSize}, theme.accent);
        }

    private:
        const TableColumn& GetColumn() const
        {
            return mModel.GetColumns()[mColumn];
        }

        const TableModel&           mModel;
        size_t                      mColumn;
        std::function<void(size_t)> mOnSort;
        float                       mTextWidth;
    };

    class ColumnHandle : public SplitHandle
    {
    public:
        ColumnHandle(TableModel& model, size_t column)
            : SplitHandle(true, [this](Vec2 position) { Resize(position.x); }), mModel(model), mColumn(column)
        {
        }

    protected:
        void HandlePress(Vec2 position, int clickCount) override
        {
            mPressX = position.x;
            mPressWidth = mModel.GetColumnWidth(mColumn);
        }

    private:
        // Relative to the press, because shrinking the last column can also scroll the table.
        void Resize(float x)
        {
            mModel.FreezeColumns(mColumn);
            mModel.SetColumnWidth(mColumn, mPressWidth + x - mPressX);
            InvalidateLayout();
        }

        TableModel& mModel;
        size_t      mColumn;
        float       mPressX{};
        float       mPressWidth{};
    };

    TableHeader::TableHeader(TableModel& model, std::function<void(size_t)> onSort) : mModel(model), mColumnsStart(0.f)
    {
        const auto& columns{model.GetColumns()};
        for (size_t i{}; i < columns.size(); ++i)
            mChildren.push_back(std::make_unique<ColumnTitle>(model, i, onSort));
        for (size_t i{}; i < columns.size(); ++i)
        {
            mChildren.push_back(std::make_unique<ColumnHandle>(model, i));
            mChildren.back()->SetVisible(columns[i].resizable);
        }
        for (const auto& child : mChildren)
            Adopt(*child);
    }

    bool TableHeader::IsOpaque() const
    {
        return true;
    }

    std::span<const std::unique_ptr<Widget>> TableHeader::GetChildren() const
    {
        return mChildren;
    }

    void TableHeader::ArrangeAt(const Rect& bounds, float columnsStart)
    {
        mColumnsStart = columnsStart;
        Arrange(bounds);
    }

    Vec2 TableHeader::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        // Also right without any columns.
        const auto& theme{layout.GetTheme()};
        float       height{layout.MeasureText("", theme.fontSize).y + theme.table.titlePadding.Size().y};
        for (const auto& child : mChildren)
            height = std::max(height, child->Measure(layout, maxWidth).y);
        return {std::min(mModel.GetMinWidth(), maxWidth), height};
    }

    void TableHeader::ArrangeContent(const Rect& bounds)
    {
        const size_t count{mModel.GetColumns().size()};
        const float  handle{GetTheme().splitter.thickness};
        float        x{mColumnsStart};
        for (size_t i{}; i < count; ++i)
        {
            const float width{mModel.GetColumnWidth(i)};
            mChildren[i]->Arrange({x, bounds.y, width, bounds.height});
            x += width;
            mChildren[count + i]->Arrange({x - handle / 2.f, bounds.y, handle, bounds.height});
        }
    }

    void TableHeader::PaintContent(Painter& painter) const
    {
        constexpr float kLineMargin{6.f};

        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        painter.FillRect(bounds, theme.table.header.value_or(theme.button), theme.fieldRadius);
        painter.PushClip(bounds);
        const size_t count{mModel.GetColumns().size()};
        for (size_t i{}; i < count; ++i)
        {
            const auto& title{mChildren[i]->GetBounds()};
            painter.FillRect({title.x + title.width - 1.f, bounds.y + kLineMargin, 1.f, bounds.height - 2.f * kLineMargin},
                             theme.placeholder);
        }
        for (const auto& child : mChildren)
            child->Paint(painter);
        painter.PopClip();
    }
}
