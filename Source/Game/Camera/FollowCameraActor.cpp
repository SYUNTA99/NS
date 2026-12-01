#include "Game/Camera/FollowCameraActor.h"

#include "Game/Player/PlayerActor.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"

namespace GL
{
    namespace Level
    {
        NS_PLACEABLE(FollowCameraActor, "追従カメラ")
        void FollowCameraActor::OnInit()
        {
            CreateSubObj(m_vcam);
            if (NS::Scene* scene = OwningScene())
            {
                scene->GetCameraManager()->AddVirtualCamera(m_vcam.get());
            }
        }

        void FollowCameraActor::OnStart()
        {
            NS::SceneActor::OnStart();
            m_vcam->ResetPose();
        }

        void FollowCameraActor::ResolveActorRefs()
        {
            const NS::SceneActor* target = OwningScene()->Actors().FindActor(m_vcam->TargetRef());
            const ::PlayerActor* player = NS::Cast<::PlayerActor>(target);
            m_vcam->SetTarget(target, player);
        }

        void FollowCameraActor::OnAppear()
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

        void FollowCameraActor::OnDisappear() noexcept
        {
            m_vcam->SetTargetHeightOffset(0.0f);
            m_vcam->ClearRebound();
            if (NS::Scene* scene = OwningScene())
            {
                scene->GetCameraManager()->SetVirtualCameraEnabled(m_vcam.get(), false);
            }
            NS::SceneActor::OnDisappear();
        }

        void FollowCameraActor::OnCourseStart()
        {
            m_vcam->ResetPose();
        }

        void FollowCameraActor::OnEndPlay()
        {
            NS::SceneActor::OnEndPlay();
            if (NS::Scene* scene = OwningScene())
            {
                scene->GetCameraManager()->RemoveVirtualCamera(m_vcam.get());
            }
        }
    }
}
