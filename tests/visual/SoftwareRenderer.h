#pragma once

#include <map>

#include <kxui/DrawData.h>

#include "Image.h"

namespace visual
{
    // Draws like the renderer backends, but without a GPU, so that the result is the same on every machine.
    class SoftwareRenderer
    {
    public:
        void  SetTexture(kxui::TextureId id, Image texture);
        Image Render(const kxui::DrawData& drawData, kxui::Color background) const;

    private:
        std::map<kxui::TextureId, Image> mTextures;
    };
}
