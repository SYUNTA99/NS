#pragma once

#include "Game/Camera/ThirdPersonFollow.h"
#include "NSlib/CoreObject/SceneActor.h"

namespace GL
{
    namespace Level
    {
        class FollowCameraActor : public NS::SceneActor
        {
        public:
            NS_REFLECT_BEGIN(FollowCameraActor, NS::SceneActor)
            NS_SUBOBJ(m_vcam, "Vcam")
            NS_REFLECT_END()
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
            std::unique_ptr<ThirdPersonFollow> m_vcam;
        };
    }
}
