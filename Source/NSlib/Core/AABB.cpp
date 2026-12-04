#include "NSlib/Core/AABB.h"
#include <DirectXCollision.h>

#include <bit>
#include <cstring>

namespace NS
{
    namespace
    {
        [[nodiscard]] DirectX::XMFLOAT3 ToDirectX(const Vector3& vector) noexcept
        {
            return {vector.x, vector.y, vector.z};
        }

        [[nodiscard]] AABB FromDirectX(const DirectX::BoundingBox& box) noexcept
        {
            return {{box.Center.x, box.Center.y, box.Center.z}, {box.Extents.x, box.Extents.y, box.Extents.z}};
        }

        [[nodiscard]] Float3 LoadPoint(const std::byte* address) noexcept
        {
            Float3 position;
            std::memcpy(&position, address, sizeof(position));
            return position;
        }
    }

    void AABB::Transform(AABB& result, const Matrix& world) const noexcept
    {
        const DirectX::BoundingBox local{ToDirectX(Center), ToDirectX(Extents)};
        const auto storage = std::bit_cast<DirectX::XMFLOAT4X4>(world.ToFloat4x4());
        DirectX::BoundingBox transformed;
        local.Transform(transformed, DirectX::XMLoadFloat4x4(&storage));
        result = FromDirectX(transformed);
    }

    void AABB::CreateMerged(AABB& result, const AABB& a, const AABB& b) noexcept
    {
        const DirectX::BoundingBox first{ToDirectX(a.Center), ToDirectX(a.Extents)};
        const DirectX::BoundingBox second{ToDirectX(b.Center), ToDirectX(b.Extents)};
        DirectX::BoundingBox merged;
        DirectX::BoundingBox::CreateMerged(merged, first, second);
        result = FromDirectX(merged);
    }

    AABB AABBFromPositions(const Float3* first, std::size_t count, std::size_t stride) noexcept
    {
        if (first == nullptr || count == 0u)
        {
            return {Vector3::Zero, Vector3::Zero};
        }
        const auto* bytes = reinterpret_cast<const std::byte*>(first);
        Float3 minimum = LoadPoint(bytes);
        Float3 maximum = minimum;
        for (std::size_t i = 1; i < count; ++i)
        {
            const Float3 point = LoadPoint(bytes + i * stride);
            minimum = Min(minimum, point);
            maximum = Max(maximum, point);
        }
        return {{(minimum.x + maximum.x) * 0.5f, (minimum.y + maximum.y) * 0.5f, (minimum.z + maximum.z) * 0.5f},
                {(maximum.x - minimum.x) * 0.5f, (maximum.y - minimum.y) * 0.5f, (maximum.z - minimum.z) * 0.5f}};
    }
}
