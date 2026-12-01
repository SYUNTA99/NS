#include "Game/Player/ReboundDirections.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <span>
#include <vector>

// 反動の向きの表の作り方・割り当て・画面で見た入力補正・曲げの上限を縛る

namespace
{

    constexpr float k_Tolerance = 1.0e-4f;
    const float k_Diagonal = std::sqrt(0.5f);

    void ExpectNear(const NS::Vector3& actual, const NS::Vector3& expected)
    {
        EXPECT_NEAR(actual.x, expected.x, k_Tolerance);
        EXPECT_NEAR(actual.y, expected.y, k_Tolerance);
        EXPECT_NEAR(actual.z, expected.z, k_Tolerance);
    }

    ScreenAxes SideCamera()
    {
        return ScreenAxes{.right = NS::Vector3{0, 0, -1},
                          .up = NS::Vector3{0, 1, 0},
                          .forward = NS::Vector3{1, 0, 0},
                          .flatForward = NS::Vector3{1, 0, 0}};
    }

    ScreenAxes BehindCamera()
    {
        const float pitch = NS::k_Pi / 12.0f;
        return ScreenAxes{.right = NS::Vector3{1, 0, 0},
                          .up = NS::Vector3{0.0f, std::cos(pitch), std::sin(pitch)},
                          .forward = NS::Vector3{0.0f, -std::sin(pitch), std::cos(pitch)},
                          .flatForward = NS::Vector3{0, 0, 1}};
    }

    // 水平の向き yaw から pitch だけ見下ろすカメラ
    ScreenAxes ViewCamera(float yaw, float pitch)
    {
        const NS::Vector3 worldUp{0, 1, 0};
        const NS::Vector3 flatForward{std::sin(yaw), 0.0f, std::cos(yaw)};
        const NS::Vector3 right{flatForward.z, 0.0f, -flatForward.x};
        NS::Vector3 forward = flatForward * std::cos(pitch) - worldUp * std::sin(pitch);
        forward.Normalize();
        NS::Vector3 up = NS::Cross(forward, right);
        up.Normalize();
        return ScreenAxes{.right = right, .up = up, .forward = forward, .flatForward = flatForward};
    }

    // 同じに見なす差 10°・奥と手前の余裕 10°・表は 8 分割・合ったとみなす画面に映る長さ 0.5
    ReboundChoiceLimits Limits()
    {
        return ReboundChoiceLimits{.screenTieRadians = NS::k_Pi / 18.0f,
                                   .depthSlackRadians = NS::k_Pi / 18.0f,
                                   .stepRadians = ReboundFunc::DirectionStepRadians(8),
                                   .matchVisibleLength = 0.5f};
    }

    ReboundHit HitOn(std::span<const NS::Vector3> table, const NS::Vector3& incoming, const NS::Vector3& normal)
    {
        ReboundHit hit{.normal = normal, .incoming = incoming};
        EXPECT_TRUE(ReboundFunc::AssignReboundDirection(table, incoming, normal, hit.assigned));
        return hit;
    }

    struct WishedTurn
    {
        const char* input;
        float right;
        float up;
        NS::Vector3 wanted;
    };

    // 正面の壁へ奥に当てて真後ろへ返る所に入力し、欲しい向きへ 1 目盛り曲がる事を見る
    void ExpectWishedTurns(const ScreenAxes& screen, std::initializer_list<WishedTurn> wishes)
    {
        const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
        const ReboundHit hit = HitOn(table, NS::Vector3{0, 0, 1}, NS::Vector3{0, 0, -1});
        for (const WishedTurn& wish : wishes)
        {
            SCOPED_TRACE(wish.input);
            const ReboundChoice choice = ReboundFunc::ChooseReboundDirection(table, hit, screen, wish.right, wish.up, Limits());
            EXPECT_EQ(choice.result, ReboundInputResult::Shifted);
            ExpectNear(choice.direction, wish.wanted);
        }
    }
}

TEST(ReboundDirectionsTest, CountsMatchTheDocumentForEachDivisionAndShape)
{
    // 資料の表: 8 のとき①は 18 方向、②は 26 方向
    EXPECT_EQ(ReboundFunc::MakeReboundDirections(8, ReboundTableShape::ThreePlanes).size(), 18u);
    EXPECT_EQ(ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch).size(), 26u);
    EXPECT_EQ(ReboundFunc::MakeReboundDirections(12, ReboundTableShape::ThreePlanes).size(), 30u);
    EXPECT_EQ(ReboundFunc::MakeReboundDirections(16, ReboundTableShape::ThreePlanes).size(), 42u);
    EXPECT_EQ(ReboundFunc::MakeReboundDirections(12, ReboundTableShape::YawPitch).size(), 62u);
    EXPECT_EQ(ReboundFunc::MakeReboundDirections(16, ReboundTableShape::YawPitch).size(), 114u);
}

TEST(ReboundDirectionsTest, EveryDirectionIsUnitLengthAndDistinct)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    for (std::size_t i = 0; i < table.size(); ++i)
    {
        EXPECT_NEAR(table[i].Length(), 1.0f, k_Tolerance);
        for (std::size_t j = i + 1; j < table.size(); ++j)
        {
            EXPECT_GT(NS::AngleBetweenUnit(table[i], table[j]), 0.01f) << i << " と " << j << " が重なる";
        }
    }
}

