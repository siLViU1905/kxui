#include "kxui/widgets/ColorPicker.h"

#include <algorithm>
#include <cmath>

namespace kxui
{
    namespace details
    {
        constexpr float kKeyboardStep{0.02f};
        constexpr int   kHueSegments{6};
        constexpr Color kWhite{255, 255, 255};
        constexpr Color kBlack{0, 0, 0};
        constexpr Color kClear{0, 0, 0, 0};
        constexpr Color kChecker{190, 190, 190};

        float to_progress(float value, float start, float length)
        {
            return length > 0.f ? std::clamp((value - start) / length, 0.f, 1.f) : 0.f;
        }
    }

    ColorPicker::ColorPicker(Color color) : mHsv(to_hsv(color)),
                                            mAlpha(color.a),
                                            mSize{220.f, 180.f},
                                            mAlphaEnabled(false),
                                            mDragged(Part::Field)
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

    void ColorPicker::SetAlphaEnabled(bool enabled)
    {
        mAlphaEnabled = enabled;
        InvalidatePaint();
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
        const auto& style{painter.GetTheme().colorPicker};
        const Rect  field{GetPartBounds(Part::Field)};
        const Rect  hueBar{GetPartBounds(Part::Hue)};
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

        const auto drawMarker{[&painter, &style](Vec2 center, Vec2 halfSize, Color color)
        {
            const Rect  outer{center.x - halfSize.x, center.y - halfSize.y, 2.f * halfSize.x, 2.f * halfSize.y};
            const float radius{std::min(halfSize.x, halfSize.y)};
            painter.FillRect(outer, details::kWhite, radius);
            painter.FillRect(outer.Inset(Edges::all(style.markerBorderWidth)), color,
                             std::max(0.f, radius - style.markerBorderWidth));
        }};
        drawMarker({hueBar.x + hueBar.width / 2.f, hueBar.y + hueBar.height * mHsv.hue},
                   {hueBar.width / 2.f + style.markerBorderWidth, style.markerRadius - 1.f}, hue);
        if (mAlphaEnabled)
        {
            const Rect  alphaBar{GetPartBounds(Part::Alpha)};
            const Color opaque{to_color(mHsv)};
            const Color invisible{opaque.r, opaque.g, opaque.b, 0};
            const float tile{alphaBar.width / 2.f};
            painter.PushClip(alphaBar);
            painter.FillRect(alphaBar, details::kWhite);
            for (int row{}; static_cast<float>(row) * tile < alphaBar.height; ++row)
                painter.FillRect({alphaBar.x + (row % 2 ? tile : 0.f), alphaBar.y + static_cast<float>(row) * tile, tile, tile},
                                 details::kChecker);
            painter.PopClip();
            painter.FillGradient(alphaBar, {opaque, opaque, invisible, invisible});
            drawMarker({alphaBar.x + alphaBar.width / 2.f, alphaBar.y + alphaBar.height * (1.f - static_cast<float>(mAlpha) / 255.f)},
                       {alphaBar.width / 2.f + style.markerBorderWidth, style.markerRadius - 1.f}, opaque);
        }
        drawMarker({field.x + field.width * mHsv.saturation, field.y + field.height * (1.f - mHsv.value)},
                   {style.markerRadius, style.markerRadius}, to_color(mHsv));
    }

    void ColorPicker::HandlePress(Vec2 position, int clickCount)
    {
        const float gap{GetTheme().colorPicker.barGap};
        mDragged = Part::Field;
        for (const auto part : {Part::Hue, Part::Alpha})
            if ((part == Part::Hue || mAlphaEnabled) && position.x >= GetPartBounds(part).x - gap / 2.f)
                mDragged = part;
        HandleDrag(position);
    }

    bool ColorPicker::HandlesDragging() const
    {
        return true;
    }

    void ColorPicker::HandleDrag(Vec2 position)
    {
        auto        hsv{mHsv};
        auto        alpha{mAlpha};
        const Rect  area{GetPartBounds(mDragged)};
        const float vertical{details::to_progress(position.y, area.y, area.height)};
        switch (mDragged)
        {
            case Part::Field:
                hsv.saturation = details::to_progress(position.x, area.x, area.width);
                hsv.value = 1.f - vertical;
                break;
            case Part::Hue: hsv.hue = vertical; break;
            case Part::Alpha: alpha = static_cast<uint8_t>(std::lround((1.f - vertical) * 255.f)); break;
        }
        Pick(hsv, alpha);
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
        Pick({std::clamp(hsv.hue, 0.f, 1.f), std::clamp(hsv.saturation, 0.f, 1.f), std::clamp(hsv.value, 0.f, 1.f)}, mAlpha);
        return true;
    }

    Rect ColorPicker::GetPartBounds(Part part) const
    {
        const auto  style{GetTheme().colorPicker};
        const float barSpace{style.barWidth + style.barGap};
        const auto& bounds{GetBounds()};
        const float fieldWidth{std::max(0.f, bounds.width - barSpace * (mAlphaEnabled ? 2.f : 1.f))};
        if (part == Part::Field)
            return {bounds.x, bounds.y, fieldWidth, bounds.height};

        const float barX{bounds.x + fieldWidth + style.barGap + (part == Part::Alpha ? barSpace : 0.f)};
        return {barX, bounds.y, style.barWidth, bounds.height};
    }

    void ColorPicker::Pick(const Hsv& hsv, uint8_t alpha)
    {
        const auto previous{GetColor()};
        mHsv = hsv;
        mAlpha = alpha;
        InvalidatePaint();
        if (GetColor() == previous)
            return;

        // Copied because the handler may replace itself.
        if (const auto onChange{mOnChange})
            onChange(GetColor());
    }
}
