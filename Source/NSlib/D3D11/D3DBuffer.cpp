#include "NSlib/D3D11/D3DBuffer.h"
#include "NSlib/D3D11/D3DDeviceAccess.h"
#include "NSlib/Core/Types.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/D3D11/D3dCommon.h"
#include "NSlib/D3D11/D3DDevice.h"

namespace NS
{
    namespace
    {
        constexpr std::size_t CONSTANT_BUFFER_ALIGNMENT = 16;

        //! D3D11_USAGE に対し D3D11 仕様が一意に要求する CPUAccessFlags を返す
        [[nodiscard]] UINT GetCpuAccessFlags(D3D11_USAGE usage) noexcept
        {
            switch (usage)
            {
            case D3D11_USAGE_DYNAMIC:
                return D3D11_CPU_ACCESS_WRITE;
            case D3D11_USAGE_STAGING:
                return D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
            case D3D11_USAGE_DEFAULT:
            case D3D11_USAGE_IMMUTABLE:
            default:
                return 0u;
            }
        }

        [[nodiscard]] std::size_t RoundUpToAlignment(std::size_t bytes, std::size_t alignment) noexcept
        {
            return (bytes + alignment - 1u) & ~(alignment - 1u);
        }
    }

    D3DBufferDesc MakeVertexBufferDesc(const void* data,
                                    std::size_t vertexCount,
                                    std::size_t stride,
                                    D3D11_USAGE usage) noexcept
    {
        D3DBufferDesc desc{};
        desc.initialData = data;
        desc.byteSize = vertexCount * stride;
        desc.stride = stride;
        desc.usage = usage;
        desc.bindFlags = D3D11_BIND_VERTEX_BUFFER;

        return desc;
    }

    D3DBufferDesc MakeIndexBufferDesc(const void* data,
                                   std::size_t indexCount,
                                   DXGI_FORMAT format,
                                   D3D11_USAGE usage) noexcept
    {
        std::size_t elementSize = 4u;
        if (format == DXGI_FORMAT_R16_UINT)
        {
            elementSize = 2u;
        }
        D3DBufferDesc desc{};
        desc.initialData = data;
        desc.byteSize = indexCount * elementSize;
        desc.indexFormat = format;
        desc.usage = usage;
        desc.bindFlags = D3D11_BIND_INDEX_BUFFER;

        return desc;
    }

    D3DBufferDesc MakeConstantBufferDesc(std::size_t byteSize) noexcept
    {
        D3DBufferDesc desc{};
        desc.byteSize = byteSize;
        desc.usage = D3D11_USAGE_DYNAMIC;
        desc.bindFlags = D3D11_BIND_CONSTANT_BUFFER;

        return desc;
    }

    std::unique_ptr<D3DBuffer> D3DBuffer::Create(const D3DBufferDesc& desc) noexcept
    {
        std::unique_ptr<D3DBuffer> resource(new D3DBuffer());
        const bool isConstant = (desc.bindFlags & D3D11_BIND_CONSTANT_BUFFER) != 0u;
        std::size_t bytes = desc.byteSize;
        if (isConstant)
        {
            bytes = RoundUpToAlignment(desc.byteSize, CONSTANT_BUFFER_ALIGNMENT);
        }

        resource->m_stride = desc.stride;
        resource->m_byteSize = bytes;
        resource->m_format = desc.indexFormat;
        resource->m_dynamic = (GetCpuAccessFlags(desc.usage) & D3D11_CPU_ACCESS_WRITE) != 0u;

        ID3D11Device* device = CurrentDevice();
        if (device == nullptr || bytes == 0u)
        {
            NS_LOG_ERROR("D3DDevice が無いか大きさ 0 でバッファを作れない");
            return resource;
        }

        if (desc.usage != D3D11_USAGE_DYNAMIC && desc.initialData == nullptr)
        {
            NS_LOG_ERROR("初期データの無い静的バッファは作れない");
            return resource;
        }

        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth = static_cast<UINT>(bytes);
        bd.BindFlags = desc.bindFlags;
        bd.Usage = desc.usage;
        bd.CPUAccessFlags = GetCpuAccessFlags(desc.usage);

        D3D11_SUBRESOURCE_DATA srd{};
        D3D11_SUBRESOURCE_DATA* srdPtr = nullptr;
        if (desc.initialData != nullptr)
        {
            srd.pSysMem = desc.initialData;
            srdPtr = &srd;
        }

        const HRESULT hr = device->CreateBuffer(&bd, srdPtr, resource->m_buffer.GetAddressOf());
        if (FAILED(hr))
        {
            NS_LOG_ERROR("バッファを作れない ({} バイト, hr=0x{:X})", bytes, static_cast<uint>(hr));
            resource->m_buffer.Reset();
        }
        return resource;
    }

    bool D3DBuffer::IsValid() const noexcept { return m_buffer != nullptr; }
    ID3D11Buffer* D3DBuffer::Native() const noexcept { return m_buffer.Get(); }
    std::size_t D3DBuffer::Stride() const noexcept { return m_stride; }
    std::size_t D3DBuffer::ByteSize() const noexcept { return m_byteSize; }
    DXGI_FORMAT D3DBuffer::Format() const noexcept { return m_format; }
    bool D3DBuffer::IsDynamic() const noexcept { return m_dynamic; }
}
