#pragma once

#include "Editor/ViewportSurface.h"
#include "NSlib/Core/NonCopyable.h"

namespace NS
{
    namespace Ed
    {
        class EditorController;

        class GameViewPanel : public NonCopyable
        {
        public:
            static constexpr float k_GameAspect = 16.0f / 9.0f;

            GameViewPanel() noexcept { m_surface.SetFixedAspect(k_GameAspect); }

            void SetInitialSize(const Size2D& size) noexcept { m_surface.SetInitialSize(size); }

            void ResetVisibility() noexcept { m_surface.ResetVisibility(); }

            void Render(EditorController& editor) noexcept;

            void Suppress(EditorController& editor) noexcept;

            [[nodiscard]] std::optional<SceneView> CollectView(EditorController& editor) noexcept;

            [[nodiscard]] std::optional<SceneView> PreviewView() const noexcept;

            //! 描画先を破棄する
            void ReleaseTarget() noexcept { m_surface.Release(); }

            //! 全ボタン解放中だけ、カーソルの重なりに合わせて受付を更新する
            void UpdateMouseLatch() noexcept;

            [[nodiscard]] bool IsMouseLatched() const noexcept { return m_mouseLatch; }

            [[nodiscard]] bool IsFocused() const noexcept { return m_surface.IsFocused(); }

        private:
            ViewportSurface m_surface;
            bool m_hovered = false;
            bool m_mouseLatch = false;
        };
    }
}
