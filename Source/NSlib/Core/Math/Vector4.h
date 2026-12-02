#pragma once

#include <DirectXMath.h>

namespace NS
{
    struct Matrix;

    struct Vector4
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 0.0f;

        constexpr Vector4() noexcept = default;
        constexpr Vector4(float xValue, float yValue, float zValue, float wValue) noexcept
            : x(xValue), y(yValue), z(zValue), w(wValue) {}
        explicit constexpr Vector4(const DirectX::XMFLOAT4& value) noexcept : Vector4(value.x, value.y, value.z, value.w) {}

        [[nodiscard]] constexpr DirectX::XMFLOAT4 ToFloat4() const noexcept { return {x, y, z, w}; }
        [[nodiscard]] constexpr bool operator==(const Vector4&) const noexcept = default;
        [[nodiscard]] static Vector4 Transform(const Vector4& vector, const Matrix& matrix) noexcept;
    };
}
