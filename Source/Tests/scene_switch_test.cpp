#include "Editor/EditorActors.h"
#include "Game/Game.h"
#include "Game/Player/PlayerActor.h"
#include "Game/Player/PlayerInput.h"
#include "Game/Scene/CourseRecord.h"
#include "Game/Scene/GameScene.h"
#include "Game/Screen/TitleMenuActor.h"
#include "Game/Stage/DeathZoneActor.h"
#include "Game/Stage/GoalActor.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"
#include "NSlib/Gfx/D3DShader.h"
#include "NSlib/Gfx/Render/ScreenFade.h"
#include "TestLogCapture.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

// シーンの切り替えの予約・コースの記録・切り替えた後の明けを縛る

namespace
{
    // Game の構築子はシェーダーの include の探し先を Game の物に変えるので、壊す時に既定の空へ戻す
    class ScopedGame
    {
    public:
        explicit ScopedGame(Game::StartScene startScene) : m_game(std::string_view{}, startScene) {}
        ~ScopedGame() { NS::Gfx::SetShaderIncludeDirectories({}); }

        ScopedGame(const ScopedGame&) = delete;
        ScopedGame& operator=(const ScopedGame&) = delete;

        [[nodiscard]] Game& Get() noexcept { return m_game; }

    private:
        Game m_game;
    };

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

    nlohmann::json SceneWithActor(nlohmann::json prototype)
    {
        nlohmann::json doc = NS::MakeSceneJson();
        NS::SceneJsonActors(doc).push_back(std::move(prototype));
        NS::EnsureUniqueActorIds(doc);
        return doc;
    }

    // Game に予約が入ったフレームまで進める。入らなければ false
    bool StepUntilRequested(GameScene& scene, const Game& game)
    {
        for (int i = 0; i < 600; ++i)
        {
            scene.OnUpdate();
            if (game.RequestedScene().has_value())
            {
                return true;
            }
        }
        return false;
    }

    float Step() { return NS::OS::FrameTimer::FixedDelta(); }
}

// R-4: エディタが作る Game は予約を受けず、WARNING を出す
TEST(SceneSwitch, EditorGameRefusesTheRequestWithAWarning)
{
    ScopedGame scoped{Game::StartScene::Empty};
    const TestLogCapture log;

    EXPECT_FALSE(scoped.Get().CanRequestScene());
    EXPECT_FALSE(scoped.Get().RequestScene("result", 0.0f));

    EXPECT_FALSE(scoped.Get().RequestedScene().has_value());
    EXPECT_EQ(log.WarningCount(), 1);
    EXPECT_EQ(log.ErrorCount(), 0);
}

// R-3: 予約はその場で読まず、Game の更新の終わりに読む。読めない名前は ERROR を出して今のシーンのまま
TEST(SceneSwitch, RequestIsLoadedAfterTheSceneUpdateAndAMissingSceneKeepsTheCurrentOne)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    const TestLogCapture log;

    ASSERT_TRUE(game.CanRequestScene());
    ASSERT_TRUE(game.RequestScene("scene_switch_test_missing", 0.0f));
    ASSERT_TRUE(game.RequestedScene().has_value());
    EXPECT_EQ(*game.RequestedScene(), "scene_switch_test_missing");
    EXPECT_EQ(log.ErrorCount(), 0);

    game.OnUpdate();

    EXPECT_FALSE(game.RequestedScene().has_value());
    EXPECT_EQ(game.CurrentScene(), nullptr);
    EXPECT_GE(log.ErrorCount(), 1);
}

// R-3: 名前が空の予約は受けない
TEST(SceneSwitch, EmptyNameIsRefused)
{
    ScopedGame scoped{Game::StartScene::Load};
    const TestLogCapture log;

    EXPECT_FALSE(scoped.Get().RequestScene("", 0.0f));
    EXPECT_FALSE(scoped.Get().RequestedScene().has_value());
    EXPECT_EQ(log.WarningCount(), 1);
}

// R-3: 読めるシーンの名前を頼むと、Game の更新の後に GameScene が立つ
TEST(SceneSwitch, RequestedSceneBecomesTheCurrentGameScene)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    ASSERT_TRUE(game.RequestScene("new_scene", 0.0f));
    EXPECT_EQ(game.CurrentScene(), nullptr);

    game.OnUpdate();

    EXPECT_NE(NS::SceneCast<GameScene>(game.CurrentScene()), nullptr);
    EXPECT_FALSE(game.RequestedScene().has_value());
}

