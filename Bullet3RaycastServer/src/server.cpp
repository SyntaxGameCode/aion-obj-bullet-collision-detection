#include "server.h"

#include <algorithm>
#include <chrono>
#include <cerrno>
#include <climits>
#include <cstring>
#include <exception>
#include <utility>

#include "logging.h"

#ifndef LINUX
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "Ws2_32.lib")
#endif
#else
#include <arpa/inet.h>
#endif

namespace
{
void close_socket(NativeSocket socket)
{
    if (socket == INVALID_SOCKET)
    {
        return;
    }
#ifdef LINUX
    close(socket);
#else
    closesocket(socket);
#endif
}

int last_socket_error()
{
#ifdef LINUX
    return errno;
#else
    return WSAGetLastError();
#endif
}

bool set_client_timeouts(NativeSocket socket, int timeoutMs)
{
#ifdef LINUX
    timeval timeout{};
    timeout.tv_sec = timeoutMs / 1000;
    timeout.tv_usec = (timeoutMs % 1000) * 1000;
    return setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0 &&
           setsockopt(socket, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == 0;
#else
    const DWORD timeout = static_cast<DWORD>(timeoutMs);
    return setsockopt(
               socket, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout)) == 0 &&
           setsockopt(
               socket, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout)) == 0;
#endif
}

int wait_for_connection(NativeSocket socket)
{
    fd_set readSet;
    FD_ZERO(&readSet);
    FD_SET(socket, &readSet);
    timeval timeout{};
    timeout.tv_usec = 250000;
#ifdef LINUX
    return select(socket + 1, &readSet, nullptr, nullptr, &timeout);
#else
    return select(0, &readSet, nullptr, nullptr, &timeout);
#endif
}

bool receive_exact(NativeSocket socket, uint8_t* buffer, size_t size)
{
    size_t received = 0;
    while (received < size)
    {
        const int chunk = ::recv(
            socket,
            reinterpret_cast<char*>(buffer + received),
            static_cast<int>(std::min(size - received, static_cast<size_t>(INT_MAX))),
            0);
        if (chunk <= 0)
        {
            return false;
        }
        received += static_cast<size_t>(chunk);
    }
    return true;
}

bool send_exact(NativeSocket socket, const uint8_t* buffer, size_t size)
{
    size_t sent = 0;
    while (sent < size)
    {
#ifdef LINUX
        constexpr int flags = MSG_NOSIGNAL;
#else
        constexpr int flags = 0;
#endif
        const int chunk = ::send(
            socket,
            reinterpret_cast<const char*>(buffer + sent),
            static_cast<int>(std::min(size - sent, static_cast<size_t>(INT_MAX))),
            flags);
        if (chunk <= 0)
        {
            return false;
        }
        sent += static_cast<size_t>(chunk);
    }
    return true;
}

uint16_t read_u16_be(const uint8_t* source)
{
    return static_cast<uint16_t>(
        (static_cast<uint16_t>(source[0]) << 8U) |
        static_cast<uint16_t>(source[1]));
}

template <typename ErrorResponse>
std::vector<uint8_t> make_error_response()
{
    ErrorResponse response;
    std::vector<uint8_t> buffer(response.m_size);
    response.to_buffer(buffer.data());
    return buffer;
}
}

