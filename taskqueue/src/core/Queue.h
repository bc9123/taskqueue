#pragma once
#include "Job.h"
#include <condition_variable>
#include <mutex>
#include <queue>

class Queue
{
public:
	Queue();
	~Queue();

	void push(Job job);
	bool pop(Job& out);
	void shutdown();
	bool is_empty();
private:
	std::mutex mtx;
	std::condition_variable cv;
	std::priority_queue<Job> data_queue;
	bool shutdown_flag = false;
};