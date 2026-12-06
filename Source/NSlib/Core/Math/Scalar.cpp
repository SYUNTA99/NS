#include "NSlib/Core/Math/Scalar.h"

#include <algorithm>
#include <cmath>

namespace NS
{
    float ValueNoise1D(float x, uint32 seed) noexcept
    {
        const float cell = std::floor(x);
        const int32 index = static_cast<int32>(cell);
        const float t = x - cell;
        constexpr float HASH_TO_UNIT = 1.0f / 4294967295.0f;
        const float a = static_cast<float>(NoiseHash(index, seed)) * HASH_TO_UNIT * 2.0f - 1.0f;
        const float b = static_cast<float>(NoiseHash(index + 1, seed)) * HASH_TO_UNIT * 2.0f - 1.0f;
        return Clamp(Lerp(a, b, SmoothStep(t)), -1.0f, 1.0f);
    }

    bool IsFinite(float value) noexcept { return std::isfinite(value); }

    bool IsPositiveFinite(float value) noexcept
    {
        return std::isfinite(value) && value > 0.0f;
    }

    bool IsNonNegativeFinite(float value) noexcept
    {
        return std::isfinite(value) && value >= 0.0f;
    }

    bool IsNearlyZero(float value, float tolerance) noexcept
    {
        return std::abs(value) < tolerance;
    }

    bool IsNearlyEqual(float a, float b, float tolerance) noexcept
    {
        return std::abs(a - b) <= tolerance;
    }

    bool IsPositive(float value) noexcept
    {
        return value > 0.0f;
    }

    bool IsNonNegative(float value) noexcept
    {
        return value >= 0.0f;
    }

    bool IsGreaterThan(float a, float b) noexcept
    {
        return a > b;
    }

    bool IsInRange(float value, float minVal, float maxVal) noexcept
    {
        return value >= minVal && value <= maxVal;
    }

    float EaseOutCubic(float t) noexcept
    {
        const float clamped = std::clamp(t, 0.0f, 1.0f);
        const float rest = 1.0f - clamped;
        return 1.0f - rest * rest * rest;
    }

    bool HasPositiveMagnitude(float value, float minThreshold) noexcept
    {
        return std::isfinite(value) && value > minThreshold;
    }
}
