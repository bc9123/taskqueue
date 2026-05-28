#pragma once
#include "MemTable.h"
#include "WAL.h"
#include "SSTableWriter.h"
#include "SSTableReader.h"
#include "Compactor.h"
#include <vector>
#include <string>
#include <mutex>

class LSMStore
{
public:
	LSMStore(const std::string& data_dir, int batch_size = 32);
	~LSMStore();
	void put(const std::string& key, const std::string& value);
	void remove(const std::string& key);
	std::optional<std::string> get(const std::string& key);
	std::vector<std::string> read_all();
	void flush();
private:
	void flush_internal();
	std::string data_dir_;
	MemTable memtable_;
	WAL wal_;
	std::vector<std::string> sstable_paths_;
	SSTableWriter writer_;
	std::vector<std::shared_ptr<SSTableReader>> sstable_readers_;
	void rebuild_sstable_cache();
	Compactor compactor_;
	std::mutex mutex_;
	uint32_t sequence_number_;
};
