#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

#include <kxui/Geometry.h>

namespace visual
{
    struct Image
    {
        size_t                   width{};
        size_t                   height{};
        // Row by row from the top.
        std::vector<kxui::Color> pixels;
    };

    // Reads and writes PNG files.
    std::optional<Image> load_image(const std::filesystem::path& path);
    bool                 save_image(const std::filesystem::path& path, const Image& image);

    struct Difference
    {
        // Pixels that look different, and not only because of rounding.
        size_t count{};
        // The first image in gray with those pixels in red.
        Image  image;
    };

    // Returns nothing when the sizes are different.
    std::optional<Difference> compare_images(const Image& actual, const Image& expected);
}
