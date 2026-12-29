#include "kxui/widgets/ListView.h"

#include <algorithm>

#include "VirtualRows.h"
#include "kxui/widgets/ScrollView.h"

namespace kxui
{
    ListView::ListView(size_t count, float rowHeight, BuildRow buildRow)
    {
        auto rows{std::make_unique<details::VirtualRows>(count, rowHeight, std::move(buildRow))};
        mRows = rows.get();
        auto view{std::make_unique<ScrollView>(std::move(rows))};
        mView = view.get();
        mChildren.push_back(std::move(view));
        Adopt(*mView);
    }

    std::span<const std::unique_ptr<Widget>> ListView::GetChildren() const
    {
        return mChildren;
    }

    size_t ListView::GetCount() const
    {
        return mRows->GetCount();
    }

    void ListView::SetCount(size_t count)
    {
        mRows->SetCount(count);
    }

    void ListView::Refresh()
    {
        mRows->Refresh();
    }

    void ListView::ScrollToRow(size_t index, const Transition& transition)
    {
        mView->ScrollTo(static_cast<float>(index) * mRows->GetRowHeight(), transition);
    }

    void ListView::SetHeight(float height)
    {
        mView->SetHeight(height);
    }

    Vec2 ListView::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        constexpr float kWidth{240.f};
        return {std::min(kWidth, maxWidth), mView->Measure(layout, maxWidth).y};
    }

    void ListView::ArrangeContent(const Rect& bounds)
    {
        mView->Arrange(bounds);
    }

    void ListView::PaintContent(Painter& painter) const
    {
        mView->Paint(painter);
    }
}
