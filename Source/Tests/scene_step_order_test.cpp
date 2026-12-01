#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/EntityActor.h"
#include "NSlib/CoreObject/StateMachineOf.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/UIActor.h"
#include "TestLogCapture.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include "NSlib/Core/Types.h"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace
{
    // 自分の Update の中で、保存した id のアクターを入っているシーンから消しに行く
    class DestroyerActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(DestroyerActor, NS::SceneActor)

        void SetTarget(NS::uint32 objectId) noexcept { m_target = objectId; }

    protected:
        void OnFixedUpdate() override
        {
            OwningScene()->RemoveActor(m_target);
            NS::SceneActor::OnFixedUpdate();
        }

    private:
        NS::uint32 m_target = NS::k_NoActorId;
    };

    class CountingActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(CountingActor, NS::SceneActor)

        int updates = 0;

    protected:
        void OnFixedUpdate() override
        {
            ++updates;
            NS::SceneActor::OnFixedUpdate();
        }
    };

    class DrawModelActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(DrawModelActor, NS::SceneActor)

    protected:
        void OnInit() override { CreateSubObj(m_model); }
    };

    // 別のアクターの描く倍率を Update の中で書く
    class DrawScaleWriterActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(DrawScaleWriterActor, NS::SceneActor)

        void SetTarget(DrawModelActor* target) noexcept { m_target = target; }

    protected:
        void OnFixedUpdate() override
        {
            NS_ASSERT(Game, m_target != nullptr, "DrawScaleWriterActor: 書く先のアクターが無い");
            (void)m_target->ModelSubObj()->SetDrawScale(NS::Vector3{2.0f, 2.0f, 2.0f});
            NS::SceneActor::OnFixedUpdate();
        }

    private:
        DrawModelActor* m_target = nullptr;
    };

    class LoggingUI final : public NS::UIActor
    {
    public:
        LoggingUI(std::vector<std::string>& log, std::string label) : m_log(log), m_label(std::move(label)) {}
        void OnUpdate() override { m_log.push_back(m_label); }
        void OnDraw(const NS::Gfx::RenderContext&) override {}

    private:
        std::vector<std::string>& m_log;
        std::string m_label;
    };

    // ゲームの流れの中で、保存した id のアクターをシーンから消しに行くシーン
    class DestroyerScene final : public NS::Scene
    {
    public:
        void SetTarget(NS::uint32 objectId) noexcept { m_target = objectId; }

    protected:
        void OnSceneUpdate() override { RemoveActor(m_target); }

    private:
        NS::uint32 m_target = NS::k_NoActorId;
    };

    // 更新のたびに名前を、描く支度のたびに名前と ":render-prep" を保存する
    class FrameLogActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(FrameLogActor, NS::SceneActor)

        void Bind(std::vector<std::string>& log, std::string label)
        {
            m_log = &log;
            m_label = std::move(label);
        }
        void PrepareRender() override { Log(m_label + ":render-prep"); }

    protected:
        void OnFixedUpdate() override
        {
            Log(m_label);
            NS::SceneActor::OnFixedUpdate();
        }

    private:
        void Log(std::string entry)
        {
            NS_ASSERT(Game, m_log != nullptr, "FrameLogActor: 控える先が無い");
            m_log->push_back(std::move(entry));
        }

        std::vector<std::string>* m_log = nullptr;
        std::string m_label;
    };

    // 保存する先を渡した FrameLogActor を .actor から作る
    FrameLogActor* SpawnFrameLog(NS::Scene& scene, std::string_view name, std::vector<std::string>& log, std::string label)
    {
        FrameLogActor* actor = SpawnFromActorFile<FrameLogActor>(scene, "FrameLogActor", name);
        if (actor != nullptr)
        {
            actor->Bind(log, std::move(label));
        }
        return actor;
    }

    [[nodiscard]] int CountOf(const std::vector<std::string>& log, const std::string& label)
    {
        return static_cast<int>(std::count(log.begin(), log.end(), label));
    }

    class StepProbeActor;

    // 進めるたびに所有者の保存値へ "state" を書く
    class LoggingState final : public NS::StateOf<LoggingState, StepProbeActor>
    {
    public:
        void OnStep(StepProbeActor* owner, float) override;
    };

    // 既定の OnFixedUpdate のまま、状態機械の 1 フレームが呼ばれたかを保存する
    class StepProbeActor final : public NS::EntityActor
    {
    public:
        explicit StepProbeActor(std::vector<std::string>& log) : m_log(log) {}
        void Build()
        {
            NS::StateMachineOf<StepProbeActor>* machine = nullptr;
            (void)BuildStateMachine<StepProbeActor, LoggingState>(this, machine);
        }
        void Log(std::string entry) { m_log.push_back(std::move(entry)); }

    private:
        std::vector<std::string>& m_log;
    };

    void LoggingState::OnStep(StepProbeActor* owner, float)
    {
        NS_ASSERT(Game, owner != nullptr, "状態の持ち主が無い");
        owner->Log("state");
    }

    // 派生が書く 2 つの関数だけを上書きし、呼ばれた時のヒットストップの残りを保存する
    class HookProbeActor final : public NS::EntityActor
    {
    public:
        std::vector<std::string> log;

    protected:
        void OnEntityUpdate() override { log.push_back("update:" + std::to_string(HitStopFramesRemaining())); }
        void OnEntityVisualUpdate() override { log.push_back("visual:" + std::to_string(HitStopFramesRemaining())); }
    };

    class CourseLogScene final : public NS::Scene
    {
    public:
        explicit CourseLogScene(std::vector<std::string>& log) : m_log(log) {}

    protected:
        void OnSceneUpdate() override { m_log.push_back("course"); }

    private:
        std::vector<std::string>& m_log;
    };
}

