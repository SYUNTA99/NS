#include "Editor/EditorActors.h"
#include "Game/Level/DeathZoneActor.h"
#include "Game/Level/GoalActor.h"
#include "Game/Level/SensorKinds.h"
#include "Game/PlayerActor.h"
#include "NSlib/CoreObject/ClassObjs/Body.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/ClassObjs/SphereCollider.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "TestLogCapture.h"
#include "Tests/TestSceneSetup.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <limits>

// 動く体の形 (半径・半分の高さ) は CharaCtrl が自分の欄に持つ。速度と接地の Body は寸法を持たない

namespace
{
    // PlayerActor を 1 体だけ置いた場面を読む。parts は個体の上書き
    void LoadPlayerScene(NS::Scene& scene, const nlohmann::json& parts)
    {
        nlohmann::json doc = NS::MakeSceneJson();
        nlohmann::json entry = NS::MakeActorJson();
        NS::SetActorJsonFile(entry, "PlayerActor");
        NS::SetActorJsonId(entry, 1);
        entry["classObjs"] = parts;
        NS::SceneJsonActors(doc).push_back(std::move(entry));
        scene.ResetFromJson(doc);
    }

    const NS::CharaCtrl* PlayerCharaCtrl(NS::Scene& scene)
    {
        const PlayerActor* player = static_cast<const PlayerActor*>(scene.Actors().FindByActorId(1));
        if (player == nullptr)
        {
            return nullptr;
        }
        return &player->CharaCtrl();
    }

    // 球の当たりを持ち、体のセンサー "Body" はその球を毎回映す
    class FollowSphereActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(FollowSphereActor, NS::SceneActor)

    protected:
        void OnInit() override
        {
            CreateClassObj(m_hitSensors);
            (void)m_hitSensors->AddFollow(
                this, "Body", GL::Level::SensorKind::Area, [this](const NS::Matrix& rootWorld) {
                    const NS::SphereCollider* sphere = NS::Cast<NS::SphereCollider>(ColliderClassObj());
                    const NS::Sphere world = sphere->WorldSphere(rootWorld);
                    return NS::SensorVolume::Sphere(world.center, world.radius);
                });
            CreateClassObj<NS::Collider, NS::SphereCollider>(m_collider);
        }
    };
} // namespace

NS_CLASS(FollowSphereActor)

TEST(CharaCtrlShape, AnswersFromItsOwnFieldsWithoutOwner)
{
    // 持ち主も OnStart も無い当たりでも、既定と書いた値をそのまま返す
    NS::CharaCtrl charaCtrl{nullptr, nullptr};
    EXPECT_FLOAT_EQ(charaCtrl.CapsuleRadius(), 0.4f);
    EXPECT_FLOAT_EQ(charaCtrl.StandingHalfHeight(), 0.5f);
    EXPECT_EQ(charaCtrl.GetPhysicsSystem(), nullptr);

    EXPECT_EQ(NS::ApplyJsonFields(&charaCtrl, {{"半径", 0.3f}, {"半分の高さ", 0.7f}}), 0u);
    EXPECT_FLOAT_EQ(charaCtrl.CapsuleRadius(), 0.3f);
    EXPECT_FLOAT_EQ(charaCtrl.StandingHalfHeight(), 0.7f);
    EXPECT_FLOAT_EQ(charaCtrl.CapsuleHalfHeight(), 0.7f);
}

// 当たりの形は根を中心にした縦のカプセル。球にしている間は円柱の半分の高さが 0 になる
TEST(CharaCtrlShape, CapsuleAtPutsTheCurrentShapeAroundTheRoot)
{
    NS::CharaCtrl charaCtrl{nullptr, nullptr};
    ASSERT_EQ(NS::ApplyJsonFields(&charaCtrl, {{"半径", 0.3f}, {"半分の高さ", 0.7f}}), 0u);
    const NS::Vector3 root{1.0f, 2.0f, 3.0f};
    NS::Phys::Capsule capsule = charaCtrl.CapsuleAt(root);
    EXPECT_FLOAT_EQ(capsule.center.x, 1.0f);
    EXPECT_FLOAT_EQ(capsule.center.y, 2.0f);
    EXPECT_FLOAT_EQ(capsule.center.z, 3.0f);
    EXPECT_FLOAT_EQ(capsule.axis.x, 0.0f);
    EXPECT_FLOAT_EQ(capsule.axis.y, 1.0f);
    EXPECT_FLOAT_EQ(capsule.axis.z, 0.0f);
    EXPECT_FLOAT_EQ(capsule.halfHeight, 0.7f);
    EXPECT_FLOAT_EQ(capsule.radius, 0.3f);

    charaCtrl.SetSphereShape(true);
    capsule = charaCtrl.CapsuleAt(root);
    EXPECT_FLOAT_EQ(capsule.halfHeight, 0.0f);
    EXPECT_FLOAT_EQ(capsule.radius, 0.3f);
}

