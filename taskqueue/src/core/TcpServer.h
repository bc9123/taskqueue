#pragma once
#pragma comment(lib, "ws2_32.lib")
#include <winsock2.h>
#include "IJobStorage.h"
#include "Queue.h"
#include <Windows.h>
#include <string>
#include "../utils/json.hpp"

using json = nlohmann::json;

class TcpServer
{
public:
	TcpServer(int port, Queue& queue, IJobStorage& storage);
	~TcpServer();
	void start();
	void stop();
private:
	Queue& m_queue;
	IJobStorage& m_storage;
	SOCKET m_server_socket;
	int m_port;
	std::thread m_thread;
	bool m_running{ false };

	void accept_loop();
	void handle_client(SOCKET client_socket);
	std::string process_command(const std::string& json);
	std::string handle_submit(const json& data);
	std::string handle_status(const json& data);
	std::string handle_list();
	std::string handle_cancel(const json& data);
	std::string handle_metrics();
	std::string handle_health();
	std::string error_response(const std::string& msg);
};
