#pragma once
#include "MemTable.h"
#include <string>
#include <fstream>

class WAL {
public:
  WAL(const std::string& path, int batch_size = 32);
  void append_put(const std::string& key, const std::string& value);
  void append_remove(const std::string& key);
  void replay(MemTable& memtable) const;
  void truncate();
private:
  std::string path_;
  std::ofstream file_;
  int batch_size_;
  int write_count_{ 0 };
  void flush_if_needed();
};