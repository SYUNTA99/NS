#pragma once

#include "Game/Player/PlayerState.h"

class PlayerActor;

class IdlePlayerState final : public PlayerState<IdlePlayerState>
{
public:
    void OnStep(::PlayerActor* player, float dt) override;
};
