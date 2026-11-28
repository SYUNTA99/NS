#include "Game/Player/States/IdlePlayerState.h"

#include "Game/Player/PlayerJudges.h"
#include "Game/Player/PlayerParams.h"
#include "Game/Player/States/FallPlayerState.h"
#include "Game/Player/States/WalkPlayerState.h"
#include "Game/PlayerActor.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"

namespace GL
{
    namespace Player
    {
        void IdlePlayerState::OnStep(::PlayerActor* player, float dt)
        {
            NS_ASSERT(Game, player != nullptr, "状態の持ち主が無い");
            player->TickTimers();
            player->ApplyFriction(dt);
            player->Jump(dt);
            player->CutJumpRelease();
            player->Gravity(dt);

            const NS::CharaCtrl& body = player->CharaCtrl();
            const bool hasInput = JudgeMoveInput(player->Input().DesiredSpeedScale(), player->Params().StickDeadzone());
            const bool stopped = JudgeStopped(body.LateralVelocity());
            if (!body.IsGrounded())
            {
                player->States().Change<FallPlayerState>();
            }
            else if (hasInput || !stopped)
            {
                player->States().Change<WalkPlayerState>();
            }
        }
    } // namespace Player
} // namespace GL
