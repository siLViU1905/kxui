#include <algorithm>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <kxui/kxui.h>

class ContextTest : public testing::Test
{
protected:
    void SetUp() override
    {
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        mContext->SetDisplay({400.f, 300.f}, 1.f);
    }

    void Click(const kxui::Widget& widget)
    {
        const auto& bounds{widget.GetBounds()};
        mContext->PushEvent(kxui::MouseMoved{bounds.Position() + bounds.Size() * 0.5f});
        mContext->PushEvent(kxui::MousePressed{});
        mContext->PushEvent(kxui::MouseReleased{});
        mContext->Update();
    }

    std::unique_ptr<kxui::Context> mContext;
};

TEST_F(ContextTest, ReportsMissingFont)
{
    const auto context{kxui::Context::create({.fontPath = "missing.ttf"})};
    ASSERT_FALSE(context);
    EXPECT_EQ(context.error().code, kxui::ErrorCode::FileNotFound);
}

TEST_F(ContextTest, ReusesDrawDataUntilSomethingChanges)
{
    kxui::Label* label{};
    mContext->SetRoot(kxui::column().Child(kxui::label("One").Bind(label)).Build());

    EXPECT_TRUE(mContext->Update());
    const auto version{mContext->GetDrawData().version};
    EXPECT_FALSE(mContext->Update());
    EXPECT_EQ(mContext->GetDrawData().version, version);

    label->SetText("One");
    EXPECT_FALSE(mContext->Update());
    label->SetText("Two");
    EXPECT_TRUE(mContext->Update());
}

TEST_F(ContextTest, ArrangesColumn)
{
    kxui::Button* first{};
    kxui::Button* second{};
    mContext->SetRoot(kxui::column()
        .Padding(10.f)
        .Spacing(5.f)
        .AlignItems(kxui::Align::Stretch)
        .Child(kxui::button("First").Bind(first))
        .Child(kxui::button("Second").Bind(second).Grow())
        .Build());
    mContext->Update();

    EXPECT_FLOAT_EQ(first->GetBounds().x, 10.f);
    EXPECT_FLOAT_EQ(first->GetBounds().width, 380.f);
    EXPECT_FLOAT_EQ(second->GetBounds().y, first->GetBounds().y + first->GetBounds().height + 5.f);
    EXPECT_FLOAT_EQ(second->GetBounds().y + second->GetBounds().height, 290.f);
}

TEST_F(ContextTest, GrowingChildrenShrinkWhenSpaceRunsOut)
{
    kxui::Button* fixed{};
    kxui::Button* flexible{};
    mContext->SetRoot(kxui::row()
        .Child(kxui::button("A button that is wider than half of the display").Bind(flexible).Grow())
        .Child(kxui::button("Another rather wide button").Bind(fixed))
        .Build());
    mContext->Update();

    EXPECT_LT(flexible->GetBounds().width, flexible->GetDesiredSize().x);
    EXPECT_FLOAT_EQ(fixed->GetBounds().width, fixed->GetDesiredSize().x);
    EXPECT_FLOAT_EQ(fixed->GetBounds().x + fixed->GetBounds().width, 400.f);
}

TEST_F(ContextTest, ClicksOnlyWhenReleasedOverTheSameButton)
{
    int           clicks{};
    kxui::Button* button{};
    mContext->SetRoot(kxui::column().Child(kxui::button("Go").Bind(button).OnClick([&] { ++clicks; })).Build());
    mContext->Update();

    Click(*button);
    EXPECT_EQ(clicks, 1);
    EXPECT_TRUE(mContext->WantsMouse());

    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseMoved{{399.f, 299.f}});
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_EQ(clicks, 1);
    EXPECT_FALSE(mContext->WantsMouse());
}

TEST_F(ContextTest, KeyboardMovesFocusAndActivates)
{
    int first{};
    int second{};
    mContext->SetRoot(kxui::row()
        .Child(kxui::button("A").OnClick([&] { ++first; }))
        .Child(kxui::button("B").OnClick([&] { ++second; }))
        .Build());
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Tab});
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Tab});
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Enter});
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Tab, true});
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Space});
    mContext->Update();
    EXPECT_EQ(first, 1);
    EXPECT_EQ(second, 1);
}

