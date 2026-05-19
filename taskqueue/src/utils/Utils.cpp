#include "Utils.h"
#include "../core/Job.h"
#include "Logger.h"
#include <chrono>
#include <random>
#include <stdexcept>

long long Utils::get_current_time_stamp() {
	auto now = std::chrono::system_clock::now();
	auto duration = now.time_since_epoch();
	return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
}

std::string Utils::generate_unique_id()
{
	long long ts = get_current_time_stamp();
	static std::random_device rd;
	static std::mt19937 gen(rd());
	static std::uniform_int_distribution<> dis(1000, 9999);
	return std::to_string(ts) + "-" + std::to_string(dis(gen));
}

std::string Utils::status_to_string(JobStatus status)
{
	switch (status) {
		case JobStatus::PENDING:  return "PENDING";
		case JobStatus::STARTED:  return "STARTED";
		case JobStatus::RETRYING: return "RETRYING";
		case JobStatus::SUCCESS:  return "SUCCESS";
		case JobStatus::FAILURE:  return "FAILURE";
		case JobStatus::REVOKED:  return "REVOKED";
		case JobStatus::TIMEOUT:  return "TIMEOUT";
		default:                  return "UNKNOWN";
	}
}

JobStatus Utils::string_to_status(const std::string& status_str)
{
	if (status_str == "PENDING")  return JobStatus::PENDING;
	if (status_str == "STARTED")  return JobStatus::STARTED;
	if (status_str == "RETRYING") return JobStatus::RETRYING;
	if (status_str == "SUCCESS")  return JobStatus::SUCCESS;
	if (status_str == "FAILURE")  return JobStatus::FAILURE;
	if (status_str == "REVOKED")  return JobStatus::REVOKED;
	if (status_str == "TIMEOUT")  return JobStatus::TIMEOUT;

	std::string error = "Unknown job status string: " + status_str;
	Logger::LOG_ERROR(error);
	throw std::invalid_argument(error);
}