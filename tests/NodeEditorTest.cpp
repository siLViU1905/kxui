#include <algorithm>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <kxui/kxui.h>
#include <kxui/nodes/NodeEditorBuilder.h>

namespace
{
    // The pins of a node are ten times its id, plus one for the input and plus two for the output.
    kxui::GraphNode make_node(uint64_t id, kxui::Vec2 position, std::string type = "float")
    {
        return {
            .id = id, .title = "Node", .position = position, .inputs = {{.id = id * 10 + 1, .text = "In", .type = type}},
            .outputs = {{.id = id * 10 + 2, .text = "Out", .type = type}}
        };
    }
}

class NodeEditorTest : public testing::Test
{
protected:
    void SetUp() override
    {
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        mContext->SetDisplay({800.f, 600.f}, 1.f);

        auto editor{
            kxui::node_editor()
            .Bind(mEditor)
            .Node(make_node(1, {50.f, 50.f}))
            .Node(make_node(2, {300.f, 50.f}), kxui::slider(0.f, 1.f).Width(100.f).Bind(mSlider))
            .Node(make_node(3, {300.f, 300.f}))
            .OnLink([this](const kxui::GraphLink& link) { mLinked.push_back(link); })
            .OnUnlink([this](const kxui::GraphLink& link) { mUnlinked.push_back(link); })
            .OnNodeMoved([this](uint64_t id) { mMoved.push_back(id); })
            .OnNodeRemoved([this](uint64_t id) { mRemoved.push_back(id); })
            .OnSelectionChange([this] { ++mSelectionChanges; })
            .OnLinkDropped([this](uint64_t pin, kxui::Vec2) { mDropped = pin; })
        };
        mContext->SetRoot(std::move(editor).Build());
        mContext->Update();
    }

    // In the window.
    kxui::Vec2 GetPin(uint64_t node, bool output) const
    {
        // Pins are at the edges, in the first row below the title.
        const auto& bounds{mEditor->GetChildren()[GetIndex(node)]->GetBounds()};
        const float line{mContext->GetLayoutContext().MeasureText("", mContext->GetTheme().fontSize).y};
        return mEditor->GetContentTransform().ToOuter(kxui::Vec2{bounds.x + (output ? bounds.width : 0.f), bounds.y + line * 1.5f + 20.f});
    }

    kxui::Vec2 GetTitle(uint64_t node) const
    {
        return mEditor->GetContentTransform().ToOuter(mEditor->FindNode(node)->position + kxui::Vec2{60.f, 10.f});
    }

    size_t GetIndex(uint64_t node) const
    {
        const auto nodes{mEditor->GetNodes()};
        return static_cast<size_t>(std::ranges::find(nodes, node, &kxui::GraphNode::id) - nodes.begin());
    }

    void Drag(kxui::Vec2 from, kxui::Vec2 to, kxui::Modifiers modifiers = {})
    {
        mContext->PushEvent(kxui::MouseMoved{from});
        mContext->PushEvent(kxui::MousePressed{kxui::MouseButton::Left, modifiers});
        mContext->PushEvent(kxui::MouseMoved{to});
        mContext->PushEvent(kxui::MouseReleased{});
        mContext->Update();
    }

    void Press(kxui::Key key, bool shortcut = false)
    {
        mContext->PushEvent(kxui::KeyPressed{.key = key, .shortcut = shortcut});
        mContext->Update();
    }

    std::unique_ptr<kxui::Context> mContext;
    kxui::NodeEditor*              mEditor{};
    kxui::Slider*                  mSlider{};
    std::vector<kxui::GraphLink>   mLinked;
    std::vector<kxui::GraphLink>   mUnlinked;
    std::vector<uint64_t>          mMoved;
    std::vector<uint64_t>          mRemoved;
    std::optional<uint64_t>        mDropped;
    int                            mSelectionChanges{};
};

