#pragma once

#include "Game/Player/PlayerState.h"

class PlayerActor;

class AirDashPlayerState final : public PlayerState<AirDashPlayerState>
{
public:
    void OnEnter(::PlayerActor* player) override;
    void OnStep(::PlayerActor* player, float dt) override;
};
