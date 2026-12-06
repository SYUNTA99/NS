#include "NSlib/UI/ImageRect.h"

#include "NSlib/Gfx/Render/ScreenOverlay.h"

namespace NS
{
    namespace UI
    {
        void ImageRect::OnDraw(Gfx::ScreenOverlay& overlay, const WidgetRect& rectPx, float alpha)
        {
            if (m_texture == nullptr)
            {
                return;
            }
            const float effective = m_tint.A() * alpha;
            if (effective <= 0.0f)
            {
                return;
            }

            overlay.DrawScreenImage(rectPx.x,
                                    rectPx.y,
                                    rectPx.width,
                                    rectPx.height,
                                    *m_texture,
                                    m_uvRect,
                                    Color{m_tint.R(), m_tint.G(), m_tint.B(), effective},
                                    m_flash);
        }
    }
}
