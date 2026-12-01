#pragma once

#include "Game/Player/PlayerState.h"

class PlayerActor;

class BrakePlayerState final : public PlayerState<BrakePlayerState>
{
public:
    void OnStep(::PlayerActor* player, float dt) override;
};
