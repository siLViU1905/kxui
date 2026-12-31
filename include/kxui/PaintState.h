#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

#include "kxui/Geometry.h"

namespace kxui
{
    class Painter;
    enum class IconId : uint8_t;

    // What a widget passes to the function that draws it in place of its own look. Only valid during the call. The size of
    // the widget and its reaction to the user stay the same, so what the theme says about sizes still applies.
    struct PaintState
    {
        Rect bounds;
        // A disabled widget is already faded by its opacity.
        bool enabled{true};
        // Draws the usual look, for functions that only add something below or above it.
        std::function<void()> paintDefault;
    };

    // The amounts go from 0 to 1 as the state becomes active.
    struct ControlState : PaintState
    {
        float hover{};
        float press{};
        // Follows the keyboard focus. The function has to show it, because the usual ring is part of the look.
        float focus{};
    };

    struct ButtonState : ControlState
    {
        std::string_view      text;
        // The usual place of the text, which is centered together with the icon.
        Vec2                  textPosition;
        std::optional<IconId> icon;
        Rect                  iconBounds;
    };

    struct CheckboxState : ControlState
    {
        std::string_view text;
        Vec2             textPosition;
        // The usual place of the box.
        Rect             box;
        // Goes from 0 to 1 as the check mark appears.
        float            checked{};
    };

    // One option of a RadioGroup.
    struct RadioState : ControlState
    {
        size_t           index{};
        std::string_view text;
        Vec2             textPosition;
        // The usual place of the circle.
        Rect             circle;
        // Goes from 0 to 1 as the option becomes the selected one.
        float            selected{};
    };

    struct SliderState : ControlState
    {
        float value{};
        // Where the value lies in the range, from 0 to 1.
        float progress{};
        Rect  track;
        // The center of the thumb. The pointer drags this point, so the thumb should be drawn here.
        Vec2  thumb;
    };

    // The closed field of a Dropdown.
    struct DropdownState : ControlState
    {
        // The selected option, or the placeholder while nothing is selected.
        std::string_view text;
        bool             placeholder{};
        Vec2             textPosition;
        // The space for the text, which can be longer. See Painter::PushClip.
        Rect             textClip;
        // The usual place of the arrow.
        Rect             chevron;
        // Whether the popup with the options is shown.
        bool             open{};
    };

    // One option in the popup of a Dropdown.
    struct OptionState : ControlState
    {
        size_t           index{};
        std::string_view text;
        Vec2             textPosition;
        bool             selected{};
    };

    // Also for a NumberInput, whose text is the number.
    struct TextInputState : ControlState
    {
        // The text, or the placeholder while it is empty. A password arrives as dots.
        std::string_view      text;
        bool                  placeholder{};
        bool                  readOnly{};
        // Empty while the text is valid. The widget draws the message itself, below these bounds.
        std::string_view      error;
        // Moves to the left when a long text scrolls.
        Vec2                  textPosition;
        // The space for the text, the selection and the caret.
        Rect                  textClip;
        std::optional<Rect>   selection;
        // Only set while the user can type.
        std::optional<Rect>   caret;
        // Draws the usual selection, text and caret, for functions that only replace the field around them.
        std::function<void()> paintText;
    };

    struct TextAreaState : ControlState
    {
        bool                  readOnly{};
        // Draws the text with the selection, the caret and the scroll bar.
        std::function<void()> paintText;
    };

    // The title of one tab of a Tabs widget.
    struct TabState : ControlState
    {
        size_t           index{};
        std::string_view text;
        Vec2             textPosition;
        bool             selected{};
        // The usual place of the line below the selected title.
        Rect             indicator;
    };

    // The title of a Collapsible.
    struct CollapsibleState : ControlState
    {
        std::string_view text;
        Vec2             textPosition;
        // The usual place of the arrow.
        Rect             arrow;
        // Goes from 0 to 1 as the content appears.
        float            expanded{};
    };

    // One visible node of a TreeView.
    struct TreeRowState : PaintState
    {
        uint64_t              id{};
        // 0 for the nodes at the top.
        size_t                depth{};
        std::string_view      text;
        Vec2                  textPosition;
        std::optional<IconId> icon;
        Rect                  iconBounds;
        // The usual place of the arrow. Only set for nodes with children. A click there expands or collapses the node.
        std::optional<Rect>   arrow;
        bool                  expanded{};
        bool                  selected{};
        bool                  hovered{};
    };

    // One visible row of a Table.
    struct TableRowState : PaintState
    {
        // The index of the host.
        size_t                row{};
        // Counts the rows as they are shown, for example to give every second one another color.
        size_t                position{};
        bool                  selected{};
        bool                  hovered{};
        // Whether the arrow keys start from this row. The function has to show it, like ControlState::focus.
        bool                  focused{};
        // Draws the cells, which are widgets of their own.
        std::function<void()> paintCells;
    };

    // The title of one column of a Table. It lies on top of the background that all titles share.
    struct TableTitleState : ControlState
    {
        size_t           column{};
        std::string_view text;
        Vec2             textPosition;
        // The space for the text, which can be longer.
        Rect             textClip;
        // Whether the table is sorted by this column.
        bool             sorted{};
        bool             descending{};
        // The usual place of the arrow. Empty unless sorted.
        Rect             sortIcon;
    };

    struct ProgressBarState : PaintState
    {
        // From 0 to 1, including the animation.
        float progress{};
    };
}
