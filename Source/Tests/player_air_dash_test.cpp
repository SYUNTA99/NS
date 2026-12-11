#include "Game/HitReaction/BodyShake.h"
#include "Game/HitReaction/CameraHitModifiers.h"
#include "Game/Camera/FollowCameraActor.h"
#include "Game/Player/ReboundDirections.h"
#include "Game/Player/ReboundPreview.h"
#include "Game/Camera/ThirdPersonFollow.h"
#include "Game/Player/PlayerActionEffects.h"
#include "Game/Player/PlayerAppearance.h"
#include "Game/Player/PlayerParams.h"
#include "Game/Player/States/AirDashPlayerState.h"
#include "Game/Player/PlayerActor.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/EffectObj.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "Game/Player/PlayerInput.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/Phys/PhysicsSystem.h"
#include "Tests/TestActorFile.h"
#include "Tests/TestLogCapture.h"
#include "Tests/TestSceneSetup.h"
#include "Tests/TestSpawn.h"
#include "Tests/TestViewCamera.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>


namespace
{
    nlohmann::json ParamsFields(const PlayerActor* player)
    {
        return NS::SerializeSubObjFields(&player->Params());
    }

    int AirDashFrames(const PlayerActor* player)
    {
        return ParamsFields(player).at("エアダッシュのフレーム数").get<int>();
    }

    // フィールド「エアダッシュの距離」を、フィールド「エアダッシュのフレーム数」の固定フレームで進む速さ
    float DashSpeed(const PlayerActor* player)
    {
        return ParamsFields(player).at("エアダッシュの距離").get<float>() /
               (static_cast<float>(AirDashFrames(player)) * NS::FrameTimer::FixedDelta());
    }

    // 止まった所からエアダッシュで壁へ当てた、連続の成功が無い時の反発速度
    float FirstReboundSpeed(const PlayerActor* player)
    {
        const nlohmann::json fields = ParamsFields(player);
        return std::min(DashSpeed(player) * fields.at("返る速さのダッシュの速さに対する倍率").get<float>(),
                        fields.at("返る速さの上限").get<float>());
    }

    void SetAirDashFrames(PlayerActor* player, int frames)
    {
        ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"エアダッシュのフレーム数", frames}}), 0u);
    }

    void MoveStick(PlayerActor* player, const NS::Vector3& worldDir, float speedScale)
    {
        player->Input().SetStick(worldDir.x * speedScale, worldDir.z * speedScale);
    }

    // outCamera を渡すと、置いたテスト用の仮想カメラを書く
    PlayerActor* PlaceFloatingPlayer(NS::Scene& scene, TestViewCamera** outCamera = nullptr)
    {
        nlohmann::json doc = NS::MakeSceneJson();
        AddActorJson(doc, "PlayerActor", 1);
        scene.ResetFromJson(doc);
        TestViewCamera* camera =
            PlaceViewCamera(scene, NS::Vector3{0.0f, 5.0f, -5.0f}, NS::Vector3{0.0f, 5.0f, 0.0f});
        if (camera == nullptr)
        {
            return nullptr;
        }
        if (outCamera != nullptr)
        {
            *outCamera = camera;
        }
        PlayerActor* player = static_cast<PlayerActor*>(scene.Actors().FindByActorId(1));
        if (player != nullptr)
        {
            player->Transform().SetPosition(NS::Vector3{0.0f, 5.0f, 0.0f});
            // このファイルのテストは、表から向きを選ぶ方式を既定にする
            EXPECT_EQ(NS::ApplyJsonFields(&player->Params(),
                                          nlohmann::json{{"反動の向きを反射から決める", false},
                                                         {"エアダッシュの重力", 0.0f}}),
                      0u);
        }
        return player;
    }

    void AddBox(NS::Scene& scene, const NS::Vector3& center, const NS::Vector3& half)
    {
        AddTerrainBox(scene, center, half.x, half.y, half.z);
    }

    void AddFrontWall(NS::Scene& scene)
    {
        AddBox(scene, NS::Vector3{0.0f, 5.0f, 3.5f}, NS::Vector3{20.0f, 20.0f, 0.5f});
    }

    // +Z へ押した瞬間にダッシュし、放したスティックのまま壁へ当てる
    bool DashIntoFrontWall(PlayerActor* player)
    {
        MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
        player->Update(true);
        MoveStick(player, NS::Vector3{}, 0.0f);
        for (int frame = 0; frame < 30; ++frame)
        {
            if (player->IsDashRebounding())
            {
                return true;
            }
            player->Update(true);
        }
        return player->IsDashRebounding();
    }

    // 当たったフレームの直後から、ヒットストップが終わるまでのフレーム数を当たったフレームを入れて数える
    int CountReboundStopFrames(PlayerActor* player, bool wiggle)
    {
        int stopped = 1;
        for (int frame = 0; frame < 120 && player->IsHitStopping(); ++frame)
        {
            if (wiggle)
            {
                NS::Vector3 tilt{1.0f, 0.0f, 0.0f};
                if (frame % 2 == 0)
                {
                    tilt = NS::Vector3{0.8f, 0.0f, 0.6f};
                }
                MoveStick(player, tilt, 1.0f);
            }
            player->Update(false);
            ++stopped;
        }
        return stopped;
    }

    float AngleBetween(const NS::Vector3& a, const NS::Vector3& b)
    {
        NS::Vector3 na = a;
        NS::Vector3 nb = b;
        na.Normalize();
        nb.Normalize();
        return NS::AngleBetweenUnit(na, nb);
    }

    // 宙の自機でエアダッシュを押しても、ダッシュに入らず、回数も減らず、WARN を 1 回出す事を確かめる
    void ExpectNoDashOnPress()
    {
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        ASSERT_NE(player, nullptr);
        SetAirDashFrames(player, 0);
        const TestLogCapture log;
        MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
        player->Update(true);
        EXPECT_FALSE(player->IsAirDashing());
        EXPECT_EQ(player->AirDash().Remaining(), 1);
        EXPECT_EQ(log.WarningCount(), 1);
    }
}

TEST(PlayerAirDashTest, PressFrameStartsTheDashAtTheDashSpeed)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const float distance = ParamsFields(player).at("エアダッシュの距離").get<float>();
    ASSERT_GT(AirDashFrames(player), 0);
    const float speed = DashSpeed(player);
    const float startX = player->Transform().Position().x;

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    EXPECT_TRUE(player->IsAirDashing());
    EXPECT_NEAR(player->CharaCtrl().Velocity().x, speed, 1.0e-3f);
    EXPECT_NEAR(player->CharaCtrl().Velocity().y, 0.0f, 1.0e-3f);

    const int frames = AirDashFrames(player);
    for (int frame = 0; frame < frames + 1 && player->IsAirDashing(); ++frame)
    {
        player->Update(true);
    }
    EXPECT_FALSE(player->IsAirDashing());
    EXPECT_EQ(player->AirDash().Remaining(), 0);
    EXPECT_NEAR(player->Transform().Position().x - startX, distance, speed * NS::FrameTimer::FixedDelta());
}

// やり直しの後に一度も接地しないまま宙で動いても、その後の着地の音は鳴る
TEST(PlayerAirDashTest, DashFromTheAirAllowsTheNextLandingSound)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    ASSERT_GT(AirDashFrames(player), 0);
    ASSERT_FALSE(player->IsLandingCueAllowed());

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    EXPECT_TRUE(player->IsLandingCueAllowed());
}

// 入力し直して 1 フレーム止めてから押せば、押したフレームに入力している向きへ出る
TEST(PlayerAirDashTest, PressAStepAfterTheStickStopsDashesTheNewWay)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    for (int frame = 0; frame < 30; ++frame)
    {
        player->Update(false);
    }
    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(false);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    EXPECT_GT(player->CharaCtrl().Velocity().x, 0.0f);
    EXPECT_NEAR(player->CharaCtrl().Velocity().z, 0.0f, 1.0e-3f);
}

// 反動のためにスティックを回している最中に押すと、回し始める前に止まっていた向きへ出る
TEST(PlayerAirDashTest, PressWhileTheStickMovesDashesTheWayItRestedBefore)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const float change = ParamsFields(player).at("スティックが動いているとみなす変化").get<float>();
    const NS::Vector3 turned20{0.342f, 0.0f, 0.940f};
    const NS::Vector3 turned40{0.643f, 0.0f, 0.766f};
    // 1 フレームで回す量が、動いているとみなす変化より大きい
    ASSERT_GT((turned40 - turned20).Length(), change);
    ASSERT_GT((turned20 - NS::Vector3{0.0f, 0.0f, 1.0f}).Length(), change);

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    for (int frame = 0; frame < 30; ++frame)
    {
        player->Update(false);
    }
    MoveStick(player, turned20, 1.0f);
    player->Update(false);
    MoveStick(player, turned40, 1.0f);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    EXPECT_NEAR(player->CharaCtrl().Velocity().x, 0.0f, 1.0e-3f);
    EXPECT_GT(player->CharaCtrl().Velocity().z, 0.0f);
}

// 浅く倒して回している最中に押しても、倒しきりの時と同じように、回し始める前に止まっていた向きへ出る
TEST(PlayerAirDashTest, PressWhileAShallowStickMovesDashesTheWayItRestedBefore)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const float tilt = 0.5f;
    const float change = ParamsFields(player).at("スティックが動いているとみなす変化").get<float>();
    const NS::Vector3 rested{0.0f, 0.0f, tilt};
    const NS::Vector3 turned10{tilt * 0.174f, 0.0f, tilt * 0.985f};
    const NS::Vector3 turned20{tilt * 0.342f, 0.0f, tilt * 0.940f};
    ASSERT_GT((turned10 - rested).Length(), change);
    ASSERT_GT((turned20 - turned10).Length(), change);

    MoveStick(player, rested, tilt);
    for (int frame = 0; frame < 30; ++frame)
    {
        player->Update(false);
    }
    MoveStick(player, turned10, tilt);
    player->Update(false);
    MoveStick(player, turned20, tilt);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    EXPECT_NEAR(player->CharaCtrl().Velocity().x, 0.0f, 1.0e-3f);
    EXPECT_GT(player->CharaCtrl().Velocity().z, 0.0f);
}

// スティックを止めたままカメラだけを回している時に押すと、今入力している向きへ出る
TEST(PlayerAirDashTest, PressWhileOnlyTheCameraTurnsDashesTheInputWay)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);

    player->Input().SetStick(0.0f, 1.0f);
    for (int frame = 0; frame < 30; ++frame)
    {
        player->Update(false);
    }
    // カメラの回転で、同じスティックの世界の向きだけが 1 フレームに 0.08 ラジアン回る
    constexpr float TURN_RADIANS = 0.08f;
    float angle = 0.0f;
    for (int frame = 0; frame < 20; ++frame)
    {
        angle += TURN_RADIANS;
        player->Input().SetCameraForward(NS::Vector3{std::sin(angle), 0.0f, std::cos(angle)});
        player->Input().SetStick(0.0f, 1.0f);
        player->Update(false);
    }
    angle += TURN_RADIANS;
    player->Input().SetCameraForward(NS::Vector3{std::sin(angle), 0.0f, std::cos(angle)});
    player->Input().SetStick(0.0f, 1.0f);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    const NS::Vector3 velocity = player->CharaCtrl().Velocity();
    EXPECT_NEAR(std::atan2(velocity.x, velocity.z), angle, 1.0e-3f);
}

// 真ん中から入力すると同時に押すと、止まっていた向きが無いので入力した向きへ出る
TEST(PlayerAirDashTest, PressWhilePushingOutFromTheCenterDashesTheInputWay)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    for (int frame = 0; frame < 30; ++frame)
    {
        player->Update(false);
    }
    MoveStick(player, NS::Vector3{}, 0.0f);
    for (int frame = 0; frame < 30; ++frame)
    {
        player->Update(false);
    }
    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    EXPECT_GT(player->CharaCtrl().Velocity().x, 0.0f);
    EXPECT_NEAR(player->CharaCtrl().Velocity().z, 0.0f, 1.0e-3f);
}

// 当たらなければ、押したフレームからフィールドのフレーム数だけダッシュの速さで進み、次のフレームで残る速さにして普段の動きへ移る
TEST(PlayerAirDashTest, DashLastsTheFramesFieldThenKeepsTheExitSpeed)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const int length = AirDashFrames(player);
    ASSERT_GT(length, 0);
    const float speed = DashSpeed(player);

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    for (int step = 1; step < length; ++step)
    {
        SCOPED_TRACE(step);
        ASSERT_TRUE(player->IsAirDashing());
        EXPECT_NEAR(player->CharaCtrl().Velocity().x, speed, 1.0e-3f);
        player->Update(false);
    }
    ASSERT_TRUE(player->IsAirDashing());
    player->Update(false);
    EXPECT_FALSE(player->IsAirDashing());
    EXPECT_NEAR(player->CharaCtrl().Velocity().x, ParamsFields(player).at("エアダッシュ後に残る速さ").get<float>(), 1.0e-3f);
}

// ダッシュの長さと速さはフィールド「エアダッシュのフレーム数」で決まる
TEST(PlayerAirDashTest, TheDashLengthAndSpeedComeFromTheFramesField)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const NS::ActorActionInfo* action = player->GetActorAction()->FindAction("AirDash");
    ASSERT_NE(action, nullptr);
    EXPECT_EQ(action->length, 0);
    SetAirDashFrames(player, 10);
    ASSERT_EQ(AirDashFrames(player), 10);
    const float speed =
        ParamsFields(player).at("エアダッシュの距離").get<float>() / (10.0f * NS::FrameTimer::FixedDelta());

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    EXPECT_NEAR(player->CharaCtrl().Velocity().x, speed, 1.0e-3f);
    for (int step = 1; step < 10; ++step)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsAirDashing());
    player->Update(false);
    EXPECT_FALSE(player->IsAirDashing());
}

TEST(PlayerAirDashTest, AirDashDistanceFieldKeepsTheValueOnZeroNegativeAndInfinite)
{
    PlayerParams params;
    const NS::FieldDesc* field = NS::FindField(params.GetReflection(), "エアダッシュの距離");
    ASSERT_NE(field, nullptr);
    float before = 0.0f;
    field->get(&params, &before);
    // 1e39 は float に収まらず、読むと無限大になる
    for (const double value : {0.0, -1.0, 1.0e39})
    {
        SCOPED_TRACE(value);
        EXPECT_EQ(NS::ApplyJsonFields(&params, nlohmann::json{{"エアダッシュの距離", value}}), 0u);
        float after = 0.0f;
        field->get(&params, &after);
        EXPECT_EQ(after, before);
    }
}

// 反動の 2 つの倍率は、負と無限大を読むと今の値を残す
TEST(PlayerAirDashTest, ReboundScaleFieldsKeepTheValueOnNegativeAndInfinite)
{
    struct Case
    {
        const char* name;
        std::vector<double> rejected;
    };
    const std::vector<Case> cases{{"向きが合った時の返る速さの倍率", {0.0, -1.0, 1.0e39}},
                                  {"ずらした時の演出の強さの倍率", {-1.0, 1.0e39}}};
    for (const Case& c : cases)
    {
        SCOPED_TRACE(c.name);
        PlayerParams params;
        const NS::FieldDesc* field = NS::FindField(params.GetReflection(), c.name);
        ASSERT_NE(field, nullptr);
        float before = 0.0f;
        field->get(&params, &before);
        for (const double value : c.rejected)
        {
            SCOPED_TRACE(value);
            EXPECT_EQ(NS::ApplyJsonFields(&params, nlohmann::json{{c.name, value}}), 0u);
            float after = 0.0f;
            field->get(&params, &after);
            EXPECT_EQ(after, before);
        }
    }
    PlayerParams params;
    const NS::FieldDesc* effect = NS::FindField(params.GetReflection(), "ずらした時の演出の強さの倍率");
    ASSERT_NE(effect, nullptr);
    EXPECT_EQ(NS::ApplyJsonFields(&params, nlohmann::json{{"ずらした時の演出の強さの倍率", 0.0}}), 0u);
    float written = 1.0f;
    effect->get(&params, &written);
    EXPECT_EQ(written, 0.0f);
}

// 画面で同じに見える角度の差は、負と無限大を読むと今の値を残す
TEST(PlayerAirDashTest, ReboundScreenTieFieldKeepsTheValueOnNegativeAndInfinite)
{
    PlayerParams params;
    const NS::FieldDesc* field = NS::FindField(params.GetReflection(), "画面で同じに見える角度の差");
    ASSERT_NE(field, nullptr);
    float before = 0.0f;
    field->get(&params, &before);
    for (const double value : {-1.0, 1.0e39})
    {
        SCOPED_TRACE(value);
        EXPECT_EQ(NS::ApplyJsonFields(&params, nlohmann::json{{"画面で同じに見える角度の差", value}}), 0u);
        float after = 0.0f;
        field->get(&params, &after);
        EXPECT_EQ(after, before);
    }
}

