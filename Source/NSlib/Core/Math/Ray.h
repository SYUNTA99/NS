#pragma once

#include "NSlib/Core/Math/Vector3.h"

namespace NS
{
    struct Ray
    {
        Vector3 position{};
        Vector3 direction = Vector3::Forward;

        [[nodiscard]] bool Intersects(const Vector3& a, const Vector3& b, const Vector3& c, float& distance) const noexcept;
    };
}
