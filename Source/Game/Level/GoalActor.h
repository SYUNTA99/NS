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

        protected:
            void OnInit() override;

        private:
            //! 当たり判定の通知 onTriggerEnter に OnInit で登録する。other は入った相手
            void OnTriggerEnter(NS::SceneActor* other);

            std::unique_ptr<GoalParams> m_params;
        };
    } // namespace Level
} // namespace GL
