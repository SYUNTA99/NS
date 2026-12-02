#include "NSlib/Core/Math.h"

#include <DirectXCollision.h>
#include <DirectXMath.h>
#include <bit>
#include <limits>

namespace NS
{
    namespace
    {
        [[nodiscard]] inline DirectX::XMVECTOR Load(const Vector2& value) noexcept
        {
            const DirectX::XMFLOAT2 storage{value.x, value.y};
            return DirectX::XMLoadFloat2(&storage);
        }

        [[nodiscard]] inline DirectX::XMVECTOR Load(const Vector3& value) noexcept
        {
            const DirectX::XMFLOAT3 storage{value.x, value.y, value.z};
            return DirectX::XMLoadFloat3(&storage);
        }

        [[nodiscard]] inline DirectX::XMVECTOR Load(const Vector4& value) noexcept
        {
            const DirectX::XMFLOAT4 storage{value.x, value.y, value.z, value.w};
            return DirectX::XMLoadFloat4(&storage);
        }

        [[nodiscard]] inline DirectX::XMVECTOR Load(const Quaternion& value) noexcept
        {
            const DirectX::XMFLOAT4 storage{value.x, value.y, value.z, value.w};
            return DirectX::XMLoadFloat4(&storage);
        }

        [[nodiscard]] inline DirectX::XMMATRIX Load(const Matrix& value) noexcept
        {
            const auto storage = std::bit_cast<DirectX::XMFLOAT4X4>(value.ToFloat4x4());
            return DirectX::XMLoadFloat4x4(&storage);
        }

        [[nodiscard]] inline Vector2 StoreVector2(DirectX::FXMVECTOR value) noexcept
        {
            DirectX::XMFLOAT2 storage;
            DirectX::XMStoreFloat2(&storage, value);
            return {storage.x, storage.y};
        }

        [[nodiscard]] inline Vector3 StoreVector3(DirectX::FXMVECTOR value) noexcept
        {
            DirectX::XMFLOAT3 storage;
            DirectX::XMStoreFloat3(&storage, value);
            return {storage.x, storage.y, storage.z};
        }

        [[nodiscard]] inline Vector4 StoreVector4(DirectX::FXMVECTOR value) noexcept
        {
            DirectX::XMFLOAT4 storage;
            DirectX::XMStoreFloat4(&storage, value);
            return {storage.x, storage.y, storage.z, storage.w};
        }

        [[nodiscard]] inline Quaternion StoreQuaternion(DirectX::FXMVECTOR value) noexcept
        {
            DirectX::XMFLOAT4 storage;
            DirectX::XMStoreFloat4(&storage, value);
            return {storage.x, storage.y, storage.z, storage.w};
        }

        [[nodiscard]] inline Matrix StoreMatrix(DirectX::FXMMATRIX value) noexcept
        {
            DirectX::XMFLOAT4X4 storage;
            DirectX::XMStoreFloat4x4(&storage, value);
            return Matrix{std::bit_cast<Float4x4>(storage)};
        }
    }

    constinit const Vector3 Vector3::Zero{};
    constinit const Vector3 Vector3::One{1.0f, 1.0f, 1.0f};
    constinit const Vector3 Vector3::UnitX{1.0f, 0.0f, 0.0f};
    constinit const Vector3 Vector3::UnitY{0.0f, 1.0f, 0.0f};
    constinit const Vector3 Vector3::UnitZ{0.0f, 0.0f, 1.0f};
    constinit const Vector3 Vector3::Up{0.0f, 1.0f, 0.0f};
    constinit const Vector3 Vector3::Forward{0.0f, 0.0f, 1.0f};
    constinit const Quaternion Quaternion::Identity{};
    constinit const Matrix Matrix::Identity{};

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

    Matrix Matrix::operator*(const Matrix& other) const noexcept
    {
        return StoreMatrix(DirectX::XMMatrixMultiply(Load(*this), Load(other)));
    }

    Matrix Matrix::Invert() const noexcept { return StoreMatrix(DirectX::XMMatrixInverse(nullptr, Load(*this))); }

