#include "Game/Player/PlayerParams.h"
#include "Game/PlayerActor.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

// 空中の重力の強さの選び方を縛る

namespace
{
    constexpr float k_Dt = 1.0f / 60.0f;

    // 重力の 4 個の欄に、テストが前提にする値を書く
    void WriteGravityFields(GL::Player::PlayerParams& params)
    {
        ASSERT_EQ(NS::ApplyJsonFields(
                      &params,
                      {{"上昇重力", -25.0f}, {"下降重力", -35.0f}, {"頂点滞空 Vy", 1.0f}, {"頂点滞空倍率", 0.5f}}),
                  0u);
    }
} // namespace

// 重力の強さの選び方: 上りは上昇重力、下りは下降重力、縦の速さの大きさが頂点滞空 Vy 未満の間は頂点滞空倍率を掛ける
TEST(AirGravityTest, GravityAtPicksRiseFallAndTheApexBand)
{
    GL::Player::PlayerParams params;
    WriteGravityFields(params);
    EXPECT_FLOAT_EQ(params.GravityAt(5.0f), -25.0f);
    EXPECT_FLOAT_EQ(params.GravityAt(0.5f), -12.5f);
    EXPECT_FLOAT_EQ(params.GravityAt(-0.5f), -17.5f);
    EXPECT_FLOAT_EQ(params.GravityAt(-5.0f), -35.0f);
}

// 帯の境目の速さは帯の外
TEST(AirGravityTest, GravityAtLeavesTheBandEdgeOutside)
{
    GL::Player::PlayerParams params;
    WriteGravityFields(params);
    EXPECT_FLOAT_EQ(params.GravityAt(1.0f), -25.0f);
    EXPECT_FLOAT_EQ(params.GravityAt(-1.0f), -35.0f);
}

// PlayerActor::Gravity は調整値が選んだ強さを当てる。欄を変えると一緒に変わる
TEST(AirGravityTest, PlayerActorGravityMatchesTheParamsChoice)
{
    for (int pass = 0; pass < 2; ++pass)
    {
        // 回ごとにシーンを分け、前の回の自機の状態を持ち越さない
        NS::Scene scene;
        PlayerActor* spawned = SpawnFromActorFile<PlayerActor>(scene, "PlayerActor");
        ASSERT_NE(spawned, nullptr);
        PlayerActor& player = *spawned;
        if (pass == 1)
        {
            ASSERT_EQ(NS::ApplyJsonFields(
                          &player.Params(),
                          {{"上昇重力", -18.0f}, {"下降重力", -41.0f}, {"頂点滞空 Vy", 2.0f}, {"頂点滞空倍率", 0.3f}}),
                      0u);
        }
        for (const float vertical : {6.0f, 1.5f, 0.5f, -0.5f, -1.5f, -6.0f})
        {
            SCOPED_TRACE(pass);
            SCOPED_TRACE(vertical);
            player.CharaCtrl().SetVerticalVelocity(vertical);
            player.Gravity(k_Dt);
            EXPECT_FLOAT_EQ(player.CharaCtrl().VerticalVelocity(),
                            vertical + player.Params().GravityAt(vertical) * k_Dt);
        }
    }
}
