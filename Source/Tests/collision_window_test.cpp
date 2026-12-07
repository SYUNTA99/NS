#include "NSlib/Core/OBB.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/SphereCollider.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/Phys/PhysicsSystem.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

namespace
{
    // 動く体の当たりと置く当たりを 1 つずつ持つ SceneActor
    class CollisionProbeActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_BEGIN(CollisionProbeActor, NS::SceneActor)
        NS_SUBOBJ(charaCtrl, "CharaCtrl")
        NS_SUBOBJ(sphere, "Sphere")
        NS_REFLECT_END()

        std::unique_ptr<NS::CharaCtrl> charaCtrl;
        std::unique_ptr<NS::SphereCollider> sphere;

    protected:
        void OnInit() override
        {
            NS::Phys::PhysicsSystem* physics = nullptr;
            if (NS::Scene* scene = OwningScene())
            {
                physics = &scene->Physics();
            }
            CreateSubObj(charaCtrl, physics, &Transform());
            CreateSubObj(sphere)->SetCollisionEnabled(false);
        }
    };

    bool HitsDownFrom(const NS::Scene& scene, const NS::Vector3& from)
    {
        float distance = 0.0f;
        return scene.Physics().Raycast(from, -NS::Vector3::UnitY, 4.0f, distance);
    }
}

NS_CLASS(CollisionProbeActor)

// 45 度回した箱の角の外接箱には入るが、本当の形には入らない所を見分ける
TEST(CollisionWindow, CapsuleOverlapUsesTheRealShapeOfATurnedBox)
{
    NS::Scene scene;
    const NS::Quaternion turn = NS::Quaternion::CreateFromAxisAngle(NS::Vector3{0.0f, 1.0f, 0.0f}, NS::PI / 4.0f);
    scene.Physics().AddBox(NS::MakeOBB(NS::Vector3{0.0f, 0.0f, 0.0f}, turn, NS::Vector3{1.0f, 1.0f, 1.0f}),
                           NS::Phys::TERRAIN_OBJECT_LAYER);
    (void)SpawnFromActorFile<CollisionProbeActor>(scene, "CollisionProbeActor");
    // 外接箱の角の近くは、回した箱の面から 1 m ほど離れている
    const NS::Phys::Capsule nearTheBoundsCorner{.center = NS::Vector3{1.2f, 0.0f, 1.2f}, .halfHeight = 0.2f, .radius = 0.2f};
    const NS::Phys::Capsule acrossTheFace{.center = NS::Vector3{1.3f, 0.0f, 0.0f}, .halfHeight = 0.2f, .radius = 0.2f};
    EXPECT_FALSE(scene.Physics().OverlapsCapsule(nearTheBoundsCorner));
    EXPECT_TRUE(scene.Physics().OverlapsCapsule(acrossTheFace));
}

TEST(CollisionWindow, CapsuleCastFindsTheFacingWallAndSkipsTheFloorItTouches)
{
    NS::Scene scene;
    scene.Physics().AddBox(NS::MakeOBB(NS::Vector3{0.0f, 0.0f, 6.0f}, NS::Quaternion::Identity, NS::Vector3{3.0f, 3.0f, 1.0f}),
                           NS::Phys::TERRAIN_OBJECT_LAYER);
    scene.Physics().AddBox(NS::MakeOBB(NS::Vector3{0.0f, -1.4f, 0.0f}, NS::Quaternion::Identity, NS::Vector3{8.0f, 1.0f, 8.0f}),
                           NS::Phys::TERRAIN_OBJECT_LAYER);
    (void)SpawnFromActorFile<CollisionProbeActor>(scene, "CollisionProbeActor");
    const NS::Phys::Capsule ball{.center = NS::Vector3{0.0f, 0.0f, 0.0f}, .halfHeight = 0.0f, .radius = 0.4f};

    NS::Phys::CapsuleCastHit hit{};
    ASSERT_TRUE(scene.Physics().CastCapsule(ball, NS::Vector3{0.0f, 0.0f, 1.0f}, 10.0f, 0.1f, hit));
    EXPECT_NEAR(hit.distance, 4.6f, 1.0e-3f);
    EXPECT_NEAR(hit.normal.z, -1.0f, 1.0e-3f);
    EXPECT_NEAR(hit.point.z, 5.0f, 1.0e-3f);

    NS::Phys::CapsuleCastHit untouched{.distance = 7.0f};
    EXPECT_FALSE(scene.Physics().CastCapsule(ball, NS::Vector3{0.0f, 0.0f, 1.0f}, 3.0f, 0.1f, untouched));
    EXPECT_FLOAT_EQ(untouched.distance, 7.0f);
}

