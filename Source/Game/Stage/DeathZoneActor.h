#pragma once

#include "Game/Stage/DeathZoneParams.h"
#include "NSlib/CoreObject/SceneActor.h"

namespace NS
{
    class BoxCollider;
}

namespace GL
{
    namespace Level
    {
        class DeathZoneActor : public NS::SceneActor
        {
        public:
            NS_REFLECT_BEGIN(DeathZoneActor, NS::SceneActor)
            NS_SUBOBJ(m_params, "Params")
            NS_REFLECT_END()

            [[nodiscard]] DeathZoneParams& Params() noexcept { return *m_params; }
            [[nodiscard]] const DeathZoneParams& Params() const noexcept { return *m_params; }

            void OnTriggerEnter(NS::SceneActor* other) override;

        protected:
            void OnInit() override;

        private:
            NS::BoxCollider* m_box = nullptr;

            std::unique_ptr<DeathZoneParams> m_params;
        };
    }
}
