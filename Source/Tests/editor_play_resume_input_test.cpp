#include "Editor/EditorActors.h"
#include "Editor/EditorController.h"
#include "Game/Scene/GameScene.h"
#include "Game/Player/PlayerActor.h"
#include "Game/Player/PlayerInput.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/Core/Windows/InputReader.h"
#include "NSlib/Core/Windows/Keyboard.h"

#include <gtest/gtest.h>

using NS::Ed::EditorController;

// エディタが世界を動かし直す時に、止めている間の押しを自機へ渡さず、エディタの読み込み側の押しは残す事を縛る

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

TEST(EditorPlayResume, ResumeDropsPausedPressesForThePlayerOnly)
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
    NS::OS::InputReader editorSide;
    TapKey(NS::OS::Key::Space);
    editor.TogglePlayPause();
    ASSERT_FALSE(editor.PlayPaused());

    EXPECT_FALSE(PlayerReadsJump(player));
    EXPECT_TRUE(editorSide.Read().WasPressed(NS::OS::Key::Space));

    TapKey(NS::OS::Key::Space);
    EXPECT_TRUE(PlayerReadsJump(player));
    editor.EnterEdit();
}

TEST(EditorPlayResume, StepFrameDropsPausedPressesForThePlayerOnly)
{
    GameScene scene;
    scene.ResetFromJson(SceneWithPlayer());
    EditorController editor(scene);
    editor.EnterPlay();
    PlayerActor* player = PlayerFunc::FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    EXPECT_FALSE(PlayerReadsJump(player));

    editor.TogglePlayPause();
    NS::OS::InputReader editorSide;
    TapKey(NS::OS::Key::Space);
    editor.RequestStepFrame();

    EXPECT_FALSE(PlayerReadsJump(player));
    EXPECT_TRUE(editorSide.Read().WasPressed(NS::OS::Key::Space));
    editor.EnterEdit();
}
