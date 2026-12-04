#include "Game/Player/ReboundPreview.h"

#include <gtest/gtest.h>

#include <cmath>
#include <vector>


namespace
{

    void ExpectNear(const NS::Vector3& actual, const NS::Vector3& expected)
    {
        EXPECT_NEAR(actual.x, expected.x, 0.0001f);
        EXPECT_NEAR(actual.y, expected.y, 0.0001f);
        EXPECT_NEAR(actual.z, expected.z, 0.0001f);
    }
}

// 矢印ごとに軸と矢じりの 2 本を世界の座標で組み、当て方の向きを最後に組んで上に重ねる
TEST(ReboundPreviewTest, AssignedArrowIsWrittenLastAndLongerThanTheChoices)
{
    const NS::Vector3 origin{0.0f, 1.0f, 0.0f};
    const ReboundPreviewArrows arrows{
        .origin = origin, .assigned = NS::Vector3{1.0f, 0.0f, 0.0f}, .choices = {NS::Vector3{0.0f, 1.0f, 0.0f}}};
    const ReboundPreviewLook desc{};
    std::vector<ReboundArrowLine> lines{};
    ASSERT_TRUE(ReboundFunc::BuildReboundArrowLines(arrows, desc, lines));
    ASSERT_EQ(lines.size(), 6u);

    ASSERT_GT(desc.assignedLength, desc.choiceLength);
    const ReboundArrowLine& choiceShaft = lines[0];
    ExpectNear(choiceShaft.start, origin);
    ExpectNear(choiceShaft.end, origin + NS::Vector3{0.0f, desc.choiceLength, 0.0f});
    EXPECT_FLOAT_EQ(choiceShaft.color.a, desc.choiceColor.a);

    const ReboundArrowLine& assignedShaft = lines[3];
    const NS::Vector3 tip = origin + NS::Vector3{desc.assignedLength, 0.0f, 0.0f};
    ExpectNear(assignedShaft.end, tip);
    for (std::size_t i = 3; i < 6; ++i)
    {
        EXPECT_FLOAT_EQ(lines[i].color.a, desc.assignedColor.a);
    }
    // 矢じりの 2 本は矢じりの先から軸を戻る側へ、左右対称に開く
    for (std::size_t i = 4; i < 6; ++i)
    {
        ExpectNear(lines[i].start, tip);
        EXPECT_LT(lines[i].end.x, tip.x);
        EXPECT_NEAR((lines[i].end - tip).Length(), desc.assignedLength * desc.headLengthRatio, 0.0001f);
    }
    EXPECT_NEAR(lines[4].end.z, -lines[5].end.z, 0.0001f);
    EXPECT_GT(std::abs(lines[4].end.z), 0.0001f);
}

// 当て方の向きが表の向きにそろう時は、その矢印だけ色を替える
TEST(ReboundPreviewTest, AssignedArrowOnATableDirectionUsesTheOnTableColor)
{
    ReboundPreviewArrows arrows{.origin = NS::Vector3{0.0f, 1.0f, 0.0f},
                                .assigned = NS::Vector3{1.0f, 0.0f, 0.0f},
                                .choices = {NS::Vector3{0.0f, 1.0f, 0.0f}}};
    arrows.assignedOnTable = true;
    const ReboundPreviewLook desc{};
    ASSERT_NE(desc.assignedOnTableColor.b, desc.assignedColor.b);
    std::vector<ReboundArrowLine> lines{};
    ASSERT_TRUE(ReboundFunc::BuildReboundArrowLines(arrows, desc, lines));
    ASSERT_EQ(lines.size(), 6u);
    EXPECT_FLOAT_EQ(lines[0].color.b, desc.choiceColor.b);
    for (std::size_t i = 3; i < 6; ++i)
    {
        EXPECT_FLOAT_EQ(lines[i].color.b, desc.assignedOnTableColor.b);
    }
}

TEST(ReboundPreviewTest, InvalidDescIsRejectedWithoutWriting)
{
    const ReboundPreviewArrows arrows{.origin = NS::Vector3{0.0f, 1.0f, 0.0f}, .assigned = NS::Vector3{1.0f, 0.0f, 0.0f}};
    std::vector<ReboundArrowLine> lines(1);
    ReboundPreviewLook desc{};
    desc.choiceLength = 0.0f;
    EXPECT_FALSE(ReboundFunc::BuildReboundArrowLines(arrows, desc, lines));
    EXPECT_EQ(lines.size(), 1u);
}