NS_CLASS(DestroyerActor)
NS_CLASS(CountingActor)
NS_CLASS(DrawModelActor)
NS_CLASS(DrawScaleWriterActor)
NS_CLASS(FrameLogActor)

// アクターは種類によらず全部が、フレームの先頭の 1 か所で一覧の順に回る
TEST(ActorFrame, EveryActorRunsInTheListOrderBeforeTheGameFlowAndUI)
{
    std::vector<std::string> log;
    CourseLogScene scene(log);
    ASSERT_NE(SpawnFrameLog(scene, "A", log, "a"), nullptr);
    ASSERT_NE(SpawnFrameLog(scene, "B", log, "b"), nullptr);
    LoggingUI ui(log, "ui");
    ui.Open(scene);

    scene.OnUpdate();

    EXPECT_EQ(log, (std::vector<std::string>{"a", "b", "course", "ui", "a:render-prep", "b:render-prep"}));
    ui.Close();
}

// 既定の OnFixedUpdate は、Update ごとに状態機械を 1 フレーム進める
TEST(ActorStepOrder, DefaultFixedUpdateStepsTheMachineOncePerUpdate)
{
    std::vector<std::string> log;
    StepProbeActor actor(log);
    actor.Build();
    actor.Update();
    EXPECT_EQ(log, (std::vector<std::string>{"state"}));
    actor.Update();
    EXPECT_EQ(log, (std::vector<std::string>{"state", "state"}));
    EXPECT_EQ(actor.GetStateMachine()->StepCount(), 2u);
}

// ヒットストップ中は、既定の OnFixedUpdate も状態機械を進めない
TEST(ActorStepOrder, DefaultFixedUpdateSkipsTheMachineWhileStopped)
{
    std::vector<std::string> log;
    StepProbeActor actor(log);
    actor.Build();
    actor.RequestHitStop(1);
    actor.Update();
    EXPECT_TRUE(log.empty());
    EXPECT_EQ(actor.HitStopFramesRemaining(), 0);
    actor.Update();
    EXPECT_EQ(log, (std::vector<std::string>{"state"}));
}

