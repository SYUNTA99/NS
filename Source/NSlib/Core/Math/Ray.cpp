#include "NSlib/Core/Math/Ray.h"
#include "NSlib/Core/Math/detail/DirectXConversions.h"

#include <DirectXCollision.h>

namespace NS
{
    bool Ray::Intersects(const Vector3& a, const Vector3& b, const Vector3& c, float& distance) const noexcept
    {
        return DirectX::TriangleTests::Intersects(detail::Load(position),
                                                  detail::Load(direction),
                                                  detail::Load(a),
                                                  detail::Load(b),
                                                  detail::Load(c),
                                                  distance);
    }
}
