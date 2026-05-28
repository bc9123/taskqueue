#include "LSMStorage.h"
#include "../utils/json.hpp"
#include "../utils/Utils.h"

using json = nlohmann::json;

namespace
{
  Job json_to_job(const std::string& json_str)
  {
		json j = json::parse(json_str);
		Job job;
		job.id = j["id"];
		job.type = j["type"];
		job.payload = j["payload"];
		job.priority = j["priority"];
		job.max_retries = j["max_retries"];
		job.retry_count = j["retry_count"];
		job.status = Utils::string_to_status(j["status"]);
		job.created_at = j["created_at"];
		job.updated_at = j["updated_at"];
		return job;
	}

  json job_to_json(const Job& job)
  {
		json job_json;
		job_json["id"] = job.id;
		job_json["type"] = job.type;
		job_json["payload"] = job.payload;
		job_json["priority"] = job.priority;
		job_json["max_retries"] = job.max_retries;
		job_json["retry_count"] = job.retry_count;
		job_json["status"] = Utils::status_to_string(job.status);
		job_json["created_at"] = job.created_at;
		job_json["updated_at"] = job.updated_at;
		return job_json;
	}
}

LSMStorage::LSMStorage(const std::string& data_dir)
	:store_(data_dir)
{
}

void LSMStorage::add_job(const Job& job)
{
	json j = job_to_json(job);
	store_.put(job.id, j.dump());
}

std::optional<Job> LSMStorage::get_job(const std::string& id)
{
	auto val = store_.get(id);
	if (!val) { return std::nullopt; }
	return json_to_job(*val);
}

std::vector<Job> LSMStorage::load_pending_jobs()
{
	std::vector<Job> pending_jobs;
	for (const auto& str : store_.read_all())
	{
		Job job = json_to_job(str);
		if (job.status == JobStatus::PENDING) { pending_jobs.push_back(job); }
	}
	return pending_jobs;
}

void LSMStorage::update_job(const Job& job)
{
	std::string job_json = job_to_json(job).dump();
	store_.put(job.id, job_json);
}

void LSMStorage::delete_job(const std::string& id)
{
	store_.remove(id);
}

std::map<std::string, int> LSMStorage::get_metrics()
{
	std::map<std::string, int> metrics;
	for (const auto& str : store_.read_all())
	{
		Job job = json_to_job(str);
		std::string status_str = Utils::status_to_string(job.status);
		metrics[status_str]++;
	}
	return metrics;
}