// 派生が書くのは OnEntityUpdate と OnEntityVisualUpdate だけ
TEST(ActorStepOrder, EntityHooksRunEveryUpdateAndTheBaseCountsDownTheHitStop)
{
    HookProbeActor actor;
    actor.RequestHitStop(2);
    actor.Update();
    actor.Update();
    actor.Update();
    EXPECT_EQ(actor.log,
              (std::vector<std::string>{"update:2", "visual:2", "update:1", "visual:1", "update:0", "visual:0"}));
    EXPECT_EQ(actor.HitStopFramesRemaining(), 0);
}

TEST(SceneStepGuard, DestroyingFromTheGameFlowIsRefused)
{
    DestroyerScene scene;
    CountingActor* victim = SpawnFromActorFile<CountingActor>(scene, "CountingActor", "Victim");
    ASSERT_NE(victim, nullptr);
    const NS::uint32 victimId = victim->Id();
    scene.SetTarget(victimId);

    const TestLogCapture log;
    scene.OnUpdate();
    EXPECT_EQ(log.ErrorCount(), 1);

    EXPECT_EQ(scene.Actors().FindByActorId(victimId), victim);
}

TEST(SceneStepGuard, DestroyingDuringAStepIsRefused)
{
    // フレームの最中にアクターを解放すると、そのフレームで後に呼ぶ予定の生ポインタが破棄済みになる
    NS::Scene scene;
    DestroyerActor* destroyer = SpawnFromActorFile<DestroyerActor>(scene, "DestroyerActor", "Destroyer");
    ASSERT_NE(destroyer, nullptr);
    CountingActor* victim = SpawnFromActorFile<CountingActor>(scene, "CountingActor", "Victim");
    ASSERT_NE(victim, nullptr);
    const NS::uint32 victimId = victim->Id();
    destroyer->SetTarget(victimId);

    const TestLogCapture log;
    scene.OnUpdate();
    EXPECT_EQ(log.ErrorCount(), 1);

    ASSERT_EQ(scene.Actors().FindByActorId(victimId), victim);
    EXPECT_EQ(victim->updates, 1);
}

TEST(InterpolationSnapshot, ModelWrittenDuringTheStepStartsFromTheValueBeforeTheStep)
{
    // 前の値をアクターを回した後に保存すると、そのフレームで書いた倍率が始点にもなり補間されずに飛ぶ
    NS::Scene scene;
    DrawModelActor* drawn = SpawnFromActorFile<DrawModelActor>(scene, "DrawModelActor");
    ASSERT_NE(drawn, nullptr);
    ASSERT_NE(drawn->ModelSubObj(), nullptr);
    NS::Model* model = drawn->ModelSubObj();
    DrawScaleWriterActor* writer = SpawnFromActorFile<DrawScaleWriterActor>(scene, "DrawScaleWriterActor");
    ASSERT_NE(writer, nullptr);
    writer->SetTarget(drawn);

    scene.OnUpdate();

    EXPECT_FLOAT_EQ(model->DrawWorldMatrix(drawn->Transform().WorldMatrix(), 1.0f)._11, 2.0f);
    EXPECT_FLOAT_EQ(model->DrawWorldMatrix(drawn->Transform().InterpolatedWorldMatrix(0.0f), 0.0f)._11, 1.0f);
}

TEST(InterpolationSnapshot, PausedSceneFreezesTheModelLikeTheRoot)
{
    NS::Scene scene;
    DrawModelActor* drawn = SpawnFromActorFile<DrawModelActor>(scene, "DrawModelActor");
    ASSERT_NE(drawn, nullptr);
    ASSERT_NE(drawn->ModelSubObj(), nullptr);
    NS::Model* model = drawn->ModelSubObj();
    scene.SetSimulationPaused(true);
    ASSERT_TRUE(model->SetDrawScale(NS::Vector3{2.0f, 2.0f, 2.0f}));

    scene.OnUpdate();

    EXPECT_FLOAT_EQ(model->DrawWorldMatrix(drawn->Transform().InterpolatedWorldMatrix(0.0f), 0.0f)._11, 2.0f);
}

