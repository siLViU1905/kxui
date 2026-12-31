#pragma once

#include <optional>
#include <vector>

#include "kxui/Toast.h"
#include "kxui/widgets/LinearLayout.h"

namespace kxui::details
{
    // The messages of Context::ShowToast from oldest to newest. The space around them belongs to whatever is behind.
    class ToastStack : public Column
    {
    public:
        ToastStack();

        void Add(const Theme& theme, const Toast& toast);
        void CloseAll();
        // Closes the messages whose time is over. Theirs starts with the first call. Has to be called on every update.
        void Track(double time, const Widget* hovered);
        // When the next message closes, or zero when Track has to be called right away.
        std::optional<double> GetNextEnd() const;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;

    private:
        struct Entry
        {
            Widget*               widget{};
            float                 duration{};
            std::optional<double> end;
        };

        void Close(const Widget* widget);

        std::vector<Entry> mEntries;
    };
}
