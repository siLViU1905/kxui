#include "kxui/widgets/PropertyGrid.h"

#include <algorithm>
#include <cmath>

#include "../Search.h"
#include "ColorField.h"
#include "SplitHandle.h"
#include "kxui/Builders.h"

namespace kxui
{
    namespace details
    {
        constexpr float kGridWidth{360.f};
        constexpr float kMinNameShare{0.15f};
        constexpr float kMaxNameShare{0.75f};
        // Of each field of a vector. They share the space of the row.
        constexpr float kComponentWidth{60.f};
        constexpr float kComponentGap{4.f};

        // The title of a category.
        class CategoryHeader : public Control
        {
        public:
            CategoryHeader(std::string title, std::function<void()> onToggle)
                : mTitle(std::move(title)), mOnToggle(std::move(onToggle)), mExpanded(true)
            {
            }

            void Activate() override
            {
                mOnToggle();
            }

            void SetExpanded(bool expanded)
            {
                mExpanded = expanded;
                InvalidatePaint();
            }

        protected:
            Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override
            {
                const auto& theme{layout.GetTheme()};
                const auto& padding{theme.propertyGrid.categoryPadding};
                return {std::min(maxWidth, kGridWidth), layout.MeasureText("", theme.fontSize).y + padding.Size().y};
            }

            void PaintContent(Painter& painter) const override
            {
                const auto& theme{painter.GetTheme()};
                const auto& style{theme.collapsible};
                const auto& bounds{GetBounds()};
                const Rect  content{bounds.Inset(theme.propertyGrid.categoryPadding)};
                const float text{content.x + style.iconSize + style.iconGap};
                PaintFocusRing(painter, bounds, theme.buttonRadius);
                painter.FillRect(bounds, mix(style.header.value_or(theme.button), style.headerHovered.value_or(theme.buttonHovered),
                                             GetHoverAmount()), theme.buttonRadius);
                paint_icon(painter, mExpanded ? IconId::ChevronDown : IconId::ChevronRight,
                           {content.x, bounds.y + (bounds.height - style.iconSize) / 2.f, style.iconSize, style.iconSize}, theme.text);
                painter.DrawString({text, content.y},
                                   GetLayoutContext().ElideText(mTitle, theme.fontSize, content.x + content.width - text),
                                   theme.fontSize, theme.text);
            }

        private:
            std::string           mTitle;
            std::function<void()> mOnToggle;
            bool                  mExpanded;
        };

        // Keeps its space while there is nothing to reset, so that the editors do not move.
        class ResetButton : public Control
        {
        public:
            explicit ResetButton(std::function<void()> onReset) : mOnReset(std::move(onReset)), mActive(false) {}

            bool IsInteractive() const override
            {
                return mActive;
            }

            void Activate() override
            {
                // Copied because the handler may replace the properties.
                if (const auto onReset{mOnReset})
                    onReset();
            }

            void SetActive(bool active)
            {
                if (std::exchange(mActive, active) != active)
                    InvalidatePaint();
            }

        protected:
            Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override
            {
                const float width{layout.GetTheme().propertyGrid.resetWidth};
                return {width, width};
            }

            void PaintContent(Painter& painter) const override
            {
                if (!mActive)
                    return;

                const auto& theme{painter.GetTheme()};
                const float size{theme.propertyGrid.resetIconSize};
                const auto& bounds{GetBounds()};
                const Vec2  position{bounds.Position() + (bounds.Size() - Vec2{size, size}) * 0.5f};
                PaintFocusRing(painter, bounds, theme.buttonRadius);
                painter.FillRect(bounds, fade_to(theme.buttonHovered, GetHoverAmount()), theme.buttonRadius);
                paint_icon(painter, IconId::Reset, {position.x, position.y, size, size}, mix(theme.placeholder, theme.text, GetHoverAmount()));
            }

        private:
            static Color fade_to(Color color, float amount)
            {
                color.a = static_cast<uint8_t>(static_cast<float>(color.a) * amount);
                return color;
            }

            std::function<void()> mOnReset;
            bool                  mActive;
        };

