#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/EntityActor.h"
#include "NSlib/CoreObject/StateMachineOf.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <vector>


namespace
{
    constexpr int k_StopSteps = 3;

    class StopProbeActor;

    // 進めるたびに所有者の状態機械のフレーム数を 1 つ増やす
    class CountingState final : public NS::StateOf<CountingState, StopProbeActor>
    {
    public:
        void OnStep(StopProbeActor* owner, float) override;
    };

    // フレームごとに、自分が止まっていたかと、状態機械・体・見た目のどれを進めたかを数える
    class StopProbeActor final : public NS::EntityActor
    {
    public:
        NS_REFLECT_NONE(StopProbeActor, NS::EntityActor)

        // 正なら次の OnFixedUpdate で、この長さだけシーンを止めるよう頼む
        int stopRequestSteps = 0;
        // Update ごとに、OnFixedUpdate の初めの IsStopped を保存する
        std::vector<bool> stoppedPerUpdate;
        int states = 0;
        int bodies = 0;
        int visuals = 0;

    protected:
        void OnInit() override
        {
            NS::StateMachineOf<StopProbeActor>* machine = nullptr;
            (void)BuildStateMachine<StopProbeActor, CountingState>(this, machine);
        }
        void OnEntityUpdate() override
        {
            stoppedPerUpdate.push_back(IsStopped());
            if (stopRequestSteps > 0)
            {
                OwningScene()->RequestStopScene(this, stopRequestSteps);
                stopRequestSteps = 0;
            }
            if (!IsStopped())
            {
                StepStateMachine();
            }
            if (!IsStopped())
            {
                ++bodies;
            }
        }
        void OnEntityVisualUpdate() override { ++visuals; }
    };

    void CountingState::OnStep(StopProbeActor* owner, float)
    {
        NS_ASSERT(Game, owner != nullptr, "状態の持ち主が無い");
        ++owner->states;
    }

    struct ProbeCounts
    {
        int updates = 0;
        int states = 0;
        int bodies = 0;
        int visuals = 0;
    };

    [[nodiscard]] ProbeCounts CountsOf(const StopProbeActor& actor)
    {
        return ProbeCounts{.updates = static_cast<int>(actor.stoppedPerUpdate.size()),
                           .states = actor.states,
                           .bodies = actor.bodies,
                           .visuals = actor.visuals};
    }

    class CountingScene final : public NS::Scene
    {
    public:
        int sceneUpdates = 0;

    protected:
        void OnSceneUpdate() override { ++sceneUpdates; }
    };

    // 止め始めるアクターを一覧の先頭に、止められるアクター 2 つをその後に置いたシーン
    struct StopWorld
    {
        StopWorld()
        {
            mover = SpawnFromActorFile<StopProbeActor>(scene, "StopProbeActor", "Mover");
            first = SpawnFromActorFile<StopProbeActor>(scene, "StopProbeActor", "First");
            second = SpawnFromActorFile<StopProbeActor>(scene, "StopProbeActor", "Second");
            for (int i = 0; i < 3; ++i)
            {
                scene.OnUpdate();
            }
        }

        CountingScene scene;
        StopProbeActor* mover = nullptr;
        StopProbeActor* first = nullptr;
        StopProbeActor* second = nullptr;
    };
}

NS_CLASS(StopProbeActor)

