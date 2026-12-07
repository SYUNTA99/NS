#include "Editor/EditorActors.h"
#include "Game/Stage/DeathZoneActor.h"
#include "Game/Scene/GameScene.h"
#include "Game/Stage/GoalActor.h"
#include "Game/Stage/WaterActor.h"
#include "Game/Player/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/EffectObj.h"
#include "NSlib/CoreObject/SubObjs/BoxCollider.h"
#include "NSlib/CoreObject/SubObjs/SphereCollider.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/Phys/Capsule.h"
#include "TestActorFile.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <string_view>

// 自機がアクターのトリガーの当たり判定内に入った時に、Scene が OnTriggerEnter と OnTriggerStay を呼び分ける事を縛る

namespace
{
    using NS::Vector3;

    // 球の当たり判定を持ち、OnTriggerEnter と OnTriggerStay を上書きして、入った回数と居続けた回数を数えるアクター
    class CountingTriggerActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_BEGIN(CountingTriggerActor, NS::SceneActor)
        NS_SUBOBJ(extraCollider, "ExtraCollider")
        NS_REFLECT_END()

        int enters = 0;
        int stays = 0;
        std::unique_ptr<NS::SphereCollider> extraCollider;
        NS::SceneActor* lastOther = nullptr; // 最後に知らされた相手

        void OnTriggerEnter(NS::SceneActor* other) override
        {
            NS_ASSERT(other != nullptr, "入った相手が渡されていない");
            ++enters;
            lastOther = other;
        }

        void OnTriggerStay(NS::SceneActor* other) override
        {
            NS_ASSERT(other != nullptr, "居続けた相手が渡されていない");
            ++stays;
            lastOther = other;
        }

    protected:
        void OnInit() override
        {
            CreateSubObj<NS::Collider, NS::SphereCollider>(m_collider);
            CreateSubObj(extraCollider)->SetCollisionEnabled(false);
        }
    };
}

NS_CLASS(CountingTriggerActor)

namespace
{
    // 半径 1 の球の当たり判定を持つ CountingTriggerActor の .actor
    nlohmann::json CountingActorFile(bool trigger)
    {
        nlohmann::json actorFile = CodeValuesActorFile("CountingTriggerActor");
        actorFile["subObjs"]["Collider"]["半径"] = 1.0f;
        actorFile["subObjs"]["Collider"]["トリガー"] = trigger;
        return actorFile;
    }

    PlayerActor* StartCourseWithPlayer(GameScene& scene)
    {
        nlohmann::json doc = NS::MakeSceneJson();
        nlohmann::json player = NS::Ed::MakePrototypeJson<PlayerActor>();
        NS::Ed::SetActorJsonPosition(player, Vector3{0.0f, 2.0f, 0.0f});
        NS::SceneJsonActors(doc).push_back(std::move(player));
        NS::EnsureUniqueActorIds(doc);
        scene.ResetFromJson(doc);
        scene.StartPlay();
        return PlayerFunc::FindPlayer(scene.Actors());
    }

    Vector3 BodyCenter(const PlayerActor* player)
    {
        return player->CharaCtrl().WorldCapsule().center;
    }

    float BodyBottom(const PlayerActor* player)
    {
        const NS::Phys::Capsule body = player->CharaCtrl().WorldCapsule();
        const NS::Phys::CapsuleSegment segment = NS::Phys::MakeCapsuleSegment(body);
        return std::min(segment.a.y, segment.b.y) - body.radius;
    }

    // 範囲を .actor から足し、位置を position にする
    template <class T>
    T* SpawnTriggerAt(GameScene& scene,
                      std::string_view actorFile,
                      const Vector3& position,
                      const nlohmann::json& subObjs = nlohmann::json::object())
    {
        T* trigger = SpawnFromActorFile<T>(scene, actorFile, {}, subObjs);
        NS_ASSERT(trigger != nullptr, "範囲を作れない");
        trigger->Transform().SetPosition(position);
        return trigger;
    }
}

