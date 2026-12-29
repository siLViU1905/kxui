#include "kxui/widgets/MenuBar.h"

#include "kxui/widgets/Control.h"

namespace kxui
{
    namespace details
    {
        class MenuTitle : public Control
        {
        public:
            MenuTitle(std::string text, std::vector<MenuItem> items) : mText(std::move(text)), mItems(std::move(items))
            {
            }

            void Activate() override
            {
                if (GetContext()->HasPopupFrom(*this))
                    GetContext()->ClosePopups();
                else
                    Open();
            }

        protected:
            Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override
            {
                const auto& theme{layout.GetTheme()};
                return layout.MeasureText(mText, theme.fontSize) + theme.fieldPadding.Size();
            }

            void PaintContent(Painter& painter) const override
            {
                const auto& theme{painter.GetTheme()};
                const bool  open{GetContext() && GetContext()->HasPopupFrom(*this)};
                auto        color{theme.buttonHovered};
                color.a = static_cast<uint8_t>(255.f * (open ? 1.f : GetHoverAmount()));

                PaintFocusRing(painter, GetBounds(), theme.fieldRadius);
                painter.FillRect(GetBounds(), color, theme.fieldRadius);
                painter.DrawString(GetBounds().Inset(theme.fieldPadding).Position(), mText, theme.fontSize, theme.text);
            }

            void HandleInteractionChanged() override
            {
                Control::HandleInteractionChanged();
                if (!IsHovered() || GetContext()->HasPopupFrom(*this))
                    return;

                for (const auto& sibling : GetParent()->GetChildren())
                    if (GetContext()->HasPopupFrom(*sibling))
                    {
                        Open();
                        return;
                    }
            }

        private:
            void Open()
            {
                open_menu(*GetContext(), *this, mItems, {.companion = GetParent()});
            }

            std::string           mText;
            std::vector<MenuItem> mItems;
        };
    }

    void MenuBar::AddMenu(std::string title, std::vector<MenuItem> items)
    {
        AddChild(std::make_unique<details::MenuTitle>(std::move(title), std::move(items)));
    }
}
