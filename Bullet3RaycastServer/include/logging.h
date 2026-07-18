#pragma once

#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

enum class LogLevel
{
    error = 0,
    warning = 1,
    info = 2,
    debug = 3,
};

using LogField = std::pair<std::string_view, std::string>;

bool set_log_level(std::string_view level);
std::string_view log_level_name(LogLevel level);

void log_message(
    LogLevel level,
    std::string_view event,
    std::initializer_list<LogField> fields = {});
