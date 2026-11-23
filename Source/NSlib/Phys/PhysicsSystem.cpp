#include "NSlib/Phys/PhysicsSystem.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/Core/Sphere.h"
#include "NSlib/Core/Types.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Phys/detail/JoltConversion.h"
#include "NSlib/Phys/ShapePart.h"
#include "NSlib/Phys/detail/JoltRuntime.h"

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Body/BodyLockInterface.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/ShapeCast.h>

namespace NS
{
    namespace Phys
    {
        namespace
        {
            constexpr uint k_MaxBodies = 4096;
            // body はどれも動かず、body どうしは当たらないので、接触の組と拘束は作られない
            constexpr uint k_MaxBodyPairs = 0;
            constexpr uint k_MaxContactConstraints = 0;
            constexpr uint k_MaxJobs = 1024;
            constexpr std::size_t k_TempAllocatorBytes = 10 * 1024 * 1024;
        } // namespace

        PhysicsSystem::RuntimeInit::RuntimeInit()
        {
            detail::InitJoltRuntime();
        }

        uint PhysicsSystem::BPLayerInterface::GetNumBroadPhaseLayers() const
        {
            return k_BroadPhaseLayerCount;
        }

        JPH::BroadPhaseLayer PhysicsSystem::BPLayerInterface::GetBroadPhaseLayer(JPH::ObjectLayer layer) const
        {
            JPH_ASSERT(layer < k_ObjectLayerCount);
            return BroadPhaseLayerFromObjectLayer(layer);
        }

        bool PhysicsSystem::ObjLayerPairFilter::ShouldCollide(JPH::ObjectLayer first, JPH::ObjectLayer second) const
        {
            // body どうしの当たりは剛体を進める時だけに使われる。光線・バウンディングボックスの問い合わせと自機の掃引は、この判定を見ない
            (void)first;
            (void)second;
            return false;
        }

        bool PhysicsSystem::ObjVsBPLayerFilter::ShouldCollide(JPH::ObjectLayer object,
                                                             JPH::BroadPhaseLayer broadPhase) const
        {
            return ObjLayerPairFilter{}.ShouldCollide(object, static_cast<JPH::ObjectLayer>(broadPhase.GetValue()));
        }

        PhysicsSystem::PhysicsSystem() : m_tempAllocator(k_TempAllocatorBytes), m_jobSystem(k_MaxJobs)
        {
            m_physicsSystem.Init(k_MaxBodies,
                                 0,
                                 k_MaxBodyPairs,
                                 k_MaxContactConstraints,
                                 m_broadPhaseLayerInterface,
                                 m_objectVsBroadPhaseLayerFilter,
                                 m_objectLayerPairFilter);
        }

        PhysicsSystem::~PhysicsSystem() = default;

        uint PhysicsSystem::BodyCount() const noexcept { return m_physicsSystem.GetNumBodies(); }

        uint PhysicsSystem::AttachedBodyCount() const
        {
            JPH::BodyIDVector ids;
            m_physicsSystem.GetBodies(ids);
            const JPH::BodyInterface& bodies = m_physicsSystem.GetBodyInterface();
            uint count = 0;
            for (const JPH::BodyID id : ids)
            {
                if (bodies.IsAdded(id))
                {
                    ++count;
                }
            }
            return count;
        }

        JPH::BodyID PhysicsSystem::SyncStatic(JPH::BodyID id,
                                             const JPH::ShapeRefC& shape,
                                             const Vector3& position,
                                             const Quaternion& rotation,
                                             JPH::ObjectLayer layer)
        {
            if (shape == nullptr)
            {
                return JPH::BodyID{};
            }

            if (id.IsInvalid())
            {
                const JPH::BodyCreationSettings settings{
                    shape, ToJolt(position), ToJolt(rotation), JPH::EMotionType::Static, layer};
                return m_physicsSystem.GetBodyInterface().CreateAndAddBody(settings, JPH::EActivation::DontActivate);
            }

            JPH::BodyInterface& bodies = m_physicsSystem.GetBodyInterface();
            bodies.SetShape(id, shape, false, JPH::EActivation::DontActivate);
            bodies.SetPositionAndRotationWhenChanged(
                id, ToJolt(position), ToJolt(rotation), JPH::EActivation::DontActivate);
            bodies.SetObjectLayer(id, layer);

            return id;
        }

        JPH::BodyID PhysicsSystem::AddBox(const OBB& box, JPH::ObjectLayer layer)
        {
            return SyncBox(JPH::BodyID{}, box, layer);
        }

        JPH::BodyID PhysicsSystem::SyncBox(JPH::BodyID id, const OBB& box, JPH::ObjectLayer layer)
        {
            const ShapePart part = MakeBoxPart(box);
            return SyncStatic(id, part.shape, part.position, part.rotation, layer);
        }

        JPH::BodyID PhysicsSystem::AddSphere(const Sphere& sphere, JPH::ObjectLayer layer)
        {
            return SyncSphere(JPH::BodyID{}, sphere, layer);
        }

