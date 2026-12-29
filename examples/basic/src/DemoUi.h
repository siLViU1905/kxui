#pragma once

#include <functional>
#include <memory>
#include <string>

#include <kxui/kxui.h>

namespace basic
{
    // Shows every widget and layout feature. Must outlive the last Context::Update that uses its widgets.
    class DemoUi
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(DemoUi)

        explicit DemoUi(kxui::Context& context);

    private:
        struct LayoutOptions
        {
            bool          vertical{};
            bool          grow{};
            kxui::Align   align{kxui::Align::Center};
            kxui::Justify justify{kxui::Justify::Start};
            float         spacing{8.f};
            float         padding{12.f};
        };

        using PageBuilder = std::unique_ptr<kxui::Widget> (DemoUi::*)();

        void BuildShell();
        void ShowPage(std::string title, PageBuilder builder);

        std::unique_ptr<kxui::Widget> BuildTextPage();
        std::unique_ptr<kxui::Widget> BuildButtonsPage();
        std::unique_ptr<kxui::Widget> BuildLayoutPage();
        std::unique_ptr<kxui::Widget> BuildDynamicPage();
        std::unique_ptr<kxui::Widget> BuildAnimationPage();
        std::unique_ptr<kxui::Widget> BuildThemePage();
        std::unique_ptr<kxui::Widget> BuildStatsPage();

        // A button that applies change to the layout options, then refreshes its own text and the preview.
        std::unique_ptr<kxui::Widget> BuildLayoutOption(std::function<std::string()> describe,
                                                        std::function<void()> change);

        void BuildLayoutPreview();
        void ApplyLayoutOptions();
        void AddDynamicItem();
        void RefreshDynamicCount();
        void ApplyTheme(const kxui::Theme& theme);
        void ApplyPanelColors();
        void RefreshStats();

        kxui::Context& mContext;

        kxui::Row*    mShell{};
        kxui::Column* mSidebar{};
        kxui::Column* mPage{};
        kxui::Label*  mPageTitle{};
        kxui::Column* mPageContent{};

        // Bound to widgets of the page that is currently shown.
        kxui::Column*       mLayoutPreview{};
        kxui::LinearLayout* mPreviewContent{};
        kxui::Button*       mPreviewMiddle{};
        kxui::Row*          mDynamicItems{};
        kxui::Label*        mDynamicCount{};
        kxui::Label*        mStats{};

        LayoutOptions mLayoutOptions;
        int           mClickCount{};
        int           mNextItem{1};
        bool          mLightTheme{};
    };
}
