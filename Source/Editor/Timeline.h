#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>

namespace NS
{
    namespace Ed
    {
        struct TimelineFrameRange
        {
            int first = 0;
            int last = 0;
        };

        struct TimelinePlayback
        {
            int frame = 0;
            bool playing = false;
            float partial = 0.0f;
            bool draggingPlayhead = false;

            void Seek(int requestedFrame, TimelineFrameRange range) noexcept;

            [[nodiscard]] bool Advance(float deltaSeconds, TimelineFrameRange range) noexcept;
        };

        enum class TimelineRowBehavior
        {
            EditSpan,
            MoveOnly,
            Display
        };

        struct TimelineRow
        {
            std::string label;
            int start = 0;
            int length = 1;
            unsigned int color = 0;
            bool canPreview = false;
            TimelineRowBehavior behavior = TimelineRowBehavior::EditSpan;
            std::optional<std::size_t> parent; // 先に描いた帯が移動したら、一緒に表示位置をずらす
        };

        struct TimelineRowChange
        {
            std::size_t row = 0;
            int start = 0;
            int length = 1;
        };

        struct TimelineRowControls
        {
            std::optional<TimelineRowChange> dragging;
            float mouseStart = 0.0f;
            float frameWidth = 1.0f;
            bool resize = false;
            std::optional<TimelineRowChange> committed;
            std::optional<std::size_t> preview;
            std::optional<std::size_t> add;
            bool previewEnabled = true;
        };

        [[nodiscard]] TimelineRowChange ShiftTimelineRow(TimelineRowChange initial, int frames, bool resize) noexcept;

        struct TimelineLayout
        {
            int firstFrame = 0;
            float labelWidth = 0.0f;
            float frameWidth = 0.0f;
            float totalWidth = 0.0f;
            float rowHeight = 0.0f;
        };

        bool DrawTimelineRows(std::span<const TimelineRow> rows,
                                TimelineFrameRange range,
                                TimelinePlayback& playback,
                                std::optional<std::size_t>& selected,
                                bool seekEnabled,
                                float extraHeight = 0.0f,
                                const std::function<void(const TimelineLayout&)>& extraRows = {},
                                std::optional<TimelineFrameRange> seekRange = std::nullopt,
                                TimelineRowControls* controls = nullptr) noexcept;
    }
}
