#pragma once

#include "NSlib/CoreObject/StateMachineOf.h"

class PlayerActor;

namespace GL
{
    namespace Player
    {
        template <typename TState> using PlayerState = NS::StateOf<TState, ::PlayerActor>;
    }
}
