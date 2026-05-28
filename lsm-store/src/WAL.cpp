#include "WAL.h"
#include <fstream>

WAL::WAL(const std::string& path, int batch_size)
	: path_(path), batch_size_(batch_size)
{
	file_.open(path, std::ios::binary | std::ios::app);
	if (!file_.is_open()) { throw std::runtime_error("WAL: failed to open file: " + path); }
}

void WAL::append_put(const std::string& key, const std::string& value)
{
	uint32_t key_len = static_cast<uint32_t>(key.size());
	uint32_t val_len = static_cast<uint32_t>(value.size());
	uint8_t  op_type = static_cast<uint8_t>(0);

	file_.write(reinterpret_cast<const char*>(&op_type), sizeof(uint8_t));
	file_.write(reinterpret_cast<const char*>(&key_len), sizeof(uint32_t));
	file_.write(key.data(), key_len);
	file_.write(reinterpret_cast<const char*>(&val_len), sizeof(uint32_t));
	file_.write(value.data(), val_len);
	write_count_++;
	flush_if_needed();
}

void WAL::append_remove(const std::string& key)
{
	uint32_t key_len = static_cast<uint32_t>(key.size());
	uint32_t val_len = static_cast<uint32_t>(0);
	uint8_t  op_type = static_cast<uint8_t>(1);

	file_.write(reinterpret_cast<const char*>(&op_type), sizeof(uint8_t));
	file_.write(reinterpret_cast<const char*>(&key_len), sizeof(uint32_t));
	file_.write(key.data(), key_len);
	file_.write(reinterpret_cast<const char*>(&val_len), sizeof(uint32_t));
	write_count_++;
	flush_if_needed();
}

void WAL::replay(MemTable& memtable) const
{
	std::ifstream reader(path_, std::ios::binary);
	if (!reader.is_open()) { return; }

	uint8_t op_type;
	while (reader.read(reinterpret_cast<char*>(&op_type), sizeof(uint8_t)))
	{
		uint32_t key_len;
		if (!reader.read(reinterpret_cast<char*>(&key_len), sizeof(uint32_t))) { break; }
		std::string key(key_len, '\0');
		if (!reader.read(key.data(), key_len)) { break; }
		uint32_t val_len;
		if (!reader.read(reinterpret_cast<char*>(&val_len), sizeof(uint32_t))) { break; }
		std::string value(val_len, '\0');
		if (val_len > 0 && !reader.read(value.data(), val_len)) { break; }

		if (op_type == 0) {
			memtable.put(std::move(key), std::move(value));
		} else if (op_type == 1) {
			memtable.remove(key);
		} else {
			throw std::runtime_error("WAL replay: invalid operation type in log");
		}
	}
}

void WAL::truncate()
{
	file_.close();
	file_.open(path_, std::ios::binary | std::ios::trunc);
	file_.close();
	file_.open(path_, std::ios::binary | std::ios::app);
	write_count_ = 0;
	if (!file_.is_open()) { throw std::runtime_error("WAL truncate: failed to reopen file: " + path_); }
}

void WAL::flush_if_needed()
{
	if (++write_count_ >= batch_size_)
	{
		file_.flush();
		write_count_ = 0;
	}
}