TEST(GameSceneTrigger, EntersOnceStaysThenEntersAgainAfterLeaving)
{
    const ScopedActorFile file("CountingTrigger", CountingActorFile(true));
    GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    CountingTriggerActor* trigger = SpawnTriggerAt<CountingTriggerActor>(scene, "CountingTrigger", BodyCenter(player));

    scene.OnUpdate();
    EXPECT_EQ(trigger->enters, 1);
    EXPECT_EQ(trigger->stays, 0);
    EXPECT_EQ(trigger->lastOther, player);
    scene.OnUpdate();
    scene.OnUpdate();
    EXPECT_EQ(trigger->enters, 1);
    EXPECT_EQ(trigger->stays, 2);

    trigger->Transform().SetPosition(BodyCenter(player) + Vector3{50.0f, 0.0f, 0.0f});
    scene.OnUpdate();
    EXPECT_EQ(trigger->enters, 1);
    EXPECT_EQ(trigger->stays, 2);

    trigger->Transform().SetPosition(BodyCenter(player));
    scene.OnUpdate();
    EXPECT_EQ(trigger->enters, 2);
    EXPECT_EQ(trigger->stays, 2);
}

// 「トリガー」の項目が偽の当たり判定は、自機が重なっていても知らせない
TEST(GameSceneTrigger, NonTriggerColliderIsNotNotified)
{
    const ScopedActorFile file("CountingSolid", CountingActorFile(false));
    GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    CountingTriggerActor* solid = SpawnTriggerAt<CountingTriggerActor>(scene, "CountingSolid", BodyCenter(player));
    ASSERT_NE(solid->GetCollider(), nullptr);
    ASSERT_FALSE(solid->GetCollider()->IsTrigger());

    scene.OnUpdate();
    EXPECT_EQ(solid->enters, 0);
    EXPECT_EQ(solid->stays, 0);
}

TEST(GameSceneTrigger, AdditionalColliderChecksTriggersOnlyWhileEnabled)
{
    auto values = CountingActorFile(false);
    values["subObjs"]["Collider"]["当たり判定"] = false;
    values["subObjs"]["ExtraCollider"]["トリガー"] = true;
    values["subObjs"]["ExtraCollider"]["半径"] = 1.0f;
    const ScopedActorFile file("CountingExtraTrigger", std::move(values));
    GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    auto* actor = SpawnTriggerAt<CountingTriggerActor>(scene, "CountingExtraTrigger", BodyCenter(player));
    ASSERT_NE(actor, nullptr);

    scene.OnUpdate();
    EXPECT_EQ(actor->enters, 0);
    actor->extraCollider->SetCollisionEnabled(true);
    scene.OnUpdate();
    EXPECT_EQ(actor->enters, 1);
    EXPECT_EQ(actor->lastOther, player);
    actor->extraCollider->SetCollisionEnabled(false);
    scene.OnUpdate();
    EXPECT_EQ(actor->stays, 0);
    actor->extraCollider->SetCollisionEnabled(true);
    scene.OnUpdate();
    EXPECT_EQ(actor->enters, 2);
}

// 自機が出ていない間は、トリガーに重なっていても呼ばない
TEST(GameSceneTrigger, DisappearedPlayerIsNotChecked)
{
    const ScopedActorFile file("CountingTrigger", CountingActorFile(true));
    GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    CountingTriggerActor* trigger = SpawnTriggerAt<CountingTriggerActor>(scene, "CountingTrigger", BodyCenter(player));
    player->Die();

    scene.OnUpdate();
    EXPECT_EQ(trigger->enters, 0);
    EXPECT_EQ(trigger->stays, 0);
}

// コースをやり直すと、トリガーは前に中に居た事を忘れ、次のフレームに入った事として呼ぶ
TEST(GameSceneTrigger, RestartCourseForgetsThatThePlayerWasInside)
{
    const ScopedActorFile file("CountingTrigger", CountingActorFile(true));
    GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    CountingTriggerActor* trigger = SpawnTriggerAt<CountingTriggerActor>(scene, "CountingTrigger", BodyCenter(player));
    scene.OnUpdate();
    ASSERT_EQ(trigger->enters, 1);

    scene.RestartCourse();
    trigger->Transform().SetPosition(BodyCenter(player));
    scene.OnUpdate();
    EXPECT_EQ(trigger->enters, 2);
}

