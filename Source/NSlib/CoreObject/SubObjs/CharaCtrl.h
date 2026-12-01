#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/Phys/Capsule.h"
#include "NSlib/Phys/JoltCharacter.h"

#include <memory>

namespace NS
{
    namespace Phys
    {
        class PhysicsSystem;
    }
    class Transform;
}

namespace NS
{
    class CharaCtrl : public Object
    {
    public:
        CharaCtrl(Phys::PhysicsSystem* physics, Transform* pose) noexcept : m_physics(physics), m_pose(pose) {}

        [[nodiscard]] Vector3 Velocity() const noexcept { return m_velocity; }
        void SetVelocity(const Vector3& v) noexcept;

        [[nodiscard]] Vector3 LateralVelocity() const noexcept;
        void SetLateralVelocity(const Vector3& v) noexcept;

        [[nodiscard]] float VerticalVelocity() const noexcept { return m_velocity.y; }
        void SetVerticalVelocity(float y) noexcept;

        [[nodiscard]] bool IsGrounded() const noexcept { return m_isGrounded; }
        //! 直前の Move より前の接地状態
        [[nodiscard]] bool WasGrounded() const noexcept { return m_wasGrounded; }
        //! Move を通さず位置を直接変更する際、現在と直前の接地状態を同時に設定する
        void SetGrounded(bool grounded) noexcept;

        //! 直前の Move で進行方向を地形の面に遮られたか
        [[nodiscard]] bool IsBlocked() const noexcept { return m_isBlocked; }
        //! 直前の Move で遮った面のうち、速度に最も対向する面の外向き単位法線
        [[nodiscard]] Vector3 BlockNormal() const noexcept { return m_blockNormal; }

        void Gravity(float gravity, float dt) noexcept;

        [[nodiscard]] float CapsuleRadius() const noexcept { return m_radius; }
        void SetCapsuleRadius(float radius) noexcept;
        [[nodiscard]] float CapsuleHalfHeight() const noexcept;
        [[nodiscard]] Phys::Capsule CapsuleAt(const Vector3& rootPosition) const noexcept;
        [[nodiscard]] Phys::Capsule WorldCapsule() const noexcept;
        [[nodiscard]] float StandingHalfHeight() const noexcept { return m_standingHalfHeight; }
        void SetStandingHalfHeight(float halfHeight) noexcept;

        void SetSphereShape(bool sphere) noexcept;
        [[nodiscard]] bool IsSphereShape() const noexcept { return m_sphereShape; }

        [[nodiscard]] Phys::PhysicsSystem* GetPhysicsSystem() const noexcept { return m_physics; }

        void Move(float dt, float maxStepHeight, float maxSlopeRadians) noexcept;

        NS_REFLECT_BEGIN(CharaCtrl, Object)
        NS_ACCESSOR(float, "半径", CapsuleRadius(), SetCapsuleRadius)
        NS_ACCESSOR(float, "半分の高さ", StandingHalfHeight(), SetStandingHalfHeight)
        NS_REFLECT_END()

    private:
        float m_radius = 0.4f;
        float m_standingHalfHeight = 0.5f;
        bool m_sphereShape = false;
        Vector3 m_velocity{0.0f, 0.0f, 0.0f}; // m/s
        bool m_isGrounded = false;
        bool m_wasGrounded = false;
        bool m_isBlocked = false;
        Vector3 m_blockNormal{0.0f, 0.0f, 0.0f};
        std::unique_ptr<Phys::JoltCharacter> m_character;
        Phys::PhysicsSystem* m_physics = nullptr;
        Transform* m_pose = nullptr;
    };
}
