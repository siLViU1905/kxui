#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>

#include <gtest/gtest.h>

#include <kxui/kxui.h>
#include <kxui/gizmo/GizmoBuilder.h>

namespace
{
    constexpr float kPi{std::numbers::pi_v<float>};
    constexpr float kSize{400.f};

    void expect_near(kxui::Vec3 actual, kxui::Vec3 expected, float tolerance)
    {
        EXPECT_NEAR(actual.x, expected.x, tolerance);
        EXPECT_NEAR(actual.y, expected.y, tolerance);
        EXPECT_NEAR(actual.z, expected.z, tolerance);
    }

    kxui::Mat4 make_orthographic(float halfSize)
    {
        kxui::Mat4 result;
        result.values[0] = 1.f / halfSize;
        result.values[5] = 1.f / halfSize;
        result.values[10] = -0.01f;
        return result;
    }
}

TEST(GizmoMath, ConvertsBetweenMatricesAndTransforms)
{
    for (const auto& rotation : {
             kxui::Quat{}, kxui::make_rotation({1.f, 0.f, 0.f}, 3.f), kxui::make_rotation({0.f, 1.f, 0.f}, 3.f),
             kxui::make_rotation({0.f, 0.f, 1.f}, 3.f), kxui::make_rotation(kxui::normalize(kxui::Vec3{1.f, 2.f, 3.f}), 1.f)
         })
        for (const float mirror : {1.f, -1.f})
        {
            const kxui::Transform transform{{1.f, 2.f, 3.f}, rotation, {2.f * mirror, 3.f, 0.5f}};
            const auto            result{kxui::to_transform(kxui::to_matrix(transform))};
            expect_near(result.position, transform.position, 1e-5f);
            expect_near(result.scale, transform.scale, 1e-4f);
            for (const auto axis : {kxui::Vec3{1.f, 0.f, 0.f}, kxui::Vec3{0.f, 1.f, 0.f}})
                expect_near(kxui::rotate(result.rotation, axis), kxui::rotate(rotation, axis), 1e-4f);
        }
}

class GizmoTest : public testing::Test
{
protected:
    void SetUp() override
    {
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        mContext->SetDisplay({kSize, kSize}, 1.f);
        // The size of the root is the one of the window.
        mContext->SetRoot(kxui::gizmo()
            .Bind(mGizmo)
            .Camera(MakeCamera({3.f, 4.f, 8.f}))
            .Target(kxui::Transform{})
            .OnChange([this](const kxui::Transform&) { ++mChanges; })
            .OnFinish([this](const kxui::Transform& before, const kxui::Transform& after)
            {
                ++mFinishes;
                mBefore = before;
                mAfter = after;
            })
            .Build());
        mContext->Update();
    }

    static kxui::GizmoCamera MakeCamera(kxui::Vec3 eye)
    {
        return {kxui::make_look_at(eye, {}, {0.f, 1.f, 0.f}), kxui::make_perspective(0.8f, 1.f, 0.1f, 100.f)};
    }

    kxui::Vec2 Project(kxui::Vec3 point) const
    {
        const auto result{mGizmo->Project(point)};
        EXPECT_TRUE(result);
        return result.value_or(kxui::Vec2{});
    }

    void Grab(kxui::Vec2 position)
    {
        mContext->PushEvent(kxui::MouseMoved{position});
        mContext->PushEvent(kxui::MousePressed{});
        mContext->Update();
    }

    void MoveTo(kxui::Vec2 position)
    {
        mContext->PushEvent(kxui::MouseMoved{position});
        mContext->Update();
    }

    void Release()
    {
        mContext->PushEvent(kxui::MouseReleased{});
        mContext->Update();
    }

    const kxui::Transform& Target() const { return *mGizmo->GetTransform(); }

    std::unique_ptr<kxui::Context> mContext;
    kxui::Gizmo*                   mGizmo{};
    kxui::Transform                mBefore;
    kxui::Transform                mAfter;
    int                            mChanges{};
    int                            mFinishes{};
};

TEST_F(GizmoTest, MovesAlongAnAxis)
{
    Grab(Project({1.f, 0.f, 0.f}));
    ASSERT_TRUE(mGizmo->IsDragging());
    MoveTo(Project({3.f, 0.f, 0.f}));
    expect_near(Target().position, {2.f, 0.f, 0.f}, 1e-3f);
    // Only the part along the axis counts.
    MoveTo(Project({3.f, 0.f, 0.f}) + kxui::Vec2{0.f, 60.f});
    EXPECT_FLOAT_EQ(Target().position.y, 0.f);
    EXPECT_FLOAT_EQ(Target().position.z, 0.f);
    EXPECT_EQ(mFinishes, 0);
    Release();
    EXPECT_FALSE(mGizmo->IsDragging());
    EXPECT_EQ(mChanges, 2);
    EXPECT_EQ(mFinishes, 1);
    EXPECT_EQ(mBefore, kxui::Transform{});
    EXPECT_EQ(mAfter, Target());
}

