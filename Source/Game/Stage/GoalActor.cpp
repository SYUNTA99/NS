#include "Game/Stage/GoalActor.h"

#include "Game/Player/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/SubObjs/SphereCollider.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"

namespace GL
{
    namespace Level
    {
        void GoalActor::OnInit()
        {
            CreateSubObj<NS::Collider, NS::SphereCollider>(m_collider);
            CreateSubObj(m_params);
            CreateSubObj(m_model);
        }

        void GoalActor::OnTriggerEnter(NS::SceneActor* other)
        {
            NS_ASSERT(Game, other != nullptr, "GoalActor: 入った相手が渡されていない");
            if (::PlayerActor* player = NS::Cast<::PlayerActor>(other))
            {
                player->OnGoal(m_params->FadeOutSeconds(), m_params->FadeInSeconds());
            }
        }

        NS_PLACEABLE(GoalActor, "ゴール")
    }
}
