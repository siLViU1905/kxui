#pragma once

#include <optional>

#include "kxui/FontId.h"
#include "kxui/Geometry.h"
#include "kxui/ModuleStyles.h"

namespace kxui
{
    // The styles of single widgets. An empty color follows the color of the theme named next to it.

    struct CheckboxStyle
    {
        float size{20.f};
        float radius{5.f};
        float borderWidth{1.f};
        float markWidth{2.f};
        float textGap{10.f};

        std::optional<Color> background; // Theme::field
        std::optional<Color> border;     // Theme::fieldBorder
        std::optional<Color> fill;       // Theme::accent
        std::optional<Color> mark;       // Theme::thumb
    };

    struct RadioStyle
    {
        float size{20.f};
        float dotRadius{4.5f};
        float borderWidth{1.f};
        float textGap{10.f};

        std::optional<Color> background; // Theme::field
        std::optional<Color> border;     // Theme::fieldBorder
        std::optional<Color> fill;       // Theme::accent
        std::optional<Color> dot;        // Theme::thumb
    };

    struct SliderStyle
    {
        // The slider gets taller when the thumb needs more.
        float                height{24.f};
        float                trackHeight{6.f};
        // Empty makes the ends round.
        std::optional<float> trackRadius;
        float                thumbRadius{8.f};
        float                thumbHoverGrowth{2.f};

        std::optional<Color> track; // Theme::fieldBorder
        std::optional<Color> fill;  // Theme::accent
        std::optional<Color> thumb; // Theme::thumb
    };

    struct ProgressBarStyle
    {
        float                height{8.f};
        // Empty makes the ends round.
        std::optional<float> radius;

        std::optional<Color> track; // Theme::fieldBorder
        std::optional<Color> fill;  // Theme::accent
    };

    struct ScrollBarStyle
    {
        // The space that the bar takes from the view.
        float                width{12.f};
        float                thumbWidth{6.f};
        float                thumbHoverGrowth{3.f};
        float                minThumbLength{24.f};
        // Empty makes the ends round.
        std::optional<float> radius;

        std::optional<Color> thumb;        // Theme::fieldBorder
        std::optional<Color> thumbHovered; // Theme::placeholder
    };

    // The bar between two areas of a Splitter or a DockArea, and between the columns of a Table.
    struct SplitterStyle
    {
        float thickness{6.f};
        float lineWidth{2.f};

        std::optional<Color> line; // Theme::accent
    };

    struct CollapsibleStyle
    {
        float iconSize{16.f};
        float iconGap{6.f};
        float contentGap{6.f};
        // Seconds. Zero turns the animation off.
        float duration{0.18f};

        std::optional<Color> header;        // Theme::button
        std::optional<Color> headerHovered; // Theme::buttonHovered
    };

    // The titles of Tabs and DockArea.
    struct TabStyle
    {
        float closeIconSize{14.f};
        float closeIconGap{8.f};
        float indicatorHeight{2.f};
        // Distance from the indicator to both sides of the title.
        float indicatorInset{4.f};

        std::optional<Color> indicator; // Theme::accent
    };

    struct DropdownStyle
    {
        Vec2  chevronSize{10.f, 5.f};
        float chevronStroke{1.75f};
        float chevronGap{12.f};

        std::optional<Color> chevron; // Theme::placeholder
    };

    // The message below a TextInput.
    struct FieldErrorStyle
    {
        float gap{4.f};
        // Relative to Theme::fontSize.
        float fontScale{0.875f};
    };

    struct MenuStyle
    {
        float iconSize{16.f};
        // The space for the check mark on the left and for the arrow of a submenu on the right.
        float markWidth{24.f};
        float arrowWidth{20.f};
        float shortcutGap{32.f};
        float separatorHeight{9.f};
        // Of open_command_palette, and its distance to the upper edge of the window.
        float paletteWidth{480.f};
        float paletteTop{80.f};
    };

    // The dialogs of open_message.
    struct DialogStyle
    {
        float radius{12.f};
        float minWidth{360.f};
        float padding{20.f};
        float spacing{14.f};
        float buttonSpacing{8.f};
        // Seconds. Zero turns the animation off.
        float duration{0.15f};
    };

    // The messages of Context::ShowToast.
    struct ToastStyle
    {
        float  radius{8.f};
        // Longer texts wrap.
        float  maxWidth{380.f};
        // To the edges of the window.
        float  margin{16.f};
        // Between the messages, and between the text and the buttons.
        float  spacing{10.f};
        Edges  padding{Edges::symmetric(12.f, 8.f)};
        float  barWidth{4.f};
        // The oldest message closes when there are more.
        size_t maxCount{4};
        // Seconds. Zero turns the animation off.
        float  duration{0.18f};
    };

