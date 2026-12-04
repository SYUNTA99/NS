#pragma once

#include "NSlib/Core/Math/Float.h"
#include "NSlib/Core/Math/Vector3.h"
#include "NSlib/Core/Math/Vector4.h"

namespace NS
{
    struct Color
    {
        float r = 0.0f;
        float g = 0.0f;
        float b = 0.0f;
        float a = 1.0f;

        constexpr Color() noexcept = default;
        constexpr Color(float red, float green, float blue, float alpha = 1.0f) noexcept
            : r(red), g(green), b(blue), a(alpha) {}
        explicit constexpr Color(const Vector3& rgb) noexcept : Color(rgb.x, rgb.y, rgb.z) {}
        explicit constexpr Color(const Vector4& rgba) noexcept : Color(rgba.x, rgba.y, rgba.z, rgba.w) {}

        [[nodiscard]] constexpr float R() const noexcept { return r; }
        [[nodiscard]] constexpr float G() const noexcept { return g; }
        [[nodiscard]] constexpr float B() const noexcept { return b; }
        [[nodiscard]] constexpr float A() const noexcept { return a; }
        [[nodiscard]] constexpr Float3 ToFloat3() const noexcept { return {r, g, b}; }
        [[nodiscard]] constexpr Float4 ToFloat4() const noexcept { return {r, g, b, a}; }
        [[nodiscard]] constexpr Vector3 ToVector3() const noexcept { return {r, g, b}; }
        [[nodiscard]] constexpr Vector4 ToVector4() const noexcept { return {r, g, b, a}; }
        [[nodiscard]] constexpr bool operator==(const Color&) const noexcept = default;
    };
}
