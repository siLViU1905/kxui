#include "kxui/widgets/Grid.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <utility>

namespace kxui
{
    Grid::Grid(std::vector<float> columns) : mColumns(std::move(columns)), mMinColumnWidth(0.f), mAlign(Align::Center)
    {
        if (mColumns.empty())
            mColumns.push_back(1.f);
    }

    Grid::Grid(float minColumnWidth) : mColumns{1.f}, mMinColumnWidth(std::max(1.f, minColumnWidth)), mAlign(Align::Center)
    {
    }

    void Grid::SetSpacing(Vec2 spacing)
    {
        mSpacing = spacing;
        InvalidateLayout();
    }

    void Grid::SetAlign(Align align)
    {
        mAlign = align;
        InvalidateLayout();
    }

    Vec2 Grid::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto  children{GetVisibleChildren()};
        const float available{std::max(0.f, maxWidth - GetPadding().Size().x)};
        if (mMinColumnWidth > 0.f)
            FitColumns(available, children.size());

        const size_t columnCount{mColumns.size()};
        const float  spacing{mSpacing.x * static_cast<float>(columnCount - 1)};
        mContentWidths.assign(columnCount, 0.f);
        const auto measure{[&](size_t index, float width)
        {
            auto& widest{mContentWidths[index % columnCount]};
            widest = std::max(widest, children[index]->Measure(layout, width).x);
        }};

        // The remaining width is only known after the columns that fit their content.
        for (size_t i{}; i < children.size(); ++i)
            if (mColumns[i % columnCount] <= 0.f)
                measure(i, available - spacing);
        const auto widths{GetColumnWidths(available)};
        for (size_t i{}; i < children.size(); ++i)
            if (mColumns[i % columnCount] > 0.f)
                measure(i, widths[i % columnCount]);

        mRowHeights.assign((children.size() + columnCount - 1) / columnCount, 0.f);
        for (size_t i{}; i < children.size(); ++i)
        {
            auto& height{mRowHeights[i / columnCount]};
            height = std::max(height, children[i]->GetDesiredSize().y);
        }

        float fixed{spacing};
        float shares{};
        // Width of one share at which the widest child still fits.
        float unit{mMinColumnWidth};
        for (size_t i{}; i < columnCount; ++i)
        {
            if (mColumns[i] <= 0.f)
                fixed += mContentWidths[i];
            else
            {
                shares += mColumns[i];
                unit = std::max(unit, mContentWidths[i] / mColumns[i]);
            }
        }
        const float height{std::accumulate(mRowHeights.begin(), mRowHeights.end(), 0.f)};
        const float gaps{mRowHeights.empty() ? 0.f : mSpacing.y * static_cast<float>(mRowHeights.size() - 1)};
        return Vec2{fixed + unit * shares, height + gaps} + GetPadding().Size();
    }

    void Grid::ArrangeContent(const Rect& bounds)
    {
        const auto children{GetVisibleChildren()};
        const Rect content{bounds.Inset(GetPadding())};
        const auto widths{GetColumnWidths(content.width)};

        size_t index{};
        float  y{content.y};
        for (const float rowHeight : mRowHeights)
        {
            float x{content.x};
            for (size_t column{}; column < widths.size() && index < children.size(); ++column, ++index)
            {
                auto&       child{*children[index]};
                const float height{mAlign == Align::Stretch ? rowHeight : child.GetDesiredSize().y};
                float       offset{};
                if (mAlign == Align::Center)
                    offset = (rowHeight - height) / 2.f;
                else if (mAlign == Align::End)
                    offset = rowHeight - height;
                child.Arrange({x, y + offset, widths[column], height});
                x += widths[column] + mSpacing.x;
            }
            y += rowHeight + mSpacing.y;
        }
    }

    void Grid::FitColumns(float width, size_t childCount)
    {
        // Absorbs rounding when the width was computed from the columns.
        constexpr float kTolerance{0.01f};

        size_t count{std::max<size_t>(1, childCount)};
        // Inside of a horizontally scrolling view there is no limit, so everything goes into one row.
        if (width < std::numeric_limits<float>::max())
            count = static_cast<size_t>(std::max(1.f, std::floor((width + mSpacing.x + kTolerance) / (mMinColumnWidth + mSpacing.x))));
        mColumns.assign(count, 1.f);
    }

    std::vector<float> Grid::GetColumnWidths(float width) const
    {
        float remaining{width - mSpacing.x * static_cast<float>(mColumns.size() - 1)};
        float shares{};
        for (size_t i{}; i < mColumns.size(); ++i)
        {
            shares += mColumns[i];
            if (mColumns[i] <= 0.f)
                remaining -= mContentWidths[i];
        }

        std::vector<float> widths{mContentWidths};
        for (size_t i{}; i < mColumns.size(); ++i)
            if (mColumns[i] > 0.f)
                widths[i] = std::max(0.f, remaining) / shares * mColumns[i];
        return widths;
    }
}
