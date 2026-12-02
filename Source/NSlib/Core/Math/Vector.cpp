#include "NSlib/Core/Math/detail/DirectXConversions.h"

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
}
