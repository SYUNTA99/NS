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
        //! 両端を含む符号付きフレームの範囲。last が first より小さい時は空
        struct TimelineFrameRange
        {
            int first = 0;
            int last = 0;
        };

        //! 目盛りで動かす位置。事象に依存しない
        struct TimelinePlayback
        {
            int frame = 0;
            bool playing = false;  // 真の間だけ Advance が進める
            float partial = 0.0f;  // 1 フレームに満たずに持ち越した秒
            bool draggingPlayhead = false;

            //! requestedFrame を range の中に収めて frame にする
            void Seek(int requestedFrame, TimelineFrameRange range) noexcept;

            //! 再生中なら、経過した秒を固定フレーム (OS::FrameTimer::FixedDelta) の数に直して frame を進める
            //! 端数は次の呼び出しへ持ち越す。range の終わりに着くと再生を止める
            //! 負・非数・無限の経過では進めない
            //! @return frame が変わった場合 true
            [[nodiscard]] bool Advance(float deltaSeconds, TimelineFrameRange range) noexcept;
        };

        enum class TimelineRowBehavior
        {
            EditSpan,
            MoveOnly,
            Display
        };

        //! 帯に表示する 1 行。事象の値と適用処理は用途側が持つ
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

        //! 追加の折れ線を帯と同じ目盛りに合わせる寸法
        struct TimelineLayout
        {
            int firstFrame = 0;
            float labelWidth = 0.0f;
            float frameWidth = 0.0f;
            float totalWidth = 0.0f;
            float rowHeight = 0.0f;
        };

        //! 目盛り・帯・選択・再生位置を描く
        //! extraRows は同じ区画へ追加の行を描く
        //! seekRange は目盛りで移動できる範囲で、nullopt なら range
        //! @return 目盛りか再生位置の線を操作した場合 true
        bool DrawTimelineRows(std::span<const TimelineRow> rows,
                                TimelineFrameRange range,
                                TimelinePlayback& playback,
                                std::optional<std::size_t>& selected,
                                bool seekEnabled,
                                float extraHeight = 0.0f,
                                const std::function<void(const TimelineLayout&)>& extraRows = {},
                                std::optional<TimelineFrameRange> seekRange = std::nullopt,
                                TimelineRowControls* controls = nullptr) noexcept;
    } // namespace Ed
} // namespace NS