TEST_F(NodeEditorTest, RefusesInvalidNodesAndLinks)
{
    EXPECT_FALSE(mEditor->AddNode(make_node(1, {})));
    EXPECT_FALSE(mEditor->AddNode({.id = 9, .inputs = {{.id = 11}}}));
    EXPECT_FALSE(mEditor->AddNode({.id = 9, .inputs = {{.id = 90}}, .outputs = {{.id = 90}}}));
    ASSERT_TRUE(mEditor->AddNode(make_node(4, {}, "text")));
    ASSERT_TRUE(mEditor->AddNode(make_node(5, {}, "")));

    EXPECT_FALSE(mEditor->CanLink(12, 22));
    EXPECT_FALSE(mEditor->CanLink(12, 11));
    EXPECT_FALSE(mEditor->CanLink(12, 41));
    EXPECT_FALSE(mEditor->CanLink(12, 1234));
    EXPECT_TRUE(mEditor->CanLink(12, 51));
    EXPECT_TRUE(mEditor->CanLink(21, 12));

    mEditor->SetLinkRule([](const kxui::GraphPin& output, const kxui::GraphPin& input) { return output.id < input.id; });
    EXPECT_FALSE(mEditor->AddLink({.from = 32, .to = 21}));
    EXPECT_TRUE(mEditor->AddLink({.id = 7, .from = 21, .to = 12}));
    ASSERT_EQ(mEditor->GetLinks().size(), 1);
    EXPECT_EQ(mEditor->GetLinks()[0], (kxui::GraphLink{7, 12, 21}));
    EXPECT_FALSE(mEditor->AddLink({.id = 7, .from = 12, .to = 31}));
    EXPECT_EQ(mEditor->AddLink({.from = 12, .to = 31}), 8);
    EXPECT_EQ(mEditor->AddLink({.from = 12, .to = 31}), 8);
    EXPECT_TRUE(mLinked.empty());
}

TEST_F(NodeEditorTest, DraggingMakesReplacesAndRemovesLinks)
{
    Drag(GetPin(1, true), GetPin(2, false));
    ASSERT_EQ(mLinked.size(), 1);
    EXPECT_EQ(mLinked[0].from, 12);
    EXPECT_EQ(mLinked[0].to, 21);

    // From the input to the output, which replaces the first link.
    mEditor->RemoveLink(mLinked[0].id);
    Drag(GetPin(2, false), GetPin(1, true));
    ASSERT_EQ(mLinked.size(), 2);
    Drag(GetPin(3, true), GetPin(2, false));
    ASSERT_EQ(mLinked.size(), 3);
    EXPECT_EQ(mUnlinked, (std::vector{mLinked[1]}));
    EXPECT_NE(mLinked[2].id, mLinked[1].id);
    EXPECT_EQ(mEditor->GetLinks().size(), 1);

    // Dragging a linked input takes the link away. A click, or putting it back, changes nothing.
    Drag(GetPin(2, false), GetPin(2, false));
    mContext->PushEvent(kxui::MouseMoved{GetPin(2, false)});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseMoved{{200.f, 200.f}});
    Drag(GetPin(2, false), GetPin(2, false));
    EXPECT_EQ(mEditor->GetLinks().size(), 1);
    EXPECT_EQ(mUnlinked.size(), 1);
    Drag(GetPin(2, false), {200.f, 250.f});
    EXPECT_EQ(mUnlinked.size(), 2);
    EXPECT_TRUE(mEditor->GetLinks().empty());
    EXPECT_FALSE(mDropped);

    // Only a new link is reported when it ends on the canvas.
    Drag(GetPin(1, true), {200.f, 250.f});
    EXPECT_EQ(mDropped, 12);
}

TEST_F(NodeEditorTest, LimitsLinksOfPins)
{
    ASSERT_TRUE(mEditor->AddNode({
        .id = 4, .inputs = {{.id = 41, .type = "float", .maxLinks = 2}}, .outputs = {{.id = 42, .type = "float", .maxLinks = 1}}
    }));
    for (const uint64_t output : {12, 22, 32})
        EXPECT_TRUE(mEditor->AddLink({.from = output, .to = 41}));
    ASSERT_EQ(mEditor->GetLinks().size(), 2);
    EXPECT_EQ(mEditor->GetLinks()[0].from, 22);

    EXPECT_TRUE(mEditor->AddLink({.from = 42, .to = 11}));
    EXPECT_TRUE(mEditor->AddLink({.from = 42, .to = 31}));
    EXPECT_EQ(mEditor->GetLinks().size(), 3);
}

