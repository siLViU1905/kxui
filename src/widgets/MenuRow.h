#pragma once

#include "kxui/Menu.h"
#include "kxui/widgets/Control.h"

namespace kxui::details
{
    class MenuRow : public Control
    {
    public:
        MenuRow(MenuItem item, bool nested);

        void Activate() override;
        bool IsInteractive() const override;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        void HandleInteractionChanged() override;
        bool HandleKey(const KeyPressed& event) override;

    private:
        void OpenSubmenu();

        MenuItem mItem;
        Vec2     mShortcutSize;
        // Whether this row belongs to a submenu itself.
        bool     mNested;
        bool     mWasHovered;
    };
}
