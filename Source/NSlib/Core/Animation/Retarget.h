#pragma once

#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Animation/Skeleton.h"

#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    namespace Anim
    {
        [[nodiscard]] std::string NormalizeBoneName(std::string_view raw);

        [[nodiscard]] std::vector<int> FindTrackBones(const AnimClip& clip, const Skeleton& skeleton);
    }
}
