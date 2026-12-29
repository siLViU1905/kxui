#include "MenuRow.h"

#include <algorithm>

#include "kxui/widgets/Icon.h"

namespace kxui::details
{
    constexpr float kMarkWidth{24.f};
    constexpr float kArrowWidth{20.f};
    constexpr float kShortcutGap{32.f};
    constexpr float kSeparatorHeight{9.f};

    MenuRow::MenuRow(MenuItem item, bool nested) : mItem(std::move(item)), mNested(nested), mWasHovered(false)
    {
    }

    void MenuRow::Activate()
    {
        if (!mItem.items.empty())
        {
            OpenSubmenu();
            return;
        }

        const auto onSelect{mItem.onSelect};
        GetContext()->ClosePopups();
        if (onSelect)
            onSelect();
    }

    bool MenuRow::IsInteractive() const
    {
        return mItem.enabled && !mItem.separator;
    }

    Vec2 MenuRow::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        if (mItem.separator)
            return {0.f, kSeparatorHeight};

        const auto& theme{layout.GetTheme()};
        const Vec2  text{layout.MeasureText(mItem.text, theme.fontSize)};
        mShortcutSize = layout.MeasureText(mItem.shortcut, theme.fontSize);
        const float shortcutWidth{mItem.shortcut.empty() ? 0.f : kShortcutGap + mShortcutSize.x};
        return Vec2{kMarkWidth + text.x + shortcutWidth + kArrowWidth, text.y} + theme.fieldPadding.Size();
    }

    void MenuRow::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        if (mItem.separator)
        {
            painter.FillRect({bounds.x, bounds.y + bounds.height / 2.f, bounds.width, 1.f}, theme.popupBorder);
            return;
        }

        const float open{GetContext() && GetContext()->HasPopupFrom(*this) ? 1.f : 0.f};
        const float highlight{std::max({GetHoverAmount(), GetFocusAmount(), open})};
        painter.FillRect(bounds, mix(theme.popup, theme.buttonHovered, highlight), theme.fieldRadius);

        const Rect  content{bounds.Inset(theme.fieldPadding)};
        const Color color{mItem.enabled ? theme.text : theme.placeholder};
        const float right{content.x + content.width - kArrowWidth};
        const auto  drawIcon{[&](IconId icon, float x)
        {
            constexpr float kSize{16.f};
            paint_icon(painter, icon, {x, bounds.y + (bounds.height - kSize) / 2.f, kSize, kSize}, color);
        }};
        if (mItem.checked)
            drawIcon(IconId::Check, content.x);
        painter.DrawString({content.x + kMarkWidth, content.y}, mItem.text, theme.fontSize, color);
        painter.DrawString({right - mShortcutSize.x, content.y}, mItem.shortcut, theme.fontSize, theme.placeholder);
        if (!mItem.items.empty())
            drawIcon(IconId::ChevronRight, right + 4.f);
    }

    void MenuRow::HandleInteractionChanged()
    {
        Control::HandleInteractionChanged();

        const bool entered{IsHovered() && !mWasHovered};
        mWasHovered = IsHovered();
        if (!entered)
            return;

        if (mItem.items.empty() || !mItem.enabled)
            GetContext()->CloseNestedPopups(*this);
        else if (!GetContext()->HasPopupFrom(*this))
            OpenSubmenu();
    }

    bool MenuRow::HandleKey(const KeyPressed& event)
    {
        if (event.key == Key::Right && !mItem.items.empty())
        {
            OpenSubmenu();
            return true;
        }
        if (event.key == Key::Left && mNested)
        {
            GetContext()->ClosePopup();
            return true;
        }
        return false;
    }

    void MenuRow::OpenSubmenu()
    {
        open_menu(*GetContext(), *this, mItem.items, {.placement = PopupPlacement::Beside});
    }
}
