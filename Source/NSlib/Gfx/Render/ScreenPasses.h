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

        //! ScreenPass.hlsli の ScreenPassConstants (b0) と同じ並び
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

        //! ポストプロセス演出 (画面歪み・ボディマスク描画) を行う
        //! D3DDevice より先に破棄し、shaders の破棄後は描画を呼ばないこと
        class ScreenPasses : public NonCopyable
        {
        public:
            //! shaders は非所有で参照のみ保持する
            explicit ScreenPasses(const BuiltinShaders& shaders) noexcept;
            ~ScreenPasses();

            [[nodiscard]] bool IsValid() const noexcept;

            //! 現在の描画先の色を t0 に渡して全画面を描く。マスク (t1) と深度 (t8) は任意
            //! @return 描けたら true。代替シェーダーか無効な引数の時は false
            [[nodiscard]] bool ApplyPass(D3DDevice& device,
                                         const D3DShader* shader,
                                         ScreenPassCB constants,
                                         std::span<const std::byte> params,
                                         const D3DTexture* mask = nullptr,
                                         const D3DTexture* depth = nullptr) noexcept;

            //! ボディマスクを 0 でクリアして描画先に設定する (深度は現在のものを読み取り専用で共有)
            //! true を返した場合は描画後に EndBodyMask を呼ぶこと
            [[nodiscard]] bool BeginBodyMask(D3DDevice& device) noexcept;

            //! BeginBodyMask と EndBodyMask の間で呼び、深度テストを通過した画素へ 1 を書き込む
            void DrawBodyMaskItem(D3DDevice& device, const DrawItem& item) noexcept;

            //! 描画先・深度・ビューポートを BeginBodyMask 前の状態へ戻す
            void EndBodyMask(D3DDevice& device) noexcept;

            //! ボディマスクを描画しないフレームで呼び、前フレームのマスクを無効化する
            void DropBodyMask() noexcept { m_bodyMaskDrawn = false; }

            //! 現フレームで描画済みのボディマスク (R8_UNORM) を返す。未描画時は nullptr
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
    } // namespace Gfx
} // namespace NS
