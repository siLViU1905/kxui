#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include <kxui/kxui.h>

namespace demo
{
    // Shows every widget and layout feature. Must outlive the last Context::Update that uses its widgets.
    class DemoUi
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(DemoUi)

        static constexpr uint32_t kImageWidth{192};
        static constexpr uint32_t kImageHeight{128};

        // The texture holds the pixels from make_image_pixels. The dock layout is stored in layoutPath.
        DemoUi(kxui::Context& context, kxui::TextureId image, std::filesystem::path layoutPath);

        static std::vector<uint8_t> make_image_pixels();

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
        std::unique_ptr<kxui::Widget> BuildCheckboxesPage();
        std::unique_ptr<kxui::Widget> BuildDropdownsPage();
        std::unique_ptr<kxui::Widget> BuildInputsPage();
        std::unique_ptr<kxui::Widget> BuildSlidersPage();
        std::unique_ptr<kxui::Widget> BuildColorsPage();
        std::unique_ptr<kxui::Widget> BuildImagesPage();
        std::unique_ptr<kxui::Widget> BuildScrollingPage();
        std::unique_ptr<kxui::Widget> BuildLayoutPage();
        std::unique_ptr<kxui::Widget> BuildDynamicPage();
        std::unique_ptr<kxui::Widget> BuildAnimationPage();
        std::unique_ptr<kxui::Widget> BuildThemePage();
        std::unique_ptr<kxui::Widget> BuildLooksPage();
        std::unique_ptr<kxui::Widget> BuildStatsPage();

        // Defined in DemoNodesPage.cpp, which is only built together with the node editor library.
        std::unique_ptr<kxui::Widget> BuildNodesPage();

        // Defined in DemoEditorPages.cpp.
        std::unique_ptr<kxui::Widget> BuildMenusPage();
        std::unique_ptr<kxui::Widget> BuildSectionsPage();
        std::unique_ptr<kxui::Widget> BuildListsPage();
        std::unique_ptr<kxui::Widget> BuildTablePage();
        std::unique_ptr<kxui::Widget> BuildPropertiesPage();
        std::unique_ptr<kxui::Widget> BuildIconsPage();
        std::unique_ptr<kxui::Widget> BuildDockingPage();
        std::unique_ptr<kxui::Widget> BuildDragDropPage();

        // Defined in DemoGizmoPage.cpp, which is only built together with the gizmo library.
        std::unique_ptr<kxui::Widget> BuildGizmoPage();

        // Defined in DemoChartsPage.cpp, which is only built together with the chart library.
        std::unique_ptr<kxui::Widget> BuildChartsPage();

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

        kxui::Context&  mContext;
        kxui::TextureId mImage;
        std::filesystem::path mLayoutPath;

        kxui::Row*        mShell{};
        kxui::Column*     mSidebar{};
        kxui::TextInput*  mSearch{};
        kxui::Column*     mPage{};
        kxui::Label*      mPageTitle{};
        kxui::ScrollView* mPageContent{};

        // Bound to widgets of the page that is currently shown.
        kxui::Column*       mLayoutPreview{};
        kxui::LinearLayout* mPreviewContent{};
        kxui::Button*       mPreviewMiddle{};
        kxui::Row*          mDynamicItems{};
        kxui::Label*        mDynamicCount{};
        kxui::Label*        mStats{};

        LayoutOptions               mLayoutOptions;
        std::vector<kxui::TreeNode> mDragScene;
        kxui::Color   mPickedColor{92, 140, 245};
        int           mClickCount{};
        int           mNextItem{1};
        bool          mLightTheme{};
    };
}
