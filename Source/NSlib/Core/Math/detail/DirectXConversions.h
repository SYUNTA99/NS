#pragma once

#include "NSlib/Core/Math/Matrix.h"
#include "NSlib/Core/Math/Vector2.h"
#include "NSlib/Core/Math/Vector4.h"

#include <DirectXMath.h>
#include <bit>

namespace NS::detail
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
