#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Core/Geometry/Vertex.h"

namespace NS
{
    struct MeshGeometry
    {
        std::vector<StaticVertex> vertices;
        std::vector<uint32> indices;
        AABB bounds{};
        bool hasBounds = false;             // 有効なら D3DStaticMesh がこれを使い、無ければ頂点から算出
    };

    struct SkinnedMeshGeometry
    {
        std::vector<SkinnedVertex> vertices;
        std::vector<uint32> indices;
    };

    [[nodiscard]] MeshGeometry MakeCube(const Vector3& extents);

    [[nodiscard]] MeshGeometry MakePlane(const Vector2& extents);

    [[nodiscard]] MeshGeometry MakeSlope(float angleDegrees, const Vector3& extents);

    [[nodiscard]] MeshGeometry MakeSphere(float radius, uint32 rings = 16, uint32 segments = 32);

    [[nodiscard]] MeshGeometry MakeCapsule(float radius,
                                           float halfHeight,
                                           uint32 rings = 8,
                                           uint32 segments = 32);
}
