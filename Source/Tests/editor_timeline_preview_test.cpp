#include "Editor/Timeline.h"
#include "Editor/TimelinePreview.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/EntityActor.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <memory>
#include <vector>

namespace
{
    class PreviewStepActor final : public NS::EntityActor
    {
    public:
        NS_REFLECT_NONE(PreviewStepActor, NS::EntityActor)

        static constexpr float k_Step = 0.1f;

    protected:
        void OnEntityUpdate() override
        {
            if (!IsStopped())
            {
                StepStateMachine();
            }
            if (!IsStopped())
            {
                Transform().ShiftPosition(NS::Vector3{k_Step, 0.0f, 0.0f});
            }
        }
    };

    std::unique_ptr<NS::Scene> MakeStepScene()
    {
        std::unique_ptr<NS::Scene> scene = std::make_unique<NS::Scene>();
        if (SpawnFromActorFile<PreviewStepActor>(*scene, "PreviewStepActor") == nullptr)
        {
            return nullptr;
        }
        return scene;
    }

    float StepActorX(NS::Scene& scene)
    {
        return scene.Actors().ActorAt(0)->Transform().Position().x;
    }
}

NS_CLASS(PreviewStepActor)

TEST(EditorTimelinePreview, SeekStepsOneFrameAtATimeAndCallsTheStepFunctions)
{
    NS::Ed::TimelinePreview preview;
    preview.Reset(&MakeStepScene, NS::Ed::TimelineFrameRange{0, 10});
    std::vector<int> before;
    std::vector<float> afterX;
    const NS::Ed::TimelineStepFns fns{
        .before = [&before](int frame) { before.push_back(frame); },
        .after = [&afterX](int, NS::Scene& scene) { afterX.push_back(StepActorX(scene)); },
    };
    NS::Scene* scene = preview.Seek(2, fns);
    ASSERT_NE(scene, nullptr);
    EXPECT_TRUE(scene->IsSimulationPaused());
    // フレーム 0 も 1 フレーム進めた後の姿なので、フレーム 2 は 3 フレーム
    EXPECT_NEAR(StepActorX(*scene), 3.0f * PreviewStepActor::k_Step, 1.0e-5f);
    EXPECT_EQ(before, (std::vector<int>{0, 1, 2}));
    ASSERT_EQ(afterX.size(), 3u);
    EXPECT_NEAR(afterX[0], 1.0f * PreviewStepActor::k_Step, 1.0e-5f);
    EXPECT_NEAR(afterX[2], 3.0f * PreviewStepActor::k_Step, 1.0e-5f);
}

TEST(EditorTimelinePreview, SeekingBackRebuildsTheSceneFromTheStart)
{
    NS::Ed::TimelinePreview preview;
    int builds = 0;
    preview.Reset(
        [&builds] {
            ++builds;
            return MakeStepScene();
        },
        NS::Ed::TimelineFrameRange{0, 10});
    ASSERT_NE(preview.Seek(8, {}), nullptr);
    EXPECT_EQ(builds, 1);
    std::vector<int> before;
    const NS::Ed::TimelineStepFns fns{.before = [&before](int frame) { before.push_back(frame); }, .after = {}};
    NS::Scene* scene = preview.Seek(1, fns);
    ASSERT_NE(scene, nullptr);
    EXPECT_EQ(builds, 2);
    EXPECT_NEAR(StepActorX(*scene), 2.0f * PreviewStepActor::k_Step, 1.0e-5f);
    EXPECT_EQ(before, (std::vector<int>{0, 1}));
}

TEST(EditorTimelinePreview, SeekingTheSameFrameDoesNotStep)
{
    NS::Ed::TimelinePreview preview;
    preview.Reset(&MakeStepScene, NS::Ed::TimelineFrameRange{0, 10});
    ASSERT_NE(preview.Seek(4, {}), nullptr);
    int calls = 0;
    const NS::Ed::TimelineStepFns fns{.before = [&calls](int) { ++calls; }, .after = {}};
    NS::Scene* scene = preview.Seek(4, fns);
    ASSERT_NE(scene, nullptr);
    EXPECT_EQ(calls, 0);
    EXPECT_NEAR(StepActorX(*scene), 5.0f * PreviewStepActor::k_Step, 1.0e-5f);
}

// 進める間は手元の機器でなくプレビューの機器を読み、押した瞬間は 1 フレームで下り、作り直すと空になる
TEST(EditorTimelinePreview, StepsReadThePreviewDevices)
{
    using NS::OS::GamepadButton;
    NS::OS::Input& input = NS::OS::Input::Get();
    NS::Ed::TimelinePreview preview;
    preview.Reset(&MakeStepScene, NS::Ed::TimelineFrameRange{0, 10});
    std::vector<bool> pressed;
    std::vector<bool> held;
    const auto read = [&](int, NS::Scene&) {
        pressed.push_back(input.Gamepad().WasPressed(GamepadButton::A));
        held.push_back(input.Gamepad().IsHeld(GamepadButton::A));
    };
    const NS::Ed::TimelineStepFns pressAtStart{
        .before =
            [&input](int frame) {
                if (frame == 0)
                {
                    input.Gamepad().SetButton(GamepadButton::A, true);
                }
            },
        .after = read,
    };
    ASSERT_NE(preview.Seek(2, pressAtStart), nullptr);
    EXPECT_EQ(pressed, (std::vector<bool>{true, false, false}));
    EXPECT_EQ(held, (std::vector<bool>{true, true, true}));
    EXPECT_FALSE(input.Gamepad().IsHeld(GamepadButton::A));

    pressed.clear();
    held.clear();
    ASSERT_NE(preview.Seek(1, NS::Ed::TimelineStepFns{.before = {}, .after = read}), nullptr);
    EXPECT_EQ(held, (std::vector<bool>{false, false}));
}

TEST(EditorTimelinePreview, ClearDropsTheSceneAndSeekReturnsNull)
{
    NS::Ed::TimelinePreview preview;
    preview.Reset(&MakeStepScene, NS::Ed::TimelineFrameRange{0, 10});
    ASSERT_NE(preview.Seek(0, {}), nullptr);
    preview.Clear();
    EXPECT_EQ(preview.Scene(), nullptr);
    EXPECT_FALSE(preview.Frame().has_value());
    EXPECT_EQ(preview.Seek(0, {}), nullptr);
}
