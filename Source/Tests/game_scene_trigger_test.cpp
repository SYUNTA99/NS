#include "Editor/EditorActors.h"
#include "Game/Level/DeathZoneActor.h"
#include "Game/Level/GameScene.h"
#include "Game/Level/GoalActor.h"
#include "Game/Level/WaterActor.h"
#include "Game/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"
#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/ClassObjs/BoxCollider.h"
#include "NSlib/CoreObject/ClassObjs/SphereCollider.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/Phys/Capsule.h"
#include "TestActorFile.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <string_view>

// 自機がアクターのトリガーの当たり判定内に入った時に、GameScene が Collider の通知を呼び分ける事を縛る

namespace
{
    using NS::Vector3;

    // 球の当たり判定を持ち、Collider の通知に登録した関数で、入った回数と居続けた回数を数えるアクター。
    // 半径とトリガーかどうかはコードで書かず、.actor の項目で決める
    class CountingTriggerActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(CountingTriggerActor, NS::SceneActor)

        int enters = 0;
        int stays = 0;
        NS::SceneActor* lastOther = nullptr; // 最後に知らされた相手

    protected:
        void OnInit() override
        {
            NS::ColliderEvents& events = CreateClassObj<NS::Collider, NS::SphereCollider>(m_collider)->Events();
            events.onTriggerEnter.Subscribe([this](NS::SceneActor* other) {
                NS_ASSERT(Game, other != nullptr, "入った相手が渡されていない");
                ++enters;
                lastOther = other;
            });
            events.onTriggerStay.Subscribe([this](NS::SceneActor* other) {
                NS_ASSERT(Game, other != nullptr, "居続けた相手が渡されていない");
                ++stays;
                lastOther = other;
            });
        }
    };
} // namespace

NS_CLASS(CountingTriggerActor)

namespace
{
    // 半径 1 の球の当たり判定を持つ CountingTriggerActor の .actor。trigger は「トリガー」の項目
    nlohmann::json CountingActorFile(bool trigger)
    {
        nlohmann::json actorFile = CodeValuesActorFile("CountingTriggerActor");
        actorFile["classObjs"]["Collider"]["半径"] = 1.0f;
        actorFile["classObjs"]["Collider"]["トリガー"] = trigger;
        return actorFile;
    }

    // 自機を高さ 2 に置いたシーンを始める。範囲は始めた後に足す
    PlayerActor* StartCourseWithPlayer(GL::Level::GameScene& scene)
    {
        nlohmann::json doc = NS::MakeSceneJson();
        nlohmann::json player = NS::Ed::MakePrototypeJson<PlayerActor>();
        NS::Ed::SetActorJsonPosition(player, Vector3{0.0f, 2.0f, 0.0f});
        NS::SceneJsonActors(doc).push_back(std::move(player));
        NS::EnsureUniqueActorIds(doc);
        scene.ResetFromJson(doc);
        scene.StartPlay();
        return FindPlayer(scene.Actors());
    }

    // 自機の体の中心
    Vector3 BodyCenter(const PlayerActor* player)
    {
        return player->CharaCtrl().WorldCapsule().center;
    }

    // 自機の体の下の端の高さ。体のカプセルの芯の線分の低い方の端から、半径だけ下
    float BodyBottom(const PlayerActor* player)
    {
        const NS::Phys::Capsule body = player->CharaCtrl().WorldCapsule();
        const NS::Phys::CapsuleSegment segment = NS::Phys::MakeCapsuleSegment(body);
        return std::min(segment.a.y, segment.b.y) - body.radius;
    }

    // 範囲を .actor から足し、位置を position にする。classObjs はシーンの上書き
    template <class T>
    T* SpawnTriggerAt(GL::Level::GameScene& scene,
                      std::string_view actorFile,
                      const Vector3& position,
                      const nlohmann::json& classObjs = nlohmann::json::object())
    {
        T* trigger = SpawnFromActorFile<T>(scene, actorFile, {}, classObjs);
        NS_ASSERT(Game, trigger != nullptr, "SpawnTriggerAt: 範囲を作れない");
        trigger->TransformObj().SetPosition(position);
        return trigger;
    }
} // namespace

