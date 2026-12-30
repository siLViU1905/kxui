#include "kxui/gizmo/Math.h"

#include <algorithm>
#include <cmath>

namespace kxui
{
    float length(Vec3 vector)
    {
        return std::sqrt(dot(vector, vector));
    }

    Vec3 normalize(Vec3 vector)
    {
        const float size{length(vector)};
        return size > 0.f ? vector * (1.f / size) : Vec3{};
    }

    Quat make_rotation(Vec3 axis, float angle)
    {
        const Vec3 imaginary{axis * std::sin(angle / 2.f)};
        return {imaginary.x, imaginary.y, imaginary.z, std::cos(angle / 2.f)};
    }

    Quat normalize(const Quat& rotation)
    {
        const auto& [x, y, z, w]{rotation};
        const float size{std::sqrt(x * x + y * y + z * z + w * w)};
        return size > 0.f ? Quat{x / size, y / size, z / size, w / size} : Quat{};
    }

    Vec3 rotate(const Quat& rotation, Vec3 vector)
    {
        const Vec3 imaginary{rotation.x, rotation.y, rotation.z};
        const Vec3 twist{cross(imaginary, vector) * 2.f};
        return vector + twist * rotation.w + cross(imaginary, twist);
    }

    Mat4 Mat4::from(const float* source)
    {
        Mat4 result;
        std::copy_n(source, result.values.size(), result.values.begin());
        return result;
    }

    Mat4 to_matrix(const Transform& transform)
    {
        const Vec3 x{rotate(transform.rotation, {transform.scale.x, 0.f, 0.f})};
        const Vec3 y{rotate(transform.rotation, {0.f, transform.scale.y, 0.f})};
        const Vec3 z{rotate(transform.rotation, {0.f, 0.f, transform.scale.z})};
        const Vec3 position{transform.position};
        return {{x.x, x.y, x.z, 0.f, y.x, y.y, y.z, 0.f, z.x, z.y, z.z, 0.f, position.x, position.y, position.z, 1.f}};
    }

    Transform to_transform(const Mat4& matrix)
    {
        const auto& m{matrix.values};
        Vec3        x{m[0], m[1], m[2]};
        const Vec3  y{m[4], m[5], m[6]};
        const Vec3  z{m[8], m[9], m[10]};

        Transform result{.position = {m[12], m[13], m[14]}, .scale = {length(x), length(y), length(z)}};
        if (result.scale.x <= 0.f || result.scale.y <= 0.f || result.scale.z <= 0.f)
            return result;

        // A rotation cannot mirror, so the scale has to.
        if (dot(cross(x, y), z) < 0.f)
        {
            result.scale.x = -result.scale.x;
            x = x * -1.f;
        }
        x = normalize(x);
        const Vec3 up{normalize(y)};
        const Vec3 forward{normalize(z)};

        // Starts from the largest component, because dividing by a small one would be inaccurate.
        const float squares[]{
            1.f + x.x - up.y - forward.z, 1.f - x.x + up.y - forward.z, 1.f - x.x - up.y + forward.z,
            1.f + x.x + up.y + forward.z
        };
        Quat rotation;
        switch (std::ranges::max_element(squares) - std::begin(squares))
        {
            case 0: rotation = {squares[0], x.y + up.x, forward.x + x.z, up.z - forward.y}; break;
            case 1: rotation = {x.y + up.x, squares[1], up.z + forward.y, forward.x - x.z}; break;
            case 2: rotation = {forward.x + x.z, up.z + forward.y, squares[2], x.y - up.x}; break;
            default: rotation = {up.z - forward.y, forward.x - x.z, x.y - up.x, squares[3]}; break;
        }
        result.rotation = normalize(rotation);
        return result;
    }

    Mat4 make_look_at(Vec3 eye, Vec3 target, Vec3 up)
    {
        const Vec3 back{normalize(eye - target)};
        const Vec3 right{normalize(cross(up, back))};
        const Vec3 above{cross(back, right)};
        return {{
            right.x, above.x, back.x, 0.f, right.y, above.y, back.y, 0.f, right.z, above.z, back.z, 0.f,
            -dot(right, eye), -dot(above, eye), -dot(back, eye), 1.f
        }};
    }

    Mat4 make_perspective(float fieldOfView, float aspectRatio, float nearPlane, float farPlane)
    {
        const float zoom{1.f / std::tan(fieldOfView / 2.f)};
        const float depth{farPlane / (nearPlane - farPlane)};
        return {{
            zoom / aspectRatio, 0.f, 0.f, 0.f, 0.f, zoom, 0.f, 0.f, 0.f, 0.f, depth, -1.f, 0.f, 0.f, depth * nearPlane, 0.f
        }};
    }
}
