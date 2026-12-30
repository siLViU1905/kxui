#include "kxui/widgets/Tabs.h"

#include "TabTitle.h"

namespace kxui
{
    Tabs::Tabs() : mSelected(0)
    {
        auto titles{std::make_unique<Row>()};
        mTitles = titles.get();
        mTitles->SetSpacing(4.f);
        SetSpacing(12.f);
        SetAlign(Align::Stretch);
        AddChild(std::move(titles));
    }

    void Tabs::AddTab(std::string title, std::unique_ptr<Widget> content)
    {
        const size_t index{mTabs.size()};
        auto         tabTitle{
            std::make_unique<details::TabTitle>(std::move(title), details::TabTitleCallbacks{
                .onSelect = [this, index]
                {
                    if (mSelected == index)
                        return;
                    SetSelected(index);
                    // Copied because the handler may replace itself.
                    if (const auto onChange{mOnChange})
                        onChange(index);
                }
            }, index, &mPaint)
        };

        mTabs.push_back({tabTitle.get(), content.get()});
        content->SetVisible(index == mSelected);
        content->SetGrow(1.f);
        tabTitle->SetSelected(index == mSelected);
        mTitles->AddChild(std::move(tabTitle));
        AddChild(std::move(content));
    }

    size_t Tabs::GetSelected() const
    {
        return mSelected;
    }

    void Tabs::SetSelected(size_t index)
    {
        if (index >= mTabs.size())
            return;

        mSelected = index;
        for (size_t i{}; i < mTabs.size(); ++i)
        {
            mTabs[i].title->SetSelected(i == index);
            mTabs[i].content->SetVisible(i == index);
        }
    }

    void Tabs::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    void Tabs::SetPaintFunction(PaintFunction paint)
    {
        mPaint = std::move(paint);
        InvalidatePaint();
    }
}
