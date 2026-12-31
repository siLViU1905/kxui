#include "SearchList.h"

#include <algorithm>
#include <functional>
#include <utility>

#include "../Search.h"
#include "kxui/Builders.h"
#include "kxui/Context.h"

namespace kxui::details
{
    constexpr float kSearchFieldWidth{120.f};
    constexpr int   kPageRows{8};

    // Offers its keys to the list first.
    class SearchField : public TextInput
    {
    public:
        explicit SearchField(std::function<bool(Key)> onKey) : TextInput(""), mOnKey(std::move(onKey)) {}

    protected:
        bool HandleKey(const KeyPressed& event) override
        {
            return mOnKey(event.key) || TextInput::HandleKey(event);
        }

    private:
        std::function<bool(Key)> mOnKey;
    };

    SearchList::SearchList(const Theme& theme, std::string placeholder, std::vector<std::unique_ptr<OptionItem>> items,
                           std::optional<size_t> marked)
    {
        SetSpacing(theme.popupPadding);
        SetAlign(Align::Stretch);

        auto field{std::make_unique<SearchField>([this](Key key) { return HandleListKey(key); })};
        mField = field.get();
        mField->SetPlaceholder(std::move(placeholder));
        mField->SetWidth(kSearchFieldWidth);
        mField->SetOnChange([this](const std::string& text) { Filter(text); });
        AddChild(std::move(field));

        auto rows{column().AlignItems(Align::Stretch)};
        for (auto& item : items)
        {
            item->SetFocusable(false);
            mEntries.push_back({item.get(), fold_case(item->GetText())});
            rows.Child(std::move(item));
        }
        AddChild(scroll_view(std::move(rows)).MaxHeight(theme.popupMaxHeight).Grow().Build());
        if (!mEntries.empty())
            SetMarked(marked.value_or(0));
    }

    TextInput& SearchList::GetField() const
    {
        return *mField;
    }

    void SearchList::RevealMarked()
    {
        GetContext()->NotifyAfterLayout(*this);
    }

    Vec2 SearchList::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const Vec2 size{Column::MeasureContent(layout, maxWidth)};
        mLargest = {std::max(mLargest.x, size.x), std::max(mLargest.y, size.y)};
        return {std::min(mLargest.x, maxWidth), mLargest.y};
    }

    void SearchList::HandleLayoutFinished()
    {
        if (!mMarked)
            return;

        auto& item{*mEntries[*mMarked].item};
        item.RevealInAncestors(item.GetBounds(), kInstant);
    }

    void SearchList::Filter(const std::string& query)
    {
        const auto            folded{fold_case(query)};
        std::optional<size_t> first;
        for (size_t i{}; i < mEntries.size(); ++i)
        {
            const auto& [item, text]{mEntries[i]};
            const bool matches{matches_search(text, folded)};
            item->SetVisible(matches);
            if (matches && !first)
                first = i;
        }
        SetMarked(first);
        RevealMarked();
    }

    bool SearchList::HandleListKey(Key key)
    {
        switch (key)
        {
            case Key::Up: MoveMarked(-1); return true;
            case Key::Down: MoveMarked(1); return true;
            case Key::PageUp: MoveMarked(-kPageRows); return true;
            case Key::PageDown: MoveMarked(kPageRows); return true;
            case Key::Enter:
                if (mMarked)
                    mEntries[*mMarked].item->Activate();
                return true;
            default:
                return false;
        }
    }

    void SearchList::MoveMarked(int distance)
    {
        if (!mMarked)
            return;

        size_t target{*mMarked};
        for (size_t i{target}; distance != 0;)
        {
            if (distance < 0 ? i == 0 : i + 1 == mEntries.size())
                break;
            i = distance < 0 ? i - 1 : i + 1;
            if (!mEntries[i].item->IsVisible())
                continue;
            target = i;
            distance += distance < 0 ? 1 : -1;
        }
        SetMarked(target);
        RevealMarked();
    }

    void SearchList::SetMarked(std::optional<size_t> index)
    {
        if (mMarked)
            mEntries[*mMarked].item->SetMarked(false);
        mMarked = index;
        if (mMarked)
            mEntries[*mMarked].item->SetMarked(true);
    }
}
