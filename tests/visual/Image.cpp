#include "Image.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

namespace visual
{
    constexpr int kChannels{4};

    std::optional<Image> load_image(const std::filesystem::path& path)
    {
        // Streams accept every path, also on Windows.
        std::ifstream     file{path, std::ios::binary};
        std::vector<char> data{std::istreambuf_iterator{file}, {}};
        int               width{};
        int               height{};
        int               channels{};
        const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels{
            stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(data.data()), static_cast<int>(data.size()), &width, &height, &channels,
                                  kChannels),
            stbi_image_free
        };
        if (!pixels)
            return std::nullopt;

        Image image{static_cast<size_t>(width), static_cast<size_t>(height), {}};
        image.pixels.reserve(image.width * image.height);
        for (size_t i{}; i < image.width * image.height; ++i)
        {
            const auto* pixel{pixels.get() + i * kChannels};
            image.pixels.push_back({pixel[0], pixel[1], pixel[2], pixel[3]});
        }
        return image;
    }

    bool save_image(const std::filesystem::path& path, const Image& image)
    {
        std::vector<uint8_t> bytes;
        bytes.reserve(image.pixels.size() * kChannels);
        for (const auto& [r, g, b, a] : image.pixels)
            bytes.insert(bytes.end(), {r, g, b, a});

        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        std::ofstream file{path, std::ios::binary};
        const auto    write{[](void* context, void* data, int size)
        {
            static_cast<std::ofstream*>(context)->write(static_cast<const char*>(data), size);
        }};
        const int width{static_cast<int>(image.width)};
        return stbi_write_png_to_func(write, &file, width, static_cast<int>(image.height), kChannels, bytes.data(), width * kChannels) &&
               file.good();
    }

    std::optional<Difference> compare_images(const Image& actual, const Image& expected)
    {
        // Compilers round differently, which moves smooth edges by a few steps of brightness.
        constexpr int kTolerance{12};

        if (actual.width != expected.width || actual.height != expected.height)
            return std::nullopt;

        Difference result{.image = {actual.width, actual.height, {}}};
        result.image.pixels.reserve(actual.pixels.size());
        for (size_t i{}; i < actual.pixels.size(); ++i)
        {
            const auto& a{actual.pixels[i]};
            const auto& b{expected.pixels[i]};
            const int   distance{std::max({std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b)})};
            const auto  gray{static_cast<uint8_t>((a.r + a.g + a.b) / 6)};
            const bool  differs{distance > kTolerance};
            result.count += differs ? 1 : 0;
            result.image.pixels.push_back(differs ? kxui::Color{255, 0, 0} : kxui::Color{gray, gray, gray});
        }
        return result;
    }
}
