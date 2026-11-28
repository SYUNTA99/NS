#pragma once

#include "Editor/ActionPreviewRun.h"
#include "Game/Player/PlayerInput.h"
#include "Game/PlayerActor.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"

namespace NS::Ed
{
    //! プレイヤーの既存アクションを開始するために、下見のシーンへ毎フレーム入力を渡す
    inline ActionPreviewMotion MakePlayerActionPreviewMotion(const SceneActor& actor, std::string_view name)
    {
        if (Cast<PlayerActor>(&actor) == nullptr)
        {
            return {};
        }
        const bool jump = name == "Jump";
        const bool dash = name == "AirDash";
        const bool walk = name == "Walk";
        const bool run = name == "Run";
        if (!jump && !dash && !walk && !run)
        {
            return {};
        }
        using FrameInput = GL::Player::PlayerInput::FrameInput;
        ActionPreviewMotion motion;
        motion.step = [jump, dash, walk, run](SceneActor& lead, int frame) {
            if (auto* player = Cast<PlayerActor>(&lead))
            {
                const float forward = (run || (dash && frame == 0)) ? 1.0f : (walk ? 0.5f : 0.0f);
                player->Input().SetNextFrameInput(FrameInput{
                    .forward = forward, .jumpPressed = jump && frame == 0, .jumpHeld = jump,
                    .slamHeld = dash && frame == 0,
                });
            }
        };
        if (!dash)
        {
            motion.ready = [](const SceneActor& lead) {
                const auto* player = Cast<PlayerActor>(&lead);
                return player != nullptr && player->CharaCtrl().IsGrounded();
            };
        }
        // 歩きと走りは同じ入力で速度が変わり、使うクリップはゲーム内で速度から選ばれる。
        // 下見ではその移動を使いながら、指定された動作の項目をタイムラインの位置で評価する。
        motion.gameplayStartsAction = jump || dash;
        return motion;
    }
}
