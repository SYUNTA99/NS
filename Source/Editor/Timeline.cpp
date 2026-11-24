#include "Editor/Timeline.h"

#include "NSlib/Core/Windows/Clock.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>

#include <imgui.h>

namespace NS
{
    namespace Ed
    {
        TimelineRowChange ShiftTimelineRow(TimelineRowChange initial, int frames, bool resize) noexcept
        {
            constexpr int limit = std::numeric_limits<int>::max();
            if (frames == 0)
            {
                return initial;
            }
            if (resize)
            {
                initial.length = static_cast<int>(std::clamp<std::int64_t>(
                    static_cast<std::int64_t>(initial.length) + frames, 1, std::max(limit - initial.start, 1)));
            }
            else
            {
                initial.start = static_cast<int>(std::clamp<std::int64_t>(
                    static_cast<std::int64_t>(initial.start) + frames, 0, limit - std::max(initial.length, 1)));
            }
            return initial;
        }

        void TimelinePlayback::Seek(int requestedFrame, TimelineFrameRange range) noexcept
        {
            frame = std::clamp(requestedFrame, range.first, std::max(range.first, range.last));
        }

        bool TimelinePlayback::Advance(float deltaSeconds, TimelineFrameRange range) noexcept
        {
            const float fixed = OS::FrameTimer::FixedDelta();
            if (!playing || !std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f || fixed <= 0.0f)
            {
                return false;
            }
            partial += deltaSeconds;
            // 窓を止めていた後の大きな経過でも、int に収まる数だけ進める
            constexpr float k_MaxSteps = 100000.0f;
            const int steps = static_cast<int>(std::min(partial / fixed, k_MaxSteps));
            if (steps <= 0)
            {
                return false;
            }
            partial -= static_cast<float>(steps) * fixed;
            const int before = frame;
            Seek(static_cast<int>(std::min<std::int64_t>(static_cast<std::int64_t>(frame) + steps, range.last)), range);
            if (frame >= std::max(range.first, range.last))
            {
                playing = false;
                partial = 0.0f;
            }
            return frame != before;
        }

