#pragma once
#include <cstdint>
#include <string>
#include <vector>

class BloomFilter {
public:
  BloomFilter(uint32_t expected_keys);
  void add(const std::string& key);
  bool might_contain(const std::string& key) const;

  const std::vector<uint8_t>& data() const;
  static BloomFilter from_data(std::vector<uint8_t> data);
  BloomFilter() : num_bits_(0), num_hashes_(7) {}
private:
  std::vector<uint8_t> bits_;
  size_t num_bits_;
  size_t num_hashes_;
};