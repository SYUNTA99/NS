#include "Editor/HitReactionEdit.h"
#include "NSlib/CoreObject/ClassObjs/HitReaction.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// インスペクタの当たりの束の欄の、画面に依らない決まり (足せる種類・項目の足し引き) を縛る

namespace
{
    // 揺れと音の 2 項目を持つ束
    NS::HitReactionSet MakeTwoEntries()
    {
        NS::HitReactionSet set;
        set.name = "Test";
        set.stopFrames = 4;
        set.entries.push_back(NS::HitReactionEntry{NS::HitReactionItem{NS::HitCameraTraumaInfo{}}, 6});
        set.entries.push_back(NS::HitReactionEntry{NS::HitReactionItem{NS::HitSoundInfo{}}, 1});
        return set;
    }

    [[nodiscard]] bool Lists(const std::vector<NS::Ed::HitReactionKindOption>& kinds, std::string_view typeName)
    {
        return std::any_of(kinds.begin(), kinds.end(), [typeName](const NS::Ed::HitReactionKindOption& kind) {
            return kind.typeName == typeName;
        });
    }
} // namespace

// 足せる種類は登録した種類で、持ち主へ渡す項目だけを外す。名前はエディタに出す名前を持つ
TEST(EditorHitReactionEdit, ListsRegisteredKindsExceptOwner)
{
    const std::vector<NS::Ed::HitReactionKindOption> kinds = NS::Ed::AddableHitReactionKinds();
    EXPECT_TRUE(Lists(kinds, "CameraTrauma"));
    EXPECT_TRUE(Lists(kinds, "Sound"));
    EXPECT_TRUE(Lists(kinds, "Effect"));
    EXPECT_FALSE(Lists(kinds, "Owner"));
    for (const NS::Ed::HitReactionKindOption& kind : kinds)
    {
        EXPECT_FALSE(kind.label.empty()) << kind.typeName;
    }
}

// 項目は欄が既定値の値を長さ 1 で末尾へ足す。登録していない名前は足さない
TEST(EditorHitReactionEdit, AddsADefaultEntryAtTheEnd)
{
    NS::HitReactionSet set = MakeTwoEntries();
    std::size_t row = 99;
    ASSERT_TRUE(NS::Ed::AddHitReactionEntry(set, "Effect", row));
    EXPECT_EQ(row, 2u);
    ASSERT_EQ(set.entries.size(), 3u);
    EXPECT_EQ(set.entries[2].item.TypeName(), "Effect");
    EXPECT_EQ(set.entries[2].length, 1);
    EXPECT_EQ(set.stopFrames, 4);

    EXPECT_FALSE(NS::Ed::AddHitReactionEntry(set, "NoSuchKind", row));
    EXPECT_EQ(set.entries.size(), 3u);
}

// 行を消すと後ろの行が詰まる。範囲の外は何もしない
TEST(EditorHitReactionEdit, RemovesARow)
{
    NS::HitReactionSet set = MakeTwoEntries();
    EXPECT_FALSE(NS::Ed::RemoveHitReactionEntry(set, 2));
    ASSERT_TRUE(NS::Ed::RemoveHitReactionEntry(set, 0));
    ASSERT_EQ(set.entries.size(), 1u);
    EXPECT_EQ(set.entries[0].item.TypeName(), "Sound");
}

// 項目を全部消した束も .actor の形で書いて読み戻せる
TEST(EditorHitReactionEdit, EmptiedSetRoundTrips)
{
    NS::HitReactionSet set = MakeTwoEntries();
    ASSERT_TRUE(NS::Ed::RemoveHitReactionEntry(set, 1));
    ASSERT_TRUE(NS::Ed::RemoveHitReactionEntry(set, 0));
    std::string error;
    const std::optional<NS::HitReactionSet> read = NS::ParseHitReactionSet(NS::HitReactionSetToJson(set), error);
    ASSERT_TRUE(read.has_value()) << error;
    EXPECT_EQ(read->name, "Test");
    EXPECT_TRUE(read->entries.empty());
}
