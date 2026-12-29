#pragma once

#include <functional>
#include <vector>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    class ScrollView;

    namespace details
    {
        class VirtualRows;
    }

    // A scrolling list that only creates widgets for the visible rows, so it can hold very many. Rows are
    // destroyed when they scroll out of view, so their state has to live elsewhere.
    class ListView : public Widget
    {
    public:
        using BuildRow = std::function<std::unique_ptr<Widget>(size_t)>;

        ListView(size_t count, float rowHeight, BuildRow buildRow);

        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        size_t GetCount() const;
        void   SetCount(size_t count);
        // Builds the visible rows again after the data behind them changed.
        void   Refresh();
        void   ScrollToRow(size_t index, const Transition& transition = kInstant);
        void   SetHeight(float height);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;

    private:
        // Holds the scroll view, which in turn holds the rows.
        std::vector<std::unique_ptr<Widget>> mChildren;
        ScrollView*                          mView;
        details::VirtualRows*                mRows;
    };
}
