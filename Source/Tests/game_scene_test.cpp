#include "Editor/EditorActors.h"
#include "Game/Stage/DeathZoneActor.h"
#include "Game/Camera/FollowCameraActor.h"
#include "Game/Scene/GameScene.h"
#include "Game/Stage/GoalActor.h"
#include "Game/Camera/ThirdPersonFollow.h"
#include "Game/Player/PlayerActor.h"
#include "NSlib/Audio/AudioDevice.h"
#include "NSlib/Audio/SoundSystem.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "Game/Player/PlayerInput.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/Scene/SceneManager.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/Core/Windows/Keyboard.h"
#include "NSlib/Core/Windows/Mouse.h"
#include "TestLogCapture.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <optional>

// 落下死とゴールがメッセージで伝わり、GameScene がコースの流れを進めることを縛る

namespace
{
    struct MouseLeftPress
    {
        MouseLeftPress() noexcept { NS::OS::Input::Get().Mouse().OnButtonDown(NS::OS::MouseButton::Left); }
        ~MouseLeftPress() noexcept { NS::OS::Input::Get().Mouse().ClearState(); }
        MouseLeftPress(const MouseLeftPress&) = delete;
        MouseLeftPress& operator=(const MouseLeftPress&) = delete;
    };

    struct KeyPress
    {
        explicit KeyPress(NS::OS::Key key) noexcept { NS::OS::Input::Get().Keyboard().OnKeyDown(key); }
        ~KeyPress() noexcept { NS::OS::Input::Get().Keyboard().ClearState(); }
        KeyPress(const KeyPress&) = delete;
        KeyPress& operator=(const KeyPress&) = delete;
    };

    // 本番と同じく、機器を読む PlayerActor の Update を 1 フレーム回す
    void StepPlayer(PlayerActor* player)
    {
        NS_ASSERT(Game, player != nullptr, "StepPlayer: 渡したアクターか部品が無い");
        player->Update();
    }

    nlohmann::json CourseWithPlayer()
    {
        nlohmann::json doc = NS::MakeSceneJson();
        nlohmann::json player = NS::Ed::MakePrototypeJson<PlayerActor>();
        NS::Ed::SetActorJsonPosition(player, NS::Vector3{0.0f, 2.0f, 0.0f});
        NS::SceneJsonActors(doc).push_back(std::move(player));
        nlohmann::json zone = NS::Ed::MakePrototypeJson<DeathZoneActor>();
        NS::Ed::SetActorJsonPosition(zone, NS::Vector3{0.0f, -55.0f, 0.0f});
        NS::SceneJsonActors(doc).push_back(std::move(zone));
        NS::EnsureUniqueActorIds(doc);
        return doc;
    }

    // doc に置いた自機の位置
    NS::Vector3 SpawnOf(const nlohmann::json& doc)
    {
        for (const nlohmann::json& actor : NS::SceneJsonActors(doc))
        {
            if (NS::ActorFileLibrary::Get().ClassNameOf(NS::ActorJsonFile(actor)) ==
                PlayerActor::StaticReflection()->typeName)
            {
                return NS::Ed::ActorJsonPosition(actor);
            }
        }
        ADD_FAILURE() << "自機が置かれていない";
        return NS::Vector3{};
    }

    nlohmann::json CourseWithPlayerOnGoal()
    {
        nlohmann::json doc = CourseWithPlayer();
        nlohmann::json goal = NS::Ed::MakePrototypeJson<GoalActor>();
        NS::Ed::SetActorJsonPosition(goal, SpawnOf(doc));
        NS::SceneJsonActors(doc).push_back(std::move(goal));
        NS::EnsureUniqueActorIds(doc);
        return doc;
    }
}

TEST(GameScene, ClearSequenceUsesTheSceneFadeAndUnlocksInput)
{
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    const PlayerInput* input = &player->Input();
    const float duration = NS::OS::FrameTimer::FixedDelta() * 2.0f;
    ASSERT_TRUE(scene.NotifyGoal(duration, duration, "result"));

    scene.OnUpdate();
    ASSERT_TRUE(scene.IsClearing());
    EXPECT_TRUE(input->IsLocked());
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.5f);
    scene.OnUpdate();
    EXPECT_TRUE(scene.Fade().IsBlack());
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.5f);
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.0f);
    scene.OnUpdate();
    EXPECT_FALSE(scene.IsClearing());
    EXPECT_FALSE(input->IsLocked());
}