TEST_F(ContextTest, HandlerMayReplaceTheWholeTree)
{
    kxui::Button* button{};
    auto          token{std::make_shared<int>(0)};
    mContext->SetRoot(kxui::column()
        .Child(kxui::button("Replace").Bind(button).OnClick([this, token]
        {
            mContext->SetRoot(kxui::label("Done").Build());
            ++*token;
        }))
        .Build());
    mContext->Update();

    Click(*button);
    EXPECT_EQ(*token, 1);
    EXPECT_EQ(token.use_count(), 1);
    EXPECT_FALSE(mContext->WantsKeyboard());
}

TEST_F(ContextTest, GrowsTheFontAtlas)
{
    const auto initialHeight{(mContext->Update(), mContext->GetDrawData().fontTexture.height)};
    mContext->SetRoot(kxui::label("The quick brown fox jumps over the lazy dog").FontSize(150.f).Build());
    mContext->Update();

    const auto& drawData{mContext->GetDrawData()};
    EXPECT_GT(drawData.fontTexture.height, initialHeight);
    EXPECT_EQ(drawData.fontTexture.pixels.size(), size_t{drawData.fontTexture.width} * drawData.fontTexture.height);
    for (const auto& vertex : drawData.vertices)
        EXPECT_TRUE(vertex.uv.x >= 0.f && vertex.uv.x <= 1.f && vertex.uv.y >= 0.f && vertex.uv.y <= 1.f);
}

class PopupTest : public ContextTest
{
protected:
    void SetUp() override
    {
        ContextTest::SetUp();
        mContext->SetRoot(kxui::column()
            .Child(kxui::button("Open").Bind(mAnchor))
            .Child(kxui::button("Covered").Bind(mCovered).OnClick([this] { ++mCoveredClicks; }))
            .Build());
        mContext->Update();
        mContext->OpenPopup(kxui::button("Popup").Bind(mPopup).OnClick([this] { ++mPopupClicks; }).Build(), *mAnchor);
        mContext->Update();
    }

    kxui::Button* mAnchor{};
    kxui::Button* mCovered{};
    kxui::Button* mPopup{};
    int           mCoveredClicks{};
    int           mPopupClicks{};
};

TEST_F(PopupTest, TakesInputUntilAClickOutsideClosesIt)
{
    EXPECT_GE(mPopup->GetBounds().y, mAnchor->GetBounds().y + mAnchor->GetBounds().height);
    Click(*mPopup);
    EXPECT_EQ(mPopupClicks, 1);
    EXPECT_EQ(mCoveredClicks, 0);

    mContext->PushEvent(kxui::MouseMoved{{390.f, 290.f}});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_FALSE(mContext->HasPopup());
    Click(*mCovered);
    EXPECT_EQ(mCoveredClicks, 1);
}

TEST_F(PopupTest, ClosesWithEscapeAndWithItsAnchor)
{
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Escape});
    mContext->Update();
    EXPECT_FALSE(mContext->HasPopup());

    mContext->OpenPopup(kxui::label("Again").Build(), *mAnchor);
    mContext->Update();
    mContext->SetRoot(kxui::label("Replaced").Build());
    EXPECT_FALSE(mContext->HasPopup());
    mContext->Update();
}

TEST_F(PopupTest, StacksPopupsOpenedFromEachOther)
{
    mContext->OpenPopup(kxui::label("Nested").Build(), *mPopup, {.placement = kxui::PopupPlacement::Beside});
    mContext->Update();
    EXPECT_TRUE(mContext->HasPopupFrom(*mAnchor));
    EXPECT_TRUE(mContext->HasPopupFrom(*mPopup));

    mContext->ClosePopup();
    EXPECT_TRUE(mContext->HasPopupFrom(*mAnchor));

    mContext->OpenPopup(kxui::label("Nested").Build(), *mPopup);
    mContext->ClosePopups();
    EXPECT_FALSE(mContext->HasPopup());
}

TEST_F(ContextTest, MenusRunTheSelectedItemWithTheKeyboard)
{
    int           selected{};
    kxui::Button* anchor{};
    mContext->SetRoot(kxui::column().Child(kxui::button("Menu").Bind(anchor)).Build());
    kxui::open_menu(*mContext, *anchor, {
        {.text = "Disabled", .enabled = false},
        {.text = "First", .onSelect = [&] { selected = 1; }},
        {.text = "More", .items = {{.text = "Inner", .onSelect = [&] { selected = 2; }}}}
    });
    for (const auto key : {kxui::Key::Down, kxui::Key::Right, kxui::Key::Left, kxui::Key::Right, kxui::Key::Enter})
    {
        mContext->PushEvent(kxui::KeyPressed{key});
        mContext->Update();
    }
    EXPECT_EQ(selected, 2);
    EXPECT_FALSE(mContext->HasPopup());
}

