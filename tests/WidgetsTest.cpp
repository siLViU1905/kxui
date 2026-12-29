#include <memory>
#include <string>

#include <gtest/gtest.h>

#include <kxui/kxui.h>

class WidgetsTest : public testing::Test
{
protected:
    void SetUp() override
    {
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        mContext->SetDisplay({400.f, 300.f}, 1.f);
    }

    void Show(std::unique_ptr<kxui::Widget> widget)
    {
        mContext->SetRoot(kxui::column().Child(std::move(widget)).Build());
        mContext->Update();
    }

    void Press(kxui::Key key, bool shift = false, bool shortcut = false)
    {
        mContext->PushEvent(kxui::KeyPressed{key, shift, shortcut});
        mContext->Update();
    }

    void Drag(kxui::Vec2 from, kxui::Vec2 to)
    {
        mContext->PushEvent(kxui::MouseMoved{from});
        mContext->PushEvent(kxui::MousePressed{});
        mContext->PushEvent(kxui::MouseMoved{to});
        mContext->PushEvent(kxui::MouseReleased{});
        mContext->Update();
    }

    std::unique_ptr<kxui::Context> mContext;
};

TEST_F(WidgetsTest, ImagesSplitDrawCommandsByTexture)
{
    constexpr kxui::TextureId texture{7};
    Show(kxui::column()
        .Child(kxui::label("Before"))
        .Child(kxui::image(texture, {40.f, 20.f}))
        .Child(kxui::label("After"))
        .Build());

    const auto& drawData{mContext->GetDrawData()};
    ASSERT_EQ(drawData.commands.size(), 3);
    EXPECT_EQ(drawData.commands[0].texture, kxui::TextureId::FontAtlas);
    EXPECT_EQ(drawData.commands[1].texture, texture);
    EXPECT_EQ(drawData.commands[1].indexCount, 6);
    EXPECT_EQ(drawData.commands[2].indexOffset + drawData.commands[2].indexCount, drawData.indices.size());
}

TEST_F(WidgetsTest, SliderFollowsDraggingAndKeys)
{
    kxui::Slider* slider{};
    float         reported{-1.f};
    Show(kxui::slider(0.f, 10.f).Step(1.f).Value(5.f).Bind(slider).OnChange([&](float value) { reported = value; }).Build());
    EXPECT_FLOAT_EQ(reported, -1.f);

    Drag({100.f, 12.f}, {900.f, 250.f});
    EXPECT_FLOAT_EQ(slider->GetValue(), 10.f);
    EXPECT_FLOAT_EQ(reported, 10.f);

    Press(kxui::Key::Left);
    EXPECT_FLOAT_EQ(reported, 9.f);
    Press(kxui::Key::Home);
    EXPECT_FLOAT_EQ(reported, 0.f);
}
