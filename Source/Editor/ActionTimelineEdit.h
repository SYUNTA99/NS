#pragma once

#include "Editor/Timeline.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"

#include <cstddef>

namespace NS
{
    namespace Ed
    {
        std::size_t AddActionEvent(ActorActionInfo& action, const ActionEventInfo& item, int start);

        bool RemoveActionEvent(ActorActionInfo& action, std::size_t row) noexcept;

        [[nodiscard]] TimelineFrameRange ActionFrameRange(const ActorActionInfo& action) noexcept;
    }
}
