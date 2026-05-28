#pragma once
#include <string>
#include <vector>
#include <queue>

class Compactor
{
public:
	Compactor() = default;
	~Compactor() = default;
	void compact(const std::vector<std::string>& input_paths, const std::string& output_path);
private:
  struct HeapEntry {
    std::string key;
    std::string value;
    bool is_tombstone;
    uint32_t sstable_index;

    bool operator<(const HeapEntry& other) const {
      if (key != other.key) {
        return key > other.key;
      }
      return sstable_index < other.sstable_index;
    }
  };
};