#include "NSlib/UI/UICanvas.h"

namespace NS
{
    namespace UI
    {
        UICanvas MakeUICanvas(float viewportWidth, float viewportHeight) noexcept
        {
            if (viewportWidth <= 0.0f || viewportHeight <= 0.0f)
            {
                return UICanvas{};
            }

            UICanvas canvas;
            canvas.scale = viewportHeight / UICanvas::REFERENCE_HEIGHT;
            canvas.rect = WidgetRect{0.0f, 0.0f, viewportWidth / canvas.scale, UICanvas::REFERENCE_HEIGHT};
            return canvas;
        }
    }
}
