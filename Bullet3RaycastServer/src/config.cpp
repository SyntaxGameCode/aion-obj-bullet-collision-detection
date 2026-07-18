#include "config.h"

#include <charconv>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace
{
template <typename Integer>
Integer parse_integer(std::string_view text, Integer minimum, Integer maximum, const char* option)
{
    Integer result{};
    const auto conversion = std::from_chars(text.data(), text.data() + text.size(), result);
    if (conversion.ec != std::errc{} || conversion.ptr != text.data() + text.size() ||
        result < minimum || result > maximum)
    {
        throw std::invalid_argument(std::string("invalid value for ") + option + ": " + std::string(text));
    }
    return result;
}

std::string_view require_value(int& index, int argc, const char* const* argv, const char* option)
{
    if (++index >= argc)
    {
        throw std::invalid_argument(std::string("missing value for ") + option);
    }
    return argv[index];
}
}

ApplicationConfig parse_arguments(int argc, const char* const* argv)
{
    ApplicationConfig config;
    bool positionalDataFileSeen = false;

    for (int index = 1; index < argc; ++index)
    {
        const std::string_view argument(argv[index]);
        if (argument == "--help" || argument == "-h")
        {
            config.show_help = true;
        }
        else if (argument == "--data")
        {
            config.data_file = require_value(index, argc, argv, "--data");
            positionalDataFileSeen = true;
        }
        else if (argument == "--bind")
        {
            config.bind_address = require_value(index, argc, argv, "--bind");
            if (config.bind_address.empty())
            {
                throw std::invalid_argument("--bind must not be empty");
            }
        }
        else if (argument == "--port")
        {
            config.port = parse_integer<uint16_t>(
                require_value(index, argc, argv, "--port"), 1, std::numeric_limits<uint16_t>::max(), "--port");
        }
        else if (argument == "--io-timeout-ms")
        {
            config.io_timeout_ms = parse_integer<int>(
                require_value(index, argc, argv, "--io-timeout-ms"), 100, 300000, "--io-timeout-ms");
        }
        else if (argument == "--backlog")
        {
            config.listen_backlog = parse_integer<int>(
                require_value(index, argc, argv, "--backlog"), 1, 1024, "--backlog");
        }
        else if (argument == "--workers")
        {
            config.worker_count = parse_integer<size_t>(
                require_value(index, argc, argv, "--workers"), 1, 64, "--workers");
        }
        else if (argument == "--max-queued-connections")
        {
            config.max_queued_connections = parse_integer<size_t>(
                require_value(index, argc, argv, "--max-queued-connections"),
                1, 4096, "--max-queued-connections");
        }
        else if (argument == "--log-level")
        {
            config.log_level = require_value(index, argc, argv, "--log-level");
            if (config.log_level != "error" && config.log_level != "warn" &&
                config.log_level != "warning" && config.log_level != "info" &&
                config.log_level != "debug")
            {
                throw std::invalid_argument(
                    "invalid value for --log-level: " + config.log_level);
            }
        }
        else if (!argument.empty() && argument.front() == '-')
        {
            throw std::invalid_argument("unknown option: " + std::string(argument));
        }
        else if (!positionalDataFileSeen)
        {
            config.data_file = argument;
            positionalDataFileSeen = true;
        }
        else
        {
            throw std::invalid_argument("unexpected positional argument: " + std::string(argument));
        }
    }

    if (config.data_file.empty())
    {
        throw std::invalid_argument("data file must not be empty");
    }
    return config;
}

std::string usage(const char* executable)
{
    return std::string("Usage: ") + executable + " [data-file] [options]\n"
        "  --data NAME            Scene-list filename without .ini (default: data)\n"
        "  --bind ADDRESS         IPv4 address to listen on (default: 0.0.0.0)\n"
        "  --port PORT            TCP port (default: 27015)\n"
        "  --io-timeout-ms MS     Client read/write timeout (default: 5000)\n"
        "  --backlog COUNT        Pending connection limit (default: 16)\n"
        "  --workers COUNT        Connection worker threads (default: 4)\n"
        "  --max-queued-connections COUNT\n"
        "                          Accepted connection queue limit (default: 64)\n"
        "  --log-level LEVEL       error, warn, info or debug (default: info)\n"
        "  -h, --help             Show this help\n";
}
