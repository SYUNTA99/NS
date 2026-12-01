#pragma once

#include "NSlib/Core/Types.h"

namespace NS
{
    using StateId = const void*;

    template <typename TState> struct StateTag
    {
        static constexpr char k_Marker = 0;
    };

    template <typename TState> [[nodiscard]] constexpr StateId StateIdOf() noexcept
    {
        return &StateTag<TState>::k_Marker;
    }

    //! 所有者の型を問わずに状態機械を問い、移すインターフェース
    class IStateMachine
    {
    public:
        virtual ~IStateMachine() = default;
        [[nodiscard]] virtual StateId CurrentId() const noexcept = 0;
        [[nodiscard]] virtual uint32 StepCount() const noexcept = 0;
        [[nodiscard]] virtual uint32 EntryCount() const noexcept = 0;
        virtual bool Change(StateId id) = 0;
        virtual void Step(float dt) = 0;
    };
}
