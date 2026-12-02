#include "NSlib/Core/Math/Quaternion.h"
#include "NSlib/Core/Math/Matrix.h"
#include "NSlib/Core/Math/Scalar.h"
#include "NSlib/Core/Math/detail/DirectXConversions.h"

#include <cmath>
#include <limits>

namespace NS
{
    using detail::Load;
    using detail::StoreQuaternion;

    Quaternion Quaternion::operator*(const Quaternion& other) const noexcept
    {
        return StoreQuaternion(DirectX::XMQuaternionMultiply(Load(*this), Load(other)));
    }

    float Quaternion::Dot(const Quaternion& other) const noexcept
    {
        return DirectX::XMVectorGetX(DirectX::XMQuaternionDot(Load(*this), Load(other)));
    }

    void Quaternion::Inverse(Quaternion& result) const noexcept
    {
        result = StoreQuaternion(DirectX::XMQuaternionInverse(Load(*this)));
    }

    void Quaternion::Normalize() noexcept { *this = StoreQuaternion(DirectX::XMQuaternionNormalize(Load(*this))); }

    Vector3 Quaternion::ToEuler() const noexcept
    {
        const Matrix basis = Matrix::CreateFromQuaternion(*this);
        const float horizontal = std::sqrt(basis._31 * basis._31 + basis._33 * basis._33);
        const float pitch = std::atan2(-basis._32, horizontal);
        if (horizontal <= 16.0f * std::numeric_limits<float>::epsilon())
        {
            return {pitch, 0.0f, std::atan2(-basis._21, basis._11)};
        }
        return {pitch, std::atan2(basis._31, basis._33), std::atan2(basis._12, basis._22)};
    }

    Quaternion Quaternion::CreateFromAxisAngle(const Vector3& axis, float angle) noexcept
    {
        return StoreQuaternion(DirectX::XMQuaternionRotationAxis(Load(axis), angle));
    }

    Quaternion Quaternion::CreateFromYawPitchRoll(float yaw, float pitch, float roll) noexcept
    {
        return StoreQuaternion(DirectX::XMQuaternionRotationRollPitchYaw(pitch, yaw, roll));
    }

    Quaternion Quaternion::CreateFromYawPitchRoll(const Vector3& angles) noexcept
    {
        return CreateFromYawPitchRoll(angles.y, angles.x, angles.z);
    }

    Quaternion Quaternion::FromToRotation(const Vector3& from, const Vector3& to) noexcept
    {
        const auto start = DirectX::XMVector3Normalize(Load(from));
        const auto end = DirectX::XMVector3Normalize(Load(to));
        const float dot = DirectX::XMVectorGetX(DirectX::XMVector3Dot(start, end));
        if (dot >= 1.0f)
        {
            return Identity;
        }

        if (dot <= -1.0f)
        {
            auto axis = DirectX::XMVector3Cross(start, Load(Vector3::UnitX));
            if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(axis)) <= std::numeric_limits<float>::epsilon())
            {
                axis = DirectX::XMVector3Cross(start, Load(Vector3::Up));
            }
            return StoreQuaternion(DirectX::XMQuaternionRotationAxis(axis, k_Pi));
        }

        const auto cross = DirectX::XMVector3Cross(start, end);
        const float scale = std::sqrt(2.0f * (1.0f + dot));
        return StoreQuaternion(DirectX::XMVectorSetW(DirectX::XMVectorDivide(cross, DirectX::XMVectorReplicate(scale)),
                                                      0.5f * scale));
    }

    Quaternion Quaternion::Slerp(const Quaternion& from, const Quaternion& to, float alpha) noexcept
    {
        return StoreQuaternion(DirectX::XMQuaternionSlerp(Load(from), Load(to), alpha));
    }

    Quaternion EulerDegreesToQuaternion(const Vector3& eulerDegrees) noexcept
    {
        return Quaternion::CreateFromYawPitchRoll(Vector3{
            DegreesToRadians(eulerDegrees.x), DegreesToRadians(eulerDegrees.y), DegreesToRadians(eulerDegrees.z)});
    }

    Vector3 QuaternionToEulerDegrees(const Quaternion& rotation) noexcept
    {
        const Vector3 euler = rotation.ToEuler();
        return Vector3{RadiansToDegrees(euler.x), RadiansToDegrees(euler.y), RadiansToDegrees(euler.z)};
    }

    Quaternion TurnUpTo(const Vector3& direction) noexcept
    {
        return Quaternion::FromToRotation(Vector3{0.0f, 1.0f, 0.0f}, direction);
    }

    Quaternion TurnNormalTo(const Vector3& direction) noexcept
    {
        return Quaternion::FromToRotation(Vector3{0.0f, 0.0f, 1.0f}, direction);
    }
}