        // A name with its editor. Dragging the edge between them resizes the names of the whole grid.
        class PropertyRow : public Widget
        {
        public:
            PropertyRow(PropertyGrid& grid, std::string name, std::unique_ptr<Widget> editor, std::function<void()> onReset)
                : mGrid(grid), mName(std::move(name)), mNameWidth(0.f), mHeight(0.f), mRevealed(1.f)
            {
                auto reset{std::make_unique<ResetButton>(std::move(onReset))};
                mReset = reset.get();
                mChildren.push_back(std::move(editor));
                mChildren.push_back(std::move(reset));
                mChildren.push_back(std::make_unique<SplitHandle>(true, [this](Vec2 position)
                {
                    const auto& bounds{GetBounds()};
                    if (bounds.width <= 0.f)
                        return;
                    const float share{(position.x - bounds.x) / bounds.width};
                    mGrid.SetNameShare(GetTheme().propertyGrid.namesOnRight ? 1.f - share : share);
                }));
                for (const auto& child : mChildren)
                    Adopt(*child);
            }

            std::span<const std::unique_ptr<Widget>> GetChildren() const override
            {
                return mChildren;
            }

            void SetChanged(bool changed)
            {
                mReset->SetActive(changed);
            }

            // How much of the row shows, from 0 to 1. The rest is cut off at the bottom.
            void SetRevealed(float revealed)
            {
                if (std::exchange(mRevealed, revealed) != revealed)
                    InvalidateLayout();
            }

        protected:
            Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override
            {
                const auto& theme{layout.GetTheme()};
                const float width{std::min(maxWidth, kGridWidth)};
                mNameWidth = layout.MeasureText(mName, theme.fontSize).x;
                for (const auto& child : mChildren)
                    child->Measure(layout, GetEditorArea(theme, {0.f, 0.f, width, 0.f}).width);
                mHeight = std::max(layout.MeasureText("", theme.fontSize).y, mChildren.front()->GetDesiredSize().y);
                // Also takes back the gap to the next row, which would appear at once otherwise.
                return {width, std::lerp(-theme.propertyGrid.rowGap, mHeight, mRevealed)};
            }

            void ArrangeContent(const Rect&) override
            {
                constexpr float kTolerance{0.01f};

                const Rect  bounds{GetFullBounds()};
                const auto  theme{GetTheme()};
                const Rect  area{GetEditorArea(theme, bounds)};
                const float height{std::min(mChildren.front()->GetDesiredSize().y, bounds.height)};
                const float reset{theme.propertyGrid.resetWidth};
                const float handle{theme.splitter.thickness};
                mChildren[0]->Arrange({area.x, bounds.y + (bounds.height - height) / 2.f, area.width, height});
                mReset->Arrange({bounds.x + bounds.width - reset, bounds.y + (bounds.height - reset) / 2.f, reset, reset});
                const float edge{theme.propertyGrid.namesOnRight ? area.x + area.width : area.x - handle};
                mChildren[2]->Arrange({edge, bounds.y, handle, bounds.height});
                // Keeps a shortened name readable.
                SetTooltip(mNameWidth > GetNameArea(theme).width + kTolerance ? mName : "");
            }

            void PaintContent(Painter& painter) const override
            {
                if (GetBounds().height <= 0.f)
                    return;

                const bool clipped{mRevealed < 1.f};
                if (clipped)
                    painter.PushClip(GetBounds());

                const auto& theme{painter.GetTheme()};
                const Rect  area{GetNameArea(theme)};
                painter.DrawString(area.Position(), GetLayoutContext().ElideText(mName, theme.fontSize, area.width), theme.fontSize,
                                   theme.text);
                for (const auto& child : mChildren)
                    child->Paint(painter);
                if (clipped)
                    painter.PopClip();
            }

        private:
            // With the part that is cut off.
            Rect GetFullBounds() const
            {
                auto bounds{GetBounds()};
                if (mRevealed < 1.f)
                    bounds.height = mHeight;
                return bounds;
            }

