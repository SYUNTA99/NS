#pragma once

#include "NSlib/Core/Math.h"

namespace NS
{
    namespace Phys
    {
        struct Capsule
        {
            Vector3 center{0.0f, 0.0f, 0.0f};
            Vector3 axis{0.0f, 1.0f, 0.0f};
            float halfHeight = 0.5f;
            float radius = 0.4f;
        };

        struct CapsuleCastHit
        {
            float distance = 0.0f;
            Vector3 point{0.0f, 0.0f, 0.0f};
            Vector3 normal{0.0f, 0.0f, 0.0f}; // 当たった面の外向きの単位法線
        };

        struct CapsuleSegment
        {
            Vector3 a{0.0f, 0.0f, 0.0f};
            Vector3 b{0.0f, 0.0f, 0.0f};
        };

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
    }
}
