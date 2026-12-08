#include "NSlib/Core/Math/Ray.h"
#include "NSlib/Core/Math/DirectXConversions.h"

#include <DirectXCollision.h>

namespace NS
{

    bool Ray::Intersects(const Vector3& a, const Vector3& b, const Vector3& c, float& distance) const noexcept
    {
        return DirectX::TriangleTests::Intersects(Load(position),
                                                  Load(direction),
                                                  Load(a),
                                                  Load(b),
                                                  Load(c),
                                                  distance);
    }
}
