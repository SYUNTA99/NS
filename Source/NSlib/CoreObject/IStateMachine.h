#pragma once

#include "NSlib/Core/Types.h"

namespace NS
{
    //! 状態の型ごとに 1 つのタグ。中身は型ごとの静的変数の番地で、nullptr は状態が無いことを表す
    using StateId = const void*;

    template <typename TState> struct StateTag
    {
        static constexpr char k_Marker = 0;
    };

    //! 状態の型 TState の StateId を返す
    template <typename TState> [[nodiscard]] constexpr StateId StateIdOf() noexcept
    {
        return &StateTag<TState>::k_Marker;
    }

    //! 所有者の型を問わずに状態機械を問い、移すインターフェース
    class IStateMachine
    {
    public:
        virtual ~IStateMachine() = default;
        //! 今の状態の StateId を返す
        //! @return 移る予約があれば移る先の StateId。組んでいなければ nullptr
        [[nodiscard]] virtual StateId CurrentId() const noexcept = 0;
        //! 今の状態に入ってから進めたフレーム数を返す
        //! @return 入った最初のフレームは 0
        [[nodiscard]] virtual uint32 StepCount() const noexcept = 0;
        //! 状態に入った回数を返す。予約を確定して OnEnter を呼ぶたびに 1 増え、Build と Reset でも戻らない
        //! 同じ状態へ入り直しても値が変わるので、どの入りの間かを見分けるのに使う
        [[nodiscard]] virtual uint32 EntryCount() const noexcept = 0;
        //! 状態遷移を予約する。予約できたか同じ状態なら true
        virtual bool Change(StateId id) = 0;
        //! 組み立て時の持ち主で dt 秒進める。未組立なら何もしない
        virtual void Step(float dt) = 0;
    };
} // namespace NS
