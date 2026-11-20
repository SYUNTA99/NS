#include "Game/Player/PlayerActionEffects.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"

#include <gtest/gtest.h>

// 自機のエフェクトの部品が、連続の成功の数から飛び出しのエフェクトの大きさを選ぶ所を縛る

// 飛び出しの大きさの倍率は、連続の成功の数の段階の欄から選ぶ。3 回目より後は 3 回目の欄、成功が無ければ 1
TEST(PlayerActionEffectsTest, FlightScaleFollowsTheChainStage)
{
    GL::Player::ReboundFlightItem effects;
    ASSERT_EQ(NS::ApplyReflectedFields(&effects, *GL::Player::ReboundFlightItem::StaticReflection(),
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
