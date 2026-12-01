#pragma once

#include "NSlib/Phys/Triangle.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/Shape/Shape.h>

#include <span>
#include <vector>

namespace NS
{
    namespace Phys
    {
        //! 静的 body 用の三角形と Jolt 形状
        struct MeshShape
        {
            std::vector<Triangle> triangles;
            JPH::ShapeRefC shape;
        };

        //! Jolt を初期化して三角形を作る
        [[nodiscard]] JPH::ShapeRefC CreateMeshShape(std::span<const Triangle> triangles);
    }
}
