#include "Game/Level/GoalActor.h"

#include "Game/PlayerActor.h"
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
            // ゴールの球に自機の体が入れば触れたとみなす。トリガーにするのは .actor の「トリガー」の項目
            CreateSubObj<NS::Collider, NS::SphereCollider>(m_collider);
            CreateSubObj(m_params);
            CreateSubObj(m_model);
        }

        void GoalActor::OnTriggerEnter(NS::SceneActor* other)
        {
            NS_ASSERT(Game, other != nullptr, "GoalActor: 入った相手が渡されていない");
            // 入った時に 1 回呼ぶ。クリアの流れはやり直しで自機を出現位置へ戻すので、中に居続けはしない
            if (::PlayerActor* player = NS::Cast<::PlayerActor>(other))
            {
                player->OnGoal(m_params->FadeOutSeconds(), m_params->FadeInSeconds());
            }
        }

        NS_PLACEABLE(GoalActor, "ゴール")
    } // namespace Level
} // namespace GL
