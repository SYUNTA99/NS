#include "Editor/EditorActors.h"
#include "Game/Camera/OrbitCamera.h"
#include "Game/Camera/OrbitCameraActor.h"
#include "Game/Game.h"
#include "Game/Scene/CourseRecord.h"
#include "Game/Scene/GameScene.h"
#include "Game/Screen/ResultBoardActor.h"
#include "Game/Screen/SceneBackdropActor.h"
#include "Game/Screen/ScreenFunc.h"
#include "Game/Screen/TitleMenuActor.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/Core/Windows/Window.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/SubObjs/SoundObj.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/D3DShader.h"
#include "NSlib/Gfx/D3DTexture.h"
#include "NSlib/Gfx/Render/ScreenFade.h"
#include "NSlib/UI/ImageRect.h"
#include "TestLogCapture.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <string_view>

// タイトルとリザルトの画面のアクター (R-6・R-7) と、その文字の作り方を縛る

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

    template <class T> nlohmann::json SceneWith()
    {
        nlohmann::json doc = NS::MakeSceneJson();
        NS::SceneJsonActors(doc).push_back(NS::Ed::MakePrototypeJson<T>());
        NS::EnsureUniqueActorIds(doc);
        return doc;
    }

    nlohmann::json SceneWith(const std::vector<nlohmann::json>& prototypes)
    {
        nlohmann::json doc = NS::MakeSceneJson();
        for (const nlohmann::json& prototype : prototypes)
        {
            NS::SceneJsonActors(doc).push_back(prototype);
        }
        NS::EnsureUniqueActorIds(doc);
        return doc;
    }

    // .actor の名前ごとのシーンのアクターの数
    std::map<std::string, int> CountByActorFile(const NS::Scene& scene)
    {
        std::map<std::string, int> counts;
        for (const NS::SceneActor* actor : scene.Actors())
        {
            ++counts[actor->ActorFileName()];
        }
        return counts;
    }

    template <class T> T* FindActor(NS::Scene& scene)
    {
        for (NS::SceneActor* actor : scene.Actors())
        {
            if (T* found = NS::Cast<T>(actor))
            {
                return found;
            }
        }
        return nullptr;
    }

    // Game に予約が入るまで進める。入らなければ false
    bool StepUntilRequested(NS::Scene& scene, const Game& game)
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

    // 決定の案内が出るまで進める。出なければ false
    bool StepUntilPromptShown(NS::Scene& scene, const ResultBoardActor& board)
    {
        for (int i = 0; i < 600; ++i)
        {
            scene.OnUpdate();
            if (board.PromptWidget().IsVisible())
            {
                return true;
            }
        }
        return false;
    }

    // 画像の部品の幅を、基準の大きさの幅で割った倍率
    float WidthScale(const NS::UI::ImageRect& image, const NS::Vector2& baseSize)
    {
        const NS::UI::WidgetRect rect = image.ResolveRect(NS::UI::WidgetRect{0.0f, 0.0f, 1920.0f, 1080.0f});
        return rect.width / baseSize.x;
    }
}

TEST(ScreenFunc, BlinkAlphaGoesFromOpaqueToTheMinimumAndBackInOnePeriod)
{
    EXPECT_FLOAT_EQ(ScreenFunc::BlinkAlpha(0, 60, 0.25f), 1.0f);
    EXPECT_FLOAT_EQ(ScreenFunc::BlinkAlpha(30, 60, 0.25f), 0.25f);
    EXPECT_FLOAT_EQ(ScreenFunc::BlinkAlpha(60, 60, 0.25f), 1.0f);
    EXPECT_FLOAT_EQ(ScreenFunc::BlinkAlpha(90, 60, 0.25f), 0.25f);
    const float quarter = ScreenFunc::BlinkAlpha(15, 60, 0.25f);
    EXPECT_GT(quarter, 0.25f);
    EXPECT_LT(quarter, 1.0f);
}

TEST(ScreenFunc, BlinkAlphaStaysOpaqueWithoutAPeriodAndClampsTheMinimum)
{
    EXPECT_FLOAT_EQ(ScreenFunc::BlinkAlpha(30, 0, 0.25f), 1.0f);
    EXPECT_FLOAT_EQ(ScreenFunc::BlinkAlpha(30, -5, 0.25f), 1.0f);
    EXPECT_FLOAT_EQ(ScreenFunc::BlinkAlpha(30, 60, -1.0f), 0.0f);
    EXPECT_FLOAT_EQ(ScreenFunc::BlinkAlpha(30, 60, std::numeric_limits<float>::quiet_NaN()), 1.0f);
}

