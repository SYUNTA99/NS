#include "Editor/EditorController.h"
#include "Editor/EditorActors.h"
#include "Game/Level/FollowCameraActor.h"
#include "Game/Level/IGetCameraTarget.h"
#include "Game/Level/ThirdPersonFollow.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using NS::Ed::EditorController;

// 追従カメラは追う相手を取得して持つ。エディタで「追従対象」を書き換えた後は、書き換えた先の相手を追う

namespace
{
    // 追われるだけの動かない物
    class FollowedProbeActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(FollowedProbeActor, NS::SceneActor)
    };

    struct FollowScene
    {
        NS::Scene scene;
        FollowedProbeActor* first = nullptr;
        FollowedProbeActor* second = nullptr;
        GL::Level::FollowCameraActor* camera = nullptr;

        FollowScene()
        {
            first = SpawnFromActorFile<FollowedProbeActor>(scene, "FollowedProbeActor", "first");
            second = SpawnFromActorFile<FollowedProbeActor>(scene, "FollowedProbeActor", "second");
            second->TransformObj().SetPosition({10.0f, 0.0f, 0.0f});
            nlohmann::json json = NS::MakeActorJson();
            NS::SetActorJsonId(json, 50);
            NS::SetActorJsonFile(json, "FollowCameraActor");
            NS::ActorJsonClassObjs(json)["Vcam"] = nlohmann::json{{"追従対象", nlohmann::json{{"ref", first->Id()}}}};
            camera = static_cast<GL::Level::FollowCameraActor*>(scene.SpawnFromJson(json));
        }

        // 固定フレームを進めてから、補間を終えた姿勢の注視点を返す
        NS::Vector3 LookAfterUpdate()
        {
            scene.GetCameraManager()->OnTick();
            return camera->Vcam().EvaluatePose(1.0f).target;
        }
    };

    // 更新のたびに +x へ 1 m 進み、追従カメラに状態を読まれた時の自分の位置を控える物
    class WalkingTargetActor final : public NS::SceneActor, public GL::Level::IGetCameraTarget
    {
    public:
        NS_REFLECT_NONE(WalkingTargetActor, NS::SceneActor)

        //! 控える先を渡す。作った後に呼ぶ
        void Bind(std::vector<std::string>& log) noexcept { m_log = &log; }
        void WriteFollowState(GL::Level::ThirdPersonFollow* vcam) const override
        {
            NS_ASSERT(Game, vcam != nullptr, "WriteFollowState: 渡したアクターか部品が無い");
            NS_ASSERT(Game, m_log != nullptr, "WalkingTargetActor: 控える先が無い");
            vcam->SetFollowMotion(true, NS::Vector3{});
            m_log->push_back("camera");
            seenPositions.push_back(TransformObj().Position());
        }
        mutable std::vector<NS::Vector3> seenPositions; // 読まれた時の位置。書くのは WriteFollowState だけ

    protected:
        void DecideStep() override
        {
            NS_ASSERT(Game, m_log != nullptr, "WalkingTargetActor: 控える先が無い");
            m_log->push_back("target");
            TransformObj().SetPosition(TransformObj().Position() + NS::Vector3{1.0f, 0.0f, 0.0f});
        }

    private:
        std::vector<std::string>* m_log = nullptr;
    };

    // ゲームの流れ (StepGame) で、追われる物を +z へ 5 m 置き直すシーン。MoveInStepGame を呼ぶまでは何もしない
    class CourseMoverScene final : public NS::Scene
    {
    public:
        void MoveInStepGame(NS::SceneActor* target, std::vector<std::string>& log)
        {
            NS_ASSERT(Game, target != nullptr, "CourseMoverScene: 置き直す物が無い");
            m_target = target;
            m_log = &log;
        }

    protected:
        void StepGame() override
        {
            if (m_target == nullptr)
            {
                return;
            }
            m_log->push_back("course");
            m_target->TransformObj().SetPosition(m_target->TransformObj().Position() + NS::Vector3{0.0f, 0.0f, 5.0f});
        }

    private:
        NS::SceneActor* m_target = nullptr;
        std::vector<std::string>* m_log = nullptr;
    };

    // 追従カメラを置くだけのアクター。追う相手と、相手が状態を渡す口を試しが渡す
    class VcamOwnerActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_BEGIN(VcamOwnerActor, NS::SceneActor)
        NS_CLASSOBJ(m_vcam, "Vcam")
        NS_REFLECT_END()

        void Follow(const WalkingTargetActor* target) { m_vcam->SetTarget(target, target); }
        void OnEndPlay() override
        {
            NS::SceneActor::OnEndPlay();
            OwningScene()->GetCameraManager()->RemoveVirtualCamera(m_vcam.get());
        }

    protected:
        void OnInit() override
        {
            CreateClassObj(m_vcam);
            if (NS::Scene* scene = OwningScene())
            {
                scene->GetCameraManager()->AddVirtualCamera(m_vcam.get());
            }
        }

    private:
        std::unique_ptr<GL::Level::ThirdPersonFollow> m_vcam;
    };

    // 一覧の先頭に追従カメラ、後ろに進む物を置く。カメラが一覧の順で追うと、進む前の位置を読む
    struct WalkingFollowScene
    {
        CourseMoverScene scene;
        std::vector<std::string> log;
        VcamOwnerActor* camera = nullptr;
        WalkingTargetActor* target = nullptr;

        WalkingFollowScene()
        {
            camera = SpawnFromActorFile<VcamOwnerActor>(scene, "VcamOwnerActor", "VcamOwner");
            target = SpawnFromActorFile<WalkingTargetActor>(scene, "WalkingTargetActor", "target");
            if (target != nullptr)
            {
                target->Bind(log);
            }
            if (camera != nullptr && target != nullptr)
            {
                camera->Follow(target);
            }
        }
    };
} // namespace

