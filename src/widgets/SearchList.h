#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "OptionItem.h"
#include "kxui/widgets/LinearLayout.h"
#include "kxui/widgets/TextInput.h"

namespace kxui::details
{
    // Options below a text field that filters them, for a popup. The field keeps the focus, while the arrow keys mark an
    // option that Enter activates.
    class SearchList : public Column
    {
    public:
        SearchList(const Theme& theme, std::string placeholder, std::vector<std::unique_ptr<OptionItem>> items,
                   std::optional<size_t> marked);

        TextInput& GetField() const;
        // Scrolls to the marked option after the next layout.
        void       RevealMarked();

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void HandleLayoutFinished() override;

    private:
        struct Entry
        {
            OptionItem* item{};
            // Without upper case.
            std::string text;
        };

        void Filter(const std::string& query);
        // Returns whether the key was used.
        bool HandleListKey(Key key);
        void MoveMarked(int distance);
        void SetMarked(std::optional<size_t> index);

        TextInput*            mField;
        std::vector<Entry>    mEntries;
        std::optional<size_t> mMarked;
        // The popup keeps its size while there are fewer options, so that the field stays in place.
        Vec2                  mLargest;
    };
}
