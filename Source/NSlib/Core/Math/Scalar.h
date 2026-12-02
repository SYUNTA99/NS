#pragma once

#include "NSlib/Core/Types.h"

namespace NS
{
    inline constexpr float k_Pi = 3.14159265358979323846f;

    //! 単位の取り違えを型で防ぐ場合は ToRadians を使う
    [[nodiscard]] constexpr float DegreesToRadians(float deg) noexcept
    {
        return deg * (k_Pi / 180.0f);
    }

    //! 単位の取り違えを型で防ぐ場合は ToDegrees を使う
    [[nodiscard]] constexpr float RadiansToDegrees(float rad) noexcept
    {
        return rad * (180.0f / k_Pi);
    }

    struct Radians
    {
        float value;
    };

    struct Degrees
    {
        float value;
    };

    [[nodiscard]] constexpr Radians ToRadians(Degrees d) noexcept
    {
        return Radians{d.value * (k_Pi / 180.0f)};
    }

    [[nodiscard]] constexpr Degrees ToDegrees(Radians r) noexcept
    {
        return Degrees{r.value * (180.0f / k_Pi)};
    }

    [[nodiscard]] constexpr bool operator==(Radians a, Radians b) noexcept
    {
        return a.value == b.value;
    }
    [[nodiscard]] constexpr bool operator==(Degrees a, Degrees b) noexcept
    {
        return a.value == b.value;
    }

    template <typename T> [[nodiscard]] constexpr T Clamp(T value, T lo, T hi) noexcept
    {
        if (value < lo)
        {
            return lo;
        }
        if (value > hi)
        {
            return hi;
        }
        return value;
    }

    //! t は [0, 1] の範囲外もクランプせず外挿する
    [[nodiscard]] constexpr float Lerp(float a, float b, float t) noexcept
    {
        return a + (b - a) * t;
    }

    //! 両端で傾き 0 のエルミート補間
    [[nodiscard]] constexpr float SmoothStep(float t) noexcept
    {
        return t * t * (3.0f - 2.0f * t);
    }

    [[nodiscard]] constexpr uint32 NoiseHash(int32 position, uint32 seed) noexcept
    {
        constexpr uint32 k_Mix1 = 0xB5297A4Du;
        constexpr uint32 k_Mix2 = 0x68E31DA4u;
        constexpr uint32 k_Mix3 = 0x1B56C4E9u;
        uint32 mixed = static_cast<uint32>(position);
        mixed *= k_Mix1;
        mixed += seed;
        mixed ^= mixed >> 8;
        mixed += k_Mix2;
        mixed ^= mixed << 8;
        mixed *= k_Mix3;
        mixed ^= mixed >> 8;
        return mixed;
    }

    //! [-1, 1] の連続した 1 次元バリューノイズ
    [[nodiscard]] float ValueNoise1D(float x, uint32 seed) noexcept;

    [[nodiscard]] bool IsFinite(float value) noexcept;

    [[nodiscard]] bool IsPositiveFinite(float value) noexcept;

    [[nodiscard]] bool IsNonNegativeFinite(float value) noexcept;

    inline constexpr float k_Epsilon = 1e-4f;

    //! 臨界減衰のバネが止まった所から差の半分まで詰める時のωτ
    inline constexpr float k_CriticalSpringHalfOmegaTau = 1.678f;

    [[nodiscard]] bool IsNearlyZero(float value, float tolerance = k_Epsilon) noexcept;

    [[nodiscard]] bool IsNearlyEqual(float a, float b, float tolerance = k_Epsilon) noexcept;

    [[nodiscard]] bool IsPositive(float value) noexcept;

    [[nodiscard]] bool IsNonNegative(float value) noexcept;

    [[nodiscard]] bool IsGreaterThan(float a, float b) noexcept;

    [[nodiscard]] bool IsInRange(float value, float minVal, float maxVal) noexcept;

    //! t は [0, 1] にクランプされる
    [[nodiscard]] float EaseOutCubic(float t) noexcept;

    [[nodiscard]] bool HasPositiveMagnitude(float value, float minThreshold = k_Epsilon) noexcept;
}
