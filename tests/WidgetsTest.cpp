#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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

TEST_F(WidgetsTest, TextInputEditsUtf8)
{
    kxui::TextInput* input{};
    std::string      changed;
    std::string      submitted;
    Show(kxui::text_input()
        .Bind(input)
        .OnChange([&](const std::string& text) { changed = text; })
        .OnSubmit([&](const std::string& text) { submitted = text; })
        .Build());
    Press(kxui::Key::Tab);
    for (const char32_t codepoint : {U'a', char32_t{0x219}, U' ', U'b'})
        mContext->PushEvent(kxui::TextEntered{codepoint});
    mContext->Update();
    EXPECT_EQ(changed, "a\xC8\x99 b");

    Press(kxui::Key::Left);
    Press(kxui::Key::Left);
    Press(kxui::Key::Backspace);
    EXPECT_EQ(changed, "a b");
    Press(kxui::Key::Delete);
    EXPECT_EQ(changed, "ab");

    Press(kxui::Key::Enter);
    EXPECT_EQ(submitted, "ab");
}

TEST_F(WidgetsTest, TextInputUsesTheClipboard)
{
    kxui::TextInput* input{};
    Show(kxui::text_input("one two").Bind(input).Build());
    Press(kxui::Key::Tab);
    for (int i{}; i < 3; ++i)
        Press(kxui::Key::Left, true);
    Press(kxui::Key::X, false, true);
    EXPECT_EQ(input->GetText(), "one ");
    EXPECT_EQ(mContext->ReadClipboard(), "two");

    mContext->WriteClipboard("a\r\nb");
    Press(kxui::Key::A, false, true);
    Press(kxui::Key::V, false, true);
    EXPECT_EQ(input->GetText(), "a b");
}

TEST_F(WidgetsTest, TextInputSelectsByDragging)
{
    kxui::TextInput* input{};
    Show(kxui::text_input("replace me").Bind(input).Build());
    Drag({1.f, 15.f}, {399.f, 15.f});
    mContext->PushEvent(kxui::TextEntered{U'x'});
    mContext->Update();
    EXPECT_EQ(input->GetText(), "x");
}

TEST_F(WidgetsTest, PasswordsStayHidden)
{
    kxui::TextInput* input{};
    std::string      shown;
    Show(kxui::text_input("one \xC8\x99").Password().Bind(input)
        .Paint([&shown](kxui::Painter&, const kxui::TextInputState& state) { shown = state.text; })
        .Build());
    const std::string dot{"\xE2\x80\xA2"};
    EXPECT_EQ(shown, dot + dot + dot + dot + dot);

    mContext->WriteClipboard("before");
    Press(kxui::Key::Tab);
    Press(kxui::Key::A, false, true);
    Press(kxui::Key::C, false, true);
    Press(kxui::Key::X, false, true);
    EXPECT_EQ(mContext->ReadClipboard(), "before");
    EXPECT_EQ(input->GetText(), "one \xC8\x99");

    // The pointer finds the characters between the dots.
    const auto  layout{mContext->GetLayoutContext()};
    const float x{mContext->GetTheme().fieldPadding.left + layout.MeasureText(dot + dot, 16.f).x};
    Drag({x, 15.f}, {x, 15.f});
    mContext->PushText("X");
    mContext->Update();
    EXPECT_EQ(input->GetText(), "onXe \xC8\x99");

    // The words are not revealed either.
    Press(kxui::Key::Backspace, false, true);
    EXPECT_EQ(input->GetText(), "e \xC8\x99");
    input->SetPassword(false);
    mContext->Update();
    EXPECT_EQ(shown, "e \xC8\x99");
}

TEST_F(WidgetsTest, ReadOnlyTextCanOnlyBeCopied)
{
    kxui::TextInput* input{};
    int              changes{};
    int              shortcuts{};
    bool             caret{};
    Show(kxui::text_input("fixed").ReadOnly().Bind(input)
        .OnChange([&changes](const std::string&) { ++changes; })
        .Paint([&caret](kxui::Painter&, const kxui::TextInputState& state) { caret = state.caret.has_value(); })
        .Build());
    ASSERT_TRUE(mContext->SetShortcut("Ctrl+Z", [&shortcuts] { ++shortcuts; }));
    Press(kxui::Key::Tab);
    EXPECT_FALSE(mContext->WantsText());
    EXPECT_FALSE(caret);

    Press(kxui::Key::A, false, true);
    Press(kxui::Key::X, false, true);
    EXPECT_EQ(mContext->ReadClipboard(), "fixed");
    Press(kxui::Key::V, false, true);
    Press(kxui::Key::Backspace);
    mContext->PushText("x");
    Press(kxui::Key::Z, false, true);
    EXPECT_EQ(input->GetText(), "fixed");
    EXPECT_EQ(changes, 0);
    EXPECT_EQ(shortcuts, 1);

    input->SetReadOnly(false);
    mContext->Update();
    EXPECT_TRUE(mContext->WantsText());
    EXPECT_TRUE(caret);
}

TEST_F(WidgetsTest, TextInputLimitsWhatIsTypedAndPasted)
{
    kxui::TextInput* input{};
    int              changes{};
    Show(kxui::text_input().MaxLength(3).Bind(input)
        .Filter([](char32_t character) { return character != U'-'; })
        .OnChange([&changes](const std::string&) { ++changes; })
        .Build());
    Press(kxui::Key::Tab);
    mContext->PushText("-\xC8\x99");
    mContext->Update();
    EXPECT_EQ(input->GetText(), "\xC8\x99");
    EXPECT_EQ(changes, 1);

    mContext->WriteClipboard("1-2-3");
    Press(kxui::Key::V, false, true);
    EXPECT_EQ(input->GetText(), "\xC8\x99" "12");
    mContext->PushText("4");
    mContext->Update();
    EXPECT_EQ(changes, 2);

    // The selection makes room for what replaces it.
    Press(kxui::Key::Left, true);
    mContext->PushText("4");
    mContext->Update();
    EXPECT_EQ(input->GetText(), "\xC8\x99" "14");

    input->SetText("longer-text");
    EXPECT_EQ(input->GetText(), "longer-text");
}

TEST_F(WidgetsTest, TextInputShowsErrorsBelowTheField)
{
    kxui::TextInput* input{};
    kxui::Label*     after{};
    kxui::Rect       field;
    Show(kxui::column()
        .Child(kxui::text_input("text").Bind(input).Paint([&field](kxui::Painter&, const kxui::TextInputState& state)
        {
            field = state.bounds;
            state.paintDefault();
        }))
        .Child(kxui::label("After").Bind(after))
        .Build());
    const auto count{[this]
    {
        return std::ranges::count(mContext->GetDrawData().vertices, mContext->GetTheme().error, &kxui::DrawVertex::color);
    }};
    const auto  valid{field};
    const float y{after->GetBounds().y};
    EXPECT_EQ(count(), 0);

    input->SetError("Too short");
    mContext->Update();
    EXPECT_EQ(input->GetError(), "Too short");
    EXPECT_EQ(field, valid);
    EXPECT_GT(after->GetBounds().y, y + 10.f);
    // More than the border alone.
    EXPECT_GT(count(), 20);

    input->SetError({});
    mContext->Update();
    EXPECT_FLOAT_EQ(after->GetBounds().y, y);
    EXPECT_EQ(count(), 0);
}

TEST_F(WidgetsTest, NumberInputsCanBeReadOnlyAndShowErrors)
{
    kxui::NumberInput* input{};
    Show(kxui::number_input(5.f).Step(1.f).Bind(input).Build());
    const float height{input->GetBounds().height};
    input->SetReadOnly(true);
    input->SetError("Too low");
    mContext->Update();
    EXPECT_GT(input->GetBounds().height, height);
    EXPECT_GT(std::ranges::count(mContext->GetDrawData().vertices, mContext->GetTheme().error, &kxui::DrawVertex::color), 20);

    Drag({10.f, 15.f}, {60.f, 15.f});
    EXPECT_FLOAT_EQ(input->GetValue(), 5.f);
    input->SetReadOnly(false);
    Drag({10.f, 15.f}, {60.f, 15.f});
    EXPECT_FLOAT_EQ(input->GetValue(), 55.f);
}

TEST(Hsv, RoundTripsColors)
{
    for (const auto color : {
             kxui::Color{255, 0, 0}, kxui::Color{12, 200, 97}, kxui::Color{40, 60, 250, 128}, kxui::Color{90, 90, 90},
             kxui::Color{0, 0, 0}, kxui::Color{255, 0, 200}
         })
        EXPECT_EQ(kxui::to_color(kxui::to_hsv(color), color.a), color);
}

TEST_F(WidgetsTest, ColorPickerPicksFromTheFieldAndTheHueBar)
{
    kxui::ColorPicker* picker{};
    kxui::Color        reported;
    Show(kxui::color_picker({255, 255, 255})
        .Bind(picker)
        .Size({200.f, 100.f})
        .OnChange([&](kxui::Color color) { reported = color; })
        .Build());

    // The hue must survive while the color itself is still white.
    Drag({190.f, 1.f}, {190.f, 100.f / 3.f});
    EXPECT_EQ(picker->GetColor(), (kxui::Color{255, 255, 255}));
    Drag({50.f, 50.f}, {180.f, -20.f});
    EXPECT_EQ(reported, (kxui::Color{0, 255, 0}));
}

TEST_F(WidgetsTest, ScrollViewScrollsWithTheWheelBarAndFocus)
{
    auto list{kxui::column()};
    for (int i{}; i < 20; ++i)
        list.Child(kxui::button("Item"));

    kxui::ScrollView* view{};
    Show(kxui::scroll_view(std::move(list)).Bind(view).Height(100.f).Build());
    const auto settle{[this]
    {
        mContext->Update();
        mContext->AdvanceTime(10.f);
        mContext->Update();
    }};
    ASSERT_GT(view->GetMaxScroll(), 0.f);
    const auto& bounds{view->GetBounds()};

    mContext->PushEvent(kxui::MouseMoved{{5.f, 5.f}});
    mContext->PushEvent(kxui::MouseScrolled{{0.f, -1.f}});
    settle();
    EXPECT_GT(view->GetScroll(), 0.f);

    mContext->PushEvent(kxui::MouseScrolled{{0.f, 100.f}});
    settle();
    EXPECT_FLOAT_EQ(view->GetScroll(), 0.f);

    const float barX{bounds.x + bounds.width - 4.f};
    Drag({barX, 5.f}, {barX, 1000.f});
    EXPECT_FLOAT_EQ(view->GetScroll(), view->GetMaxScroll());
    EXPECT_FALSE(mContext->WantsKeyboard());

    Press(kxui::Key::Tab);
    settle();
    EXPECT_FLOAT_EQ(view->GetScroll(), 0.f);
}

TEST_F(WidgetsTest, ScrollViewClipsClicks)
{
    int clicks{};
    Show(kxui::scroll_view(kxui::column()
            .Child(kxui::button("Visible").OnClick([&] { ++clicks; }))
            .Child(kxui::button("Hidden").OnClick([&] { clicks += 100; })))
        .Height(30.f)
        .Build());
    Drag({10.f, 45.f}, {10.f, 45.f});
    EXPECT_EQ(clicks, 0);
    Drag({10.f, 10.f}, {10.f, 10.f});
    EXPECT_EQ(clicks, 1);
}