TEST(ReboundDirectionsTest, UnsupportedDivisionsSnapToTheNearestSupportedOne)
{
    EXPECT_EQ(ReboundFunc::MakeReboundDirections(9, ReboundTableShape::YawPitch).size(), 26u);
    EXPECT_EQ(ReboundFunc::MakeReboundDirections(0, ReboundTableShape::YawPitch).size(), 26u);
    EXPECT_EQ(ReboundFunc::MakeReboundDirections(100, ReboundTableShape::YawPitch).size(), 114u);
    EXPECT_NEAR(ReboundFunc::DirectionStepRadians(8), NS::k_Pi / 4.0f, k_Tolerance);
    EXPECT_NEAR(ReboundFunc::DirectionStepRadians(13), NS::k_Pi / 6.0f, k_Tolerance);
}

TEST(ReboundDirectionsTest, ReflectionFlipsOnlyTheNormalComponent)
{
    // 床に斜め前下へ当たると、前へ進む成分は残って斜め前上へ
    const NS::Vector3 reflected = ReboundFunc::ReflectAcross(NS::Vector3{0.0f, -k_Diagonal, k_Diagonal}, NS::Vector3{0, 1, 0});
    ExpectNear(reflected, NS::Vector3{0.0f, k_Diagonal, k_Diagonal});
}

TEST(ReboundDirectionsTest, FrontWallSendsStraightBack)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const NS::Vector3 normal{0.0f, 0.0f, -1.0f};
    NS::Vector3 assigned{};
    ASSERT_TRUE(ReboundFunc::AssignReboundDirection(table, NS::Vector3{0, 0, 1}, normal, assigned));
    ExpectNear(assigned, NS::Vector3{0.0f, 0.0f, -1.0f});
}

TEST(ReboundDirectionsTest, ShallowSideWallHitSnapsAwayFromTheWall)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const float angle = NS::k_Pi / 18.0f;
    const NS::Vector3 dash{std::sin(angle), 0.0f, std::cos(angle)};
    const NS::Vector3 normal{-1.0f, 0.0f, 0.0f};
    NS::Vector3 assigned{};
    ASSERT_TRUE(ReboundFunc::AssignReboundDirection(table, dash, normal, assigned));
    ExpectNear(assigned, NS::Vector3{-k_Diagonal, 0.0f, k_Diagonal});
    const float wide = NS::k_Pi / 6.0f;
    ASSERT_TRUE(ReboundFunc::AssignReboundDirection(table, NS::Vector3{std::sin(wide), 0.0f, std::cos(wide)}, normal, assigned));
    ExpectNear(assigned, NS::Vector3{-k_Diagonal, 0.0f, k_Diagonal});
}

TEST(ReboundDirectionsTest, HorizontalDashIntoAFortyFiveDegreeSlopeGoesStraightUp)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const NS::Vector3 normal{0.0f, k_Diagonal, -k_Diagonal};
    NS::Vector3 assigned{};
    ASSERT_TRUE(ReboundFunc::AssignReboundDirection(table, NS::Vector3{0, 0, 1}, normal, assigned));
    ExpectNear(assigned, NS::Vector3{0.0f, 1.0f, 0.0f});
}

TEST(ReboundDirectionsTest, ThreePlaneTableMissesTheCornerThatYawPitchHas)
{
    // ①は斜めの坂に斜めに当たると物理の向きから大きく外れる
    const NS::Vector3 corner = NS::Vector3{1.0f, 1.0f, 1.0f} / std::sqrt(3.0f);
    const NS::Vector3 normal = corner;
    const NS::Vector3 dash = -corner;
    NS::Vector3 planes{};
    NS::Vector3 yawPitch{};
    ASSERT_TRUE(ReboundFunc::AssignReboundDirection(ReboundFunc::MakeReboundDirections(8, ReboundTableShape::ThreePlanes), dash, normal, planes));
    ASSERT_TRUE(ReboundFunc::AssignReboundDirection(ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch), dash, normal, yawPitch));
    EXPECT_GT(NS::AngleBetweenUnit(planes, corner), NS::AngleBetweenUnit(yawPitch, corner) + 0.1f);
}

TEST(ReboundDirectionsTest, NoInputKeepsTheAssignedDirection)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{0, 0, 1}, NS::Vector3{0, 0, -1});
    const ReboundChoice choice = ReboundFunc::ChooseReboundDirection(table, hit, SideCamera(), 0.0f, 0.0f, Limits());
    EXPECT_EQ(choice.result, ReboundInputResult::Kept);
    ExpectNear(choice.direction, hit.assigned);
}

TEST(ReboundDirectionsTest, SideViewInputMatchingTheAssignedDirectionKeepsIt)
{
    // 奥の左へ返る反射は、画面では真横の左と同じに見える
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit =
        HitOn(table, NS::Vector3{-k_Diagonal, 0.0f, -k_Diagonal}, NS::Vector3{k_Diagonal, 0.0f, k_Diagonal});
    ExpectNear(hit.assigned, NS::Vector3{k_Diagonal, 0.0f, k_Diagonal});
    const ReboundChoice choice = ReboundFunc::ChooseReboundDirection(table, hit, SideCamera(), -1.0f, 0.0f, Limits());
    EXPECT_EQ(choice.result, ReboundInputResult::Matched);
    ExpectNear(choice.direction, hit.assigned);
}

