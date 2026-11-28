#include "Game/Level/WaterActor.h"

#include "Game/Level/WaterSwell.h"
#include "Game/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/ClassObjs/BoxCollider.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"
#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/ClassObjs/Model.h"
#include "NSlib/CoreObject/ClassObjs/SoundObj.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"
#include "NSlib/Phys/Capsule.h"

#include <algorithm>

namespace GL
{
    namespace Level
    {
        void WaterActor::OnInit()
        {
            CreateClassObj(m_model);
            m_model->SetDrawsAfterSky();
            m_model->SetNeverCulled();
            // 水面を上下に包む箱。自機を押し戻さない。トリガーにするのは .actor の「トリガー」の項目
            // 入ったフレームも居続けるフレームも、体の下の端を水面と比べる
            NS::ColliderEvents& events = CreateClassObj<NS::Collider, NS::BoxCollider>(m_collider)->Events();
            events.onTriggerEnter.Subscribe([this](NS::SceneActor* other) { OnTriggerInside(other); });
            events.onTriggerStay.Subscribe([this](NS::SceneActor* other) { OnTriggerInside(other); });
            CreateClassObj(m_params);
            // エフェクトの部品は入るシーンと追従する先の姿勢を、音の部品は入るシーンを基底から、作る時に受ける
            CreateClassObj(m_effect);
            CreateClassObj(m_sound);
        }

        void WaterActor::OnTriggerInside(NS::SceneActor* other)
        {
            NS_ASSERT(Game, other != nullptr, "WaterActor: 入った相手が渡されていない");
            if (::PlayerActor* player = NS::Cast<::PlayerActor>(other))
            {
                SinkBodyBelowSurface(player);
            }
        }

        void WaterActor::SinkBodyBelowSurface(::PlayerActor* player)
        {
            NS_ASSERT(Game, player != nullptr, "箱に入った自機が渡されていない");
            NS_ASSERT(Game, OwningScene() != nullptr, "WaterActor: シーンに居ないのに自機が箱に入った");
            const NS::Phys::Capsule capsule = player->CharaCtrl().WorldCapsule();
            const NS::Phys::CapsuleSegment segment = NS::Phys::MakeCapsuleSegment(capsule);
            const NS::Vector3 center = (segment.a + segment.b) * 0.5f;
            const float bottom = std::min(segment.a.y, segment.b.y) - std::max(capsule.radius, 0.0f);
            const float timeSeconds = OwningScene()->GetSceneRenderer()->SceneTimeSeconds();
            const WaterSwell swell = ReadWaterSwell(m_model->MaterialField());
            const float surface = TransformObj().Position().y + WaterSwellHeight(swell, center.x, center.z, timeSeconds);
            if (bottom > surface)
            {
                return;
            }
            m_params->KillAndPlayEntry(this, player, NS::Vector3{center.x, surface, center.z});
        }

        NS_PLACEABLE(WaterActor, "水面")
    } // namespace Level
} // namespace GL