TEST_F(WidgetsTest, CheckboxToggles)
{
    kxui::Checkbox* checkbox{};
    int             changes{};
    Show(kxui::checkbox("Enabled").Bind(checkbox).Checked().OnChange([&](bool) { ++changes; }).Build());
    EXPECT_TRUE(checkbox->IsChecked());
    EXPECT_EQ(changes, 0);

    Drag({30.f, 10.f}, {30.f, 10.f});
    EXPECT_FALSE(checkbox->IsChecked());
    Press(kxui::Key::Space);
    EXPECT_TRUE(checkbox->IsChecked());
    EXPECT_EQ(changes, 2);
}

TEST_F(WidgetsTest, WrapsTextOnlyAtSpaces)
{
    const auto  layout{mContext->GetLayoutContext()};
    const float width{layout.MeasureText("aaa bbb", 16.f).x};
    EXPECT_EQ(layout.WrapText("aaa bbb", 16.f, width), "aaa bbb");
    EXPECT_EQ(layout.WrapText("aaa bbb", 16.f, width - 1.f), "aaa\nbbb");
    EXPECT_EQ(layout.WrapText("aaa bbb aaa bbb\naaa", 16.f, width), "aaa bbb\naaa bbb\naaa");
    EXPECT_EQ(layout.WrapText("aaaaaaaaaa b c", 16.f, layout.MeasureText("aaa", 16.f).x), "aaaaaaaaaa\nb c");
    EXPECT_EQ(layout.WrapText("ab c", 16.f, 0.f), "ab\nc");
}

TEST_F(WidgetsTest, ElidesTheEndOfLongLines)
{
    const std::string ellipsis{"\xE2\x80\xA6"};
    const auto        layout{mContext->GetLayoutContext()};
    const auto        widthOf{[&layout](std::string_view text) { return layout.MeasureText(text, 16.f).x; }};
    EXPECT_EQ(layout.ElideText("aaa bbb", 16.f, widthOf("aaa bbb")), "aaa bbb");
    EXPECT_EQ(layout.ElideText("aaaaaaaa", 16.f, widthOf("aaa" + ellipsis)), "aaa" + ellipsis);
    EXPECT_EQ(layout.ElideText("aaaaaaaa\na\naaaaaaaa", 16.f, widthOf("aaa" + ellipsis)),
              "aaa" + ellipsis + "\na\naaa" + ellipsis);
    EXPECT_EQ(layout.ElideText("\xC8\x99\xC8\x99\xC8\x99\xC8\x99", 16.f, widthOf("\xC8\x99" + ellipsis)), "\xC8\x99" + ellipsis);
    EXPECT_EQ(layout.ElideText("aaa", 16.f, 0.f), ellipsis);
    EXPECT_EQ(layout.ElideText("", 16.f, 0.f), "");
}

TEST_F(WidgetsTest, ElidedLabelsStayOnOneLine)
{
    const std::string text{"A sentence that is much too long to fit on a single line of this rather small display"};
    kxui::Label*      elided{};
    kxui::Label*      beside{};
    Show(kxui::column()
        .Child(kxui::label(text).Elide().Bind(elided))
        .Child(kxui::row().Child(kxui::button("Fixed")).Child(kxui::label(text).Elide().Bind(beside).Grow()))
        .Build());

    const float lineHeight{mContext->GetLayoutContext().MeasureText("", 16.f).y};
    for (const auto* label : {elided, beside})
    {
        const auto& bounds{label->GetBounds()};
        EXPECT_FLOAT_EQ(bounds.height, lineHeight);
        EXPECT_GT(bounds.width, 200.f);
        EXPECT_LE(bounds.x + bounds.width, 400.f);
        EXPECT_EQ(label->GetText(), text);
    }
}

TEST_F(WidgetsTest, WrappedLabelsPushTheFollowingWidgetsDown)
{
    const std::string text{"A sentence that is much too long to fit on a single line of this rather small display"};
    kxui::Label*      wrapped{};
    kxui::Label*      beside{};
    kxui::Label*      after{};
    Show(kxui::column()
        .Child(kxui::label(text).Bind(wrapped))
        .Child(kxui::row().Child(kxui::button("Fixed")).Child(kxui::label(text).Bind(beside).Grow()))
        .Child(kxui::label("After").Bind(after))
        .Build());

    const float lineHeight{after->GetBounds().height};
    EXPECT_GE(wrapped->GetBounds().height, 2.f * lineHeight);
    EXPECT_LE(wrapped->GetBounds().width, 400.f);
    EXPECT_LE(beside->GetBounds().x + beside->GetBounds().width, 400.f);
    EXPECT_FLOAT_EQ(after->GetBounds().y, beside->GetBounds().y + beside->GetBounds().height);
}

TEST_F(WidgetsTest, DropdownSelectsWithMouseAndKeyboard)
{
    kxui::Dropdown*     dropdown{};
    std::vector<size_t> changes;
    Show(kxui::dropdown({"One", "Two", "Three"})
        .Bind(dropdown)
        .OnChange([&](size_t index) { changes.push_back(index); })
        .Build());
    const auto& bounds{dropdown->GetBounds()};

    Drag({10.f, 10.f}, {10.f, 10.f});
    ASSERT_TRUE(mContext->HasPopup());
    const kxui::Vec2 secondItem{20.f, bounds.height + 60.f};
    Drag(secondItem, secondItem);
    EXPECT_FALSE(mContext->HasPopup());
    EXPECT_EQ(dropdown->GetSelected(), 1);

    Press(kxui::Key::Enter);
    ASSERT_TRUE(mContext->HasPopup());
    Press(kxui::Key::Down);
    Press(kxui::Key::Enter);
    EXPECT_FALSE(mContext->HasPopup());

    Press(kxui::Key::Up);
    EXPECT_EQ(changes, (std::vector<size_t>{1, 2, 1}));
}

TEST_F(WidgetsTest, DropdownFiltersItsOptions)
{
    std::vector<std::string> options;
    for (int i{}; i < 100; ++i)
        options.push_back("Option " + std::to_string(i));
    options.push_back("The \xC8\x98 one");
    kxui::Dropdown* dropdown{};
    Show(kxui::dropdown(options).Searchable().Selected(50).Bind(dropdown).Build());
    Press(kxui::Key::Tab);
    Press(kxui::Key::Enter);
    ASSERT_TRUE(mContext->HasPopup());
    EXPECT_TRUE(mContext->WantsText());

    // Starts at the selected option.
    Press(kxui::Key::Down);
    Press(kxui::Key::Enter);
    EXPECT_FALSE(mContext->HasPopup());
    EXPECT_EQ(dropdown->GetSelected(), 51);

    // 7, 17, 27 and so on.
    Press(kxui::Key::Enter);
    mContext->PushText("7 OPT");
    mContext->Update();
    Press(kxui::Key::Down);
    Press(kxui::Key::Down);
    Press(kxui::Key::Up);
    Press(kxui::Key::Enter);
    EXPECT_EQ(dropdown->GetSelected(), 17);

    Press(kxui::Key::Enter);
    mContext->PushText("\xC8\x99");
    Press(kxui::Key::PageDown);
    Press(kxui::Key::Enter);
    EXPECT_EQ(dropdown->GetSelected(), 100);

    // Without a match, Enter keeps the popup open.
    Press(kxui::Key::Enter);
    mContext->PushText("nothing");
    Press(kxui::Key::Down);
    Press(kxui::Key::Enter);
    EXPECT_TRUE(mContext->HasPopup());
    Press(kxui::Key::Escape);
    EXPECT_FALSE(mContext->HasPopup());
    EXPECT_EQ(dropdown->GetSelected(), 100);
}

TEST_F(WidgetsTest, CommandPaletteRunsItemsOfAllMenus)
{
    std::string selected;
    const auto  report{[&selected](std::string text) { return [&selected, text] { selected = text; }; }};
    const std::vector<kxui::MenuItem> items{
        {.text = "File", .items = {
            {.text = "Save", .onSelect = report("save"), .shortcut = "Ctrl+S"},
            {.separator = true},
            {.text = "Recent", .items = {{.text = "castle", .onSelect = report("castle")}}}
        }},
        {.text = "Castle", .onSelect = report("wrong"), .enabled = false}
    };
    kxui::open_command_palette(*mContext, items);
    EXPECT_FALSE(mContext->HasPopup());

    kxui::TextInput* input{};
    Show(kxui::text_input().Bind(input).Build());
    Press(kxui::Key::Tab);
    kxui::open_command_palette(*mContext, items);
    mContext->PushText("castle recent");
    mContext->Update();
    Press(kxui::Key::Enter);
    EXPECT_EQ(selected, "castle");
    EXPECT_FALSE(mContext->HasPopup());

    // The focus is back where it was.
    mContext->PushText("a");
    mContext->Update();
    EXPECT_EQ(input->GetText(), "a");
}

TEST_F(WidgetsTest, DropdownHandlerMayReplaceTheTree)
{
    kxui::Dropdown* dropdown{};
    Show(kxui::dropdown({"One"})
        .Bind(dropdown)
        .OnChange([this](size_t) { mContext->SetRoot(kxui::label("Done").Build()); })
        .Build());
    Press(kxui::Key::Tab);
    Press(kxui::Key::Enter);
    Press(kxui::Key::Enter);
    EXPECT_FALSE(mContext->HasPopup());
    EXPECT_FALSE(mContext->WantsKeyboard());
}

TEST_F(WidgetsTest, LoadsMoreFonts)
{
    const auto font{mContext->LoadFont(KXUI_TEST_FONT)};
    ASSERT_TRUE(font);
    EXPECT_NE(*font, kxui::FontId::Default);
    EXPECT_FALSE(mContext->LoadFont("missing.ttf"));
    EXPECT_TRUE(mContext->AddFallbackFont(KXUI_TEST_FONT));

    kxui::Label* label{};
    Show(kxui::label("Text").Font(*font).Bind(label).Build());
    EXPECT_GT(label->GetBounds().width, 0.f);
}

TEST_F(WidgetsTest, TextAreasCanBeReadOnlyAndLimited)
{
    const auto countPlaceholder{[this]
    {
        return std::ranges::count(mContext->GetDrawData().vertices, mContext->GetTheme().placeholder, &kxui::DrawVertex::color);
    }};
    kxui::TextArea* area{};
    Show(kxui::text_area("").Placeholder("Notes").MaxLength(4).Bind(area).Build());
    EXPECT_GT(countPlaceholder(), 0);

    Press(kxui::Key::Tab);
    mContext->PushText("ab");
    Press(kxui::Key::Enter);
    mContext->PushText("cd");
    mContext->Update();
    EXPECT_EQ(area->GetText(), "ab\nc");
    EXPECT_EQ(countPlaceholder(), 0);

    area->SetReadOnly(true);
    mContext->PushText("x");
    Press(kxui::Key::Backspace);
    Press(kxui::Key::Enter);
    EXPECT_EQ(area->GetText(), "ab\nc");
    EXPECT_FALSE(mContext->WantsText());
    Press(kxui::Key::A, false, true);
    Press(kxui::Key::C, false, true);
    EXPECT_EQ(mContext->ReadClipboard(), "ab\nc");
}

