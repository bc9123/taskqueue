#include "SSTableWriter.h"
#include "Footer.h"
#include "BloomFilter.h"

void SSTableWriter::write(const std::string& path, const std::vector<std::tuple<std::string, std::string, bool>>& entries)
{
	file_handle_.open(path, std::ios::binary | std::ios::trunc);
	if (!file_handle_.is_open()) { throw std::runtime_error("SSTableWriter: failed to open file: " + path); }
	byte_offset_ = 0;
	index_.clear();
	BloomFilter bloom(static_cast<uint32_t>(entries.size()));

	for (const auto& entry : entries)
	{
		const std::string& key = std::get<0>(entry);
		bloom.add(key);
		const std::string& value = std::get<1>(entry);
		bool tombstone = std::get<2>(entry);

		index_.push_back({ key, byte_offset_ });

		uint32_t key_len = static_cast<uint32_t>(key.size());
		uint32_t val_len = static_cast<uint32_t>(value.size());
		uint8_t tombstone_byte = tombstone ? 1 : 0;

		file_handle_.write(reinterpret_cast<const char*>(&key_len), sizeof(uint32_t));
		file_handle_.write(key.data(), key_len);
		file_handle_.write(reinterpret_cast<const char*>(&val_len), sizeof(uint32_t));
		file_handle_.write(value.data(), val_len);
		file_handle_.write(reinterpret_cast<const char*>(&tombstone_byte), sizeof(uint8_t));

		uint64_t bytes_written = sizeof(key_len) + key_len + sizeof(val_len) + val_len + sizeof(tombstone_byte);
		byte_offset_ += bytes_written;
	}

	uint64_t index_offset = byte_offset_;

	for (const auto& pair : index_) {
		const std::string& idx_key = pair.first;
		uint64_t idx_offset = pair.second;
		uint32_t idx_key_len = static_cast<uint32_t>(idx_key.size());

		file_handle_.write(reinterpret_cast<const char*>(&idx_key_len), sizeof(idx_key_len));
		file_handle_.write(idx_key.data(), idx_key_len);
		file_handle_.write(reinterpret_cast<const char*>(&idx_offset), sizeof(idx_offset));

		byte_offset_ += sizeof(idx_key_len) + idx_key_len + sizeof(idx_offset);
	}

	std::string min_key = index_.empty() ? "" : index_.front().first;
	std::string max_key = index_.empty() ? "" : index_.back().first;

	uint64_t bloom_offset = byte_offset_;
	const auto& bloom_data = bloom.data();
	uint64_t bloom_size = bloom_data.size();
	file_handle_.write(reinterpret_cast<const char*>(bloom_data.data()), bloom_size);

	Footer footer{};
	footer.min_key[sizeof(footer.min_key) - 1] = '\0';
	memcpy(footer.min_key, min_key.c_str(), std::min(min_key.size(), sizeof(footer.min_key) - 1));
	footer.max_key[sizeof(footer.max_key) - 1] = '\0';
	memcpy(footer.max_key, max_key.c_str(), std::min(max_key.size(), sizeof(footer.max_key) - 1));
	footer.index_offset = index_offset;
	footer.entry_count = static_cast<uint32_t>(entries.size());
	footer.bloom_offset = bloom_offset;
	footer.bloom_size = bloom_size;
	file_handle_.write(reinterpret_cast<const char*>(&footer), sizeof(Footer));

	file_handle_.close();
}
