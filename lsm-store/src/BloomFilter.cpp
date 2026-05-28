#include "BloomFilter.h"
#include <cmath>

namespace
{
  uint64_t HashStep1(const std::string& key) {
    uint64_t h = 0xc6a4a7935bd1e995ULL;
    for (char c : key) h = (h ^ c) * 0x5bd1e995;
    return h;
  }

  uint64_t HashStep2(const std::string& key) {
    uint64_t h = 0x1505;
    for (char c : key) h = ((h << 5) + h) + c;
    return h;
  }
}

BloomFilter::BloomFilter(uint32_t expected_keys) {
  if (expected_keys == 0) { expected_keys = 1; }
  num_bits_ = expected_keys * 10;
  size_t num_bytes = (num_bits_ + 7) / 8;
  num_bits_ = num_bytes * 8;
  num_hashes_ = 7;
  bits_.resize(num_bytes, 0);
}

void BloomFilter::add(const std::string& key) {
  uint64_t h1 = HashStep1(key);
  uint64_t h2 = HashStep2(key);

  for (size_t i = 0; i < num_hashes_; ++i) {
    uint64_t combined_hash = h1 + i * h2;
    size_t bit_pos = combined_hash % num_bits_;
    bits_[bit_pos / 8] |= (1 << (bit_pos % 8));
  }
}

bool BloomFilter::might_contain(const std::string& key) const {
  if (bits_.empty()) { return false; }
  uint64_t h1 = HashStep1(key);
  uint64_t h2 = HashStep2(key);

  for (size_t i = 0; i < num_hashes_; ++i) {
    uint64_t combined_hash = h1 + i * h2;
    size_t bit_pos = combined_hash % num_bits_;
    if (!(bits_[bit_pos / 8] & (1U << (bit_pos % 8)))) { return false; }
  }
  return true;
}

const std::vector<uint8_t>& BloomFilter::data() const {
  return bits_;
}

BloomFilter BloomFilter::from_data(std::vector<uint8_t> data) {
  BloomFilter filter(1);
  filter.bits_ = std::move(data);
  filter.num_bits_ = filter.bits_.size() * 8;
  filter.num_hashes_ = 7;
  return filter;
}
