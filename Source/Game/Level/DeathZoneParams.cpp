#include "Game/Level/DeathZoneParams.h"

#include "Game/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/ClassObjs/SoundObj.h"
#include "NSlib/CoreObject/SceneActor.h"

namespace GL
{
    namespace Level
    {
        bool DeathZoneParams::KillAndPlayEntry(const NS::SceneActor* owner,
                                               NS::HitSensor* other,
                                               const NS::Vector3& position) const
        {
            NS_ASSERT(Game, owner != nullptr, "音とエフェクトを出すアクターが渡されていない");
            NS_ASSERT(Game, other != nullptr, "重なったセンサーが渡されていない");
            // 自機でない時と、外したセンサーの時は、死んでいないので何も出さない
            ::PlayerActor* player = NS::Cast<::PlayerActor>(other->Host());
            if (player == nullptr || !other->IsValid())
            {
                return false;
            }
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
            return true;
        }
    } // namespace Level
} // namespace GL
