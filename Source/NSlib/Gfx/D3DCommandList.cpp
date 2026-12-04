#include "NSlib/Gfx/D3DCommandList.h"
#include "NSlib/Core/Types.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Gfx/D3DBuffer.h"
#include "NSlib/Gfx/D3DMesh.h"
#include "NSlib/Gfx/D3DPipeline.h"
#include "NSlib/Gfx/D3DShader.h"
#include "NSlib/Gfx/D3DTexture.h"

namespace NS
{
    namespace Gfx
    {
        namespace
        {
            D3D11_PRIMITIVE_TOPOLOGY ToD3d(Topology topology) noexcept
            {
                if (topology == Topology::LineList)
                {
                    return D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
                }

                return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
            }

            bool MapAndCopy(ID3D11DeviceContext* context,
                            ID3D11Buffer* buffer,
                            const void* data,
                            std::size_t bytes) noexcept
            {
                if (context == nullptr || buffer == nullptr || data == nullptr || bytes == 0u)
                {
                    NS_LOG_ERROR(Graphics,
                                 "D3DCommandList::Update: 引数不正 (context={}, buffer={}, data={}, bytes={})",
                                 static_cast<const void*>(context),
                                 static_cast<const void*>(buffer),
                                 data,
                                 bytes);
                    return false;
                }
                D3D11_MAPPED_SUBRESOURCE mapped{};
                const HRESULT hr = context->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
                if (FAILED(hr))
                {
                    NS_LOG_ERROR(Graphics, "D3DBuffer::Map 失敗 (hr=0x{:X})", static_cast<uint>(hr));
                    return false;
                }
                std::memcpy(mapped.pData, data, bytes);
                context->Unmap(buffer, 0);
                return true;
            }
        }

        D3DCommandList::D3DCommandList(ID3D11DeviceContext* context) noexcept : m_context(context) {}

        void D3DCommandList::SetRenderTarget(ID3D11RenderTargetView* rtv, ID3D11DepthStencilView* dsv) noexcept
        {
            if (m_context == nullptr)
            {
                return;
            }
            ID3D11RenderTargetView* rtvs[1] = {rtv};
            m_context->OMSetRenderTargets(1u, rtvs, dsv);
        }

        void D3DCommandList::ClearRenderTarget(ID3D11RenderTargetView* rtv, float r, float g, float b, float a) noexcept
        {
            if (m_context == nullptr || rtv == nullptr)
            {
                return;
            }
            const float color[4] = {r, g, b, a};
            m_context->ClearRenderTargetView(rtv, color);
        }

        void D3DCommandList::ClearDepth(ID3D11DepthStencilView* dsv, float depth) noexcept
        {
            if (m_context == nullptr || dsv == nullptr)
            {
                return;
            }
            m_context->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, depth, 0);
        }

        void D3DCommandList::SetViewport(float width, float height) noexcept
        {
            if (m_context == nullptr)
            {
                return;
            }
            D3D11_VIEWPORT vp{};
            vp.TopLeftX = 0.0f;
            vp.TopLeftY = 0.0f;
            vp.Width = width;
            vp.Height = height;
            vp.MinDepth = 0.0f;
            vp.MaxDepth = 1.0f;
            m_context->RSSetViewports(1u, &vp);
        }

        SavedTargets D3DCommandList::SaveTargets() const noexcept
        {
            SavedTargets saved{};
            if (m_context == nullptr)
            {
                return saved;
            }
            m_context->OMGetRenderTargets(1u, saved.color.GetAddressOf(), saved.depth.GetAddressOf());
            UINT viewportCount = 1u;
            m_context->RSGetViewports(&viewportCount, &saved.viewport);
            saved.hasViewport = viewportCount > 0u;
            return saved;
        }

        void D3DCommandList::RestoreTargets(const SavedTargets& saved) noexcept
        {
            if (m_context == nullptr)
            {
                return;
            }
            SetRenderTarget(saved.color.Get(), saved.depth.Get());
            if (saved.hasViewport)
            {
                m_context->RSSetViewports(1u, &saved.viewport);
            }
        }

        void D3DCommandList::SetPipeline(const D3DPipeline& pipeline) noexcept
        {
            if (m_context == nullptr || !pipeline.IsValid())
            {
                return;
            }
            m_context->RSSetState(pipeline.RasterizerState());
            m_context->OMSetBlendState(pipeline.BlendState(), nullptr, 0xFFFFFFFFu);
            m_context->OMSetDepthStencilState(pipeline.DepthStencilState(), 0u);
        }