TEST(ReboundDirectionsTest, DepthNeverExceedsWhatTheDashHadBeforeTheHit)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{0, 0, 1}, NS::Vector3{0.5f, 0.0f, -std::sqrt(0.75f)});
    ExpectNear(hit.assigned, NS::Vector3{k_Diagonal, 0.0f, -k_Diagonal});
    const ReboundChoice choice = ReboundFunc::ChooseReboundDirection(table, hit, SideCamera(), 0.0f, 1.0f, Limits());
    EXPECT_EQ(choice.result, ReboundInputResult::Shifted);
    ExpectNear(choice.direction, NS::Vector3{0.0f, k_Diagonal, -k_Diagonal});
}

TEST(ReboundDirectionsTest, DepthLimitAllowsASlightlyTurnedCamera)
{
    // 横から見るカメラが 0.5°回り、当たる前の向きも同じだけずれていて、当たる前の奥の成分が 0 になる
    const float yaw = NS::k_Pi / 360.0f;
    const ScreenAxes camera{.right = NS::Vector3{-std::sin(yaw), 0.0f, -std::cos(yaw)},
                            .up = NS::Vector3{0, 1, 0},
                            .forward = NS::Vector3{std::cos(yaw), 0.0f, -std::sin(yaw)},
                            .flatForward = NS::Vector3{std::cos(yaw), 0.0f, -std::sin(yaw)}};
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{std::sin(yaw), 0.0f, std::cos(yaw)}, NS::Vector3{0, 0, -1});
    ExpectNear(hit.assigned, NS::Vector3{0, 0, -1});
    const ReboundChoice choice = ReboundFunc::ChooseReboundDirection(table, hit, camera, 0.0f, 1.0f, Limits());
    EXPECT_EQ(choice.result, ReboundInputResult::Shifted);
    ExpectNear(choice.direction, NS::Vector3{0.0f, k_Diagonal, -k_Diagonal});
}

TEST(ReboundDirectionsTest, InputOffTheAssignedDirectionTurnsOnlyOneStep)
{
    // 45°の坂で真上へ 90°曲がって返る所に右を入力すると、1 段先の右上へ曲がる
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{0, 0, 1}, NS::Vector3{0.0f, k_Diagonal, -k_Diagonal});
    const ReboundChoice side = ReboundFunc::ChooseReboundDirection(table, hit, SideCamera(), 1.0f, 0.0f, Limits());
    EXPECT_EQ(side.result, ReboundInputResult::Shifted);
    ExpectNear(side.direction, NS::Vector3{0.0f, k_Diagonal, -k_Diagonal});
    const ReboundChoice behind = ReboundFunc::ChooseReboundDirection(table, hit, BehindCamera(), 1.0f, 0.0f, Limits());
    EXPECT_EQ(behind.result, ReboundInputResult::Shifted);
    ExpectNear(behind.direction, NS::Vector3{k_Diagonal, k_Diagonal, 0.0f});
}

TEST(ReboundDirectionsTest, StraightUpWithUpInputStaysStraightUpFromEveryView)
{
    // 45°の坂へ水平に当てて真上へ返る所に上を入力すると、どの視点でも真上のまま合う
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{0, 0, 1}, NS::Vector3{0.0f, k_Diagonal, -k_Diagonal});
    ExpectNear(hit.assigned, NS::Vector3{0, 1, 0});
    for (const ScreenAxes& screen : {BehindCamera(), SideCamera()})
    {
        const ReboundChoice choice = ReboundFunc::ChooseReboundDirection(table, hit, screen, 0.0f, 1.0f, Limits());
        EXPECT_EQ(choice.result, ReboundInputResult::Matched);
        ExpectNear(choice.direction, NS::Vector3{0, 1, 0});
    }
}

TEST(ReboundDirectionsTest, WideningDashOnASlopeChangesTheReboundOnlyForward)
{
    // +Z へ上る 45°の坂へ右へずらして当て、入力はダッシュの向きのまま
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const NS::Vector3 normal{0.0f, k_Diagonal, -k_Diagonal};
    std::vector<NS::Vector3> seen{};
    for (int tenths = 180; tenths <= 400; ++tenths)
    {
        const float yaw = NS::k_Pi * static_cast<float>(tenths) / 1800.0f;
        const ReboundHit hit = HitOn(table, NS::Vector3{std::sin(yaw), 0.0f, std::cos(yaw)}, normal);
        const ReboundChoice choice =
            ReboundFunc::ChooseReboundDirection(table, hit, BehindCamera(), std::sin(yaw), std::cos(yaw), Limits());
        if (seen.empty() || !NS::IsNearlyParallel(seen.back(), choice.direction))
        {
            seen.push_back(choice.direction);
        }
    }
    ASSERT_EQ(seen.size(), 3u);
    ExpectNear(seen[0], NS::Vector3{0.0f, 1.0f, 0.0f});
    ExpectNear(seen[1], NS::Vector3{0.5f, k_Diagonal, 0.5f});
    ExpectNear(seen[2], NS::Vector3{k_Diagonal, k_Diagonal, 0.0f});
}

