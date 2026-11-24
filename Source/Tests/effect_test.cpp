#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/Reflection/ReflectedClassObjs.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/Gfx/D3DEffect.h"
#include "TestEffectActor.h"

#include <gtest/gtest.h>

#include <string_view>
#include <vector>

#include "NSlib/Core/Types.h"
#include "TestSpawn.h"

// TestEffectActor.h の型の登録
NS_CLASS(TestEffectActor)

// 描画の無い世界 (装置を受け取っていないシーン) の部品は再生せず、出した物を止めるまで一覧に残す

namespace
{
    using NS::EffectObj;
    using NS::PlayingEffect;
} // namespace

TEST(EffectTest, PlayWithoutAnEffectSystemKeepsOneRecord)
{
    NS::Effect asset{"Assets/Effects/test.spark.efkefc", nullptr};
    NS::Scene scene;
    const NS::Transform transform;
    EffectObj effect{&scene, &transform};
    const NS::uint32 id = effect.Play(&asset, NS::Vector3::Zero);

    EXPECT_NE(id, 0u);
    ASSERT_EQ(effect.Records().size(), 1u);
    const PlayingEffect& record = effect.Records()[0];
    EXPECT_EQ(record.id, id);
    EXPECT_EQ(record.asset, &asset);
    EXPECT_FALSE(record.follows);
    EXPECT_FALSE(record.handle.IsValid());
}

TEST(EffectTest, PlayFollowingMarksTheRecord)
{
    NS::Effect asset{"Assets/Effects/test.spark.efkefc", nullptr};
    NS::Scene scene;
    const NS::Transform transform;
    EffectObj effect{&scene, &transform};
    const NS::uint32 id = effect.PlayFollowing(&asset);

    EXPECT_NE(id, 0u);
    ASSERT_EQ(effect.Records().size(), 1u);
    EXPECT_TRUE(effect.Records()[0].follows);
}

TEST(EffectTest, EmptyAssetIsNotPlayed)
{
    NS::Effect empty{"", nullptr};
    NS::Scene scene;
    const NS::Transform transform;
    EffectObj effect{&scene, &transform};

    EXPECT_EQ(effect.Play(nullptr, NS::Vector3::Zero), 0u);
    EXPECT_EQ(effect.Play(&empty, NS::Vector3::Zero), 0u);
    EXPECT_TRUE(effect.Records().empty());
}

TEST(EffectTest, StopAndStopRootForgetOnlyTheirRecord)
{
    NS::Effect asset{"Assets/Effects/test.spark.efkefc", nullptr};
    NS::Scene scene;
    const NS::Transform transform;
    EffectObj effect{&scene, &transform};
    const NS::uint32 first = effect.Play(&asset, NS::Vector3::Zero);
    const NS::uint32 second = effect.Play(&asset, NS::Vector3::Zero);
    const NS::uint32 third = effect.Play(&asset, NS::Vector3::Zero);
    ASSERT_NE(first, second);

    effect.StopRoot(first);
    effect.Stop(third);
    // 無い番号は何もしない
    effect.Stop(first);

    ASSERT_EQ(effect.Records().size(), 1u);
    EXPECT_EQ(effect.Records()[0].id, second);
}

TEST(EffectTest, StopRootAllForgetsEveryRecord)
{
    NS::Effect asset{"Assets/Effects/test.spark.efkefc", nullptr};
    NS::Scene scene;
    const NS::Transform transform;
    EffectObj effect{&scene, &transform};
    (void)effect.Play(&asset, NS::Vector3::Zero);
    (void)effect.PlayFollowing(&asset);

    effect.StopRootAll();

    EXPECT_TRUE(effect.Records().empty());
}

// 描画の無い世界では終わったかを問えないので、出すだけの再生は次の Update で外し、追従する再生は残す
TEST(EffectTest, UpdateWithoutRenderingForgetsOnlyTheRecordsThatDoNotFollow)
{
    NS::Effect asset{"Assets/Effects/test.spark.efkefc", nullptr};
    NS::Scene scene;
    const NS::Transform transform;
    EffectObj effect{&scene, &transform};
    (void)effect.Play(&asset, NS::Vector3::Zero);
    const NS::uint32 following = effect.PlayFollowing(&asset);

    effect.Update();

    ASSERT_EQ(effect.Records().size(), 1u);
    EXPECT_EQ(effect.Records()[0].id, following);
}

// 世界から外れるアクターは、出していたエフェクトを基底が全部止める
TEST(EffectTest, DisappearingActorStopsEveryEffectItPlayed)
{
    NS::Effect asset{"Assets/Effects/test.spark.efkefc", nullptr};
    NS::Scene scene;
    TestEffectActor* spawned = SpawnFromActorFile<TestEffectActor>(scene, "TestEffectActor");
    ASSERT_NE(spawned, nullptr);
    TestEffectActor& actor = *spawned;
    ASSERT_NE(actor.GetEffect()->Play(&asset, NS::Vector3::Zero), 0u);
    ASSERT_NE(actor.GetEffect()->PlayFollowing(&asset), 0u);
    ASSERT_EQ(actor.GetEffect()->Records().size(), 2u);

    actor.Disappear();

    EXPECT_TRUE(actor.GetEffect()->Records().empty());
}

// シーンに置いたアクターの部品は、再生した物を自分の一覧に残す
TEST(EffectTest, ActorsPartKeepsOneRecordPerPlay)
{
    NS::Effect asset{"Assets/Effects/test.spark.efkefc", nullptr};
    NS::Scene scene;
    TestEffectActor* spawned = SpawnFromActorFile<TestEffectActor>(scene, "TestEffectActor");
    ASSERT_NE(spawned, nullptr);
    TestEffectActor& actor = *spawned;
    ASSERT_NE(actor.GetEffect(), nullptr);

    const NS::uint32 id = actor.GetEffect()->Play(&asset, NS::Vector3::Zero);

    EXPECT_NE(id, 0u);
    ASSERT_EQ(actor.GetEffect()->Records().size(), 1u);
    EXPECT_EQ(actor.GetEffect()->Records()[0].id, id);
    EXPECT_EQ(actor.GetEffect()->Records()[0].asset, &asset);
}

TEST(EffectTest, ActorsPartForgetsTheRecordOnStopAndStopRoot)
{
    NS::Effect asset{"Assets/Effects/test.spark.efkefc", nullptr};
    NS::Scene scene;
    TestEffectActor* spawned = SpawnFromActorFile<TestEffectActor>(scene, "TestEffectActor");
    ASSERT_NE(spawned, nullptr);
    TestEffectActor& actor = *spawned;
    const NS::uint32 stopped = actor.GetEffect()->Play(&asset, NS::Vector3::Zero);
    const NS::uint32 rootStopped = actor.GetEffect()->PlayFollowing(&asset);
    ASSERT_EQ(actor.GetEffect()->Records().size(), 2u);

    actor.GetEffect()->Stop(stopped);
    ASSERT_EQ(actor.GetEffect()->Records().size(), 1u);
    EXPECT_EQ(actor.GetEffect()->Records()[0].id, rootStopped);
    actor.GetEffect()->StopRoot(rootStopped);

    EXPECT_TRUE(actor.GetEffect()->Records().empty());
}
