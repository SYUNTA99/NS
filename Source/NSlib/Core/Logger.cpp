#include "NSlib/Core/Logger.h"

#include "NSlib/Core/LinearArray.h"
#include "NSlib/Core/Windows/Filesystem.h"

#include <spdlog/sinks/base_sink.h>
#include <spdlog/sinks/msvc_sink.h>
#include <spdlog/sinks/ringbuffer_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <atomic>
#include <cassert>
#include <cstdlib>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace NS
{

    namespace
    {

        constexpr const char* LOGGER_NAME = "ns";
        constexpr uint64 ROTATING_MAX_BYTES = 5 * 1024 * 1024;
        constexpr std::size_t ROTATING_MAX_FILES = 2;

        std::atomic<bool> g_initialized{false};

        std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> g_recentSink;

        std::string LogsDirectory(const LoggerDesc& desc)
        {
            if (desc.logDirectory.empty())
            {
                return "logs";
            }
            return desc.logDirectory + "/logs";
        }

        std::string LogFilePath(const std::string& logsDir, const std::string& logName, std::size_t backupIndex)
        {
            if (backupIndex == 0)
            {
                return logsDir + "/" + logName + ".log";
            }
            return logsDir + "/" + logName + "." + std::to_string(backupIndex) + ".log";
        }

        // spdlog の回転はリネーム失敗時に abort するため、他プロセスが掴んでいる場合はそのまま追記できるよう自前でずらす
        void RotateLogFiles(const std::string& logsDir, const std::string& logName)
        {
            for (std::size_t index = ROTATING_MAX_FILES; index > 0; --index)
            {
                const std::string from = LogFilePath(logsDir, logName, index - 1);
                if (FileSystem::Exists(from))
                {
                    (void)FileSystem::RenameFile(from, LogFilePath(logsDir, logName, index));
                }
            }
        }

        // 実行中はサイズローテーションを行わないため、肥大化したログは次回起動時にローテートする
        bool IsLargerThan(const std::string& path, uint64 bytes)
        {
            if (!FileSystem::Exists(path))
            {
                return false;
            }
            const std::optional<uint64> size = FileSystem::FileSize(path);
            return size.has_value() && *size > bytes;
        }

        // spdlog の basic_file_sink はオープン失敗時に abort し共有モードも指定できないため FileAppender を使う
        class FileAppenderSink : public spdlog::sinks::base_sink<std::mutex>
        {
        public:
            explicit FileAppenderSink(std::unique_ptr<FileAppender> file) noexcept : m_file(std::move(file)) {}

        protected:
            void sink_it_(const spdlog::details::log_msg& msg) override
            {
                spdlog::memory_buf_t formatted;
                formatter_->format(msg, formatted);
                // 書き込み失敗をログ出力すると、sink のロックを保持したまま再入してデッドロックするため無視する
                (void)m_file->Append(std::as_bytes(std::span<const char>(formatted.data(), formatted.size())));
            }

            // FileAppender は毎回 OS へ WriteFile するため、フレーム落ちを招くディスクフラッシュ待ちは行わない
            void flush_() override {}

        private:
            std::unique_ptr<FileAppender> m_file;
        };

        spdlog::level::level_enum ToSpdLevel(LogLevel level)
        {
            switch (level)
            {
            case LogLevel::Trace:
                return spdlog::level::trace;
            case LogLevel::Debug:
                return spdlog::level::debug;
            case LogLevel::Info:
                return spdlog::level::info;
            case LogLevel::Warn:
                return spdlog::level::warn;
            case LogLevel::Error:
                return spdlog::level::err;
            case LogLevel::Fatal:
                return spdlog::level::critical;
            }
            assert(false && "Unknown LogLevel");
            return spdlog::level::info;
        }

        LogLevel FromSpdLevel(spdlog::level::level_enum level)
        {
            switch (level)
            {
            case spdlog::level::trace:
                return LogLevel::Trace;
            case spdlog::level::debug:
                return LogLevel::Debug;
            case spdlog::level::info:
                return LogLevel::Info;
            case spdlog::level::warn:
                return LogLevel::Warn;
            case spdlog::level::err:
                return LogLevel::Error;
            case spdlog::level::critical:
                return LogLevel::Fatal;
            case spdlog::level::off:
            case spdlog::level::n_levels:
                break;
            }
            assert(false && "Unknown spdlog level");
            return LogLevel::Info;
        }

        using LogSinks = LinearArray<spdlog::sink_ptr, 4>;

        // ロガーを作る前に呼ぶので、NS_ASSERT (中で NS_LOG_FATAL を呼ぶ) でなく assert で止める
        void PushSink(LogSinks& sinks, spdlog::sink_ptr sink)
        {
            const bool pushed = sinks.TryPush(std::move(sink));
            assert(pushed && "LogSinks の容量を超えた");
            (void)pushed;
        }

        LogSinks BuildSinks(const LoggerDesc& desc)
        {
            LogSinks sinks;

            std::shared_ptr<spdlog::sinks::stderr_color_sink_mt> console =
                std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
            console->set_pattern("%H:%M:%S.%e [%^%l%$] [%n] [%s:%#] %v");
            PushSink(sinks, std::move(console));

            const std::string logsDir = LogsDirectory(desc);
            const std::string logFilePath = LogFilePath(logsDir, desc.logName, 0);
            if (desc.rotateOnOpen || IsLargerThan(logFilePath, ROTATING_MAX_BYTES))
            {
                RotateLogFiles(logsDir, desc.logName);
            }
            std::unique_ptr<FileAppender> file = std::make_unique<FileAppender>(logFilePath);
            if (file->IsValid())
            {
                std::shared_ptr<FileAppenderSink> fileSink = std::make_shared<FileAppenderSink>(std::move(file));
                fileSink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] [%n] [thread:%t] [%s:%#] %v");
                PushSink(sinks, std::move(fileSink));
            }

            std::shared_ptr<spdlog::sinks::msvc_sink_mt> msvc = std::make_shared<spdlog::sinks::msvc_sink_mt>();
            msvc->set_pattern("[%H:%M:%S.%e] [%l] [%n] [%s:%#] %v");
            PushSink(sinks, std::move(msvc));
            return sinks;
        }

        [[noreturn]] void DebugBreakAndAbort()
        {
#if !defined(NS_SHIPPING)
            __debugbreak();
#endif
            std::abort();
        }

    }

    void Logger::Init(const LoggerDesc& desc) noexcept
    {
        if (g_initialized.exchange(true))
        {
            return;
        }

        (void)FileSystem::CreateDirectories(LogsDirectory(desc));

        LogSinks sinks = BuildSinks(desc);
        g_recentSink = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(Logger::RECENT_LOG_CAPACITY);
        g_recentSink->set_level(spdlog::level::warn);
        PushSink(sinks, g_recentSink);
        std::shared_ptr<spdlog::logger> logger =
            std::make_shared<spdlog::logger>(LOGGER_NAME, sinks.begin(), sinks.end());

        logger->set_level(spdlog::level::trace);
        logger->flush_on(spdlog::level::warn);

        spdlog::set_default_logger(logger);
        spdlog::flush_every(std::chrono::seconds(3));

        // 書き出しの形がファイル名と行を付けるので、呼び出した所を渡す
        logger->log(spdlog::source_loc{__FILE__, __LINE__, __func__}, spdlog::level::info, "===== 開始 =====");
    }

    void Logger::Shutdown() noexcept
    {
        if (!g_initialized.exchange(false))
        {
            return;
        }
        spdlog::shutdown();
        g_recentSink.reset();
    }

    std::vector<RecentLog> Logger::RecentWarnings()
    {
        std::vector<RecentLog> recent;
        if (!g_recentSink)
        {
            return recent;
        }
        // last_raw は古い順に返すため逆順で詰める
        const std::vector<spdlog::details::log_msg_buffer> stored = g_recentSink->last_raw();
        recent.reserve(stored.size());
        for (std::vector<spdlog::details::log_msg_buffer>::const_reverse_iterator it = stored.rbegin();
             it != stored.rend();
             ++it)
        {
            std::string source;
            if (it->source.filename != nullptr)
            {
                const std::string_view file = it->source.filename;
                const std::size_t slash = file.find_last_of("/\\");
                std::string_view name = file;
                if (slash != std::string_view::npos)
                {
                    name = file.substr(slash + 1);
                }
                source = std::format("{}:{}", name, it->source.line);
            }
            recent.push_back(RecentLog{FromSpdLevel(it->level),
                                       std::string(it->payload.data(), it->payload.size()),
                                       std::move(source)});
        }
        return recent;
    }

    void Logger::LogImpl(LogLevel level, const char* file, int line, const char* func, std::string_view msg)
    {
        std::shared_ptr<spdlog::logger> logger = spdlog::default_logger();
        if (!logger)
        {
            return;
        }

        spdlog::source_loc loc{file, line, func};
        logger->log(loc, ToSpdLevel(level), "{}", msg);
    }

    [[noreturn]] void Logger::FatalImpl(const char* file, int line, const char* func, std::string_view msg)
    {
        if (std::shared_ptr<spdlog::logger> logger = spdlog::default_logger())
        {
            spdlog::source_loc loc{file, line, func};
            logger->log(loc, spdlog::level::critical, "FATAL: {}", msg);
            logger->flush();
        }
        DebugBreakAndAbort();
    }

}
