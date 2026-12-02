#pragma once

#include "NSlib/Core/Math/Scalar.h"

#include <SimpleMath.h>
#include <algorithm>
#include <cmath>

namespace NS
{
    using Vector3 = DirectX::SimpleMath::Vector3;

    [[nodiscard]] inline float Dot(const Vector3& a, const Vector3& b) noexcept
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    [[nodiscard]] inline Vector3 Cross(const Vector3& a, const Vector3& b) noexcept
    {
        return Vector3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    [[nodiscard]] inline bool IsFinite(const Vector3& v) noexcept
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }

    [[nodiscard]] inline float MaxAbsComponent(const Vector3& v) noexcept
    {
        return std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)});
    }

    [[nodiscard]] inline bool IsNearlyZero(const Vector3& v, float toleranceSq = k_Epsilon * k_Epsilon) noexcept
    {
        return v.LengthSquared() < toleranceSq;
    }

    //! 2 つの単位ベクトルがほぼ同じ向きか判定する
    [[nodiscard]] inline bool IsNearlyParallel(const Vector3& a, const Vector3& b, float tolerance = k_Epsilon) noexcept
    {
        return Dot(a, b) > 1.0f - tolerance;
    }

    [[nodiscard]] inline float HorizontalLengthSquared(const Vector3& v) noexcept
    {
        return v.x * v.x + v.z * v.z;
    }

    [[nodiscard]] inline float HorizontalLength(const Vector3& v) noexcept
    {
        return std::sqrt(HorizontalLengthSquared(v));
    }

    [[nodiscard]] inline float DotHorizontal(const Vector3& a, const Vector3& b) noexcept
    {
        return a.x * b.x + a.z * b.z;
    }

    [[nodiscard]] inline Vector3 HorizontalPart(const Vector3& v) noexcept
    {
        return Vector3{v.x, 0.0f, v.z};
    }

    //! XZ 平面上で from を Y 軸まわりに回して to へ重ねる角度
    [[nodiscard]] inline float SignedHorizontalAngle(const Vector3& from, const Vector3& to) noexcept
    {
        return std::atan2(from.z * to.x - from.x * to.z, DotHorizontal(from, to));
    }

    //! 2 つの単位ベクトルのなす角
    [[nodiscard]] inline float AngleBetweenUnit(const Vector3& a, const Vector3& b) noexcept
    {
        return std::acos(std::clamp(Dot(a, b), -1.0f, 1.0f));
    }

    [[nodiscard]] inline bool IsNearlyZeroHorizontal(const Vector3& v, float toleranceSq = k_Epsilon * k_Epsilon) noexcept
    {
        return HorizontalLengthSquared(v) < toleranceSq;
    }

    [[nodiscard]] inline Vector3 UniformScale(float value) noexcept
    {
        return Vector3{value, value, value};
    }

    [[nodiscard]] inline bool HasPositiveMagnitude(const Vector3& v, float minThresholdSq = k_Epsilon * k_Epsilon) noexcept
    {
        return HasPositiveMagnitude(v.LengthSquared(), minThresholdSq);
    }

    [[nodiscard]] inline bool HasPositiveMagnitudeHorizontal(const Vector3& v,
                                                             float minThresholdSq = k_Epsilon * k_Epsilon) noexcept
    {
        return HasPositiveMagnitude(HorizontalLengthSquared(v), minThresholdSq);
    }

    //! 長さが k_Epsilon 以下または非有限の場合は fallback を返す
    [[nodiscard]] inline Vector3 NormalizedOr(const Vector3& v, const Vector3& fallback) noexcept
    {
        const float length = v.Length();
        if (!HasPositiveMagnitude(length))
        {
            return fallback;
        }
        return v / length;
    }

    //! v から単位法線 unitNormal 方向の成分を取り除いたベクトルを返す
    [[nodiscard]] inline Vector3 RejectUnit(const Vector3& v, const Vector3& unitNormal) noexcept
    {
        return v - unitNormal * Dot(v, unitNormal);
    }

    [[nodiscard]] inline bool TryNormalizeHorizontal(const Vector3& v, Vector3& outDirection) noexcept
    {
        const float length = std::hypot(v.x, v.z);
        if (!HasPositiveMagnitude(length))
        {
            return false;
        }

        outDirection = Vector3{v.x / length, 0.0f, v.z / length};
        return true;
    }

    //! 線分 p1-q1 と線分 p2-q2 の最も近い点どうしの距離の 2 乗
    [[nodiscard]] inline float SegmentSegmentDistanceSq(const Vector3& p1,
                                                        const Vector3& q1,
                                                        const Vector3& p2,
                                                        const Vector3& q2) noexcept
    {
        constexpr float k_Tiny = 1.0e-12f;
        const Vector3 d1 = q1 - p1;
        const Vector3 d2 = q2 - p2;
        const Vector3 r = p1 - p2;
        const float a = d1.Dot(d1);
        const float e = d2.Dot(d2);
        const float f = d2.Dot(r);
        float s = 0.0f;
        float t = 0.0f;
        if (a <= k_Tiny && e <= k_Tiny)
        {
            return r.Dot(r);
        }
        if (a <= k_Tiny)
        {
            t = std::clamp(f / e, 0.0f, 1.0f);
        }
        else
        {
            const float c = d1.Dot(r);
            if (e <= k_Tiny)
            {
                s = std::clamp(-c / a, 0.0f, 1.0f);
            }
            else
            {
                const float b = d1.Dot(d2);
                const float denom = a * e - b * b;
                if (denom > k_Tiny)
                {
                    s = std::clamp((b * f - c * e) / denom, 0.0f, 1.0f);
                }
                t = (b * s + f) / e;
                if (t < 0.0f)
                {
                    t = 0.0f;
                    s = std::clamp(-c / a, 0.0f, 1.0f);
                }
                else if (t > 1.0f)
                {
                    t = 1.0f;
                    s = std::clamp((b - c) / a, 0.0f, 1.0f);
                }
            }
        }
        const Vector3 c1 = p1 + d1 * s;
        const Vector3 c2 = p2 + d2 * t;
        const Vector3 diff = c1 - c2;
        return diff.Dot(diff);
    }
}