// ゴールの当たり判定内に入ると、そのフレームにクリアの流れが始まる
TEST(GameSceneTrigger, GoalStartsTheClearOnlyWhenThePlayerIsInside)
{
    GameScene inside;
    PlayerActor* player = StartCourseWithPlayer(inside);
    ASSERT_NE(player, nullptr);
    (void)SpawnTriggerAt<GoalActor>(inside, "GoalActor", BodyCenter(player));
    inside.OnUpdate();
    EXPECT_TRUE(inside.IsClearing());

    GameScene outside;
    PlayerActor* farPlayer = StartCourseWithPlayer(outside);
    ASSERT_NE(farPlayer, nullptr);
    (void)SpawnTriggerAt<GoalActor>(outside, "GoalActor", BodyCenter(farPlayer) + Vector3{5.0f, 0.0f, 0.0f});
    outside.OnUpdate();
    EXPECT_FALSE(outside.IsClearing());
}

// ゴールの範囲に入った固定フレームまでを、クリアの時間に数える
TEST(GameSceneTrigger, GoalFrameIsCountedInTheClearTime)
{
    GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    scene.OnUpdate();
    (void)SpawnTriggerAt<GoalActor>(scene, "GoalActor", BodyCenter(player));
    scene.OnUpdate();
    ASSERT_TRUE(scene.IsClearing());
    EXPECT_FLOAT_EQ(scene.CurrentRecord().seconds, NS::OS::FrameTimer::FixedDelta() * 2.0f);

    // ゴールの後のフレームは数えない
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.CurrentRecord().seconds, NS::OS::FrameTimer::FixedDelta() * 2.0f);
}

// トリガーの中に居たままシーンから外れた相手の ID を、重なりの記録に残さない
TEST(GameSceneTrigger, RemovedActorIsForgottenByTheTrigger)
{
    const ScopedActorFile file("CountingTrigger", CountingActorFile(true));
    GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    CountingTriggerActor* trigger = SpawnTriggerAt<CountingTriggerActor>(scene, "CountingTrigger", BodyCenter(player));
    scene.OnUpdate();
    ASSERT_EQ(trigger->enters, 1);
    const NS::uint32 playerId = player->Id();
    ASSERT_TRUE(trigger->GetCollider()->IsOverlapping(playerId));

    scene.RemoveActor(playerId);
    scene.OnUpdate();
    EXPECT_FALSE(trigger->GetCollider()->IsOverlapping(playerId));
}

TEST(GameSceneTrigger, DeathZoneKillsOnlyThePlayerInside)
{
    const nlohmann::json waitBeforeRestart{{"Params", {{"やり直すまでのフレーム数", 30}}}};
    GameScene inside;
    PlayerActor* player = StartCourseWithPlayer(inside);
    ASSERT_NE(player, nullptr);
    (void)SpawnTriggerAt<DeathZoneActor>(inside, "DeathZoneActor", BodyCenter(player), waitBeforeRestart);
    inside.OnUpdate();
    EXPECT_TRUE(player->IsDead());

    GameScene outside;
    PlayerActor* safePlayer = StartCourseWithPlayer(outside);
    ASSERT_NE(safePlayer, nullptr);
    (void)SpawnTriggerAt<DeathZoneActor>(
        outside, "DeathZoneActor", BodyCenter(safePlayer) + Vector3{0.0f, -55.0f, 0.0f}, waitBeforeRestart);
    outside.OnUpdate();
    EXPECT_FALSE(safePlayer->IsDead());
}