TEST(ReboundDirectionsTest, TwoSameLookingStepsOnBothSidesKeepTheAssignedDirection)
{
    // 奥の下へ進んで正面の壁に当たり、手前の下へ返る所に、後ろから見て上を入力する
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{0.0f, -k_Diagonal, k_Diagonal}, NS::Vector3{0, 0, -1});
    ExpectNear(hit.assigned, NS::Vector3{0.0f, -k_Diagonal, -k_Diagonal});
    for (const float yaw : {-NS::k_Pi / 60.0f, 0.0f, NS::k_Pi / 60.0f})
    {
        const ReboundChoice choice =
            ReboundFunc::ChooseReboundDirection(table, hit, ViewCamera(yaw, NS::k_Pi / 12.0f), 0.0f, 1.0f, Limits());
        EXPECT_EQ(choice.result, ReboundInputResult::Kept) << "カメラ " << yaw;
        ExpectNear(choice.direction, hit.assigned);
    }
}

TEST(ReboundDirectionsTest, FrontWallBounceCanShiftToTheEightNeighborsAndInputOnlyPicksThem)
{
    // 正面の壁で真後ろへ返る所の曲げられる先は、傾きと水平の番号を 1 つまで動かした 8 つ
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{0, 0, 1}, NS::Vector3{0, 0, -1});
    const std::ptrdiff_t neighbors =std::count_if(table.begin(), table.end(), [&](const NS::Vector3& direction) {
        return ReboundFunc::CanShiftReboundTo(direction, hit, BehindCamera(), Limits());
    });
    EXPECT_EQ(neighbors, 8);
    EXPECT_FALSE(ReboundFunc::CanShiftReboundTo(hit.assigned, hit, BehindCamera(), Limits()));
    for (int i = 0; i < 16; ++i)
    {
        const float angle = NS::k_Pi / 8.0f * static_cast<float>(i);
        const ReboundChoice choice =
            ReboundFunc::ChooseReboundDirection(table, hit, BehindCamera(), std::cos(angle), std::sin(angle), Limits());
        if (choice.result == ReboundInputResult::Shifted)
        {
            EXPECT_TRUE(ReboundFunc::CanShiftReboundTo(choice.direction, hit, BehindCamera(), Limits())) << "入力の角度 " << i;
        }
    }
}

TEST(ReboundDirectionsTest, NeighborDeeperThanTheDashCannotBeShiftedTo)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{0.0f, -k_Diagonal, k_Diagonal}, NS::Vector3{0, 0, -1});
    EXPECT_FALSE(ReboundFunc::CanShiftReboundTo(NS::Vector3{0, 0, -1}, hit, BehindCamera(), Limits()));
    EXPECT_TRUE(ReboundFunc::CanShiftReboundTo(NS::Vector3{-0.5f, -k_Diagonal, -0.5f}, hit, BehindCamera(), Limits()));
}

TEST(ReboundDirectionsTest, SlightlyTurnedCameraDoesNotTurnAFrontWallBounceSideways)
{
    // 後ろから見て前を入力し、正面の壁へ水平に当てると上・手前へ曲がる
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{0, 0, 1}, NS::Vector3{0, 0, -1});
    for (const float yaw : {-NS::k_Pi / 60.0f, NS::k_Pi / 60.0f})
    {
        const ReboundChoice choice =
            ReboundFunc::ChooseReboundDirection(table, hit, ViewCamera(yaw, NS::k_Pi / 12.0f), 0.0f, 1.0f, Limits());
        EXPECT_EQ(choice.result, ReboundInputResult::Shifted) << "カメラ " << yaw;
        ExpectNear(choice.direction, NS::Vector3{0.0f, k_Diagonal, -k_Diagonal});
    }
    const ReboundHit falling = HitOn(table, NS::Vector3{0.0f, -0.5f, std::sqrt(0.75f)}, NS::Vector3{0, 0, -1});
    ExpectNear(falling.assigned, NS::Vector3{0.0f, -k_Diagonal, -k_Diagonal});
    for (const float yaw : {-NS::k_Pi / 60.0f, NS::k_Pi / 60.0f})
    {
        const ReboundChoice choice =
            ReboundFunc::ChooseReboundDirection(table, falling, ViewCamera(yaw, NS::k_Pi / 12.0f), 0.0f, 1.0f, Limits());
        EXPECT_EQ(choice.result, ReboundInputResult::Shifted) << "カメラ " << yaw;
        ExpectNear(choice.direction, NS::Vector3{0, 0, -1});
    }
}

TEST(ReboundDirectionsTest, BehindViewDownInputOffAStraightUpBounceKeepsStraightUp)
{
    // 45°の坂で真上へ返る所に、後ろから見て下を入力する
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{0, 0, 1}, NS::Vector3{0.0f, k_Diagonal, -k_Diagonal});
    const ReboundChoice choice = ReboundFunc::ChooseReboundDirection(table, hit, BehindCamera(), 0.0f, -1.0f, Limits());
    EXPECT_EQ(choice.result, ReboundInputResult::Kept);
    ExpectNear(choice.direction, NS::Vector3{0, 1, 0});
}

