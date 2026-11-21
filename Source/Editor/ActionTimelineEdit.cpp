#include "Editor/ActionTimelineEdit.h"

#include <algorithm>
#include <limits>

namespace NS
{
    namespace Ed
    {
        std::size_t AddActionEvent(ActorActionInfo& action, const ActionEventInfo& item, int start)
        {
            ActorActionEvent event;
            event.item = item;
            event.start = std::max(start, 0);
            action.events.push_back(event);
            return action.events.size() - 1;
        }

        bool RemoveActionEvent(ActorActionInfo& action, std::size_t row) noexcept
        {
            if (row >= action.events.size())
            {
                return false;
            }
            action.events.erase(action.events.begin() + static_cast<std::ptrdiff_t>(row));
            return true;
        }

        TimelineFrameRange ActionFrameRange(const ActorActionInfo& action) noexcept
        {
            TimelineFrameRange range;
            const auto include = [&range](int start, int length) {
                range.first = std::min(range.first, start);
                // 長さ 1 の事象は始まりのフレームだけを占める
                const int64 last = static_cast<int64>(start) + std::max(length, 1) - 1;
                range.last = std::max(range.last, static_cast<int>(std::min<int64>(last, std::numeric_limits<int>::max())));
            };
            for (const ActorActionEvent& event : action.events)
            {
                include(event.start, event.length);
            }
            for (const ActionSensorEvent& sensor : action.sensors)
            {
                include(sensor.start, sensor.length);
            }
            // 長さを決めた動作は、事象が無くても状態の終わりまでを見せる
            if (action.kind == ActionKind::Action && action.length > 0)
            {
                range.last = std::max(range.last, action.length - 1);
            }
            if (action.kind == ActionKind::Cue && action.hitStopFrames > 0)
            {
                include(0, action.hitStopFrames);
            }
            return range;
        }
    } // namespace Ed
} // namespace NS
