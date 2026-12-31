#include "VisualTest.h"

#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>

namespace visual
{
    Image make_picture()
    {
        constexpr size_t kTile{8};

        Image image{64, 48, {}};
        for (size_t y{}; y < image.height; ++y)
            for (size_t x{}; x < image.width; ++x)
            {
                const bool light{(x / kTile + y / kTile) % 2 == 0};
                image.pixels.push_back({static_cast<uint8_t>(x * 4), static_cast<uint8_t>(y * 5), static_cast<uint8_t>(light ? 220 : 90)});
            }
        return image;
    }

    void VisualTest::SetUp()
    {
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        SetDisplay({480.f, 360.f});
        mRenderer.SetTexture(kPicture, make_picture());
    }

    void VisualTest::SetDisplay(kxui::Vec2 size, float scale)
    {
        mContext->SetDisplay(size, scale);
    }

    void VisualTest::Show(std::unique_ptr<kxui::Widget> root)
    {
        mContext->SetRoot(std::move(root));
        mContext->Update();
    }

    void VisualTest::MovePointer(kxui::Vec2 position)
    {
        mContext->PushEvent(kxui::MouseMoved{position});
        mContext->Update();
    }

    void VisualTest::Click(kxui::Vec2 position)
    {
        MovePointer(position);
        mContext->PushEvent(kxui::MousePressed{});
        mContext->PushEvent(kxui::MouseReleased{});
        mContext->Update();
    }

    void VisualTest::Press(kxui::Key key, bool shift)
    {
        mContext->PushEvent(kxui::KeyPressed{.key = key, .shift = shift});
        mContext->Update();
    }

    void VisualTest::Settle()
    {
        constexpr int   kMaxSteps{100};
        constexpr float kStep{0.05f};

        mContext->Update();
        for (int i{}; i < kMaxSteps && mContext->IsAnimating(); ++i)
        {
            mContext->AdvanceTime(kStep);
            mContext->Update();
        }
        ASSERT_FALSE(mContext->IsAnimating());
    }

    void VisualTest::Check(std::string_view name)
    {
        // A few pixels on smooth edges can end up on the other side of the tolerance.
        constexpr double kMaxShare{0.0002};

        Settle();
        const auto actual{mRenderer.Render(mContext->GetDrawData(), {18, 19, 24})};
        const auto file{std::string{name} + ".png"};
        const auto referencePath{std::filesystem::path{KXUI_REFERENCE_FOLDER} / file};
        if (std::getenv("KXUI_UPDATE_REFERENCES"))
        {
            ASSERT_TRUE(save_image(referencePath, actual)) << "Cannot write " << referencePath;
            return;
        }

        const std::filesystem::path output{KXUI_OUTPUT_FOLDER};
        const auto                  expected{load_image(referencePath)};
        const auto                  difference{expected ? compare_images(actual, *expected) : std::nullopt};
        const auto                  limit{static_cast<size_t>(static_cast<double>(actual.pixels.size()) * kMaxShare)};
        if (difference && difference->count <= limit)
            return;

        save_image(output / file, actual);
        if (difference)
            save_image(output / (std::string{name} + ".difference.png"), difference->image);
        ADD_FAILURE() << name << (!expected     ? " has no reference image"
                                  : !difference ? " has a different size than its reference image"
                                                : " looks different in " + std::to_string(difference->count) + " pixels")
                      << ". See " << (output / file);
    }
}