TEST(ReboundDirectionsTest, InputIntoTheFloorIsDroppedInsteadOfTurningUp)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const ReboundHit hit = HitOn(table, NS::Vector3{0.0f, -k_Diagonal, k_Diagonal}, NS::Vector3{0, 1, 0});
    ExpectNear(hit.assigned, NS::Vector3{0.0f, k_Diagonal, k_Diagonal});
    const ReboundChoice choice =
        ReboundFunc::ChooseReboundDirection(table, hit, ViewCamera(NS::k_Pi, NS::k_Pi / 12.0f), 0.0f, -1.0f, Limits());
    EXPECT_EQ(choice.result, ReboundInputResult::Kept);
    ExpectNear(choice.direction, hit.assigned);
}

TEST(ReboundDirectionsTest, WishedTurnsFromBehind)
{
    // 下は真後ろが画面に 0.26 しか映らないので合ったにせず、画面の下・手前へ曲げる
    ExpectWishedTurns(ViewCamera(0.0f, NS::k_Pi / 12.0f),
                      {{"下", 0.0f, -1.0f, NS::Vector3{0.0f, -k_Diagonal, -k_Diagonal}},
                       {"右下", k_Diagonal, -k_Diagonal, NS::Vector3{0.5f, -k_Diagonal, -0.5f}},
                       {"左下", -k_Diagonal, -k_Diagonal, NS::Vector3{-0.5f, -k_Diagonal, -0.5f}},
                       {"右上", k_Diagonal, k_Diagonal, NS::Vector3{0.5f, k_Diagonal, -0.5f}},
                       {"左上", -k_Diagonal, k_Diagonal, NS::Vector3{-0.5f, k_Diagonal, -0.5f}}});
}

TEST(ReboundDirectionsTest, WishedTurnsFromTheFront)
{
    ExpectWishedTurns(ViewCamera(NS::k_Pi, NS::k_Pi / 12.0f),
                      {{"上", 0.0f, 1.0f, NS::Vector3{0.0f, k_Diagonal, -k_Diagonal}},
                       {"右上", k_Diagonal, k_Diagonal, NS::Vector3{-0.5f, k_Diagonal, -0.5f}},
                       {"左上", -k_Diagonal, k_Diagonal, NS::Vector3{0.5f, k_Diagonal, -0.5f}},
                       {"左下", -k_Diagonal, -k_Diagonal, NS::Vector3{0.5f, -k_Diagonal, -0.5f}},
                       {"右下", k_Diagonal, -k_Diagonal, NS::Vector3{-0.5f, -k_Diagonal, -0.5f}}});
}

TEST(ReboundDirectionsTest, WishedTurnsFromAbove)
{
    ExpectWishedTurns(ViewCamera(0.0f, NS::k_Pi * 7.0f / 18.0f),
                      {{"上", 0.0f, 1.0f, NS::Vector3{0.0f, k_Diagonal, -k_Diagonal}},
                       {"右上", k_Diagonal, k_Diagonal, NS::Vector3{0.5f, k_Diagonal, -0.5f}},
                       {"左上", -k_Diagonal, k_Diagonal, NS::Vector3{-0.5f, k_Diagonal, -0.5f}},
                       {"右下", k_Diagonal, -k_Diagonal, NS::Vector3{k_Diagonal, 0.0f, -k_Diagonal}},
                       {"左下", -k_Diagonal, -k_Diagonal, NS::Vector3{-k_Diagonal, 0.0f, -k_Diagonal}}});
}

TEST(ReboundDirectionsTest, WishedTurnsFromTheSide)
{
    // 横から見て壁の方へ入力すると、壁へ向かう分を壁に沿う上に置き換え、画面の右上へ曲げる
    for (const ScreenAxes& screen : {SideCamera(), ViewCamera(NS::k_Pi / 2.0f, NS::k_Pi / 12.0f)})
    {
        ExpectWishedTurns(screen, {{"左", -1.0f, 0.0f, NS::Vector3{0.0f, k_Diagonal, -k_Diagonal}}});
    }
}

TEST(ReboundDirectionsTest, ScreenUpTargetsUpOffAFrontWallWithALevelCamera)
{
    const NS::Vector3 back{0.0f, 0.0f, -1.0f};
    ExpectNear(ReboundFunc::ShiftInputOnScreen(back, NS::Vector3{1, 0, 0}, NS::Vector3{0, 1, 0}, NS::Vector3{0, 0, 1}, 0.0f, 1.0f),
               NS::Vector3{0, 1, 0});
}

TEST(ReboundDirectionsTest, ScreenUpTargetsIntoTheScreenWhenGoingStraightUp)
{
    const NS::Vector3 up{0.0f, 1.0f, 0.0f};
    ExpectNear(ReboundFunc::ShiftInputOnScreen(up, NS::Vector3{1, 0, 0}, NS::Vector3{0, 1, 0}, NS::Vector3{0, 0, 1}, 0.0f, 1.0f),
               NS::Vector3{0, 0, 1});
}

TEST(ReboundDirectionsTest, ScreenUpFollowsASteepCamera)
{
    // 60°見下ろすカメラでは画面の上が水平に近く、横へ進む時の上は世界の上でなく画面の奥側を向く
    const NS::Vector3 side{1.0f, 0.0f, 0.0f};
    const float pitch = NS::k_Pi / 3.0f;
    const NS::Vector3 forward{0.0f, -std::sin(pitch), std::cos(pitch)};
    const NS::Vector3 screenUp{0.0f, std::cos(pitch), std::sin(pitch)};
    ExpectNear(ReboundFunc::ShiftInputOnScreen(side, NS::Vector3{1, 0, 0}, screenUp, forward, 0.0f, 1.0f), screenUp);
}