TEST(GameScene, GoalIsAcceptedOnlyOnTheFirstTouch)
{
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    const float duration = NS::OS::FrameTimer::FixedDelta() * 2.0f;

    EXPECT_TRUE(scene.NotifyGoal(duration, duration, "result"));
    EXPECT_FALSE(scene.NotifyGoal(duration, duration, "result"));
    scene.OnUpdate();
    ASSERT_TRUE(scene.IsClearing());
    EXPECT_FALSE(scene.NotifyGoal(duration, duration, "result"));
}

TEST(GameScene, RestartDoesNotStartTheMusicAgain)
{
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    EXPECT_FALSE(scene.Music().IsStarted());

    scene.StartPlay();
    ASSERT_TRUE(scene.Music().IsStarted());
    scene.RestartCourse();
    EXPECT_TRUE(scene.Music().IsStarted());

    // 組み直しでプレイを終えると止まり、次のプレイでまた始める
    scene.ResetFromJson(CourseWithPlayer());
    EXPECT_FALSE(scene.Music().IsStarted());
    scene.StartPlay();
    EXPECT_TRUE(scene.Music().IsStarted());
}

// 曲の名前が空のシーンは、音の装置があっても曲を読まない
TEST(GameScene, StartPlayOfAnEmptySceneReadsNoMusic)
{
    NS::Audio::AudioDevice device(false);
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    assets.SetAudioDevice(&device);
    const NS::AssetManagerScope scope{assets};
    NS::SceneManager scenes;
    scenes.SetAudioDevice(&device);
    const TestLogCapture log;

    NS::Scene& scene = scenes.LoadEmptyScene<GameScene>();

    ASSERT_NE(scene.GetAudioDevice(), nullptr);
    ASSERT_NE(scene.Environment().music, nullptr);
    EXPECT_TRUE(scene.Environment().music->Path().empty());
    EXPECT_FALSE(scene.Environment().music->IsValid());
    EXPECT_EQ(log.ErrorCount(), 0);
    EXPECT_EQ(log.WarningCount(), 0);
}

// 当たりのプレビュー用シーンは音の装置を受け取らないので、曲があっても曲を鳴らさない
TEST(GameScene, StartPlayWithoutAnAudioDeviceReadsNoMusic)
{
    NS::Audio::AudioDevice device(false);
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    assets.SetAudioDevice(&device);
    const NS::AssetManagerScope scope{assets};
    nlohmann::json doc = CourseWithPlayer();
    NS::SceneEnvironment environment = NS::ReadSceneEnvironment(doc);
    environment.music = assets.LoadSound("Assets/Sounds/bgm_course.wav");
    NS::WriteSceneEnvironment(doc, environment);
    GameScene scene;
    scene.ResetFromJson(doc);
    ASSERT_NE(scene.Environment().music, nullptr);
    ASSERT_EQ(scene.Environment().music->Path(), "Assets/Sounds/bgm_course.wav");
    const TestLogCapture log;

    scene.StartPlay();

    EXPECT_EQ(log.ErrorCount(), 0);
    EXPECT_EQ(log.WarningCount(), 0);
}

// 止めた瞬間の向きを持ち続けると、暗転の間もゴールで倒していた向きへ歩き続ける
TEST(GameScene, ClearLockNeutralizesTheMoveInput)
{
    const nlohmann::json doc = CourseWithPlayerOnGoal();
    GameScene scene;
    scene.ResetFromJson(doc);
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);

    player->Input().SetStick(1.0f, 0.0f);
    for (int i = 0; i < 5; ++i)
    {
        player->Update(false);
    }
    const float lockedSpeed = player->CharaCtrl().LateralVelocity().Length();
    ASSERT_GT(lockedSpeed, 0.0f);

    player->Transform().SetPosition(SpawnOf(doc));
    scene.OnUpdate();
    ASSERT_TRUE(scene.IsClearing());

    for (int i = 0; i < 10; ++i)
    {
        StepPlayer(player);
    }
    EXPECT_FLOAT_EQ(player->Input().DesiredDirection().Length(), 0.0f);
    EXPECT_FLOAT_EQ(player->Input().DesiredSpeedScale(), 0.0f);
    // 床の無い空中では手を放しても横は減らないので、加速し続けないことを見る
    EXPECT_LE(player->CharaCtrl().LateralVelocity().Length(), lockedSpeed);
}

