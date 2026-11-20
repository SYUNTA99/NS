#include "Game/Level/CameraHitModifiers.h"
#include "Game/Level/ReboundActionItems.h"
#include "Game/Level/FollowCameraActor.h"
#include "Game/Player/PlayerParams.h"
#include "Game/PlayerActor.h"
#include "NSlib/CoreObject/ClassObjs/CameraModifier.h"
#include "NSlib/CoreObject/IGet/IGetCamera.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneCamera.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/Core/Windows/Clock.h"
#include "Tests/TestViewCamera.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <type_traits>

// 実カメラは遊びの向きを答えない。向きの口は IGetCamera の補助関数 1 本だけ
template <class T>
concept AnswersForwardHorizontal = requires(const T& camera) { camera.ForwardHorizontal(); };
static_assert(AnswersForwardHorizontal<NS::CameraManager>);
static_assert(!AnswersForwardHorizontal<NS::SceneCamera>);

TEST(CameraManager, SceneOwnsCameraWithoutActorHost)
{
    NS::Scene scene;
    ASSERT_NE(scene.MainCamera(), nullptr);
    EXPECT_EQ(scene.Actors().ActorCount(), 0u);
}

// 管理役はシーンのメンバー。シーンの歩を回すだけで仮想カメラを選び、ほかの呼び出しは要らない
TEST(CameraManager, SceneStepSelectsTheVirtualCamera)
{
    NS::Scene scene;
    ASSERT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{}), nullptr);
    NS::CameraManager* cameras = scene.GetCameraManager();
    ASSERT_NE(cameras, nullptr);
    ASSERT_EQ(cameras->ActiveVirtualCamera(), nullptr);

    scene.OnUpdate();

    EXPECT_NE(cameras->ActiveVirtualCamera(), nullptr);
}

// カメラの効果をモディファイアの積み重ねで掛けることと、カメラの窓口からの積み方を縛る

namespace
{
    // 割合が 0 なら +Z、1 なら +X 寄りを見る仮想カメラ。描画の割合が遊びの向きへ漏れると分かる
    class AlphaCamera final : public NS::VirtualCamera
    {
    public:
        [[nodiscard]] NS::CameraPose EvaluatePose(float alpha) const noexcept override
        {
            return MakePose(
                NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{10.0f * alpha, 0.0f, 0.0f}, NS::Vector3{0.0f, 1.0f, 0.0f});
        }
        NS_REFLECT_NONE(AlphaCamera, NS::VirtualCamera)
    };

    class AlphaCameraHostActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_BEGIN(AlphaCameraHostActor, NS::SceneActor)
        NS_CLASSOBJ(vcam, "Vcam")
        NS_REFLECT_END()

        std::unique_ptr<AlphaCamera> vcam;

        void OnEndPlay() override
        {
            NS::SceneActor::OnEndPlay();
            NS::EndVirtualCamera(this, vcam.get());
        }

    protected:
        void OnInit() override
        {
            CreateClassObj(vcam);
            NS::InitVirtualCamera(this, vcam.get());
        }
    };

    class OrderProbe final : public NS::CameraModifier
    {
    public:
        OrderProbe(int order, float shift) noexcept : m_order(order), m_shift(shift) {}
        [[nodiscard]] int Order() const noexcept override { return m_order; }
        void Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept override
        {
            (void)axes;
            // 掛ける順で結果が変わる式。先に x を 2 倍し、後で足すと順が分かる
            pose.position.x = pose.position.x * 2.0f + m_shift;
        }
        [[nodiscard]] bool IsFinished() const noexcept override { return false; }

    private:
        void Advance() noexcept override {}
        int m_order = 0;
        float m_shift = 0.0f;
    };

    // 寄りと傾きの項目。項目の既定の値は使わず、全部の欄に値を入れる。始めるまでのフレーム数は 0
    GL::Level::HitZoomRollInfo ZoomRollOf(float zoom, float rollDegrees, int returnFrames)
    {
        GL::Level::HitZoomRollInfo info;
        info.zoom = zoom;
        info.rollDegrees = rollDegrees;
        info.returnFrames = returnFrames;
        info.delayFrames = 0;
        return info;
    }
} // namespace

NS_CLASS(AlphaCameraHostActor)

TEST(CameraModifier, BrokenDescIsRejected)
{
    EXPECT_EQ(GL::Level::CameraZoomRollModifier::Create(ZoomRollOf(0.0f, 0.0f, 0), 0, 1.0f), nullptr);
    EXPECT_EQ(GL::Level::CameraZoomRollModifier::Create(ZoomRollOf(-1.0f, 0.0f, 0), 0, 1.0f), nullptr);
}

