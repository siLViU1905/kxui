#include "PopupFrame.h"

#include "kxui/Builders.h"

namespace kxui::details
{
    std::unique_ptr<Widget> make_popup_frame(const Theme& theme, std::unique_ptr<Widget> content)
    {
        constexpr float      kBorder{1.f};
        constexpr float      kPadding{4.f};
        constexpr float      kMaxHeight{320.f};
        constexpr Transition kTransition{.duration = 0.12f};

        const float radius{theme.fieldRadius + kPadding};
        return column()
            .Padding(kBorder)
            .AlignItems(Align::Stretch)
            .Background(theme.popupBorder, radius)
            .FadeIn(kTransition)
            .SlideIn({0.f, -6.f}, kTransition)
            .Child(column()
                .Grow()
                .Padding(kPadding)
                .AlignItems(Align::Stretch)
                .Background(theme.popup, radius - kBorder)
                .Child(scroll_view(std::move(content)).MaxHeight(kMaxHeight).Grow()))
            .Build();
    }
}
