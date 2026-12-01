#pragma once

#include "NSlib/Core/Types.h"

namespace NS
{
    inline constexpr uint32 k_NoActorId = 0;

    struct ActorRef
    {
        uint32 id = 0;

        [[nodiscard]] constexpr bool IsSet() const noexcept { return id != 0; }

        [[nodiscard]] constexpr bool operator==(const ActorRef&) const noexcept = default;
    };
}
