#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/UIActor.h"

#include <type_traits>

#include <gtest/gtest.h>

template <class T> constexpr bool HAS_PERSISTENT_ID = requires(const T& object) { object.Id(); };
template <class T> constexpr bool HAS_OBJECT_NAME = requires(const T& object) { object.Name(); };
template <class T>
constexpr bool CAN_CREATE_TYPED_SUB_OBJ_FROM_OUTSIDE =
    requires(T& actor) { actor.template CreateSubObj<NS::Model>("Model"); };
template <class T>
constexpr bool HAS_PART_TYPE_SEARCH = requires(T& actor) { actor.template FindSubObj<NS::Model>(); };
static_assert(!HAS_PERSISTENT_ID<NS::Object>);
static_assert(!HAS_OBJECT_NAME<NS::Object>);
static_assert(HAS_PERSISTENT_ID<NS::SceneActor>);
static_assert(HAS_OBJECT_NAME<NS::SceneActor>);
static_assert(std::is_base_of_v<NS::Object, NS::SceneActor>);
static_assert(std::is_base_of_v<NS::Object, NS::Scene>);
static_assert(std::is_base_of_v<NS::Object, NS::UIActor>);
static_assert(!std::is_base_of_v<NS::SceneActor, NS::UIActor>);
static_assert(!std::is_base_of_v<NS::UIActor, NS::SceneActor>);
static_assert(!HAS_OBJECT_NAME<NS::UIActor>);
static_assert(!CAN_CREATE_TYPED_SUB_OBJ_FROM_OUTSIDE<NS::SceneActor>);
static_assert(!HAS_PART_TYPE_SEARCH<NS::SceneActor>);

namespace
{
    class ReflectedActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_CLASS(ReflectedActor, NS::SceneActor)
    };
}

TEST(ObjectType, ActorAndPartsShareTheReflectionCastWithoutRtti)
{
    ReflectedActor actor;
    NS::Object* object = &actor;
    EXPECT_EQ(NS::Cast<ReflectedActor>(object), &actor);
    EXPECT_EQ(NS::Cast<NS::SceneActor>(object), &actor);
    EXPECT_EQ(NS::Cast<NS::Model>(object), nullptr);
    EXPECT_STREQ(object->ClassName(), "ReflectedActor");
    const NS::Object* constant = object;
    EXPECT_EQ(NS::Cast<ReflectedActor>(constant), &actor);
    EXPECT_EQ(NS::Cast<ReflectedActor>(static_cast<NS::Object*>(nullptr)), nullptr);
    NS::Model mesh;
    EXPECT_EQ(NS::Cast<NS::Model>(&mesh), &mesh);
    EXPECT_EQ(NS::Cast<NS::SceneActor>(&mesh), nullptr);
}
