#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Gfx/D3DCommandList.h"
#include "NSlib/Gfx/D3dCommon.h"

#include <memory>
#include <span>

namespace NS
{
    namespace Gfx
    {
        class D3DBuffer;
        struct DrawItem;
        class D3DPipeline;
        class D3DDevice;
        class D3DShader;
        class D3DTexture;
        struct BuiltinShaders;

        //! ScreenPass.hlsli の ScreenPassConstants と同じ並び
        struct alignas(16) ScreenPassCB
        {
            Vector2 screenSize{};
            Vector2 originPixel{};
            Vector3 originWorld{};
            float originValid = 0.0f;
            float elapsedFrame = 0.0f;
            float totalFrames = 0.0f;
            float progress = 0.0f;
            float scale = 1.0f;
        };
        static_assert(sizeof(ScreenPassCB) == 48, "ScreenPassConstants とバイト一致が必要");

        class ScreenPasses : public NonCopyable
        {
        public:
            explicit ScreenPasses(const BuiltinShaders& shaders) noexcept;
            ~ScreenPasses();

            [[nodiscard]] bool IsValid() const noexcept;

            //! 現在の描画先の色を t0 に渡して全画面を描く
            [[nodiscard]] bool ApplyPass(D3DDevice& device,
                                         const D3DShader* shader,
                                         ScreenPassCB constants,
                                         std::span<const std::byte> params,
                                         const D3DTexture* mask = nullptr,
                                         const D3DTexture* depth = nullptr) noexcept;

            //! ボディマスクを 0 でクリアして描画先に設定する
            [[nodiscard]] bool BeginBodyMask(D3DDevice& device) noexcept;

            void DrawBodyMaskItem(D3DDevice& device, const DrawItem& item) noexcept;

            void EndBodyMask(D3DDevice& device) noexcept;

            void DropBodyMask() noexcept { m_bodyMaskDrawn = false; }

            [[nodiscard]] const D3DTexture* BodyMask() const noexcept;

        private:
            [[nodiscard]] bool EnsureCopy(ID3D11Texture2D& target) noexcept;

            [[nodiscard]] bool EnsureBodyMask(const D3D11_TEXTURE2D_DESC& target) noexcept;

            D3DShader* m_vs = nullptr;
            D3DShader* m_bodyMaskPs = nullptr;
            std::unique_ptr<D3DPipeline> m_writePipeline;
            std::unique_ptr<D3DPipeline> m_bodyMaskPipelines[2];
            std::unique_ptr<D3DBuffer> m_cb;
            std::unique_ptr<D3DBuffer> m_paramBuffer;

            std::unique_ptr<D3DTexture> m_copy;
            D3D11_TEXTURE2D_DESC m_copyDesc{};
            std::unique_ptr<D3DTexture> m_bodyMask;
            bool m_bodyMaskDrawn = false;

            SavedTargets m_saved{};
            bool m_valid = false;
        };
    }
}
