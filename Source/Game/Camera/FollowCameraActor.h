#pragma once

#include "Game/Camera/ThirdPersonFollow.h"
#include "NSlib/CoreObject/SceneActor.h"

class FollowCameraActor : public NS::SceneActor
{
public:
    NS_REFLECT_CLASS(FollowCameraActor, NS::SceneActor)
    [[nodiscard]] ThirdPersonFollow& Vcam() noexcept { return *m_vcam; }
    [[nodiscard]] const ThirdPersonFollow& Vcam() const noexcept { return *m_vcam; }
    void OnEndPlay() override;
    void ResolveActorRefs() override;
    void OnCourseStart();

protected:
    void OnInit() override;
    void OnStart() override;
    void OnAppear() override;
    void OnDisappear() noexcept override;

private:
    NS_SUBOBJ("Vcam", m_vcam);
    std::unique_ptr<ThirdPersonFollow> m_vcam;
};
