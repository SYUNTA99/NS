#include "NSlib/CoreObject/SubObjs/Collider.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/Phys/Capsule.h"
#include "NSlib/Phys/PhysicsSystem.h"

#include <algorithm>

namespace NS
{
    void Collider::OnSceneStart(Scene& scene, SceneActor& owner)
    {
        m_owner = &owner;
        if (!m_autoRegister)
        {
            return;
        }
        Phys::PhysicsSystem& physics = scene.Physics();
        SyncToPhysics(owner.Transform().WorldMatrix(), physics);
        RemoveFromPhysics(physics);
    }

    void Collider::OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept
    {
        if (m_owner == nullptr || !m_autoRegister)
        {
            return;
        }
        if (owner.IsAppeared())
        {
            ReturnToPhysics(owner.Transform().WorldMatrix(), scene.Physics());
        }
        else
        {
            RemoveFromPhysics(scene.Physics());
            ClearOverlaps();
        }
    }

    void Collider::OnSceneDetach(Scene& scene, SceneActor&) noexcept
    {
        // 自動登録が偽でも持ち主が手で body を入れている事があるので、どちらでも外す
        Unregister(scene.Physics());
        m_owner = nullptr;
    }

    void Collider::SetAutoRegister(bool enabled) noexcept
    {
        if (m_autoRegister == enabled)
        {
            return;
        }
        m_autoRegister = enabled;
        if (!enabled)
        {
            ClearOverlaps();
        }
        if (m_owner == nullptr)
        {
            return;
        }
        Phys::PhysicsSystem& physics = m_owner->OwningScene()->Physics();
        if (!enabled)
        {
            Unregister(physics);
        }
        else if (m_owner->IsAppeared())
        {
            ReturnToPhysics(m_owner->Transform().WorldMatrix(), physics);
        }
    }

    void Collider::SetIsTrigger(bool isTrigger) noexcept
    {
        MarkShapeChanged();
        m_isTrigger = isTrigger;
        if (!isTrigger)
        {
            ClearOverlaps();
        }
    }

    bool Collider::IsOverlapping(uint32 actorId) const noexcept
    {
        return std::ranges::find(m_overlappingActors, actorId) != m_overlappingActors.end();
    }

    void Collider::SetOverlapping(uint32 actorId, bool overlapping)
    {
        const auto it = std::ranges::find(m_overlappingActors, actorId);
        if (overlapping)
        {
            if (it == m_overlappingActors.end())
            {
                m_overlappingActors.push_back(actorId);
            }
        }
        else if (it != m_overlappingActors.end())
        {
            m_overlappingActors.erase(it);
        }
    }

    bool Collider::OverlapsCapsule(const Matrix& /*world*/, const Phys::Capsule& /*capsule*/) const noexcept
    {
        NS_LOG_ERROR("{} は当たり判定内に入ったかの答えを持たない。偽を返す", ClassName());
        return false;
    }

    Matrix Collider::ShapeWorldMatrix(const Matrix& world,
                                       const Quaternion& localRotation,
                                       const Vector3& centerOffset) noexcept
    {
        return Matrix::CreateFromQuaternion(localRotation) * Matrix::Translate(centerOffset) * world;
    }

    void Collider::SyncAutomaticPhysics(const Matrix& world, Phys::PhysicsSystem& physics)
    {
        if (m_autoRegister)
        {
            SyncToPhysics(world, physics);
        }
    }

    void Collider::SyncToPhysics(const Matrix& world, Phys::PhysicsSystem& physics)
    {
        // トリガーは自機を押し戻さないので body を持たない
        if (m_isTrigger)
        {
            Unregister(physics);
            return;
        }

        // 置き直すたびに形を作り直し、broadphase も崩れるので、動かない当たりは置き直さない
        if (m_synced && !m_shapeChanged && world == m_syncedWorld)
        {
            return;
        }

        const JPH::BodyID body = SyncBody(physics, m_bodyId, world);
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
}