TEST(ReboundDirectionsTest, TurnTowardStopsAtTheGivenAngle)
{
    const NS::Vector3 forward{0.0f, 0.0f, 1.0f};
    const NS::Vector3 right{1.0f, 0.0f, 0.0f};
    const float limit = NS::k_Pi / 18.0f;
    const NS::Vector3 turned = ReboundFunc::TurnToward(forward, right, limit);
    EXPECT_NEAR(NS::AngleBetweenUnit(turned, forward), limit, k_Tolerance);
    EXPECT_NEAR(turned.Length(), 1.0f, k_Tolerance);
    ExpectNear(ReboundFunc::TurnToward(forward, right, NS::k_Pi), right);
}

// D-08: 45°の物に当たって 90°曲がる時は、曲がった向きが画面に見える向きへ入力すると、合ったとして強く飛ぶ
TEST(ReboundDirectionsTest, InputTowardTheNinetyDegreeTurnIsMatchedForEveryFortyFiveDegreeFace)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const NS::Vector3 incoming{0, 0, 1};
    const NS::Vector3 worldUp{0, 1, 0};
    const NS::Vector3 side{1, 0, 0};
    for (int camera = 0; camera < 8; ++camera)
    {
        const ScreenAxes screen = ViewCamera(NS::k_Pi / 4.0f * static_cast<float>(camera), NS::k_Pi / 12.0f);
        for (int face = 0; face < 8; ++face)
        {
            const float around = NS::k_Pi / 4.0f * static_cast<float>(face);
            const NS::Vector3 turn = side * std::cos(around) + worldUp * std::sin(around);
            NS::Vector3 normal = turn - incoming;
            normal.Normalize();
            const ReboundHit hit = HitOn(table, incoming, normal);
            // 本人は曲がった向きが画面のどちらに見えるかを見て、スティックをその向きへ入れる
            const float onRight = NS::Dot(hit.assigned, screen.right);
            const float onUp = NS::Dot(hit.assigned, screen.up);
            if (std::sqrt(onRight * onRight + onUp * onUp) < Limits().matchVisibleLength)
            {
                continue;
            }
            const ReboundChoice choice = ReboundFunc::ChooseReboundDirection(table, hit, screen, onRight, onUp, Limits());
            const bool matched = choice.result == ReboundInputResult::Matched;
            EXPECT_TRUE(matched) << "カメラ " << camera * 45 << "° / 物 " << face * 45 << "° / 曲がる先 ("
                                 << hit.assigned.x << ", " << hit.assigned.y << ", " << hit.assigned.z
                                 << ") / 選んだ向き (" << choice.direction.x << ", " << choice.direction.y << ", "
                                 << choice.direction.z << ") / 結果 " << static_cast<int>(choice.result);
        }
    }
}

// 反射を基準にした反発方向と、入力の側への連続の曲げを縛る

namespace
{

    const float k_MinLeave = NS::k_Pi / 12.0f;
    const float k_BendStrength = 0.7f;

    const NS::Vector3 k_FrontWallNormal{0.0f, 0.0f, -1.0f};
}

TEST(ReboundReflectionTest, NoInputDirectionIsThePhysicalReflection)
{
    // 縦の軸のまわりに 30°回した壁へ、奥へ真っすぐ当てる
    const NS::Vector3 normal{0.5f, 0.0f, -std::sqrt(0.75f)};
    NS::Vector3 direction{};
    ASSERT_TRUE(ReboundFunc::ReflectedReboundDirection(NS::Vector3{0.0f, 0.0f, 2.0f}, normal, k_MinLeave, direction));
    ExpectNear(direction, NS::Vector3{std::sqrt(0.75f), 0.0f, -0.5f});
}

TEST(ReboundReflectionTest, ShallowReflectionIsLiftedToTheMinimumLeaveAngle)
{
    const float graze = NS::k_Pi * 10.0f / 180.0f;
    NS::Vector3 direction{};
    ASSERT_TRUE(ReboundFunc::ReflectedReboundDirection(NS::Vector3{std::cos(graze), 0.0f, std::sin(graze)},
                                          k_FrontWallNormal,
                                          k_MinLeave,
                                          direction));
    EXPECT_NEAR(NS::Dot(direction, k_FrontWallNormal), std::sin(k_MinLeave), k_Tolerance);
    EXPECT_GT(direction.x, 0.0f);
    EXPECT_NEAR(direction.Length(), 1.0f, k_Tolerance);
}

TEST(ReboundReflectionTest, ReflectionWithoutLengthFails)
{
    NS::Vector3 direction{1.0f, 2.0f, 3.0f};
    EXPECT_FALSE(ReboundFunc::ReflectedReboundDirection(NS::Vector3{}, k_FrontWallNormal, k_MinLeave, direction));
    ExpectNear(direction, NS::Vector3{1.0f, 2.0f, 3.0f});
}

TEST(ReboundReflectionTest, LiftFromSurfaceReturnsTheNormalWhenHeadingStraightIntoTheSurface)
{
    ExpectNear(ReboundFunc::LiftFromSurface(NS::Vector3{0.0f, 0.0f, 1.0f}, k_FrontWallNormal, k_MinLeave), k_FrontWallNormal);
}