TEST(CharaCtrlShape, ShapeFieldsRejectNegativeAndNonFinite)
{
    // 半径は 0 以下を、半長は負を受けない。半長 0 は球で、半径 0 は形を作れない
    NS::CharaCtrl charaCtrl{nullptr, nullptr};
    const float radiusBefore = charaCtrl.CapsuleRadius();
    charaCtrl.SetCapsuleRadius(0.0f);
    EXPECT_FLOAT_EQ(charaCtrl.CapsuleRadius(), radiusBefore);
    charaCtrl.SetCapsuleRadius(-1.0f);
    charaCtrl.SetStandingHalfHeight(-1.0f);
    EXPECT_FLOAT_EQ(charaCtrl.CapsuleRadius(), radiusBefore);
    EXPECT_FLOAT_EQ(charaCtrl.StandingHalfHeight(), 0.0f);

    charaCtrl.SetCapsuleRadius(0.3f);
    charaCtrl.SetStandingHalfHeight(0.7f);
    charaCtrl.SetCapsuleRadius(std::numeric_limits<float>::quiet_NaN());
    charaCtrl.SetStandingHalfHeight(std::numeric_limits<float>::infinity());
    EXPECT_FLOAT_EQ(charaCtrl.CapsuleRadius(), 0.3f);
    EXPECT_FLOAT_EQ(charaCtrl.StandingHalfHeight(), 0.7f);
}

TEST(CharaCtrlShape, PlayerOwnsAFixedCharaCtrlPart)
{
    const std::unique_ptr<PlayerActor> playerOwned = NS::CreateActor<PlayerActor>();
    PlayerActor& player = *playerOwned;
    EXPECT_NE(NS::ClassObjFields(NS::Ed::MakePrototypeJson(&player), "CharaCtrl"), nullptr);
}

TEST(CharaCtrlShape, BodyHasNoShapeFields)
{
    // 寸法の正は CharaCtrl 1 つ。Movement に欄が残ると、同じ値の置き場が 2 つに割れる
    const std::unique_ptr<PlayerActor> playerOwned = NS::CreateActor<PlayerActor>();
    PlayerActor& player = *playerOwned;
    const NS::Object* movement = &player.Body();
    ASSERT_NE(movement->GetReflection(), nullptr);
    EXPECT_EQ(movement->GetReflection()->fieldCount, 0u);
}

TEST(CharaCtrlShape, PlayerActorFileShapeLandsOnCharaCtrl)
{
    NS::Scene scene;
    LoadPlayerScene(scene, nlohmann::json::object());
    const NS::CharaCtrl* charaCtrl = PlayerCharaCtrl(scene);
    ASSERT_NE(charaCtrl, nullptr);
    EXPECT_FLOAT_EQ(charaCtrl->CapsuleRadius(), 0.65f);
    EXPECT_FLOAT_EQ(charaCtrl->StandingHalfHeight(), 0.5f);
}

TEST(CharaCtrlShape, PlayerBodySensorFollowsARadiusEditWithoutRestart)
{
    // インスペクタで寸法を変えたその場で、体のセンサーは移動と同じ形を返す。開始し直しを待たない
    NS::Scene scene;
    LoadPlayerScene(scene, nlohmann::json::object());
    PlayerActor* player = static_cast<PlayerActor*>(scene.Actors().FindByActorId(1));
    ASSERT_NE(player, nullptr);
    ASSERT_EQ(NS::ApplyJsonFields(&player->CharaCtrl(), {{"半径", 0.8f}}), 0u);
    const NS::SensorVolume volume = player->HitSensorsClassObj()->Find("Body")->WorldVolume(player->TransformObj().WorldMatrix());
    EXPECT_FLOAT_EQ(volume.radius, 0.8f);
}

TEST(CharaCtrlShape, ScaledPlayerRootDoesNotScaleTheBodySensor)
{
    // 移動の当たりは根のスケールに依らない。範囲が照合する体も同じ寸法のまま
    NS::Scene scene;
    LoadPlayerScene(scene, nlohmann::json::object());
    PlayerActor* player = static_cast<PlayerActor*>(scene.Actors().FindByActorId(1));
    ASSERT_NE(player, nullptr);

    player->TransformObj().SetScale(NS::Vector3{1.2f, 1.2f, 1.2f});
    const NS::SensorVolume volume = player->HitSensorsClassObj()->Find("Body")->WorldVolume(player->TransformObj().WorldMatrix());
    const NS::Phys::Capsule capsule = player->CharaCtrl().CapsuleAt(player->TransformObj().Position());
    EXPECT_FLOAT_EQ(volume.radius, capsule.radius);
    EXPECT_FLOAT_EQ((volume.b - volume.a).Length(), capsule.halfHeight * 2.0f);
    EXPECT_FLOAT_EQ(volume.Center().y, player->TransformObj().Position().y);
}