TEST(SceneSwitch, LastRecordKeepsTheWrittenValues)
{
    ScopedGame scoped{Game::StartScene::Load};
    scoped.Get().SetLastRecord(CourseRecord{12.5f, 3});

    EXPECT_FLOAT_EQ(scoped.Get().LastRecord().seconds, 12.5f);
    EXPECT_EQ(scoped.Get().LastRecord().misses, 3);
}

// R-5: 普段のフレームだけ固定フレームの秒を足し、シーンの停止中と一時停止中は足さない
TEST(SceneSwitch, CourseTimeCountsOnlyTheFramesTheWorldMoves)
{
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    EXPECT_FLOAT_EQ(scene.CurrentRecord().seconds, 0.0f);

    scene.OnUpdate();
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.CurrentRecord().seconds, Step() * 2.0f);

    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    scene.RequestStopScene(player, 3);
    scene.OnUpdate();
    scene.OnUpdate();
    ASSERT_TRUE(scene.IsSceneStopped());
    EXPECT_FLOAT_EQ(scene.CurrentRecord().seconds, Step() * 2.0f);
    scene.CancelStopScene();

    scene.SetSimulationPaused(true);
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.CurrentRecord().seconds, Step() * 2.0f);
    scene.SetSimulationPaused(false);

    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.CurrentRecord().seconds, Step() * 3.0f);
}

// R-5: 自機のいないシーン (タイトル・リザルト) は時間を数えない
TEST(SceneSwitch, SceneWithoutAPlayerDoesNotCountTime)
{
    GameScene scene;
    scene.ResetFromJson(NS::MakeSceneJson());
    scene.StartPlay();

    scene.OnUpdate();

    EXPECT_FLOAT_EQ(scene.CurrentRecord().seconds, 0.0f);
}

// R-5: ミスは倒れた知らせ 1 回につき 1 足し、やり直しでは戻さず、プレイの始まりで 0 に戻す
TEST(SceneSwitch, MissesCountEachDeathAndResetOnlyAtTheStartOfPlay)
{
    const nlohmann::json doc = CourseWithPlayer();
    GameScene scene;
    scene.ResetFromJson(doc);
    scene.StartPlay();

    scene.NotifyPlayerDead(0);
    scene.NotifyPlayerDead(0);
    EXPECT_EQ(scene.CurrentRecord().misses, 1);
    scene.OnUpdate();
    scene.NotifyPlayerDead(0);
    scene.OnUpdate();
    EXPECT_EQ(scene.CurrentRecord().misses, 2);

    scene.RestartCourse();
    EXPECT_EQ(scene.CurrentRecord().misses, 2);
    EXPECT_GT(scene.CurrentRecord().seconds, 0.0f);

    scene.ResetFromJson(doc);
    scene.StartPlay();
    EXPECT_EQ(scene.CurrentRecord().misses, 0);
    EXPECT_FLOAT_EQ(scene.CurrentRecord().seconds, 0.0f);
}

// R-5: ゴールの暗転が黒になったら記録を Game へ書き、リザルトのシーンを頼む。暗転の間は時間を数えない
TEST(SceneSwitch, GoalWritesTheRecordAndRequestsTheResultSceneWhenBlack)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    scene.NotifyPlayerDead(0);
    scene.OnUpdate();
    const float secondsAtGoal = scene.CurrentRecord().seconds;
    ASSERT_GT(secondsAtGoal, 0.0f);
    const float duration = Step() * 2.0f;
    ASSERT_TRUE(scene.NotifyGoal(duration, duration, "result"));

    ASSERT_TRUE(StepUntilRequested(scene, game));

    // 頼んだフレームの中では、今のシーンが生きて黒のまま入力を止めている
    ASSERT_TRUE(game.RequestedScene().has_value());
    EXPECT_EQ(*game.RequestedScene(), "result");
    EXPECT_TRUE(scene.IsClearing());
    EXPECT_TRUE(scene.Fade().IsBlack());
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    EXPECT_TRUE(player->Input().IsLocked());
    EXPECT_FLOAT_EQ(game.LastRecord().seconds, secondsAtGoal);
    EXPECT_EQ(game.LastRecord().misses, 1);
}

// R-5: 頼んだシーンが読めず今のシーンが残った時は、やり直して明ける
TEST(SceneSwitch, ClearFallsBackToRestartWhenTheRequestedSceneDidNotLoad)
{
    ScopedGame scoped{Game::StartScene::Load};
    const TestLogCapture log;
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    const float duration = Step() * 2.0f;
    ASSERT_TRUE(scene.NotifyGoal(duration, duration, "scene_switch_test_missing"));
    ASSERT_TRUE(StepUntilRequested(scene, scoped.Get()));

    // Game の更新が読めずに予約を捨てた後も、このシーンが更新される
    scoped.Get().OnUpdate();
    for (int i = 0; i < 600 && scene.IsClearing(); ++i)
    {
        scene.OnUpdate();
    }

    EXPECT_FALSE(scene.IsClearing());
    EXPECT_FALSE(scene.Fade().IsBlack());
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    EXPECT_FALSE(player->Input().IsLocked());
}