class TextEditorTest : public WidgetsTest
{
protected:
    void Type(std::u32string_view text)
    {
        for (const auto codepoint : text)
            mEditor.HandleText(codepoint);
    }

    void PressKey(kxui::Key key, bool shift = false, bool shortcut = false)
    {
        mEditor.HandleKey({key, shift, shortcut}, *mContext);
    }

    kxui::TextEditor mEditor{"", kxui::TextEditor::Mode::SingleLine};
};

TEST_F(TextEditorTest, UndoesTypingWordByWord)
{
    Type(U"one two");
    PressKey(kxui::Key::Backspace);
    PressKey(kxui::Key::Backspace);
    EXPECT_EQ(mEditor.GetText(), "one t");
    PressKey(kxui::Key::Z, false, true);
    EXPECT_EQ(mEditor.GetText(), "one two");
    EXPECT_FALSE(mEditor.HasSelection());
    PressKey(kxui::Key::Z, false, true);
    EXPECT_EQ(mEditor.GetText(), "one");
    PressKey(kxui::Key::Z, true, true);
    PressKey(kxui::Key::Y, false, true);
    EXPECT_EQ(mEditor.GetText(), "one t");
    Type(U"!");
    PressKey(kxui::Key::Y, false, true);
    EXPECT_EQ(mEditor.GetText(), "one t!");
}

TEST_F(TextEditorTest, WorksOnWholeWords)
{
    Type(U"first, second");
    mEditor.SelectWord(9);
    EXPECT_EQ(mEditor.GetSelectedText(), "second");
    mEditor.MoveTo(mEditor.GetText().size(), false);
    PressKey(kxui::Key::Backspace, false, true);
    EXPECT_EQ(mEditor.GetText(), "first, ");
    PressKey(kxui::Key::Left, false, true);
    EXPECT_EQ(mEditor.GetCaret(), 5);
}

TEST_F(WidgetsTest, NumberInputDragsAndEdits)
{
    kxui::NumberInput* input{};
    float              reported{};
    Show(kxui::number_input(1.f)
        .Bind(input)
        .Range(-5.f, 50.f)
        .Step(0.5f)
        .OnChange([&](float value) { reported = value; })
        .Build());

    Drag({20.f, 10.f}, {30.f, 10.f});
    EXPECT_FLOAT_EQ(reported, 6.f);
    Press(kxui::Key::Left);
    EXPECT_FLOAT_EQ(reported, 5.5f);

    Drag({20.f, 10.f}, {20.f, 10.f});
    for (const char32_t codepoint : {U'1', U'2', U'.', U'5'})
        mContext->PushEvent(kxui::TextEntered{codepoint});
    Press(kxui::Key::Enter);
    EXPECT_FLOAT_EQ(reported, 12.5f);

    Press(kxui::Key::Enter);
    mContext->PushEvent(kxui::TextEntered{U'9'});
    Press(kxui::Key::Escape);
    EXPECT_FLOAT_EQ(input->GetValue(), 12.5f);

    mContext->PushEvent(kxui::TextEntered{U'9'});
    mContext->PushEvent(kxui::TextEntered{U'9'});
    Press(kxui::Key::Tab);
    mContext->ReleaseInteraction(*input);
    EXPECT_FLOAT_EQ(input->GetValue(), 50.f);
}

TEST_F(WidgetsTest, TextAreaEditsAcrossLines)
{
    kxui::TextArea* area{};
    Show(kxui::text_area("first\nsecond").Bind(area).Size({200.f, 60.f}).Build());
    Press(kxui::Key::Tab);
    Press(kxui::Key::Up);
    Press(kxui::Key::End);
    Press(kxui::Key::Enter);
    mContext->PushEvent(kxui::TextEntered{U'x'});
    mContext->Update();
    EXPECT_EQ(area->GetText(), "first\nx\nsecond");

    Press(kxui::Key::Home);
    Press(kxui::Key::Backspace);
    EXPECT_EQ(area->GetText(), "firstx\nsecond");
    Press(kxui::Key::Down, true);
    Press(kxui::Key::Delete);
    // Moving down keeps the horizontal position, which is closest to the third letter here.
    EXPECT_EQ(area->GetText(), "firstond");
    Press(kxui::Key::Z, false, true);
    EXPECT_EQ(area->GetText(), "firstx\nsecond");
}

TEST_F(WidgetsTest, TextAreaScrollsToTheCaret)
{
    Show(kxui::text_area("a long text that has to be wrapped into many lines because it is so long that it does not fit")
        .Size({120.f, 50.f})
        .Build());
    Press(kxui::Key::Tab);
    Press(kxui::Key::End, false, true);
    const auto* view{dynamic_cast<kxui::ScrollView*>(mContext->GetRoot()->GetChildren()[0]->GetChildren()[0].get())};
    ASSERT_TRUE(view);
    EXPECT_GT(view->GetMaxScroll(), 0.f);
    EXPECT_NEAR(view->GetScroll(), view->GetMaxScroll(), 1.f);
}

TEST(Hsv, ParsesHexadecimalColors)
{
    EXPECT_EQ(kxui::parse_hex("#1A2B3C"), (kxui::Color{0x1A, 0x2B, 0x3C}));
    EXPECT_EQ(kxui::parse_hex("f80"), (kxui::Color{0xFF, 0x88, 0x00}));
    EXPECT_EQ(kxui::parse_hex("#1A2B3C4D"), (kxui::Color{0x1A, 0x2B, 0x3C, 0x4D}));
    EXPECT_FALSE(kxui::parse_hex("#12345"));
    EXPECT_FALSE(kxui::parse_hex("zzz"));
    EXPECT_EQ(kxui::to_hex({1, 2, 255, 16}, true), "#0102FF10");
}

TEST_F(WidgetsTest, RadioGroupSelectsOneOption)
{
    kxui::RadioGroup*   group{};
    std::vector<size_t> changes;
    Show(kxui::radio_group({"A", "B", "C"})
        .Bind(group)
        .Selected(0)
        .OnChange([&](size_t index) { changes.push_back(index); })
        .Build());
    Drag({5.f, 35.f}, {5.f, 35.f});
    Drag({5.f, 35.f}, {5.f, 35.f});
    EXPECT_EQ(group->GetSelected(), 1);
    EXPECT_EQ(changes, std::vector<size_t>{1});
}

TEST_F(WidgetsTest, CollapsibleShowsItsContent)
{
    kxui::Collapsible* section{};
    kxui::Label*       after{};
    Show(kxui::column()
        .Child(kxui::collapsible("Section", kxui::button("Inside")).Bind(section))
        .Child(kxui::label("After").Bind(after))
        .Build());
    const float collapsed{after->GetBounds().y};

    Drag({10.f, 10.f}, {10.f, 10.f});
    EXPECT_TRUE(section->IsExpanded());
    for (int i{}; i < 3; ++i)
    {
        mContext->AdvanceTime(1.f);
        mContext->Update();
    }
    EXPECT_GT(after->GetBounds().y, collapsed + 20.f);
    EXPECT_FALSE(mContext->IsAnimating());
}

TEST_F(WidgetsTest, TabTitlesShareTheSpace)
{
    const std::string text{"A title that needs a lot of space"};
    kxui::Tabs*       tabs{};
    Show(kxui::tabs()
        .Bind(tabs)
        .Tab("Short", kxui::label("1"))
        .Tab(text, kxui::label("2"))
        .Tab(text, kxui::label("3"))
        .Build());
    const auto getTitles{[tabs] { return tabs->GetChildren()[0]->GetChildren(); }};
    const auto titles{getTitles()};
    ASSERT_EQ(titles.size(), 3);
    EXPECT_TRUE(titles[0]->GetTooltip().empty());
    EXPECT_EQ(titles[1]->GetTooltip(), text);
    EXPECT_NEAR(titles[1]->GetBounds().width, titles[2]->GetBounds().width, 0.1f);
    const auto& last{titles[2]->GetBounds()};
    EXPECT_NEAR(last.x + last.width, 400.f, 0.1f);

    mContext->SetDisplay({1200.f, 300.f}, 1.f);
    mContext->Update();
    EXPECT_TRUE(getTitles()[1]->GetTooltip().empty());
    EXPECT_GT(getTitles()[1]->GetBounds().width, 200.f);
}

TEST_F(WidgetsTest, TabsShowOneContent)
{
    kxui::Tabs*  tabs{};
    kxui::Label* first{};
    kxui::Label* second{};
    size_t       changed{};
    Show(kxui::tabs()
        .Bind(tabs)
        .Tab("First", kxui::label("1").Bind(first))
        .Tab("Second", kxui::label("2").Bind(second))
        .OnChange([&](size_t index) { changed = index; })
        .Build());
    EXPECT_TRUE(first->IsVisible());
    EXPECT_FALSE(second->IsVisible());

    Drag({80.f, 10.f}, {80.f, 10.f});
    EXPECT_EQ(changed, 1);
    EXPECT_FALSE(first->IsVisible());
    EXPECT_TRUE(second->IsVisible());
}

TEST_F(WidgetsTest, TreeViewExpandsAndSelects)
{
    kxui::TreeView*       tree{};
    std::vector<uint64_t> selected;
    std::vector<uint64_t> opened;
    Show(kxui::tree_view({
            {.id = 1, .text = "Root", .children = {{.id = 2, .text = "Child"}, {.id = 3, .text = "Other"}}},
            {.id = 4, .text = "Last"}
        })
        .Bind(tree)
        .OnSelect([&](uint64_t id) { selected.push_back(id); })
        .OnOpen([&](uint64_t id) { opened.push_back(id); })
        .Build());
    Press(kxui::Key::Tab);
    for (const auto key : {kxui::Key::Down, kxui::Key::Right, kxui::Key::Down, kxui::Key::Enter})
        Press(key);
    EXPECT_EQ(selected, (std::vector<uint64_t>{1, 2}));
    EXPECT_EQ(opened, std::vector<uint64_t>{2});

    Drag({12.f, 10.f}, {12.f, 10.f});
    EXPECT_FALSE(tree->IsExpanded(1));
    Drag({60.f, 40.f}, {60.f, 40.f});
    EXPECT_EQ(tree->GetSelected(), 4);
}

TEST_F(WidgetsTest, SplitterResizesItsAreas)
{
    kxui::Column* left{};
    kxui::Column* right{};
    mContext->SetRoot(kxui::split_row(kxui::column().Bind(left), kxui::column().Bind(right)).MinSize(50.f).Build());
    mContext->Update();
    EXPECT_FLOAT_EQ(left->GetBounds().width, 197.f);

    Drag({200.f, 50.f}, {103.f, 80.f});
    EXPECT_NEAR(left->GetBounds().width, 100.f, 0.5f);
    Drag({103.f, 50.f}, {-500.f, 80.f});
    EXPECT_FLOAT_EQ(left->GetBounds().width, 50.f);
    EXPECT_FLOAT_EQ(right->GetBounds().x + right->GetBounds().width, 400.f);
}