TEST_F(NodeEditorTest, MovesTheSelectedNodesTogether)
{
    Drag(GetTitle(1), GetTitle(1));
    Drag(GetTitle(2), GetTitle(2), {.shift = true});
    EXPECT_EQ(mEditor->GetSelection().nodes, (std::set<uint64_t>{1, 2}));
    EXPECT_EQ(mSelectionChanges, 2);

    mEditor->SetZoom(0.5f);
    Drag(GetTitle(1), GetTitle(1) + kxui::Vec2{10.f, 20.f});
    EXPECT_EQ(mEditor->FindNode(1)->position, (kxui::Vec2{70.f, 90.f}));
    EXPECT_EQ(mEditor->FindNode(2)->position, (kxui::Vec2{320.f, 90.f}));
    EXPECT_EQ(mMoved, (std::vector<uint64_t>{1, 2}));

    // A click without moving selects one of them, and Escape puts moved nodes back.
    Drag(GetTitle(2), GetTitle(2));
    EXPECT_EQ(mEditor->GetSelection().nodes, (std::set<uint64_t>{2}));
    mContext->PushEvent(kxui::MouseMoved{GetTitle(2)});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseMoved{GetTitle(2) + kxui::Vec2{50.f, 50.f}});
    mContext->Update();
    EXPECT_EQ(mEditor->FindNode(2)->position, (kxui::Vec2{420.f, 190.f}));
    Press(kxui::Key::Escape);
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_EQ(mEditor->FindNode(2)->position, (kxui::Vec2{320.f, 90.f}));
    EXPECT_EQ(mMoved.size(), 2);
}

TEST_F(NodeEditorTest, SelectsAnAreaAndDeletes)
{
    ASSERT_TRUE(mEditor->AddLink({.from = 12, .to = 21}));
    ASSERT_TRUE(mEditor->AddLink({.from = 22, .to = 31}));
    Drag({20.f, 20.f}, {320.f, 120.f});
    EXPECT_EQ(mEditor->GetSelection().nodes, (std::set<uint64_t>{1, 2}));
    EXPECT_EQ(mSelectionChanges, 1);

    mEditor->SetSelection({.nodes = {1}});
    Press(kxui::Key::Delete);
    EXPECT_EQ(mRemoved, (std::vector<uint64_t>{1}));
    EXPECT_EQ(mUnlinked.size(), 1);
    EXPECT_EQ(mEditor->FindNode(1), nullptr);
    ASSERT_EQ(mEditor->GetLinks().size(), 1);

    // The middle of the remaining link.
    const auto middle{(GetPin(2, true) + GetPin(3, false)) * 0.5f};
    Drag(middle, middle);
    EXPECT_EQ(mEditor->GetSelection().links.size(), 1);
    Press(kxui::Key::Backspace);
    EXPECT_TRUE(mEditor->GetLinks().empty());
    EXPECT_EQ(mEditor->GetNodes().size(), 2);

    Press(kxui::Key::A, true);
    EXPECT_EQ(mEditor->GetSelection().nodes.size(), 2);
}

TEST_F(NodeEditorTest, LinksPassThroughPoints)
{
    std::vector<kxui::GraphLink> changed;
    mEditor->SetOnLinkChanged([&changed](const kxui::GraphLink& link) { changed.push_back(link); });
    const auto id{mEditor->AddLink({.from = 22, .to = 31})};
    ASSERT_TRUE(id);
    const auto getPoints{[this] { return mEditor->GetLinks()[0].points; }};
    const auto click{[this](kxui::Vec2 position, int count)
    {
        for (int i{}; i < count; ++i)
            Drag(position, position);
        mContext->AdvanceTime(1.f);
    }};
    const auto toWindow{[this](kxui::Vec2 position) { return mEditor->GetContentTransform().ToOuter(position); }};

    const auto middle{(GetPin(2, true) + GetPin(3, false)) * 0.5f};
    click(middle, 2);
    ASSERT_EQ(getPoints().size(), 1);
    ASSERT_EQ(changed.size(), 1);
    EXPECT_EQ(changed[0].points, getPoints());

    // The link follows the point, and Escape puts it back.
    Drag(toWindow(getPoints()[0]), {600.f, 250.f});
    EXPECT_EQ(changed.size(), 2);
    const auto moved{getPoints()};
    EXPECT_NEAR(moved[0].x, 600.f, 1.f);
    EXPECT_NEAR(moved[0].y, 250.f, 1.f);
    mContext->PushEvent(kxui::MouseMoved{{600.f, 250.f}});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseMoved{{700.f, 200.f}});
    mContext->Update();
    EXPECT_NE(getPoints(), moved);
    Press(kxui::Key::Escape);
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_EQ(getPoints(), moved);
    EXPECT_EQ(changed.size(), 2);

    // Points move with the nodes at both ends, but not with only one of them.
    mEditor->SetSelection({.nodes = {2}});
    Drag(GetTitle(2), GetTitle(2) + kxui::Vec2{10.f, 0.f});
    EXPECT_EQ(getPoints(), moved);
    mEditor->SetSelection({.nodes = {2, 3}});
    Drag(GetTitle(2), GetTitle(2) + kxui::Vec2{10.f, 20.f});
    EXPECT_EQ(getPoints()[0], (moved[0] + kxui::Vec2{10.f, 20.f}));
    EXPECT_EQ(changed.size(), 3);

    // A new point goes between the ones around it.
    mContext->AdvanceTime(1.f);
    const auto start{mEditor->ToCanvas(GetPin(2, true))};
    const auto way{mEditor->ToCanvas(GetPin(3, false)) - start};
    const std::vector straight{start + way * 0.25f, start + way * 0.75f};
    mEditor->SetLinkPoints(*id, straight);
    click(toWindow(start + way * 0.5f), 2);
    ASSERT_EQ(getPoints().size(), 3);
    EXPECT_NEAR(getPoints()[1].y, start.y + way.y * 0.5f, 1.f);
    click(toWindow(getPoints()[1]), 2);
    EXPECT_EQ(getPoints(), straight);

    // They stay when the link goes to another input.
    Drag(GetPin(3, false), GetPin(1, false));
    ASSERT_EQ(mEditor->GetLinks().size(), 1);
    EXPECT_EQ(mEditor->GetLinks()[0].to, 11);
    EXPECT_EQ(getPoints().size(), 2);
}

