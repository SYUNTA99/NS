#include "Game/Player/PlayerJudges.h"

#include <gtest/gtest.h>

#include <limits>

TEST(PlayerJudges, BrakeUsesHorizontalInputAndStrictThreshold)
{
    const NS::Vector3 desired{2.0f, 8.0f, 0.0f};
    EXPECT_FALSE(PlayerFunc::JudgeBrake(false, desired, NS::Vector3{-1.0f, 0.0f, 0.0f}, -0.8f));
    EXPECT_FALSE(PlayerFunc::JudgeBrake(true, NS::Vector3{0.0f, 1.0f, 0.0f}, NS::Vector3{-1.0f, 0.0f, 0.0f}, -0.8f));
    EXPECT_FALSE(PlayerFunc::JudgeBrake(true, desired, NS::Vector3{-0.8f, 0.0f, 0.0f}, -0.8f));
    EXPECT_TRUE(PlayerFunc::JudgeBrake(true, desired, NS::Vector3{-0.81f, 10.0f, 0.0f}, -0.8f));
}

TEST(PlayerJudges, UpwardReboundCannotLandOnStaleGroundFlag)
{
    EXPECT_FALSE(PlayerFunc::JudgeLand(true, 0.01f));
    EXPECT_FALSE(PlayerFunc::JudgeLand(false, -1.0f));
    EXPECT_TRUE(PlayerFunc::JudgeLand(true, 0.0f));
    EXPECT_TRUE(PlayerFunc::JudgeLand(true, -1.0f));
    EXPECT_TRUE(PlayerFunc::JudgeLand(true, std::numeric_limits<float>::quiet_NaN()));
}

TEST(PlayerJudges, JumpKeepsCoyoteBufferAndRemainingCountBoundaries)
{
    EXPECT_TRUE(PlayerFunc::JudgeJump(true, 0, 1, true, 0));
    EXPECT_TRUE(PlayerFunc::JudgeJump(false, 1, 1, false, 1));
    EXPECT_FALSE(PlayerFunc::JudgeJump(false, 0, 1, true, 1));
    EXPECT_FALSE(PlayerFunc::JudgeJump(true, 1, 0, true, 1));
    EXPECT_FALSE(PlayerFunc::JudgeJump(true, 1, -1, true, 1));
    EXPECT_FALSE(PlayerFunc::JudgeJump(true, 0, 1, false, 0));
    EXPECT_FALSE(PlayerFunc::JudgeJump(false, -1, 1, true, 0));
}

TEST(PlayerJudges, MoveInputIncludesTheDeadzoneEdgeAndStoppedNeedsExactZero)
{
    EXPECT_TRUE(PlayerFunc::JudgeMoveInput(0.2f, 0.2f));
    EXPECT_FALSE(PlayerFunc::JudgeMoveInput(0.199f, 0.2f));
    EXPECT_FALSE(PlayerFunc::JudgeMoveInput(std::numeric_limits<float>::quiet_NaN(), 0.2f));
    EXPECT_TRUE(PlayerFunc::JudgeStopped(NS::Vector3{0.0f, 5.0f, -0.0f}));
    EXPECT_FALSE(PlayerFunc::JudgeStopped(NS::Vector3{0.0001f, 0.0f, 0.0f}));
}
