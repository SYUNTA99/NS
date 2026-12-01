#pragma once
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Gfx/D3dCommon.h"

#include <cstddef>
#include <memory>
namespace NS
{
    namespace Gfx
    {
        struct D3DBufferDesc
        {
            const void* initialData = nullptr;
            std::size_t byteSize = 0;
            std::size_t stride = 0;
            DXGI_FORMAT indexFormat = DXGI_FORMAT_R32_UINT;
            D3D11_USAGE usage = D3D11_USAGE_DEFAULT;
            UINT bindFlags = 0;
        };

        //! 頂点 / インデックス / 定数を兼ねる単一 D3DBuffer
        class D3DBuffer : public NonCopyable
        {
        public:
            [[nodiscard]] static std::unique_ptr<D3DBuffer> Create(const D3DBufferDesc& desc) noexcept;

            //! ID3D11Buffer の生成に成功しているか
            [[nodiscard]] bool IsValid() const noexcept;
            [[nodiscard]] ID3D11Buffer* Native() const noexcept;
            [[nodiscard]] std::size_t Stride() const noexcept;
            [[nodiscard]] std::size_t ByteSize() const noexcept;
            [[nodiscard]] DXGI_FORMAT Format() const noexcept;
            [[nodiscard]] bool IsDynamic() const noexcept;

        private:
            D3DBuffer() noexcept = default;
            ComPtr<ID3D11Buffer> m_buffer;
            std::size_t m_stride = 0;
            std::size_t m_byteSize = 0;
            DXGI_FORMAT m_format = DXGI_FORMAT_R32_UINT;
            bool m_dynamic = false;
        };

        [[nodiscard]] D3DBufferDesc MakeVertexBufferDesc(const void* data,
                                                      std::size_t vertexCount,
                                                      std::size_t stride,
                                                      D3D11_USAGE usage = D3D11_USAGE_DEFAULT) noexcept;

        [[nodiscard]] D3DBufferDesc MakeIndexBufferDesc(const void* data,
                                                     std::size_t indexCount,
                                                     DXGI_FORMAT format = DXGI_FORMAT_R32_UINT,
                                                     D3D11_USAGE usage = D3D11_USAGE_DEFAULT) noexcept;

        [[nodiscard]] D3DBufferDesc MakeConstantBufferDesc(std::size_t byteSize) noexcept;

    }
}