// 自機でないアクターが止め始めたヒットストップも、やり直しで解く
TEST(GameScene, RestartReleasesAHoldStartedByAnotherActor)
{
    nlohmann::json doc = CourseWithPlayer();
    nlohmann::json goal = NS::MakeActorJson();
    NS::SetActorJsonFile(goal, "GoalActor");
    NS::Ed::SetActorJsonPosition(goal, NS::Vector3{50.0f, 1.0f, 0.0f});
    NS::SceneJsonActors(doc).push_back(std::move(goal));
    NS::EnsureUniqueActorIds(doc);

    GameScene scene;
    scene.ResetFromJson(doc);
    scene.StartPlay();
    NS::SceneActor* placed = nullptr;
    for (NS::SceneActor* actor : scene.Actors())
    {
        if (std::string_view{actor->ClassName()} == "GoalActor")
        {
            placed = actor;
        }
    }
    ASSERT_NE(placed, nullptr);
    scene.RequestStopScene(placed, 30);
    scene.OnUpdate();
    ASSERT_TRUE(scene.IsSceneStopped());

    scene.RestartCourse();
    EXPECT_FALSE(scene.IsSceneStopped());
}

// リスポーンは自機を出し直さないので、自機が始めたシーン停止は解かない
TEST(GameScene, RespawnKeepsAHoldStartedByThePlayer)
{
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    NS::SceneActor* player = nullptr;
    for (NS::SceneActor* actor : scene.Actors())
    {
        if (std::string_view{actor->ClassName()} == "PlayerActor")
        {
            player = actor;
        }
    }
    ASSERT_NE(player, nullptr);
    scene.RequestStopScene(player, 30);
    scene.OnUpdate();
    ASSERT_TRUE(scene.IsSceneStopped());

    scene.RespawnActors();
    EXPECT_TRUE(scene.IsSceneStopped());
}

// 同じフレームに自機が頼んで、まだ効いていない止めも、リスポーンで解かない
TEST(GameScene, RespawnKeepsAHoldThePlayerRequestedInTheSameStep)
{
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    scene.RequestStopScene(player, 30);
    ASSERT_FALSE(scene.IsSceneStopped());

    scene.RespawnActors();
    scene.OnUpdate();

    EXPECT_TRUE(scene.IsSceneStopped());
}

TEST(GameScene, RespawnDropsAHoldAnotherActorRequestedInTheSameStep)
{
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    const NS::SceneActor* other = nullptr;
    for (const NS::SceneActor* actor : scene.Actors())
    {
        if (std::string_view{actor->ClassName()} != "PlayerActor")
        {
            other = actor;
        }
    }
    ASSERT_NE(other, nullptr);
    scene.RequestStopScene(other, 30);

    scene.RespawnActors();
    scene.OnUpdate();

    EXPECT_FALSE(scene.IsSceneStopped());
}

// 組み直さずに始めるエディタのプレイでも、仮想カメラは今の初期の向きから始まる
TEST(GameScene, StartPlayPutsTheFollowCameraAtTheCurrentInitialPose)
{
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    FollowCameraActor* follow = SpawnFromActorFile<FollowCameraActor>(scene, "FollowCameraActor");
    ASSERT_NE(follow, nullptr);
    ASSERT_EQ(NS::ApplyJsonFields(&follow->Vcam(), nlohmann::json{{"初期ヨー", 1.0f}}), 0u);
    ASSERT_FLOAT_EQ(follow->Vcam().InitialYaw(), 1.0f);
    ASSERT_NE(follow->Vcam().Yaw(), 1.0f);

    scene.StartPlay();

    EXPECT_FLOAT_EQ(follow->Vcam().Yaw(), 1.0f);
}

