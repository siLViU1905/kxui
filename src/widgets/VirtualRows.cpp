#include "VirtualRows.h"

#include <algorithm>
#include <utility>

#include "kxui/Context.h"

namespace kxui::details
{
    VirtualRows::VirtualRows(size_t count, float rowHeight, ListView::BuildRow buildRow) : mFirst(0),
                                                                                           mCount(count),
                                                                                           mRowHeight(0.f),
                                                                                           mBuildRow(std::move(buildRow))
    {
        SetRowHeight(rowHeight);
    }

    std::span<const std::unique_ptr<Widget>> VirtualRows::GetChildren() const
    {
        return mRows;
    }

    size_t VirtualRows::GetCount() const
    {
        return mCount;
    }

    void VirtualRows::SetCount(size_t count)
    {
        mCount = count;
        InvalidateLayout();
    }

    float VirtualRows::GetRowHeight() const
    {
        return mRowHeight;
    }

    void VirtualRows::SetRowHeight(float height)
    {
        mRowHeight = std::max(1.f, height);
    }

    size_t VirtualRows::GetFirst() const
    {
        return mFirst;
    }

    void VirtualRows::Refresh()
    {
        for (auto& row : std::exchange(mRows, {}))
            Retire(std::move(row));
        InvalidateLayout();
    }

    Vec2 VirtualRows::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return {0.f, static_cast<float>(mCount) * mRowHeight};
    }

    void VirtualRows::ArrangeContent(const Rect& bounds)
    {
        const auto& view{GetParent()->GetBounds()};
        const auto  toRow{[&](float y)
        {
            return std::min(mCount, static_cast<size_t>(std::max(0.f, y - bounds.y) / mRowHeight));
        }};
        ShowRange(toRow(view.y), std::min(mCount, toRow(view.y + view.height) + 1));

        const auto layout{GetLayoutContext()};
        for (size_t i{}; i < mRows.size(); ++i)
        {
            mRows[i]->Measure(layout, bounds.width);
            mRows[i]->Arrange({bounds.x, bounds.y + static_cast<float>(mFirst + i) * mRowHeight, bounds.width, mRowHeight});
        }
    }

    void VirtualRows::PaintContent(Painter& painter) const
    {
        for (const auto& row : mRows)
            row->Paint(painter);
    }

    void VirtualRows::ShowRange(size_t first, size_t last)
    {
        std::vector<std::unique_ptr<Widget>> rows;
        rows.reserve(last - first);
        for (size_t i{first}; i < last; ++i)
        {
            if (i >= mFirst && i - mFirst < mRows.size() && mRows[i - mFirst])
                rows.push_back(std::move(mRows[i - mFirst]));
            else
            {
                rows.push_back(mBuildRow(i));
                // Rows are laid out right after this, so they must not request another layout.
                Attach(*rows.back());
            }
        }

        std::swap(rows, mRows);
        mFirst = first;
        for (auto& row : rows)
            if (row)
                Retire(std::move(row));
    }
}
