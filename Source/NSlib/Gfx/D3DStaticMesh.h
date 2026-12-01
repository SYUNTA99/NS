#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Core/Geometry/Vertex.h"
#include "NSlib/Gfx/D3DMesh.h"

#include <memory>

namespace NS
{
    namespace Gfx
    {
        struct D3DStaticMeshDesc
        {
            const StaticVertex* vertices = nullptr;
            std::size_t vertexCount = 0;
            const uint32* indices = nullptr;
            std::size_t indexCount = 0;
            const AABB* precomputedBounds = nullptr;
        };

        class D3DStaticMesh : public D3DMesh
        {
        public:
            [[nodiscard]] static std::unique_ptr<D3DStaticMesh> Create(const D3DStaticMeshDesc& desc);

            ~D3DStaticMesh() override = default;

            [[nodiscard]] static std::vector<InputElement> StandardInputLayout();

        private:
            explicit D3DStaticMesh(const D3DStaticMeshDesc& desc);
        };
    }
}