TEST_F(NodeEditorTest, GroupsMoveWhatIsInside)
{
    std::vector<uint64_t> changed;
    mEditor->SetOnGroupChanged([&changed](uint64_t id) { changed.push_back(id); });
    const auto outer{mEditor->AddGroup({.title = "Outer", .area = {20.f, 0.f, 500.f, 200.f}})};
    const auto inner{mEditor->AddGroup({.id = 7, .title = "Inner", .area = {40.f, 130.f, 100.f, 60.f}})};
    ASSERT_TRUE(outer);
    EXPECT_EQ(inner, 7);
    EXPECT_FALSE(mEditor->AddGroup({.id = 7}));
    EXPECT_EQ(mEditor->GetGroups().back().id, 7);
    mContext->Update();

    const auto link{mEditor->AddLink({.from = 12, .to = 21, .points = {{250.f, 150.f}}})};
    ASSERT_TRUE(link);
    Drag({200.f, 15.f}, {210.f, 35.f});
    EXPECT_EQ(mEditor->GetSelection(), (kxui::GraphSelection{.groups = {*outer}}));
    EXPECT_EQ(mEditor->FindGroup(*outer)->area, (kxui::Rect{30.f, 20.f, 500.f, 200.f}));
    EXPECT_EQ(mEditor->FindGroup(7)->area, (kxui::Rect{50.f, 150.f, 100.f, 60.f}));
    EXPECT_EQ(mEditor->FindNode(1)->position, (kxui::Vec2{60.f, 70.f}));
    EXPECT_EQ(mEditor->FindNode(3)->position, (kxui::Vec2{300.f, 300.f}));
    EXPECT_EQ(mEditor->GetLinks()[0].points[0], (kxui::Vec2{260.f, 170.f}));
    EXPECT_EQ(mMoved, (std::vector<uint64_t>{1, 2}));
    EXPECT_EQ(changed, (std::vector<uint64_t>{*outer, 7}));

    // An area inside of the group only selects nodes.
    Drag({40.f, 60.f}, {200.f, 140.f});
    EXPECT_EQ(mEditor->GetSelection(), (kxui::GraphSelection{.nodes = {1}}));

    // Deleting the group keeps the nodes.
    mEditor->SetSelection({.groups = {*outer}});
    Press(kxui::Key::Delete);
    EXPECT_EQ(mEditor->GetGroups().size(), 1);
    EXPECT_EQ(mEditor->GetNodes().size(), 3);
}

