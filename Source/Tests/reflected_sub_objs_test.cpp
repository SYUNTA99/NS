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
        NS_SUBOBJ_MEMBERS(SubObjOnlyActor)
        NS_REFLECT_NONE(SubObjOnlyActor, NS::SceneActor)

        NS_SUBOBJ(NS::Model, m_extra, "Extra");
    };
}

// NS_REFLECT_NONE で作った反映にも、NS_SUBOBJ で書いた部品が保存のキーつきで載る
TEST(ReflectedSubObjs, ReflectNoneStillListsTheClassParts)
{
    std::vector<std::string> keys;
    for (std::size_t i = 0; i < SubObjOnlyActor::StaticReflection()->subObjCount; ++i)
    {
        keys.emplace_back(SubObjOnlyActor::StaticReflection()->subObjs[i].key);
    }
    EXPECT_EQ(keys, (std::vector<std::string>{"Extra"}));
}
