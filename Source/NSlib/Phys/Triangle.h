#pragma once

#include "NSlib/Core/Math.h"

namespace NS
{
    namespace Phys
    {
        //! 頂点を CCW に並べる前提の 1 三角形
        struct Triangle
        {
            Vector3 v0{0.0f, 0.0f, 0.0f};
            Vector3 v1{0.0f, 0.0f, 0.0f};
            Vector3 v2{0.0f, 0.0f, 0.0f};
        };
    }
}
