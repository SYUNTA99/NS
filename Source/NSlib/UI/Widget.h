#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"

#include <memory>
#include <utility>
#include <vector>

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
        struct WidgetRect
        {
            float x = 0.0f;
            float y = 0.0f;
            float width = 0.0f;
            float height = 0.0f;

            [[nodiscard]] bool Contains(float px, float py) const noexcept
            {
                return px >= x && px < x + width && py >= y && py < y + height;
            }
        };

        class Widget : public NonCopyable
        {
        public:
            Widget() = default;
            virtual ~Widget() = default;

            template <class T, class... Args> T* AddChild(Args&&... args)
            {
                std::unique_ptr<T> child = std::make_unique<T>(std::forward<Args>(args)...);
                T* raw = child.get();
                m_children.push_back(std::move(child));
                return raw;
            }

            [[nodiscard]] bool HasChildren() const noexcept { return !m_children.empty(); }

            void SetAnchor(const Vector2& anchor) noexcept { m_anchor = anchor; }
            void SetPivot(const Vector2& pivot) noexcept { m_pivot = pivot; }
            void SetOffset(const Vector2& offset) noexcept { m_offset = offset; }
            void SetSize(const Vector2& size) noexcept { m_size = size; }
            void SetStretch(bool stretch) noexcept { m_stretch = stretch; }
            void SetVisible(bool visible) noexcept { m_visible = visible; }
            [[nodiscard]] bool IsVisible() const noexcept { return m_visible; }
            void SetAlpha(float alpha) noexcept { m_alpha = alpha; }
            [[nodiscard]] float Alpha() const noexcept { return m_alpha; }
            void SetBlocksInput(bool blocks) noexcept { m_blocksInput = blocks; }
            [[nodiscard]] bool BlocksInput() const noexcept { return m_blocksInput; }

            [[nodiscard]] WidgetRect ResolveRect(const WidgetRect& parent) const noexcept;

            [[nodiscard]] const WidgetRect& LayoutRect() const noexcept { return m_layoutRect; }

            void Layout(const WidgetRect& parent) noexcept;

            void Draw(Gfx::ScreenOverlay& overlay, float parentAlpha, float scale);

            [[nodiscard]] bool HitTest(float px, float py) const noexcept;

        protected:
            virtual void OnDraw(Gfx::ScreenOverlay&, const WidgetRect& /*rectPx*/, float /*alpha*/) {}

        private:
            Vector2 m_anchor{0.0f, 0.0f};
            Vector2 m_pivot{0.0f, 0.0f};
            Vector2 m_offset{0.0f, 0.0f};
            Vector2 m_size{0.0f, 0.0f};
            bool m_stretch = false;
            bool m_visible = true;
            float m_alpha = 1.0f;
            bool m_blocksInput = false;

            WidgetRect m_layoutRect{};
            std::vector<std::unique_ptr<Widget>> m_children;
        };
    }
}
