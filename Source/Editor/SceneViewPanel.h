#pragma once

#include "Editor/ViewportSurface.h"
#include "NSlib/Core/NonCopyable.h"

struct ImVec2;

namespace NS
{
    namespace Ed
    {
        class EditorCtrl;

        class SceneViewPanel : public NonCopyable
        {
        public:
            void SetInitialSize(const Size2D& size) noexcept { m_surface.SetInitialSize(size); }

            void ResetVisibility() noexcept { m_surface.ResetVisibility(); }

            void Render(EditorCtrl& editor, bool previewing = false) noexcept;

            [[nodiscard]] std::optional<SceneView> PreviewView(EditorCtrl& editor) const noexcept;

            void Suppress(EditorCtrl& editor) noexcept;

            void ClearForHiddenUi(EditorCtrl& editor) noexcept;

            [[nodiscard]] std::optional<SceneView> CollectView(EditorCtrl& editor) noexcept;

            //! 描画先を破棄する
            void ReleaseTarget() noexcept { m_surface.Release(); }

            [[nodiscard]] bool IsFreeFlying() const noexcept { return m_freeFlying; }

            [[nodiscard]] bool ConsumeFreeFlyReleased() noexcept;

            //! 全ボタン解放中だけ、カーソルの重なりに合わせて受付を更新する
            void UpdateMouseLatch() noexcept;

            [[nodiscard]] bool IsMouseLatched() const noexcept { return m_mouseLatch; }

            [[nodiscard]] bool IsFreeViewLatched() const noexcept { return m_freeViewLatch; }

            [[nodiscard]] bool IsFocused() const noexcept { return m_surface.IsFocused(); }

        private:
            void TickFreeViewInput(EditorCtrl& editor) noexcept;

            ViewportSurface m_surface;
            bool m_editHovered = false;
            bool m_mouseLatch = false;
            bool m_freeViewHovered = false;
            bool m_freeViewLatch = false;
            bool m_freeFlying = false;
            bool m_wasFreeFlying = false;
        };
    }
}
