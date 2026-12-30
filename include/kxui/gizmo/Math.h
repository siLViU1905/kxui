#pragma once

#include <array>

namespace kxui
{
    struct Vec3
    {
        float x{};
        float y{};
        float z{};

        constexpr Vec3 operator+(Vec3 other) const { return {x + other.x, y + other.y, z + other.z}; }
        constexpr Vec3 operator-(Vec3 other) const { return {x - other.x, y - other.y, z - other.z}; }
        constexpr Vec3 operator*(float factor) const { return {x * factor, y * factor, z * factor}; }
        constexpr bool operator==(const Vec3&) const = default;
    };

    constexpr float dot(Vec3 a, Vec3 b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    constexpr Vec3 cross(Vec3 a, Vec3 b)
    {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    float length(Vec3 vector);
    // Returns zero for a vector without a direction.
    Vec3  normalize(Vec3 vector);

    // A rotation, as a unit quaternion.
    struct Quat
    {
        float x{};
        float y{};
        float z{};
        float w{1.f};

        // Applies other first.
        constexpr Quat operator*(const Quat& other) const
        {
            return {
                w * other.x + x * other.w + y * other.z - z * other.y,
                w * other.y - x * other.z + y * other.w + z * other.x,
                w * other.z + x * other.y - y * other.x + z * other.w,
                w * other.w - x * other.x - y * other.y - z * other.z
            };
        }
        constexpr bool operator==(const Quat&) const = default;
    };

    // The angle is in radians and the axis has to have a length of 1.
    Quat make_rotation(Vec3 axis, float angle);
    Quat normalize(const Quat& rotation);
    Vec3 rotate(const Quat& rotation, Vec3 vector);

    // Has the same memory layout as the matrices of GLM and DirectXMath: the translation is in elements 12 to 14.
    struct Mat4
    {
        std::array<float, 16> values{1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f};

        // Copies 16 values, for example from glm::value_ptr.
        static Mat4 from(const float* source);

        constexpr bool operator==(const Mat4&) const = default;
    };

    // Scales first, then rotates, then moves.
    struct Transform
    {
        Vec3 position;
        Quat rotation;
        Vec3 scale{1.f, 1.f, 1.f};

        constexpr bool operator==(const Transform&) const = default;
    };

    Mat4      to_matrix(const Transform& transform);
    // Shearing is lost, because a Transform cannot express it.
    Transform to_transform(const Mat4& matrix);

    // For hosts without a math library. Both are right-handed, and the depth goes from 0 to 1.
    Mat4 make_look_at(Vec3 eye, Vec3 target, Vec3 up);
    // The vertical field of view is in radians.
    Mat4 make_perspective(float fieldOfView, float aspectRatio, float nearPlane, float farPlane);
}