TEST_F(GizmoTest, WorksWithEveryKindOfProjection)
{
    const auto check{[this](const kxui::GizmoCamera& camera, kxui::Vec3 position)
    {
        mGizmo->SetCamera(camera);
        mGizmo->SetTransform(kxui::Transform{.position = position});
        mContext->Update();
        Grab(Project(position + kxui::Vec3{0.f, 1.f, 0.f}));
        EXPECT_TRUE(mGizmo->IsDragging());
        MoveTo(Project(position + kxui::Vec3{0.f, 2.f, 0.f}));
        expect_near(Target().position, position + kxui::Vec3{0.f, 1.f, 0.f}, 0.01f);
        Release();
    }};

    const auto camera{MakeCamera({3.f, 4.f, 8.f})};
    auto       flipped{camera};
    flipped.projection.values[5] *= -1.f;
    flipped.clipYDown = true;
    check(flipped, {});

    // The depth from -1 to 1 of OpenGL.
    auto openGl{camera};
    openGl.projection.values[10] = -100.1f / 99.9f;
    openGl.projection.values[14] = -20.f / 99.9f;
    check(openGl, {});

    auto reversed{camera};
    reversed.projection.values[10] = 0.f;
    reversed.projection.values[14] = 0.1f;
    check(reversed, {});

    check({camera.view, make_orthographic(4.f)}, {});

    // Far away from the origin and with a near plane that is very close.
    constexpr kxui::Vec3 kFar{2000.f, 0.f, 2000.f};
    check({kxui::make_look_at(kFar + kxui::Vec3{3.f, 4.f, 8.f}, kFar, {0.f, 1.f, 0.f}), kxui::make_perspective(0.8f, 1.f, 0.01f, 1e5f)}, kFar);
}

TEST_F(GizmoTest, MovesInPlanesAndParallelToTheScreen)
{
    // In the middle of the handle between X and Z.
    constexpr kxui::Vec3 kGrabbed{0.8f, 0.f, 0.8f};
    Grab(Project(kGrabbed));
    MoveTo(Project(kGrabbed + kxui::Vec3{1.f, 0.f, -2.f}));
    expect_near(Target().position, {1.f, 0.f, -2.f}, 1e-3f);
    Release();

    mGizmo->SetTransform(kxui::Transform{});
    mContext->Update();
    Grab(Project({}));
    MoveTo(Project({}) + kxui::Vec2{50.f, 20.f});
    const auto screen{Project(Target().position)};
    EXPECT_NEAR(screen.x, kSize / 2.f + 50.f, 0.1f);
    EXPECT_NEAR(screen.y, kSize / 2.f + 20.f, 0.1f);
    EXPECT_NEAR(kxui::dot(Target().position, {3.f, 4.f, 8.f}), 0.f, 1e-3f);
}

TEST_F(GizmoTest, StopsAtTheHorizon)
{
    mGizmo->SetCamera(MakeCamera({0.f, 1.f, 8.f}));
    mContext->Update();
    mGizmo->SetTransform(kxui::Transform{.position = {1.f, -1.f, 0.f}});
    // The Z axis runs away from the camera, and the pointer goes far above the point where it vanishes.
    const auto start{Project({1.f, -1.f, 1.f})};
    Grab(start);
    ASSERT_TRUE(mGizmo->IsDragging());
    for (float y{start.y}; y > -400.f; y -= 20.f)
        MoveTo({start.x, y});
    EXPECT_TRUE(std::isfinite(Target().position.z));
    EXPECT_LE(Target().position.z, 0.f);
}

TEST_F(GizmoTest, RotatesAroundAnAxis)
{
    mGizmo->SetMode(kxui::GizmoMode::Rotate);
    mGizmo->SetCamera(MakeCamera({0.f, 0.f, 8.f}));
    mContext->Update();

    // The camera looks along the Z axis, so its ring is a circle on the screen.
    const kxui::Vec2 center{kSize / 2.f, kSize / 2.f};
    const auto       onRing{[center](float angle) { return center + kxui::Vec2{std::cos(angle), -std::sin(angle)} * 96.f; }};
    Grab(onRing(0.5f));
    ASSERT_TRUE(mGizmo->IsDragging());
    // More than half a turn, so the angle must not wrap around.
    for (float angle{0.5f}; angle < 0.5f + 1.5f * kPi; angle += 0.2f)
        MoveTo(onRing(angle));
    MoveTo(onRing(0.5f + 1.5f * kPi));
    expect_near(kxui::rotate(Target().rotation, {1.f, 0.f, 0.f}), {0.f, -1.f, 0.f}, 1e-2f);
    Release();
    EXPECT_EQ(mFinishes, 1);
}

