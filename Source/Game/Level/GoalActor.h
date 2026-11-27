#pragma once

#include "Game/Level/GoalParams.h"
#include "Game/Level/TriggerActor.h"

namespace GL
{
    namespace Level
    {
        //! 自機の体が当たり判定内に入ったら自機の OnGoal を呼び、クリアの処理を自機と GameScene に任せるゴール
        //! 当たり判定は球のトリガーで、大きさは .actor の Collider の値
        class GoalActor : public TriggerActor
        {
        public:
            NS_REFLECT_BEGIN(GoalActor, TriggerActor)
            NS_CLASSOBJ(m_params, "Params")
            NS_REFLECT_END()

            [[nodiscard]] GoalParams& Params() noexcept { return *m_params; }
            [[nodiscard]] const GoalParams& Params() const noexcept { return *m_params; }

        protected:
            void OnInit() override;
            void OnTriggerEnter(::PlayerActor* player) override;

        private:
            std::unique_ptr<GoalParams> m_params;
        };
    } // namespace Level
} // namespace GL
