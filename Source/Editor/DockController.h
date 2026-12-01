#pragma once

#include "NSlib/Core/NonCopyable.h"

#include <string>

namespace NS
{
    namespace Ed
    {
        class DockController : public NonCopyable
        {
        public:
            enum class Placement
            {
                Tab,
                Left,
                Right,
                Above,
                Below,
                Floating
            };

            void RenderDockSpaceHost(float topOffset, bool keepAliveOnly = false) noexcept;

            void RenderWindowMenu() noexcept;
            void MovePanel(const char* panel, const char* target, Placement placement) noexcept;
            void ShowPreviewViews() noexcept;
            void ResetLayout() noexcept;
            [[nodiscard]] bool SaveLayout(const char* path) const;
            [[nodiscard]] bool LoadLayout(const char* path);

            void RenderMaximizeButton(bool shortcutsBlocked) noexcept;

            void TickTabFocus() noexcept;

            [[nodiscard]] bool IsMaximized() const noexcept { return !m_maximizedPanel.empty(); }

            [[nodiscard]] const std::string& MaximizedPanel() const noexcept { return m_maximizedPanel; }

            //! 全面化に入る直前のウィンドウ配置を復元する
            void ClearMaximized() noexcept { ExitMaximize(); }

            void EnterMaximize(const char* name) noexcept;

            void ExitMaximize() noexcept;

        private:
            void RenderPanelMenu(const char* panel) noexcept;

            std::string m_maximizedPanel;
            std::string m_savedImGuiIni;  // 全面化に入る直前のドックレイアウト
            int m_dockFocusPending = 0;
            bool m_resetPending = false;
            const char* m_normalIniFilename = nullptr;
            std::string m_layoutStatus;
        };
    }
}
