#include "Game/Level/TriggerActor.h"

#include "Game/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/ClassObjs/Collider.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/Phys/Capsule.h"

namespace GL
{
    namespace Level
    {
        void TriggerActor::CheckPlayer(::PlayerActor* player, const NS::Phys::Capsule& body)
        {
            NS_ASSERT(Game, player != nullptr, "CheckPlayer: 自機が渡されていない");
            const NS::Collider* collider = ColliderClassObj();
            if (collider == nullptr)
            {
                NS_LOG_ERROR(Game, "{} に当たり判定 (Collider) が無い。自機が入ったかを見ない", ClassName());
                return;
            }
            const bool inside = collider->OverlapsCapsule(TransformObj().WorldMatrix(), body);
            const bool wasInside = m_playerInside;
            // 呼ぶ前に書き直す。呼んだ先で自機が消えてコースがやり直されても、次のフレームの判定がずれない
            m_playerInside = inside;
            if (!inside)
            {
                return;
            }
            if (wasInside)
            {
                OnTriggerStay(player);
            }
            else
            {
                OnTriggerEnter(player);
            }
        }
    } // namespace Level
} // namespace GL