TEST(InputTest, ParsesShortcuts)
{
    EXPECT_EQ(kxui::parse_shortcut("Ctrl+S"), (kxui::KeyPressed{.key = kxui::Key::S, .shortcut = true}));
    EXPECT_EQ(kxui::parse_shortcut("ctrl + shift + Page Up"),
              (kxui::KeyPressed{.key = kxui::Key::PageUp, .shift = true, .shortcut = true}));
    EXPECT_EQ(kxui::parse_shortcut("Alt+F12"), (kxui::KeyPressed{.key = kxui::Key::F12, .alt = true}));
    EXPECT_EQ(kxui::parse_shortcut("Ctrl+,"), (kxui::KeyPressed{.key = kxui::Key::Comma, .shortcut = true}));
    EXPECT_EQ(kxui::parse_shortcut("F"), kxui::KeyPressed{kxui::Key::F});
    EXPECT_EQ(kxui::parse_shortcut("7"), kxui::KeyPressed{kxui::Key::Digit7});

    constexpr std::string_view kInvalid[]{"", "Ctrl", "Ctrl+", "F13", "F1x", "Hyper+S"};
    for (const auto text : kInvalid)
        EXPECT_FALSE(kxui::parse_shortcut(text)) << text;
}

TEST_F(ContextTest, MenuBarsRunTheirShortcuts)
{
    int            saved{};
    int            nested{};
    int            disabled{};
    kxui::MenuBar* bar{};
    mContext->SetRoot(kxui::column().Child(kxui::menu_bar().Bind(bar).Menu("File", {
        {.text = "Save", .onSelect = [&] { ++saved; }, .shortcut = "Ctrl+S"},
        {.text = "More", .items = {{.text = "Inner", .onSelect = [&] { ++nested; }, .shortcut = "F2"}}},
        {.text = "Off", .onSelect = [&] { ++disabled; }, .shortcut = "F3", .enabled = false}
    })).Build());
    const auto press{[&](const kxui::KeyPressed& event)
    {
        mContext->PushEvent(event);
        mContext->Update();
    }};

    const kxui::KeyPressed save{.key = kxui::Key::S, .shortcut = true};
    press(save);
    press({kxui::Key::F2});
    press({kxui::Key::F3});
    press({kxui::Key::S});
    // AltGr
    press({.key = kxui::Key::S, .shortcut = true, .alt = true});
    EXPECT_EQ(saved, 1);
    EXPECT_EQ(nested, 1);
    EXPECT_EQ(disabled, 0);

    kxui::open_message(*mContext, "Title", "Wait", {{"OK", {}}});
    press(save);
    EXPECT_EQ(saved, 1);
    mContext->ClosePopup();

    bar->SetVisible(false);
    press(save);
    EXPECT_EQ(saved, 1);
}

TEST_F(ContextTest, ToastsCloseOnTheirOwn)
{
    kxui::TextInput* input{};
    mContext->SetRoot(kxui::text_input().Bind(input).Build());
    mContext->Update();
    ASSERT_TRUE(mContext->Focus(*input));
    const auto advance{[this](float seconds)
    {
        mContext->AdvanceTime(seconds);
        mContext->Update();
    }};
    const auto settle{[&advance]
    {
        for (int i{}; i < 5; ++i)
            advance(0.1f);
    }};
    const auto countBars{[this]
    {
        constexpr kxui::Color kBar{1, 200, 3};
        return std::ranges::count(mContext->GetDrawData().vertices, kBar, &kxui::DrawVertex::color) > 0;
    }};
    int undone{};
    EXPECT_FALSE(mContext->GetWaitTimeout());

    const kxui::Toast toast{
        .text = "Deleted", .action = "Undo", .onAction = [&undone] { ++undone; }, .color = kxui::Color{1, 200, 3}
    };
    // The time before the first update does not count.
    mContext->ShowToast(toast);
    advance(60.f);
    settle();
    EXPECT_TRUE(countBars());
    ASSERT_TRUE(mContext->GetWaitTimeout());
    EXPECT_NEAR(*mContext->GetWaitTimeout(), 4.5f, 0.01f);
    advance(4.6f);
    settle();
    EXPECT_FALSE(countBars());
    EXPECT_FALSE(mContext->GetWaitTimeout());

    // The pointer keeps it open, and the button leaves the focus where it is.
    mContext->ShowToast(toast);
    settle();
    const kxui::Vec2 display{mContext->GetDrawData().displaySize};
    mContext->PushEvent(kxui::MouseMoved{display - kxui::Vec2{80.f, 36.f}});
    mContext->Update();
    EXPECT_TRUE(mContext->WantsMouse());
    advance(20.f);
    settle();
    EXPECT_TRUE(countBars());
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    settle();
    EXPECT_EQ(undone, 1);
    EXPECT_FALSE(countBars());
    EXPECT_TRUE(mContext->WantsText());

    // Without a duration, only the user or the application closes it.
    mContext->ShowToast({.text = "Failed", .duration = 0.f, .color = kxui::Color{1, 200, 3}});
    settle();
    EXPECT_FALSE(mContext->GetWaitTimeout());
    advance(100.f);
    EXPECT_TRUE(countBars());
    mContext->CloseToasts();
    settle();
    EXPECT_FALSE(countBars());
}

