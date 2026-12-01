#include "Tests/TestScreenAction.h"
#include "Editor/EditorActors.h"
#include "Game/Player/PlayerAppearance.h"
#include "Game/Player/PlayerParams.h"
#include "Game/Player/States/BrakePlayerState.h"
#include "Game/Player/States/FallPlayerState.h"
#include "Game/Player/States/IdlePlayerState.h"
#include "Game/Player/States/WalkPlayerState.h"
#include "Game/Player/PlayerActor.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/SubObjs/CameraModifier.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/EffectObj.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "Game/Player/PlayerInput.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "Tests/TestActorFile.h"
#include "Tests/TestSceneSetup.h"
#include "Tests/TestViewCamera.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(std::is_base_of_v<NS::StateOf<GL::Player::IdlePlayerState, ::PlayerActor>, GL::Player::IdlePlayerState>);

namespace
{
    class ObservePlayerEffectsState final : public NS::StateOf<ObservePlayerEffectsState, ::PlayerActor>
    {
    public:
        void OnStep(::PlayerActor* player, float) override
        {
            NS_ASSERT(Game, player != nullptr, "状態の持ち主が無い");
            EXPECT_EQ(player->OwningScene()->GetSceneRenderer()->ActiveScreenFrames(), 2);
        }
    };

    // 入るとコルーチンを始め、次のフレームから毎フレーム自機を y = 1 へ書き戻す
    class WriteHeightEachFrameState final : public NS::StateOf<WriteHeightEachFrameState, ::PlayerActor>
    {
    public:
        void OnEnter(::PlayerActor* player) override
        {
            NS_ASSERT(Game, player != nullptr, "状態の持ち主が無い");
            StartCoroutine(Run(player));
        }
        void OnStep(::PlayerActor*, float) override {}

    private:
        NS::Coroutine Run(::PlayerActor* player)
        {
            while (true)
            {
                co_await NS::NextFrame{};
                player->Transform().SetPosition(NS::Vector3{0.0f, 1.0f, 0.0f});
            }
        }
    };

    class StayState final : public NS::StateOf<StayState, ::PlayerActor>
    {
    public:
        void OnStep(::PlayerActor*, float) override {}
    };

    // 自機の状態機械と同じく先頭をコルーチンの無い状態にして組み、書き戻しの状態へ入って 1 回書き戻したところまで進める
    void EnterWriteHeightState(PlayerActor* player)
    {
        NS_ASSERT(Game, player != nullptr, "EnterWriteHeightState: 渡したアクターが無い");
        player->States().Build<StayState, WriteHeightEachFrameState>(player);
        player->States().Step(0.0625f);
        (void)player->States().Change<WriteHeightEachFrameState>();
        player->States().Step(0.0625f);
        player->States().Step(0.0625f);
    }

    PlayerActor* PlaceSequencePlayer(NS::Scene& scene)
    {
        nlohmann::json doc = NS::MakeSceneJson();
        AddActorJson(doc, "PlayerActor", 1);
        scene.ResetFromJson(doc);
        return static_cast<PlayerActor*>(scene.Actors().FindByActorId(1));
    }

    // 上面が y = 0 の床の上 10 m の宙に居る自機を、落として着地させる
    PlayerActor* LandFromTheAir(NS::Scene& scene)
    {
        PlayerActor* player = PlaceSequencePlayer(scene);
        if (player == nullptr)
        {
            return nullptr;
        }
        AddTerrainBox(scene, NS::Vector3{0.0f, -0.5f, 0.0f}, 100.0f, 0.5f, 100.0f);
        player->Transform().SetPosition(NS::Vector3{0.0f, 10.0f, 0.0f});
        player->CharaCtrl().SetGrounded(false);
        for (int frame = 0; frame < 600 && !player->CharaCtrl().IsGrounded(); ++frame)
        {
            player->Update(false);
        }
        if (!player->CharaCtrl().IsGrounded())
        {
            return nullptr;
        }
        return player;
    }
}