        // InputLayout は NS にラッパ型が無いため生の ID3D11InputLayout* をそのまま受ける
        void D3DCommandList::SetInputLayout(ID3D11InputLayout* layout) noexcept
        {
            if (m_context == nullptr || layout == nullptr)
            {
                return;
            }
            m_context->IASetInputLayout(layout);
        }

        void D3DCommandList::SetVertexBuffer(const D3DBuffer& buffer, uint slot) noexcept
        {
            if (m_context == nullptr || !buffer.IsValid())
            {
                return;
            }
            ID3D11Buffer* buffers[1] = {buffer.Native()};
            const UINT stride = static_cast<UINT>(buffer.Stride());
            const UINT offset = 0u;
            m_context->IASetVertexBuffers(slot, 1u, buffers, &stride, &offset);
        }

        void D3DCommandList::SetIndexBuffer(const D3DBuffer& buffer) noexcept
        {
            if (m_context == nullptr || !buffer.IsValid())
            {
                return;
            }
            m_context->IASetIndexBuffer(buffer.Native(), buffer.Format(), 0u);
        }

        void D3DCommandList::SetTopology(Topology topology) noexcept
        {
            if (m_context == nullptr)
            {
                return;
            }
            m_context->IASetPrimitiveTopology(ToD3d(topology));
        }

        void D3DCommandList::UpdateSubresource(const D3DBuffer& buffer, const void* data, std::size_t bytes) noexcept
        {
            if (m_context == nullptr || !buffer.IsValid() || data == nullptr || bytes == 0u)
            {
                return;
            }
            if (bytes > buffer.ByteSize())
            {
                NS_LOG_ERROR(
                    Graphics, "D3DCommandList::Update: buffer サイズ超過 (req={}, max={})", bytes, buffer.ByteSize());
                return;
            }

            ID3D11Buffer* native = buffer.Native();
            D3D11_BUFFER_DESC desc{};
            native->GetDesc(&desc);

            switch (desc.Usage)
            {
            case D3D11_USAGE_DYNAMIC:
                MapAndCopy(m_context, native, data, bytes);
                break;
            case D3D11_USAGE_DEFAULT:
            {
                D3D11_BOX box{};
                box.right = static_cast<UINT>(bytes);
                box.bottom = 1u;
                box.back = 1u;
                m_context->UpdateSubresource(native, 0u, &box, data, static_cast<UINT>(bytes), 0u);
                break;
            }
            default:
                NS_LOG_ERROR(Graphics,
                             "D3DCommandList::Update: IMMUTABLE/STAGING buffer は更新不可 (usage={})",
                             static_cast<int>(desc.Usage));
                break;
            }
        }

        void D3DCommandList::UpdateSubresource(const D3DTexture& texture, const void* data, uint rowPitch) noexcept
        {
            if (m_context == nullptr || !texture.IsValid() || data == nullptr || rowPitch == 0u)
            {
                return;
            }

            ID3D11Texture2D* native = texture.Native();
            if (native == nullptr)
            {
                return;
            }

            D3D11_TEXTURE2D_DESC desc{};
            native->GetDesc(&desc);

            switch (desc.Usage)
            {
            case D3D11_USAGE_DEFAULT:
                m_context->UpdateSubresource(native, 0u, nullptr, data, rowPitch, 0u);
                break;
            case D3D11_USAGE_DYNAMIC:
            {
                // Map が返す RowPitch はドライバ都合で rowPitch と異なり得るので行ごとにコピーする
                D3D11_MAPPED_SUBRESOURCE mapped{};
                if (FAILED(m_context->Map(native, 0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped)))
                {
                    return;
                }
                const std::byte* src = static_cast<const std::byte*>(data);
                std::byte* dst = static_cast<std::byte*>(mapped.pData);
                for (UINT y = 0u; y < desc.Height; ++y)
                {
                    std::memcpy(dst + static_cast<std::size_t>(y) * mapped.RowPitch,
                                src + static_cast<std::size_t>(y) * rowPitch,
                                rowPitch);
                }
                m_context->Unmap(native, 0u);
                break;
            }
            default:
                NS_LOG_ERROR(Graphics,
                             "D3DCommandList::Update: IMMUTABLE/STAGING texture は更新不可 (usage={})",
                             static_cast<int>(desc.Usage));
                break;
            }
        }

