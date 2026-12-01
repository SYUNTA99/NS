#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/BodyID.h>

namespace NS
{
    namespace Phys
    {
        class PhysicsSystem;
        struct Capsule;
    }
}

namespace NS
{
    class Collider : public Object
    {
    public:
        [[nodiscard]] bool IsTrigger() const noexcept { return m_isTrigger; }
        void SetIsTrigger(bool isTrigger) noexcept;

        [[nodiscard]] virtual bool OverlapsCapsule(const Matrix& world, const Phys::Capsule& capsule) const noexcept;

        [[nodiscard]] bool IsOverlapping() const noexcept { return m_overlapping; }
        void SetOverlapping(bool overlapping) noexcept { m_overlapping = overlapping; }

        void SyncToPhysics(const Matrix& world, Phys::PhysicsSystem& physics);

        [[nodiscard]] JPH::BodyID BodyId() const noexcept { return m_bodyId; }

        void RemoveFromPhysics(Phys::PhysicsSystem& physics);

        void ReturnToPhysics(const Matrix& world, Phys::PhysicsSystem& physics);

        void Unregister(Phys::PhysicsSystem& physics);

        NS_REFLECT_NONE(Collider, Object)

    protected:
        [[nodiscard]] static Matrix ShapeWorldMatrix(const Matrix& world,
                                                     const Quaternion& localRotation,
                                                     const Vector3& centerOffset) noexcept;

        void MarkShapeChanged() noexcept { m_shapeChanged = true; }

    private:
        [[nodiscard]] virtual JPH::BodyID SyncBody(Phys::PhysicsSystem& physics,
                                                   JPH::BodyID current,
                                                   const Matrix& world) = 0;

        JPH::BodyID m_bodyId;
        // 最後に入れた時の所有者の世界行列
        Matrix m_syncedWorld;
        bool m_synced = false;
        bool m_shapeChanged = false;
        bool m_isTrigger = false;
        bool m_overlapping = false;
    };
}
