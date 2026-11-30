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

    //! 自分で動き、反応する物の基底。SceneActor に、動作と演出・状態機械・当たりの止め (ヒットストップ)・
    //! キャラクターコントローラーを足す。部品を作るのは派生の OnInit で、使わない部品は nullptr のまま
    class EntityActor : public SceneActor
    {
    public:
        EntityActor() noexcept;
        ~EntityActor() noexcept override;
        NS_REFLECT_DECLARE()

        //! 自分の状態機械を返す
        //! @return 状態機械を持たなければ nullptr
        [[nodiscard]] IStateMachine* GetStateMachine() noexcept;
        //! 自分の状態機械を返す
        //! @return 状態機械を持たなければ nullptr
        [[nodiscard]] const IStateMachine* GetStateMachine() const noexcept;

        [[nodiscard]] ActorAction* ActorActionSubObj() noexcept { return m_actorAction.get(); }
        [[nodiscard]] const ActorAction* ActorActionSubObj() const noexcept { return m_actorAction.get(); }
        //! 名前の動作を始め、自分のアニメーションのクリップの時刻で進める。始まった項目は自分の部品へ頼む
        //! フレーム 0 の項目はこの呼び出しの中で頼み、頼んだ後に流れているクリップに動作を結ぶ
        //! @return 始めた場合 true。ActorAction を持たない・その名前の動作が無い場合は WARN を出して false
        bool StartAction(std::string_view name);
        //! 名前の動作を自分の今の状態に結んで始め、状態の歩数で進める。状態の OnEnter で呼ぶ
        //! @return 始めた場合 true。ActorAction か状態機械を持たない・その名前の動作が無い場合は WARN を出して false
        bool StartStateAction(std::string_view name);
        //! 走っている動作を止める
        void StopAction();
        void StopAction(std::string_view name);
        //! 出来事の演出をその場で始め、固定フレームで進める
        bool StartCue(std::string_view name);
        bool StartCue(std::string_view name, ActionPlayParams params);
        void StopCue(std::string_view name);
        //! 外から時刻を指定して再生する間は、状態や動きからの切り替えを止める
        void SuspendAutomaticActions();
        //! アクターが出入りする時に、動作と演出の両方を止める
        void StopAllActions();
        bool RunActionItemAt(std::string_view name, std::size_t itemIndex);
        bool RunActionItemAt(std::string_view name, std::size_t itemIndex, const ActionPlayParams& params);
        //! .actor の動作を読み直す。走っている動作は止める。エディタが動作を書き換えた後に呼ぶ
        void ReloadActions();
        //! 名前の動作の frame に始まる事象を自分の部品へ頼む
        //! 動作は始めず、動作の時計も進めない。走っている動作は変えない。
        //! エディタの下見が、止めたアクターへ動作のフレームを 1 つずつ渡すのに使う
        //! @return その名前の動作があった場合 true。ActorAction を持たない・その名前の動作が無い場合は false
        bool RunActionEventsAt(std::string_view name, int frame);
        bool RunActionEventsAt(std::string_view name, int frame, const ActionPlayParams& params);

        //! 当たりの止め (ヒットストップ) の残りを、frames が残りより長い時だけ延ばす
        //! 止めの間は IsStopped が真になり、OnEntityUpdate は状態機械と体を進めない。呼んだフレームの残りから効き、
        //! そのフレームも数える
        void RequestHitStop(int frames) noexcept;
        //! 当たりの止めの残りを frames に書き換える。短くもする
        //! 事前条件: frames が 0 以上
        void OverrideHitStop(int frames) noexcept;
        //! 状態機械と体を止める残りを、frames が残りより長い時だけ延ばす。止めの間は IsStopped が真になる
        //! ヒットストップと違い、アニメーションと動作の項目は進め、姿を止めない。呼んだフレームの残りから効き、そのフレームも数える
        //! エディタの下見が、主役を動かさずに選んだ動作を再生するのに使う
        void HoldStateAndBody(int frames) noexcept;
        //! 当たりの止めの残りのフレーム数。止めていなければ 0
        [[nodiscard]] int HitStopFramesRemaining() const noexcept { return m_hitStopFrames; }
        //! 当たりの止めの間なら true
        [[nodiscard]] bool IsHitStopping() const noexcept { return m_hitStopFrames > 0; }
        //! 止まっている場合 true。自分の当たりの止めと HoldStateAndBody の止めの間か、シーンが止まっていて自分が止め始めたアクターでない時。
        //! 止まったアクターの OnEntityUpdate は状態機械と体を進めず、OnEntityVisualUpdate は見た目を進める
        [[nodiscard]] bool IsStopped() const noexcept override;

        //! .actor の動作を読み直す
        void ReloadActorFileOnlyValues() override;

    protected:
        //! シーンに居れば動作と演出を止めてから、基底の消える処理をする
        void OnDisappear() noexcept override;
        //! 1 固定フレームの順を決める。派生は上書きできず、自分の処理は OnEntityUpdate と OnEntityVisualUpdate に書く
        //! 順: 動作と演出と音を進める → OnEntityUpdate → 当たりとエフェクトを体へそろえる (SyncPartsToBody) →
        //! 動作の項目のうち体を動かした後の姿を読む物を読む → OnEntityVisualUpdate → 当たりの止めの残りを 1 減らす
        //! 止めの間 (IsStopped) も全部を呼ぶ。止めの間に何を飛ばすかは派生が決める
        void OnFixedUpdate() final;
        //! 入力・状態機械・体を動かす処理を書く。固定フレームに 1 回、動作と演出を進めた後に呼ばれる
        //! 既定は、止まっていなければ StepStateMachine を呼ぶ
        virtual void OnEntityUpdate();
        //! 体を動かした後の姿から、見た目・演出を更新する。固定フレームに 1 回、動作の項目が体の後の姿を読んだ後、
        //! 止めの残りを減らす前に呼ばれる。既定は何もしない
        virtual void OnEntityVisualUpdate() {}
        //! 状態機械を 1 歩進め、動作のタイムラインを進める。OnEntityUpdate の中で呼び、止まっている間 (IsStopped) は呼ばない
        void StepStateMachine();
        //! 直前の OnFixedUpdate で OnEntityUpdate を抜けた時に、当たりの止めの間かシーンの停止で止まっていた歩は 0 秒。
        //! 状態機械と体と一緒に、アニメーションの時刻と切り替えの補間も止め、止めた時の姿のまま描く。
        //! HoldStateAndBody だけで止まった歩とほかの歩は、基底と同じ固定フレームの秒
        [[nodiscard]] float AnimationStepSeconds() const noexcept override;
        //! 自分を持ち主に、TStates の先頭へ入る状態機械を一度だけ構築する
        //! 先頭の OnEnter は組んだ時でなく、最初に状態機械を進める Update の初めに走る。outMachine は組む前に設定する
        //! 機械は部品 StateMachine が持ち、型付きポインタは非所有。既に構築済みなら変更せず false
        template <typename TOwner, typename... TStates>
        bool BuildStateMachine(TOwner* owner, StateMachineOf<TOwner>*& outMachine)
        {
            static_assert(std::is_base_of_v<EntityActor, TOwner>, "持ち主は EntityActor の派生");
            NS_ASSERT(Scene,
                      static_cast<const EntityActor*>(owner) == this,
                      "EntityActor::BuildStateMachine: 持ち主に自分以外のアクターを渡している");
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

        std::unique_ptr<ActorAction> m_actorAction;
        std::unique_ptr<CharaCtrl> m_charaCtrl;
        // 状態が借りる部品より先に壊すので、部品の最後に置く。組むのは BuildStateMachine だけ
        std::unique_ptr<StateMachine> m_stateMachine;

    private:
        // 動作の時計を 1 フレーム進め、記録した物を自分の部品へ頼む。呼ぶのは StepStateMachine と StartAction だけ
        void AdvanceAction(bool advanceFixedTime = true);
        void RunCueItems();
        // 自分の状態機械と、自分のアニメーションの今のクリップと時刻とループの回数
        [[nodiscard]] ActionClock CurrentActionClock() const noexcept;
        // 動作の部品が記録した、始まった事象の項目を、自分の部品へ頼む
        void RunActionOutputs();

        int m_hitStopFrames = 0; // 当たりの止めの残り。書くのは RequestHitStop・OverrideHitStop・OnFixedUpdate だけ
        int m_holdFrames = 0; // HoldStateAndBody の止めの残り。書くのは HoldStateAndBody・OnFixedUpdate だけ
        // 直前の OnFixedUpdate で OnEntityUpdate を抜けた時に、当たりの止めかシーンの停止で止まっていたか。書くのは OnFixedUpdate だけ
        // 止めの残りは OnFixedUpdate の終わりで減るので、同じ歩の PrepareRender で IsStopped を読むと体と 1 歩ずれる
        bool m_poseStopped = false;
        bool m_automaticActionsSuspended = false;
        bool m_startedActionThisStep = false;
    };
} // namespace NS
