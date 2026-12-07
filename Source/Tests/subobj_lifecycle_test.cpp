#include "Game/Camera/FollowCameraActor.h"
#include "Game/Stage/GoalActor.h"
#include "Game/Player/ReboundPreview.h"
#include "Game/Player/PlayerActor.h"
#include "NSlib/CoreObject/Actors/LightActor.h"
#include "NSlib/CoreObject/SubObjs/DirectionalLight.h"
#include "NSlib/CoreObject/Actors/MapPartsActor.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/SubObjs/SphereCollider.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"
#include "NSlib/Phys/PhysicsSystem.h"
#include "TestActorFile.h"
#include "TestRegistrations.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <memory>
#include <utility>

class ExtraModelActor final : public NS::SceneActor
{
public:
    NS_REFLECT_BEGIN(ExtraModelActor, NS::SceneActor)
    NS_SUBOBJ(m_extraModel, "ExtraModel")
    NS_REFLECT_END()

protected:
    void OnInit() override
    {
        CreateSubObj(m_model);
        CreateSubObj(m_extraModel);
    }

private:
    std::unique_ptr<NS::Model> m_extraModel;
};
NS_CLASS(ExtraModelActor)

class ExtraColliderActor final : public NS::SceneActor
{
public:
    NS_REFLECT_BEGIN(ExtraColliderActor, NS::SceneActor)
    NS_SUBOBJ(extraCollider, "ExtraCollider")
    NS_REFLECT_END()

    std::unique_ptr<NS::SphereCollider> extraCollider;

protected:
    void OnInit() override
    {
        CreateSubObj<NS::Collider, NS::SphereCollider>(m_collider);
        CreateSubObj(extraCollider)->SetCenterOffset(NS::Vector3{4.0f, 0.0f, 0.0f});
    }
};
NS_CLASS(ExtraColliderActor)

namespace
{
    struct EnabledRegistrations
    {
        std::size_t renderables = 0;
        std::size_t lights = 0;
        std::size_t cameras = 0;
        NS::uint bodies = 0;

        bool operator==(const EnabledRegistrations&) const = default;
    };

    EnabledRegistrations Count(NS::Scene& scene)
    {
        // 世界を止めた 1 フレームで当たりを今の姿へ揃えてから数える
        scene.SetSimulationEnabled(false);
        scene.OnUpdate();
        return EnabledRegistrations{scene.GetSceneRenderer()->EnabledModelCount() + scene.GetSceneRenderer()->EnabledShadowCount(),
                             scene.GetSceneRenderer()->EnabledLightCount(),
                             scene.GetCameraManager()->EnabledVirtualCameraCount(),
                             scene.Physics().AttachedBodyCount()};
    }

    EnabledRegistrations RegisteredWhileAppeared(NS::Scene& scene, NS::SceneActor* actor)
    {
        NS_ASSERT(actor != nullptr, "アクターが無い");
        const EnabledRegistrations appeared = Count(scene);
        actor->Disappear();
        const EnabledRegistrations disappeared = Count(scene);
        actor->Appear();
        EXPECT_EQ(Count(scene), appeared);
        actor->Disappear();
        EXPECT_EQ(Count(scene), disappeared);
        return EnabledRegistrations{appeared.renderables - disappeared.renderables,
                             appeared.lights - disappeared.lights,
                             appeared.cameras - disappeared.cameras,
                             appeared.bodies - disappeared.bodies};
    }
}

TEST(SubObjLifecycle, BaseFramePartsRegisterOnlyWhileAppeared)
{
    NS::Scene scene;
    NS::MapPartsActor* parts = SpawnFromActorFile<NS::MapPartsActor>(scene, "MapPartsActor");
    GoalActor* goal = SpawnFromActorFile<GoalActor>(scene, "GoalActor");
    EXPECT_EQ(RegisteredWhileAppeared(scene, parts), (EnabledRegistrations{.renderables = 1, .bodies = 1}));
    EXPECT_EQ(RegisteredWhileAppeared(scene, goal), EnabledRegistrations{.renderables = 1});

    const std::size_t models = scene.GetSceneRenderer()->ModelCount();
    const NS::uint bodies = scene.Physics().BodyCount();
    ASSERT_GT(models, 0u);
    ASSERT_GT(bodies, 0u);
    scene.RemoveActor(parts->Id());
    EXPECT_EQ(scene.GetSceneRenderer()->ModelCount(), models - 1u);
    EXPECT_EQ(scene.Physics().BodyCount(), bodies - 1u);
}

TEST(SubObjLifecycle, ModelOwnedByDerivedActorUsesTheSameSceneLifecycle)
{
    const ScopedActorFile file{"ExtraModelActor", CodeValuesActorFile("ExtraModelActor")};
    NS::Scene scene;
    auto* actor = SpawnFromActorFile<ExtraModelActor>(scene, "ExtraModelActor");
    ASSERT_NE(actor, nullptr);

    const NS::SceneRenderer* renderer = scene.GetSceneRenderer();
    EXPECT_EQ(renderer->ModelCount(), 2u);
    EXPECT_EQ(RegisteredWhileAppeared(scene, actor), EnabledRegistrations{.renderables = 2});
    EXPECT_EQ(renderer->ModelCount(), 2u);

    scene.RemoveActor(actor->Id());
    EXPECT_EQ(renderer->ModelCount(), 0u);
}

