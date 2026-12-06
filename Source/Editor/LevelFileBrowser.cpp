#include "Editor/LevelFileBrowser.h"

#include "Editor/EditorUi.h"
#include "Editor/LevelFilePaths.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"

#include <algorithm>
#include <cstring>

#include <imgui.h>

namespace NS
{
    namespace Ed
    {
        namespace
        {
            // ImGui InputText で確保する name buffer の容量
            constexpr std::size_t INPUT_BUFFER_CAPACITY = 256;

            constexpr const char* SAVE_MODAL_TITLE = "Save Level";

            void DrawResultMessage(const std::string& message, bool error) noexcept
            {
                if (error)
                {
                    ImGui::TextColored(MSG_ERROR_COLOR, "%s", message.c_str());
                }
                else
                {
                    ImGui::TextColored(MSG_OK_COLOR, "%s", message.c_str());
                }
            }

            void OpenRequestedModal(const char* title, bool requested) noexcept
            {
                if (requested && !ImGui::IsPopupOpen(title))
                {
                    ImGui::OpenPopup(title, ImGuiPopupFlags_NoOpenOverExistingPopup);
                }
            }
        }

        void LevelFileBrowser::OpenSaveModal(std::string_view initialName) noexcept
        {
            m_saveModalOpen = true;
            m_lastMessage.clear();
            m_lastMessageError = false;
            if (!initialName.empty())
            {
                m_saveNameBuffer.assign(initialName.begin(), initialName.end());
            }
            else if (m_saveNameBuffer.empty())
            {
                m_saveNameBuffer = StartLevelName();
            }
        }

        void LevelFileBrowser::NotifySaveResult(bool ok, std::string_view message) noexcept
        {
            m_lastMessage.assign(message.begin(), message.end());
            m_lastMessageError = !ok;
            if (ok)
            {
                m_saveModalOpen = false;
            }
        }

        LevelFileBrowser::Result LevelFileBrowser::Render() noexcept
        {
            return RenderSaveModal();
        }

        // m_saveModalOpen が偽になると、BeginPopupModal が次に呼ばれた時に窓を閉じる
        LevelFileBrowser::Result LevelFileBrowser::RenderSaveModal() noexcept
        {
            Result result;
            OpenRequestedModal(SAVE_MODAL_TITLE, m_saveModalOpen);
            ImGuiViewport* const vp = ImGui::GetMainViewport();
            if (vp != nullptr)
            {
                ImGui::SetNextWindowPos(vp->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
            }
            ImGui::SetNextWindowSize(ImVec2(320.0f, 0.0f), ImGuiCond_Appearing);
            constexpr ImGuiWindowFlags SAVE_MODAL_FLAGS = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize;
            if (!ImGui::BeginPopupModal(SAVE_MODAL_TITLE, &m_saveModalOpen, SAVE_MODAL_FLAGS))
            {
                return result;
            }
            ImGui::TextUnformatted("Level path (A-Za-z0-9 _-, / for subfolders)");
            // ImGui に書かせるのは size の内側だけにする
            m_saveNameBuffer.resize(std::max(m_saveNameBuffer.size() + 1, INPUT_BUFFER_CAPACITY));
            ImGui::InputText("##name", m_saveNameBuffer.data(), m_saveNameBuffer.size());
            m_saveNameBuffer.resize(std::strlen(m_saveNameBuffer.c_str()));

            if (ImGui::Button("Save", ImVec2(120.0f, 0.0f)))
            {
                const std::string sanitized = SanitizeLevelPath(m_saveNameBuffer);
                if (sanitized.empty())
                {
                    m_lastMessage = "不正な path (英数字/空白/_-/、 各階層 200 char 以内)";
                    m_lastMessageError = true;
                }
                else
                {
                    result.action = Action::RequestSave;
                    result.targetName = sanitized;
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)))
            {
                m_saveModalOpen = false;
                ImGui::CloseCurrentPopup();
            }

            if (!m_lastMessage.empty())
            {
                ImGui::Separator();
                DrawResultMessage(m_lastMessage, m_lastMessageError);
            }
            ImGui::EndPopup();
            return result;
        }
    }
}
