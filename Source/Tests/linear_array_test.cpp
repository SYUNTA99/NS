#include "NSlib/Core/LinearArray.h"

#include <gtest/gtest.h>

#include <memory>
#include <utility>
#include <vector>

TEST(LinearArray, KeepsInsertionOrderAndRejectsItemsPastCapacity)
{
    NS::LinearArray<int, 2> values;
    EXPECT_EQ(values.Capacity(), 2u);
    EXPECT_EQ(values.Size(), 0u);
    EXPECT_EQ(values.begin(), values.end());
    ASSERT_TRUE(values.TryPush(3));
    ASSERT_TRUE(values.TryPush(7));
    EXPECT_FALSE(values.TryPush(9));

    const NS::LinearArray<int, 2>& readOnly = values;
    EXPECT_EQ(readOnly.Size(), 2u);
    EXPECT_EQ(readOnly[1], 7);
    EXPECT_EQ(std::vector<int>(readOnly.begin(), readOnly.end()), (std::vector<int>{3, 7}));
}

TEST(LinearArray, OverflowKeepsTheInputAndClearReleasesTheElements)
{
    NS::LinearArray<std::shared_ptr<int>, 1> values;
    std::shared_ptr<int> value = std::make_shared<int>(4);
    const std::weak_ptr<int> kept = value;
    ASSERT_TRUE(values.TryPush(std::move(value)));
    EXPECT_FALSE(kept.expired());

    std::shared_ptr<int> extra = std::make_shared<int>(8);
    EXPECT_FALSE(values.TryPush(std::move(extra)));
    ASSERT_NE(extra, nullptr);
    EXPECT_EQ(*extra, 8);

    values.Clear();
    EXPECT_TRUE(kept.expired());
    EXPECT_EQ(values.Size(), 0u);
    EXPECT_TRUE(values.TryPush(std::move(extra)));
}
