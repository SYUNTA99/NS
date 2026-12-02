#pragma once

#include "NSlib/Core/Math/Scalar.h"
#include "NSlib/Core/Math/Vector3.h"

#include <DirectXMath.h>

namespace NS
{
    struct Quaternion
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 1.0f;

        constexpr Quaternion() noexcept = default;
        constexpr Quaternion(float xValue, float yValue, float zValue, float wValue) noexcept
            : x(xValue), y(yValue), z(zValue), w(wValue) {}
        explicit constexpr Quaternion(const DirectX::XMFLOAT4& value) noexcept
            : Quaternion(value.x, value.y, value.z, value.w) {}

        [[nodiscard]] constexpr bool operator==(const Quaternion&) const noexcept = default;
        [[nodiscard]] Quaternion operator*(const Quaternion& other) const noexcept;
        Quaternion& operator*=(const Quaternion& other) noexcept { return *this = *this * other; }
        [[nodiscard]] float Dot(const Quaternion& other) const noexcept;
        void Inverse(Quaternion& result) const noexcept;
        void Normalize() noexcept;
        [[nodiscard]] Vector3 ToEuler() const noexcept;

        [[nodiscard]] static Quaternion CreateFromAxisAngle(const Vector3& axis, float angle) noexcept;
        [[nodiscard]] static Quaternion CreateFromYawPitchRoll(float yaw, float pitch, float roll) noexcept;
        [[nodiscard]] static Quaternion CreateFromYawPitchRoll(const Vector3& angles) noexcept;
        [[nodiscard]] static Quaternion FromToRotation(const Vector3& from, const Vector3& to) noexcept;
        [[nodiscard]] static Quaternion Slerp(const Quaternion& from, const Quaternion& to, float alpha) noexcept;

        static const Quaternion Identity;
    };

    inline constexpr Quaternion Quaternion::Identity{};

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
