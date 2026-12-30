#pragma once

#include <functional>
#include <string>
#include <vector>

#include "kxui/PaintState.h"
#include "kxui/widgets/LinearLayout.h"

namespace kxui
{
    namespace details
    {
        class TabTitle;
    }

    // Shows one of several contents. Hidden contents keep their state.
    class Tabs : public Column
    {
    public:
        using OnChange = std::function<void(size_t)>;
        using PaintFunction = std::function<void(Painter&, const TabState&)>;

        Tabs();

        void   AddTab(std::string title, std::unique_ptr<Widget> content);
        size_t GetSelected() const;
        // Ignores an index that does not exist. Does not call OnChange.
        void   SetSelected(size_t index);
        // Called when the user selects a different tab.
        void   SetOnChange(OnChange onChange);
        // Draws every title instead of its usual look. An empty function brings that back.
        void   SetPaintFunction(PaintFunction paint);

    private:
        struct Tab
        {
            details::TabTitle* title{};
            Widget*            content{};
        };

        Row*             mTitles;
        std::vector<Tab> mTabs;
        size_t           mSelected;
        OnChange         mOnChange;
        PaintFunction    mPaint;
    };
}