// R-7: 経過時間は分:秒.2 桁で、99:59.99 で止める
TEST(ResultBoardFunc, CourseTimeIsMinutesSecondsAndHundredths)
{
    EXPECT_EQ(ResultBoardFunc::FormatCourseTime(83.45f), "01:23.45");
    EXPECT_EQ(ResultBoardFunc::FormatCourseTime(0.0f), "00:00.00");
    EXPECT_EQ(ResultBoardFunc::FormatCourseTime(59.999f), "01:00.00");
    EXPECT_EQ(ResultBoardFunc::FormatCourseTime(600.0f), "10:00.00");
    EXPECT_EQ(ResultBoardFunc::FormatCourseTime(6000.0f), "99:59.99");
    // long long に入らない大きさでも上限で止まる
    EXPECT_EQ(ResultBoardFunc::FormatCourseTime(1.0e30f), "99:59.99");
    EXPECT_EQ(ResultBoardFunc::FormatCourseTime(-1.0f), "00:00.00");
    EXPECT_EQ(ResultBoardFunc::FormatCourseTime(std::numeric_limits<float>::quiet_NaN()), "00:00.00");
    EXPECT_EQ(ResultBoardFunc::FormatCourseTime(std::numeric_limits<float>::infinity()), "00:00.00");
}

// R-7: 60 回足した固定フレームの秒は 1 秒と出る
TEST(ResultBoardFunc, SixtyFixedFramesShowAsOneSecond)
{
    float seconds = 0.0f;
    for (int i = 0; i < 60; ++i)
    {
        seconds += 1.0f / 60.0f;
    }
    EXPECT_EQ(ResultBoardFunc::FormatCourseTime(seconds), "00:01.00");
}

TEST(ResultBoardFunc, MissesAreClampedToThreeDigits)
{
    EXPECT_EQ(ResultBoardFunc::FormatMisses(3), "3");
    EXPECT_EQ(ResultBoardFunc::FormatMisses(0), "0");
    EXPECT_EQ(ResultBoardFunc::FormatMisses(-2), "0");
    EXPECT_EQ(ResultBoardFunc::FormatMisses(1234), "999");
}

// R-7: 数字の並びの画像は 0123456789:. の 12 字を同じ幅で横に並べている
TEST(ResultBoardFunc, DigitUvRectSelectsTheCellOfTheCharacter)
{
    // 字の境目でとなりの字を拾わないよう、左右から画像の半ピクセル内へ寄せる
    const float halfTexel = 0.5f / 984.0f;
    const std::optional<NS::Float4> zero = ResultBoardFunc::DigitUvRect('0', 984);
    ASSERT_TRUE(zero.has_value());
    EXPECT_FLOAT_EQ(zero->x, halfTexel);
    EXPECT_FLOAT_EQ(zero->y, 0.0f);
    EXPECT_FLOAT_EQ(zero->z, 1.0f / 12.0f - halfTexel);
    EXPECT_FLOAT_EQ(zero->w, 1.0f);

    const std::optional<NS::Float4> seven = ResultBoardFunc::DigitUvRect('7', 984);
    ASSERT_TRUE(seven.has_value());
    EXPECT_FLOAT_EQ(seven->x, 7.0f / 12.0f + halfTexel);
    EXPECT_FLOAT_EQ(seven->z, 8.0f / 12.0f - halfTexel);

    const std::optional<NS::Float4> colon = ResultBoardFunc::DigitUvRect(':', 984);
    ASSERT_TRUE(colon.has_value());
    EXPECT_FLOAT_EQ(colon->x, 10.0f / 12.0f + halfTexel);

    const std::optional<NS::Float4> point = ResultBoardFunc::DigitUvRect('.', 984);
    ASSERT_TRUE(point.has_value());
    EXPECT_FLOAT_EQ(point->x, 11.0f / 12.0f + halfTexel);
    EXPECT_FLOAT_EQ(point->z, 1.0f - halfTexel);

    EXPECT_FALSE(ResultBoardFunc::DigitUvRect('a', 984).has_value());

    // 数字の画像は差し替えられるので、寄せる幅は渡した画像の幅の半ピクセルにする
    const std::optional<NS::Float4> wide = ResultBoardFunc::DigitUvRect('0', 2048);
    ASSERT_TRUE(wide.has_value());
    EXPECT_FLOAT_EQ(wide->x, 0.5f / 2048.0f);
    // 幅が分からない (画像を読めていない) 時は寄せない
    const std::optional<NS::Float4> unknown = ResultBoardFunc::DigitUvRect('0', 0);
    ASSERT_TRUE(unknown.has_value());
    EXPECT_FLOAT_EQ(unknown->x, 0.0f);
    // 字の数より細い画像 (読めない時の 1 ピクセルの代わり) は、寄せると左右が入れ替わるので寄せない
    const std::optional<NS::Float4> narrow = ResultBoardFunc::DigitUvRect('0', 1);
    ASSERT_TRUE(narrow.has_value());
    EXPECT_FLOAT_EQ(narrow->x, 0.0f);
    EXPECT_FLOAT_EQ(narrow->z, 1.0f / 12.0f);
}

