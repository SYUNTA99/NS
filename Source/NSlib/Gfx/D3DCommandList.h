#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Gfx/D3dCommon.h"

#include <cstddef>

namespace NS
{
    namespace Gfx
    {
        class D3DBuffer;
        class D3DTexture;
        class D3DShader;
        class D3DPipeline;
        enum class Topology;

        //! SaveTargets で保存した描画先・深度・ビューポート
        struct SavedTargets
        {
            ComPtr<ID3D11RenderTargetView> color;
            ComPtr<ID3D11DepthStencilView> depth;
            D3D11_VIEWPORT viewport{};
            bool hasViewport = false;
        };

        //! D3DDevice が所有する描画コンテキスト
        class D3DCommandList : public NonCopyable
        {
        public:

            void SetRenderTarget(ID3D11RenderTargetView* rtv, ID3D11DepthStencilView* dsv) noexcept;
            void ClearRenderTarget(ID3D11RenderTargetView* rtv, float r, float g, float b, float a) noexcept;
            void ClearDepth(ID3D11DepthStencilView* dsv, float depth = 1.0f) noexcept;
            void SetViewport(float width, float height) noexcept;
            [[nodiscard]] SavedTargets SaveTargets() const noexcept;
            void RestoreTargets(const SavedTargets& saved) noexcept;


            void SetPipeline(const D3DPipeline& pipeline) noexcept;
            void SetInputLayout(ID3D11InputLayout* layout) noexcept;
            void SetVertexBuffer(const D3DBuffer& buffer, uint slot = 0) noexcept;
            void SetIndexBuffer(const D3DBuffer& buffer) noexcept;
            void SetTopology(Topology topology) noexcept;
            void UpdateSubresource(const D3DBuffer& buffer, const void* data, std::size_t bytes) noexcept;
            void UpdateSubresource(const D3DTexture& texture, const void* data, uint rowPitch) noexcept;


            void VSSetShader(const D3DShader& shader) noexcept;
            void VSSetShaderResource(const D3DTexture& texture, uint slot) noexcept;
            void VSSetSampler(ID3D11SamplerState* sampler, uint slot) noexcept;
            void VSSetConstantBuffer(const D3DBuffer& buffer, uint slot) noexcept;

            void PSSetShader(const D3DShader& shader) noexcept;
            void PSSetShaderResource(const D3DTexture& texture, uint slot) noexcept;
            void PSSetSampler(ID3D11SamplerState* sampler, uint slot) noexcept;
            void PSSetConstantBuffer(const D3DBuffer& buffer, uint slot) noexcept;
            void UnbindConstantBuffer(uint slot) noexcept;
            void UnbindPixelShaderResources(uint first, uint count) noexcept;

            void GSSetShader(const D3DShader& shader) noexcept;
            void GSSetShaderResource(const D3DTexture& texture, uint slot) noexcept;
            void GSSetSampler(ID3D11SamplerState* sampler, uint slot) noexcept;
            void GSSetConstantBuffer(const D3DBuffer& buffer, uint slot) noexcept;

            void CSSetShader(const D3DShader& shader) noexcept;
            void CSSetShaderResource(const D3DTexture& texture, uint slot) noexcept;
            void CSSetSampler(ID3D11SamplerState* sampler, uint slot) noexcept;
            void CSSetConstantBuffer(const D3DBuffer& buffer, uint slot) noexcept;


            void DrawIndexed(uint indexCount) noexcept;
            //! 添字バッファの startIndex 番目から indexCount 個を描く
            void DrawIndexed(uint indexCount, uint startIndex);
            void Draw(uint vertexCount) noexcept;
            void DrawFromVertexId(uint vertexCount) noexcept;


            //! 非所有の ID3D11DeviceContext
            [[nodiscard]] ID3D11DeviceContext* Native() const noexcept;
            //! cmd->IASetInputLayout 等、ラップしていない DX11 呼び出しを生 context へそのまま流す
            [[nodiscard]] ID3D11DeviceContext* operator->() const noexcept;

        private:
            friend class D3DDevice;

            //! D3DDevice が自分の immediate context を包んで作る
            explicit D3DCommandList(ID3D11DeviceContext* context) noexcept;

            ID3D11DeviceContext* m_context;
        };
    }
}
