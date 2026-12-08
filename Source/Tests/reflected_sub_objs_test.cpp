#include "Game/Stage/GoalActor.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/SubObjs/Model.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

// 保存・Inspector・.actor は、この並びでフィールドを書き読みする
TEST(ReflectedSubObjs, ListsBaseFramePartsBeforeTheClassPartsWithTheirSaveKeys)
{
    const std::unique_ptr<GoalActor> actor = NS::CreateActor<GoalActor>();
    std::vector<std::string> keys;
    NS::ForEachReflectedSubObj(
        actor.get(), [&](const NS::SubObjInfo& field, NS::Object*) { keys.emplace_back(field.key); });
    EXPECT_EQ(keys, (std::vector<std::string>{"Transform", "Model", "Collider", "Params"}));
}

namespace
{
    // 値の項目を持たず、部品だけを NS_SUBOBJ で持つクラス
    class SubObjOnlyActor : public NS::SceneActor
    {
    public:
        NS_REFLECT_CLASS(SubObjOnlyActor, NS::SceneActor)

        NS_SUBOBJ("Extra", m_extra);
        std::unique_ptr<NS::Model> m_extra;
    };
}

TEST(ReflectedSubObjs, ReflectClassDescribesTheTypeAndItsSubObjs)
{
    const NS::ReflectionInfo* info = SubObjOnlyActor::StaticReflection();
    EXPECT_STREQ(info->typeName, "SubObjOnlyActor");
    EXPECT_EQ(info->base, NS::SceneActor::StaticReflection());
    EXPECT_EQ(info->fieldCount, 0u);
    ASSERT_EQ(info->subObjCount, 1u);
    EXPECT_STREQ(info->subObjs[0].key, "Extra");
}
