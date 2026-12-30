#pragma once

#include "kxui/widgets/Widget.h"

namespace kxui
{
    // Keeps its aspect ratio and is centered when layout gives it a different size.
    class Image : public Widget
    {
    public:
        Image(TextureId texture, Vec2 size);

        void SetTexture(TextureId texture);
        Vec2 GetSize() const;
        void SetSize(Vec2 size);
        void SetTint(Color tint);
        void SetRadii(const CornerRadii& radii);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;

    private:
        TextureId   mTexture;
        Vec2        mSize;
        Color       mTint;
        CornerRadii mRadii;
    };
}
