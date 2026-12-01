#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/UI/UICanvas.h"
#include "NSlib/UI/Widget.h"

namespace NS
{
    namespace Gfx
    {
        class ScreenOverlay;
    }
}

namespace NS
{
    namespace UI
    {
        class WidgetTree : public NonCopyable
        {
        public:
            WidgetTree();

            [[nodiscard]] Widget& Root() noexcept { return m_root; }

            void Layout(const UICanvas& canvas) noexcept;

            void Draw(Gfx::ScreenOverlay* overlay, const UICanvas& canvas);

            [[nodiscard]] bool ConsumesPointer(const UICanvas& canvas, float px, float py) const noexcept;

        private:
            Widget m_root;
        };
    }
}
