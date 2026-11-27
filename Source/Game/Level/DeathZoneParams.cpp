#include "Game/Level/DeathZoneParams.h"

#include "Game/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/ClassObjs/SoundObj.h"
#include "NSlib/CoreObject/SceneActor.h"

namespace GL
{
    namespace Level
    {
        void DeathZoneParams::KillAndPlayEntry(const NS::SceneActor* owner,
                                               ::PlayerActor* player,
                                               const NS::Vector3& position) const
        {
            NS_ASSERT(Game, owner != nullptr, "音とエフェクトを出すアクターが渡されていない");
            NS_ASSERT(Game, player != nullptr, "入った自機が渡されていない");
            player->OnInstantDeath(RestartDelayFrames());
            // 空の欄は鳴らさず、出さない
            if (NS::SoundObj* sound = owner->GetSound())
            {
                (void)sound->Play(m_enterSound, m_enterVolume, false);
            }
            if (NS::EffectObj* effect = owner->GetEffect())
            {
                (void)effect->Play(m_enterEffect, position);
            }
        }
    } // namespace Level
} // namespace GL