            Rect GetEditorArea(const Theme& theme, const Rect& bounds) const
            {
                const auto& style{theme.propertyGrid};
                const float name{std::round(bounds.width * mGrid.GetNameShare())};
                if (style.namesOnRight)
                    return {bounds.x, bounds.y, std::max(0.f, bounds.width - name), bounds.height};
                return {bounds.x + name, bounds.y, std::max(0.f, bounds.width - name - style.resetWidth - style.resetGap), bounds.height};
            }

            Rect GetNameArea(const Theme& theme) const
            {
                const Rect  bounds{GetFullBounds()};
                const float padding{theme.propertyGrid.namePadding};
                const float line{GetLayoutContext().MeasureText("", theme.fontSize).y};
                const float y{bounds.y + (bounds.height - line) / 2.f};
                const Rect  editor{GetEditorArea(theme, bounds)};
                if (theme.propertyGrid.namesOnRight)
                {
                    const float x{editor.x + editor.width + std::max(padding, theme.splitter.thickness)};
                    const float end{bounds.x + bounds.width - theme.propertyGrid.resetWidth - theme.propertyGrid.resetGap};
                    return {x, y, std::max(0.f, end - x), line};
                }
                return {bounds.x + padding, y, std::max(0.f, editor.x - bounds.x - padding - theme.splitter.thickness), line};
            }

            PropertyGrid&                        mGrid;
            std::string                          mName;
            float                                mNameWidth;
            float                                mHeight;
            float                                mRevealed;
            // The editor, the button and the handle.
            std::vector<std::unique_ptr<Widget>> mChildren;
            ResetButton*                         mReset;
        };

        // Whether both numbers look the same in a NumberInput.
        auto make_number_comparison(const NumberOptions& options)
        {
            return [tolerance = 0.5f * std::pow(10.f, static_cast<float>(-options.decimals))](float a, float b)
            {
                return std::abs(a - b) < tolerance;
            };
        }

        std::unique_ptr<NumberInput> make_number_input(const NumberOptions& options)
        {
            auto input{std::make_unique<NumberInput>(0.f)};
            input->SetRange(options.min, options.max);
            input->SetStep(options.step);
            input->SetDecimals(options.decimals);
            return input;
        }
    }

    PropertyGrid::PropertyGrid() : mRowGap(0.f)
    {
        SetAlign(Align::Stretch);
        mCategories.emplace_back();
    }

    void PropertyGrid::AddCategory(std::string title, bool expanded)
    {
        const auto chosen{mExpanded.find(title)};
        auto       header{std::make_unique<details::CategoryHeader>(title, [this, title] { SetExpanded(title, !IsExpanded(title)); })};
        auto*      added{header.get()};
        AddChild(std::move(header));
        const bool open{chosen != mExpanded.end() ? chosen->second : expanded};
        mCategories.push_back({std::move(title), added, open, Animated{open ? 1.f : 0.f}, {}});
        UpdateVisibility();
    }

    void PropertyGrid::AddNumber(std::string name, PropertyValue<float> value, const NumberOptions& options)
    {
        auto  editor{details::make_number_input(options)};
        auto& input{*editor};
        input.SetOnChange(Connect(std::move(name), std::move(editor), std::move(value), [&input](float number) { input.SetValue(number); },
                                  details::make_number_comparison(options)));
    }

    void PropertyGrid::AddSwitch(std::string name, PropertyValue<bool> value)
    {
        auto  editor{std::make_unique<Checkbox>("")};
        auto& box{*editor};
        box.SetOnChange(Connect(std::move(name), std::move(editor), std::move(value), [&box](bool checked) { box.SetChecked(checked); },
                                std::equal_to{}));
    }

    void PropertyGrid::AddText(std::string name, PropertyValue<std::string> value)
    {
        auto  editor{std::make_unique<TextInput>("")};
        auto& input{*editor};
        input.SetOnChange(Connect(std::move(name), std::move(editor), std::move(value), [&input](const std::string& text)
        {
            // Setting the text moves the caret.
            if (input.GetText() != text)
                input.SetText(text);
        }, std::equal_to{}));
    }

    void PropertyGrid::AddChoice(std::string name, std::vector<std::string> options, PropertyValue<size_t> value)
    {
        auto  editor{std::make_unique<Dropdown>(std::move(options))};
        auto& dropdown{*editor};
        dropdown.SetOnChange(Connect(std::move(name), std::move(editor), std::move(value),
                                     [&dropdown](size_t index) { dropdown.SetSelected(index); }, std::equal_to{}));
    }

