#pragma once

#include "NSlib/Core/Geometry/Vertex.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Gfx/D3DMesh.h"
#include "NSlib/Gfx/D3DShader.h"

#include <cstddef>
#include <memory>
#include <vector>

namespace NS
{
    namespace Gfx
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
            Matrix bones[k_MaxBones];
        };
        static_assert((sizeof(BonePaletteCB) % 16) == 0, "定数バッファのサイズは16バイトの倍数である必要があります。");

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
}
