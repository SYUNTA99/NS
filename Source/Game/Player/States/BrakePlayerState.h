#pragma once

#include "Game/Player/PlayerState.h"

class PlayerActor;

namespace GL
{
    namespace Player
    {
        class BrakePlayerState final : public PlayerState<BrakePlayerState>
        {
        public:
            void OnStep(::PlayerActor* player, float dt) override;
        };
    }
}
