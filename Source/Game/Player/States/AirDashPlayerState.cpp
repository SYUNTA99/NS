#include "Game/Player/States/AirDashPlayerState.h"

#include "Game/Player/PlayerActor.h"

namespace GL
{
    namespace Player
    {
        void AirDashPlayerState::OnEnter(::PlayerActor* player)
        {
            NS_ASSERT(Game, player != nullptr, "状態の持ち主が無い");
            player->StartAirDashAction();
        }

        void AirDashPlayerState::OnStep(::PlayerActor* player, float dt)
        {
            NS_ASSERT(Game, player != nullptr, "状態の持ち主が無い");
            if (player->IsAirDashOver())
            {
                player->KeepAirDashExitSpeed();
                player->ChangeToWalkOrFall();
                return;
            }
            player->KeepAirDashSpeed(dt);
        }
    }
}
