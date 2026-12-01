#pragma once

#include "NSlib/UI/Widget.h"

namespace NS
{
    namespace UI
    {
        class ColorRect : public Widget
        {
        public:
            void SetColor(const Color& color) noexcept { m_color = color; }
            [[nodiscard]] const Color& GetColor() const noexcept { return m_color; }

        protected:
            void OnDraw(Gfx::ScreenOverlay& overlay, const WidgetRect& rectPx, float alpha) override;

        private:
            Color m_color{1.0f, 1.0f, 1.0f, 1.0f};
        };
    }
}