// フィールド「エアダッシュのフレーム数」が 0 の自機は、押してもエアダッシュに入らない
TEST(PlayerAirDashTest, NoDashWithZeroAirDashFrames)
{
    ExpectNoDashOnPress();
}

// .actor に動作 "AirDash" が無くても、ダッシュはフィールドのフレーム数だけ続いて終わる
TEST(PlayerAirDashTest, TheDashRunsItsFramesWithoutItsAction)
{
    const ScopedActorFileEdit removed("PlayerActor", [](nlohmann::json& actorFile) {
        std::vector<NS::ActorActionInfo> actions = NS::ReadActorActions("PlayerActor", actorFile);
        std::erase_if(actions, [](const NS::ActorActionInfo& action) { return action.name == "AirDash"; });
        NS::WriteActorActions(actorFile, actions);
    });
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const TestLogCapture log;
    (void)player->States().Change<AirDashPlayerState>();
    ASSERT_TRUE(player->IsAirDashing());
    player->Update(false);
    EXPECT_TRUE(player->IsAirDashing());
    for (int step = 0; step < AirDashFrames(player) + 1 && player->IsAirDashing(); ++step)
    {
        player->Update(false);
    }
    EXPECT_FALSE(player->IsAirDashing());
}

// 途中でフィールド「エアダッシュのフレーム数」を書き換えても、そのダッシュの速さは始めた時のまま
TEST(PlayerAirDashTest, TheDashSpeedHoldsWhenTheLengthChangesMidway)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    ASSERT_GT(AirDashFrames(player), 10);
    const float speed = DashSpeed(player);
    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    player->Update(false);
    ASSERT_TRUE(player->IsAirDashing());
    SetAirDashFrames(player, 10);
    player->Update(false);
    ASSERT_TRUE(player->IsAirDashing());
    EXPECT_NEAR(player->CharaCtrl().Velocity().x, speed, 1.0e-3f);
}

// 途中で動作が止まっても、ダッシュはフィールドのフレーム数で終わる
TEST(PlayerAirDashTest, TheDashEndsEvenIfTheActionIsReloadedMidway)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const int length = AirDashFrames(player);
    ASSERT_GT(length, 1);
    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    player->Update(false);
    ASSERT_TRUE(player->IsAirDashing());
    player->ReloadActions();
    for (int step = 0; step < length + 1 && player->IsAirDashing(); ++step)
    {
        player->Update(false);
    }
    EXPECT_FALSE(player->IsAirDashing());
}

TEST(PlayerAirDashTest, HittingAWallReboundsStraightBackAtTheFullSpeed)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const float speed = FirstReboundSpeed(player);

    ASSERT_TRUE(DashIntoFrontWall(player));
    const NS::Vector3 velocity = player->CharaCtrl().Velocity();
    EXPECT_NEAR(velocity.x, 0.0f, 1.0e-3f);
    EXPECT_NEAR(velocity.y, 0.0f, 1.0e-3f);
    EXPECT_NEAR(velocity.z, -speed, 1.0e-3f);
}

// 出荷する自機の値では、止まった所から壁へ当てた 1 回目の反発速度は、フィールド「反発速度の上限」の 22 m/s
TEST(PlayerAirDashTest, ShippedValuesCapTheFirstReboundSpeed)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    ASSERT_TRUE(DashIntoFrontWall(player));
    EXPECT_NEAR(player->CharaCtrl().Velocity().Length(), 22.0f, 0.1f);
}

TEST(PlayerAirDashTest, NoDashDuringTheLockThenOneDashInTheSteerStage)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    // エアダッシュを受けるまでの待ちを 0 にして、操作なしのフレーム数だけでダッシュを止める事を見る
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"反動の後にエアダッシュを受けるまでのフレーム数", 0}}),
              0u);
    const nlohmann::json fields = ParamsFields(player);
    ASSERT_TRUE(DashIntoFrontWall(player));

    player->Update(false);
    player->Update(true);
    EXPECT_TRUE(player->IsDashRebounding());
    EXPECT_FALSE(player->IsAirDashing());

    // 当たりのヒットストップの間は反動のフレーム数が進まないので、反動のフレーム数で待つ
    const int lock = fields.at("反動の操作なしのフレーム数").get<int>();
    for (int frame = 0; frame < 60 && player->AirDash().ReboundFrames() <= lock; ++frame)
    {
        player->Update(false);
    }
    player->Update(true);
    EXPECT_TRUE(player->IsAirDashing());

    for (int frame = 0; frame < AirDashFrames(player) + 1; ++frame)
    {
        player->Update(false);
    }
    ASSERT_FALSE(player->IsAirDashing());
    player->Update(true);
    EXPECT_FALSE(player->IsAirDashing());
}

namespace
{
    constexpr int DASH_WAIT_LOCK_FRAMES = 9;
    constexpr int DASH_WAIT_FRAMES = 18;

    // 操作なしを 9、エアダッシュを受けるまでを 18 にして前の壁で反動させる
    PlayerActor* PlaceReboundingWithTheDashWait(NS::Scene& scene)
    {
        PlayerActor* player = PlaceFloatingPlayer(scene);
        if (player == nullptr)
        {
            return nullptr;
        }
        AddFrontWall(scene);
        EXPECT_EQ(NS::ApplyJsonFields(&player->Params(),
                                      nlohmann::json{{"反動の操作なしのフレーム数", DASH_WAIT_LOCK_FRAMES},
                                                     {"反動の後にエアダッシュを受けるまでのフレーム数", DASH_WAIT_FRAMES},
                                                     {"反動の補正が終わるフレーム数", 36}}),
                  0u);
        EXPECT_TRUE(DashIntoFrontWall(player));
        return player;
    }

    // 反動のフレーム数が reboundFrames の時に 1 回だけ押して、エアダッシュに入ったか
    bool DashesOnAPressAtReboundFrame(int reboundFrames)
    {
        NS::Scene scene;
        PlayerActor* player = PlaceReboundingWithTheDashWait(scene);
        if (player == nullptr)
        {
            return false;
        }
        for (int frame = 0; frame < 120 && player->AirDash().ReboundFrames() < reboundFrames; ++frame)
        {
            player->Update(false);
        }
        EXPECT_EQ(player->AirDash().ReboundFrames(), reboundFrames);
        EXPECT_TRUE(player->IsDashRebounding());
        player->Update(true);
        return player->IsAirDashing();
    }
}

// 操作なしの段が明けても、エアダッシュを受けるまでのフレーム数を過ぎるまではダッシュを出さず、反動で飛び続ける
TEST(PlayerAirDashTest, NoDashUntilTheDashWaitEvenAfterTheLock)
{
    NS::Scene scene;
    PlayerActor* player = PlaceReboundingWithTheDashWait(scene);
    ASSERT_NE(player, nullptr);
    for (int frame = 0; frame < 60 && player->AirDash().ReboundFrames() <= DASH_WAIT_LOCK_FRAMES; ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsDashRebounding());
    // 操作なしの段の後から待ちの最後のフレームまで、1 フレームおきに押してもダッシュしない
    for (int frame = 0; frame < 60 && player->AirDash().ReboundFrames() < DASH_WAIT_FRAMES; ++frame)
    {
        player->Update(frame % 2 == 0);
        ASSERT_FALSE(player->IsAirDashing()) << "反動の " << player->AirDash().ReboundFrames() << " フレーム目";
        ASSERT_TRUE(player->IsDashRebounding());
    }

    // 境界を両側から見る。待ちのフレーム数ちょうどの押しは受けず、次のフレームの押しから受ける
    EXPECT_FALSE(DashesOnAPressAtReboundFrame(DASH_WAIT_LOCK_FRAMES + 1));
    EXPECT_FALSE(DashesOnAPressAtReboundFrame(DASH_WAIT_FRAMES));
    EXPECT_TRUE(DashesOnAPressAtReboundFrame(DASH_WAIT_FRAMES + 1));
}

TEST(PlayerAirDashTest, GroundReboundStillLocksTheDashWhileTheCountIsBack)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    AddBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, NS::Vector3{50.0f, 0.5f, 50.0f});
    player->Transform().SetPosition(NS::Vector3{0.0f, 0.9f, 0.0f});
    for (int frame = 0; frame < 5; ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->CharaCtrl().IsGrounded());
    ASSERT_TRUE(DashIntoFrontWall(player));

    player->Update(false);
    EXPECT_EQ(player->AirDash().Remaining(), 1);
    player->Update(true);
    EXPECT_TRUE(player->IsDashRebounding());
    EXPECT_FALSE(player->IsAirDashing());
}

TEST(PlayerAirDashTest, LandingRestoresTheDash)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, NS::Vector3{50.0f, 0.5f, 50.0f});

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    for (int frame = 0; frame < 240 && !player->CharaCtrl().IsGrounded(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->CharaCtrl().IsGrounded());
    player->Update(false);
    EXPECT_EQ(player->AirDash().Remaining(), 1);
}

TEST(PlayerAirDashTest, SteeringNeverTurnsMoreThanTheLimit)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const nlohmann::json fields = ParamsFields(player);
    ASSERT_TRUE(DashIntoFrontWall(player));
    // ヒットストップ中にスティックを入力すると入力補正になるので、操作なしの期間が終わってから測る
    const int lock = fields.at("反動の操作なしのフレーム数").get<int>();
    for (int frame = 0; frame < 60 && player->AirDash().ReboundFrames() <= lock; ++frame)
    {
        player->Update(false);
    }
    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    const int frames = fields.at("反動の補正が終わるフレーム数").get<int>();
    float largest = 0.0f;
    for (int frame = 0; frame < frames && player->IsDashRebounding(); ++frame)
    {
        player->Update(false);
        // 曲げは速度の全部を回すので、真後ろへ返る縦の面から外れた角度で測る
        const NS::Vector3 velocity = player->CharaCtrl().Velocity();
        largest = std::max(largest, std::asin(std::abs(velocity.x) / velocity.Length()));
    }
    const float limit = ReboundFunc::DirectionStepRadians(fields.at("向きの表の分割数").get<int>()) *
                        fields.at("曲げの上限の段の割合").get<float>();
    EXPECT_GT(largest, 0.0f);
    EXPECT_LE(largest, limit + 1.0e-3f);
}

TEST(PlayerAirDashTest, HoldingForwardThroughTheSteerStageBendsUpNotSideways)
{
    const auto steer = [](const NS::Vector3& desired, float scale) {
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        AddFrontWall(scene);
        const nlohmann::json fields = ParamsFields(player);
        EXPECT_TRUE(DashIntoFrontWall(player));
        const int lock = fields.at("反動の操作なしのフレーム数").get<int>();
        for (int frame = 0; frame < 60 && player->AirDash().ReboundFrames() <= lock; ++frame)
        {
            player->Update(false);
        }
        MoveStick(player, desired, scale);
        const int end = fields.at("反動の補正が終わるフレーム数").get<int>();
        for (int frame = 0; frame < 120 && player->AirDash().ReboundFrames() + 3 < end; ++frame)
        {
            player->Update(false);
        }
        return player->CharaCtrl().Velocity();
    };
    const NS::Vector3 released = steer(NS::Vector3{}, 0.0f);
    NS::Vector3 forward{-0.3f, 0.0f, 1.0f};
    forward.Normalize();
    const NS::Vector3 held = steer(forward, 1.0f);

    const float sideways = std::atan2(std::abs(held.x), -held.z);
    EXPECT_LT(sideways, NS::ToRadians(NS::Degrees{10.0f}).value);
    EXPECT_GT(held.y, released.y);
}

namespace
{
    FollowCameraActor* PlaceFollowCamera(NS::Scene& scene, const PlayerActor* player, nlohmann::json fields)
    {
        FollowCameraActor* camera =
            SpawnFromActorFile<FollowCameraActor>(scene, "FollowCameraActor");
        if (camera == nullptr || player == nullptr)
        {
            return nullptr;
        }
        fields["追従対象"] = nlohmann::json{{"ref", player->Id()}};
        EXPECT_EQ(NS::ApplyJsonFields(&camera->Vcam(), fields), 0u);
        camera->ResolveActorRefs();
        return camera;
    }

    // 自機を止めたまま、仮想カメラだけを frames フレーム進める
    void TickCameras(NS::Scene& scene, int frames)
    {
        for (int frame = 0; frame < frames; ++frame)
        {
            scene.GetCameraManager()->Update();
        }
    }

    NS::CameraPose PoseOf(const FollowCameraActor* camera)
    {
        return camera->Vcam().EvaluatePose(1.0f);
    }
}

TEST(PlayerAirDashTest, CameraStateDuringDashAndTerrainRebound)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    // 帯を細くして、止めた自機でも帯の中心のずれが注視点に出るようにする
    const FollowCameraActor* leaning = PlaceFollowCamera(
        scene, player, nlohmann::json{{"反動の間の上下の帯", 0.01f}, {"反動の縦の向きで帯をずらす割合", 1.0f}});
    const FollowCameraActor* flat = PlaceFollowCamera(
        scene, player, nlohmann::json{{"反動の間の上下の帯", 0.01f}, {"反動の縦の向きで帯をずらす割合", 0.0f}});
    ASSERT_NE(leaning, nullptr);
    ASSERT_NE(flat, nullptr);
    TickCameras(scene, 180);
    const float base = PoseOf(leaning).fovY.value;
    const float widen = NS::DegreesToRadians(
        NS::SerializeSubObjFields(&leaning->Vcam()).at("速い間に広げる視野角").get<float>());
    ASSERT_GT(widen, 0.0f);

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    TickCameras(scene, 180);
    EXPECT_NEAR(PoseOf(leaning).fovY.value, base + widen, 1.0e-3f);
    EXPECT_NEAR((PoseOf(leaning).target - PoseOf(flat).target).Length(), 0.0f, 1.0e-5f);

    MoveStick(player, NS::Vector3{}, 0.0f);
    for (int frame = 0; frame < 30 && !player->IsDashRebounding(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsDashRebounding());
    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    for (int frame = 0; frame < 30 && player->AirDash().LastRebound().shifted.y <= 0.5f; ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsDashRebounding());
    ASSERT_GT(player->AirDash().LastRebound().shifted.y, 0.5f);
    TickCameras(scene, 180);
    EXPECT_NEAR(PoseOf(leaning).fovY.value, base + widen, 1.0e-3f);
    EXPECT_GT(PoseOf(leaning).target.y, PoseOf(flat).target.y + 0.1f);

    player->ResetState();
    TickCameras(scene, 180);
    EXPECT_NEAR(PoseOf(leaning).fovY.value, base, 1.0e-3f);
}

TEST(PlayerAirDashTest, TiltAfterTheHitShiftsTheReboundOneStep)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const int lock = ParamsFields(player).at("反動の操作なしのフレーム数").get<int>();
    ASSERT_TRUE(DashIntoFrontWall(player));
    ASSERT_NEAR(player->AirDash().LastRebound().shifted.y, 0.0f, 1.0e-3f);

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    for (int frame = 0; frame < 60 && player->AirDash().ReboundFrames() <= lock; ++frame)
    {
        player->Update(false);
    }
    const NS::Vector3 shifted = player->AirDash().LastRebound().shifted;
    EXPECT_NEAR(shifted.y, std::sqrt(0.5f), 1.0e-3f);
    EXPECT_NEAR(shifted.z, -std::sqrt(0.5f), 1.0e-3f);
    EXPECT_GT(player->CharaCtrl().Velocity().y, 0.0f);
}

TEST(PlayerAirDashTest, HoldingTheDashStickThroughTheHitShiftsTheReboundOneStep)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const int lock = ParamsFields(player).at("反動の操作なしのフレーム数").get<int>();

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    player->Update(true);
    for (int frame = 0; frame < 30 && !player->IsDashRebounding(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsDashRebounding());
    for (int frame = 0; frame < 60 && player->AirDash().ReboundFrames() <= lock; ++frame)
    {
        player->Update(false);
    }
    const NS::Vector3 shifted = player->AirDash().LastRebound().shifted;
    EXPECT_NEAR(shifted.y, std::sqrt(0.5f), 1.0e-3f);
    EXPECT_NEAR(shifted.z, -std::sqrt(0.5f), 1.0e-3f);
}

TEST(PlayerAirDashTest, TiltAfterTheReleaseDoesNotShift)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const int lock = ParamsFields(player).at("反動の操作なしのフレーム数").get<int>();
    ASSERT_TRUE(DashIntoFrontWall(player));
    for (int frame = 0; frame < 60 && player->IsHitStopping(); ++frame)
    {
        player->Update(false);
    }
    player->Update(false);
    ASSERT_GT(player->AirDash().ReboundFrames(), 0);
    ASSERT_LE(player->AirDash().ReboundFrames(), lock);

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    for (int frame = 0; frame < 60 && player->AirDash().ReboundFrames() <= lock; ++frame)
    {
        player->Update(false);
    }
    EXPECT_NEAR(player->AirDash().LastRebound().shifted.y, 0.0f, 1.0e-3f);
}

