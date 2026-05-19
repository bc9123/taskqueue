#pragma once
#include "Logger.h"
#include <string>

enum JobStatus;

namespace Utils {
	long long get_current_time_stamp();
	std::string generate_unique_id();
	std::string status_to_string(JobStatus status);
	JobStatus string_to_status(const std::string& status_str);
}