TEST_F(GizmoTest, RotatesRingsSeenFromTheirEdge)
{
    mGizmo->SetMode(kxui::GizmoMode::Rotate);
    mGizmo->SetCamera(MakeCamera({0.f, 0.f, 8.f}));
    mContext->Update();
    // The ring of the Y axis is a horizontal line. Its front follows the pointer.
    Grab({kSize / 2.f + 30.f, kSize / 2.f});
    ASSERT_TRUE(mGizmo->IsDragging());
    MoveTo({kSize / 2.f + 78.f, kSize / 2.f});
    const auto front{kxui::rotate(Target().rotation, {0.f, 0.f, 1.f})};
    expect_near(front, {std::sin(0.5f), 0.f, std::cos(0.5f)}, 1e-2f);
}

TEST_F(GizmoTest, ScalesAlongTheAxesOfTheObject)
{
    const auto rotation{kxui::make_rotation({0.f, 1.f, 0.f}, 0.7f)};
    mGizmo->SetMode(kxui::GizmoMode::Scale);
    mGizmo->SetTransform(kxui::Transform{.rotation = rotation, .scale = {1.f, 2.f, 1.f}});
    mContext->Update();

    const auto axis{kxui::rotate(rotation, {1.f, 0.f, 0.f})};
    Grab(Project(axis));
    MoveTo(Project(axis * 2.f));
    EXPECT_GT(Target().scale.x, 1.2f);
    EXPECT_FLOAT_EQ(Target().scale.y, 2.f);
    // Dragging past the center must not flip the object.
    MoveTo(Project(axis * -4.f));
    EXPECT_GT(Target().scale.x, 0.f);
    Release();

    mGizmo->SetTransform(kxui::Transform{.scale = {1.f, 2.f, 1.f}});
    mContext->Update();
    Grab(Project({}));
    MoveTo(Project({}) + kxui::Vec2{48.f, 0.f});
    expect_near(Target().scale, {1.5f, 3.f, 1.5f}, 1e-3f);
}

TEST_F(GizmoTest, SnapsToSteps)
{
    mGizmo->SetSnap({.move = 0.5f, .rotate = kPi / 2.f, .scale = 0.25f});
    Grab(Project({1.f, 0.f, 0.f}));
    MoveTo(Project({2.1f, 0.f, 0.f}));
    EXPECT_FLOAT_EQ(Target().position.x, 1.f);
    // Applies at once, without waiting for the pointer.
    mGizmo->SetSnap({});
    EXPECT_NEAR(Target().position.x, 1.1f, 1e-3f);
    Release();

    mGizmo->SetSnap({.scale = 0.25f});
    mGizmo->SetMode(kxui::GizmoMode::Scale);
    mGizmo->SetTransform(kxui::Transform{});
    mContext->Update();
    Grab(Project({1.f, 0.f, 0.f}));
    MoveTo(Project({1.f, 0.f, 0.f}) + kxui::Vec2{37.f, 0.f});
    EXPECT_FLOAT_EQ(std::remainder(Target().scale.x, 0.25f), 0.f);
    EXPECT_GT(Target().scale.x, 1.f);
}

TEST_F(GizmoTest, UsesTheAxesOfTheObjectInLocalSpace)
{
    const auto rotation{kxui::make_rotation({0.f, 1.f, 0.f}, 0.5f)};
    const auto axis{kxui::rotate(rotation, {1.f, 0.f, 0.f})};
    mGizmo->SetSpace(kxui::GizmoSpace::Local);
    mGizmo->SetTransform(kxui::Transform{.rotation = rotation});
    mContext->Update();
    Grab(Project(axis));
    MoveTo(Project(axis * 2.f));
    expect_near(Target().position, axis, 1e-3f);
}