// スティックを動かさなければ、当たったフレームを入れて最短のフレーム数だけ止まる
TEST(PlayerAirDashTest, StillStickStopsTheReboundForTheShortestFrames)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const int shortest = ParamsFields(player).at("反動の止めの最短のフレーム数").get<int>();
    ASSERT_GT(shortest, 1);
    ASSERT_TRUE(DashIntoFrontWall(player));

    EXPECT_EQ(CountReboundStopFrames(player, false), shortest);
}

// ヒットストップ中にスティックを動かし続けると、止めは上限のフレーム数まで延び、それより延びない
TEST(PlayerAirDashTest, MovingStickExtendsTheReboundStopUpToTheLimit)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const int longest = ParamsFields(player).at("反動の止めの最短のフレーム数").get<int>() + 7;
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"反動の止めの上限のフレーム数", longest}}), 0u);
    ASSERT_TRUE(DashIntoFrontWall(player));

    EXPECT_EQ(CountReboundStopFrames(player, true), longest);
}

// 既定の調整値では、ヒットストップ中にスティックを動かし続けても、ヒットストップは最短のフレーム数で終わる
TEST(PlayerAirDashTest, MovingStickDoesNotExtendTheReboundStopByDefault)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const int shortest = ParamsFields(player).at("反動の止めの最短のフレーム数").get<int>();
    ASSERT_TRUE(DashIntoFrontWall(player));

    EXPECT_EQ(CountReboundStopFrames(player, true), shortest);
}

TEST(PlayerAirDashTest, HeldStickThroughTheHitStopsTheReboundForTheShortestFrames)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const int shortest = ParamsFields(player).at("反動の止めの最短のフレーム数").get<int>();

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    player->Update(true);
    for (int frame = 0; frame < 30 && !player->IsDashRebounding(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsDashRebounding());

    EXPECT_EQ(CountReboundStopFrames(player, false), shortest);
}

// 最短が 1 で当たったフレームの後に止めが残らなくても、スティックを動かせば上限まで止める
TEST(PlayerAirDashTest, MovingStickExtendsTheReboundStopEvenWhenTheShortestIsOne)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const int longest = 12;
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                  nlohmann::json{{"反動の止めの最短のフレーム数", 1},
                                                 {"反動の止めの上限のフレーム数", longest}}),
              0u);
    ASSERT_TRUE(DashIntoFrontWall(player));
    ASSERT_FALSE(player->IsHitStopping());

    // 当たったフレームの後は止まっていないので、動かした最初のフレームから止める
    int stopped = 1;
    for (int frame = 0; frame < 60; ++frame)
    {
        NS::Vector3 tilt{1.0f, 0.0f, 0.0f};
        if (frame % 2 == 0)
        {
            tilt = NS::Vector3{0.8f, 0.0f, 0.6f};
        }
        MoveStick(player, tilt, 1.0f);
        const NS::Vector3 before = player->Transform().Position();
        player->Update(false);
        if (player->Transform().Position() != before)
        {
            break;
        }
        ++stopped;
    }
    EXPECT_EQ(stopped, longest);
}

TEST(PlayerAirDashTest, MatchingAtTheReleaseTurnsTheWeakReactionIntoTheFullOne)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const NS::Quaternion turn = NS::Quaternion::CreateFromAxisAngle(NS::Vector3::UnitY, NS::PI * 40.0f / 180.0f);
    scene.Physics().AddBox(NS::MakeOBB(NS::Vector3{0.0f, 5.0f, 3.5f}, turn, NS::Vector3{20.0f, 20.0f, 0.5f}),
                           NS::Phys::TERRAIN_OBJECT_LAYER);
    const float full = ParamsFields(player).at("全部返ったに数える当て方の下限").get<float>();
    // 合った時だけ速さが上がる倍率にして、合ったかを反発速度で見分ける
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"向きが合った時の返る速さの倍率", 1.5f}}), 0u);
    ASSERT_TRUE(DashIntoFrontWall(player));
    ASSERT_LT(player->AirDash().LastRebound().facing, full);
    const float hitSpeed = player->AirDash().LastRebound().speed;
    ASSERT_TRUE(player->GetActorAction()->IsCuePlaying("地形の反動[弱い]"));

    // 反発方向の水平の向きへ倒すと、画面で同じ向きに見えるので合う
    NS::Vector3 assigned = player->AirDash().LastRebound().assigned;
    assigned.y = 0.0f;
    ASSERT_TRUE(NS::HasPositiveMagnitude(assigned.Length()));
    assigned.Normalize();
    MoveStick(player, assigned, 1.0f);
    for (int frame = 0; frame < 60 && player->IsHitStopping(); ++frame)
    {
        player->Update(false);
    }
    player->Update(false);
    ASSERT_GT(player->AirDash().LastRebound().speed, hitSpeed);
    EXPECT_TRUE(player->GetActorAction()->IsCuePlaying("地形の反動[全部]"));
    EXPECT_FALSE(player->GetActorAction()->IsCuePlaying("地形の反動[弱い]"));
}

// 登れない 45°の坂から離れる向きへ曲げた反動は、最初の移動で記録の向きと速さのまま飛ぶ
TEST(PlayerAirDashTest, ReboundLeavingASteepSlopeKeepsTheChosenVelocity)
{
    NS::Scene scene;
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "PlayerActor", 1);
    scene.ResetFromJson(doc);
    ASSERT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 6.34f, -5.0f}, NS::Vector3{0.0f, 5.0f, 0.0f}), nullptr);
    PlayerActor* player = static_cast<PlayerActor*>(scene.Actors().FindByActorId(1));
    ASSERT_NE(player, nullptr);
    player->Transform().SetPosition(NS::Vector3{0.0f, 5.0f, 0.0f});
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                  nlohmann::json{{"反動の向きを反射から決める", false}, {"エアダッシュの重力", 0.0f}}),
              0u);
    const NS::Quaternion tilt = NS::Quaternion::CreateFromAxisAngle(NS::Vector3::UnitX, -NS::PI / 4.0f);
    scene.Physics().AddBox(NS::MakeOBB(NS::Vector3{0.0f, 5.0f, 4.5f}, tilt, NS::Vector3{20.0f, 0.5f, 20.0f}),
                           NS::Phys::TERRAIN_OBJECT_LAYER);

    const float yaw = NS::PI * 25.0f / 180.0f;
    MoveStick(player, NS::Vector3{std::sin(yaw), 0.0f, std::cos(yaw)}, 1.0f);
    player->Update(true);
    for (int frame = 0; frame < 30 && !player->IsDashRebounding(); ++frame)
    {
        player->Update(true);
    }
    ASSERT_TRUE(player->IsDashRebounding());
    for (int frame = 0; frame < 60 && player->IsHitStopping(); ++frame)
    {
        player->Update(false);
    }
    player->Update(false);

    const TerrainReboundRecord& hit = player->AirDash().LastRebound();
    ASSERT_GT(AngleBetween(hit.assigned, hit.shifted), 1.0e-3f);
    ASSERT_GT(hit.shifted.z, 0.1f);
    const NS::Vector3 velocity = player->CharaCtrl().Velocity();
    EXPECT_NEAR(velocity.x, hit.shifted.x * hit.speed, 0.01f);
    EXPECT_NEAR(velocity.y, hit.shifted.y * hit.speed, 0.01f);
    EXPECT_NEAR(velocity.z, hit.shifted.z * hit.speed, 0.01f);
}

// ヒットストップ中に動かして最後に倒した向きを、ヒットストップ終了フレームに選ぶ
TEST(PlayerAirDashTest, TiltDuringTheStopShiftsTheReboundAtTheRelease)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    // 動かしている 6 フレームの間、止めが続くようにする
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"反動の止めの上限のフレーム数", 12}}), 0u);
    ASSERT_TRUE(DashIntoFrontWall(player));
    const NS::Vector3 before = player->CharaCtrl().Velocity();

    for (int frame = 0; frame < 6; ++frame)
    {
        const float angle = NS::PI * 0.5f * static_cast<float>(frame + 1) / 6.0f;
        MoveStick(player, NS::Vector3{std::cos(angle), 0.0f, std::sin(angle)}, 1.0f);
        player->Update(false);
        ASSERT_TRUE(player->IsHitStopping());
        // ヒットストップ中は向きを選ばないので、速度は当たったフレームのまま
        EXPECT_EQ(player->CharaCtrl().Velocity(), before);
    }
    for (int frame = 0; frame < 60 && player->IsHitStopping(); ++frame)
    {
        player->Update(false);
    }
    player->Update(false);
    const NS::Vector3 shifted = player->AirDash().LastRebound().shifted;
    EXPECT_NEAR(shifted.y, std::sqrt(0.5f), 1.0e-3f);
    EXPECT_NEAR(shifted.z, -std::sqrt(0.5f), 1.0e-3f);
    EXPECT_GT(player->CharaCtrl().Velocity().y, 0.0f);
}

TEST(PlayerAirDashTest, PressFrameCurlsIntoTheBall)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    ASSERT_FALSE(player->IsCurled());

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    EXPECT_TRUE(player->IsCurled());
}

TEST(PlayerAirDashTest, PressInTheAirKeepsTheBallAtTheBodyCenter)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    ASSERT_FALSE(player->CharaCtrl().IsGrounded());
    const float before = player->Transform().Position().y;

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    ASSERT_TRUE(player->IsCurled());
    EXPECT_NEAR(player->Transform().Position().y, before, 1.0e-3f);
}

// ダッシュの間も地形の反動の間も、モデルの前 (-Z) を今の進む向きへ向ける
TEST(PlayerAirDashTest, ModelFacesTheVelocityDuringTheDashAndTheRebound)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const NS::Model* model = player->GetModel();
    ASSERT_NE(model, nullptr);
    const auto modelForward = [model] {
        return NS::Vector3::Transform(NS::Vector3{0.0f, 0.0f, -1.0f}, model->LocalRotation());
    };

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    player->Update(false);
    ASSERT_TRUE(player->IsAirDashing());
    EXPECT_NEAR(modelForward().x, 0.0f, 1.0e-3f);
    EXPECT_NEAR(modelForward().z, 1.0f, 1.0e-3f);

    // 反発した後、ヒットストップが終わったら反発方向へ向く
    for (int frame = 0; frame < 60 && !(player->IsDashRebounding() && player->Motion().canMoveBody); ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsDashRebounding());
    player->Update(false);
    ASSERT_TRUE(player->IsDashRebounding());
    EXPECT_NEAR(modelForward().x, 0.0f, 1.0e-3f);
    EXPECT_NEAR(modelForward().z, -1.0f, 1.0e-3f);

    // やり直しは前のプレイの向きを残さない
    player->GetModel()->SnapLocalRotation(
        NS::Quaternion::CreateFromAxisAngle(NS::Vector3::UnitY, NS::ToRadians(NS::Degrees{90.0f}).value));
    ASSERT_GT(std::abs(modelForward().x), 0.9f);
    player->ResetState();
    EXPECT_NEAR(modelForward().x, 0.0f, 1.0e-3f);
    EXPECT_NEAR(modelForward().z, -1.0f, 1.0e-3f);
}

TEST(PlayerAirDashTest, BallStaysCurledInTheAirAndUncurlsAfterLanding)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, NS::Vector3{50.0f, 0.5f, 50.0f});

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    for (int frame = 0; frame < 60 && player->IsAirDashing(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_FALSE(player->IsAirDashing());
    ASSERT_FALSE(player->CharaCtrl().IsGrounded());
    EXPECT_TRUE(player->IsCurled());

    for (int frame = 0; frame < 240 && !player->CharaCtrl().IsGrounded(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->CharaCtrl().IsGrounded());
    player->Update(false);
    EXPECT_FALSE(player->IsCurled());
}

TEST(PlayerAirDashTest, ResetStateEndsTheReboundAndRestoresTheDash)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    ASSERT_TRUE(DashIntoFrontWall(player));

    player->ResetState();
    EXPECT_FALSE(player->IsDashRebounding());
    EXPECT_FALSE(player->IsAirDashing());
    EXPECT_EQ(player->AirDash().Remaining(), 1);
}

TEST(PlayerAirDashTest, AirControlComesBackGraduallyAfterTheDash)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const nlohmann::json fields = ParamsFields(player);
    const float fullDrag = fields.at("曲がる時の抵抗").get<float>() * NS::FrameTimer::FixedDelta();

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    for (int frame = 0; frame < 60 && player->IsAirDashing(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_FALSE(player->IsAirDashing());

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    float before = player->CharaCtrl().Velocity().z;
    player->Update(false);
    const float first = before - player->CharaCtrl().Velocity().z;
    before = player->CharaCtrl().Velocity().z;
    for (int frame = 0; frame < 4; ++frame)
    {
        before = player->CharaCtrl().Velocity().z;
        player->Update(false);
    }
    const float later = before - player->CharaCtrl().Velocity().z;

    EXPECT_LT(first, fullDrag * 0.25f);
    EXPECT_GT(later, first);
    EXPECT_LE(later, fullDrag + 1.0e-4f);
}

TEST(PlayerAirDashTest, PlainFallHasFullAirControlFromTheFirstFrame)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const float full = ParamsFields(player).at("空中の加速度").get<float>() * NS::FrameTimer::FixedDelta();
    player->Update(false);
    player->Update(false);

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    const float before = player->CharaCtrl().Velocity().x;
    player->Update(false);
    EXPECT_NEAR(player->CharaCtrl().Velocity().x - before, full, 1.0e-3f);
}

// 空中の操作は、反動の入力と同じ数の向きへスティックをそろえて加速する
TEST(PlayerAirDashTest, AirControlSnapsTheStickToTheReboundStickDivisions)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    ASSERT_EQ(ParamsFields(player).at("反動の入力を読む向きの数").get<int>(), 16);
    player->Update(false);
    player->Update(false);

    const float tilt = NS::ToRadians(NS::Degrees{33.0f}).value;
    MoveStick(player, NS::Vector3{std::sin(tilt), 0.0f, std::cos(tilt)}, 1.0f);
    const NS::Vector3 before = player->CharaCtrl().Velocity();
    player->Update(false);
    const NS::Vector3 added = player->CharaCtrl().Velocity() - before;
    const float addedDegrees = NS::ToDegrees(NS::Radians{std::atan2(added.x, added.z)}).value;
    EXPECT_NEAR(addedDegrees, 22.5f, 0.1f);
}

// 空中の操作は、カメラで世界へ回した後の向きをそろえる
TEST(PlayerAirDashTest, AirControlSnapsInTheWorldWhateverTheCameraYaw)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    player->Update(false);
    player->Update(false);

    const float camera = NS::ToRadians(NS::Degrees{10.0f}).value;
    player->Input().SetCameraForward(NS::Vector3{std::sin(camera), 0.0f, std::cos(camera)});
    player->Input().SetStick(0.0f, 1.0f);
    const NS::Vector3 before = player->CharaCtrl().Velocity();
    player->Update(false);
    const NS::Vector3 added = player->CharaCtrl().Velocity() - before;
    const float addedDegrees = NS::ToDegrees(NS::Radians{std::atan2(added.x, added.z)}).value;
    EXPECT_NEAR(addedDegrees, 0.0f, 0.1f);
}

TEST(PlayerAirDashTest, WallAheadShowsTheBounceArrowBeforeTheDash)
{
    // 押す前から、倒している向きの壁に当たる点へ、当て方の向きと曲げられる先の矢印を出す
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    player->Update(false);
    ASSERT_FALSE(player->IsAirDashing());

    const ReboundPreviewArrows* arrows = player->ReboundIndicator().ShownArrows();
    ASSERT_NE(arrows, nullptr);
    EXPECT_NEAR(arrows->origin.z, 3.0f, 1.0e-2f);
    EXPECT_NEAR(arrows->assigned.z, -1.0f, 1.0e-3f) << "正面の壁は真後ろへ返る";
    EXPECT_FALSE(arrows->choices.empty());
    for (const NS::Vector3& choice : arrows->choices)
    {
        EXPECT_LT(choice.z, 0.0f) << "曲げられる先も壁から離れる";
    }
}

TEST(PlayerAirDashTest, NoWallWithinTheDashDistanceHidesTheBounceArrow)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    MoveStick(player, NS::Vector3{0.0f, 0.0f, -1.0f}, 1.0f);
    player->Update(false);
    EXPECT_EQ(player->ReboundIndicator().ShownArrows(), nullptr);
}

