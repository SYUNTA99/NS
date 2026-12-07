#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/CoreObject/SubObjs/Collider.h"

namespace NS
{
    class BoxCollider : public Collider
    {
    public:
        BoxCollider() noexcept = default;
        //! 負の成分は 0 にクランプする
        explicit BoxCollider(const Vector3& halfExtents) noexcept;

        //! 負の成分は 0 にクランプする
        void SetHalfExtents(const Vector3& halfExtents) noexcept;
        [[nodiscard]] Vector3 HalfExtents() const noexcept;

        void SetCenterOffset(const Vector3& offset) noexcept;
        [[nodiscard]] Vector3 CenterOffset() const noexcept;

        void SetLocalRotation(const Quaternion& rotation) noexcept;
        [[nodiscard]] Quaternion LocalRotation() const noexcept;

        void SetRotationEulerDegrees(const Vector3& eulerDegrees) noexcept;
        [[nodiscard]] Vector3 RotationEulerDegrees() const noexcept;

        [[nodiscard]] AABB WorldAABB(const Matrix& world) const noexcept;

        [[nodiscard]] OBB WorldOBB(const Matrix& world) const noexcept;

        [[nodiscard]] bool OverlapsCapsule(const Matrix& world, const Phys::Capsule& capsule) const noexcept override;

        // 反映するフィールドは基底を辿らないので、基底のフィールド「トリガー」もここに並べる
        NS_REFLECT_BEGIN(BoxCollider, Collider)
        NS_ACCESSOR(Vector3, "半径", HalfExtents(), SetHalfExtents)
        NS_ACCESSOR(Vector3, "中心オフセット", CenterOffset(), SetCenterOffset)
        NS_ACCESSOR(Vector3, "回転 (度)", RotationEulerDegrees(), SetRotationEulerDegrees)
        NS_ACCESSOR(bool, "トリガー", IsTrigger(), SetIsTrigger)
        NS_GLOBAL_DEFAULT_ACCESSOR(bool, "当たり判定", IsCollisionEnabled(), SetCollisionEnabled)
        NS_REFLECT_END()

    private:
        [[nodiscard]] JPH::BodyID SyncBody(Phys::PhysicsSystem& physics,
                                           JPH::BodyID current,
                                           const Matrix& world) override;

        Vector3 m_halfExtents{0.5f, 0.5f, 0.5f};
        Vector3 m_centerOffset{0.0f, 0.0f, 0.0f};
        Quaternion m_localRotation = Quaternion::Identity;
    };
}
