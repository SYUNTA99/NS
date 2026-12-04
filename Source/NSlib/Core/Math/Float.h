#pragma once

namespace NS
{
    // 成分を直接扱う、固定レイアウトの浮動小数点型。
    struct Float2
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    struct Float3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;

        [[nodiscard]] constexpr bool operator==(const Float3&) const noexcept = default;
    };

    struct Float4
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 0.0f;
    };

    struct Float4x4
    {
        float m[4][4]{};
    };

    static_assert(sizeof(Float2) == 8);
    static_assert(sizeof(Float3) == 12);
    static_assert(sizeof(Float4) == 16);
    static_assert(sizeof(Float4x4) == 64);

    [[nodiscard]] constexpr Float3 Min(const Float3& a, const Float3& b) noexcept
    {
        return {a.x < b.x ? a.x : b.x, a.y < b.y ? a.y : b.y, a.z < b.z ? a.z : b.z};
    }

    [[nodiscard]] constexpr Float3 Max(const Float3& a, const Float3& b) noexcept
    {
        return {a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y, a.z > b.z ? a.z : b.z};
    }

    [[nodiscard]] constexpr float Dot(const Float3& a, const Float3& b) noexcept
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }
}
