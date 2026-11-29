#pragma once

#include "Game/Level/GoalParams.h"
#include "NSlib/CoreObject/SceneActor.h"

namespace GL
{
    namespace Level
    {
        //! 自機の体が当たり判定内に入ったら自機の OnGoal を呼び、クリアの処理を自機と GameScene に任せるゴール
        //! 当たり判定は球のトリガーで、大きさは .actor の Collider の値
        class GoalActor : public NS::SceneActor
        {
        public:
            NS_REFLECT_BEGIN(GoalActor, NS::SceneActor)
            NS_CLASSOBJ(m_params, "Params")
            NS_REFLECT_END()

            [[nodiscard]] GoalParams& Params() noexcept { return *m_params; }
            [[nodiscard]] const GoalParams& Params() const noexcept { return *m_params; }

            //! 入った相手が自機なら OnGoal を呼ぶ
            void OnTriggerEnter(NS::SceneActor* other) override;

        protected:
            void OnInit() override;

        private:
            std::unique_ptr<GoalParams> m_params;
        };
    } // namespace Level
} // namespace GL
