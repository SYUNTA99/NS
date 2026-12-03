#pragma once

#include "NSlib/Core/Math/Float.h"

namespace NS
{
    namespace Phys
    {
        //! 頂点を CCW に並べる前提の 1 三角形
        struct Triangle
        {
            Float3 v0{};
            Float3 v1{};
            Float3 v2{};
        };
    }
}