    void PropertyGrid::AddColor(std::string name, PropertyValue<Color> value, bool alpha)
    {
        auto  editor{std::make_unique<details::ColorField>(Color{}, alpha)};
        auto& field{*editor};
        field.SetOnChange(Connect(std::move(name), std::move(editor), std::move(value), [&field](Color color) { field.SetColor(color); },
                                  std::equal_to{}));
    }

    void PropertyGrid::AddVector(std::string name, PropertyValue<std::array<float, 3>> value, const NumberOptions& options)
    {
        std::array<NumberInput*, 3> inputs{};
        auto                        editor{std::make_unique<Row>()};
        editor->SetSpacing(details::kComponentGap);
        for (auto& input : inputs)
        {
            auto component{details::make_number_input(options)};
            component->SetWidth(details::kComponentWidth);
            component->SetGrow(1.f);
            input = component.get();
            editor->AddChild(std::move(component));
        }

        const auto report{Connect(std::move(name), std::move(editor), std::move(value), [inputs](const std::array<float, 3>& vector)
        {
            for (size_t i{}; i < inputs.size(); ++i)
                inputs[i]->SetValue(vector[i]);
        }, [isSame = details::make_number_comparison(options)](const std::array<float, 3>& a, const std::array<float, 3>& b)
        {
            return std::ranges::equal(a, b, isSame);
        })};
        for (auto* input : inputs)
            input->SetOnChange([inputs, report](float)
            {
                report({inputs[0]->GetValue(), inputs[1]->GetValue(), inputs[2]->GetValue()});
            });
    }

    void PropertyGrid::AddProperty(CustomProperty property)
    {
        if (!property.editor)
            return;

        // The row is only known after it got the function that resets it.
        auto  row{std::make_shared<details::PropertyRow*>()};
        auto  update{[row, isChanged = property.isChanged, reset = property.reset]
        {
            (*row)->SetChanged(isChanged && reset && isChanged());
        }};
        std::function<void()> reset;
        if (property.reset)
            reset = [update, onReset = property.reset]
            {
                onReset();
                update();
            };
        *row = &AddRow(std::move(property.name), std::move(property.editor), [update, refresh = property.refresh]
        {
            if (refresh)
                refresh();
            update();
        }, std::move(reset));
        mCategories.back().properties.back().refresh();
    }

    template<typename T, typename Show, typename IsSame>
    std::function<void(const T&)> PropertyGrid::Connect(std::string name, std::unique_ptr<Widget> editor, PropertyValue<T> value,
                                                        Show show, IsSame isSame)
    {
        struct State
        {
            details::PropertyRow* row{};
            // What the editor shows.
            T                     shown{};
        };

        const auto state{std::make_shared<State>()};
        const auto update{[state, initial = value.initial, isSame](const T& current)
        {
            state->shown = current;
            state->row->SetChanged(initial && !isSame(current, *initial));
        }};
        const auto report{[update, set = value.set](const T& current)
        {
            // First, because the application may replace the properties.
            update(current);
            if (set)
                set(current);
        }};
        std::function<void()> reset;
        if (value.initial)
            reset = [show, report, initial = *value.initial]
            {
                show(initial);
                report(initial);
            };

        const T current{value.get ? value.get() : value.initial.value_or(T{})};
        show(current);
        state->row = &AddRow(std::move(name), std::move(editor), [state, update, show, get = value.get]
        {
            if (!get)
                return;
            const T latest{get()};
            if (latest == state->shown)
                return;
            show(latest);
            update(latest);
        }, std::move(reset));
        update(current);
        return report;
    }

    details::PropertyRow& PropertyGrid::AddRow(std::string name, std::unique_ptr<Widget> editor, std::function<void()> refresh,
                                               std::function<void()> reset)
    {
        auto& category{mCategories.back()};
        auto  searchText{details::fold_case(category.title + ' ' + name)};
        auto  row{std::make_unique<details::PropertyRow>(*this, std::move(name), std::move(editor), std::move(reset))};
        auto& added{*row};
        AddChild(std::move(row));
        category.properties.push_back({&added, std::move(searchText), std::move(refresh)});
        UpdateVisibility();
        return added;
    }

