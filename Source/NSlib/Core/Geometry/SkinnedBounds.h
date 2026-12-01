#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Geometry/Vertex.h"

#include <cstddef>
#include <vector>

namespace NS
{
    struct BoneSphere
    {
        Vector3 center{0.0f, 0.0f, 0.0f};
        float radius = 0.0f;
    };

    [[nodiscard]] std::vector<BoneSphere> ComputeBoneSpheres(const SkinnedVertex* vertices,
                                                             std::size_t vertexCount,
                                                             std::size_t boneCount);

    [[nodiscard]] AABB MergeSkinnedBounds(const std::vector<BoneSphere>& spheres,
                                          const Matrix* palette,
                                          std::size_t paletteCount,
                                          const AABB& fallback);
}
