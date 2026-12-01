#pragma once

#include "NSlib/Core/Math.h"

namespace NS
{
    class CharaCtrl;
}

namespace GL
{
    namespace Player
    {
        //! 体の水平の速度を単位方向へ加速し、横滑りを減らす
        void Accelerate(
            NS::CharaCtrl* body, const NS::Vector3& direction, float turningDrag, float acceleration, float topSpeed,
            float dt) noexcept;

        void Decelerate(NS::CharaCtrl* body, float deceleration, float dt) noexcept;
    }
}