TEST_F(NodeEditorTest, ResizesGroupsAndSurroundsTheSelection)
{
    std::vector<uint64_t> changed;
    mEditor->SetOnGroupChanged([&changed](uint64_t id) { changed.push_back(id); });
    EXPECT_FALSE(mEditor->GroupSelection({}));
    mEditor->SetSelection({.nodes = {1, 2}});
    const auto id{mEditor->GroupSelection({.title = "Both"})};
    ASSERT_TRUE(id);
    const auto area{mEditor->FindGroup(*id)->area};
    for (const uint64_t node : {1, 2})
        EXPECT_TRUE(area.Contains(mEditor->GetChildren()[GetIndex(node)]->GetBounds()));
    mContext->Update();

    const kxui::Vec2 corner{area.Position() + area.Size()};
    Drag(corner, corner + kxui::Vec2{30.f, 40.f});
    EXPECT_EQ(mEditor->FindGroup(*id)->area, (kxui::Rect{area.x, area.y, area.width + 30.f, area.height + 40.f}));
    EXPECT_EQ(changed, (std::vector<uint64_t>{*id}));

    // The opposite edge stays when the group cannot get smaller.
    const kxui::Vec2 left{area.x, area.y + 100.f};
    Drag(left, left + kxui::Vec2{700.f, 0.f});
    const auto smallest{mEditor->FindGroup(*id)->area};
    EXPECT_FLOAT_EQ(smallest.x + smallest.width, area.x + area.width + 30.f);
    EXPECT_FLOAT_EQ(smallest.width, 60.f);

    const kxui::Vec2 bottom{smallest.x + 30.f, smallest.y + smallest.height};
    mContext->PushEvent(kxui::MouseMoved{bottom});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseMoved{bottom + kxui::Vec2{0.f, 50.f}});
    mContext->Update();
    EXPECT_NE(mEditor->FindGroup(*id)->area, smallest);
    Press(kxui::Key::Escape);
    EXPECT_EQ(mEditor->FindGroup(*id)->area, smallest);
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_EQ(changed.size(), 2);
}

TEST_F(NodeEditorTest, MinimapMovesTheView)
{
    const kxui::Vec2 corner{700.f, 530.f};
    const auto       getCenter{[this] { return mEditor->ToCanvas({400.f, 300.f}); }};
    // Below the map, and reached by it only while it is hidden.
    ASSERT_TRUE(mEditor->AddNode(make_node(4, {640.f, 480.f})));
    mContext->Update();
    Drag(corner, corner);
    EXPECT_EQ(mEditor->GetSelection().nodes, (std::set<uint64_t>{4}));

    mEditor->SetSelection({});
    mEditor->SetMinimapVisible(true);
    ASSERT_TRUE(mEditor->AddNode(make_node(5, {4000.f, 3000.f})));
    mContext->Update();
    const auto start{getCenter()};
    Drag(corner, {787.f, 587.f});
    EXPECT_TRUE(mEditor->GetSelection().nodes.empty());
    EXPECT_GT(getCenter().x, 3000.f);
    EXPECT_GT(getCenter().y, 2500.f);

    // Leaving the map does not leave the graph.
    Drag(corner, {799.f, 10.f});
    EXPECT_LT(getCenter().y, 100.f);
    EXPECT_LT(getCenter().x, 5000.f);

    // Escape goes back to where the drag started.
    const auto before{getCenter()};
    mContext->PushEvent(kxui::MouseMoved{corner});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->Update();
    EXPECT_NE(getCenter(), before);
    Press(kxui::Key::Escape);
    EXPECT_EQ(getCenter(), before);
    mContext->PushEvent(kxui::MouseReleased{});

    // Zooming over the map keeps the center.
    mContext->PushEvent(kxui::MouseScrolled{{0.f, -1.f}});
    mContext->Update();
    EXPECT_NEAR(getCenter().x, before.x, 1e-1f);
    EXPECT_NEAR(getCenter().y, before.y, 1e-1f);
    EXPECT_NE(start, before);
}

TEST_F(NodeEditorTest, ZoomsAtThePointerAndPans)
{
    const kxui::Vec2 pointer{200.f, 100.f};
    const auto       canvas{mEditor->ToCanvas(pointer)};
    mContext->PushEvent(kxui::MouseMoved{pointer});
    mContext->PushEvent(kxui::MouseScrolled{{0.f, 2.f}});
    mContext->Update();
    EXPECT_NEAR(mEditor->GetZoom(), 1.21f, 1e-4f);
    EXPECT_NEAR(mEditor->ToCanvas(pointer).x, canvas.x, 1e-2f);

    mContext->PushEvent(kxui::MouseScrolled{{0.f, 100.f}});
    mContext->Update();
    EXPECT_FLOAT_EQ(mEditor->GetZoom(), kxui::NodeEditor::kMaxZoom);

    const auto before{mEditor->ToCanvas(pointer)};
    mContext->PushEvent(kxui::MousePressed{kxui::MouseButton::Middle});
    mContext->PushEvent(kxui::MouseMoved{pointer + kxui::Vec2{40.f, 0.f}});
    mContext->PushEvent(kxui::MouseReleased{kxui::MouseButton::Middle});
    mContext->Update();
    EXPECT_NEAR(mEditor->ToCanvas(pointer).x, before.x - 20.f, 1e-2f);

    mEditor->FrameNodes();
    mContext->Update();
    for (const auto& frame : mEditor->GetChildren())
        EXPECT_TRUE(mEditor->GetBounds().Contains(frame->ToWindow(frame->GetBounds())));
}

