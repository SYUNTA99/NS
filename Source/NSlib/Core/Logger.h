#pragma once

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{

    //! Fatal は出力後にプロセスを強制終了する
    enum class LogLevel : int
    {
        Trace = 0,
        Debug = 1,
        Info = 2,
        Warn = 3,
        Error = 4,
        Fatal = 5,
    };

    struct LoggerDesc
    {
        std::string logName = "ns";
        // true の場合、Init のたびに前のログを logName.1.log へローテートする
        bool rotateOnOpen = false;
        std::string logDirectory = {};
    };

    struct RecentLog
    {
        LogLevel level = LogLevel::Warn;
        std::string text;
        //! ログを書いた所の "ファイル名:行"。ファイル名はフォルダを除いた物
        std::string source;
    };

    class Logger
    {
    public:
        static constexpr std::size_t RECENT_LOG_CAPACITY = 256;

        Logger() = delete;

        //! Init 以降に出力された WARN 以上のログを新しい順に返す
        [[nodiscard]] static std::vector<RecentLog> RecentWarnings();

        static void Init(const LoggerDesc& desc = {}) noexcept;

        static void Shutdown() noexcept;

        static void LogImpl(LogLevel level, const char* file, int line, const char* func, std::string_view msg);

        [[noreturn]] static void FatalImpl(const char* file, int line, const char* func, std::string_view msg);
    };

}

#define NS_LOG_IMPL_(lv, ...) ::NS::Logger::LogImpl((lv), __FILE__, __LINE__, __func__, ::std::format(__VA_ARGS__))

#define NS_LOG_TRACE(...) NS_LOG_IMPL_(::NS::LogLevel::Trace, __VA_ARGS__)
#define NS_LOG_DEBUG(...) NS_LOG_IMPL_(::NS::LogLevel::Debug, __VA_ARGS__)
#define NS_LOG_INFO(...) NS_LOG_IMPL_(::NS::LogLevel::Info, __VA_ARGS__)
#define NS_LOG_WARN(...) NS_LOG_IMPL_(::NS::LogLevel::Warn, __VA_ARGS__)
#define NS_LOG_ERROR(...) NS_LOG_IMPL_(::NS::LogLevel::Error, __VA_ARGS__)

#define NS_LOG_FATAL(...) ::NS::Logger::FatalImpl(__FILE__, __LINE__, __func__, ::std::format(__VA_ARGS__))
