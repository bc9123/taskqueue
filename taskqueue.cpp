#include <winsock2.h>
#include <Windows.h>
#include <iostream>
#include <thread>
#include <chrono>
#include "Queue.h"
#include "Dispatcher.h"
#include "ThreadPool.h"
#include "TcpServer.h"
#include "SqliteStorage.h"
#include "DummyHandler.h"
#include "Config.h"

int main()
{
	Config::get_instance().load("config.json");
	Logger::getInstance().set_log_file(Config::get_instance().get_log_file());

	SqliteStorage storage(Config::get_instance().get_db_path());

	Queue queue;

	auto pending = storage.load_pending_jobs();
	LOG_INFO("Loaded " + std::to_string(pending.size()) + " pending jobs from database");
	for (auto& job : pending) {
		queue.push(job);
	}

	Dispatcher dispatcher;
	dispatcher.register_handler("dummy", dummy_handler);

	ThreadPool pool(Config::get_instance().get_thread_count(), queue, dispatcher, storage, Config::get_instance().get_job_timeout_milliseconds());
	pool.start();

	TcpServer server(Config::get_instance().get_port(), queue, storage);
	server.start();

	LOG_INFO("Daemon running. Press Enter to stop.");
	std::cin.get();

	server.stop();
	pool.stop();

	return 0;
}