TEST_F(ContextTest, RemembersTheModifiersOfAClick)
{
    kxui::Modifiers seen;
    mContext->SetRoot(kxui::button("Select").OnClick([&] { seen = mContext->GetPressModifiers(); }).Build());
    mContext->PushEvent(kxui::MouseMoved{{5.f, 5.f}});
    mContext->PushEvent(kxui::MousePressed{kxui::MouseButton::Left, {.shortcut = true}});
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_EQ(seen, kxui::Modifiers{.shortcut = true});

    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_EQ(seen, kxui::Modifiers{});
}

TEST_F(ContextTest, ShortcutsLeaveTypingToTextFields)
{
    int              plain{};
    int              withAlt{};
    kxui::TextInput* input{};
    mContext->SetRoot(kxui::column().Child(kxui::text_input("abc").Bind(input)).Build());
    ASSERT_TRUE(mContext->SetShortcut("A", [&] { ++plain; }));
    ASSERT_TRUE(mContext->SetShortcut("Alt+A", [&] { ++withAlt; }));
    EXPECT_FALSE(mContext->SetShortcut("Nothing", [] {}));

    mContext->PushEvent(kxui::KeyPressed{kxui::Key::A});
    mContext->Update();
    EXPECT_EQ(plain, 1);

    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Tab});
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::A});
    mContext->PushEvent(kxui::KeyPressed{.key = kxui::Key::A, .alt = true});
    mContext->Update();
    EXPECT_EQ(plain, 1);
#ifndef __APPLE__
    EXPECT_EQ(withAlt, 1);

    // AltGr types a character instead of selecting everything.
    mContext->PushEvent(kxui::KeyPressed{.key = kxui::Key::A, .shortcut = true, .alt = true});
    mContext->PushEvent(kxui::TextEntered{U'd'});
    mContext->Update();
    EXPECT_EQ(input->GetText(), "abcd");
#endif

    ASSERT_TRUE(mContext->SetShortcut("F5", [&] { ++plain; }));
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::F5});
    mContext->Update();
    EXPECT_EQ(plain, 2);
    ASSERT_TRUE(mContext->SetShortcut("F5", {}));
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::F5});
    mContext->Update();
    EXPECT_EQ(plain, 2);
}

TEST_F(ContextTest, DialogsBlockEverythingBelow)
{
    int           clicks{};
    kxui::Button* button{};
    mContext->SetRoot(kxui::column().Child(kxui::button("Below").Bind(button).OnClick([&] { ++clicks; })).Build());
    mContext->Update();
    bool confirmed{};
    kxui::open_message(*mContext, "Title", "Really?", {{"Cancel", {}}, {"Yes", [&] { confirmed = true; }}});
    mContext->Update();

    Click(*button);
    EXPECT_EQ(clicks, 0);
    EXPECT_TRUE(mContext->HasPopup());
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Enter});
    mContext->Update();
    EXPECT_TRUE(confirmed);
    EXPECT_FALSE(mContext->HasPopup());
}

