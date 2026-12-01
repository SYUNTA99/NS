#pragma once

#include "Game/Player/PlayerState.h"

class PlayerActor;

namespace GL
{
    namespace Player
    {
        class FallPlayerState final : public PlayerState<FallPlayerState>
        {
        public:
            void OnStep(::PlayerActor* player, float dt) override;
        };
    }
}
