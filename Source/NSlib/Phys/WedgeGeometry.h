#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Phys/Triangle.h"

#include <array>

namespace NS
{
    namespace Phys
    {
        [[nodiscard]] std::array<Triangle, 8> BuildWedgeTriangles(const Vector3& center,
                                                                  const Vector3& halfExtents,
                                                                  float angleDegrees,
                                                                  float yawRadians) noexcept;
    }
}
