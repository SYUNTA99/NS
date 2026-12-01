#include "Tests/TestScreenAction.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/Core/Windows/Window.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/EntityActor.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/CoreObject/System/PadRumbleDirector.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/D3DEffect.h"
#include "NSlib/Gfx/Render/DebugDraw.h"
#include "NSlib/Gfx/Render/EffectSystem.h"
#include "TestSpawn.h"
#include "Tests/TestViewCamera.h"

#include <gtest/gtest.h>

#include <optional>
#include <vector>

// 普段のフレームとシーンが止まっているフレームで、Scene のメンバーのどれが回ったかを、メンバーの効果で見る

namespace
{
    constexpr int k_ObservedSteps = 30;

    class StepFlashActor final : public NS::EntityActor
    {
    public:
        NS_REFLECT_NONE(StepFlashActor, NS::EntityActor)

    protected:
        void OnInit() override { CreateSubObj(m_actorAction); }
    };

    class CountingScene final : public NS::Scene
    {
    public:
        int sceneUpdates = 0;

    protected:
        void OnSceneUpdate() override { ++sceneUpdates; }
    };

    // フレームごとに変わるメンバーの値を、1 つの時点で保存した物
    struct StepView
    {
        float fadeAlpha = 0.0f;
        float cameraX = 0.0f;
        bool effectExists = false;
        int sceneUpdates = 0;
        int flashRemaining = 0;
        float padLeft = 0.0f;
    };

    // 全部のメンバーに、フレームごとに進む物を 1 つずつ始めたシーン
    class StepScene
    {
    public:
        StepScene()
            : m_window(NS::OS::WindowDesc{.title = "歩の試し", .size = {32, 32}, .visible = false}),
              m_device(NS::Gfx::D3DDeviceDesc{}, m_window)
        {
            m_scene.GetSceneRenderer()->SetDevice(&m_device);
        }

        [[nodiscard]] bool IsValid() const noexcept { return m_device.IsValid() && m_scene.GetEffectSystem() != nullptr; }

        //! 全部のメンバーに進む物を始め、始めたフレームの扱いが済むまで普段のフレームで回す
        void Start()
        {
            holder = SpawnFromActorFile<TestEmptyActor>(m_scene, "TestEmptyActor", "Holder");
            m_flasher = SpawnFromActorFile<StepFlashActor>(m_scene, "StepFlashActor", "Flasher");
            ASSERT_NE(holder, nullptr);
            ASSERT_NE(m_flasher, nullptr);
            (void)PlaceViewCamera(m_scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{0.0f, 0.0f, 0.0f});

            // 2 秒かけて x = 10 から仮想カメラの x = 0 へ寄る
            NS::CameraManager* cameras = m_scene.GetCameraManager();
            cameras->SetBlendDuration(2.0f);
            NS::CameraPose from{};
            from.position = NS::Vector3{10.0f, 0.0f, -5.0f};
            cameras->BeginBlendFrom(from);

            m_scene.Fade().BeginOut(10.0f);

            m_streamEffect = NS::Gfx::D3DEffect::LoadFromFile(
                NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(),
                                            "Source/Tests/data/effects/stream_life10.efkefc"),
                1u);
            ASSERT_NE(m_streamEffect, nullptr);
            NS::Gfx::EffectSystem* effects = m_scene.GetEffectSystem();
            m_effect = effects->Play(m_streamEffect.get(), "test", NS::Gfx::EffectPlayDesc{});
            ASSERT_TRUE(m_effect.IsValid());

            ASSERT_TRUE(PlayTestFlash(*m_flasher, 1.0f, 1000));

            NS::PadRumbleDesc vibration;
            vibration.left.count = 2;
            vibration.left.keys[0] = NS::Curve::Key{0.0f, 1.0f};
            vibration.left.keys[1] = NS::Curve::Key{1000.0f, 0.0f};
            vibration.frames = 1000;
            m_scene.PadRumble().Start(holder, vibration);

            for (int i = 0; i < 3; ++i)
            {
                m_scene.OnUpdate();
            }
            effects->StopRoot(m_effect);
        }

        void Step(int count)
        {
            for (int i = 0; i < count; ++i)
            {
                m_scene.OnUpdate();
            }
        }

        [[nodiscard]] StepView View() const
        {
            StepView view;
            view.fadeAlpha = m_scene.Fade().Alpha();
            const std::optional<NS::CameraPose> pose = m_scene.GetCameraManager()->ViewPose();
            if (pose.has_value())
            {
                view.cameraX = pose->position.x;
            }
            view.effectExists = m_scene.GetEffectSystem()->Exists(m_effect);
            view.sceneUpdates = m_scene.sceneUpdates;
            view.flashRemaining = m_scene.GetSceneRenderer()->ActiveScreenFrames();
            view.padLeft = NS::OS::Input::Get().Gamepad().Vibration().left;
            return view;
        }

        [[nodiscard]] NS::Scene& Scene() noexcept { return m_scene; }

        NS::SceneActor* holder = nullptr;

    private:
        // シーンより先に宣言し、エフェクトの世界より後に壊す
        NS::OS::Window m_window;
        NS::Gfx::D3DDevice m_device;
        CountingScene m_scene;
        StepFlashActor* m_flasher = nullptr;
        std::unique_ptr<NS::Gfx::D3DEffect> m_streamEffect;
        NS::Gfx::EffectHandle m_effect{};
    };
}

