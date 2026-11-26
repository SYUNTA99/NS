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

    //! rotation で各軸の向きを決め、halfExtents の絶対値を各軸の半幅にする
    [[nodiscard]] OBB MakeOBB(const Vector3& center, const Quaternion& rotation, const Vector3& halfExtents) noexcept;

    //! 点 point から box までの距離の 2 乗。box の中なら 0
    [[nodiscard]] float PointBoxDistanceSq(const Vector3& point, const OBB& box) noexcept;

    //! 線分 a-b から box までの距離の 2 乗。線分の一部が box の中なら 0
    [[nodiscard]] float SegmentBoxDistanceSq(const Vector3& a, const Vector3& b, const OBB& box) noexcept;

    //! box をちょうど囲む世界軸並行の箱
    [[nodiscard]] AABB EnclosingAABB(const OBB& box) noexcept;
} // namespace NS