TEST(InterpolationSnapshot, SnapStartsTheModelAtTheNewScale)
{
    NS::Scene scene;
    DrawModelActor* drawn = SpawnFromActorFile<DrawModelActor>(scene, "DrawModelActor");
    ASSERT_NE(drawn, nullptr);
    NS::Model* model = drawn->ModelSubObj();
    ASSERT_NE(model, nullptr);
    ASSERT_TRUE(model->SetDrawScale(NS::Vector3{2.0f, 2.0f, 2.0f}));
    EXPECT_FLOAT_EQ(model->DrawWorldMatrix(drawn->Transform().InterpolatedWorldMatrix(0.0f), 0.0f)._11, 1.0f);

    ASSERT_TRUE(model->SnapDrawScale(NS::Vector3{2.0f, 2.0f, 2.0f}));

    EXPECT_FLOAT_EQ(model->DrawWorldMatrix(drawn->Transform().InterpolatedWorldMatrix(0.0f), 0.0f)._11, 2.0f);
}

// 止まっているフレームはアクターの Update と UI を回し、ゲームの流れ OnSceneUpdate を回さない
TEST(ActorFrame, AStoppedStepSkipsTheGameFlowButKeepsActorsAndUI)
{
    std::vector<std::string> log;
    CourseLogScene scene(log);
    FrameLogActor* actor = SpawnFrameLog(scene, "A", log, "a");
    ASSERT_NE(actor, nullptr);
    LoggingUI ui(log, "ui");
    ui.Open(scene);
    scene.RequestStopScene(actor, 10);

    scene.OnUpdate();

    EXPECT_EQ(std::count(log.begin(), log.end(), std::string{"course"}), 0);
    EXPECT_EQ(std::count(log.begin(), log.end(), std::string{"a"}), 1);
    EXPECT_EQ(std::count(log.begin(), log.end(), std::string{"ui"}), 1);
    ui.Close();
}

TEST(RenderAlpha, KeepsTheFrameAlphaAndPauseHoldsAtOne)
{
    NS::Scene scene;
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.RenderAlpha(0.3f), 0.3f);
    scene.SetSimulationPaused(true);
    EXPECT_FLOAT_EQ(scene.RenderAlpha(0.3f), 1.0f);
}

// 局所の倍率は形の中心で掛かり、ルートの位置を動かさない
TEST(ModelLocalScale, ScalesAroundTheMeshOriginAndMovesTheDrawScalePivot)
{
    NS::Scene scene;
    DrawModelActor* drawn = SpawnFromActorFile<DrawModelActor>(scene, "DrawModelActor");
    ASSERT_NE(drawn, nullptr);
    NS::Model* model = drawn->ModelSubObj();
    ASSERT_NE(model, nullptr);
    model->SetLocalBoundsOverride(NS::AABB{NS::Vector3{0.0f, 0.0f, 0.0f}, NS::Vector3{1.0f, 1.0f, 1.0f}});
    ASSERT_TRUE(model->SetLocalScale(NS::Vector3{2.0f, 2.0f, 2.0f}));
    EXPECT_FLOAT_EQ(model->DrawWorldMatrix(drawn->Transform().WorldMatrix(), 1.0f)._11, 2.0f);
    EXPECT_FLOAT_EQ(model->DrawWorldMatrix(drawn->Transform().WorldMatrix(), 1.0f)._42, 0.0f);

    ASSERT_TRUE(model->SnapDrawScale(NS::Vector3{1.0f, 2.0f, 1.0f}));
    EXPECT_FLOAT_EQ(model->DrawWorldMatrix(drawn->Transform().WorldMatrix(), 1.0f)._42, 2.0f);

    EXPECT_FALSE(model->SetLocalScale(NS::Vector3{0.0f, 1.0f, 1.0f}));
    EXPECT_FLOAT_EQ(model->LocalScale().x, 2.0f);
}
