#include "Game/Player/PlayerJudges.h"

#include <gtest/gtest.h>

#include <limits>

TEST(PlayerJudges, BrakeUsesHorizontalInputAndStrictThreshold)
{
    const NS::Vector3 desired{2.0f, 8.0f, 0.0f};
    EXPECT_FALSE(GL::Player::JudgeBrake(false, desired, NS::Vector3{-1.0f, 0.0f, 0.0f}, -0.8f));
    EXPECT_FALSE(GL::Player::JudgeBrake(true, NS::Vector3{0.0f, 1.0f, 0.0f}, NS::Vector3{-1.0f, 0.0f, 0.0f}, -0.8f));
    EXPECT_FALSE(GL::Player::JudgeBrake(true, desired, NS::Vector3{-0.8f, 0.0f, 0.0f}, -0.8f));
    EXPECT_TRUE(GL::Player::JudgeBrake(true, desired, NS::Vector3{-0.81f, 10.0f, 0.0f}, -0.8f));
}

TEST(PlayerJudges, UpwardReboundCannotLandOnStaleGroundFlag)
{
    EXPECT_FALSE(GL::Player::JudgeLand(true, 0.01f));
    EXPECT_FALSE(GL::Player::JudgeLand(false, -1.0f));
    EXPECT_TRUE(GL::Player::JudgeLand(true, 0.0f));
    EXPECT_TRUE(GL::Player::JudgeLand(true, -1.0f));
    EXPECT_TRUE(GL::Player::JudgeLand(true, std::numeric_limits<float>::quiet_NaN()));
}

TEST(PlayerJudges, JumpKeepsCoyoteBufferAndRemainingCountBoundaries)
{
    EXPECT_TRUE(GL::Player::JudgeJump(true, 0, 1, true, 0));
    EXPECT_TRUE(GL::Player::JudgeJump(false, 1, 1, false, 1));
    EXPECT_FALSE(GL::Player::JudgeJump(false, 0, 1, true, 1));
    EXPECT_FALSE(GL::Player::JudgeJump(true, 1, 0, true, 1));
    EXPECT_FALSE(GL::Player::JudgeJump(true, 1, -1, true, 1));
    EXPECT_FALSE(GL::Player::JudgeJump(true, 0, 1, false, 0));
    EXPECT_FALSE(GL::Player::JudgeJump(false, -1, 1, true, 0));
}

TEST(PlayerJudges, LedgeEligibilityPreservesGroundAndUpwardExclusions)
{
    EXPECT_TRUE(GL::Player::JudgeLedgeGrab(false, 0.0f));
    EXPECT_TRUE(GL::Player::JudgeLedgeGrab(false, -1.0f));
    EXPECT_FALSE(GL::Player::JudgeLedgeGrab(true, -1.0f));
    EXPECT_FALSE(GL::Player::JudgeLedgeGrab(false, 0.001f));
    EXPECT_TRUE(GL::Player::JudgeLedgeGrab(false, std::numeric_limits<float>::quiet_NaN()));
}

TEST(PlayerJudges, LedgeBandIncludesItsEdgesWithoutPhysicsOrState)
{
    EXPECT_TRUE(GL::Player::IsLedgeTopInBand(2.0f, 1.5f, 0.5f, 0.25f));
    EXPECT_TRUE(GL::Player::IsLedgeTopInBand(2.0f, 2.25f, 0.5f, 0.25f));
    EXPECT_TRUE(GL::Player::IsLedgeTopInBand(2.0f, 2.0f, 0.5f, 0.25f));
    EXPECT_FALSE(GL::Player::IsLedgeTopInBand(2.0f, 1.499f, 0.5f, 0.25f));
    EXPECT_FALSE(GL::Player::IsLedgeTopInBand(2.0f, 2.251f, 0.5f, 0.25f));
    // 上面か手の高さが非数なら掴まない
    EXPECT_FALSE(GL::Player::IsLedgeTopInBand(2.0f, std::numeric_limits<float>::quiet_NaN(), 0.5f, 0.25f));
    EXPECT_FALSE(GL::Player::IsLedgeTopInBand(std::numeric_limits<float>::quiet_NaN(), 2.0f, 0.5f, 0.25f));
}

TEST(PlayerJudges, MoveInputIncludesTheDeadzoneEdgeAndStoppedNeedsExactZero)
{
    EXPECT_TRUE(GL::Player::JudgeMoveInput(0.2f, 0.2f));
    EXPECT_FALSE(GL::Player::JudgeMoveInput(0.199f, 0.2f));
    EXPECT_FALSE(GL::Player::JudgeMoveInput(std::numeric_limits<float>::quiet_NaN(), 0.2f));
    EXPECT_TRUE(GL::Player::JudgeStopped(NS::Vector3{0.0f, 5.0f, -0.0f}));
    EXPECT_FALSE(GL::Player::JudgeStopped(NS::Vector3{0.0001f, 0.0f, 0.0f}));
}
