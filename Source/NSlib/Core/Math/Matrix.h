#pragma once

#include "NSlib/Core/Math/Quaternion.h"
#include "NSlib/Core/Math/Vector3.h"

#include <DirectXMath.h>

namespace NS
{
    // 行ベクトル v * M。アクターの前方は +Z。
    struct Matrix
    {
        float _11 = 1.0f, _12 = 0.0f, _13 = 0.0f, _14 = 0.0f;
        float _21 = 0.0f, _22 = 1.0f, _23 = 0.0f, _24 = 0.0f;
        float _31 = 0.0f, _32 = 0.0f, _33 = 1.0f, _34 = 0.0f;
        float _41 = 0.0f, _42 = 0.0f, _43 = 0.0f, _44 = 1.0f;

        constexpr Matrix() noexcept = default;
        constexpr Matrix(float m11, float m12, float m13, float m14,
                         float m21, float m22, float m23, float m24,
                         float m31, float m32, float m33, float m34,
                         float m41, float m42, float m43, float m44) noexcept
            : _11(m11), _12(m12), _13(m13), _14(m14), _21(m21), _22(m22), _23(m23), _24(m24),
              _31(m31), _32(m32), _33(m33), _34(m34), _41(m41), _42(m42), _43(m43), _44(m44)
        {}
        constexpr Matrix(const Vector3& first, const Vector3& second, const Vector3& third) noexcept
            : Matrix(first.x, first.y, first.z, 0.0f,
                     second.x, second.y, second.z, 0.0f,
                     third.x, third.y, third.z, 0.0f,
                     0.0f, 0.0f, 0.0f, 1.0f)
        {}
        explicit constexpr Matrix(const DirectX::XMFLOAT4X4& value) noexcept
            : Matrix(value._11, value._12, value._13, value._14,
                     value._21, value._22, value._23, value._24,
                     value._31, value._32, value._33, value._34,
                     value._41, value._42, value._43, value._44)
        {}

        [[nodiscard]] constexpr DirectX::XMFLOAT4X4 ToFloat4x4() const noexcept
        {
            return {_11, _12, _13, _14, _21, _22, _23, _24,
                    _31, _32, _33, _34, _41, _42, _43, _44};
        }
        [[nodiscard]] constexpr bool operator==(const Matrix&) const noexcept = default;
        [[nodiscard]] Matrix operator*(const Matrix& other) const noexcept;
        Matrix& operator*=(const Matrix& other) noexcept { return *this = *this * other; }
        [[nodiscard]] constexpr Vector3 Translation() const noexcept { return {_41, _42, _43}; }
        [[nodiscard]] Matrix Invert() const noexcept;
        [[nodiscard]] bool Decompose(Vector3& scale, Quaternion& rotation, Vector3& translation) const noexcept;

        [[nodiscard]] static Matrix CreateScale(float x, float y, float z) noexcept;
        [[nodiscard]] static Matrix CreateScale(const Vector3& scale) noexcept
        {
            return CreateScale(scale.x, scale.y, scale.z);
        }
        [[nodiscard]] static Matrix CreateScale(float scale) noexcept { return CreateScale(scale, scale, scale); }
        [[nodiscard]] static Matrix CreateTranslation(float x, float y, float z) noexcept;
        [[nodiscard]] static Matrix CreateTranslation(const Vector3& position) noexcept
        {
            return CreateTranslation(position.x, position.y, position.z);
        }
        [[nodiscard]] static Matrix CreateRotationX(float angle) noexcept;
        [[nodiscard]] static Matrix CreateRotationY(float angle) noexcept;
        [[nodiscard]] static Matrix CreateFromQuaternion(const Quaternion& rotation) noexcept;
        [[nodiscard]] static Matrix CreateLookAt(const Vector3& eye, const Vector3& target, const Vector3& up) noexcept;
        [[nodiscard]] static Matrix CreatePerspectiveFieldOfView(float fovY, float aspect, float nearPlane,
                                                                  float farPlane) noexcept;

        static const Matrix Identity;
    };

    inline constexpr Matrix Matrix::Identity{};

    struct AffineDecomposition
    {
        Vector3 scale{1.0f, 1.0f, 1.0f};
        Quaternion rotation = Quaternion::Identity;
        Vector3 translation{0.0f, 0.0f, 0.0f};
    };

    [[nodiscard]] inline AffineDecomposition DecomposeAffine(const Matrix& matrix) noexcept
    {
        AffineDecomposition out;
        (void)matrix.Decompose(out.scale, out.rotation, out.translation);
        return out;
    }
}
