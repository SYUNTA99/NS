#include "Game/Level/GoalActor.h"

#include "Game/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/ClassObjs/Model.h"
#include "NSlib/CoreObject/ClassObjs/SphereCollider.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"

namespace GL
{
    namespace Level
    {
        void GoalActor::OnInit()
        {
            // ゴールの球に自機の体が入れば触れたとみなす。押し戻さないのでトリガーにする
            CreateClassObj<NS::Collider, NS::SphereCollider>(m_collider)->SetIsTrigger(true);
            CreateClassObj(m_params);
            CreateClassObj(m_model);
        }

        void GoalActor::OnTriggerEnter(::PlayerActor* player)
        {
            NS_ASSERT(Game, player != nullptr, "入った自機が渡されていない");
            // 入った時に 1 回呼ぶ。クリアの流れはやり直しで自機を出現位置へ戻すので、中に居続けはしない
            player->OnGoal(m_params->FadeOutSeconds(), m_params->FadeInSeconds());
        }

        NS_PLACEABLE(GoalActor, "ゴール")
    } // namespace Level
} // namespace GL
