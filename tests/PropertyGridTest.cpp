#include <array>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <kxui/kxui.h>

class PropertyGridTest : public testing::Test
{
protected:
    void SetUp() override
    {
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        mContext->SetDisplay({400.f, 600.f}, 1.f);
        mContext->SetRoot(kxui::column().AlignItems(kxui::Align::Stretch).Child(kxui::property_grid().Bind(mGrid)).Build());
        AddAll();
        mContext->Update();
    }

    void AddAll()
    {
        mGrid->AddText("Name", MakeValue(mName));
        mGrid->AddCategory("Light");
        mGrid->AddNumber("Intensity", MakeValue(mIntensity, 1.f), {.min = 0.f, .max = 10.f, .step = 1.f});
        mGrid->AddSwitch("Shadows", MakeValue(mShadows, true));
        mGrid->AddCategory("Transform", false);
        mGrid->AddVector("Position", MakeValue(mPosition, std::array{0.f, 0.f, 0.f}), {.step = 1.f});
    }

    // Counts how often the grid reports a change.
    template<typename T>
    kxui::PropertyValue<T> MakeValue(T& variable, std::type_identity_t<std::optional<T>> initial = {})
    {
        return {
            .get = [&variable] { return variable; },
            .set = [this, &variable](const T& value)
            {
                variable = value;
                ++mReports;
            },
            .initial = std::move(initial)
        };
    }

    // The children are the rows and the titles of the categories, in the order in which they were added.
    const kxui::Widget& GetChild(size_t index) const
    {
        return *mGrid->GetChildren()[index];
    }

    // The editor, the button that resets the value and the handle.
    const kxui::Widget& GetPart(size_t row, size_t part) const
    {
        return *GetChild(row).GetChildren()[part];
    }

    static kxui::Vec2 GetCenter(const kxui::Widget& widget)
    {
        return widget.GetBounds().Position() + widget.GetBounds().Size() * 0.5f;
    }

    void Drag(kxui::Vec2 from, kxui::Vec2 to)
    {
        mContext->PushEvent(kxui::MouseMoved{from});
        mContext->PushEvent(kxui::MousePressed{});
        mContext->PushEvent(kxui::MouseMoved{to});
        mContext->PushEvent(kxui::MouseReleased{});
        mContext->Update();
    }

    void Click(const kxui::Widget& widget)
    {
        Drag(GetCenter(widget), GetCenter(widget));
    }

    void Advance(float seconds)
    {
        mContext->AdvanceTime(seconds);
        mContext->Update();
    }

    std::vector<bool> GetVisible() const
    {
        std::vector<bool> visible;
        for (const auto& child : mGrid->GetChildren())
            visible.push_back(child->IsVisible());
        return visible;
    }

    static constexpr size_t kIntensity{2};
    static constexpr size_t kShadows{3};
    static constexpr size_t kTransform{4};
    static constexpr size_t kPosition{5};

    std::string                    mName{"Lamp"};
    float                          mIntensity{1.f};
    bool                           mShadows{true};
    std::array<float, 3>           mPosition{};
    int                            mReports{};
    std::unique_ptr<kxui::Context> mContext;
    kxui::PropertyGrid*            mGrid{};
};

TEST_F(PropertyGridTest, EditingReachesTheApplication)
{
    EXPECT_EQ(mReports, 0);
    const auto number{GetCenter(GetPart(kIntensity, 0))};
    Drag(number, number + kxui::Vec2{5.f, 0.f});
    EXPECT_FLOAT_EQ(mIntensity, 6.f);
    Click(GetPart(kShadows, 0));
    EXPECT_FALSE(mShadows);

    mGrid->SetExpanded("Transform", true);
    Advance(1.f);
    const auto second{GetCenter(*GetPart(kPosition, 0).GetChildren()[1])};
    Drag(second, second + kxui::Vec2{4.f, 0.f});
    EXPECT_EQ(mPosition, (std::array{0.f, 4.f, 0.f}));
}

TEST_F(PropertyGridTest, ResettingGoesBackToTheDefault)
{
    const auto& reset{GetPart(kIntensity, 1)};
    EXPECT_FALSE(reset.IsInteractive());
    const auto number{GetCenter(GetPart(kIntensity, 0))};
    Drag(number, number + kxui::Vec2{5.f, 0.f});
    ASSERT_TRUE(reset.IsInteractive());

    Click(reset);
    EXPECT_FLOAT_EQ(mIntensity, 1.f);
    EXPECT_FLOAT_EQ(static_cast<const kxui::NumberInput&>(GetPart(kIntensity, 0)).GetValue(), 1.f);
    EXPECT_FALSE(reset.IsInteractive());

    // There is nothing to go back to without a default.
    mName = "Other";
    mGrid->Refresh();
    EXPECT_FALSE(GetPart(0, 1).IsInteractive());
}

