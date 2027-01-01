#pragma once

#include <array>
#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "kxui/Menu.h"
#include "kxui/WidgetRef.h"
#include "kxui/widgets/Button.h"
#include "kxui/widgets/Checkbox.h"
#include "kxui/widgets/Collapsible.h"
#include "kxui/widgets/ColorEdit.h"
#include "kxui/widgets/ColorPicker.h"
#include "kxui/widgets/DockArea.h"
#include "kxui/widgets/Dropdown.h"
#include "kxui/widgets/Grid.h"
#include "kxui/widgets/Icon.h"
#include "kxui/widgets/Image.h"
#include "kxui/widgets/Label.h"
#include "kxui/widgets/LinearLayout.h"
#include "kxui/widgets/ListView.h"
#include "kxui/widgets/MenuBar.h"
#include "kxui/widgets/NumberInput.h"
#include "kxui/widgets/ProgressBar.h"
#include "kxui/widgets/PropertyGrid.h"
#include "kxui/widgets/RadioGroup.h"
#include "kxui/widgets/ScrollView.h"
#include "kxui/widgets/Slider.h"
#include "kxui/widgets/Splitter.h"
#include "kxui/widgets/Table.h"
#include "kxui/widgets/Tabs.h"
#include "kxui/widgets/TextArea.h"
#include "kxui/widgets/TextInput.h"
#include "kxui/widgets/TreeView.h"

namespace kxui
{
    template<typename T>
    concept BuildsWidget = requires(T builder)
    {
        { builder.Build() } -> std::convertible_to<std::unique_ptr<Widget>>;
    };

    template<std::derived_from<Widget> T>
    class WidgetBuilder
    {
    public:
        template<typename... Args>
        explicit WidgetBuilder(std::in_place_t, Args&&... args) : mWidget(std::make_unique<T>(std::forward<Args>(args)...))
        {
        }

