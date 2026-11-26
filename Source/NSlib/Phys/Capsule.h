#pragma once

#include "NSlib/Core/Math.h"

namespace NS
{
    namespace Phys
    {
        //! カプセル形状
        //! 円柱の両端に半球がついた形状
        struct Capsule
        {
            Vector3 center{0.0f, 0.0f, 0.0f}; // 中心座標
            Vector3 axis{0.0f, 1.0f, 0.0f};   // カプセルが伸びる方向
            float halfHeight = 0.5f;              // 中心から端の半球の中心までの距離
            float radius = 0.4f;                  // 半径
        };

        //! カプセルを投げて最初に当たった面
        struct CapsuleCastHit
        {
            float distance = 0.0f;            // 投げた向きに進んだ距離 (m)。カプセルの中心が動いた量
            Vector3 point{0.0f, 0.0f, 0.0f};  // 当たった点。世界座標
            Vector3 normal{0.0f, 0.0f, 0.0f}; // 当たった面の外向きの単位法線
        };

        //! カプセルの芯の線分。両端の半球の中心を結ぶ
        struct CapsuleSegment
        {
            Vector3 a{0.0f, 0.0f, 0.0f}; // 中心から axis の逆向きへ halfHeight 進んだ端
            Vector3 b{0.0f, 0.0f, 0.0f}; // 中心から axis の向きへ halfHeight 進んだ端
        };

        //! capsule の芯の線分を返す。axis は長さを 1 にしてから使い、長さ 0 なら両端が中心に重なる
        [[nodiscard]] inline CapsuleSegment MakeCapsuleSegment(const Capsule& capsule) noexcept
        {
            Vector3 axis = capsule.axis;
            if (axis.LengthSquared() > 0.0f)
            {
                axis.Normalize();
            }
            return CapsuleSegment{.a = capsule.center - axis * capsule.halfHeight,
                                  .b = capsule.center + axis * capsule.halfHeight};
        }

        //! 上の向きに伸びるカプセルに、回転と拡大を掛ける
        //! 横の拡大が x と z で違っても半径は 1 つで、絶対値の大きい方に合わせる
        [[nodiscard]] inline Capsule MakeScaledCapsule(const Vector3& center,
                                                       const Quaternion& rotation,
                                                       const Vector3& scale,
                                                       float radius,
                                                       float halfHeight) noexcept
        {
            return Capsule{.center = center,
                           .axis = Vector3::Transform(Vector3::UnitY, rotation),
                           .halfHeight = halfHeight * std::abs(scale.y),
                           .radius = radius * std::max(std::abs(scale.x), std::abs(scale.z))};
        }
    } // namespace Phys
} // namespace NS