TEST_F(WidgetsTest, ListViewOnlyBuildsVisibleRows)
{
    size_t          built{};
    size_t          clicked{};
    kxui::ListView* list{};
    Show(kxui::list_view(1'000'000, 20.f, [&](size_t index)
        {
            ++built;
            return kxui::button(std::to_string(index)).OnClick([&clicked, index] { clicked = index; });
        })
        .Bind(list)
        .Height(100.f)
        .Build());
    EXPECT_LE(built, 7);
    EXPECT_FALSE(mContext->Update());

    list->ScrollToRow(500'000);
    mContext->Update();
    EXPECT_LE(built, 14);
    Drag({10.f, 30.f}, {10.f, 30.f});
    EXPECT_EQ(clicked, 500'001);

    list->SetCount(2);
    mContext->Update();
    Drag({10.f, 30.f}, {10.f, 30.f});
    EXPECT_EQ(clicked, 1);
}

TEST_F(WidgetsTest, TreeScrollsToNodes)
{
    std::vector<kxui::TreeNode> groups;
    for (uint64_t i{1}; i <= 30; ++i)
        groups.push_back({.id = i, .text = "Group", .children = {{.id = 100 + i, .text = "Node"}}});

    kxui::TreeView*   tree{};
    kxui::ScrollView* view{};
    Show(kxui::scroll_view(kxui::tree_view(std::move(groups)).Bind(tree)).Bind(view).Height(100.f).Build());

    const auto scrollTo{[&](uint64_t id)
    {
        tree->ScrollToNode(id);
        mContext->Update();
        // Lets the animation finish.
        mContext->AdvanceTime(1.f);
        mContext->Update();
    }};
    scrollTo(120);
    EXPECT_TRUE(tree->IsExpanded(20));
    EXPECT_TRUE(tree->GetNodes()[19].expanded);
    EXPECT_FALSE(tree->IsExpanded(19));

    // The node is the 21st row, and rows have the same height.
    const float row{tree->GetDesiredSize().y / 31.f};
    EXPECT_LE(view->GetScroll(), 20.f * row);
    EXPECT_GE(view->GetScroll() + 100.f, 21.f * row);

    const float scroll{view->GetScroll()};
    scrollTo(999);
    EXPECT_EQ(view->GetScroll(), scroll);
}

class DockAreaTest : public WidgetsTest
{
protected:
    void SetUp() override
    {
        WidgetsTest::SetUp();
        mContext->SetDisplay({800.f, 600.f}, 1.f);
        mContext->SetRoot(kxui::dock_area()
            .Bind(mArea)
            .Panel("Main", kxui::label("Main").Bind(mMain))
            .Panel("Tree", kxui::label("Tree").Bind(mTree), {.side = kxui::DockSide::Left, .ratio = 0.25f})
            .Panel("Log", kxui::label("Log").Bind(mLog), {.side = kxui::DockSide::Bottom, .relativeTo = "Main"})
            .OnClose([this](const std::string& title) { mClosed = title; })
            .Build());
        mContext->Update();
    }

    kxui::DockArea* mArea{};
    kxui::Label*    mMain{};
    kxui::Label*    mTree{};
    kxui::Label*    mLog{};
    std::string     mClosed;
};

TEST_F(DockAreaTest, ArrangesDockedPanels)
{
    EXPECT_LT(mTree->GetBounds().x, 20.f);
    EXPECT_GT(mMain->GetBounds().x, 200.f);
    EXPECT_FLOAT_EQ(mLog->GetBounds().x, mMain->GetBounds().x);
    EXPECT_GT(mLog->GetBounds().y, 400.f);
}

TEST_F(DockAreaTest, DraggingATabFloatsAndDocksThePanel)
{
    Drag({30.f, 20.f}, {500.f, 120.f});
    EXPECT_TRUE(mArea->IsFloating("Tree"));
    EXPECT_LT(mMain->GetBounds().x, 20.f);

    // The title bar next to the tab moves the window.
    const float before{mTree->GetBounds().x};
    Drag({650.f, 125.f}, {600.f, 145.f});
    EXPECT_FLOAT_EQ(mTree->GetBounds().x, before - 50.f);

    // Dropping on the marker in the middle of the main panel adds a tab to it.
    const float mainHeight{mLog->GetBounds().y - 60.f};
    Drag({450.f, 145.f}, {400.f, mainHeight / 2.f + 5.f});
    EXPECT_FALSE(mArea->IsFloating("Tree"));
    EXPECT_FLOAT_EQ(mTree->GetBounds().x, mMain->GetBounds().x);
}

TEST_F(DockAreaTest, ClosesPanels)
{
    const auto* tab{mArea->GetChildren()[0].get()};
    const auto& bounds{tab->GetBounds()};
    const kxui::Vec2 close{bounds.x + bounds.width - 15.f, bounds.y + bounds.height / 2.f};
    Drag(close, close);
    EXPECT_EQ(mClosed, "Tree");
    EXPECT_FALSE(mArea->HasPanel("Tree"));
    EXPECT_LT(mMain->GetBounds().x, 20.f);

    mArea->RemovePanel("Main");
    mArea->RemovePanel("Log");
    mContext->Update();
    EXPECT_TRUE(mArea->GetChildren().empty());
    EXPECT_FALSE(mContext->Update());
}

TEST_F(DockAreaTest, WindowsCoverWhatLiesBelow)
{
    mArea->MovePanel("Log", {.floating = kxui::Rect{250.f, 50.f, 200.f, 200.f}});
    mArea->MovePanel("Tree", {.floating = kxui::Rect{300.f, 100.f, 200.f, 200.f}});
    mContext->Update();
    EXPECT_TRUE(mArea->IsFloating("Log"));
    EXPECT_EQ(mArea->GetChildren().back()->GetChildren()[0].get(), mTree);

    // Pressing the lower window raises it.
    Drag({400.f, 65.f}, {400.f, 65.f});
    EXPECT_EQ(mArea->GetChildren().back()->GetChildren()[0].get(), mLog);
}

TEST(TextEditor, SelectsWordsWithinOneLine)
{
    kxui::TextEditor editor{"one two\n\nthree", kxui::TextEditor::Mode::MultiLine};
    editor.SelectWord(7);
    EXPECT_EQ(editor.GetSelectedText(), "two");
    editor.SelectWord(8);
    EXPECT_FALSE(editor.HasSelection());
    EXPECT_EQ(editor.GetCaret(), 8);
    editor.SelectWord(9);
    EXPECT_EQ(editor.GetSelectedText(), "three");
}

TEST_F(DockAreaTest, RestoresASavedLayout)
{
    mArea->MovePanel("Log", {.floating = kxui::Rect{250.f, 50.f, 200.f, 150.f}});
    mContext->Update();
    const auto saved{mArea->SaveLayout()};
    const auto treeBounds{mTree->GetBounds()};
    const auto logBounds{mLog->GetBounds()};

    mArea->MovePanel("Log", {.relativeTo = "Tree"});
    mArea->MovePanel("Main", {.side = kxui::DockSide::Top});
    mContext->Update();
    ASSERT_NE(mArea->SaveLayout(), saved);

    ASSERT_TRUE(mArea->LoadLayout(saved));
    mContext->Update();
    EXPECT_EQ(mArea->SaveLayout(), saved);
    EXPECT_EQ(mTree->GetBounds(), treeBounds);
    EXPECT_EQ(mLog->GetBounds(), logBounds);
    EXPECT_TRUE(mArea->IsFloating("Log"));
}

TEST_F(DockAreaTest, LoadsLayoutsWithOtherPanels)
{
    const auto saved{mArea->SaveLayout()};
    mArea->RemovePanel("Tree");
    mArea->AddPanel("New \"one\"", kxui::label("New").Build(), {.side = kxui::DockSide::Right});
    ASSERT_TRUE(mArea->LoadLayout(saved));
    mContext->Update();
    EXPECT_TRUE(mArea->HasPanel("New \"one\""));
    EXPECT_FALSE(mArea->HasPanel("Tree"));

    const auto quoted{mArea->SaveLayout()};
    EXPECT_TRUE(mArea->LoadLayout(quoted));
    EXPECT_EQ(mArea->SaveLayout(), quoted);
}

TEST_F(DockAreaTest, RejectsBrokenLayouts)
{
    const auto  saved{mArea->SaveLayout()};
    std::string nested{"kxui-dock 1 main"};
    for (int i{}; i < 100'000; ++i)
        nested += " split row 5000";

    for (const std::string& broken : {std::string{}, std::string{"kxui-dock 2"}, saved.substr(0, saved.size() / 2),
                                      saved + " extra", std::string{"kxui-dock 1 main tabs 0 99999999999"}, nested})
        EXPECT_FALSE(mArea->LoadLayout(broken)) << broken.substr(0, 60);
    EXPECT_EQ(mArea->SaveLayout(), saved);
}

class ViewportTest : public DockAreaTest
{
protected:
    void SetUp() override
    {
        DockAreaTest::SetUp();
        mContext->SetDesktop({100.f, 100.f}, {{0.f, 0.f, 1920.f, 1080.f}});
        // Outside of the main window, which is 800 units wide.
        Drag({30.f, 20.f}, {1000.f, 200.f});
        mContext->Update();
        ASSERT_EQ(mContext->GetViewports().size(), 1);
        mViewport = mContext->GetViewports()[0].id;
    }

    void DragInViewport(kxui::Vec2 from, kxui::Vec2 to)
    {
        mContext->PushEvent(kxui::MouseMoved{from, mViewport});
        mContext->PushEvent(kxui::MousePressed{});
        mContext->PushEvent(kxui::MouseMoved{to, mViewport});
        mContext->PushEvent(kxui::MouseReleased{});
        mContext->Update();
        mContext->Update();
    }

    kxui::ViewportId mViewport{};
};

TEST_F(ViewportTest, DroppingOutsideOpensAViewport)
{
    const auto& viewport{mContext->GetViewports()[0]};
    EXPECT_EQ(viewport.kind, kxui::ViewportKind::Window);
    EXPECT_GT(viewport.rect.x, 800.f);
    EXPECT_FALSE(viewport.drawData.vertices.empty());
    EXPECT_EQ(viewport.drawData.displaySize, viewport.rect.Size());
    EXPECT_FALSE(viewport.drawData.fontTexture.pixels.empty());
}

TEST_F(ViewportTest, MovesAndReattaches)
{
    const auto before{mContext->GetViewports()[0].rect};
    const kxui::Vec2 title{before.x + before.width - 30.f, before.y + 15.f};
    DragInViewport(title, title + kxui::Vec2{50.f, 30.f});
    ASSERT_EQ(mContext->GetViewports().size(), 1);
    EXPECT_EQ(mContext->GetViewports()[0].id, mViewport);
    EXPECT_FLOAT_EQ(mContext->GetViewports()[0].rect.x, before.x + 50.f);

    DragInViewport(title + kxui::Vec2{50.f, 30.f}, {600.f, 300.f});
    EXPECT_TRUE(mContext->GetViewports().empty());
    EXPECT_TRUE(mArea->IsFloating("Tree"));
}

TEST_F(ViewportTest, KeepsItsPlaceWhenTheMainWindowMoves)
{
    const float before{mContext->GetViewports()[0].rect.x};
    mContext->SetDesktop({150.f, 100.f}, {{0.f, 0.f, 1920.f, 1080.f}});
    mContext->Update();
    EXPECT_FLOAT_EQ(mContext->GetViewports()[0].rect.x, before - 50.f);
}

TEST_F(ViewportTest, DocksBackIntoTheMainWindow)
{
    const auto& bounds{mContext->GetViewports()[0].rect};
    DragInViewport({bounds.x + 30.f, bounds.y + 20.f}, {400.f, 210.f});
    EXPECT_FALSE(mArea->IsFloating("Tree"));
    EXPECT_TRUE(mContext->GetViewports().empty());
}

TEST_F(ViewportTest, ClosingTheWindowClosesItsPanels)
{
    mContext->NotifyViewportClosed(mViewport);
    mContext->Update();
    EXPECT_EQ(mClosed, "Tree");
    EXPECT_TRUE(mContext->GetViewports().empty());
}

TEST_F(ViewportTest, PopupsLeaveSmallWindows)
{
    kxui::Dropdown* dropdown{};
    mArea->AddPanel("Options", kxui::dropdown({"One", "Two", "Three", "Four", "Five", "Six"}).Bind(dropdown).Build(),
                    {.floating = kxui::Rect{1000.f, 400.f, 200.f, 100.f}});
    mContext->Update();
    mContext->Update();
    ASSERT_EQ(mContext->GetViewports().size(), 2);
    mViewport = mContext->GetViewports()[1].id;

    const auto center{dropdown->GetBounds().Position() + dropdown->GetBounds().Size() * 0.5f};
    DragInViewport(center, center);
    ASSERT_EQ(mContext->GetViewports().size(), 3);
    const auto& popup{mContext->GetViewports()[2]};
    EXPECT_EQ(popup.kind, kxui::ViewportKind::Popup);
    EXPECT_GT(popup.rect.height, 150.f);

    mViewport = popup.id;
    const kxui::Vec2 second{popup.rect.x + 30.f, popup.rect.y + 60.f};
    DragInViewport(second, second);
    EXPECT_EQ(dropdown->GetSelected(), 1);
    EXPECT_EQ(mContext->GetViewports().size(), 2);
}

TEST_F(WidgetsTest, TextAreaScrollsThePageAroundIt)
{
    kxui::ScrollView* page{};
    auto              content{kxui::column().Spacing(8.f)};
    for (int i{}; i < 12; ++i)
        content.Child(kxui::label("Line"));
    content.Child(kxui::column().Child(kxui::text_area("first").Size({200.f, 80.f})));
    mContext->SetRoot(kxui::column().Child(kxui::scroll_view(std::move(content)).Bind(page).Height(150.f)).Build());
    mContext->Update();

    Press(kxui::Key::Tab);
    page->ScrollTo(0.f);
    for (int i{}; i < 8; ++i)
        Press(kxui::Key::Enter);
    EXPECT_GT(page->GetScroll(), 0.f);
}

TEST_F(WidgetsTest, ReportsWhenTextIsWanted)
{
    kxui::TextInput* input{};
    Show(kxui::column().Child(kxui::button("Button")).Child(kxui::text_input().Bind(input)).Build());
    Press(kxui::Key::Tab);
    EXPECT_FALSE(mContext->WantsText());
    Press(kxui::Key::Tab);
    EXPECT_TRUE(mContext->WantsText());
    mContext->PushText("a\xC8\x99");
    mContext->Update();
    EXPECT_EQ(input->GetText(), "a\xC8\x99");
}

TEST_F(WidgetsTest, WindowsOnlyDockAreaLeavesTheRestFree)
{
    kxui::DockArea* area{};
    mContext->SetDisplay({800.f, 600.f}, 1.f);
    mContext->SetRoot(kxui::dock_area()
        .Bind(area)
        .WindowsOnly()
        .Panel("Tool", kxui::label("Tool"), {.floating = kxui::Rect{100.f, 100.f, 200.f, 150.f}})
        .Panel("Other", kxui::label("Other"))
        .Build());
    mContext->Update();
    EXPECT_TRUE(area->IsFloating("Other"));

    mContext->PushEvent(kxui::MouseMoved{{200.f, 200.f}});
    mContext->Update();
    EXPECT_TRUE(mContext->WantsMouse());
    mContext->PushEvent(kxui::MouseMoved{{700.f, 500.f}});
    mContext->Update();
    EXPECT_FALSE(mContext->WantsMouse());

    // The center of the area would be a docking marker otherwise.
    Drag({130.f, 120.f}, {400.f, 300.f});
    EXPECT_TRUE(area->IsFloating("Tool"));
}

class DragDropTest : public WidgetsTest
{
protected:
    void SetUp() override
    {
        WidgetsTest::SetUp();
        Show(kxui::column()
            .Spacing(10.f)
            .Child(kxui::button("Source").Bind(mSource).OnClick([this] { ++mClicks; }).Draggable([]
            {
                return kxui::DragPayload{"number", 42, "Forty-two"};
            }))
            .Child(kxui::label("Number target").Bind(mNumbers).OnDrop("number", [this](const kxui::DragPayload& payload)
            {
                mDropped = *payload.Get<int>();
            }, [this](const kxui::DragPayload&) { return mAccepts; }))
            .Child(kxui::label("Text target").Bind(mTexts).OnDrop("text", [this](const kxui::DragPayload&) { mDropped = -1; }))
            .Child(kxui::slider(0.f, 1.f).Bind(mSlider).Draggable([] { return kxui::DragPayload{"number", 1, ""}; }))
            .Build());
    }

    static kxui::Vec2 GetCenter(const kxui::Widget& widget)
    {
        return widget.GetBounds().Position() + widget.GetBounds().Size() * 0.5f;
    }

    kxui::Button* mSource{};
    kxui::Label*  mNumbers{};
    kxui::Label*  mTexts{};
    kxui::Slider* mSlider{};
    int           mClicks{};
    int           mDropped{};
    bool          mAccepts{true};
};

TEST_F(DragDropTest, DropsOnTargetsOfTheSameType)
{
    Drag(GetCenter(*mSource), GetCenter(*mTexts));
    EXPECT_EQ(mDropped, 0);
    Drag(GetCenter(*mSource), GetCenter(*mNumbers));
    EXPECT_EQ(mDropped, 42);
    EXPECT_EQ(mClicks, 0);
    EXPECT_FALSE(mContext->GetDragPayload());

    Drag(GetCenter(*mSource), GetCenter(*mSource));
    EXPECT_EQ(mClicks, 1);
}

TEST_F(DragDropTest, CanBeRefusedOrCancelled)
{
    mAccepts = false;
    Drag(GetCenter(*mSource), GetCenter(*mNumbers));
    EXPECT_EQ(mDropped, 0);
    mAccepts = true;

    mContext->PushEvent(kxui::MouseMoved{GetCenter(*mSource)});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseMoved{GetCenter(*mNumbers)});
    mContext->Update();
    ASSERT_TRUE(mContext->GetDragPayload());
    EXPECT_EQ(mContext->GetDragPayload()->label, "Forty-two");
    EXPECT_TRUE(mContext->WantsMouse());
    Press(kxui::Key::Escape);
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_FALSE(mContext->GetDragPayload());
    EXPECT_EQ(mDropped, 0);
    EXPECT_EQ(mClicks, 0);
}

TEST_F(DragDropTest, WidgetsKeepTheirOwnDragging)
{
    const auto& bounds{mSlider->GetBounds()};
    Drag({bounds.x + 10.f, GetCenter(*mSlider).y}, {bounds.x + bounds.width, GetCenter(*mSlider).y});
    EXPECT_FLOAT_EQ(mSlider->GetValue(), 1.f);
}

TEST_F(DragDropTest, TargetsMayBeRemovedMeanwhileOrByTheirHandler)
{
    mContext->PushEvent(kxui::MouseMoved{GetCenter(*mSource)});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseMoved{GetCenter(*mNumbers)});
    mContext->Update();
    kxui::Label* target{};
    mContext->SetRoot(kxui::label("New target").Bind(target).OnDrop("number", [this](const kxui::DragPayload&)
    {
        mDropped = 7;
        mContext->SetRoot(kxui::label("Done").Build());
    }).Build());
    mContext->Update();
    mContext->PushEvent(kxui::MouseMoved{{20.f, 20.f}});
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_EQ(mDropped, 7);
}

TEST_F(DragDropTest, FilesFromOutsideReachTheTargetBelowThePointer)
{
    using Files = std::vector<std::filesystem::path>;

    Files dropped;
    mTexts->AddDropTarget({.type = kxui::kFilesType, .onDrop = [&](const kxui::DragPayload& payload) { dropped = *payload.Get<Files>(); }});
    const Files files{"a.png", "b.png"};

    mContext->PushEvent(kxui::MouseMoved{GetCenter(*mNumbers)});
    mContext->PushEvent(kxui::FilesDropped{files});
    mContext->Update();
    EXPECT_TRUE(dropped.empty());
    EXPECT_EQ(mDropped, 0);

    // An open popup closes, like it does for a click outside of it.
    mContext->OpenPopup(kxui::label("Popup").Build(), *mSource, {.placement = kxui::PopupPlacement::Position, .position = {300.f, 250.f}});
    mContext->Update();
    mContext->PushEvent(kxui::MouseMoved{GetCenter(*mTexts)});
    mContext->PushEvent(kxui::FilesDropped{files});
    mContext->Update();
    EXPECT_EQ(dropped, files);
    EXPECT_FALSE(mContext->HasPopup());
    EXPECT_FALSE(mContext->GetDragPayload());
}

TEST_F(DragDropTest, TreeNodesCanBeDraggedOntoEachOther)
{
    std::vector<std::pair<uint64_t, std::optional<uint64_t>>> drops;
    kxui::TreeView*                                           tree{};
    mContext->SetRoot(kxui::tree_view({{.id = 1, .text = "A"}, {.id = 2, .text = "B"}, {.id = 3, .text = "C"}})
        .Bind(tree)
        .DraggableNodes([](uint64_t id) { return kxui::DragPayload{"node", id, "Node"}; })
        .OnNodeDrop({
            .type = "node",
            .onDrop = [&](const kxui::NodeDrop& drop, const kxui::DragPayload& payload)
            {
                EXPECT_EQ(drop.placement, kxui::NodePlacement::Inside);
                drops.emplace_back(*payload.Get<uint64_t>(), drop.id);
            },
            .accepts = [](const kxui::NodeDrop& drop, const kxui::DragPayload& payload) { return drop.id != *payload.Get<uint64_t>(); }
        })
        .Build());
    mContext->Update();
    const float row{tree->GetDesiredSize().y / 3.f};
    Drag({50.f, row * 0.5f}, {60.f, row * 2.5f});
    Drag({50.f, row * 1.5f}, {90.f, row * 1.6f});
    Drag({50.f, row * 1.5f}, {60.f, 250.f});
    EXPECT_EQ(drops, (std::vector<std::pair<uint64_t, std::optional<uint64_t>>>{{1, 3}, {2, std::nullopt}}));
}

TEST_F(ViewportTest, DragsPayloadsBetweenWindows)
{
    int          dropped{};
    kxui::Label* source{};
    mArea->AddPanel("Source", kxui::label("Drag me").Bind(source).Draggable([]
    {
        return kxui::DragPayload{"number", 5, "Five"};
    }).Build(), {.relativeTo = "Main"});
    mTree->AddDropTarget({.type = "number", .onDrop = [&](const kxui::DragPayload& payload) { dropped = *payload.Get<int>(); }});
    mContext->Update();
    // The events keep coming from the window where the drag started.
    const auto start{source->GetBounds().Position() + kxui::Vec2{5.f, 5.f}};
    const auto end{mTree->GetBounds().Position() + kxui::Vec2{5.f, 5.f}};
    mContext->PushEvent(kxui::MouseMoved{start});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseMoved{end});
    mContext->Update();
    ASSERT_EQ(mContext->GetViewports().size(), 2);
    EXPECT_EQ(mContext->GetViewports()[1].kind, kxui::ViewportKind::Overlay);
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_EQ(dropped, 5);
    EXPECT_EQ(mContext->GetViewports().size(), 1);
}