NS_CLASS(FollowedProbeActor)
NS_CLASS(WalkingTargetActor)
NS_CLASS(VcamOwnerActor)

// カメラはアクター全部・物理・判定・StepGame の後に追う。そのフレームに動いた後の相手を読む
TEST(FollowCamera, ReadsTheTargetAfterTheActorsAndTheCourseMovedItInThatFrame)
{
    WalkingFollowScene world;
    ASSERT_NE(world.camera, nullptr);
    ASSERT_NE(world.target, nullptr);
    world.scene.MoveInStepGame(world.target, world.log);

    world.scene.OnUpdate();

    EXPECT_EQ(world.log, (std::vector<std::string>{"target", "course", "camera"}));
    ASSERT_EQ(world.target->seenPositions.size(), 1u);
    EXPECT_NEAR(world.target->seenPositions[0].x, 1.0f, 1.0e-4f);
    EXPECT_NEAR(world.target->seenPositions[0].z, 5.0f, 1.0e-4f);
}

// 止めている間もカメラは止め始めたアクターを追う。止めると、進み続ける自機が画面の中で動いて見える
TEST(FollowCamera, KeepsFollowingTheStopSceneMoverWhileTheSceneIsStopped)
{
    WalkingFollowScene world;
    ASSERT_NE(world.camera, nullptr);
    ASSERT_NE(world.target, nullptr);
    world.scene.RequestStopScene(world.target, 10);

    for (int frame = 0; frame < 3; ++frame)
    {
        world.scene.OnUpdate();
    }

    ASSERT_TRUE(world.scene.IsSceneStopped());
    ASSERT_EQ(world.target->seenPositions.size(), 3u);
    EXPECT_NEAR(world.target->seenPositions[2].x, 3.0f, 1.0e-4f);
}

// インスペクタで欄を書いた後に通る道で取得し直す
TEST(ThirdPersonFollow, FollowsTheNewTargetAfterTheInspectorRewritesIt)
{
    FollowScene world;
    ASSERT_NE(world.camera, nullptr);
    ASSERT_TRUE(world.camera->IsAppeared());
    EXPECT_NEAR(world.LookAfterUpdate().x, 0.0f, 1.0e-4f);

    EditorController editor(world.scene);
    ASSERT_EQ(NS::ApplyJsonFields(&world.camera->Vcam(),
                                  nlohmann::json{{"追従対象", nlohmann::json{{"ref", world.second->Id()}}}}),
              0u);
    editor.FinishFieldWrite(world.camera, NS::FieldType::ActorRef);
    EXPECT_NEAR(world.LookAfterUpdate().x, 10.0f, 1.0e-4f);
}

// 取り消しとやり直しが控えを当てた後も、控えの相手を追う
TEST(ThirdPersonFollow, FollowsTheNewTargetAfterASnapshotRewritesIt)
{
    FollowScene world;
    ASSERT_NE(world.camera, nullptr);
    EXPECT_NEAR(world.LookAfterUpdate().x, 0.0f, 1.0e-4f);

    std::optional<nlohmann::json> snapshot = NS::Ed::CaptureActor(world.scene.Actors(), world.camera->Id());
    ASSERT_TRUE(snapshot.has_value());
    NS::ActorJsonClassObjs(*snapshot)["Vcam"]["追従対象"] = nlohmann::json{{"ref", world.second->Id()}};
    // 作り直さずに同じアクターへ書く
    std::unique_ptr<NS::SceneActor> replaced;
    EXPECT_EQ(world.scene.ApplyFromJson(*snapshot, &replaced), world.camera);
    EXPECT_EQ(replaced, nullptr);
    EXPECT_NEAR(world.LookAfterUpdate().x, 10.0f, 1.0e-4f);
}
