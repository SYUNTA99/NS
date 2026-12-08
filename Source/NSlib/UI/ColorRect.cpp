#include "NSlib/UI/ColorRect.h"

#include "NSlib/CoreRender/ScreenOverlay.h"

namespace NS
{
    namespace UI
    {
        void ColorRect::OnDraw(ScreenOverlay& overlay, const WidgetRect& rectPx, float alpha)
        {
            const float effective = m_color.A() * alpha;
            if (effective <= 0.0f)
            {
                return;
            }

            overlay.DrawScreenRect(rectPx.x,
                                   rectPx.y,
                                   rectPx.width,
                                   rectPx.height,
                                   Color{m_color.R(), m_color.G(), m_color.B(), effective});
        }
    }
}
