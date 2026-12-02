#include "NSlib/Core/Math/Matrix.h"
#include "NSlib/Core/Math/detail/DirectXConversions.h"

namespace NS
{
    using detail::Load;
    using detail::StoreMatrix;
    using detail::StoreQuaternion;
    using detail::StoreVector3;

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

    AffineDecomposition DecomposeAffine(const Matrix& matrix) noexcept
    {
        AffineDecomposition out;
        (void)matrix.Decompose(out.scale, out.rotation, out.translation);
        return out;
    }
}
