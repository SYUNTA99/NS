#pragma once

#include "NSlib/Core/Math/Scalar.h"

#include <DirectXMath.h>

namespace NS
{
    struct Vector2
    {
        float x = 0.0f;
        float y = 0.0f;

        constexpr Vector2() noexcept = default;
        constexpr Vector2(float xValue, float yValue) noexcept : x(xValue), y(yValue) {}
        explicit constexpr Vector2(const DirectX::XMFLOAT2& value) noexcept : Vector2(value.x, value.y) {}

        [[nodiscard]] constexpr DirectX::XMFLOAT2 ToFloat2() const noexcept { return {x, y}; }
        [[nodiscard]] constexpr bool operator==(const Vector2&) const noexcept = default;
        [[nodiscard]] constexpr Vector2 operator-() const noexcept { return {-x, -y}; }
        [[nodiscard]] constexpr Vector2 operator+(const Vector2& other) const noexcept { return {x + other.x, y + other.y}; }
        [[nodiscard]] constexpr Vector2 operator-(const Vector2& other) const noexcept { return {x - other.x, y - other.y}; }
        [[nodiscard]] constexpr Vector2 operator*(float factor) const noexcept { return {x * factor, y * factor}; }
        [[nodiscard]] constexpr Vector2 operator/(float divisor) const noexcept { return *this * (1.0f / divisor); }
        constexpr Vector2& operator+=(const Vector2& other) noexcept { return *this = *this + other; }
        constexpr Vector2& operator-=(const Vector2& other) noexcept { return *this = *this - other; }
        constexpr Vector2& operator*=(float factor) noexcept { return *this = *this * factor; }
        [[nodiscard]] friend constexpr Vector2 operator*(float factor, const Vector2& vector) noexcept
        {
            return vector * factor;
        }

        [[nodiscard]] float Length() const noexcept;
        [[nodiscard]] constexpr float Dot(const Vector2& other) const noexcept { return x * other.x + y * other.y; }
        [[nodiscard]] constexpr float LengthSquared() const noexcept { return Dot(*this); }
        void Normalize() noexcept;
        [[nodiscard]] static Vector2 Lerp(const Vector2& from, const Vector2& to, float alpha) noexcept;
    };

    [[nodiscard]] inline float Dot(const Vector2& a, const Vector2& b) noexcept
    {
        return a.Dot(b);
    }

    [[nodiscard]] inline bool IsNearlyZero(const Vector2& v, float toleranceSq = k_Epsilon * k_Epsilon) noexcept
    {
        return v.LengthSquared() < toleranceSq;
    }
}
