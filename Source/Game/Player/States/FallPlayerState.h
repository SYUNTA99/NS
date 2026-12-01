#pragma once

#include "Game/Player/PlayerState.h"

class PlayerActor;

class FallPlayerState final : public PlayerState<FallPlayerState>
{
public:
    void OnStep(::PlayerActor* player, float dt) override;
};
