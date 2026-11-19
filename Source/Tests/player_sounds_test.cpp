#include "Game/Player/PlayerSounds.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/IGet/IGetAudio.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"

#include <gtest/gtest.h>

namespace
{
    // 音の部品も鳴らす先も持たないので、鳴らす関数は何もしない
    class SilentAudio final : public NS::IGetAudio
    {
    public:
        [[nodiscard]] NS::SoundObj* GetSound() const noexcept override { return nullptr; }
        [[nodiscard]] NS::Audio::SoundScene* GetSoundScene() const noexcept override { return nullptr; }
    };

    constexpr float k_Dt = 1.0f / 60.0f;
} // namespace

// 接地が細かく切れて着地が続いても、着地の音は最短の間隔をあけてからでないと次を頼まない
TEST(PlayerSoundsTest, LandingAgainWithinTheShortestIntervalDoesNotRequestTheSound)
{
    const SilentAudio audio;
    GL::Player::PlayerSounds sounds;
    ASSERT_EQ(NS::ApplyJsonFields(&sounds, nlohmann::json{{"着地の音の最短の間隔", 0.1f}}), 0u);

    sounds.AllowLand();
    sounds.RequestLand();
    EXPECT_TRUE(sounds.IsLandRequested());
    sounds.Update(&audio, k_Dt);

    sounds.AllowLand();
    sounds.RequestLand();
    EXPECT_FALSE(sounds.IsLandRequested());

    for (int i = 0; i < 7; ++i)
    {
        sounds.Update(&audio, k_Dt);
    }
    sounds.AllowLand();
    sounds.RequestLand();
    EXPECT_TRUE(sounds.IsLandRequested());
}

// 成功の音は、連続の成功の数の段階の欄から選ぶ。3 回目より後は 3 回目の欄、成功が無ければ鳴らす音は無い
TEST(PlayerSoundsTest, ReboundSuccessSoundFollowsTheChainStage)
{
    GL::Player::PlayerSounds sounds;
    // 段階の違いを見るだけなので、今ある別々の素材を 3 つの欄に入れる
    ASSERT_EQ(NS::ApplyJsonFields(&sounds,
                                  nlohmann::json{{"連続の成功 1 回目の音", "Assets/Sounds/land.wav"},
                                                 {"連続の成功 2 回目の音", "Assets/Sounds/jump.wav"},
                                                 {"連続の成功 3 回目からの音", "Assets/Sounds/goal.wav"}}),
              0u);

    EXPECT_EQ(sounds.ReboundSuccessSound(0), nullptr);
    ASSERT_NE(sounds.ReboundSuccessSound(1), nullptr);
    ASSERT_NE(sounds.ReboundSuccessSound(2), nullptr);
    ASSERT_NE(sounds.ReboundSuccessSound(3), nullptr);
    EXPECT_EQ(sounds.ReboundSuccessSound(1)->Path(), "Assets/Sounds/land.wav");
    EXPECT_EQ(sounds.ReboundSuccessSound(2)->Path(), "Assets/Sounds/jump.wav");
    EXPECT_EQ(sounds.ReboundSuccessSound(3)->Path(), "Assets/Sounds/goal.wav");
    EXPECT_EQ(sounds.ReboundSuccessSound(4), sounds.ReboundSuccessSound(3));
}
