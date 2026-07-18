#include "world.h"
#include "server.h"
#include "data.h"
#include "messages.h"
#include "config.h"
#include "logging.h"

#include <chrono>
#include <csignal>
#include <iostream>
#include <stdexcept>

namespace
{
volatile std::sig_atomic_t stop_requested = 0;

void request_stop(int)
{
	stop_requested = 1;
}
}

template <typename ResponseType>
std::vector<uint8_t> serialize_error()
{
	ResponseType response;
	std::vector<uint8_t> buffer(response.m_size);
	response.to_buffer(buffer.data());
	return buffer;
}

std::vector<uint8_t> process_request(Data& data, const Request_t& msg)
{
	World* world = data.get_world(msg.m_name);

	if (world == nullptr)
	{
		return serialize_error<ResponseSceneError_t>();
	}

	btVector3 from(msg.m_x0, msg.m_y0, msg.m_z0);
	btVector3 to(msg.m_x1, msg.m_y1, msg.m_z1);

	Response_t response(world->raycast(from, to), from, to);
	std::vector<uint8_t> buffer(response.m_size);
	response.to_buffer(buffer.data(), buffer.size());
	return buffer;
}

int main(int argc, char** argv)
{
	ApplicationConfig config;
	try
	{
		config = parse_arguments(argc, argv);
	}
	catch (const std::invalid_argument& exception)
	{
		std::cerr << exception.what() << '\n' << usage(argv[0]);
		return 64;
	}

	if (config.show_help)
	{
		std::cout << usage(argv[0]);
		return 0;
	}

	set_log_level(config.log_level);
	log_message(LogLevel::info, "scene_load_started", {{"config", config.data_file}});
	const auto loadStarted = std::chrono::steady_clock::now();
	Data data(config.data_file);
	if (!data.is_loaded())
	{
		log_message(LogLevel::error, "scene_load_failed", {{"config", config.data_file}});
		return 1;
	}
	const auto loadMilliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now() - loadStarted).count();
	log_message(LogLevel::info, "scene_load_completed", {
		{"config", config.data_file},
		{"duration_ms", std::to_string(loadMilliseconds)}});

	const ServerConfig serverConfig{
		config.bind_address,
		config.port,
		config.io_timeout_ms,
		config.listen_backlog,
		config.worker_count,
		config.max_queued_connections};
	Server srv(
		serverConfig,
		[&data](const Request_t& request) {
			return process_request(data, request);
		});
	if (!srv.is_ready())
	{
		log_message(LogLevel::error, "server_start_failed");
		return 2;
	}
	log_message(LogLevel::info, "server_started", {
		{"bind", config.bind_address},
		{"port", std::to_string(config.port)},
		{"workers", std::to_string(config.worker_count)},
		{"log_level", config.log_level}});

	std::signal(SIGINT, request_stop);
	std::signal(SIGTERM, request_stop);

	while (!stop_requested)
	{
		srv.recv();
	}

	log_message(LogLevel::info, "server_stopping");
	return 0;
}