Server::Server(const ServerConfig& config, RequestHandler requestHandler)
    : m_requestHandler(std::move(requestHandler)),
      m_ioTimeoutMs(config.io_timeout_ms),
      m_maxQueuedConnections(config.max_queued_connections)
{
#ifdef LINUX
    m_addr.sin_family = AF_INET;
    m_addr.sin_port = htons(config.port);
    if (inet_pton(AF_INET, config.bind_address.c_str(), &m_addr.sin_addr) != 1)
    {
        log_message(LogLevel::error, "invalid_bind_address", {{"address", config.bind_address}});
        return;
    }

    m_listenSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (m_listenSocket == INVALID_SOCKET)
    {
        log_message(LogLevel::error, "socket_create_failed", {
            {"error", std::to_string(last_socket_error())}});
        return;
    }

    int reuseAddress = 1;
    setsockopt(m_listenSocket, SOL_SOCKET, SO_REUSEADDR, &reuseAddress, sizeof(reuseAddress));

    if (bind(m_listenSocket, reinterpret_cast<sockaddr*>(&m_addr), sizeof(m_addr)) < 0 ||
        listen(m_listenSocket, config.listen_backlog) < 0)
    {
        log_message(LogLevel::error, "socket_listen_failed", {
            {"error", std::to_string(last_socket_error())}});
        close_socket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
        return;
    }
#else
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
    {
        log_message(LogLevel::error, "winsock_start_failed");
        return;
    }

    ZeroMemory(&m_hints, sizeof(m_hints));
    m_hints.ai_family = AF_INET;
    m_hints.ai_socktype = SOCK_STREAM;
    m_hints.ai_protocol = IPPROTO_TCP;
    m_hints.ai_flags = AI_PASSIVE;

    const char* bindAddress = config.bind_address == "0.0.0.0" ? nullptr : config.bind_address.c_str();
    if (getaddrinfo(bindAddress, std::to_string(config.port).c_str(), &m_hints, &m_result) != 0)
    {
        log_message(LogLevel::error, "address_resolution_failed", {
            {"error", std::to_string(last_socket_error())}});
        return;
    }

    m_listenSocket = socket(m_result->ai_family, m_result->ai_socktype, m_result->ai_protocol);
    if (m_listenSocket == INVALID_SOCKET ||
        bind(m_listenSocket, m_result->ai_addr, static_cast<int>(m_result->ai_addrlen)) == SOCKET_ERROR ||
        listen(m_listenSocket, config.listen_backlog) == SOCKET_ERROR)
    {
        log_message(LogLevel::error, "socket_listen_failed", {
            {"error", std::to_string(last_socket_error())}});
        close_socket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
    }

    freeaddrinfo(m_result);
    m_result = nullptr;
#endif

    if (m_listenSocket != INVALID_SOCKET)
    {
#ifndef COLLISION_SINGLE_THREADED
        m_workers.reserve(config.worker_count);
        for (size_t index = 0; index < config.worker_count; ++index)
        {
            m_workers.emplace_back(&Server::worker_loop, this);
        }
#endif
    }
}

Server::~Server()
{
#ifndef COLLISION_SINGLE_THREADED
    m_stopping.store(true);
#endif
    close_socket(m_listenSocket);
    m_listenSocket = INVALID_SOCKET;

#ifndef COLLISION_SINGLE_THREADED
    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        for (NativeSocket socket : m_connections)
        {
            close_socket(socket);
        }
        m_connections.clear();
    }
    m_queueChanged.notify_all();

    for (std::thread& worker : m_workers)
    {
        if (worker.joinable())
        {
            worker.join();
        }
    }
#endif

#ifndef LINUX
    WSACleanup();
#endif
}

bool Server::is_ready() const noexcept
{
#ifdef COLLISION_SINGLE_THREADED
    return m_listenSocket != INVALID_SOCKET;
#else
    return m_listenSocket != INVALID_SOCKET && !m_workers.empty();
#endif
}

int Server::recv()
{
    if (!is_ready())
    {
        return 1;
    }

    const int ready = wait_for_connection(m_listenSocket);
    if (ready == 0)
    {
        return 5;
    }
    if (ready < 0)
    {
#ifndef COLLISION_SINGLE_THREADED
        if (!m_stopping.load())
#endif
        {
            log_message(LogLevel::error, "socket_select_failed", {
                {"error", std::to_string(last_socket_error())}});
        }
        return 1;
    }

    NativeSocket client = accept(m_listenSocket, nullptr, nullptr);
    if (client == INVALID_SOCKET)
    {
        log_message(LogLevel::warning, "connection_accept_failed", {
            {"error", std::to_string(last_socket_error())}});
        return 1;
    }
    if (!set_client_timeouts(client, m_ioTimeoutMs))
    {
        log_message(LogLevel::warning, "connection_timeout_setup_failed", {
            {"error", std::to_string(last_socket_error())}});
        close_socket(client);
        return 1;
    }

#ifdef COLLISION_SINGLE_THREADED
    log_message(LogLevel::debug, "connection_accepted");
    process_client(client);
    close_socket(client);
#else
    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        if (m_connections.size() >= m_maxQueuedConnections)
        {
            log_message(LogLevel::warning, "connection_rejected", {{"reason", "queue_full"}});
            close_socket(client);
            return 6;
        }
        m_connections.push_back(client);
        log_message(LogLevel::debug, "connection_queued", {
            {"queue_size", std::to_string(m_connections.size())}});
    }
    m_queueChanged.notify_one();
