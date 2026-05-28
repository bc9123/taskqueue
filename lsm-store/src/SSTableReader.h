#pragma once
#include "Footer.h"
#include "BloomFilter.h"
#include "LookupResult.h"
#include <fstream>
#include <string>
#include <vector>

class SSTableReader
{
public:
	SSTableReader(const std::string& path);
	~SSTableReader() = default;
	LookupResult get(const std::string& key);
	std::vector<std::tuple<std::string, std::string, bool>> read_all();
private:
	std::ifstream file_handle_;
	std::vector<std::pair<std::string, uint64_t>> index_;
	BloomFilter bloom_;
	Footer footer_;
};