#include "Game/Level/LevelMessages.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <cmath>
#include <functional>
#include <limits>
#include <map>

namespace GL
{
    namespace Level
    {
        bool SendMsgInstantDeath(NS::HitSensor* receiver, NS::HitSensor* sender, int restartDelayFrames)
        {
            NS_ASSERT(Game, receiver != nullptr && sender != nullptr, "知らせの受け手か送り手のセンサーが無い");
            return NS::SendMsg(MsgInstantDeath{restartDelayFrames}, receiver, sender);
        }

        bool SendMsgGoal(NS::HitSensor* receiver, NS::HitSensor* sender, float fadeOutSeconds, float fadeInSeconds)
        {
            NS_ASSERT(Game, receiver != nullptr && sender != nullptr, "知らせの受け手か送り手のセンサーが無い");
            return NS::SendMsg(MsgGoal{fadeOutSeconds, fadeInSeconds}, receiver, sender);
        }

        bool SendMsgCourseStart(NS::SceneActor* receiver)
        {
            NS_ASSERT(Game, receiver != nullptr, "知らせの受け手が無い");
            return NS::SendMsgToActor(MsgCourseStart{}, receiver);
        }

        bool SendMsgCourseRestart(NS::SceneActor* receiver)
        {
            NS_ASSERT(Game, receiver != nullptr, "知らせの受け手が無い");
            return NS::SendMsgToActor(MsgCourseRestart{}, receiver);
        }

        bool SendMsgInputLock(NS::SceneActor* receiver, bool locked)
        {
            NS_ASSERT(Game, receiver != nullptr, "知らせの受け手が無い");
            return NS::SendMsgToActor(MsgInputLock{locked}, receiver);
        }

    } // namespace Level
} // namespace GL
