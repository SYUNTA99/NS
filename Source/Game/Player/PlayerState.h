#pragma once

#include "NSlib/CoreObject/StateMachineOf.h"

class PlayerActor;

template <typename TState> using PlayerState = NS::StateOf<TState, ::PlayerActor>;
