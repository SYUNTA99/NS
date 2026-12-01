#pragma once

#include "NSlib/Core/Math.h"

namespace GL
{
    namespace Level
    {
        struct ReboundPreviewLook
        {
            float assignedLength = 1.6f;
            float choiceLength = 1.0f;
            //! 矢じりの線の長さが、画面に映った矢印の長さに占める割合
            float headLengthRatio = 0.3f;
            float headAngleDegrees = 30.0f;
            NS::Color assignedColor{1.0f, 1.0f, 1.0f, 0.95f};
            //! 当て方で決まる反発方向が表の向きにそろう時の、その矢印の色
            NS::Color assignedOnTableColor{1.0f, 0.9f, 0.0f, 0.95f};
            NS::Color choiceColor{1.0f, 1.0f, 1.0f, 0.5f};
        };
    }
}