// 演出のフレーム数に大きな値を入れても、足し合わせた案内の始まりが負にならない
TEST(ResultBoardParams, HugeFrameCountsDoNotOverflowThePromptStart)
{
    ResultBoardParams params;
    const int huge = std::numeric_limits<int>::max();
    const nlohmann::json fields{{"クリアの文字の弾むフレーム数", huge},
                                {"時間の数え上げのフレーム数", huge},
                                {"ミスを出すまでの待ちのフレーム数", huge},
                                {"決定の案内を出すまでの待ちのフレーム数", huge}};
    (void)NS::ApplyJsonFields(&params, fields);
    ASSERT_EQ(params.CountFrames(), ResultBoardParams::MAX_FRAMES);
    const long long sum = static_cast<long long>(params.ClearBounceFrames()) + params.CountFrames() +
                          params.MissDelayFrames() + params.PromptDelayFrames();
    EXPECT_LE(sum, static_cast<long long>(std::numeric_limits<int>::max()));
}

// R-6: 決定を押すと暗転し、黒になった時にコースのシーンを 1 回だけ頼む
TEST(TitleMenu, DecideFadesOutAndRequestsTheCourseOnce)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    GameScene scene;
    scene.ResetFromJson(SceneWith<TitleMenuActor>());
    scene.StartPlay();
    ASSERT_NE(FindActor<TitleMenuActor>(scene), nullptr);
    const TestLogCapture log;

    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};
    scene.OnUpdate();
    EXPECT_FALSE(game.RequestedScene().has_value());
    EXPECT_FALSE(scene.Fade().IsFading());

    devices.keyboard.OnKeyDown(NS::OS::Key::Enter);
    scene.OnUpdate();
    EXPECT_FALSE(game.RequestedScene().has_value());

    ASSERT_TRUE(StepUntilRequested(scene, game));
    EXPECT_EQ(*game.RequestedScene(), "Scenes/stages/apricot_ruins");
    EXPECT_TRUE(scene.Fade().IsBlack());
    EXPECT_EQ(log.WarningCount(), 0);
    EXPECT_EQ(log.ErrorCount(), 0);
}

// R-6: パッドの A と Start も決定になる
TEST(TitleMenu, GamepadStartAlsoDecides)
{
    ScopedGame scoped{Game::StartScene::Load};
    GameScene scene;
    scene.ResetFromJson(SceneWith<TitleMenuActor>());
    scene.StartPlay();

    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};
    devices.gamepad.SetButton(NS::OS::GamepadButton::Start, true);

    EXPECT_TRUE(StepUntilRequested(scene, scoped.Get()));
}

// R-6: 頼んだ後もシーンが続いた時は読めなかった時なので、明けて決定をまた受ける
TEST(TitleMenu, SceneThatSurvivesTheRequestFadesBackIn)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    GameScene scene;
    scene.ResetFromJson(SceneWith<TitleMenuActor>());
    scene.StartPlay();
    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};
    devices.keyboard.OnKeyDown(NS::OS::Key::Space);
    ASSERT_TRUE(StepUntilRequested(scene, game));

    scene.OnUpdate();

    EXPECT_FALSE(scene.Fade().IsBlack());
    EXPECT_TRUE(scene.Fade().IsFading());
}

// R-4: エディタの Game では決定を受けず、暗転もせず、WARNING を 1 回出す
TEST(TitleMenu, EditorGameIgnoresTheDecideWithOneWarning)
{
    ScopedGame scoped{Game::StartScene::Empty};
    GameScene scene;
    scene.ResetFromJson(SceneWith<TitleMenuActor>());
    scene.StartPlay();
    const TestLogCapture log;
    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};
    devices.keyboard.OnKeyDown(NS::OS::Key::Enter);

    for (int i = 0; i < 60; ++i)
    {
        scene.OnUpdate();
    }

    EXPECT_FALSE(scoped.Get().RequestedScene().has_value());
    EXPECT_FALSE(scene.Fade().IsFading());
    EXPECT_FALSE(scene.Fade().IsBlack());
    EXPECT_EQ(log.WarningCount(), 1);
}

// R-6: 明けている途中の決定は受けず (前の画面で押した勢いで飛ばさない)、明けた後の決定は受ける
TEST(TitleMenu, DecideIsIgnoredWhileTheSceneFadesInAndAcceptedAfterwards)
{
    ScopedGame scoped{Game::StartScene::Load};
    GameScene scene;
    scene.ResetFromJson(SceneWith<TitleMenuActor>());
    scene.StartPlay();
    scene.Fade().BeginOut(0.0f);
    scene.Fade().BeginIn(NS::OS::FrameTimer::FixedDelta() * 30.0f);
    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};
    devices.keyboard.OnKeyDown(NS::OS::Key::Enter);

    scene.OnUpdate();
    devices.keyboard.ClearPresses();
    for (int i = 0; i < 60; ++i)
    {
        scene.OnUpdate();
    }
    EXPECT_FALSE(scoped.Get().RequestedScene().has_value());
    EXPECT_FALSE(scene.Fade().IsFading());

    devices.keyboard.OnKeyUp(NS::OS::Key::Enter);
    devices.keyboard.OnKeyDown(NS::OS::Key::Enter);
    EXPECT_TRUE(StepUntilRequested(scene, scoped.Get()));
}

