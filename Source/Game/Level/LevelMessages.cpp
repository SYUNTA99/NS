#include "Game/Level/LevelMessages.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/ClassObjs/HitReaction.h"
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

        float HitOwnerValue(const NS::HitOwnerInfo& item, std::string_view name, float fallback)
        {
            const std::map<std::string, float, std::less<>>::const_iterator found = item.values.find(name);
            if (found == item.values.end())
            {
                NS_LOG_WARN(Game, "束の項目 {} に値 {} が無いので {} を使う", item.name, name, fallback);
                return fallback;
            }
            return found->second;
        }

        int HitOwnerFrames(const NS::HitOwnerInfo& item, std::string_view name, int fallback)
        {
            const float value = HitOwnerValue(item, name, static_cast<float>(fallback));
            // int の最大を float にすると 2^31 に丸まるので、その値は等号でも断る
            if (!std::isfinite(value) || value < 0.0f || value >= static_cast<float>(std::numeric_limits<int>::max()))
            {
                NS_LOG_WARN(
                    Game, "束の項目 {} の値 {} が 0 以上の int のフレーム数でないので {} を使う", item.name, name, fallback);
                return fallback;
            }
            return static_cast<int>(value);
        }
    } // namespace Level
} // namespace GL