TEST(ReboundReflectionTest, FlatInputOnTheFloorStaysAsItIs)
{
    // 床では水平の入力に面へ向かう分が無いので、そのまま
    const NS::Vector3 floorNormal{0.0f, 1.0f, 0.0f};
    ExpectNear(ReboundFunc::TurnIntoSurfaceUpward(NS::Vector3{0.0f, 0.0f, 1.0f}, floorNormal), NS::Vector3{0.0f, 0.0f, 1.0f});
    ExpectNear(ReboundFunc::TurnIntoSurfaceUpward(NS::Vector3{1.0f, 0.0f, 0.0f}, floorNormal), NS::Vector3{1.0f, 0.0f, 0.0f});
    ExpectNear(ReboundFunc::TurnIntoSurfaceUpward(NS::Vector3{}, floorNormal), NS::Vector3{});
}

TEST(ReboundReflectionTest, FlatInputTowardAWallTurnsUpward)
{
    ExpectNear(ReboundFunc::TurnIntoSurfaceUpward(NS::Vector3{0.0f, 0.0f, 1.0f}, k_FrontWallNormal), NS::Vector3{0.0f, 1.0f, 0.0f});
    ExpectNear(ReboundFunc::TurnIntoSurfaceUpward(NS::Vector3{1.0f, 0.0f, 0.0f}, k_FrontWallNormal), NS::Vector3{1.0f, 0.0f, 0.0f});
}

TEST(ReboundReflectionTest, InputAlongTheBaseKeepsTheBase)
{
    const NS::Vector3 base{0.0f, k_Diagonal, -k_Diagonal};
    ExpectNear(ReboundFunc::BendReboundTowardInput(base, base * 3.0f, k_FrontWallNormal, k_BendStrength, k_MinLeave), base);
    ExpectNear(ReboundFunc::BendReboundTowardInput(base, NS::Vector3{}, k_FrontWallNormal, k_BendStrength, k_MinLeave), base);
}

TEST(ReboundReflectionTest, OppositeInputKeepsTheBaseWithUnitLength)
{
    const NS::Vector3 base{0.0f, 0.0f, -1.0f};
    const NS::Vector3 bent = ReboundFunc::BendReboundTowardInput(base, NS::Vector3{0.0f, 0.0f, 1.0f}, k_FrontWallNormal, k_BendStrength, k_MinLeave);
    EXPECT_NEAR(bent.Length(), 1.0f, k_Tolerance);
    ExpectNear(bent, base);
}

TEST(ReboundReflectionTest, SideInputBendsTowardTheInput)
{
    // 手前へ反発方向に上の入力を足すと Normalize
    const NS::Vector3 base{0.0f, 0.0f, -1.0f};
    const NS::Vector3 bent = ReboundFunc::BendReboundTowardInput(base, NS::Vector3{0.0f, 1.0f, 0.0f}, k_FrontWallNormal, k_BendStrength, k_MinLeave);
    const float length = std::sqrt(1.0f + 0.7f * 0.7f);
    ExpectNear(bent, NS::Vector3{0.0f, 0.7f / length, -1.0f / length});
}

TEST(ReboundReflectionTest, AnyInputStaysWithinTheBendLimitAndAwayFromTheSurface)
{
    const float maxTurn = NS::k_Pi * 44.5f / 180.0f;
    const float step = NS::k_Pi / 12.0f;
    for (int basePitch = 1; basePitch <= 6; ++basePitch)
    {
        for (int baseYaw = 0; baseYaw < 24; ++baseYaw)
        {
            // 面から basePitch × 15°離れた反発方向
            const float leave = step * static_cast<float>(basePitch);
            const float around = step * static_cast<float>(baseYaw);
            const NS::Vector3 base{std::cos(leave) * std::cos(around),
                                   std::cos(leave) * std::sin(around),
                                   -std::sin(leave)};
            for (int inputPitch = -6; inputPitch <= 6; ++inputPitch)
            {
                for (int inputYaw = 0; inputYaw < 24; ++inputYaw)
                {
                    const float pitch = step * static_cast<float>(inputPitch);
                    const float yaw = step * static_cast<float>(inputYaw);
                    const NS::Vector3 input{std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)};
                    const NS::Vector3 bent = ReboundFunc::BendReboundTowardInput(base, input, k_FrontWallNormal, k_BendStrength, k_MinLeave);
                    ASSERT_NEAR(bent.Length(), 1.0f, k_Tolerance);
                    ASSERT_LE(NS::AngleBetweenUnit(base, bent), maxTurn);
                    ASSERT_GE(NS::Dot(bent, k_FrontWallNormal), std::sin(k_MinLeave) - k_Tolerance);
                }
            }
        }
    }
}

namespace
{

    // 前の壁から水平に yawDegrees だけ右へ傾いて反発方向
    NS::Vector3 BackTurnedRight(float yawDegrees)
    {
        const float yaw = NS::k_Pi * yawDegrees / 180.0f;
        return NS::Vector3{std::sin(yaw), 0.0f, -std::cos(yaw)};
    }

    // 表の向きから 15°以内はそろえ、30°より外はそのまま
    const float k_SnapFull = NS::k_Pi * 15.0f / 180.0f;
    const float k_SnapBlend = NS::k_Pi * 30.0f / 180.0f;
}