TEST_F(ViewportTest, AcceptsFilesInFloatingWindows)
{
    size_t dropped{};
    mTree->AddDropTarget({.type = kxui::kFilesType, .onDrop = [&](const kxui::DragPayload& payload)
    {
        dropped = payload.Get<std::vector<std::filesystem::path>>()->size();
    }});
    mContext->PushEvent(kxui::MouseMoved{mTree->GetBounds().Position() + kxui::Vec2{5.f, 5.f}, mViewport});
    mContext->PushEvent(kxui::FilesDropped{{"a.png", "b.png"}});
    mContext->Update();
    EXPECT_EQ(dropped, 2);
}

TEST_F(WidgetsTest, DisabledWidgetsIgnoreInput)
{
    int              clicks{};
    kxui::Column*    group{};
    kxui::TextInput* input{};
    Show(kxui::column()
        .Child(kxui::column()
            .Bind(group)
            .Child(kxui::button("Inside").OnClick([&] { ++clicks; }))
            .Child(kxui::text_input().Bind(input)))
        .Child(kxui::button("Outside").OnClick([&] { clicks += 100; }))
        .Build());
    Press(kxui::Key::Tab);
    Press(kxui::Key::Tab);
    EXPECT_TRUE(mContext->WantsText());

    group->SetEnabled(false);
    EXPECT_FALSE(input->IsEnabled());
    EXPECT_FALSE(mContext->WantsKeyboard());
    Drag({10.f, 10.f}, {10.f, 10.f});
    EXPECT_EQ(clicks, 0);
    // The application below the interface must not get the click either.
    EXPECT_TRUE(mContext->WantsMouse());
    EXPECT_EQ(mContext->GetCursorShape(), kxui::CursorShape::Arrow);
    EXPECT_LT(mContext->GetDrawData().vertices.front().color.a, 255);
    Press(kxui::Key::Tab);
    Press(kxui::Key::Enter);
    EXPECT_EQ(clicks, 100);

    group->SetEnabled(true);
    Drag({10.f, 10.f}, {10.f, 10.f});
    EXPECT_EQ(clicks, 101);
}

