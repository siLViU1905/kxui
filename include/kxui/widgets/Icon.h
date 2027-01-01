#pragma once

#include <optional>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    enum class IconId : uint8_t
    {
        Check,
        Close,
        Plus,
        Minus,
        ChevronUp,
        ChevronDown,
        ChevronLeft,
        ChevronRight,
        ArrowUp,
        ArrowDown,
        ArrowLeft,
        ArrowRight,
        Menu,
        Search,
        Folder,
        File,
        Trash,
        Edit,
        Play,
        Pause,
        Warning,
        Reset
    };

    // Built-in icons are drawn as lines, so they stay sharp at every size.
    void paint_icon(Painter& painter, IconId icon, const Rect& bounds, Color color);

    class Icon : public Widget
    {
    public:
        explicit Icon(IconId icon);

        void SetIcon(IconId icon);
        void SetSize(float size);
        // Unset follows the text color of the theme.
        void SetColor(std::optional<Color> color);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;

    private:
        IconId               mIcon;
        float                mSize;
        std::optional<Color> mColor;
    };
}