TEST(PlayerAirDashTest, BounceArrowFollowsTheDashDirectionDuringTheDash)
{
    // 出した後は、倒し直しても出た向きの先の壁を指し続ける
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    MoveStick(player, NS::Vector3{0.0f, 0.0f, -1.0f}, 1.0f);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    const ReboundPreviewArrows* arrows = player->ReboundIndicator().ShownArrows();
    ASSERT_NE(arrows, nullptr);
    EXPECT_NEAR(arrows->origin.z, 3.0f, 1.0e-2f);
}

TEST(PlayerAirDashTest, BounceArrowFollowsTheVelocityWhileTheDashSlidesAlongAWall)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const float radius = player->CharaCtrl().CapsuleRadius();
    const float sideFace = radius + 0.05f;
    AddBox(scene, NS::Vector3{sideFace + 0.5f, 5.0f, 0.0f}, NS::Vector3{0.5f, 20.0f, 20.0f});
    const float angle = NS::ToRadians(NS::Degrees{8.0f}).value;
    MoveStick(player, NS::Vector3{std::sin(angle), 0.0f, std::cos(angle)}, 1.0f);
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());

    for (int frame = 0; frame < 30 && player->IsAirDashing() && player->Transform().Position().z < 1.0f; ++frame)
    {
        player->Update(true);
    }
    ASSERT_TRUE(player->IsAirDashing());
    const NS::Vector3 position = player->Transform().Position();
    ASSERT_NEAR(position.x, sideFace - radius, 2.0e-2f) << "横の壁に沿って滑っている";
    ASSERT_NEAR(player->CharaCtrl().Velocity().x, 0.0f, 1.0e-2f) << "滑る間の速度は壁に沿う";

    const ReboundPreviewArrows* arrows = player->ReboundIndicator().ShownArrows();
    ASSERT_NE(arrows, nullptr);
    EXPECT_NEAR(arrows->origin.z, 3.0f, 1.0e-2f);
    EXPECT_NEAR(arrows->origin.x, position.x, 5.0e-2f) << "出た向きのままなら、横へずれた所を指す";
}

TEST(PlayerAirDashTest, WallBeyondTheDashReachShowsNoArrowBeforeOrDuringTheDash)
{
    // フィールド「エアダッシュの距離」の 1.5 倍先の壁には届かず反動にならないので、押す前もダッシュの間も矢印を出さない
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const float distance = ParamsFields(player).at("エアダッシュの距離").get<float>();
    const float wallFace = player->Transform().Position().z + distance * 1.5f;
    AddBox(scene, NS::Vector3{0.0f, 5.0f, wallFace + 0.5f}, NS::Vector3{20.0f, 20.0f, 0.5f});

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    player->Update(false);
    EXPECT_EQ(player->ReboundIndicator().ShownArrows(), nullptr) << "押す前";
    player->Update(true);
    ASSERT_TRUE(player->IsAirDashing());
    int frame = 0;
    while (player->IsAirDashing() && frame < AirDashFrames(player) + 1)
    {
        EXPECT_EQ(player->ReboundIndicator().ShownArrows(), nullptr) << "ダッシュの " << frame << " フレーム目";
        player->Update(true);
        ++frame;
    }
}

TEST(PlayerAirDashTest, ArrowStaysThroughTheReboundStopUntilTheDirectionIsChosen)
{
    // ヒットストップ中はスティックで向きを選ぶ時なので、当たった面の矢印を出し続ける
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    ASSERT_TRUE(DashIntoFrontWall(player));

    const ReboundPreviewArrows* arrows = player->ReboundIndicator().ShownArrows();
    ASSERT_NE(arrows, nullptr) << "当たったフレーム";
    const NS::Vector3 assigned = player->AirDash().LastRebound().assigned;
    EXPECT_NEAR(arrows->assigned.x, assigned.x, 1.0e-3f);
    EXPECT_NEAR(arrows->assigned.z, assigned.z, 1.0e-3f);
    EXPECT_NEAR(arrows->origin.z, 3.0f, 1.0e-1f);
    EXPECT_FALSE(arrows->choices.empty());

    // 当たったフレームを入れて、止めの最短のフレーム数の間は出し続ける
    const int stopFrames = ParamsFields(player).at("反動の止めの最短のフレーム数").get<int>();
    int shownFrames = 1;
    while (shownFrames < 30)
    {
        player->Update(true);
        if (player->ReboundIndicator().ShownArrows() == nullptr)
        {
            break;
        }
        ++shownFrames;
    }
    EXPECT_GE(shownFrames, stopFrames);
    EXPECT_LT(shownFrames, 30) << "向きを選んだ後も消えない";
    EXPECT_TRUE(player->IsDashRebounding());
    EXPECT_LT(player->CharaCtrl().Velocity().z, 0.0f) << "消えた時には壁から離れて飛んでいる";
}

namespace
{
    // 表の向きへのそろえと、スティックの向きのそろえを切る
    void TurnOffReboundSnapping(PlayerActor* player)
    {
        EXPECT_EQ(NS::ApplyJsonFields(&player->Params(),
                                      nlohmann::json{{"反動を表の向きへそろえる角度", 0.0f},
                                                     {"反動を表の向きへ寄せ始める角度", 0.0f},
                                                     {"反動の入力を読む向きの数", 0}}),
                  0u);
    }

    // フィールド「反動の向きを反射から決める」を真にし、フィールド「反動を入力の向きへ曲げ終えるフレーム数」を書く。
    // 前の壁はダッシュの押しから先行入力のフレーム数より前に当たるので、先行入力は 0 を既定にして、
    // 当たった後の押しだけを見る。先行入力を見るテストは自分で値を書く
    void UseReflectedRebound(PlayerActor* player, int bendFrames)
    {
        ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                      nlohmann::json{{"反動の向きを反射から決める", true},
                                                     {"反動を入力の向きへ曲げ終えるフレーム数", bendFrames},
                                                     {"入力で反動を曲げる強さ", 0.7f},
                                                     {"反動の先行入力のフレーム数", 0}}),
                  0u);
        TurnOffReboundSnapping(player);
    }

    void StepToTheReboundRelease(PlayerActor* player)
    {
        for (int frame = 0; frame < 60 && player->IsHitStopping(); ++frame)
        {
            player->Update(false);
        }
        player->Update(false);
    }

    void PressInTheReboundStop(PlayerActor* player)
    {
        player->Update(false);
        player->Update(true);
    }

    // 反射から決める方式で、前の壁へ +Z にダッシュしてから反動へ移るまでの Update の回数
    int FramesToTheFrontWall()
    {
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        AddFrontWall(scene);
        UseReflectedRebound(player, 0);
        MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
        player->Update(true);
        MoveStick(player, NS::Vector3{}, 0.0f);
        int frames = 0;
        while (!player->IsDashRebounding() && frames < 60)
        {
            player->Update(false);
            ++frames;
        }
        return frames;
    }

    // 前の壁へ +Z にダッシュし、ボタンを放して stick を倒したまま当てる
    bool DashIntoFrontWallPressing(PlayerActor* player, int hitFrame, int pressLead, const NS::Vector3& stick)
    {
        MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
        player->Update(true);
        float scale = 0.0f;
        if (NS::HasPositiveMagnitude(stick.Length()))
        {
            scale = 1.0f;
        }
        MoveStick(player, stick, scale);
        for (int frame = 1; frame <= hitFrame; ++frame)
        {
            player->Update(pressLead >= 0 && frame == hitFrame - pressLead);
        }
        return player->IsDashRebounding();
    }

    // 反射から決める方式で、前の壁へ正面から当て、ヒットストップ中に stick を倒して押した時に選ばれる向き
    NS::Vector3 SnappedReboundChoice(const NS::Vector3& stick)
    {
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        AddFrontWall(scene);
        // 出荷の値は入力で曲げないので、曲げる仕組みを見るために強さも書く
        EXPECT_EQ(NS::ApplyJsonFields(&player->Params(),
                                      nlohmann::json{{"反動の向きを反射から決める", true}, {"入力で反動を曲げる強さ", 0.7f}}),
                  0u);
        EXPECT_TRUE(DashIntoFrontWall(player));
        MoveStick(player, stick, 1.0f);
        PressInTheReboundStop(player);
        StepToTheReboundRelease(player);
        return player->AirDash().LastRebound().shifted;
    }

    // 前の壁へ水平に yawDegrees だけ斜めに当てた時の、入力補正を掛ける前の反発方向
    NS::Vector3 ObliqueReboundBase(bool usesReflection, float yawDegrees, bool snaps)
    {
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        AddFrontWall(scene);
        EXPECT_EQ(
            NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"反動の向きを反射から決める", usesReflection}}), 0u);
        if (!snaps)
        {
            TurnOffReboundSnapping(player);
        }
        const float yaw = NS::PI * yawDegrees / 180.0f;
        MoveStick(player, NS::Vector3{std::sin(yaw), 0.0f, std::cos(yaw)}, 1.0f);
        player->Update(true);
        MoveStick(player, NS::Vector3{}, 0.0f);
        for (int frame = 0; frame < 30 && !player->IsDashRebounding(); ++frame)
        {
            player->Update(false);
        }
        EXPECT_TRUE(player->IsDashRebounding());
        NS::Vector3 direction = player->CharaCtrl().Velocity();
        direction.Normalize();
        return direction;
    }

    // 反射から決める方式で前の壁へ正面から当て、カメラを cameraDegrees 回してから、画面の stickDegrees へ倒して押した時に選ばれる向き
    NS::Vector3 ReboundChoiceUnderCamera(float cameraDegrees, float stickDegrees)
    {
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        AddFrontWall(scene);
        EXPECT_EQ(NS::ApplyJsonFields(&player->Params(),
                                      nlohmann::json{{"反動の向きを反射から決める", true},
                                                     {"入力で反動を曲げる強さ", 0.7f},
                                                     {"反動を表の向きへそろえる角度", 0.0f},
                                                     {"反動を表の向きへ寄せ始める角度", 0.0f}}),
                  0u);
        EXPECT_TRUE(DashIntoFrontWall(player));
        const float camera = NS::ToRadians(NS::Degrees{cameraDegrees}).value;
        player->Input().SetCameraForward(NS::Vector3{std::sin(camera), 0.0f, std::cos(camera)});
        const float stick = NS::ToRadians(NS::Degrees{stickDegrees}).value;
        player->Input().SetStick(std::sin(stick), std::cos(stick));
        PressInTheReboundStop(player);
        StepToTheReboundRelease(player);
        return player->AirDash().LastRebound().shifted;
    }
}

TEST(PlayerAirDashTest, ReflectedReboundBendsTheSameWayWhateverTheCameraYaw)
{
    const NS::Vector3 turned = ReboundChoiceUnderCamera(10.0f, 140.0f);
    const NS::Vector3 straight = ReboundChoiceUnderCamera(0.0f, 150.0f);
    EXPECT_GT(straight.x, 1.0e-2f) << "倒した右後ろの側へ曲がる";
    EXPECT_NEAR(turned.x, straight.x, 1.0e-3f);
    EXPECT_NEAR(turned.y, straight.y, 1.0e-3f);
    EXPECT_NEAR(turned.z, straight.z, 1.0e-3f);
}

TEST(PlayerAirDashTest, ReflectedReboundKeepsTheHitAngleWhileTheTableRoundsIt)
{
    const float yaw = NS::PI * 20.0f / 180.0f;
    const NS::Vector3 reflected = ObliqueReboundBase(true, 20.0f, false);
    EXPECT_NEAR(reflected.x, std::sin(yaw), 1.0e-3f);
    EXPECT_NEAR(reflected.y, 0.0f, 1.0e-3f);
    EXPECT_NEAR(reflected.z, -std::cos(yaw), 1.0e-3f);

    const NS::Vector3 rounded = ObliqueReboundBase(false, 20.0f, false);
    EXPECT_NEAR(rounded.x, 0.0f, 1.0e-3f);
    EXPECT_NEAR(rounded.z, -1.0f, 1.0e-3f);
}

// 既定の調整値では、前の壁へ 5°斜めに当てても、正面から当てた時と同じ真後ろへ返る
TEST(PlayerAirDashTest, ReflectedReboundSnapsASlightlyObliqueHitToStraightBack)
{
    const NS::Vector3 snapped = ObliqueReboundBase(true, 5.0f, true);
    EXPECT_NEAR(snapped.x, 0.0f, 1.0e-3f);
    EXPECT_NEAR(snapped.y, 0.0f, 1.0e-3f);
    EXPECT_NEAR(snapped.z, -1.0f, 1.0e-3f);
}

// 既定の調整値では、そろう範囲の外に当てると、真後ろと当てた角度の間の向きへ返る
TEST(PlayerAirDashTest, ReflectedReboundPullsAHitOutsideTheFullAnglePartWayToTheTableDirection)
{
    const float yaw = NS::PI * 16.0f / 180.0f;
    const float margin = NS::PI * 2.0f / 180.0f;
    const NS::Vector3 pulled = ObliqueReboundBase(true, 16.0f, true);
    const float returned = std::atan2(pulled.x, -pulled.z);
    EXPECT_GT(returned, margin);
    EXPECT_LT(returned, yaw - margin);
    EXPECT_NEAR(pulled.y, 0.0f, 1.0e-3f);
}

// 既定の調整値では、右から 10°ずれたスティックでも、真右を倒した時と同じ向きが選ばれる
TEST(PlayerAirDashTest, ReflectedReboundReadsASlightlyOffStickAsTheNearestDirection)
{
    const float off = NS::PI * 10.0f / 180.0f;
    const NS::Vector3 exact = SnappedReboundChoice(NS::Vector3{1.0f, 0.0f, 0.0f});
    const NS::Vector3 slightlyOff = SnappedReboundChoice(NS::Vector3{std::cos(off), 0.0f, std::sin(off)});
    EXPECT_GT(exact.x, 0.1f);
    EXPECT_NEAR(AngleBetween(exact, slightlyOff), 0.0f, 1.0e-3f);
}

// 出荷する自機の値では、ヒットストップ中にスティックを入力して押しても、反発方向は入力で曲がらない
TEST(PlayerAirDashTest, ShippedValuesDoNotBendTheReboundByTheStick)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    // テストの自機は表から選ぶ方式で置かれるので、出荷と同じ反射の方式にする
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"反動の向きを反射から決める", true}}), 0u);
    ASSERT_FLOAT_EQ(ParamsFields(player).at("入力で反動を曲げる強さ").get<float>(), 0.0f);
    ASSERT_TRUE(DashIntoFrontWall(player));

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    PressInTheReboundStop(player);
    StepToTheReboundRelease(player);
    ASSERT_TRUE(player->IsDashRebounding());
    const TerrainReboundRecord hit = player->AirDash().LastRebound();
    EXPECT_NEAR(hit.assigned.z, -1.0f, 1.0e-3f);
    EXPECT_NEAR(AngleBetween(hit.assigned, hit.shifted), 0.0f, 1.0e-3f);
    const NS::Vector3 velocity = player->CharaCtrl().Velocity();
    EXPECT_NEAR(velocity.x, 0.0f, 1.0e-2f);
    EXPECT_LT(velocity.z, 0.0f);
}

// ヒットストップ終了後は反発方向の近くへ飛び出し、曲げ終えるフレーム数を掛けて、入力で曲げた向きまで毎フレーム回る
TEST(PlayerAirDashTest, ReflectedReboundTurnsTowardTheStickOverTheBendFrames)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const nlohmann::json fields = ParamsFields(player);
    const int bendFrames = fields.at("反動を入力の向きへ曲げ終えるフレーム数").get<int>();
    ASSERT_GT(bendFrames, 1);
    ASSERT_LE(bendFrames, fields.at("反動の操作なしのフレーム数").get<int>());
    UseReflectedRebound(player, bendFrames);
    ASSERT_TRUE(DashIntoFrontWall(player));

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    PressInTheReboundStop(player);
    StepToTheReboundRelease(player);
    ASSERT_EQ(player->AirDash().ReboundFrames(), 1);
    const TerrainReboundRecord hit = player->AirDash().LastRebound();
    ASSERT_GT(AngleBetween(hit.assigned, hit.shifted), 1.0e-3f);
    EXPECT_NEAR(hit.assigned.z, -1.0f, 1.0e-3f);
    // 真後ろへ反発方向に、右の入力を強さの分だけ足した向き
    const float whole = std::atan(ParamsFields(player).at("入力で反動を曲げる強さ").get<float>());
    EXPECT_NEAR(AngleBetween(hit.assigned, hit.shifted), whole, 1.0e-3f);
    EXPECT_GT(hit.shifted.x, 0.0f);

    float previous = 0.0f;
    for (int frame = 1; frame <= bendFrames; ++frame)
    {
        const float turned = AngleBetween(hit.assigned, player->CharaCtrl().Velocity());
        EXPECT_NEAR(turned, whole * static_cast<float>(frame) / static_cast<float>(bendFrames), 1.0e-3f)
            << "明けから " << frame << " フレーム目";
        EXPECT_GT(turned, previous);
        EXPECT_NEAR(player->CharaCtrl().Velocity().Length(), hit.speed, 1.0e-2f);
        previous = turned;
        player->Update(false);
    }
    EXPECT_NEAR(AngleBetween(hit.shifted, player->CharaCtrl().Velocity()), 0.0f, 1.0e-3f);
}

