#include "PopupFrame.h"

#include <algorithm>

#include "kxui/Builders.h"

namespace kxui::details
{
    std::unique_ptr<Widget> make_popup_frame(const Theme& theme, std::unique_ptr<Widget> content)
    {
        const Transition transition{.duration = theme.popupDuration};
        const float      radius{theme.fieldRadius + theme.popupPadding};
        return column()
            .Padding(theme.popupBorderWidth)
            .AlignItems(Align::Stretch)
            .Background(theme.popupBorder, radius)
            .FadeIn(transition)
            .SlideIn({0.f, -6.f}, transition)
            .Child(column()
                .Grow()
                .Padding(theme.popupPadding)
                .AlignItems(Align::Stretch)
                .Background(theme.popup, std::max(0.f, radius - theme.popupBorderWidth))
                .Child(scroll_view(std::move(content)).MaxHeight(theme.popupMaxHeight).Grow()))
            .Build();
    }
}
