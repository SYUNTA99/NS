#pragma once

#include "NSlib/Core/Math/Scalar.h"
#include "NSlib/Core/Math/Vector3.h"

#include <SimpleMath.h>

namespace NS
{
    using Quaternion = DirectX::SimpleMath::Quaternion;

    //! 度の Euler 角を Quaternion へ変換する
    [[nodiscard]] inline Quaternion EulerDegreesToQuaternion(const Vector3& eulerDegrees) noexcept
    {
        return Quaternion::CreateFromYawPitchRoll(Vector3{
            DegreesToRadians(eulerDegrees.x), DegreesToRadians(eulerDegrees.y), DegreesToRadians(eulerDegrees.z)});
    }

    //! Quaternion を度の Euler 角へ変換する
    [[nodiscard]] inline Vector3 QuaternionToEulerDegrees(const Quaternion& rotation) noexcept
    {
        const Vector3 euler = rotation.ToEuler();
        return Vector3{RadiansToDegrees(euler.x), RadiansToDegrees(euler.y), RadiansToDegrees(euler.z)};
    }

    [[nodiscard]] inline Quaternion TurnUpTo(const Vector3& direction) noexcept
    {
        return Quaternion::FromToRotation(Vector3{0.0f, 1.0f, 0.0f}, direction);
    }

    [[nodiscard]] inline Quaternion TurnNormalTo(const Vector3& direction) noexcept
    {
        return Quaternion::FromToRotation(Vector3{0.0f, 0.0f, 1.0f}, direction);
    }
}
