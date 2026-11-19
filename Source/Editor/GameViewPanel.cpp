#include "Editor/GameViewPanel.h"

#include "Editor/EditorController.h"
#include "Editor/PanelIds.h"
#include "Editor/TimelinePreview.h"
#include "NSlib/CoreObject/Scene/Scene.h"

#include <imgui.h>

namespace NS
{
    namespace Ed
    {
        void GameViewPanel::Render(EditorController& editor) noexcept
        {
            m_hovered = false;
            const bool playMode = editor.CurrentMode() == EditorController::Mode::Play;

            ImVec2 rectMin{};
            ImVec2 rectMax{};
            bool hovered = false;
            bool imageClicked = false;
            if (m_surface.BeginView(k_PanelGame, rectMin, rectMax, hovered))
            {
                // 入力を受け持つのはプレイ中だけ。編集中はゲームカメラを映すが操作は Scene 側
                if (playMode)
                {
                    m_hovered = hovered;
                    editor.SetGameView(static_cast<int>(rectMin.x),
                                       static_cast<int>(rectMin.y),
                                       static_cast<int>(rectMax.x - rectMin.x),
                                       static_cast<int>(rectMax.y - rectMin.y),
                                       hovered);
                    imageClicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
                }
            }
            if (playMode && m_surface.IsVisible())
            {
                editor.RecaptureCursorOnGameClick(imageClicked || m_surface.WasTabClicked());
            }
            m_surface.EndView();

            // 入力を持つべきプレイ中に自分が裏なら、編集入力とオーバーレイを止める
            if (playMode && !m_surface.IsVisible())
            {
                editor.HideGameView();
            }
        }

        void GameViewPanel::Suppress(EditorController& editor) noexcept
        {
            m_hovered = false;
            m_surface.ResetVisibility();
            if (editor.CurrentMode() == EditorController::Mode::Play)
            {
                editor.HideGameView();
            }
        }

        std::optional<SceneView> GameViewPanel::CollectView(EditorController& editor) noexcept
        {
            return m_surface.CollectView(editor.GameViewPose());
        }

        bool GameViewPanel::RenderPreview(TimelinePreview& preview)
        {
            // カメラは下見のシーンの物を使うので、姿勢は渡さない
            const std::optional<SceneView> view = m_surface.CurrentView(std::nullopt);
            if (!view.has_value())
            {
                return false;
            }
            return preview.RenderView(*view);
        }

        void GameViewPanel::UpdateMouseLatch() noexcept
        {
            // マウスボタンを離すまで、パネルから始めたドラッグを外でも続ける
            if (!ImGui::IsAnyMouseDown())
            {
                m_mouseLatch = m_hovered;
            }
        }
    } // namespace Ed
} // namespace NS
