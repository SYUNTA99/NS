#pragma once

#include "NSlib/Core/Math/Float.h"
#include "NSlib/Core/Math/Scalar.h"

namespace NS
{
    struct Matrix;
    struct Quaternion;

    struct Vector3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;

        constexpr Vector3() noexcept = default;
        constexpr Vector3(float xValue, float yValue, float zValue) noexcept : x(xValue), y(yValue), z(zValue) {}
        explicit constexpr Vector3(const Float3& value) noexcept : Vector3(value.x, value.y, value.z) {}

        [[nodiscard]] constexpr Float3 ToFloat3() const noexcept { return {x, y, z}; }
        [[nodiscard]] constexpr bool operator==(const Vector3&) const noexcept = default;
        [[nodiscard]] constexpr Vector3 operator-() const noexcept { return {-x, -y, -z}; }
        [[nodiscard]] constexpr Vector3 operator+(const Vector3& other) const noexcept
        {
            return {x + other.x, y + other.y, z + other.z};
        }
        [[nodiscard]] constexpr Vector3 operator-(const Vector3& other) const noexcept
        {
            return {x - other.x, y - other.y, z - other.z};
        }
        [[nodiscard]] constexpr Vector3 operator*(float factor) const noexcept { return {x * factor, y * factor, z * factor}; }
        [[nodiscard]] constexpr Vector3 operator*(const Vector3& other) const noexcept
        {
            return {x * other.x, y * other.y, z * other.z};
        }
        [[nodiscard]] constexpr Vector3 operator/(float divisor) const noexcept { return *this * (1.0f / divisor); }
        constexpr Vector3& operator+=(const Vector3& other) noexcept { return *this = *this + other; }
        constexpr Vector3& operator-=(const Vector3& other) noexcept { return *this = *this - other; }
        constexpr Vector3& operator*=(float factor) noexcept { return *this = *this * factor; }
        constexpr Vector3& operator/=(float divisor) noexcept { return *this = *this / divisor; }
        [[nodiscard]] friend constexpr Vector3 operator*(float factor, const Vector3& vector) noexcept
        {
            return vector * factor;
        }

        [[nodiscard]] float Dot(const Vector3& other) const noexcept;
        [[nodiscard]] Vector3 Cross(const Vector3& other) const noexcept;
        [[nodiscard]] float Length() const noexcept;
        [[nodiscard]] float LengthSquared() const noexcept;
        void Normalize() noexcept;

        [[nodiscard]] static Vector3 Min(const Vector3& a, const Vector3& b) noexcept;
        [[nodiscard]] static Vector3 Max(const Vector3& a, const Vector3& b) noexcept;
        [[nodiscard]] static float Distance(const Vector3& a, const Vector3& b) noexcept;
        [[nodiscard]] static float DistanceSquared(const Vector3& a, const Vector3& b) noexcept;
        [[nodiscard]] static Vector3 Lerp(const Vector3& from, const Vector3& to, float alpha) noexcept;
        [[nodiscard]] static Vector3 Transform(const Vector3& point, const Matrix& matrix) noexcept;
        [[nodiscard]] static Vector3 Transform(const Vector3& vector, const Quaternion& rotation) noexcept;
        [[nodiscard]] static Vector3 TransformNormal(const Vector3& direction, const Matrix& matrix) noexcept;

        static const Vector3 Zero;
        static const Vector3 One;
        static const Vector3 UnitX;
        static const Vector3 UnitY;
        static const Vector3 UnitZ;
        static const Vector3 Up;
        static const Vector3 Forward;
    };

    inline constexpr Vector3 Vector3::Zero{};
    inline constexpr Vector3 Vector3::One{1.0f, 1.0f, 1.0f};
    inline constexpr Vector3 Vector3::UnitX{1.0f, 0.0f, 0.0f};
    inline constexpr Vector3 Vector3::UnitY{0.0f, 1.0f, 0.0f};
    inline constexpr Vector3 Vector3::UnitZ{0.0f, 0.0f, 1.0f};
    inline constexpr Vector3 Vector3::Up = Vector3::UnitY;
    inline constexpr Vector3 Vector3::Forward = Vector3::UnitZ;

    [[nodiscard]] float Dot(const Vector3& a, const Vector3& b) noexcept;

    [[nodiscard]] Vector3 Cross(const Vector3& a, const Vector3& b) noexcept;

    [[nodiscard]] bool IsFinite(const Vector3& v) noexcept;

    [[nodiscard]] float MaxAbsComponent(const Vector3& v) noexcept;

    [[nodiscard]] bool IsNearlyZero(const Vector3& v, float toleranceSq = k_Epsilon * k_Epsilon) noexcept;

    //! 2 つの単位ベクトルがほぼ同じ向きか判定する
    [[nodiscard]] bool IsNearlyParallel(const Vector3& a, const Vector3& b, float tolerance = k_Epsilon) noexcept;

    [[nodiscard]] float HorizontalLengthSquared(const Vector3& v) noexcept;

    [[nodiscard]] float HorizontalLength(const Vector3& v) noexcept;

    [[nodiscard]] float DotHorizontal(const Vector3& a, const Vector3& b) noexcept;

    [[nodiscard]] Vector3 HorizontalPart(const Vector3& v) noexcept;

    //! XZ 平面上で from を Y 軸まわりに回して to へ重ねる角度
    [[nodiscard]] float SignedHorizontalAngle(const Vector3& from, const Vector3& to) noexcept;

    //! 2 つの単位ベクトルのなす角
    [[nodiscard]] float AngleBetweenUnit(const Vector3& a, const Vector3& b) noexcept;

    [[nodiscard]] bool IsNearlyZeroHorizontal(const Vector3& v, float toleranceSq = k_Epsilon * k_Epsilon) noexcept;

    [[nodiscard]] Vector3 UniformScale(float value) noexcept;

    [[nodiscard]] bool HasPositiveMagnitude(const Vector3& v, float minThresholdSq = k_Epsilon * k_Epsilon) noexcept;

    [[nodiscard]] bool HasPositiveMagnitudeHorizontal(const Vector3& v,
                                                             float minThresholdSq = k_Epsilon * k_Epsilon) noexcept;

    //! 長さが k_Epsilon 以下または非有限の場合は fallback を返す
    [[nodiscard]] Vector3 NormalizedOr(const Vector3& v, const Vector3& fallback) noexcept;

    //! v から単位法線 unitNormal 方向の成分を取り除いたベクトルを返す
    [[nodiscard]] Vector3 RejectUnit(const Vector3& v, const Vector3& unitNormal) noexcept;

    [[nodiscard]] bool TryNormalizeHorizontal(const Vector3& v, Vector3& outDirection) noexcept;

    //! 線分 p1-q1 と線分 p2-q2 の最も近い点どうしの距離の 2 乗
    [[nodiscard]] float SegmentSegmentDistanceSq(const Vector3& p1,
                                                        const Vector3& q1,
                                                        const Vector3& p2,
                                                        const Vector3& q2) noexcept;
}
