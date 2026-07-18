#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

struct ApplicationConfig
{
    std::string data_file = "data";
    std::string bind_address = "0.0.0.0";
    uint16_t port = 27015;
    int io_timeout_ms = 5000;
    int listen_backlog = 16;
    size_t worker_count = 4;
    size_t max_queued_connections = 64;
    std::string log_level = "info";
    bool show_help = false;
};

ApplicationConfig parse_arguments(int argc, const char* const* argv);

std::string usage(const char* executable);