TEST_F(ContextTest, TooltipsAppearAfterADelay)
{
    mContext->SetRoot(kxui::column().Child(kxui::label("Hover").Tooltip("Explanation")).Build());
    mContext->Update();
    EXPECT_FALSE(mContext->GetWaitTimeout());
    mContext->PushEvent(kxui::MouseMoved{{5.f, 5.f}});
    mContext->Update();
    ASSERT_TRUE(mContext->GetWaitTimeout());
    const auto vertices{mContext->GetDrawData().vertices.size()};

    mContext->AdvanceTime(1.f);
    mContext->Update();
    mContext->AdvanceTime(1.f);
    EXPECT_TRUE(mContext->Update());
    EXPECT_GT(mContext->GetDrawData().vertices.size(), vertices);
    EXPECT_FALSE(mContext->GetWaitTimeout());

    mContext->PushEvent(kxui::MouseMoved{{300.f, 200.f}});
    mContext->Update();
    EXPECT_EQ(mContext->GetDrawData().vertices.size(), vertices);
}

TEST_F(ContextTest, HiddenAndLeavingWidgets)
{
    kxui::Column* column{};
    kxui::Button* first{};
    kxui::Button* second{};
    mContext->SetRoot(kxui::column()
        .Bind(column)
        .Child(kxui::button("First").Bind(first))
        .Child(kxui::button("Second").Bind(second))
        .Build());
    mContext->Update();
    first->SetVisible(false);
    mContext->Update();
    EXPECT_FLOAT_EQ(second->GetBounds().y, 0.f);

    column->RemoveChild(*second, {.duration = 1.f});
    mContext->Update();
    EXPECT_EQ(column->GetChildren().size(), 2);
    EXPECT_FALSE(second->IsReachable());
    for (int i{}; i < 3; ++i)
    {
        mContext->AdvanceTime(1.f);
        mContext->Update();
    }
    EXPECT_EQ(column->GetChildren().size(), 1);
    EXPECT_FALSE(mContext->IsAnimating());
}

namespace
{
    // Shows its child twice as large and moved by the pan.
    class ZoomView : public kxui::Widget
    {
    public:
        explicit ZoomView(std::unique_ptr<kxui::Widget> child)
        {
            Adopt(*child);
            mChildren.push_back(std::move(child));
        }

        bool IsOpaque() const override { return true; }

        std::span<const std::unique_ptr<kxui::Widget>> GetChildren() const override { return mChildren; }
        kxui::ContentTransform GetContentTransform() const override { return {GetBounds().Position() + mPan, 2.f}; }

    protected:
        kxui::Vec2 MeasureContent(const kxui::LayoutContext& layout, float maxWidth) override
        {
            mChildren.front()->Measure(layout, maxWidth);
            return {300.f, 200.f};
        }

        void ArrangeContent(const kxui::Rect& bounds) override
        {
            const auto size{mChildren.front()->GetDesiredSize()};
            mChildren.front()->Arrange({0.f, 0.f, size.x, size.y});
        }

        void PaintContent(kxui::Painter& painter) const override
        {
            const auto transform{GetContentTransform()};
            painter.PushLayer(transform.offset, 1.f, transform.scale);
            mChildren.front()->Paint(painter);
            painter.PopLayer();
        }

        bool HandlesPanning() const override { return true; }

        void HandlePan(kxui::Vec2 delta) override
        {
            mPan = mPan + delta;
            InvalidatePaint();
        }

    private:
        std::vector<std::unique_ptr<kxui::Widget>> mChildren;
        kxui::Vec2                                 mPan;
    };
}

TEST_F(ContextTest, ScaledContentReceivesInput)
{
    kxui::Slider*   slider{};
    kxui::Dropdown* dropdown{};
    auto            content{
        kxui::column()
        .Child(kxui::slider(0.f, 100.f).Width(100.f).Bind(slider))
        .Child(kxui::dropdown({"One", "Two"}).Bind(dropdown))
        .Build()
    };
    mContext->SetRoot(kxui::column().Padding(20.f).Child(std::make_unique<ZoomView>(std::move(content))).Build());
    mContext->Update();

    // The slider is shown from 20 to 220.
    mContext->PushEvent(kxui::MouseMoved{{120.f, 25.f}});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_NEAR(slider->GetValue(), 50.f, 1.f);

    // Popups open at their normal size next to where the anchor is shown.
    const auto shown{dropdown->ToWindow(dropdown->GetBounds())};
    EXPECT_FLOAT_EQ(shown.width, 2.f * dropdown->GetBounds().width);
    const auto center{shown.Position() + shown.Size() * 0.5f};
    EXPECT_EQ(dropdown->FromWindow(shown.Position()), dropdown->GetBounds().Position());
    mContext->PushEvent(kxui::MouseMoved{center});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_TRUE(mContext->HasPopupFrom(*dropdown));
    mContext->ClosePopups();

    // The middle button moves the view, also when the drag starts on a child.
    mContext->PushEvent(kxui::MouseMoved{center});
    mContext->PushEvent(kxui::MousePressed{kxui::MouseButton::Middle});
    mContext->PushEvent(kxui::MouseMoved{center + kxui::Vec2{30.f, 10.f}});
    mContext->PushEvent(kxui::MouseReleased{kxui::MouseButton::Middle});
    mContext->PushEvent(kxui::MouseMoved{center});
    mContext->Update();
    EXPECT_FLOAT_EQ(dropdown->ToWindow(dropdown->GetBounds()).x, shown.x + 30.f);
}