TEST_F(NodeEditorTest, ContentWorksWhileZoomed)
{
    mEditor->SetZoom(1.5f);
    mEditor->CenterOn({200.f, 150.f});
    mContext->Update();
    const auto shown{mSlider->ToWindow(mSlider->GetBounds())};
    const auto center{shown.Position() + shown.Size() * 0.5f};
    Drag(center, center);
    EXPECT_NEAR(mSlider->GetValue(), 0.5f, 0.02f);
    // Using the content selects its node and brings it to the front.
    EXPECT_EQ(mEditor->GetSelection().nodes, (std::set<uint64_t>{2}));
    EXPECT_EQ(mEditor->GetNodes().back().id, 2);
    EXPECT_EQ(mEditor->FindNode(2)->position, (kxui::Vec2{300.f, 50.f}));

    // A node in front of the slider keeps the pointer from it.
    mEditor->SetNodePosition(3, mEditor->FindNode(2)->position);
    Drag(GetTitle(1), GetTitle(1));
    mEditor->SetNodePosition(1, mSlider->GetBounds().Position() - kxui::Vec2{20.f, 5.f});
    Drag(center, center + kxui::Vec2{30.f, 0.f});
    EXPECT_NEAR(mSlider->GetValue(), 0.5f, 0.02f);
    EXPECT_EQ(mMoved, (std::vector<uint64_t>{1}));
}

TEST_F(NodeEditorTest, HandlersCanChangeTheGraph)
{
    mEditor->SetOnUnlink([this](const kxui::GraphLink&) { mEditor->Clear(); });
    ASSERT_TRUE(mEditor->AddLink({.from = 12, .to = 21}));
    mEditor->SetSelection({.nodes = {1, 2}});
    mEditor->DeleteSelection();
    mContext->Update();
    EXPECT_TRUE(mEditor->GetNodes().empty());
    EXPECT_TRUE(mEditor->GetLinks().empty());

    // Removing the node while its link is being dragged.
    ASSERT_TRUE(mEditor->AddNode(make_node(1, {50.f, 50.f})));
    mContext->Update();
    mContext->PushEvent(kxui::MouseMoved{GetPin(1, true)});
    mContext->PushEvent(kxui::MousePressed{});
    mContext->PushEvent(kxui::MouseMoved{{400.f, 400.f}});
    mContext->Update();
    mEditor->RemoveNode(1);
    mContext->PushEvent(kxui::MouseMoved{{410.f, 400.f}});
    mContext->PushEvent(kxui::MouseReleased{});
    mContext->Update();
    EXPECT_FALSE(mDropped);
}

TEST_F(NodeEditorTest, StyledPinsStayWhereTheyAreHit)
{
    constexpr kxui::Color kGreen{46, 160, 90};
    const auto            getPin{[this](uint64_t node, bool output)
    {
        const auto& bounds{mEditor->GetChildren()[GetIndex(node)]->GetBounds()};
        const float line{mContext->GetLayoutContext().MeasureText("", mContext->GetTheme().fontSize).y};
        return kxui::Vec2{bounds.x + (output ? bounds.width : 0.f), bounds.y + line * 1.5f + 2.f * 20.f + 30.f};
    }};
    auto  theme{mContext->GetTheme()};
    auto& style{theme.modules.Get<kxui::NodeStyle>()};
    style.titlePadding = 20.f;
    style.sectionGap = 30.f;
    style.minWidth = 200.f;
    style.pinRadius = 18.f;
    style.pin = kGreen;
    mContext->SetTheme(theme);
    mContext->Update();
    EXPECT_FLOAT_EQ(mEditor->GetChildren()[GetIndex(1)]->GetBounds().width, 200.f);
    EXPECT_GT(std::ranges::count(mContext->GetDrawData().vertices, kGreen, &kxui::DrawVertex::color), 0);

    // Close to the edge of the large pins.
    Drag(getPin(1, true) + kxui::Vec2{16.f, 0.f}, getPin(3, false) - kxui::Vec2{16.f, 0.f});
    ASSERT_EQ(mLinked.size(), 1);
    EXPECT_EQ(mLinked[0].from, 12);
    EXPECT_EQ(mLinked[0].to, 31);
}