// 派生が作るサブオブジェクトも所有者が作る時に 1 回入れ、出し入れでは外さない

TEST(SubObjLifecycle, PlayerPartsRegisterOnlyWhileAppeared)
{
    NS::Scene scene;
    PlayerActor* player = SpawnFromActorFile<PlayerActor>(scene, "PlayerActor");
    EXPECT_EQ(RegisteredWhileAppeared(scene, player), EnabledRegistrations{.renderables = 2});
}

TEST(SubObjLifecycle, ColliderEnabledComesFromEachActorFileField)
{
    auto values = CodeValuesActorFile("ExtraColliderActor");
    NS::ActorJsonSubObjs(values)["Collider"].erase("当たり判定");
    NS::ActorJsonSubObjs(values)["ExtraCollider"]["当たり判定"] = false;
    const ScopedActorFile file{"ExtraColliderActor", std::move(values)};
    NS::Scene scene;
    const NS::uint bodies = scene.Physics().BodyCount();
    auto* actor = SpawnFromActorFile<ExtraColliderActor>(scene, "ExtraColliderActor");
    ASSERT_NE(actor, nullptr);
    ASSERT_NE(actor->GetCollider(), nullptr);
    EXPECT_TRUE(actor->GetCollider()->IsCollisionEnabled());
    EXPECT_FALSE(actor->extraCollider->IsCollisionEnabled());
    EXPECT_EQ(scene.Physics().BodyCount(), bodies + 1u);

    actor->extraCollider->SetCollisionEnabled(true);
    EXPECT_EQ(scene.Physics().BodyCount(), bodies + 2u);
    scene.SetSimulationEnabled(false);
    actor->Transform().SetPosition(NS::Vector3{10.0f, 0.0f, 0.0f});
    scene.OnUpdate();
    const auto hitsAt = [&scene](float x) {
        float distance = 0.0f;
        return scene.Physics().Raycast(NS::Vector3{x, 2.0f, 0.0f}, -NS::Vector3::UnitY, 4.0f, distance);
    };
    EXPECT_FALSE(hitsAt(4.0f));
    EXPECT_TRUE(hitsAt(10.0f));
    EXPECT_TRUE(hitsAt(14.0f));

    actor->GetCollider()->SetCollisionEnabled(false);
    EXPECT_FALSE(hitsAt(10.0f));
    EXPECT_EQ(scene.Physics().BodyCount(), bodies + 1u);
    actor->Disappear();
    EXPECT_FALSE(hitsAt(14.0f));
    actor->extraCollider->SetCollisionEnabled(false);
    actor->extraCollider->SetCollisionEnabled(true);
    EXPECT_FALSE(hitsAt(14.0f));
    actor->Appear();
    EXPECT_TRUE(hitsAt(14.0f));
    scene.RemoveActor(actor->Id());
    EXPECT_EQ(scene.Physics().BodyCount(), bodies);
}

TEST(SubObjLifecycle, LightStaysRegisteredAndIsSkippedWhileDisappeared)
{
    NS::Scene scene;
    NS::LightActor* light = SpawnFromActorFile<NS::LightActor>(scene, "LightActor");
    EXPECT_EQ(RegisteredWhileAppeared(scene, light), EnabledRegistrations{.lights = 1});
    EXPECT_EQ(scene.GetSceneRenderer()->LightCount(), 1u);

    // 消えている間はシーンの照明を書かず、出ると光の露出と向きで書く
    NS::Gfx::RenderSettings defaults{};
    defaults.exposure = 7.0f;
    EXPECT_FLOAT_EQ(scene.GetSceneRenderer()->ResolveSceneSettings(defaults).exposure, 7.0f);
    light->Appear();
    const NS::Gfx::RenderSettings lit = scene.GetSceneRenderer()->ResolveSceneSettings(defaults);
    EXPECT_FLOAT_EQ(lit.exposure, light->GetLight()->Exposure());
    const NS::Vector3 direction = light->GetLight()->Direction(light->Transform().WorldMatrix());
    EXPECT_NEAR(lit.lightDir.y, direction.y, 1.0e-5f);
}

TEST(SubObjLifecycle, FollowCameraStaysRegisteredAndIsSkippedWhileDisappeared)
{
    NS::Scene scene;
    FollowCameraActor* camera = SpawnFromActorFile<FollowCameraActor>(scene, "FollowCameraActor");
    const NS::CameraManager* cameras = scene.GetCameraManager();
    EXPECT_EQ(RegisteredWhileAppeared(scene, camera), EnabledRegistrations{.cameras = 1});
    EXPECT_EQ(cameras->VirtualCameraCount(), 1u);
    EXPECT_FALSE(cameras->ViewPose().has_value());
    camera->Appear();
    EXPECT_TRUE(cameras->ViewPose().has_value());
}
