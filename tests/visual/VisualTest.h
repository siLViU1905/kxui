#pragma once

#include <memory>
#include <string_view>

#include <gtest/gtest.h>

#include <kxui/kxui.h>

#include "SoftwareRenderer.h"

namespace visual
{
    // Compares what widgets look like with the images in the folder "references". With the environment variable
    // KXUI_UPDATE_REFERENCES set, it writes those images instead.
    class VisualTest : public testing::Test
    {
    protected:
        // An image of 64 x 48 pixels, for widgets that show one.
        static constexpr kxui::TextureId kPicture{1};

        void SetUp() override;

        void SetDisplay(kxui::Vec2 size, float scale = 1.f);
        void Show(std::unique_ptr<kxui::Widget> root);
        template<kxui::BuildsWidget Builder>
        void Show(Builder root)
        {
            Show(std::unique_ptr<kxui::Widget>{root.Build()});
        }

        void MovePointer(kxui::Vec2 position);
        void Click(kxui::Vec2 position);
        void Press(kxui::Key key, bool shift = false);

        // Waits for the end of all animations first.
        void Check(std::string_view name);

        std::unique_ptr<kxui::Context> mContext;

    private:
        void Settle();

        SoftwareRenderer mRenderer;
    };
}