TEST_F(GizmoTest, EscapeCancelsADrag)
{
    Grab(Project({1.f, 0.f, 0.f}));
    MoveTo(Project({3.f, 0.f, 0.f}));
    EXPECT_TRUE(mContext->WantsKeyboard());
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Escape});
    mContext->Update();
    EXPECT_FALSE(mGizmo->IsDragging());
    EXPECT_EQ(Target(), kxui::Transform{});
    // The button is still down, but the drag is over.
    MoveTo(Project({2.f, 0.f, 0.f}));
    Release();
    EXPECT_EQ(Target(), kxui::Transform{});
    EXPECT_EQ(mFinishes, 0);
}

TEST_F(GizmoTest, LeavesTheRestOfTheInputToTheHost)
{
    MoveTo({5.f, 5.f});
    EXPECT_FALSE(mContext->WantsMouse());
    MoveTo(Project({1.f, 0.f, 0.f}));
    EXPECT_TRUE(mContext->WantsMouse());
    EXPECT_FALSE(mContext->WantsKeyboard());

    Grab(Project({1.f, 0.f, 0.f}));
    MoveTo({5.f, 5.f});
    EXPECT_TRUE(mContext->WantsMouse());
    Release();
    EXPECT_FALSE(mContext->WantsKeyboard());
    mContext->Update();
    EXPECT_FALSE(mContext->WantsMouse());

    // Without an object there is nothing to grab.
    mGizmo->SetTransform({});
    MoveTo(Project({1.f, 0.f, 0.f}));
    EXPECT_FALSE(mContext->WantsMouse());
}

TEST_F(GizmoTest, FinishesWhenTheWindowLosesTheFocus)
{
    Grab(Project({1.f, 0.f, 0.f}));
    MoveTo(Project({2.f, 0.f, 0.f}));
    mContext->PushEvent(kxui::WindowFocusLost{});
    mContext->Update();
    EXPECT_FALSE(mGizmo->IsDragging());
    EXPECT_FALSE(mContext->WantsKeyboard());
    EXPECT_EQ(mFinishes, 1);
}

TEST_F(GizmoTest, OnlyPaintsWhenSomethingChanged)
{
    mGizmo->SetCamera(MakeCamera({3.f, 4.f, 8.f}));
    mGizmo->SetTransform(kxui::Transform{});
    EXPECT_FALSE(mContext->Update());
    mGizmo->SetCamera(MakeCamera({3.f, 4.f, 9.f}));
    EXPECT_TRUE(mContext->Update());

    // Behind the camera, and with a camera that cannot be used.
    for (const auto& camera : {MakeCamera({3.f, 4.f, 8.f}), kxui::GizmoCamera{.projection = kxui::Mat4{.values = {}}}})
    {
        mGizmo->SetCamera(camera);
        mGizmo->SetTransform(kxui::Transform{.position = {6.f, 8.f, 16.f}});
        mContext->Update();
        EXPECT_TRUE(mContext->GetDrawData().vertices.empty());
    }
}

TEST_F(GizmoTest, HandlersMayRemoveTheGizmo)
{
    mGizmo->SetOnChange([this](const kxui::Transform&) { mContext->SetRoot(kxui::label("Gone").Build()); });
    Grab(Project({1.f, 0.f, 0.f}));
    MoveTo(Project({2.f, 0.f, 0.f}));
    Release();
    EXPECT_FALSE(mContext->WantsMouse());
}

TEST_F(GizmoTest, TheThemeStylesTheHandles)
{
    constexpr kxui::Color kViolet{150, 60, 200};
    constexpr kxui::Color kGreen{46, 160, 90};
    const auto            count{[this](kxui::Color color)
    {
        return std::ranges::count(mContext->GetDrawData().vertices, color, &kxui::DrawVertex::color);
    }};
    const auto isHandle{[this](kxui::Vec2 position)
    {
        MoveTo(position);
        return mGizmo->GetCursorShape() == kxui::CursorShape::Hand;
    }};
    const auto center{Project({})};
    const auto up{Project({0.f, 1.f, 0.f}) - center};
    const auto far{center + up * (150.f / std::hypot(up.x, up.y))};
    EXPECT_FALSE(isHandle(far));

    auto  theme{mContext->GetTheme()};
    auto& style{theme.modules.Get<kxui::GizmoStyle>()};
    style.handleSize = 200.f;
    style.colors.center = kViolet;
    mContext->SetTheme(theme);
    mContext->Update();
    EXPECT_TRUE(isHandle(far));
    EXPECT_GT(count(kViolet), 0);

    // What is set on the widget wins.
    mGizmo->SetHandleSize(96.f);
    mGizmo->SetColors({.center = kGreen});
    mContext->Update();
    EXPECT_FALSE(isHandle(far));
    EXPECT_EQ(count(kViolet), 0);
    EXPECT_GT(count(kGreen), 0);
}
