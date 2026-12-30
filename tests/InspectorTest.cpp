#include <cmath>
#include <memory>
#include <string_view>
#include <utility>

#include <gtest/gtest.h>

#include <kxui/kxui.h>

#include "Log.h"

// Looks at the drawn result where it can, because the widgets of the inspector are not reachable from outside.
class InspectorTest : public testing::Test
{
protected:
    void SetUp() override
    {
        if (!kxui::details::kLogEnabled)
            GTEST_SKIP() << "Only Debug builds have the inspector";

        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        mContext->SetDisplay({900.f, 600.f}, 1.f);
        mContext->SetRoot(kxui::column()
            .Padding(20.f)
            .Spacing(20.f)
            .Child(kxui::label("Title").Bind(mLabel))
            .Child(kxui::button("Save").Bind(mButton).OnClick([this] { ++mClicks; }))
            .Child(kxui::text_input().Bind(mInput))
            .Build());
        mContext->Update();
    }

    static kxui::Vec2 get_center(const kxui::Widget& widget)
    {
        return widget.GetBounds().Position() + widget.GetBounds().Size() * 0.5f;
    }

    void Click(kxui::Vec2 position)
    {
        mContext->PushEvent(kxui::MouseMoved{position});
        mContext->PushEvent(kxui::MousePressed{});
        mContext->PushEvent(kxui::MouseReleased{});
        mContext->Update();
    }

    // The window is at the right edge, with the button right below its title.
    static constexpr kxui::Vec2 kPickButton{700.f, 66.f};

    // True when a line of the highlight starts at the corner of the widget.
    bool IsHighlighted(const kxui::Widget& widget) const
    {
        const auto& bounds{widget.GetBounds()};
        const auto  accent{mContext->GetTheme().accent};
        for (const auto& vertex : mContext->GetDrawData().vertices)
            if (vertex.color == accent && std::abs(vertex.position.x - bounds.x) <= 1.f &&
                std::abs(vertex.position.y - bounds.y) <= 1.f)
                return true;
        return false;
    }

    std::unique_ptr<kxui::Context> mContext;
    kxui::Label*                   mLabel{};
    kxui::Button*                  mButton{};
    kxui::TextInput*               mInput{};
    int                            mClicks{};
};

TEST(InspectorBuildTest, OnlyExistsInDebugBuilds)
{
    auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
    ASSERT_TRUE(context) << context.error().message;
    (*context)->SetInspectorVisible(true);
    EXPECT_EQ((*context)->IsInspectorVisible(), kxui::details::kLogEnabled);
}

TEST_F(InspectorTest, StaysIdleWhenNothingChanges)
{
    mContext->SetInspectorVisible(true);
    EXPECT_TRUE(mContext->Update());
    EXPECT_FALSE(mContext->Update());

    mLabel->SetText("Changed");
    EXPECT_TRUE(mContext->Update());
    EXPECT_FALSE(mContext->Update());

    mContext->SetInspectorVisible(false);
    EXPECT_TRUE(mContext->Update());
    EXPECT_FALSE(mContext->Update());
}

TEST_F(InspectorTest, PicksWidgetsWithoutClickingThem)
{
    mContext->SetInspectorVisible(true);
    mContext->Update();
    Click(kPickButton);

    Click(get_center(*mButton));
    EXPECT_EQ(mClicks, 0);
    EXPECT_TRUE(IsHighlighted(*mButton));

    // Only one click is taken.
    Click(get_center(*mButton));
    EXPECT_EQ(mClicks, 1);
}

TEST_F(InspectorTest, PicksWidgetsThatIgnoreTheMouse)
{
    mContext->SetInspectorVisible(true);
    mContext->Update();
    Click(kPickButton);
    Click(get_center(*mLabel));
    EXPECT_TRUE(IsHighlighted(*mLabel));

    mLabel->SetVisible(false);
    mContext->Update();
    EXPECT_FALSE(IsHighlighted(*mLabel));
}

TEST_F(InspectorTest, EscapeStopsPicking)
{
    mContext->SetInspectorVisible(true);
    mContext->Update();
    Click(kPickButton);
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Escape});
    Click(get_center(*mButton));
    EXPECT_EQ(mClicks, 1);
}

TEST_F(InspectorTest, KeepsFocusAndPopups)
{
    Click(get_center(*mInput));
    ASSERT_TRUE(mContext->WantsText());
    mContext->SetInspectorVisible(true);
    mContext->OpenPopup(kxui::button("Popup").Build(), *mButton, {.initialFocus = nullptr});
    mContext->Update();

    Click(kPickButton);
    EXPECT_TRUE(mContext->HasPopup());
    Click(get_center(*mButton));
    EXPECT_TRUE(mContext->HasPopup());
    EXPECT_EQ(mClicks, 0);

    mContext->ClosePopups();
    mContext->Update();
    Click(kPickButton);
    EXPECT_TRUE(mContext->WantsText());
}

TEST_F(InspectorTest, SurvivesRemovedWidgets)
{
    mContext->SetInspectorVisible(true);
    mContext->Update();
    Click(kPickButton);
    Click(get_center(*mButton));
    mContext->SetRoot(kxui::label("New").Build());
    // This row still belongs to a widget that is gone.
    Click({700.f, 130.f});
    mContext->SetRoot(nullptr);
    mContext->Update();
    Click({700.f, 100.f});
    EXPECT_TRUE(mContext->IsInspectorVisible());
}

TEST_F(InspectorTest, ShowsWidgetsInOtherViewports)
{
    kxui::Button* inside{};
    kxui::DockArea* area{};
    mContext->SetDesktop({}, {{0.f, 0.f, 3000.f, 2000.f}});
    mContext->SetRoot(kxui::dock_area()
        .Bind(area)
        .Panel("Floating", kxui::button("Inside").Bind(inside), {.floating = kxui::Rect{1200.f, 100.f, 300.f, 200.f}})
        .Build());
    mContext->SetInspectorVisible(true);
    mContext->Update();
    ASSERT_EQ(mContext->GetViewports().size(), 1);

    Click(kPickButton);
    const auto id{mContext->GetViewports()[0].id};
    const auto vertices{mContext->GetViewports()[0].drawData.vertices.size()};
    mContext->PushEvent(kxui::MouseMoved{get_center(*inside), id});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->Update();
    // The highlight is drawn into the viewport of the widget.
    EXPECT_GT(mContext->GetViewports()[0].drawData.vertices.size(), vertices);
}