        bool DrawTimelineRows(std::span<const TimelineRow> rows,
                                TimelineFrameRange range,
                                TimelinePlayback& playback,
                                std::optional<std::size_t>& selected,
                                bool seekEnabled,
                                float extraHeight,
                                const std::function<void(const TimelineLayout&)>& extraRows,
                                std::optional<TimelineFrameRange> seekRange,
                                TimelineRowControls* controls) noexcept
        {
            if (controls != nullptr)
            {
                controls->committed.reset();
                controls->preview.reset();
                controls->add.reset();
            }
            range.last = std::max(range.first, range.last);
            const float count = static_cast<float>(static_cast<double>(range.last) - range.first + 1.0);
            const float rowHeight = ImGui::GetFrameHeight();
            const float labelWidth = 170.0f;
            const float frameWidth = std::max((ImGui::GetContentRegionAvail().x - labelWidth) / count, 4.0f);
            const float totalWidth = frameWidth * count;
            const float rowsHeight =
                (rowHeight + ImGui::GetStyle().ItemSpacing.y) * static_cast<float>(rows.size() + 1);
            const float height = std::min(rowsHeight, 360.0f) + extraHeight + ImGui::GetStyle().ScrollbarSize +
                                 ImGui::GetStyle().ItemSpacing.y * 2.0f;
            if (!ImGui::BeginChild(
                    "##timeline", ImVec2{0.0f, height}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar))
            {
                ImGui::EndChild();
                return false;
            }
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const ImVec2 top = ImGui::GetCursorScreenPos();
            const float left = top.x + labelWidth;
            const ImVec2 mouse = ImGui::GetIO().MousePos;
            const auto playheadX = [&] {
                return left + (static_cast<float>(static_cast<double>(playback.frame) - range.first) + 0.5f) * frameWidth;
            };
            const bool overPlayhead = seekEnabled && ImGui::IsWindowHovered() &&
                mouse.y >= top.y + rowHeight && mouse.y < top.y + rowsHeight + extraHeight &&
                mouse.y < draw->GetClipRectMax().y && std::abs(mouse.x - playheadX()) <= std::min(4.0f, frameWidth * 0.4f);
            if (overPlayhead || playback.draggingPlayhead)
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            }
            if (!seekEnabled || (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsMouseReleased(ImGuiMouseButton_Left)))
            {
                playback.draggingPlayhead = false;
            }
            if (overPlayhead && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                playback.draggingPlayhead = true;
            }
            const bool draggingPlayhead = playback.draggingPlayhead;
            bool moved = false;
            ImGui::Dummy(ImVec2{labelWidth, rowHeight});
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::InvisibleButton("##ruler", ImVec2{totalWidth, rowHeight});
            const bool releasedRuler = ImGui::IsItemDeactivated() && ImGui::IsMouseReleased(ImGuiMouseButton_Left);
            if (seekEnabled && (ImGui::IsItemActive() || releasedRuler || draggingPlayhead))
            {
                const double frame = static_cast<double>(range.first) + (mouse.x - left) / frameWidth;
                playback.Seek(static_cast<int>(std::clamp(std::floor(frame), static_cast<double>(range.first),
                                                          static_cast<double>(range.last))), seekRange.value_or(range));
                moved = true;
            }
            const float clipLeft = draw->GetClipRectMin().x;
            const float clipRight = draw->GetClipRectMax().x;
            const auto frameAt = [&](float x) {
                return static_cast<std::int64_t>(std::clamp(static_cast<double>(range.first) + (x - left) / frameWidth,
                                                           static_cast<double>(range.first), static_cast<double>(range.last)));
            };
            const std::int64_t visibleFirst = frameAt(clipLeft);
            const std::int64_t visibleLast = frameAt(clipRight);
            for (std::int64_t clock = visibleFirst - visibleFirst % 5; clock <= visibleLast; clock += 5)
            {
                if (clock < range.first)
                {
                    continue;
                }
                const float x = left + static_cast<float>(clock - range.first) * frameWidth;
                char text[32];
                std::snprintf(text, sizeof(text), "%d", static_cast<int>(clock));
                draw->AddLine(
                    ImVec2{x, top.y + rowHeight * 0.6f}, ImVec2{x, top.y + rowHeight}, IM_COL32(200, 200, 200, 255));
                draw->AddLine(ImVec2{x, top.y + rowHeight}, ImVec2{x, top.y + rowsHeight + extraHeight},
                              IM_COL32(200, 200, 200, 32));
                draw->AddText(ImVec2{x + 2.0f, top.y}, IM_COL32(200, 200, 200, 255), text);
            }
            std::optional<std::size_t> movedGroup;
            int groupOffset = 0;
            for (std::size_t row = 0; row < rows.size(); ++row)
            {
                const TimelineRow& timelineRow = rows[row];
                ImGui::PushID(static_cast<int>(row));
                const bool isSelected = selected.has_value() && *selected == row;
                const bool withPreview = controls != nullptr && timelineRow.canPreview;
                const float labelSize = labelWidth - (withPreview ? 30.0f : 4.0f);
                const bool editableSpan = timelineRow.behavior == TimelineRowBehavior::EditSpan;
                if (!editableSpan)
                {
                    const ImVec2 pos = ImGui::GetCursorScreenPos();
                    ImGui::Dummy({labelSize, rowHeight});
                    const float textY = pos.y + ImGui::GetStyle().FramePadding.y;
                    draw->PushClipRect(pos, {pos.x + labelSize, pos.y + rowHeight}, true);
                    draw->AddText({pos.x, textY}, ImGui::GetColorU32(ImGuiCol_Text), timelineRow.label.c_str());
                    draw->PopClipRect();
                    if (ImGui::CalcTextSize(timelineRow.label.c_str()).x > labelSize)
                    {
                        ImGui::SetItemTooltip("%s", timelineRow.label.c_str());
                    }
                }
                else if (ImGui::Selectable(timelineRow.label.c_str(), isSelected, 0, ImVec2{labelSize, rowHeight}))
                {
                    selected = row;
                }
                if (withPreview)
                {
                    ImGui::SameLine(labelWidth - 26.0f, 0.0f);
                    ImGui::SetCursorScreenPos({left - 26.0f, ImGui::GetCursorScreenPos().y});
                    ImGui::BeginDisabled(!controls->previewEnabled);
                    if (ImGui::Button("##preview", {20.0f, rowHeight}))
                    {
                        selected = row;
                        controls->preview = row;
                    }
                    const ImVec2 min = ImGui::GetItemRectMin();
                    const ImVec2 max = ImGui::GetItemRectMax();
                    const ImVec2 center{(min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f};
                    draw->AddTriangleFilled({center.x - 3.0f, center.y - 4.0f}, {center.x + 4.0f, center.y},
                                            {center.x - 3.0f, center.y + 4.0f}, ImGui::GetColorU32(ImGuiCol_Text));
                    ImGui::SetItemTooltip("この項目だけを再生");
                    ImGui::EndDisabled();
                }
                ImGui::SameLine(labelWidth, 0.0f);
                ImGui::SetCursorScreenPos({left, ImGui::GetCursorScreenPos().y});
                const ImVec2 origin = ImGui::GetCursorScreenPos();
                const bool bandClicked = ImGui::InvisibleButton("##band", ImVec2{totalWidth, rowHeight});
                const bool canEdit = timelineRow.behavior != TimelineRowBehavior::Display;
                if (bandClicked && !draggingPlayhead && editableSpan)
                {
                    selected = row;
                }
                TimelineRowChange span{row, timelineRow.start, timelineRow.length};
                if (movedGroup && timelineRow.parent == movedGroup)
                {
                    span.start = static_cast<int>(std::min<std::int64_t>(
                        static_cast<std::int64_t>(span.start) + groupOffset, std::numeric_limits<int>::max()));
                }
                if (controls != nullptr && canEdit)
                {
                    const float begin = origin.x + static_cast<float>(static_cast<double>(span.start) - range.first) *
                        frameWidth;
                    const float width = static_cast<float>(std::max(span.length, 1)) * frameWidth;
                    const float end = begin + width;
                    const bool moveOnly = timelineRow.behavior == TimelineRowBehavior::MoveOnly;
                    if (moveOnly && !draggingPlayhead && ImGui::IsItemHovered() && begin <= mouse.x && mouse.x < end)
                    {
                        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
                        ImGui::SetTooltip("ドラッグで全体を移動 (%d F)", timelineRow.start);
                    }
                    if (!draggingPlayhead && ImGui::IsItemActivated() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
                        begin <= mouse.x && mouse.x < end)
                    {
                        if (editableSpan)
                        {
                            selected = row;
                        }
                        controls->dragging = span;
                        controls->mouseStart = mouse.x;
                        controls->frameWidth = frameWidth;
                        controls->resize = !moveOnly && mouse.x >= end - std::min(7.0f, width * 0.35f);
                    }
                    if (controls->dragging && controls->dragging->row == row)
                    {
                        const float delta = (mouse.x - controls->mouseStart) / controls->frameWidth;
                        span = ShiftTimelineRow(*controls->dragging, static_cast<int>(std::clamp(
                            std::round(delta), -1000000.0f, 1000000.0f)), controls->resize);
                        if (moveOnly)
                        {
                            movedGroup = row;
                            groupOffset = span.start - timelineRow.start;
                        }
                        if (ImGui::IsItemDeactivated())
                        {
                            if (span.start != timelineRow.start || span.length != timelineRow.length)
                            {
                                controls->committed = span;
                            }
                            controls->dragging.reset();
                        }
                    }
                    if (withPreview && ImGui::BeginPopupContextItem("##row-menu"))
                    {
                        if (ImGui::MenuItem("同じ種類の項目を足す"))
                        {
                            controls->add = row;
                        }
                        ImGui::EndPopup();
                    }
                }
                const float x0 = origin.x + static_cast<float>(static_cast<double>(span.start) - range.first) * frameWidth;
                const float x1 = x0 + static_cast<float>(std::max(span.length, 1)) * frameWidth;
                ImU32 color = timelineRow.color == 0 ? IM_COL32(90, 140, 210, 255) : timelineRow.color;
                if (isSelected)
                {
                    color = IM_COL32(240, 170, 60, 255);
                }
                draw->AddRectFilled(ImVec2{x0, origin.y + 2.0f}, ImVec2{x1, origin.y + rowHeight * 0.65f}, color, 2.0f);
                ImGui::PopID();
            }
            if (extraRows)
            {
                extraRows(TimelineLayout{range.first, labelWidth, frameWidth, totalWidth, rowHeight});
            }
            const float bottom = ImGui::GetCursorScreenPos().y;
            if (range.first <= 0 && range.last >= 0)
            {
                const float x = left - static_cast<float>(range.first) * frameWidth;
                draw->AddLine(ImVec2{x, top.y}, ImVec2{x, bottom}, IM_COL32(200, 200, 200, 120), 1.0f);
            }
            if (seekEnabled)
            {
                const float x = playheadX();
                draw->AddLine(ImVec2{x, top.y}, ImVec2{x, bottom}, IM_COL32(255, 80, 80, 255), 2.0f);
            }
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                playback.draggingPlayhead = false;
            }
            ImGui::EndChild();
            return moved;
        }
    } // namespace Ed
} // namespace NS