// R-4: エディタの Game ではリザルトを頼まず、WARNING も出さずに今までどおりやり直す
TEST(SceneSwitch, EditorGoalRestartsTheCourseWithoutARequest)
{
    ScopedGame scoped{Game::StartScene::Empty};
    const TestLogCapture log;
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    const float duration = Step() * 2.0f;
    ASSERT_TRUE(scene.NotifyGoal(duration, duration, "result"));

    for (int i = 0; i < 600 && scene.IsClearing(); ++i)
    {
        scene.OnUpdate();
    }

    EXPECT_FALSE(scene.IsClearing());
    EXPECT_FALSE(scoped.Get().RequestedScene().has_value());
    EXPECT_EQ(log.WarningCount(), 0);
}

// R-8: 予約で読んだシーンは黒から、頼んだ秒で明ける
TEST(SceneSwitch, RequestedSceneStartsFromBlackAndFadesIn)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    ASSERT_TRUE(game.RequestScene("new_scene", Step() * 2.0f));

    game.OnUpdate();

    NS::Scene* scene = game.CurrentScene();
    ASSERT_NE(scene, nullptr);
    EXPECT_FLOAT_EQ(scene->Fade().Alpha(), 1.0f);
    EXPECT_TRUE(scene->Fade().IsFading());
    game.OnUpdate();
    EXPECT_FLOAT_EQ(scene->Fade().Alpha(), 0.5f);
    game.OnUpdate();
    EXPECT_FLOAT_EQ(scene->Fade().Alpha(), 0.0f);
    EXPECT_FALSE(scene->Fade().IsFading());
}

// R-8: 明ける秒が負か非数の予約は、WARNING を出して明けずに見せる
TEST(SceneSwitch, InvalidFadeInSecondsShowTheSceneAtOnce)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    const TestLogCapture log;
    ASSERT_TRUE(game.RequestScene("new_scene", -1.0f));
    EXPECT_EQ(log.WarningCount(), 1);

    game.OnUpdate();

    ASSERT_NE(game.CurrentScene(), nullptr);
    EXPECT_FLOAT_EQ(game.CurrentScene()->Fade().Alpha(), 0.0f);
}

// R-8: GameScene はプレイを始めただけでは暗転しない (エディタの再生とテストは明けずに始める)
TEST(SceneSwitch, StartPlayAloneDoesNotFade)
{
    ScopedGame scoped{Game::StartScene::Empty};
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.0f);
    EXPECT_FALSE(scene.Fade().IsFading());
}

// R-8: 明けの途中でゴールしても、暗転して黒になる
TEST(SceneSwitch, GoalDuringTheStartFadeStillReachesBlack)
{
    ScopedGame scoped{Game::StartScene::Load};
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    // Game が予約で読んだ時と同じく、黒から明けている途中にする
    scene.Fade().BeginOut(0.0f);
    scene.Fade().BeginIn(Step() * 10.0f);
    scene.OnUpdate();
    ASSERT_TRUE(scene.Fade().IsFading());
    const float duration = Step() * 2.0f;
    ASSERT_TRUE(scene.NotifyGoal(duration, duration, "result"));

    EXPECT_TRUE(StepUntilRequested(scene, scoped.Get()));
    EXPECT_TRUE(scene.Fade().IsBlack());
}

// ゴールした時に明けの途中なら、覆っていた黒を消さずにそこから暗転する
TEST(SceneSwitch, GoalDuringTheStartFadeDoesNotUncoverTheScreen)
{
    ScopedGame scoped{Game::StartScene::Load};
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    scene.Fade().BeginOut(0.0f);
    scene.Fade().BeginIn(Step() * 10.0f);
    scene.OnUpdate();
    ASSERT_TRUE(scene.Fade().IsFading());
    ASSERT_TRUE(scene.NotifyGoal(Step() * 10.0f, Step() * 10.0f, "result"));
    float previous = scene.Fade().Alpha();
    for (int i = 0; i < 20 && !scene.Fade().IsBlack(); ++i)
    {
        scene.OnUpdate();
        EXPECT_GE(scene.Fade().Alpha(), previous) << i;
        previous = scene.Fade().Alpha();
    }
    EXPECT_TRUE(scene.Fade().IsBlack());
}

