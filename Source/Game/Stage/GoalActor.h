#pragma once

#include "Game/Stage/GoalParams.h"
#include "NSlib/CoreObject/SceneActor.h"

//! 自機の体が当たり判定内に入ったら自機の OnGoal を呼び、クリアの処理を自機と GameScene に任せるゴール
class GoalActor : public NS::SceneActor
{
public:
    NS_REFLECT_CLASS(GoalActor, NS::SceneActor)

    [[nodiscard]] GoalParams& Params() noexcept { return *m_params; }
    [[nodiscard]] const GoalParams& Params() const noexcept { return *m_params; }

    void OnTriggerEnter(NS::SceneActor* other) override;

protected:
    void OnInit() override;

private:
    NS_SUBOBJ("Params", m_params);
    std::unique_ptr<GoalParams> m_params;
};