        namespace
        {
            template <typename D3DStageShader>
            void SetStageShader(ID3D11DeviceContext* context,
                                const D3DShader& shader,
                                ShaderType expected,
                                const char* methodName,
                                const char* stageLabel,
                                void (STDMETHODCALLTYPE ID3D11DeviceContext::*setter)(D3DStageShader*,
                                                                                      ID3D11ClassInstance* const*,
                                                                                      UINT)) noexcept
            {
                if (context == nullptr)
                {
                    return;
                }
                if (shader.Type() != expected)
                {
                    NS_LOG_ERROR(Graphics,
                                 "D3DCommandList::{}: {}以外の D3DShader を渡した (type={})",
                                 methodName,
                                 stageLabel,
                                 static_cast<int>(shader.Type()));
                    return;
                }
                ID3D11DeviceChild* raw = shader.Native();
                if (raw == nullptr)
                {
                    return;
                }
                (context->*setter)(static_cast<D3DStageShader*>(raw), nullptr, 0u);
            }

            void SetStageSrv(ID3D11DeviceContext* context,
                             const D3DTexture& texture,
                             uint slot,
                             void (STDMETHODCALLTYPE ID3D11DeviceContext::*setter)(UINT,
                                                                                   UINT,
                                                                                   ID3D11ShaderResourceView* const*)) noexcept
            {
                ID3D11ShaderResourceView* srv = texture.Srv();
                if (context == nullptr || srv == nullptr)
                {
                    return;
                }
                ID3D11ShaderResourceView* srvs[1] = {srv};
                (context->*setter)(slot, 1u, srvs);
            }

            void SetStageSampler(ID3D11DeviceContext* context,
                                 ID3D11SamplerState* sampler,
                                 uint slot,
                                 void (STDMETHODCALLTYPE ID3D11DeviceContext::*setter)(UINT,
                                                                                       UINT,
                                                                                       ID3D11SamplerState* const*)) noexcept
            {
                if (context == nullptr || sampler == nullptr)
                {
                    return;
                }
                ID3D11SamplerState* samplers[1] = {sampler};
                (context->*setter)(slot, 1u, samplers);
            }

            void SetStageConstantBuffer(ID3D11DeviceContext* context,
                                        const D3DBuffer& buffer,
                                        uint slot,
                                        void (STDMETHODCALLTYPE ID3D11DeviceContext::*setter)(UINT,
                                                                                              UINT,
                                                                                              ID3D11Buffer* const*)) noexcept
            {
                if (context == nullptr || !buffer.IsValid())
                {
                    return;
                }
                ID3D11Buffer* buffers[1] = {buffer.Native()};
                (context->*setter)(slot, 1u, buffers);
            }
        }

        void D3DCommandList::VSSetShader(const D3DShader& shader) noexcept
        {
            SetStageShader(m_context, shader, ShaderType::Vertex, "VSSetShader", "頂点", &ID3D11DeviceContext::VSSetShader);
        }

        void D3DCommandList::VSSetShaderResource(const D3DTexture& texture, uint slot) noexcept
        {
            SetStageSrv(m_context, texture, slot, &ID3D11DeviceContext::VSSetShaderResources);
        }

        // サンプラーは NS にラッパ型が無いため生の ID3D11SamplerState* をそのまま受ける
        void D3DCommandList::VSSetSampler(ID3D11SamplerState* sampler, uint slot) noexcept
        {
            SetStageSampler(m_context, sampler, slot, &ID3D11DeviceContext::VSSetSamplers);
        }

        void D3DCommandList::VSSetConstantBuffer(const D3DBuffer& buffer, uint slot) noexcept
        {
            SetStageConstantBuffer(m_context, buffer, slot, &ID3D11DeviceContext::VSSetConstantBuffers);
        }

        void D3DCommandList::PSSetShader(const D3DShader& shader) noexcept
        {
            SetStageShader(m_context, shader, ShaderType::Pixel, "PSSetShader", "ピクセル", &ID3D11DeviceContext::PSSetShader);
        }

        void D3DCommandList::PSSetShaderResource(const D3DTexture& texture, uint slot) noexcept
        {
            SetStageSrv(m_context, texture, slot, &ID3D11DeviceContext::PSSetShaderResources);
        }