// 水は、体の下の端が水面より下の時だけ自機を死なせる
TEST(GameSceneTrigger, WaterKillsOnlyWhenTheBodyBottomIsBelowTheSurface)
{
    GameScene above;
    PlayerActor* dryPlayer = StartCourseWithPlayer(above);
    ASSERT_NE(dryPlayer, nullptr);
    const Vector3 dryCenter = BodyCenter(dryPlayer);
    WaterActor* calmWater = SpawnTriggerAt<WaterActor>(
        above, "WaterActor", Vector3{dryCenter.x, BodyBottom(dryPlayer) - 0.5f, dryCenter.z});
    above.OnUpdate();
    EXPECT_FALSE(dryPlayer->IsDead());
    ASSERT_NE(calmWater->GetEffect(), nullptr);
    EXPECT_TRUE(calmWater->GetEffect()->Records().empty());

    GameScene beside;
    PlayerActor* besidePlayer = StartCourseWithPlayer(beside);
    ASSERT_NE(besidePlayer, nullptr);
    const Vector3 besideCenter = BodyCenter(besidePlayer);
    (void)SpawnTriggerAt<WaterActor>(
        beside, "WaterActor", Vector3{besideCenter.x + 5.0f, BodyBottom(besidePlayer) + 0.5f, besideCenter.z});
    beside.OnUpdate();
    EXPECT_FALSE(besidePlayer->IsDead());

    GameScene below;
    PlayerActor* sinkingPlayer = StartCourseWithPlayer(below);
    ASSERT_NE(sinkingPlayer, nullptr);
    const Vector3 sinkingCenter = BodyCenter(sinkingPlayer);
    WaterActor* deepWater = SpawnTriggerAt<WaterActor>(
        below, "WaterActor", Vector3{sinkingCenter.x, BodyBottom(sinkingPlayer) + 0.5f, sinkingCenter.z});
    below.OnUpdate();
    EXPECT_TRUE(sinkingPlayer->IsDead());
    ASSERT_NE(deepWater->GetEffect(), nullptr);
    EXPECT_EQ(deepWater->GetEffect()->Records().size(), 1u);
}

// 水で死んだ後、やり直すまでのフレームの間は、消えた自機に範囲の関数を呼ばず、しぶきは 1 回だけ出る
TEST(GameSceneTrigger, WaterSplashesOnceUntilTheCourseRestarts)
{
    GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    const Vector3 center = BodyCenter(player);
    WaterActor* water =
        SpawnTriggerAt<WaterActor>(scene, "WaterActor", Vector3{center.x, BodyBottom(player) + 0.5f, center.z});
    const int restartDelayFrames = water->Params().RestartDelayFrames();
    ASSERT_GT(restartDelayFrames, 0);

    ASSERT_NE(water->GetEffect(), nullptr);

    std::set<NS::uint32> splashIds;
    for (int frame = 0; frame <= restartDelayFrames; ++frame)
    {
        scene.OnUpdate();
        for (const NS::PlayingEffect& record : water->GetEffect()->Records())
        {
            splashIds.insert(record.id);
        }
    }
    EXPECT_EQ(splashIds.size(), 1u);
    EXPECT_FALSE(player->IsDead());
}

// ゴール・落下死・水の範囲の当たり判定は、下に書いた形と大きさのトリガー
TEST(GameSceneTrigger, ShippedRangesKeepTheirShapesAsTriggers)
{
    const std::unique_ptr<GoalActor> goal = NS::CreateActor<GoalActor>();
    const NS::SphereCollider* goalArea = NS::Cast<NS::SphereCollider>(goal->GetCollider());
    ASSERT_NE(goalArea, nullptr);
    EXPECT_TRUE(goalArea->IsTrigger());
    EXPECT_FLOAT_EQ(goalArea->Radius(), 0.85f);
    EXPECT_EQ(goalArea->CenterOffset(), (Vector3{0.0f, 0.3f, 0.0f}));

    const std::unique_ptr<DeathZoneActor> zone = NS::CreateActor<DeathZoneActor>();
    const NS::BoxCollider* zoneArea = NS::Cast<NS::BoxCollider>(zone->GetCollider());
    ASSERT_NE(zoneArea, nullptr);
    EXPECT_TRUE(zoneArea->IsTrigger());
    EXPECT_EQ(zoneArea->HalfExtents(), (Vector3{1000.0f, 5.0f, 1000.0f}));
    EXPECT_EQ(zoneArea->CenterOffset(), (Vector3{0.0f, 0.0f, 0.0f}));

    const std::unique_ptr<WaterActor> water = NS::CreateActor<WaterActor>();
    const NS::BoxCollider* waterArea = NS::Cast<NS::BoxCollider>(water->GetCollider());
    ASSERT_NE(waterArea, nullptr);
    EXPECT_TRUE(waterArea->IsTrigger());
    EXPECT_EQ(waterArea->HalfExtents(), (Vector3{0.625f, 15.0f, 0.625f}));
    EXPECT_EQ(waterArea->CenterOffset(), (Vector3{0.0f, -10.0f, 0.0f}));
}