TEST(CharaCtrlShape, FollowBodySensorFollowsACollisionRadiusEdit)
{
    // 当たりの球を映す体のセンサーは、球をその場で映す。配置の後に半径を変えても割れない
    NS::Scene scene;
    NS::SceneActor* placed = SpawnFromActorFile<FollowSphereActor>(scene, "FollowSphereActor");
    ASSERT_NE(placed, nullptr);
    placed->TransformObj().SetPosition(NS::Vector3{2.0f, 1.0f, 0.0f});
    NS::SphereCollider* collider = NS::Cast<NS::SphereCollider>(placed->ColliderClassObj());
    ASSERT_NE(collider, nullptr);

    ASSERT_EQ(NS::ApplyJsonFields(collider,
                                  {{"半径", 0.8f}, {"中心オフセット", {0.0f, 0.25f, 0.0f}}}),
              0u);
    const NS::Sphere sphere = collider->WorldSphere(placed->TransformObj().WorldMatrix());
    const NS::SensorVolume volume = placed->HitSensorsClassObj()->Find("Body")->WorldVolume(placed->TransformObj().WorldMatrix());
    EXPECT_FLOAT_EQ(sphere.radius, 0.8f);
    EXPECT_FLOAT_EQ(volume.radius, sphere.radius);
    EXPECT_FLOAT_EQ(volume.Center().x, sphere.center.x);
    EXPECT_FLOAT_EQ(volume.Center().y, sphere.center.y);
    EXPECT_FLOAT_EQ(volume.Center().z, sphere.center.z);
}

TEST(CharaCtrlShape, FollowingBodySensorsShowNoFields)
{
    // 形の正は CharaCtrl と Collider。映すだけのセンサーに効かない欄を出さない
    const std::unique_ptr<PlayerActor> playerOwned = NS::CreateActor<PlayerActor>();
    PlayerActor& player = *playerOwned;
    const std::unique_ptr<FollowSphereActor> objOwned = NS::CreateActor<FollowSphereActor>();
    FollowSphereActor& obj = *objOwned;
    ASSERT_NE(player.HitSensorsClassObj()->Find("Body"), nullptr);
    ASSERT_NE(obj.HitSensorsClassObj()->Find("Body"), nullptr);
    EXPECT_EQ(player.HitSensorsClassObj()->Find("Body")->GetReflection()->fieldCount, 0u);
    EXPECT_EQ(obj.HitSensorsClassObj()->Find("Body")->GetReflection()->fieldCount, 0u);
}

TEST(CharaCtrlShape, AreaCollidersReadTheirSavedFieldNames)
{
    // ゴールと落下死の範囲は当たり判定を Collider に持つ。保存する欄の表示名がそのまま読める
    const std::unique_ptr<GL::Level::GoalActor> goalOwned = NS::CreateActor<GL::Level::GoalActor>();
    GL::Level::GoalActor& goal = *goalOwned;
    const std::unique_ptr<GL::Level::DeathZoneActor> zoneOwned = NS::CreateActor<GL::Level::DeathZoneActor>();
    GL::Level::DeathZoneActor& zone = *zoneOwned;
    ASSERT_NE(goal.ColliderClassObj(), nullptr);
    ASSERT_NE(zone.ColliderClassObj(), nullptr);
    EXPECT_EQ(NS::ApplyJsonFields(goal.ColliderClassObj(), {{"半径", 0.9f}, {"トリガー", true}}), 0u);
    EXPECT_EQ(NS::ApplyJsonFields(zone.ColliderClassObj(),
                                  {{"半径", {1000.0f, 5.0f, 1000.0f}},
                                   {"中心オフセット", {0.0f, 0.0f, 0.0f}},
                                   {"回転 (度)", {0.0f, 0.0f, 0.0f}},
                                   {"トリガー", true}}),
              0u);
}

TEST(CharaCtrlShape, OldMovementShapeKeysRefuseThePlayer)
{
    // 古い場面に残る "Movement" の寸法は今の欄に無いので、自機を作らずに欄ごとの ERROR を出し、JSON のまま持つ
    NS::Scene scene;
    {
        const TestLogCapture log;
        LoadPlayerScene(scene, {{"Movement", {{"半径", 0.2f}, {"半分の高さ", 0.1f}}}});
        EXPECT_EQ(log.ErrorCount(), 2);
    }
    EXPECT_EQ(PlayerCharaCtrl(scene), nullptr);
    const nlohmann::json kept = scene.ToJson();
    ASSERT_EQ(NS::SceneJsonActors(kept).size(), 1u);
    EXPECT_TRUE(NS::ActorJsonClassObjs(NS::SceneJsonActors(kept)[0])["Movement"].contains("半径"));
}

