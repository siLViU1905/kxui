#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <kxui/kxui.h>

class TableTest : public testing::Test
{
protected:
    static constexpr float kRowHeight{20.f};

    void SetUp() override
    {
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        mContext->SetDisplay({400.f, 300.f}, 1.f);
    }

    // Two columns of 100 with the values, which are also the texts.
    kxui::TableBuilder MakeTable()
    {
        const auto less{[this](size_t first, size_t second) { return mValues[first] < mValues[second]; }};
        auto       builder{
            kxui::table({{.title = "Value", .width = 100.f, .less = less}, {.title = "Index", .width = 100.f}}, mValues.size(),
                        [this](size_t row, size_t column)
                        {
                            ++mBuilt;
                            return std::to_string(column == 0 ? mValues[row] : static_cast<int>(row));
                        })
        };
        builder.Bind(mTable).RowHeight(kRowHeight).OnSelect([this](const std::vector<size_t>& rows)
        {
            mSelected = rows;
            ++mReports;
        });
        return builder;
    }

    void Show(std::unique_ptr<kxui::Widget> widget)
    {
        mContext->SetRoot(std::move(widget));
        mContext->Update();
    }

    float GetTitleHeight() const
    {
        return mTable->GetChildren()[0]->GetBounds().height;
    }

    // The middle of a visible row, counted from the top of the view.
    kxui::Vec2 RowAt(size_t index) const
    {
        return {50.f, GetTitleHeight() + (static_cast<float>(index) + 0.5f) * kRowHeight};
    }

    void Click(kxui::Vec2 position, const kxui::Modifiers& modifiers = {}, kxui::MouseButton button = kxui::MouseButton::Left)
    {
        mContext->PushEvent(kxui::MouseMoved{position});
        mContext->PushEvent(kxui::MousePressed{button, modifiers});
        mContext->PushEvent(kxui::MouseReleased{button});
        mContext->Update();
        // Keeps the next click from counting as a double click.
        mContext->PushEvent(kxui::MouseMoved{{399.f, 299.f}});
        mContext->PushEvent(kxui::MousePressed{kxui::MouseButton::Middle});
        mContext->PushEvent(kxui::MouseReleased{kxui::MouseButton::Middle});
    }

    void Drag(kxui::Vec2 from, std::vector<kxui::Vec2> path)
    {
        mContext->PushEvent(kxui::MouseMoved{from});
        mContext->PushEvent(kxui::MousePressed{});
        for (const auto& position : path)
        {
            mContext->PushEvent(kxui::MouseMoved{position});
            mContext->Update();
        }
        mContext->PushEvent(kxui::MouseReleased{});
        mContext->Update();
    }

    void Press(kxui::Key key, bool shift = false, bool shortcut = false)
    {
        mContext->PushEvent(kxui::KeyPressed{key, shift, shortcut});
        mContext->Update();
    }

    using Rows = std::vector<size_t>;

    std::vector<int>               mValues{30, 10, 20, 10, 40};
    std::vector<size_t>            mSelected;
    int                            mReports{};
    int                            mBuilt{};
    kxui::Table*                   mTable{};
    std::unique_ptr<kxui::Context> mContext;
};

