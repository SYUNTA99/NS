#pragma once

#include "Game/Stage/DeathZoneParams.h"
#include "NSlib/CoreObject/SceneActor.h"

class PlayerActor;

class WaterActor : public NS::SceneActor
{
public:
    NS_REFLECT_CLASS(WaterActor, NS::SceneActor)

    [[nodiscard]] DeathZoneParams& Params() noexcept { return *m_params; }
    [[nodiscard]] const DeathZoneParams& Params() const noexcept { return *m_params; }

    void OnTriggerEnter(NS::SceneActor* other) override;
    void OnTriggerStay(NS::SceneActor* other) override;

protected:
    void OnInit() override;

private:
    void SinkBodyBelowSurface(::PlayerActor* player);

    NS_SUBOBJ("Params", m_params);
    std::unique_ptr<DeathZoneParams> m_params;
};