// 入ったフレームに通知 onTriggerEnter を 1 回、中に居続けるフレームには onTriggerStay を呼ぶ。相手は自機。
// 出ると何も呼ばず、入り直すと onTriggerEnter をもう 1 回呼ぶ
TEST(GameSceneTrigger, EntersOnceStaysThenEntersAgainAfterLeaving)
{
    const ScopedActorFile file("CountingTrigger", CountingActorFile(true));
    GL::Level::GameScene scene;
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

    trigger->TransformObj().SetPosition(BodyCenter(player) + Vector3{50.0f, 0.0f, 0.0f});
    scene.OnUpdate();
    EXPECT_EQ(trigger->enters, 1);
    EXPECT_EQ(trigger->stays, 2);

    trigger->TransformObj().SetPosition(BodyCenter(player));
    scene.OnUpdate();
    EXPECT_EQ(trigger->enters, 2);
    EXPECT_EQ(trigger->stays, 2);
}

// 「トリガー」の項目が偽の当たり判定は、自機が重なっていても知らせない。トリガーかどうかを決めるのは項目だけ
TEST(GameSceneTrigger, NonTriggerColliderIsNotNotified)
{
    const ScopedActorFile file("CountingSolid", CountingActorFile(false));
    GL::Level::GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    CountingTriggerActor* solid = SpawnTriggerAt<CountingTriggerActor>(scene, "CountingSolid", BodyCenter(player));
    ASSERT_NE(solid->ColliderClassObj(), nullptr);
    ASSERT_FALSE(solid->ColliderClassObj()->IsTrigger());

    scene.OnUpdate();
    EXPECT_EQ(solid->enters, 0);
    EXPECT_EQ(solid->stays, 0);
}

// 自機が出ていない間は、トリガーに重なっていても呼ばない
TEST(GameSceneTrigger, DisappearedPlayerIsNotChecked)
{
    const ScopedActorFile file("CountingTrigger", CountingActorFile(true));
    GL::Level::GameScene scene;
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
    GL::Level::GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    CountingTriggerActor* trigger = SpawnTriggerAt<CountingTriggerActor>(scene, "CountingTrigger", BodyCenter(player));
    scene.OnUpdate();
    ASSERT_EQ(trigger->enters, 1);

    scene.RestartCourse();
    trigger->TransformObj().SetPosition(BodyCenter(player));
    scene.OnUpdate();
    EXPECT_EQ(trigger->enters, 2);
}

// ゴールの当たり判定内に入ると、そのフレームにクリアの流れが始まる。外なら始まらない
TEST(GameSceneTrigger, GoalStartsTheClearOnlyWhenThePlayerIsInside)
{
    GL::Level::GameScene inside;
    PlayerActor* player = StartCourseWithPlayer(inside);
    ASSERT_NE(player, nullptr);
    (void)SpawnTriggerAt<GL::Level::GoalActor>(inside, "GoalActor", BodyCenter(player));
    inside.OnUpdate();
    EXPECT_TRUE(inside.IsClearing());

    GL::Level::GameScene outside;
    PlayerActor* farPlayer = StartCourseWithPlayer(outside);
    ASSERT_NE(farPlayer, nullptr);
    (void)SpawnTriggerAt<GL::Level::GoalActor>(outside, "GoalActor", BodyCenter(farPlayer) + Vector3{5.0f, 0.0f, 0.0f});
    outside.OnUpdate();
    EXPECT_FALSE(outside.IsClearing());
}

// 落下死の当たり判定内に入ると自機は死ぬ。外なら死なない
// 出荷の範囲は死んだフレームにやり直すので、死んだ姿を読めるように、やり直すまでのフレーム数をシーンで延ばす
TEST(GameSceneTrigger, DeathZoneKillsOnlyThePlayerInside)
{
    const nlohmann::json waitBeforeRestart{{"Params", {{"やり直すまでのフレーム数", 30}}}};
    GL::Level::GameScene inside;
    PlayerActor* player = StartCourseWithPlayer(inside);
    ASSERT_NE(player, nullptr);
    (void)SpawnTriggerAt<GL::Level::DeathZoneActor>(inside, "DeathZoneActor", BodyCenter(player), waitBeforeRestart);
    inside.OnUpdate();
    EXPECT_TRUE(player->IsDead());

    GL::Level::GameScene outside;
    PlayerActor* safePlayer = StartCourseWithPlayer(outside);
    ASSERT_NE(safePlayer, nullptr);
    (void)SpawnTriggerAt<GL::Level::DeathZoneActor>(
        outside, "DeathZoneActor", BodyCenter(safePlayer) + Vector3{0.0f, -55.0f, 0.0f}, waitBeforeRestart);
    outside.OnUpdate();
    EXPECT_FALSE(safePlayer->IsDead());
}

