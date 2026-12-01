#pragma once

#include "NSlib/Core/LogType.h"

#include <cstddef>
#include <format>
#include <magic_enum/magic_enum.hpp>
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
    };

    class Logger
    {
    public:
        static constexpr std::size_t k_RecentLogCapacity = 256;

        Logger() = delete;

        //! Init 以降に出力された WARN 以上のログを新しい順に返す
        [[nodiscard]] static std::vector<RecentLog> RecentWarnings();

        static void Init(const LoggerDesc& desc = {}) noexcept;

        static void Shutdown() noexcept;

        static void LogImpl(LogLevel level,
                            std::string_view logTypeStr,
                            const char* file,
                            int line,
                            const char* func,
                            std::string_view msg);

        [[noreturn]] static void FatalImpl(
            std::string_view logTypeStr, const char* file, int line, const char* func, std::string_view msg);
    };

}

#define NS_LOG_IMPL_(lv, cat, ...)                                                                                     \
    ::NS::Logger::LogImpl(                                                                                             \
        (lv), ::magic_enum::enum_name(::NS::LogType::cat), __FILE__, __LINE__, __func__, ::std::format(__VA_ARGS__))

#define NS_LOG_TRACE(cat, ...) NS_LOG_IMPL_(::NS::LogLevel::Trace, cat, __VA_ARGS__)
#define NS_LOG_DEBUG(cat, ...) NS_LOG_IMPL_(::NS::LogLevel::Debug, cat, __VA_ARGS__)
#define NS_LOG_INFO(cat, ...) NS_LOG_IMPL_(::NS::LogLevel::Info, cat, __VA_ARGS__)
#define NS_LOG_WARN(cat, ...) NS_LOG_IMPL_(::NS::LogLevel::Warn, cat, __VA_ARGS__)
#define NS_LOG_ERROR(cat, ...) NS_LOG_IMPL_(::NS::LogLevel::Error, cat, __VA_ARGS__)

#define NS_LOG_FATAL(cat, ...)                                                                                         \
    ::NS::Logger::FatalImpl(                                                                                           \
        ::magic_enum::enum_name(::NS::LogType::cat), __FILE__, __LINE__, __func__, ::std::format(__VA_ARGS__))
