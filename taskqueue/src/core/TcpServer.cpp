#include "TcpServer.h"
#include "../utils/Logger.h"
#include <thread>

using json = nlohmann::json;

TcpServer::TcpServer(int port, Queue& queue, IJobStorage& storage)
	: m_port(port), m_queue(queue), m_storage(storage), m_server_socket(INVALID_SOCKET)
{
	WSADATA wsa_data;
	if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0)
	{
		std::string error = "WSAStartup failed: " + std::to_string(WSAGetLastError());
		Logger::LOG_ERROR(error);
		throw std::runtime_error(error);
	}
}

TcpServer::~TcpServer()
{
	stop();
	WSACleanup();
}

void TcpServer::start()
{
	if (m_running) return;

	m_server_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (m_server_socket == INVALID_SOCKET)
	{
		std::string error = "Failed to create socket: " + std::to_string(WSAGetLastError());
		Logger::LOG_ERROR(error);
		throw std::runtime_error(error);
	}

	sockaddr_in server_addr{};
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(m_port);
	server_addr.sin_addr.s_addr = INADDR_ANY;

	if (bind(m_server_socket, (sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR)
	{
		closesocket(m_server_socket);
		return;
	}

	if (listen(m_server_socket, SOMAXCONN) == SOCKET_ERROR)
	{
		closesocket(m_server_socket);
		return;
	}

	m_running = true;
	m_thread = std::thread(&TcpServer::accept_loop, this);
}

void TcpServer::stop()
{
	if (!m_running) return;
	m_running = false;

	if (m_server_socket != INVALID_SOCKET)
	{
		closesocket(m_server_socket);
		m_server_socket = INVALID_SOCKET;
	}

	if (m_thread.joinable())
	{
		m_thread.join();
	}
}

void TcpServer::accept_loop()
{
	while (m_running) {
		SOCKET client_socket = accept(m_server_socket, nullptr, nullptr);
		if (client_socket == INVALID_SOCKET)
		{
			if (!m_running) break;
			continue;
		}

		std::thread(&TcpServer::handle_client, this, client_socket).detach();
	}
}

void TcpServer::handle_client(SOCKET client_socket)
{
	std::string buffer;
	char buf[1024];

	while (true) {
		int bytes = recv(client_socket, buf, sizeof(buf) - 1, 0);
		if (bytes <= 0) break;

		buffer.append(buf, bytes);

		size_t newline_pos;
		while ((newline_pos = buffer.find('\n')) != std::string::npos) {
			std::string line = buffer.substr(0, newline_pos);
			buffer.erase(0, newline_pos + 1);

			if (!line.empty() && line.back() == '\r') line.pop_back();

			std::string response = process_command(line);
			response += "\n";
			send(client_socket, response.c_str(),
				static_cast<int>(response.length()), 0);
		}
	}

	closesocket(client_socket);
}

std::string TcpServer::process_command(const std::string& json_str)
{
	try
	{
		auto j = json::parse(json_str);
		std::string command = j["command"];
		auto data = j["data"];
		
		if (command == "SUBMIT")       return handle_submit(data);
		else if (command == "STATUS")  return handle_status(data);
		else if (command == "LIST")    return handle_list();
		else if (command == "CANCEL")  return handle_cancel(data);
		else if (command == "METRICS") return handle_metrics();
		else if (command == "HEALTH")  return handle_health();
		else                           return error_response("Unknown command");
	}
	catch (const std::exception& e)
	{
		return std::string("error: ") + e.what();
	}
}

std::string TcpServer::handle_submit(const json& data)
{
	Job job = Job::create(
		data["type"],
		data.value("payload", std::string("{}")),
		data.value("priority", 0),
		data.value("max_retries", 3)
	);
	m_storage.add_job(job);
	m_queue.push(job);
	json response;
	response["success"] = true;
	response["data"] = { {"id", job.id} };
	return response.dump();
}

std::string TcpServer::handle_status(const json& data)
{
	std::string job_id = data["id"];
	auto job_opt = m_storage.get_job(job_id);
	if (job_opt)
	{
		json response;
		response["success"] = true;
		response["data"] = {
			{"id", job_opt->id},
			{"type", job_opt->type},
			{"status", Utils::status_to_string(job_opt->status)},
			{"created_at", job_opt->created_at},
			{"updated_at", job_opt->updated_at}
		};
		return response.dump();
	}
	else
	{
		return error_response("Job not found");
	}
}

std::string TcpServer::handle_list()
{
	auto jobs = m_storage.load_pending_jobs();
	json response;
	response["success"] = true;
	response["data"] = json::array();
	for (const auto& job : jobs)
	{
		response["data"].push_back({
			{"id", job.id},
			{"type", job.type},
			{"status", Utils::status_to_string(job.status)},
			{"created_at", job.created_at},
			{"updated_at", job.updated_at}
		});
	}
	return response.dump();
}

std::string TcpServer::handle_cancel(const json& data)
{
	std::string job_id = data["id"];
	auto job_opt = m_storage.get_job(job_id);
	if (job_opt)
	{
		Job job = *job_opt;
		job.status = JobStatus::REVOKED;
		job.updated_at = Utils::get_current_time_stamp();
		m_storage.update_job(job);
		json response;
		response["success"] = true;
		response["data"] = { {"id", job.id} };
		return response.dump();
	}
	else
	{
		return error_response("Job not found");
	}
}

std::string TcpServer::handle_metrics()
{
	auto metrics = m_storage.get_metrics();
	json response;
	response["success"] = true;
	response["data"] = metrics;
	return response.dump();
}

std::string TcpServer::handle_health()
{
	json j;
	j["success"] = true;
	j["data"] = "ok";
	return j.dump();
}

std::string TcpServer::error_response(const std::string& msg)
{
	json j;
	j["success"] = false;
	j["error"] = msg;
	return j.dump();
}