        template<typename Self>
        Self&& Grow(this Self&& self, float grow = 1.f)
        {
            self.mWidget->SetGrow(grow);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Opacity(this Self&& self, float opacity)
        {
            self.mWidget->SetOpacity(opacity);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& FadeIn(this Self&& self, const Transition& transition = {})
        {
            self.mWidget->FadeIn(transition);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& SlideIn(this Self&& self, Vec2 offset, const Transition& transition = {})
        {
            self.mWidget->SlideIn(offset, transition);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Visible(this Self&& self, bool visible)
        {
            self.mWidget->SetVisible(visible);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Enabled(this Self&& self, bool enabled)
        {
            self.mWidget->SetEnabled(enabled);
            return std::forward<Self>(self);
        }

        // See Widget::SetStyle.
        template<typename Self>
        Self&& Style(this Self&& self, std::function<void(Theme&)> style)
        {
            self.mWidget->SetStyle(std::move(style));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Tooltip(this Self&& self, std::string tooltip)
        {
            self.mWidget->SetTooltip(std::move(tooltip));
            return std::forward<Self>(self);
        }

        // The function returns the payload when a drag starts, or nothing to refuse it.
        template<typename Self>
        Self&& Draggable(this Self&& self, std::function<std::optional<DragPayload>()> dragSource)
        {
            self.mWidget->SetDragSource(std::move(dragSource));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnDrop(this Self&& self, std::string type, std::function<void(const DragPayload&)> onDrop,
                      std::function<bool(const DragPayload&)> accepts = {})
        {
            self.mWidget->AddDropTarget({std::move(type), std::move(onDrop), std::move(accepts)});
            return std::forward<Self>(self);
        }

        // Opens the menu on a right click. Use Widget::SetOnContextMenu when the items change.
        template<typename Self>
        Self&& ContextMenu(this Self&& self, std::vector<MenuItem> items)
        {
            self.mWidget->SetOnContextMenu([widget = static_cast<Widget*>(self.mWidget.get()), items = std::move(items)](Vec2 position)
            {
                open_menu(*widget->GetContext(), *widget, items, {.placement = PopupPlacement::Position, .position = position});
            });
            return std::forward<Self>(self);
        }

        // Like the pointer below, but it becomes empty when the widget is removed.
        template<typename Self>
        Self&& Bind(this Self&& self, WidgetRef<T>& target)
        {
            target = WidgetRef<T>{*self.mWidget};
            return std::forward<Self>(self);
        }

        // Stores a non-owning pointer for changing the widget later. It is valid while the widget is in the tree.
        template<typename Self>
        Self&& Bind(this Self&& self, T*& target)
        {
            target = self.mWidget.get();
            return std::forward<Self>(self);
        }

        std::unique_ptr<T> Build()
        {
            return std::move(mWidget);
        }

    protected:
        std::unique_ptr<T> mWidget;
    };

    class LabelBuilder : public WidgetBuilder<Label>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self>
        Self&& FontSize(this Self&& self, float fontSize)
        {
            self.mWidget->SetFontSize(fontSize);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Font(this Self&& self, FontId font)
        {
            self.mWidget->SetFont(font);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& TextColor(this Self&& self, Color color)
        {
            self.mWidget->SetColor(color);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Wrap(this Self&& self, bool wrap)
        {
            self.mWidget->SetWrap(wrap);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Elide(this Self&& self, bool elide = true)
        {
            self.mWidget->SetElide(elide);
            return std::forward<Self>(self);
        }
    };

    class ButtonBuilder : public WidgetBuilder<Button>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the widget, while its size and its reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, Button::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Icon(this Self&& self, IconId icon)
        {
            self.mWidget->SetIcon(icon);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnClick(this Self&& self, Button::OnClick onClick)
        {
            self.mWidget->SetOnClick(std::move(onClick));
            return std::forward<Self>(self);
        }
    };

    class CheckboxBuilder : public WidgetBuilder<Checkbox>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the widget, while its size and its reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, Checkbox::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Checked(this Self&& self, bool checked = true)
        {
            self.mWidget->SetChecked(checked);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, Checkbox::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }
    };

    class DropdownBuilder : public WidgetBuilder<Dropdown>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the widget, while its size and its reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, Dropdown::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        // The same for every option in the popup.
        template<typename Self>
        Self&& PaintOption(this Self&& self, Dropdown::OptionPaintFunction paint)
        {
            self.mWidget->SetOptionPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Selected(this Self&& self, size_t index)
        {
            self.mWidget->SetSelected(index);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Placeholder(this Self&& self, std::string placeholder)
        {
            self.mWidget->SetPlaceholder(std::move(placeholder));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Width(this Self&& self, float width)
        {
            self.mWidget->SetWidth(width);
            return std::forward<Self>(self);
        }

        // Filters the options while the user types.
        template<typename Self>
        Self&& Searchable(this Self&& self, std::string placeholder = "Search")
        {
            self.mWidget->SetSearch(std::move(placeholder));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, Dropdown::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }
    };

    class ImageBuilder : public WidgetBuilder<Image>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self>
        Self&& Tint(this Self&& self, Color tint)
        {
            self.mWidget->SetTint(tint);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Radius(this Self&& self, const CornerRadii& radii)
        {
            self.mWidget->SetRadii(radii);
            return std::forward<Self>(self);
        }
    };

    class SliderBuilder : public WidgetBuilder<Slider>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the widget, while its size and its reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, Slider::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Step(this Self&& self, float step)
        {
            self.mWidget->SetStep(step);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Value(this Self&& self, float value)
        {
            self.mWidget->SetValue(value);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Width(this Self&& self, float width)
        {
            self.mWidget->SetWidth(width);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, Slider::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }
    };

    class TextInputBuilder : public WidgetBuilder<TextInput>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the widget, while its size and its reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, TextInput::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Placeholder(this Self&& self, std::string placeholder)
        {
            self.mWidget->SetPlaceholder(std::move(placeholder));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Width(this Self&& self, float width)
        {
            self.mWidget->SetWidth(width);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Password(this Self&& self, bool password = true)
        {
            self.mWidget->SetPassword(password);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& ReadOnly(this Self&& self, bool readOnly = true)
        {
            self.mWidget->SetReadOnly(readOnly);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& MaxLength(this Self&& self, size_t maxLength)
        {
            self.mWidget->SetMaxLength(maxLength);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Filter(this Self&& self, TextInput::Filter filter)
        {
            self.mWidget->SetFilter(std::move(filter));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Error(this Self&& self, std::string error)
        {
            self.mWidget->SetError(std::move(error));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, TextInput::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnSubmit(this Self&& self, TextInput::OnSubmit onSubmit)
        {
            self.mWidget->SetOnSubmit(std::move(onSubmit));
            return std::forward<Self>(self);
        }
    };

    class ColorPickerBuilder : public WidgetBuilder<ColorPicker>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self>
        Self&& Alpha(this Self&& self, bool enabled = true)
        {
            self.mWidget->SetAlphaEnabled(enabled);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Size(this Self&& self, Vec2 size)
        {
            self.mWidget->SetSize(size);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, ColorPicker::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }
    };

    class ScrollViewBuilder : public WidgetBuilder<ScrollView>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self>
        Self&& Height(this Self&& self, float height)
        {
            self.mWidget->SetHeight(height);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& MaxHeight(this Self&& self, float height)
        {
            self.mWidget->SetMaxHeight(height);
            return std::forward<Self>(self);
        }

        // See ScrollView::SetHorizontalScrolling.
        template<typename Self>
        Self&& Horizontal(this Self&& self, bool enabled = true)
        {
            self.mWidget->SetHorizontalScrolling(enabled);
            return std::forward<Self>(self);
        }
    };

    template<std::derived_from<Container> T>
    class ContainerBuilder : public WidgetBuilder<T>
    {
    public:
        using WidgetBuilder<T>::WidgetBuilder;

        template<typename Self>
        Self&& Padding(this Self&& self, float padding)
        {
            return std::forward<Self>(self).Padding(Edges::all(padding));
        }

        template<typename Self>
        Self&& Padding(this Self&& self, const Edges& padding)
        {
            self.mWidget->SetPadding(padding);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Background(this Self&& self, Color color, const CornerRadii& radii = {})
        {
            self.mWidget->SetBackground(color, radii);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& DropShadow(this Self&& self, const Shadow& shadow = {})
        {
            self.mWidget->SetShadow(shadow);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Child(this Self&& self, std::unique_ptr<Widget> child)
        {
            self.mWidget->AddChild(std::move(child));
            return std::forward<Self>(self);
        }

        template<typename Self, BuildsWidget Builder>
        Self&& Child(this Self&& self, Builder child)
        {
            return std::forward<Self>(self).Child(std::unique_ptr<Widget>{child.Build()});
        }
    };

    template<std::derived_from<LinearLayout> T>
    class LinearLayoutBuilder : public ContainerBuilder<T>
    {
    public:
        using ContainerBuilder<T>::ContainerBuilder;

        template<typename Self>
        Self&& Spacing(this Self&& self, float spacing)
        {
            self.mWidget->SetSpacing(spacing);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& MinWidth(this Self&& self, float width)
        {
            self.mWidget->SetMinWidth(width);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& AlignItems(this Self&& self, Align align)
        {
            self.mWidget->SetAlign(align);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& JustifyItems(this Self&& self, Justify justify)
        {
            self.mWidget->SetJustify(justify);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& LayoutTransition(this Self&& self, const Transition& transition = {})
        {
            self.mWidget->SetLayoutTransition(transition);
            return std::forward<Self>(self);
        }
    };

    class GridBuilder : public ContainerBuilder<Grid>
    {
    public:
        using ContainerBuilder::ContainerBuilder;

        template<typename Self>
        Self&& Spacing(this Self&& self, float spacing)
        {
            return std::forward<Self>(self).Spacing(Vec2{spacing, spacing});
        }

        // Distance between columns and between rows.
        template<typename Self>
        Self&& Spacing(this Self&& self, Vec2 spacing)
        {
            self.mWidget->SetSpacing(spacing);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& AlignItems(this Self&& self, Align align)
        {
            self.mWidget->SetAlign(align);
            return std::forward<Self>(self);
        }
    };

    // A form has two columns, {0.f, 1.f}: the labels take what they need and the fields share the rest.
    inline GridBuilder grid(std::vector<float> columns)
    {
        return GridBuilder{std::in_place, std::move(columns)};
    }

    // As many equal columns as fit, each at least this wide.
    inline GridBuilder tile_grid(float minColumnWidth)
    {
        return GridBuilder{std::in_place, minColumnWidth};
    }

    class NumberInputBuilder : public WidgetBuilder<NumberInput>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the widget, while its size and its reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, NumberInput::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Range(this Self&& self, float min, float max)
        {
            self.mWidget->SetRange(min, max);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Step(this Self&& self, float step)
        {
            self.mWidget->SetStep(step);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Decimals(this Self&& self, int decimals)
        {
            self.mWidget->SetDecimals(decimals);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Width(this Self&& self, float width)
        {
            self.mWidget->SetWidth(width);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, NumberInput::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }
    };

    class TextAreaBuilder : public WidgetBuilder<TextArea>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the widget, while its size and its reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, TextArea::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Size(this Self&& self, Vec2 size)
        {
            self.mWidget->SetSize(size);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Placeholder(this Self&& self, std::string placeholder)
        {
            self.mWidget->SetPlaceholder(std::move(placeholder));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& ReadOnly(this Self&& self, bool readOnly = true)
        {
            self.mWidget->SetReadOnly(readOnly);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& MaxLength(this Self&& self, size_t maxLength)
        {
            self.mWidget->SetMaxLength(maxLength);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, TextArea::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }
    };

    class ColorEditBuilder : public LinearLayoutBuilder<ColorEdit>
    {
    public:
        using LinearLayoutBuilder::LinearLayoutBuilder;

        template<typename Self>
        Self&& Alpha(this Self&& self, bool enabled = true)
        {
            self.mWidget->SetAlphaEnabled(enabled);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, ColorEdit::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }
    };

    inline NumberInputBuilder number_input(float value)
    {
        return NumberInputBuilder{std::in_place, value};
    }

    inline TextAreaBuilder text_area(std::string text = {})
    {
        return TextAreaBuilder{std::in_place, std::move(text)};
    }

    inline ColorEditBuilder color_edit(Color color)
    {
        return ColorEditBuilder{std::in_place, color};
    }

    class PropertyGridBuilder : public WidgetBuilder<PropertyGrid>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self>
        Self&& Category(this Self&& self, std::string title, bool expanded = true)
        {
            self.mWidget->AddCategory(std::move(title), expanded);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Number(this Self&& self, std::string name, PropertyValue<float> value, const NumberOptions& options = {})
        {
            self.mWidget->AddNumber(std::move(name), std::move(value), options);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Switch(this Self&& self, std::string name, PropertyValue<bool> value)
        {
            self.mWidget->AddSwitch(std::move(name), std::move(value));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Text(this Self&& self, std::string name, PropertyValue<std::string> value)
        {
            self.mWidget->AddText(std::move(name), std::move(value));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Choice(this Self&& self, std::string name, std::vector<std::string> options, PropertyValue<size_t> value)
        {
            self.mWidget->AddChoice(std::move(name), std::move(options), std::move(value));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Color(this Self&& self, std::string name, PropertyValue<kxui::Color> value, bool alpha = false)
        {
            self.mWidget->AddColor(std::move(name), std::move(value), alpha);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Vector(this Self&& self, std::string name, PropertyValue<std::array<float, 3>> value, const NumberOptions& options = {})
        {
            self.mWidget->AddVector(std::move(name), std::move(value), options);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Property(this Self&& self, CustomProperty property)
        {
            self.mWidget->AddProperty(std::move(property));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& NameShare(this Self&& self, float share)
        {
            self.mWidget->SetNameShare(share);
            return std::forward<Self>(self);
        }
    };

    inline PropertyGridBuilder property_grid()
    {
        return PropertyGridBuilder{std::in_place};
    }

    class ProgressBarBuilder : public WidgetBuilder<ProgressBar>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the widget, while its size and its reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, ProgressBar::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Width(this Self&& self, float width)
        {
            self.mWidget->SetWidth(width);
            return std::forward<Self>(self);
        }
    };

    inline ProgressBarBuilder progress_bar(float value)
    {
        return ProgressBarBuilder{std::in_place, value};
    }

    class RadioGroupBuilder : public LinearLayoutBuilder<RadioGroup>
    {
    public:
        using LinearLayoutBuilder::LinearLayoutBuilder;

        // Replaces the look of the widget, while its size and its reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, RadioGroup::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Selected(this Self&& self, size_t index)
        {
            self.mWidget->SetSelected(index);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, RadioGroup::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }
    };

    inline RadioGroupBuilder radio_group(const std::vector<std::string>& options)
    {
        return RadioGroupBuilder{std::in_place, options};
    }

    class CollapsibleBuilder : public WidgetBuilder<Collapsible>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the title, while its size and its reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, Collapsible::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Expanded(this Self&& self, bool expanded = true)
        {
            self.mWidget->SetExpanded(expanded);
            return std::forward<Self>(self);
        }
    };

    template<BuildsWidget Builder>
    CollapsibleBuilder collapsible(std::string title, Builder content)
    {
        return CollapsibleBuilder{std::in_place, std::move(title), content.Build()};
    }

    class TabsBuilder : public LinearLayoutBuilder<Tabs>
    {
    public:
        using LinearLayoutBuilder::LinearLayoutBuilder;

        // Replaces the look of the titles, while their size and their reactions stay. See PaintState.h.
        template<typename Self>
        Self&& Paint(this Self&& self, Tabs::PaintFunction paint)
        {
            self.mWidget->SetPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self, BuildsWidget Builder>
        Self&& Tab(this Self&& self, std::string title, Builder content)
        {
            self.mWidget->AddTab(std::move(title), content.Build());
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Selected(this Self&& self, size_t index)
        {
            self.mWidget->SetSelected(index);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, Tabs::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }
    };

    inline TabsBuilder tabs()
    {
        return TabsBuilder{std::in_place};
    }

    class TreeViewBuilder : public WidgetBuilder<TreeView>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the nodes, while their size and their reactions stay. See PaintState.h.
        template<typename Self>
        Self&& PaintRow(this Self&& self, TreeView::RowPaintFunction paint)
        {
            self.mWidget->SetRowPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Selected(this Self&& self, uint64_t id)
        {
            self.mWidget->SetSelected(id);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnSelect(this Self&& self, TreeView::OnSelect onSelect)
        {
            self.mWidget->SetOnSelect(std::move(onSelect));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnOpen(this Self&& self, TreeView::OnSelect onOpen)
        {
            self.mWidget->SetOnOpen(std::move(onOpen));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& DraggableNodes(this Self&& self, std::function<std::optional<DragPayload>(uint64_t)> dragSource)
        {
            self.mWidget->SetNodeDragSource(std::move(dragSource));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnNodeDrop(this Self&& self, NodeDropTarget target)
        {
            self.mWidget->AddNodeDropTarget(std::move(target));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnNodeMenu(this Self&& self, TreeView::OnNodeMenu onNodeMenu)
        {
            self.mWidget->SetOnNodeMenu(std::move(onNodeMenu));
            return std::forward<Self>(self);
        }
    };

    inline TreeViewBuilder tree_view(std::vector<TreeNode> nodes)
    {
        return TreeViewBuilder{std::in_place, std::move(nodes)};
    }

    class SplitterBuilder : public WidgetBuilder<Splitter>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self>
        Self&& Ratio(this Self&& self, float ratio)
        {
            self.mWidget->SetRatio(ratio);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& MinSize(this Self&& self, float size)
        {
            self.mWidget->SetMinSize(size);
            return std::forward<Self>(self);
        }
    };

    // Side by side.
    template<BuildsWidget First, BuildsWidget Second>
    SplitterBuilder split_row(First first, Second second)
    {
        return SplitterBuilder{std::in_place, Splitter::Direction::Horizontal, first.Build(), second.Build()};
    }

    // On top of each other.
    template<BuildsWidget First, BuildsWidget Second>
    SplitterBuilder split_column(First first, Second second)
    {
        return SplitterBuilder{std::in_place, Splitter::Direction::Vertical, first.Build(), second.Build()};
    }

    class ListViewBuilder : public WidgetBuilder<ListView>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self>
        Self&& Height(this Self&& self, float height)
        {
            self.mWidget->SetHeight(height);
            return std::forward<Self>(self);
        }
    };

    // Calls buildRow with the index of each row that becomes visible. It returns a builder.
    template<typename BuildRow>
        requires BuildsWidget<std::invoke_result_t<BuildRow, size_t>>
    ListViewBuilder list_view(size_t count, float rowHeight, BuildRow buildRow)
    {
        return ListViewBuilder{std::in_place, count, rowHeight, [buildRow = std::move(buildRow)](size_t index)
        {
            return std::unique_ptr<Widget>{buildRow(index).Build()};
        }};
    }

    class TableBuilder : public WidgetBuilder<Table>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        // Replaces the look of the rows, while their size and their reactions stay. See PaintState.h.
        template<typename Self>
        Self&& PaintRow(this Self&& self, Table::RowPaintFunction paint)
        {
            self.mWidget->SetRowPaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        // The same for the titles of the columns.
        template<typename Self>
        Self&& PaintTitle(this Self&& self, Table::TitlePaintFunction paint)
        {
            self.mWidget->SetTitlePaintFunction(std::move(paint));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Height(this Self&& self, float height)
        {
            self.mWidget->SetHeight(height);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& RowHeight(this Self&& self, float height)
        {
            self.mWidget->SetRowHeight(height);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Sort(this Self&& self, const TableSort& sort)
        {
            self.mWidget->SetSort(sort);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Selection(this Self&& self, RowSelection mode)
        {
            self.mWidget->SetSelectionMode(mode);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& SelectedRows(this Self&& self, const std::vector<size_t>& rows)
        {
            self.mWidget->SetSelectedRows(rows);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnSort(this Self&& self, Table::OnSort onSort)
        {
            self.mWidget->SetOnSort(std::move(onSort));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnSelect(this Self&& self, Table::OnSelect onSelect)
        {
            self.mWidget->SetOnSelect(std::move(onSelect));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnOpen(this Self&& self, Table::OnOpen onOpen)
        {
            self.mWidget->SetOnOpen(std::move(onOpen));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnRowMenu(this Self&& self, Table::OnRowMenu onRowMenu)
        {
            self.mWidget->SetOnRowMenu(std::move(onRowMenu));
            return std::forward<Self>(self);
        }
    };

    // Calls buildCell with the row and the column of each cell that becomes visible. It returns a builder or a text.
    template<typename BuildCell>
        requires BuildsWidget<std::invoke_result_t<BuildCell, size_t, size_t>> ||
                 std::constructible_from<std::string, std::invoke_result_t<BuildCell, size_t, size_t>>
    TableBuilder table(std::vector<TableColumn> columns, size_t rowCount, BuildCell buildCell)
    {
        return TableBuilder{std::in_place, std::move(columns), rowCount, [buildCell = std::move(buildCell)](size_t row, size_t column)
        {
            if constexpr (BuildsWidget<std::invoke_result_t<BuildCell, size_t, size_t>>)
                return std::unique_ptr<Widget>{buildCell(row, column).Build()};
            else
                return std::unique_ptr<Widget>{LabelBuilder{std::in_place, std::string{buildCell(row, column)}}.Elide().Build()};
        }};
    }

    class DockAreaBuilder : public WidgetBuilder<DockArea>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self, BuildsWidget Builder>
        Self&& Panel(this Self&& self, std::string title, Builder content, const DockOptions& options = {})
        {
            self.mWidget->AddPanel(std::move(title), content.Build(), options);
            return std::forward<Self>(self);
        }

        // Has to come before the panels.
        template<typename Self>
        Self&& WindowsOnly(this Self&& self)
        {
            self.mWidget->SetWindowsOnly(true);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnClose(this Self&& self, DockArea::OnClose onClose)
        {
            self.mWidget->SetOnClose(std::move(onClose));
            return std::forward<Self>(self);
        }
    };

    inline DockAreaBuilder dock_area()
    {
        return DockAreaBuilder{std::in_place};
    }

    class IconBuilder : public WidgetBuilder<Icon>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self>
        Self&& Size(this Self&& self, float size)
        {
            self.mWidget->SetSize(size);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& IconColor(this Self&& self, Color color)
        {
            self.mWidget->SetColor(color);
            return std::forward<Self>(self);
        }
    };

    class MenuBarBuilder : public LinearLayoutBuilder<MenuBar>
    {
    public:
        using LinearLayoutBuilder::LinearLayoutBuilder;

        template<typename Self>
        Self&& Menu(this Self&& self, std::string title, std::vector<MenuItem> items)
        {
            self.mWidget->AddMenu(std::move(title), std::move(items));
            return std::forward<Self>(self);
        }
    };

    inline IconBuilder icon(IconId icon)
    {
        return IconBuilder{std::in_place, icon};
    }

    inline MenuBarBuilder menu_bar()
    {
        return MenuBarBuilder{std::in_place};
    }

    inline LabelBuilder label(std::string text)
    {
        return LabelBuilder{std::in_place, std::move(text)};
    }

    inline ButtonBuilder button(std::string text)
    {
        return ButtonBuilder{std::in_place, std::move(text)};
    }

    inline CheckboxBuilder checkbox(std::string text)
    {
        return CheckboxBuilder{std::in_place, std::move(text)};
    }

    inline DropdownBuilder dropdown(std::vector<std::string> options)
    {
        return DropdownBuilder{std::in_place, std::move(options)};
    }

    inline ImageBuilder image(TextureId texture, Vec2 size)
    {
        return ImageBuilder{std::in_place, texture, size};
    }

    inline SliderBuilder slider(float min, float max)
    {
        return SliderBuilder{std::in_place, min, max};
    }

    inline TextInputBuilder text_input(std::string text = {})
    {
        return TextInputBuilder{std::in_place, std::move(text)};
    }

    inline ColorPickerBuilder color_picker(Color color)
    {
        return ColorPickerBuilder{std::in_place, color};
    }

    inline ScrollViewBuilder scroll_view(std::unique_ptr<Widget> content)
    {
        return ScrollViewBuilder{std::in_place, std::move(content)};
    }

    template<BuildsWidget Builder>
    ScrollViewBuilder scroll_view(Builder content)
    {
        return ScrollViewBuilder{std::in_place, content.Build()};
    }

    inline LinearLayoutBuilder<Row> row()
    {
        return LinearLayoutBuilder<Row>{std::in_place};
    }

    inline LinearLayoutBuilder<Column> column()
    {
        return LinearLayoutBuilder<Column>{std::in_place};
    }
}
