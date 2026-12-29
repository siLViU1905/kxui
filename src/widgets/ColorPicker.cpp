#include "kxui/widgets/ColorPicker.h"

#include <algorithm>

namespace kxui
{
    namespace details
    {
        constexpr float kHueWidth{20.f};
        constexpr float kGap{12.f};
        constexpr float kMarkerRadius{7.f};
        constexpr float kMarkerBorder{2.f};
        constexpr float kKeyboardStep{0.02f};
        constexpr int   kHueSegments{6};
        constexpr Color kWhite{255, 255, 255};
        constexpr Color kBlack{0, 0, 0};
        constexpr Color kClear{0, 0, 0, 0};

        float to_progress(float value, float start, float length)
        {
            return length > 0.f ? std::clamp((value - start) / length, 0.f, 1.f) : 0.f;
        }
    }

    ColorPicker::ColorPicker(Color color) : mHsv(to_hsv(color)), mAlpha(color.a), mSize{220.f, 180.f}, mDraggingHue(false)
    {
    }

    Color ColorPicker::GetColor() const
    {
        return to_color(mHsv, mAlpha);
    }

    void ColorPicker::SetColor(Color color)
    {
        if (color == GetColor())
            return;

        auto hsv{to_hsv(color)};
        if (hsv.saturation <= 0.f)
            hsv.hue = mHsv.hue;
        mHsv = hsv;
        mAlpha = color.a;
        InvalidatePaint();
    }

    void ColorPicker::SetSize(Vec2 size)
    {
        mSize = size;
        InvalidateLayout();
    }

    void ColorPicker::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    Vec2 ColorPicker::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return mSize;
    }

    void ColorPicker::PaintContent(Painter& painter) const
    {
        const Rect  field{GetFieldBounds()};
        const Rect  hueBar{GetHueBounds()};
        const Color hue{to_color({mHsv.hue, 1.f, 1.f})};

        PaintFocusRing(painter, GetBounds().Inset(Edges::all(-2.f)), 2.f);
        if (GetFocusAmount() > 0.f)
            painter.FillRect(GetBounds().Inset(Edges::all(-2.f)), painter.GetTheme().field, 2.f);

        painter.FillGradient(field, {details::kWhite, hue, hue, details::kWhite});
        painter.FillGradient(field, {details::kClear, details::kClear, details::kBlack, details::kBlack});

        const float segmentHeight{hueBar.height / details::kHueSegments};
        for (int i{}; i < details::kHueSegments; ++i)
        {
            const Color top{to_color({static_cast<float>(i) / details::kHueSegments, 1.f, 1.f})};
            const Color bottom{to_color({static_cast<float>(i + 1) / details::kHueSegments, 1.f, 1.f})};
            painter.FillGradient({hueBar.x, hueBar.y + segmentHeight * static_cast<float>(i), hueBar.width, segmentHeight},
                                 {top, top, bottom, bottom});
        }

        const auto drawMarker{[&painter](Vec2 center, Vec2 halfSize, Color color)
        {
            const Rect  outer{center.x - halfSize.x, center.y - halfSize.y, 2.f * halfSize.x, 2.f * halfSize.y};
            const float radius{std::min(halfSize.x, halfSize.y)};
            painter.FillRect(outer, details::kWhite, radius);
            painter.FillRect(outer.Inset(Edges::all(details::kMarkerBorder)), color, radius - details::kMarkerBorder);
        }};
        drawMarker({hueBar.x + hueBar.width / 2.f, hueBar.y + hueBar.height * mHsv.hue},
                   {hueBar.width / 2.f + details::kMarkerBorder, details::kMarkerRadius - 1.f}, hue);
        drawMarker({field.x + field.width * mHsv.saturation, field.y + field.height * (1.f - mHsv.value)},
                   {details::kMarkerRadius, details::kMarkerRadius}, to_color(mHsv));
    }

    void ColorPicker::HandlePress(Vec2 position, int clickCount)
    {
        mDraggingHue = position.x >= GetHueBounds().x - details::kGap / 2.f;
        HandleDrag(position);
    }

    void ColorPicker::HandleDrag(Vec2 position)
    {
        auto        hsv{mHsv};
        const Rect  area{mDraggingHue ? GetHueBounds() : GetFieldBounds()};
        const float vertical{details::to_progress(position.y, area.y, area.height)};
        if (mDraggingHue)
            hsv.hue = vertical;
        else
        {
            hsv.saturation = details::to_progress(position.x, area.x, area.width);
            hsv.value = 1.f - vertical;
        }
        Pick(hsv);
    }

    bool ColorPicker::HandleKey(const KeyPressed& event)
    {
        auto        hsv{mHsv};
        const float up{event.key == Key::Up ? details::kKeyboardStep : -details::kKeyboardStep};
        switch (event.key)
        {
            case Key::Left: hsv.saturation -= details::kKeyboardStep; break;
            case Key::Right: hsv.saturation += details::kKeyboardStep; break;
            case Key::Up:
            case Key::Down:
                // The hue bar starts at the top while the value starts at the bottom.
                if (event.shift)
                    hsv.hue -= up;
                else
                    hsv.value += up;
                break;
            default: return false;
        }
        Pick({std::clamp(hsv.hue, 0.f, 1.f), std::clamp(hsv.saturation, 0.f, 1.f), std::clamp(hsv.value, 0.f, 1.f)});
        return true;
    }

    Rect ColorPicker::GetFieldBounds() const
    {
        const auto& bounds{GetBounds()};
        return {bounds.x, bounds.y, std::max(0.f, bounds.width - details::kHueWidth - details::kGap), bounds.height};
    }

    Rect ColorPicker::GetHueBounds() const
    {
        const auto& bounds{GetBounds()};
        return {bounds.x + bounds.width - details::kHueWidth, bounds.y, details::kHueWidth, bounds.height};
    }

    void ColorPicker::Pick(const Hsv& hsv)
    {
        const auto previous{GetColor()};
        mHsv = hsv;
        InvalidatePaint();
        if (GetColor() == previous)
            return;

        // Copied because the handler may replace itself.
        if (const auto onChange{mOnChange})
            onChange(GetColor());
    }
}
