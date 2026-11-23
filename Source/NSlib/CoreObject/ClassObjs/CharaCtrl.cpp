#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"

#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/Phys/JoltCharacter.h"

#include <cmath>

namespace
{
    // 寸法の欄へ書く値。負は 0、有限でなければ書く前の値
    float NonNegativeLength(float value, float current) noexcept
    {
        if (!std::isfinite(value))
        {
            return current;
        }
        if (value < 0.0f)
        {
            return 0.0f;
        }
        return value;
    }
} // namespace

namespace NS
{
    void CharaCtrl::SetCapsuleRadius(float radius) noexcept
    {
        // 半径 0 以下の体は作れない。断る NS_ASSERT は Release で消える
        if (IsPositiveFinite(radius))
        {
            m_radius = radius;
        }
    }

    void CharaCtrl::SetStandingHalfHeight(float halfHeight) noexcept
    {
        m_standingHalfHeight = NonNegativeLength(halfHeight, m_standingHalfHeight);
    }

    float CharaCtrl::CapsuleHalfHeight() const noexcept
    {
        // 移動と裁定はどちらもここから寸法を引くので、球にしている間は両方が同じ球で当たる
        if (m_sphereShape)
        {
            return 0.0f;
        }
        return StandingHalfHeight();
    }

    Phys::Capsule CharaCtrl::CapsuleAt(const Vector3& rootPosition) const noexcept
    {
        // 軸は +Y 固定、中心は根。Move が JoltCharacter へ渡す (半径, 半分の高さ) と同じ 2 つの値から組む
        return Phys::Capsule{rootPosition, Vector3::UnitY, CapsuleHalfHeight(), CapsuleRadius()};
    }

    Phys::Capsule CharaCtrl::WorldCapsule() const noexcept
    {
        if (m_pose == nullptr)
        {
            return CapsuleAt(Vector3{0.0f, 0.0f, 0.0f});
        }
        return CapsuleAt(m_pose->Position());
    }

    void CharaCtrl::SetSphereShape(bool sphere) noexcept { m_sphereShape = sphere; }

    CharaCtrlMove CharaCtrl::Move(const Vector3& from,
                                const Vector3& velocity,
                                float dt,
                                float maxStepHeight,
                                float maxSlopeRadians) noexcept
    {
        CharaCtrlMove moved;
        Phys::PhysicsSystem* physics = GetPhysicsSystem();
        if (physics == nullptr)
        {
            moved.position = from + velocity * dt;
            moved.velocity = velocity;
            return moved;
        }

        const float radius = CapsuleRadius();
        const float halfHeight = CapsuleHalfHeight();
        // 当たる PhysicsSystem は作る時に決まって変わらないので、m_character を作り直さない
        if (m_character == nullptr)
        {
            m_character = std::make_unique<Phys::JoltCharacter>(*physics, radius, halfHeight);
        }
        m_character->Resize(radius, halfHeight);

        m_character->Step(from, velocity, dt, maxStepHeight, maxSlopeRadians);

        moved.position = m_character->Position();
        moved.velocity = m_character->Velocity();
        moved.grounded = m_character->IsGrounded();
        moved.blocked = m_character->BlockingNormal(moved.blockNormal);
        moved.inWorld = true;
        return moved;
    }
} // namespace NS
