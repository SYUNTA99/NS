#pragma once

#include "NSlib/Core/Math/Float.h"

namespace NS
{
    namespace Gfx
    {
        struct RenderSettings
        {
            Float3 lightDir{-0.3f, -1.0f, -0.2f};
            Float3 lightColor{1.0f, 1.0f, 1.0f};
            Float3 ambientColor{0.30f, 0.34f, 0.40f};
            Float3 groundColor{0.24f, 0.21f, 0.18f};
            float exposure = 1.35f;
        };
    }
}
