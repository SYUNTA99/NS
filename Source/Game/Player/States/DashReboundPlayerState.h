#pragma once

#include "Game/Player/PlayerState.h"

class PlayerActor;

namespace GL
{
    namespace Player
    {
        class DashReboundPlayerState final : public PlayerState<DashReboundPlayerState>
        {
        public:
            void OnStep(::PlayerActor* player, float dt) override;
        };
    }
}
