#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"

#include <memory>

namespace NS
{
    namespace Gfx
    {
        class D3DTexture;

        //! シーンをテクスチャへ描くためのオフスクリーン描画先
        class D3DRenderTarget : public NonCopyable
        {
        public:
            [[nodiscard]] static std::unique_ptr<D3DRenderTarget> Create(Size2D size);

            ~D3DRenderTarget();

            [[nodiscard]] bool IsValid() const noexcept;

            [[nodiscard]] Size2D Size() const noexcept;

            void Resize(Size2D size) noexcept;

            [[nodiscard]] D3DTexture* Color() const noexcept;

            [[nodiscard]] D3DTexture* Depth() const noexcept;

            //! UI へ渡すためのカラー SRV ハンドルを取得する
            [[nodiscard]] void* UiTextureHandle() const noexcept;

        private:
            explicit D3DRenderTarget(Size2D size);

            void Build(Size2D size) noexcept;

            std::unique_ptr<D3DTexture> m_color;
            std::unique_ptr<D3DTexture> m_depth;
        };
    }
}
