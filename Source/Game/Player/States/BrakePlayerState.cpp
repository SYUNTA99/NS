#include "Game/Player/States/BrakePlayerState.h"

#include "Game/Player/PlayerJudges.h"
#include "Game/Player/States/FallPlayerState.h"
#include "Game/Player/States/IdlePlayerState.h"
#include "Game/PlayerActor.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"

namespace GL
{
    namespace Player
    {
        void BrakePlayerState::OnStep(::PlayerActor* player, float dt)
        {
            NS_ASSERT(Game, player != nullptr, "状態の持ち主が無い");
            player->TickTimers();
            player->ApplyBrake(dt);
            player->Jump(dt);
            player->CutJumpRelease();
            player->Gravity(dt);

            const NS::CharaCtrl& body = player->CharaCtrl();
            if (!body.IsGrounded())
            {
                player->States().Change<FallPlayerState>();
            }
            else if (JudgeStopped(body.LateralVelocity()))
            {
                player->States().Change<IdlePlayerState>();
            }
        }
    } // namespace Player
} // namespace GL
