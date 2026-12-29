#pragma once

#include <functional>
#include <string>
#include <vector>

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

        Tabs();

        void   AddTab(std::string title, std::unique_ptr<Widget> content);
        size_t GetSelected() const;
        // Ignores an index that does not exist. Does not call OnChange.
        void   SetSelected(size_t index);
        // Called when the user selects a different tab.
        void   SetOnChange(OnChange onChange);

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
    };
}
