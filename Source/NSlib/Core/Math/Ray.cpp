#include "NSlib/Core/Math/Ray.h"
#include "NSlib/Core/Math/detail/DirectXConversions.h"

#include <DirectXCollision.h>

namespace NS
{
    using detail::Load;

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