TEST_F(WidgetsTest, WidgetRefsBecomeEmptyWithTheWidget)
{
    kxui::WidgetRef<kxui::Label>  label;
    kxui::WidgetRef<kxui::Column> group;
    EXPECT_FALSE(label);
    {
        auto unused{kxui::label("Never shown").Bind(label)};
        EXPECT_TRUE(label);
    }
    EXPECT_FALSE(label);

    kxui::Column* root{};
    Show(kxui::column()
        .Bind(root)
        .Child(kxui::column().Bind(group).Child(kxui::label("Inside").Bind(label)))
        .Build());
    ASSERT_TRUE(label);
    label.Get()->SetText("Changed");
    const auto copy{label};

    // Empty right away, although the widgets live until the end of the update.
    root->Clear();
    EXPECT_FALSE(label);
    EXPECT_FALSE(copy);
    EXPECT_FALSE(group);
}

TEST_F(WidgetsTest, StylesChangeTheThemeOfASubtree)
{
    constexpr kxui::Color red{200, 40, 40};
    const auto            count{[this](kxui::Color color)
    {
        return std::ranges::count(mContext->GetDrawData().vertices, color, &kxui::DrawVertex::color);
    }};
    kxui::Column* group{};
    kxui::Button* inside{};
    kxui::Button* outside{};
    Show(kxui::column()
        .Child(kxui::column()
            .Bind(group)
            .Style([red](kxui::Theme& theme) { theme.button = red; })
            .Child(kxui::button("Same").Bind(inside).Style([](kxui::Theme& theme) { theme.fontSize *= 2.f; })))
        .Child(kxui::button("Same").Bind(outside))
        .Build());
    EXPECT_GT(count(red), 0);
    EXPECT_GT(count(mContext->GetTheme().button), 0);
    EXPECT_GT(inside->GetDesiredSize().y, outside->GetDesiredSize().y);
    EXPECT_EQ(inside->GetTheme().button, red);

    // What the style does not mention follows the theme of the context.
    auto theme{mContext->GetTheme()};
    theme.text = {1, 2, 3};
    mContext->SetTheme(theme);
    EXPECT_EQ(inside->GetTheme().text, theme.text);
    EXPECT_FLOAT_EQ(inside->GetTheme().fontSize, theme.fontSize * 2.f);

    group->SetStyle({});
    mContext->Update();
    EXPECT_EQ(count(red), 0);
}

TEST_F(WidgetsTest, WidgetsUseTheFontOfTheTheme)
{
    // Both ids have the same glyphs, so the atlas only stays the same when nothing falls back to the default font.
    const auto draw{[](bool themed, std::optional<kxui::FontId> labelFont) -> std::vector<uint8_t>
    {
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        if (!context)
            return {};
        const auto font{(*context)->LoadFont(KXUI_TEST_FONT)};
        if (!font)
            return {};

        auto theme{(*context)->GetTheme()};
        theme.font = themed ? *font : kxui::FontId::Default;
        (*context)->SetTheme(theme);
        (*context)->SetDisplay({600.f, 1200.f}, 1.f);
        auto label{std::make_unique<kxui::Label>("Label that wraps")};
        label->SetFont(labelFont);
        (*context)->SetRoot(kxui::column()
            .Child(std::move(label))
            .Child(kxui::button("Button"))
            .Child(kxui::checkbox("Checkbox"))
            .Child(kxui::radio_group({"Radio"}))
            .Child(kxui::dropdown({"Dropdown"}).Selected(0))
            .Child(kxui::text_input("Input"))
            .Child(kxui::text_area("Area"))
            .Child(kxui::number_input(12.5f))
            .Child(kxui::collapsible("Section", kxui::label("Inside")))
            .Child(kxui::tabs().Tab("Tab", kxui::label("Page")))
            .Child(kxui::tree_view({{.id = 1, .text = "Tree"}}))
            .Child(kxui::menu_bar().Menu("Menu", {{.text = "Item"}}))
            .Child(kxui::table({{.title = "Title"}}, 1, [](size_t, size_t) { return std::string{"Cell"}; }))
            .Build());
        (*context)->Update();
        const auto pixels{(*context)->GetDrawData().fontTexture.pixels};
        return {pixels.begin(), pixels.end()};
    }};

    const auto expected{draw(false, {})};
    ASSERT_FALSE(expected.empty());
    EXPECT_TRUE(draw(true, {}) == expected);
    // A label can still choose another font, which adds its glyphs.
    EXPECT_FALSE(draw(true, kxui::FontId::Default) == expected);
}

TEST_F(WidgetsTest, PaintFunctionsReplaceTheLookOnly)
{
    constexpr kxui::Color red{250, 1, 2};
    const auto            count{[this](kxui::Color color)
    {
        return std::ranges::count(mContext->GetDrawData().vertices, color, &kxui::DrawVertex::color);
    }};
    kxui::Button*     button{};
    kxui::ButtonState seen;
    int               clicks{};
    Show(kxui::button("Play").Bind(button).OnClick([&] { ++clicks; }).Build());
    const auto size{button->GetDesiredSize()};
    ASSERT_GT(count(mContext->GetTheme().button), 0);

    button->SetPaintFunction([&](kxui::Painter& painter, const kxui::ButtonState& state)
    {
        seen = state;
        EXPECT_EQ(state.text, "Play");
        painter.FillRect(state.bounds, red);
    });
    mContext->Update();
    EXPECT_EQ(count(red), 4);
    EXPECT_EQ(mContext->GetDrawData().vertices.size(), 4);
    EXPECT_EQ(button->GetDesiredSize(), size);
    EXPECT_FLOAT_EQ(seen.hover, 0.f);
    EXPECT_FALSE(seen.icon);

    Drag({5.f, 5.f}, {5.f, 5.f});
    mContext->AdvanceTime(1.f);
    mContext->Update();
    EXPECT_EQ(clicks, 1);
    EXPECT_FLOAT_EQ(seen.hover, 1.f);

    // The usual look can stay below something else, or come back.
    button->SetPaintFunction([&](kxui::Painter& painter, const kxui::ButtonState& state)
    {
        state.paintDefault();
        painter.FillRect({0.f, 0.f, 2.f, 2.f}, red);
    });
    mContext->Update();
    EXPECT_EQ(count(red), 4);
    EXPECT_GT(count(mContext->GetTheme().text), 0);
    button->SetPaintFunction({});
    mContext->Update();
    EXPECT_EQ(count(red), 0);
    EXPECT_GT(count(mContext->GetTheme().text), 0);
}

TEST_F(WidgetsTest, PaintFunctionsReceiveTheState)
{
    kxui::CheckboxState      checkbox;
    kxui::SliderState        slider;
    kxui::ProgressBarState   progress;
    std::vector<float>       selected(2);
    std::vector<std::string> options(2);
    kxui::RadioGroup*        group{};
    Show(kxui::column()
        .Child(kxui::checkbox("Check").Checked().Paint([&](kxui::Painter&, const kxui::CheckboxState& state) { checkbox = state; }))
        .Child(kxui::slider(10.f, 20.f).Value(15.f).Width(100.f).Enabled(false)
            .Paint([&](kxui::Painter&, const kxui::SliderState& state) { slider = state; }))
        .Child(kxui::progress_bar(0.25f).Paint([&](kxui::Painter&, const kxui::ProgressBarState& state) { progress = state; }))
        .Child(kxui::radio_group({"One", "Two"}).Selected(1).Bind(group).Paint([&](kxui::Painter&, const kxui::RadioState& state)
        {
            selected[state.index] = state.selected;
            options[state.index] = state.text;
        }))
        .Build());
    EXPECT_FLOAT_EQ(checkbox.checked, 1.f);
    EXPECT_TRUE(checkbox.enabled);
    EXPECT_FLOAT_EQ(checkbox.box.width, 20.f);
    EXPECT_FALSE(slider.enabled);
    EXPECT_FLOAT_EQ(slider.value, 15.f);
    EXPECT_FLOAT_EQ(slider.progress, 0.5f);
    EXPECT_FLOAT_EQ(slider.thumb.x, 50.f);
    EXPECT_FLOAT_EQ(progress.progress, 0.25f);
    EXPECT_EQ(selected, (std::vector{0.f, 1.f}));
    EXPECT_EQ(options, (std::vector<std::string>{"One", "Two"}));

    group->SetSelected(0);
    mContext->Update();
    mContext->AdvanceTime(1.f);
    mContext->Update();
    EXPECT_EQ(selected, (std::vector{1.f, 0.f}));
}