TEST(PlayerAirDashTest, ReflectedReboundWithZeroBendFramesTurnsAtTheRelease)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    ASSERT_TRUE(DashIntoFrontWall(player));

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    PressInTheReboundStop(player);
    StepToTheReboundRelease(player);
    const TerrainReboundRecord& hit = player->AirDash().LastRebound();
    ASSERT_GT(AngleBetween(hit.assigned, hit.shifted), 1.0e-3f);
    EXPECT_NEAR(AngleBetween(hit.shifted, player->CharaCtrl().Velocity()), 0.0f, 1.0e-3f);
}

// 反射から決める時は、ボタンを押し直さずに当てると失敗の反動になる
TEST(PlayerAirDashTest, ReflectedReboundWithoutAPressLosesTheSpeedAndDoesNotBend)
{
    const int hitFrame = FramesToTheFrontWall();
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    const nlohmann::json fields = ParamsFields(player);
    const float full = FirstReboundSpeed(player);
    const float scale = fields.at("外した押しで返る速さの倍率").get<float>();
    ASSERT_LT(scale, 1.0f);
    ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, -1, NS::Vector3{1.0f, 0.0f, 0.0f}));
    StepToTheReboundRelease(player);
    const TerrainReboundRecord& hit = player->AirDash().LastRebound();
    EXPECT_NEAR(AngleBetween(hit.assigned, hit.shifted), 0.0f, 1.0e-3f);
    // ヒットストップ終了フレームから重力で落ちるので、水平の速度で見る
    EXPECT_NEAR(player->CharaCtrl().Velocity().x, 0.0f, 1.0e-3f);
    EXPECT_NEAR(-player->CharaCtrl().Velocity().z, full * scale, 1.0e-2f);
}

// 失敗の反動は、上へ返る面でも、面の向きを使わずに来た向きの真逆へ小さく跳ね返る
TEST(PlayerAirDashTest, ReflectedReboundWithoutAPressBouncesBackEvenOffASlope)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    UseReflectedRebound(player, 0);
    // 自機の前の下に、上を向いた面を斜め下へのダッシュで当てられないので、前の壁を 45 度上へ傾けた坂にする
    const NS::Quaternion tilt = NS::Quaternion::CreateFromAxisAngle(NS::Vector3::UnitX, NS::PI * 45.0f / 180.0f);
    scene.Physics().AddBox(NS::MakeOBB(NS::Vector3{0.0f, 5.0f, 3.5f}, tilt, NS::Vector3{20.0f, 20.0f, 0.5f}),
                           NS::Phys::TERRAIN_OBJECT_LAYER);
    ASSERT_TRUE(DashIntoFrontWall(player));
    ASSERT_GT(player->AirDash().LastRebound().assigned.y, 0.5f);
    StepToTheReboundRelease(player);
    EXPECT_LT(player->CharaCtrl().Velocity().z, -1.0f);
    EXPECT_NEAR(player->CharaCtrl().Velocity().x, 0.0f, 1.0e-3f);
}

// 先行入力が 0 フレームの時は、当たったフレームの押しだけを数え、2 フレーム前の押しは数えない
TEST(PlayerAirDashTest, ReflectedReboundWithoutTheBufferCountsOnlyThePressOnTheHitFrame)
{
    const int hitFrame = FramesToTheFrontWall();
    ASSERT_GE(hitFrame - 2, 2);
    // 当たる pressLead フレーム前に押した時に、反動が成功したかと、入力補正が向きを曲げた角度
    const auto bentAngle = [hitFrame](int pressLead, bool& outSucceeded) {
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        AddFrontWall(scene);
        UseReflectedRebound(player, 0);
        EXPECT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"反動の先行入力のフレーム数", 0}}), 0u);
        EXPECT_TRUE(DashIntoFrontWallPressing(player, hitFrame, pressLead, NS::Vector3{1.0f, 0.0f, 0.0f}));
        StepToTheReboundRelease(player);
        outSucceeded = player->IsDashRebounding();
        const TerrainReboundRecord& hit = player->AirDash().LastRebound();
        return AngleBetween(hit.assigned, hit.shifted);
    };
    bool onTheHit = false;
    EXPECT_GT(bentAngle(0, onTheHit), 1.0e-3f);
    EXPECT_TRUE(onTheHit);
    bool before = true;
    EXPECT_NEAR(bentAngle(2, before), 0.0f, 1.0e-3f);
    EXPECT_FALSE(before);
}

TEST(PlayerAirDashTest, ReflectedReboundTakesAPressInTheStopAfterAPressBeforeTheHit)
{
    const int hitFrame = FramesToTheFrontWall();
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    // 先行入力を切って、当たる前の押しを数えない時に止めの中の押しを受けるかを見る
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"反動の先行入力のフレーム数", 0}}), 0u);
    ASSERT_GE(hitFrame - 2, 2);
    ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, 2, NS::Vector3{1.0f, 0.0f, 0.0f}));
    PressInTheReboundStop(player);
    StepToTheReboundRelease(player);
    const TerrainReboundRecord& hit = player->AirDash().LastRebound();
    EXPECT_TRUE(player->IsDashRebounding());
    EXPECT_GT(AngleBetween(hit.assigned, hit.shifted), 1.0e-3f);
}

namespace
{
    void SetReboundBufferFrames(PlayerActor* player, int frames)
    {
        ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"反動の先行入力のフレーム数", frames}}), 0u);
    }
}

// 当たる少し前の押しは先行入力として、当たったフレームの押しに数える。近くの壁で押しが早くても失敗しない
TEST(PlayerAirDashTest, ReflectedReboundTakesAPressJustBeforeTheHit)
{
    const int hitFrame = FramesToTheFrontWall();
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    SetReboundBufferFrames(player, 4);
    ASSERT_GE(hitFrame - 2, 2);
    ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, 2, NS::Vector3{}));
    EXPECT_TRUE(player->GetActorAction()->IsCuePlaying("地形の反動[全部]"));
    StepToTheReboundRelease(player);
    EXPECT_TRUE(player->IsDashRebounding());
}

// 先行入力のフレーム数より前の押しは数えず、当たった後に押さなければ今まで通り失敗する
TEST(PlayerAirDashTest, ReflectedReboundMissesAfterAPressEarlierThanTheBuffer)
{
    const int hitFrame = FramesToTheFrontWall();
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    SetReboundBufferFrames(player, 1);
    ASSERT_GE(hitFrame - 3, 2);
    ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, 3, NS::Vector3{}));
    StepToTheReboundRelease(player);
    EXPECT_FALSE(player->IsDashRebounding());
}

// エアダッシュを始めた押しも、ほかの押しと同じく当たる前のフレーム数で数える。壁までの距離で受け付けが変わらない
TEST(PlayerAirDashTest, TheDashPressCountsAsTheReboundPressWithinTheBuffer)
{
    const int hitFrame = FramesToTheFrontWall();
    ASSERT_GE(hitFrame, 2);
    // 先行入力のフレーム数が buffer の時に、ダッシュの押しだけで反動が成功したか
    const auto succeeds = [hitFrame](int buffer) {
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        AddFrontWall(scene);
        UseReflectedRebound(player, 0);
        SetReboundBufferFrames(player, buffer);
        EXPECT_TRUE(DashIntoFrontWallPressing(player, hitFrame, -1, NS::Vector3{}));
        StepToTheReboundRelease(player);
        return player->IsDashRebounding();
    };
    EXPECT_TRUE(succeeds(hitFrame));
    EXPECT_FALSE(succeeds(hitFrame - 1));
}

// 床の上から目の前の壁へ出すと、出したフレームか次のフレームに当たる。その時もダッシュの押しだけで成功する
TEST(PlayerAirDashTest, GroundedDashIntoANearWallSucceedsWithTheDashPress)
{
    for (const float startZ : {2.0f, 2.3f})
    {
        SCOPED_TRACE(startZ);
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        ASSERT_NE(player, nullptr);
        AddFrontWall(scene);
        AddBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, NS::Vector3{50.0f, 0.5f, 50.0f});
        UseReflectedRebound(player, 0);
        SetReboundBufferFrames(player, 8);
        player->Transform().SetPosition(NS::Vector3{0.0f, 1.2f, startZ});
        for (int frame = 0; frame < 10; ++frame)
        {
            player->Update(false);
        }
        ASSERT_TRUE(player->CharaCtrl().IsGrounded());
        MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
        player->Update(true);
        MoveStick(player, NS::Vector3{}, 0.0f);
        for (int frame = 0; frame < 3 && !player->IsDashRebounding(); ++frame)
        {
            player->Update(false);
        }
        ASSERT_TRUE(player->IsDashRebounding());
        StepToTheReboundRelease(player);
        EXPECT_TRUE(player->IsDashRebounding());
    }
}

// エアダッシュから連打していれば、当たる前でも止めの中でも押しが入り、反動は成功する
TEST(PlayerAirDashTest, MashingFromTheDashSucceedsTheRebound)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    bool held = true;
    for (int frame = 0; frame < 60 && !player->IsDashRebounding(); ++frame)
    {
        held = !held;
        player->Update(held);
    }
    ASSERT_TRUE(player->IsDashRebounding());
    for (int frame = 0; frame < 60 && player->IsHitStopping(); ++frame)
    {
        held = !held;
        player->Update(held);
    }
    player->Update(false);
    EXPECT_TRUE(player->IsDashRebounding());
}

// 押さずにヒットストップ終了後の反動は、フィールド「外した押しで反発速度の倍率」の速さで、上へは反発せずに弾かれる
TEST(PlayerAirDashTest, MissedReboundLosesTheSpeedAndTheControl)
{
    const int hitFrame = FramesToTheFrontWall();
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    const nlohmann::json fields = ParamsFields(player);
    ASSERT_TRUE(fields.contains("外した押しで返る速さの倍率"));
    const float scale = fields.at("外した押しで返る速さの倍率").get<float>();
    ASSERT_LT(scale, 1.0f);
    const float full = FirstReboundSpeed(player);
    ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, -1, NS::Vector3{}));
    StepToTheReboundRelease(player);

    const NS::Vector3 bounced = player->CharaCtrl().Velocity();
    EXPECT_NEAR(-bounced.z, full * scale, 1.0e-2f);
    EXPECT_NEAR(bounced.x, 0.0f, 1.0e-3f);

    const int end = fields.at("反動の補正が終わるフレーム数").get<int>();
    for (int frame = 0; frame < end + 10; ++frame)
    {
        player->Update(false);
    }
    EXPECT_FALSE(player->IsDashRebounding());
    EXPECT_FALSE(player->IsCurled());
    EXPECT_EQ(player->AirDash().Remaining(), 0);
    EXPECT_LT(player->CharaCtrl().Velocity().y, 0.0f);
}

// 反射から決める時は、先行入力の外で当たると失敗の演出で始まり、ヒットストップ中に押したフレームに強い演出へ替わる
TEST(PlayerAirDashTest, ReflectedReboundStartsTheFullReactionOnAPressInTheStop)
{
    const int hitFrame = FramesToTheFrontWall();
    ASSERT_GT(hitFrame, 3);
    NS::Scene pressedScene;
    PlayerActor* pressed = PlaceFloatingPlayer(pressedScene);
    ASSERT_NE(pressed, nullptr);
    AddFrontWall(pressedScene);
    UseReflectedRebound(pressed, 0);
    ASSERT_TRUE(DashIntoFrontWallPressing(pressed, hitFrame, -1, NS::Vector3{}));
    EXPECT_FALSE(pressed->GetActorAction()->IsCuePlaying("地形の反動[全部]"));
    EXPECT_FALSE(pressed->GetActorAction()->IsCuePlaying("地形の反動[弱い]"));
    // 正面の壁の当て方の向きは真後ろで、表の向きなので、押した後は強い束
    PressInTheReboundStop(pressed);
    ASSERT_TRUE(pressed->GetActorAction()->IsCuePlaying("地形の反動[全部]"));

    // 20 度斜めに当てた反発方向は表の向きでないので、成功しても弱い束
    NS::Scene obliqueScene;
    PlayerActor* oblique = PlaceFloatingPlayer(obliqueScene);
    ASSERT_NE(oblique, nullptr);
    AddFrontWall(obliqueScene);
    UseReflectedRebound(oblique, 0);
    // 下の当てるまでのループは押したままで、押した瞬間が無いので先行入力にならない
    const float yaw = NS::PI * 20.0f / 180.0f;
    MoveStick(oblique, NS::Vector3{std::sin(yaw), 0.0f, std::cos(yaw)}, 1.0f);
    oblique->Update(true);
    MoveStick(oblique, NS::Vector3{}, 0.0f);
    for (int frame = 0; frame < 30 && !oblique->IsDashRebounding(); ++frame)
    {
        oblique->Update(true);
    }
    ASSERT_TRUE(oblique->IsDashRebounding());
    PressInTheReboundStop(oblique);
    EXPECT_TRUE(oblique->GetActorAction()->IsCuePlaying("地形の反動[弱い]"));
    EXPECT_FALSE(oblique->GetActorAction()->IsCuePlaying("地形の反動[全部]"));

    StepToTheReboundRelease(pressed);
    const TerrainReboundRecord& hit = pressed->AirDash().LastRebound();
    EXPECT_NEAR(AngleBetween(hit.assigned, pressed->CharaCtrl().Velocity()), 0.0f, 1.0e-3f);
}

// 強い反動演出は、ヒットストップ中は当たった面へ向かう向きに体を潰して画面を沈め、ヒットストップ終了フレームから体を伸ばして震わせる
TEST(PlayerAirDashTest, FullReboundSquashesTowardTheWallAndStretchesAtTheRelease)
{
    const auto alongOverSide = [](const PlayerActor* player) {
        const NS::Vector3 scale = player->GetModel()->GetDrawScale();
        return scale.z / scale.x;
    };
    const int hitFrame = FramesToTheFrontWall();
    ASSERT_GT(hitFrame, 3);
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, -1, NS::Vector3{}));

    PressInTheReboundStop(player);
    ASSERT_TRUE(player->IsHitStopping());
    EXPECT_LT(alongOverSide(player), 0.8f);
    EXPECT_NE(scene.GetCameraManager()->FindModifier<CameraStrainModifier>(), nullptr);
    EXPECT_FLOAT_EQ(BodyTremor::ReadFrom(*player->GetModel()).amplitude, 0.0f);

    StepToTheReboundRelease(player);
    float longest = alongOverSide(player);
    float tremor = BodyTremor::ReadFrom(*player->GetModel()).amplitude;
    for (int frame = 0; frame < 4; ++frame)
    {
        player->Update(false);
        longest = std::max(longest, alongOverSide(player));
        tremor = std::max(tremor, BodyTremor::ReadFrom(*player->GetModel()).amplitude);
    }
    EXPECT_GT(longest, 1.1f);
    EXPECT_GT(tremor, 0.0f);
}

namespace
{
    // この Update の OnEntityUpdate で出したエフェクトに、パスの末尾が file の素材があるか
    bool PlayedEffectThisFrame(const PlayerActor* player, std::string_view file)
    {
        for (const NS::PlayingEffect& playing : player->GetEffect()->Records())
        {
            if (playing.asset != nullptr && playing.asset->Path().ends_with(file))
            {
                return true;
            }
        }
        return false;
    }
}

// エアダッシュを始めたフレームに、ダッシュの尾を出す
TEST(PlayerAirDashTest, AirDashPlaysTheDashTrail)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    EXPECT_FALSE(PlayedEffectThisFrame(player, "slam.trail.efkefc"));

    MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
    player->Update(true);

    ASSERT_TRUE(player->IsAirDashing());
    EXPECT_TRUE(PlayedEffectThisFrame(player, "slam.trail.efkefc"));
}