NS_CLASS(StepFlashActor)

// 普段のフレームは、暗転・カメラ・エフェクト・ゲームの流れ・画面の演出・振動の全部を進める
TEST(SceneStep, AWorldStepAdvancesEveryMember)
{
    StepScene world;
    ASSERT_TRUE(world.IsValid());
    ASSERT_NO_FATAL_FAILURE(world.Start());
    const StepView before = world.View();
    ASSERT_TRUE(before.effectExists);

    world.Step(k_ObservedSteps);
    const StepView after = world.View();

    EXPECT_GT(after.fadeAlpha, before.fadeAlpha);
    EXPECT_LT(after.cameraX, before.cameraX);
    EXPECT_FALSE(after.effectExists);
    EXPECT_GT(after.sceneUpdates, before.sceneUpdates);
    EXPECT_LT(after.flashRemaining, before.flashRemaining);
    EXPECT_LT(after.padLeft, before.padLeft);
}

TEST(SceneStep, AStoppedStepAdvancesOnlyWhatShowsTheMover)
{
    StepScene world;
    ASSERT_TRUE(world.IsValid());
    ASSERT_NO_FATAL_FAILURE(world.Start());
    world.Scene().RequestStopScene(world.holder, k_ObservedSteps + 10);
    // ヒットストップを要求した直後のフレームは、ヒットストップが効き始めるフレームが変わっても同じに通るよう見ない
    world.Step(1);
    const StepView before = world.View();
    ASSERT_TRUE(before.effectExists);

    world.Step(k_ObservedSteps);
    const StepView after = world.View();

    ASSERT_TRUE(world.Scene().IsSceneStopped());
    EXPECT_GT(after.fadeAlpha, before.fadeAlpha);
    EXPECT_LT(after.cameraX, before.cameraX);
    EXPECT_TRUE(after.effectExists);
    EXPECT_EQ(after.sceneUpdates, before.sceneUpdates);
    EXPECT_LT(after.flashRemaining, before.flashRemaining);
    EXPECT_LT(after.padLeft, before.padLeft);
}

// OnShutdown を通さずに壊すシーンも、図形を次の世界へ残さない
TEST(SceneStep, DestroyingTheSceneClearsTheDebugShapes)
{
    {
        NS::Scene scene;
        NS::Gfx::DrawDebugLine(NS::Vector3{}, NS::Vector3{1.0f, 0.0f, 0.0f}, NS::Color{1.0f, 1.0f, 1.0f, 1.0f});
        ASSERT_GT(NS::Gfx::DebugDrawVertexCount(), 0u);
    }
    EXPECT_EQ(NS::Gfx::DebugDrawVertexCount(), 0u);
}

namespace
{
    // PrepareRender が呼ばれた回数を数えるアクター
    class PrepareCountActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(PrepareCountActor, NS::SceneActor)

        void PrepareRender() override
        {
            NS::SceneActor::PrepareRender();
            ++prepares;
        }

        int prepares = 0;
    };

    // 派生の関数が呼ばれた時の、アクターの PrepareRender の回数を保存するシーン
    class ViewEffectsScene final : public NS::Scene
    {
    public:
        PrepareCountActor* actor = nullptr;
        std::vector<int> preparesAtSteps;
        int clears = 0;

    protected:
        void OnSceneVisualUpdate() override
        {
            int prepares = -1;
            if (actor != nullptr)
            {
                prepares = actor->prepares;
            }
            preparesAtSteps.push_back(prepares);
        }

        void ClearViewEffects() override { ++clears; }
    };
}

NS_CLASS(PrepareCountActor)

// 派生の画面の演出は、普段のフレームでも止まっているフレームでも、アクターの PrepareRender の後に 1 フレーム 1 回進む
TEST(SceneStep, DerivedViewEffectsStepAfterPrepareRenderEvenWhileStopped)
{
    ViewEffectsScene scene;
    scene.actor = SpawnFromActorFile<PrepareCountActor>(scene, "PrepareCountActor", "Counter");
    ASSERT_NE(scene.actor, nullptr);
    scene.OnUpdate();
    ASSERT_EQ(scene.preparesAtSteps.size(), 1u);
    EXPECT_GT(scene.preparesAtSteps.back(), 0);
    EXPECT_EQ(scene.preparesAtSteps.back(), scene.actor->prepares);

    scene.RequestStopScene(scene.actor, 10);
    scene.OnUpdate();
    for (int step = 0; step < 3; ++step)
    {
        SCOPED_TRACE(step);
        const std::size_t before = scene.preparesAtSteps.size();
        scene.OnUpdate();
        ASSERT_TRUE(scene.IsSceneStopped());
        ASSERT_EQ(scene.preparesAtSteps.size(), before + 1);
        EXPECT_EQ(scene.preparesAtSteps.back(), scene.actor->prepares);
    }
}

// シーンがアクターを組み直す時に、派生の画面の演出を消す関数が呼ばれる
TEST(SceneStep, RebuildingTheSceneClearsTheDerivedViewEffects)
{
    ViewEffectsScene scene;
    const int before = scene.clears;
    scene.ResetFromJson(NS::MakeSceneJson());
    EXPECT_GT(scene.clears, before);
}
