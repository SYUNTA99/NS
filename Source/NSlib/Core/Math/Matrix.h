#pragma once

#include "NSlib/Core/Math/Quaternion.h"
#include "NSlib/Core/Math/Vector3.h"

#include <SimpleMath.h>

namespace NS
{
    using Matrix = DirectX::SimpleMath::Matrix;

    struct AffineDecomposition
    {
        Vector3 scale{1.0f, 1.0f, 1.0f};
        Quaternion rotation = Quaternion::Identity;
        Vector3 translation{0.0f, 0.0f, 0.0f};
    };

    [[nodiscard]] inline AffineDecomposition DecomposeAffine(const Matrix& matrix) noexcept
    {
        AffineDecomposition out;
        Matrix copy = matrix;
        copy.Decompose(out.scale, out.rotation, out.translation);
        return out;
    }
}
