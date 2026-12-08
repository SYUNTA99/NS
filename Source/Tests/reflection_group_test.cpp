#include "Game/Player/PlayerParams.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <gtest/gtest.h>

#include <string_view>

namespace
{
    class MixedReflectionActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_CLASS(MixedReflectionActor, NS::SceneActor)

        NS_SUBOBJ("Part", part);
        std::unique_ptr<NS::Model> part;
        NS_SUBOBJ("AbsentPart", absentPart);
        std::unique_ptr<NS::Model> absentPart;
        NS_SHARED("値", value);
        float value = 2.0f;
        NS_GROUP("数");
        NS_SHARED("個数", count);
        int count = 3;

    protected:
        void OnInit() override { CreateSubObj(part); }
    };

    // 見出しの前のフィールド・空の見出し・続く見出しを 1 つずつ持つ値型
    struct GroupedValue
    {
        NS_REFLECT_VALUE(GroupedValue)
        NS_SHARED("見出しの前の欄", loose);
        float loose = 0.0f;
        NS_GROUP("ジャンプ");
        NS_SHARED("跳ぶ速さ", jumpSpeed);
        float jumpSpeed = 1.0f;
        NS_SHARED("跳ぶ重力", jumpGravity);
        float jumpGravity = 2.0f;
        NS_GROUP("空の見出し");
        NS_GROUP("走り");
        NS_SHARED("走る速さ", runSpeed);
        int runSpeed = 3;

    };
}

TEST(ReflectionGroup, OwnedPartsDoNotBecomeValueFieldsOrChangeGroupOffsets)
{
    const std::unique_ptr<MixedReflectionActor> actor = NS::CreateActor<MixedReflectionActor>();
    const NS::ReflectionInfo* info = actor->GetReflection();
    EXPECT_EQ(info->base, NS::SceneActor::StaticReflection());
    ASSERT_EQ(info->fieldCount, 2u);
    ASSERT_EQ(info->subObjCount, 2u);
    ASSERT_EQ(info->groupCount, 1u);
    EXPECT_EQ(info->groups[0].firstField, 1u);
    EXPECT_EQ(info->subObjs[0].get(actor.get()), actor->part.get());
    EXPECT_EQ(info->subObjs[0].member(actor.get()), &actor->part);
    EXPECT_EQ(info->subObjs[1].get(actor.get()), nullptr);
    EXPECT_EQ(NS::SerializeReflectedFields(actor.get(), *info), (nlohmann::json{{"値", 2.0f}, {"個数", 3}}));
}

TEST(ReflectionGroup, FieldsExcludeGroups)
{
    const NS::ReflectionInfo* info = GroupedValue::StaticReflection();
    EXPECT_EQ(info->base, nullptr);
    ASSERT_EQ(info->fieldCount, 4u);
    EXPECT_EQ(std::string_view{info->fields[0].name}, "見出しの前の欄");
    EXPECT_EQ(std::string_view{info->fields[1].name}, "跳ぶ速さ");
    EXPECT_EQ(std::string_view{info->fields[2].name}, "跳ぶ重力");
    EXPECT_EQ(std::string_view{info->fields[3].name}, "走る速さ");
}

// 見出しは宣言の並びのまま、次に来るフィールドの番号から始まる
TEST(ReflectionGroup, GroupsStartAtTheFollowingField)
{
    const NS::ReflectionInfo* info = GroupedValue::StaticReflection();
    ASSERT_EQ(info->groupCount, 3u);
    EXPECT_EQ(std::string_view{info->groups[0].name}, "ジャンプ");
    EXPECT_EQ(info->groups[0].firstField, 1u);
    EXPECT_EQ(std::string_view{info->groups[1].name}, "空の見出し");
    EXPECT_EQ(info->groups[1].firstField, 3u);
    EXPECT_EQ(std::string_view{info->groups[2].name}, "走り");
    EXPECT_EQ(info->groups[2].firstField, 3u);
}

// 見出しの名前ではフィールドを引けず、フィールドは見出しを挟んでも名前で引けて読み書きできる
TEST(ReflectionGroup, FindFieldSeesOnlyFields)
{
    const NS::ReflectionInfo* info = GroupedValue::StaticReflection();
    EXPECT_EQ(NS::FindField(info, "ジャンプ"), nullptr);

    const NS::FieldDesc* field = NS::FindField(info, "走る速さ");
    ASSERT_NE(field, nullptr);
    GroupedValue value;
    int read = 0;
    field->get(&value, &read);
    EXPECT_EQ(read, 3);
    const int written = 7;
    EXPECT_EQ(field->set(&value, &written), NS::FieldWriteResult::Written);
    EXPECT_EQ(value.runSpeed, 7);
}

// 自機の調整値は先頭のフィールドから見出しの下にあり、どの見出しもフィールドを 1 つ以上持つ
TEST(ReflectionGroup, PlayerParamsFieldsAllSitUnderAGroup)
{
    const NS::ReflectionInfo* info = PlayerParams::StaticReflection();
    ASSERT_GE(info->groupCount, 2u);
    EXPECT_EQ(info->groups[0].firstField, 0u);
    for (std::size_t i = 0; i < info->groupCount; ++i)
    {
        std::size_t end = info->fieldCount;
        if (i + 1 < info->groupCount)
        {
            end = info->groups[i + 1].firstField;
        }
        EXPECT_LT(info->groups[i].firstField, end) << info->groups[i].name;
    }
}
