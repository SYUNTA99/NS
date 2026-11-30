#include "Game/Level/CameraHitModifiers.h"
#include "NSlib/CoreObject/SubObjs/CameraModifier.h"

#include <gtest/gtest.h>

#include <cmath>
#include <initializer_list>
#include <limits>
#include <memory>

// カメラのずれ: 位置と注視点を同じだけずらし、向きと地平線は変えない
// 世界の向きのまま押す形 (外れのつんのめり) と、カメラから見た向きへ写す形 (外れの離れる向きの揺れ) がある

namespace
{
    NS::Curve CurveOf(std::initializer_list<NS::Curve::Key> keys)
    {
        NS::Curve curve;
        for (const NS::Curve::Key& key : keys)
        {
            curve.keys[curve.count] = key;
            ++curve.count;
        }
        return curve;
    }

    NS::CameraPose PoseOf()
    {
        NS::CameraPose pose;
        pose.position = NS::Vector3{0.0f, 2.0f, -6.0f};
        pose.target = NS::Vector3{0.0f, 1.0f, 0.0f};
        return pose;
    }

    // 積んだ後の最初の 1 回は進まないので、frame フレーム目まで進めるには frame + 1 回まわす
    void AdvanceTo(NS::CameraModifier& modifier, int frame)
    {
        for (int i = 0; i <= frame; ++i)
        {
            modifier.Update();
        }
    }
} // namespace

// 世界の向きのまま、曲線の距離だけ位置と注視点を同じだけずらす
TEST(CameraNudge, WorldNudgeMovesPositionAndTargetByTheCurve)
{
    std::unique_ptr<GL::Level::CameraNudgeModifier> nudge = GL::Level::CameraNudgeModifier::Create(
        NS::Vector3{0.0f, 0.0f, 1.0f}, CurveOf({{0.0f, 0.2f}, {2.0f, 0.3f}, {8.0f, 0.0f}}), 9, false, 0.0f);
    ASSERT_NE(nudge, nullptr);
    const NS::CameraAxes axes;

    NS::CameraPose first = PoseOf();
    nudge->Modify(first, axes);
    EXPECT_NEAR(first.position.z, -5.8f, 1.0e-5f);
    EXPECT_NEAR(first.target.z, 0.2f, 1.0e-5f);
    EXPECT_NEAR(first.position.y, 2.0f, 1.0e-5f);

    AdvanceTo(*nudge, 1);
    NS::CameraPose second = PoseOf();
    nudge->Modify(second, axes);
    EXPECT_NEAR(second.position.z, -5.75f, 1.0e-5f);
    EXPECT_NEAR(second.target.z, 0.25f, 1.0e-5f);
}

// 画面へ写す形は、奥へ向かう分を捨て、画面の上で見える向きだけで曲線の距離ずらす
TEST(CameraNudge, ScreenNudgeUsesOnlyTheDirectionSeenFromTheCamera)
{
    NS::Vector3 rightAndAway{1.0f, 0.0f, 1.0f};
    rightAndAway.Normalize();
    std::unique_ptr<GL::Level::CameraNudgeModifier> nudge =
        GL::Level::CameraNudgeModifier::Create(rightAndAway, CurveOf({{0.0f, -0.5f}}), 4, true, 0.2f);
    ASSERT_NE(nudge, nullptr);

    NS::CameraPose pose = PoseOf();
    nudge->Modify(pose, NS::CameraAxes{});
    // 右へ飛ぶ反動の逆へ、画面の左へ 0.5 m。奥行きは変えない
    EXPECT_NEAR(pose.position.x, -0.5f, 1.0e-5f);
    EXPECT_NEAR(pose.position.z, -6.0f, 1.0e-5f);
    EXPECT_NEAR(pose.target.x, -0.5f, 1.0e-5f);
    EXPECT_NEAR(pose.target.z, 0.0f, 1.0e-5f);
}

// 向きがほぼ真っすぐ画面の奥を指す時は、画面の上の向きが決まらないので動かさない
// 画面へ写した向きの長さ 0.1 は、下限 0.2 以下なので動かさない
TEST(CameraNudge, ScreenNudgeHoldsStillWhenTheDirectionPointsIntoTheScreen)
{
    NS::Vector3 mostlyAway{0.1f, 0.0f, std::sqrt(1.0f - 0.1f * 0.1f)};
    mostlyAway.Normalize();
    std::unique_ptr<GL::Level::CameraNudgeModifier> nudge =
        GL::Level::CameraNudgeModifier::Create(mostlyAway, CurveOf({{0.0f, 0.5f}}), 4, true, 0.2f);
    ASSERT_NE(nudge, nullptr);

    NS::CameraPose pose = PoseOf();
    nudge->Modify(pose, NS::CameraAxes{});
    EXPECT_TRUE(pose.position == PoseOf().position);
    EXPECT_TRUE(pose.target == PoseOf().target);
}

// フレーム数を描き終えたら終わる。向きの無い・非数の・フレーム数 0 以下の設定は作らない
TEST(CameraNudge, FinishesAfterItsFramesAndRefusesBrokenSettings)
{
    const NS::Vector3 direction{1.0f, 0.0f, 0.0f};
    const NS::Curve distance = CurveOf({{0.0f, 0.3f}});
    std::unique_ptr<GL::Level::CameraNudgeModifier> nudge =
        GL::Level::CameraNudgeModifier::Create(direction, distance, 3, false, 0.0f);
    ASSERT_NE(nudge, nullptr);
    AdvanceTo(*nudge, 2);
    EXPECT_FALSE(nudge->IsFinished());
    nudge->Update();
    EXPECT_TRUE(nudge->IsFinished());

    EXPECT_EQ(GL::Level::CameraNudgeModifier::Create(direction, distance, 0, false, 0.0f), nullptr);
    EXPECT_EQ(GL::Level::CameraNudgeModifier::Create(NS::Vector3{0.0f, 0.0f, 0.0f}, distance, 3, false, 0.0f), nullptr);
    const NS::Vector3 notANumber{std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f};
    EXPECT_EQ(GL::Level::CameraNudgeModifier::Create(notANumber, distance, 3, false, 0.0f), nullptr);
    NS::Curve brokenCurve = distance;
    brokenCurve.keys[0].y = std::numeric_limits<float>::infinity();
    EXPECT_EQ(GL::Level::CameraNudgeModifier::Create(direction, brokenCurve, 3, false, 0.0f), nullptr);
    // 画面へ写す形で下限が 0 以下だと、向きが奥を真っすぐ指した時に 0 で割るので作らない
    EXPECT_EQ(GL::Level::CameraNudgeModifier::Create(direction, distance, 3, true, 0.0f), nullptr);
}