    void PropertyGrid::Clear()
    {
        Column::Clear();
        mCategories.clear();
        mCategories.emplace_back();
    }

    void PropertyGrid::Refresh()
    {
        for (const auto& category : mCategories)
            for (const auto& property : category.properties)
                property.refresh();
    }

    void PropertyGrid::SetFilter(const std::string& filter)
    {
        mFilter = details::fold_case(filter);
        UpdateVisibility();
    }

    const PropertyGrid::Category* PropertyGrid::FindCategory(const std::string& title) const
    {
        // The first one only holds the properties without a category.
        const auto found{std::ranges::find(mCategories.begin() + 1, mCategories.end(), title, &Category::title)};
        return found != mCategories.end() ? &*found : nullptr;
    }

    void PropertyGrid::SetExpanded(const std::string& category, bool expanded)
    {
        const auto* found{FindCategory(category)};
        if (!found)
            return;

        auto& changed{mCategories[static_cast<size_t>(found - mCategories.data())]};
        if (changed.expanded != expanded)
        {
            changed.expanded = expanded;
            changed.amount.AnimateTo(expanded ? 1.f : 0.f, {.duration = GetContext() ? GetTheme().collapsible.duration : 0.f});
            StartAnimating();
        }
        mExpanded[category] = expanded;
        UpdateVisibility();
    }

    bool PropertyGrid::IsExpanded(const std::string& category) const
    {
        const auto* found{FindCategory(category)};
        return found && found->expanded;
    }

    void PropertyGrid::UpdateVisibility()
    {
        for (const auto& category : mCategories)
        {
            // A search also looks into closed categories.
            const bool searches{mFilter.find_first_not_of(' ') != std::string::npos};
            const bool open{category.expanded || searches};
            bool       matches{!searches};
            for (const auto& property : category.properties)
            {
                const bool found{details::matches_search(property.searchText, mFilter)};
                property.row->SetVisible((open || category.amount.IsRunning()) && found);
                matches |= found;
            }
            RevealRows(category);
            if (!category.header)
                continue;
            category.header->SetVisible(matches);
            static_cast<details::CategoryHeader&>(*category.header).SetExpanded(open);
        }
    }

    void PropertyGrid::RevealRows(const Category& category) const
    {
        const bool searches{mFilter.find_first_not_of(' ') != std::string::npos};
        // In rows. What was reached lies in the last one that shows.
        float      rest{static_cast<float>(std::ranges::count_if(category.properties, [](const Property& property)
        {
            return property.row->IsVisible();
        })) * (searches ? 1.f : category.amount.Get())};
        for (const auto& property : category.properties)
            if (property.row->IsVisible())
                property.row->SetRevealed(std::clamp(rest--, 0.f, 1.f));
    }

    bool PropertyGrid::AnimateContent(float deltaTime)
    {
        bool running{Column::AnimateContent(deltaTime)};
        bool finished{};
        for (auto& category : mCategories)
        {
            if (!category.amount.IsRunning())
                continue;
            category.amount.Advance(deltaTime);
            RevealRows(category);
            running |= category.amount.IsRunning();
            finished |= !category.amount.IsRunning();
        }
        // Hides the properties of the categories that are closed now.
        if (finished)
            UpdateVisibility();
        return running;
    }

    Vec2 PropertyGrid::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        // Requests another layout, so it must only happen on real changes.
        if (const float gap{layout.GetTheme().propertyGrid.rowGap}; std::exchange(mRowGap, gap) != gap)
            SetSpacing(gap);
        return Column::MeasureContent(layout, maxWidth);
    }

    void PropertyGrid::SetNameShare(std::optional<float> share)
    {
        mNameShare = share ? std::optional{std::clamp(*share, details::kMinNameShare, details::kMaxNameShare)} : std::nullopt;
        InvalidateLayout();
    }

    float PropertyGrid::GetNameShare() const
    {
        return mNameShare.value_or(GetTheme().propertyGrid.nameShare);
    }
}
