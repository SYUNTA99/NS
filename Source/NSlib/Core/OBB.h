#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"

namespace NS
{
    struct OBB
    {
        Vector3 center{0.0f, 0.0f, 0.0f};
        Vector3 axisX{1.0f, 0.0f, 0.0f};
        Vector3 axisY{0.0f, 1.0f, 0.0f};
        Vector3 axisZ{0.0f, 0.0f, 1.0f};
        float halfExtentX{0.5f};
        float halfExtentY{0.5f};
        float halfExtentZ{0.5f};
    };

    [[nodiscard]] OBB MakeOBB(const Vector3& center, const Quaternion& rotation, const Vector3& halfExtents) noexcept;

    [[nodiscard]] float PointBoxDistanceSq(const Vector3& point, const OBB& box) noexcept;

    [[nodiscard]] float SegmentBoxDistanceSq(const Vector3& a, const Vector3& b, const OBB& box) noexcept;

    [[nodiscard]] AABB EnclosingAABB(const OBB& box) noexcept;
}
