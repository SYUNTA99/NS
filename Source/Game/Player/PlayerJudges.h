#pragma once

#include "NSlib/Core/Math.h"

namespace GL
{
    namespace Player
    {
        [[nodiscard]] inline bool JudgeJump(
            bool grounded, int coyoteRemaining, int jumpsRemaining, bool pressed, int bufferRemaining) noexcept
        {
            return (grounded || coyoteRemaining > 0) && jumpsRemaining > 0 && (pressed || bufferRemaining > 0);
        }

        [[nodiscard]] inline bool JudgeLedgeGrab(bool grounded, float verticalVelocity) noexcept
        {
            return !grounded && !NS::IsPositive(verticalVelocity);
        }

        [[nodiscard]] inline bool IsLedgeTopInBand(float handY, float top, float belowHand, float aboveHand) noexcept
        {
            return top >= handY - belowHand && top <= handY + aboveHand;
        }

        //! 入力があり、入力の水平の向きへの水平の速度の成分が threshold 未満かを返す
        [[nodiscard]] inline bool JudgeBrake(bool hasInput,
                                             const NS::Vector3& desiredDirection,
                                             const NS::Vector3& lateralVelocity,
                                             float threshold) noexcept
        {
            NS::Vector3 direction{};
            if (!hasInput || !NS::TryNormalizeHorizontal(desiredDirection, direction))
            {
                return false;
            }
            return NS::DotHorizontal(direction, lateralVelocity) < threshold;
        }

        [[nodiscard]] inline bool JudgeLand(bool grounded, float verticalVelocity) noexcept
        {
            return grounded && !NS::IsPositive(verticalVelocity);
        }

        [[nodiscard]] inline bool JudgeMoveInput(float speedScale01, float deadzone) noexcept
        {
            return speedScale01 >= deadzone;
        }

        [[nodiscard]] inline bool JudgeStopped(const NS::Vector3& lateralVelocity) noexcept
        {
            return lateralVelocity.x == 0.0f && lateralVelocity.z == 0.0f;
        }
    }
}
