#pragma once

#include "NSlib/Core/Geometry/Vertex.h"
#include "NSlib/Core/Math/Float.h"
#include "NSlib/Core/Types.h"
#include "NSlib/D3D11/D3DMesh.h"
#include "NSlib/D3D11/D3DShader.h"

#include <cstddef>
#include <memory>
#include <vector>

namespace NS
{
    struct D3DSkeletalMeshDesc
    {
        const SkinnedVertex* vertices = nullptr;
        std::size_t vertexCount = 0;
        const uint32* indices = nullptr;
        std::size_t indexCount = 0;
    };

    struct BonePaletteCB
    {
        Float4x4 bones[MAX_BONES];
    };
    static_assert(sizeof(BonePaletteCB) == MAX_BONES * 64);

    class D3DSkeletalMesh : public D3DMesh
    {
    public:
        [[nodiscard]] static std::unique_ptr<D3DSkeletalMesh> Create(const D3DSkeletalMeshDesc& desc);

        ~D3DSkeletalMesh() override;

        [[nodiscard]] static std::vector<InputElement> SkinnedInputLayout();

    private:
        explicit D3DSkeletalMesh(const D3DSkeletalMeshDesc& desc);
    };
}
