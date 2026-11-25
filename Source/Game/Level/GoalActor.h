#pragma once

#include "Game/Level/GoalParams.h"
#include "Game/Level/SensorKinds.h"
#include "NSlib/CoreObject/SceneActor.h"

namespace GL
{
    namespace Level
    {
        //! 自機の体との重なりで自機の OnGoal を呼び、クリアの処理を自機と GameScene に任せるゴール
        class GoalActor : public NS::SceneActor
        {
        public:
            NS_REFLECT_BEGIN(GoalActor, NS::SceneActor)
            NS_CLASSOBJ(m_params, "Params")
            NS_REFLECT_END()

            void OnSensorEnter(NS::HitSensor* self, NS::HitSensor* other) override;
            [[nodiscard]] GoalParams& Params() noexcept { return *m_params; }
            [[nodiscard]] const GoalParams& Params() const noexcept { return *m_params; }

        protected:
            void OnInit() override;

        private:
            NS::HitSensor* m_bodyHitSensor = nullptr; // 体のセンサー (非所有)。持つのは HitSensorsObj

            std::unique_ptr<GoalParams> m_params;
        };
    } // namespace Level
} // namespace GL