        JPH::BodyID PhysicsSystem::SyncSphere(JPH::BodyID id, const Sphere& sphere, JPH::ObjectLayer layer)
        {
            const ShapePart part = MakeSpherePart(sphere);
            return SyncStatic(id, part.shape, part.position, part.rotation, layer);
        }

        JPH::BodyID PhysicsSystem::AddCapsule(const Capsule& capsule, JPH::ObjectLayer layer)
        {
            return SyncCapsule(JPH::BodyID{}, capsule, layer);
        }

        JPH::BodyID PhysicsSystem::SyncCapsule(JPH::BodyID id, const Capsule& capsule, JPH::ObjectLayer layer)
        {
            const ShapePart part = MakeCapsulePart(capsule);
            return SyncStatic(id, part.shape, part.position, part.rotation, layer);
        }

        JPH::BodyID PhysicsSystem::AddMesh(std::span<const Triangle> triangles, JPH::ObjectLayer layer)
        {
            return SyncMesh(JPH::BodyID{}, triangles, layer);
        }

        JPH::BodyID PhysicsSystem::SyncMesh(JPH::BodyID id, std::span<const Triangle> triangles, JPH::ObjectLayer layer)
        {
            return SyncStatic(
                id, CreateMeshShape(triangles), Vector3{0.0f, 0.0f, 0.0f}, Quaternion::Identity, layer);
        }

        JPH::BodyID PhysicsSystem::SyncMeshShape(JPH::BodyID id,
                                                const MeshShape& collision,
                                                const Vector3& position,
                                                const Quaternion& rotation,
                                                const Vector3& scale,
                                                JPH::ObjectLayer layer)
        {
            if (collision.shape == nullptr)
            {
                return JPH::BodyID{};
            }

            // 拡縮が 1 なら ScaleShape は共有の形そのものを返す
            return SyncStatic(id, ShapeOrNull(collision.shape->ScaleShape(ToJolt(scale))), position, rotation, layer);
        }

        void PhysicsSystem::OptimizeBroadPhase()
        {
            m_physicsSystem.OptimizeBroadPhase();
        }

        void PhysicsSystem::Update(float deltaTime)
        {
            // 動いている体が無いので、Jolt はシミュレーションを飛ばして broadphase の木だけを組み直す
            m_physicsSystem.Update(deltaTime, 1, &m_tempAllocator, &m_jobSystem);
        }

        void PhysicsSystem::RemoveBody(JPH::BodyID id)
        {
            if (id.IsInvalid())
            {
                return;
            }

            JPH::BodyInterface& bodies = m_physicsSystem.GetBodyInterface();
            // 外してある body を Jolt の RemoveBody へ渡すと、入っていない物を外す事になり止まる
            if (bodies.IsAdded(id))
            {
                bodies.RemoveBody(id);
            }
            bodies.DestroyBody(id);
        }

        void PhysicsSystem::DetachBody(JPH::BodyID id)
        {
            if (id.IsInvalid())
            {
                return;
            }

            JPH::BodyInterface& bodies = m_physicsSystem.GetBodyInterface();
            if (bodies.IsAdded(id))
            {
                bodies.RemoveBody(id);
            }
        }

        void PhysicsSystem::AttachBody(JPH::BodyID id)
        {
            if (id.IsInvalid())
            {
                return;
            }

            JPH::BodyInterface& bodies = m_physicsSystem.GetBodyInterface();
            if (!bodies.IsAdded(id))
            {
                bodies.AddBody(id, JPH::EActivation::DontActivate);
            }
        }

        bool PhysicsSystem::Raycast(const Vector3& origin,
                                   const Vector3& direction,
                                   float maxDistance,
                                   float& outDistance) const
        {
            const float directionLength = direction.Length();
            if (!IsPositiveFinite(maxDistance) || !IsPositiveFinite(directionLength) || !IsFinite(origin))
            {
                return false;
            }
            const JPH::RRayCast ray{ToJolt(origin), ToJolt(direction * (maxDistance / directionLength))};
            JPH::RayCastResult hit;
            if (!m_physicsSystem.GetNarrowPhaseQuery().CastRay(ray, hit))
            {
                return false;
            }
            outDistance = hit.mFraction * maxDistance;
            return true;
        }

        bool PhysicsSystem::Raycast(const Vector3& origin,
                                   const Vector3& direction,
                                   float maxDistance,
                                   float& outDistance,
                                   Vector3& outNormal,
                                   JPH::BodyID ignoredBody) const
        {
            const float directionLength = direction.Length();
            if (!IsPositiveFinite(maxDistance) || !IsPositiveFinite(directionLength) || !IsFinite(origin))
            {
                return false;
            }

            const JPH::RRayCast ray{ToJolt(origin), ToJolt(direction * (maxDistance / directionLength))};
            JPH::RayCastResult hit;
            const JPH::IgnoreSingleBodyFilter filter{ignoredBody};
            if (!m_physicsSystem.GetNarrowPhaseQuery().CastRay(ray, hit, {}, {}, filter))
            {
                return false;
            }

            const JPH::BodyLockRead lock{m_physicsSystem.GetBodyLockInterface(), hit.mBodyID};
            if (!lock.Succeeded())
            {
                return false;
            }

            outDistance = hit.mFraction * maxDistance;
            outNormal =
                FromJolt(lock.GetBody().GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, ray.GetPointOnRay(hit.mFraction)));
            return true;
        }

