#pragma once

#include <algorithm>
#include <imgui.h>
#include <imgui_internal.h>
#include <span>

namespace NS
{
    namespace Ed
    {
        inline const ImVec4 MSG_ERROR_COLOR{1.0f, 0.4f, 0.4f, 1.0f};
        inline const ImVec4 MSG_WARN_COLOR{1.0f, 0.78f, 0.35f, 1.0f};
        inline const ImVec4 MSG_OK_COLOR{0.4f, 1.0f, 0.4f, 1.0f};

        // アクターの持ち物のヘッダは中身より一段明るくして、どこからどこまでが 1 個か見えるようにする
        inline const ImVec4 SUB_OBJ_HEADER_COLOR{0.26f, 0.29f, 0.34f, 1.0f};
        inline const ImVec4 SUB_OBJ_HEADER_HOVERED_COLOR{0.33f, 0.37f, 0.43f, 1.0f};
        inline const ImVec4 SUB_OBJ_HEADER_ACTIVE_COLOR{0.38f, 0.43f, 0.50f, 1.0f};

        inline constexpr float FIELD_NAME_COLUMN_RATIO = 0.42f;

        inline constexpr float FIELD_ROW_PADDING_Y = 4.5f;
        inline constexpr float FIELD_ROW_GAP = 5.0f;

        inline void SkipFieldRowGap() noexcept
        {
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + FIELD_ROW_GAP);
        }