// 水は、体の下の端が水面より下の時だけ自機を死なせる。箱の外なら水面より下でも死なせない
// 描画を回していないシーンは時間が 0 のままで、原点のうねりの高さは 0 なので、水面は水のアクターの高さ
TEST(GameSceneTrigger, WaterKillsOnlyWhenTheBodyBottomIsBelowTheSurface)
{
    GL::Level::GameScene above;
    PlayerActor* dryPlayer = StartCourseWithPlayer(above);
    ASSERT_NE(dryPlayer, nullptr);
    const Vector3 dryCenter = BodyCenter(dryPlayer);
    GL::Level::WaterActor* calmWater = SpawnTriggerAt<GL::Level::WaterActor>(
        above, "WaterActor", Vector3{dryCenter.x, BodyBottom(dryPlayer) - 0.5f, dryCenter.z});
    above.OnUpdate();
    EXPECT_FALSE(dryPlayer->IsDead());
    ASSERT_NE(calmWater->GetEffect(), nullptr);
    EXPECT_TRUE(calmWater->GetEffect()->Records().empty());

    GL::Level::GameScene beside;
    PlayerActor* besidePlayer = StartCourseWithPlayer(beside);
    ASSERT_NE(besidePlayer, nullptr);
    const Vector3 besideCenter = BodyCenter(besidePlayer);
    (void)SpawnTriggerAt<GL::Level::WaterActor>(
        beside, "WaterActor", Vector3{besideCenter.x + 5.0f, BodyBottom(besidePlayer) + 0.5f, besideCenter.z});
    beside.OnUpdate();
    EXPECT_FALSE(besidePlayer->IsDead());

    GL::Level::GameScene below;
    PlayerActor* sinkingPlayer = StartCourseWithPlayer(below);
    ASSERT_NE(sinkingPlayer, nullptr);
    const Vector3 sinkingCenter = BodyCenter(sinkingPlayer);
    GL::Level::WaterActor* deepWater = SpawnTriggerAt<GL::Level::WaterActor>(
        below, "WaterActor", Vector3{sinkingCenter.x, BodyBottom(sinkingPlayer) + 0.5f, sinkingCenter.z});
    below.OnUpdate();
    EXPECT_TRUE(sinkingPlayer->IsDead());
    ASSERT_NE(deepWater->GetEffect(), nullptr);
    EXPECT_EQ(deepWater->GetEffect()->Records().size(), 1u);
}

// 水で死んだ後、やり直すまでのフレームの間は、消えた自機に範囲の関数を呼ばず、しぶきは 1 回だけ出る
TEST(GameSceneTrigger, WaterSplashesOnceUntilTheCourseRestarts)
{
    GL::Level::GameScene scene;
    PlayerActor* player = StartCourseWithPlayer(scene);
    ASSERT_NE(player, nullptr);
    const Vector3 center = BodyCenter(player);
    GL::Level::WaterActor* water =
        SpawnTriggerAt<GL::Level::WaterActor>(scene, "WaterActor", Vector3{center.x, BodyBottom(player) + 0.5f, center.z});
    const int restartDelayFrames = water->Params().RestartDelayFrames();
    ASSERT_GT(restartDelayFrames, 0);

    ASSERT_NE(water->GetEffect(), nullptr);

    // 死んだフレームから数えて、やり直すフレームまで。やり直すフレームの判定は、自機がまだ消えている間に行う。
    // 描画の無い世界の記録は次の Update で消えるので、フレームごとに出た再生の番号を集める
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
    const std::unique_ptr<GL::Level::GoalActor> goal = NS::CreateActor<GL::Level::GoalActor>();
    const NS::SphereCollider* goalArea = NS::Cast<NS::SphereCollider>(goal->ColliderClassObj());
    ASSERT_NE(goalArea, nullptr);
    EXPECT_TRUE(goalArea->IsTrigger());
    EXPECT_FLOAT_EQ(goalArea->Radius(), 0.85f);
    EXPECT_EQ(goalArea->CenterOffset(), (Vector3{0.0f, 0.3f, 0.0f}));

    const std::unique_ptr<GL::Level::DeathZoneActor> zone = NS::CreateActor<GL::Level::DeathZoneActor>();
    const NS::BoxCollider* zoneArea = NS::Cast<NS::BoxCollider>(zone->ColliderClassObj());
    ASSERT_NE(zoneArea, nullptr);
    EXPECT_TRUE(zoneArea->IsTrigger());
    EXPECT_EQ(zoneArea->HalfExtents(), (Vector3{1000.0f, 5.0f, 1000.0f}));
    EXPECT_EQ(zoneArea->CenterOffset(), (Vector3{0.0f, 0.0f, 0.0f}));

    const std::unique_ptr<GL::Level::WaterActor> water = NS::CreateActor<GL::Level::WaterActor>();
    const NS::BoxCollider* waterArea = NS::Cast<NS::BoxCollider>(water->ColliderClassObj());
    ASSERT_NE(waterArea, nullptr);
    EXPECT_TRUE(waterArea->IsTrigger());
    EXPECT_EQ(waterArea->HalfExtents(), (Vector3{0.625f, 15.0f, 0.625f}));
    EXPECT_EQ(waterArea->CenterOffset(), (Vector3{0.0f, -10.0f, 0.0f}));
}

