#include "Game/Level/WaterActor.h"

#include "Game/Level/SensorKinds.h"
#include "Game/Level/WaterSwell.h"
#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/ClassObjs/HitSensorsObj.h"
#include "NSlib/CoreObject/ClassObjs/Model.h"
#include "NSlib/CoreObject/ClassObjs/SoundObj.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/HitSensorDirector.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"

namespace GL
{
    namespace Level
    {
        void WaterActor::OnInit()
        {
            CreateClassObj(m_model);
            m_model->SetDrawsAfterSky();
            m_model->SetNeverCulled();
            // 水面を上下に包む箱。大きさは .actor の hitSensors の値
            CreateClassObj(m_hitSensors);
            m_bodyHitSensor = m_hitSensors->AddShape(this, "Body", SensorKind::Area, NS::HitSensorShape::Box);
            CreateClassObj(m_params);
            // エフェクトの部品は入るシーンと追従する先の姿勢を、音の部品は入るシーンを基底から、作る時に受ける
            CreateClassObj(m_effect);
            CreateClassObj(m_sound);
        }

        void WaterActor::OnSensorEnter(NS::HitSensor* self, NS::HitSensor* other)
        {
            SinkBodyBelowSurface(self, other);
        }

        void WaterActor::OnSensorStay(NS::HitSensor* self, NS::HitSensor* other)
        {
            SinkBodyBelowSurface(self, other);
        }

        void WaterActor::SinkBodyBelowSurface([[maybe_unused]] NS::HitSensor* self, NS::HitSensor* other)
        {
            NS_ASSERT(Game, self != nullptr && other != nullptr, "重なったセンサーが渡されていない");
            if (!IsSensorKind(other, SensorKind::PlayerBody))
            {
                return;
            }
            const NS::SensorVolume body = NS::HitSensorDirector::VolumeOf(other);
            const NS::AABB bounds = body.Bounds();
            const NS::Vector3 center = body.Center();
            NS_ASSERT(Game, OwningScene() != nullptr, "WaterActor: シーンに居ないのにセンサーが重なった");
            const float timeSeconds = OwningScene()->GetSceneRenderer()->SceneTimeSeconds();
            const WaterSwell swell = ReadWaterSwell(m_model->MaterialField());
            const float surface = TransformObj().Position().y + WaterSwellHeight(swell, center.x, center.z, timeSeconds);
            if (bounds.Center.y - bounds.Extents.y > surface)
            {
                return;
            }
            (void)m_params->KillAndPlayEntry(this, other, NS::Vector3{center.x, surface, center.z});
        }

        NS_PLACEABLE(WaterActor, "水面")
    } // namespace Level
} // namespace GL
