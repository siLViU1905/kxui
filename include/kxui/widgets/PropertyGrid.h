#pragma once

#include <array>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "kxui/Animation.h"
#include "kxui/widgets/LinearLayout.h"

namespace kxui
{
    namespace details
    {
        class PropertyRow;
    }

    // Connects a property with the application.
    template<typename T>
    struct PropertyValue
    {
        std::function<T()>            get;
        // Called when the user changes or resets the value.
        std::function<void(const T&)> set;
        // Adds a button that goes back to this value.
        std::optional<T>              initial;
    };

    // Reads and writes a variable, which has to outlive the property.
    template<typename T>
    PropertyValue<T> make_property_value(T& variable, std::type_identity_t<std::optional<T>> initial = {})
    {
        return {
            .get = [&variable] { return variable; }, .set = [&variable](const T& value) { variable = value; },
            .initial = std::move(initial)
        };
    }

    struct NumberOptions
    {
        float min{std::numeric_limits<float>::lowest()};
        float max{std::numeric_limits<float>::max()};
        // Change per dragged unit or arrow key.
        float step{0.1f};
        int   decimals{2};
    };

    // A property with any widget as its editor.
    struct CustomProperty
    {
        std::string             name;
        std::unique_ptr<Widget> editor;
        // Shows the value of the application in the editor, without reporting it as a change.
        std::function<void()>   refresh;
        // Both are needed for the button that resets the value. PropertyGrid::Refresh asks whether it differs from the default,
        // so call that after the editor changed it.
        std::function<bool()>   isChanged;
        std::function<void()>   reset;
    };

    // Names with editors next to them, for the properties of a selected object. PropertyGridStyle decides which of them comes
    // first. Categories group them and can be closed. The user resizes the column with the names by dragging its edge.
    class PropertyGrid : public Column
    {
    public:
        PropertyGrid();

        // The properties added from now on belong to it. A category that the user opened or closed stays that way when it is
        // added again after Clear.
        void AddCategory(std::string title, bool expanded = true);
        void AddNumber(std::string name, PropertyValue<float> value, const NumberOptions& options = {});
        void AddSwitch(std::string name, PropertyValue<bool> value);
        void AddText(std::string name, PropertyValue<std::string> value);
        // The value is the index of an option.
        void AddChoice(std::string name, std::vector<std::string> options, PropertyValue<size_t> value);
        void AddColor(std::string name, PropertyValue<Color> value, bool alpha = false);
        void AddVector(std::string name, PropertyValue<std::array<float, 3>> value, const NumberOptions& options = {});
        void AddProperty(CustomProperty property);
        // Removes all categories and properties, for example to show another object.
        void Clear();

        // Shows the current values of the application. Only draws again when something changed, so it can be called on every
        // frame.
        void Refresh();

        // Shows only the properties with all of these words in their name or the one of their category.
        void SetFilter(const std::string& filter);

        // Both do nothing when there is no such category.
        void SetExpanded(const std::string& category, bool expanded);
        bool IsExpanded(const std::string& category) const;

        // The part of the width that the names take, from 0 to 1. Without one, the theme decides.
        void  SetNameShare(std::optional<float> share);
        float GetNameShare() const;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        bool AnimateContent(float deltaTime) override;

    private:
        struct Property
        {
            details::PropertyRow* row{};
            // With the category and without upper case.
            std::string           searchText;
            std::function<void()> refresh;
        };

        struct Category
        {
            std::string           title;
            // Null for the properties before the first category.
            Widget*               header{};
            bool                  expanded{true};
            // How much of the properties shows, from 0 to 1.
            Animated<float>       amount{1.f};
            std::vector<Property> properties;
        };

        // Show puts a value into the editor, and isSame tells whether it is the default.
        template<typename T, typename Show, typename IsSame>
        std::function<void(const T&)> Connect(std::string name, std::unique_ptr<Widget> editor, PropertyValue<T> value, Show show,
                                              IsSame isSame);
        details::PropertyRow& AddRow(std::string name, std::unique_ptr<Widget> editor, std::function<void()> refresh,
                                     std::function<void()> reset);
        const Category*       FindCategory(const std::string& title) const;
        void                  UpdateVisibility();
        // Shows the share of the category that its animation has reached, from the first property to the last one.
        void                  RevealRows(const Category& category) const;

        std::vector<Category>       mCategories;
        // What the user chose, by title.
        std::map<std::string, bool> mExpanded;
        // Without upper case.
        std::string                 mFilter;
        std::optional<float>        mNameShare;
        float                       mRowGap;
    };
}