// 範囲のクラスのコードはトリガーかどうかを書かない。トリガーにするのは .actor の「トリガー」の項目だけ
TEST(GameSceneTrigger, RangeClassesLeaveTriggerToTheActorFile)
{
    for (const std::string_view className : {"GoalActor", "DeathZoneActor", "WaterActor"})
    {
        const std::unique_ptr<NS::SceneActor> codeOnly = NS::CreateActorWithCodeValues(className);
        ASSERT_NE(codeOnly, nullptr) << className;
        ASSERT_NE(codeOnly->ColliderClassObj(), nullptr) << className;
        EXPECT_FALSE(codeOnly->ColliderClassObj()->IsTrigger()) << className;
    }
}

// 出荷の落下死は落下の音を持ちエフェクトを出さず、死んだフレームにやり直す。
// 水は水の音としぶきを持ち、しぶきを見せる間だけやり直しを待つ
TEST(GameSceneTrigger, ShippedDeathZoneAndWaterKeepTheirSoundsAndEffects)
{
    const std::unique_ptr<GL::Level::DeathZoneActor> zone = NS::CreateActor<GL::Level::DeathZoneActor>();
    ASSERT_NE(zone->Params().EnterSound(), nullptr);
    EXPECT_EQ(zone->Params().EnterSound()->Path(), "Assets/Sounds/fall.wav");
    // 欄は空の道筋で、EffectObj::Play は空の道筋を出さない
    const NS::Effect* zoneEffect = zone->Params().EnterEffect();
    EXPECT_TRUE(zoneEffect == nullptr || zoneEffect->Path().empty());
    EXPECT_EQ(zone->Params().RestartDelayFrames(), 0);

    const std::unique_ptr<GL::Level::WaterActor> water = NS::CreateActor<GL::Level::WaterActor>();
    ASSERT_NE(water->Params().EnterSound(), nullptr);
    EXPECT_EQ(water->Params().EnterSound()->Path(), "Assets/Sounds/water_splash.wav");
    ASSERT_NE(water->Params().EnterEffect(), nullptr);
    EXPECT_EQ(water->Params().EnterEffect()->Path(), "Assets/Effects/water.splash.efkefc");
    EXPECT_EQ(water->Params().RestartDelayFrames(), 40);
}

// 置いた範囲へ別の .actor の控えを当てると、その .actor の当たり判定の値で作り直す
TEST(GameSceneTrigger, ApplyingASnapshotOfAnotherActorFileReadsItsColliderValues)
{
    const ScopedActorFileDirectory scope("TriggerColliderApply");
    const nlohmann::json* goalFile = NS::ActorFileLibrary::Get().Find("GoalActor");
    ASSERT_NE(goalFile, nullptr);
    nlohmann::json actorFile = *goalFile;
    actorFile["classObjs"]["Collider"]["半径"] = 9.0f;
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
    const NS::SphereCollider* area = NS::Cast<NS::SphereCollider>(applied->ColliderClassObj());
    ASSERT_NE(area, nullptr);
    EXPECT_FLOAT_EQ(area->Radius(), 9.0f);
    EXPECT_TRUE(area->IsTrigger());
}
