#include "phoenix/core/Log.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <deque>
#include <fstream>
#include <mutex>

#if defined(_WIN32)
#include <io.h>
#define PHX_ISATTY _isatty
#define PHX_FILENO _fileno
#else
#include <unistd.h>
#define PHX_ISATTY isatty
#define PHX_FILENO fileno
#endif

namespace phx {
namespace {

struct State {
    std::mutex mutex;
    LogLevel level = LogLevel::Info;
    bool initialized = false;
    bool color = false;
    std::string appName = "Phoenix";
    std::ofstream file;
    Log::Sink sink;
    std::deque<LogMessage> history;
};

State& state() {
    static State s;
    return s;
}

const char* colorFor(LogLevel level) {
    switch (level) {
        case LogLevel::Trace: return "\x1b[90m";
        case LogLevel::Debug: return "\x1b[36m";
        case LogLevel::Info: return "\x1b[32m";
        case LogLevel::Warn: return "\x1b[33m";
        case LogLevel::Error: return "\x1b[31m";
        case LogLevel::Fatal: return "\x1b[1;31m";
    }
    return "\x1b[0m";
}

std::string timestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
}

} // namespace

const char* toString(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Trace: return "TRACE";
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info: return "INFO";
        case LogLevel::Warn: return "WARN";
        case LogLevel::Error: return "ERROR";
        case LogLevel::Fatal: return "FATAL";
    }
    return "?";
}

void Log::init(std::string_view appName) {
    State& s = state();
    std::lock_guard lock(s.mutex);
    s.initialized = true;
    s.appName = std::string(appName);
    s.color = PHX_ISATTY(PHX_FILENO(stdout)) != 0;
}

void Log::shutdown() {
    State& s = state();
    std::lock_guard lock(s.mutex);
    if (s.file.is_open()) {
        s.file.flush();
        s.file.close();
    }
    s.sink = nullptr;
    s.initialized = false;
}

void Log::setLevel(LogLevel minLevel) noexcept {
    std::lock_guard lock(state().mutex);
    state().level = minLevel;
}

LogLevel Log::level() noexcept {
    std::lock_guard lock(state().mutex);
    return state().level;
}

bool Log::setLogFile(const std::string& path) {
    State& s = state();
    std::lock_guard lock(s.mutex);
    if (s.file.is_open()) s.file.close();
    s.file.open(path, std::ios::out | std::ios::trunc);
    return s.file.is_open();
}

void Log::write(LogLevel level, std::string_view category, std::string_view message) {
    State& s = state();
    std::lock_guard lock(s.mutex);
    if (level < s.level) return;

    LogMessage msg;
    msg.level = level;
    msg.category = std::string(category);
    msg.text = std::string(message);
    msg.time = std::chrono::system_clock::now();

    const std::string ts = timestamp();
    if (s.color) {
        std::fprintf(stdout, "%s[%s] [%s] %-5s %s\x1b[0m\n", colorFor(level), ts.c_str(),
                     msg.category.c_str(), toString(level), msg.text.c_str());
    } else {
        std::fprintf(stdout, "[%s] [%s] %-5s %s\n", ts.c_str(), msg.category.c_str(),
                     toString(level), msg.text.c_str());
    }
    std::fflush(stdout);

    if (s.file.is_open()) {
        s.file << '[' << ts << "] [" << msg.category << "] " << toString(level) << ' '
               << msg.text << '\n';
    }

    s.history.push_back(msg);
    while (s.history.size() > kHistorySize) s.history.pop_front();

    if (s.sink) s.sink(msg);
}

void Log::setSink(Sink sink) {
    std::lock_guard lock(state().mutex);
    state().sink = std::move(sink);
}

std::vector<LogMessage> Log::history() {
    State& s = state();
    std::lock_guard lock(s.mutex);
    return {s.history.begin(), s.history.end()};
}

void Log::clearHistory() {
    State& s = state();
    std::lock_guard lock(s.mutex);
    s.history.clear();
}

} // namespace phx