TEST(GameScene, StartPlayStartsThePlayerAtRestFromThePlacedPose)
{
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    const NS::Vector3 placedAt{5.0f, 5.0f, 5.0f};
    player->Transform().SetPosition(placedAt);
    player->CharaCtrl().SetVelocity(NS::Vector3{2.0f, 4.0f, 3.0f});

    scene.StartPlay();

    // 自機は呼んだ時の姿から、やり直しと同じく速さ 0 で始まる
    EXPECT_FLOAT_EQ(player->CharaCtrl().Velocity().x, 0.0f);
    EXPECT_FLOAT_EQ(player->CharaCtrl().Velocity().y, 0.0f);
    EXPECT_FLOAT_EQ(player->CharaCtrl().Velocity().z, 0.0f);
    EXPECT_FLOAT_EQ(player->Transform().Position().x, placedAt.x);
    EXPECT_FLOAT_EQ(player->Transform().Position().y, placedAt.y);
    EXPECT_FLOAT_EQ(player->Transform().Position().z, placedAt.z);
}

// 位置から鳴らす音を聞く点は、フレームごとに自機の位置になる
TEST(GameScene, AStepPutsTheSoundListenerOnThePlayer)
{
    NS::Audio::AudioDevice device(false);
    nlohmann::json doc = CourseWithPlayer();
    NS::SceneEnvironment environment = NS::ReadSceneEnvironment(doc);
    environment.soundFullVolumeDistance = 25.0f;
    NS::WriteSceneEnvironment(doc, environment);
    GameScene scene;
    scene.SetAudioDevice(&device);
    scene.ResetFromJson(doc);
    NS::Audio::SoundSystem* sounds = scene.GetSoundSystem();
    ASSERT_NE(sounds, nullptr);
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    ASSERT_NE(sounds->Listener().position.y, player->Transform().Position().y);

    scene.StartPlay();
    EXPECT_FLOAT_EQ(sounds->FullVolumeDistance(), 25.0f);
    player->Transform().SetPosition(NS::Vector3{7.0f, 9.0f, 3.0f});
    ASSERT_NE(sounds->Listener().position.x, player->Transform().Position().x);
    scene.OnUpdate();

    EXPECT_FLOAT_EQ(sounds->Listener().position.x, player->Transform().Position().x);
    EXPECT_FLOAT_EQ(sounds->Listener().position.y, player->Transform().Position().y);
    EXPECT_FLOAT_EQ(sounds->Listener().position.z, player->Transform().Position().z);
}

// 0 以下の届く距離を書いたシーンは、既定の距離で読む
TEST(GameScene, ASoundDistanceThatIsNotPositiveReadsAsTheDefault)
{
    nlohmann::json doc = NS::MakeSceneJson();
    NS::SceneEnvironment environment;
    const float standard = environment.soundFullVolumeDistance;
    environment.soundFullVolumeDistance = 0.0f;
    NS::WriteSceneEnvironment(doc, environment);
    EXPECT_FLOAT_EQ(NS::ReadSceneEnvironment(doc).soundFullVolumeDistance, standard);

    environment.soundFullVolumeDistance = -3.0f;
    NS::WriteSceneEnvironment(doc, environment);
    EXPECT_FLOAT_EQ(NS::ReadSceneEnvironment(doc).soundFullVolumeDistance, standard);
}

// 以下は知らせをフレームの中で届かせ、そのフレームが終わった後のアクターの姿を見る

TEST(GameScene, DeathInAStepRestartsTheCourseBeforeTheNextStep)
{
    const nlohmann::json doc = CourseWithPlayer();
    GameScene scene;
    scene.ResetFromJson(doc);
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    player->Transform().SetPosition(NS::Vector3{0.0f, -52.0f, 0.0f});

    scene.OnUpdate();

    EXPECT_FALSE(player->IsDead());
    const NS::Vector3 spawn = SpawnOf(doc);
    EXPECT_FLOAT_EQ(player->Transform().Position().x, spawn.x);
    EXPECT_FLOAT_EQ(player->Transform().Position().y, spawn.y);
    EXPECT_FLOAT_EQ(player->Transform().Position().z, spawn.z);
    EXPECT_FALSE(scene.IsClearing());
}

