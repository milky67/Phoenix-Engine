#pragma once

#include "phoenix/core/Types.hpp"

#include <chrono>
#include <functional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace phx {

enum class LogLevel : u8 { Trace = 0, Debug, Info, Warn, Error, Fatal };

[[nodiscard]] const char* toString(LogLevel level) noexcept;

struct LogMessage {
    LogLevel level = LogLevel::Info;
    std::string category;
    std::string text;
    std::chrono::system_clock::time_point time{};
};

// Central logger.
//
// - Prints to stdout (with ANSI colors when attached to a terminal).
// - Optionally appends every message to a log file.
// - Keeps the last N messages in a ring buffer and forwards them to an
//   optional sink callback, which the editor console uses.
//
// Thread-safe: messages from worker threads are serialized.
class Log {
public:
    static constexpr usize kHistorySize = 2048;

    Log() = delete;

    static void init(std::string_view appName = "Phoenix");
    static void shutdown();

    static void setLevel(LogLevel minLevel) noexcept;
    [[nodiscard]] static LogLevel level() noexcept;
    static bool setLogFile(const std::string& path);

    static void write(LogLevel level, std::string_view category, std::string_view message);

    using Sink = std::function<void(const LogMessage&)>;
    static void setSink(Sink sink);

    [[nodiscard]] static std::vector<LogMessage> history();
    static void clearHistory();
};

} // namespace phx

// Stream-style logging macros:
//     PHX_INFO("Renderer", "device: " << name);
#define PHX_LOG_IMPL(level, category, expr)                                     \
    do {                                                                       \
        std::ostringstream _phx_log_os;                                         \
        _phx_log_os << expr;                                                   \
        ::phx::Log::write(level, category, _phx_log_os.str());                  \
    } while (0)

#define PHX_TRACE(category, expr) PHX_LOG_IMPL(::phx::LogLevel::Trace, category, expr)
#define PHX_DEBUG(category, expr) PHX_LOG_IMPL(::phx::LogLevel::Debug, category, expr)
#define PHX_INFO(category, expr) PHX_LOG_IMPL(::phx::LogLevel::Info, category, expr)
#define PHX_WARN(category, expr) PHX_LOG_IMPL(::phx::LogLevel::Warn, category, expr)
#define PHX_ERROR(category, expr) PHX_LOG_IMPL(::phx::LogLevel::Error, category, expr)
#define PHX_FATAL(category, expr) PHX_LOG_IMPL(::phx::LogLevel::Fatal, category, expr)