// ゴールを受けた後の暗転の間に死んでも、ミスに数えない
TEST(SceneSwitch, DeathAfterTheGoalIsNotCountedAsAMiss)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    const float duration = Step() * 2.0f;
    ASSERT_TRUE(scene.NotifyGoal(duration, duration, "result"));
    scene.NotifyPlayerDead(0);
    EXPECT_EQ(scene.CurrentRecord().misses, 0);
    scene.OnUpdate();
    scene.NotifyPlayerDead(0);
    EXPECT_EQ(scene.CurrentRecord().misses, 0);

    ASSERT_TRUE(StepUntilRequested(scene, game));
    EXPECT_EQ(game.LastRecord().misses, 0);
}

// ゴールの暗転でコースをやり直した後、明けている間に死んでも、死んだままにせずやり直す
TEST(SceneSwitch, DeathWhileTheClearFadeLeavesRestartsTheCourse)
{
    ScopedGame scoped{Game::StartScene::Empty};
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    const float duration = Step() * 4.0f;
    ASSERT_TRUE(scene.NotifyGoal(duration, duration, "result"));
    // エディタの Game はリザルトを読まないので、黒の間にコースをやり直してから明ける
    for (int i = 0; i < 600 && !scene.Fade().IsBlack(); ++i)
    {
        scene.OnUpdate();
    }
    for (int i = 0; i < 600 && !scene.Fade().IsFading(); ++i)
    {
        scene.OnUpdate();
    }
    ASSERT_TRUE(scene.IsClearing());
    ASSERT_TRUE(scene.Fade().IsFading());

    player->OnInstantDeath(0);
    ASSERT_TRUE(player->IsDead());
    for (int i = 0; i < 600 && scene.IsClearing(); ++i)
    {
        scene.OnUpdate();
    }
    scene.OnUpdate();

    EXPECT_FALSE(player->IsDead());
}

// ゴールの直前に死んでも、ゴールを受けた後は暗転が黒になるまでコースをやり直さない
TEST(SceneSwitch, DeathJustBeforeTheGoalDoesNotRestartDuringTheClearFade)
{
    ScopedGame scoped{Game::StartScene::Empty};
    GameScene scene;
    scene.ResetFromJson(CourseWithPlayer());
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    player->OnInstantDeath(5);
    const float duration = Step() * 30.0f;
    ASSERT_TRUE(scene.NotifyGoal(duration, duration, "result"));

    for (int i = 0; i < 600 && !scene.Fade().IsBlack(); ++i)
    {
        scene.OnUpdate();
        if (!scene.Fade().IsBlack())
        {
            EXPECT_TRUE(player->IsDead()) << i;
        }
    }
    EXPECT_TRUE(scene.Fade().IsBlack());
}

// R-5: 予約に渡した暗転の形で、読んだシーンが同じ向きへ抜ける
TEST(SceneSwitch, RequestedSceneLeavesWithTheShapeThatCoveredThePreviousOne)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    const NS::Gfx::FadeShape wipe{NS::Gfx::FadeShapeKind::Wipe, 20.0f, 0.08f};
    ASSERT_TRUE(game.RequestScene("new_scene", Step() * 2.0f, wipe));

    game.OnUpdate();

    NS::Scene* scene = game.CurrentScene();
    ASSERT_NE(scene, nullptr);
    EXPECT_TRUE(scene->Fade().IsFading());
    EXPECT_EQ(scene->Fade().Shape().kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_FLOAT_EQ(scene->Fade().Shape().angleDegrees, 20.0f);
    EXPECT_FLOAT_EQ(scene->Fade().Shape().softness, 0.08f);
}

