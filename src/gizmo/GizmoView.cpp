#include "GizmoView.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace kxui::details
{
    constexpr double kMinDepth{1e-6};

    std::optional<GizmoView> GizmoView::create(const GizmoCamera& camera, const Rect& area)
    {
        if (area.width <= 0.f || area.height <= 0.f)
            return std::nullopt;

        const auto& view{camera.view.values};
        const auto& projection{camera.projection.values};
        Matrix      viewMatrix{};
        std::ranges::copy(view, viewMatrix.begin());

        GizmoView result;
        for (size_t column{}; column < 4; ++column)
            for (size_t row{}; row < 4; ++row)
                for (size_t i{}; i < 4; ++i)
                    result.mMatrix[column * 4 + row] += static_cast<double>(projection[i * 4 + row]) * viewMatrix[column * 4 + i];

        const auto inverse{invert(result.mMatrix)};
        const auto inverseView{invert(viewMatrix)};
        if (!inverse || !inverseView)
            return std::nullopt;

        result.mInverse = *inverse;
        result.mArea = area;
        result.mClipYDown = camera.clipYDown;
        result.mPerspective = projection[3] != 0.f || projection[7] != 0.f || projection[11] != 0.f;
        result.mRight = normalize(Vec3{view[0], view[4], view[8]});
        const auto& eye{*inverseView};
        result.mEye = {static_cast<float>(eye[12]), static_cast<float>(eye[13]), static_cast<float>(eye[14])};
        // Without perspective, only the depth tells which way the camera looks. This expects it to grow with the distance.
        const Vec3 viewAxis{normalize(Vec3{view[2], view[6], view[10]})};
        result.mBackward = projection[10] < 0.f ? viewAxis : viewAxis * -1.f;
        return result;
    }

    std::optional<Vec2> GizmoView::Project(Vec3 point) const
    {
        const double depth{GetDepth(point)};
        if (depth <= kMinDepth)
            return std::nullopt;

        const auto get{[this, point, depth](size_t row)
        {
            return static_cast<float>((mMatrix[row] * point.x + mMatrix[4 + row] * point.y + mMatrix[8 + row] * point.z +
                                       mMatrix[12 + row]) / depth);
        }};
        const float x{get(0)};
        const float y{mClipYDown ? get(1) : -get(1)};
        return Vec2{mArea.x + (x + 1.f) / 2.f * mArea.width, mArea.y + (y + 1.f) / 2.f * mArea.height};
    }

    Line3 GizmoView::GetLine(Vec2 position) const
    {
        const double x{(position.x - mArea.x) / mArea.width * 2.0 - 1.0};
        const double down{(position.y - mArea.y) / mArea.height * 2.0 - 1.0};
        const double y{mClipYDown ? down : -down};

        // Any two depths lie on the same line.
        std::array<double, 3> points[2]{};
        for (size_t i{}; i < 2; ++i)
        {
            const double z{i == 0 ? 0.25 : 0.75};
            const auto   get{[this, x, y, z](size_t row)
            {
                return mInverse[row] * x + mInverse[4 + row] * y + mInverse[8 + row] * z + mInverse[12 + row];
            }};
            for (size_t row{}; row < 3; ++row)
                points[i][row] = get(row) / get(3);
        }

        std::array<double, 3> direction{};
        for (size_t row{}; row < 3; ++row)
            direction[row] = points[1][row] - points[0][row];
        // Normalized before the conversion, because the points can be very close together.
        const double size{std::hypot(direction[0], direction[1], direction[2])};
        const auto   convert{[](const std::array<double, 3>& vector, double divisor) -> Vec3
        {
            return {
                static_cast<float>(vector[0] / divisor), static_cast<float>(vector[1] / divisor),
                static_cast<float>(vector[2] / divisor)
            };
        }};
        return {convert(points[0], 1.0), convert(direction, size)};
    }

    std::optional<Vec3> GizmoView::HitPlane(Vec2 position, Vec3 point, Vec3 normal) const
    {
        constexpr float kMinSlope{1e-4f};

        const auto  line{GetLine(position)};
        const float slope{dot(line.direction, normal)};
        if (std::abs(slope) < kMinSlope)
            return std::nullopt;

        const Vec3 hit{line.origin + line.direction * (dot(point - line.origin, normal) / slope)};
        return GetDepth(hit) > kMinDepth ? std::optional{hit} : std::nullopt;
    }

    std::optional<float> GizmoView::HitAxis(Vec2 position, Vec3 point, Vec3 axis) const
    {
        constexpr float kMinSine{1e-4f};
        constexpr float kStep{50.f};

        const auto from{Project(point)};
        const auto to{Project(point + axis * (GetUnitLength(point) * kStep))};
        if (!from || !to)
            return std::nullopt;

        // Goes to the closest position on the screen first. The line there crosses the axis, while others only pass it at
        // some distance, which gives unexpected results close to where the axis vanishes.
        const Vec2  onScreen{*to - *from};
        const Vec2  moved{position - *from};
        const float squared{onScreen.x * onScreen.x + onScreen.y * onScreen.y};
        if (squared <= 0.f)
            return std::nullopt;
        const auto line{GetLine(*from + onScreen * ((moved.x * onScreen.x + moved.y * onScreen.y) / squared))};

        const Vec3  offset{line.origin - point};
        const float cosine{dot(axis, line.direction)};
        const float squaredSine{1.f - cosine * cosine};
        if (squaredSine < kMinSine)
            return std::nullopt;

        const float distance{(dot(offset, axis) - cosine * dot(offset, line.direction)) / squaredSine};
        return GetDepth(point + axis * distance) > kMinDepth ? std::optional{distance} : std::nullopt;
    }

    Vec3 GizmoView::GetDirectionToCamera(Vec3 point) const
    {
        return mPerspective ? normalize(mEye - point) : mBackward;
    }

    float GizmoView::GetUnitLength(Vec3 point) const
    {
        // Moving to the right does not change the depth, so the distance on the screen is proportional.
        const auto   get{[this](size_t row) { return mMatrix[row] * mRight.x + mMatrix[4 + row] * mRight.y + mMatrix[8 + row] * mRight.z; }};
        const double pixels{std::hypot(get(0) * mArea.width / 2.0, get(1) * mArea.height / 2.0)};
        return pixels > 0.0 ? static_cast<float>(GetDepth(point) / pixels) : 0.f;
    }

    double GizmoView::GetDepth(Vec3 point) const
    {
        return mMatrix[3] * point.x + mMatrix[7] * point.y + mMatrix[11] * point.z + mMatrix[15];
    }

    std::optional<GizmoView::Matrix> GizmoView::invert(const Matrix& matrix)
    {
        // Gauss-Jordan elimination on the columns, which gives the same inverse as working on the rows.
        Matrix source{matrix};
        Matrix result{1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0};
        for (size_t i{}; i < 4; ++i)
        {
            size_t pivot{i};
            for (size_t column{i + 1}; column < 4; ++column)
                if (std::abs(source[column * 4 + i]) > std::abs(source[pivot * 4 + i]))
                    pivot = column;

            const double value{source[pivot * 4 + i]};
            if (value == 0.0 || !std::isfinite(value))
                return std::nullopt;

            for (size_t row{}; row < 4; ++row)
            {
                std::swap(source[i * 4 + row], source[pivot * 4 + row]);
                std::swap(result[i * 4 + row], result[pivot * 4 + row]);
                source[i * 4 + row] /= value;
                result[i * 4 + row] /= value;
            }
            for (size_t column{}; column < 4; ++column)
            {
                const double factor{source[column * 4 + i]};
                if (column == i)
                    continue;
                for (size_t row{}; row < 4; ++row)
                {
                    source[column * 4 + row] -= factor * source[i * 4 + row];
                    result[column * 4 + row] -= factor * result[i * 4 + row];
                }
            }
        }
        return result;
    }
}