// 寄りの倍率が 1 未満なら、画角を広げて画面を引く
TEST(CameraModifier, ZoomBelowOneWidensTheView)
{
    std::unique_ptr<GL::Level::CameraZoomRollModifier> zoom = GL::Level::CameraZoomRollModifier::Create(ZoomRollOf(0.9f, 0.0f, 2), 4, 1.0f);
    ASSERT_NE(zoom, nullptr);
    NS::CameraPose pose{};
    const float before = pose.fovY.value;
    zoom->Modify(pose, NS::CameraAxes{});
    EXPECT_GT(pose.fovY.value, before);
}

TEST(CameraModifier, ZoomRollHoldsThenReturnsToIdentity)
{
    std::unique_ptr<GL::Level::CameraZoomRollModifier> zoom = GL::Level::CameraZoomRollModifier::Create(ZoomRollOf(1.2f, 3.0f, 2), 4, -1.0f);
    ASSERT_NE(zoom, nullptr);
    EXPECT_FLOAT_EQ(zoom->Current().zoom, 1.2f);
    // 向きの符号が傾きに掛かる
    EXPECT_FLOAT_EQ(zoom->Current().rollDegrees, -3.0f);
    for (int i = 0; i < 5; ++i)
    {
        zoom->Tick();
    }
    EXPECT_TRUE(zoom->IsFinished());
    EXPECT_FLOAT_EQ(zoom->Current().zoom, 1.0f);
    EXPECT_FLOAT_EQ(zoom->Current().rollDegrees, 0.0f);
}

TEST(CameraManager, SameKindReplacesAndClearRemovesAll)
{
    NS::CameraManager cameras;
    EXPECT_TRUE(cameras.AddModifier(GL::Level::CameraZoomRollModifier::Create(ZoomRollOf(1.2f, 0.0f, 0), 10, 1.0f)));
    EXPECT_TRUE(cameras.AddModifier(GL::Level::CameraZoomRollModifier::Create(ZoomRollOf(1.1f, 0.0f, 0), 3, 1.0f)));
    EXPECT_FLOAT_EQ(GL::Level::CurrentCameraZoomRoll(cameras).zoom, 1.1f);
    // 項目の既定の値は使わず、全部の欄に値を入れる
    GL::Level::HitCameraSinkInfo sink;
    sink.bottomPixels = 9.0f;
    sink.sinkFrames = 2;
    sink.tremblePixels = 0.0f;
    sink.trembleFrames = 0;
    sink.tremblePeriodFrames = 2;
    sink.overshootRatio = 0.5f;
    sink.bouncePeriodFrames = 8;
    sink.referenceHeightPixels = 1080.0f;
    sink.minScreenShare = 0.0f;
    ASSERT_TRUE(cameras.AddModifier(GL::Level::CameraSinkModifier::Create(sink, NS::Vector3{}, 4)));

    cameras.ClearModifiers();
    EXPECT_EQ(cameras.FindModifier<GL::Level::CameraZoomRollModifier>(), nullptr);
    EXPECT_EQ(cameras.FindModifier<GL::Level::CameraSinkModifier>(), nullptr);
    EXPECT_FLOAT_EQ(GL::Level::CurrentCameraZoomRoll(cameras).zoom, 1.0f);
}

TEST(CameraManager, FinishedModifiersAreRemovedOnTick)
{
    NS::CameraManager cameras;
    ASSERT_TRUE(cameras.AddModifier(GL::Level::CameraZoomRollModifier::Create(ZoomRollOf(1.1f, 0.0f, 0), 1, 1.0f)));
    cameras.OnTick(); // 積んだ直後は進めない
    EXPECT_NE(cameras.FindModifier<GL::Level::CameraZoomRollModifier>(), nullptr);
    cameras.OnTick();
    EXPECT_EQ(cameras.FindModifier<GL::Level::CameraZoomRollModifier>(), nullptr);
}

TEST(CameraManager, ModifiersApplyInOrder)
{
    // 仮想カメラは湧いた時にシーンの管理役へ入る。同じ管理役へ効果を積む
    NS::Scene scene;
    TestViewCamera* vcam = PlaceViewCamera(scene, NS::Vector3{1.0f, 0.0f, -5.0f}, NS::Vector3{1.0f, 0.0f, 0.0f});
    ASSERT_NE(vcam, nullptr);
    NS::CameraManager* cameras = scene.GetCameraManager();
    // 積んだ順と逆でも Order の小さい方が先に掛かる
    ASSERT_TRUE(cameras->AddModifier(std::make_unique<OrderProbe>(200, 1.0f)));
    ASSERT_TRUE(cameras->AddModifier(std::make_unique<OrderProbe>(100, 10.0f)));
    const std::optional<NS::CameraPose> pose = cameras->ComposePose(1.0f);
    ASSERT_TRUE(pose.has_value());
    // Order 100 (x*2+10) が先、200 (x*2+1) が後: (1*2+10)*2+1 = 25
    EXPECT_FLOAT_EQ(pose->position.x, 25.0f);
}

