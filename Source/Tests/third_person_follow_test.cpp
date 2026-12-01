#include "Editor/EditorController.h"
#include "Editor/EditorActors.h"
#include "Game/Camera/FollowCameraActor.h"
#include "Game/Camera/ThirdPersonFollow.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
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


namespace
{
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
            second->Transform().SetPosition({10.0f, 0.0f, 0.0f});
            nlohmann::json json = NS::MakeActorJson();
            NS::SetActorJsonId(json, 50);
            NS::SetActorJsonFile(json, "FollowCameraActor");
            NS::ActorJsonSubObjs(json)["Vcam"] = nlohmann::json{{"追従対象", nlohmann::json{{"ref", first->Id()}}}};
            camera = static_cast<GL::Level::FollowCameraActor*>(scene.SpawnFromJson(json));
        }

        // 固定フレームを進めてから、補間を終えた姿勢の注視点を返す
        NS::Vector3 LookAfterUpdate()
        {
            scene.GetCameraManager()->Update();
            return camera->Vcam().EvaluatePose(1.0f).target;
        }
    };

    // 更新のたびに +x へ 1 m 進み、進んだ事を保存する物
    class WalkingTargetActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(WalkingTargetActor, NS::SceneActor)

        void Bind(std::vector<std::string>& log) noexcept { m_log = &log; }

    protected:
        void OnFixedUpdate() override
        {
            NS_ASSERT(Game, m_log != nullptr, "WalkingTargetActor: 控える先が無い");
            m_log->push_back("target");
            Transform().SetPosition(Transform().Position() + NS::Vector3{1.0f, 0.0f, 0.0f});
            NS::SceneActor::OnFixedUpdate();
        }

    private:
        std::vector<std::string>* m_log = nullptr;
    };

    // ゲームの流れで、追われる物を +z へ 5 m 置き直すシーン
    class CourseMoverScene final : public NS::Scene
    {
    public:
        void MoveInSceneUpdate(NS::SceneActor* target, std::vector<std::string>& log)
        {
            NS_ASSERT(Game, target != nullptr, "CourseMoverScene: 置き直す物が無い");
            m_target = target;
            m_log = &log;
        }

    protected:
        void OnSceneUpdate() override
        {
            if (m_target == nullptr)
            {
                return;
            }
            m_log->push_back("course");
            m_target->Transform().SetPosition(m_target->Transform().Position() + NS::Vector3{0.0f, 0.0f, 5.0f});
        }

    private:
        NS::SceneActor* m_target = nullptr;
        std::vector<std::string>* m_log = nullptr;
    };

    class VcamOwnerActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_BEGIN(VcamOwnerActor, NS::SceneActor)
        NS_SUBOBJ(m_vcam, "Vcam")
        NS_REFLECT_END()

        void Follow(const WalkingTargetActor* target) { m_vcam->SetTarget(target, nullptr); }
        //! カメラが最後に追った時の注視点
        [[nodiscard]] NS::Vector3 Look() const noexcept { return m_vcam->Look(); }
        void OnEndPlay() override
        {
            NS::SceneActor::OnEndPlay();
            OwningScene()->GetCameraManager()->RemoveVirtualCamera(m_vcam.get());
        }

    protected:
        void OnInit() override
        {
            CreateSubObj(m_vcam);
            if (NS::Scene* scene = OwningScene())
            {
                scene->GetCameraManager()->AddVirtualCamera(m_vcam.get());
            }
        }

    private:
        std::unique_ptr<GL::Level::ThirdPersonFollow> m_vcam;
    };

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
}

NS_CLASS(FollowedProbeActor)
NS_CLASS(WalkingTargetActor)
NS_CLASS(VcamOwnerActor)

// カメラはアクター全部・物理・判定・OnSceneUpdate の後に追う
TEST(FollowCamera, ReadsTheTargetAfterTheActorsAndTheCourseMovedItInThatFrame)
{
    WalkingFollowScene world;
    ASSERT_NE(world.camera, nullptr);
    ASSERT_NE(world.target, nullptr);
    world.scene.MoveInSceneUpdate(world.target, world.log);

    world.scene.OnUpdate();

    EXPECT_EQ(world.log, (std::vector<std::string>{"target", "course"}));
    // カメラが先に追うと、進む前の x = 0・z = 0 を注視する
    EXPECT_NEAR(world.camera->Look().x, 1.0f, 1.0e-4f);
    EXPECT_NEAR(world.camera->Look().z, 5.0f, 1.0e-4f);
}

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
    EXPECT_NEAR(world.camera->Look().x, 3.0f, 1.0e-4f);
}

// インスペクタでフィールドを書いた後に通る経路で取得し直す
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

// 取り消しとやり直しが保存値を当てた後も、保存値の相手を追う
TEST(ThirdPersonFollow, FollowsTheNewTargetAfterASnapshotRewritesIt)
{
    FollowScene world;
    ASSERT_NE(world.camera, nullptr);
    EXPECT_NEAR(world.LookAfterUpdate().x, 0.0f, 1.0e-4f);

    std::optional<nlohmann::json> snapshot = NS::Ed::CaptureActor(world.scene.Actors(), world.camera->Id());
    ASSERT_TRUE(snapshot.has_value());
    NS::ActorJsonSubObjs(*snapshot)["Vcam"]["追従対象"] = nlohmann::json{{"ref", world.second->Id()}};
    std::unique_ptr<NS::SceneActor> replaced;
    EXPECT_EQ(world.scene.ApplyFromJson(*snapshot, &replaced), world.camera);
    EXPECT_EQ(replaced, nullptr);
    EXPECT_NEAR(world.LookAfterUpdate().x, 10.0f, 1.0e-4f);
}