// やり直すまでのフレーム数を持つ範囲で死ぬと、その間は消えたままその場に残り、過ぎたフレームでやり直す
TEST(GameScene, DeathZoneWithARestartDelayRestartsAfterThoseFrames)
{
    nlohmann::json doc = CourseWithPlayer();
    for (nlohmann::json& actor : NS::SceneJsonActors(doc))
    {
        if (NS::ActorJsonFile(actor) == "DeathZoneActor")
        {
            NS::ActorJsonSubObjs(actor)["Params"]["やり直すまでのフレーム数"] = 2;
        }
    }
    GameScene scene;
    scene.ResetFromJson(doc);
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    player->Transform().SetPosition(NS::Vector3{0.0f, -52.0f, 0.0f});

    scene.OnUpdate();
    EXPECT_TRUE(player->IsDead());
    EXPECT_LT(player->Transform().Position().y, -50.0f);
    scene.OnUpdate();
    EXPECT_TRUE(player->IsDead());

    scene.OnUpdate();
    EXPECT_FALSE(player->IsDead());
    EXPECT_FLOAT_EQ(player->Transform().Position().y, SpawnOf(doc).y);
}

TEST(GameScene, RespawnButtonInAStepLeavesThePlayerWhereItIs)
{
    const nlohmann::json doc = CourseWithPlayer();
    GameScene scene;
    scene.ResetFromJson(doc);
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    const NS::Vector3 spawn = SpawnOf(doc);
    const NS::Vector3 movedTo{spawn.x + 3.0f, spawn.y, spawn.z + 3.0f};
    player->Transform().SetPosition(movedTo);

    {
        const KeyPress press{NS::OS::Key::R};
        scene.OnUpdate();
    }

    // 縦は重力で動くので横だけを見る
    EXPECT_FLOAT_EQ(player->Transform().Position().x, movedTo.x);
    EXPECT_FLOAT_EQ(player->Transform().Position().z, movedTo.z);
    EXPECT_FALSE(scene.IsClearing());
}

TEST(GameScene, GoalInAStepStartsTheClearAndRestartsBehindTheBlack)
{
    const nlohmann::json doc = CourseWithPlayerOnGoal();
    GameScene scene;
    scene.ResetFromJson(doc);
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);

    scene.OnUpdate();

    // クリアの流れは始まったが、やり直しは暗転しきるまで待つ
    ASSERT_TRUE(scene.IsClearing());
    EXPECT_TRUE(scene.Fade().IsFading());
    EXPECT_TRUE(player->Input().IsLocked());
    const NS::Vector3 spawn = SpawnOf(doc);
    EXPECT_FLOAT_EQ(player->Transform().Position().x, spawn.x);
    EXPECT_FLOAT_EQ(player->Transform().Position().z, spawn.z);

    for (int i = 0; i < 600 && scene.IsClearing(); ++i)
    {
        scene.OnUpdate();
    }
    EXPECT_FALSE(scene.IsClearing());
    EXPECT_FALSE(player->Input().IsLocked());
}

// エディタは同じシーンのオブジェクトでプレイを何度も始め、その間に ResetFromJson で組み直す
TEST(GameScene, RebuildingTheWorldDropsNoticesOfThePlay)
{
    const nlohmann::json doc = CourseWithPlayer();
    GameScene scene;
    scene.ResetFromJson(doc);
    scene.StartPlay();
    const float duration = NS::OS::FrameTimer::FixedDelta() * 2.0f;
    scene.NotifyPlayerDead(0);
    scene.RequestRespawnActors();
    ASSERT_TRUE(scene.NotifyGoal(duration, duration, "result"));

    scene.ResetFromJson(doc);
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    const NS::Vector3 spawn = SpawnOf(doc);
    const NS::Vector3 movedTo{spawn.x + 3.0f, spawn.y, spawn.z + 3.0f};
    player->Transform().SetPosition(movedTo);

    scene.OnUpdate();

    EXPECT_FALSE(scene.IsClearing());
    EXPECT_FALSE(scene.Fade().IsFading());
    EXPECT_FLOAT_EQ(player->Transform().Position().x, movedTo.x);
    EXPECT_FLOAT_EQ(player->Transform().Position().z, movedTo.z);
}

TEST(GameScene, RebuildingTheWorldEndsTheClearOfThePlay)
{
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayerOnGoal());
    scene.StartPlay();
    scene.OnUpdate();
    ASSERT_TRUE(scene.IsClearing());

    scene.ResetFromJson(CourseWithPlayerOnGoal());

    EXPECT_FALSE(scene.IsClearing());
    EXPECT_FALSE(scene.Fade().IsFading());
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    EXPECT_FALSE(player->Input().IsLocked());
}
