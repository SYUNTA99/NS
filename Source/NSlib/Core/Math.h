#pragma once

#include "NSlib/Core/Math/Scalar.h"
#include "NSlib/Core/Math/Vector2.h"
#include "NSlib/Core/Math/Vector3.h"
#include "NSlib/Core/Math/Vector4.h"
#include "NSlib/Core/Math/Quaternion.h"
#include "NSlib/Core/Math/Matrix.h"

#include <DirectXMath.h>
#include <SimpleMath.h>

namespace NS
{
    // 頂点や定数バッファに格納する浮動小数点の型
    using Float2 = DirectX::XMFLOAT2;
    using Float3 = DirectX::XMFLOAT3;
    using Float4 = DirectX::XMFLOAT4;
    using Float4x4 = DirectX::XMFLOAT4X4;

    static_assert(sizeof(Float2) == 8);
    static_assert(sizeof(Float3) == 12);
    static_assert(sizeof(Float4) == 16);
    static_assert(sizeof(Float4x4) == 64);

    using Plane = DirectX::SimpleMath::Plane;
    using Ray = DirectX::SimpleMath::Ray;
    using Viewport = DirectX::SimpleMath::Viewport;
    using Color = DirectX::SimpleMath::Color;

    struct Size2D
    {
        int width;
        int height;
    };

    [[nodiscard]] constexpr bool operator==(Size2D a, Size2D b) noexcept
    {
        return a.width == b.width && a.height == b.height;
    }

    [[nodiscard]] constexpr float AspectRatio(Size2D s) noexcept
    {
        return static_cast<float>(s.width) / static_cast<float>(s.height);
    }
}