TEST_F(PropertyGridTest, RefreshShowsTheValuesOfTheApplication)
{
    mContext->Update();
    mGrid->Refresh();
    EXPECT_FALSE(mContext->Update());

    mIntensity = 4.f;
    mName = "Sun";
    mGrid->Refresh();
    EXPECT_TRUE(mContext->Update());
    EXPECT_FLOAT_EQ(static_cast<const kxui::NumberInput&>(GetPart(kIntensity, 0)).GetValue(), 4.f);
    EXPECT_EQ(static_cast<const kxui::TextInput&>(GetPart(0, 0)).GetText(), "Sun");
    EXPECT_TRUE(GetPart(kIntensity, 1).IsInteractive());
    EXPECT_EQ(mReports, 0);
}

TEST_F(PropertyGridTest, RefusedChangesAreTakenBack)
{
    float value{2.f};
    mGrid->Clear();
    mGrid->AddNumber("Fixed", {.get = [&value] { return value; }, .set = [](float) {}}, {.step = 1.f});
    mContext->Update();
    const auto number{GetCenter(GetPart(0, 0))};
    Drag(number, number + kxui::Vec2{5.f, 0.f});
    const auto& input{static_cast<const kxui::NumberInput&>(GetPart(0, 0))};
    EXPECT_FLOAT_EQ(input.GetValue(), 7.f);
    mGrid->Refresh();
    EXPECT_FLOAT_EQ(input.GetValue(), 2.f);
}

TEST_F(PropertyGridTest, CategoriesStayAsTheUserLeftThem)
{
    EXPECT_EQ(GetVisible(), (std::vector{true, true, true, true, true, false}));
    Click(GetChild(kTransform));
    Click(GetChild(1));
    Advance(1.f);
    const std::vector expected{true, true, false, false, true, true};
    EXPECT_EQ(GetVisible(), expected);

    mGrid->Clear();
    EXPECT_TRUE(mGrid->GetChildren().empty());
    AddAll();
    mContext->Update();
    EXPECT_EQ(GetVisible(), expected);
    EXPECT_FALSE(mGrid->IsExpanded("Light"));
    EXPECT_FALSE(mGrid->IsExpanded("Unknown"));
}

TEST_F(PropertyGridTest, CategoriesOpenAndCloseSmoothly)
{
    const auto getTop{[this] { return GetChild(kTransform).GetBounds().y; }};
    const float open{getTop()};

    // Starts where it was, and the last property disappears first.
    Click(GetChild(1));
    EXPECT_FLOAT_EQ(getTop(), open);
    float previous{open};
    while (mContext->IsAnimating())
    {
        Advance(0.01f);
        EXPECT_LE(getTop(), previous);
        EXPECT_LT(previous - getTop(), 12.f);
        EXPECT_GE(GetChild(kIntensity).GetBounds().height, GetChild(kShadows).GetBounds().height);
        previous = getTop();
    }
    EXPECT_FALSE(GetChild(kIntensity).IsVisible());
    EXPECT_FLOAT_EQ(getTop(), previous);
    const float closed{previous};

    // Turns around in the middle.
    Click(GetChild(1));
    EXPECT_FLOAT_EQ(getTop(), closed);
    Advance(0.05f);
    const float middle{getTop()};
    EXPECT_GT(middle, closed);
    EXPECT_LT(middle, open);
    Click(GetChild(1));
    EXPECT_FLOAT_EQ(getTop(), middle);
    Click(GetChild(1));
    Advance(1.f);
    EXPECT_FLOAT_EQ(getTop(), open);
    EXPECT_TRUE(GetChild(kShadows).IsVisible());
}

TEST_F(PropertyGridTest, CategoriesCanSwitchAtOnce)
{
    auto theme{mContext->GetTheme()};
    theme.collapsible.duration = 0.f;
    mContext->SetTheme(theme);
    mGrid->SetExpanded("Light", false);
    EXPECT_FALSE(GetChild(kIntensity).IsVisible());

    // A search does not wait either.
    theme.collapsible.duration = 10.f;
    mContext->SetTheme(theme);
    mGrid->SetExpanded("Transform", true);
    mGrid->SetFilter("intensity");
    mContext->Update();
    EXPECT_GT(GetChild(kIntensity).GetBounds().height, 10.f);
}