// 遊びの向きは仮想カメラから合成する。実カメラは描画の出力で、遊びは読まない
TEST(IGetCamera, ForwardFollowsTheVirtualCameraNotTheDrawnCamera)
{
    NS::Scene scene;
    ASSERT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{}), nullptr);
    scene.MainCamera()->SetPosition(NS::Vector3{});
    scene.MainCamera()->SetTarget(NS::Vector3{1.0f, 0.0f, 0.0f});
    NS::SceneActor* actor = SpawnFromActorFile<TestEmptyActor>(scene, "TestEmptyActor");
    ASSERT_NE(actor, nullptr);

    const NS::Vector3 forward = NS::CalcCameraForwardHorizontal(actor);

    EXPECT_FLOAT_EQ(forward.x, 0.0f);
    EXPECT_FLOAT_EQ(forward.z, 1.0f);
}

// 仮想カメラが無い時は管理役が無い時と同じ +Z。描いた実カメラの向きを拾わない
TEST(IGetCamera, ForwardWithoutAVirtualCameraIsPlusZ)
{
    NS::Scene scene;
    scene.MainCamera()->SetPosition(NS::Vector3{});
    scene.MainCamera()->SetTarget(NS::Vector3{1.0f, 0.0f, 0.0f});
    NS::SceneActor* actor = SpawnFromActorFile<TestEmptyActor>(scene, "TestEmptyActor");
    ASSERT_NE(actor, nullptr);

    const NS::Vector3 forward = NS::CalcCameraForwardHorizontal(actor);

    EXPECT_FLOAT_EQ(forward.x, 0.0f);
    EXPECT_FLOAT_EQ(forward.z, 1.0f);
}

// 描画が割合 0 で実カメラを書いても、遊びの向きはその歩のブレンドの値 (割合 1) のまま
TEST(CameraManager, ForwardIgnoresTheDrawAlphaDuringABlend)
{
    // 仮想カメラは湧いた時にシーンの管理役へ入る。管理役はシーンの実カメラへ書く
    NS::Scene scene;
    NS::CameraManager* cameras = scene.GetCameraManager();
    // 1 歩で半分まで進むブレンド
    cameras->SetBlendDuration(NS::OS::FrameTimer::FixedDelta() * 2.0f);
    ASSERT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{}), nullptr);
    cameras->OnTick();
    cameras->Evaluate(1.0f);
    AlphaCameraHostActor* to = SpawnFromActorFile<AlphaCameraHostActor>(scene, "AlphaCameraHostActor");
    ASSERT_NE(to, nullptr);
    to->vcam->SetVcamPriority(1);
    cameras->OnTick();
    cameras->Evaluate(0.0f);

    const std::optional<NS::CameraPose> view = cameras->ViewPose();
    ASSERT_TRUE(view.has_value());
    NS::Vector3 expected{};
    ASSERT_TRUE(NS::TryNormalizeHorizontal(view->target - view->position, expected));
    ASSERT_GT(expected.x, 0.1f);
    const NS::Vector3 forward = cameras->ForwardHorizontal();
    EXPECT_NEAR(forward.x, expected.x, 1e-5f);
    EXPECT_NEAR(forward.z, expected.z, 1e-5f);
}

// 効果は描く絵にだけ掛かる。揺れや傾きの間も、入力と狙いが読む向きは揺らさない
TEST(CameraManager, ForwardLeavesOutTheModifiers)
{
    // 仮想カメラは湧いた時にシーンの管理役へ入る。管理役はシーンの実カメラへ書く
    NS::Scene scene;
    ASSERT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{}), nullptr);
    NS::CameraManager* cameras = scene.GetCameraManager();
    // 位置の x を 0*2+10 = 10 へずらし、描く視線を斜めにする
    ASSERT_TRUE(cameras->AddModifier(std::make_unique<OrderProbe>(100, 10.0f)));
    cameras->Evaluate(1.0f);
    ASSERT_FLOAT_EQ(scene.MainCamera()->Position().x, 10.0f);

    const NS::Vector3 forward = cameras->ForwardHorizontal();

    EXPECT_FLOAT_EQ(forward.x, 0.0f);
    EXPECT_FLOAT_EQ(forward.z, 1.0f);
    const std::optional<NS::CameraPose> view = cameras->ViewPose();
    ASSERT_TRUE(view.has_value());
    EXPECT_FLOAT_EQ(view->position.x, 0.0f);
}