        inline bool BeginFieldTable(const char* id, float minimumValueWidth = 0.0f) noexcept
        {
            int columns = 2;
            if (minimumValueWidth > ImGui::GetContentRegionAvail().x * (1.0f - FIELD_NAME_COLUMN_RATIO))
            {
                columns = 1;
            }
            // 表は始めた時の余白を覚えるので、BeginTable の間だけ変える
            ImGui::PushStyleVar(ImGuiStyleVar_CellPadding,
                                ImVec2{ImGui::GetStyle().CellPadding.x, FIELD_ROW_PADDING_Y});
            const bool begun =
                ImGui::BeginTable(id, columns, ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchProp);
            ImGui::PopStyleVar();
            if (!begun)
            {
                return false;
            }
            if (columns == 2)
            {
                ImGui::TableSetupColumn("##name", ImGuiTableColumnFlags_WidthStretch, FIELD_NAME_COLUMN_RATIO);
                ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthStretch, 1.0f - FIELD_NAME_COLUMN_RATIO);
            }
            else
            {
                ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthStretch);
            }
            return true;
        }

        inline void EndFieldTable() noexcept
        {
            ImGui::EndTable();
        }

        inline const ImVec4 OVERRIDDEN_FIELD_COLOR{1.0f, 0.78f, 0.35f, 1.0f};

        inline float OverrideButtonWidth() noexcept
        {
            return ImGui::CalcTextSize("上書き").x + ImGui::GetStyle().FramePadding.x * 2.0f;
        }

        // 今の表の今の列の、行の上端の FIELD_ROW_GAP をパネルの地の色で塗り直す
        inline void DrawFieldRowGap() noexcept
        {
            const ImGuiTable* table = ImGui::GetCurrentTable();
            if (table == nullptr)
            {
                return;
            }
            const ImRect cell = ImGui::TableGetCellBgRect(table, table->CurrentColumn);
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2{cell.Min.x, table->RowPosY1},
                                                      ImVec2{cell.Max.x, table->RowPosY1 + FIELD_ROW_GAP},
                                                      ImGui::GetColorU32(ImGuiCol_WindowBg));
        }

        // overridden の行は名前に色を付け、この 1 体の値が .actor と違うと分かるようにする
        inline void FieldRow(const char* label, bool overridden = false, ImU32 background = 0) noexcept
        {
            ImGui::TableNextRow();
            if (background != 0)
            {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, background);
            }
            ImGui::TableSetColumnIndex(0);
            if (background != 0)
            {
                DrawFieldRowGap();
            }
            SkipFieldRowGap();
            ImGui::AlignTextToFramePadding();
            const bool stacked = ImGui::TableGetColumnCount() == 1;
            if (stacked)
            {
                ImGui::PushTextWrapPos(0.0f);
            }
            if (overridden)
            {
                ImGui::TextColored(OVERRIDDEN_FIELD_COLOR, "%s", label);
            }
            else
            {
                ImGui::TextUnformatted(label);
            }
            if (stacked)
            {
                ImGui::PopTextWrapPos();
            }
            else
            {
                ImGui::TableSetColumnIndex(1);
                if (background != 0)
                {
                    DrawFieldRowGap();
                }
                SkipFieldRowGap();
            }
            ImGui::SetNextItemWidth(-(OverrideButtonWidth() + ImGui::GetStyle().ItemSpacing.x));
        }

        struct AxisEditResult
        {
            bool changed = false;
            bool activated = false;
            bool committed = false;
        };

        inline float MinimumAxisFieldsWidth(int count, const char* format = "%.3f") noexcept
        {
            const ImGuiStyle& style = ImGui::GetStyle();
            char number[64]{};
            ImFormatString(number, sizeof(number), format, -100.0);
            const float numberWidth = ImGui::CalcTextSize(number).x + style.FramePadding.x * 2.0f;
            return (numberWidth + ImGui::CalcTextSize("X").x) * static_cast<float>(count) +
                   style.ItemInnerSpacing.x * static_cast<float>(count * 2 - 1);
        }

        inline AxisEditResult DragAxisFloats(std::span<float> values, float speed, const char* format = "%.3f") noexcept
        {
            IM_ASSERT(values.size() >= 2 && values.size() <= 3);
            const char* axes[] = {"X", "Y", "Z"};
            const ImVec4 colors[] = {{1.0f, 0.45f, 0.45f, 1.0f}, {0.5f, 0.9f, 0.5f, 1.0f}, {0.45f, 0.7f, 1.0f, 1.0f}};
            const int count = static_cast<int>(values.size());
            const float width = ImGui::CalcItemWidth();
            const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
            const float labelWidth = ImGui::CalcTextSize("X").x;
            const bool horizontal = width >= MinimumAxisFieldsWidth(count, format);
            float inputWidth = width - labelWidth - spacing;
            if (horizontal)
            {
                inputWidth =
                    (width - labelWidth * static_cast<float>(count) - spacing * static_cast<float>(count * 2 - 1)) /
                    static_cast<float>(count);
            }
            AxisEditResult result;
            ImGui::BeginGroup();
            for (int axis = 0; axis < count; ++axis)
            {
                if (axis > 0 && horizontal)
                {
                    ImGui::SameLine(0.0f, spacing);
                }
                ImGui::PushID(axes[axis]);
                ImGui::AlignTextToFramePadding();
                ImGui::TextColored(colors[axis], "%s", axes[axis]);
                ImGui::SameLine(0.0f, spacing);
                ImGui::SetNextItemWidth(std::max(inputWidth, 1.0f));
                result.changed |= ImGui::DragFloat("##value", &values[axis], speed, 0.0f, 0.0f, format);
                result.activated |= ImGui::IsItemActivated();
                result.committed |= ImGui::IsItemDeactivated();
                ImGui::PopID();
            }
            ImGui::EndGroup();
            return result;
        }

        enum class OverrideAction
        {
            None,
            Revert,
        };

        // .actor の値と違う行だけ右端に上書きボタンを出し、押すと戻すかを選ばせる
        inline OverrideAction OverrideButton(bool overridden) noexcept
        {
            ImGui::SameLine();
            if (!overridden)
            {
                ImGui::Dummy(ImVec2{OverrideButtonWidth(), 0.0f});
                return OverrideAction::None;
            }
            if (ImGui::SmallButton("上書き"))
            {
                ImGui::OpenPopup("##override");
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip(".actor と違う値");
            }
            OverrideAction action = OverrideAction::None;
            if (ImGui::BeginPopup("##override"))
            {
                if (ImGui::MenuItem("既定に戻す"))
                {
                    action = OverrideAction::Revert;
                }
                ImGui::EndPopup();
            }
            return action;
        }

        inline void DrawCheckerboard(ImDrawList& draw, ImVec2 origin, ImVec2 size, int step) noexcept
        {
            // 升の幅が 0 以下だと、下の繰り返しが終わらない
            if (step <= 0)
            {
                return;
            }
            for (int y = 0; y < static_cast<int>(size.y); y += step)
            {
                for (int x = 0; x < static_cast<int>(size.x); x += step)
                {
                    ImU32 color = IM_COL32(55, 55, 55, 255);
                    if ((x / step + y / step) % 2 == 0)
                    {
                        color = IM_COL32(80, 80, 80, 255);
                    }
                    draw.AddRectFilled(ImVec2{origin.x + x, origin.y + y},
                                       ImVec2{origin.x + std::min(x + static_cast<float>(step), size.x),
                                              origin.y + std::min(y + static_cast<float>(step), size.y)},
                                       color);
                }
            }
        }
    }
}
