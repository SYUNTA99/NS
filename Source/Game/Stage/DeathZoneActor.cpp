#include "Game/Stage/DeathZoneActor.h"

#include "Game/Player/PlayerActor.h"
#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/CoreObject/SubObjs/BoxCollider.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/EffectObj.h"
#include "NSlib/CoreObject/SubObjs/SoundObj.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/Phys/Capsule.h"

namespace GL
{
    namespace Level
    {
        void DeathZoneActor::OnInit()
        {
            m_box = CreateSubObj<NS::Collider, NS::BoxCollider>(m_collider);
            CreateSubObj(m_params);
            CreateSubObj(m_effect);
            CreateSubObj(m_sound);
        }

        void DeathZoneActor::OnTriggerEnter(NS::SceneActor* other)
        {
            NS_ASSERT(Game, other != nullptr, "DeathZoneActor: 入った相手が渡されていない");
            ::PlayerActor* player = NS::Cast<::PlayerActor>(other);
            if (player == nullptr)
            {
                return;
            }
            const NS::AABB bounds = NS::EnclosingAABB(m_box->WorldOBB(Transform().WorldMatrix()));
            const NS::Phys::CapsuleSegment segment = NS::Phys::MakeCapsuleSegment(player->CharaCtrl().WorldCapsule());
            const NS::Vector3 body = (segment.a + segment.b) * 0.5f;
            const NS::Vector3 surface{body.x, bounds.Center.y + bounds.Extents.y, body.z};
            m_params->KillAndPlayEntry(this, player, surface);
        }

        NS_PLACEABLE(DeathZoneActor, "落下死の範囲")
    }
}
