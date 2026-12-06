#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"

#include <cstddef>
#include <memory>
#include <string_view>

namespace NS
{
    namespace Gfx
    {
        class D3DBuffer;
        class D3DPipeline;
        class D3DShader;
        class D3DDevice;
        class D3DTexture;
        struct BuiltinShaders;

        //! fade.ps.hlsl の cbuffer FadeCB とレイアウトを一致させる
        struct alignas(16) FullscreenColorCB
        {
            Float4 color{0.0f, 0.0f, 0.0f, 1.0f};
        };
        static_assert(sizeof(FullscreenColorCB) == 16, "FullscreenColorCB は HLSL の cbuffer FadeCB とバイト一致が必要");

        //! fade_wipe.ps.hlsl の cbuffer FadeWipeCB とレイアウトを一致させる
        struct alignas(16) FullscreenWipeCB
        {
            Float4 color{0.0f, 0.0f, 0.0f, 1.0f};
            //! 描画先の幅と高さ (ピクセル)
            Float2 screenSize{};
            //! 境界が進む向きの単位ベクトル (左上原点のピクセル座標)
            Float2 direction{};
            float progress = 0.0f;
            //! 境界のぼかしの幅 (ピクセル)
            float softPixels = 0.0f;
            //! 0 で覆う、1 で抜ける
            float leaving = 0.0f;
            float padding = 0.0f;
        };
        static_assert(sizeof(FullscreenWipeCB) == 48, "FullscreenWipeCB は HLSL の cbuffer FadeWipeCB とバイト一致が必要");

        //! ui_rect.vs.hlsl / ui_rect.ps.hlsl の cbuffer UiRectCB とレイアウトを一致させる
        struct alignas(16) ScreenRectCB
        {
            Float4 rect{};
            Float4 color{0.0f, 0.0f, 0.0f, 1.0f};
        };
        static_assert(sizeof(ScreenRectCB) == 32, "ScreenRectCB は HLSL の cbuffer UiRectCB とバイト一致が必要");

        //! ui_image.vs.hlsl / ui_image.ps.hlsl の cbuffer UiImageCB とレイアウトを一致させる
        struct alignas(16) ScreenImageCB
        {
            Float4 rect{};
            Float4 uvRect{};
            Float4 tint{1.0f, 1.0f, 1.0f, 1.0f};
            //! 掛けた色を白へ寄せる割合 (0〜1)
            float flash = 0.0f;
            float padding[3]{};
        };
        static_assert(sizeof(ScreenImageCB) == 64, "ScreenImageCB は HLSL の cbuffer UiImageCB とバイト一致が必要");

        //! ui_line.vs.hlsl / ui_line.ps.hlsl の cbuffer UiLineCB とレイアウトを一致させる
        struct alignas(16) ScreenLineCB
        {
            Float4 cornersA{};
            Float4 cornersB{};
            Float4 color{0.0f, 0.0f, 0.0f, 1.0f};
        };
        static_assert(sizeof(ScreenLineCB) == 48, "ScreenLineCB は HLSL の cbuffer UiLineCB とバイト一致が必要");

        //! 左上原点のピクセル座標の両端と太さから、線の四隅をクリップ空間で作る
        [[nodiscard]] bool MakeScreenLineConstants(float startX,
                                                   float startY,
                                                   float endX,
                                                   float endY,
                                                   float thickness,
                                                   const Color& color,
                                                   Size2D targetSize,
                                                   ScreenLineCB& outLine) noexcept;

        //! 現在の描画先の最前面へ全画面色や矩形を半透明合成する
        class ScreenOverlay : public NonCopyable
        {
        public:
            ScreenOverlay(D3DDevice* device, const BuiltinShaders& shaders) noexcept;
            ~ScreenOverlay();

            void DrawFullscreenColor(const Color& color) noexcept;

            //! 斜めの境界で画面の一方を color で覆う。leaving が偽なら progress 0 で何も覆わず 1 で全部を覆い、
            //! 真なら progress 0 で全部を覆い 1 で何も覆わない。どちらも境界は angleDegrees の向きへ進む。
            //! softness は境界のぼかしの幅で、画面の幅に対する割合。ワイプのシェーダーが使えない時は覆う割合の不透明度で全画面を塗る
            void DrawFullscreenWipe(
                const Color& color, float progress, bool leaving, float angleDegrees, float softness) noexcept;

            void DrawScreenRect(float x, float y, float width, float height, const Color& color) noexcept;

            //! 左上原点のピクセル座標の両端を結ぶ、太さ thickness の線を半透明合成する
            void DrawScreenLine(
                float startX, float startY, float endX, float endY, float thickness, const Color& color) noexcept;

            //! texture の uvRect (左上の u・v、右下の u・v) の範囲を、左上原点のピクセル座標の矩形へ tint を掛けて半透明合成する。
            //! flash は掛けた後の色を白へ寄せる割合で、0〜1 に収める。不透明度は変えない
            void DrawScreenImage(float x,
                                 float y,
                                 float width,
                                 float height,
                                 const D3DTexture& texture,
                                 const Float4& uvRect,
                                 const Color& tint,
                                 float flash = 0.0f) noexcept;

        private:
            struct Pass
            {
                std::unique_ptr<D3DBuffer> cb;
                std::unique_ptr<D3DPipeline> pipeline;
                bool tried = false;
                bool ready = false;
            };

            [[nodiscard]] bool EnsurePass(Pass& pass,
                                          const D3DShader* vs,
                                          const D3DShader* ps,
                                          std::size_t constantBytes,
                                          std::string_view label) noexcept;

            void DrawPass(const Pass& pass,
                          const D3DShader& vs,
                          const D3DShader& ps,
                          const void* constants,
                          std::size_t constantBytes,
                          uint vertexCount,
                          bool vsReadsConstants) noexcept;

            D3DDevice* m_device = nullptr;
            D3DShader* m_fullscreenVs = nullptr;
            D3DShader* m_fadePs = nullptr;
            D3DShader* m_fadeWipePs = nullptr;
            D3DShader* m_screenRectVs = nullptr;
            D3DShader* m_screenRectPs = nullptr;
            D3DShader* m_screenLineVs = nullptr;
            D3DShader* m_screenLinePs = nullptr;
            D3DShader* m_screenImageVs = nullptr;
            D3DShader* m_screenImagePs = nullptr;
            Pass m_fullscreen;
            Pass m_fullscreenWipe;
            Pass m_screenRect;
            Pass m_screenLine;
            Pass m_screenImage;
        };
    }
}
