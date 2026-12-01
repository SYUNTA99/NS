#pragma once

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Coroutine.h"
#include "NSlib/CoreObject/IStateMachine.h"

#include "NSlib/Core/Types.h"
#include <memory>
#include <type_traits>
#include <vector>

namespace NS
{
    template <typename TOwner> class State
    {
    public:
        State() = default;
        virtual ~State() = default;

        State(const State&) = delete;
        State& operator=(const State&) = delete;
        State(State&&) = delete;
        State& operator=(State&&) = delete;

        [[nodiscard]] virtual StateId Id() const noexcept = 0;

        virtual void OnEnter(TOwner*) {}
        virtual void OnStep(TOwner* owner, float dt) = 0;
        virtual void OnExit(TOwner*) {}

    protected:
        void StartCoroutine(Coroutine&& coroutine) { m_coroutines.Start(std::move(coroutine)); }
        [[nodiscard]] float StepDelta() const noexcept { return m_stepDelta; }

    private:
        template <typename> friend class StateMachineOf;
        // 状態のフレームの中の 1 段で、OnStep と同じフレームに呼ぶ
        void TickCoroutines(float dt)
        {
            m_stepDelta = dt;
            m_coroutines.Update(dt);
        }
        void CancelCoroutines() noexcept { m_coroutines.CancelAll(); }

        CoroutineRunner m_coroutines;
        float m_stepDelta = 0.0f;
    };

    template <typename TState, typename TOwner> class StateOf : public State<TOwner>
    {
    public:
        [[nodiscard]] StateId Id() const noexcept final { return StateIdOf<TState>(); }
    };

    template <typename TOwner> class StateMachineOf : public IStateMachine
    {
    public:
        template <typename... TStates> void Build(TOwner* owner)
        {
            NS_ASSERT(Scene, owner != nullptr, "StateMachineOf: 持ち主を渡さずに組もうとした");
            static_assert(sizeof...(TStates) > 0, "状態を 1 つ以上並べる");
            static_assert((std::is_base_of_v<StateOf<TStates, TOwner>, TStates> && ...),
                          "状態は StateOf<自分の型, 所有者> から派生する");

            if (m_current != nullptr)
            {
                m_current->CancelCoroutines();
            }
            m_next = nullptr;
            m_states.clear();
            m_states.reserve(sizeof...(TStates));
            (m_states.push_back(std::make_unique<TStates>()), ...);
            m_current = nullptr;
            m_next = m_states.front().get();
            m_owner = owner;
            m_step = 0;
        }

        //! OnExit を呼ばずに、先頭の状態へ移る予約をする
        void Reset() noexcept
        {
            if (m_current != nullptr)
            {
                m_current->CancelCoroutines();
            }
            m_current = nullptr;
            if (m_states.empty())
            {
                m_next = nullptr;
            }
            else
            {
                m_next = m_states.front().get();
            }
            m_step = 0;
        }

        [[nodiscard]] bool IsBuilt() const noexcept { return !m_states.empty(); }

        [[nodiscard]] StateId CurrentId() const noexcept override
        {
            if (m_next != nullptr)
            {
                return m_next->Id();
            }
            if (m_current == nullptr)
            {
                return nullptr;
            }
            return m_current->Id();
        }

        [[nodiscard]] uint32 StepCount() const noexcept override
        {
            if (m_next != nullptr)
            {
                return static_cast<uint32>(-1);
            }
            return m_step;
        }
        [[nodiscard]] uint32 EntryCount() const noexcept override { return m_entryCount; }
        [[nodiscard]] bool IsFirstStep() const noexcept
        {
            return m_current != nullptr && m_next == nullptr && m_step == 0;
        }

        //! 今の状態のコルーチンを捨て、今の状態から移る予約を取り消す
        void CancelCurrentCoroutines() noexcept
        {
            m_stepCancelled = true;
            if (m_current == nullptr)
            {
                return;
            }
            m_next = nullptr;
            m_current->CancelCoroutines();
        }

        template <typename TState> [[nodiscard]] bool IsCurrent() const noexcept
        {
            return CurrentId() == StateIdOf<TState>();
        }

        void Step(float dt) override
        {
            if (m_owner == nullptr)
            {
                return;
            }
            m_stepCancelled = false;
            CommitChange();
            if (m_current != nullptr && m_next == nullptr && !m_stepCancelled)
            {
                State<TOwner>* stepped = m_current;
                stepped->TickCoroutines(dt);
                if (m_current == stepped && m_next == nullptr && !m_stepCancelled)
                {
                    stepped->OnStep(m_owner, dt);
                    if (m_current == stepped && m_next == nullptr && !m_stepCancelled)
                    {
                        ++m_step;
                    }
                }
            }
            if (!m_stepCancelled)
            {
                CommitChange();
            }
        }

        bool Change(StateId id) override
        {
            State<TOwner>* next = Find(id);
            // 組み立て済みで見つからないのは Build への並べ忘れ
            NS_ASSERT(
                Scene, m_owner == nullptr || next != nullptr, "StateMachineOf: Build に並べていない状態へ移ろうとした");
            if (next == nullptr)
            {
                return false;
            }
            if (next == m_next || (m_next == nullptr && next == m_current))
            {
                return true;
            }

            const bool alreadyPending = m_next != nullptr;
            m_next = next;
            if (!alreadyPending && m_current != nullptr)
            {
                // OnExit の中の Reset が m_current を空にしても、抜ける状態のコルーチンを捨てる
                State<TOwner>* exiting = m_current;
                exiting->OnExit(m_owner);
                exiting->CancelCoroutines();
            }
            return true;
        }

        template <typename TState> bool Change() { return Change(StateIdOf<TState>()); }

    private:
        void CommitChange()
        {
            if (m_next == nullptr)
            {
                return;
            }
            m_current = m_next;
            m_next = nullptr;
            m_step = 0;
            ++m_entryCount;
            m_current->OnEnter(m_owner);
        }

        [[nodiscard]] State<TOwner>* Find(StateId id) noexcept
        {
            for (const std::unique_ptr<State<TOwner>>& state : m_states)
            {
                if (state->Id() == id)
                {
                    return state.get();
                }
            }
            return nullptr;
        }

        std::vector<std::unique_ptr<State<TOwner>>> m_states;
        State<TOwner>* m_current = nullptr;
        State<TOwner>* m_next = nullptr;
        TOwner* m_owner = nullptr;
        uint32 m_step = 0;
        uint32 m_entryCount = 0;
        bool m_stepCancelled = false;
    };

    template <typename TOwner> class SubStateMachine
    {
    public:
        template <typename... TStates> void Build(TOwner* owner)
        {
            NS_ASSERT(Scene, owner != nullptr, "SubStateMachine: 持ち主を渡さずに組もうとした");
            m_dead = false;
            m_machine.template Build<TStates...>(owner);
        }

        //! Finish の後は、次の Build まで何もしない
        void Step(float dt)
        {
            if (!m_dead)
            {
                m_machine.Step(dt);
            }
        }

        //! 子の状態機械を終え、Finish の後は次の Build まで Step しない
        void Finish() noexcept
        {
            m_dead = true;
            m_machine.CancelCurrentCoroutines();
        }
        [[nodiscard]] bool IsDead() const noexcept { return m_dead; }
        [[nodiscard]] StateMachineOf<TOwner>& Machine() noexcept { return m_machine; }
        [[nodiscard]] const StateMachineOf<TOwner>& Machine() const noexcept { return m_machine; }

    private:
        StateMachineOf<TOwner> m_machine;
        bool m_dead = false;
    };

}
