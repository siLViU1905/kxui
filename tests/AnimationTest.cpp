#include <algorithm>
#include <memory>

#include <gtest/gtest.h>

#include <kxui/kxui.h>

class AnimationTest : public testing::Test
{
protected:
    void SetUp() override
    {
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        mContext->SetDisplay({400.f, 300.f}, 1.f);
    }

    bool Step(float seconds)
    {
        mContext->AdvanceTime(seconds);
        return mContext->Update();
    }

    std::unique_ptr<kxui::Context> mContext;
};

TEST(Animated, EasesToTheTargetAfterTheDelay)
{
    kxui::Animated<float> value{0.f};
    value.AnimateTo(10.f, {.duration = 1.f, .easing = kxui::Easing::Linear, .delay = 0.5f});
    value.Advance(0.5f);
    EXPECT_FLOAT_EQ(value.Get(), 0.f);
    value.Advance(0.5f);
    EXPECT_FLOAT_EQ(value.Get(), 5.f);
    value.Advance(5.f);
    EXPECT_FLOAT_EQ(value.Get(), 10.f);
    EXPECT_FALSE(value.IsRunning());
}

TEST(Animated, EasingKeepsTheEndpoints)
{
    for (const auto easing : {
             kxui::Easing::Linear, kxui::Easing::EaseIn, kxui::Easing::EaseOut, kxui::Easing::EaseInOut
         })
    {
        EXPECT_FLOAT_EQ(kxui::ease(easing, 0.f), 0.f);
        EXPECT_FLOAT_EQ(kxui::ease(easing, 1.f), 1.f);
    }
}

TEST_F(AnimationTest, FadesInAndThenGoesIdle)
{
    kxui::Label* label{};
    mContext->SetRoot(kxui::label("Fade").Bind(label).FadeIn({.duration = 1.f, .easing = kxui::Easing::Linear}).Build());

    // Time spent before the animation started must not count.
    Step(60.f);
    EXPECT_FLOAT_EQ(label->GetOpacity(), 0.f);
    EXPECT_TRUE(mContext->IsAnimating());

    EXPECT_TRUE(Step(0.5f));
    EXPECT_FLOAT_EQ(label->GetOpacity(), 0.5f);
    const auto& vertices{mContext->GetDrawData().vertices};
    ASSERT_FALSE(vertices.empty());
    EXPECT_TRUE(std::ranges::all_of(vertices, [](const auto& vertex) { return vertex.color.a == 128; }));

    EXPECT_TRUE(Step(0.6f));
    EXPECT_FLOAT_EQ(label->GetOpacity(), 1.f);
    EXPECT_FALSE(mContext->IsAnimating());
    EXPECT_FALSE(Step(0.1f));
}

TEST_F(AnimationTest, RemovingAnAnimatedWidgetStopsIt)
{
    kxui::Column* column{};
    mContext->SetRoot(kxui::column().Bind(column).Child(kxui::label("Gone").FadeIn()).Build());
    Step(0.f);
    ASSERT_TRUE(mContext->IsAnimating());

    column->Clear();
    EXPECT_FALSE(mContext->IsAnimating());
    Step(0.1f);
}

TEST_F(AnimationTest, ButtonBlendsIntoTheHoverColor)
{
    kxui::Theme theme;
    theme.button = {0, 0, 0};
    theme.buttonHovered = {200, 200, 200};
    theme.interactionDuration = 1.f;
    mContext->SetTheme(theme);
    mContext->SetRoot(kxui::button("Hover").Build());
    Step(0.f);
    const auto background{[this] { return mContext->GetDrawData().vertices.front().color.r; }};
    EXPECT_EQ(background(), 0);

    mContext->PushEvent(kxui::MouseMoved{{50.f, 50.f}});
    Step(0.f);
    EXPECT_EQ(background(), 0);
    Step(0.5f);
    EXPECT_EQ(background(), 175);
    Step(0.5f);
    EXPECT_EQ(background(), 200);
    EXPECT_FALSE(mContext->IsAnimating());
}

TEST_F(AnimationTest, LayoutTransitionGlidesFromTheOldPosition)
{
    kxui::Row*    row{};
    kxui::Button* first{};
    kxui::Button* second{};
    mContext->SetRoot(kxui::row()
        .Bind(row)
        .LayoutTransition({.duration = 1.f, .easing = kxui::Easing::Linear})
        .Child(kxui::button("First").Bind(first))
        .Child(kxui::button("Second").Bind(second))
        .Build());
    Step(0.f);
    EXPECT_FALSE(mContext->IsAnimating());
    const float before{second->GetBounds().x};

    row->RemoveChild(*first);
    Step(0.f);
    EXPECT_FLOAT_EQ(second->GetBounds().x, 0.f);
    EXPECT_FLOAT_EQ(second->GetOffset().x, before);
    Step(0.5f);
    EXPECT_FLOAT_EQ(second->GetOffset().x, before / 2.f);
    Step(0.5f);
    EXPECT_FLOAT_EQ(second->GetOffset().x, 0.f);
}