TEST_F(TableTest, OnlyBuildsVisibleRowsBelowFixedTitles)
{
    mValues.assign(100'000, 1);
    Show(MakeTable().Build());
    EXPECT_LE(mBuilt, 2 * 16);
    const auto titles{mTable->GetChildren()[0]->GetBounds()};
    EXPECT_FLOAT_EQ(titles.y, 0.f);

    mTable->ScrollToRow(50'000);
    mContext->Update();
    EXPECT_LE(mBuilt, 4 * 16);
    EXPECT_EQ(mTable->GetChildren()[0]->GetBounds(), titles);
    // Scrolls as little as possible, so the row is the last one.
    Click({50.f, 300.f - kRowHeight / 2.f});
    EXPECT_EQ(mSelected, Rows{50'000});
}

TEST_F(TableTest, SortsWithoutChangingTheIndices)
{
    std::vector<std::optional<kxui::TableSort>> sorts;
    Show(MakeTable().OnSort([&](const std::optional<kxui::TableSort>& sort) { sorts.push_back(sort); }).Build());
    Click(RowAt(2));
    EXPECT_EQ(mSelected, Rows{2});

    // Equal rows keep their order in both directions.
    const auto order{[this]
    {
        Rows rows;
        for (size_t i{}; i < mValues.size(); ++i)
        {
            Click(RowAt(i));
            rows.push_back(mTable->GetSelectedRows().at(0));
        }
        return rows;
    }};
    const kxui::Vec2 title{30.f, GetTitleHeight() / 2.f};
    Click(title);
    EXPECT_EQ(mTable->GetSelectedRows(), Rows{2});
    EXPECT_EQ(order(), (Rows{1, 3, 2, 0, 4}));
    Click(title);
    EXPECT_EQ(order(), (Rows{4, 0, 2, 1, 3}));
    Click(title);
    EXPECT_EQ(order(), (Rows{0, 1, 2, 3, 4}));
    ASSERT_EQ(sorts.size(), 3);
    EXPECT_EQ(sorts[0], (kxui::TableSort{0, false}));
    EXPECT_EQ(sorts[1], (kxui::TableSort{0, true}));
    EXPECT_FALSE(sorts[2]);

    // The second column has no order.
    Click({150.f, title.y});
    EXPECT_EQ(sorts.size(), 3);
    mTable->SetSort(kxui::TableSort{1});
    EXPECT_FALSE(mTable->GetSort());

    mTable->SetSort(kxui::TableSort{0});
    mValues[4] = 0;
    mTable->Refresh();
    mContext->Update();
    EXPECT_EQ(order(), (Rows{4, 1, 3, 2, 0}));
}

TEST_F(TableTest, SelectsSeveralRows)
{
    Show(MakeTable().Sort({0}).Build());
    Click(RowAt(1));
    EXPECT_EQ(mSelected, Rows{3});
    Click(RowAt(3), {.shift = true});
    EXPECT_EQ(mSelected, (Rows{3, 2, 0}));
    // The range starts again from the first click.
    Click(RowAt(0), {.shift = true});
    EXPECT_EQ(mSelected, (Rows{1, 3}));
    Click(RowAt(4), {.shortcut = true});
    EXPECT_EQ(mSelected, (Rows{1, 3, 4}));
    Click(RowAt(0), {.shortcut = true});
    EXPECT_EQ(mSelected, (Rows{3, 4}));

    // A plain click on a selected row leaves only that one.
    Click(RowAt(1));
    EXPECT_EQ(mSelected, Rows{3});
    const int reports{mReports};
    Click(RowAt(1));
    EXPECT_EQ(mReports, reports);
    // Below the rows.
    Click(RowAt(6));
    EXPECT_TRUE(mSelected.empty());
}

TEST_F(TableTest, LimitsTheSelection)
{
    Show(MakeTable().Selection(kxui::RowSelection::Single).Build());
    Click(RowAt(1));
    Click(RowAt(3), {.shift = true});
    EXPECT_EQ(mSelected, Rows{3});
    Click(RowAt(4), {.shortcut = true});
    EXPECT_EQ(mSelected, Rows{4});
    mTable->SetSelectedRows({1, 2, 9});
    EXPECT_EQ(mTable->GetSelectedRows(), Rows{2});

    mTable->SetSelectionMode(kxui::RowSelection::None);
    const int reports{mReports};
    Click(RowAt(1));
    EXPECT_TRUE(mTable->GetSelectedRows().empty());
    EXPECT_EQ(mReports, reports);
}

TEST_F(TableTest, FollowsTheKeys)
{
    mValues.assign(100, 1);
    std::vector<size_t> opened;
    Show(MakeTable().Height(200.f).OnOpen([&](size_t row) { opened.push_back(row); }).Build());
    Click(RowAt(1));
    Press(kxui::Key::Down);
    EXPECT_EQ(mSelected, Rows{2});
    Press(kxui::Key::Down, true);
    Press(kxui::Key::Down, true);
    EXPECT_EQ(mSelected, (Rows{2, 3, 4}));
    Press(kxui::Key::Up, true);
    EXPECT_EQ(mSelected, (Rows{2, 3}));
    Press(kxui::Key::Enter);
    EXPECT_EQ(opened, Rows{3});

    Press(kxui::Key::End);
    EXPECT_EQ(mSelected, Rows{99});
    // The last row is visible now.
    Click({50.f, mTable->GetBounds().height - kRowHeight / 2.f});
    EXPECT_EQ(mTable->GetSelectedRows(), Rows{99});
    Press(kxui::Key::Home);
    Press(kxui::Key::Up);
    EXPECT_EQ(mSelected, Rows{0});
    Press(kxui::Key::A, false, true);
    EXPECT_EQ(mSelected.size(), 100);
}

TEST_F(TableTest, ResizesColumns)
{
    Show(MakeTable().Build());
    const float y{GetTitleHeight() / 2.f};
    Drag({100.f, y}, {{120.f, y}, {150.f, y}});
    EXPECT_FLOAT_EQ(mTable->GetColumnWidth(0), 150.f);
    EXPECT_FLOAT_EQ(mTable->GetColumnWidth(1), 100.f);
    EXPECT_FALSE(mTable->GetSort());

    Drag({150.f, y}, {{0.f, y}});
    EXPECT_FLOAT_EQ(mTable->GetColumnWidth(0), 40.f);
}

TEST_F(TableTest, ShrinkingWhileScrolledDoesNotRunAway)
{
    Show(MakeTable().Build());
    mTable->SetColumnWidth(1, 500.f);
    mContext->Update();
    // Scrolls to the right end.
    mContext->PushEvent(kxui::MouseMoved{RowAt(0)});
    mContext->PushEvent(kxui::MouseScrolled{{-20.f, 0.f}});
    for (int i{}; i < 30; ++i)
    {
        mContext->AdvanceTime(0.05f);
        mContext->Update();
    }
    const auto& title{mTable->GetChildren()[0]->GetChildren()[1]->GetBounds()};
    const float end{title.x + title.width};
    EXPECT_NEAR(end, 400.f, 0.5f);

    const float y{GetTitleHeight() / 2.f};
    Drag({end - 1.f, y}, {{end - 11.f, y}, {end - 21.f, y}, {end - 31.f, y}, {end - 41.f, y}});
    EXPECT_NEAR(mTable->GetColumnWidth(1), 460.f, 0.5f);
}

TEST_F(TableTest, GrowingColumnsShareTheRest)
{
    Show(kxui::table({
            {.title = "A", .width = 50.f, .grow = 1.f}, {.title = "B", .width = 50.f}, {.title = "C", .width = 50.f, .grow = 3.f}
        }, 1, [](size_t, size_t) { return "x"; })
        .Bind(mTable)
        .Build());
    EXPECT_FLOAT_EQ(mTable->GetColumnWidth(0), 112.5f);
    EXPECT_FLOAT_EQ(mTable->GetColumnWidth(2), 237.5f);

    // The edge follows the pointer and only the columns after it make room.
    const float y{GetTitleHeight() / 2.f};
    Drag({162.5f, y}, {{182.5f, y}});
    EXPECT_FLOAT_EQ(mTable->GetColumnWidth(0), 112.5f);
    EXPECT_FLOAT_EQ(mTable->GetColumnWidth(1), 70.f);
    EXPECT_FLOAT_EQ(mTable->GetColumnWidth(2), 217.5f);
}

TEST_F(TableTest, ShowsWidgetsAndMenus)
{
    int                   clicks{};
    std::optional<size_t> menuRow;
    Show(kxui::table({{.title = "A", .width = 200.f, .align = kxui::Align::Stretch}}, 3,
                     [&](size_t, size_t) { return kxui::button("Go").OnClick([&] { ++clicks; }); })
        .Bind(mTable)
        .RowHeight(kRowHeight)
        .OnRowMenu([&](size_t row, kxui::Vec2) { menuRow = row; })
        .Build());
    Click(RowAt(1));
    EXPECT_EQ(clicks, 1);
    EXPECT_TRUE(mTable->GetSelectedRows().empty());

    Click(RowAt(2), {}, kxui::MouseButton::Right);
    EXPECT_EQ(menuRow, 2);
    EXPECT_EQ(mTable->GetSelectedRows(), Rows{2});
    mTable->SetSelectedRows({1, 2});
    Click(RowAt(1), {}, kxui::MouseButton::Right);
    EXPECT_EQ(mTable->GetSelectedRows(), (Rows{1, 2}));
}

TEST_F(TableTest, DragsAllSelectedRows)
{
    Rows dragged;
    Show(kxui::column()
        .Child(MakeTable()
            .Height(200.f)
            .Draggable([this] { return kxui::DragPayload{"rows", mTable->GetSelectedRows(), "Rows"}; }))
        .Child(kxui::column()
            .Padding(20.f)
            .OnDrop("rows", [&](const kxui::DragPayload& payload) { dragged = *payload.Get<Rows>(); }))
        .Build());
    Click(RowAt(0));
    Click(RowAt(2), {.shift = true});
    Drag(RowAt(1), {{20.f, 220.f}});
    EXPECT_EQ(dragged, (Rows{0, 1, 2}));
    EXPECT_EQ(mTable->GetSelectedRows(), (Rows{0, 1, 2}));

    // Titles do not start a drag.
    dragged.clear();
    Drag({150.f, GetTitleHeight() / 2.f}, {{20.f, 220.f}});
    EXPECT_TRUE(dragged.empty());
}

TEST_F(TableTest, FollowsTheNumberOfRows)
{
    Show(MakeTable().SelectedRows({1, 4}).Sort({0}).Build());
    mValues.resize(3);
    mTable->SetRowCount(3);
    mContext->Update();
    EXPECT_EQ(mTable->GetSelectedRows(), Rows{1});

    // Works together with a scroll in the same frame.
    mTable->SetSort({});
    mValues.resize(50);
    mTable->SetRowCount(50);
    mTable->ScrollToRow(49);
    mContext->Update();
    Click({50.f, 300.f - kRowHeight / 2.f});
    EXPECT_EQ(mSelected, Rows{49});

    mTable->SetRowCount(0);
    mTable->ScrollToRow(0);
    mContext->Update();
    Press(kxui::Key::Down);
    EXPECT_TRUE(mTable->GetSelectedRows().empty());
}

TEST_F(TableTest, FocusFromCodeGoesToTheRows)
{
    Show(MakeTable().Build());
    ASSERT_TRUE(mContext->Focus(*mTable));
    Press(kxui::Key::Down);
    EXPECT_EQ(mReports, 1);
    EXPECT_EQ(mSelected.size(), 1u);
}

TEST_F(TableTest, PaintFunctionsReplaceRowsAndTitles)
{
    std::vector<kxui::TableRowState>   rows;
    std::vector<kxui::TableTitleState> titles(2);
    Show(MakeTable().Sort({.column = 0, .descending = true}).SelectedRows({1})
        .PaintRow([&](kxui::Painter&, const kxui::TableRowState& state) { rows.push_back(state); })
        .PaintTitle([&](kxui::Painter&, const kxui::TableTitleState& state) { titles[state.column] = state; })
        .Build());
    ASSERT_GE(rows.size(), 2);
    for (size_t i{}; i < rows.size(); ++i)
    {
        EXPECT_EQ(rows[i].position, i);
        EXPECT_EQ(rows[i].selected, rows[i].row == 1);
        EXPECT_FALSE(rows[i].focused);
        if (i > 0)
        {
            EXPECT_GE(mValues[rows[i - 1].row], mValues[rows[i].row]);
        }
    }
    EXPECT_TRUE(titles[0].sorted);
    EXPECT_TRUE(titles[0].descending);
    EXPECT_GT(titles[0].sortIcon.width, 0.f);
    EXPECT_FALSE(titles[1].sorted);

    // The cells only appear when the function asks for them.
    const auto text{[this] { return std::ranges::count(mContext->GetDrawData().vertices, mContext->GetTheme().text, &kxui::DrawVertex::color); }};
    EXPECT_EQ(text(), 0);
    mTable->SetRowPaintFunction([](kxui::Painter&, const kxui::TableRowState& state) { state.paintCells(); });
    mContext->Update();
    EXPECT_GT(text(), 0);

    // Clicks and keys work as before.
    mTable->SetRowPaintFunction([&](kxui::Painter&, const kxui::TableRowState& state) { rows.push_back(state); });
    Click(RowAt(2));
    EXPECT_EQ(mSelected, Rows{2});
    // To the title that sorts and back, because only the keyboard makes the focus visible.
    Press(kxui::Key::Tab, true);
    Press(kxui::Key::Tab);
    rows.clear();
    Press(kxui::Key::Home);
    ASSERT_GE(rows.size(), 2);
    EXPECT_TRUE(rows[0].focused);
    EXPECT_TRUE(rows[0].selected);
    EXPECT_FALSE(rows[1].focused);
}
