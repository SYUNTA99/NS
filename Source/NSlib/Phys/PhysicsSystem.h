#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/Core/Sphere.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Phys/Capsule.h"
#include "NSlib/Phys/MeshShape.h"
#include "NSlib/Phys/Triangle.h"

#include <Jolt/Jolt.h>

#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <span>

namespace NS
{
    namespace Phys
    {
        inline constexpr JPH::ObjectLayer k_TerrainObjectLayer = 0;
        inline constexpr uint k_ObjectLayerCount = 1;

        constexpr JPH::BroadPhaseLayer BroadPhaseLayerFromObjectLayer(JPH::ObjectLayer layer) noexcept
        {
            return JPH::BroadPhaseLayer{static_cast<JPH::BroadPhaseLayer::Type>(layer)};
        }

        inline constexpr uint k_BroadPhaseLayerCount = k_ObjectLayerCount;

        inline constexpr Vector3 k_GravityDirection{0.0f, -1.0f, 0.0f};

        //! 速度を重力の向きへ strength × dt だけ加速する
        inline void AddGravity(Vector3& velocity, float strength, float dt) noexcept
        {
            if (!std::isfinite(strength) || !std::isfinite(dt) || !IsPositive(dt))
            {
                return;
            }
            velocity += k_GravityDirection * (strength * dt);
        }

        //! Jolt の物理世界
        class PhysicsSystem : public NonCopyable
        {
        public:
            PhysicsSystem();
            ~PhysicsSystem();

            [[nodiscard]] uint BodyCount() const noexcept;
            [[nodiscard]] uint AttachedBodyCount() const;

            JPH::BodyID AddBox(const OBB& box, JPH::ObjectLayer layer);
            JPH::BodyID SyncBox(JPH::BodyID id, const OBB& box, JPH::ObjectLayer layer);
            JPH::BodyID AddSphere(const Sphere& sphere, JPH::ObjectLayer layer);
            JPH::BodyID SyncSphere(JPH::BodyID id, const Sphere& sphere, JPH::ObjectLayer layer);
            JPH::BodyID AddCapsule(const Capsule& capsule, JPH::ObjectLayer layer);
            JPH::BodyID SyncCapsule(JPH::BodyID id, const Capsule& capsule, JPH::ObjectLayer layer);
            JPH::BodyID AddMesh(std::span<const Triangle> triangles, JPH::ObjectLayer layer);
            JPH::BodyID SyncMesh(JPH::BodyID id, std::span<const Triangle> triangles, JPH::ObjectLayer layer);
            JPH::BodyID SyncMeshShape(JPH::BodyID id,
                                      const MeshShape& collision,
                                      const Vector3& position,
                                      const Quaternion& rotation,
                                      const Vector3& scale,
                                      JPH::ObjectLayer layer);

            void OptimizeBroadPhase();

            void Update(float deltaTime);

            [[nodiscard]] bool Raycast(const Vector3& origin,
                                       const Vector3& direction,
                                       float maxDistance,
                                       float& outDistance) const;

            [[nodiscard]] bool Raycast(const Vector3& origin,
                                       const Vector3& direction,
                                       float maxDistance,
                                       float& outDistance,
                                       Vector3& outNormal,
                                       JPH::BodyID ignoredBody) const;

            [[nodiscard]] bool OverlapsCapsule(const Capsule& capsule) const;

            [[nodiscard]] bool CastCapsule(const Capsule& capsule,
                                           const Vector3& direction,
                                           float maxDistance,
                                           float minFacing,
                                           CapsuleCastHit& outHit) const;

            void RemoveBody(JPH::BodyID id);
            void DetachBody(JPH::BodyID id);
            void AttachBody(JPH::BodyID id);

        private:
            friend class JoltCharacter;

            JPH::BodyID SyncStatic(JPH::BodyID id,
                                   const JPH::ShapeRefC& shape,
                                   const Vector3& position,
                                   const Quaternion& rotation,
                                   JPH::ObjectLayer layer);

            class RuntimeInit
            {
            public:
                RuntimeInit();
            };

            class BPLayerInterface final : public JPH::BroadPhaseLayerInterface
            {
            public:
                [[nodiscard]] uint GetNumBroadPhaseLayers() const override;
                [[nodiscard]] JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override;
            };

            class ObjLayerPairFilter final : public JPH::ObjectLayerPairFilter
            {
            public:
                [[nodiscard]] bool ShouldCollide(JPH::ObjectLayer first, JPH::ObjectLayer second) const override;
            };

            class ObjVsBPLayerFilter final : public JPH::ObjectVsBroadPhaseLayerFilter
            {
            public:
                [[nodiscard]] bool ShouldCollide(JPH::ObjectLayer object,
                                                 JPH::BroadPhaseLayer broadPhase) const override;
            };

            RuntimeInit m_runtimeInitialization;
            BPLayerInterface m_broadPhaseLayerInterface;
            ObjLayerPairFilter m_objectLayerPairFilter;
            ObjVsBPLayerFilter m_objectVsBroadPhaseLayerFilter;
            JPH::TempAllocatorImpl m_tempAllocator;
            JPH::JobSystemSingleThreaded m_jobSystem;
            JPH::PhysicsSystem m_physicsSystem;
        };
    }
}
