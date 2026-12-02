#pragma once

#include "NSlib/Core/Types.h"

#include <algorithm>
#include <cmath>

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
    [[nodiscard]] inline float ValueNoise1D(float x, uint32 seed) noexcept
    {
        const float cell = std::floor(x);
        const int32 index = static_cast<int32>(cell);
        const float t = x - cell;
        constexpr float k_HashToUnit = 1.0f / 4294967295.0f;
        const float a = static_cast<float>(NoiseHash(index, seed)) * k_HashToUnit * 2.0f - 1.0f;
        const float b = static_cast<float>(NoiseHash(index + 1, seed)) * k_HashToUnit * 2.0f - 1.0f;
        return Clamp(Lerp(a, b, SmoothStep(t)), -1.0f, 1.0f);
    }

    [[nodiscard]] inline bool IsFinite(float value) noexcept { return std::isfinite(value); }

    [[nodiscard]] inline bool IsPositiveFinite(float value) noexcept
    {
        return std::isfinite(value) && value > 0.0f;
    }

    [[nodiscard]] inline bool IsNonNegativeFinite(float value) noexcept
    {
        return std::isfinite(value) && value >= 0.0f;
    }

    inline constexpr float k_Epsilon = 1e-4f;

    //! 臨界減衰のバネが止まった所から差の半分まで詰める時のωτ
    inline constexpr float k_CriticalSpringHalfOmegaTau = 1.678f;

    [[nodiscard]] inline bool IsNearlyZero(float value, float tolerance = k_Epsilon) noexcept
    {
        return std::abs(value) < tolerance;
    }

    [[nodiscard]] inline bool IsNearlyEqual(float a, float b, float tolerance = k_Epsilon) noexcept
    {
        return std::abs(a - b) <= tolerance;
    }

    [[nodiscard]] inline bool IsPositive(float value) noexcept
    {
        return value > 0.0f;
    }

    [[nodiscard]] inline bool IsNonNegative(float value) noexcept
    {
        return value >= 0.0f;
    }

    [[nodiscard]] inline bool IsGreaterThan(float a, float b) noexcept
    {
        return a > b;
    }

    [[nodiscard]] inline bool IsInRange(float value, float minVal, float maxVal) noexcept
    {
        return value >= minVal && value <= maxVal;
    }

    //! t は [0, 1] にクランプされる
    [[nodiscard]] inline float EaseOutCubic(float t) noexcept
    {
        const float clamped = std::clamp(t, 0.0f, 1.0f);
        const float rest = 1.0f - clamped;
        return 1.0f - rest * rest * rest;
    }

    [[nodiscard]] inline bool HasPositiveMagnitude(float value, float minThreshold = k_Epsilon) noexcept
    {
        return std::isfinite(value) && value > minThreshold;
    }
}
