#include "Queue.h"

Queue::Queue()
{
}

Queue::~Queue()
{
}

void Queue::push(Job job)
{
	std::lock_guard<std::mutex> lock(mtx);
	data_queue.push(std::move(job));

	cv.notify_one();
}

bool Queue::pop(Job& out)
{
	std::unique_lock<std::mutex> lock(mtx);
	cv.wait(lock, [this] { return !data_queue.empty() || shutdown_flag; });

	if (data_queue.empty()) return false;

	out = data_queue.top();
	data_queue.pop();
	return true;
}

void Queue::shutdown()
{
	std::lock_guard<std::mutex> lock(mtx);
	shutdown_flag = true;

	cv.notify_all();
}

bool Queue::is_empty()
{
	std::lock_guard<std::mutex> lock(mtx);
	return data_queue.empty();
}