// 強い反動は、自機のつぶれを覆う核と火花を出さず、ヒットストップ中に輪だけを面の法線の向きへ出す
TEST(PlayerAirDashTest, FullReboundPlaysTheImpactEffectsAtTheContact)
{
    const int hitFrame = FramesToTheFrontWall();
    ASSERT_GT(hitFrame, 3);
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    // 押した後の止めを長くして、火花と輪が出るフレームまで止める
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                  nlohmann::json{{"反動の押しの後に止めるフレーム数", 6}}),
              0u);
    ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, -1, NS::Vector3{}));
    PressInTheReboundStop(player);

    EXPECT_FALSE(PlayedEffectThisFrame(player, "impact.core.efkefc"));
    // エフェクトのサブオブジェクトへ渡す衝突点は、ルートから面の法線の逆へ当たりの半径だけ進んだ所で、壁の面に載る
    const NS::Vector3 normal = player->AirDash().LastRebound().normal;
    const NS::Vector3 contact = player->Transform().Position() - normal * player->CharaCtrl().CapsuleRadius();
    EXPECT_NEAR(contact.z, 3.0f, 0.05f);
    EXPECT_NEAR(normal.z, -1.0f, 1.0e-3f);

    bool sparks = false;
    bool ring = false;
    for (int frame = 0; frame < 4 && player->IsHitStopping(); ++frame)
    {
        player->Update(false);
        sparks = sparks || PlayedEffectThisFrame(player, "impact.sparks.efkefc");
        ring = ring || PlayedEffectThisFrame(player, "impact.ring.efkefc");
    }
    EXPECT_FALSE(sparks);
    EXPECT_TRUE(ring);

    StepToTheReboundRelease(player);
    EXPECT_FALSE(PlayedEffectThisFrame(player, "rebound.trail.efkefc"));
}

// 反発方向と同じ向きへ入力すると、向きは変わらず、入力が合ったと数える
TEST(PlayerAirDashTest, ReflectedReboundCountsTheStickAlongTheReflectionAsMatched)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    // 合った時だけ速さが上がる倍率にして、合ったかを反発速度で見分ける
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"向きが合った時の返る速さの倍率", 1.5f}}), 0u);
    ASSERT_TRUE(DashIntoFrontWall(player));
    const float hitSpeed = player->AirDash().LastRebound().speed;

    MoveStick(player, NS::Vector3{0.0f, 0.0f, -1.0f}, 1.0f);
    PressInTheReboundStop(player);
    StepToTheReboundRelease(player);
    const TerrainReboundRecord& hit = player->AirDash().LastRebound();
    EXPECT_GT(hit.speed, hitSpeed);
    EXPECT_NEAR(AngleBetween(hit.assigned, hit.shifted), 0.0f, 1.0e-3f);
    EXPECT_NEAR(AngleBetween(hit.assigned, player->CharaCtrl().Velocity()), 0.0f, 1.0e-3f);
}

TEST(PlayerAirDashTest, ShippedReboundStopTakesAPressOnItsTwentiethFrame)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const int stopFrames = ParamsFields(player).at("反動の止めの最短のフレーム数").get<int>();
    EXPECT_EQ(stopFrames, 20);
    // ダッシュの押しが先行入力に入るとヒットストップが短くなるので、先行入力を切って当たった後の押しだけを見る
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                  nlohmann::json{{"反動の向きを反射から決める", true}, {"反動の先行入力のフレーム数", 0}}),
              0u);
    ASSERT_TRUE(DashIntoFrontWall(player));

    for (int frame = 2; frame < stopFrames; ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsHitStopping());
    player->Update(true);
    StepToTheReboundRelease(player);
    EXPECT_TRUE(player->IsDashRebounding());
}

namespace
{
    // 反射から決める方式で前の壁へ正面から当て、押さないままヒットストップ終了時に失敗させる
    void MissTheFrontWallRebound(NS::Scene& scene, PlayerActor*& outPlayer, const nlohmann::json& fields)
    {
        const int hitFrame = FramesToTheFrontWall();
        outPlayer = PlaceFloatingPlayer(scene);
        ASSERT_NE(outPlayer, nullptr);
        AddFrontWall(scene);
        UseReflectedRebound(outPlayer, 0);
        ASSERT_EQ(NS::ApplyJsonFields(&outPlayer->Params(), fields), 0u);
        ASSERT_TRUE(DashIntoFrontWallPressing(outPlayer, hitFrame, -1, NS::Vector3{}));
        StepToTheReboundRelease(outPlayer);
        ASSERT_FALSE(outPlayer->IsDashRebounding());
    }
}

// 失敗の反動は、斜めに当てても面で反射せず、ダッシュで来た向きの真逆へ跳ね返る
TEST(PlayerAirDashTest, MissedReboundBouncesBackAlongTheDashWay)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    const float yaw = NS::PI * 30.0f / 180.0f;
    MoveStick(player, NS::Vector3{std::sin(yaw), 0.0f, std::cos(yaw)}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    for (int frame = 0; frame < 30 && !player->IsDashRebounding(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsDashRebounding());
    StepToTheReboundRelease(player);
    ASSERT_FALSE(player->IsDashRebounding());
    const NS::Vector3 velocity = player->CharaCtrl().Velocity();
    const NS::Vector3 incoming = player->AirDash().LastRebound().incoming;
    ASSERT_GT(incoming.x, 0.3f);
    EXPECT_NEAR(AngleBetween(NS::Vector3{velocity.x, 0.0f, velocity.z}, -incoming), 0.0f, 1.0e-3f);
}

// 失敗の後は、フィールド「外した押しの後に空中の操作が戻り始めるまでのフレーム数」の間、スティックを倒しても水平の速度が変わらない
TEST(PlayerAirDashTest, MissedReboundWaitsBeforeTheStickMovesTheBody)
{
    NS::Scene scene;
    PlayerActor* player = nullptr;
    MissTheFrontWallRebound(scene,
                            player,
                            nlohmann::json{{"外した押しの後に空中の操作が戻り始めるまでのフレーム数", 4},
                                           {"ダッシュと反動の後に空中の操作が戻るフレーム数", 0}});
    ASSERT_NE(player, nullptr);
    ASSERT_FALSE(player->IsDashRebounding());
    // 跳ね返りは空中の速さの上限より速いので、横へ倒すと横へは加速せず、押し戻される速さだけが減る
    const float pushedBack = player->CharaCtrl().Velocity().z;
    ASSERT_LT(pushedBack, -1.0f);
    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(false);
    player->Update(false);
    player->Update(false);
    EXPECT_NEAR(player->CharaCtrl().Velocity().z, pushedBack, 1.0e-3f);
    player->Update(false);
    EXPECT_GT(player->CharaCtrl().Velocity().z, pushedBack + 0.1f);
}

// 当たったフレームに歪みが浅く始まり、ヒットストップ中に深まる
TEST(PlayerAirDashTest, ReboundStopDeepensTheStrainAndThePressRushesItToThePeak)
{
    const int hitFrame = FramesToTheFrontWall();
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, -1, NS::Vector3{}));
    NS::CameraManager* cameras = scene.GetCameraManager();
    ASSERT_NE(cameras, nullptr);
    const CameraStrainModifier* strain = cameras->FindModifier<CameraStrainModifier>();
    ASSERT_NE(strain, nullptr);
    // このテストはシーンの更新を呼ばないので、カメラの効果は手で進める
    cameras->Update();
    // 当たったフレームは球だけが潰れ、カメラはまだ動かない
    EXPECT_FLOAT_EQ(strain->Strain(), 0.0f);
    cameras->Update();
    cameras->Update();
    cameras->Update();
    const float onset = strain->Strain();
    EXPECT_GT(onset, 0.0f);
    cameras->Update();
    const float deepened = strain->Strain();
    EXPECT_GT(deepened, onset);
    EXPECT_LT(deepened, 1.0f);

    PressInTheReboundStop(player);
    EXPECT_EQ(cameras->FindModifier<CameraStrainModifier>(), strain);
    cameras->Update();
    EXPECT_GT(strain->Strain(), deepened);
    cameras->Update();
    cameras->Update();
    EXPECT_FLOAT_EQ(strain->Strain(), 1.0f);

    StepToTheReboundRelease(player);
    ASSERT_TRUE(player->IsDashRebounding());
    float lowest = 1.0f;
    for (int frame = 0; frame < 12; ++frame)
    {
        cameras->Update();
        const CameraStrainModifier* released = cameras->FindModifier<CameraStrainModifier>();
        if (released == nullptr)
        {
            break;
        }
        lowest = std::min(lowest, released->Strain());
    }
    EXPECT_LT(lowest, 0.0f);
}

// 押さずにヒットストップ終了時は、歪みが元を行き過ぎずに戻って終わる
TEST(PlayerAirDashTest, MissedReboundReturnsTheStrainWithoutPassingZero)
{
    NS::Scene scene;
    PlayerActor* player = nullptr;
    MissTheFrontWallRebound(scene, player, nlohmann::json::object());
    ASSERT_NE(player, nullptr);
    NS::CameraManager* cameras = scene.GetCameraManager();
    ASSERT_NE(cameras, nullptr);
    ASSERT_NE(cameras->FindModifier<CameraStrainModifier>(), nullptr);
    // このテストはヒットストップ中にカメラを進めていないので、歪みは始まる前の 0 のままヒットストップ終了を迎える
    float previous = cameras->FindModifier<CameraStrainModifier>()->Strain();
    int frames = 0;
    for (; frames < 60; ++frames)
    {
        cameras->Update();
        const CameraStrainModifier* strain = cameras->FindModifier<CameraStrainModifier>();
        if (strain == nullptr)
        {
            break;
        }
        EXPECT_LE(strain->Strain(), previous) << "フレーム " << frames;
        EXPECT_GE(strain->Strain(), 0.0f) << "フレーム " << frames;
        previous = strain->Strain();
    }
    EXPECT_GT(frames, 5);
    EXPECT_LT(frames, 60);
}

// 押さずにヒットストップが終わって失敗した後は、次のフレームに押しても反動へ戻らない
TEST(PlayerAirDashTest, PressAfterTheStopReleasesDoesNotReturnToTheRebound)
{
    NS::Scene scene;
    PlayerActor* player = nullptr;
    MissTheFrontWallRebound(scene, player, nlohmann::json::object());
    ASSERT_NE(player, nullptr);
    ASSERT_FALSE(player->IsDashRebounding());
    player->Update(true);
    EXPECT_FALSE(player->IsDashRebounding());
    EXPECT_FALSE(player->IsHitStopping());
    EXPECT_FALSE(player->IsAirDashing());
}

// ヒットストップ中に押すと、残りのヒットストップを捨てて、押したフレームを入れてフィールド「反動の押しの後に止めるフレーム数」だけ
TEST(PlayerAirDashTest, PressInTheStopCutsTheStopToThePressStopFrames)
{
    const int hitFrame = FramesToTheFrontWall();
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                  nlohmann::json{{"反動の止めの最短のフレーム数", 12},
                                                 {"反動の押しの後に止めるフレーム数", 3}}),
              0u);
    const nlohmann::json fields = ParamsFields(player);
    const float full = FirstReboundSpeed(player);
    ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, -1, NS::Vector3{}));
    PressInTheReboundStop(player);
    EXPECT_EQ(CountReboundStopFrames(player, false), 3);
    player->Update(false);
    EXPECT_TRUE(player->IsDashRebounding());
    EXPECT_NEAR(-player->CharaCtrl().Velocity().z, full, 1.0e-2f);
}

// 先行入力で成功した反動は、当たったフレームを入れて「先行入力で成功した時に止めるフレーム数」だけ止まる。
// 押しの後に止めるフレーム数で止めると、当たってすぐに飛び出して成功が見えない
TEST(PlayerAirDashTest, BufferedPressStopsForTheBufferedStopFrames)
{
    const int hitFrame = FramesToTheFrontWall();
    for (const int stopFrames : {10, 14})
    {
        SCOPED_TRACE(stopFrames);
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        ASSERT_NE(player, nullptr);
        AddFrontWall(scene);
        UseReflectedRebound(player, 0);
        ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                      nlohmann::json{{"反動の先行入力のフレーム数", hitFrame},
                                                     {"反動の止めの最短のフレーム数", 20},
                                                     {"反動の押しの後に止めるフレーム数", 3},
                                                     {"先行入力で成功した時に止めるフレーム数", stopFrames}}),
                  0u);
        ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, -1, NS::Vector3{}));
        EXPECT_EQ(CountReboundStopFrames(player, false), stopFrames);
        player->Update(false);
        EXPECT_TRUE(player->IsDashRebounding());
    }
}

TEST(PlayerAirDashTest, SecondPressInTheStopDoesNotExtendTheStop)
{
    const int hitFrame = FramesToTheFrontWall();
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                  nlohmann::json{{"反動の止めの最短のフレーム数", 12},
                                                 {"反動の押しの後に止めるフレーム数", 4}}),
              0u);
    ASSERT_TRUE(DashIntoFrontWallPressing(player, hitFrame, -1, NS::Vector3{}));
    PressInTheReboundStop(player);
    player->Update(false);
    player->Update(true);
    // 最初に押したフレームと、その後の 2 フレームを数えてから、残りを数える
    EXPECT_EQ(2 + CountReboundStopFrames(player, false), 4);
}

namespace
{
    // direction がカメラの水平の前から右へ 90 度になる所へ、追従カメラを置き直す
    void AimSidewaysTo(FollowCameraActor* camera, const NS::Vector3& direction)
    {
        const NS::Vector3 forward{-direction.z, 0.0f, direction.x};
        const nlohmann::json fields{{"初期ヨー", std::atan2(forward.x, forward.z)}, {"初期ピッチ", 0.0f}, {"待機時距離", 5.0f}};
        ASSERT_EQ(NS::ApplyJsonFields(&camera->Vcam(), fields), 0u);
        camera->Vcam().ResetPose();
    }
}

// 反発方向の水平の成分は、ヒットストップが終わって向きを選んだ後にだけカメラへ渡す
TEST(PlayerAirDashTest, CameraStateCarriesTheChosenDirectionOnlyAfterTheChoice)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    FollowCameraActor* camera = PlaceFollowCamera(scene, player, nlohmann::json::object());
    ASSERT_NE(camera, nullptr);
    ASSERT_TRUE(DashIntoFrontWall(player));

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    PressInTheReboundStop(player);
    ASSERT_TRUE(player->IsHitStopping());
    // ヒットストップ中は、どの向きを前にして置いたカメラも回らない
    for (const NS::Vector3& direction : {NS::Vector3{1.0f, 0.0f, 0.0f}, NS::Vector3{0.0f, 0.0f, -1.0f}})
    {
        AimSidewaysTo(camera, direction);
        const float held = camera->Vcam().Yaw();
        TickCameras(scene, 30);
        EXPECT_FLOAT_EQ(camera->Vcam().Yaw(), held);
    }

    StepToTheReboundRelease(player);
    ASSERT_TRUE(player->IsDashRebounding());
    NS::Vector3 expected = player->AirDash().LastRebound().shifted;
    expected.y = 0.0f;
    ASSERT_GT(expected.Length(), 0.1f);
    expected.Normalize();
    AimSidewaysTo(camera, expected);
    const float start = camera->Vcam().Yaw();
    TickCameras(scene, 180);
    EXPECT_NEAR(camera->Vcam().Yaw(), start + NS::DegreesToRadians(90.0f), NS::DegreesToRadians(0.5f));

    player->ResetState();
    AimSidewaysTo(camera, expected);
    const float afterReset = camera->Vcam().Yaw();
    TickCameras(scene, 30);
    EXPECT_FLOAT_EQ(camera->Vcam().Yaw(), afterReset);
}

// 反動の向きを選んだ後は、スティックを倒している間、カメラが回っても入力を世界へ回す向きを変えない
TEST(PlayerAirDashTest, StickHeldAfterTheReboundChoiceKeepsTheInputWayWhileTheCameraTurns)
{
    NS::Scene scene;
    TestViewCamera* camera = nullptr;
    PlayerActor* player = PlaceFloatingPlayer(scene, &camera);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    ASSERT_TRUE(DashIntoFrontWall(player));
    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    PressInTheReboundStop(player);
    StepToTheReboundRelease(player);
    ASSERT_TRUE(player->IsDashRebounding());
    // 向きを選んだ次のフレームに、倒したままのスティックを自機が見る
    player->Update(false);

    camera->SetPose(NS::Vector3{-5.0f, 5.0f, 0.0f}, NS::Vector3{0.0f, 5.0f, 0.0f});
    scene.GetCameraManager()->Update();
    player->Input().Update(*scene.GetCameraManager());
    player->Input().SetStick(0.0f, 1.0f);
    EXPECT_NEAR(player->Input().DesiredDirection().x, 0.0f, 1.0e-4f);
    EXPECT_NEAR(player->Input().DesiredDirection().z, 1.0f, 1.0e-4f);

    player->Input().SetStick(0.0f, 0.0f);
    player->Update(false);
    player->Input().Update(*scene.GetCameraManager());
    player->Input().SetStick(0.0f, 1.0f);
    EXPECT_NEAR(player->Input().DesiredDirection().x, 1.0f, 1.0e-4f);
    EXPECT_NEAR(player->Input().DesiredDirection().z, 0.0f, 1.0e-4f);
}

