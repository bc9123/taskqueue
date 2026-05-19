#pragma once
#include "Job.h"
#include <vector>
#include <optional>
#include <map>

class IJobStorage
{
public:
	virtual ~IJobStorage() = default;
	virtual void add_job(const Job& job) = 0;
	virtual std::vector<Job> load_pending_jobs() = 0;
	virtual std::optional<Job> get_job(const std::string& id) = 0;
	virtual void update_job(const Job& job) = 0;
	virtual void delete_job(const std::string& id) = 0;
	virtual std::map<std::string, int> get_metrics() = 0;
};
