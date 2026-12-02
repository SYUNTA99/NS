#pragma once

#include "NSlib/Core/Math/Scalar.h"

#include <SimpleMath.h>

namespace NS
{
    using Vector2 = DirectX::SimpleMath::Vector2;

    [[nodiscard]] inline float Dot(const Vector2& a, const Vector2& b) noexcept
    {
        return a.x * b.x + a.y * b.y;
    }

    [[nodiscard]] inline bool IsNearlyZero(const Vector2& v, float toleranceSq = k_Epsilon * k_Epsilon) noexcept
    {
        return v.LengthSquared() < toleranceSq;
    }
}