TEST_F(WidgetsTest, PaintFunctionsOfADropdownReceiveTheState)
{
    kxui::DropdownState            field;
    std::string                    text;
    std::vector<kxui::OptionState> options(2);
    kxui::Dropdown*                dropdown{};
    Show(kxui::dropdown({"One", "Two"}).Placeholder("Pick").Bind(dropdown)
        .Paint([&](kxui::Painter&, const kxui::DropdownState& state)
        {
            field = state;
            text = state.text;
        })
        .PaintOption([&](kxui::Painter&, const kxui::OptionState& state) { options[state.index] = state; })
        .Build());
    EXPECT_EQ(text, "Pick");
    EXPECT_TRUE(field.placeholder);
    EXPECT_FALSE(field.open);
    EXPECT_TRUE(mContext->GetDrawData().vertices.empty());

    dropdown->SetSelected(1);
    Drag({5.f, 5.f}, {5.f, 5.f});
    mContext->AdvanceTime(1.f);
    mContext->Update();
    EXPECT_EQ(text, "Two");
    EXPECT_FALSE(field.placeholder);
    EXPECT_TRUE(field.open);
    EXPECT_FALSE(options[0].selected);
    EXPECT_TRUE(options[1].selected);
    EXPECT_GT(options[1].bounds.y, options[0].bounds.y);

    // The options still react.
    Drag(options[0].bounds.Position() + kxui::Vec2{3.f, 3.f}, options[0].bounds.Position() + kxui::Vec2{3.f, 3.f});
    EXPECT_EQ(dropdown->GetSelected(), 0);
    EXPECT_FALSE(field.open);
}

TEST_F(WidgetsTest, PaintFunctionsOfTextFieldsKeepTheText)
{
    constexpr kxui::Color red{250, 1, 2};
    const auto            count{[this](kxui::Color color)
    {
        return std::ranges::count(mContext->GetDrawData().vertices, color, &kxui::DrawVertex::color);
    }};
    const auto& theme{mContext->GetTheme()};
    bool        placeholder{};
    bool        caret{};
    float       selected{};
    std::string text;
    Show(kxui::text_input().Placeholder("Name").Paint([&](kxui::Painter& painter, const kxui::TextInputState& state)
    {
        placeholder = state.placeholder;
        caret = state.caret.has_value();
        selected = state.selection.value_or(kxui::Rect{}).width;
        text = state.text;
        painter.FillRect(state.bounds, red);
        state.paintText();
    }).Build());
    EXPECT_EQ(count(red), 4);
    EXPECT_EQ(count(theme.field), 0);
    EXPECT_GT(count(theme.placeholder), 0);
    EXPECT_EQ(text, "Name");
    EXPECT_TRUE(placeholder);
    EXPECT_FALSE(caret);

    Press(kxui::Key::Tab);
    mContext->PushEvent(kxui::TextEntered{U'a'});
    Press(kxui::Key::A, false, true);
    EXPECT_EQ(text, "a");
    EXPECT_FALSE(placeholder);
    EXPECT_TRUE(caret);
    EXPECT_GT(selected, 0.f);
    EXPECT_GT(count(theme.selection), 0);

    // A number has no caret until it is edited.
    Show(kxui::number_input(2.5f).Paint([&](kxui::Painter&, const kxui::TextInputState& state)
    {
        text = state.text;
        caret = state.caret.has_value();
    }).Build());
    EXPECT_EQ(text, "2.50");
    Press(kxui::Key::Tab);
    EXPECT_FALSE(caret);
    Press(kxui::Key::Enter);
    EXPECT_TRUE(caret);

    kxui::TextAreaState area;
    Show(kxui::text_area("Text").Size({200.f, 80.f}).Paint([&](kxui::Painter&, const kxui::TextAreaState& state)
    {
        area = state;
        state.paintText();
    }).Build());
    EXPECT_FLOAT_EQ(area.bounds.width, 200.f);
    EXPECT_EQ(count(theme.field), 0);
    EXPECT_GT(count(theme.text), 0);
    Press(kxui::Key::Tab);
    mContext->AdvanceTime(1.f);
    mContext->Update();
    EXPECT_FLOAT_EQ(area.focus, 1.f);
}

TEST_F(WidgetsTest, PaintFunctionsOfTitlesAndNodesReceiveTheState)
{
    kxui::Tabs*                     tabs{};
    kxui::Collapsible*              section{};
    std::vector<bool>               selected(2);
    kxui::CollapsibleState          title;
    std::vector<kxui::TreeRowState> nodes;
    Show(kxui::column()
        .Child(kxui::tabs().Bind(tabs).Tab("One", kxui::column()).Tab("Two", kxui::column())
            .Paint([&](kxui::Painter&, const kxui::TabState& state) { selected[state.index] = state.selected; }))
        .Child(kxui::collapsible("Section", kxui::column()).Bind(section)
            .Paint([&](kxui::Painter&, const kxui::CollapsibleState& state) { title = state; }))
        .Child(kxui::tree_view({{.id = 7, .text = "Root", .children = {{.id = 8, .text = "Leaf"}}, .expanded = true}}).Selected(8)
            .PaintRow([&](kxui::Painter&, const kxui::TreeRowState& state) { nodes.push_back(state); }))
        .Build());
    EXPECT_TRUE(mContext->GetDrawData().vertices.empty());
    EXPECT_EQ(selected, (std::vector{true, false}));
    EXPECT_FLOAT_EQ(title.expanded, 0.f);
    ASSERT_EQ(nodes.size(), 2);
    EXPECT_EQ(nodes[0].id, 7);
    EXPECT_TRUE(nodes[0].arrow);
    EXPECT_TRUE(nodes[0].expanded);
    EXPECT_EQ(nodes[1].depth, 1);
    EXPECT_FALSE(nodes[1].arrow);
    EXPECT_TRUE(nodes[1].selected);

    tabs->SetSelected(1);
    section->SetExpanded(true);
    mContext->Update();
    mContext->AdvanceTime(1.f);
    mContext->Update();
    EXPECT_EQ(selected, (std::vector{false, true}));
    EXPECT_FLOAT_EQ(title.expanded, 1.f);
}

TEST_F(WidgetsTest, EmptyStyleColorsFollowTheTheme)
{
    constexpr kxui::Color green{46, 160, 90};
    constexpr kxui::Color blue{10, 20, 250};
    const auto            count{[this](kxui::Color color)
    {
        return std::ranges::count(mContext->GetDrawData().vertices, color, &kxui::DrawVertex::color);
    }};
    auto theme{mContext->GetTheme()};
    theme.accent = blue;
    mContext->SetTheme(theme);
    Show(kxui::checkbox("Check").Checked().Build());
    EXPECT_GT(count(blue), 0);

    theme.checkbox.fill = green;
    mContext->SetTheme(theme);
    mContext->Update();
    EXPECT_GT(count(green), 0);
    EXPECT_EQ(count(blue), 0);

    // The style of one kind of widget leaves the others alone.
    Show(kxui::progress_bar(1.f).Build());
    EXPECT_GT(count(blue), 0);
    EXPECT_EQ(count(green), 0);
}

TEST_F(WidgetsTest, StylesChangeTheSizeOfControls)
{
    kxui::Checkbox*    checkbox{};
    kxui::RadioGroup*  radio{};
    kxui::Slider*      slider{};
    kxui::ProgressBar* progress{};
    Show(kxui::column()
        .Style([](kxui::Theme& theme)
        {
            theme.checkbox.size = 40.f;
            theme.checkbox.textGap = 0.f;
            theme.radio.size = 50.f;
            theme.slider.thumbRadius = 30.f;
            theme.progressBar.height = 3.f;
        })
        .Child(kxui::checkbox("").Bind(checkbox))
        .Child(kxui::radio_group({"One"}).Bind(radio))
        .Child(kxui::slider(0.f, 1.f).Bind(slider))
        .Child(kxui::progress_bar(0.f).Bind(progress))
        .Build());
    EXPECT_EQ(checkbox->GetDesiredSize(), (kxui::Vec2{40.f, 40.f}));
    EXPECT_FLOAT_EQ(radio->GetDesiredSize().y, 50.f);
    EXPECT_FLOAT_EQ(slider->GetDesiredSize().y, 60.f);
    EXPECT_FLOAT_EQ(progress->GetDesiredSize().y, 3.f);
}

TEST_F(WidgetsTest, StyledSlidersFollowThePointer)
{
    kxui::Slider* slider{};
    Show(kxui::slider(0.f, 1.f).Width(200.f).Bind(slider).Style([](kxui::Theme& theme) { theme.slider.thumbRadius = 50.f; }).Build());
    // Only the 100 units between the outermost centers of the thumb change the value.
    Drag({75.f, 50.f}, {75.f, 50.f});
    EXPECT_FLOAT_EQ(slider->GetValue(), 0.25f);
}

TEST_F(WidgetsTest, StyledTreesFindTheArrow)
{
    kxui::TreeView* tree{};
    Show(kxui::tree_view({{.id = 1, .text = "Root", .children = {{.id = 2, .text = "Child", .children = {{.id = 3, .text = "Leaf"}}}},
                           .expanded = true}})
        .Bind(tree)
        .Style([](kxui::Theme& theme)
        {
            theme.tree.indent = 60.f;
            theme.tree.rowPadding = 20.f;
        })
        .Build());
    const float row{tree->GetBounds().height / 2.f};
    Drag({100.f, row * 1.5f}, {100.f, row * 1.5f});
    EXPECT_TRUE(tree->IsExpanded(2));
    EXPECT_FALSE(tree->GetSelected());
}

TEST_F(WidgetsTest, StyledScrollBarsAndSplittersTakeTheirSpace)
{
    kxui::Button* content{};
    Show(kxui::scroll_view(kxui::column().AlignItems(kxui::Align::Stretch).Child(kxui::button("Wide").Bind(content))
            .Child(kxui::column().Padding(200.f)))
        .Height(100.f)
        .Style([](kxui::Theme& theme) { theme.scrollBar.width = 30.f; })
        .Build());
    EXPECT_FLOAT_EQ(content->GetBounds().width, content->GetParent()->GetParent()->GetBounds().width - 30.f);

    kxui::Label* first{};
    kxui::Label* second{};
    mContext->SetRoot(kxui::split_row(kxui::label("A").Bind(first), kxui::label("B").Bind(second))
        .Style([](kxui::Theme& theme) { theme.splitter.thickness = 20.f; })
        .Build());
    mContext->Update();
    EXPECT_FLOAT_EQ(second->GetBounds().x - first->GetBounds().x - first->GetBounds().width, 20.f);
}

TEST_F(WidgetsTest, StyledTextFieldsPlaceTheCaretWhereTheTextIs)
{
    kxui::TextInput* input{};
    Show(kxui::text_input("wide text").Bind(input).Style([](kxui::Theme& theme)
    {
        theme.fontSize = 32.f;
        theme.fieldPadding = kxui::Edges::all(30.f);
    }).Build());
    const auto  layout{mContext->GetLayoutContext()};
    const float x{30.f + layout.MeasureText("wide ", 32.f).x};
    Drag({x, 40.f}, {x, 40.f});
    mContext->PushText("X");
    mContext->Update();
    EXPECT_EQ(input->GetText(), "wide Xtext");
}

