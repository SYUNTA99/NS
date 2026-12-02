#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math/detail/DirectXConversions.h"

#include <DirectXCollision.h>

namespace NS
{
    void AABB::Transform(AABB& result, const Matrix& world) const noexcept
    {
        const DirectX::BoundingBox local{Center.ToFloat3(), Extents.ToFloat3()};
        DirectX::BoundingBox transformed;
        local.Transform(transformed, detail::Load(world));
        result = {Vector3{transformed.Center}, Vector3{transformed.Extents}};
    }

    void AABB::CreateMerged(AABB& result, const AABB& a, const AABB& b) noexcept
    {
        const DirectX::BoundingBox first{a.Center.ToFloat3(), a.Extents.ToFloat3()};
        const DirectX::BoundingBox second{b.Center.ToFloat3(), b.Extents.ToFloat3()};
        DirectX::BoundingBox merged;
        DirectX::BoundingBox::CreateMerged(merged, first, second);
        result = {Vector3{merged.Center}, Vector3{merged.Extents}};
    }

    AABB AABBFromPositions(const Float3* first, std::size_t count, std::size_t stride) noexcept
    {
        if (first == nullptr || count == 0u)
        {
            return {Vector3::Zero, Vector3::Zero};
        }
        DirectX::BoundingBox box;
        DirectX::BoundingBox::CreateFromPoints(box, count, first, stride);
        return {Vector3{box.Center}, Vector3{box.Extents}};
    }
}
