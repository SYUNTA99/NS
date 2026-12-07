#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Sphere.h"
#include "NSlib/CoreObject/SubObjs/Collider.h"

namespace NS
{
    class SphereCollider : public Collider
    {
    public:
        SphereCollider() noexcept = default;
        explicit SphereCollider(float radius) noexcept;

        //! 負は 0 にクランプ
        void SetRadius(float radius) noexcept;
        [[nodiscard]] float Radius() const noexcept;

        void SetCenterOffset(const Vector3& offset) noexcept;
        [[nodiscard]] Vector3 CenterOffset() const noexcept;

        [[nodiscard]] Sphere WorldSphere(const Matrix& world) const noexcept;

        [[nodiscard]] AABB WorldAABB(const Matrix& world) const noexcept;

        [[nodiscard]] bool OverlapsCapsule(const Matrix& world, const Phys::Capsule& capsule) const noexcept override;

        // 反映するフィールドは基底を辿らないので、基底のフィールド「トリガー」もここに並べる
        NS_REFLECT_BEGIN(SphereCollider, Collider)
        NS_ACCESSOR(float, "半径", Radius(), SetRadius)
        NS_ACCESSOR(Vector3, "中心オフセット", CenterOffset(), SetCenterOffset)
        NS_ACCESSOR(bool, "トリガー", IsTrigger(), SetIsTrigger)
        NS_GLOBAL_DEFAULT_ACCESSOR(bool, "当たり判定", IsCollisionEnabled(), SetCollisionEnabled)
        NS_REFLECT_END()

    private:
        [[nodiscard]] JPH::BodyID SyncBody(Phys::PhysicsSystem& physics,
                                           JPH::BodyID current,
                                           const Matrix& world) override;

        float m_radius = 0.5f;
        Vector3 m_centerOffset{0.0f, 0.0f, 0.0f};
    };
}