    bool Matrix::Decompose(Vector3& scale, Quaternion& rotation, Vector3& translation) const noexcept
    {
        DirectX::XMVECTOR xmScale, xmRotation, xmTranslation;
        if (!DirectX::XMMatrixDecompose(&xmScale, &xmRotation, &xmTranslation, Load(*this)))
        {
            return false;
        }
        scale = StoreVector3(xmScale);
        rotation = StoreQuaternion(xmRotation);
        translation = StoreVector3(xmTranslation);
        return true;
    }

    Matrix Matrix::CreateScale(float x, float y, float z) noexcept
    {
        return StoreMatrix(DirectX::XMMatrixScaling(x, y, z));
    }

    Matrix Matrix::CreateTranslation(float x, float y, float z) noexcept
    {
        return StoreMatrix(DirectX::XMMatrixTranslation(x, y, z));
    }

    Matrix Matrix::CreateRotationX(float angle) noexcept { return StoreMatrix(DirectX::XMMatrixRotationX(angle)); }

    Matrix Matrix::CreateRotationY(float angle) noexcept { return StoreMatrix(DirectX::XMMatrixRotationY(angle)); }

    Matrix Matrix::CreateFromQuaternion(const Quaternion& rotation) noexcept
    {
        return StoreMatrix(DirectX::XMMatrixRotationQuaternion(Load(rotation)));
    }

    Matrix Matrix::CreateLookAt(const Vector3& eye, const Vector3& target, const Vector3& up) noexcept
    {
        return StoreMatrix(DirectX::XMMatrixLookAtLH(Load(eye), Load(target), Load(up)));
    }

    Matrix Matrix::CreatePerspectiveFieldOfView(float fovY, float aspect, float nearPlane, float farPlane) noexcept
    {
        return StoreMatrix(DirectX::XMMatrixPerspectiveFovLH(fovY, aspect, nearPlane, farPlane));
    }

    bool Ray::Intersects(const Vector3& a, const Vector3& b, const Vector3& c, float& distance) const noexcept
    {
        return DirectX::TriangleTests::Intersects(Load(position),
                                                  Load(direction),
                                                  Load(a),
                                                  Load(b),
                                                  Load(c),
                                                  distance);
    }

    float ValueNoise1D(float x, uint32 seed) noexcept
    {
        const float cell = std::floor(x);
        const int32 index = static_cast<int32>(cell);
        const float t = x - cell;
        constexpr float k_HashToUnit = 1.0f / 4294967295.0f;
        const float a = static_cast<float>(NoiseHash(index, seed)) * k_HashToUnit * 2.0f - 1.0f;
        const float b = static_cast<float>(NoiseHash(index + 1, seed)) * k_HashToUnit * 2.0f - 1.0f;
        return Clamp(Lerp(a, b, SmoothStep(t)), -1.0f, 1.0f);
    }

    bool IsFinite(float value) noexcept { return std::isfinite(value); }

    bool IsPositiveFinite(float value) noexcept
    {
        return std::isfinite(value) && value > 0.0f;
    }

    bool IsNonNegativeFinite(float value) noexcept
    {
        return std::isfinite(value) && value >= 0.0f;
    }

    bool IsNearlyZero(float value, float tolerance) noexcept
    {
        return std::abs(value) < tolerance;
    }

    bool IsNearlyEqual(float a, float b, float tolerance) noexcept
    {
        return std::abs(a - b) <= tolerance;
    }

    bool IsPositive(float value) noexcept
    {
        return value > 0.0f;
    }

    bool IsNonNegative(float value) noexcept
    {
        return value >= 0.0f;
    }

    bool IsGreaterThan(float a, float b) noexcept
    {
        return a > b;
    }

    bool IsInRange(float value, float minVal, float maxVal) noexcept
    {
        return value >= minVal && value <= maxVal;
    }

    float EaseOutCubic(float t) noexcept
    {
        const float clamped = std::clamp(t, 0.0f, 1.0f);
        const float rest = 1.0f - clamped;
        return 1.0f - rest * rest * rest;
    }

    bool HasPositiveMagnitude(float value, float minThreshold) noexcept
    {
        return std::isfinite(value) && value > minThreshold;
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

    AffineDecomposition DecomposeAffine(const Matrix& matrix) noexcept
    {
        AffineDecomposition out;
        (void)matrix.Decompose(out.scale, out.rotation, out.translation);
        return out;
    }
}
