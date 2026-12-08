#pragma once

#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/SubObjs/StateMachine.h"
#include "NSlib/CoreObject/IStateMachine.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/StateMachineOf.h"

#include <cstddef>
#include <memory>
#include <string_view>
#include <type_traits>
#include <utility>

namespace NS
{
    class ActorAction;
    class CharaCtrl;
    struct ActionClock;
    struct ActionPlayParams;

    class EntityActor : public SceneActor
    {
    public:
        EntityActor() noexcept;
        ~EntityActor() noexcept override;
        NS_REFLECT_DECLARE(EntityActor)

        [[nodiscard]] IStateMachine* GetStateMachine() noexcept;
        [[nodiscard]] const IStateMachine* GetStateMachine() const noexcept;

        [[nodiscard]] ActorAction* GetActorAction() noexcept { return m_actorAction.get(); }
        [[nodiscard]] const ActorAction* GetActorAction() const noexcept { return m_actorAction.get(); }
        [[nodiscard]] CharaCtrl* GetCharaCtrl() noexcept { return m_charaCtrl.get(); }
        [[nodiscard]] const CharaCtrl* GetCharaCtrl() const noexcept { return m_charaCtrl.get(); }
        bool StartAction(std::string_view name);
        bool StartStateAction(std::string_view name);
        void StopAction();
        void StopAction(std::string_view name);
        bool StartCue(std::string_view name);
        bool StartCue(std::string_view name, ActionPlayParams params);
        void StopCue(std::string_view name);
        void SuspendAutomaticActions();
        void StopAllActions();
        bool RunActionItemAt(std::string_view name, std::size_t itemIndex);
        bool RunActionItemAt(std::string_view name, std::size_t itemIndex, const ActionPlayParams& params);
        void ReloadActions();
        bool RunActionEventsAt(std::string_view name, int frame);
        bool RunActionEventsAt(std::string_view name, int frame, const ActionPlayParams& params);

        void RequestHitStop(int frames) noexcept;
        void OverrideHitStop(int frames) noexcept;
        void HoldStateAndBody(int frames) noexcept;
        [[nodiscard]] int HitStopFramesRemaining() const noexcept { return m_hitStopFrames; }
        [[nodiscard]] bool IsHitStopping() const noexcept { return m_hitStopFrames > 0; }
        [[nodiscard]] bool IsStopped() const noexcept override;

        void ReloadActorFileOnlyValues() override;

    protected:
        void OnDisappear() noexcept override;
        void OnFixedUpdate() final;
        virtual void OnEntityUpdate();
        //! 体を動かした直後・見た目更新の前に当たりとエフェクトを体へ同期し、動作の体移動後サンプル項目を進める（未呼出時は OnEntityUpdate 直後に自動実行）
        void SyncAfterBody();
        void StepStateMachine();
        //! 直前の OnFixedUpdate で OnEntityUpdate を抜けた時に、ヒットストップの間かシーンの停止で止まっていたフレームは 0 秒
        [[nodiscard]] float AnimationStepSeconds() const noexcept override;
        //! 自分を所有者に、TStates の先頭へ入る状態機械を一度だけ構築する
        template <typename TOwner, typename... TStates>
        bool BuildStateMachine(TOwner* owner, StateMachineOf<TOwner>*& outMachine)
        {
            static_assert(std::is_base_of_v<EntityActor, TOwner>, "持ち主は EntityActor の派生");
            NS_ASSERT(
                      static_cast<const EntityActor*>(owner) == this,
                      "持ち主に自分以外のアクターを渡している");
            StateMachine* part = CreateSubObj(m_stateMachine);
            if (part == nullptr)
            {
                return false;
            }
            std::unique_ptr<StateMachineOf<TOwner>> machine = std::make_unique<StateMachineOf<TOwner>>();
            StateMachineOf<TOwner>* built = machine.get();
            part->Hold(std::move(machine));
            outMachine = built;
            built->template Build<TStates...>(owner);
            return true;
        }

        // 保存のキー ActionTimeline は改名の前の名前のまま。揃えると前の .actor の値を読めない
        NS_SUBOBJ("ActionTimeline", m_actorAction);
        std::unique_ptr<ActorAction> m_actorAction;
        NS_SUBOBJ("CharaCtrl", m_charaCtrl);
        std::unique_ptr<CharaCtrl> m_charaCtrl;
        // 状態が借りるサブオブジェクトより先に壊すので、サブオブジェクトの最後に置く
        NS_SUBOBJ("StateMachine", m_stateMachine);
        std::unique_ptr<StateMachine> m_stateMachine;

    private:
        void AdvanceAction(bool advanceFixedTime = true);
        void RunCueItems();
        [[nodiscard]] ActionClock CurrentActionClock() const noexcept;
        void RunActionOutputs();

        int m_hitStopFrames = 0;
        int m_holdFrames = 0;
        // 直前の OnFixedUpdate で OnEntityUpdate を抜けた時に、ヒットストップかシーンの停止で止まっていたか
        bool m_poseStopped = false;
        bool m_automaticActionsSuspended = false;
        bool m_startedActionThisStep = false;
        bool m_syncedAfterBody = false;
    };
}
