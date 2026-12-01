#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"

#include <array>
#include <optional>

namespace NS
{
    namespace Gfx
    {
        struct EffectHandle
        {
            int32 value = -1;

            [[nodiscard]] bool IsValid() const noexcept { return value >= 0; }
        };

        struct EffectPlayDesc
        {
            Vector3 position{0.0f, 0.0f, 0.0f};
            Quaternion rotation = Quaternion::Identity;
            Vector3 scale{1.0f, 1.0f, 1.0f};
            std::array<std::optional<float>, 4>
                dynamicInputs{};
        };
    }
}
