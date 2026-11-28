#include "Game/Level/DeathZoneActor.h"

#include "Game/PlayerActor.h"
#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/CoreObject/ClassObjs/BoxCollider.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"
#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/ClassObjs/SoundObj.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/Phys/Capsule.h"

namespace GL
{
    namespace Level
    {
        void DeathZoneActor::OnInit()
        {
            // 自機を押し戻さない。トリガーにするのは .actor の「トリガー」の項目
            m_box = CreateClassObj<NS::Collider, NS::BoxCollider>(m_collider);
            m_box->Events().onTriggerEnter.Subscribe([this](NS::SceneActor* other) { OnTriggerEnter(other); });
            CreateClassObj(m_params);
            // エフェクトの部品は入るシーンと追従する先の姿勢を、音の部品は入るシーンを基底から、作る時に受ける
            CreateClassObj(m_effect);
            CreateClassObj(m_sound);
        }

        void DeathZoneActor::OnTriggerEnter(NS::SceneActor* other)
        {
            NS_ASSERT(Game, other != nullptr, "DeathZoneActor: 入った相手が渡されていない");
            ::PlayerActor* player = NS::Cast<::PlayerActor>(other);
            if (player == nullptr)
            {
                return;
            }
            // エフェクトは、入った体の真下 (真上) の、範囲の上面に出す。
            // 形は消える前に読む。知らせを受けた自機は、その場で消える
            const NS::AABB bounds = NS::EnclosingAABB(m_box->WorldOBB(TransformObj().WorldMatrix()));
            const NS::Phys::CapsuleSegment segment = NS::Phys::MakeCapsuleSegment(player->CharaCtrl().WorldCapsule());
            const NS::Vector3 body = (segment.a + segment.b) * 0.5f;
            const NS::Vector3 surface{body.x, bounds.Center.y + bounds.Extents.y, body.z};
            m_params->KillAndPlayEntry(this, player, surface);
        }

        NS_PLACEABLE(DeathZoneActor, "落下死の範囲")
    } // namespace Level
} // namespace GL
