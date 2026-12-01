#pragma once

#include "Game/Player/PlayerState.h"

class PlayerActor;

class WalkPlayerState final : public PlayerState<WalkPlayerState>
{
public:
    void OnStep(::PlayerActor* player, float dt) override;
};
