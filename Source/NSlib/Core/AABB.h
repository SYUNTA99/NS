#pragma once

#include "NSlib/Core/Math.h"

#include <cstddef>

namespace NS
{
    struct NS_CORE_API AABB
    {
        Vector3 Center{};
        Vector3 Extents = Vector3::One;

        void Transform(AABB& result, const Matrix& world) const noexcept;
        static void CreateMerged(AABB& result, const AABB& a, const AABB& b) noexcept;
    };

    [[nodiscard]] NS_CORE_API AABB AABBFromPositions(const Float3* first, std::size_t count, std::size_t stride) noexcept;
}
