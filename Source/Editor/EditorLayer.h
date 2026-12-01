#pragma once

#include "Editor/ActionTimelinePanel.h"
#include "Editor/ActorListPanel.h"
#include "Editor/AssetsPanel.h"
#include "Editor/ConsolePanel.h"
#include "Editor/DockController.h"
#include "Editor/GameViewPanel.h"
#include "Editor/InspectorPanel.h"
#include "Editor/QuitModal.h"
#include "Editor/SceneViewPanel.h"
#include "NSlib/App/Layer.h"
#include "NSlib/Core/Windows/InputReader.h"

#include <memory>

namespace NS
{
    namespace UI
    {
        class ImGuiContext;
    }
}

namespace NS
{
    namespace Ed
    {
        class EditorController;

        //! ゲームの更新・描画に編集用の UI と自由視点を重ねるレイヤー
        class EditorLayer : public Layer
        {
        public:
            EditorLayer();
            ~EditorLayer() override;

            void OnAttach() override;
            void OnDetach() override;
            void OnUpdate() override;
            void OnRender() override;

        private:
            static void HandleModeToggleInput(EditorController& editor, const OS::InputPresses& presses) noexcept;
            static void HandlePauseInput(EditorController& editor, const OS::InputPresses& presses) noexcept;

            void HandleUiVisibilityInput(EditorController& editor, const OS::InputPresses& presses) noexcept;

            void RenderMainMenuBar(EditorController& editor) noexcept;

            [[nodiscard]] static float RenderPlayToolbar(EditorController& editor) noexcept;

            void RenderMaximizedPanel(EditorController& editor, float topOffset) noexcept;

            static void HandleEditShortcuts(EditorController& editor, const OS::InputPresses& presses) noexcept;

            std::unique_ptr<UI::ImGuiContext> m_imgui;
            std::unique_ptr<EditorController> m_controller;
            OS::InputReader m_inputReader;

            ActorListPanel m_actorList;
            InspectorPanel m_inspector;
            ConsolePanel m_console;
            AssetsPanel m_assets;
            QuitModal m_quitModal;
            DockController m_dock;
            SceneViewPanel m_sceneView;
            GameViewPanel m_gameView;
            ActionTimelinePanel m_actionTimeline;

            bool m_uiVisible = true;
            bool m_previewViewsOpened = false;
            bool m_lastModeWasPlay = false;
        };
    }
}