        bool PhysicsSystem::OverlapsCapsule(const Capsule& capsule) const
        {
            const ShapePart part = MakeCapsulePart(capsule);
            if (part.shape == nullptr)
            {
                return false;
            }
            const JPH::RMat44 transform = JPH::RMat44::sRotationTranslation(ToJolt(part.rotation), ToJolt(part.position));
            JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> collector;
            m_physicsSystem.GetNarrowPhaseQuery().CollideShape(
                part.shape, JPH::Vec3::sOne(), transform, JPH::CollideShapeSettings{}, JPH::RVec3::sZero(), collector);
            return collector.HadHit();
        }

        bool PhysicsSystem::CastCapsule(const Capsule& capsule,
                                       const Vector3& direction,
                                       float maxDistance,
                                       float minFacing,
                                       CapsuleCastHit& outHit) const
        {
            const float directionLength = direction.Length();
            if (!IsPositiveFinite(maxDistance) || !IsPositiveFinite(directionLength) || !IsFinite(capsule.center) ||
                !std::isfinite(minFacing))
            {
                return false;
            }
            const ShapePart part = MakeCapsulePart(capsule);
            if (part.shape == nullptr)
            {
                return false;
            }
            const Vector3 unit = direction / directionLength;
            const JPH::RMat44 start = JPH::RMat44::sRotationTranslation(ToJolt(part.rotation), ToJolt(part.position));
            const JPH::RShapeCast cast{part.shape, JPH::Vec3::sOne(), start, ToJolt(unit * maxDistance)};

            // 進む向きに向かい合う面のうち、一番手前の物だけを残す。Jolt の ClosestHit は向きを見ないので、
            // 投げる前から触れている床が距離 0 で勝ち、奥の壁を隠す
            class FacingHitCollector final : public JPH::CastShapeCollector
            {
            public:
                FacingHitCollector(JPH::Vec3 unitDirection, float facing) noexcept
                    : m_direction(unitDirection), m_minFacing(facing)
                {
                }

                void AddHit(const JPH::ShapeCastResult& result) override
                {
                    if (result.mFraction >= GetEarlyOutFraction())
                    {
                        return;
                    }
                    const JPH::Vec3 normal = SurfaceNormal(result);
                    if (-m_direction.Dot(normal) < m_minFacing)
                    {
                        return;
                    }
                    m_hit = result;
                    m_normal = normal;
                    m_hasHit = true;
                    UpdateEarlyOutFraction(result.mFraction);
                }

                JPH::ShapeCastResult m_hit;
                JPH::Vec3 m_normal = JPH::Vec3::sZero();
                bool m_hasHit = false;

            private:
                // 動く体 (JoltCharacter が使う CharacterVirtual) が接触の面として読む法線と同じ規則で決める。
                // 接触の法線 (当たった点から形の中心への向き) のままだと、角や縁で動く体と別の面の法線になる
                [[nodiscard]] JPH::Vec3 SurfaceNormal(const JPH::ShapeCastResult& result) const
                {
                    // 押し出す軸は当たった相手へ向くので、相手の面の外向きはその逆
                    const JPH::Vec3 contact = -result.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero());
                    const JPH::TransformedShape* body = GetContext();
                    if (body == nullptr)
                    {
                        return contact;
                    }
                    JPH::Vec3 surface = body->GetWorldSpaceSurfaceNormal(result.mSubShapeID2, result.mContactPointOn2);
                    // 裏の面に当たった時は返す。CharacterVirtual と同じく、1° までの差は裏と見なさない
                    if (contact.Dot(surface) < -std::sin(DegreesToRadians(1.0f)))
                    {
                        surface = -surface;
                    }
                    const JPH::Vec3 up = -ToJolt(k_GravityDirection);
                    if (contact.Dot(up) > surface.Dot(up))
                    {
                        return contact;
                    }
                    return surface;
                }

                JPH::Vec3 m_direction;
                float m_minFacing;
            };

            FacingHitCollector collector{ToJolt(unit), minFacing};
            m_physicsSystem.GetNarrowPhaseQuery().CastShape(cast, JPH::ShapeCastSettings{}, JPH::RVec3::sZero(), collector);
            if (!collector.m_hasHit)
            {
                return false;
            }
            outHit.distance = collector.m_hit.mFraction * maxDistance;
            outHit.point = FromJolt(collector.m_hit.mContactPointOn2);
            outHit.normal = FromJolt(collector.m_normal);
            return true;
        }
    } // namespace Phys
} // namespace NS
