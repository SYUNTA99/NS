#include "Game/Player/ImpactEffects.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "TestEffectActor.h"

#include <gtest/gtest.h>

#include <memory>

// 自機のエフェクトの部品が、連続の成功の数から飛び出しのエフェクトの大きさを選ぶ所を縛る

// 飛び出しの大きさの倍率は、連続の成功の数の段階の欄から選ぶ。3 回目より後は 3 回目の欄、成功が無ければ 1
TEST(ImpactEffectsTest, FlightScaleFollowsTheChainStage)
{
    // 部品は作る時に、エフェクト・カメラ・地形を問う先を受ける。アクターは 3 つとも継いでいる
    const std::unique_ptr<TestEffectActor> actor = NS::CreateActor<TestEffectActor>();
    ASSERT_NE(actor, nullptr);
    GL::Player::ImpactEffects effects{actor.get(), actor.get(), actor.get()};
    ASSERT_EQ(NS::ApplyJsonFields(&effects,
                                  nlohmann::json{{"連続の成功 1 回目の飛び出しの大きさの倍率", 1.1f},
                                                 {"連続の成功 2 回目の飛び出しの大きさの倍率", 1.2f},
                                                 {"連続の成功 3 回目からの飛び出しの大きさの倍率", 1.3f}}),
              0u);

    EXPECT_FLOAT_EQ(effects.FlightScale(0), 1.0f);
    EXPECT_FLOAT_EQ(effects.FlightScale(1), 1.1f);
    EXPECT_FLOAT_EQ(effects.FlightScale(2), 1.2f);
    EXPECT_FLOAT_EQ(effects.FlightScale(3), 1.3f);
    EXPECT_FLOAT_EQ(effects.FlightScale(4), 1.3f);
}