TEST(PlayerStateSequence, LeavingAStateCannotResumeItsOldPositionWrite)
{
    NS::Scene scene;
    PlayerActor* player = PlaceSequencePlayer(scene);
    ASSERT_NE(player, nullptr);
    EnterWriteHeightState(player);
    ASSERT_FLOAT_EQ(player->Transform().Position().y, 1.0f);
    ASSERT_TRUE(player->States().Change<StayState>());
    player->Transform().SetPosition(NS::Vector3{0.0f, 3.0f, 0.0f});
    player->States().Step(0.0625f);
    EXPECT_FLOAT_EQ(player->Transform().Position().y, 3.0f);
}

TEST(PlayerStateSequence, LandingRestoresTheJump)
{
    {
        NS::Scene scene;
        PlayerActor* player = LandFromTheAir(scene);
        ASSERT_NE(player, nullptr);
        EXPECT_EQ(player->JumpsRemaining(), 1);
    }
    {
        NS::Scene scene;
        PlayerActor* player = LandFromTheAir(scene);
        ASSERT_NE(player, nullptr);
        player->CharaCtrl().SetGrounded(false);
        player->Input().SetJumpPressed();
        player->Jump(0.0f);
        EXPECT_GT(player->CharaCtrl().VerticalVelocity(), 0.0f);
    }
}

TEST(PlayerStateSequence, LandingAfterLeavingTheFloorStartsTheLandCue)
{
    NS::Scene scene;
    PlayerActor* player = LandFromTheAir(scene);
    ASSERT_NE(player, nullptr);
    const NS::ActorAction* actions = player->ActorActionSubObj();
    ASSERT_NE(actions, nullptr);
    ASSERT_FALSE(player->IsLandingCueAllowed());
    ASSERT_FALSE(actions->IsCuePlaying("Land"));

    player->Transform().SetPosition(NS::Vector3{0.0f, 2.0f, 0.0f});
    player->Update(false);
    ASSERT_FALSE(player->CharaCtrl().IsGrounded());
    EXPECT_TRUE(player->IsLandingCueAllowed());

    for (int frame = 0; frame < 600 && !player->CharaCtrl().IsGrounded(); ++frame)
    {
        player->Update(false);
    }
    ASSERT_TRUE(player->CharaCtrl().IsGrounded());
    EXPECT_TRUE(actions->IsCuePlaying("Land"));
}

namespace
{
    // 接地・スティックの右への倒し・奥への水平の速さを与えて、今の状態を 1 フレーム進める
    void StepGroundState(PlayerActor* player, bool grounded, float stickRight, float lateralSpeed)
    {
        NS_ASSERT(Game, player != nullptr, "StepGroundState: 渡したアクターが無い");
        player->CharaCtrl().SetGrounded(grounded);
        player->CharaCtrl().SetLateralVelocity(NS::Vector3{0.0f, 0.0f, lateralSpeed});
        player->Input().SetStick(stickRight, 0.0f);
        player->States().Step(NS::OS::FrameTimer::FixedDelta());
    }
}

// 立ちは、宙なら落下へ、接地して入力があるか水平に動いていれば歩きへ移る
TEST(PlayerStateSequence, IdleLeavesForFallOrWalk)
{
    {
        NS::Scene scene;
        PlayerActor* player = PlaceSequencePlayer(scene);
        ASSERT_NE(player, nullptr);
        StepGroundState(player, true, 0.0f, 0.0f);
        EXPECT_TRUE(player->States().IsCurrent<GL::Player::IdlePlayerState>());
        StepGroundState(player, true, 1.0f, 0.0f);
        EXPECT_TRUE(player->States().IsCurrent<GL::Player::WalkPlayerState>());
    }
    {
        NS::Scene scene;
        PlayerActor* player = PlaceSequencePlayer(scene);
        ASSERT_NE(player, nullptr);
        StepGroundState(player, true, 0.0f, 5.0f);
        EXPECT_TRUE(player->States().IsCurrent<GL::Player::WalkPlayerState>());
    }
    {
        NS::Scene scene;
        PlayerActor* player = PlaceSequencePlayer(scene);
        ASSERT_NE(player, nullptr);
        StepGroundState(player, false, 1.0f, 5.0f);
        EXPECT_TRUE(player->States().IsCurrent<GL::Player::FallPlayerState>());
    }
}

