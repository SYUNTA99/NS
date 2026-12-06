#pragma once

#include "Game/Camera/OrbitCamera.h"
#include "NSlib/CoreObject/SceneActor.h"

//! 中心の周りをゆっくり回るカメラ。タイトルとリザルトの背景を映す
class OrbitCameraActor : public NS::SceneActor
{
public:
    NS_REFLECT_BEGIN(OrbitCameraActor, NS::SceneActor)
    NS_SUBOBJ(m_vcam, "Vcam")
    NS_REFLECT_END()

    [[nodiscard]] OrbitCamera& Vcam() noexcept { return *m_vcam; }
    [[nodiscard]] const OrbitCamera& Vcam() const noexcept { return *m_vcam; }

    void OnStart() override;
    void OnEndPlay() override;

protected:
    void OnInit() override;
    void OnAppear() override;
    void OnDisappear() noexcept override;
    void OnFixedUpdate() override;

private:
    std::unique_ptr<OrbitCamera> m_vcam;
};