// スティックを倒したまま反動の状態を出たら、今のカメラの向きで読む
TEST(PlayerAirDashTest, StickHeldPastTheReboundEndReadsTheCameraAgain)
{
    NS::Scene scene;
    TestViewCamera* camera = nullptr;
    PlayerActor* player = PlaceFloatingPlayer(scene, &camera);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    ASSERT_TRUE(DashIntoFrontWall(player));
    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    PressInTheReboundStop(player);
    StepToTheReboundRelease(player);
    ASSERT_TRUE(player->IsDashRebounding());
    for (int frame = 0; frame < 120 && player->IsDashRebounding(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_FALSE(player->IsDashRebounding());
    player->Update(false);

    camera->SetPose(NS::Vector3{-5.0f, 5.0f, 0.0f}, NS::Vector3{0.0f, 5.0f, 0.0f});
    scene.GetCameraManager()->Update();
    player->Input().Update(*scene.GetCameraManager());
    player->Input().SetStick(0.0f, 1.0f);
    EXPECT_NEAR(player->Input().DesiredDirection().x, 1.0f, 1.0e-4f);
    EXPECT_NEAR(player->Input().DesiredDirection().z, 0.0f, 1.0e-4f);
}

// 反射から決める時も、操作なしの段の後の補正の段では、スティックを倒した側へ曲がる
TEST(PlayerAirDashTest, ReflectedReboundSteersTowardTheStickInTheSteerStage)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const nlohmann::json fields = ParamsFields(player);
    UseReflectedRebound(player, 0);
    ASSERT_TRUE(DashIntoFrontWall(player));
    // 時機の合った押しが無い反動は補正の段に入らないので、ヒットストップ中に押す
    PressInTheReboundStop(player);
    const int lock = fields.at("反動の操作なしのフレーム数").get<int>();
    for (int frame = 0; frame < 60 && player->AirDash().ReboundFrames() <= lock; ++frame)
    {
        player->Update(false);
    }

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    const int end = fields.at("反動の補正が終わるフレーム数").get<int>();
    for (int frame = 0; frame < 120 && player->AirDash().ReboundFrames() + 3 < end; ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsDashRebounding());
    const NS::Vector3 velocity = player->CharaCtrl().Velocity();
    EXPECT_GT(velocity.x, 0.0f);
    const float turned = std::atan2(velocity.x, -velocity.z);
    const float step = NS::PI * 2.0f / static_cast<float>(fields.at("向きの表の分割数").get<int>());
    EXPECT_LT(turned, step * 0.5f);
}

namespace
{
    void AddBackWall(NS::Scene& scene)
    {
        AddBox(scene, NS::Vector3{0.0f, 5.0f, -3.5f}, NS::Vector3{20.0f, 20.0f, 0.5f});
    }

    // 次の反動が始まるフレームまで、ボタンを放して進める
    bool StepToTheNextRebound(PlayerActor* player)
    {
        const NS::uint32 count = player->AirDash().ReboundCount();
        for (int frame = 0; frame < 120 && player->AirDash().ReboundCount() == count; ++frame)
        {
            player->Update(false);
        }
        return player->AirDash().ReboundCount() != count;
    }

    void PressAndStepToTheRelease(PlayerActor* player)
    {
        PressInTheReboundStop(player);
        StepToTheReboundRelease(player);
    }
}

// 2〜4 フレームおきの連打のまま前と後ろの壁の間を往復すると、反動の間の押しはエアダッシュにならず、
// 次の壁の先行入力に入って毎回成功する
TEST(PlayerAirDashTest, MashingBetweenTwoWallsKeepsTheChainWithoutADash)
{
    for (const int interval : {2, 3, 4})
    {
        SCOPED_TRACE(interval);
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        ASSERT_NE(player, nullptr);
        AddFrontWall(scene);
        AddBackWall(scene);
        UseReflectedRebound(player, 0);
        ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                      nlohmann::json{{"反動の先行入力のフレーム数", 8},
                                                     {"反動の操作なしのフレーム数", 9},
                                                     {"反動の後にエアダッシュを受けるまでのフレーム数", 18},
                                                     {"反動の補正が終わるフレーム数", 36}}),
                  0u);
        MoveStick(player, NS::Vector3{0.0f, 0.0f, 1.0f}, 1.0f);
        player->Update(true);
        MoveStick(player, NS::Vector3{}, 0.0f);

        int dashesAfterARebound = 0;
        // 操作なしの段の後の、待ちの中に入った押しの数。0 だとこのテストは待ちを確かめていない
        int pressesInTheWait = 0;
        bool missed = false;
        int lastChain = 0;
        bool wasDashing = true;
        for (int frame = 1; frame < 240; ++frame)
        {
            const bool press = frame % interval == 0;
            if (press && player->IsDashRebounding() && !player->IsHitStopping() &&
                player->AirDash().ReboundFrames() > 9)
            {
                ++pressesInTheWait;
            }
            player->Update(press);
            const bool dashing = player->IsAirDashing();
            if (dashing && !wasDashing && player->AirDash().ReboundCount() > 0)
            {
                ++dashesAfterARebound;
            }
            wasDashing = dashing;
            const int chain = player->AirDash().ReboundChain();
            if (chain < lastChain)
            {
                missed = true;
            }
            lastChain = chain;
        }
        EXPECT_GT(pressesInTheWait, 0);
        EXPECT_EQ(dashesAfterARebound, 0);
        EXPECT_FALSE(missed);
        EXPECT_GE(player->AirDash().ReboundChain(), 4);
    }
}

// 反動の待ちの中で 1 回だけ押し、次の壁のヒットストップでは押さない。先行入力があればその押しで次の反動が成功し、
// 先行入力が 0 なら失敗する
TEST(PlayerAirDashTest, PressInTheDashWaitCountsForTheNextWall)
{
    for (const int buffer : {30, 0})
    {
        SCOPED_TRACE(buffer);
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        ASSERT_NE(player, nullptr);
        AddFrontWall(scene);
        AddBackWall(scene);
        UseReflectedRebound(player, 0);
        ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                      nlohmann::json{{"反動の先行入力のフレーム数", buffer},
                                                     {"反動の操作なしのフレーム数", 9},
                                                     {"反動の後にエアダッシュを受けるまでのフレーム数", 18},
                                                     {"反動の補正が終わるフレーム数", 36}}),
                  0u);
        ASSERT_TRUE(DashIntoFrontWall(player));
        PressAndStepToTheRelease(player);
        ASSERT_EQ(player->AirDash().ReboundChain(), 1);

        for (int frame = 0; frame < 60 && player->AirDash().ReboundFrames() <= 9; ++frame)
        {
            player->Update(false);
        }
        ASSERT_TRUE(player->IsDashRebounding());
        ASSERT_EQ(player->AirDash().ReboundCount(), 1u) << "待ちに入る前に後ろの壁へ着いた";
        player->Update(true);
        ASSERT_FALSE(player->IsAirDashing());
        ASSERT_EQ(player->AirDash().ReboundCount(), 1u) << "押しより前に後ろの壁へ着いた";

        ASSERT_TRUE(StepToTheNextRebound(player));
        StepToTheReboundRelease(player);
        if (buffer > 0)
        {
            EXPECT_TRUE(player->IsDashRebounding());
            EXPECT_EQ(player->AirDash().ReboundChain(), 2);
        }
        else
        {
            EXPECT_FALSE(player->IsDashRebounding());
            EXPECT_EQ(player->AirDash().ReboundChain(), 0);
        }
    }
}

// ヒットストップ中に押して飛び出すたびに、連続の成功の数が 1 つ増える
TEST(PlayerAirDashTest, PressedReboundsRaiseTheChainAndAMissEndsIt)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    AddBackWall(scene);
    UseReflectedRebound(player, 0);
    ASSERT_TRUE(DashIntoFrontWall(player));
    EXPECT_EQ(player->AirDash().ReboundChain(), 0) << "当たっただけでは増えない";

    PressAndStepToTheRelease(player);
    EXPECT_EQ(player->AirDash().ReboundChain(), 1);

    ASSERT_TRUE(StepToTheNextRebound(player));
    EXPECT_EQ(player->AirDash().ReboundChain(), 1) << "次に当たっただけでは変わらない";
    PressAndStepToTheRelease(player);
    EXPECT_EQ(player->AirDash().ReboundChain(), 2);

    ASSERT_TRUE(StepToTheNextRebound(player));
    StepToTheReboundRelease(player);
    ASSERT_FALSE(player->IsDashRebounding());
    EXPECT_EQ(player->AirDash().ReboundChain(), 0);
}

// 反発速度の上限は、その反動が成功した時になる段階のフィールドから選ぶ
TEST(PlayerAirDashTest, ReboundSpeedIsCappedByTheFieldOfItsChainStage)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    AddBackWall(scene);
    UseReflectedRebound(player, 0);
    // 段階が上がるほど低い上限にして、飛んでいる速さがいつも次の上限より速いようにする
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                  nlohmann::json{{"返る速さの上限", 12.0f},
                                                 {"2 回目の返る速さの上限", 8.0f},
                                                 {"3 回目からの返る速さの上限", 5.0f}}),
              0u);

    ASSERT_TRUE(DashIntoFrontWall(player));
    EXPECT_NEAR(player->AirDash().LastRebound().speed, 12.0f, 1.0e-3f);
    PressAndStepToTheRelease(player);
    ASSERT_TRUE(StepToTheNextRebound(player));
    EXPECT_NEAR(player->AirDash().LastRebound().speed, 8.0f, 1.0e-3f);
    PressAndStepToTheRelease(player);
    ASSERT_TRUE(StepToTheNextRebound(player));
    EXPECT_NEAR(player->AirDash().LastRebound().speed, 5.0f, 1.0e-3f);
}

// 表から向きを選ぶ方式はヒットストップ中の押しを受けないので、飛び出しても成功に数えない
TEST(PlayerAirDashTest, ReboundWithoutAPressInTheStopDoesNotRaiseTheChain)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    ASSERT_TRUE(DashIntoFrontWall(player));

    StepToTheReboundRelease(player);

    ASSERT_TRUE(player->IsDashRebounding());
    EXPECT_EQ(player->AirDash().ReboundChain(), 0);
}

// 床に立って出したダッシュの反動は、接地したまま始まる
TEST(PlayerAirDashTest, ChainLastsThroughAGroundedReboundAndEndsOnTheGround)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    AddBox(scene, NS::Vector3{0.0f, 2.5f, 0.0f}, NS::Vector3{20.0f, 0.5f, 20.0f});
    UseReflectedRebound(player, 0);
    for (int frame = 0; frame < 300 && !player->CharaCtrl().IsGrounded(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->CharaCtrl().IsGrounded());
    ASSERT_TRUE(DashIntoFrontWall(player));

    PressAndStepToTheRelease(player);
    ASSERT_TRUE(player->IsDashRebounding());
    EXPECT_EQ(player->AirDash().ReboundChain(), 1);
    player->Update(false);
    ASSERT_TRUE(player->IsDashRebounding());
    EXPECT_EQ(player->AirDash().ReboundChain(), 1) << "飛び出した直後の歩では戻らない";

    for (int frame = 0; frame < 300 && (player->IsDashRebounding() || !player->CharaCtrl().IsGrounded()); ++frame)
    {
        player->Update(false);
    }
    ASSERT_FALSE(player->IsDashRebounding());
    ASSERT_TRUE(player->CharaCtrl().IsGrounded());
    EXPECT_EQ(player->AirDash().ReboundChain(), 0);
}

TEST(PlayerAirDashTest, ResetStateEndsTheChain)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    UseReflectedRebound(player, 0);
    ASSERT_TRUE(DashIntoFrontWall(player));
    PressAndStepToTheRelease(player);
    ASSERT_EQ(player->AirDash().ReboundChain(), 1);

    player->ResetState();

    EXPECT_EQ(player->AirDash().ReboundChain(), 0);
}

namespace
{
    struct ChainedSuccess
    {
        float ghostOpacity = 0.0f;
        int pressStopFrames = 0;         // 押したフレームの後に、止めが続いたフレーム数
        float traumaAfterPress = 0.0f;
        float traumaAfterRelease = 0.0f;
        bool flightEffect = false;
    };

    // 走っている所有者へ渡す項目に、名前が name の物があるか
    ChainedSuccess PressAndWatchTheRelease(NS::Scene& scene, PlayerActor* player)
    {
        NS::CameraManager* cameras = scene.GetCameraManager();
        for (int frame = 0; frame < 180; ++frame)
        {
            cameras->Update();
        }
        ChainedSuccess seen;
        PressInTheReboundStop(player);
        seen.ghostOpacity = player->Ghost()->SideOpacity();
        seen.traumaAfterPress = cameras->Trauma();
        for (int frame = 0; frame < 60 && player->IsHitStopping(); ++frame)
        {
            player->Update(false);
            ++seen.pressStopFrames;
        }
        player->Update(false);
        seen.traumaAfterRelease = cameras->Trauma();
        // 後ろの壁へは落ちながら当たって弱い演出になり、反動の尾は出ない
        seen.flightEffect = player->GetActorAction()->IsCuePlaying("地形の反動の明けの追加[2 回目]");
        return seen;
    }

    // 前の壁と後ろの壁の間で、ヒットストップ中の押しを 3 回続けて成功させる
    void ChainThreeSuccesses(NS::Scene& scene, PlayerActor*& outPlayer, std::vector<ChainedSuccess>& outSeen)
    {
        outPlayer = PlaceFloatingPlayer(scene);
        ASSERT_NE(outPlayer, nullptr);
        ASSERT_NE(scene.GetCameraManager(), nullptr);
        AddFrontWall(scene);
        AddBackWall(scene);
        UseReflectedRebound(outPlayer, 0);
        ASSERT_TRUE(DashIntoFrontWall(outPlayer));
        outSeen.push_back(PressAndWatchTheRelease(scene, outPlayer));
        ASSERT_TRUE(StepToTheNextRebound(outPlayer));
        outSeen.push_back(PressAndWatchTheRelease(scene, outPlayer));
        ASSERT_TRUE(StepToTheNextRebound(outPlayer));
        outSeen.push_back(PressAndWatchTheRelease(scene, outPlayer));
        ASSERT_EQ(outPlayer->AirDash().ReboundChain(), 3);
    }
}

TEST(PlayerAirDashTest, ChainedSuccessesLayerTheExtraSetsFromTheSecondOne)
{
    NS::Scene scene;
    PlayerActor* player = nullptr;
    std::vector<ChainedSuccess> seen;
    ChainThreeSuccesses(scene, player, seen);
    ASSERT_EQ(seen.size(), 3u);

    EXPECT_FLOAT_EQ(seen[0].traumaAfterPress, 0.0f);
    EXPECT_FLOAT_EQ(seen[0].traumaAfterRelease, 0.0f);
    EXPECT_FALSE(seen[0].flightEffect);

    EXPECT_GT(seen[1].traumaAfterPress, 0.0f);
    EXPECT_FLOAT_EQ(seen[1].traumaAfterRelease, seen[1].traumaAfterPress);
    EXPECT_TRUE(seen[1].flightEffect);

    EXPECT_GT(seen[2].traumaAfterPress, 0.0f);
    EXPECT_GT(seen[2].traumaAfterRelease, seen[2].traumaAfterPress);
    EXPECT_TRUE(seen[2].flightEffect);
}

// 押してから飛び出すまでの止めは、段階ごとのフィールドのフレーム数になる
TEST(PlayerAirDashTest, ChainedSuccessesStopLongerAfterThePress)
{
    NS::Scene scene;
    PlayerActor* player = nullptr;
    std::vector<ChainedSuccess> seen;
    ChainThreeSuccesses(scene, player, seen);
    ASSERT_EQ(seen.size(), 3u);
    const nlohmann::json fields = ParamsFields(player);
    const int first = fields.at("反動の押しの後に止めるフレーム数").get<int>();
    const int second = fields.at("2 回目の反動の押しの後に止めるフレーム数").get<int>();
    const int third = fields.at("3 回目からの反動の押しの後に止めるフレーム数").get<int>();
    ASSERT_GT(second, first);
    ASSERT_GT(third, second);

    EXPECT_EQ(seen[1].pressStopFrames - seen[0].pressStopFrames, second - first);
    EXPECT_EQ(seen[2].pressStopFrames - seen[1].pressStopFrames, third - second);
}

TEST(PlayerAirDashTest, ChainedSuccessesThickenTheGhost)
{
    NS::Scene scene;
    PlayerActor* player = nullptr;
    std::vector<ChainedSuccess> seen;
    ChainThreeSuccesses(scene, player, seen);
    ASSERT_EQ(seen.size(), 3u);
    const nlohmann::json fields = ParamsFields(player);
    const float first = fields.at("連続の成功 1 回目の残像の濃さの倍率").get<float>();
    const float second = fields.at("連続の成功 2 回目の残像の濃さの倍率").get<float>();
    const float third = fields.at("連続の成功 3 回目からの残像の濃さの倍率").get<float>();
    ASSERT_GT(seen[0].ghostOpacity, 0.0f);
    ASSERT_GT(second, first);

    EXPECT_NEAR(seen[1].ghostOpacity / seen[0].ghostOpacity, second / first, 1.0e-3f);
    EXPECT_NEAR(seen[2].ghostOpacity / seen[0].ghostOpacity, third / first, 1.0e-3f);
}

