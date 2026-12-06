#pragma once

#include "NSlib/UI/Widget.h"

namespace NS
{
    namespace Gfx
    {
        class D3DTexture;
    }
}

namespace NS
{
    namespace UI
    {
        //! テクスチャの uvRect の範囲を、配置の矩形へ tint を掛けて描く部品。テクスチャは持ち主が生かしておく
        class ImageRect : public Widget
        {
        public:
            void SetTexture(const Gfx::D3DTexture* texture) noexcept { m_texture = texture; }
            [[nodiscard]] const Gfx::D3DTexture* GetTexture() const noexcept { return m_texture; }

            //! 左上の u・v、右下の u・v
            void SetUvRect(const Float4& uvRect) noexcept { m_uvRect = uvRect; }
            [[nodiscard]] const Float4& GetUvRect() const noexcept { return m_uvRect; }

            void SetTint(const Color& tint) noexcept { m_tint = tint; }
            [[nodiscard]] const Color& GetTint() const noexcept { return m_tint; }

            //! 掛けた後の色を白へ寄せる割合。0 で元の色、1 で不透明な所が白になる
            void SetFlash(float flash) noexcept { m_flash = flash; }
            [[nodiscard]] float Flash() const noexcept { return m_flash; }

        protected:
            void OnDraw(Gfx::ScreenOverlay& overlay, const WidgetRect& rectPx, float alpha) override;

        private:
            const Gfx::D3DTexture* m_texture = nullptr;
            Float4 m_uvRect{0.0f, 0.0f, 1.0f, 1.0f};
            Color m_tint{1.0f, 1.0f, 1.0f, 1.0f};
            float m_flash = 0.0f;
        };
    }
}
