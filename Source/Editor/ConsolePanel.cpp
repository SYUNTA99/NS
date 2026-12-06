#include "Editor/ConsolePanel.h"

#include "Editor/PanelIds.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/Clock.h"

#include "Editor/EditorUi.h"

#include <imgui.h>

#include <vector>

namespace NS
{
    namespace Ed
    {
        void ConsolePanel::Render() noexcept
        {
            if (ImGui::Begin(PANEL_CONSOLE))
            {
                const ImGuiIO& io = ImGui::GetIO();
                const float fps = io.Framerate;
                float ms = 0.0f;
                if (fps > 0.0f)
                {
                    ms = 1000.0f / fps;
                }
                ImGui::Text("%.1f FPS (%.2f ms)", static_cast<double>(fps), static_cast<double>(ms));
                ImGui::Text("delta       : %.4f s", static_cast<double>(OS::FrameTimer::DeltaSeconds()));
                ImGui::Text("fixed delta : %.4f s", static_cast<double>(OS::FrameTimer::FixedDelta()));
                ImGui::Text("fixed steps : %d", OS::FrameTimer::FixedStepsThisFrame());

                ImGui::Separator();
                const std::vector<RecentLog> warnings = Logger::RecentWarnings();
                ImGui::Text("警告とエラー: %d 件 (新しい順)", static_cast<int>(warnings.size()));
                if (ImGui::BeginChild("##recent_warnings", ImVec2{0.0f, 0.0f}, ImGuiChildFlags_Borders))
                {
                    for (const RecentLog& log : warnings)
                    {
                        ImVec4 color = MSG_ERROR_COLOR;
                        if (log.level == LogLevel::Warn)
                        {
                            color = MSG_WARN_COLOR;
                        }
                        ImGui::PushStyleColor(ImGuiCol_Text, color);
                        // 同じ文が何か所にもあるので、出た所を前に付ける
                        if (log.source.empty())
                        {
                            ImGui::TextWrapped("%s", log.text.c_str());
                        }
                        else
                        {
                            ImGui::TextWrapped("[%s] %s", log.source.c_str(), log.text.c_str());
                        }
                        ImGui::PopStyleColor();
                    }
                }
                ImGui::EndChild();
            }
            ImGui::End();
        }
    }
}