// 窓口の視点も効果の前。揺れの間も位置が揺れない
TEST(IGetCamera, ViewPoseLeavesOutTheShake)
{
    NS::Scene scene;
    ASSERT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{}), nullptr);
    NS::SceneActor* actor = SpawnFromActorFile<TestEmptyActor>(scene, "TestEmptyActor");
    ASSERT_NE(actor, nullptr);
    ASSERT_TRUE(NS::AddCameraModifier(actor, std::make_unique<OrderProbe>(100, 10.0f)));
    const std::optional<NS::CameraPose> drawn = scene.GetCameraManager()->ComposePose(1.0f);
    ASSERT_TRUE(drawn.has_value());
    ASSERT_NE(drawn->position.x, 0.0f);

    const std::optional<NS::CameraPose> view = NS::GetCameraViewPose(actor);

    ASSERT_TRUE(view.has_value());
    EXPECT_FLOAT_EQ(view->position.x, 0.0f);
    EXPECT_FLOAT_EQ(view->position.y, 0.0f);
    EXPECT_FLOAT_EQ(view->position.z, -5.0f);
}

TEST(IGetCamera, ActorReachesSceneCameraManager)
{
    NS::Scene scene;
    NS::SceneActor* actor = SpawnFromActorFile<TestEmptyActor>(scene, "TestEmptyActor");
    ASSERT_NE(actor, nullptr);
    EXPECT_EQ(actor->GetCameraManager(), scene.GetCameraManager());
    EXPECT_TRUE(GL::Level::StartCameraZoomRoll(actor, ZoomRollOf(1.1f, 0.0f, 0), NS::Vector3{1.0f, 0.0f, 0.0f}, 5));
    EXPECT_NE(scene.GetCameraManager()->FindModifier<GL::Level::CameraZoomRollModifier>(), nullptr);
    NS::StopCameraEffects(actor);
    EXPECT_EQ(scene.GetCameraManager()->FindModifier<GL::Level::CameraZoomRollModifier>(), nullptr);

    // シーンに居ない SceneActor は窓口が何もしない
    NS::SceneActor loose;
    EXPECT_EQ(loose.GetCameraManager(), nullptr);
    EXPECT_FALSE(GL::Level::StartCameraZoomRoll(&loose, ZoomRollOf(1.1f, 0.0f, 0), NS::Vector3{1.0f, 0.0f, 0.0f}, 5));
}

// 世界が回っている間は、描画の入口が管理役の姿勢を実カメラへ書く。描画先が無くても書く
TEST(SceneCameraOnRender, RunningWorldWritesTheFollowPoseOnRender)
{
    NS::Scene scene;
    GL::Level::FollowCameraActor* follow = SpawnFromActorFile<GL::Level::FollowCameraActor>(scene, "FollowCameraActor");
    ASSERT_NE(follow, nullptr);
    // 追う相手の居ない追従カメラは (0, 0, -5) から原点を見る
    const NS::CameraPose expected = follow->Vcam().EvaluatePose(1.0f);
    scene.MainCamera()->SetPosition(NS::Vector3{100.0f, 0.0f, 0.0f});
    ASSERT_NE(expected.position.x, 100.0f);

    scene.OnRender();

    EXPECT_FLOAT_EQ(scene.MainCamera()->Position().x, expected.position.x);
    EXPECT_FLOAT_EQ(scene.MainCamera()->Position().y, expected.position.y);
    EXPECT_FLOAT_EQ(scene.MainCamera()->Position().z, expected.position.z);
}

// 世界を止めた側が実カメラを書く。止めている間に管理役が書くと、エディタの視点を追従カメラが奪う
TEST(SceneCameraOnRender, StoppedWorldLeavesTheRealCameraToWhoeverStoppedIt)
{
    NS::Scene scene;
    ASSERT_NE(SpawnFromActorFile<GL::Level::FollowCameraActor>(scene, "FollowCameraActor"), nullptr);
    scene.SetSimulationEnabled(false);
    scene.MainCamera()->SetPosition(NS::Vector3{100.0f, 0.0f, 0.0f});

    scene.OnRender();

    EXPECT_FLOAT_EQ(scene.MainCamera()->Position().x, 100.0f);
    EXPECT_FLOAT_EQ(scene.MainCamera()->Position().y, 0.0f);
    EXPECT_FLOAT_EQ(scene.MainCamera()->Position().z, 0.0f);
}