    struct TooltipStyle
    {
        Edges padding{Edges::symmetric(10.f, 6.f)};
        float maxWidth{320.f};
        // Relative to Theme::fontSize.
        float fontScale{0.875f};
    };

    struct TreeStyle
    {
        // Above and below the text of a row.
        float rowPadding{5.f};
        float indent{18.f};
        float iconSize{16.f};
        float iconGap{6.f};
    };

    struct TableStyle
    {
        Edges titlePadding{Edges::symmetric(8.f, 6.f)};
        // On both sides of a cell.
        float cellPadding{8.f};
        // Above and below the text of a row, unless Table::SetRowHeight fixes the height.
        float rowPadding{5.f};
        float sortIconSize{12.f};
        float sortIconGap{4.f};

        std::optional<Color> header; // Theme::button
        std::optional<Color> stripe; // Theme::text, almost transparent
    };

    // The titles of the categories have the colors of a Collapsible.
    struct PropertyGridStyle
    {
        float rowGap{4.f};
        // The part of the width that the names take, from 0 to 1.
        float nameShare{0.4f};
        // Puts the names behind the editors.
        bool  namesOnRight{};
        float namePadding{8.f};
        Edges categoryPadding{Edges::symmetric(8.f, 5.f)};
        // The button that goes back to the default value, and its distance to the editor.
        float resetWidth{24.f};
        float resetIconSize{14.f};
        float resetGap{4.f};
    };

    struct ColorPickerStyle
    {
        float barWidth{20.f};
        float barGap{12.f};
        float markerRadius{7.f};
        float markerBorderWidth{2.f};
    };

    struct DockStyle
    {
        float contentPadding{8.f};
        // Around and between the titles.
        float tabInset{4.f};
        // The edge of a floating window that resizes it.
        float resizeBorder{5.f};
        // The markers that show where a dragged panel can go.
        float markerSize{36.f};
        float markerGap{4.f};
    };

    struct Theme
    {
        // Used for all text, unless a label has a font of its own.
        FontId font{FontId::Default};
        float fontSize{16.f};
        float buttonRadius{6.f};
        float buttonIconSize{16.f};
        float buttonIconGap{8.f};
        float fieldRadius{6.f};
        float fieldBorderWidth{1.f};
        float caretWidth{1.5f};
        float popupBorderWidth{1.f};
        // Around the items of dropdowns and menus, which scroll when they are higher than the maximum.
        float popupPadding{4.f};
        float popupMaxHeight{320.f};
        // Seconds until a dropdown or menu is fully open. Zero turns the animation off.
        float popupDuration{0.12f};
        float focusRingWidth{2.f};
        float disabledOpacity{0.4f};
        // Seconds a control takes to react to hover, press and focus. Zero turns the animation off.
        float interactionDuration{0.12f};
        // Seconds the pointer has to rest on a widget before its tooltip shows.
        float tooltipDelay{0.5f};
        Edges buttonPadding{Edges::symmetric(16.f, 8.f)};
        Edges fieldPadding{Edges::symmetric(10.f, 8.f)};

        Color text{230, 232, 238};
        Color button{58, 64, 82};
        Color buttonHovered{74, 82, 106};
        Color buttonPressed{46, 51, 66};
        Color focusRing{104, 151, 255};
        Color accent{92, 140, 245};
        Color thumb{230, 232, 238};
        Color field{22, 24, 32};
        Color fieldBorder{66, 72, 92};
        Color popup{40, 44, 58};
        Color popupBorder{72, 79, 101};
        // Drawn over everything below a modal popup.
        Color backdrop{0, 0, 0, 140};
        Color placeholder{128, 136, 156};
        Color selection{92, 140, 245, 110};
        // The border and the message of a field whose text is not valid.
        Color error{222, 88, 88};

        CheckboxStyle     checkbox;
        RadioStyle        radio;
        SliderStyle       slider;
        ProgressBarStyle  progressBar;
        ScrollBarStyle    scrollBar;
        SplitterStyle     splitter;
        CollapsibleStyle  collapsible;
        TabStyle          tab;
        DropdownStyle     dropdown;
        FieldErrorStyle   fieldError;
        MenuStyle         menu;
        DialogStyle       dialog;
        ToastStyle        toast;
        TooltipStyle      tooltip;
        TreeStyle         tree;
        TableStyle        table;
        PropertyGridStyle propertyGrid;
        ColorPickerStyle  colorPicker;
        DockStyle         dock;
        // NodeStyle, ChartStyle and GizmoStyle, which belong to libraries of their own.
        ModuleStyles      modules;
    };
}