TEST(SceneStop, ARequestStopsTheSceneFromTheNextStepForTheRequestedSteps)
{
    StopWorld world;
    ASSERT_NE(world.mover, nullptr);
    ASSERT_NE(world.first, nullptr);
    ASSERT_NE(world.second, nullptr);
    ASSERT_GT(world.scene.sceneUpdates, 0);
    world.mover->stopRequestSteps = k_StopSteps;

    // 頼んだフレームは、一覧で止め始めたアクターより後のアクターも状態機械を進め、ゲームの流れも回る
    ProbeCounts before = CountsOf(*world.first);
    int updatesBefore = world.scene.sceneUpdates;
    world.scene.OnUpdate();
    ProbeCounts after = CountsOf(*world.first);
    EXPECT_FALSE(world.first->stoppedPerUpdate.back());
    EXPECT_EQ(after.states - before.states, 1);
    EXPECT_EQ(world.scene.sceneUpdates - updatesBefore, 1);

    for (int step = 0; step < k_StopSteps; ++step)
    {
        before = CountsOf(*world.first);
        updatesBefore = world.scene.sceneUpdates;
        world.scene.OnUpdate();
        after = CountsOf(*world.first);
        EXPECT_TRUE(world.first->stoppedPerUpdate.back()) << step;
        EXPECT_EQ(after.states, before.states) << step;
        EXPECT_EQ(world.scene.sceneUpdates, updatesBefore) << step;
    }

    before = CountsOf(*world.first);
    updatesBefore = world.scene.sceneUpdates;
    world.scene.OnUpdate();
    after = CountsOf(*world.first);
    EXPECT_FALSE(world.first->stoppedPerUpdate.back());
    EXPECT_EQ(after.states - before.states, 1);
    EXPECT_EQ(world.scene.sceneUpdates - updatesBefore, 1);
}

// シーンが止まっているフレームも全部のアクターの Update が呼ばれる
TEST(SceneStop, EveryActorUpdatesAndOnlyTheMoverAdvancesItsMachineAndBody)
{
    StopWorld world;
    ASSERT_NE(world.mover, nullptr);
    ASSERT_NE(world.first, nullptr);
    ASSERT_NE(world.second, nullptr);
    world.mover->stopRequestSteps = k_StopSteps;
    world.scene.OnUpdate();

    const ProbeCounts moverBefore = CountsOf(*world.mover);
    const ProbeCounts firstBefore = CountsOf(*world.first);
    const ProbeCounts secondBefore = CountsOf(*world.second);
    for (int step = 0; step < k_StopSteps; ++step)
    {
        world.scene.OnUpdate();
    }

    const ProbeCounts moverAfter = CountsOf(*world.mover);
    EXPECT_EQ(moverAfter.updates - moverBefore.updates, k_StopSteps);
    EXPECT_EQ(moverAfter.states - moverBefore.states, k_StopSteps);
    EXPECT_EQ(moverAfter.bodies - moverBefore.bodies, k_StopSteps);
    EXPECT_EQ(moverAfter.visuals - moverBefore.visuals, k_StopSteps);

    const ProbeCounts firstAfter = CountsOf(*world.first);
    EXPECT_EQ(firstAfter.updates - firstBefore.updates, k_StopSteps);
    EXPECT_EQ(firstAfter.states, firstBefore.states);
    EXPECT_EQ(firstAfter.bodies, firstBefore.bodies);
    EXPECT_EQ(firstAfter.visuals - firstBefore.visuals, k_StopSteps);

    const ProbeCounts secondAfter = CountsOf(*world.second);
    EXPECT_EQ(secondAfter.updates - secondBefore.updates, k_StopSteps);
    EXPECT_EQ(secondAfter.states, secondBefore.states);
    EXPECT_EQ(secondAfter.bodies, secondBefore.bodies);
    EXPECT_EQ(secondAfter.visuals - secondBefore.visuals, k_StopSteps);
}

// IsStopped は自分のヒットストップでも、シーンの停止でも true になる
TEST(SceneStop, IsStoppedSeesTheOwnHitStopAndTheSceneStopExceptForTheMover)
{
    StopWorld world;
    ASSERT_NE(world.mover, nullptr);
    ASSERT_NE(world.first, nullptr);
    ASSERT_NE(world.second, nullptr);

    EXPECT_FALSE(world.first->IsStopped());
    world.first->RequestHitStop(2);
    EXPECT_TRUE(world.first->IsStopped());
    EXPECT_FALSE(world.second->IsStopped());
    world.scene.OnUpdate();
    world.scene.OnUpdate();
    EXPECT_FALSE(world.first->IsStopped());

    world.mover->stopRequestSteps = k_StopSteps;
    world.scene.OnUpdate();
    world.scene.OnUpdate();
    EXPECT_TRUE(world.scene.IsSceneStopped());
    EXPECT_TRUE(world.scene.IsStopSceneMover(world.mover));
    EXPECT_FALSE(world.scene.IsStopSceneMover(world.first));
    EXPECT_FALSE(world.mover->stoppedPerUpdate.back());
    EXPECT_TRUE(world.first->stoppedPerUpdate.back());
    EXPECT_TRUE(world.second->stoppedPerUpdate.back());

    world.scene.CancelStopScene();
    EXPECT_FALSE(world.scene.IsSceneStopped());
    EXPECT_FALSE(world.first->IsStopped());
}

