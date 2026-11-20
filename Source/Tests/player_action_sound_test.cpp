#include "Game/PlayerActor.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/Asset/Sound.h"

#include <gtest/gtest.h>

TEST(PlayerActionSound, RepeatedGroundContactsKeepTheMinimumInterval)
{
    GL::Player::LandingActionGate landing;
    constexpr float step = 1.0f / 60.0f;
    constexpr float minInterval = 0.1f;

    landing.Request(minInterval);
    EXPECT_FALSE(landing.Advance(step));
    landing.Allow();
    landing.Request(minInterval);
    EXPECT_TRUE(landing.Advance(step));

    landing.Request(minInterval);
    EXPECT_FALSE(landing.Advance(step));
    for (int i = 0; i < 6; ++i)
    {
        EXPECT_FALSE(landing.Advance(step));
    }
    landing.Request(minInterval);
    EXPECT_TRUE(landing.Advance(step));
}

TEST(PlayerActionSound, ShippedActionsKeepTheOriginalSoundsAndVolumes)
{
    const auto player = NS::CreateActor<PlayerActor>();
    const NS::ActorAction* actions = player->ActorActionClassObj();
    ASSERT_NE(actions, nullptr);

    struct Cue
    {
        const char* action;
        const char* asset;
        float volume;
    };
    const Cue cues[] = {{"Land", "Assets/Sounds/land.wav", 0.5f},
                        {"Goal", "Assets/Sounds/goal.wav", 0.9f},
                        {"ReboundSound", "Assets/Sounds/rebound.wav", 0.7f},
                        {"ReboundSuccess1", "Assets/Sounds/rebound_success_1.wav", 0.7f},
                        {"ReboundSuccess2", "Assets/Sounds/rebound_success_2.wav", 0.7f},
                        {"ReboundSuccess3", "Assets/Sounds/rebound_success_3.wav", 0.7f}};
    for (const Cue& cue : cues)
    {
        SCOPED_TRACE(cue.action);
        const NS::ActorActionInfo* action = actions->FindAction(cue.action);
        ASSERT_NE(action, nullptr);
        ASSERT_FALSE(action->events.empty());
        EXPECT_EQ(action->events.front().start, 0);
        const NS::ActionSoundInfo* sound = action->events.front().item.As<NS::ActionSoundInfo>();
        ASSERT_NE(sound, nullptr);
        ASSERT_NE(sound->sound, nullptr);
        EXPECT_EQ(sound->sound->Path(), cue.asset);
        EXPECT_FLOAT_EQ(sound->volume, cue.volume);
    }
}
