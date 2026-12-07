#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Gfx/D3dCommon.h"

#include "NSlib/Core/Types.h"
#include <memory>
#include <string>
#include <vector>

namespace NS
{
    namespace Gfx
    {
        class D3DBuffer;
        class D3DShader;
        class D3DCommandList;

        enum class InputElementFormat
        {
            Float2,
            Float3,
            Float4,
            UInt32,
            UInt4,
        };

        struct InputElement
        {
            std::string semanticName;
            InputElementFormat format = InputElementFormat::Float3;
            uint byteOffset = 0;
        };

        //! インデックスバッファの解釈方法を表すプリミティブ形状
        enum class Topology
        {
            TriangleList,
            LineList
        };

        class D3DMesh : public NonCopyable
        {
        public:
            virtual ~D3DMesh();

            [[nodiscard]] bool IsValid() const noexcept;

            [[nodiscard]] bool IsUsingFallback() const noexcept;

            [[nodiscard]] std::size_t VertexCount() const noexcept;
            [[nodiscard]] std::size_t IndexCount() const noexcept;

            [[nodiscard]] const AABB& LocalBounds() const noexcept;

            void CreateInputLayout(const D3DShader& vertexShader) noexcept;

            [[nodiscard]] const D3DBuffer* VertexBuffer() const noexcept;
            [[nodiscard]] const D3DBuffer* IndexBuffer() const noexcept;
            //! 直前の CreateInputLayout で選んだレイアウト
            [[nodiscard]] ID3D11InputLayout* InputLayout() const noexcept;
            [[nodiscard]] Topology GetTopology() const noexcept;

        protected:
            D3DMesh();

            [[nodiscard]] bool BuildGeometry(const void* vertices,
                                             std::size_t vertexCount,
                                             std::size_t stride,
                                             const uint32* indices,
                                             std::size_t indexCount,
                                             bool usingFallback) noexcept;

            void SetVertexLayout(std::vector<InputElement> elements) noexcept;

            void SetTopology(Topology topology) noexcept;

            void SetLocalBounds(const AABB& bounds) noexcept;

        private:
            struct ShaderInputLayout
            {
                const D3DShader* shader = nullptr;
                uint64 bytecodeId = 0;
                ComPtr<ID3D11InputLayout> layout;
            };

            std::unique_ptr<D3DBuffer> m_vb;
            std::unique_ptr<D3DBuffer> m_ib;
            std::vector<ShaderInputLayout> m_inputLayouts;
            ID3D11InputLayout* m_selectedLayout = nullptr;
            std::vector<InputElement> m_layoutElements;
            Topology m_topology = Topology::TriangleList;
            std::size_t m_vertexCount = 0;
            std::size_t m_indexCount = 0;
            AABB m_localBounds{};
            bool m_valid = false;
            bool m_usingFallback = false;
        };

        //! D3DMesh のデータを読んで bind + DrawIndexed を発行する
        void DrawMesh(D3DCommandList& commands, const D3DMesh& mesh) noexcept;
        //! 添字の indexStart 番目から indexCount 個だけを描く。indexCount が 0 なら全体を描く
        void DrawMesh(D3DCommandList& commands, const D3DMesh& mesh, uint indexStart, uint indexCount);
    }
}