// 表の向きから許容角度の中の向きは、表の向きにそろう
TEST(ReboundSnapTest, DirectionWithinTheFullAngleBecomesTheTableDirection)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const NS::Vector3 snapped = ReboundFunc::SnapTowardTable(table, BackTurnedRight(12.0f), k_FrontWallNormal, k_SnapFull, k_SnapBlend, k_MinLeave);
    EXPECT_NEAR(snapped.x, 0.0f, k_Tolerance);
    EXPECT_NEAR(snapped.z, -1.0f, k_Tolerance);
}

// そろえる角度と寄せ始める角度の間は、表の向きへ寄るが、表の向きにはならない
TEST(ReboundSnapTest, DirectionBetweenTheTwoAnglesMovesPartWayToTheTableDirection)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const NS::Vector3 direction = BackTurnedRight(20.0f);
    const NS::Vector3 snapped = ReboundFunc::SnapTowardTable(table, direction, k_FrontWallNormal, k_SnapFull, k_SnapBlend, k_MinLeave);
    const NS::Vector3 back{0.0f, 0.0f, -1.0f};
    EXPECT_NEAR(snapped.Length(), 1.0f, k_Tolerance);
    EXPECT_LT(NS::AngleBetweenUnit(snapped, back), NS::AngleBetweenUnit(direction, back) - k_Tolerance);
    EXPECT_GT(NS::AngleBetweenUnit(snapped, back), k_Tolerance);
}

// 寄せ始める角度が表の向きの間隔より狭い時、どの表の向きからも遠い向きはそのまま返る
TEST(ReboundSnapTest, DirectionFarFromEveryTableDirectionIsKept)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const NS::Vector3 direction = BackTurnedRight(20.0f);
    const NS::Vector3 snapped = ReboundFunc::SnapTowardTable(table,
                                                direction,
                                                k_FrontWallNormal,
                                                NS::k_Pi * 5.0f / 180.0f,
                                                NS::k_Pi * 10.0f / 180.0f,
                                                k_MinLeave);
    EXPECT_NEAR(NS::AngleBetweenUnit(snapped, direction), 0.0f, k_Tolerance);
}

// そろえる先は、面から離れる角度の下限より浅い表の向きを選ばない
TEST(ReboundSnapTest, TableDirectionsShallowerThanTheMinimumLeaveAngleAreSkipped)
{
    const std::vector<NS::Vector3> table = ReboundFunc::MakeReboundDirections(8, ReboundTableShape::YawPitch);
    const NS::Vector3 direction = BackTurnedRight(74.0f);
    const NS::Vector3 snapped = ReboundFunc::SnapTowardTable(table, direction, k_FrontWallNormal, k_SnapFull, k_SnapBlend, k_MinLeave);
    EXPECT_GE(NS::Dot(snapped, k_FrontWallNormal), std::sin(k_MinLeave) - k_Tolerance);
}

// スティックの向きは、1 周を 16 に分けた一番近い向きにそろう
TEST(ReboundSnapTest, StickSnapsToTheNearestOfSixteenDirections)
{
    const float off = NS::k_Pi * 10.0f / 180.0f;
    const NS::Vector3 right = ReboundFunc::SnapHorizontalDirection(NS::Vector3{0.8f * std::cos(off), 0.0f, 0.8f * std::sin(off)}, 16);
    EXPECT_NEAR(right.x, 0.8f, k_Tolerance);
    EXPECT_NEAR(right.y, 0.0f, k_Tolerance);
    EXPECT_NEAR(right.z, 0.0f, k_Tolerance);

    const float tilted = NS::k_Pi * 20.0f / 180.0f;
    const float step = NS::k_Pi / 8.0f;
    const NS::Vector3 upperRight = ReboundFunc::SnapHorizontalDirection(NS::Vector3{std::cos(tilted), 0.0f, std::sin(tilted)}, 16);
    EXPECT_NEAR(upperRight.x, std::cos(step), k_Tolerance);
    EXPECT_NEAR(upperRight.z, std::sin(step), k_Tolerance);
}

TEST(ReboundSnapTest, OnlyDirectionsInTheTableAreTableDirections)
{
    const std::vector<NS::Vector3> table{NS::Vector3{0.0f, 0.0f, -1.0f}, NS::Vector3{1.0f, 0.0f, 0.0f}};
    const float off = NS::k_Pi * 5.0f / 180.0f;
    EXPECT_TRUE(ReboundFunc::IsTableDirection(table, NS::Vector3{0.0f, 0.0f, -1.0f}));
    EXPECT_FALSE(ReboundFunc::IsTableDirection(table, NS::Vector3{std::sin(off), 0.0f, -std::cos(off)}));
    EXPECT_FALSE(ReboundFunc::IsTableDirection(table, NS::Vector3{0.0f, 0.0f, 1.0f}));
}

// 向きの数が 1 未満なら、スティックはそのまま
TEST(ReboundSnapTest, StickIsKeptWhenTheDivisionCountIsNotPositive)
{
    const NS::Vector3 kept = ReboundFunc::SnapHorizontalDirection(NS::Vector3{0.3f, 0.0f, 0.4f}, 0);
    EXPECT_FLOAT_EQ(kept.x, 0.3f);
    EXPECT_FLOAT_EQ(kept.z, 0.4f);
}
