#include "NSlib/Core/OBB.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace NS
{
    OBB MakeOBB(const Vector3& center, const Quaternion& rotation, const Vector3& halfExtents) noexcept
    {
        OBB obb;
        obb.center = center;
        obb.axisX = Vector3::Transform(Vector3::UnitX, rotation);
        obb.axisY = Vector3::Transform(Vector3::UnitY, rotation);
        obb.axisZ = Vector3::Transform(Vector3::UnitZ, rotation);
        obb.halfExtentX = std::abs(halfExtents.x);
        obb.halfExtentY = std::abs(halfExtents.y);
        obb.halfExtentZ = std::abs(halfExtents.z);
        return obb;
    }

    float PointBoxDistanceSq(const Vector3& point, const OBB& box) noexcept
    {
        const Vector3 d = point - box.center;
        const std::array<Vector3, 3> axes{box.axisX, box.axisY, box.axisZ};
        const std::array<float, 3> halves{box.halfExtentX, box.halfExtentY, box.halfExtentZ};
        float distanceSq = 0.0f;
        for (std::size_t i = 0; i < 3; ++i)
        {
            const float along = d.Dot(axes[i]);
            const float excess = std::abs(along) - halves[i];
            if (excess > 0.0f)
            {
                distanceSq += excess * excess;
            }
        }
        return distanceSq;
    }

    float SegmentBoxDistanceSq(const Vector3& a, const Vector3& b, const OBB& box) noexcept
    {
        // 点から凸な形までの距離は線分に沿って凸なので、三分探索で最小を詰める
        constexpr int k_Steps = 40;
        float lo = 0.0f;
        float hi = 1.0f;
        for (int i = 0; i < k_Steps; ++i)
        {
            const float m1 = lo + (hi - lo) / 3.0f;
            const float m2 = hi - (hi - lo) / 3.0f;
            const float d1 = PointBoxDistanceSq(a + (b - a) * m1, box);
            const float d2 = PointBoxDistanceSq(a + (b - a) * m2, box);
            if (d1 <= d2)
            {
                hi = m2;
            }
            else
            {
                lo = m1;
            }
        }
        const float t = (lo + hi) * 0.5f;
        return std::min(
            {PointBoxDistanceSq(a + (b - a) * t, box), PointBoxDistanceSq(a, box), PointBoxDistanceSq(b, box)});
    }

    AABB EnclosingAABB(const OBB& box) noexcept
    {
        // 各軸へ投影した半幅の和が、その軸並行の箱の半幅になる
        const Vector3 extent{
            std::abs(box.axisX.x) * box.halfExtentX + std::abs(box.axisY.x) * box.halfExtentY +
                std::abs(box.axisZ.x) * box.halfExtentZ,
            std::abs(box.axisX.y) * box.halfExtentX + std::abs(box.axisY.y) * box.halfExtentY +
                std::abs(box.axisZ.y) * box.halfExtentZ,
            std::abs(box.axisX.z) * box.halfExtentX + std::abs(box.axisY.z) * box.halfExtentY +
                std::abs(box.axisZ.z) * box.halfExtentZ,
        };
        return AABB{box.center, extent};
    }
} // namespace NS
