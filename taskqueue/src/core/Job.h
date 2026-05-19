#pragma once
#include "../utils/Utils.h"
#include <string>
#include <memory>

enum JobStatus
{
	PENDING,
	STARTED,
	RETRYING,
	SUCCESS,
	FAILURE,
	REVOKED,
	TIMEOUT
};

struct Job
{
	std::string  id;
	std::string  type;
	std::string  payload;
	int          priority;
	int          max_retries;
	int          retry_count;
	JobStatus    status;
	std::int64_t created_at;
	std::int64_t updated_at;

	bool operator<(const Job& other) const {
		return priority < other.priority;
	}

	Job()
		: id(Utils::generate_unique_id()),
		type(""),
		payload(""),
		priority(0),
		max_retries(0),
		retry_count(0),
		status(JobStatus::PENDING),
		created_at(Utils::get_current_time_stamp())
	{
		updated_at = created_at;
	}

	Job(std::string t, std::string p, int prio, int retries)
		: id(Utils::generate_unique_id()),
		type(std::move(t)),
		payload(std::move(p)),
		priority(prio),
		max_retries(retries),
		retry_count(0),
		status(JobStatus::PENDING),
		created_at(Utils::get_current_time_stamp())
	{
		updated_at = created_at;
	}

	static Job create(const std::string& type, const std::string& payload, int priority = 0, int max_retries = 3) {
		return Job(type, payload, priority, max_retries);
	}
};
