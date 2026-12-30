#pragma once

#include <functional>
#include <optional>
#include <string>

#include "kxui/widgets/Control.h"
#include "kxui/widgets/Icon.h"

namespace kxui
{
    class Button : public Control
    {
    public:
        using OnClick = std::function<void()>;

        explicit Button(std::string text);

        void Activate() override;

        const std::string& GetText() const;
        void               SetText(std::string text);
        void               SetIcon(std::optional<IconId> icon);
        void               SetOnClick(OnClick onClick);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;

    private:
        float GetContentWidth(const Theme& theme) const;

        std::string mText;
        Vec2        mTextSize;
        OnClick     mOnClick;

        std::optional<IconId> mIcon;
    };
}