TEST_F(WidgetsTest, ScrollViewsCanScrollHorizontally)
{
    kxui::ScrollView* view{};
    kxui::Button*     last{};
    auto              wide{kxui::row()};
    for (int i{}; i < 10; ++i)
        wide.Child(kxui::button("Button").Bind(last));
    Show(kxui::scroll_view(std::move(wide)).Bind(view).MaxHeight(200.f).Horizontal().Build());

    // The view stays inside of the window and only makes room for the one bar it needs.
    EXPECT_LE(view->GetBounds().width, 400.f);
    EXPECT_FLOAT_EQ(view->GetMaxScroll(), 0.f);
    ASSERT_GT(view->GetMaxHorizontalScroll(), 100.f);
    EXPECT_GT(last->GetBounds().x, 400.f);

    mContext->PushEvent(kxui::MouseMoved{{50.f, 10.f}});
    mContext->PushEvent(kxui::MouseScrolled{{-1.f, 0.f}});
    mContext->Update();
    mContext->AdvanceTime(1.f);
    mContext->Update();
    EXPECT_FLOAT_EQ(view->GetHorizontalScroll(), 56.f);

    const auto& bounds{view->GetBounds()};
    const float bar{bounds.y + bounds.height - 4.f};
    Drag({bounds.x + 2.f, bar}, {bounds.x + bounds.width, bar});
    EXPECT_FLOAT_EQ(view->GetHorizontalScroll(), view->GetMaxHorizontalScroll());
    EXPECT_LE(last->GetBounds().x + last->GetBounds().width, bounds.x + bounds.width);

    // Tab goes back to the first button and brings it into view.
    Press(kxui::Key::Tab);
    mContext->AdvanceTime(1.f);
    mContext->Update();
    EXPECT_FLOAT_EQ(view->GetHorizontalScroll(), 0.f);
}

TEST_F(WidgetsTest, ScrollBarsMakeRoomForEachOther)
{
    kxui::ScrollView* view{};
    Show(kxui::scroll_view(kxui::image(kxui::TextureId{7}, {300.f, 95.f})).Bind(view).Height(100.f).Horizontal().Build());
    EXPECT_FLOAT_EQ(view->GetMaxScroll(), 0.f);
    EXPECT_FLOAT_EQ(view->GetMaxHorizontalScroll(), 0.f);

    // Too wide, and the bar below then hides a part of the height.
    Show(kxui::scroll_view(kxui::image(kxui::TextureId{7}, {500.f, 95.f})).Bind(view).Height(100.f).Horizontal().Build());
    EXPECT_FLOAT_EQ(view->GetMaxScroll(), 7.f);
    EXPECT_FLOAT_EQ(view->GetMaxHorizontalScroll(), 500.f - (view->GetBounds().width - 12.f));
}

TEST_F(WidgetsTest, GridsAlignColumnsAcrossRows)
{
    constexpr kxui::TextureId texture{7};
    std::vector<kxui::Image*> cells(4);
    mContext->SetRoot(kxui::grid({0.f, 1.f, 3.f})
        .Padding(10.f)
        .Spacing({10.f, 5.f})
        .Child(kxui::image(texture, {50.f, 20.f}).Bind(cells[0]))
        .Child(kxui::image(texture, {10.f, 40.f}).Bind(cells[1]))
        .Child(kxui::image(texture, {10.f, 10.f}).Bind(cells[2]))
        .Child(kxui::image(texture, {90.f, 20.f}).Bind(cells[3]))
        .Build());
    mContext->Update();

    // 400 minus padding, two gaps and the first column leaves 270, split one to three.
    EXPECT_EQ(cells[0]->GetBounds(), (kxui::Rect{10.f, 20.f, 90.f, 20.f}));
    EXPECT_EQ(cells[1]->GetBounds(), (kxui::Rect{110.f, 10.f, 67.5f, 40.f}));
    EXPECT_EQ(cells[2]->GetBounds(), (kxui::Rect{187.5f, 25.f, 202.5f, 10.f}));
    EXPECT_EQ(cells[3]->GetBounds(), (kxui::Rect{10.f, 55.f, 90.f, 20.f}));

    cells[1]->SetVisible(false);
    mContext->Update();
    EXPECT_FLOAT_EQ(cells[3]->GetBounds().x, 10.f + 50.f + 10.f + 310.f / 4.f + 10.f);
}

TEST_F(WidgetsTest, TileGridsUseAsManyColumnsAsFit)
{
    constexpr kxui::TextureId texture{7};
    std::vector<kxui::Image*> tiles(5);
    auto                      grid{kxui::tile_grid(100.f).Spacing(20.f)};
    for (auto& tile : tiles)
        grid.Child(kxui::image(texture, {10.f, 30.f}).Bind(tile));
    mContext->SetRoot(kxui::scroll_view(std::move(grid)).Build());

    mContext->SetDisplay({400.f + 12.f, 300.f}, 1.f);
    mContext->Update();
    EXPECT_FLOAT_EQ(tiles[2]->GetBounds().y, 0.f);
    EXPECT_FLOAT_EQ(tiles[3]->GetBounds().y, 50.f);
    EXPECT_FLOAT_EQ(tiles[3]->GetBounds().x, 0.f);

    mContext->SetDisplay({240.f, 300.f}, 1.f);
    mContext->Update();
    EXPECT_FLOAT_EQ(tiles[1]->GetBounds().y, 0.f);
    EXPECT_FLOAT_EQ(tiles[2]->GetBounds().y, 50.f);
    EXPECT_FLOAT_EQ(tiles[4]->GetBounds().y, 100.f);

    mContext->SetDisplay({50.f, 300.f}, 1.f);
    mContext->Update();
    EXPECT_FLOAT_EQ(tiles[4]->GetBounds().y, 200.f);
}

TEST_F(WidgetsTest, TileGridsStayInOneRowWhenTheWidthIsUnlimited)
{
    kxui::ScrollView* view{};
    auto              grid{kxui::tile_grid(100.f).Padding(5.f)};
    for (int i{}; i < 8; ++i)
        grid.Child(kxui::image(kxui::TextureId{7}, {10.f, 30.f}));
    Show(kxui::scroll_view(std::move(grid)).Bind(view).Horizontal().Build());
    EXPECT_FLOAT_EQ(view->GetMaxHorizontalScroll(), 810.f - view->GetBounds().width);
}

TEST_F(DragDropTest, OrderedTreesAcceptDropsBetweenNodes)
{
    using kxui::NodeDrop;
    using kxui::NodePlacement;
    NodeDrop        dropped;
    kxui::TreeView* tree{};
    mContext->SetRoot(kxui::tree_view({
            {.id = 1, .text = "Folder", .children = {{.id = 2, .text = "Child"}}, .expanded = true},
            {.id = 3, .text = "Leaf"}
        })
        .Bind(tree)
        .DraggableNodes([](uint64_t id) { return kxui::DragPayload{"node", id, "Node"}; })
        .OnNodeDrop({
            .type = "node",
            .onDrop = [&](const NodeDrop& drop, const kxui::DragPayload&) { dropped = drop; },
            .accepts = [](const NodeDrop& drop, const kxui::DragPayload&)
            {
                return drop.id != 3 || drop.placement != NodePlacement::Inside;
            },
            .ordered = true
        })
        .Build());
    mContext->Update();
    const float row{tree->GetDesiredSize().y / 3.f};
    const auto  dropAt{[&](float rows)
    {
        dropped = {};
        Drag({50.f, row * 1.5f}, {70.f, row * rows});
        return dropped;
    }};
    EXPECT_EQ(dropAt(0.1f), (NodeDrop{1, NodePlacement::Before}));
    EXPECT_EQ(dropAt(0.5f), (NodeDrop{1, NodePlacement::Inside}));
    // Right below an expanded folder is its first child.
    EXPECT_EQ(dropAt(0.9f), (NodeDrop{2, NodePlacement::Before}));
    EXPECT_EQ(dropAt(1.9f), (NodeDrop{2, NodePlacement::After}));
    // The leaf takes nothing inside, so its middle belongs to the closest edge.
    EXPECT_EQ(dropAt(2.4f), (NodeDrop{3, NodePlacement::Before}));
    EXPECT_EQ(dropAt(2.6f), (NodeDrop{3, NodePlacement::After}));
    EXPECT_EQ(dropAt(4.f), NodeDrop{});
}

TEST_F(DragDropTest, DraggingAtTheEdgeScrolls)
{
    kxui::ScrollView* view{};
    auto              items{kxui::column()};
    for (int i{}; i < 40; ++i)
        items.Child(kxui::label("Item").Draggable([] { return kxui::DragPayload{"number", 1, "One"}; }));
    Show(kxui::scroll_view(std::move(items)).Bind(view).Height(200.f).Build());

    const auto wait{[this](float seconds)
    {
        mContext->AdvanceTime(seconds);
        mContext->Update();
    }};
    mContext->PushEvent(kxui::MouseMoved{{10.f, 100.f}});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseMoved{{10.f, 195.f}});
    mContext->Update();
    // The pointer rests, and the view still moves.
    wait(0.1f);
    const float first{view->GetScroll()};
    EXPECT_GT(first, 0.f);
    wait(0.1f);
    EXPECT_GT(view->GetScroll(), first);
    for (int i{}; i < 40; ++i)
        wait(0.1f);
    EXPECT_FLOAT_EQ(view->GetScroll(), view->GetMaxScroll());
    EXPECT_FALSE(mContext->IsAnimating());

    mContext->PushEvent(kxui::MouseMoved{{10.f, 5.f}});
    mContext->Update();
    wait(0.1f);
    const float back{view->GetScroll()};
    EXPECT_LT(back, view->GetMaxScroll());
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    wait(0.1f);
    const float stopped{view->GetScroll()};
    wait(0.1f);
    EXPECT_FLOAT_EQ(view->GetScroll(), stopped);
    EXPECT_FALSE(mContext->IsAnimating());
}

TEST_F(WidgetsTest, ThemesCarryStylesOfOtherLibraries)
{
    struct FirstStyle
    {
        float size{1.f};
    };
    struct SecondStyle
    {
        float size{2.f};
    };

    kxui::Label* inside{};
    kxui::Label* outside{};
    Show(kxui::column()
        .Child(kxui::label("Inside").Bind(inside).Style([](kxui::Theme& theme) { theme.modules.Get<FirstStyle>().size *= 3.f; }))
        .Child(kxui::label("Outside").Bind(outside))
        .Build());
    const auto getSize{[]<typename T>(const kxui::Widget* widget, T)
    {
        const auto theme{widget->GetTheme()};
        return theme.modules.Get<T>().size;
    }};
    EXPECT_FLOAT_EQ(getSize(inside, FirstStyle{}), 3.f);
    EXPECT_FLOAT_EQ(getSize(outside, FirstStyle{}), 1.f);

    auto  theme{mContext->GetTheme()};
    auto& first{theme.modules.Get<FirstStyle>()};
    theme.modules.Get<SecondStyle>().size = 20.f;
    first.size = 10.f;
    mContext->SetTheme(theme);
    // A copy, so later changes do not reach the context.
    first.size = 100.f;
    EXPECT_FLOAT_EQ(getSize(inside, FirstStyle{}), 30.f);
    EXPECT_FLOAT_EQ(getSize(outside, FirstStyle{}), 10.f);
    EXPECT_FLOAT_EQ(getSize(inside, SecondStyle{}), 20.f);
}
