#include "SSTableReader.h"
#include "LookupResult.h"
#include "Footer.h"
#include <algorithm>
#include <stdexcept>
#include <tuple>

SSTableReader::SSTableReader(const std::string& path)
{
	file_handle_.open(path, std::ios::in | std::ios::binary);
	if (!file_handle_.is_open()) { throw std::runtime_error("SSTableReader: failed to open file: " + path); }

	file_handle_.seekg(-static_cast<int64_t>(sizeof(Footer)), std::ios::end);

	file_handle_.read(reinterpret_cast<char*>(&footer_), sizeof(Footer));

	file_handle_.seekg(footer_.index_offset, std::ios::beg);
  for (uint32_t i = 0; i < footer_.entry_count; i++) {
    uint32_t key_len;
    file_handle_.read(reinterpret_cast<char*>(&key_len), sizeof(uint32_t));
    std::string key(key_len, '\0');
    file_handle_.read(key.data(), key_len);
    uint64_t offset;
    file_handle_.read(reinterpret_cast<char*>(&offset), sizeof(uint64_t));
    index_.emplace_back(std::move(key), offset);
  }
  file_handle_.seekg(footer_.bloom_offset);
  std::vector<uint8_t> bloom_data(footer_.bloom_size);
  file_handle_.read(reinterpret_cast<char*>(bloom_data.data()), footer_.bloom_size);
  bloom_ = BloomFilter::from_data(std::move(bloom_data));
}

LookupResult SSTableReader::get(const std::string& key)
{
  if (!bloom_.might_contain(key)) { return std::monostate{}; }
  auto it = std::lower_bound(index_.begin(), index_.end(), key, [](const auto& pair, const std::string& k) { return pair.first < k; });
  if (it == index_.end() || it->first != key) { return std::monostate{}; }

  uint64_t disk_offset = it->second;
  file_handle_.seekg(disk_offset);

  uint32_t disk_key_len;
  file_handle_.read(reinterpret_cast<char*>(&disk_key_len), sizeof(uint32_t));
  file_handle_.seekg(disk_key_len, std::ios_base::cur);

  uint32_t val_len;
  file_handle_.read(reinterpret_cast<char*>(&val_len), sizeof(uint32_t));

  std::string value_str(val_len, '\0');
  if (val_len > 0) { file_handle_.read(value_str.data(), val_len); }

  uint8_t tombstone_byte;
  file_handle_.read(reinterpret_cast<char*>(&tombstone_byte), sizeof(uint8_t));

  if (tombstone_byte != 0) { return Tombstone{}; }

  return value_str;
}

std::vector<std::tuple<std::string, std::string, bool>> SSTableReader::read_all()
{
  std::vector<std::tuple<std::string, std::string, bool>> entries;
  for (auto& [key, offset] : index_) {
    file_handle_.seekg(offset);
    uint32_t disk_key_len;
    file_handle_.read(reinterpret_cast<char*>(&disk_key_len), sizeof(uint32_t));
    file_handle_.seekg(disk_key_len, std::ios_base::cur);
    uint32_t val_len;
    file_handle_.read(reinterpret_cast<char*>(&val_len), sizeof(uint32_t));
    std::string value_str(val_len, '\0');
    if (val_len > 0) { file_handle_.read(value_str.data(), val_len); }
    uint8_t tombstone_byte;
    file_handle_.read(reinterpret_cast<char*>(&tombstone_byte), sizeof(uint8_t));
    entries.emplace_back(key, std::move(value_str), tombstone_byte != 0);
  }
  return entries;
}