        void D3DCommandList::PSSetSampler(ID3D11SamplerState* sampler, uint slot) noexcept
        {
            SetStageSampler(m_context, sampler, slot, &ID3D11DeviceContext::PSSetSamplers);
        }

        void D3DCommandList::PSSetConstantBuffer(const D3DBuffer& buffer, uint slot) noexcept
        {
            SetStageConstantBuffer(m_context, buffer, slot, &ID3D11DeviceContext::PSSetConstantBuffers);
        }

        void D3DCommandList::UnbindConstantBuffer(uint slot) noexcept
        {
            if (m_context == nullptr)
            {
                return;
            }
            if (slot >= D3D11_COMMONSHADER_CONSTANT_BUFFER_API_SLOT_COUNT)
            {
                NS_LOG_ERROR(Graphics, "D3DCommandList::UnbindConstantBuffer: スロットが範囲の外 (slot={})", slot);
                return;
            }
            ID3D11Buffer* none[1] = {nullptr};
            m_context->VSSetConstantBuffers(slot, 1u, none);
            m_context->PSSetConstantBuffers(slot, 1u, none);
        }

        void D3DCommandList::UnbindPixelShaderResources(uint first, uint count) noexcept
        {
            if (m_context == nullptr || count == 0u)
            {
                return;
            }
            ID3D11ShaderResourceView* none[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT] = {};
            if (first >= D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT ||
                count > D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT - first)
            {
                NS_LOG_ERROR(Graphics,
                             "D3DCommandList::UnbindPixelShaderResources: 場所が範囲の外 (first={}, count={})",
                             first,
                             count);
                return;
            }
            m_context->PSSetShaderResources(first, count, none);
        }

        void D3DCommandList::GSSetShader(const D3DShader& shader) noexcept
        {
            SetStageShader(m_context, shader, ShaderType::Geometry, "GSSetShader", "ジオメトリ", &ID3D11DeviceContext::GSSetShader);
        }

        void D3DCommandList::GSSetShaderResource(const D3DTexture& texture, uint slot) noexcept
        {
            SetStageSrv(m_context, texture, slot, &ID3D11DeviceContext::GSSetShaderResources);
        }

        void D3DCommandList::GSSetSampler(ID3D11SamplerState* sampler, uint slot) noexcept
        {
            SetStageSampler(m_context, sampler, slot, &ID3D11DeviceContext::GSSetSamplers);
        }

        void D3DCommandList::GSSetConstantBuffer(const D3DBuffer& buffer, uint slot) noexcept
        {
            SetStageConstantBuffer(m_context, buffer, slot, &ID3D11DeviceContext::GSSetConstantBuffers);
        }

        void D3DCommandList::CSSetShader(const D3DShader& shader) noexcept
        {
            SetStageShader(m_context, shader, ShaderType::Compute, "CSSetShader", "コンピュート", &ID3D11DeviceContext::CSSetShader);
        }

        void D3DCommandList::CSSetShaderResource(const D3DTexture& texture, uint slot) noexcept
        {
            SetStageSrv(m_context, texture, slot, &ID3D11DeviceContext::CSSetShaderResources);
        }

        void D3DCommandList::CSSetSampler(ID3D11SamplerState* sampler, uint slot) noexcept
        {
            SetStageSampler(m_context, sampler, slot, &ID3D11DeviceContext::CSSetSamplers);
        }

        void D3DCommandList::CSSetConstantBuffer(const D3DBuffer& buffer, uint slot) noexcept
        {
            SetStageConstantBuffer(m_context, buffer, slot, &ID3D11DeviceContext::CSSetConstantBuffers);
        }

        void D3DCommandList::DrawIndexed(uint indexCount) noexcept
        {
            if (m_context != nullptr)
            {
                m_context->DrawIndexed(indexCount, 0u, 0);
            }
        }

        void D3DCommandList::Draw(uint vertexCount) noexcept
        {
            if (m_context != nullptr)
            {
                m_context->Draw(vertexCount, 0u);
            }
        }

        void D3DCommandList::DrawFromVertexId(uint vertexCount) noexcept
        {
            if (m_context == nullptr)
            {
                return;
            }
            m_context->IASetInputLayout(nullptr);
            SetTopology(Topology::TriangleList);
            Draw(vertexCount);
        }

        ID3D11DeviceContext* D3DCommandList::Native() const noexcept { return m_context; }

        ID3D11DeviceContext* D3DCommandList::operator->() const noexcept
        {
            return m_context;
        }
    }
}
