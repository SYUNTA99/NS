#pragma once

#include "NSlib/Core/Math.h"

#include <DirectXCollision.h>

#include <cstddef>

namespace NS
{
    using AABB = DirectX::BoundingBox;

    [[nodiscard]] inline AABB AABBFromPositions(const Vector3* first, std::size_t count, std::size_t stride) noexcept
    {
        if (first == nullptr || count == 0u)
        {
            return AABB{Vector3{0.0f, 0.0f, 0.0f}, Vector3{0.0f, 0.0f, 0.0f}};
        }
        AABB box{};
        DirectX::BoundingBox::CreateFromPoints(box, count, first, stride);
        return box;
    }
}
