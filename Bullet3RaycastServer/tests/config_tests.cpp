#include "config.h"

#include <cassert>
#include <stdexcept>

namespace
{
template <size_t Size>
ApplicationConfig parse(const char* const (&arguments)[Size])
{
    return parse_arguments(static_cast<int>(Size), arguments);
}

template <typename Function>
void expect_invalid(Function function)
{
    bool thrown = false;
    try
    {
        function();
    }
    catch (const std::invalid_argument&)
    {
        thrown = true;
    }
    assert(thrown);
}
}

int main()
{
    const char* defaults[]{"server"};
    const ApplicationConfig defaultConfig = parse(defaults);
    assert(defaultConfig.data_file == "data");
    assert(defaultConfig.bind_address == "0.0.0.0");
    assert(defaultConfig.port == 27015);
    assert(defaultConfig.io_timeout_ms == 5000);
    assert(defaultConfig.worker_count == 4);
    assert(defaultConfig.max_queued_connections == 64);
    assert(defaultConfig.log_level == "info");

    const char* configured[]{
        "server", "--data", "maps", "--bind", "127.0.0.1", "--port", "30000",
        "--io-timeout-ms", "1500", "--backlog", "32", "--workers", "8",
        "--max-queued-connections", "128", "--log-level", "debug"};
    const ApplicationConfig config = parse(configured);
    assert(config.data_file == "maps");
    assert(config.bind_address == "127.0.0.1");
    assert(config.port == 30000);
    assert(config.io_timeout_ms == 1500);
    assert(config.listen_backlog == 32);
    assert(config.worker_count == 8);
    assert(config.max_queued_connections == 128);
    assert(config.log_level == "debug");

    const char* compatible[]{"server", "legacy-data"};
    assert(parse(compatible).data_file == "legacy-data");

    const char* invalidPort[]{"server", "--port", "70000"};
    expect_invalid([&] { parse(invalidPort); });

    const char* unknown[]{"server", "--unknown"};
    expect_invalid([&] { parse(unknown); });

    const char* invalidWorkers[]{"server", "--workers", "0"};
    expect_invalid([&] { parse(invalidWorkers); });

    const char* invalidLogLevel[]{"server", "--log-level", "verbose"};
    expect_invalid([&] { parse(invalidLogLevel); });

    return 0;
}