TEST(CollisionWindow, CapsuleCastAtABoxEdgeReturnsAFaceNormalLikeTheMovingBody)
{
    NS::Scene scene;
    // 柱の左の面は x = 0.4、手前の面は z = 3
    scene.Physics().AddBox(NS::MakeOBB(NS::Vector3{1.4f, 0.0f, 4.0f}, NS::Quaternion::Identity, NS::Vector3{1.0f, 3.0f, 1.0f}),
                           NS::Phys::TERRAIN_OBJECT_LAYER);
    (void)SpawnFromActorFile<CollisionProbeActor>(scene, "CollisionProbeActor");
    const NS::Phys::Capsule ball{.center = NS::Vector3{0.0f, 0.0f, 0.0f}, .halfHeight = 0.0f, .radius = 0.65f};

    NS::Phys::CapsuleCastHit hit{};
    ASSERT_TRUE(scene.Physics().CastCapsule(ball, NS::Vector3{0.0f, 0.0f, 1.0f}, 10.0f, -1.0f, hit));
    EXPECT_NEAR(hit.normal.y, 0.0f, 1.0e-3f);
    EXPECT_NEAR(std::max(std::abs(hit.normal.x), std::abs(hit.normal.z)), 1.0f, 1.0e-3f) << "面の法線は軸にそろう";
}

TEST(CollisionWindow, CharaCtrlAnswersWithItsOwnersPhysicsSystem)
{
    NS::CharaCtrl bare{nullptr, nullptr};
    EXPECT_EQ(bare.GetPhysicsSystem(), nullptr);

    const std::unique_ptr<CollisionProbeActor> looseOwned = NS::CreateActor<CollisionProbeActor>();
    CollisionProbeActor& loose = *looseOwned;
    EXPECT_EQ(loose.charaCtrl->GetPhysicsSystem(), nullptr);

    NS::Scene scene;
    CollisionProbeActor* placed = SpawnFromActorFile<CollisionProbeActor>(scene, "CollisionProbeActor");
    EXPECT_EQ(placed->charaCtrl->GetPhysicsSystem(), &scene.Physics());
}

TEST(CollisionWindow, DisabledColliderKeepsItsShapeWithoutJoiningPhysics)
{
    NS::Scene scene;
    CollisionProbeActor* placed = SpawnFromActorFile<CollisionProbeActor>(scene, "CollisionProbeActor");
    const NS::Vector3 above{0.0f, 2.0f, 0.0f};
    const auto world = placed->Transform().WorldMatrix();
    const NS::Phys::Capsule probe{.center = NS::Vector3{0.0f, 0.0f, 0.0f}, .halfHeight = 0.0f, .radius = 0.2f};
    EXPECT_TRUE(placed->sphere->OverlapsCapsule(world, probe));
    placed->sphere->SyncToPhysics(world, scene.Physics());
    placed->sphere->ReturnToPhysics(world, scene.Physics());
    EXPECT_TRUE(placed->sphere->BodyId().IsInvalid());
    EXPECT_FALSE(HitsDownFrom(scene, above));
    placed->sphere->SetCollisionEnabled(true);
    const JPH::BodyID body = placed->sphere->BodyId();
    EXPECT_FALSE(body.IsInvalid());
    EXPECT_TRUE(HitsDownFrom(scene, above));

    // 外しても body は壊さず、戻すと同じ body が当たる
    placed->sphere->RemoveFromPhysics(scene.Physics());
    EXPECT_EQ(placed->sphere->BodyId(), body);
    EXPECT_FALSE(HitsDownFrom(scene, above));
    placed->sphere->ReturnToPhysics(world, scene.Physics());
    EXPECT_EQ(placed->sphere->BodyId(), body);
    EXPECT_TRUE(HitsDownFrom(scene, above));
}

TEST(CollisionWindow, RemovingTheActorRemovesAnEnabledBody)
{
    NS::Scene scene;
    CollisionProbeActor* placed = SpawnFromActorFile<CollisionProbeActor>(scene, "CollisionProbeActor");
    const NS::Vector3 above{0.0f, 2.0f, 0.0f};
    placed->sphere->SetCollisionEnabled(true);
    ASSERT_TRUE(HitsDownFrom(scene, above));

    scene.RemoveActor(placed->Id());
    EXPECT_FALSE(HitsDownFrom(scene, above));
}
