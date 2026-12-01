#pragma once

#include "Game/Player/PlayerState.h"

class PlayerActor;

class DashReboundPlayerState final : public PlayerState<DashReboundPlayerState>
{
public:
    void OnStep(::PlayerActor* player, float dt) override;
};