// R-7: Game の記録を経過時間とミスの文字にし、決定でタイトルを頼む
TEST(ResultBoard, ShowsTheLastRecordAndReturnsToTheTitle)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    game.SetLastRecord(CourseRecord{83.45f, 3});
    GameScene scene;
    scene.ResetFromJson(SceneWith<ResultBoardActor>());
    scene.StartPlay();
    ResultBoardActor* board = FindActor<ResultBoardActor>(scene);
    ASSERT_NE(board, nullptr);

    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};
    ASSERT_TRUE(StepUntilPromptShown(scene, *board));
    EXPECT_EQ(board->TimeText(), "01:23.45");
    EXPECT_EQ(board->MissText(), "3");
    EXPECT_FALSE(game.RequestedScene().has_value());

    devices.gamepad.SetButton(NS::OS::GamepadButton::A, true);
    ASSERT_TRUE(StepUntilRequested(scene, game));
    EXPECT_EQ(*game.RequestedScene(), "title");
}

// R-3: 決定を押した固定フレームで PRESS START が白く光って膨らみ、決定の音を頼む。暗転は決定の光るフレーム数の後に始まる
TEST(TitleMenu, DecideFlashesThePromptPlaysTheSoundAndThenStartsTheWipe)
{
    ScopedGame scoped{Game::StartScene::Load};
    GameScene scene;
    scene.ResetFromJson(SceneWith<TitleMenuActor>());
    scene.StartPlay();
    TitleMenuActor* title = FindActor<TitleMenuActor>(scene);
    ASSERT_NE(title, nullptr);
    ASSERT_NE(title->GetSound(), nullptr);
    const TitleMenuParams& params = title->Params();
    ASSERT_GT(params.DecideFrames(), 1);
    ASSERT_GT(params.DecideScale(), 1.0f);
    ASSERT_NE(params.DecideSound(), nullptr);
    const TestLogCapture log;

    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};
    // 明滅で薄くなっている時に押しても、光る間は不透明にする
    for (int i = 0; i < params.BlinkFrames() / 2; ++i)
    {
        scene.OnUpdate();
    }
    ASSERT_LT(title->PromptWidget().Alpha(), 1.0f);
    EXPECT_FLOAT_EQ(title->PromptWidget().Flash(), 0.0f);
    EXPECT_FLOAT_EQ(WidthScale(title->PromptWidget(), params.PromptSize()), 1.0f);
    EXPECT_TRUE(title->GetSound()->Records().empty());

    devices.keyboard.OnKeyDown(NS::OS::Key::Enter);
    scene.OnUpdate();
    devices.keyboard.ClearPresses();

    EXPECT_FLOAT_EQ(title->PromptWidget().Flash(), 1.0f);
    EXPECT_FLOAT_EQ(title->PromptWidget().Alpha(), 1.0f);
    EXPECT_FLOAT_EQ(WidthScale(title->PromptWidget(), params.PromptSize()), params.DecideScale());
    EXPECT_EQ(title->GetSound()->Records().size(), 1u);
    EXPECT_FALSE(scene.Fade().IsFading());

    for (int i = 1; i < params.DecideFrames(); ++i)
    {
        scene.OnUpdate();
        ASSERT_FALSE(scene.Fade().IsFading()) << i;
        EXPECT_FLOAT_EQ(title->PromptWidget().Alpha(), 1.0f) << i;
    }
    EXPECT_LT(title->PromptWidget().Flash(), 1.0f);

    scene.OnUpdate();
    EXPECT_TRUE(scene.Fade().IsFading());
    EXPECT_EQ(scene.Fade().Shape().kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_FLOAT_EQ(scene.Fade().Shape().angleDegrees, params.WipeShape().angleDegrees);
    EXPECT_FLOAT_EQ(scene.Fade().Shape().softness, params.WipeShape().softness);
    EXPECT_FLOAT_EQ(title->PromptWidget().Flash(), 0.0f);
    EXPECT_FLOAT_EQ(WidthScale(title->PromptWidget(), params.PromptSize()), 1.0f);
    EXPECT_EQ(log.ErrorCount(), 0);
}