// 歩きは、宙なら落下へ、接地して入力が無く止まっていれば立ちへ移る
TEST(PlayerStateSequence, WalkLeavesForFallOrIdle)
{
    {
        NS::Scene scene;
        PlayerActor* player = PlaceSequencePlayer(scene);
        ASSERT_NE(player, nullptr);
        ASSERT_TRUE(player->States().Change<GL::Player::WalkPlayerState>());
        StepGroundState(player, true, 1.0f, 0.0f);
        EXPECT_TRUE(player->States().IsCurrent<GL::Player::WalkPlayerState>());
        StepGroundState(player, true, 0.0f, 5.0f);
        EXPECT_TRUE(player->States().IsCurrent<GL::Player::WalkPlayerState>());
        StepGroundState(player, true, 0.0f, 0.0f);
        EXPECT_TRUE(player->States().IsCurrent<GL::Player::IdlePlayerState>());
    }
    {
        NS::Scene scene;
        PlayerActor* player = PlaceSequencePlayer(scene);
        ASSERT_NE(player, nullptr);
        ASSERT_TRUE(player->States().Change<GL::Player::WalkPlayerState>());
        StepGroundState(player, false, 0.0f, 0.0f);
        EXPECT_TRUE(player->States().IsCurrent<GL::Player::FallPlayerState>());
    }
}

// ブレーキは、宙なら落下へ、接地して止まりきれば立ちへ移る
TEST(PlayerStateSequence, BrakeLeavesForFallOrIdle)
{
    {
        NS::Scene scene;
        PlayerActor* player = PlaceSequencePlayer(scene);
        ASSERT_NE(player, nullptr);
        ASSERT_TRUE(player->States().Change<GL::Player::BrakePlayerState>());
        StepGroundState(player, true, 0.0f, 0.0f);
        EXPECT_TRUE(player->States().IsCurrent<GL::Player::IdlePlayerState>());
    }
    {
        NS::Scene scene;
        PlayerActor* player = PlaceSequencePlayer(scene);
        ASSERT_NE(player, nullptr);
        ASSERT_TRUE(player->States().Change<GL::Player::BrakePlayerState>());
        StepGroundState(player, false, 0.0f, 0.0f);
        EXPECT_TRUE(player->States().IsCurrent<GL::Player::FallPlayerState>());
    }
}

TEST(PlayerStateSequence, OnlyActorUpdateAdvancesTheOwnedStateMachine)
{
    NS::Scene scene;
    PlayerActor* player = PlaceSequencePlayer(scene);
    ASSERT_NE(player, nullptr);
    player->CharaCtrl().SetGrounded(true);
    ASSERT_TRUE(player->States().IsCurrent<GL::Player::IdlePlayerState>());
    // 置いただけでは先頭の立ちへ入る予約のままで、入って 1 フレーム目を進めるのは自機の Update
    EXPECT_FALSE(player->States().IsFirstStep());
    player->CharaCtrl().SetGrounded(true);
    player->Update();
    EXPECT_TRUE(player->States().IsCurrent<GL::Player::IdlePlayerState>());
    EXPECT_EQ(player->States().StepCount(), 1u);
}

TEST(PlayerStateSequence, ScreenActionAdvancesOnTheFixedFrame)
{
    NS::Scene scene;
    PlayerActor* player = PlaceSequencePlayer(scene);
    ASSERT_NE(player, nullptr);
    ASSERT_TRUE(PlayTestFlash(*player, 1.0f, 3));
    ASSERT_EQ(scene.GetSceneRenderer()->ActiveScreenFrames(), 3);
    player->States().Build<ObservePlayerEffectsState>(player);
    // 白はアクターの PrepareRender の後に進む
    scene.OnUpdate();
    EXPECT_EQ(player->States().StepCount(), 1u);
    EXPECT_EQ(scene.GetSceneRenderer()->ActiveScreenFrames(), 2);
}