TEST_F(PropertyGridTest, FilterSearchesNamesAndCategories)
{
    // Opens the closed category.
    mGrid->SetFilter("POSI");
    EXPECT_EQ(GetVisible(), (std::vector{false, false, false, false, true, true}));
    mGrid->SetFilter("light");
    EXPECT_EQ(GetVisible(), (std::vector{false, true, true, true, false, false}));
    mGrid->SetFilter("nothing");
    EXPECT_EQ(GetVisible(), (std::vector{false, false, false, false, false, false}));
    mGrid->SetFilter(" ");
    EXPECT_EQ(GetVisible(), (std::vector{true, true, true, true, true, false}));
}

TEST_F(PropertyGridTest, DraggingTheEdgeResizesAllNames)
{
    EXPECT_TRUE(GetChild(kIntensity).GetTooltip().empty());
    const auto handle{GetCenter(GetPart(kIntensity, 2))};
    Drag(handle, {64.f, handle.y});
    EXPECT_NEAR(mGrid->GetNameShare(), 0.16f, 0.01f);
    EXPECT_FLOAT_EQ(GetPart(kIntensity, 0).GetBounds().x, GetPart(0, 0).GetBounds().x);
    // The name does not fit any more.
    EXPECT_EQ(GetChild(kIntensity).GetTooltip(), "Intensity");
}

TEST_F(PropertyGridTest, NamesCanBeOnTheRight)
{
    auto theme{mContext->GetTheme()};
    theme.propertyGrid.namesOnRight = true;
    mContext->SetTheme(theme);
    mContext->Update();

    const auto& row{GetChild(kIntensity).GetBounds()};
    const auto  getEditor{[this] { return GetPart(kIntensity, 0).GetBounds(); }};
    EXPECT_FLOAT_EQ(getEditor().x, row.x);
    EXPECT_NEAR(getEditor().width, row.width * (1.f - mGrid->GetNameShare()), 1.f);
    // The button that resets the value stays behind the name.
    const auto& reset{GetPart(kIntensity, 1).GetBounds()};
    EXPECT_FLOAT_EQ(reset.x + reset.width, row.x + row.width);
    EXPECT_TRUE(GetChild(kIntensity).GetTooltip().empty());

    const auto handle{GetCenter(GetPart(kIntensity, 2))};
    Drag(handle, {320.f, handle.y});
    EXPECT_NEAR(mGrid->GetNameShare(), 0.2f, 0.01f);
    EXPECT_NEAR(getEditor().x + getEditor().width, 320.f, 1.f);
    EXPECT_EQ(GetChild(kIntensity).GetTooltip(), "Intensity");
}

TEST_F(PropertyGridTest, HandlersMayShowAnotherObject)
{
    mGrid->Clear();
    mGrid->AddSwitch("Replace", {.get = [] { return false; }, .set = [this](bool) { mGrid->Clear(); }, .initial = false});
    mContext->Update();
    Click(GetPart(0, 0));
    EXPECT_TRUE(mGrid->GetChildren().empty());
    mGrid->Refresh();
    mContext->Update();
}

TEST_F(PropertyGridTest, AcceptsOtherEditors)
{
    float         value{0.5f};
    kxui::Slider* slider{};
    mGrid->Clear();
    mGrid->AddProperty({
        .name = "Share",
        .editor = kxui::slider(0.f, 1.f).Bind(slider).OnChange([&](float changed)
        {
            value = changed;
            mGrid->Refresh();
        }).Build(),
        .refresh = [&] { slider->SetValue(value); }, .isChanged = [&] { return value != 0.5f; },
        .reset = [&]
        {
            value = 0.5f;
            slider->SetValue(value);
        }
    });
    mContext->Update();
    EXPECT_FLOAT_EQ(slider->GetValue(), 0.5f);
    EXPECT_FALSE(GetPart(0, 1).IsInteractive());
    const auto& bounds{slider->GetBounds()};
    Drag(GetCenter(*slider), {bounds.x + bounds.width + 20.f, GetCenter(*slider).y});
    EXPECT_FLOAT_EQ(value, 1.f);
    Click(GetPart(0, 1));
    EXPECT_FLOAT_EQ(slider->GetValue(), 0.5f);
    EXPECT_FALSE(GetPart(0, 1).IsInteractive());
}

TEST_F(PropertyGridTest, ColorsOpenAPicker)
{
    kxui::Color color{10, 20, 30};
    mGrid->Clear();
    mGrid->AddColor("Color", kxui::make_property_value(color, kxui::Color{10, 20, 30}));
    mContext->Update();
    Click(GetPart(0, 0));
    ASSERT_TRUE(mContext->HasPopup());
    const auto& field{GetPart(0, 0).GetBounds()};
    const kxui::Vec2 inside{field.x + 40.f, field.y + field.height + 40.f};
    Drag(inside, inside);
    EXPECT_NE(color, (kxui::Color{10, 20, 30}));
    EXPECT_TRUE(GetPart(0, 1).IsInteractive());
}