// R-3: 出荷のタイトルは、決定の音・光る長さ・弾む倍率・ワイプ・コースの明転秒を .actor から読む
TEST(TitleMenu, ShippedParamsCarryTheDecideFeedbackAndTheWipe)
{
    GameScene scene;
    scene.ResetFromJson(SceneWith<TitleMenuActor>());
    const TitleMenuActor* title = FindActor<TitleMenuActor>(scene);
    ASSERT_NE(title, nullptr);
    const TitleMenuParams& params = title->Params();
    ASSERT_NE(params.DecideSound(), nullptr);
    EXPECT_EQ(params.DecideSound()->Path(), "Assets/Sounds/ui_decide.wav");
    EXPECT_EQ(params.DecideFrames(), 12);
    EXPECT_FLOAT_EQ(params.DecideScale(), 1.25f);
    EXPECT_FLOAT_EQ(params.FadeInSeconds(), 0.35f);
    EXPECT_EQ(params.WipeShape().kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_FLOAT_EQ(params.WipeShape().angleDegrees, 20.0f);
    EXPECT_FLOAT_EQ(params.WipeShape().softness, 0.08f);
}

// R-7: 明けきった後、クリアの文字が出始めの倍率で出てクリアの音を頼み、弾むフレーム数で元の大きさへ戻る
TEST(ResultBoard, ClearTextPopsInWithTheClearSoundAndSettles)
{
    ScopedGame scoped{Game::StartScene::Load};
    scoped.Get().SetLastRecord(CourseRecord{83.45f, 3});
    GameScene scene;
    scene.ResetFromJson(SceneWith<ResultBoardActor>());
    scene.StartPlay();
    ResultBoardActor* board = FindActor<ResultBoardActor>(scene);
    ASSERT_NE(board, nullptr);
    ASSERT_NE(board->GetSound(), nullptr);
    const ResultBoardParams& params = board->Params();
    ASSERT_GT(params.ClearStartScale(), 1.0f);
    ASSERT_GT(params.ClearBounceFrames(), 1);
    // Game が予約で読んだ時と同じく、黒から明けている途中にする
    scene.Fade().BeginOut(0.0f);
    scene.Fade().BeginIn(NS::OS::FrameTimer::FixedDelta() * 3.0f);
    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};

    while (scene.Fade().IsFading())
    {
        scene.OnUpdate();
        EXPECT_FALSE(board->ClearWidget().IsVisible());
        EXPECT_TRUE(board->GetSound()->Records().empty());
    }

    scene.OnUpdate();
    EXPECT_TRUE(board->ClearWidget().IsVisible());
    EXPECT_FLOAT_EQ(WidthScale(board->ClearWidget(), params.ClearSize()), params.ClearStartScale());
    EXPECT_EQ(board->GetSound()->Records().size(), 1u);

    bool wentBelow = false;
    for (int i = 0; i < params.ClearBounceFrames(); ++i)
    {
        scene.OnUpdate();
        wentBelow = wentBelow || WidthScale(board->ClearWidget(), params.ClearSize()) < 1.0f;
    }
    EXPECT_TRUE(wentBelow);
    EXPECT_FLOAT_EQ(WidthScale(board->ClearWidget(), params.ClearSize()), 1.0f);
}

// R-8: 時間は 0 から記録の値まで数え上がって刻みの音を鳴らし、待ちの後にミス、最後に PRESS START が出る
TEST(ResultBoard, TimeCountsUpThenMissesThenThePromptAppear)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    game.SetLastRecord(CourseRecord{83.45f, 3});
    GameScene scene;
    scene.ResetFromJson(SceneWith<ResultBoardActor>());
    scene.StartPlay();
    ResultBoardActor* board = FindActor<ResultBoardActor>(scene);
    ASSERT_NE(board, nullptr);
    const ResultBoardParams& params = board->Params();
    ASSERT_GT(params.CountFrames(), 1);
    ASSERT_GT(params.TickFrames(), 0);
    ASSERT_GT(params.MissDelayFrames(), 0);
    ASSERT_GT(params.PromptDelayFrames(), 0);
    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};

    EXPECT_EQ(board->TimeText(), "00:00.00");
    EXPECT_EQ(board->MissText(), "");
    EXPECT_FALSE(board->PromptWidget().IsVisible());

    // 出始めの固定フレームはクリアの音、数え上げの間は刻む固定フレームごとに刻みの音
    scene.OnUpdate();
    for (int i = 1; i < params.ClearBounceFrames(); ++i)
    {
        scene.OnUpdate();
        EXPECT_EQ(board->TimeText(), "00:00.00") << i;
    }
    int ticks = 0;
    std::string previous = board->TimeText();
    bool sawBetween = false;
    for (int i = 0; i < params.CountFrames(); ++i)
    {
        scene.OnUpdate();
        ticks += static_cast<int>(board->GetSound()->Records().size());
        EXPECT_GE(board->TimeText(), previous) << i;
        previous = board->TimeText();
        sawBetween = sawBetween || (previous != "00:00.00" && previous != "01:23.45");
        EXPECT_EQ(board->MissText(), "") << i;
    }
    EXPECT_TRUE(sawBetween);
    EXPECT_EQ(ticks, (params.CountFrames() + params.TickFrames() - 1) / params.TickFrames());

    scene.OnUpdate();
    EXPECT_EQ(board->TimeText(), "01:23.45");
    EXPECT_TRUE(board->GetSound()->Records().empty());
    for (int i = 1; i < params.MissDelayFrames(); ++i)
    {
        scene.OnUpdate();
        EXPECT_EQ(board->MissText(), "") << i;
    }
    scene.OnUpdate();
    EXPECT_EQ(board->MissText(), "3");
    EXPECT_FALSE(board->PromptWidget().IsVisible());

    for (int i = 1; i < params.PromptDelayFrames(); ++i)
    {
        scene.OnUpdate();
        EXPECT_FALSE(board->PromptWidget().IsVisible()) << i;
    }
    scene.OnUpdate();
    EXPECT_TRUE(board->PromptWidget().IsVisible());
    EXPECT_FALSE(game.RequestedScene().has_value());
}

