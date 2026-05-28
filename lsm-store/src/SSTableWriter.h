#pragma once
#include <fstream>
#include <string>
#include <vector>

class SSTableWriter
{
public:
	SSTableWriter() = default;
	~SSTableWriter() = default;
	void write(const std::string& path, const std::vector<std::tuple<std::string, std::string, bool>>& entries);
private:
	std::ofstream file_handle_;
	uint64_t byte_offset_{ 0 };
	std::vector<std::pair<std::string, uint64_t>> index_;
};