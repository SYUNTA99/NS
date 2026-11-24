#include "Game/Level/FollowCameraActor.h"

#include "Game/Level/LevelMessages.h"
#include "Game/PlayerActor.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"

namespace GL
{
    namespace Level
    {
        NS_PLACEABLE(FollowCameraActor, "追従カメラ")
        void FollowCameraActor::OnInit()
        {
            CreateClassObj(m_vcam);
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
            // 状態を渡す相手は今は自機だけ。実行時型情報を切っているので、型で確かめてから口へ変える
            const IGetCameraTarget* state = NS::Cast<::PlayerActor>(target);
            m_vcam->SetTarget(target, state);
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

        bool FollowCameraActor::ReceiveMsg(const NS::Message& msg, NS::HitSensor* sender, NS::HitSensor* receiver)
        {
            (void)sender;
            (void)receiver;
            if (NS::IsMsg<MsgCourseStart>(msg))
            {
                m_vcam->ResetPose();
                return true;
            }
            return false;
        }

        void FollowCameraActor::OnEndPlay()
        {
            NS::SceneActor::OnEndPlay();
            if (NS::Scene* scene = OwningScene())
            {
                scene->GetCameraManager()->RemoveVirtualCamera(m_vcam.get());
            }
        }
    } // namespace Level
} // namespace GL