// 丸まるとルートが立ち姿の半長だけ下がり、立ち姿の下の球がそのまま玉になる
TEST(PlayerStateSequence, CurlingKeepsTheLowerSphereInPlace)
{
    NS::Scene scene;
    PlayerActor* player = PlaceSequencePlayer(scene);
    ASSERT_NE(player, nullptr);
    player->Transform().SetPosition(NS::Vector3{1.0f, 2.0f, 3.0f});
    ASSERT_FALSE(player->IsCurled());
    const float standingHalf = player->CharaCtrl().StandingHalfHeight();
    ASSERT_GT(standingHalf, 0.0f);
    const NS::Vector3 standingRoot = player->Transform().Position();
    const NS::Phys::Capsule standing = player->CharaCtrl().WorldCapsule();

    player->SetCurled(true);
    ASSERT_TRUE(player->IsCurled());
    const NS::Vector3 curledRoot = player->Transform().Position();
    const NS::Phys::Capsule curled = player->CharaCtrl().WorldCapsule();
    EXPECT_FLOAT_EQ(curledRoot.y, standingRoot.y - standingHalf);
    EXPECT_FLOAT_EQ(curledRoot.x, standingRoot.x);
    EXPECT_FLOAT_EQ(curledRoot.z, standingRoot.z);
    EXPECT_FLOAT_EQ(curled.center.y - curled.halfHeight, standing.center.y - standing.halfHeight);
    EXPECT_FLOAT_EQ(curled.radius, standing.radius);

    player->SetCurled(false);
    EXPECT_FLOAT_EQ(player->Transform().Position().y, standingRoot.y);
}

TEST(PlayerStateSequence, CurledAnswerShapeAndDrawnMeshAgree)
{
    NS::Scene scene;
    PlayerActor* player = PlaceSequencePlayer(scene);
    ASSERT_NE(player, nullptr);
    const NS::Model* model = player->ModelSubObj();
    ASSERT_NE(model, nullptr);
    const nlohmann::json looks = NS::SerializeSubObjFields(&player->Appearance());
    NS::Mesh* standingMesh = nullptr;
    NS::Mesh* ballMesh = nullptr;
    NS::LoadAssetField(standingMesh, looks["立ち姿のメッシュ"].get<std::string>());
    NS::LoadAssetField(ballMesh, looks["玉のメッシュ"].get<std::string>());
    ASSERT_NE(standingMesh, ballMesh);

    const auto expectAgree = [&](bool curled, const char* when) {
        EXPECT_EQ(player->IsCurled(), curled) << when;
        EXPECT_EQ(player->CharaCtrl().CapsuleHalfHeight() == 0.0f, curled) << when;
        const NS::Mesh* expected = standingMesh;
        if (curled)
        {
            expected = ballMesh;
        }
        EXPECT_EQ(model->GetMesh(), expected) << when;
    };

    expectAgree(false, "置いた直後");
    player->SetCurled(true);
    expectAgree(true, "丸まった直後");
    player->SetCurled(false);
    expectAgree(false, "解いた直後");
    player->SetCurled(true);
    player->ResetState();
    expectAgree(false, "やり直しの直後");
}

TEST(PlayerStateSequence, EndPlayCancelsTheStateCoroutineBeforePartsLeave)
{
    NS::Scene scene;
    PlayerActor* player = PlaceSequencePlayer(scene);
    ASSERT_NE(player, nullptr);
    EnterWriteHeightState(player);
    ASSERT_FLOAT_EQ(player->Transform().Position().y, 1.0f);
    player->OnEndPlay();
    player->Transform().SetPosition(NS::Vector3{0.0f, 3.0f, 0.0f});
    player->States().Step(0.0625f);
    EXPECT_FLOAT_EQ(player->Transform().Position().y, 3.0f);
}

TEST(PlayerStateSequence, TheBaseOwnsTheMachineFromInit)
{
    const std::unique_ptr<PlayerActor> playerOwned = NS::CreateActor<PlayerActor>();
    PlayerActor& player = *playerOwned;
    ASSERT_NE(player.GetStateMachine(), nullptr);
    EXPECT_EQ(player.GetStateMachine()->CurrentId(), NS::StateIdOf<GL::Player::IdlePlayerState>());
    EXPECT_TRUE(player.States().IsCurrent<GL::Player::IdlePlayerState>());
}
