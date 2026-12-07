#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/Collider.h"
#include "NSlib/Phys/Capsule.h"

namespace NS
{
    class CapsuleCollider : public Collider
    {
    public:
        CapsuleCollider() noexcept = default;
        //! 負の値は 0 にクランプする
        CapsuleCollider(float radius, float halfHeight) noexcept;

        //! 負の値は 0 にクランプする
        void SetRadius(float radius) noexcept;
        [[nodiscard]] float Radius() const noexcept;

        void SetHalfHeight(float halfHeight) noexcept;
        [[nodiscard]] float HalfHeight() const noexcept;

        void SetCenterOffset(const Vector3& offset) noexcept;
        [[nodiscard]] Vector3 CenterOffset() const noexcept;

        void SetLocalRotation(const Quaternion& rotation) noexcept;
        [[nodiscard]] Quaternion LocalRotation() const noexcept;

        void SetRotationEulerDegrees(const Vector3& eulerDegrees) noexcept;
        [[nodiscard]] Vector3 RotationEulerDegrees() const noexcept;

        [[nodiscard]] Phys::Capsule WorldCapsule(const Matrix& world) const noexcept;

        [[nodiscard]] AABB WorldAABB(const Matrix& world) const noexcept;

        [[nodiscard]] bool OverlapsCapsule(const Matrix& world, const Phys::Capsule& capsule) const noexcept override;

        // 反映するフィールドは基底を辿らないので、基底のフィールド「トリガー」もここに並べる
        NS_REFLECT_BEGIN(CapsuleCollider, Collider)
        NS_ACCESSOR(float, "半径", Radius(), SetRadius)
        NS_ACCESSOR(float, "半分の高さ", HalfHeight(), SetHalfHeight)
        NS_ACCESSOR(Vector3, "中心オフセット", CenterOffset(), SetCenterOffset)
        NS_ACCESSOR(Vector3, "回転 (度)", RotationEulerDegrees(), SetRotationEulerDegrees)
        NS_ACCESSOR(bool, "トリガー", IsTrigger(), SetIsTrigger)
        NS_GLOBAL_DEFAULT_ACCESSOR(bool, "当たり判定", IsCollisionEnabled(), SetCollisionEnabled)
        NS_REFLECT_END()

    private:
        [[nodiscard]] JPH::BodyID SyncBody(Phys::PhysicsSystem& physics,
                                           JPH::BodyID current,
                                           const Matrix& world) override;

        float m_radius = 0.4f;
        float m_halfHeight = 0.5f;
        Vector3 m_centerOffset{0.0f, 0.0f, 0.0f};
        Quaternion m_localRotation = Quaternion::Identity;
    };
}
