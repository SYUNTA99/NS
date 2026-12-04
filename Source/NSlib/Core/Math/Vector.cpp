#include "NSlib/Core/Math/Vector2.h"
#include "NSlib/Core/Math/Vector3.h"
#include "NSlib/Core/Math/Vector4.h"
#include "NSlib/Core/Math/detail/DirectXConversions.h"

#include <algorithm>
#include <cmath>

namespace NS
{
    using detail::Load;
    using detail::StoreVector2;
    using detail::StoreVector3;
    using detail::StoreVector4;

    float Vector2::Length() const noexcept
    {
        return DirectX::XMVectorGetX(DirectX::XMVector2Length(Load(*this)));
    }

    void Vector2::Normalize() noexcept { *this = StoreVector2(DirectX::XMVector2Normalize(Load(*this))); }

    Vector2 Vector2::Lerp(const Vector2& from, const Vector2& to, float alpha) noexcept
    {
        return StoreVector2(DirectX::XMVectorLerp(Load(from), Load(to), alpha));
    }

    float Vector3::Dot(const Vector3& other) const noexcept
    {
        return DirectX::XMVectorGetX(DirectX::XMVector3Dot(Load(*this), Load(other)));
    }

    Vector3 Vector3::Cross(const Vector3& other) const noexcept
    {
        return StoreVector3(DirectX::XMVector3Cross(Load(*this), Load(other)));
    }

    float Vector3::Length() const noexcept
    {
        return DirectX::XMVectorGetX(DirectX::XMVector3Length(Load(*this)));
    }

    float Vector3::LengthSquared() const noexcept
    {
        return DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(Load(*this)));
    }

    void Vector3::Normalize() noexcept { *this = StoreVector3(DirectX::XMVector3Normalize(Load(*this))); }

    Vector3 Vector3::Min(const Vector3& a, const Vector3& b) noexcept
    {
        return StoreVector3(DirectX::XMVectorMin(Load(a), Load(b)));
    }

    Vector3 Vector3::Max(const Vector3& a, const Vector3& b) noexcept
    {
        return StoreVector3(DirectX::XMVectorMax(Load(a), Load(b)));
    }

    float Vector3::Distance(const Vector3& a, const Vector3& b) noexcept { return (a - b).Length(); }

    float Vector3::DistanceSquared(const Vector3& a, const Vector3& b) noexcept { return (a - b).LengthSquared(); }

    Vector3 Vector3::Lerp(const Vector3& from, const Vector3& to, float alpha) noexcept
    {
        return StoreVector3(DirectX::XMVectorLerp(Load(from), Load(to), alpha));
    }

    Vector3 Vector3::Transform(const Vector3& point, const Matrix& matrix) noexcept
    {
        return StoreVector3(DirectX::XMVector3TransformCoord(Load(point), Load(matrix)));
    }

    Vector3 Vector3::Transform(const Vector3& vector, const Quaternion& rotation) noexcept
    {
        return StoreVector3(DirectX::XMVector3Rotate(Load(vector), Load(rotation)));
    }

    Vector3 Vector3::TransformNormal(const Vector3& direction, const Matrix& matrix) noexcept
    {
        return StoreVector3(DirectX::XMVector3TransformNormal(Load(direction), Load(matrix)));
    }

    Vector4 Vector4::Transform(const Vector4& vector, const Matrix& matrix) noexcept
    {
        return StoreVector4(DirectX::XMVector4Transform(Load(vector), Load(matrix)));
    }

    float Dot(const Vector2& a, const Vector2& b) noexcept
    {
        return a.Dot(b);
    }

    bool IsNearlyZero(const Vector2& v, float toleranceSq) noexcept
    {
        return v.LengthSquared() < toleranceSq;
    }

    float Dot(const Vector3& a, const Vector3& b) noexcept
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    Vector3 Cross(const Vector3& a, const Vector3& b) noexcept
    {
        return Vector3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    bool IsFinite(const Vector3& v) noexcept
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }

    float MaxAbsComponent(const Vector3& v) noexcept
    {
        return std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)});
    }

    bool IsNearlyZero(const Vector3& v, float toleranceSq) noexcept
    {
        return v.LengthSquared() < toleranceSq;
    }

    bool IsNearlyParallel(const Vector3& a, const Vector3& b, float tolerance) noexcept
    {
        return Dot(a, b) > 1.0f - tolerance;
    }

    float HorizontalLengthSquared(const Vector3& v) noexcept
    {
        return v.x * v.x + v.z * v.z;
    }

    float HorizontalLength(const Vector3& v) noexcept
    {
        return std::sqrt(HorizontalLengthSquared(v));
    }

    float DotHorizontal(const Vector3& a, const Vector3& b) noexcept
    {
        return a.x * b.x + a.z * b.z;
    }

    Vector3 HorizontalPart(const Vector3& v) noexcept
    {
        return Vector3{v.x, 0.0f, v.z};
    }

    float SignedHorizontalAngle(const Vector3& from, const Vector3& to) noexcept
    {
        return std::atan2(from.z * to.x - from.x * to.z, DotHorizontal(from, to));
    }

    float AngleBetweenUnit(const Vector3& a, const Vector3& b) noexcept
    {
        return std::acos(std::clamp(Dot(a, b), -1.0f, 1.0f));
    }

    bool IsNearlyZeroHorizontal(const Vector3& v, float toleranceSq) noexcept
    {
        return HorizontalLengthSquared(v) < toleranceSq;
    }

    Vector3 UniformScale(float value) noexcept
    {
        return Vector3{value, value, value};
    }

    bool HasPositiveMagnitude(const Vector3& v, float minThresholdSq) noexcept
    {
        return HasPositiveMagnitude(v.LengthSquared(), minThresholdSq);
    }

    bool HasPositiveMagnitudeHorizontal(const Vector3& v,
                                                             float minThresholdSq) noexcept
    {
        return HasPositiveMagnitude(HorizontalLengthSquared(v), minThresholdSq);
    }

    Vector3 NormalizedOr(const Vector3& v, const Vector3& fallback) noexcept
    {
        const float length = v.Length();
        if (!HasPositiveMagnitude(length))
        {
            return fallback;
        }
        return v / length;
    }

    Vector3 RejectUnit(const Vector3& v, const Vector3& unitNormal) noexcept
    {
        return v - unitNormal * Dot(v, unitNormal);
    }

    bool TryNormalizeHorizontal(const Vector3& v, Vector3& outDirection) noexcept
    {
        const float length = std::hypot(v.x, v.z);
        if (!HasPositiveMagnitude(length))
        {
            return false;
        }

        outDirection = Vector3{v.x / length, 0.0f, v.z / length};
        return true;
    }

    float SegmentSegmentDistanceSq(const Vector3& p1,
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
