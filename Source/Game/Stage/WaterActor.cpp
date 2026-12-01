#include "Game/Stage/WaterActor.h"

#include "Game/Stage/WaterSwell.h"
#include "Game/Player/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/SubObjs/BoxCollider.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/EffectObj.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/SubObjs/SoundObj.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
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
            CreateSubObj(m_model);
            m_model->SetDrawsAfterSky();
            m_model->SetNeverCulled();
            CreateSubObj<NS::Collider, NS::BoxCollider>(m_collider);
            CreateSubObj(m_params);
            CreateSubObj(m_effect);
            CreateSubObj(m_sound);
        }

        void WaterActor::OnTriggerEnter(NS::SceneActor* other)
        {
            NS_ASSERT(Game, other != nullptr, "WaterActor: 入った相手が渡されていない");
            if (::PlayerActor* player = NS::Cast<::PlayerActor>(other))
            {
                SinkBodyBelowSurface(player);
            }
        }

        void WaterActor::OnTriggerStay(NS::SceneActor* other)
        {
            OnTriggerEnter(other);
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
            const float surface = Transform().Position().y + WaterSwellHeight(swell, center.x, center.z, timeSeconds);
            if (bottom > surface)
            {
                return;
            }
            m_params->KillAndPlayEntry(this, player, NS::Vector3{center.x, surface, center.z});
        }

        NS_PLACEABLE(WaterActor, "水面")
    }
}
