#pragma once

#include "Game/Stage/DeathZoneParams.h"
#include "NSlib/CoreObject/SceneActor.h"

namespace NS
{
    class BoxCollider;
}

class DeathZoneActor : public NS::SceneActor
{
public:
    NS_REFLECT_SUBOBJS(DeathZoneActor, NS::SceneActor)

    [[nodiscard]] DeathZoneParams& Params() noexcept { return *m_params; }
    [[nodiscard]] const DeathZoneParams& Params() const noexcept { return *m_params; }

    void OnTriggerEnter(NS::SceneActor* other) override;

protected:
    void OnInit() override;

private:
    NS::BoxCollider* m_box = nullptr;

    NS_SUBOBJ(DeathZoneParams, m_params, "Params");
};
