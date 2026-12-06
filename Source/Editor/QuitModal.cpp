#include "Editor/QuitModal.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"

#include "Editor/ActionTimelinePanel.h"
#include "Editor/EditorMode.h"
#include "Editor/EditorUi.h"
#include "Editor/EditorController.h"
#include "NSlib/App/Application.h"

#include <imgui.h>

namespace NS
{
    namespace Ed
    {
        bool HasUnsavedWork(const EditorController& editor, const ActionTimelinePanel& timeline) noexcept
        {
            return editor.HasUnsavedSceneChanges() || timeline.HasUnsavedChanges() || editor.HasUnsavedAssetWrites();
        }

        bool SaveAllForQuit(EditorController& editor, ActionTimelinePanel& timeline) noexcept
        {
            bool sceneSaved = true;
            if (editor.HasUnsavedSceneChanges())
            {
                sceneSaved = editor.Editor().SaveForQuit();
            }
            bool timelineSaved = true;
            if (timeline.HasUnsavedChanges())
            {
                timelineSaved = timeline.SaveAll();
            }
            const bool assetsSaved = editor.SavePendingAssets();
            return sceneSaved && timelineSaved && assetsSaved;
        }

        bool QuitModal::RequestQuit(bool hasUnsavedWork) noexcept
        {
            if (m_confirmed || !hasUnsavedWork)
            {
                m_open = false;
                return true;
            }
            // まだ確認していない終了要求は modal を開いて握りつぶす
            m_open = true;
            m_saveFailed = false;
            return false;
        }

        void QuitModal::Render(EditorController& editor, ActionTimelinePanel& timeline) noexcept
        {
            if (!m_open)
            {
                return;
            }
            constexpr const char* QUIT_MODAL_TITLE = "終了の確認";
            if (!ImGui::IsPopupOpen(QUIT_MODAL_TITLE))
            {
                ImGui::OpenPopup(QUIT_MODAL_TITLE);
            }
            ImGuiViewport* const vp = ImGui::GetMainViewport();
            if (vp != nullptr)
            {
                ImGui::SetNextWindowPos(vp->GetWorkCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            }
            constexpr ImGuiWindowFlags QUIT_MODAL_FLAGS = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                                          ImGuiWindowFlags_NoCollapse |
                                                          ImGuiWindowFlags_AlwaysAutoResize;
            if (ImGui::BeginPopupModal(QUIT_MODAL_TITLE, nullptr, QUIT_MODAL_FLAGS))
            {
                ImGui::TextUnformatted("変更を保存して終了しますか");
                if (HasUnsavedWork(editor, timeline))
                {
                    ImGui::TextUnformatted("保存していない変更:");
                    if (editor.HasUnsavedSceneChanges())
                    {
                        ImGui::BulletText("シーン");
                    }

                    if (editor.HasUnsavedAssetWrites())
                    {
                        ImGui::BulletText("アセット");
                    }
                    if (timeline.HasUnsavedChanges())
                    {
                        ImGui::BulletText("動作のタイムライン");
                    }
                }
                ImGui::Separator();
                const bool playing = editor.CurrentMode() == EditorController::Mode::Play;
                ImGui::BeginDisabled(playing);
                const bool saveClicked = ImGui::Button("保存して終了", ImVec2(180.0f, 0.0f));
                ImGui::EndDisabled();
                if (playing)
                {
                    ImGui::TextColored(MSG_ERROR_COLOR, "プレイ中は保存できません。編集へ戻ってから保存してください");
                }
                if (saveClicked)
                {
                    if (SaveAllForQuit(editor, timeline))
                    {
                        m_confirmed = true;
                        m_open = false;
                        Application::Quit();
                    }
                    else
                    {
                        m_saveFailed = true;
                    }
                }
                if (ImGui::Button("保存せず終了", ImVec2(180.0f, 0.0f)))
                {
                    m_confirmed = true;
                    m_open = false;
                    Application::Quit();
                }
                if (ImGui::Button("キャンセル", ImVec2(180.0f, 0.0f)))
                {
                    m_open = false;
                }
                if (m_saveFailed)
                {
                    ImGui::TextColored(MSG_ERROR_COLOR, "保存に失敗しました。外で変更された .actor は書きません。理由はログにあります");
                }
                if (!m_open)
                {
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        }
    }
}
