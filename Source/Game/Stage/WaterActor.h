#pragma once

#include "Game/Stage/DeathZoneParams.h"
#include "NSlib/CoreObject/SceneActor.h"

class PlayerActor;

namespace GL
{
    namespace Level
    {
        class WaterActor : public NS::SceneActor
        {
        public:
            NS_REFLECT_BEGIN(WaterActor, NS::SceneActor)
            NS_SUBOBJ(m_params, "Params")
            NS_REFLECT_END()

            [[nodiscard]] DeathZoneParams& Params() noexcept { return *m_params; }
            [[nodiscard]] const DeathZoneParams& Params() const noexcept { return *m_params; }

            void OnTriggerEnter(NS::SceneActor* other) override;
            void OnTriggerStay(NS::SceneActor* other) override;

        protected:
            void OnInit() override;

        private:
            void SinkBodyBelowSurface(::PlayerActor* player);

            std::unique_ptr<DeathZoneParams> m_params;
        };
    }
}
