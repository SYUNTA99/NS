#include "Game/Camera/OrbitCameraActor.h"

#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"

NS_PLACEABLE(OrbitCameraActor, "回るカメラ")

void OrbitCameraActor::OnInit()
{
    CreateSubObj(m_vcam);
    if (NS::Scene* scene = OwningScene())
    {
        scene->GetCameraManager()->AddVirtualCamera(m_vcam.get());
    }
}

void OrbitCameraActor::OnStart()
{
    NS::SceneActor::OnStart();
    m_vcam->ResetPose();
}

void OrbitCameraActor::OnAppear()
{
    NS::SceneActor::OnAppear();
    if (IsAppeared())
    {
        if (NS::Scene* scene = OwningScene())
        {
            scene->GetCameraManager()->SetVirtualCameraEnabled(m_vcam.get(), true);
        }
    }
}

void OrbitCameraActor::OnDisappear() noexcept
{
    if (NS::Scene* scene = OwningScene())
    {
        scene->GetCameraManager()->SetVirtualCameraEnabled(m_vcam.get(), false);
    }
    NS::SceneActor::OnDisappear();
}

void OrbitCameraActor::OnFixedUpdate()
{
    NS::SceneActor::OnFixedUpdate();
    m_vcam->Advance();
}

void OrbitCameraActor::OnEndPlay()
{
    NS::SceneActor::OnEndPlay();
    if (NS::Scene* scene = OwningScene())
    {
        scene->GetCameraManager()->RemoveVirtualCamera(m_vcam.get());
    }
}
