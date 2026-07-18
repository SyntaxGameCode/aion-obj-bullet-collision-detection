#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

#ifndef COLLISION_SINGLE_THREADED
#include <condition_variable>
#include <mutex>
#include <thread>
#endif

#ifndef LINUX
#include <winsock2.h>
#include <ws2tcpip.h>
using NativeSocket = SOCKET;
#else
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
using NativeSocket = int;
#define INVALID_SOCKET -1
#define SOCKET_ERROR -1
#endif

#include "messages.h"

struct ServerConfig
{
    std::string bind_address;
    uint16_t port;
    int io_timeout_ms;
    int listen_backlog;
    size_t worker_count;
    size_t max_queued_connections;
};

class Server
{
public:
    using RequestHandler = std::function<std::vector<uint8_t>(const Request_t&)>;

    Server(const ServerConfig& config, RequestHandler requestHandler);
    ~Server();

    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    bool is_ready() const noexcept;

    // Polls the listening socket once and queues at most one new connection.
    int recv();

private:
#ifdef LINUX
    sockaddr_in m_addr{};
#else
    addrinfo* m_result = nullptr;
    addrinfo m_hints{};
#endif

    NativeSocket m_listenSocket = INVALID_SOCKET;
    RequestHandler m_requestHandler;
    int m_ioTimeoutMs;
    size_t m_maxQueuedConnections;

#ifndef COLLISION_SINGLE_THREADED
    std::atomic<bool> m_stopping{false};
    std::mutex m_queueMutex;
    std::condition_variable m_queueChanged;
    std::deque<NativeSocket> m_connections;
    std::vector<std::thread> m_workers;
#endif

#ifndef COLLISION_SINGLE_THREADED
    void worker_loop();
#endif
    void process_client(NativeSocket socket);
    bool valid_message(const uint8_t* buffer, size_t size) const;
};
