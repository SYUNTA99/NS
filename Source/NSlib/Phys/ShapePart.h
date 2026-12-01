#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/Core/Sphere.h"
#include "NSlib/Phys/Capsule.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/Shape/Shape.h>

namespace NS
{
    namespace Phys
    {
        struct ShapePart
        {
            JPH::ShapeRefC shape;
            Vector3 position{0.0f, 0.0f, 0.0f};
            Quaternion rotation = Quaternion::Identity;
        };

        [[nodiscard]] ShapePart MakeBoxPart(const OBB& box);
        [[nodiscard]] ShapePart MakeSpherePart(const Sphere& sphere);
        [[nodiscard]] ShapePart MakeCapsulePart(const Capsule& capsule);
    }
}
