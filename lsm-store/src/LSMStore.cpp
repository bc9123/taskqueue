#include "LSMStore.h"
#include "SSTableReader.h"
#include "LookupResult.h"
#include <filesystem>
#include <map>

LSMStore::LSMStore(const std::string& data_dir, int batch_size)
	: data_dir_(data_dir), memtable_(), wal_([&data_dir, batch_size]() {
		if (!std::filesystem::exists(data_dir))
		{
			std::filesystem::create_directories(data_dir);
		}
		return WAL(data_dir + "/wal.log", batch_size);
	}()), writer_(), compactor_()
{
	for (const auto& entry : std::filesystem::directory_iterator(data_dir_))
	{
		if (entry.path().extension() == ".sst") { sstable_paths_.push_back(entry.path().string()); }
	}
	std::sort(sstable_paths_.begin(), sstable_paths_.end());
	rebuild_sstable_cache();
	sequence_number_ = static_cast<uint32_t>(sstable_paths_.size());
	wal_.replay(memtable_);
}

LSMStore::~LSMStore()
{
	std::lock_guard<std::mutex> lock(mutex_);
	flush_internal();
	wal_.truncate();
}

void LSMStore::put(const std::string& key, const std::string& value)
{
	std::lock_guard<std::mutex> lock(mutex_);
	wal_.append_put(key, value);
	memtable_.put(key, value);
	if (memtable_.is_full()) { flush_internal(); }
}

void LSMStore::remove(const std::string& key)
{
	std::lock_guard<std::mutex> lock(mutex_);
	wal_.append_remove(key);
	memtable_.remove(key);
}

std::optional<std::string> LSMStore::get(const std::string& key)
{
	std::lock_guard<std::mutex> lock(mutex_);

	LookupResult mem_result = memtable_.get(key);
	if (std::holds_alternative<std::string>(mem_result)) { return std::get<std::string>(mem_result); }
	if (std::holds_alternative<Tombstone>(mem_result)) { return std::nullopt; }

	for (auto it = sstable_readers_.rbegin(); it != sstable_readers_.rend(); ++it)
	{
		LookupResult result = (*it)->get(key);
		if (std::holds_alternative<std::string>(result)) { return std::get<std::string>(result); }
		if (std::holds_alternative<Tombstone>(result)) { return std::nullopt; }
	}
	return std::nullopt;
}

std::vector<std::string> LSMStore::read_all()
{
	std::lock_guard<std::mutex> lock(mutex_);
	std::map<std::string, std::tuple<std::string, bool>> entries;
	for (const auto& reader : sstable_readers_)
	{
		for (const auto& [key, value, is_tombstone] : reader->read_all())
		{
			entries[key] = std::make_tuple(value, is_tombstone);
		}
	}
	for (const auto& [key, value, is_tombstone] : memtable_.flush())
	{
		entries[key] = std::make_tuple(value, is_tombstone);
	}
	std::vector<std::string> result;
	for (const auto& [key, entry_data] : entries)
	{
		const auto& [value, is_tombstone] = entry_data;
		if (!is_tombstone) { result.push_back(value); }
	}
	return result;
}

void LSMStore::flush_internal()
{
	auto data = memtable_.flush();
	if (!data.empty())
	{
		std::string sst_path = data_dir_ + "/sstable_" + std::to_string(sequence_number_++) + ".sst";
		writer_.write(sst_path, data);
		sstable_paths_.push_back(sst_path);
		sstable_readers_.push_back(std::make_shared<SSTableReader>(sst_path));
		memtable_.clear();
		wal_.truncate();
	}
}

void LSMStore::flush()
{
	std::lock_guard<std::mutex> lock(mutex_);
	flush_internal();
}

void LSMStore::rebuild_sstable_cache()
{
	sstable_readers_.clear();
	for (const auto& path : sstable_paths_) { sstable_readers_.push_back(std::make_shared<SSTableReader>(path)); }
}