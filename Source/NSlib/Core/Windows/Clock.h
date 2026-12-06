#pragma once

#include "NSlib/Core/LogType.h"
#include "NSlib/Core/Logger.h"

#include "NSlib/Core/Types.h"
#include <chrono>
#include <string>
#include <utility>

namespace NS
{
    namespace OS
    {
        class Clock
        {
        public:
            Clock() = delete;

            [[nodiscard]] static std::chrono::steady_clock::time_point Now() noexcept
            {
                return std::chrono::steady_clock::now();
            }

            //! 長時間起動による精度の低下を防ぐため、戻り値に double を採用している
            [[nodiscard]] static double ElapsedSeconds() noexcept
            {
                return std::chrono::duration<double>(Now() - StartTime()).count();
            }

        private:
            static const std::chrono::steady_clock::time_point& StartTime() noexcept
            {
                static const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
                return start;
            }
        };

        inline constexpr int MAX_FIXED_STEPS_PER_FRAME = 5;

        struct FixedStepAdvance
        {
            int steps = 0;
            float accumulator = 0.0f;
        };

        [[nodiscard]] inline FixedStepAdvance AdvanceFixedSteps(float accumulator, float dt, float fixedDelta) noexcept
        {
            FixedStepAdvance advance;
            advance.accumulator = accumulator + dt;
            advance.steps = static_cast<int>(advance.accumulator / fixedDelta);
            if (advance.steps > MAX_FIXED_STEPS_PER_FRAME)
            {
                // 詰まりの後にまとめて回すと世界が早送りに見え、重い更新は次の詰まりを生む
                advance.steps = MAX_FIXED_STEPS_PER_FRAME;
                advance.accumulator = 0.0f;
                return advance;
            }
            advance.accumulator -= static_cast<float>(advance.steps) * fixedDelta;
            return advance;
        }

        //! デルタタイムと固定タイムステップを管理する静的クラス
        class FrameTimer
        {
        public:
            FrameTimer() = delete;

            static void Tick() noexcept
            {
                const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
                const float dt = std::chrono::duration<float>(now - s_lastTime).count();
                s_lastTime = now;
                s_delta = dt;
                s_total += static_cast<double>(dt);
                ++s_frame;

                const FixedStepAdvance advance = AdvanceFixedSteps(s_accumulator, dt, s_fixedDelta);
                s_fixedSteps = advance.steps;
                s_accumulator = advance.accumulator;
            }

            static void Reset() noexcept
            {
                s_lastTime = std::chrono::steady_clock::now();
                s_delta = 0.0f;
                s_total = 0.0;
                s_frame = 0;
                s_accumulator = 0.0f;
                s_fixedSteps = 0;
            }

            [[nodiscard]] static float DeltaSeconds() noexcept { return s_delta; }
            [[nodiscard]] static double TotalSeconds() noexcept { return s_total; }
            [[nodiscard]] static uint64 FrameNumber() noexcept { return s_frame; }

            static constexpr float DEFAULT_FIXED_DELTA = 1.0f / 60.0f;

            //! 固定タイムステップを設定し、0以下は無視
            static void SetFixedDelta(float fixed) noexcept
            {
                if (fixed > 0.0f)
                {
                    s_fixedDelta = fixed;
                }
            }
            [[nodiscard]] static float FixedDelta() noexcept { return s_fixedDelta; }
            [[nodiscard]] static int FixedStepsThisFrame() noexcept { return s_fixedSteps; }
            //! 描画のガクツキを防ぐための補間用ブレンド率
            [[nodiscard]] static float Alpha() noexcept { return s_accumulator / s_fixedDelta; }

        private:
            static inline std::chrono::steady_clock::time_point s_lastTime{std::chrono::steady_clock::now()};
            static inline float s_delta = 0.0f;
            static inline double s_total = 0.0;
            static inline uint64 s_frame = 0;
            static inline float s_fixedDelta = DEFAULT_FIXED_DELTA;
            static inline float s_accumulator = 0.0f;
            static inline int s_fixedSteps = 0;
        };

        //! スコープを抜ける際に、そこまでの処理にかかった時間をデバッグログに出力する
        class ScopedTimer
        {
        public:
            ScopedTimer(LogType logType, std::string label)
                : m_logType(logType), m_label(std::move(label)), m_startTime(std::chrono::steady_clock::now())
            {}

            ~ScopedTimer()
            {
                const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
                const double ms = std::chrono::duration<double, std::milli>(end - m_startTime).count();
                Logger::LogImpl(LogLevel::Debug,
                                      ::magic_enum::enum_name(m_logType),
                                      __FILE__,
                                      __LINE__,
                                      __func__,
                                      ::std::format("{}: {:.3f}ms", m_label, ms));
            }

            ScopedTimer(const ScopedTimer&) = delete;
            ScopedTimer& operator=(const ScopedTimer&) = delete;

        private:
            LogType m_logType;
            std::string m_label;
            std::chrono::steady_clock::time_point m_startTime;
        };
    }
}

#define NS_CLOCK_PASTE_IMPL(a, b) a##b
#define NS_CLOCK_PASTE(a, b) NS_CLOCK_PASTE_IMPL(a, b)

#if defined(NS_ENABLE_PROFILING)
#define NS_SCOPED_TIMER(cat, label)                                                                                    \
    ::NS::OS::ScopedTimer NS_CLOCK_PASTE(ns_scoped_timer_, __COUNTER__)((::NS::LogType::cat), (label))
#else
#define NS_SCOPED_TIMER(cat, label) ((void)0)
#endif