// R-5・R-6: タイトルのワイプがコースへ引き継がれて同じ形で抜け、抜け始めた固定フレームから自機の入力が効く
TEST(SceneSwitch, TitleWipeCarriesIntoTheCourseAndThePlayerMovesWhileItLeaves)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    GameScene title;
    title.ResetFromJson(SceneWithActor(NS::Ed::MakePrototypeJson<TitleMenuActor>()));
    title.StartPlay();
    TitleMenuActor* menu = nullptr;
    for (NS::SceneActor* actor : title.Actors())
    {
        if (TitleMenuActor* found = NS::Cast<TitleMenuActor>(actor))
        {
            menu = found;
        }
    }
    ASSERT_NE(menu, nullptr);
    // 重いコースの代わりに、自機を置いた小さなシーンへ入る
    ASSERT_EQ(NS::ApplyJsonFields(&menu->Params(), nlohmann::json{{"コースのシーン", "new_scene"}}), 0u);
    const NS::Gfx::FadeShape wipe = menu->Params().WipeShape();
    ASSERT_EQ(wipe.kind, NS::Gfx::FadeShapeKind::Wipe);

    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};
    devices.keyboard.OnKeyDown(NS::OS::Key::Enter);
    ASSERT_TRUE(StepUntilRequested(title, game));
    devices.keyboard.ClearPresses();
    devices.keyboard.OnKeyUp(NS::OS::Key::Enter);
    EXPECT_EQ(title.Fade().Shape().kind, NS::Gfx::FadeShapeKind::Wipe);

    game.OnUpdate();
    NS::Scene* course = game.CurrentScene();
    ASSERT_NE(course, nullptr);
    EXPECT_TRUE(course->Fade().IsFading());
    EXPECT_EQ(course->Fade().Shape().kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_FLOAT_EQ(course->Fade().Shape().angleDegrees, wipe.angleDegrees);
    EXPECT_FLOAT_EQ(course->Fade().Shape().softness, wipe.softness);
    PlayerActor* player = PlayerFunc::FindPlayer(course->Actors());
    ASSERT_NE(player, nullptr);
    EXPECT_FALSE(player->Input().IsLocked());

    devices.keyboard.OnKeyDown(NS::OS::Key::W);
    game.OnUpdate();
    EXPECT_TRUE(course->Fade().IsFading());
    EXPECT_FALSE(player->Input().IsLocked());
    EXPECT_GT(player->Input().StickForward(), 0.0f);
    EXPECT_GT(player->Input().DesiredDirection().Length(), 0.0f);
}

// R-5・R-7: ゴールに触れると画面が短く白く光り、ゴールの形のワイプで覆ってリザルトへ同じ形で抜ける
TEST(SceneSwitch, GoalFlashesTheScreenAndWipesIntoTheResult)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    GameScene scene;
    nlohmann::json doc = CourseWithPlayer();
    NS::SceneJsonActors(doc).push_back(NS::Ed::MakePrototypeJson<GoalActor>());
    NS::EnsureUniqueActorIds(doc);
    scene.ResetFromJson(doc);
    scene.StartPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    GoalActor* goal = nullptr;
    for (NS::SceneActor* actor : scene.Actors())
    {
        if (GoalActor* found = NS::Cast<GoalActor>(actor))
        {
            goal = found;
        }
    }
    ASSERT_NE(goal, nullptr);
    const NS::Gfx::FadeShape wipe = goal->Params().WipeShape();
    ASSERT_EQ(wipe.kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_EQ(scene.GetSceneRenderer()->ActiveScreenFrames("Shaders/screen_flash.ps.hlsl"), 0);

    goal->OnTriggerEnter(player);

    const int flashFrames = scene.GetSceneRenderer()->ActiveScreenFrames("Shaders/screen_flash.ps.hlsl");
    EXPECT_GT(flashFrames, 0);
    EXPECT_LE(flashFrames, 8);
    ASSERT_TRUE(StepUntilRequested(scene, game));
    EXPECT_EQ(scene.GetSceneRenderer()->ActiveScreenFrames("Shaders/screen_flash.ps.hlsl"), 0);
    EXPECT_EQ(scene.Fade().Shape().kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_FLOAT_EQ(scene.Fade().Shape().angleDegrees, wipe.angleDegrees);

    game.OnUpdate();
    NS::Scene* result = game.CurrentScene();
    ASSERT_NE(result, nullptr);
    EXPECT_TRUE(result->Fade().IsFading());
    EXPECT_EQ(result->Fade().Shape().kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_FLOAT_EQ(result->Fade().Shape().angleDegrees, wipe.angleDegrees);
    EXPECT_FLOAT_EQ(result->Fade().Shape().softness, wipe.softness);
}

// R-5: 出荷のゴールはワイプの角度とぼかしの幅を .actor から読む
TEST(SceneSwitch, ShippedGoalCarriesTheWipe)
{
    GameScene scene;
    scene.ResetFromJson(SceneWithActor(NS::Ed::MakePrototypeJson<GoalActor>()));
    const GoalActor* goal = nullptr;
    for (NS::SceneActor* actor : scene.Actors())
    {
        if (GoalActor* found = NS::Cast<GoalActor>(actor))
        {
            goal = found;
        }
    }
    ASSERT_NE(goal, nullptr);
    EXPECT_EQ(goal->Params().WipeShape().kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_FLOAT_EQ(goal->Params().WipeShape().angleDegrees, 20.0f);
    EXPECT_FLOAT_EQ(goal->Params().WipeShape().softness, 0.08f);
}