// R-8: 数えている間の決定は、数え上げを最後まで飛ばして全部を出し、遷移はしない。次の決定でタイトルへワイプで移る
TEST(ResultBoard, DecideWhileCountingSkipsToTheEndWithoutLeaving)
{
    ScopedGame scoped{Game::StartScene::Load};
    Game& game = scoped.Get();
    game.SetLastRecord(CourseRecord{83.45f, 3});
    GameScene scene;
    scene.ResetFromJson(SceneWith<ResultBoardActor>());
    scene.StartPlay();
    ResultBoardActor* board = FindActor<ResultBoardActor>(scene);
    ASSERT_NE(board, nullptr);
    const ResultBoardParams& params = board->Params();
    NS::OS::InputDevices devices;
    const NS::OS::ScopedInputDevices input{devices};
    for (int i = 0; i < params.ClearBounceFrames() + params.CountFrames() / 2; ++i)
    {
        scene.OnUpdate();
    }
    ASSERT_NE(board->TimeText(), "01:23.45");

    devices.keyboard.OnKeyDown(NS::OS::Key::Enter);
    scene.OnUpdate();
    devices.keyboard.ClearPresses();
    devices.keyboard.OnKeyUp(NS::OS::Key::Enter);

    EXPECT_EQ(board->TimeText(), "01:23.45");
    EXPECT_EQ(board->MissText(), "3");
    EXPECT_TRUE(board->PromptWidget().IsVisible());
    EXPECT_FLOAT_EQ(WidthScale(board->ClearWidget(), params.ClearSize()), 1.0f);
    for (int i = 0; i < 60; ++i)
    {
        scene.OnUpdate();
    }
    EXPECT_FALSE(game.RequestedScene().has_value());
    EXPECT_FALSE(scene.Fade().IsFading());

    devices.keyboard.OnKeyDown(NS::OS::Key::Enter);
    scene.OnUpdate();
    EXPECT_TRUE(scene.Fade().IsFading());
    EXPECT_EQ(scene.Fade().Shape().kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_FLOAT_EQ(scene.Fade().Shape().angleDegrees, params.WipeShape().angleDegrees);
    ASSERT_TRUE(StepUntilRequested(scene, game));
    EXPECT_EQ(*game.RequestedScene(), "title");
}

// R-7・R-8: 出荷のリザルトは、弾み・数え上げ・待ち・音・ワイプを .actor から読む
TEST(ResultBoard, ShippedParamsCarryThePresentation)
{
    GameScene scene;
    scene.ResetFromJson(SceneWith<ResultBoardActor>());
    const ResultBoardActor* board = FindActor<ResultBoardActor>(scene);
    ASSERT_NE(board, nullptr);
    const ResultBoardParams& params = board->Params();
    EXPECT_EQ(params.ClearBounceFrames(), 18);
    EXPECT_FLOAT_EQ(params.ClearStartScale(), 1.6f);
    EXPECT_EQ(params.CountFrames(), 60);
    EXPECT_EQ(params.TickFrames(), 4);
    EXPECT_EQ(params.MissDelayFrames(), 15);
    ASSERT_NE(params.ClearSound(), nullptr);
    EXPECT_EQ(params.ClearSound()->Path(), "Assets/Sounds/ui_clear.wav");
    ASSERT_NE(params.TickSound(), nullptr);
    EXPECT_EQ(params.TickSound()->Path(), "Assets/Sounds/ui_count_tick.wav");
    EXPECT_EQ(params.WipeShape().kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_FLOAT_EQ(params.WipeShape().angleDegrees, 20.0f);
    EXPECT_FLOAT_EQ(params.WipeShape().softness, 0.08f);
}

// 出荷の .actor が指す画像は全部読め、代わりの絵にならない
TEST(ScreenActors, ShippedImagesLoadWithoutErrors)
{
    NS::OS::Window window{NS::OS::WindowDesc{.title = "画面の画像の試し", .size = {16, 16}, .visible = false}};
    NS::Gfx::D3DDevice device{NS::Gfx::D3DDeviceDesc{}, window};
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope scope{assets};
    const TestLogCapture log;

    GameScene title;
    title.ResetFromJson(SceneWith<TitleMenuActor>());
    GameScene result;
    result.ResetFromJson(SceneWith<ResultBoardActor>());

    ASSERT_NE(FindActor<TitleMenuActor>(title), nullptr);
    ASSERT_NE(FindActor<ResultBoardActor>(result), nullptr);
    EXPECT_EQ(log.ErrorCount(), 0);

    const NS::Gfx::D3DTexture* digits =
        ScreenFunc::LoadScreenTexture("Assets/Textures/ui/digits.png", "ScreenActors");
    ASSERT_NE(digits, nullptr);
    EXPECT_FALSE(digits->IsUsingFallback());
    EXPECT_EQ(digits->Size().width, 984);
    EXPECT_EQ(digits->Size().height, 109);
}

// 読めない画像は ERROR を出して代わりの絵を返し、ContentRoot の外は読まない
TEST(ScreenActors, MissingImageReportsAnError)
{
    NS::OS::Window window{NS::OS::WindowDesc{.title = "画面の画像の試し", .size = {16, 16}, .visible = false}};
    NS::Gfx::D3DDevice device{NS::Gfx::D3DDeviceDesc{}, window};
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope scope{assets};
    const TestLogCapture log;

    const NS::Gfx::D3DTexture* missing =
        ScreenFunc::LoadScreenTexture("Assets/Textures/ui/__screen_missing__.png", "ScreenActors");
    ASSERT_NE(missing, nullptr);
    EXPECT_TRUE(missing->IsUsingFallback());
    EXPECT_GE(log.ErrorCount(), 1);

    const int errorsBefore = log.ErrorCount();
    EXPECT_EQ(ScreenFunc::LoadScreenTexture("../outside.png", "ScreenActors"), nullptr);
    EXPECT_EQ(log.ErrorCount(), errorsBefore + 1);
}

// R-12: 背景のシーンのファイルから、種類の一覧に当たるアクターだけが出る
TEST(SceneBackdrop, SpawnsOnlyTheListedKindsFromTheStageFile)
{
    ScopedGame scoped{Game::StartScene::Load};
    GameScene scene;
    scene.ResetFromJson(SceneWith<SceneBackdropActor>());
    scene.StartPlay();
    const SceneBackdropActor* backdrop = FindActor<SceneBackdropActor>(scene);
    ASSERT_NE(backdrop, nullptr);
    const TestLogCapture log;

    scene.OnUpdate();

    nlohmann::json stage;
    const std::optional<std::string> path = NS::BuildLevelPath(backdrop->Params().SceneName());
    ASSERT_TRUE(path.has_value());
    ASSERT_TRUE(NS::LoadSceneFromJsonFile(stage, *path));
    std::map<std::string, int> expected;
    for (const nlohmann::json& object : NS::SceneJsonActors(stage))
    {
        ++expected[std::string{NS::ActorJsonFile(object)}];
    }
    const std::map<std::string, int> counts = CountByActorFile(scene);
    for (const char* shown : {"MapPartsActor", "RuinDecorationActor", "WaterActor", "ApricotLight"})
    {
        ASSERT_GT(expected[shown], 0) << shown;
        EXPECT_EQ(counts.contains(shown) ? counts.at(shown) : 0, expected[shown]) << shown;
    }
    for (const char* hidden : {"ApricotPlayer", "GoalActor", "DeathZoneActor", "ApricotCamera"})
    {
        ASSERT_GT(expected[hidden], 0) << hidden;
        EXPECT_FALSE(counts.contains(hidden)) << hidden;
    }
    EXPECT_EQ(log.ErrorCount(), 0);
}

// R-12: 出したアクターの id は、置いてあったアクターとも互いにもぶつからず、2 歩目からは出し直さない
TEST(SceneBackdrop, SpawnedActorsGetFreshIdsAndSpawnOnlyOnce)
{
    ScopedGame scoped{Game::StartScene::Load};
    GameScene scene;
    scene.ResetFromJson(SceneWith<SceneBackdropActor>());
    scene.StartPlay();

    scene.OnUpdate();
    const std::size_t afterFirst = scene.Actors().ActorCount();
    scene.OnUpdate();
    scene.OnUpdate();

    EXPECT_GT(afterFirst, 1u);
    EXPECT_EQ(scene.Actors().ActorCount(), afterFirst);
    std::set<NS::uint32> ids;
    for (const NS::SceneActor* actor : scene.Actors())
    {
        EXPECT_TRUE(ids.insert(actor->Id()).second) << actor->Id();
    }
}

// R-12: 読めない背景のシーンは ERROR を出し、何も出さない
TEST(SceneBackdrop, MissingSceneReportsAnErrorAndSpawnsNothing)
{
    ScopedGame scoped{Game::StartScene::Load};
    GameScene scene;
    scene.ResetFromJson(SceneWith<SceneBackdropActor>());
    scene.StartPlay();
    SceneBackdropActor* backdrop = FindActor<SceneBackdropActor>(scene);
    ASSERT_NE(backdrop, nullptr);
    (void)NS::ApplyJsonFields(&backdrop->Params(), nlohmann::json{{"背景のシーン", "Scenes/__backdrop_missing__"}});
    const TestLogCapture log;

    scene.OnUpdate();

    EXPECT_EQ(scene.Actors().ActorCount(), 1u);
    EXPECT_GE(log.ErrorCount(), 1);
}

// R-12: 回るカメラは 1 周のフレーム数で中心の周りを 1 周し、いつも中心を向く
TEST(OrbitCamera, CirclesTheCenterOnceInTheFramesPerTurn)
{
    OrbitCamera camera;
    (void)NS::ApplyJsonFields(&camera,
                              nlohmann::json{{"中心", {1.0, 2.0, 3.0}},
                                             {"半径", 10.0},
                                             {"高さ", 4.0},
                                             {"1 周のフレーム数", 8}});
    const NS::Vector3 center{1.0f, 2.0f, 3.0f};
    const NS::CameraPose start = camera.EvaluatePose(1.0f);
    const NS::Vector3 startOffset = start.position - center;
    EXPECT_NEAR(start.position.y, 6.0f, 1e-4f);
    EXPECT_NEAR(std::hypot(startOffset.x, startOffset.z), 10.0f, 1e-4f);
    EXPECT_NEAR(NS::Vector3::Distance(start.target, center), 0.0f, 1e-4f);

    camera.Advance();
    camera.Advance();
    const NS::CameraPose quarter = camera.EvaluatePose(1.0f);
    const NS::Vector3 quarterOffset = quarter.position - center;
    EXPECT_NEAR(std::hypot(quarterOffset.x, quarterOffset.z), 10.0f, 1e-4f);
    EXPECT_NEAR(startOffset.x * quarterOffset.x + startOffset.z * quarterOffset.z, 0.0f, 1e-3f);
    EXPECT_NEAR(NS::Vector3::Distance(quarter.target, center), 0.0f, 1e-4f);

    for (int i = 0; i < 6; ++i)
    {
        camera.Advance();
    }
    EXPECT_NEAR(NS::Vector3::Distance(camera.EvaluatePose(1.0f).position, start.position), 0.0f, 1e-3f);
    EXPECT_GT(NS::Vector3::Distance(quarter.position, start.position), 1.0f);
}

// R-12: 描く時は前の歩と今の歩の間の角度を補間する
TEST(OrbitCamera, InterpolatesTheAngleBetweenSteps)
{
    OrbitCamera camera;
    (void)NS::ApplyJsonFields(&camera,
                              nlohmann::json{{"中心", {0.0, 0.0, 0.0}},
                                             {"半径", 10.0},
                                             {"高さ", 0.0},
                                             {"1 周のフレーム数", 4}});
    const NS::Vector3 start = camera.EvaluatePose(1.0f).position;
    camera.Advance();
    const NS::Vector3 half = camera.EvaluatePose(0.5f).position;
    // 0 度と 90 度の間の 45 度
    const float cosine = (start.x * half.x + start.z * half.z) / 100.0f;
    EXPECT_NEAR(cosine, std::cos(NS::PI / 4.0f), 1e-4f);
    EXPECT_NEAR(NS::Vector3::Distance(camera.EvaluatePose(0.0f).position, start), 0.0f, 1e-4f);
}

// R-12: 背景とカメラを置いたシーンでは、回るカメラだけが仮想カメラで、固定フレームで 1 周する
TEST(OrbitCameraActor, IsTheOnlyCameraBesideTheBackdropAndTurnsOnceAWhile)
{
    ScopedGame scoped{Game::StartScene::Load};
    GameScene scene;
    scene.ResetFromJson(SceneWith({NS::Ed::MakePrototypeJson<SceneBackdropActor>(),
                                   NS::Ed::MakePrototypeJson<OrbitCameraActor>()}));
    scene.StartPlay();
    OrbitCameraActor* orbit = FindActor<OrbitCameraActor>(scene);
    ASSERT_NE(orbit, nullptr);
    const int frames = orbit->Vcam().FramesPerTurn();
    ASSERT_GT(frames, 0);
    const NS::Vector3 start = orbit->Vcam().EvaluatePose(1.0f).position;

    for (int i = 0; i < frames / 4; ++i)
    {
        scene.OnUpdate();
    }
    EXPECT_EQ(scene.GetCameraManager()->VirtualCameraCount(), 1u);
    EXPECT_EQ(scene.GetCameraManager()->ActiveVirtualCamera(), &orbit->Vcam());
    EXPECT_GT(NS::Vector3::Distance(orbit->Vcam().EvaluatePose(1.0f).position, start), 1.0f);

    for (int i = frames / 4; i < frames; ++i)
    {
        scene.OnUpdate();
    }
    EXPECT_NEAR(NS::Vector3::Distance(orbit->Vcam().EvaluatePose(1.0f).position, start), 0.0f, 1e-2f);
}

// 背景の画像を空にした画面は、何も描かず ERROR も出さない
TEST(ScreenActors, EmptyImagePathDrawsNothingWithoutAnError)
{
    NS::OS::Window window{NS::OS::WindowDesc{.title = "画面の画像の試し", .size = {16, 16}, .visible = false}};
    NS::Gfx::D3DDevice device{NS::Gfx::D3DDeviceDesc{}, window};
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope scope{assets};
    const TestLogCapture log;

    EXPECT_EQ(ScreenFunc::LoadScreenTexture("", "ScreenActors"), nullptr);
    EXPECT_EQ(log.ErrorCount(), 0);
}
