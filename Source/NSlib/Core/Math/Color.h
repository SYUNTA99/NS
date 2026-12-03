#pragma once

#include "NSlib/Core/Math/Float.h"
#include "NSlib/Core/Math/Vector3.h"
#include "NSlib/Core/Math/Vector4.h"

namespace NS
{
    struct Color
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 1.0f;

        constexpr Color() noexcept = default;
        constexpr Color(float red, float green, float blue, float alpha = 1.0f) noexcept
            : x(red), y(green), z(blue), w(alpha) {}
        explicit constexpr Color(const Vector3& rgb) noexcept : Color(rgb.x, rgb.y, rgb.z) {}
        explicit constexpr Color(const Vector4& rgba) noexcept : Color(rgba.x, rgba.y, rgba.z, rgba.w) {}

        [[nodiscard]] constexpr float R() const noexcept { return x; }
        [[nodiscard]] constexpr float G() const noexcept { return y; }
        [[nodiscard]] constexpr float B() const noexcept { return z; }
        [[nodiscard]] constexpr float A() const noexcept { return w; }
        [[nodiscard]] constexpr Float3 ToFloat3() const noexcept { return {x, y, z}; }
        [[nodiscard]] constexpr Float4 ToFloat4() const noexcept { return {x, y, z, w}; }
        [[nodiscard]] constexpr Vector3 ToVector3() const noexcept { return {x, y, z}; }
        [[nodiscard]] constexpr Vector4 ToVector4() const noexcept { return {x, y, z, w}; }
        [[nodiscard]] constexpr bool operator==(const Color&) const noexcept = default;
    };
}