TEST(SceneStop, NoActorIsTheMoverWhileNothingStopsTheScene)
{
    NS::Scene scene;
    EXPECT_FALSE(scene.IsStopSceneMover(nullptr));

    StopWorld world;
    ASSERT_NE(world.mover, nullptr);
    world.mover->stopRequestSteps = k_StopSteps;
    world.scene.OnUpdate();
    world.scene.OnUpdate();
    ASSERT_TRUE(world.scene.IsStopSceneMover(world.mover));
    world.scene.CancelStopScene();
    EXPECT_FALSE(world.scene.IsStopSceneMover(world.mover));
    EXPECT_FALSE(world.scene.IsStopSceneMover(nullptr));
}

// シーン停止は先に開始したアクターが持つ
TEST(SceneStop, TheFirstMoverKeepsTheStopUntilItEndsOrCancelsIt)
{
    NS::Scene scene;
    const NS::SceneActor* first = SpawnFromActorFile<StopProbeActor>(scene, "StopProbeActor", "First");
    const NS::SceneActor* second = SpawnFromActorFile<StopProbeActor>(scene, "StopProbeActor", "Second");
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    scene.RequestStopScene(first, 10);
    scene.OnUpdate();
    ASSERT_TRUE(scene.IsSceneStopped());

    scene.RequestStopScene(second, 20);
    scene.OnUpdate();
    scene.RequestStopScene(second, 0);
    scene.OnUpdate();
    EXPECT_TRUE(scene.IsSceneStopped());
    EXPECT_TRUE(scene.IsStopSceneMover(first));
    EXPECT_FALSE(scene.IsStopSceneMover(second));

    scene.RequestStopScene(first, 0);
    scene.OnUpdate();
    EXPECT_FALSE(scene.IsSceneStopped());
}

// 停止を要求したアクターが消えても、シーン停止は残りのフレーム数で切れる
TEST(SceneStop, RemovingTheMoverKeepsTheSceneStoppedUntilTheStopEnds)
{
    NS::Scene scene;
    const NS::SceneActor* mover = SpawnFromActorFile<StopProbeActor>(scene, "StopProbeActor", "Mover");
    ASSERT_NE(mover, nullptr);
    scene.RequestStopScene(mover, 2);
    scene.OnUpdate();
    ASSERT_TRUE(scene.IsSceneStopped());

    scene.RemoveActor(mover->Id());
    const NS::SceneActor* late = SpawnFromActorFile<StopProbeActor>(scene, "StopProbeActor", "Late");
    ASSERT_NE(late, nullptr);
    EXPECT_TRUE(scene.IsSceneStopped());
    EXPECT_FALSE(scene.IsStopSceneMover(late));

    scene.OnUpdate();
    EXPECT_FALSE(scene.IsSceneStopped());
}

// 0 フレームの依頼と、プレイを始め直す事は、保存した依頼を捨てる
TEST(SceneStop, ZeroStepsAndRestartingThePlayDropTheRequest)
{
    NS::Scene scene;
    const NS::SceneActor* mover = SpawnFromActorFile<StopProbeActor>(scene, "StopProbeActor", "Mover");
    ASSERT_NE(mover, nullptr);
    scene.RequestStopScene(mover, k_StopSteps);
    scene.RequestStopScene(mover, 0);
    scene.OnUpdate();
    EXPECT_FALSE(scene.IsSceneStopped());

    scene.RequestStopScene(mover, k_StopSteps);
    scene.SetSimulationEnabled(true);
    scene.OnUpdate();
    EXPECT_FALSE(scene.IsSceneStopped());

    scene.RequestStopScene(mover, k_StopSteps);
    scene.CancelStopScene();
    scene.OnUpdate();
    EXPECT_FALSE(scene.IsSceneStopped());
}
