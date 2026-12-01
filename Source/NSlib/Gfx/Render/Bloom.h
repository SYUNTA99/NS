#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Gfx/D3DCommandList.h"
#include "NSlib/Gfx/D3dCommon.h"

#include <memory>
#include <vector>

namespace NS
{
    namespace Gfx
    {
        class D3DBuffer;
        class D3DPipeline;
        class D3DDevice;
        class D3DShader;
        class D3DTexture;
        struct BuiltinShaders;

        //! bloom.hlsli の cbuffer BloomCB とレイアウトを一致させる
        struct alignas(16) BloomCB
        {
            float sourceTexel[2]{};
            float destinationTexel[2]{};
            float threshold = 0.0f;
            float intensity = 0.0f;
            float padding[2]{};
        };
        static_assert(sizeof(BloomCB) == 32, "BloomCB は HLSL の cbuffer BloomCB とバイト一致が必要");

        //! 閾値 1.0 ではトーンマップ後の通常描画を除外し HDR 発光のみを抽出する
        struct BloomDesc
        {
            float threshold = 1.0f;
            float intensity = 0.2f;
            int levels = 5;
        };

        //! HDR の高輝度領域を縮小・ぼかして元の描画先へ加算する
        class Bloom : public NonCopyable
        {
        public:
            Bloom(const BloomDesc& desc, const BuiltinShaders& shaders) noexcept;
            ~Bloom();

            [[nodiscard]] bool IsValid() const noexcept;

            void BeginWorld(D3DDevice& device, const Color& clearColor) noexcept;

            void EndWorld(D3DDevice& device) noexcept;

        private:
            [[nodiscard]] bool EnsureTargets(Size2D size) noexcept;

            void DrawPass(D3DCommandList& cmd,
                          const D3DShader& pixelShader,
                          const D3DPipeline& pipeline,
                          const D3DTexture& source,
                          const D3DTexture* scene,
                          ID3D11RenderTargetView* destination,
                          Size2D destinationSize) noexcept;

            BloomDesc m_desc{};

            D3DShader* m_vs = nullptr;
            D3DShader* m_thresholdPs = nullptr;
            D3DShader* m_downPs = nullptr;
            D3DShader* m_upPs = nullptr;
            D3DShader* m_compositePs = nullptr;
            std::unique_ptr<D3DPipeline> m_writePipeline;
            std::unique_ptr<D3DPipeline> m_addPipeline;
            std::unique_ptr<D3DBuffer> m_cb;

            Size2D m_size{0, 0};
            std::unique_ptr<D3DTexture> m_scene;
            std::unique_ptr<D3DTexture> m_bright;
            std::vector<std::unique_ptr<D3DTexture>> m_levels;

            SavedTargets m_saved{};
            bool m_active = false;
            bool m_valid = false;
        };
    }
}
