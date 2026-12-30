#include "kxui/widgets/Image.h"

#include <algorithm>

namespace kxui
{
    Image::Image(TextureId texture, Vec2 size) : mTexture(texture), mSize(size), mTint{255, 255, 255}
    {
    }

    void Image::SetTexture(TextureId texture)
    {
        mTexture = texture;
        InvalidatePaint();
    }

    Vec2 Image::GetSize() const
    {
        return mSize;
    }

    void Image::SetSize(Vec2 size)
    {
        mSize = size;
        InvalidateLayout();
    }

    void Image::SetTint(Color tint)
    {
        mTint = tint;
        InvalidatePaint();
    }

    void Image::SetRadii(const CornerRadii& radii)
    {
        mRadii = radii;
        InvalidatePaint();
    }

    Vec2 Image::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return mSize;
    }

    void Image::PaintContent(Painter& painter) const
    {
        if (mSize.x <= 0.f || mSize.y <= 0.f)
            return;

        const auto& bounds{GetBounds()};
        const Vec2  size{mSize * std::min(bounds.width / mSize.x, bounds.height / mSize.y)};
        const Vec2  position{bounds.Position() + (bounds.Size() - size) * 0.5f};
        painter.DrawImage({position.x, position.y, size.x, size.y}, mTexture, mTint, mRadii);
    }
}