TEST_F(ContextTest, FocusMovesToTheFirstWidgetThatCanHaveIt)
{
    int               clicks{};
    kxui::Button*     button{};
    kxui::Label*      label{};
    kxui::Column*     form{};
    kxui::TextInput*  input{};
    kxui::ScrollView* view{};
    const auto        unused{kxui::text_input().Build()};
    mContext->SetRoot(kxui::scroll_view(kxui::column()
            .Child(kxui::button("Go").Bind(button).OnClick([&] { ++clicks; }))
            .Child(kxui::label("Far below").Bind(label))
            .Child(kxui::column().Padding({0.f, 1000.f, 0.f, 0.f}).Bind(form)
                .Child(kxui::label("Name"))
                .Child(kxui::text_input().Bind(input))))
        .Bind(view)
        .Height(100.f)
        .Build());

    EXPECT_FALSE(mContext->Focus(*unused));
    EXPECT_FALSE(mContext->Focus(*label));
    EXPECT_FALSE(mContext->WantsKeyboard());

    // Before the first layout, so the position is not known yet.
    EXPECT_TRUE(mContext->Focus(*form));
    EXPECT_TRUE(mContext->WantsText());
    mContext->PushText("Ana");
    mContext->Update();
    mContext->AdvanceTime(10.f);
    mContext->Update();
    EXPECT_EQ(input->GetText(), "Ana");
    EXPECT_GT(view->GetScroll(), 700.f);

    EXPECT_TRUE(mContext->Focus(*button));
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Enter});
    mContext->Update();
    mContext->AdvanceTime(10.f);
    mContext->Update();
    EXPECT_EQ(clicks, 1);
    EXPECT_LT(view->GetScroll(), 10.f);

    form->SetEnabled(false);
    EXPECT_FALSE(mContext->Focus(*input));
    form->SetEnabled(true);
    form->SetVisible(false);
    EXPECT_FALSE(mContext->Focus(*input));
    form->SetVisible(true);
    EXPECT_FALSE(mContext->WantsText());

    mContext->ClearFocus();
    EXPECT_FALSE(mContext->WantsKeyboard());
}

TEST_F(ContextTest, FocusStaysInsideTheOpenPopup)
{
    kxui::TextInput* below{};
    kxui::TextInput* inside{};
    mContext->SetRoot(kxui::column().Child(kxui::text_input().Bind(below)).Build());
    mContext->OpenDialog(kxui::column().Child(kxui::text_input().Bind(inside)).Build());

    EXPECT_FALSE(mContext->Focus(*below));
    EXPECT_TRUE(mContext->Focus(*inside));
    mContext->ClosePopup();
    EXPECT_TRUE(mContext->Focus(*below));
}

TEST_F(ContextTest, KeysThatMoveTheFocusAreNotTyped)
{
    kxui::Button*    button{};
    kxui::TextInput* input{};
    const auto       focusInput{[&] { mContext->Focus(*input); }};
    mContext->SetRoot(kxui::column()
        .Child(kxui::button("Search").Bind(button).OnClick(focusInput))
        .Child(kxui::text_input().Bind(input))
        .Build());
    ASSERT_TRUE(mContext->SetShortcut("/", focusInput));

    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Slash});
    mContext->PushText("/");
    mContext->PushText("a");
    mContext->Update();
    EXPECT_EQ(input->GetText(), "a");

    mContext->Focus(*button);
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Space});
    mContext->PushText(" ");
    mContext->Update();
    EXPECT_TRUE(mContext->WantsText());
    EXPECT_EQ(input->GetText(), "a");

    // Typed without a key that kxui knows.
    mContext->PushText("ă/");
    mContext->Update();
    EXPECT_EQ(input->GetText(), "aă/");
}
