#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/SubObjs/SceneSubObj.h"

#include <vector>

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
    class Collider : public SceneSubObj
    {
    public:
        [[nodiscard]] bool IsTrigger() const noexcept { return m_isTrigger; }
        void SetIsTrigger(bool isTrigger) noexcept;
        [[nodiscard]] bool AutoRegister() const noexcept { return m_autoRegister; }
        void SetAutoRegister(bool enabled) noexcept;

        [[nodiscard]] virtual bool OverlapsCapsule(const Matrix& world, const Phys::Capsule& capsule) const noexcept;

        [[nodiscard]] bool IsOverlapping(uint32 actorId) const noexcept;
        void SetOverlapping(uint32 actorId, bool overlapping);
        void ClearOverlaps() noexcept { m_overlappingActors.clear(); }
        //! isGone が真を返すアクターの ID を、オーバーラップリストから外す
        template <class Pred> void ForgetOverlapsIf(Pred isGone) { std::erase_if(m_overlappingActors, isGone); }

        void SyncAutomaticPhysics(const Matrix& world, Phys::PhysicsSystem& physics);
        void SyncToPhysics(const Matrix& world, Phys::PhysicsSystem& physics);

        [[nodiscard]] JPH::BodyID BodyId() const noexcept { return m_bodyId; }

        void RemoveFromPhysics(Phys::PhysicsSystem& physics);

        void ReturnToPhysics(const Matrix& world, Phys::PhysicsSystem& physics);

        void Unregister(Phys::PhysicsSystem& physics);

        NS_REFLECT_NONE(Collider, SceneSubObj)

    protected:
        [[nodiscard]] static Matrix ShapeWorldMatrix(const Matrix& world,
                                                     const Quaternion& localRotation,
                                                     const Vector3& centerOffset) noexcept;

        void MarkShapeChanged() noexcept { m_shapeChanged = true; }

    private:
        void OnSceneStart(Scene& scene, SceneActor& owner) override;
        void OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept override;
        void OnSceneDetach(Scene& scene, SceneActor& owner) noexcept override;

        [[nodiscard]] virtual JPH::BodyID SyncBody(Phys::PhysicsSystem& physics,
                                                   JPH::BodyID current,
                                                   const Matrix& world) = 0;

        JPH::BodyID m_bodyId;
        // 最後に入れた時の所有者の世界行列
        Matrix m_syncedWorld;
        bool m_synced = false;
        bool m_shapeChanged = false;
        bool m_isTrigger = false;
        bool m_autoRegister = true;
        SceneActor* m_owner = nullptr;
        std::vector<uint32> m_overlappingActors;
    };
}
