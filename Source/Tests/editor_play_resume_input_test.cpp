#include "Editor/EditorActors.h"
#include "Editor/EditorController.h"
#include "Game/Scene/GameScene.h"
#include "Game/Player/PlayerActor.h"
#include "Game/Player/PlayerInput.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/Core/Windows/Keyboard.h"
#include "Tests/TestHiddenApp.h"

#include <gtest/gtest.h>

using NS::Ed::EditorController;

// エディタが世界を動かし直す時に、前の固定ステップまでの押しを自機へ渡さず、同じ固定ステップの押しはエディタからも読める事を縛る

namespace
{
    void TapKey(NS::OS::Key key)
    {
        NS::OS::Input& input = NS::OS::Input::Get();
        input.Keyboard().OnKeyDown(key);
        input.Keyboard().OnKeyUp(key);
    }

    nlohmann::json SceneWithPlayer()
    {
        nlohmann::json doc = NS::MakeSceneJson();
        NS::SceneJsonActors(doc).push_back(NS::Ed::MakePrototypeJson<PlayerActor>());
        NS::EnsureUniqueActorIds(doc);
        return doc;
    }

    // 本番の ReadInputAndDecide の頭と同じく、自機のサブオブジェクトに機器を読ませる
    bool PlayerReadsJump(PlayerActor* player)
    {
        player->Input().Update(*player->OwningScene()->GetCameraManager());
        const bool pressed = player->Input().JumpPressed();
        player->Input().ConsumePressed();
        return pressed;
    }
}

TEST(EditorPlayResume, ResumeDoesNotPassPausedPressesToThePlayer)
{
    GameScene scene;
    scene.ResetFromJson(SceneWithPlayer());
    EditorController editor(scene);
    editor.EnterPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    EXPECT_FALSE(PlayerReadsJump(player));

    editor.TogglePlayPause();
    ASSERT_TRUE(editor.PlayPaused());
    TapKey(NS::OS::Key::Space);
    NS::OS::Input::Get().Update();
    editor.TogglePlayPause();
    ASSERT_FALSE(editor.PlayPaused());
    EXPECT_FALSE(PlayerReadsJump(player));

    TapKey(NS::OS::Key::Space);
    EXPECT_TRUE(PlayerReadsJump(player));
    NS::OS::Input::Get().Update();
    editor.EnterEdit();
}

TEST(EditorPlayResume, StepFrameDoesNotPassPausedPressesToThePlayer)
{
    GameScene scene;
    scene.ResetFromJson(SceneWithPlayer());
    EditorController editor(scene);
    editor.EnterPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    EXPECT_FALSE(PlayerReadsJump(player));

    editor.TogglePlayPause();
    TapKey(NS::OS::Key::Space);
    NS::OS::Input::Get().Update();
    editor.RequestStepFrame();
    EXPECT_FALSE(PlayerReadsJump(player));
    editor.EnterEdit();
}

// プレイの開始は機器を手放すので、Update を通していない押しも渡らない
TEST(EditorPlayResume, EnterPlayDoesNotPassThePressThatStartedIt)
{
    NS::Application app(HiddenAppDesc("プレイの開始の押しの試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    GameScene scene;
    scene.ResetFromJson(SceneWithPlayer());
    EditorController editor(scene);
    TapKey(NS::OS::Key::Space);
    editor.EnterPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    EXPECT_FALSE(PlayerReadsJump(player));
    editor.EnterEdit();
}

TEST(EditorPlayResume, EditorReadsThePressThePlayerAlsoReadsInTheSameStep)
{
    GameScene scene;
    scene.ResetFromJson(SceneWithPlayer());
    EditorController editor(scene);
    editor.EnterPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);

    TapKey(NS::OS::Key::Space);
    TapKey(NS::OS::Key::P);
    EXPECT_TRUE(PlayerReadsJump(player));
    EXPECT_TRUE(NS::OS::Input::Get().Keyboard().WasPressed(NS::OS::Key::Space));
    EXPECT_TRUE(NS::OS::Input::Get().Keyboard().WasPressed(NS::OS::Key::P));
    NS::OS::Input::Get().Update();
    EXPECT_FALSE(NS::OS::Input::Get().Keyboard().WasPressed(NS::OS::Key::P));
    editor.EnterEdit();
}
