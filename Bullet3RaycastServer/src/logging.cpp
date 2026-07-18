#include "logging.h"

#include <atomic>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

#ifndef COLLISION_SINGLE_THREADED
#include <mutex>
#include <thread>
#endif

namespace
{
std::atomic<LogLevel> current_level{LogLevel::info};

#ifndef COLLISION_SINGLE_THREADED
std::mutex output_mutex;
#endif

std::string escape_json(std::string_view value)
{
    std::string escaped;
    escaped.reserve(value.size());
    for (const char character : value)
    {
        switch (character)
        {
        case '"': escaped += "\\\""; break;
        case '\\': escaped += "\\\\"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        case '\t': escaped += "\\t"; break;
        default: escaped += character; break;
        }
    }
    return escaped;
}

std::string timestamp()
{
    const auto now = std::chrono::system_clock::now();
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    const std::time_t time = std::chrono::system_clock::to_time_t(now);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &time);
#else
    gmtime_r(&time, &utc);
#endif

    std::ostringstream stream;
    stream << std::put_time(&utc, "%Y-%m-%dT%H:%M:%S")
           << '.' << std::setfill('0') << std::setw(3) << milliseconds.count() << 'Z';
    return stream.str();
}

std::string thread_id()
{
#ifdef COLLISION_SINGLE_THREADED
    return "single";
#else
    std::ostringstream stream;
    stream << std::this_thread::get_id();
    return stream.str();
#endif
}
}

bool set_log_level(const std::string_view level)
{
    if (level == "error")
    {
        current_level.store(LogLevel::error);
    }
    else if (level == "warn" || level == "warning")
    {
        current_level.store(LogLevel::warning);
    }
    else if (level == "info")
    {
        current_level.store(LogLevel::info);
    }
    else if (level == "debug")
    {
        current_level.store(LogLevel::debug);
    }
    else
    {
        return false;
    }
    return true;
}

std::string_view log_level_name(const LogLevel level)
{
    switch (level)
    {
    case LogLevel::error: return "error";
    case LogLevel::warning: return "warn";
    case LogLevel::info: return "info";
    case LogLevel::debug: return "debug";
    }
    return "unknown";
}

void log_message(
    const LogLevel level,
    const std::string_view event,
    const std::initializer_list<LogField> fields)
{
    if (static_cast<int>(level) > static_cast<int>(current_level.load()))
    {
        return;
    }

    std::ostringstream stream;
    stream << "{\"timestamp\":\"" << timestamp()
           << "\",\"level\":\"" << log_level_name(level)
           << "\",\"event\":\"" << escape_json(event)
           << "\",\"thread\":\"" << escape_json(thread_id()) << '"';
    for (const auto& [key, value] : fields)
    {
        stream << ",\"" << escape_json(key) << "\":\"" << escape_json(value) << '"';
    }
    stream << "}\n";

#ifndef COLLISION_SINGLE_THREADED
    const std::lock_guard<std::mutex> lock(output_mutex);
#endif
    std::clog << stream.str();
    std::clog.flush();
}
