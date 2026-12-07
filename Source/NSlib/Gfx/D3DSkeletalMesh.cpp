#include "NSlib/Gfx/D3DSkeletalMesh.h"
#include "NSlib/Gfx/detail/D3DDeviceAccess.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Gfx/D3DDevice.h"

#include "NSlib/Core/Types.h"

namespace NS
{
    namespace Gfx
    {
        std::unique_ptr<D3DSkeletalMesh> D3DSkeletalMesh::Create(const D3DSkeletalMeshDesc& desc)
        {
            // D3DDevice の無い場では、静的なメッシュと同じく ERROR を出さずに作らない
            if (detail::CurrentDevice() == nullptr || detail::CurrentContext() == nullptr)
            {
                return nullptr;
            }
            return std::unique_ptr<D3DSkeletalMesh>(new D3DSkeletalMesh(desc));
        }

        D3DSkeletalMesh::D3DSkeletalMesh(const D3DSkeletalMeshDesc& desc)
        {
            SetVertexLayout(SkinnedInputLayout());

            const bool descValid = (desc.vertices != nullptr && desc.vertexCount != 0u && desc.indices != nullptr &&
                                    desc.indexCount != 0u);
            if (!descValid)
            {
                NS_LOG_ERROR("頂点か添字が空でメッシュを作れない");
                return;
            }

            if (!BuildGeometry(
                    desc.vertices, desc.vertexCount, sizeof(SkinnedVertex), desc.indices, desc.indexCount, false))
            {
                return;
            }

            SetLocalBounds(AABBFromPositions(&desc.vertices[0].position, desc.vertexCount, sizeof(SkinnedVertex)));
        }

        D3DSkeletalMesh::~D3DSkeletalMesh() = default;

        std::vector<InputElement> D3DSkeletalMesh::SkinnedInputLayout()
        {
            static const std::vector<InputElement> LAYOUT = {
                InputElement{
                    "POSITION", InputElementFormat::Float3, static_cast<uint>(offsetof(SkinnedVertex, position))},
                InputElement{"TEXCOORD", InputElementFormat::Float2, static_cast<uint>(offsetof(SkinnedVertex, uv))},
                InputElement{"NORMAL", InputElementFormat::Float3, static_cast<uint>(offsetof(SkinnedVertex, normal))},
                InputElement{
                    "BLENDINDICES", InputElementFormat::UInt4, static_cast<uint>(offsetof(SkinnedVertex, joints))},
                InputElement{
                    "BLENDWEIGHT", InputElementFormat::Float4, static_cast<uint>(offsetof(SkinnedVertex, weights))},
                // 頂点シェーダーが読まない要素はレイアウトにあっても無視されるので、接線を使わない skinned.vs でも同じ表で足りる
                InputElement{
                    "TANGENT", InputElementFormat::Float4, static_cast<uint>(offsetof(SkinnedVertex, tangent))},
            };
            return LAYOUT;
        }
    }
}
