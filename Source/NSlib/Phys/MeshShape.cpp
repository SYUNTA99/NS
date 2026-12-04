#include "NSlib/Phys/MeshShape.h"

#include "NSlib/Phys/detail/JoltConversion.h"
#include "NSlib/Phys/detail/JoltRuntime.h"

#include <Jolt/Physics/Collision/Shape/MeshShape.h>

#include <utility>

namespace NS
{
    namespace Phys
    {
        JPH::ShapeRefC CreateMeshShape(std::span<const Triangle> triangles)
        {
            if (triangles.empty())
            {
                return nullptr;
            }

            // 資産の読込は PhysicsSystem より先に来ることがある
            detail::InitJoltRuntime();
            JPH::TriangleList list;
            list.reserve(triangles.size());
            const auto toJoltPosition = [](const Float3& position) noexcept {
                return JPH::Float3{position.x, position.y, position.z};
            };
            for (const Triangle& triangle : triangles)
            {
                list.emplace_back(toJoltPosition(triangle.v0), toJoltPosition(triangle.v1), toJoltPosition(triangle.v2));
            }

            const JPH::MeshShapeSettings settings{std::move(list)};
            return ShapeOrNull(settings.Create());
        }
    }
}
