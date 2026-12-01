#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Gfx/D3dCommon.h"

#include <memory>

namespace NS
{
    namespace Gfx
    {
        enum class CullMode
        {
            None,
            Back,
            Front
        };

        enum class FillMode
        {
            Solid,
            Wireframe
        };

        enum class BlendMode
        {
            Opaque,
            Alpha,
            Additive
        };

        enum class DepthMode
        {
            ReadWrite,
            ReadOnly,
            Disabled,
            Occluded
        };

        //! D3DPipeline 構築パラメータ
        struct D3DPipelineDesc
        {
            CullMode cull = CullMode::Back;
            FillMode fill = FillMode::Solid;
            BlendMode blend = BlendMode::Opaque;
            DepthMode depth = DepthMode::ReadWrite;
        };

        //! ラスタライザやブレンドなどの描画ステートを一括管理するクラス
        class D3DPipeline : public NonCopyable
        {
        public:
            [[nodiscard]] static std::unique_ptr<D3DPipeline> Create(const D3DPipelineDesc& desc) noexcept;

            ~D3DPipeline();

            [[nodiscard]] bool IsValid() const noexcept;

            [[nodiscard]] const D3DPipelineDesc& Desc() const noexcept;

            [[nodiscard]] ID3D11RasterizerState* RasterizerState() const noexcept;
            [[nodiscard]] ID3D11BlendState* BlendState() const noexcept;
            [[nodiscard]] ID3D11DepthStencilState* DepthStencilState() const noexcept;

        private:
            D3DPipeline() noexcept = default;

            D3DPipelineDesc m_desc{};
            ComPtr<ID3D11RasterizerState> m_rasterizer;
            ComPtr<ID3D11BlendState> m_blend;
            ComPtr<ID3D11DepthStencilState> m_depthStencil;
            bool m_valid = false;
        };

    }
}
