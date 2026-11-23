#include "NSlib/CoreObject/IGet/IGetCollision.h"
#include "NSlib/Core/Assert.h"

#include "NSlib/CoreObject/ClassObjs/Collider.h"
#include "NSlib/Phys/PhysicsSystem.h"

namespace NS
{
    bool RaycastCollision(const IGetCollision* user,
                          const Vector3& origin,
                          const Vector3& direction,
                          float maxDistance,
                          float& outDistance)
    {
        NS_ASSERT(Scene, user != nullptr, "窓口の関数に null の user を渡している");
        const Phys::PhysicsSystem* physics = user->GetPhysicsSystem();
        return physics != nullptr && physics->Raycast(origin, direction, maxDistance, outDistance);
    }

    bool RaycastCollision(const IGetCollision* user,
                          const Vector3& origin,
                          const Vector3& direction,
                          float maxDistance,
                          float& outDistance,
                          Vector3& outNormal,
                          JPH::BodyID ignoredBody)
    {
        NS_ASSERT(Scene, user != nullptr, "窓口の関数に null の user を渡している");
        const Phys::PhysicsSystem* physics = user->GetPhysicsSystem();
        return physics != nullptr &&
               physics->Raycast(origin, direction, maxDistance, outDistance, outNormal, ignoredBody);
    }

    bool OverlapsCapsuleCollision(const IGetCollision* user, const Phys::Capsule& capsule)
    {
        NS_ASSERT(Scene, user != nullptr, "窓口の関数に null の user を渡している");
        const Phys::PhysicsSystem* physics = user->GetPhysicsSystem();
        return physics != nullptr && physics->OverlapsCapsule(capsule);
    }

    bool CastCapsuleCollision(const IGetCollision* user,
                              const Phys::Capsule& capsule,
                              const Vector3& direction,
                              float maxDistance,
                              float minFacing,
                              Phys::CapsuleCastHit& outHit)
    {
        NS_ASSERT(Scene, user != nullptr, "窓口の関数に null の user を渡している");
        const Phys::PhysicsSystem* physics = user->GetPhysicsSystem();
        return physics != nullptr && physics->CastCapsule(capsule, direction, maxDistance, minFacing, outHit);
    }

    void InitCollision(const IGetCollision* user, Collider* collider, const Matrix& world)
    {
        NS_ASSERT(Scene, user != nullptr, "窓口の関数に null の user を渡している");
        NS_ASSERT(Scene, collider != nullptr, "InitCollision: 当たりが null");
        collider->SyncToPhysics(world, user);
        collider->RemoveFromPhysics(user);
    }

    void EnableCollision(const IGetCollision* user, Collider* collider, const Matrix& world)
    {
        NS_ASSERT(Scene, user != nullptr, "窓口の関数に null の user を渡している");
        NS_ASSERT(Scene, collider != nullptr, "EnableCollision: 当たりが null");
        collider->ReturnToPhysics(world, user);
    }

    void DisableCollision(const IGetCollision* user, Collider* collider)
    {
        NS_ASSERT(Scene, user != nullptr, "窓口の関数に null の user を渡している");
        NS_ASSERT(Scene, collider != nullptr, "DisableCollision: 当たりが null");
        collider->RemoveFromPhysics(user);
    }

    void EndCollision(const IGetCollision* user, Collider* collider)
    {
        NS_ASSERT(Scene, user != nullptr, "窓口の関数に null の user を渡している");
        NS_ASSERT(Scene, collider != nullptr, "EndCollision: 当たりが null");
        collider->Unregister(user);
    }
} // namespace NS