TEST(GameSceneTrigger, RangeClassesLeaveTriggerToTheActorFile)
{
    for (const std::string_view className : {"GoalActor", "DeathZoneActor", "WaterActor"})
    {
        const std::unique_ptr<NS::SceneActor> codeOnly = NS::CreateActorWithCodeValues(className);
        ASSERT_NE(codeOnly, nullptr) << className;
        ASSERT_NE(codeOnly->GetCollider(), nullptr) << className;
        EXPECT_FALSE(codeOnly->GetCollider()->IsTrigger()) << className;
    }
}

// 出荷の落下死は落下の音を持ちエフェクトを出さず、死んだフレームにやり直す
TEST(GameSceneTrigger, ShippedDeathZoneAndWaterKeepTheirSoundsAndEffects)
{
    const std::unique_ptr<DeathZoneActor> zone = NS::CreateActor<DeathZoneActor>();
    ASSERT_NE(zone->Params().EnterSound(), nullptr);
    EXPECT_EQ(zone->Params().EnterSound()->Path(), "Assets/Sounds/fall.wav");
    // フィールドは空のパスで、EffectObj::Play は空のパスを出さない
    const NS::Effect* zoneEffect = zone->Params().EnterEffect();
    EXPECT_TRUE(zoneEffect == nullptr || zoneEffect->Path().empty());
    EXPECT_EQ(zone->Params().RestartDelayFrames(), 0);

    const std::unique_ptr<WaterActor> water = NS::CreateActor<WaterActor>();
    ASSERT_NE(water->Params().EnterSound(), nullptr);
    EXPECT_EQ(water->Params().EnterSound()->Path(), "Assets/Sounds/water_splash.wav");
    ASSERT_NE(water->Params().EnterEffect(), nullptr);
    EXPECT_EQ(water->Params().EnterEffect()->Path(), "Assets/Effects/water.splash.efkefc");
    EXPECT_EQ(water->Params().RestartDelayFrames(), 40);
}

// 置いた範囲へ別の .actor のスナップショットを適用すると、その .actor の当たり判定の値で作り直す
TEST(GameSceneTrigger, ApplyingASnapshotOfAnotherActorFileReadsItsColliderValues)
{
    const ScopedActorFileDirectory scope("TriggerColliderApply");
    const nlohmann::json* goalFile = NS::ActorFileLibrary::Get().Find("GoalActor");
    ASSERT_NE(goalFile, nullptr);
    nlohmann::json actorFile = *goalFile;
    actorFile["subObjs"]["Collider"]["半径"] = 9.0f;
    const ScopedActorFile file("WideGoal", actorFile);

    NS::Scene scene;
    nlohmann::json placed = NS::MakeActorJson();
    NS::SetActorJsonFile(placed, "GoalActor");
    NS::SetActorJsonId(placed, 1);
    NS::SceneActor* actor = scene.SpawnFromJson(placed);
    ASSERT_NE(actor, nullptr);

    NS::SetActorJsonFile(placed, "WideGoal");
    NS::SceneActor* applied = ApplySnapshot(scene, placed);
    ASSERT_NE(applied, nullptr);
    const NS::SphereCollider* area = NS::Cast<NS::SphereCollider>(applied->GetCollider());
    ASSERT_NE(area, nullptr);
    EXPECT_FLOAT_EQ(area->Radius(), 9.0f);
    EXPECT_TRUE(area->IsTrigger());
}