#endif
    return 0;
}

#ifndef COLLISION_SINGLE_THREADED
void Server::worker_loop()
{
    while (true)
    {
        NativeSocket client = INVALID_SOCKET;
        {
            std::unique_lock<std::mutex> lock(m_queueMutex);
            m_queueChanged.wait(lock, [this] {
                return m_stopping.load() || !m_connections.empty();
            });
            if (m_stopping.load() && m_connections.empty())
            {
                return;
            }
            client = m_connections.front();
            m_connections.pop_front();
        }

        process_client(client);
        close_socket(client);
    }
}
#endif

void Server::process_client(NativeSocket socket)
{
#ifdef COLLISION_SINGLE_THREADED
    while (true)
#else
    while (!m_stopping.load())
#endif
    {
        uint8_t header[protocol::header_size];
        if (!receive_exact(socket, header, sizeof(header)))
        {
            log_message(LogLevel::debug, "connection_closed");
            return;
        }

        const size_t messageSize = read_u16_be(header + 1);
        if (header[0] != protocol::start_marker ||
            messageSize < protocol::request_fixed_size + 1 ||
            messageSize > protocol::max_request_size)
        {
            const auto response = make_error_response<ResponseFormatError_t>();
            send_exact(socket, response.data(), response.size());
            return;
        }

        std::vector<uint8_t> buffer(messageSize);
        std::copy(std::begin(header), std::end(header), buffer.begin());
        if (!receive_exact(
                socket,
                buffer.data() + protocol::header_size,
                messageSize - protocol::header_size))
        {
            return;
        }

        if (!valid_message(buffer.data(), buffer.size()))
        {
            const auto response = make_error_response<ResponseFormatError_t>();
            send_exact(socket, response.data(), response.size());
            return;
        }

        const auto requestStarted = std::chrono::steady_clock::now();
        std::vector<uint8_t> response;
        std::string sceneName;
        try
        {
            const Request_t message(buffer.data(), buffer.size());
            sceneName = message.m_name;
            response = message.isPointsIdentity()
                ? make_error_response<ResponseIdentityError_t>()
                : m_requestHandler(message);
        }
        catch (const std::exception& exception)
        {
            log_message(LogLevel::error, "request_processing_failed", {
                {"error", exception.what()}});
            response = make_error_response<ResponseFormatError_t>();
        }

        if (response.empty() || !send_exact(socket, response.data(), response.size()))
        {
            log_message(LogLevel::warning, "response_send_failed");
            return;
        }
        const auto durationMicroseconds = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - requestStarted).count();
        const std::string status = response.size() == 5
            ? std::to_string(response[3])
            : "ok";
        log_message(LogLevel::debug, "request_completed", {
            {"scene", sceneName},
            {"status", status},
            {"response_bytes", std::to_string(response.size())},
            {"duration_us", std::to_string(durationMicroseconds)}});
    }
}

bool Server::valid_message(const uint8_t* buffer, const size_t size) const
{
    if (buffer == nullptr || size < protocol::request_fixed_size + 1 ||
        size > protocol::max_request_size ||
        buffer[0] != protocol::start_marker ||
        buffer[size - 1] != protocol::end_marker)
    {
        return false;
    }

    const size_t messageSize = read_u16_be(buffer + 1);
    const size_t nameLength = read_u16_be(buffer + 3);
    return messageSize == size &&
           nameLength > 0 &&
           nameLength <= protocol::max_name_size &&
           size == protocol::request_fixed_size + nameLength;
}
