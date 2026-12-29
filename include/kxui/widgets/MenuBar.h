#pragma once

#include <string>
#include <vector>

#include "kxui/Menu.h"
#include "kxui/widgets/LinearLayout.h"

namespace kxui
{
    // While one of its menus is open, moving the pointer over another title switches to that menu.
    class MenuBar : public Row
    {
    public:
        void AddMenu(std::string title, std::vector<MenuItem> items);
    };
}