TEST(PlayerAirDashTest, ReboundChainStageStopsAtTheLastStage)
{
    EXPECT_EQ(ReboundFunc::ReboundChainStage(-1, 3), 0);
    EXPECT_EQ(ReboundFunc::ReboundChainStage(0, 3), 0);
    EXPECT_EQ(ReboundFunc::ReboundChainStage(1, 3), 1);
    EXPECT_EQ(ReboundFunc::ReboundChainStage(3, 3), 3);
    EXPECT_EQ(ReboundFunc::ReboundChainStage(7, 3), 3);
    // 段階の値は、成功が無ければ 1 回目、段階の数より大きい数は最後の値を選ぶ
    EXPECT_EQ(ReboundFunc::PickByChainStage(0, 10, 20, 30), 10);
    EXPECT_EQ(ReboundFunc::PickByChainStage(1, 10, 20, 30), 10);
    EXPECT_EQ(ReboundFunc::PickByChainStage(2, 10, 20, 30), 20);
    EXPECT_EQ(ReboundFunc::PickByChainStage(3, 10, 20, 30), 30);
    EXPECT_EQ(ReboundFunc::PickByChainStage(7, 10, 20, 30), 30);
}

namespace
{
    // フィールド「エアダッシュの重力」を gravity にする
    void UseAirDashGravity(PlayerActor* player, float gravity)
    {
        ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"エアダッシュの重力", gravity}}), 0u);
    }

    // フィールド「落ちたエアダッシュが床で反動になる当て方の下限」を facing にする
    void UseAirDashFallReboundMinFacing(PlayerActor* player, float facing)
    {
        ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                      nlohmann::json{{"落ちたエアダッシュが床で反動になる当て方の下限", facing}}),
                  0u);
    }
}

// 宙のエアダッシュは、水平の速さを保ったまま、フレームごとにフィールドの重力のぶんだけ下向きに速くなる
TEST(PlayerAirDashTest, AirborneDashFallsByTheGravityField)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    const float gravity = 20.0f;
    UseAirDashGravity(player, gravity);
    const float speed = DashSpeed(player);
    const float startHeight = player->Transform().Position().y;

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    ASSERT_TRUE(player->IsAirDashing());
    float previous = player->CharaCtrl().Velocity().y;
    for (int step = 0; step < 8; ++step)
    {
        SCOPED_TRACE(step);
        player->Update(false);
        ASSERT_TRUE(player->IsAirDashing());
        const NS::Vector3 velocity = player->CharaCtrl().Velocity();
        EXPECT_NEAR(velocity.y - previous, -gravity * NS::FrameTimer::FixedDelta(), 1.0e-3f);
        EXPECT_NEAR(velocity.x, speed, 1.0e-3f);
        previous = velocity.y;
    }
    EXPECT_LT(player->Transform().Position().y, startHeight);
}

TEST(PlayerAirDashTest, GroundedDashDoesNotFallOrReboundOffItsFloor)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    UseAirDashGravity(player, 20.0f);
    AddBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, NS::Vector3{50.0f, 0.5f, 50.0f});
    player->Transform().SetPosition(NS::Vector3{0.0f, 0.9f, 0.0f});
    for (int frame = 0; frame < 5; ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->CharaCtrl().IsGrounded());
    const int length = AirDashFrames(player);

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    ASSERT_TRUE(player->IsAirDashing());
    for (int step = 1; step < length; ++step)
    {
        SCOPED_TRACE(step);
        player->Update(false);
        ASSERT_FALSE(player->IsDashRebounding());
        EXPECT_NEAR(player->CharaCtrl().Velocity().y, 0.0f, 1.0e-3f);
    }
    EXPECT_EQ(player->AirDash().ReboundCount(), 0u);
}

// 当たらずに終わったフレームは、水平の速さだけを残る速さへ落とし、落ちてきた縦の速度は保つ
TEST(PlayerAirDashTest, DashKeepsItsFallWhenItEnds)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    UseAirDashGravity(player, 20.0f);
    UseAirDashFallReboundMinFacing(player, 1.0f);
    const int length = AirDashFrames(player);

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    for (int step = 1; step < length; ++step)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsAirDashing());
    const float falling = player->CharaCtrl().Velocity().y;
    ASSERT_LT(falling, -1.0f);

    player->Update(false);

    ASSERT_FALSE(player->IsAirDashing());
    EXPECT_NEAR(player->CharaCtrl().Velocity().x, ParamsFields(player).at("エアダッシュ後に残る速さ").get<float>(), 1.0e-3f);
    EXPECT_LE(player->CharaCtrl().Velocity().y, falling);
}

// 宙から出したエアダッシュは、落ちて平らな床に着いても反動にならず、フィールドのフレーム数の間は水平の速さを保つ
TEST(PlayerAirDashTest, AirborneDashLandingOnFlatFloorRunsItsFramesWithoutARebound)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    UseAirDashGravity(player, 40.0f);
    UseAirDashFallReboundMinFacing(player, 0.95f);
    AddBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, NS::Vector3{50.0f, 0.5f, 50.0f});
    player->Transform().SetPosition(NS::Vector3{0.0f, 2.5f, 0.0f});
    const float speed = DashSpeed(player);
    const int length = AirDashFrames(player);

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    ASSERT_TRUE(player->IsAirDashing());
    ASSERT_FALSE(player->CharaCtrl().IsGrounded());
    for (int step = 1; step < length; ++step)
    {
        SCOPED_TRACE(step);
        player->Update(false);
        ASSERT_TRUE(player->IsAirDashing());
        EXPECT_NEAR(player->CharaCtrl().Velocity().x, speed, 1.0e-3f);
    }
    EXPECT_TRUE(player->CharaCtrl().IsGrounded());
    EXPECT_EQ(player->AirDash().ReboundCount(), 0u);
}

// フィールドの下限より深く落ちて平らな床に着くと、ボタンを放していても床で反動になる
TEST(PlayerAirDashTest, AirborneDashFallingDeepOntoFlatFloorRebounds)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    UseAirDashGravity(player, 40.0f);
    UseAirDashFallReboundMinFacing(player, 0.5f);
    AddBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, NS::Vector3{50.0f, 0.5f, 50.0f});
    player->Transform().SetPosition(NS::Vector3{0.0f, 2.5f, 0.0f});
    const int length = AirDashFrames(player);

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    ASSERT_TRUE(player->IsAirDashing());
    for (int step = 1; step < length && !player->IsDashRebounding(); ++step)
    {
        player->Update(false);
    }
    EXPECT_TRUE(player->IsDashRebounding());
    EXPECT_EQ(player->AirDash().ReboundCount(), 1u);
}

// 深く落ちているエアダッシュは、フィールドのフレーム数を過ぎても床に着くまで続き、床で反動になる
TEST(PlayerAirDashTest, DeepFallingDashLastsPastItsFramesUntilItReboundsOffTheFloor)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    UseAirDashGravity(player, 40.0f);
    UseAirDashFallReboundMinFacing(player, 0.5f);
    AddBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, NS::Vector3{200.0f, 0.5f, 200.0f});
    player->Transform().SetPosition(NS::Vector3{0.0f, 20.0f, 0.0f});
    const int length = AirDashFrames(player);

    MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
    player->Update(true);
    MoveStick(player, NS::Vector3{}, 0.0f);
    ASSERT_TRUE(player->IsAirDashing());
    for (int step = 1; step <= length + 2; ++step)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->IsAirDashing());
    for (int step = 0; step < 120 && player->IsAirDashing(); ++step)
    {
        player->Update(false);
    }
    EXPECT_TRUE(player->IsDashRebounding());
    EXPECT_EQ(player->AirDash().ReboundCount(), 1u);
}

// 深く落ちて床に当たった反動は、ダッシュの速さを超えた分だけ速く返る
TEST(PlayerAirDashTest, DeepFallReboundReturnsAtTheImpactSpeedUpToTheMaxSpeed)
{
    for (const bool capped : {false, true})
    {
        SCOPED_TRACE(capped);
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        ASSERT_NE(player, nullptr);
        const float gravity = 40.0f;
        UseAirDashGravity(player, gravity);
        UseAirDashFallReboundMinFacing(player, 0.5f);
        float maxSpeed = 1000.0f;
        if (capped)
        {
            maxSpeed = 15.0f;
        }
        ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"返る速さの上限", maxSpeed}}), 0u);
        AddBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, NS::Vector3{200.0f, 0.5f, 200.0f});
        player->Transform().SetPosition(NS::Vector3{0.0f, 20.0f, 0.0f});
        const float dashRebound =
            DashSpeed(player) * ParamsFields(player).at("返る速さのダッシュの速さに対する倍率").get<float>();

        MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
        player->Update(true);
        MoveStick(player, NS::Vector3{}, 0.0f);
        NS::Vector3 before = player->CharaCtrl().Velocity();
        for (int step = 0; step < 200 && !player->IsDashRebounding(); ++step)
        {
            before = player->CharaCtrl().Velocity();
            player->Update(false);
        }
        ASSERT_TRUE(player->IsDashRebounding());
        before.y -= gravity * NS::FrameTimer::FixedDelta();
        const float impact = before.Length();
        ASSERT_GT(impact, DashSpeed(player) + 1.0f);
        // ダッシュの速さから決めた速さに、ダッシュの速さを超えた分を足す
        float expected = dashRebound + (impact - DashSpeed(player));
        if (capped)
        {
            expected = maxSpeed;
        }
        EXPECT_NEAR(player->AirDash().LastRebound().speed, expected, 1.0e-2f);
    }
}

// 深く落ちて平らな床に当たった反動は、落ちた高さに関わらず、ダッシュの向きへ、床からフィールドの角度だけ上へ返る
TEST(PlayerAirDashTest, DeepFallReboundLeavesTheFloorAtTheFieldAngleFromAnyHeight)
{
    for (const float height : {2.5f, 20.0f})
    {
        SCOPED_TRACE(height);
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        ASSERT_NE(player, nullptr);
        UseAirDashGravity(player, 40.0f);
        UseAirDashFallReboundMinFacing(player, 0.5f);
        AddBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, NS::Vector3{200.0f, 0.5f, 200.0f});
        player->Transform().SetPosition(NS::Vector3{0.0f, height, 0.0f});
        const float radians =
            NS::ToRadians(NS::Degrees{ParamsFields(player).at("床の反動で飛び出す角度").get<float>()}).value;

        MoveStick(player, NS::Vector3{1.0f, 0.0f, 0.0f}, 1.0f);
        player->Update(true);
        MoveStick(player, NS::Vector3{}, 0.0f);
        for (int step = 0; step < 200 && !player->IsDashRebounding(); ++step)
        {
            player->Update(false);
        }
        ASSERT_TRUE(player->IsDashRebounding());
        const NS::Vector3 assigned = player->AirDash().LastRebound().assigned;
        EXPECT_NEAR(assigned.x, std::cos(radians), 1.0e-3f);
        EXPECT_NEAR(assigned.y, std::sin(radians), 1.0e-3f);
        EXPECT_NEAR(assigned.z, 0.0f, 1.0e-3f);
    }
}

// 速く飛んでいる途中にエアダッシュで壁へ当てると、出す前の速さが反発速度に出る
TEST(PlayerAirDashTest, DashFromAFastFlightReboundsOffTheWallAtTheSpeedBeforeTheDash)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    const float dashRebound =
        DashSpeed(player) * ParamsFields(player).at("返る速さのダッシュの速さに対する倍率").get<float>();
    const float flight = DashSpeed(player) + 8.0f;
    player->CharaCtrl().SetVelocity(NS::Vector3{0.0f, 0.0f, flight});
    ASSERT_EQ(NS::ApplyJsonFields(&player->Params(), nlohmann::json{{"返る速さの上限", 1000.0f}}), 0u);

    ASSERT_TRUE(DashIntoFrontWall(player));

    // ダッシュの速さから決めた速さに、出す前の速さがダッシュの速さを超えた分を足す
    EXPECT_NEAR(player->AirDash().LastRebound().speed, dashRebound + 8.0f, 2.0f);
}

// ヒットストップ中に押して飛び出した後は、落下の状態でも、フィールドの下限以上の速さで壁に当たれば反動になる
TEST(PlayerAirDashTest, FallAfterAPressedReboundReboundsOffTheNextWallOnlyAboveTheMinSpeed)
{
    for (const bool fast : {true, false})
    {
        SCOPED_TRACE(fast);
        NS::Scene scene;
        PlayerActor* player = PlaceFloatingPlayer(scene);
        ASSERT_NE(player, nullptr);
        AddFrontWall(scene);
        AddBox(scene, NS::Vector3{0.0f, 5.0f, -10.5f}, NS::Vector3{20.0f, 40.0f, 0.5f});
        UseReflectedRebound(player, 0);
        float minSpeed = 1000.0f;
        if (fast)
        {
            minSpeed = 1.0f;
        }
        // 後ろの壁へ着く前に反動の状態が終わるよう、補正の段を短くする
        ASSERT_EQ(NS::ApplyJsonFields(&player->Params(),
                                      nlohmann::json{{"反動の補正が終わるフレーム数", 12},
                                                     {"反動の勢いで当たって反動になる速さの下限", minSpeed}}),
                  0u);
        ASSERT_TRUE(DashIntoFrontWall(player));
        PressAndStepToTheRelease(player);
        ASSERT_EQ(player->AirDash().ReboundChain(), 1);
        for (int frame = 0; frame < 60 && player->IsDashRebounding(); ++frame)
        {
            player->Update(false);
        }
        ASSERT_FALSE(player->IsDashRebounding());
        ASSERT_EQ(player->AirDash().ReboundCount(), 1u) << "落下の状態へ移る前に後ろの壁へ着いた";

        ASSERT_EQ(StepToTheNextRebound(player), fast);
        if (fast)
        {
            // 落ちながら当たっても、反発方向は落ちた分を含まない水平の向きから決める
            const NS::Vector3 velocity = player->CharaCtrl().Velocity();
            EXPECT_NEAR(velocity.x, 0.0f, 1.0e-3f);
            EXPECT_NEAR(velocity.y, 0.0f, 1.0e-3f);
            EXPECT_GT(velocity.z, 0.0f);
        }
    }
}

// 反射から決める方式で落ちながら壁に当たっても、落ちない時と同じく真後ろへ水平に返る
TEST(PlayerAirDashTest, FallingDashIntoAWallReboundsTheSameWayAsALevelDash)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    UseReflectedRebound(player, 0);
    UseAirDashGravity(player, 30.0f);
    AddFrontWall(scene);
    const float startHeight = player->Transform().Position().y;

    ASSERT_TRUE(DashIntoFrontWall(player));
    ASSERT_LT(player->Transform().Position().y, startHeight);
    const NS::Vector3 velocity = player->CharaCtrl().Velocity();
    EXPECT_NEAR(velocity.x, 0.0f, 1.0e-3f);
    EXPECT_NEAR(velocity.y, 0.0f, 1.0e-3f);
    EXPECT_LT(velocity.z, 0.0f);
}

// 成功の後にエアダッシュしても連続の成功の数は変わらず、次の成功で 1 つ増える
TEST(PlayerAirDashTest, AirDashKeepsTheChainAndTheNextSuccessRaisesIt)
{
    NS::Scene scene;
    PlayerActor* player = PlaceFloatingPlayer(scene);
    ASSERT_NE(player, nullptr);
    AddFrontWall(scene);
    // 後ろの壁は、反発した後にダッシュが戻る補正の段までは届かず、そこから出したダッシュが届く遠さに置く
    AddBox(scene, NS::Vector3{0.0f, 5.0f, -9.5f}, NS::Vector3{40.0f, 40.0f, 0.5f});
    UseReflectedRebound(player, 0);
    ASSERT_TRUE(DashIntoFrontWall(player));
    PressAndStepToTheRelease(player);
    ASSERT_EQ(player->AirDash().ReboundChain(), 1);

    MoveStick(player, NS::Vector3{0.0f, 0.0f, -1.0f}, 1.0f);
    for (int frame = 0; frame < 60 && !player->IsAirDashing(); ++frame)
    {
        player->Update(frame % 2 == 1);
    }
    MoveStick(player, NS::Vector3{}, 0.0f);
    ASSERT_TRUE(player->IsAirDashing());
    EXPECT_EQ(player->AirDash().ReboundChain(), 1);

    ASSERT_TRUE(StepToTheNextRebound(player));
    EXPECT_EQ(player->AirDash().ReboundChain(), 1);
    PressAndStepToTheRelease(player);
    EXPECT_EQ(player->AirDash().ReboundChain(), 2);
}
