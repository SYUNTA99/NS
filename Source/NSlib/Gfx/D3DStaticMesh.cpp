#include "NSlib/Gfx/D3DStaticMesh.h"
#include "NSlib/Gfx/detail/D3DDeviceAccess.h"
#include "NSlib/Core/Types.h"

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Core/Geometry/MeshGeometry.h"

namespace NS
{
    namespace Gfx
    {
        namespace
        {
            // モデルの読み込みに失敗した場合に表示する、デバッグ用の代替モデル
            constexpr float FALLBACK_CUBE_HALF_EXTENT = 0.5f;
        }

        std::unique_ptr<D3DStaticMesh> D3DStaticMesh::Create(const D3DStaticMeshDesc& desc)
        {
            // D3DDevice の無い場では、ERROR を出さずに作らない
            if (detail::CurrentDevice() == nullptr || detail::CurrentContext() == nullptr)
            {
                return nullptr;
            }
            return std::unique_ptr<D3DStaticMesh>(new D3DStaticMesh(desc));
        }

        D3DStaticMesh::D3DStaticMesh(const D3DStaticMeshDesc& desc)
        {
            SetVertexLayout(StandardInputLayout());

            const bool descValid = (desc.vertices != nullptr && desc.vertexCount != 0u && desc.indices != nullptr &&
                                    desc.indexCount != 0u);
            if (descValid &&
                BuildGeometry(
                    desc.vertices, desc.vertexCount, sizeof(StaticVertex), desc.indices, desc.indexCount, false))
            {
                // ローダーが構築時に境界を求めていればそれを使い、無ければ頂点から算出する
                if (desc.precomputedBounds != nullptr)
                {
                    SetLocalBounds(*desc.precomputedBounds);
                }
                else
                {
                    SetLocalBounds(
                        AABBFromPositions(&desc.vertices[0].position, desc.vertexCount, sizeof(StaticVertex)));
                }
                return;
            }

            if (!descValid)
            {
                NS_LOG_ERROR("頂点か添字が空でメッシュを作れない。立方体で描く");
            }
            else
            {
                // バッファの失敗は D3DBuffer が書く。ここは立方体に切り替えた事だけを書く
                NS_LOG_ERROR("メッシュを GPU に作れない。立方体で描く");
            }

            const MeshGeometry geom =
                MakeCube(Vector3{FALLBACK_CUBE_HALF_EXTENT, FALLBACK_CUBE_HALF_EXTENT, FALLBACK_CUBE_HALF_EXTENT});
            if (BuildGeometry(geom.vertices.data(),
                              geom.vertices.size(),
                              sizeof(StaticVertex),
                              geom.indices.data(),
                              geom.indices.size(),
                              true))
            {
                SetLocalBounds(
                    AABBFromPositions(&geom.vertices[0].position, geom.vertices.size(), sizeof(StaticVertex)));
            }
        }

        std::vector<InputElement> D3DStaticMesh::StandardInputLayout()
        {
            static const std::vector<InputElement> LAYOUT = {
                InputElement{
                    "POSITION", InputElementFormat::Float3, static_cast<uint>(offsetof(StaticVertex, position))},
                InputElement{"TEXCOORD", InputElementFormat::Float2, static_cast<uint>(offsetof(StaticVertex, uv))},
                InputElement{
                    "NORMAL", InputElementFormat::Float3, static_cast<uint>(offsetof(StaticVertex, normal))},
            };
            return LAYOUT;
        }
    }
}
