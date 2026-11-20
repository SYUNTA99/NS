#pragma once

#include "NSlib/CoreObject/StateMachineOf.h"

class PlayerActor;

namespace GL
{
    namespace Player
    {
        //! PlayerActor の行動と状態遷移。2 つ以上の状態が使う遷移の条件は PlayerJudges.h の関数で判定する
        template <typename TState> using PlayerState = NS::StateOf<TState, ::PlayerActor>;
    } // namespace Player
} // namespace GL
