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
        using PaintFunction = std::function<void(Painter&, const ButtonState&)>;

        explicit Button(std::string text);

        void Activate() override;

        const std::string& GetText() const;
        void               SetText(std::string text);
        void               SetIcon(std::optional<IconId> icon);
        void               SetOnClick(OnClick onClick);
        // Draws the button instead of its usual look. An empty function brings that back.
        void               SetPaintFunction(PaintFunction paint);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;

    private:
        float       GetContentWidth(const Theme& theme) const;
        ButtonState GetState(const Theme& theme) const;
        void        PaintDefault(Painter& painter, const ButtonState& state) const;

        std::string mText;
        Vec2        mTextSize;
        OnClick     mOnClick;

        std::optional<IconId> mIcon;
        PaintFunction         mPaint;
    };
}
