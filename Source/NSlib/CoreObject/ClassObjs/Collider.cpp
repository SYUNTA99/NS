#include "NSlib/CoreObject/ClassObjs/Collider.h"

#include "NSlib/Phys/PhysicsSystem.h"

namespace NS
{
    Matrix Collider::ShapeWorldMatrix(const Matrix& world,
                                       const Quaternion& localRotation,
                                       const Vector3& centerOffset) noexcept
    {
        return Matrix::CreateFromQuaternion(localRotation) * Matrix::CreateTranslation(centerOffset) * world;
    }

    void Collider::SyncToPhysics(const Matrix& world, Phys::PhysicsSystem& physics)
    {
        // 置き直すたびに形を作り直し、broadphase も崩れるので、動かない当たりは置き直さない
        if (m_synced && !m_shapeChanged && world == m_syncedWorld)
        {
            return;
        }

        const JPH::BodyID body = SyncBody(physics, m_bodyId, world);
        // 置き直しは同じ id を返す。違うのは初めて作った時か、無効が返った時だけ
        if (m_bodyId != body)
        {
            physics.RemoveBody(m_bodyId);
        }
        m_bodyId = body;
        m_syncedWorld = world;
        m_synced = true;
        m_shapeChanged = false;
    }

    void Collider::RemoveFromPhysics(Phys::PhysicsSystem& physics)
    {
        physics.DetachBody(m_bodyId);
    }

    void Collider::ReturnToPhysics(const Matrix& world, Phys::PhysicsSystem& physics)
    {
        physics.AttachBody(m_bodyId);
        // 外している間に動いた姿と変わった形へ揃える。body がまだ無ければここで作る
        SyncToPhysics(world, physics);
    }

    void Collider::Unregister(Phys::PhysicsSystem& physics)
    {
        if (m_bodyId.IsInvalid())
        {
            return;
        }

        physics.RemoveBody(m_bodyId);
        m_bodyId = JPH::BodyID{};
        m_synced = false;
    }
} // namespace NS
